#!/usr/bin/env python3
"""specfile_longpath_test.py: specfile.longpath (Windows extended-length paths, 2026-11-29) and that every unit-file
operation of specfile goes through it.

1. longpath(p, windows=True), the string form on any OS: C:\\... -> \\\\?\\C:\\... (normalised: "/" -> "\\", no "." or
   "..", no doubled separators), \\\\server\\share\\... -> \\\\?\\UNC\\server\\share\\..., a prefixed or device path
   unchanged (never a double prefix), a relative path unchanged; windows=False and the default on a non-Windows OS
   return the path itself.
2. Simulated Windows: specfile.longpath is replaced by a mapping from a folder that does not exist (standing for a
   path deeper than MAX_PATH, which Windows reports missing without the prefix) to the real one. expanded_lines (with an
   include), has_include, spec_path and gated_specs then work only if each open/stat/walk goes through longpath; the
   relative unit names and the messages keep the ordinary path.
3. Natively, a spec tree below a folder deeper than 260 characters expands as before (on Windows: the real case)."""
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import specfile  # noqa: E402

fails = []


def check(name, got, want):
    if got != want:
        fails.append(name)
        print("FAIL %s: %r, expected %r" % (name, got, want))


lp = lambda p: specfile.longpath(p, windows=True)  # noqa: E731
P = "\\\\?\\"
check("drive", lp("C:\\Users\\u\\Downloads\\a.txt"), P + "C:\\Users\\u\\Downloads\\a.txt")
check("slashes", lp("C:/Games/WindWakerHD/data"), P + "C:\\Games\\WindWakerHD\\data")
check("normalise", lp("C:\\a\\.\\b\\\\c\\..\\d\\"), P + "C:\\a\\b\\d")
check("dotdot above root", lp("C:\\..\\a"), P + "C:\\a")
check("drive root", lp("C:\\"), P + "C:\\")
check("unc", lp("\\\\server\\share\\games\\wwhd\\x.txt"), P + "UNC\\server\\share\\games\\wwhd\\x.txt")
check("unc root", lp("\\\\server\\share"), P + "UNC\\server\\share\\")
check("unc slashes", lp("//server/share/x"), P + "UNC\\server\\share\\x")
check("no double prefix", lp(P + "C:\\a\\b"), P + "C:\\a\\b")
check("no double prefix unc", lp(P + "UNC\\server\\share\\x"), P + "UNC\\server\\share\\x")
check("twice", lp(lp("C:\\a\\..\\b")), P + "C:\\b")
check("device path", lp("\\\\.\\pipe\\x"), "\\\\.\\pipe\\x")
check("relative", lp("units\\a.txt"), "units\\a.txt")
check("not windows", specfile.longpath("C:\\a", windows=False), "C:\\a")
if sys.platform != "win32":
    check("native posix", specfile.longpath("/tmp/x/../y"), "/tmp/x/../y")

tmp = tempfile.mkdtemp(prefix="specfile_lp_")
try:
    real = os.path.join(tmp, "real")
    virt = os.path.join(tmp, "virtual-deeper-than-max-path")  # never created
    units = os.path.join(real, "units")
    os.makedirs(os.path.join(units, "lib2_x"))
    os.makedirs(os.path.join(units, "shared"))
    os.makedirs(os.path.join(units, "_selftest"))
    long_name = "nulltrap_witness_000_parameter_spatial_frame_camera_colors_tilted_027CEB24_s1_i0_n1000"
    with open(os.path.join(units, "lib2_x", long_name + ".txt"), "w") as f:
        f.write("# verify: deep\nsrc wwhd_src/a.cpp\ninclude shared/w.txt for 027CEB24\n")
    with open(os.path.join(units, "shared", "w.txt"), "w") as f:
        f.write("# verify: fragment\nsetup * r3=1\nreal 02000000\n")
    with open(os.path.join(units, "plain.txt"), "w") as f:
        f.write("src wwhd_src/b.cpp\n")
    with open(os.path.join(units, "_selftest", "t.txt"), "w") as f:
        f.write("src wwhd_src/c.cpp\n")
    want = ["# verify: deep\n", "src wwhd_src/a.cpp\n", "# >>> include shared/w.txt for 027CEB24\n",
            "setup 027CEB24 r3=1\n", "real 02000000\n", "# <<< include shared/w.txt for 027CEB24\n"]

    # 2. simulated Windows: only longpath() reaches the files
    seen = []

    def mapped(p, windows=None):
        p = os.fspath(p)
        seen.append(p)
        return real + p[len(virt):] if p.startswith(virt) else p
    orig, orig_units = specfile.longpath, specfile.UNITS
    specfile.longpath, specfile.UNITS = mapped, os.path.join(virt, "units")
    try:
        vunits = os.path.join(virt, "units")
        deep = os.path.join(vunits, "lib2_x", long_name + ".txt")
        check("sim expanded_lines", specfile.expanded_lines(deep), want)
        check("sim has_include", (specfile.has_include(deep), specfile.has_include(os.path.join(vunits, "plain.txt"))),
              (True, False))
        check("sim gated_specs", specfile.gated_specs(vunits), sorted([os.path.join("lib2_x", long_name), "plain"]))
        out_dir = os.path.join(virt, "build", "u")
        got = specfile.spec_path("lib2_x/" + long_name, virt, out_dir)
        check("sim spec_path", got, os.path.join(out_dir, "spec.expanded.txt"))  # (the ordinary path is returned)
        with open(os.path.join(real, "build", "u", "spec.expanded.txt")) as f:
            check("sim spec_path content", f.read(), "".join(want))
        try:
            specfile.expanded_lines(os.path.join(vunits, "missing.txt"))
            check("sim missing", "no error", "SystemExit")
        except SystemExit as e:
            check("sim missing message", str(e), "spec include not found: %s" % os.path.join(vunits, "missing.txt"))
        check("sim used", any(p.startswith(virt) for p in seen), True)
    finally:
        specfile.longpath, specfile.UNITS = orig, orig_units

    # 3. natively, below a folder deeper than 260 characters
    base = os.path.join(tmp, *(["d" * 60] * 4))
    os.makedirs(specfile.longpath(base))
    dunits = os.path.join(base, "units")
    shutil.copytree(specfile.longpath(units), specfile.longpath(dunits))
    specfile.UNITS = dunits
    try:
        deep = os.path.join(dunits, "lib2_x", long_name + ".txt")
        check("deep path is long", len(deep) > 260, True)
        check("deep expanded_lines", specfile.expanded_lines(deep), want)
        check("deep gated_specs", specfile.gated_specs(dunits), sorted([os.path.join("lib2_x", long_name), "plain"]))
    finally:
        specfile.UNITS = orig_units
finally:
    shutil.rmtree(specfile.longpath(tmp), ignore_errors=True)

print("specfile_longpath_test: %s" % ("FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
