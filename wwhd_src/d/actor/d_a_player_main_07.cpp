/**
 * d_a_player_main_07.cpp (WWHD)
 * Player - Link (daPy_lk_c), address range #07 (0242DAC8..0243F057): grab, swim, battle jumps,
 * ship, rope, boomerang/bow/hookshot subjects, cut reverse, fan, tact, vomit, hammer, push/pull,
 * bottle and weapon procs.
 *
 * Ported from the GameCube decompilation
 * (zeldaret/tww src/d/actor/d_a_player_main.cpp and its .inc files) to the WWHD layout and code,
 * verified against cking.rpx. "HD:" marks where WWHD's code differs from the GameCube source.
 * Private HD views preserve the layout used by this address range.
 */
#include "d/actor/d_a_player_main_07.h"
#include "d/actor/d_a_player_anm_t60.h"
#include "d/actor/d_a_player_hammerhit_t60.h" /* true60 */
#include "d/actor/d_a_player_aimboost_t60.h" /*-FRAME */
#include "d/actor/d_a_player_grabthrow_t60.h" /* true60: procGrabThrow's frame threshold */
#include "d/actor/d_a_player_ropeblend_t60.h" /* true60 (part 2) */
#include "sead/ElementAt.h"
#include "gc_api/tu.h"
#include "gc_api/d/d_com_inf_game.h"
#include "port_hooks.h"
#include "d/actor/d_a_player_t60.h"
#include "d/t60_py.h"
#include "d/actor/d_a_player_grabwear_t60.h"
#include "d/actor/d_a_player_maba_t60.h"
#include "true60.h"
#include <cstdlib>
#include "d/actor/d_a_player_carry_t60.h"
#include "d/actor/d_a_player_waitturn_t60.h"
#include "d/actor/d_a_player_ropelet_t60.h" /* true60 */
#include "d/actor/d_a_player_movecos_t60.h" /* true60: the swim speed's cosine */
#include "d/actor/d_a_player_heading_t60.h" /* true60: the swim stroke's heading */
#include "d/actor/d_a_player_swimupturn_t60.h" /* true60 */
#include "d/actor/d_a_player_swimbob_t60.h"
#include "d/actor/d_a_player_glide_t60.h"

/* true60: true on the step that ends a 30 Hz frame in a converted context, and always at dt 1: the
 * procedures' 30 Hz frame counts (mProcVar0 waits) count down here only (the 30 Hz timer rule) */
static inline bool lk07_perFrame() { return t60::dt() == 1.0f || t60::tick30(); }
/* true60 (2026-11-22, routes 379-385): the hookshot / rope sight's lock state (the
 * lock flag, its 26-frame indicator count, the lock-on sound JA_SE_INDICATOR_1) is decided once per 30 Hz update in the
 * original. Per step, B's first step (= A's frame: sight and lock exact) locked on and its later step, aiming from the
 * in-between pose, missed the hookable spot and cleared the lock: the lock-on sound again on every next first step
 * (0x820 x 8 B-only at 379-386). Form: the lock writes run on the frame's first step only (the count with them: once a
 * frame); the later steps keep the lock and set only the sight's drawn position. Negative control
 * WWHD_T60_SIGHTLOCK_NEGCTRL=1 (game build: the per-step lock, the count on the tick30 step). dt 1: the original. */
static inline bool lk07_sightNegctrl() {
#if defined(GABI_GAME_BUILD) && GABI_T60
    static const bool on = [] { const char* e = getenv("WWHD_T60_SIGHTLOCK_NEGCTRL"); return e && e[0] == '1'; }();
    return on;
#else
    return false;
#endif
}
static inline bool lk07_sightDecides() { return t60::dt() == 1.0f || lk07_sightNegctrl() || t60::first_step(); }
static inline bool lk07_sightCounts() { return lk07_sightNegctrl() ? lk07_perFrame() : true; }
/* true60 (2026-11-22, route Cave06 SWtactB, Wind's Requiem): procTactPlay ends on
 * the message's state (checkEndMessage / the message status closed). The message (30 Hz world, its frame work on the
 * frame's first step at N, the first-step frame-level rule) closed within the frame; A's Link, executing before it in that frame, saw it on
 * the next frame, B's later step saw it the same frame: TACT_PLAY -> WAIT and the conduct status (status1 bit 0, read by
 * the crest's mPlayerStatus) a frame early (B 471 step 2, A 472). Form: the message end tests decide on the frame's first
 * step (the frame-start message state = A's read); the later steps wait. NC WWHD_T60_TACTMSG_NEGCTRL=1. dt 1: the original. */
static inline bool lk07_tactMsgDecides() {
#if defined(GABI_GAME_BUILD) && GABI_T60
    static const bool nc = [] { const char* e = getenv("WWHD_T60_TACTMSG_NEGCTRL"); return e && e[0] == '1'; }();
#else
    const bool nc = false;
#endif
    return t60::dt() == 1.0f || nc || t60::first_step();
}

/* true60 (2026-11-22, route Cave06 SWtactB, Wind's Requiem): the conducting
 * ambient sound (JAIZelInst::ambientPlay, 0x2066) of procTactWait / procTactPlay plays once a frame at the START of A's
 * update, before the procedure's tests. The tick30 step lost it on every frame whose decision falls on
 * the first step (the first-step AI-timer rule): procTactWait -> TACT_PLAY (363) and procTactPlay -> WAIT (472)
 * left the procedure on step 1, A's ambient of that frame never played in B; and A's TAKT_MATCHED (471, after the
 * ambient) came on B's step 1 before the frame's ambient (its wrapper-1 record, r4, the ambient's leftover in A). Form:
 * the ambient plays on the frame's first step (A's place in the frame: the frame-start procedure, before its tests and
 * starts). NC WWHD_T60_TACTAMB_NEGCTRL=1 (the tick30 step). dt 1: the original. */
static inline bool lk07_tactAmbientStep() {
#if defined(GABI_GAME_BUILD) && GABI_T60
    static const bool nc = [] { const char* e = getenv("WWHD_T60_TACTAMB_NEGCTRL"); return e && e[0] == '1'; }();
#else
    const bool nc = false;
#endif
    return nc ? lk07_perFrame() : (t60::dt() == 1.0f || t60::first_step());
}

/* true60 (the per-step smoothing rule and 6): an integer per-frame add (s16 angles and turn speeds on the rope) at a step of
 * dt: each step adds dt of the original per-frame amount, the fraction carried to the next step (exact for dt = 1/N:
 * a frame whose amount stays the same adds exactly that amount over its N steps). The carry belongs to one site and
 * lives while the site runs on consecutive steps (step counter); a gap starts it afresh. Host memory, Link
 * only; dt 1: the amount itself (the original). */
struct Lk07Carry {
    f32 acc;
    uint32_t stamp;
    bool valid;
};
static inline s32 lk07_share(Lk07Carry& c, s32 perFrame) {
    const f32 dt = t60::dt();
    if (dt == 1.0f) {
        return perFrame;
    }
    const uint32_t now = t60_step_counter();
    if (!c.valid || now - c.stamp != 1) {
        c.acc = 0.0f;
    }
    c.stamp = now;
    c.valid = true;
    c.acc += (f32)perFrame * dt;
    const s32 add = (s32)c.acc; /* toward zero; the rest carries */
    c.acc -= (f32)add;
    return add;
}
static Lk07Carry s_lk07HangRamp, s_lk07HangTurn, s_lk07SwingPump, s_lk07SwingRamp, s_lk07SwingTurn;
/* true60: procFanGlide's turn (mProcVar2 per frame) and procBtRollCut's landing spin (0x1800 per frame) */
static Lk07Carry s_lk07FanTurn, s_lk07BtSpin;
/* true60: the ship-aim body turn (setShipAttnetionBodyAngle: ramp + turn per frame), procVomitWait's
 * turn (the same form) and procVomitJump's flip spin (shape_angle.x + 0x55F0 per frame) */
static Lk07Carry s_lk07ShipAtnRamp, s_lk07ShipAtnTurn, s_lk07VomitRamp, s_lk07VomitTurn, s_lk07VomitSpin;
/* true60 (the 60 Hz counter rule; the form of's lk05CounterLag): how far step k of the current 30 Hz frame
 * lies before the frame's end, in frames (1 - (k + 1) x dt; 0 on the tick30 step), for visual phases read from the
 * 30 Hz frame counter (procTactWait's arm swing) */
static u32 s_lk07FrameFirstStep;
static inline f32 lk07CounterLag() {
    if (t60::first_step()) {
        s_lk07FrameFirstStep = t60_step_counter();
    }
    f32 k = (f32)(t60_step_counter() - s_lk07FrameFirstStep);
    return 1.0f - (k + 1.0f) * (f32)t60::dt();
}

/* true60: HD's aim boost (the rope / boomerang / bow / hookshot subject procs scale mNormalSpeed by 1.2
 * after setSpeedAndAngleAtn*, once per call). The 30 Hz game relies on the next frame's speed update pulling the
 * boosted value back (from 14.4 the deceleration's minimum step 4 snaps it to the 12 cap, x 1.2 = 14.4 again). At a step
 * of dt the deceleration's steps are dt long (min 4 dt), so a per-step boost compounds (prope2: 14.4 -> 1e32, the
 * d_bg_s_acch position assert). Converted, the boost is the step's speed multiplier: the next step of the same proc
 * starts from the unboosted value (restored exactly while nothing else changed it), so the speed state chases as at 30 Hz
 * and every step moves at 1.2 x it (steady 14.4 as at 30 Hz). dt 1: the original (no restore). Host memory, Link only. */
struct Lk07Boost {
    f32 pre, post;
    uint32_t stamp;
    bool valid;
};
static Lk07Boost s_lk07Boost;
static inline void lk07_boostUnapply(daPy_lk_c* t) {
    if (t60::dt() == 1.0f) {
        s_lk07Boost.valid = false;
        return;
    }
    if (s_lk07Boost.valid && t60_step_counter() - s_lk07Boost.stamp == 1 && (f32)t->mNormalSpeed == s_lk07Boost.post &&
        !lkT60AimBoost::keepBoost()) { /* true60: a frame starts from the boosted speed, as A's */
        t->mNormalSpeed = s_lk07Boost.pre;
    }
    s_lk07Boost.valid = false;
}
static inline void lk07_boostApply(daPy_lk_c* t) {
    const f32 pre = t->mNormalSpeed;
    t->mNormalSpeed = (f32)((f64)pre * 1.2);
    if (t60::dt() != 1.0f) {
        s_lk07Boost.pre = pre;
        s_lk07Boost.post = t->mNormalSpeed;
        s_lk07Boost.stamp = t60_step_counter();
        s_lk07Boost.valid = true;
    }
}

// HD: GHS emits a SafeString vtable for this translation unit.
const gc_tu_data gc_tu = {.safeString = 0x10034B24};

// HD: shared callback flags and the global timing counter are mapped guest data.
static u8 l_smokeWindOff;
static u8 m_maba_flg;
static u8 m_maba_timer;
static u32 l_frameCounter;

static Link07::SystemPointer l_hdSystem;
static Link07::MessagePointer l_messageManager;

static Link07::HammerGuards l_hammer_guards;
static cXyz l_hammer_smoke_kusa_particle_scale;
static cXyz l_hammer_emitter_scale;
static cXyz l_hammer_emitter_trans;

static Link07::RopeScales l_rope_scales;
static Link07::RopeGuards l_rope_guards;
static Link07::RopeOffsets l_rope_offsets;

static Link07::SalvageRegistry l_salvage_registry;
static Link07::PadPointer l_pad;
/* true60 (the input rule / per-step input): the HD pad's trigger word holds the frame's presses (c_API_controller.cpp
 * cpadTrig); a converted context takes the presses of the step's own read (true60.h t60_in_step_word), so a press is
 * consumed by exactly one step */
static inline u32 Link07_padTrigger() {
    if (t60::dt() != 1.0f)
        return t60_in_step_word([] { return gabi::ea(l_pad.mpPad.get()) + 0x18; }, 0,
                                [] { return (u32)l_pad.mpPad->mTrigger; });
    return l_pad.mpPad->mTrigger;
}
static Link07::ShipButtons l_ship_buttons = {{0x41, 0x42}, {0, 0}, {0x110000, 0x220000, 0x880000, 0x440000}};
static cXyz l_ship_ledge = {57.0f, 35.0f, -35.0f};
static cXyz l_ship_redge = {-57.0f, 35.0f, -35.0f};

/* ---- local bindings (SHARED-CANDIDATE) ---- */
/* 0200ECD4 cLib_addCalc(f32* value, f32 target, f32 scale, f32 maxStep, f32 minStep) */
static inline f32 cLib_addCalc_l(be<f32>* v, f32 target, f32 scale, f32 maxStep, f32 minStep) {
    return gabi::call<f32>(0x0200ECD4, v, target, scale, maxStep, minStep);
}
/* cBgS::GetTriPla(bg, poly) of a cBgS_PolyInfo; the cM3dGPla normal at +0 */
static inline u32 dBgS_GetTriPla_l(u32 poly) {
    dBgS* bgs = dComIfG_Bgsp();
    cBgS_PolyInfo* info = gabi::at<cBgS_PolyInfo>(poly);
    u32 bg = info->mBgIndex;
    u32 index = info->mPolyIndex;
    return gabi::ea(bgs->GetTriPla(bg, index));
}
/* camera attention: dAttention_c::LockonTruth() || (flags (+0x20) & 0x20000000) (Lockon()) */
static inline BOOL dAttention_LockonTruth_l(u32 attn) { return gabi::call<BOOL>(0x024EDFCC, attn); }
/* the camera of the camera info index (play + 0x5AF8 + idx * 0x34); dCamera_c at +0x248 */
/* guest address arithmetic (both camera-info helpers): mCameraInfo + idx * 0x34 wraps at 32 bits as on the console */
static inline u32 dComIfGp_getCamera_l(s32 idx) {
    return sead::elementAt<std::remove_reference_t<decltype(Link07::gameInfo()->play.mCameraInfo[0])>>(gabi::ea(Link07::gameInfo()->play.mCameraInfo), (u32)idx).mpCamera;
}
/* play + 0x5CDC: dComIfGp_setPlayerStatus1(0, flag) */
static inline void dComIfGp_onPlayerStatus1_l(u32 flag) {
    be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][1];
    status = status | flag;
}
/* play + 0x5CD8: dComIfGp_checkPlayerStatus0(0, flag) */
static inline u32 dComIfGp_checkPlayerStatus0_l(u32 flag) {
    return Link07::gameInfo()->play.mPlayerStatus[0][0] & flag;
}

/* daPy_lk_c members in the opaque blocks of the shared header (offsets measured in this range) */

#define mLinkLinChkPoly gabi::ea(&Link07::lineHit(this).mPolyInfo)
#define mLinkLinChkCross Link07::lineHit(this).mCross

/* ---- daPy_lk_c functions of other ranges (by address) ---- */
enum : u32 {
    LK_checkNextMode = 0x023F14E0,
};
#define LK_checkNextMode(n) gabi::call<BOOL>(LK_checkNextMode, this, (s32)(n))
/* virtual daPy_lk_c::voiceStart(u32) (vtable slot 0xE4) */
#define LK_voiceStart(n) gabi::call_ptr(gabi::load<u32>(__vtbl + 0xE4), this, (u32)(n))
#define LK_cutEnd() dComIfGp_evmng_cutEnd(mStaffIdx)
/* checkGrabAnime(): m_anm_heap_upper[UPPER_MOVE2_e].mIdx is GRABWAIT (0x95) or GRABWAITB (0x96) */
#define LK_checkGrabAnime() (Link07::upperHeap(this, 2).mIdx == 0x95 || Link07::upperHeap(this, 2).mIdx == 0x96)
/* checkAttentionLock(): mpAttention->Lockon() (the attention pointer is read once) */
static inline BOOL lk_attentionLock(u32 attn) {
    return dAttention_LockonTruth_l(attn) || (gabi::at<Link07::Attention>(attn)->mFlags & 0x20000000);
}
#define LK_checkAttentionLock() lk_attentionLock(mpAttention)

/* HD: m_pbCalc[PART_UPPER_e]->setRatio(2, v) became a per-joint weight table: every joint of the
 * model (joint count from the model data's joint tree) gets the weight */
static inline void lk_setUpperRatio(u32 calculator, f32 weight) {
    Link07::BlendCalc* calc = gabi::at<Link07::BlendCalc>(calculator);
    u32 tree = Link07_getJointTree(calc->mpModel->mpModelData.get());
    s32 count = Link07_getJointCount(tree, 0);
    for (s32 joint = 0; joint < count; ++joint) {
        calc->mpJointWeights->mpWeights.get()[joint] = weight;
    }
}

/* 0242DAC8 */
BOOL daPy_lk_c::procGrabReady() {
    fopAc_ac_c* grab = mActorKeepGrab.mActor;
    if (grab == nullptr && mActorKeepRope.mActor == nullptr) {
        return checkNextMode(0);
    }
    if (mProcVar6 == 2) {
        if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
            procGrabUp_init();
        }
    } else if (mProcVar6 == 1) {
        if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
            if (grab != nullptr) {
                if (fpcM_GetName(grab) == Link07::fpcNm_BOKO_e) {
                    u32 id = mActorKeepGrab.mID;
                    u32 actor = gabi::ea(mActorKeepGrab.mActor.get());
                    mActorKeepEquip.mID = id;
                    mEquipItem = Link07::daPyItem_BOKO_e;
                    mActorKeepEquip.mActor = gabi::at<fopAc_ac_c>(actor);
                    Link07_clearActorKeep(&mActorKeepGrab);
                    setWeaponBlur();
                    checkNextMode(0);
                } else if (grab->actor_status & (fopAcStts_UNK8000000_e | fopAcStts_UNK10000_e)) {
                    f32 rate = (grab->actor_status & fopAcStts_UNK8000000_e) ? 0.8f : 0.4f;
                    // HD: HIO folded

                    setSingleMoveAnime(Link07::ANM_GRABNG, rate, 0.0f, 5, 1.0f);
                    mProcVar6 = 2;
                } else {
                    procGrabUp_init();
                }
            } else if (mActorKeepRope.mActor != nullptr) {
                procGrabMiss_init();
            } else {
                checkNextMode(0);
            }
        }
    } else if (mProcVar6 == 0 && Link07::upperHeap(this, 2).mIdx == 0xFFFF /* checkNoUpperAnime() */) {
        setSingleMoveAnime(Link07::ANM_GRABP, 0.8f, 0.0f, 4, 1.0f);
        mProcVar6 = 1;
    }
    return TRUE;
}

/* 0242DC84 */
BOOL daPy_lk_c::procGrabRebound_init() {
    commonProcInit(Link07::daPyProc_GRAB_REBOUND_e);
    setSingleMoveAnime(Link07::ANM_GRABRE, 1.1f, 3.0f, 0x13, 2.0f);
    // HD: HIO folded

    return TRUE;
}

/* 0242DCE0 */
BOOL daPy_lk_c::procGrabUp() {
    fopAc_ac_c* grab = mActorKeepGrab.mActor;
    if (grab == nullptr) {
        return checkNextMode(0);
    }
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        setResetFlg0(resetFlg0() | daPy_py_c::daPyRFlg0_GRAB_UP_END);
        if (grab->actor_status & (fopAcStts_UNK8000000_e | fopAcStts_UNK10000_e)) {
            procGrabRebound_init();
        } else {
            initGrabNextMode();
        }
    } else if (mFrameCtrlUnder[0].getFrame() > 9.0f) {
        if (grab->actor_status & (fopAcStts_UNK8000000_e | fopAcStts_UNK10000_e)) {
            if (mStickDistance > 0.05f) {
                setResetFlg0(resetFlg0() | 0x20);
                procGrabRebound_init();
            }
        } else {
            if (!LK_checkGrabAnime()) {
                setActAnimeUpper(0x95 /* GRABWAIT */, Link07::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
                lk_setUpperRatio(m_pbCalc[1], 0.0f);
            }
            if (checkNextMode(1)) {
                setResetFlg0(resetFlg0() | 0x20);
                if (LK_checkGrabAnime()) {
                    lk_setUpperRatio(m_pbCalc[1], 1.0f);
                }
            }
        }
    }
    return TRUE;
}

/* 0242DF08 */
BOOL daPy_lk_c::procGrabMiss() {
    if (mActorKeepRope.mActor == nullptr) {
        checkNextMode(0);
    }
    if (mProcVar6 == 0) {
        if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
            if (lkT60_countBranch(mCurProc, 0, mProcVar0)) {
                /* true60 (the 30 Hz timer rule; the first-step AI-timer rule for Link): a 30 Hz frame count on the frame's FIRST step, the wait
                 * branch held over the frame after the count's 0 */
                if (mProcVar0 > 0 && lkT60_countStep()) {
                    mProcVar0 = mProcVar0 - 1;
                    lkT60_counted(mCurProc, 0, mProcVar0);
                }
            } else {
                setSingleMoveAnime(Link07::ANM_GRABP, -0.8f, 0.0f, 4, 4.0f);
                // HD: HIO folded

                mProcVar6 = 1;
                freeGrabItem();
            }
        }
    } else if (mFrameCtrlUnder[0].getRate() > -0.01f) {
        checkNextMode(0);
    } else if (mFrameCtrlUnder[0].getFrame() < 0.0f) {
        checkNextMode(1);
    }
    return TRUE;
}

/* 0242E010 */
BOOL daPy_lk_c::procGrabThrow() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    fopAc_ac_c* grab = mActorKeepGrab.mActor;
    LKT60_CHASE_S(0, &mNormalSpeed, &mCurProc, cLib_addCalc_l(&mNormalSpeed, 0.0f, 0.6f, 2.5f, 1.8f)); /* true60: frame-exact */
    // HD: HIO folded

    if (mProcVar7 == 0) {
        if (lkT60_endRate(&frameCtrl) < 0.01f) {
            setSingleMoveAnime(Link07::ANM_GRABTHROW, 0.8f, 1.0f, 0xE, 0.0f);
            mProcVar7 = 1;
        }
        return TRUE;
    }
    if (lkT60_pass(&frameCtrl, 2.0f) && grab != nullptr) {
        grab->current.angle.y = shape_angle.y;
        grab->speed.y = 34.0f;
        grab->speedF = 19.0f;
        s32 idx = mCameraInfoIdx;
        u32 cam = dComIfGp_getCamera_l(idx);
        Link07_forceCameraLock(cam + 0x248, (u32)mActorKeepGrab.mID);
        if (grab->actor_status & fopAcStts_UNK10000_e) {
            LK_voiceStart(18);
            PORT_QUICK_USE_AT(0x0242E14C, grab); /* the port's quick use (port_hooks.h): a launch trace */
        } else if (fpcM_GetName(grab) == Link07::fpcNm_BOMB_e ||
                   fpcM_GetName(grab) == Link07::fpcNm_Bomb2_e) {
            LK_voiceStart(0);
            PORT_QUICK_USE_AT(0x0242E198, grab);
        } else {
            LK_voiceStart(17);
        }
        freeGrabItem();
    }
    if (lkT60_endRate(&frameCtrl) < 0.01f) {
        if (mProcVar6 != 0) {
            mProcVar6 = 0;
            setAnimeEquipSword(0);
        }
        checkNextMode(0);
    } else if (lkT60_grabThrowFrame(&frameCtrl) > 7.0f) { /* true60: the frame-end frame */
        if (mProcVar6 != 0) {
            mProcVar6 = 0;
            setAnimeEquipSword(0);
        }
        checkNextMode(1);
    }
    return TRUE;
}

/* 0242E264 */
BOOL daPy_lk_c::procGrabPut() {
    fopAc_ac_c* grab = mActorKeepGrab.mActor;
    if (grab == nullptr) {
        if (mDemo.mDemoMode == daPy_demo_c::DEMO_GRAB_PUT_e) {
            LK_cutEnd();
            return TRUE;
        }
        return checkNextMode(0);
    }
    if (mProcVar6 == 1) {
        if (lkgw::wear(&mGrabItemOffsetY, mGrabItemOffsetY)) { /* checkGrabWear; true60 */
            return TRUE;
        }
        mProcVar6 = 0;
        setSingleMoveAnime(Link07::ANM_GRABUP, -1.1f, 0.0f, 7, 0.0f);
        // HD: HIO folded
    }
    gabi::Local<cXyz> pos; /* sp+0x14 */
    {
        s16 a = shape_angle.y;
        f32 z = grab->current.pos.z;
        f32 r = m35C8;
        f32 x = grab->current.pos.x;
        pos->y = grab->current.pos.y;
        pos->x = gabi::fmadds(r, cM_ssin(a), x);
        pos->z = gabi::fmadds(r, cM_scos(a), z);
    }
    dBgS_LinChk_Set(mLinkLinChk, &m370C, pos, this);
    if (cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk)) {
        u32 pla = dBgS_GetTriPla_l(mLinkLinChkPoly);
        if (pla != 0) {
            f32 ny = gabi::at<cM3dGPla>(pla)->mNormal.y;
            if (ny < 0.5f && !(ny < -0.8f)) { /* cBgW_CheckBWall */
                gabi::Local<cXyz> d;          /* sp+0x08 */
                cXyz_mi(pos, d, &mLinkLinChkCross);
                f32 len = std_sqrtf(PSVECSquareMag(d));
                gabi::Local<cXyz> xz; /* sp+0x20 */
                xz->x = d->x;
                xz->y = 0.0f;
                xz->z = d->z;
                f32 lenXZ = std_sqrtf(PSVECSquareMag(xz));
                if (lenXZ > 0.01f) {
                    len = len / lenXZ;
                }
                d->x = d->x * len;
                d->z = d->z * len;
                current.pos.x = current.pos.x - d->x;
                current.pos.z = current.pos.z - d->z;
                grab->current.pos.x = grab->current.pos.x - d->x;
                grab->current.pos.z = grab->current.pos.z - d->z;
            }
        }
    }
    m370C.x = grab->current.pos.x;
    m370C.z = grab->current.pos.z;
    m370C.y = grab->current.pos.y;
    if (mFrameCtrlUnder[0].getRate() > -0.01f) {
        grab->speedF = 0.0f;
        lkgw::putDown(&mActorKeepGrab); /* true60: no frame-start put-back */
        freeGrabItem();
        if (mDemo.mDemoMode == daPy_demo_c::DEMO_GRAB_PUT_e) {
            LK_cutEnd();
        } else {
            checkNextMode(0);
        }
    } else if (mFrameCtrlUnder[0].getFrame() < 0.0f && checkNextMode(1)) {
        grab->speedF = 0.0f;
        lkgw::putDown(&mActorKeepGrab); /* true60 */
        freeGrabItem();
    }
    return TRUE;
}

/* true60: Link's facing at the start of the running 30 Hz frame, for procGrabWait's turn-in-place test
 * (as setBlendMoveAnime's lk_frameStartAngle, d_a_player_main_02.cpp). m34DE is the facing of the previous
 * step; at 30 Hz that is the frame start. The original decides "turning in place" (the turn blend and its rate
 * m35A0 = turn x 0.005) from the whole frame's turn; at N steps the integer turn lands on some steps only, so a per-step
 * test would play the blend for part of the frame and at a step's share of the rate. Taken on the frame's first step
 * and kept for its other steps (step counter stamp); a frame whose first step did not come here falls back to
 * m34DE. Host memory, this unit, Link only; N = 1: m34DE (bit-exact). */
static s16 s_lk07FrameStartAngle;
static uint32_t s_lk07FrameStartStamp;
static bool s_lk07FrameStartValid;
static inline s16 lk07_frameStartAngle(s16 prevStepAngle, uint32_t m34DEEa) {
    if (t60::steps() <= 1) {
        return prevStepAngle;
    }
    uint32_t now = t60_step_counter();
    if (t60::first_step()) {
        lkT60_angleSetTaken(m34DEEa, 1); /* a set before this step: m34DE is its angle already */
        s_lk07FrameStartAngle = prevStepAngle;
        s_lk07FrameStartStamp = now;
        s_lk07FrameStartValid = true;
        return prevStepAngle;
    }
    /* (d_a_player_t60.h lkT60_angleSet): an outside pos / angle set since the last call in this
     * frame re-bases the frame start to the set angle (m34DE then) */
    if (lkT60_angleSetTaken(m34DEEa, 1)) {
        s_lk07FrameStartAngle = prevStepAngle;
        if (!s_lk07FrameStartValid || now - s_lk07FrameStartStamp >= t60::steps()) {
            s_lk07FrameStartStamp = now;
            s_lk07FrameStartValid = true;
        }
        return prevStepAngle;
    }
    if (s_lk07FrameStartValid && now - s_lk07FrameStartStamp < t60::steps()) {
        return s_lk07FrameStartAngle;
    }
    return prevStepAngle;
}

/* 0242E604 */
BOOL daPy_lk_c::procGrabWait() {
    if (mActorKeepGrab.mActor == nullptr) {
        resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
        return checkNextMode(0);
    }
    /* true60 (d_a_player_waitturn_t60.h): the frame's start / turn for MOVE's catch-up below */
    const bool lkT60Gt = lkT60_waitTurnStep() && !lkT60_grabTurnNegctrl();
    if (lkT60Gt) {
        lkT60_waitTurnBegin(current.angle.y, shape_angle.y, (f32)mNormalSpeed);
        lkT60_waitTurnNoteAtn(mDirection, mMaxNormalSpeed, m3598); /* */
    }
    const bool lkT60GtAtn = LK_checkAttentionLock();
    if (lkT60GtAtn) {
        setSpeedAndAngleAtn();
    } else {
        setSpeedAndAngleNormal(0xBB8);
        // HD: HIO folded
    }
    if (lkT60Gt)
        lkT60_waitTurnEnd(current.angle.y, shape_angle.y, (f32)mNormalSpeed);
    if (m35D8 > -29.0f) {
        mFrameCtrlUnder[0].setRate(1.0f);
        // HD: HIO folded

    } else {
        if (mFrameCtrlUnder[0].getRate() > 0.0f && mProcVar6 == 0) {
            mProcVar6 = 1;
            if (Link07::underHeap(this, 0).mIdx == 0x95 /* m_anm_heap_under[0].mIdx == GRABWAIT */) {
                seStartMapInfo(Link07::JA_SE_LK_BARREL_PUT_ON);
            }
        }
        mFrameCtrlUnder[0].setRate(0.0f);
    }
    if (checkNextMode(0)) {
        if (lkT60Gt) {
            if (const LkT60WaitTurn* ta = lkT60_atnMoveTurnCatchUp(gabi::ea(&mCurProc), (s32)mCurProc, current.angle.y,
                                                                           shape_angle.y, (f32)mNormalSpeed)) {
                /* true60 (d_a_player_waitturn_t60.h): the entered ATN_MOVE's body is held on the frame's
                 * later steps: this step turns the whole frame's share from the frame's start at dt 1, then sets the init's
                 * blend again from A's state (direction, max speed, m3598; the band test at the frame end) */
                f32 previousDt = t60_set_dt(1.0f);
                current.angle.y = ta->angle;
                shape_angle.y = ta->shape;
                mNormalSpeed = ta->speed;
                mDirection = ta->dir;
                mMaxNormalSpeed = ta->maxSpeed;
                if (lkT60GtAtn) {
                    setSpeedAndAngleAtn();
                } else {
                    setSpeedAndAngleNormal(0xBB8);
                }
                mMaxNormalSpeed = kLkT60AtnMaxNormalSpeed;
                m3598 = ta->m3598;
                u32 previousTick30 = lkT60_frameEndBegin();
                setBlendAtnMoveAnime(2.4f);
                lkT60_frameEndEnd(previousTick30);
                t60_set_dt(previousDt);
            } else if (const LkT60WaitTurn* t = lkT60_moveTurnCatchUp(gabi::ea(&mCurProc), (s32)mCurProc, current.angle.y,
                                                              shape_angle.y, (f32)mNormalSpeed)) {
                /* true60 (as procWait): the frame's later steps are held: this step turns the whole
                 * frame's share from the frame's start at dt 1, and MOVE's blend is set from it */
                f32 previousDt = t60_set_dt(1.0f);
                current.angle.y = t->angle;
                shape_angle.y = t->shape;
                mNormalSpeed = t->speed;
                if (lkT60GtAtn) {
                    setSpeedAndAngleAtn();
                } else {
                    setSpeedAndAngleNormal(0xBB8);
                }
                if (current.angle.y != t->angle1 || shape_angle.y != t->shape1 || (f32)mNormalSpeed != t->speed1)
                    setBlendMoveAnime(-1.0f); /* the init's blend from the frame's turn; no new morf */
                t60_set_dt(previousDt);
            }
        }
        if (LK_checkGrabAnime()) {
            lk_setUpperRatio(m_pbCalc[1], 1.0f);
        }
    } else if (shape_angle.y != lk07_frameStartAngle(m34DE, gabi::ea(&m34DE)) && !LK_checkAttentionLock()) {
        /* true60: the turn so far in this 30 Hz frame (m34DE at N = 1) */
        f32 morf = (noResetFlg1() & 0x800000) ? -1.0f : 2.4f;
        // HD: HIO folded

        setBlendMoveAnime(morf);
        lk_setUpperRatio(m_pbCalc[1], 1.0f);
        s16 d = (s16)(shape_angle.y - lk07_frameStartAngle(m34DE, gabi::ea(&m34DE)));
        setNoResetFlg1(noResetFlg1() | 0x800000);
        m35A0 = (f32)d * 0.005f;
    } else if (noResetFlg1() & 0x800000) {
        if (checkGrabSpecialHeavyState()) {
            setSingleMoveAnime(Link07::ANM_GRABWAITB, 1.2f, 0.0f, -1, 3.0f);
        } else {
            setSingleMoveAnime(Link07::ANM_GRABWAIT, 1.0f, 0.0f, -1, 3.0f);
        }
        lk_setUpperRatio(m_pbCalc[1], 0.0f);
        m35A0 = 0.0f;
        setNoResetFlg1(noResetFlg1() & ~0x800000u);
    }
    return TRUE;
}

/* 0242E9D4 */
BOOL daPy_lk_c::procGrabHeavyWait() {
    if (mActorKeepGrab.mActor == nullptr) {
        resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
        return checkNextMode(0);
    }
    if (!LK_checkAttentionLock() && mStickDistance > 0.05f) {
        cLib_addCalcAngleS(&shape_angle.y, mMoveTargetAngleY, 0x28, 0x12C, 0x28);
        // HD: HIO folded

        s16 sy = shape_angle.y;
        s16 d = (s16)(sy - current.angle.y);
        f32 r = (f32)d / 300.0f;
        current.angle.y = sy;
        m35A0 = r;
        f32 morf = (noResetFlg1() & 0x800000) ? -1.0f : 2.4f;
        setBlendMoveAnime(morf);
        lk_setUpperRatio(m_pbCalc[1], 1.0f);
        setNoResetFlg1(noResetFlg1() | 0x800000);
    } else {
        m35A0 = 0.0f;
        if (noResetFlg1() & 0x800000) {
            setSingleMoveAnime(Link07::ANM_GRABWAITB, 1.2f, 0.0f, -1, 3.0f);
            lk_setUpperRatio(m_pbCalc[1], 0.0f);
            setNoResetFlg1(noResetFlg1() & ~0x800000u);
        }
    }
    if (mActorKeepGrab.mActor == nullptr) {
        checkNextMode(0);
    } else {
        checkNextActionGrab();
    }
    return TRUE;
}

/* 0242EC50 */
BOOL daPy_lk_c::procGrabRebound() {
    fopAc_ac_c* grab = mActorKeepGrab.mActor;
    if (grab == nullptr) {
        resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
        return checkNextMode(0);
    }
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        initGrabNextMode();
    } else if (mFrameCtrlUnder[0].getFrame() > 6.0f && (grab->actor_status & fopAcStts_UNK10000_e)) {
        initGrabNextMode();
    }
    return TRUE;
}

/* ---- swim ---- */
#define mAcchGndPoly gabi::ea(static_cast<cBgS_PolyInfo*>(&mAcch.m_gnd))
static inline BOOL dBgS_ChkPolySafe_l(u32 poly) {
    return gabi::call<BOOL>(0x02008254, dComIfG_Bgsp(), poly);
} /* cBgS::ChkPolySafe */
/* play + 0x5BB7: dComIfGp_setDoStatus */
static inline void dComIfGp_setDoStatus_l(u8 s) { Link07::gameInfo()->play.mDoStatus = s; }

/* 0242ECFC */
void daPy_lk_c::setSpeedAndAngleSwim() {
    f32 speedTarget;
    BOOL backward = FALSE;
    if (mCurProc != Link07::daPyProc_SWIM_UP_e) {
        if (!LK_checkAttentionLock()) {
            s16 old = shape_angle.y;
            bool lkT60Snap = false; /* true60 (backward addendum): the turn-around snaps, no ease */
            if (mStickDistance > 0.05f) {
                if (getDirectionFromShapeAngle() == Link07::DIR_BACKWARD) {
                    Link07::swimTail(this, 0).onEnd();
                    Link07::swimTail(this, 1).onEnd();
                    shape_angle.y = mMoveTargetAngleY;
                    current.angle.y = shape_angle.y;
                    lkT60Snap = !lkT60_swimBackSnapNegctrl();
                } else {
                    cLib_addCalcAngleS(&shape_angle.y, mMoveTargetAngleY, 0x11, 0x1388, 0x4B0);
                    // HD: HIO folded
                }
                /* true60 (d_a_player_movecos_t60.h): on the first step the cosine of the frame's whole turn */
                /* (backward addendum) a snapped turn-around takes its own angle: the frame's turn is the snap */
                speedTarget = gabi::fmuls_ppc(gabi::fmuls_ppc(3.0f, mStickDistance),
                                              cM_scos((s16)((lkT60Snap ? (s16)shape_angle.y
                                                                       : lkT60_moveCosAngle(old, shape_angle.y, mMoveTargetAngleY,
                                                                                            0x1388, 0x4B0, 0x11)) - old)));
            } else {
                speedTarget = 0.0f;
            }
            /* true60 (d_a_player_heading_t60.h): the frame's whole turn of the heading (first step) */
            const bool lkT60Sh = lkT60_headingNoteStep() && !lkT60_swimHeadingNegctrl();
            const s16 lkT60H0 = lkT60Sh ? (s16)current.angle.y : (s16)0;
            const s16 lkT60Shape = lkT60Sh && mStickDistance > 0.05f && shape_angle.y != mMoveTargetAngleY
                                       ? lkT60_moveCosAngle(old, shape_angle.y, mMoveTargetAngleY, 0x1388, 0x4B0, 0x11)
                                       : (s16)shape_angle.y;
            const s16 lkSuC0 = lkT60_swimUpTurnStep() ? (s16)current.angle.y : (s16)0; /* true60 */
            cLib_addCalcAngleS(&current.angle.y, shape_angle.y, 2, 0x2000, 0x1000);
            if (lkT60_swimUpTurnStep()) { /* true60 (d_a_player_swimupturn_t60.h): the frame's whole turns */
                const s16 lkSuShape = mStickDistance > 0.05f && shape_angle.y != mMoveTargetAngleY
                                          ? lkT60_moveCosAngle(old, shape_angle.y, mMoveTargetAngleY, 0x1388, 0x4B0, 0x11)
                                          : (s16)shape_angle.y;
                lkT60_swimUpTurnNote(old, lkSuShape, lkSuC0, lkT60_moveCosAngle(lkSuC0, current.angle.y, lkSuShape, 0x2000, 0x1000, 2));
            }
            if (lkT60Sh)
                lkT60_headingNote(lkT60H0, lkT60_moveCosAngle(lkT60H0, current.angle.y, lkT60Shape, 0x2000, 0x1000, 2));
            mMaxNormalSpeed = 18.0f;
        } else {
            setShapeAngleToAtnActor();
            if (mStickDistance > 0.05f) {
                s16 old = current.angle.y;
                if (getDirectionFromCurrentAngle() == Link07::DIR_BACKWARD) {
                    Link07::swimTail(this, 0).onEnd();
                    Link07::swimTail(this, 1).onEnd();
                    speedTarget = 0.0f;
                    backward = TRUE;
                } else {
                    cLib_addCalcAngleS(&current.angle.y, mMoveTargetAngleY, 0x11, 0x1388, 0x4B0);
                    if (lkT60_headingNoteStep() && !lkT60_swimHeadingNegctrl()) /* true60 */
                        lkT60_headingNote(old, lkT60_moveCosAngle(old, current.angle.y, mMoveTargetAngleY, 0x1388, 0x4B0, 0x11));
                    /* true60 (d_a_player_movecos_t60.h): on the first step the frame's whole turn */
                    speedTarget = gabi::fmuls_ppc(gabi::fmuls_ppc(3.0f, mStickDistance),
                                                  cM_scos((s16)(lkT60_moveCosAngle(old, current.angle.y, mMoveTargetAngleY,
                                                                                   0x1388, 0x4B0, 0x11) - old)));
                }
            } else {
                speedTarget = 0.0f;
            }
            f32 c = cM_scos((s16)(current.angle.y - shape_angle.y));
            mMaxNormalSpeed = gabi::fmuls_ppc(18.0f, gabi::fmadds(gabi::fadds_ppc(c, 1.0f), 0.25f, 0.5f));
        }
    } else {
        speedTarget = 0.0f;
        mMaxNormalSpeed = 18.0f;
    }
    setNormalSpeedF(speedTarget, 0.02f, 2.0f, 0.5f);
    if (backward && mNormalSpeed < 5.0f) {
        current.angle.y = mMoveTargetAngleY;
        mNormalSpeed = 0.0f;
    }
    if (dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_UNK10_e)) {
        mNormalSpeed = 0.0f;
    }
}

/* 0242F180 */
BOOL daPy_lk_c::checkNextModeSwim() {
    u32 entry = mpAttnEntryA;
    if (entry != 0 && gabi::at<Link07::AttentionEntry>(entry)->mType == 7 /* fopAc_Attn_TYPE_SHIP_e */) {
        dComIfGp_setDoStatus_l(Link07::dActStts_GET_IN_SHIP_e);
        if (mItemTrigger & 1 /* doTrigger() */) {
            return procShipReady_init();
        }
    }
    if (setTalkStatus() && Link07::tail(this).mSwimTalkBlocked == 0 /* HD */ && (mItemTrigger & 1)) {
        return Link07_orderTalkEvent(this, mpAttnActorA.get());
    }
    return FALSE;
}

/* 0242F254 */
BOOL daPy_lk_c::changeSwimOutProc() {
    u32 pla;
    if (mAcch.GetGroundH() != -1000000000.0f && dBgS_ChkPolySafe_l(mAcchGndPoly)) {
        pla = dBgS_GetTriPla_l(mAcchGndPoly);
    } else {
        pla = 0;
    }
    if (checkSwimFallCheck()) {
        if (mCurProc == Link07::daPyProc_SWIM_MOVE_e && mDirection != 0) {
            current.pos.y = current.pos.y + m35C4;
        }
        swimOutAfter(1);
        return procFall_init(1, 6.0f);
        // HD: HIO folded
    }
    if (!(mNoResetFlg0 & 0x80) ||
        (pla != 0 && !(gabi::at<cM3dGPla>(pla)->mNormal.y < 0.5f) /* cBgW_CheckBGround */ &&
         mWaterY - mAcch.GetGroundH() < 85.0f)) {
        f32 y = mWaterY;
        current.pos.y = y;
        if (mCurProc == Link07::daPyProc_SWIM_MOVE_e && mDirection != 0) {
            current.pos.y = y + m35C4;
        }
        swimOutAfter(1);
        return checkNextMode(0);
    }
    if (Link07::gameInfo()->play.mAirMeter <= 0 /* dComIfGp_getItemTimeCount() */ &&
        startRestartRoom(5, 0xC9, -1.0f, 0)) {
        LK_voiceStart(0x21);
        setNoResetFlg1(noResetFlg1() | 0x40000000);
        mFrameCtrlUnder[0].setRate(0.0f);
    }
    return FALSE;
}

/* 0242F45C */
BOOL daPy_lk_c::procSwimUp() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    setSpeedAndAngleSwim();
    if (!changeSwimOutProc()) {
        if (lkT60_endRate(&frameCtrl) < 0.01f) {
            procSwimWait_init(0);
        } else if (frameCtrl.getFrame() > 19.0f) {
            if (mStickDistance > 0.05f) {
                procSwimMove_init(0);
            }
        } else if (lkT60_pass(&frameCtrl, 4.0f)) {
            LK_voiceStart(0x1A);
            seStartOnlyReverb(Link07::JA_SE_LK_WALK_IN_WATER);
            seStartOnlyReverb(Link07::JA_SE_LK_SWIM);
        } else {
            current.pos.y = mWaterY;
            m35C4 = 0.0f;
            // HD: HIO folded
        }
    }
    setSwimTimerStartStop();
    return TRUE;
}

/* 0242F590 */
BOOL daPy_lk_c::procSwimWait() {
    /* true60 (d_a_player_waitturn_t60.h): the frame's start / turn for SWIM_MOVE's catch-up below */
    const bool lkT60St = lkT60_waitTurnStep() && !lkT60_swimTurnNegctrl();
    if (lkT60St)
        lkT60_waitTurnBegin(current.angle.y, shape_angle.y, (f32)mNormalSpeed);
    /* true60: the wait animation's frame-end frame, before the body sets its next rate below */
    const f32 lkT60WaitEnd = lkT60St && !lkT60_swimEntryFrameNegctrl() ? lkT60_endFrame(&mFrameCtrlUnder[0]) : 0.0f;
    setSpeedAndAngleSwim();
    if (lkT60St)
        lkT60_waitTurnEnd(current.angle.y, shape_angle.y, (f32)mNormalSpeed);
    /* true60 (the per-step chance rule and the 30 Hz visual-motion rule): the bob's phase step draws once a frame and the bob (m35C4, the
     * model's height offset: visual) stays on the 30 Hz grid: phase and draw on the frame's step, the offset held */
    if (lk07_perFrame()) {
        f32 r = cM_rndF(0.3f);
        s16 step = (s16)gabi::ftoi(gabi::fmuls_ppc(2330.0f, gabi::fadds_ppc(r, 0.85f)));
        mProcVar2 = (s16)(mProcVar2 + step);
    }
    /* true60 (d_a_player_swimbob_t60.h): the earlier steps draw k / N of the frame's mean phase step */
    m35C4 = gabi::fmadds(5.0f, cM_ssin(lkT60_swimBobPhase(mProcVar2)), 1.0f);
    if (changeSwimOutProc()) {
        return TRUE;
    }
    if (!(mNoResetFlg0 & 0x100)) {
        if (changeSwimUpProc()) {
            return TRUE;
        }
    } else {
        current.pos.y = mWaterY;
    }
    if (checkNextModeSwim()) {
        return TRUE;
    }
    if (dComIfGp_checkPlayerStatus0_l(0x10)) {
        fopAc_ac_c* partner = Link07_getTalkPartner(this);
        if (partner != nullptr) {
            s16 target = cLib_targetAngleY(&current.pos, &partner->eyePos);
            cLib_addCalcAngleS(&shape_angle.y, target, 4, 0x1000, 0x200);
            current.angle.y = shape_angle.y;
        }
    }
    f32 rate = getSwimTimerRate();
    mFrameCtrlUnder[0].setRate(gabi::fmadds(rate, 2.5f, 0.5f));
    if (mStickDistance > 0.05f) {
        /* true60 (d_a_player_anm_t60.h): setSwimMoveAnime starts the stroke from the wait
         * animation's frame; A's init reads it after the frame's whole play (animeUpdate runs before the dispatch), the
         * first step after its dt share: the wait animation's frame-end frame for the init (it replaces the animation),
         * projected with the frame's rate (taken above, before the body's setRate for the next frame) */
        if (lkT60St && !lkT60_swimEntryFrameNegctrl())
            mFrameCtrlUnder[0].setFrame(lkT60WaitEnd);
        if (lkT60_swimBobExitAdvance()) { /* true60 (d_a_player_swimbob_t60.h): the frame's bob step */
            f32 r = cM_rndF(0.3f);
            s16 step = (s16)gabi::ftoi(gabi::fmuls_ppc(2330.0f, gabi::fadds_ppc(r, 0.85f)));
            mProcVar2 = (s16)(mProcVar2 + step);
        }
        procSwimMove_init(1);
        if (lkT60St) {
            if (const LkT60WaitTurn* t = lkT60_swimTurnCatchUp(gabi::ea(&mCurProc), (s32)mCurProc, current.angle.y,
                                                               shape_angle.y, (f32)mNormalSpeed)) {
                /* true60 (d_a_player_waitturn_t60.h): SWIM_MOVE entered on the frame's first step: the
                 * frame's whole turn from its start at dt 1, then the init's animation rate from the turned speed */
                const f32 initRate = mFrameCtrlUnder[0].getRate();
                f32 previousDt = t60_set_dt(1.0f);
                current.angle.y = t->angle;
                shape_angle.y = t->shape;
                mNormalSpeed = t->speed;
                setSpeedAndAngleSwim();
                t60_set_dt(previousDt);
                f32 r = 0.6f + (0.5f * std::fabs((f32)mNormalSpeed)) / mMaxNormalSpeed; /* setSwimMoveAnime's rate */
                const f32 rate = gabi::fmadds(getSwimTimerRate(), 1.0f, r);
                mFrameCtrlUnder[0].setRate(rate);
                if (mFrameCtrlUpper[0].getRate() == initRate)
                    mFrameCtrlUpper[0].setRate(rate);
            }
        }
    }
    setSwimTimerStartStop();
    return TRUE;
}

/* 0242F70C */
BOOL daPy_lk_c::procSwimMove() {
    /* true60 (stop addendum, d_a_player_waitturn_t60.h): the stroke's frame-end frame, before the
     * body sets its next rate below (the frame's first step only) */
    const bool lkT60Stop = lkT60_waitTurnStep() && !lkT60_swimStopFrameNegctrl();
    const f32 lkT60MoveEnd = lkT60Stop ? lkT60_endFrame(&mFrameCtrlUnder[0]) : 0.0f;
    bool lkT60NewAnm = false;
    setSpeedAndAngleSwim();
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    s32 direction;
    if (LK_checkAttentionLock() && mStickDistance > 0.05f) {
        direction = getDirectionFromShapeAngle();
    } else {
        direction = 0; /* DIR_FORWARD */
    }
    if ((u32)mDirection != (u32)direction) {
        f32 old = m35C4;
        mDirection = (u8)direction;
        s32 anm;
        f32 off;
        if ((u8)direction == 0) {
            anm = 0x83; /* ANM_SWIMING */
            off = 0.0f;
            // HD: HIO folded

        } else {
            off = -80.0f;
            if (mDirection == Link07::DIR_LEFT) {
                anm = 0xB; /* ANM_ATNDLS */
            } else if (mDirection == Link07::DIR_RIGHT) {
                anm = 0xC; /* ANM_ATNDRS */
            } else {
                anm = 0xE; /* ANM_ATNWB */
            }
        }
        m35C4 = off;
        Link07::TransformInfo* info = gabi::at<Link07::OldFrameData>(m_old_fdata)->mpOldFrameTransInfo.get();
        info->mTranslate.y = info->mTranslate.y - (off - old);
        setSwimMoveAnime(anm);
        lkT60NewAnm = true; /* true60: a new stroke animation this call (its own frame for the init) */
        if (mDirection != 0) {
            setTextureAnime(3, 0);
            mModeFlg = (mModeFlg | 0x100) & ~0x400u;
            mpSeAnmFrameCtrl = 0;
        } else {
            mModeFlg = (mModeFlg & ~0x100u) | 0x400;
        }
    } else {
        f32 base = 0.6f + (0.5f * std::fabs((f32)mNormalSpeed)) / mMaxNormalSpeed;
        // HD: HIO folded

        f32 rate = getSwimTimerRate();
        frameCtrl.setRate(gabi::fmadds(rate, 1.0f, base));
    }
    if (mDirection == Link07::DIR_BACKWARD) {
        frameCtrl.setRate(frameCtrl.getRate() * 0.5f);
    }
    if (changeSwimOutProc()) {
        return TRUE;
    }
    if (!(mNoResetFlg0 & 0x100)) {
        if (changeSwimUpProc()) {
            return TRUE;
        }
    } else {
        current.pos.y = mWaterY;
        setSwimTail();
    }
    if (checkNextModeSwim()) {
        return TRUE;
    }
    if (changeFrontWallTypeProc()) {
        swimOutAfter(1);
        return TRUE;
    }
    if (!(mStickDistance > 0.05f)) {
        /* true60 (stop addendum): the init reads the stroke's phase as A's after the frame's play */
        if (lkT60Stop && !lkT60NewAnm)
            frameCtrl.setFrame(lkT60MoveEnd);
        procSwimWait_init(1);
    } else if ((mDirection == 0 && lkT60_pass(&frameCtrl, 20.0f)) ||
               (mDirection != 0 && lkT60_pass(&frameCtrl, 0.0f))) {
        seStartOnlyReverb(Link07::JA_SE_LK_SWIM);
    }
    setSwimTimerStartStop();
    return TRUE;
}

/* ---- battle ---- */
enum : u32 {
    LK_getItemAnimeResource = 0x023DDEEC, /* unnamed by the matcher */
};
#define LK_mAcchChkGroundHit()                                                                                         \
    (mAcch.m_flags & dBgS_Acch::GROUND_HIT) /* mAcch.ChkGroundHit() (m_flags, dBgS_Acch + 0x28) */
/* checkNormalSwordEquip(): the selected sword (save + 0x2E) is the normal sword or the mini game type (play + 0x5CEA)
 * is 2 */
static inline BOOL lk_checkNormalSwordEquip() {
    return dComIfGs_info()->mSavedata.mPlayer.mPlayerStatusA.mSelectEquip[0] == 0x38 ||
           Link07::gameInfo()->play.mMiniGameType == 2;
}
/* mSwordAnim (mDoExt_bckAnm, +0x4444).changeBckOnly(getItemAnimeResource(idx)) */
static inline void lk_swordAnim_changeBckOnly(daPy_lk_c* t, u32 idx) {
    u32 res = t->getItemAnimeResource(idx);
    Link07_changeSwordBck(gabi::ea(t) + 0x4444, res);
}
/* dComIfGp_getVibration().StartShock(6, -0x21, cXyz(0.0f, 1.0f, 0.0f)) */
static inline void lk_startShockUp() {
    gabi::Local<cXyz> up;
    u32 v = gabi::ea(dComIfGp_getVibration());
    up->x = 0.0f;
    up->y = 1.0f;
    up->z = 0.0f;
    Link07_startShock(v, 6, -0x21, up.get());
}
/* play + 0x5CD8: dComIfGp_setPlayerStatus0(0, flag) */
static inline void dComIfGp_onPlayerStatus0_l(u32 flag) {
    be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][0];
    status = status | flag;
}
/* cXyz assignment through integer registers (GHS struct copy) */
static inline void lk_xyz_copy(cXyz* dst, const cXyz* src) { *dst = *src; }
/* HD inline anm setFrame (mpCutfBpk / mpCutfBtk): frame (+4), the animation's frame (through the pointer
 * at +ptrOff) and a functor at +fnOff ({f32 result, f32 a, f32 b, ?, fn, arg}) re-evaluated, then
 * 027DF40C(&functor) (as d_a_dr2) */
static inline void anm_setFrame_hd(u32 a, f32 frame, u32 ptrOff, u32 fnOff) {
    u32 fp = gabi::load<u32>(a + ptrOff);
    gabi::store<f32>(a + 4, frame);
    gabi::store<f32>(fp, frame);
    u32 fn = gabi::load<u32>(a + fnOff);
    u32 target = gabi::load<u32>(fn + 0x10);
    f32 p3 = gabi::load<f32>(fn + 8);
    f32 p2 = gabi::load<f32>(fn + 4);
    u32 arg = gabi::load<u32>(fn + 0x14);
    f32 res = gabi::call_ptr<f32>(target, arg, frame, p2, p3);
    gabi::store<f32>(fn, res);
    Link07_updateFrameFunctor(a + fnOff);
}
#define LK_cutfBpk (gabi::ea(this) + 0x4980) /* HD brkAnm (GameCube mpCutfBpk) [?] */
#define LK_cutfBtk (gabi::ea(this) + 0x49F4) /* HD btkAnm (GameCube mpCutfBtk) [?] */
template <class Animation> static void setCutFrame(Animation* animation, f32 frame) {
    Link07::FrameAnimation* data = animation->mpAnimation.get();
    animation->mFrame = frame;
    data->mFrame = frame;
    Link07::FrameFunctor* functor = animation->mpFunctor.get();
    u32 target = functor->mFunction;
    f32 end = functor->mEnd;
    f32 start = functor->mStart;
    u32 argument = functor->mArgument;
    f32 result = gabi::call_ptr<f32>(target, argument, frame, start, end);
    functor->mResult = result;
    Link07_updateFrameFunctor(gabi::ea(&animation->mpFunctor));
}
static inline void lk_cutf_setFrame(u32 self, f32 frame) {
    Link07::PlayerCutWork* player = gabi::at<Link07::PlayerCutWork>(self);
    setCutFrame(&player->mCutfBpk, frame);
    setCutFrame(&player->mCutfBtk, frame);
}
/* J3DAnmBase::getFrameMax (HD: virtual, vtable at +4, slot 0x14) */
static inline s32 anm_getFrameMax(u32 anm) {
    return gabi::call_ptr<s32>(gabi::load<u32>(gabi::load<u32>(anm + 4) + 0x14), anm);
}

/* 0242FA80 */
BOOL daPy_lk_c::procBtJumpCut_init(cXyz* pos) {
    commonProcInit(Link07::daPyProc_BT_JUMP_CUT_e);
    setSingleMoveAnime(Link07::ANM_MJMPC, 0.6f, 1.0f, 8, 0.0f);
    // HD: HIO folded

    if (lk_checkNormalSwordEquip()) {
        lk_swordAnim_changeBckOnly(this, 0xC4 /* MJMPCA */);
    } else {
        lk_swordAnim_changeBckOnly(this, 0xC5 /* MJMPCMS */);
    }
    m35EC = 1.0f;
    mNormalSpeed = 0.0f;
    gravity = 0.0f;
    speed.y = 0.0f;
    lk_xyz_copy(&m370C, pos);
    mProcVar6 = 0;
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_UNK2_e | Link07::daPyStts0_UNK400_e);
    LK_voiceStart(1);
    setBlurPosResource(0x27A /* _BTJUMPCUT_POS */);
    setExtraFinishCutAtParam(5 /* CUT_TYPE_BT_JUMPCUT */);
    lk_startShockUp();
    return TRUE;
}

/* 0242FCA0 */
BOOL daPy_lk_c::procBtJump() {
    if (mProcVar6 == 0) {
        if (!(mFrameCtrlUnder[0].getFrame() < 0.0f)) {
            // HD: HIO folded

            mNormalSpeed = m35A4;
            speed.y = m35A0;
            mProcVar6 = 1;
        }
    } else {
        if (LK_mAcchChkGroundHit()) {
            return changeLandProc(2.0f);
        }
        if (mProcVar6 == 1) {
            if (lkT60_countStep()) { /* true60 (the 30 Hz timer rule; first-step AI-timer for Link): the rise's frame count, first step */
                mProcVar0 = mProcVar0 + 1;
            }
            if (speed.y < -gravity) {
                return procBtJumpCut_init(&m370C);
            }
        } else {
            s16 a = cM_atan2s(mNormalSpeed, -speed.y);
            m34F2 = (s16)gabi::ftoi(-3500.0f * cM_ssin(a * 2));
            setFallVoice();
        }
    }
    return TRUE;
}

/* 0242FDD0 */
BOOL daPy_lk_c::procBtJumpCut() {
    m35EC = mFrameCtrlUnder[0].getFrame();
    if (speed.y < 0.0f) {
        s16 a = cM_atan2s(mNormalSpeed, -speed.y);
        m34F2 = (s16)gabi::ftoi(-3500.0f * cM_ssin(a * 2));
    }
    f32 frame = mFrameCtrlUnder[0].getFrame();
    if (!(frame < 2.5f) && frame < 6.5f) {
        setResetFlg0(resetFlg0() | 2);
        if (!(mNoResetFlg0 & daPy_py_c::daPyFlg0_CUT_AT_FLG)) {
            setResetFlg0(resetFlg0() | 1);
            seStartSwordCut(Link07::JA_SE_LK_SW_KAZEKIRI_S);
        }
    }
    if (LK_mAcchChkGroundHit()) {
        return changeLandProc(2.0f);
    }
    if (mProcVar6 == 0) {
        if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
            mNormalSpeed = 12.5f;
            gravity = -3.75f;
            mProcVar6 = 1;
            speed.y = 32.5f;
        }
    } else if (mProcVar6 == 1 && speed.y < -gravity) {
        mProcVar6 = 2;
        setSingleMoveAnime(Link07::ANM_JMPEDS, 0.0f, 0.0f, -1, 10.0f);
        mModeFlg = mModeFlg & ~0x400u;
        setTextureAnime(0x37, 0);
        resetSeAnime();
    }
    setFallVoice();
    return TRUE;
}

/* 0242FFD8 */
BOOL daPy_lk_c::procBtSlide() {
    f32 r = (f32)LKT60_CHASE(1, &mNormalSpeed, 0.0f, &mCurProc, cLib_addCalc_l(&mNormalSpeed, 0.0f, 0.5f, 6.25f, 2.5f)); /* true60: frame-exact */
    // HD: HIO folded

    if (!(r > 0.001f)) {
        checkNextMode(0);
    }
    if (mNormalSpeed < 2.5f) {
        resetFootEffect();
    }
    return TRUE;
}

/* 02430078 */
BOOL daPy_lk_c::procBtRollCut_init(cXyz* pos) {
    commonProcInit(Link07::daPyProc_BT_ROLL_CUT_e);
    s16 d = (s16)(current.angle.y - shape_angle.y);
    if (d > 0) {
        m34EC = 1;
        mProcVar6 = 1;
        setBlurPosResource(0x27B /* _BTROTATECUTL_POS */);
        setSingleMoveAnime(Link07::ANM_MROLLLC, 0.5f, 3.0f, 6, 0.0f);
    } else {
        m34EC = -1;
        mProcVar6 = -1;
        setBlurPosResource(0x27C /* _BTROTATECUTR_POS */);
        setSingleMoveAnime(Link07::ANM_MROLLRC, 0.5f, 3.0f, 6, 0.0f);
    }
    if (lk_checkNormalSwordEquip()) {
        lk_swordAnim_changeBckOnly(this, 0xC7 /* MROLLCA */);
    } else {
        lk_swordAnim_changeBckOnly(this, 0xC8 /* MROLLCMS */);
    }
    m35EC = 3.0f;
    lk_xyz_copy(&m370C, pos);
    mNormalSpeed = 20.0f;
    gravity = -4.0f;
    mProcVar2 = 0;
    speed.y = 40.0f;
    LK_voiceStart(1);
    setExtraFinishCutAtParam(0xF /* CUT_TYPE_BT_ROLLCUT */);
    mNoResetFlg0 = mNoResetFlg0 & ~0x40000u; /* daPyFlg0_NO_FALL_VOICE */
    setResetFlg0(resetFlg0() | 3);
    seStartSwordCut(Link07::JA_SE_LK_SW_KAZEKIRI_S);
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_UNK2_e | Link07::daPyStts0_UNK400_e);
    lk_startShockUp();
    return TRUE;
}

/* 024302C0 */
BOOL daPy_lk_c::procBtRoll() {
    s16 old = mProcVar2;
    cLib_addCalcAngleS(&mProcVar2, 0, 5, 0x6A4, 0x1E);
    // HD: HIO folded

    s16 d = (s16)(old - mProcVar2);
    if (old > 0) {
        current.angle.y = (s16)(mProcVar3 + 0x4000);
    } else {
        current.angle.y = (s16)(mProcVar3 - 0x4000);
    }
    gabi::Local<cXyz> center; /* sp+0x08 */
    f32 r = m35A0;
    center->x = gabi::fnmsubs(r, cM_ssin(mProcVar3), current.pos.x);
    center->y = current.pos.y;
    center->z = gabi::fnmsubs(r, cM_scos(mProcVar3), current.pos.z);
    mProcVar3 = (s16)(mProcVar3 + d);
    current.pos.x = gabi::fmadds(r, cM_ssin(mProcVar3), center->x);
    current.pos.z = gabi::fmadds(r, cM_scos(mProcVar3), center->z);
    shape_angle.y = (s16)(mProcVar3 + 0x8000);
    /* true60 (the per-step movement rule): the roll's turn this step is dt of a frame's: the foot effect ends when the
     * frame rate (d / dt) drops below the chase's minimum step */
    if (t60::dt() == 1.0f ? std::abs((s32)d) < 0x1E : (f32)std::abs((s32)d) < 30.0f * (f32)t60::dt()) {
        resetFootEffect();
    }
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    if (lkT60_endRate(&frameCtrl) < 0.01f) {
        procBtRollCut_init(center);
    } else if (lkT60_pass(&frameCtrl, 10.0f)) {
        endFlameDamageEmitter();
    }
    return TRUE;
}

/* 024304C8 */
BOOL daPy_lk_c::procBtRollCut() {
    m35EC = mFrameCtrlUnder[0].getFrame();
    s16 target = cLib_targetAngleY(&current.pos, &m370C);
    cLib_addCalcAngleS(&shape_angle.y, target, 5, 0x5E8, 0x13C);
    current.angle.y = (s16)(shape_angle.y + mProcVar6 * 0x4000);
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        /* true60 (the 30 Hz timer rule): the two one-frame phases after the cut (the blade's AT one frame longer, then
         * the fall pose) advance on the frame's step, so the AT flag is up on the frame's tick30 step */
        if (!lk07_perFrame()) {
        } else if (mProcVar2 == 0) {
            mProcVar2 = 1;
            setResetFlg0(resetFlg0() | 2);
        } else if (mProcVar2 == 1) {
            setSingleMoveAnime(Link07::ANM_JMPEDS, 0.0f, 0.0f, -1, 15.0f);
            mModeFlg = mModeFlg & ~0x400u;
            setTextureAnime(0x37, 0);
            resetSeAnime();
            mProcVar2 = 2;
        }
        if (mProcVar2 > 1) {
            s32 dir = mProcVar6;
            if ((dir > 0 && m34EC < 0) || (dir < 0 && m34EC > 0)) {
                cLib_addCalcAngleS(&m34EC, (s16)-dir, 4, 0x1800, 0x200);
            } else {
                m34EC = (s16)(m34EC + lk07_share(s_lk07BtSpin, dir * 0x1800)); /* true60 (the per-step smoothing rule): per frame */
            }
        }
        if (LK_mAcchChkGroundHit()) {
            s16 a = (s16)(shape_angle.y + m34EC);
            current.angle.y = a;
            shape_angle.y = a;
            return changeLandProc(1.3f);
        }
    } else {
        setResetFlg0(resetFlg0() | 2);
    }
    if (speed.y < -gravity) {
        gravity = -3.5f;
    }
    setFallVoice();
    return TRUE;
}

/* 024306C8 */
BOOL daPy_lk_c::procBtVerticalJumpCut_init() {
    commonProcInit(Link07::daPyProc_BT_VERTICAL_JUMP_CUT_e);
    setSingleMoveAnime(Link07::ANM_MSTEPOVERA, 1.5f, 4.0f, 0x13, 8.0f);
    lk_cutf_setFrame(gabi::ea(this), 0.0f);
    gravity = -7.0f;
    setExtraFinishCutAtParam(0x10 /* CUT_TYPE_BT_VERTICALJUMPCUT */);
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_UNK2_e | Link07::daPyStts0_UNK400_e);
    return TRUE;
}

/* 024307E4 */
BOOL daPy_lk_c::procBtVerticalJump() {
    setFallVoice();
    if (LK_mAcchChkGroundHit()) {
        changeLandProc(1.3f);
    } else if (speed.y < -(gravity + gravity)) {
        procBtVerticalJumpCut_init();
    }
    return TRUE;
}

/* 02430858 */
BOOL daPy_lk_c::procBtVerticalJumpLand_init() {
    f32 h = mFallStartY - current.pos.y;
    if (Link07::gameInfo()->play.mEvtCtrl.mMode == 0 /* !dComIfGp_event_runCheck() */) {
        if (!(h < 6000.0f)) {
            // HD: HIO folded

            setDamagePoint(-2.0f);
        } else if (!(h < 2000.0f)) {
            setDamagePoint(-1.0f);
        }
    }
    commonProcInit(Link07::daPyProc_BT_VERTICAL_JUMP_LAND_e);
    setSingleMoveAnime(Link07::ANM_MSTEPOVERLAND, 1.0f, 2.0f, 0x11, 0.0f);
    lk_startShockUp();
    if (!(mNoResetFlg0 & 0x10000000)) {
        seStartOnlyReverb(Link07::JA_SE_LK_JUMP_ATTACK);
    }
    return TRUE;
}

/* 02430988 */
BOOL daPy_lk_c::procBtVerticalJumpCut() {
    setFallVoice();
    f32 frame = mFrameCtrlUnder[0].getFrame() - 9.0f;
    if (frame < 0.0f) {
        frame = 0.0f;
    } else if (!((f32)gabi::at<Link07::PlayerCutWork>(gabi::ea(this))->mCutfBpk.mpAnimation->getFrameMax() <
                 frame)) {
        frame = (f32)gabi::at<Link07::PlayerCutWork>(gabi::ea(this))->mCutfBpk.mpAnimation->getFrameMax() -
                0.001f;
    }
    lk_cutf_setFrame(gabi::ea(this), frame);
    if (LK_mAcchChkGroundHit()) {
        procBtVerticalJumpLand_init();
    } else if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        if (!(mNoResetFlg0 & daPy_py_c::daPyFlg0_CUT_AT_FLG)) {
            LK_voiceStart(1);
            setResetFlg0(resetFlg0() | 1);
            seStartSwordCut(Link07::JA_SE_LK_SW_KAZEKIRI_S);
            gravity = -10.0f;
        }
        setResetFlg0(resetFlg0() | 2);
    }
    return TRUE;
}

/* 02430C00 */
BOOL daPy_lk_c::procBtVerticalJumpLand() {
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        procBackJump_init();
        mNormalSpeed = 5.5f;
        speed.y = 25.0f;
    }
    return TRUE;
}

/* ---- ship ---- */
/* dComIfGp_getShipActor(): play + 0x5B3C */
static inline u32 dComIfGp_getShipActor_l() { return gabi::ea(Link07::gameInfo()->play.mpPlayerPtr[2].get()); }
/* dComIfGp_getSelectItem(btn): play + 0x5BBB + btn */
static inline u8 dComIfGp_getSelectItem_l(u32 btn) { return Link07::gameInfo()->play.mSelectItem[btn]; }
/* daBoomerang_c::onCancelFlg() (HD: the flag at +0x26274) */
static inline void lk_boomerang_onCancelFlg(u32 b) {
    if (b != 0) {
        gabi::at<Link07::Boomerang>(b)->mCancelFlg = 1;
    }
}
/* play + 0x5CDC: dComIfGp_checkPlayerStatus1(0, flag) */
static inline u32 dComIfGp_checkPlayerStatus1_l(u32 flag) {
    return Link07::gameInfo()->play.mPlayerStatus[0][1] & flag;
}
/* play + 0x5BB7 / 0x5BB6: the do status and the HD second (B) button status */
static inline u8 dComIfGp_getDoStatus_l() { return Link07::gameInfo()->play.mDoStatus; }
static inline u8 dComIfGp_getBStatus_l() { return Link07::gameInfo()->play.mAStatus; }
static inline void dComIfGp_setBStatus_l(u8 s) { Link07::gameInfo()->play.mAStatus = s; }

/* 02430C60 */
void daPy_lk_c::setShipAttentionAnmSpeed(f32 rate) {
    if (LK_checkAttentionLock()) {
        mFrameCtrlUnder[0].setRate(1.25f);
        // HD: HIO folded

        mFrameCtrlUpper[2].setRate(rate);
    } else {
        mFrameCtrlUnder[0].setRate(0.0f);
        mFrameCtrlUnder[0].setFrame(0.0f);
        mFrameCtrlUpper[2].setRate(0.0f);
        mFrameCtrlUpper[2].setFrame(0.0f);
    }
}

/* 02430D28 */
void daPy_lk_c::setShipAttnetionBodyAngle() {
    setBodyAngleXReadyAnime();
    s16 target = 0;
    if (mpAttnActorLockOn != nullptr) {
        setShapeAngleToAtnActor();
    } else {
        f32 stick = mStickDistance; /* kept across the call (GHS) */
        if (stick > 0.05f) {
            s32 dir = getDirectionFromAngle(mStickAngle);
            if (dir == Link07::DIR_LEFT) {
                s16 lim = (s16)gabi::ftoi(512.0f * stick);
                if (lim > mProcVar5) {
                    /* true60 (the per-step smoothing rule): the ramp, 64 x stick per frame */
                    s16 v = (s16)(mProcVar5 + lk07_share(s_lk07ShipAtnRamp, gabi::ftoi(64.0f * stick)));
                    if (v > lim) {
                        v = lim;
                    }
                    mProcVar5 = v;
                    target = v;
                } else {
                    target = lim;
                }
            } else if (dir == Link07::DIR_RIGHT) {
                s16 lim = (s16)gabi::ftoi(-512.0f * stick);
                if (lim < mProcVar5) {
                    s16 v = (s16)(mProcVar5 - lk07_share(s_lk07ShipAtnRamp, gabi::ftoi(64.0f * stick)));
                    if (v < lim) {
                        v = lim;
                    }
                    mProcVar5 = v;
                    target = v;
                } else {
                    target = lim;
                }
            }
        }
        cLib_addCalcAngleS(&mProcVar5, target, 3, 0x40, 0x10);
        /* true60 (the per-step smoothing rule / 6): the turn mProcVar5 per frame */
        shape_angle.y = (s16)(shape_angle.y + lk07_share(s_lk07ShipAtnTurn, mProcVar5));
    }
    current.angle.y = shape_angle.y;
}

/* 02430EC0 */
BOOL daPy_lk_c::procShipGetOff_init() {
    if (mCurProc == Link07::daPyProc_SHIP_GET_OFF_e) {
        return FALSE;
    }
    u32 ship = dComIfGp_getShipActor_l();
    commonProcInit(0x90);
    deleteEquipItem(1);
    setSingleMoveAnime(Link07::ANM_DASH, 0.8f, 0.0f, -1, 5.0f);
    // HD: HIO folded

    gravity = 0.0f;
    mNormalSpeed = 8.0f;
    s16 a = (s16)(Link07::ship(ship)->shape_angle.y - 0x4000);
    mProcVar6 = 0;
    current.angle.y = a;
    shape_angle.y = a;
    m370C.x = gabi::fmadds(57.0f, cM_ssin(a), current.pos.x); /* l_ship_ledge */
    m370C.y = Link07::ship(ship)->current.pos.y + 35.0f;
    m370C.z = gabi::fmadds(57.0f, cM_scos(a), current.pos.z);
    Link07::ship(ship)->setGetOffFirst(); /* ship->setGetOffFirst() */
    mBodyAngle.y = 0;
    m35A0 = Link07::ship(ship)->current.pos.y;
    return TRUE;
}

/* 02431028 */
/* HD-only (unnamed): the ship's put-away trigger: the B trigger, or the HD pad buttons
 * (*(0x101F5088) + 0x18) while player status 1 bit 4 (0x40000) or bit 2 (0x80000) is set */
BOOL daPy_lk_c::checkShipPutAwayTrigger() {
    if (mItemTrigger & 2) {
        return TRUE;
    }
    if (dComIfGp_checkPlayerStatus1_l(4) && (Link07_padTrigger() & 0x40000)) {
        return TRUE;
    }
    if (dComIfGp_checkPlayerStatus1_l(2) && (Link07_padTrigger() & 0x80000)) {
        return TRUE;
    }
    return FALSE;
}

/* 024310B8 */
BOOL daPy_lk_c::procShipScope_init(int scope) {
    u32 ship = dComIfGp_getShipActor_l();
    commonProcInit(Link07::daPyProc_SHIP_SCOPE_e);
    deleteEquipItem(1);
    gravity = 0.0f;
    Link07::ship(ship)->setPaddleMove(); /* ship->setPaddleMove() */
    setShipRidePos(0);
    setSingleMoveAnime(Link07::ANM_WAITS, 1.1f, 0.0f, -1, 5.0f);
    // HD: HIO folded

    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_SHIP_RIDE_e);
    Link07_seStartSystem(Link07::JA_SE_ITM_SUBMENU_IN_1);
    mNoResetFlg0 = mNoResetFlg0 & ~0x80000u; /* daPyFlg0_SCOPE_CANCEL */
    u8 btn = mReadyItemBtn;
    mEquipItem = dComIfGp_getSelectItem_l(btn);
    dComIfG_inf_c* play = Link07::gameInfo();
    if (scope != 0) {
        play->play.mPlayerStatus[0][0] = play->play.mPlayerStatus[0][0] | Link07::daPyStts0_TELESCOPE_LOOK_e;
        setScopeModel();
    } else {
        play->play.mPlayerStatus[0][1] = play->play.mPlayerStatus[0][1] | Link07::daPyStts1_PICTO_BOX_AIM_e;
        be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][1];
        status = status & ~0x100000u; /* HD */
        setPhotoBoxModel();
    }
    return TRUE;
}

/* 024311FC */
BOOL daPy_lk_c::procShipBow_init() {
    u32 ship = dComIfGp_getShipActor_l();
    if (mCurProc == Link07::daPyProc_SHIP_BOW_e) {
        return FALSE;
    }
    commonProcInit(Link07::daPyProc_SHIP_BOW_e);
    deleteEquipItem(1);
    gravity = 0.0f;
    Link07::ship(ship)->setPaddleMove(); /* ship->setPaddleMove() */
    if (mDemo.mDemoMode == 0x44 /* checkBowMiniGame() */) {
        mEquipItem = Link07::dItemNo_BOW_e;
    } else {
        u8 btn = mReadyItemBtn;
        mEquipItem = dComIfGp_getSelectItem_l(btn);
    }
    setSingleMoveAnime(Link07::ANM_ATNRS, 0.0f, 0.0f, -1, 5.0f);
    setBowModel();
    setBowReadyAnime();
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_BOW_AIM_e | Link07::daPyStts0_SHIP_RIDE_e);
    setShipRidePos(0);
    mProcVar2 = Link07::ship(ship)->shape_angle.y;
    mProcVar5 = 0;
    if (LK_checkAttentionLock() && mDemo.mDemoMode != 0x44) {
        mProcVar6 = 1;
    } else {
        mProcVar6 = 0;
    }
    return TRUE;
}

/* 02431404 */
BOOL daPy_lk_c::procShipBoomerang_init() {
    u32 ship = dComIfGp_getShipActor_l();
    if (mCurProc == Link07::daPyProc_SHIP_BOOMERANG_e) {
        return FALSE;
    }
    Link07::tail(this).mBoomerangFlag = 0; /* HD */
    m355C = 0;
    m355E = itemButton() == 0;
    commonProcInit(Link07::daPyProc_SHIP_BOOMERANG_e);
    deleteEquipItem(1);
    gravity = 0.0f;
    Link07::ship(ship)->setPaddleMove(); /* ship->setPaddleMove() */
    mEquipItem = Link07::dItemNo_BOOMERANG_e;
    setSingleMoveAnime(Link07::ANM_ATNRS, 0.0f, 0.0f, -1, 5.0f);
    setActAnimeUpper(0x35 /* BOOMWAIT */, Link07::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
    setTextureAnime(0, 0);
    makeItemType();
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_SHIP_RIDE_e | Link07::daPyStts0_BOOMERANG_AIM_e);
    setShipRidePos(0);
    s16 a = Link07::ship(ship)->shape_angle.y;
    mProcVar5 = 0;
    mProcVar2 = a;
    return TRUE;
}

/* 0243155C */
BOOL daPy_lk_c::procShipHookshot_init() {
    u32 ship = dComIfGp_getShipActor_l();
    if (mCurProc == Link07::daPyProc_SHIP_HOOKSHOT_e) {
        return FALSE;
    }
    commonProcInit(Link07::daPyProc_SHIP_HOOKSHOT_e);
    deleteEquipItem(1);
    gravity = 0.0f;
    Link07::ship(ship)->setPaddleMove(); /* ship->setPaddleMove() */
    m355C = 10;
    mEquipItem = Link07::dItemNo_HOOKSHOT_e;
    setSingleMoveAnime(Link07::ANM_ATNLS, 0.0f, 0.0f, -1, 5.0f);
    setActAnimeUpper(0xA7 /* HOOKSHOTWAIT */, Link07::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
    setTextureAnime(0, 0);
    makeItemType();
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_HOOKSHOT_AIM_e | Link07::daPyStts0_SHIP_RIDE_e);
    setShipRidePos(0);
    mProcVar2 = Link07::ship(ship)->shape_angle.y;
    mProcVar6 = LK_checkAttentionLock() ? 1 : 0;
    return TRUE;
}

/* 024316EC */
BOOL daPy_lk_c::changeShipEndProc() {
    u32 ship = dComIfGp_getShipActor_l();
    if (ship == 0) {
        return checkNextMode(0);
    }
    mNoResetFlg0 = mNoResetFlg0 & ~0x200u; /* daPyFlg0_SHIP_DROP */
    if (mItemTrigger & 1 /* doTrigger() */) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
    }
    s32 proc = mCurProc;
    if (proc != Link07::daPyProc_SHIP_SCOPE_e && proc != Link07::daPyProc_SHIP_BOW_e &&
        proc != Link07::daPyProc_SHIP_HOOKSHOT_e &&
        (proc != Link07::daPyProc_SHIP_BOOMERANG_e || mEquipItem != Link07::dItemNo_BOOMERANG_e) &&
        !(Link07::ship(ship)->mStateFlag & Link07::Ship::daSFLG_FLY_e) /* ship->getFlyFlg() */) {
        setTalkStatus();
        if (orderTalk()) {
            return TRUE;
        }
    }
    if (Link07::gameInfo()->play.mMiniGameType != 1 && Link07::ship(ship)->speedF < 3.0f) {
        gabi::Local<cXyz> belt; /* ship->getBeltSpeed() (HD: the XZ length of the vector at +0x132C) */
        f32 bx = Link07::ship(ship)->mBeltSpeed.x;
        belt->y = 0.0f;
        belt->z = Link07::ship(ship)->mBeltSpeed.z;
        belt->x = bx;
        if (std_sqrtf(PSVECSquareMag(belt)) < 3.0f) {
            if (!checkShipNotNormalMode() ||
                (u32)(Link07::underHeap(this, 0).mIdx - 0x8A) <= 2 /* FREEA, FREEB, FREED */) {
                if (!dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_SUBJECT_e) && !(mItemButton & 0x40) &&
                    mCurProc == Link07::daPyProc_SHIP_PADDLE_e && Link07::ship(ship)->mTornadoActor == 0 &&
                    Link07::ship(ship)->mWhirlActor == 0 /* !ship->checkForceMove() */) {

                    // HD: the get-off action moved to the B button

                    if (dComIfGp_getDoStatus_l() == 0) {
                        dComIfGp_setDoStatus_l(0x14);
                    }
                    if (dComIfGp_getBStatus_l() == 0) {
                        dComIfGp_setBStatus_l(0x1D /* GET_OUT_SHIP */);
                        if (mItemTrigger & 2) {
                            return procShipGetOff_init();
                        }
                    }
                }
            }
        }
    }
    if (mCurProc == Link07::daPyProc_SHIP_SCOPE_e ||
        (Link07::ship(ship)->mStateFlag & Link07::Ship::daSFLG_FLY_e)) {
        return FALSE;
    }
    u8 part = Link07::ship(ship)->mPart;
    if (part == Link07::Ship::PART_STEER_e || Link07::ship(ship)->mTornadoActor != 0 ||
        Link07::ship(ship)->mWhirlActor != 0 ||
        (Link07::ship(ship)->speedF < 3.0f && part != Link07::Ship::PART_WAIT_e)) {
        if (dComIfGp_getBStatus_l() == 0) {
            dComIfGp_setBStatus_l(8 /* PUT_AWAY */);
        }

        // HD: while steering with the sail (0x77) selected, the do status shows the sail state

        if (Link07::ship(ship)->mPart == Link07::Ship::PART_STEER_e &&
            dComIfGs_info()->mSavedata.mPlayer.mPlayerItem.mItems[1] == 0x77 &&
            Link07::gameInfo()->play.mMiniGameType != 1) {
            u8 st = l_ship_buttons.mSailStatus[Link07::sailState() & 1];
            if (dComIfGp_getDoStatus_l() == 0) {
                dComIfGp_setDoStatus_l(st);
            }
        }
    }
    if (checkSetItemTrigger(Link07::dItemNo_SAIL_e, 1) || checkSetItemTrigger(0x77, 1) /* HD */) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        Link07::sailState() = 0; /* HD */
        return procShipSteer_init();
    }
    if (dComIfGp_getBStatus_l() == 8 && checkShipPutAwayTrigger()) { /* HD */
        return procShipPaddle_init();
    }
    if (checkSetItemTrigger(Link07::dItemNo_BOMB_BAG_e, 1)) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        return procShipCannon_init();
    }
    if (checkSetItemTrigger(Link07::dItemNo_GRAPPLING_HOOK_e, 1)) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        return procShipCrane_init();
    }
    if (checkSetItemTrigger(Link07::dItemNo_TELESCOPE_e, 1)) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        return procShipScope_init(1);
    }
    if (checkSetItemTrigger(Link07::daPyItem_PHOTOBOX_e, 1)) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        return procShipScope_init(0);
    }
    if (checkSetItemTrigger(Link07::daPyItem_BOW_e, 1)) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        return procShipBow_init();
    }
    if (checkSetItemTrigger(Link07::dItemNo_BOOMERANG_e, 1) && mActorKeepThrow.mActor == nullptr) {
        return procShipBoomerang_init();
    }
    if (checkSetItemTrigger(Link07::dItemNo_HOOKSHOT_e, 1)) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        return procShipHookshot_init();
    }
    if (checkSetItemTrigger(Link07::dItemNo_WIND_WAKER_e, 1)) {
        lk_boomerang_onCancelFlg(gabi::ea(mActorKeepThrow.mActor.get()));
        return procTactWait_init(-1);
    }
    if (checkSetItemTrigger(Link07::dItemNo_TINGLE_TUNER_e, 1)) {

        // HD: fopAcM_orderTalkEvent(this, dComIfGp_getAgb()) inlined, with an HD flag

        Link07::tail(this).mTingleTalk = 1;
        u32 agb = gabi::ea(Link07::gameInfo()->play.mPlayerInfo[0].mpPlayer.get());
        Link07_orderEvent(gabi::ea(&Link07::gameInfo()->play.mEvtCtrl), 3, 1, 0, 0xFFFF, this, agb, -1, 0xFF);
        s32 snap = 1;
        if (checkShipNotNormalMode()) {
            snap = 0;
        }
        setShipRidePos(snap);
        return TRUE;
    }
    if (checkSetItemTrigger(Link07::dItemNo_MAGIC_ARMOR_e, 1)) {
        s32 snap = 1;
        if (checkShipNotNormalMode()) {
            snap = 0;
        }
        setShipRidePos(snap);
        return changeDragonShield(1);
    }
    if (checkSetItemTrigger(Link07::daPyItem_DRINK_BOTTLE_e, 0)) {
        u8 btn = mReadyItemBtn;
        return procBottleDrink_init((u32)dComIfGp_getSelectItem_l(btn));
    }
    if (checkSetItemTrigger(Link07::dItemNo_FAIRY_BOTTLE_e, 0)) {
        return procBottleOpen_init(0x57);
    }
    if (checkSetItemTrigger(Link07::daPyItem_OPEN_BOTTLE_e, 1)) {
        u8 btn = mReadyItemBtn;
        return procBottleOpen_init((u32)dComIfGp_getSelectItem_l(btn));
    }
    if (checkSetItemTrigger(Link07::dItemNo_EMPTY_BOTTLE_e, 1)) {
        return procBottleSwing_init(1);
    }
    if (checkSetItemTrigger(Link07::dItemNo_HYOI_PEAR_e, 1)) {
        return procFoodSet_init();
    }
    if (checkSetItemTrigger(Link07::daPyItem_ESA_e, 1)) {
        return procFoodThrow_init();
    }

    // HD: the do button toggles the sail state (play + 0x5D2C)

    if ((mItemTrigger & 1) && (dComIfGp_getDoStatus_l() == 0x42 || dComIfGp_getDoStatus_l() == 0x41)) {
        u8 v = (u8)((Link07::sailState() + 1) & 1);
        Link07::sailState() = v;
    }
    return FALSE;
}

enum : u32 {
    LK_seenActorAngleY = 0x025D68A0, /* fopAcM_seenActorAngleY */
    LK_checkScopeEnd = 0x02415AF8,   /* unnamed by the matcher: checkScopeEnd (body as GameCube) */
};
/* ship->getBodyMtx(): the body morf (+0x3B4) model's (+0x90) base matrix (NULL-preserving) */
static inline Mtx34* lk_shipBodyMtx(u32 ship) {
    Link07::BodyModel* model = gabi::at<Link07::BodyAnimation>(gabi::ea(Link07::ship(ship)->mpBodyAnm.get()))->mpModel;
    return model ? &model->mBaseTransform : nullptr;
}
/* 020076E0: button bit 2 held on pad n (*(0x101F5088) + 0x124) (d_a_ship: A, d_camera_util: B) */
static inline BOOL CPad_holdBit2_l(s32 pad) { return Link07_holdSpecialPadButton(pad); }
/* play + 0x5BB5: dComIfGp_setRStatus */
static inline void dComIfGp_setRStatus_l(u8 s) { Link07::gameInfo()->play.mRStatus = s; }
/* camera attention status of a camera info index: play + 0x5B00 + idx * 0x34 */
static inline u32 dComIfGp_getCameraAttentionStatus_l(s32 idx) {
    return sead::elementAt<std::remove_reference_t<decltype(Link07::gameInfo()->play.mCameraInfo[0])>>(gabi::ea(Link07::gameInfo()->play.mCameraInfo), (u32)idx)
        .mCameraAttentionStatus;
}
/* dComIfGp_event_runCheck(): play + 0x5292 */
static inline u8 dComIfGp_event_runCheck_l() { return Link07::gameInfo()->play.mEvtCtrl.mMode; }

/* 0243213C */
BOOL daPy_lk_c::procShipReady() {
    u32 ship = dComIfGp_getShipActor_l();
    if (ship == 0) {
        return checkNextMode(0);
    }
    if (mProcVar6 == 0) {
        s16 side = mProcVar0;
        Mtx34* mtx = lk_shipBodyMtx(ship);
        if (side == 0) {
            PSMTXMultVec(mtx, &l_ship_ledge, &current.pos);
        } else {
            PSMTXMultVec(mtx, &l_ship_redge, &current.pos);
        }
        if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
            mProcVar6 = 1;
            mNormalSpeed = 6.0f;
            setSingleMoveAnime(Link07::ANM_WALK, 0.8f, 0.0f, -1, 5.0f);
            // HD: HIO folded

            mRootMoveMode = 10;
            mModeFlg = mModeFlg & ~0x420u;        /* ModeFlg_HANG | ModeFlg_00000400 */
            Link07::ship(ship)->setReadySecond(); /* ship->setReadySecond() */
            m35A0 = Link07::ship(ship)->current.pos.y;
        }
    } else {
        current.pos.y = current.pos.y + (Link07::ship(ship)->current.pos.y - m35A0);
        cLib_chaseF(&current.pos.y, Link07::ship(ship)->current.pos.y + 15.0f /* l_ship_offset.y */, 2.0f);
        m35A0 = Link07::ship(ship)->current.pos.y;
        if (Link07_seenActorAngleY(this, ship) >= 0x4000) {
            procShipPaddle_init();
        }
    }
    return TRUE;
}

/* 024322EC */
BOOL daPy_lk_c::procShipJumpRide() {
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        procShipPaddle_init();
    } else {
        setShipRidePos(0);
    }
    return TRUE;
}

/* 02432334 */
BOOL daPy_lk_c::procShipSteer() {
    if (changeShipEndProc()) {
        return TRUE;
    }
    setShipRidePos(1);
    return TRUE;
}

/* 02432378 */
BOOL daPy_lk_c::procShipPaddle() {
    if (changeShipEndProc()) {
        return TRUE;
    }
    setShipRidePos(1);
    if (!CPad_holdBit2_l(0)) { /* HD */
        dComIfGp_setRStatus_l(Link07::dActStts_CRUISE_e);
    }
    if (dComIfGp_getDoStatus_l() == 0) {
        dComIfGp_setDoStatus_l(0x14); /* HD */
    }
    if (dComIfGp_getBStatus_l() == 0 && !(Link07::ship(dComIfGp_getShipActor_l())->speedF < 3.0f)) {
        dComIfGp_setBStatus_l(Link07::dActStts_STOP_e);
    }
    if (dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_SUBJECT_e)) {
        dComIfGp_setBStatus_l(Link07::dActStts_RETURN_e);
        if (checkSubjectEnd(1)) {
            be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][0];
            status = status & ~0x2000u;
        }
    } else {
        setResetFlg0(resetFlg0() | daPy_py_c::daPyRFlg0_SUBJECT_ACCEPT);
        s32 idx = mCameraInfoIdx;
        if ((dComIfGp_getCameraAttentionStatus_l(idx) & 0x1000) && !dComIfGp_event_runCheck_l()) {
            setSubjectMode();
        }
    }
    u32 ship = dComIfGp_getShipActor_l();
    s16 timer = mProcVar0;
    if (timer == -1 || timer == -2) {
        if (timer == -2) {
            if (lkT60_pass(&mFrameCtrlUnder[0], 168.0f)) {
                LK_voiceStart(48);
            } else if (lkT60_pass(&mFrameCtrlUnder[0], 105.0f)) {
                LK_voiceStart(47);
            }
        }
        if (mStickDistance > 0.05f || dComIfGp_event_runCheck_l() ||
            dComIfGp_getDoStatus_l() != 0x1D /* GET_OUT_SHIP */ || Link07::ship(ship)->mTornadoActor != 0 ||
            Link07::ship(ship)->mWhirlActor != 0 || lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
            initShipBaseAnime();
            mProcVar0 = (s16)gabi::ftoi(cM_rndF(150.0f) + 300.0f);
        }
    } else if (!dComIfGp_event_runCheck_l() && dComIfGp_getDoStatus_l() == 0x1D &&
               !(mStickDistance > 0.05f) && Link07::ship(ship)->mTornadoActor == 0 &&
               Link07::ship(ship)->mWhirlActor == 0 && !checkShipNotNormalMode()) {
        /* true60 (the 30 Hz timer rule / 8; the first-step AI-timer rule for Link): the idle countdown and the draw that decides the
         * idle animation on the frame's FIRST step (count before its test: no hold) */
        if (!lkT60_countStep()) {
            return TRUE;
        }
        mProcVar0 = (s16)(mProcVar0 - 1);
        if (mProcVar0 == 0) {
            lkT60Maba::now(gabi::ea(this)); /* true60 (d_a_player_maba_t60.h now()): the frame's noted draws first */
            f32 r = cM_rnd();
            if (r < 0.3333f) {
                mProcVar0 = -1;
                setSingleMoveAnime(Link07::ANM_FREEA, 1.0f, 0.0f, -1, 5.0f);
            } else if (r < 0.6666f) {
                mProcVar0 = -2;
                setSingleMoveAnime(Link07::ANM_FREEB, 1.0f, 0.0f, -1, 5.0f);
            } else {
                mProcVar0 = -1;
                setSingleMoveAnime(Link07::ANM_FREED, 1.0f, 0.0f, -1, 5.0f);
            }
        }
    } else if (lk07_perFrame()) { /* true60 (the per-step chance rule): the per-frame redraw on the frame's step */
        mProcVar0 = (s16)gabi::ftoi(cM_rndF(150.0f) + 300.0f);
    }
    return TRUE;
}

/* HD inline: an anm frame functor ({f32 result, f32 a, f32 b, ?, fn, arg}) re-evaluated for a frame */
static inline void lk_functor_eval(Link07::FrameFunctor* functor, f32 frame) {
    u32 target = functor->mFunction;
    u32 argument = functor->mArgument;
    f32 start = functor->mStart;
    f32 end = functor->mEnd;
    functor->mResult = gabi::call_ptr<f32>(target, argument, frame, start, end);
}

/* 024327A4 */
BOOL daPy_lk_c::procShipScope() {
    s32 snap = 1;
    if (changeShipEndProc()) {
        return TRUE;
    }
    if (Link07_checkScopeEnd(this)) {
        be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][1];
        status = status & ~0x100000u; /* HD */
        procShipPaddle_init();
        mNoResetFlg0 = mNoResetFlg0 & ~0x80000u; /* daPyFlg0_SCOPE_CANCEL */
        setShipRidePos(snap);
        return TRUE;
    }
    s32 idx = mCameraInfoIdx;
    if ((dComIfGp_getCameraAttentionStatus_l(idx) & 0x10) && !dComIfGp_event_runCheck_l() &&
        mDemo.mDemoType == 0 /* !checkPlayerDemoMode() */) {
        u32 st1 = Link07::gameInfo()->play.mPlayerStatus[0][1];
        s32 camIdx = mCameraInfoIdx;
        if (st1 & 0x100000) {

            // HD: aiming the picto box at Link himself (selfie): the camera angle turned around and the * face chosen with the pad (*(0x101F5088) + 0x124) from the table at 0x10035064

            (void)dComIfGp_ea();
            s32 ci = mCameraInfoIdx;
            u32 cam = dComIfGp_getCamera_l(ci);
            gabi::Local<be<s16>> ang;
            u32 p =
                Link07_constructAngle(ang.get(), (s16)(gabi::at<Link07::CameraAngle>(cam)->mAngleY + 0x1500));
            s16 inv = Link07_invertAngle(p);
            shape_angle.y = inv;
            current.angle.y = inv;
            u32 pad = l_pad.mpPad->mButton;
            s32 sel = (pad & 4) ? 5 : 0;
            for (s32 i = 1; i <= 4; i++) {
                if (l_ship_buttons.mFaceButton[i - 1] & pad) {
                    sel += i;
                    break;
                }
            }
            if (pad & 0x80) {
                sel = 10;
            }
            const Link07::SelfiePose* entry = Link07::selfiePose(sel);
            u32 face = entry->mFace;
            mFace = face;
            f32 frame = entry->mFrame;
            setTextureAnime(face & 0xFFFF, gabi::ftoi(frame));
            *gabi::at<be<f32>>(mpAnmTexPatternData) = (f32)(u16)mTexAnmFrame;
            *gabi::at<be<f32>>(mpTexScrollResData) = (f32)(u16)mTexScrollFrame;
            lk_functor_eval(Link07::frameBlend(this, 0).mpFunctor.get(), (f32)(u16)mTexAnmFrame);
            lk_functor_eval(Link07::frameBlend(this, 1).mpFunctor.get(), (f32)(u16)mTexAnmFrame);
            lk_functor_eval(Link07::frameBlend(this, 2).mpFunctor.get(), (f32)(u16)mTexScrollFrame);
            if (entry->mHoldFrame != 0) {
                mModeFlg = mModeFlg | 0x08000180;
            } else {
                u32 f = mModeFlg & ~0x100u;
                mTexAnmFrame = (u16)gabi::ftoi(frame);
                mModeFlg = f | 0x08000080;
            }
            if (face == 0x92) {
                setNoResetFlg1(noResetFlg1() | 0x100);
            } else {
                setNoResetFlg1(noResetFlg1() & ~0x100u);
            }
            snap = 0;
        } else {
            u32 cam = dComIfGp_getCamera_l(camIdx);
            mModeFlg = mModeFlg & 0xF7FFFE7F;
            s16 a = gabi::at<Link07::CameraAngle>(cam)->mAngleY; /* fopCamM_GetAngleY */
            shape_angle.y = a;
            snap = 0;
            current.angle.y = a;
        }
    }
    mNoResetFlg0 = mNoResetFlg0 & ~0x80000u;
    setShipRidePos(snap);
    return TRUE;
}

enum : u32 {
    LK_HD_setShipBStatus =
        0x023D6188, /* unnamed by the matcher: HD, sets the B status (STOP 0x13 / PUT_AWAY 8) from the ship's state */
};
/* mSightPacket (0x58E8): draw flag +4, lock flag +5, frame +6, position +8 */
#define LK_sightPacket (gabi::ea(this) + 0x58E8)
static inline void lk_sight_setPos(u32 sp, u32 pos) { gabi::at<Link07::SightPacket>(sp)->mPos = *gabi::at<cXyz>(pos); }

/* 02432B28 */
BOOL daPy_lk_c::procShipBoomerang() {
    if (changeShipEndProc()) {
        be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][0];
        status = status & ~0x400000u; /* daPyStts0_BOOMERANG_WAIT_e */
        return TRUE;
    }
    setShipRidePos(0);
    if (mActorKeepThrow.mActor == nullptr && Link07::upperHeap(this, 2).mIdx != 0x33 /* BOOMCATCH */) {
        dComIfGp_setDoStatus_l(Link07::dActStts_RETURN_e);
        if (mItemTrigger & 3) {
            // HD: do or B trigger

            procShipPaddle_init();
            deleteEquipItem(1);
            return TRUE;
        }
    }
    gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 0; /* mSightPacket.offDrawFlg() */
    u32 ship = dComIfGp_getShipActor_l();
    u16 upper = Link07::upperHeap(this, 2).mIdx;
    if (upper != 0x33) {
        if (mEquipItem == Link07::dItemNo_BOOMERANG_e) {
            if (upper == 0x35 /* BOOMWAIT */) {
                setShipAttentionAnmSpeed(0.8f);
                // HD: HIO folded

                if (Link07::upperHeap(this, 2).mIdx != 0x34) { /* HD */
                    checkNextActionBoomerangReady();
                }
                if (LK_checkAttentionLock()) {
                    setShipAttnetionBodyAngle();
                } else {
                    mProcVar5 = 0;
                    if (setBodyAngleToCamera()) {
                        u32 boomerang = gabi::ea(mActorKeepEquip.mActor.get());
                        if (boomerang != 0) {
                            gabi::Local<cXyz> sight; /* sp+0x08 */
                            f64 flyMax = Link07_getBoomerangFlyMax(boomerang);
                            checkSightLine(flyMax, sight.get());
                            lk_sight_setPos(LK_sightPacket, gabi::ea(sight.get()));
                            gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 1; /* onDrawFlg() */
                        }
                    }
                }
                if (mpAttnActorLockOn == nullptr) {
                    shape_angle.y =
                        (s16)(shape_angle.y + (s16)(Link07::ship(ship)->shape_angle.y - mProcVar2));
                }
            }
        } else {
            if (mActorKeepThrow.mActor == nullptr) {
                return procShipPaddle_init();
            }
            setShapeAngleToAtnActor();
            mFrameCtrlUnder[0].setRate(1.25f);
            if (itemTrigger() && getReadyItem() == 0x2D) { /* HD */
                gabi::at<Link07::Boomerang>(gabi::ea(mActorKeepThrow.mActor.get()))->mCancelFlg =
                    1; /* boomerang->onCancelFlg() */
            }
        }
    }
    mProcVar2 = Link07::ship(ship)->shape_angle.y;
    return TRUE;
}

/* 02432D80 */
void daPy_lk_c::setHookshotSight() {
    gabi::Local<cXyz> dir;    /* sp+0x08 */
    gabi::Local<cXyz> t1;     /* sp+0x14 */
    gabi::Local<cXyz> t2;     /* sp+0x20 */
    gabi::Local<cXyz> endP;   /* sp+0x2C (GameCube sp38) */
    gabi::Local<cXyz> startP; /* sp+0x38 (GameCube sp44) */
    s16 bx = mBodyAngle.x;    /* mBodyAngle.x */
    f32 cb = cM_scos(bx);
    dir->x = cM_ssin(shape_angle.y) * cb;
    dir->y = -cM_ssin(bx);
    dir->z = cM_scos(shape_angle.y) * cb;
    cXyz_ml(dir, t2, 1500.0f);
    cXyz_pl(&mHookshotRootPos, t1, t2);
    lk_xyz_copy(endP, t1);
    cXyz_ml(dir, t1, 60.0f);
    cXyz_mi(&mHookshotRootPos, t2, t1);
    lk_xyz_copy(startP, t2);
    dBgS_LinChk_Set(mRopeLinChk, startP, endP, this);
    u32 hookshot = gabi::ea(mActorKeepEquip.mActor.get());
    BOOL cross = cBgS_LineCross(dComIfG_Bgsp(), mRopeLinChk);
    u32 sp = LK_sightPacket;
    gabi::at<Link07::SightPacket>(sp)->mDrawFlag = 1; /* onDrawFlg() */
    u32 hs =
        gabi::ea(&gabi::at<Link07::Hookshot>(hookshot)->mSight); /* daHookshot_c sight data (HD offset) */
    u32 ropeCross =
        gabi::ea(&gabi::at<Link07::LinkLineHit>(gabi::ea(mRopeLinChk))->mCross); /* mRopeLinChk.GetCross() */
    BOOL objSight;
    if (!cross) {
        if (!Link07_checkAttackHit(
                gabi::ea(gabi::at<Link07::HookshotSight>(hs)->mSightHit))) { /* !hookshot->getSightHit() */
            lk_sight_setPos(sp, gabi::ea(endP.get()));
            if (lk07_sightDecides()) /* true60: the lock on the frame's first step */
                gabi::at<Link07::SightPacket>(sp)->mLockFlag = 0; /* offLockFlg() */
            return;
        }
        objSight = TRUE;
    } else {
        f32 d1 = Link07_squareDistance(&mHookshotRootPos, &current.pos);
        f32 d2 = Link07_squareDistance(gabi::at<cXyz>(ropeCross), &current.pos);
        if (d1 > d2) {
            lk_sight_setPos(sp, gabi::ea(&mHookshotRootPos));
            objSight = FALSE;
        } else if (!Link07_checkAttackHit(gabi::ea(gabi::at<Link07::HookshotSight>(hs)->mSightHit))) {
            objSight = FALSE;
            lk_sight_setPos(sp, ropeCross);
        } else {
            f32 d3 = Link07_squareDistance(gabi::at<cXyz>(ropeCross), &mHookshotRootPos);
            f32 d4 = Link07_squareDistance(&gabi::at<Link07::HookshotSight>(hs)->mObjSightCrossPos,
                                           &mHookshotRootPos);
            if (d3 > d4) {
                objSight = TRUE;
            } else {
                objSight = FALSE;
                lk_sight_setPos(sp, ropeCross);
            }
        }
    }
    BOOL hook;
    if (objSight) {
        lk_sight_setPos(sp, gabi::ea(&gabi::at<Link07::HookshotSight>(hs)
                                          ->mObjSightCrossPos));      /* hookshot->getObjSightCrossPos() */
        hook = gabi::at<Link07::HookshotSight>(hs)->mObjHookFlg != 0; /* getObjHookFlg() */
    } else {
        hook = Link07_getPolyId2(
                   dComIfG_Bgsp(),
                   gabi::ea(&gabi::at<Link07::LinkLineHit>(gabi::ea(mRopeLinChk))->mPolyInfo)) != 0;
    }
    if (!lk07_sightDecides()) {
        /* true60: a later step keeps the frame's lock */
    } else if (hook) {
        if (gabi::at<Link07::SightPacket>(sp)->mLockFlag != 0) {        /* getLockFlg() */
            /* true60: the lock's frame count (the indicator sound every 26 frames) counts 30 Hz frames
             * (the 30 Hz timer rule; per step it repeated every 13 frames at N 2: prope8 frame 106) */
            if (lk07_sightCounts()) {
            u8 f = (u8)(gabi::at<Link07::SightPacket>(sp)->mFrame + 1); /* incFrame() */
            if (f == 0x1A) {
                gabi::at<Link07::SightPacket>(sp)->mFrame = 0;
                Link07_seStartSystem(Link07::JA_SE_INDICATOR_1);
            } else {
                gabi::at<Link07::SightPacket>(sp)->mFrame = f;
                if (f == 0) {
                    Link07_seStartSystem(Link07::JA_SE_INDICATOR_1);
                }
            }
            }
        } else {
            gabi::at<Link07::SightPacket>(sp)->mFrame = 0;
            gabi::at<Link07::SightPacket>(sp)->mLockFlag = 1; /* onLockFlg() */
            Link07_seStartSystem(Link07::JA_SE_INDICATOR_1);
        }
    } else {
        gabi::at<Link07::SightPacket>(sp)->mLockFlag = 0; /* offLockFlg() */
    }
}

/* 02433104 */
BOOL daPy_lk_c::procShipHookshot() {
    if (changeShipEndProc()) {
        return TRUE;
    }
    setShipRidePos(0);
    dComIfGp_setDoStatus_l(Link07::dActStts_RETURN_e);
    u32 hookshot = gabi::ea(mActorKeepEquip.mActor.get());
    if ((mItemTrigger & 3)
        // HD: do or B
        || hookshot == 0 || (mProcVar6 != 0 && m355E == 0 && !LK_checkAttentionLock())) {
        procShipPaddle_init();
        deleteEquipItem(1);
        return TRUE;
    }
    gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 0; /* mSightPacket.offDrawFlg() */
    checkNextActionHookshotReady();
    u32 ship = dComIfGp_getShipActor_l();
    if (gabi::at<fopAc_ac_c>(hookshot)->mParameters == 0 /* hookshot->checkWait() */) {
        setShipAttentionAnmSpeed(1.0f);
    }
    if (LK_checkAttentionLock()) {
        if (gabi::at<fopAc_ac_c>(hookshot)->mParameters == 0) {
            setShipAttnetionBodyAngle();
        } else {
            mProcVar5 = 0;
        }
        mProcVar6 = 1;
    } else {
        mProcVar5 = 0;
        setBodyAngleToCamera();
        mProcVar6 = 0;
    }
    if (mpAttnActorLockOn == nullptr) {
        shape_angle.y = (s16)(shape_angle.y + (s16)(Link07::ship(ship)->shape_angle.y - mProcVar2));
    }
    be<u32>* status;
    if (gabi::at<fopAc_ac_c>(hookshot)->mParameters == 0) {
        if (!LK_checkAttentionLock()) {
            setHookshotSight();
        } else {
            gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 0;
        }
        status = &Link07::gameInfo()->play.mPlayerStatus[0][0];
        *status = *status & ~0x40000u;
    } else {
        status = &Link07::gameInfo()->play.mPlayerStatus[0][0];
        *status = *status | 0x40000;
    }
    mProcVar2 = Link07::ship(ship)->shape_angle.y;
    return TRUE;
}

/* 0243333C */
BOOL daPy_lk_c::procShipBow() {
    if (mDemo.mDemoMode != 0x44 /* !checkBowMiniGame() */ && changeShipEndProc()) {
        return TRUE;
    }
    setShipRidePos(0);
    if (mDemo.mDemoMode != 0x44) {
        dComIfGp_setDoStatus_l(Link07::dActStts_RETURN_e);
        if ((mItemTrigger & 3)
            // HD: do or B
            || (!LK_checkAttentionLock() && mActorKeepEquip.mActor == nullptr && mProcVar6 != 0)) {
            procShipPaddle_init();
            deleteEquipItem(1);
            return TRUE;
        }
    } else {
        LK_cutEnd();
    }
    u32 ship = dComIfGp_getShipActor_l();
    if (Link07::upperHeap(this, 2).mIdx == 0x36 /* checkBowWaitAnime() */) {
        setShipAttentionAnmSpeed(1.0f);
    }
    if (LK_checkAttentionLock() && mDemo.mDemoMode != 0x44) {
        setShipAttnetionBodyAngle();
        mProcVar6 = 1;
    } else {
        mProcVar5 = 0;
        setBodyAngleToCamera();
        mProcVar6 = 0;
    }
    if (mpAttnActorLockOn == nullptr) {
        shape_angle.y = (s16)(shape_angle.y + (s16)(Link07::ship(ship)->shape_angle.y - mProcVar2));
    }
    mProcVar2 = Link07::ship(ship)->shape_angle.y;
    checkNextActionBowReady();
    m35EC = mFrameCtrlUpper[2].getFrame();
    return TRUE;
}

/* 024334EC */
BOOL daPy_lk_c::procShipCannon() {
    if (!CPad_holdBit2_l(0)) { /* HD */
        dComIfGp_setRStatus_l(Link07::dActStts_CRUISE_e);
    }
    if (dComIfGp_getDoStatus_l() == 0) {
        dComIfGp_setDoStatus_l(0x3F); /* HD */
    }
    Link07_setShipBStatus();
    if (!changeShipEndProc()) {
        setShipRidePos(1);
    }
    return TRUE;
}

/* daSalvage_c::getSalvageKind() == 1 (HD inline: the salvage id (0x10475638) and the registry's type (025B4CB8)) */
static inline BOOL lk_salvageKindIs1() {
    s32 id = l_salvage_registry.mId;
    if (id == -1) {
        return FALSE;
    }
    return Link07_getSalvageKind(l_salvage_registry.mRegistry, id) == 1;
}

/* 02433570 */
BOOL daPy_lk_c::procShipCrane() {
    u32 ship = dComIfGp_getShipActor_l();
    if (ship == 0) {
        return checkNextMode(0);
    }
    if (!CPad_holdBit2_l(0)) { /* HD */
        dComIfGp_setRStatus_l(Link07::dActStts_CRUISE_e);
    }
    if (Link07::upperHeap(this, 2).mIdx != 0xFFFF /* !checkNoUpperAnime() */) {
        if (dComIfGp_getDoStatus_l() == 0) {
            dComIfGp_setDoStatus_l(0x40); /* HD */
        }
        Link07_setShipBStatus();
        if (changeShipEndProc()) {
            return TRUE;
        }
        if (Link07::ship(ship)->mRopeCnt != 0 /* ship->getRopeCnt() */) {
            resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
            initShipCraneAnime();
        }
    } else if (Link07::ship(ship)->mDemoMode == 2 /* ship->checkSalvageDemo() */) {
        if (mProcVar2 == 0 && (Link07::ship(ship)->mStateFlag & 0x40000) /* ship->checkCraneUpEnd() */) {
            mProcVar2 = 1;
            s32 anm;
            if (Link07::ship(ship)->mCraneBaseAngle > 0 /* ship->getCraneBaseAngle() */) {
                anm = lk_salvageKindIs1() ? Link07::ANM_SALVRGOOD : Link07::ANM_SALVRBAD;
            } else {
                anm = lk_salvageKindIs1() ? Link07::ANM_SALVLGOOD : Link07::ANM_SALVLBAD;
            }
            mModeFlg = (mModeFlg & ~0x100u) | 0x400;
            setSingleMoveAnime(anm, 1.0f, 0.0f, -1, 5.0f);
        } else if (mProcVar6 == 0) {
            if (Link07::ship(ship)->mCraneBaseAngle > 0) {
                setSingleMoveAnime(Link07::ANM_SALVRWAIT, 1.0f, 0.0f, -1, 5.0f);
                mProcVar6 = 3;
            } else {
                setSingleMoveAnime(Link07::ANM_SALVLWAIT, 1.0f, 0.0f, -1, 5.0f);
                mProcVar6 = 2;
            }
        }
    } else {
        if (dComIfGp_getDoStatus_l() == 0) {
            dComIfGp_setDoStatus_l(0x40); /* HD */
        }
        Link07_setShipBStatus();
        if (changeShipEndProc()) {
            return TRUE;
        }
        if (mProcVar6 == 3 && Link07::ship(ship)->mCraneBaseAngle < 0) {
            mProcVar6 = 0;
            setSingleMoveAnime(Link07::ANM_SALVLR, 1.0f, 0.0f, -1, 5.0f);
            mModeFlg = (mModeFlg & ~0x100u) | 0x400;
            mProcVar7 = 2;
        } else if (mProcVar6 == 2 && Link07::ship(ship)->mCraneBaseAngle > 0) {
            mProcVar6 = 0;
            setSingleMoveAnime(Link07::ANM_SALVLR, -1.0f, 0.0f, -1, 5.0f);
            mModeFlg = (mModeFlg & ~0x100u) | 0x400;
            mProcVar7 = 3;
        } else if (mProcVar6 == 0) {
            f32 rate = mFrameCtrlUnder[0].getRate();
            s32 side = mProcVar7;
            if (std::fabs(rate) < 0.01f) {
                if (side == 3) {
                    setSingleMoveAnime(Link07::ANM_SALVRWAIT, 1.0f, 0.0f, -1, 5.0f);
                    mProcVar6 = 3;
                } else {
                    setSingleMoveAnime(Link07::ANM_SALVLWAIT, 1.0f, 0.0f, -1, 5.0f);
                    mProcVar6 = 2;
                }
                mModeFlg = (mModeFlg | 0x100) & ~0x400u;
            } else if ((side == 3 && Link07::ship(ship)->mCraneBaseAngle < 0) ||
                       (side == 2 && Link07::ship(ship)->mCraneBaseAngle > 0)) {
                mFrameCtrlUnder[0].setRate(-rate);
                if (mProcVar7 == 3) {
                    mProcVar7 = 2;
                } else {
                    mProcVar7 = 3;
                }
            }
        } else {
            s16 cnt = Link07::ship(ship)->mRopeCnt;
            if (cnt == 0xFA /* ship->checkRopeCntMax() */) {
                setTextureAnime(9, 0);
            } else if (cnt > 0x14 /* ship->checkRopeDownStart() */) {
                setTextureAnime(6, 0);
            } else {
                setTextureAnime(0, 0);
            }
        }
    }
    u32 flg = mModeFlg;
    if ((flg & 0x100) || mProcVar6 == 0) {
        mModeFlg = flg | 0x08000080;
    } else {
        mModeFlg = flg & ~0x08000080u;
    }
    setShipRidePos(1);
    return TRUE;
}

/* 02433BB8 */
BOOL daPy_lk_c::procShipGetOff() {
    u32 ship = dComIfGp_getShipActor_l();
    if (ship == 0) {
        return checkNextMode(0);
    }
    if (mProcVar6 == 0) {
        current.pos.y = current.pos.y + (Link07::ship(ship)->current.pos.y - m35A0);
        cLib_chaseF(&current.pos.y, Link07::ship(ship)->current.pos.y + 35.0f /* l_ship_ledge.y */, 4.0f);
        m35A0 = Link07::ship(ship)->current.pos.y;
        s16 target = cLib_targetAngleY(&current.pos, &m370C);
        if (cLib_distanceAngleS(target, shape_angle.y) >= 0x4000) {
            setSingleMoveAnime(Link07::ANM_JMPST, 0.8f, 1.0f, 5, 1.0f);
            // HD: HIO folded

            speed.y = 8.0f;
            gravity = -2.5f;
            mProcVar6 = 1;
            mNormalSpeed = 8.0f;
            mRootMoveMode = 1;
            Link07::ship(ship)->setGetOffSecond(); /* ship->setGetOffSecond() */
            mModeFlg = mModeFlg | 2;               /* ModeFlg_MIDAIR */
        }
    } else {
        s32 staff = mStaffIdx;
        mRootMoveMode = 1;
        dComIfGp_evmng_cutEnd(staff);
        if (LK_mAcchChkGroundHit()) {
            changeLandProc(1.3f);
        } else if (checkFanGlideProc(0)) {
            return TRUE;
        } else if (speed.y < -gravity) {
            procFall_init(0, 7.0f);
            setTextureAnime(0x37, 0);
        }
    }
    return TRUE;
}

/* 02433D88 */
BOOL daPy_lk_c::procShipRestart() {
    if (dComIfGp_getShipActor_l() == 0) {
        return checkNextMode(0);
    }
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        procShipPaddle_init();
    }
    setShipRidePos(1);
    return TRUE;
}

/* ---- rope ---- */
#define mRoofChkPos (gabi::at<dBgS_RoofChk>(gabi::ea(mRoofChk))->m_pos) /* mRoofChk's position (+0x38) */

/* 02433E0C */
f32 daPy_lk_c::checkRopeRoofHit(s16 angle) {
    f32 x = gabi::fnmsubs(15.0f, cM_ssin(angle), current.pos.x);
    f32 z = gabi::fnmsubs(15.0f, cM_scos(angle), current.pos.z);
    mRoofChkPos.y = current.pos.y;
    mRoofChkPos.x = x;
    mRoofChkPos.z = z;
    return (f32)Link07_roofHeight(dComIfG_Bgsp(), mRoofChk);
}

/* 02433E8C */
int daPy_lk_c::changeRopeEndProc(int fall) {

    // HD: no letting go on the stage "ADMumi" (sead::SafeString comparison with the start stage name)

    {
        gabi::Local<SafeString> name;                  /* sp+0x08 */
        gabi::Local<SafeString> stage;                 /* sp+0x10 */
        name->mTextPtr = gabi::guest_addr("ADMumi"); /* "ADMumi" */
        name->__vtbl = gc_tu.safeString;
        dComIfG_inf_c* play = Link07::gameInfo();
        stage->__vtbl = gc_tu.safeString;
        stage->mTextPtr = gabi::ea(play) + 0x5134; /* dComIfGp_getStartStageName() */
        gabi::call_ptr(gabi::load<u32>(name->__vtbl + 0x14), name.get());
        gabi::call_ptr(gabi::load<u32>(name->__vtbl + 0x14), name.get());
        u32 a = name->mTextPtr;
        gabi::call_ptr(gabi::load<u32>(stage->__vtbl + 0x14), stage.get());
        u32 b = stage->mTextPtr;
        if (a == b) {
            return FALSE;
        }
        u32 p = name->mTextPtr;
        u32 q = stage->mTextPtr;
        for (u32 n = 0x40001; n != 0; n--) {
            u8 c = gabi::load<u8>(p);
            if (c != gabi::load<u8>(q)) {
                break;
            }
            if (c == 0) {
                return FALSE;
            }
            p++;
            q++;
        }
    }
    dComIfGp_setDoStatus_l(Link07::dActStts_LET_GO_ROPE_e);
    if ((mItemTrigger & 3) /* doTrigger() || cancelTrigger() */ ||
        (!gabi::call_ptr<BOOL>(gabi::load<u32>(__vtbl + 0xD4), this) /* checkRopeTag() (HD: virtual) */ &&
         itemTrigger())) {
        freeRopeItem();
        LK_voiceStart(6);
        if ((mItemTrigger & 2) && !checkBossGomaStage()) {
            setAnimeEquipSword(0);
        }
        if (fall != 0) {
            procFall_init(1, 6.0f);
            // HD: HIO folded
        }
        mNoResetFlg0 = mNoResetFlg0 | 0x400000;
        setNoResetFlg1(noResetFlg1() | 0x8000000);
        return TRUE;
    }
    return FALSE;
}

/* 02434078 */
BOOL daPy_lk_c::procRopeUpHang_init() {
    commonProcInit(Link07::daPyProc_ROPE_UP_HANG_e);
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_UNK800000_e);
    setSingleMoveAnime(Link07::ANM_VJMP, 1.0f, 10.0f, -1, 3.0f);
    s16 a = (s16)(m352C + 0x8000);
    mNormalSpeed = 0.0f;
    shape_angle.y = a;
    gravity = 0.0f;
    current.pos.y = current.pos.y - 80.0f;
    current.angle.y = a;
    speed.y = 0.0f;
    return TRUE;
}

/* 02434120 */
int daPy_lk_c::changeRopeToHangProc() {
    if (mProcVar6 == 0) {
        return FALSE;
    }
    f32 s = cM_ssin(shape_angle.y);
    f32 c = cM_scos(shape_angle.y);
    gabi::Local<cXyz> start; /* sp+0x08 */
    gabi::Local<cXyz> end;   /* sp+0x14 */
    f32 sx = gabi::fnmsubs(20.0f, s, mRopePos.x);
    f32 sz = gabi::fnmsubs(20.0f, c, mRopePos.z);
    f32 sy = mRopePos.y;
    start->x = sx;
    end->y = sy;
    end->x = gabi::fmadds(50.0f, s, sx);
    start->z = sz;
    end->z = gabi::fmadds(50.0f, c, sz);
    start->y = sy;
    dBgS_LinChk_Set(mLinkLinChk, start, end, this);
    if (!cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk)) {
        return FALSE;
    }
    u32 pla = dBgS_GetTriPla_l(mLinkLinChkPoly);
    if (pla == 0) {
        // HD: NULL check

        return FALSE;
    }
    s16 a = cM_atan2s(gabi::at<cM3dGPla>(pla)->mNormal.x, gabi::at<cM3dGPla>(pla)->mNormal.z);
    if (cLib_distanceAngleS(a, (s16)(shape_angle.y + 0x8000)) > 0x2000) {
        return FALSE;
    }
    m352C = a;
    procRopeUpHang_init();
    return TRUE;
}

/* 02434260 */
BOOL daPy_lk_c::checkRopeSwingWall(cXyz* start, cXyz* end, s16* swing, f32* angle) {
    /* function-local statics: dynamic_scale (0.25) and particle_scale (0.75), guard words first */
    if (l_rope_scales.mDynamicsGuard == 0) {
        l_rope_scales.mDynamicsGuard = 1;
        l_rope_scales.mDynamics.y = 0.25f;
        l_rope_scales.mDynamics.z = 0.25f;
        l_rope_scales.mDynamics.x = 0.25f;
    }
    if (l_rope_scales.mParticleGuard == 0) {
        l_rope_scales.mParticleGuard = 1;
        l_rope_scales.mParticle.y = 0.75f;
        l_rope_scales.mParticle.z = 0.75f;
        l_rope_scales.mParticle.x = 0.75f;
    }
    dBgS_LinChk_Set(mLinkLinChk, start, end, this);
    if (!cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk)) {
        return FALSE;
    }
    f32 s = (f32)(-(s32)*gabi::at<be<s16>>(gabi::ea(swing))) / (f32)mProcVar2;
    if (s > 1.0f) {
        s = 1.0f;
    } else if (s < -1.0f) {
        s = -1.0f;
    }
    be<f32>* ang = gabi::at<be<f32>>(gabi::ea(angle));
    f64 a;
    if (*ang > 0.0f) {
        f64 r = Link07_sqrtUnrounded(gabi::fnmsubs(s, s, 1.0f));
        a = Link07_atan2Unrounded(s, -r);
    } else {
        f64 r = Link07_sqrtUnrounded(gabi::fnmsubs(s, s, 1.0f));
        a = Link07_atan2Unrounded(s, r);
    }
    *ang = (f32)a;
    m35A8 = (f32)(a / (f64)(f32)m35A4);
    Link07::FootEffect* fe = gabi::at<Link07::FootEffect>(
        gabi::ea(mFootEffect) + sizeof(Link07::FootEffect)); /* mFootEffect[1] (daPy_footEffect_c, 0x4C) */
    if (fe->mID != -1) {                                     /* getID() */
        fe->mSmokeCallback.remove();                         /* smoke callback remove() */
        fe->mOtherCallback.remove();                         /* other callback remove() */
    }
    u32 pla = dBgS_GetTriPla_l(mLinkLinChkPoly);
    if (pla == 0) {
        // HD: NULL check

        return FALSE;
    }
    gabi::Local<cXyz> scaled; /* sp+0x38 */
    gabi::Local<cXyz> pos;    /* sp+0x2C */
    cXyz_ml(gabi::at<cXyz>(pla), scaled, 10.0f);
    cXyz_pl(&mLinkLinChkCross, pos, scaled);
    lk_xyz_copy(&fe->mPos, pos); /* setPos() */
    gabi::Local<cXyz> xz;        /* sp+0x20 */
    xz->x = gabi::at<cM3dGPla>(pla)->mNormal.x;
    xz->z = gabi::at<cM3dGPla>(pla)->mNormal.z;
    xz->y = 0.0f;
    f64 lxz = Link07_sqrtUnrounded(PSVECSquareMag(xz));
    s16 ax = Link07_atan2sUnrounded(lxz, gabi::at<cM3dGPla>(pla)->mNormal.y);
    s16 ay = cM_atan2s(gabi::at<cM3dGPla>(pla)->mNormal.x, gabi::at<cM3dGPla>(pla)->mNormal.z);
    fe->mAngle.x = ax; /* setAngle() */
    fe->mAngle.y = ay;
    fe->mAngle.z = 0;
    s8 room = current.roomNo;
    dPa_control_c* pa = dComIfGp_getParticle();
    u32 em = gabi::ea(dPa_control_set(pa, 3, Link07::ID_AK_JT_ELEMENTSMOKE00, &fe->mPos, &fe->mAngle, nullptr,
                                      0xA0, gabi::at<dPa_levelEcallBack>(gabi::ea(fe)), room, nullptr,
                                      nullptr, nullptr));
    if (em != 0) {
        gabi::at<Link07::Emitter>(em)->mSpread = 1.0f; /* setSpread() */
        gabi::at<Link07::Emitter>(em)->mRate = 8.0f;   /* setRate() */
        gabi::at<Link07::Emitter>(em)->mGlobalDynamicsScale = l_rope_scales.mDynamics;
        gabi::at<Link07::Emitter>(em)->mGlobalParticleScale = l_rope_scales.mParticle;
    }
    return TRUE;
}

enum : u32 {
    LK_HD_02416FA8 = 0x02416FA8, /* unnamed by the matcher: HD, called after the rope aim speed boost */
};
/* mSightPacket lock update when the target is hookable (getLockFlg/incFrame/checkSEFrame/onLockFlg) */
static inline void lk_sight_lock(u32 sp) {
    if (gabi::at<Link07::SightPacket>(sp)->mLockFlag != 0) {
        /* true60: the lock's frame count (the indicator sound every 26 frames) counts 30 Hz frames
         * (the 30 Hz timer rule; per step it repeated every 13 frames at N 2: prope8 frame 106) */
        if (!lk07_sightCounts())
            return;
        u8 f = (u8)(gabi::at<Link07::SightPacket>(sp)->mFrame + 1);
        if (f == 0x1A) {
            gabi::at<Link07::SightPacket>(sp)->mFrame = 0;
            Link07_seStartSystem(Link07::JA_SE_INDICATOR_1);
        } else {
            gabi::at<Link07::SightPacket>(sp)->mFrame = f;
            if (f == 0) {
                Link07_seStartSystem(Link07::JA_SE_INDICATOR_1);
            }
        }
    } else {
        gabi::at<Link07::SightPacket>(sp)->mFrame = 0;
        gabi::at<Link07::SightPacket>(sp)->mLockFlag = 1;
        Link07_seStartSystem(Link07::JA_SE_INDICATOR_1);
    }
}

/* 02434E64 */
BOOL daPy_lk_c::checkHangRopeActorNull() {
    if (mActorKeepRope.mActor == nullptr) {
        if (gabi::call_ptr<BOOL>(gabi::load<u32>(__vtbl + 0xD4), this) /* checkRopeTag() (HD: virtual) */) {
            mEquipItem = Link07::daPyItem_NONE_e;
        }
        procFall_init(1, 6.0f);
        // HD: HIO folded

        mNoResetFlg0 = mNoResetFlg0 | 0x400000;
        setNoResetFlg1(noResetFlg1() | 0x8000000);
        return TRUE;
    }
    return FALSE;
}

/* 02434F04 */
int daPy_lk_c::specialRopeHangUp() {
    if (!checkSpecialRope()) {
        return FALSE;
    }
    if (shape_angle.y < 0x4000) {
        current.pos.z = -15.8f;
        shape_angle.y = 0;
        m352C = (s16)0x8000;
    } else {
        current.pos.z = 15.8f;
        shape_angle.y = -0x8000;
        m352C = 0;
    }
    current.pos.x = 361.4f;
    current.pos.y = 4464.8f;
    old.pos.x = current.pos.x;
    old.pos.y = current.pos.y;
    old.pos.z = current.pos.z;
    current.angle.y = shape_angle.y;
    lk_xyz_copy(&m3724, &current.pos);
    setSingleMoveAnime(Link07::ANM_VJMP, 1.0f, 10.0f, -1, 3.0f);
    return procHangStart_init();
}

/* 024350A0 */
BOOL daPy_lk_c::procRopeSubject() {
    lk07_boostUnapply(this); /* true60: the last step's aim boost off (lk07_boostApply) */
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    u32 rope = gabi::ea(mActorKeepEquip.mActor.get());
    u32 param = gabi::at<fopAc_ac_c>(rope)->mParameters; /* fopAcM_GetParam(rope) */
    be<u32>* status = &Link07::gameInfo()->play.mPlayerStatus[0][0];
    if (param == 0) {
        *status = *status & ~0x40000u;
    } else {
        *status = *status | 0x40000;
    }
    if (LK_checkAttentionLock()) {
        setSpeedAndAngleAtn();
    } else if (Link07::upperHeap(this, 2).mIdx != 0xE2) { /* HD */
        setSpeedAndAngleAtnActor();
    }
    if (checkNextMode(0)) {
        return TRUE;
    }
    if (setBodyAngleToCamera()) {
        if (mBodyAngle.x > 0) { /* mBodyAngle.x */
            mBodyAngle.x = 0;
        }
        gabi::Local<cXyz> sight; /* sp+0x08 */
        checkSightLine(2200.0f, sight.get());
        u32 sp = LK_sightPacket;
        gabi::at<Link07::SightPacket>(sp)->mDrawFlag = 1; /* onDrawFlg() */
        lk_sight_setPos(sp, gabi::ea(sight.get()));
        if (Link07_setRopeTargetPos(rope, sight.get(), &m3600, &m3604)) {
            gabi::at<Link07::SightPacket>(sp)->mDrawFlag = 1;
            if (lk07_sightDecides()) /* true60 */
                lk_sight_lock(sp);
        } else if (lk07_sightDecides()) {
            gabi::at<Link07::SightPacket>(sp)->mLockFlag = 0; /* offLockFlg() */
        }
    }
    lk07_boostApply(this); /* HD: mNormalSpeed *= 1.2 (true60: lk07_boostApply) */
    setBlendSubjectMoveAnimeHD();
    return TRUE;
}

/* true60 (the 30 Hz timer rule and 6): procRopeReady at a step of dt. The 30 Hz frame pulls Link towards the rope's
 * point m370C by the pull speed m35A0 (chased to 50 by 5 a frame: v += a, p += v, a semi-implicit step) and starts the
 * swing once the frame-start distance is at most twice the speed (len <= 2 m35A0: the next frame's pull would pass the
 * point). The swing's rope length (procRopeSwing_init: the distance left) and with it the swing's period and lowest
 * point follow from where that decision falls, so the decision stays on the frame grid (prope6: a per-step pull at the
 * frame's rate and a per-step decision gave a 11.4 shorter rope, a 2.5 % faster swing, a 97.9 gap at frame 300):
 * each step chases m35A0 by 5 dt (cLib_chaseF scales its step) and pulls by its share m35A0 dt + dv (1 - dt) / 2 (the exact-arc term: the N steps
 * pull the frame's m35A0 in total, along the same line, the point fixed within the frame: the rope actor runs on tick30),
 * the move and the swing decision take the frame-start distance and the frame-end speed (the 30 Hz frame's values), the
 * swing starts on the frame's tick30 step. Host memory, Link only. */
struct Lk07RopeReady {
    f64 len0; /* the frame-start distance */
    f32 mEnd; /* the frame-end pull speed */
    uint32_t stamp;
    bool valid, frameEnd;
};
static Lk07RopeReady s_lk07RopeReady;
static inline BOOL lk07_ropeReadyStep(daPy_lk_c* t, cXyz* d, f64 len) {
    const f32 dt = t60::dt();
    Lk07RopeReady& r = s_lk07RopeReady;
    const uint32_t now = t60_step_counter();
    if (!r.valid || now - r.stamp != 1 || r.frameEnd) { /* the frame's first step in this proc */
        r.len0 = len;
        f32 m0 = t->m35A0;
        r.mEnd = m0 < 50.0f ? (m0 + 5.0f > 50.0f ? 50.0f : m0 + 5.0f) : (m0 - 5.0f < 50.0f ? 50.0f : m0 - 5.0f);
    }
    r.stamp = now;
    r.valid = true;
    r.frameEnd = t60::tick30();
    const f32 before = t->m35A0;
    cLib_chaseF(&t->m35A0, 50.0f, 5.0f); /* the step is dt x 5 centrally (cLib_chaseF) */
    if (r.frameEnd) {
        t->m35A0 = r.mEnd; /* the frame's chase (5 dt per step sums to 5: rounding only) */
    }
    const f32 m = t->m35A0;
    t->shape_angle.x = (s16)gabi::ftoi((f32)t->mProcVar2 * m * 0.025f);
    if (r.len0 > (f64)r.mEnd) {
        f32 share = m * dt + (m - before) * (1.0f - dt) * 0.5f;
        if (len > (f64)share) {
            gabi::Local<cXyz> step;
            cXyz_ml(d, step, (f32)((f64)share / len));
            PSVECAdd(&t->current.pos, step, &t->current.pos);
        }
    }
    if (r.frameEnd && !(r.len0 > (f64)(r.mEnd + r.mEnd))) {
        r.valid = false;
        t->procRopeSwing_init(t->mActorKeepEquip.mActor.get(), (s16)t->shape_angle.x);
    }
    return TRUE;
}

/* 024352F4 */
BOOL daPy_lk_c::procRopeReady() {
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    u32 rope = gabi::ea(mActorKeepEquip.mActor.get());
    lk_xyz_copy(&mRopePos, &gabi::at<fopAc_ac_c>(rope)->current.pos);
    m370C.x = mRopePos.x;
    m370C.z = mRopePos.z;
    gabi::Local<cXyz> d0; /* sp+0x1C */
    gabi::Local<cXyz> d;  /* sp+0x10 */
    cXyz_mi(&m370C, d0, &current.pos);
    lk_xyz_copy(d, d0);
    f64 len = Link07_sqrtUnrounded(PSVECSquareMag(d));
    if (t60::dt() != 1.0f) {
        return lk07_ropeReadyStep(this, d, len);
    }
    cLib_chaseF(&m35A0, 50.0f, 5.0f);
    shape_angle.x = (s16)gabi::ftoi((f32)mProcVar2 * m35A0 * 0.025f);
    if (len > (f64)(f32)m35A0) {
        gabi::Local<cXyz> step; /* sp+0x28 */
        cXyz_ml(d, step, (f32)((f64)(f32)m35A0 / len));
        PSVECAdd(&current.pos, step, &current.pos);
    }
    f32 m = m35A0;
    if (!(len > (f64)(m + m))) {
        procRopeSwing_init(mActorKeepEquip.mActor.get(), (s16)shape_angle.x);
    }
    return TRUE;
}

#define mGndChkPos (gabi::at<dBgS_GndChk>(gabi::ea(mGndChk))->m_pos) /* mGndChk's position (dBgS_GndChk + 0x24) */

/* 02435458 */
BOOL daPy_lk_c::procRopeHangWait_init(int mode) {
    commonProcInit(Link07::daPyProc_ROPE_HANG_WAIT_e);
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    current.pos.x = mRopePos.x;
    current.pos.z = mRopePos.z;
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_UNK800000_e);
    gravity = 0.0f;
    if (mode == 0) {
        mProcVar0 = 0x5A;
        // HD: HIO folded

        setSingleMoveAnime(Link07::ANM_ROPECATCH, 1.0f, (f32)mFrameCtrlUnder[0].getEnd() - 0.001f, -1, 4.0f);
        setTextureAnime(2, 0);
    } else {
        mProcVar0 = -1;
        setSingleMoveAnime(Link07::ANM_ROPEWAIT, 0.5f, 0.0f, -1, 4.0f);
    }
    mProcVar2 = 0;
    return TRUE;
}

/* 0243656C */
BOOL daPy_lk_c::procRopeUp_init() {
    fopAc_ac_c* rope = mActorKeepRope.mActor;
    lk_xyz_copy(&mRopePos, &rope->current.pos);
    mProcVar6 = 0;
    f32 top;
    if (checkBossGomaStage()) {
        top = mRopePos.y - 200.0f;
    } else {
        top = mRopePos.y - 100.0f;
        f32 roof = (f32)(Link07_ropeRoofUnrounded(this, (s32)shape_angle.y) - 60.0);
        if (roof < top) {
            top = roof;
        } else if ((rope != nullptr && fpcM_GetName(rope) == Link07::fpcNm_HIMO2_e) || checkSpecialRope()) {
            mProcVar6 = 1;
        }
    }
    if (top > current.pos.y) {
        commonProcInit(Link07::daPyProc_ROPE_UP_e);
        dComIfGp_onPlayerStatus0_l(0x800000);
        setSingleMoveAnime(Link07::ANM_ROPECLIMB, 0.8f, 0.0f, -1, 1.5f); /* HD: HIO folded */
        m35A0 = top;
        mFrameCtrlUnder[0].setAttribute(0 /* EMode_NONE */);
        gravity = 0.0f;
        return TRUE;
    }
    if (specialRopeHangUp()) {
        return TRUE;
    }
    if (changeRopeToHangProc()) {
        return TRUE;
    }
    return procRopeHangWait_init(0);
}

/* 02436780 */
BOOL daPy_lk_c::procRopeDown_init() {
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    if (mActorKeepEquip.mActor != nullptr) {
        if (!(m3604 < 0.0f)) {
            m35A4 = m3600 - m3604;
        } else if (checkBossGomaStage()) {
            m35A4 = m3600 - 100.0f;
        } else {
            f32 y = m3600 - 300.0f;
            lk_xyz_copy(&mGndChkPos, &mRopePos);
            m35A4 = y;
            f64 g = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk);
            if (g > (f64)(f32)(m35A4 + -175.0f)) {
                m35A4 = (f32)(g + 175.0);
            }
        }
    } else {
        m35A4 =
            mRopePos.y -
            gabi::at<Link07::Rope3>(gabi::ea(mActorKeepRope.mActor.get()))->mPlayerMoveLength; /* himo3: getPlayerMoveLength() */
    }
    if (current.pos.y > m35A4) {
        commonProcInit(Link07::daPyProc_ROPE_DOWN_e);
        dComIfGp_onPlayerStatus0_l(0x800000);
        setSingleMoveAnime(Link07::ANM_ROPEDOWN, 1.5f, 0.0f, -1, 4.0f); /* HD: HIO folded */
        gravity = 0.0f;
        m35A0 = 0.0f;
        return TRUE;
    }
    return procRopeHangWait_init(1);
}

/* 0243692C */
BOOL daPy_lk_c::procRopeSwingStart_init() {
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    commonProcInit(Link07::daPyProc_ROPE_SWING_START_e);
    f64 sq = Link07_squareDistanceUnrounded(&mRopePos, &current.pos);
    f64 d = Link07_sqrtDoubleArgument(sq);
    f32 r = (f32)(500.0 / d);
    m35A0 = (f32)d;
    if (r > 1.0f) {
        r = 1.0f;
    }
    m35A4 = r;
    setSingleMoveAnime(Link07::ANM_ROPESWINGB, 1.0f, 0.0f, -1, 20.0f);
    mProcVar2 = (s16)gabi::ftoi(2048.0f * m35A4);
    if (checkSpecialRope()) {
        mProcVar2 = (s16)gabi::ftoi((f32)mProcVar2 * 0.125f);
    }
    gravity = 0.0f;
    mProcVar0 = 0;
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    dComIfGp_onPlayerStatus0_l(0x800000);
    return TRUE;
}

/* 02436AB4 */
BOOL daPy_lk_c::procRopeHangWait() {
    dComIfGp_setRStatus_l(Link07::dActStts_STOP_e);
    if (mProcVar0 > 0 && lkT60_countStep()) { /* true60: a 30 Hz frame count, on the frame's first step (first-step AI-timer for Link;
                                                * count before its test: no hold) */
        mProcVar0 = mProcVar0 - 1;
    }
    if (checkHangRopeActorNull()) {
        return TRUE;
    }
    if (changeRopeEndProc(1)) {
        return TRUE;
    }
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    f32 stick = mStickDistance; /* kept across the call (GHS) */
    current.pos.x = mRopePos.x;
    current.pos.z = mRopePos.z;
    s16 target = 0;
    if (stick > 0.05f) {
        s32 dir = getDirectionFromAngle(mStickAngle);
        if ((mItemButton & 0x40) /* spActionButton() */ && dir == Link07::DIR_FORWARD) {
            if (std::abs((s32)mProcVar2) <= 0x80) {
                procRopeUp_init();
            }
        } else if ((mItemButton & 0x40) && dir == Link07::DIR_BACKWARD) {
            if (std::abs((s32)mProcVar2) <= 0x80) {
                procRopeDown_init();
            }
        } else if (dir == 0 || dir == 1) {
            return procRopeSwingStart_init();
        } else if (dir == 2 || dir == 3) {
            /* HD: left/right swing the hang angle with or without the action button */
            if (dir == Link07::DIR_LEFT) {
                s16 lim = (s16)gabi::ftoi(512.0f * stick);
                if (lim > mProcVar2) {
                    /* true60: the ramp of the hang turn speed, 64 x stick per frame */
                    s16 v = (s16)(mProcVar2 + lk07_share(s_lk07HangRamp, gabi::ftoi(64.0f * stick)));
                    if (v > lim) {
                        v = lim;
                    }
                    mProcVar2 = v;
                    target = v;
                } else {
                    target = lim;
                }
            } else {
                s16 lim = (s16)gabi::ftoi(-512.0f * stick);
                if (lim < mProcVar2) {
                    s16 v = (s16)(mProcVar2 - lk07_share(s_lk07HangRamp, gabi::ftoi(64.0f * stick)));
                    if (v < lim) {
                        v = lim;
                    }
                    mProcVar2 = v;
                    target = v;
                } else {
                    target = lim;
                }
            }
            if (mProcVar0 != -1) {
                mProcVar0 = -1;
                setSingleMoveAnime(Link07::ANM_ROPEWAIT, 0.5f, 0.0f, -1, 6.0f); /* HD: HIO folded */
            }
        }
    } else if (mProcVar0 == 0) {
        mProcVar0 = -1;
        setSingleMoveAnime(Link07::ANM_ROPEWAIT, 0.5f, 0.0f, -1, 6.0f);
    }
    cLib_addCalcAngleS(&mProcVar2, target, 3, 0x40, 0x10);
    f64 roof;
    if (mProcVar2 > 0) {
        roof = Link07_ropeRoofUnrounded(this, (s32)(s16)(shape_angle.y + 0x2000));
    } else {
        roof = Link07_ropeRoofUnrounded(this, (s32)(s16)(shape_angle.y - 0x2000));
    }
    if ((f32)(roof + -55.0f) > current.pos.y) {
        s16 a = (s16)(shape_angle.y + lk07_share(s_lk07HangTurn, mProcVar2)); /* true60: the turn mProcVar2 per frame */
        shape_angle.y = a;
        current.angle.y = a;
    }
    return TRUE;
}

enum : u32 {
    LK_HD_setSpeedAndAngleAtnActor2 = 0x02419CC8, /* unnamed by the matcher: an HD copy of setSpeedAndAngleAtnActor */
};

/* 02436E6C */
BOOL daPy_lk_c::procRopeUp() {
    dComIfGp_setRStatus_l(Link07::dActStts_STOP_e);
    if (checkHangRopeActorNull()) {
        return TRUE;
    }
    if (changeRopeEndProc(1)) {
        return TRUE;
    }
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    current.pos.x = mRopePos.x;
    current.pos.z = mRopePos.z;
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        s32 dir = getDirectionFromAngle(mStickAngle);
        if (!(mStickDistance > 0.05f)) {
            procRopeHangWait_init(0);
        } else if (!(mItemButton & 0x40) /* !spActionButton() */) {
            procRopeSwingStart_init();
        } else if (dir == Link07::DIR_BACKWARD) {
            procRopeDown_init();
        } else if (dir == Link07::DIR_FORWARD) {
            if (m35A0 > current.pos.y) {
                setSingleMoveAnime(Link07::ANM_ROPECLIMB, 0.8f, 0.0f, -1, -1.0f); /* HD: HIO folded */
                mFrameCtrlUnder[0].setAttribute(0 /* EMode_NONE */);
            } else if (!specialRopeHangUp()) {
                procRopeHangWait_init(0);
            }
        } else {
            procRopeHangWait_init(0);
        }
    } else {
        cLib_chaseF(&current.pos.y, m35A0, 5.0f);
        if (!(mFrameCtrlUnder[0].getFrame() < 12.0f)) {
            setResetFlg0(resetFlg0() | 4 /* daPyRFlg0_ROPE_GRAB_RIGHT_HAND */);
        }
    }
    return TRUE;
}

/* 02437000 */
BOOL daPy_lk_c::procRopeDown() {
    dComIfGp_setRStatus_l(Link07::dActStts_STOP_e);
    if (checkHangRopeActorNull()) {
        return TRUE;
    }
    if (changeRopeEndProc(1)) {
        return TRUE;
    }
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    current.pos.x = mRopePos.x;
    current.pos.z = mRopePos.z;
    s32 dir = getDirectionFromAngle(mStickAngle);
    if (!(mStickDistance > 0.05f)) {
        procRopeHangWait_init(1);
    } else if (!(mItemButton & 0x40) /* !spActionButton() */) {
        procRopeSwingStart_init();
    } else if (dir == Link07::DIR_FORWARD) {
        procRopeUp_init();
    } else if (dir == Link07::DIR_BACKWARD) {
        f32 v = m35A0 + 1.5f;
        if (v > 27.0f) { /* HD: HIO folded */
            v = 27.0f;
        }
        m35A0 = v;
        if (cLib_chaseF(&current.pos.y, m35A4, v)) {
            procRopeHangWait_init(1);
        }
    } else {
        procRopeHangWait_init(1);
    }
    return TRUE;
}

/* 02437134 */
BOOL daPy_lk_c::procRopeSwingStart() {
    dComIfGp_setRStatus_l(Link07::dActStts_STOP_e);
    gabi::Local<cXyz> offset; /* sp+0x10 */
    offset->x = 0.0f;
    offset->z = 0.0f;
    offset->y = -m35A0;
    if (checkHangRopeActorNull()) {
        return TRUE;
    }
    if (!changeRopeEndProc(1)) {
        lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
        if (mProcVar0 == 1) {
            if (!cLib_addCalcAngleS(&shape_angle.x, mProcVar2, 5, 0x180, 0x40)) {
                Link07_initRopeSwingWord(this, 0, (s32)shape_angle.x);
            }
        } else if (!cLib_addCalcAngleS(&shape_angle.x, mProcVar2, 5, 0xA0, 0x40)) {
            if (mProcVar2 > 0) {
                setSingleMoveAnime(Link07::ANM_ROPESWINGF, 1.0f, 0.0f, -1, 10.0f);
                mProcVar2 = (s16)gabi::ftoi(-4096.0f * m35A4);
            } else {
                setSingleMoveAnime(Link07::ANM_ROPESWINGB, 1.0f, 0.0f, -1, 10.0f);
                mProcVar2 = (s16)gabi::ftoi(4096.0f * m35A4);
            }
            mProcVar0 = 1;
            if (checkSpecialRope()) {
                mProcVar2 = (s16)gabi::ftoi((f32)mProcVar2 * 0.125f);
            }
        }
        if (mAcch.ChkWallHit()) {
            Link07_initRopeSwingWord(this, 0, (s32)shape_angle.x);
        }
    }
    mDoMtx_stack_c::transS(mRopePos.x, mRopePos.y, mRopePos.z);
    mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), shape_angle.x, shape_angle.y, 0);
    PSMTXMultVec(mDoMtx_stack_c::get(), offset, &current.pos);
    return TRUE;
}

/* 02437398 */
BOOL daPy_lk_c::procRopeMove() {
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    if (fopAcM_GetParam(mActorKeepEquip.mActor.get()) == 0 /* fopAcM_GetParam() */ &&
        gabi::call_ptr<BOOL>(gabi::at<Link07::PlayerVtable>(__vtbl)->mCheckRopeReadyAnime,
                             this) /* checkRopeReadyAnime() (HD: virtual) */) {
        if (mpAttnActorLockOn != nullptr) {
            Link07_setSpeedAndAngleAtnActorHD(this);
        } else if (m355E == 0 && !lk_attentionLock(mpAttention)) {
            resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
        } else {
            setSpeedAndAngleAtn();
        }
    }
    if (checkNextMode(0)) {
        return TRUE;
    }
    f32 morf = -1.0f;
    if (std::fabs((f32)mNormalSpeed) < 0.001f) {
        mModeFlg = mModeFlg | 1;
        if (mDirection != Link07::DIR_RIGHT) {
            mDirection = 3;
            morf = 2.4f; /* HD: HIO folded */
        }
    } else {
        mModeFlg = mModeFlg & ~1u;
    }
    setBlendAtnMoveAnime(morf);
    setBodyAngleXReadyAnime();
    return TRUE;
}

/* 02437530 */
BOOL daPy_lk_c::procRopeThrowCatch() {
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    BOOL lock = lk_attentionLock(mpAttention);
    be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][0];
    if (lock) {
        status = status & ~0x40000u;
    } else {
        status = status | 0x40000;
    }
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        /* true60: the wait counts 30 Hz frames and its end (== 0 right after the count) is tested on the counting step;
         * the rope's own state is checked on every step */
        const bool perFrame = lkT60_countStep(); /* first-step AI-timer for Link: the count and its end test on the first step */
        if (perFrame) {
            mProcVar0 = (s16)(mProcVar0 - 1);
        }
        u32 rope = gabi::ea(mActorKeepEquip.mActor.get());
        if (gabi::at<Link07::Rope2>(rope)->m02DC == 0 /* rope->m02DC */ || (perFrame && mProcVar0 == 0)) {
            checkNextRopeMode();
        }
    }
    return TRUE;
}

/* 02437630 */
BOOL daPy_lk_c::procRopeUpHang() {
    if (checkHangRopeActorNull()) {
        return TRUE;
    }
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    current.pos.x = mRopePos.x;
    current.pos.z = mRopePos.z;
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        lk_xyz_copy(&m3724, &mRopePos);
        m352C = (s16)(shape_angle.y + 0x8000);
        procHangStart_init();
    }
    return TRUE;
}

/* ---- boomerang, bow, hookshot subjects ---- */
/* HD: the aim procs speed Link up while aiming (mNormalSpeed *= 1.2, then the unnamed 02416FA8) */
static inline void lk_aimSpeedBoost(daPy_lk_c* t) {
    lk07_boostApply(t); /* true60: see lk07_boostApply */
    t->setBlendSubjectMoveAnimeHD();
}

/* 024376D8 */
BOOL daPy_lk_c::procBoomerangSubject() {
    lk07_boostUnapply(this); /* true60: the last step's aim boost off (lk07_boostApply) */
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    if (Link07::upperHeap(this, 2).mIdx == 0x35 /* checkBoomerangReadyAnime() */) {
        dComIfGp_setDoStatus_l(Link07::dActStts_RETURN_e);
    }
    setShapeAngleToAtnActor();
    if (lk_attentionLock(mpAttention)) {
        setSpeedAndAngleAtn();
    } else {
        setSpeedAndAngleAtnActor(); /* HD */
    }
    if (checkNextMode(0)) {
        gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 0; /* mSightPacket.offDrawFlg() */
        return TRUE;
    }
    if (setBodyAngleToCamera()) {
        u32 boomerang = gabi::ea(mActorKeepEquip.mActor.get());
        if (boomerang != 0) {
            gabi::Local<cXyz> sight; /* sp+0x08 */
            f64 flyMax = Link07_getBoomerangFlyMax(boomerang);
            Link07_checkSightLineUnrounded(this, flyMax, sight.get());
            lk_sight_setPos(LK_sightPacket, gabi::ea(sight.get()));
            gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 1; /* onDrawFlg() */
        }
    }
    lk_aimSpeedBoost(this);
    return TRUE;
}

/* 02437810 */
BOOL daPy_lk_c::procBoomerangMove() {
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    if (mpAttnActorLockOn != nullptr) {
        Link07_setSpeedAndAngleAtnActorHD(this);
    } else {
        setSpeedAndAngleAtn();
    }
    if (checkNextMode(0)) {
        return TRUE;
    }
    f32 morf = -1.0f;
    if (std::fabs((f32)mNormalSpeed) < 0.001f) {
        mModeFlg = mModeFlg | 1;
        if (mDirection != Link07::DIR_RIGHT) {
            mDirection = 3;
            morf = 2.4f; /* HD: HIO folded */
        }
    } else {
        mModeFlg = mModeFlg & ~1u;
    }
    setBlendAtnMoveAnime(morf);
    setBodyAngleXReadyAnime();
    return TRUE;
}

/* 02437900 */
BOOL daPy_lk_c::procBoomerangCatch() {
    /* true60 (d_a_player_waitturn_t60.h): the frame's start / turn for MOVE's catch-up below */
    const bool lkT60Bt = lkT60_waitTurnStep() && !lkT60_grabTurnNegctrl();
    if (lkT60Bt) {
        lkT60_waitTurnBegin(current.angle.y, shape_angle.y, (f32)mNormalSpeed);
        lkT60_waitTurnNoteAtn(mDirection, mMaxNormalSpeed, m3598); /* */
    }
    const bool lkT60BtAtn = lk_attentionLock(mpAttention);
    if (lkT60BtAtn) {
        setSpeedAndAngleAtn();
    } else {
        setSpeedAndAngleNormal(0xBB8); /* HD: HIO folded */
    }
    if (lkT60Bt)
        lkT60_waitTurnEnd(current.angle.y, shape_angle.y, (f32)mNormalSpeed);
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
    }
    if (checkNextMode(0) && lkT60Bt) {
        if (const LkT60WaitTurn* ta = lkT60_atnMoveTurnCatchUp(gabi::ea(&mCurProc), (s32)mCurProc, current.angle.y,
                                                                       shape_angle.y, (f32)mNormalSpeed)) {
            /* true60 (d_a_player_waitturn_t60.h): the entered ATN_MOVE's body is held on the frame's
             * later steps: this step turns the whole frame's share from the frame's start at dt 1, then sets the init's
             * blend again from A's state (direction, max speed, m3598; the band test at the frame end) */
            f32 previousDt = t60_set_dt(1.0f);
            current.angle.y = ta->angle;
            shape_angle.y = ta->shape;
            mNormalSpeed = ta->speed;
            mDirection = ta->dir;
            mMaxNormalSpeed = ta->maxSpeed;
            if (lkT60BtAtn) {
                setSpeedAndAngleAtn();
            } else {
                setSpeedAndAngleNormal(0xBB8);
            }
            mMaxNormalSpeed = kLkT60AtnMaxNormalSpeed;
            m3598 = ta->m3598;
            u32 previousTick30 = lkT60_frameEndBegin();
            setBlendAtnMoveAnime(2.4f);
            lkT60_frameEndEnd(previousTick30);
            t60_set_dt(previousDt);
        } else if (const LkT60WaitTurn* t = lkT60_moveTurnCatchUp(gabi::ea(&mCurProc), (s32)mCurProc, current.angle.y,
                                                          shape_angle.y, (f32)mNormalSpeed)) {
            /* true60 (as procWait; d_a_player_waitturn_t60.h): the frame's later steps are held:
             * this step turns the whole frame's share from the frame's start at dt 1, and MOVE's blend is set
             * from it */
            f32 previousDt = t60_set_dt(1.0f);
            current.angle.y = t->angle;
            shape_angle.y = t->shape;
            mNormalSpeed = t->speed;
            if (lkT60BtAtn) {
                setSpeedAndAngleAtn();
            } else {
                setSpeedAndAngleNormal(0xBB8);
            }
            if (current.angle.y != t->angle1 || shape_angle.y != t->shape1 || (f32)mNormalSpeed != t->speed1)
                setBlendMoveAnime(-1.0f); /* the init's blend from the frame's turn; no new morf */
            t60_set_dt(previousDt);
        }
    }
    return TRUE;
}

/* 024379C0 */
BOOL daPy_lk_c::procBowSubject() {
    lk07_boostUnapply(this); /* true60: the last step's aim boost off (lk07_boostApply) */
    dComIfGp_setDoStatus_l(Link07::dActStts_RETURN_e);
    if (lk_attentionLock(mpAttention)) {
        setSpeedAndAngleAtn();
    } else {
        setSpeedAndAngleAtnActor(); /* HD */
    }
    if (!checkNextMode(0)) {
        setBodyAngleToCamera();
        lk_aimSpeedBoost(this);
        m35EC = mFrameCtrlUpper[2].getFrame();
    }
    return TRUE;
}

/* 02437A8C */
BOOL daPy_lk_c::procBowMove() {
    if (mpAttnActorLockOn != nullptr) {
        Link07_setSpeedAndAngleAtnActorHD(this);
    } else if (!lk_attentionLock(mpAttention) && mActorKeepEquip.mActor == nullptr) {
        resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
    } else {
        setSpeedAndAngleAtn();
    }
    if (!checkNextMode(0)) {
        f32 morf = -1.0f;
        if (std::fabs((f32)mNormalSpeed) < 0.001f) {
            mModeFlg = mModeFlg | 1;
            if (mDirection != Link07::DIR_RIGHT) {
                mDirection = 3;
                morf = 2.4f; /* HD: HIO folded */
            }
            current.angle.y = (s16)(shape_angle.y - 0x4000);
        } else {
            mModeFlg = mModeFlg & ~1u;
        }
        setBlendAtnMoveAnime(morf);
        setBodyAngleXReadyAnime();
        m35EC = mFrameCtrlUpper[2].getFrame();
    }
    return TRUE;
}

/* 02437C0C */
BOOL daPy_lk_c::procHookshotSubject() {
    lk07_boostUnapply(this); /* true60: the last step's aim boost off (lk07_boostApply) */
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    u32 hookshot = gabi::ea(mActorKeepEquip.mActor.get());
    if (fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot)) == 0 /* hookshot->checkWait() */) {
        dComIfGp_setDoStatus_l(Link07::dActStts_RETURN_e);
    }
    if (lk_attentionLock(mpAttention)) {
        setSpeedAndAngleAtn();
    } else if (fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot)) == 0) {
        setSpeedAndAngleAtnActor(); /* HD */
    }
    gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 0; /* mSightPacket.offDrawFlg() */
    if (!checkNextMode(0)) {
        if (fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot)) == 0 && setBodyAngleToCamera() &&
            fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot)) == 0) {
            setHookshotSight();
        }
        lk_aimSpeedBoost(this);
    }
    u32 wait = fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot));
    be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][0];
    if (wait == 0) {
        status = status & ~0x40000u;
    } else {
        status = status | 0x40000;
    }
    return TRUE;
}

/* a float copy through an FPR that the recompiled original keeps bit-exact (no SNaN quieting) */
static inline void fcpy_l(u32 dst, u32 src) { gmem_stf32(dst, gmem_ld32(src)); }

/* 02437D60 */
BOOL daPy_lk_c::procHookshotMove() {
    if (!checkItemModeActorPointer()) {
        return TRUE;
    }
    u32 hookshot = gabi::ea(mActorKeepEquip.mActor.get());
    gabi::at<Link07::SightPacket>(LK_sightPacket)->mDrawFlag = 0; /* mSightPacket.offDrawFlg() */
    if (fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot)) == 0 /* hookshot->checkWait() */) {
        if (mpAttnActorLockOn != nullptr) {
            Link07_setSpeedAndAngleAtnActorHD(this);
        } else if (m355E == 0 && !lk_attentionLock(mpAttention)) {
            resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
        } else {
            setSpeedAndAngleAtn();
        }
    }
    if (!checkNextMode(0)) {
        f32 morf = -1.0f;
        if (std::fabs((f32)mNormalSpeed) < 0.001f) {
            mModeFlg = mModeFlg | 1;
            if (mDirection != Link07::DIR_LEFT) {
                mDirection = 2;
                morf = 2.4f; /* HD: HIO folded */
            }
            current.angle.y = (s16)(shape_angle.y + 0x4000);
        } else {
            mModeFlg = mModeFlg & ~1u;
        }
        if (fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot)) == 0) {
            setBlendAtnMoveAnime(morf);
            setBodyAngleXReadyAnime();
        }
    }
    return TRUE;
}

/* 02437F00 */
BOOL daPy_lk_c::procHookshotFly() {
    if (!checkItemModeActorPointer()) {
        Link07::voiceStart(this, 10);
        return TRUE;
    }
    u32 hookshot = gabi::ea(mActorKeepEquip.mActor.get());
    if (fopAcM_GetParam(gabi::at<fopAc_ac_c>(hookshot)) != 3 /* !hookshot->checkPull() */) {
        if (gabi::at<Link07::Hookshot>(hookshot)->mShipRideFlg != 0 /* checkShipRideFlg() */ &&
            procShipJumpRide_init()) {
            return TRUE;
        }
        if (!mAcch.ChkGroundHit() && changeFrontWallTypeProc()) {
            Link07::voiceStart(this, 10);
            return TRUE;
        }
        dBgS_LinChk_Set(mLinkLinChk, &m370C, &current.pos, this);
        if (cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk)) {
            lk_xyz_copy(&current.pos, &mLinkLinChkCross);
        }
        s16 a = shape_angle.y;
        f32 x = gabi::fnmsubs(35.0f, cM_ssin(a), gabi::at<Link07::Hookshot>(hookshot)->current.pos.x);
        current.pos.x = x;
        f32 y = current.pos.y;
        f32 z = gabi::fnmsubs(35.0f, cM_scos(a), gabi::at<Link07::Hookshot>(hookshot)->current.pos.z);
        mFallStartY = y;
        m35F4 = y;
        mProcStartPos.x = x;
        mProcStartPos.z = z;
        mProcStartPos.y = y;
        current.pos.z = z;
        if (mAcch.ChkGroundHit()) {
            checkNextMode(0);
        } else {
            procFall_init(1, 0.0f);
        }
        Link07::voiceStart(this, 10);
    } else {
        shape_angle.x = gabi::at<Link07::Hookshot>(hookshot)->shape_angle.x;
        s16 ay = gabi::at<Link07::Hookshot>(hookshot)->shape_angle.y;
        shape_angle.y = ay;
        current.angle.y = ay;
        gabi::Local<cXyz> move; /* sp+0x08: hookshot->getMoveVec() (HD +0xD51C) */
        fcpy_l(gabi::ea(&move->x), hookshot + 0xD51C);
        fcpy_l(gabi::ea(&move->y), hookshot + 0xD520);
        fcpy_l(gabi::ea(&move->z), hookshot + 0xD524);
        PSVECAdd(&current.pos, move, &current.pos);
        lk_xyz_copy(&m370C, &old.pos);
    }
    return TRUE;
}

/* ---- cut reverse ---- */
/* dComIfGp_getVibration().StartShock(strength, flags, cXyz(0.0f, 1.0f, 0.0f)) */
static inline void lk_startShock(s32 strength, s32 flags) {
    gabi::Local<cXyz> up;
    u32 v = gabi::ea(dComIfGp_getVibration());
    up->x = 0.0f;
    up->y = 1.0f;
    up->z = 0.0f;
    Link07_startShock(v, strength, flags, up.get());
}

/* 02438128 */
BOOL daPy_lk_c::procCutReverse_init(int anm) {
    lk_startShock(4, -0x31);
    if (anm == Link07::ANM_JATTACK) {
        return TRUE;
    }
    BOOL keep = (mNoResetFlg0 >> 2) & 1; /* daPyFlg0_UNK4 */
    commonProcInit(Link07::daPyProc_CUT_REVERSE_e);
    if (keep) {
        mNoResetFlg0 = mNoResetFlg0 | 4;
    }
    setSingleMoveAnime(anm, 0.5f, 2.0f, 0x12, 0.0f); /* HD: HIO folded */
    s16 a = (s16)(shape_angle.y + 0x8000);
    mCutComboTimer = 0;
    mNormalSpeed = 12.0f;
    current.angle.y = a;
    Link07::voiceStart(this, 37);
    if (mCurrAttributeCode == 0xF /* dBgS_Attr_ICE_e */ && !checkHeavyStateOn()) {
        s16 c = current.angle.y;
        mSlipSpeed.x = gabi::fmadds(10.0f, cM_ssin(c), mSlipSpeed.x);
        mSlipSpeed.z = gabi::fmadds(10.0f, cM_scos(c), mSlipSpeed.z);
    }
    return TRUE;
}

/* dKy_Sound_set(cXyz pos (by value), int, u32 actorId, int) */
static inline void lk_dKy_Sound_set_pos(fopAc_ac_c* a, s32 p1, s32 p3) {
    gabi::Local<cXyz> pos; /* sp+0x2C */
    pos->y = a->current.pos.y;
    u32 id = gabi::load<u32>(gabi::ea(a) + 4); /* fopAcM_GetID(this) */
    pos->z = a->current.pos.z;
    pos->x = a->current.pos.x;
    Link07_setSoundPosition(pos.get(), p1, id, p3);
}

/* 0243829C */
int daPy_lk_c::changeCutReverseProc(int anm) {
    if (mEquipItem != Link07::dItemNo_SKULL_HAMMER_e) {
        /* mAtCps[i].ChkAtShieldHit() */
        if ((mAtCps[0].mGObjAt.mRPrm & 1) || (mAtCps[1].mGObjAt.mRPrm & 1) || (mAtCps[2].mGObjAt.mRPrm & 1)) {
            return procCutReverse_init(anm);
        }
    }
    if (!(mNoResetFlg0 & daPyFlg0_CUT_AT_FLG)) {
        return FALSE;
    }
    gabi::Local<cXyz> start; /* sp+0x20 */
    start->x = current.pos.x;
    start->y = current.pos.y + 30.0f;
    start->z = current.pos.z;
    dBgS_LinChk_Set(mLinkLinChk, start, &mSwordTopPos, this);
    if (!cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk)) {
        return FALSE;
    }
    u32 pla = dBgS_GetTriPla_l(mLinkLinChkPoly);
    if (pla == 0) { /* HD: NULL check */
        return FALSE;
    }
    f32 ny = gabi::at<cM3dGPla>(pla)->mNormal.y;
    if (!(ny < 0.5f) /* cBgW_CheckBGround */ &&
        !(mCurProc == Link07::daPyProc_HAMMER_FRONT_SWING_e && ny < 0.6427876f)) {
        if (mCurProc == 0x53) {
            return TRUE;
        }
        return FALSE;
    }
    if (mEquipItem != Link07::dItemNo_DEKU_LEAF_e) {
        u32 mtrl = Link07_materialSoundWord(dComIfG_Bgsp(), mLinkLinChkPoly);
        u32 at = mAtCps[0].mAtType; /* mAtCps[0].GetAtType() */
        if (at == Link07::AT_TYPE_BOKO_STICK) {
            Link07_seStartMaterial(Link07::JA_SE_LK_W_WEP_HIT, &mSwordTopPos, mtrl, (s32)mReverb);
        } else if (at == Link07::AT_TYPE_STALFOS_MACE || at == Link07::AT_TYPE_SKULL_HAMMER) {
            if (at != 0x10000 || !(mNoResetFlg0 & 0x10000000)) {
                Link07_seStartMaterial(Link07::JA_SE_LK_HAMMER_HIT, &mSwordTopPos, mtrl, (s32)mReverb);
            }
        } else {
            Link07_seStartMaterial(Link07::JA_SE_LK_SW_HIT_S, &mSwordTopPos, mtrl, (s32)mReverb);
        }
        if (mAtCps[0].mAtType == 0x10000 && mCurProc != Link07::daPyProc_JUMP_CUT_e) {
            mNoResetFlg0 = mNoResetFlg0 | 0x10000000;
        }
        s32 attr = Link07_getAttributeCodeWord(dComIfG_Bgsp(), mLinkLinChkPoly);
        if (attr == 2 /* WOOD */ || attr == 3 /* STONE */ || attr == 0x14 /* METAL */) {
            u32 pla2 = dBgS_GetTriPla_l(mLinkLinChkPoly);
            if (pla2 != 0) {
                gabi::Local<cXyz> xz; /* sp+0x38 */
                f32 px = gabi::at<cM3dGPla>(pla2)->mNormal.x;
                xz->y = 0.0f;
                xz->z = gabi::at<cM3dGPla>(pla2)->mNormal.z;
                xz->x = px;
                f64 lxz = Link07_sqrtUnrounded(PSVECSquareMag(xz));
                gabi::Local<csXyz> ang; /* sp+0x18 */
                ang->x = Link07_atan2sSecondUnrounded(-gabi::at<cM3dGPla>(pla2)->mNormal.y, lxz);
                ang->y = cM_atan2s(gabi::at<cM3dGPla>(pla2)->mNormal.x, gabi::at<cM3dGPla>(pla2)->mNormal.z);
                ang->z = 0;
                if (attr == 2) {
                    dPa_control_c* pa = dComIfGp_getParticle();
                    u32 em = gabi::ea(dPa_control_set(
                        pa, 1, Link07::ID_AK_JN_ELEMENTKIKUZU00, &mLinkLinChkCross, ang, nullptr, 0xFF, nullptr, -1,
                        gabi::at<GXColor>(gabi::ea(this) + 0x1A8), gabi::at<GXColor>(gabi::ea(this) + 0x1A8), nullptr));
                    if (em != 0) {
                        gabi::at<Link07::Emitter>(em)->mSpread = 0.2f;       /* setSpread() */
                        gabi::at<Link07::Emitter>(em)->mRate = 8.0f;         /* setRate() */
                        gabi::at<Link07::Emitter>(em)->mMaxFrame = 1;        /* setMaxFrame() */
                        gabi::at<Link07::Emitter>(em)->mVolumeSweep = 0.15f; /* setVolumeSweep() */
                    }
                } else {
                    ang->x = (s16)(ang->x + 0x4000);
                    dPa_control_c* pa = dComIfGp_getParticle();
                    u32 em = gabi::ea(dPa_control_set(pa, 1, Link07::ID_AK_JN_ELEMENTHIBANA00, &mLinkLinChkCross, ang,
                                                      nullptr, 0xFF, nullptr, -1, nullptr, nullptr, nullptr));
                    if (em != 0) {
                        gabi::at<Link07::Emitter>(em)->mMaxFrame = 1;              /* setMaxFrame() */
                        gabi::at<Link07::Emitter>(em)->mRate = 20.0f;              /* setRate() */
                        gabi::at<Link07::Emitter>(em)->mAwayFromAxisSpeed = 20.0f; /* setAwayFromAxisSpeed() */
                        gabi::at<Link07::Emitter>(em)->mDirectionalSpeed = 20.0f;  /* setDirectionalSpeed() */
                    }
                }
            }
        }
    }
    lk_dKy_Sound_set_pos(this, 100, 5);
    return procCutReverse_init(anm);
}

/* ---- fan ---- */
/* J3DModel::getAnmMtx (HD: marks the joint matrices dirty; block at +0x2C, flags +4, matrices +0x10) */
static inline u32 lk_getAnmMtx(u32 model, s32 jnt) {
    Link07::MatrixBuffer* buffer = gabi::at<Link07::MatrixModel>(model)->mpMtxBuffer;
    u16 flags = buffer->mFlags;
    u32 mtx = gabi::ea(buffer->mpAnmMtx.get());
    buffer->mFlags = (u16)(flags | 0x10);
    return mtx + jnt * 0x30;
}
/* strcmp(dComIfGp_getStartStageName(), name) == 0 (GHS inline loop) */
static inline BOOL lk_stageNameIs(u32 name) {
    u32 p = dComIfGp_ea() + 0x5134;
    u32 q = name;
    u8 a, b;
    for (;;) {
        a = gabi::load<u8>(p);
        b = gabi::load<u8>(q);
        if (a != b || a == 0) {
            break;
        }
        p++;
        q++;
    }
    return a == b;
}

/* 024386C4 */
BOOL daPy_lk_c::procFanSwing() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    if (mpAttnActorLockOn != nullptr) {
        mModeFlg = mModeFlg | 0x80;
    } else {
        mModeFlg = mModeFlg & ~0x80u;
    }
    if (changeCutReverseProc(Link07::ANM_CUTREL)) {
        return TRUE;
    }
    if (lkT60_pass(&frameCtrl, 4.0f) && mProcVar0 != 0) {
        u32 cb = gabi::ea(this) + 0x6808; /* mFanSwingCb */
        u32 em = gabi::ea(gabi::at<Link07::FanSwingCallback>(cb)->mpEmitter.get());
        if (em != 0) { /* mFanSwingCb.deleteCallBack() */
            gabi::at<Link07::Emitter>(em)->mStatus = gabi::at<Link07::Emitter>(em)->mStatus & ~0x40u;
            gabi::at<Link07::FanSwingCallback>(cb)->mpEmitter->mpCallBack = nullptr;
            gabi::at<Link07::FanSwingCallback>(cb)->mpEmitter = nullptr;
        }
        u32 mtx = lk_getAnmMtx(gabi::ea(mpCLModel.get()), Link07::CL_JNT_LINK_ROOT_e);
        gabi::Local<cXyz> root; /* sp+0x30: mDoMtx_multVecZero */
        root->x = gabi::at<Mtx34>(mtx)->m[0][3];
        root->y = gabi::at<Mtx34>(mtx)->m[1][3];
        root->z = gabi::at<Mtx34>(mtx)->m[2][3];
        dPa_control_c* pa = dComIfGp_getParticle();
        dPa_control_set(pa, 1, Link07::ID_AK_JN_LEAFFAN00, root, &shape_angle, nullptr, 0xFF,
                        gabi::at<dPa_levelEcallBack>(cb), -1, nullptr, nullptr, nullptr);
    }
    if (lkT60Glide::swingFrame(&frameCtrl) < 22.0f) { /* true60 (d_a_player_glide_t60.h): the frame-end frame */
        LKT60_CHASE_S(2, &mNormalSpeed, &mCurProc, cLib_addCalc_l(&mNormalSpeed, 0.0f, 0.6f, 2.5f, 1.8f)); /* HD: HIO folded; true60: frame-exact */
    } else if (mProcVar6 == 0) {
        if (mProcVar0 != 0) {
            if (!checkHeavyStateOn() &&
                (!mAcch.ChkGroundHit() || (mNoResetFlg0 & 0xA0000000) || !dBgS_ChkPolySafe_l(mAcchGndPoly) ||
                 !Link07_checkMoveBG(dComIfG_Bgsp(), mAcchGndPoly))) {
                mNormalSpeed = 10.0f;
                s16 a = (s16)(shape_angle.y + 0x8000);
                current.angle.y = a;
                if (mCurrAttributeCode == 0xF /* dBgS_Attr_ICE_e */) {
                    mSlipSpeed.x = gabi::fmadds(10.0f, cM_ssin(a), mSlipSpeed.x);
                    mSlipSpeed.z = gabi::fmadds(10.0f, cM_scos(current.angle.y), mSlipSpeed.z);
                }
            }
            mFanWindAngleY = shape_angle.y;
            mFanWindSphTimer = 3;
            mFanWindTimer = 10;
            gabi::Local<cXyz> windEnd; /* sp+0x24 (GameCube local_60) */
            windEnd->y = current.pos.y + 70.0f;
            windEnd->x = current.pos.x;
            windEnd->z = current.pos.z;
            fopAc_ac_c* lock = mpAttnActorLockOn;
            s16 ax = 0;
            if (lock != nullptr) {
                gabi::Local<cXyz> d;  /* sp+0x54 */
                gabi::Local<cXyz> xz; /* sp+0x48 */
                cXyz_mi(&lock->eyePos, d, &current.pos);
                xz->x = d->x;
                xz->y = 0.0f;
                xz->z = d->z;
                f64 lxz = Link07_sqrtUnrounded(PSVECSquareMag(xz));
                ax = Link07_atan2sSecondUnrounded(-d->y, lxz);
            }
            mFanWindAngleX = ax;
            anm_setFrame_hd(gabi::ea(this) + 0x54F4, 0.0f, 0x10, 0x20); /* mpYuchw00Brk->setFrame(0.0f) */
            Link07_endMtxFollow(&mFanWindEcallBack);
            u32 mtx = lk_getAnmMtx(gabi::ea(Link07::models(this).mpYuchw00Model.get()) /* mpYuchw00Model */,
                                   2 /* YUCHW00_JNT_LWIND_e */);
            Link07_makeMtxFollowEmitter(&mFanWindEcallBack, Link07::ID_AK_JN_UCHIWAWIND00, mtx, windEnd.get(), nullptr);
            u32 em = gabi::ea(mFanWindEcallBack.mpEmitter.get());
            if (em != 0) { /* setGlobalPrmColor(tevStr.mColorC0) */
                gabi::at<Link07::Emitter>(em)->mGlobalPrmColor.r = (u8)tevStr.mColorC0.r;
                gabi::at<Link07::Emitter>(em)->mGlobalPrmColor.b = (u8)tevStr.mColorC0.b;
                gabi::at<Link07::Emitter>(em)->mGlobalPrmColor.g = (u8)tevStr.mColorC0.g;
            }
            cM3dGLin_SetStartEnd(gabi::at<cM3dGCps>(gabi::ea(mFanWindCps.mCps)), &current.pos, windEnd.get());
            seStartOnlyReverb(Link07::JA_SE_LK_FAN_SWING);
            gabi::Local<cXyz> land; /* sp+0x18 (GameCube local_48) */
            {
                s16 a = shape_angle.y;
                f32 x = gabi::fmadds(100.0f, cM_ssin(a), current.pos.x);
                f32 y = current.pos.y + 50.0f;
                f32 z = gabi::fmadds(100.0f, cM_scos(a), current.pos.z);
                mGndChkPos.x = x;
                land->x = x;
                land->y = y;
                land->z = z;
                mGndChkPos.y = y;
                mGndChkPos.z = z;
            }
            f64 g = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk);
            land->y = (f32)g;
            if (!(g < (f64)(f32)(current.pos.y - 50.0f))) {
                s32 attr = Link07_getAttributeCodeWord(dComIfG_Bgsp(), gabi::ea(this) + 0xB28);
                if (lk_stageNameIs(gabi::guest_str("Adanmae"))) {
                    dPa_control_c* pa = dComIfGp_getParticle();
                    dPa_control_set(pa, 1, Link07::ID_AK_SN_VOLCANICASHESFAN00, land, &shape_angle, nullptr, 0xFF,
                                    nullptr, -1, nullptr, nullptr, nullptr);
                }
                l_smokeWindOff = 1;       /* dPa_control_c::getSmokeEcallback()->onWindOff() */
                gabi::Local<be<s32>> out; /* sp+0x60 */
                dPa_control_c* pa = dComIfGp_getParticle();
                u32 em2 = Link07_setSimpleLandHD(pa, attr, land.get(), 0, 1.0f, 1.0f, 1.0f,
                                                 gabi::ea(this) + 0x110 /* &tevStr */, out.get(), 0x17);
                l_smokeWindOff = 0; /* offWindOff() */
                if (em2 != 0) {
                    s16 ay = (s16)(shape_angle.y + 0x8000);
                    s16 gx = Link07_getGroundAngleWord(this, gabi::ea(this) + 0xB28, (s32)ay);
                    s16 gz = Link07_getGroundAngleWord(this, gabi::ea(this) + 0xB28, (s32)(s16)(ay - 0x4000));
                    mDoMtx_stack_c::transS(land->x, land->y, land->z);
                    mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), gx, ay, gz);
                    Link07_setParticleMatrix(mDoMtx_stack_c::get(), em2 + 0x1F0, em2 + 0x22C);
                    gabi::at<Link07::Emitter>(em2)->mSpread = 0.45f; /* setSpread() */
                    gabi::at<Link07::Emitter>(em2)->mRate =
                        attr == 4 /* dBgS_Attr_GRASS_e */ ? 100.0f : 50.0f; /* setRate() */
                }
            }
            gabi::Local<cXyz> squal; /* sp+0x3C */
            squal->z = current.pos.z;
            squal->x = current.pos.x;
            squal->y = current.pos.y + 50.0f;
            Link07_setSquall(squal.get(), 1000, (s32)shape_angle.y, 280.0f, 1000.0f, 1.0f, 140.0f, 0.08f);
        } else {
            seStartSwordCut(Link07::JA_SE_LK_SW_KAZEKIRI_S);
        }
        Link07::voiceStart(this, 1);
        mProcVar6 = 1;
        lkT60Glide::swingRecoil(); /* true60: the recoil frame */
    } else if (!lkT60Glide::swingRecoilFrame() && LKT60_CHASE(3, &mNormalSpeed, 0.0f, &mCurProc, cLib_addCalc_l(&mNormalSpeed, 0.0f, 0.5f, 1.5f, 0.3f)) < 0.5f) { /* true60: frame-exact */
        resetFootEffect();
    }
    m35EC = frameCtrl.getFrame();
    if (lkT60_endRate(&frameCtrl) < 0.01f) {
        mNormalSpeed = 0.0f;
        checkNextMode(0);
    }
    return TRUE;
}

/* ---- tact (Wind Waker) ---- */

/* 02439C14 */
u16 daPy_lk_c::getTactPlayRightArmAnm(s32 dir) {
    if (dir == 1) {
        return Link07::dRes_INDEX_LKANM_BCK_ACTIONTAKTRUP_e;
    } else if (dir == 3) {
        return Link07::dRes_INDEX_LKANM_BCK_ACTIONTAKTRDW_e;
    } else if (dir == 2) {
        return Link07::dRes_INDEX_LKANM_BCK_WAITTAKTRHANDL_e;
    } else if (dir == 4) {
        return Link07::dRes_INDEX_LKANM_BCK_WAITTAKTRHANDR_e;
    }
    return Link07::dRes_INDEX_LKANM_BCK_WAITTAKT_e;
}

/* 02439C58 */
u16 daPy_lk_c::getTactPlayLeftArmAnm(s32 dir) {
    if (dir == 1) {
        return Link07::dRes_INDEX_LKANM_BCK_WAITTAKTLHANDU_e;
    } else if (dir == 3) {
        return Link07::dRes_INDEX_LKANM_BCK_WAITTAKTLHANDD_e;
    } else if (dir == 2) {
        return Link07::dRes_INDEX_LKANM_BCK_WAITTAKTLHANDL_e;
    } else if (dir == 4) {
        return Link07::dRes_INDEX_LKANM_BCK_WAITTAKTLHANDR_e;
    }
    return Link07::dRes_INDEX_LKANM_BCK_WAITTAKT_e;
}

/* 02439C9C */
/* (unnamed by the matcher: checkNpcStatus, GameCube 8014D8AC) */
BOOL daPy_lk_c::checkNpcStatus() {
    if (dComIfGp_getCb1Player() != nullptr) {
        if (!(gabi::at<daPy_py_c>(gabi::ea(dComIfGp_getCb1Player()))->mNoResetFlg1 & 0x40) /* !checkNpcNotChange() */) {
            fopAc_ac_c* cb1 = dComIfGp_getCb1Player();
            if ((u32)(s32)(s8)cb1->current.roomNo == (u32)(s32)current.roomNo) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* 02439D24 */
/* HD-only (unnamed): the tact cancel trigger: the B trigger or the HD pad button 0x10000 */
BOOL daPy_lk_c::checkTactCancelTrigger() {
    if ((mItemTrigger & 2) || (Link07_padTrigger() & 0x10000)) {
        return TRUE;
    }
    return FALSE;
}

/* 02439D54 */
BOOL daPy_lk_c::procTactPlay_init(s32 song, int warp, int noMsg) {
    int use = checkShipRideUseItem(0);
    commonProcInit(Link07::daPyProc_TACT_PLAY_e);
    be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][1];
    status = status | Link07::daPyStts1_WIND_WAKER_CONDUCT_e;
    mProcVar6 = song;
    u32 msgMgr = gabi::ea(l_messageManager.mpManager.get());
    u32 sh = (u32)song & 0x3F;
    u8 bit = (u8)((sh & 0x20) ? 0 : (1u << sh));
    if (noMsg == 0 && !(l_hdSystem.mpSystem->mLearnedSongs & bit) /* HD: song not yet learned */) {
        if (Link07_messageSet(msgMgr, 0x5AD + song, 0) != -1) {
            mGameOverId = 0;
        }
    } else {
        mGameOverId = 0xFFFFFFFF;
    }
    Link07_tactSetVolume(0.0f);
    resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
    resetActAnimeUpper(Link07::UPPER_MOVE1_e, -1.0f);
    mProcVar5 = 10;
    s32 anm;
    if (song == 0) {
        anm = Link07::ANM_TAKTKAZE;
    } else if (song == 1) {
        anm = Link07::ANM_TAKTSIPPU;
    } else if (song == 5) {
        anm = Link07::ANM_TAKTCHUYA;
    } else if (song == 4) {
        anm = Link07::ANM_TAKTFUJIN;
    } else if (song == 2) {
        anm = Link07::ANM_TAKTAYATSURI;
    } else {
        anm = Link07::ANM_TAKTCHISIN;
    }
    setSingleMoveAnime(anm, 1.0f, 0.0f, -1, 3.0f);
    initShipRideUseItem(use, 2);
    if (use != 0 && mProcVar6 == 1) {
        u32 stage = dComIfGp_ea() + 0x5150; /* dComIfGp_getStageStagInfo(): virtual getStagInfo (slot 0x15C) */
        u32 info = gabi::call_ptr<u32>(gabi::at<Link07::StageInterface>(stage)->mpVtable->mGetStageInfo, stage);
        if (((gabi::at<Link07::StageInfo>(info)->mStageType >> 16) & 7) == 7 /* dStageType_SEA_e */ && mTactZevMelodyNum != 1 &&
            warp != 0) {
            u32 ship = dComIfGp_getShipActor_l();
            u32 id = fopAcM_create(Link07::fpcNm_TORNADO_e, 1, &current.pos, current.roomNo, nullptr, nullptr, -1, 0);
            Link07::ship(ship)->mTactWarpID = id; /* ship->setTactWarpID() */
        }
    }
    u32 model = gabi::ea(Link07::models(this).mpEquipItemModel.get()); /* mpEquipItemModel */
    Link07_makeMtxFollowEmitter(&mProcEffectEcallBack0, Link07::ID_AK_JN_TAKT01, model ? model + 0xC8 : 0, &current.pos, nullptr);
    mProcVar4 = (s16)noMsg;
    m3624 = 0;
    mProcVar7 = warp;
    mProcVar0 = 0;
    return TRUE;
}

/* dCam_getBody()->EndEventCamera(fopAcM_GetID(this)) */
static inline void lk_endEventCamera(fopAc_ac_c* a) {
    u32 cam = Link07_cameraBody();
    Link07_endEventCamera(cam, gabi::load<u32>(gabi::ea(a) + 4));
}
/* HD: mAnmRatioUpper[i].setRatio(v) became a per-joint weight table (count +8, data +0xC) */
static inline void lk_anmRatio_set(u32 pack, f32 v) {
    Link07::AnmRatioPack* ratio = gabi::at<Link07::AnmRatioPack>(pack);
    for (s32 i = 0; i < ratio->mJointNum; i++) {
        ratio->mpJointRatios.get()[i] = v;
    }
}

/* 0243AAD4 */
/* HD-only (unnamed): whether the played song takes effect here; otherwise the "nothing
 * happened" message (m3624) is set (GameCube: inside procTactPlay) */
BOOL daPy_lk_c::checkTactSongUsable() {
    s32 song = mProcVar6;
    if (song == 0) {
        if (Link07_checkGustWind()) {
            return TRUE;
        }
        m3624 = 0x14A5;
        return FALSE;
    }
    if (song == 1) {
        u32 ship = dComIfGp_getShipActor_l();
        if (ship != 0 && (s32)(u32)Link07::ship(ship)->mTactWarpID != -1 /* getTactWarpID() */) {
            return TRUE;
        }
        m3624 = 0x14A6;
        return FALSE;
    }
    if (song == 2) {
        if (checkNpcStatus() && !dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_SHIP_RIDE_e)) {
            return TRUE;
        }
        m3624 = 0x14A8;
        return FALSE;
    }
    if (song == 5) {
        if (Link07_checkDayNightTactStop()) {
            m3624 = 0x14A7;
            return FALSE;
        }
        s32 room = current.roomNo;
        u32 rd = Link07_roomStatus(dComIfGp_ea() + 0x51CC, room);
        u32 fili = gabi::call_ptr<u32>(gabi::at<Link07::StageInterface>(rd)->mpVtable->mGetFileListInfo,
                                       rd); /* getFileListInfo() */
        if (fili == 0) {
            JUT_ASSERT_fail(gabi::at<char>(0x10035020), 0x4DD, gabi::at<char>(0x1003502C));
            return TRUE;
        }
        if (gabi::at<Link07::FileListInfo>(fili)->mFlags & 0x40000000 /* dStage_FileList_dt_GetSongOk() */) {
            m3624 = 0x14AA;
            return FALSE;
        }
        return TRUE;
    }
    m3624 = 0x14A9;
    return FALSE;
}

/* 0243AC64 */
BOOL daPy_lk_c::procTactPlay() {
    if (dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_SHIP_RIDE_e)) {
        setShipRidePos(1);
        shape_angle.y = (s16)(shape_angle.y - 0x4000);
    }
    /* HD: a song Link already knows (save bit) skips the play and takes effect right away */
    if (mProcVar4 == 0 && mProcVar7 != 0) {
        s32 song = mProcVar6;
        if (mTactZevPartnerId == 0xFFFFFFFF || (u32)mTactZevMelodyNum != (u32)song) {
            u32 sh = (u32)song & 0x3F;
            u8 bit = (u8)((sh & 0x20) ? 0 : (1u << sh));
            if (l_hdSystem.mpSystem->mLearnedSongs & bit) {
                Link07_tactReset();
                Link07::gameInfo()->play.mMetronome = 0; /* dComIfGp_setMetronomeOff() */
                setSingleMoveAnime(Link07::ANM_WAITTAKT, 0.8f, 0.0f, -1, 10.0f);
                setTextureAnime(6, 0);
                mModeFlg = (mModeFlg | 0x100) & ~0x400u;
                if (checkTactSongUsable()) {
                    Link07_seStartSystem(Link07::JA_SE_TAKT_MATCHED);
                    return procTactPlayEnd_init((s32)mProcVar6);
                }
            }
        }
    }
    if (lk07_tactAmbientStep()) { /* true60 (the one-emitter-per-event rule): the tact ambient sound once a frame, on its first step */
        Link07_tactAmbientPlay();
    }
    if (m3624 != 0) {
        if (lk07_tactMsgDecides() /* true60 */ && checkEndMessage((u32)m3624)) {
            resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
            dComIfGp_event_reset();
            lk_endEventCamera(this);
            endDemoMode();
            Link07_saveTactSongResult(gabi::ea(l_hdSystem.mpSystem.get()), (u32)(u8)mProcVar6);
            return TRUE;
        }
        return TRUE;
    }
    if (mProcVar5 > 0 && lk07_perFrame()) { /* true60 (the 30 Hz timer rule): the melody delay counts 30 Hz frames */
        mProcVar5 = (s16)(mProcVar5 - 1);
        if (mProcVar5 == 0) {
            Link07_tactMelodyPlay((s32)mProcVar6);
        }
    }
    if (mProcVar0 != 0) {
        if (mProcVar4 != 0) {
            Link07::gameInfo()->play.mMetronome = 0; /* dComIfGp_setMetronomeOff() */
            dComIfGp_evmng_cutEnd(mStaffIdx);
            return TRUE;
        }
        u32 msgMgr = gabi::ea(l_messageManager.mpManager.get());
        u32 st = Link07_messageStatus(msgMgr);
        if (lk07_tactMsgDecides() /* true60 */ && (st == 0 || st == 0x12 /* fopMsgStts_BOX_CLOSED_e */)) {
            fopAc_ac_c* partner = nullptr;
            Link07::gameInfo()->play.mMetronome = 0;
            if (st == 0x12) {
                Link07_setMessageStatus(msgMgr, 0x13 /* fopMsgStts_MSG_DESTROYED_e */);
            }
            mGameOverId = 0xFFFFFFFF;
            u32 id = mTactZevPartnerId;
            if (id != 0xFFFFFFFF && (u32)mTactZevMelodyNum == (u32)mProcVar6) {
                gabi::Local<be<u32>> key; /* fopAcM_SearchByID */
                *key = id;
                partner = fopAcIt_Judge(0x025E1234 /* fpcSch_JudgeByID */, key.get());
            }
            if (mProcVar7 == 0) {
                dComIfGp_evmng_cutEnd(mStaffIdx);
                return TRUE;
            }
            if (partner != nullptr) {
                if (mTactZevEventName == 0) {
                    resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
                    dComIfGp_event_reset();
                    lk_endEventCamera(this);
                    endDemoMode();
                    return TRUE;
                }
                return procTactPlayEnd_init(-1);
            }
            if (checkTactSongUsable()) {
                Link07_saveTactSongResult(gabi::ea(l_hdSystem.mpSystem.get()), (u32)(u8)mProcVar6);
                return procTactPlayEnd_init((s32)mProcVar6);
            }
        }
    } else if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        Link07_seStartSystem(Link07::JA_SE_TAKT_MATCHED);
        l_messageManager.mpManager->mMessageSend = 1; /* fopMsgM_messageSendOn() */
        mProcVar0 = 1;
        Link07_tactReset();
        setSingleMoveAnime(Link07::ANM_WAITTAKT, 0.8f, 0.0f, -1, 10.0f); /* HD: HIO folded */
        setTextureAnime(6, 0);
        mModeFlg = (mModeFlg | 0x100) & ~0x400u;
    }
    return TRUE;
}

/* 0243B188 */
u32 daPy_lk_c::getDayNightParamData() {
    s32 type = dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_SHIP_RIDE_e) ? 2 : 0;
    u32 ship = dComIfGp_getShipActor_l();
    s32 room = current.roomNo;
    return setParamData(room, type, 0xCC, ship != 0 ? 0x140 : 0x40);
}

/* 0243B200 */
BOOL daPy_lk_c::procTactPlayEnd() {
    u32 evmng = 0;
    if (dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_SHIP_RIDE_e)) {
        setShipRidePos(0);
        if (mProcVar6 == 0 &&
            !Link07_eventStartCheckOld(dComIfGp_ea() + 0x52C4, 0x101CECCC /* l_tact_wind_change_event_label */) &&
            !Link07_eventStartCheckOld(dComIfGp_ea() + 0x52C4, 0x101CECAC /* l_tact_wind_change_event_label2 */)) {
            /* HD: turn towards the new wind direction (save data) */
            s16 target = (s16)(l_hdSystem.mpSystem->mpWindState->mAngle - 0x8000);
            cLib_addCalcAngleS(&shape_angle.y, target, 4, 0x2000, 0x100);
            current.angle.y = shape_angle.y;
        }
    }
    (void)evmng;
    s32 song = mProcVar6;
    if (song == 0) {
        return TRUE; /* HD: GameCube sets the A status here */
    }
    if (song == 5) {
        if (Link07_eventEndCheckOld(dComIfGp_ea() + 0x52C4, 0x101CECC0 /* l_tact_night_event_label */) &&
            !(mNoResetFlg0 & 0x4000)) {
            mNoResetFlg0 = mNoResetFlg0 | 0x4000;
            u32 save = dComIfGs_ea() + SAVE_OFF(mTurnRestart); /* dSv_turnRestart_c */
            if (dComIfGp_getShipActor_l() != 0) {
                u32 ship = dComIfGp_getShipActor_l();
                s32 room = current.roomNo;
                s16 ay = shape_angle.y;
                u32 param = getDayNightParamData();
                save = dComIfGs_ea() + SAVE_OFF(mTurnRestart);
                Link07_setTurnRestart(save, &current.pos, (s32)ay, room, param, &Link07::ship(ship)->current.pos,
                                      (s32)Link07::ship(ship)->shape_angle.y, 1);
            } else {
                s32 room = current.roomNo;
                s16 ay = shape_angle.y;
                u32 param = getDayNightParamData();
                save = dComIfGs_ea() + SAVE_OFF(mTurnRestart);
                Link07_setTurnRestart(save, &current.pos, (s32)ay, room, param, &current.pos, (s32)shape_angle.y, 0);
            }
            if (Link07::gameInfo()->play.mTimerInfo.mTimerMode == 3 /* dComIfG_getTimerMode() */) {
                u32 timer = gabi::ea(dComIfG_getTimerPtr());
                if (timer != 0) {
                    Link07_deleteTimerRequest(timer);
                }
            }
            Link07_turnRestart();
            Link07_taktModeMuteOff();
        }
        return TRUE;
    }
    if (song == 2) {
        if (Link07_eventEndCheckOld(dComIfGp_ea() + 0x52C4, 0x101CEC98 /* l_tact_event_label */)) {
            dComIfGp_event_reset();
            Link07_changePlayer(this, gabi::ea(dComIfGp_getCb1Player()));
            endDemoMode();
        }
        return TRUE;
    }
    if (song == 1) {
        if (mProcVar7 == 0) {
            if (Link07::gameInfo()->play.mMesgStatus == 0 /* dComIfGp_getMesgStatus() */) {
                Link07::gameInfo()->play.mFmapOpen = 1; /* dComIfGp_fmapOpenOn() */
                mProcVar7 = 1;
            }
            return TRUE;
        }
        lk_endEventCamera(this);
        u32 ship = dComIfGp_getShipActor_l();
        if (ship == 0 || Link07::ship(ship)->mTactWarpPosNum < 0 /* getTactWarpPosNum() */) {
            dComIfGp_event_reset();
            endDemoMode();
            if (ship != 0) {
                Link07_deleteActorByID((u32)Link07::ship(ship)->mTactWarpID);
                Link07::ship(ship)->mTactWarpID = 0xFFFFFFFF;
            }
        } else {
            if (Link07::gameInfo()->play.mTimerInfo.mTimerMode == 3) {
                u32 timer = gabi::ea(dComIfG_getTimerPtr());
                if (timer != 0) {
                    Link07_deleteTimerRequest(timer);
                }
            }
            procShipPaddle_init();
            Link07::ship(ship)->mNextMode = 0xE; /* ship->setTactWarp() */
        }
    }
    return TRUE;
}

/* 0243B50C */
BOOL daPy_lk_c::procTactPlayOriginal_init() {
    if (mCurProc == Link07::daPyProc_TACT_PLAY_ORIGINAL_e) {
        return TRUE;
    }
    commonProcInit(0x9D);
    be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][1];
    status = status | Link07::daPyStts1_WIND_WAKER_CONDUCT_e;
    mProcVar0 = 0;
    m_maba_flg = 0; /* daPy_matAnm_c::offMabaFlg() */
    m_maba_timer = 1;
    setSingleMoveAnime(Link07::ANM_WAITTAKT, 0.8f, 0.0f, -1, 6.0f); /* HD: HIO folded */
    s16 idx = mProcVar0;
    s32 m = Link07_tactFreeMStickWord(dComIfGp_ea() + 0x51D0, (s32)idx);
    mProcVar6 = m;
    setActAnimeUpper((u32)getTactPlayRightArmAnm(m), Link07::UPPER_MOVE1_e, 0.0f, 0.0f, -1, -1.0f);
    lk_anmRatio_set(gabi::ea(this) + 0x5828, 0.0f); /* mAnmRatioUpper[UPPER_MOVE1_e].setRatio(0.0f) */
    idx = mProcVar0;
    s32 c = Link07_tactFreeCStickWord(dComIfGp_ea() + 0x51D0, (s32)idx);
    mProcVar7 = c;
    setActAnimeUpper((u32)getTactPlayLeftArmAnm(c), Link07::UPPER_MOVE2_e, 0.0f, 0.0f, -1, -1.0f);
    lk_anmRatio_set(gabi::ea(this) + 0x5838, 0.0f); /* mAnmRatioUpper[UPPER_MOVE2_e].setRatio(0.0f) */
    setTextureAnime(0, 0);
    s32 m6 = mProcVar6;
    s32 m7 = mProcVar7;
    mTexAnmFrame = 3;
    Link07_tactSetStickPos(m6, m7);
    Link07_tactPlayArmSwing((s32)mProcVar6, (s32)mProcVar7);
    setTactModel();
    u32 model = gabi::ea(Link07::models(this).mpEquipItemModel.get()); /* mpEquipItemModel */
    Link07_makeMtxFollowEmitter(&mProcEffectEcallBack0, Link07::ID_AK_JN_TAKT01, model ? model + 0xC8 : 0, &current.pos, nullptr);
    mProcVar5 = 0;
    mProcVar3 = 0xF;
    Link07_taktModeMute();
    return TRUE;
}

/* 0243B74C */
BOOL daPy_lk_c::procTactPlayOriginal() {
    /* true60 (the 30 Hz timer rule / 11): the sustained baton sound, the 15-frame hold and the tact play call once a
     * frame: on the frame's step */
    const bool frameStep = lk07_perFrame();
    if (frameStep) {
        Link07_seStartSystem(Link07::JA_SE_LK_WTAKT_USING);
    }
    if (gabi::at<Link07::OldFrameData>(m_old_fdata)->mOldFrameRate < 0.01f) { /* m_old_fdata->getOldFrameRate() */
        /* true60 (the first-step AI-timer rule for Link): the 15-frame hold counts on the frame's FIRST step, its branch held over the
         * frame after the count's 0 (the next stick word on the next frame's first step) */
        if (lkT60_countBranch(mCurProc, 1, mProcVar3)) {
            if (mProcVar3 > 0 && lkT60_countStep()) {
                mProcVar3 = (s16)(mProcVar3 - 1);
                lkT60_counted(mCurProc, 1, mProcVar3);
                if (mProcVar3 == 0) {
                    mProcVar0 = (s16)(mProcVar0 + 1);
                }
            }
        } else if (mProcVar0 == 5) {
            dComIfGp_evmng_cutEnd(mStaffIdx);
            Link07_tactStopArmSwing();
        } else {
            s16 idx = mProcVar0;
            mProcVar3 = 0xF;
            s32 m = Link07_tactFreeMStickWord(dComIfGp_ea() + 0x51D0, (s32)idx);
            mProcVar6 = m;
            setActAnimeUpper((u32)getTactPlayRightArmAnm(m), Link07::UPPER_MOVE1_e, 0.08f, 0.0f, -1, 5.0f);
            lk_anmRatio_set(gabi::ea(this) + 0x5828, 0.0f);
            s32 m6 = mProcVar6;
            if (m6 == 0 || m6 == 2 || m6 == 4) {
                f32 fr = mFrameCtrlUnder[0].getFrame();
                mFrameCtrlUpper[1].setRate(0.8f);
                mFrameCtrlUpper[1].setFrame(fr);
            }
            idx = mProcVar0;
            s32 c = Link07_tactFreeCStickWord(dComIfGp_ea() + 0x51D0, (s32)idx);
            mProcVar7 = c;
            setActAnimeUpper((u32)getTactPlayLeftArmAnm(c), Link07::UPPER_MOVE2_e, 0.8f, 0.0f, -1, 5.0f);
            lk_anmRatio_set(gabi::ea(this) + 0x5838, 0.0f);
            s32 a6 = mProcVar6;
            mFrameCtrlUpper[2].setFrame(mFrameCtrlUnder[0].getFrame());
            Link07_tactSetStickPos(a6, (s32)mProcVar7);
            Link07_tactPlayArmSwing((s32)mProcVar6, (s32)mProcVar7);
        }
    }
    if (mProcVar3 != 0 && mProcVar5 != 0 && frameStep) {
        Link07_tactPlay();
    }
    mProcVar5 = 1;
    return TRUE;
}

/* ---- vomit (jump flowers) ---- */
/* mStts.ClrCcMove() (the cc move vector at mStts + 0) */
static inline void lk_stts_clrCcMove(u32 self) {
    gabi::store<f32>(self + 0x7624, 0.0f);
    gabi::store<f32>(self + 0x7628, 0.0f);
    gabi::store<f32>(self + 0x7620, 0.0f);
}

/* 0243B9C4 */
BOOL daPy_lk_c::procVomitReady() {
    setFallVoice();
    if (!checkJumpFlower()) {
        if (mAcch.ChkGroundHit()) {
            changeLandProc(1.3f);
        } else if (checkFanGlideProc(0)) {
            return TRUE;
        } else if (speed.y < -gravity) {
            setSingleMoveAnime(Link07::ANM_JMPEDS, 0.0f, 0.0f, -1, 6.0f); /* HD: HIO folded */
            mModeFlg = mModeFlg & ~0x400u;
            setTextureAnime(0x37, 0);
            resetSeAnime();
        }
    }
    return TRUE;
}

/* 0243BA94 */
BOOL daPy_lk_c::procVomitWait() {
    if ((noResetFlg1() & 0x10 /* daPyFlg1_FORCE_VOMIT_JUMP */) || mProcVar0 != 0) {
        if (!dComIfGp_event_runCheck_l()) {
            procVomitJump_init(0);
        } else {
            mProcVar0 = 1;
        }
        return TRUE;
    }
    s16 target = 0;
    f32 stick = mStickDistance; /* kept across the call (GHS) */
    if (stick > 0.05f) {
        s32 dir = getDirectionFromAngle(mStickAngle);
        if (dir == Link07::DIR_LEFT) {
            s16 lim = (s16)gabi::ftoi(512.0f * stick);
            if (lim > mProcVar2) {
                /* true60 (the per-step smoothing rule): the ramp, 64 x stick per frame */
                s16 v = (s16)(mProcVar2 + lk07_share(s_lk07VomitRamp, gabi::ftoi(64.0f * stick)));
                if (v > lim) {
                    v = lim;
                }
                mProcVar2 = v;
                target = v;
            } else {
                target = lim;
            }
        } else if (dir == Link07::DIR_RIGHT) {
            s16 lim = (s16)gabi::ftoi(-512.0f * stick);
            if (lim < mProcVar2) {
                s16 v = (s16)(mProcVar2 - lk07_share(s_lk07VomitRamp, gabi::ftoi(64.0f * stick)));
                if (v < lim) {
                    v = lim;
                }
                mProcVar2 = v;
                target = v;
            } else {
                target = lim;
            }
        }
    }
    cLib_addCalcAngleS(&mProcVar2, target, 3, 0x40, 0x10);
    s16 a = (s16)(shape_angle.y + lk07_share(s_lk07VomitTurn, mProcVar2)); /* true60 (the per-step smoothing rule / 6): the turn per frame */
    shape_angle.y = a;
    current.angle.y = a;
    return TRUE;
}

/* 0243BC78 */
BOOL daPy_lk_c::procVomitJump() {
    /* true60 (the 30 Hz timer rule): the launch delay mProcVar1 and the cc-move clear count mProcVar0 count 30 Hz
     * frames (on the frame's step); the flip spin is 0x55F0 per frame (the per-step smoothing rule, with the carry) */
    const bool frameStep = lk07_perFrame();
    /* true60 (the first-step AI-timer rule for Link): the launch delay counts on the frame's FIRST step (the launch there), its
     * branch held over the frame (the flight from the next frame, as in the original) */
    if (mProcVar1 != 0 || lkT60_countHeld(mCurProc, 2, 0)) {
        if (mProcVar1 == 0 || !lkT60_countStep()) {
            lk_stts_clrCcMove(gabi::ea(this));
            return TRUE;
        }
        mProcVar1 = (s16)(mProcVar1 - 1);
        lkT60_counted(mCurProc, 2, mProcVar1);
        if (mProcVar1 == 0) {
            Link07::voiceStart(this, 0);
            speed.y = 46.0f;
            gravity = -2.5f; /* HD: HIO folded */
        }
        lk_stts_clrCcMove(gabi::ea(this));
        return TRUE;
    }
    if (mProcVar0 != 0 || lkT60_countHeld(mCurProc, 3, 0)) {
        lk_stts_clrCcMove(gabi::ea(this));
        if (mProcVar0 != 0 && lkT60_countStep()) { /* first-step AI-timer for Link: first step, the clear held over the frame */
            mProcVar0 = (s16)(mProcVar0 - 1);
            lkT60_counted(mCurProc, 3, mProcVar0);
        }
    }
    if (!checkJumpFlower()) {
        if (mAcch.ChkGroundHit()) {
            changeLandProc(1.3f);
            return TRUE;
        }
        s16 sx = shape_angle.x;
        shape_angle.x = (s16)(sx + lk07_share(s_lk07VomitSpin, 0x55F0));
        /* true60: a step can land on 0 exactly: at dt != 1 the crossing counts it (dt 1: the original test) */
        if (sx < 0 && (shape_angle.x > 0 || (t60::dt() != 1.0f && shape_angle.x == 0))) {
            seStartOnlyReverb(Link07::JA_SE_LK_JUMP_FLOWER_OUT);
        }
        if (mProcVar6 == 1) {
            LKT60_CHASE_S(4, &mNormalSpeed, &mCurProc, cLib_addCalc_l(&mNormalSpeed, 12.725f, 0.5f, 2.0f, 0.1f)); /* HD: HIO folded; true60: frame-exact */
            return TRUE;
        }
        if (!checkFanGlideProc(1)) {
            f32 stick = mStickDistance; /* kept across the call (GHS) */
            f32 dirScale = 0.0f;
            if (stick > 0.05f) {
                s32 dir = getDirectionFromShapeAngle();
                if (dir == Link07::DIR_FORWARD) {
                    dirScale = 1.0f;
                } else if (dir == Link07::DIR_BACKWARD) {
                    dirScale = -1.0f;
                }
            }
            LKT60_CHASE_S(5, &mNormalSpeed, &mCurProc, cLib_addCalc_l(&mNormalSpeed, gabi::fmuls_ppc(gabi::fmuls_ppc(12.725f, stick), dirScale), 0.5f, 2.0f, 0.1f)); /* true60: frame-exact */
        }
    }
    return TRUE;
}

/* 0243BEE4 */
BOOL daPy_lk_c::procVomitLand() {
    resetFootEffect();
    if (mProcVar6 != 0) {
        if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
            checkNextMode(0);
        } else if (mFrameCtrlUnder[0].getFrame() > 8.0f) { /* HD: HIO folded */
            checkNextMode(1);
        }
    } else if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        if (lkT60_countBranch(mCurProc, 4, mProcVar0)) {
            /* true60 (the 30 Hz timer rule; first-step AI-timer for Link): the lie-down wait counts 30 Hz frames on the frame's FIRST
             * step, the wait branch held over the frame after the count's 0 */
            if (mProcVar0 > 0 && lkT60_countStep()) {
                mProcVar0 = (s16)(mProcVar0 - 1);
                lkT60_counted(mCurProc, 4, mProcVar0);
            }
        } else {
            setSingleMoveAnime(Link07::ANM_LANDDAMAST, 0.5f, 1.0f, 9, 8.0f);
            mProcVar6 = 1;
        }
    }
    return TRUE;
}

/* ---- hammer ---- */
/* fsel: a >= 0 ? b : c (NaN -> c) */
static inline f32 fsel_l(f32 a, f32 b, f32 c) { return a >= 0.0f ? b : c; }
static inline void lk_JPASetRMtxTVecfromMtx(u32 em) {
    Link07_setParticleMatrix(mDoMtx_stack_c::get(), em + 0x1F0, em + 0x22C); /* setGlobalRTMatrix() */
}
/* lfs/stfs copy: bit-exact on PowerPC (signalling NaNs are not quieted), so copy the words */
static inline void lk_copy3f(u32 dst, u32 src) {
    gabi::store<u32>(dst + 0, gabi::load<u32>(src + 0));
    gabi::store<u32>(dst + 4, gabi::load<u32>(src + 4));
    gabi::store<u32>(dst + 8, gabi::load<u32>(src + 8));
}

/* 0243BFC8 */
void daPy_lk_c::setHammerQuake(cBgS_PolyInfo* poly, const cXyz* pos, int mtrl) {
    /* function-local statics (guard words first) */
    const u32 smokeKusaScale = gabi::ea(&l_hammer_smoke_kusa_particle_scale);
    const u32 emitterScale = gabi::ea(&l_hammer_emitter_scale);
    const u32 emitterTrans = gabi::ea(&l_hammer_emitter_trans);
    if (l_hammer_guards.mSmokeInitialized == 0) {
        l_hammer_guards.mSmokeInitialized = 1;
        l_hammer_smoke_kusa_particle_scale.x = 2.0f;
        l_hammer_smoke_kusa_particle_scale.z = 2.0f;
        l_hammer_smoke_kusa_particle_scale.y = 2.0f;
    }
    if (l_hammer_guards.mScaleInitialized == 0) {
        l_hammer_emitter_scale.z = 1.0f;
        l_hammer_emitter_scale.x = 1.0f;
        l_hammer_emitter_scale.y = 0.1f;
        l_hammer_guards.mScaleInitialized = 1;
    }
    if (l_hammer_guards.mTransInitialized == 0) {
        l_hammer_emitter_trans.x = 0.0f;
        l_hammer_emitter_trans.z = 0.0f;
        l_hammer_guards.mTransInitialized = 1;
        l_hammer_emitter_trans.y = 10.0f;
    }
    lk_startShock(6, -0x31);
    setResetFlg0(resetFlg0() | 0x20000 /* daPyRFlg0_HAMMER_QUAKE */);
    if (!(mNoResetFlg0 & 0x10000000)) {
        u32 snd;
        if (mtrl == -1) {
            mGndChkPos.z = mSwordTopPos.z;
            mGndChkPos.x = mSwordTopPos.x;
            mGndChkPos.y = mSwordTopPos.y + 100.0f;
            f64 g = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk);
            if (g != -1000000000.0) {
                snd = Link07_materialSoundWord(dComIfG_Bgsp(), gabi::ea(this) + 0xB28);
            } else {
                snd = mMtrlSndId;
            }
        } else {
            snd = mtrl;
        }
        Link07_seStartMaterial(Link07::JA_SE_LK_HAMMER_HIT, &mSwordTopPos, snd, (s32)mReverb);
    }
    if (poly != nullptr && m355C == 0) {
        Mtx34* stk = mDoMtx_stack_c::get();
        PSMTXTrans(stk, pos->x, pos->y, pos->z);
        s16 gx = Link07_getGroundAngleWord(this, gabi::ea(poly), (s32)shape_angle.y);
        s16 ay = shape_angle.y;
        s16 gz = Link07_getGroundAngleWord(this, gabi::ea(poly), (s32)(s16)(ay - 0x4000));
        mDoMtx_ZXYrotM(stk, gx, ay, gz);
        mDoMtx_stack_c::transM(0.0f, 0.0f, -30.0f);
        gabi::Local<cXyz> hit;        /* sp+0x18 (GameCube local_38) */
        gabi::Local<be<f32>> waterY;  /* sp+0x30 */
        gabi::Local<be<s32>> landOut; /* sp+0x34 */
        u32 s = gabi::ea(stk);
        hit->z = gabi::at<Mtx34>(s)->m[2][3]; /* multVecZero */
        hit->y = gabi::at<Mtx34>(s)->m[1][3];
        hit->x = gabi::at<Mtx34>(s)->m[0][3];
        s32 attr;
        u32 em;
        if (!Link07_getWaterY(hit.get(), waterY.get()) || (f32)*waterY < hit->y + 5.0f) {
            dPa_control_c* pa = dComIfGp_getParticle();
            em = gabi::ea(dPa_control_set(pa, 1, Link07::ID_IT_JN_HM_SENKO00, hit, nullptr, nullptr, 0xFF, nullptr, -1,
                                          nullptr, nullptr, nullptr));
            if (em != 0) {
                lk_JPASetRMtxTVecfromMtx(em);
            }
            pa = dComIfGp_getParticle();
            em = gabi::ea(dPa_control_set(pa, 1, Link07::ID_IT_JN_HM_SENPU00, hit, nullptr, nullptr, 0xFF, nullptr, -1,
                                          nullptr, nullptr, nullptr));
            if (em != 0) {
                lk_JPASetRMtxTVecfromMtx(em);
            }
            pa = dComIfGp_getParticle();
            em = gabi::ea(dPa_control_set(pa, 1, Link07::ID_IT_JN_HM_SYOGEKI00, hit, nullptr, nullptr, 0xFF, nullptr,
                                          -1, nullptr, nullptr, nullptr));
            if (em != 0) {
                lk_JPASetRMtxTVecfromMtx(em);
            }
            attr = Link07_getAttributeCodeWord(dComIfG_Bgsp(), gabi::ea(poly));
            pa = dComIfGp_getParticle();
            em = Link07_setSimpleLandHD(pa, attr, hit.get(), 0, 1.0f, 1.0f, 1.0f, gabi::ea(this) + 0x110 /* &tevStr */,
                                        landOut.get(), 0x1E);
        } else {
            f32 wy = *waterY;
            hit->y = wy;
            PSMTXTrans(stk, hit->x, wy, hit->z);
            mDoMtx_YrotM(stk, shape_angle.y);
            attr = 0x13; /* dBgS_Attr_WATER_e */
            dPa_control_c* pa = dComIfGp_getParticle();
            dPa_control_set(pa, 1, Link07::ID_IT_JN_HM_WP00, hit, nullptr, nullptr, 0xFF, nullptr, -1, nullptr, nullptr,
                            nullptr);
            pa = dComIfGp_getParticle();
            dPa_control_set(pa, 5, Link07::ID_IT_JN_WP_HAMON01, hit, nullptr, nullptr, 0xFF,
                            gabi::at<dPa_levelEcallBack>(0x1047B2E4 /* dPa_control_c::mSingleRippleEcallBack */), -1,
                            nullptr, nullptr, nullptr);
            pa = dComIfGp_getParticle();
            em = Link07_setSimpleLandHD(pa, attr, hit.get(), 0, 1.0f, 1.0f, 1.0f, gabi::ea(this) + 0x110, landOut.get(),
                                        0x1E);
        }
        if (em != 0) {
            lk_JPASetRMtxTVecfromMtx(em);
            if (attr == 0x13 || attr == 4 /* dBgS_Attr_GRASS_e */) {
                gabi::at<Link07::Emitter>(em)->mSpread = 1.0f; /* setSpread() */
                gabi::at<Link07::Emitter>(em)->mRate = 60.0f;  /* setRate() */
                if (attr == 0x13) {
                    gabi::at<Link07::Emitter>(em)->mDirectionalSpeed = 10.0f;
                    lk_copy3f(em + 0x238, 0x1046CD3C); /* setGlobalParticleScale() */
                } else {
                    gabi::at<Link07::Emitter>(em)->mDirectionalSpeed = 40.0f;
                    lk_copy3f(em + 0x238, smokeKusaScale);
                }
            } else {
                gabi::at<Link07::Emitter>(em)->mSpread = 0.0f;
                gabi::at<Link07::Emitter>(em)->mLifeTime = 0x28;
                gabi::at<Link07::Emitter>(em)->mRate = 45.0f;
                lk_copy3f(em + 0x8, emitterScale);  /* setEmitterScale() */
                lk_copy3f(em + 0x14, emitterTrans); /* setEmitterTranslation() */
                gabi::at<Link07::Emitter>(em)->mAwayFromCenterSpeed = 50.0f;
                lk_copy3f(em + 0x238, smokeKusaScale);
            }
        }
    }
    gabi::Local<cXyz> snd; /* sp+0x24 */
    snd->y = current.pos.y;
    f32 z = current.pos.z;
    snd->x = current.pos.x;
    u32 id = fopAcM_GetID(this); /* fopAcM_GetID(this) */
    m355C = 1;
    snd->z = z;
    Link07_setSoundPosition(snd.get(), 500, id, 10);
}

/* 0243C61C */
BOOL daPy_lk_c::procHammerSideSwing() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    m35EC = frameCtrl.getFrame();
    if (lkT60_endRate(&frameCtrl) < 0.01f) {
        mNormalSpeed = 0.0f;
        mDirection = Link07::DIR_RIGHT;
        checkNextMode(0);
        return TRUE;
    }
    if (frameCtrl.getFrame() > 55.0f) { /* HD: HIO folded */
        f32 sp = mNormalSpeed;
        mNormalSpeed = 0.0f;
        u8 dir = mDirection;
        mDirection = 3;
        if (checkNextMode(1)) {
            return TRUE;
        }
        mDirection = dir;
        mNormalSpeed = sp;
    }
    if (changeCutReverseProc(Link07::ANM_CUTREL)) {
        PORT_QUICK_USE_AT(0x0243C6F4, this); /* the port's quick use (port_hooks.h): a launch trace */
        setHammerQuake(nullptr, nullptr, -1);
        return TRUE;
    }
    if (mpAttnActorLockOn != nullptr) {
        setShapeAngleToAtnActor();
        s16 a = shape_angle.y;
        mProcVar2 = a;
        current.angle.y = a;
    } else {
        cLib_addCalcAngleS(&shape_angle.y, mProcVar2, 0x1E, 0x3CDF, 0x1F40); /* HD: HIO folded */
        current.angle.y = shape_angle.y;
    }
    f32 f = frameCtrl.getFrame();
    if (!(f < 25.0f) && f < 36.0f) {
        if (!(mNoResetFlg0 & daPyFlg0_CUT_AT_FLG)) {
            setResetFlg0(resetFlg0() | 1);
            seStartSwordCut(Link07::JA_SE_LK_HAMMER_SWING);
        }
        setResetFlg0(resetFlg0() | 2);
    }
    return TRUE;
}

/* 0243C7D8 */
BOOL daPy_lk_c::procHammerFrontSwing_init() {
    commonProcInit(Link07::daPyProc_HAMMER_FRONT_SWING_e);
    setSingleMoveAnime(Link07::ANM_HAMSWINGBHIT, 4.0f, 0.0f, 0x23, 0.0f); /* HD: HIO folded */
    PORT_ITEM_FACING(0x0243C830, this, 0); /* the port's camera-directed items (port_hooks.h) */
    mNormalSpeed = 0.0f;
    current.angle.y = shape_angle.y;
    Link07::voiceStart(this, 1);
    if (!lk_attentionLock(mpAttention)) { /* GameCube: both branches end with mProcVar2 = shape_angle.y */
        (void)(f32)mStickDistance;
    }
    mProcVar2 = shape_angle.y;
    setBlurPosResource(0x288 /* _HAMMERFRONT_POS */);
    mProcVar0 = 0;
    Link07::models(this).mCutType =
        0x12; /* mCutType = CUT_TYPE_HAMMER_FRONTSWING (a raw u8 in d_a_player.h: not accessible) */
    setResetFlg0((resetFlg0() & ~0x8000000u) | 3);
    lk_swordAnim_changeBckOnly(this, Link07::dRes_INDEX_LKANM_BCK_HAMSWINGBHITA_e);
    m35EC = 0.0f;
    return TRUE;
}

/* 0243C954 */
BOOL daPy_lk_c::procHammerFrontSwingReady() {
    m35EC = mFrameCtrlUnder[0].getFrame();
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        return procHammerFrontSwing_init();
    }
    if (mpAttnActorLockOn != nullptr) {
        setShapeAngleToAtnActor();
        s16 a = shape_angle.y;
        current.angle.y = a;
        mProcVar2 = a;
    } else {
        cLib_addCalcAngleS(&shape_angle.y, mProcVar2, 0x1E, 0x3CDF, 0x1F40);
        current.angle.y = shape_angle.y;
    }
    return TRUE;
}

/* 0243CA00 */
BOOL daPy_lk_c::procHammerFrontSwingEnd_init() {
    commonProcInit(Link07::daPyProc_HAMMER_FRONT_SWING_END_e);
    setSingleMoveAnime(Link07::ANM_HAMSWINGBEND, 0.9f, 5.0f, 0xC, 0.0f); /* HD: HIO folded */
    current.angle.y = shape_angle.y;
    Link07::models(this).mCutType =
        0x12; /* mCutType = CUT_TYPE_HAMMER_FRONTSWING (a raw u8 in d_a_player.h: not accessible) */
    mNormalSpeed = 0.0f;
    setResetFlg0(resetFlg0() & ~0x8000000u);
    return TRUE;
}

/* 0243CA98 */
BOOL daPy_lk_c::procHammerFrontSwing() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    f32 rate = frameCtrl.getRate();
    f32 frame = frameCtrl.getFrame();
    m35EC = frame;
    if (rate < 0.01f) {
        /* true60 (first-step AI-timer for Link): the 10-frame hold after the hit counts 30 Hz frames on the frame's FIRST step; the
         * end test (before the count, as in the original) sees a 0 reached on this frame's first step from the next
         * frame on */
        if (mProcVar0 == 0 && !lkT60_countHeld(mCurProc, 5, 0)) {
            return procHammerFrontSwingEnd_init();
        }
        if (lkT60_countStep()) {
            mProcVar0 = (s16)(mProcVar0 - 1);
            lkT60_counted(mCurProc, 5, mProcVar0);
        }
        return TRUE;
    }
    if (frame > rate && changeCutReverseProc(Link07::ANM_CUTREL)) {
        PORT_QUICK_USE_AT(0x0243CB70, this); /* the port's quick use (port_hooks.h): a launch trace */
        if (mCurProc != Link07::daPyProc_HAMMER_FRONT_SWING_e) {
            setHammerQuake(nullptr, nullptr, -1);
            return TRUE;
        }
        gabi::Local<cXyz> gp; /* sp+0x08 */
        {
            f32 y = current.pos.y + 300.0f;
            f32 x = mSwordTopPos.x;
            f32 z = mSwordTopPos.z;
            gp->x = x;
            mGndChkPos.y = y;
            gp->z = z;
            mGndChkPos.x = x;
            gp->y = y;
            mGndChkPos.z = z;
        }
        f64 g = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk);
        gp->y = (f32)g;
        if (g > (f64)(f32)mSwordTopPos.y) {
            s32 i = 0;
            s32 mtrl = -1;
            for (; i < gabi::at<Link07::SwordBlur>(mpSwBlur)->mSegmentNum; i++) {        /* mSwBlur.mSegmentNum */
                const cXyz* pt = &gabi::at<Link07::SwordBlur>(mpSwBlur)->mTopPos[i]; /* mSwBlur.mTopPos[i] */
                f32 px = (f32)pt->x;
                f32 py = (f32)pt->y + 300.0f;
                f32 pz = (f32)pt->z;
                mGndChkPos.x = px;
                gp->z = pz;
                gp->y = py;
                mGndChkPos.y = py;
                mGndChkPos.z = pz;
                gp->x = px;
                f64 h = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk);
                gp->y = (f32)h;
                if (h != -1000000000.0 && (f64)gabi::at<Link07::SwordBlur>(mpSwBlur)->mTopPos[i].y > h) {
                    mtrl = Link07_materialSoundSignedWord(dComIfG_Bgsp(), gabi::ea(this) + 0xB28);
                    break;
                }
            }
            f32 r = frameCtrl.getRate();
            /* true60 (the animation-rate rule, hand-stepped frame): the hit frame is backed up from the last update's advance (r) and the
             * sword blur's segments (tenths of it); at N steps an update advances r x dt (the blur is per step) */
            if (t60::dt() != 1.0f) {
                r = r * t60::dt();
            }
            f32 f5 = gabi::fnmsubs((f32)i * r, 0.1f, frameCtrl.getFrame() - r);
            if (i != 0 && i < gabi::at<Link07::SwordBlur>(mpSwBlur)->mSegmentNum) {
                u32 b = mpSwBlur;
                f32 a = gabi::at<Link07::SwordBlur>(b)->mTopPos[i - 1].y;
                f32 d = gabi::at<Link07::SwordBlur>(b)->mTopPos[i].y - a;
                if (std::fabs(d) > 1.0f) {
                    f32 t = (gp->y - a) / d;
                    f5 = gabi::fmadds((1.0f - t) * r, 0.1f, f5);
                }
            }
            f5 = fsel_l(f5, f5, 0.0f);
            frameCtrl.setRate(0.0f);
            frameCtrl.setFrame(f5);
            lkT60HammerHit::frameSet(gabi::ea(&frameCtrl)); /* true60: no further play this frame */
            m35EC = f5;
            mProcVar0 = 10;
            setHammerQuake(gabi::at<cBgS_PolyInfo>(gabi::ea(this) + 0xB28), gp, mtrl);
            return TRUE;
        }
    }
    if (mpAttnActorLockOn != nullptr) {
        setShapeAngleToAtnActor();
        s16 a = shape_angle.y;
        current.angle.y = a;
        mProcVar2 = a;
    } else {
        cLib_addCalcAngleS(&shape_angle.y, mProcVar2, 0x1E, 0x3CDF, 0x1F40);
        current.angle.y = shape_angle.y;
    }
    setResetFlg0(resetFlg0() | 2);
    return TRUE;
}

/* 0243CE98 */
BOOL daPy_lk_c::procHammerFrontSwingEnd() {
    if (lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        return checkNextMode(0);
    }
    if (mFrameCtrlUnder[0].getFrame() > 10.0f) { /* HD: HIO folded */
        return checkNextMode(1);
    }
    return TRUE;
}

/* ---- push / pull ---- */

/* 0243CEE0 */
BOOL daPy_lk_c::setPushPullKeepData(int label) {
    if (label != 0 /* dBgW::PPLABEL_NONE */) {
        if (dComIfGs_getSelectEquip(2) == 0x28 /* checkPowerGloveEquip() */) {
            label |= 8; /* PPLABEL_HEAVY */
        }
        if (mProcVar6 != 0) {
            label |= 4;
        }
    }
    u32 bgs = gabi::ea(dComIfG_Bgsp());
    u32 pp = Link07_pushPullCallback(bgs, gabi::ea(mPolyInfo) /* mPolyInfo */, this, (s32)shape_angle.y, label);
    if (pp == 0) {
        return FALSE;
    }
    if (label != 0) {
        lkT60Carry::mark(current.pos, shape_angle.y); /* true60: picture only */
        if (gabi::at<fopAc_ac_c>(pp)->shape_angle.y != mProcVar2) {
            gabi::Local<cXyz> d; /* sp+0x08 */
            cXyz_mi(&current.pos, d, &m370C);
            mDoMtx_stack_c::transS(m370C.x, m370C.y, m370C.z);
            mDoMtx_stack_c::YrotM((s16)(gabi::at<fopAc_ac_c>(pp)->shape_angle.y - mProcVar2));
            PSMTXMultVec(mDoMtx_stack_c::get(), d, &current.pos);
            s16 dd = (s16)(gabi::at<fopAc_ac_c>(pp)->shape_angle.y - mProcVar2);
            shape_angle.y = (s16)(shape_angle.y + dd);
            current.angle.y = (s16)(current.angle.y + dd);
        }
        current.pos.x = current.pos.x + (gabi::at<fopAc_ac_c>(pp)->current.pos.x - m370C.x);
        current.pos.z = current.pos.z + (gabi::at<fopAc_ac_c>(pp)->current.pos.z - m370C.z);
        lkT60Carry::report(gabi::ea(this), current.pos, shape_angle.y);
    }
    lk_xyz_copy(&m370C, gabi::at<cXyz>(pp + 0x314));
    mProcVar2 = gabi::at<fopAc_ac_c>(pp)->shape_angle.y;
    return TRUE;
}

/* 0243D06C */
BOOL daPy_lk_c::procPushMove_init() {
    if (!setPushPullKeepData(0)) {
        return FALSE;
    }
    commonProcInit(Link07::daPyProc_PUSH_MOVE_e);
    setSingleMoveAnime(Link07::ANM_WALKPUSH, 1.0f, 0.0f, -1, 5.0f); /* HD: HIO folded */
    mProcVar6 = 1;
    dComIfGp_onPlayerStatus0_l(Link07::daPyStts0_UNK4000000_e);
    return TRUE;
}

/* 0243D118 */
BOOL daPy_lk_c::procPullMove_init() {
    if (!setPushPullKeepData(0)) {
        return FALSE;
    }
    commonProcInit(Link07::daPyProc_PULL_MOVE_e);
    setSingleMoveAnime(Link07::ANM_WALKPULL, 1.0f, 0.0f, -1, 5.0f); /* HD: HIO folded */
    mProcVar6 = 1;
    dComIfGp_onPlayerStatus0_l(0x4000000);
    return TRUE;
}

/* 0243D1C4 */
BOOL daPy_lk_c::procPushPullWait() {
    dComIfGp_setDoStatus_l(Link07::dActStts_GRAB_e); /* HD: the do status (GameCube: the R status) */
    setFrontWallType();
    if (mProcVar3 != 0) {
        if (Link07::upperHeap(this, 2).mIdx == 0xFFFF /* checkNoUpperAnime() */) {
            setSingleMoveAnime(Link07::ANM_WAITPUSHPULL, 1.0f, 0.0f, -1, 5.0f); /* HD: HIO folded */
            mProcVar3 = 0;
        }
        return TRUE;
    }
    if (!(mItemButton & 1) /* HD: the do button (GameCube spActionButton) */ ||
        !(resetFlg0() & 8 /* daPyRFlg0_UNK8 */)) {
        checkNextMode(0);
        return TRUE;
    }
    if (mProcVar6 != 0) {
        s16 left = cLib_addCalcAngleS(&shape_angle.y, mProcVar2, 3, 0x800, 0x100);
        current.angle.y = shape_angle.y;
        f64 dx = Link07_addCalcUnrounded(&current.pos.x, (f32)m370C.x, 0.5f, 10.0f, 1.0f);
        f64 dz = Link07_addCalcUnrounded(&current.pos.z, (f32)m370C.z, 0.5f, 10.0f, 1.0f);
        f32 sum = (f32)(dx + dz);
        if (left == 0 && sum < 5.0f && Link07::upperHeap(this, 2).mIdx == 0xFFFF) {
            current.pos.x = m370C.x;
            current.pos.z = m370C.z;
            mProcVar6 = 0;
        } else if (mProcVar6 != 0) {
            return TRUE;
        }
    }
    if (mStickDistance > 0.05f) {
        s32 dir = getDirectionFromShapeAngle();
        if (dir == Link07::DIR_FORWARD) {
            procPushMove_init();
        } else if (dir == Link07::DIR_BACKWARD) {
            procPullMove_init();
        }
    } else {
        setTextureAnime(2 /* mAnmDataTable[ANM_WAITPUSHPULL].mTexAnmIdx */, 0);
    }
    return TRUE;
}

/* 0243D424 */
BOOL daPy_lk_c::procPushMove() {
    dComIfGp_setDoStatus_l(Link07::dActStts_GRAB_e);
    s32 dir = getDirectionFromShapeAngle();
    setFrontWallType();
    if (!(resetFlg0() & 8) || (!(mNoResetFlg0 & daPyFlg0_PUSH_PULL_KEEP) && !(mItemButton & 1) /* HD: do button */)) {
        checkNextMode(0);
        return TRUE;
    }
    if (!(mNoResetFlg0 & daPyFlg0_PUSH_PULL_KEEP)) {
        if (mStickDistance > 0.05f) {
            if (dir == Link07::DIR_FORWARD) {
                setPushPullKeepData(1 /* PPLABEL_PUSH */);
                return TRUE;
            }
            if (dir == Link07::DIR_BACKWARD) {
                return procPullMove_init();
            }
        }
        return procPushPullWait_init(0);
    }
    if (mProcVar6 != 0) {
        Link07::voiceStart(this, 19);
    }
    mProcVar6 = 0;
    setPushPullKeepData(1 /* PPLABEL_PUSH */);
    return TRUE;
}

/* 0243D578 */
BOOL daPy_lk_c::procPullMove() {
    dComIfGp_setDoStatus_l(Link07::dActStts_GRAB_e);
    s32 dir = getDirectionFromShapeAngle();
    setFrontWallType();
    if (!(resetFlg0() & 8) || (!(mNoResetFlg0 & daPyFlg0_PUSH_PULL_KEEP) && !(mItemButton & 1) /* HD: do button */)) {
        checkNextMode(0);
        return TRUE;
    }
    if (!(mNoResetFlg0 & daPyFlg0_PUSH_PULL_KEEP)) {
        if (mStickDistance > 0.05f) {
            if (dir == Link07::DIR_BACKWARD) {
                s16 a = shape_angle.y;
                f32 s = cM_ssin(a);
                f32 c = cM_scos(a);
                gabi::Local<cXyz> start; /* sp+0x14 */
                gabi::Local<cXyz> end;   /* sp+0x08 */
                f32 y = current.pos.y + 30.1f;
                start->x = current.pos.x;
                start->y = y;
                start->z = current.pos.z;
                end->x = gabi::fnmsubs(105.0f, s, current.pos.x);
                end->y = y;
                end->z = gabi::fnmsubs(105.0f, c, current.pos.z);
                dBgS_LinChk_Set(mLinkLinChk, start, end, this);
                if (cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk)) {
                    return TRUE;
                }
                f32 y2 = current.pos.y + 89.9f;
                start->y = y2;
                end->y = y2;
                dBgS_LinChk_Set(mLinkLinChk, start, end, this);
                if (cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk)) {
                    return TRUE;
                }
                f32 ex = gabi::fmadds(29.0f, s, end->x);
                f32 ey = end->y;
                f32 ez = gabi::fmadds(29.0f, c, end->z);
                mGndChkPos.y = ey;
                end->x = ex;
                mGndChkPos.x = ex;
                mGndChkPos.z = ez;
                end->z = ez;
                f64 g = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk);
                if (!((f32)(g - (f64)(f32)current.pos.y) < -30.1f)) {
                    setPushPullKeepData(2 /* PPLABEL_PULL */);
                }
                return TRUE;
            }
            if (dir == Link07::DIR_FORWARD) {
                return procPushMove_init();
            }
        }
        return procPushPullWait_init(0);
    }
    if (mProcVar6 == 1) {
        Link07::voiceStart(this, 19);
    }
    mProcVar6 = 0;
    setPushPullKeepData(2 /* PPLABEL_PULL */);
    return TRUE;
}

/* ---- bottle ---- */
enum : u32 {
    LK_mtxPosFollow_makeEmitterColor =
        0x023E47C4, /* unnamed by the matcher: daPy_mtxPosFollowEcallBack_c::makeEmitterColor */
};
/* dComIfGp_att_getCatghTarget(): dAttLook_c::convPId(play + 0x5934, the catch target id (play + 0x5944)) */
static inline u32 lk_att_getCatchTarget() {
    u32 play = dComIfGp_ea();
    return Link07_catchTargetFromID(play + 0x5934, gabi::load<u32>(play + 0x5804 + 0x140));
}

/* 0243D838 */
BOOL daPy_lk_c::procBottleDrink() {
    setShipRidePosUseItem();
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    u16 idx = Link07::underHeap(this, 0).mIdx; /* m_anm_heap_under[UNDER_MOVE0_e].mIdx */
    u32 save = 0;
    if (idx == Link07::dRes_INDEX_LKANM_BCK_BINDRINKPRE_e) {
        if (lkT60_endRate(&frameCtrl) < 0.01f) {
            setSingleMoveAnime(Link07::ANM_BINDRINKING, 0.9f, 0.0f, -1, 0.0f); /* HD: HIO folded */
            u16 item = mEquipItem; /* kept across the call when no face is set (GHS) */
            if (changeBottleDrinkFace((u32)item)) {
                setTextureAnime(0x86, 0);
                item = mEquipItem;
            }
            if (item != Link07::dItemNo_GREEN_POTION_e) {
                /* HD: dComIfGp_setItemLifeCount(dComIfGs_getMaxLife()) accumulates a float */
                f32 maxLife = (f32)dComIfGs_getMaxLife();
                be<f32>& lifeCount = Link07::gameInfo()->play.mItemLifeCount;
                lifeCount = (f32)lifeCount + maxLife;
            }
            if (mEquipItem != Link07::dItemNo_RED_POTION_e) {
                u8 maxMagic = dComIfGs_getMaxMagic();
                be<s16>& magicCount = Link07::gameInfo()->play.mItemMagicCount;
                magicCount = (s16)((s16)magicCount + maxMagic); /* dComIfGp_setItemMagicCount(dComIfGs_getMaxMagic()) */
                if (mEquipItem == Link07::dItemNo_SOUP_BOTTLE_e || mEquipItem == Link07::dItemNo_HALF_SOUP_BOTTLE_e) {
                    setNoResetFlg1(noResetFlg1() | daPyFlg1_SOUP_POWER_UP);
                }
            }
            resetCurse();
        } else if (lkT60_pass(&frameCtrl, 65.0f)) {
            Link07::voiceStart(this, 39);
        }
    } else if (idx == Link07::dRes_INDEX_LKANM_BCK_BINDRINKING_e) {
        save = dComIfGs_ea();
        if (Link07::gameInfo()->play.mItemNowLife == dComIfGs_getLife() /* now life == life */ &&
            (u32)(s32)Link07::gameInfo()->play.mItemNowMagicCount ==
                (u32)dComIfGs_getMagic() /* now magic == magic */) {
            setSingleMoveAnime(Link07::ANM_BINDRINKAFTER, 1.0f, 0.0f, 0x24, 2.0f); /* HD: HIO folded */
            if (changeBottleDrinkFace((u32)mEquipItem)) {
                setTextureAnime(0x87, 0);
            }
            if (mEquipItem == Link07::dItemNo_SOUP_BOTTLE_e) {
                setBottleModel(0x54);
                Link07_setEquipBottleItemIn(dComIfGs_ea() + SAVE_OFF(mSavedata.mPlayer.mPlayerItem), (u32)mReadyItemBtn,
                                            0x54);
            } else {
                Link07::models(this).mpBottleContentsModel = nullptr;
                Link07_setEquipBottleItemEmpty(dComIfGs_ea() + SAVE_OFF(mSavedata.mPlayer.mPlayerItem),
                                               (u32)mReadyItemBtn);
            }
            u16 item = mEquipItem;
            if (item != 0x55 && item != 0x54) {
                u32 mtx = lk_getAnmMtx(gabi::ea(mpCLModel.get()), Link07::CL_JNT_CHIN_JNT_e);
                u32 color;
                if (item == 0x51) {
                    color = 0x1003617C; /* red */
                } else if (item == 0x52) {
                    color = 0x10036180; /* green */
                } else {
                    color = 0x10036184; /* blue */
                }
                Link07_makeMtxPosFollowEmitterColor(&mProcEffectEcallBack2, Link07::ID_IT_JN_LK_GEPPU00, mtx, &current.pos,
                                                    &shape_angle, color, 0);
            }
        } else if (lkT60_pass(&frameCtrl, 10.0f)) {
            Link07::voiceStart(this, 39);
        }
    } else if (lkT60_endRate(&frameCtrl) < 0.01f) {
        dComIfGp_event_reset();
        lk_endEventCamera(this);
        endDemoMode();
    } else if (lkT60_pass(&frameCtrl, 8.0f)) {
        Link07::voiceStart(this, 40);
    }
    (void)save;
    return TRUE;
}

/* 0243E534 */
BOOL daPy_lk_c::procBottleGet_init() {
    int use = checkShipRideUseItem(0);
    commonProcInit(Link07::daPyProc_BOTTLE_GET_e);
    setSingleMoveAnime(Link07::ANM_BINGET, 1.0f, 0.0f, 0x32, 4.0f); /* HD: HIO folded */
    be<u32>& status = Link07::gameInfo()->play.mPlayerStatus[0][1];
    status = status | Link07::daPyStts1_UNK1000_e;
    mGameOverId = 0xFFFFFFFF;
    mProcVar6 = 0;
    u32 cam = Link07_cameraBody();
    Link07_startBottleEventCamera(cam, 0x12, fopAcM_GetID(this), gabi::guest_str("Type"), &mProcVar6, 0);
    if (mEquipItem == Link07::dItemNo_FOREST_WATER_e) {
        u32 model = gabi::ea(Link07::models(this).mpEquipItemModel.get()); /* mpEquipItemModel */
        Link07_makeMtxFollowEmitter(&mProcEffectEcallBack1, Link07::ID_AK_JN_FORESTWATER00, model ? model + 0xC8 : 0, &current.pos,
                                    nullptr);
    }
    initShipRideUseItem(use, 2);
    return TRUE;
}

/* 0243E634 */
BOOL daPy_lk_c::procBottleSwing() {
    setShipRidePosUseItem();
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    if (mProcVar6 == 0) {
        if (eventInfo.mCommand == 6 /* eventInfo.checkCommandCatch() */) {
            mProcVar6 = 1;
            u8 item = dComIfGp_event_getPreItemNo(); /* dComIfGp_event_getPreItemNo() */
            BOOL skip = FALSE;
            if (item == Link07::dItemNo_WATER_BOTTLE_e) {
                seStartOnlyReverb(Link07::JA_SE_LK_SCOOP_WATER);
                if (lk_stageNameIs(gabi::guest_str("Omori"))) {
                    item = 0x59; /* dItemNo_FOREST_WATER_e */
                    if (dComIfGs_checkBottle(0x59)) {
                        mProcVar7 = 1;
                        mGameOverId = 0xFFFFFFFF;
                        skip = TRUE;
                    } else {
                        Link07_resetItemRecordTimer(dComIfGs_ea() + SAVE_OFF(mSavedata.mPlayer.mItemRecord.mTimer),
                                                    0xD2F0); /* HD: 54000 */
                    }
                }
            }
            if (!skip && mProcVar7 == 0) {
                setBottleModel((u32)item);
                Link07_setEquipBottleItemIn(dComIfGs_ea() + SAVE_OFF(mSavedata.mPlayer.mPlayerItem), (u32)mReadyItemBtn,
                                            (u32)(u8)mEquipItem /* (u8)mEquipItem */);
                m355E = 0;
            }
            mDemo.mDemoType = daPy_demo_c::TYPE_SPECIAL_e; /* mDemo.setSpecialDemoType() */
        } else {
            f32 f = frameCtrl.getFrame();
            if (!(f < 1.0f) && !(f > 4.0f) && getReadyItem() == Link07::dItemNo_EMPTY_BOTTLE_e &&
                (lk_att_getCatchTarget() != 0 || mWaterY > current.pos.y + 10.0f)) {
                Link07_orderCatchEvent(this, lk_att_getCatchTarget());
            }
        }
    }
    if (lkT60_endRate(&frameCtrl) < 0.01f || mProcVar2 != 0) {
        if (mProcVar7 != 0) {
            if (mProcVar2 == 0) {
                mModeFlg = (mModeFlg & ~0x400u) | 0x100;
                setBlendMoveAnime(2.4f); /* HD: HIO folded */
                mProcVar2 = 1;
            }
            if (checkEndMessage(0x14A2)) {
                dComIfGp_event_reset();
                endDemoMode();
            }
        } else if (mProcVar6 != 0) {
            procBottleGet_init();
        } else if (dComIfGp_checkPlayerStatus0_l(Link07::daPyStts0_SHIP_RIDE_e)) {
            procShipPaddle_init();
        } else {
            checkNextMode(0);
        }
    } else if (lkT60_endFrame(&frameCtrl) > m35A0 /* true60: frame end */) {
        if (mProcVar6 == 0 && !dComIfGp_checkPlayerStatus0_l(0x10000)) {
            checkNextMode(1);
        }
    }
    return TRUE;
}

/* 0243E948 */
BOOL daPy_lk_c::procBottleGet() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    setShipRidePosUseItem();
    if (lkT60_endRate(&frameCtrl) < 0.01f && checkEndMessage((u32)mEquipItem + 0x65 /* MSG_NO_FOR_ITEM */)) {
        dComIfGp_event_reset();
        lk_endEventCamera(this);
        deleteEquipItem(0);
        endDemoMode();
    } else if (!(frameCtrl.getFrame() < 9.0f)) {
        m355E = 1;
    }
    if (lkT60_pass(&frameCtrl, 39.0f)) {
        Link07_seStartSystem(Link07::JA_SE_ME_ITEM_GET_S);
        gabi::at<Link07::MessagePlayState>(dComIfGp_ea())->mMesgBgm = 2; /* dComIfGp_setMesgBgmOn2() */
    }
    return TRUE;
}

/* ---- enemy weapons (boko sticks) ---- */

/* 0243EA44 */
BOOL daPy_lk_c::procWeaponNormalSwing() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    if ((mItemButton & 2) /* swordButton() */ && mActorKeepEquip.mActor != nullptr) {
        mNoResetFlg0 = mNoResetFlg0 | 4;
    } else {
        mNoResetFlg0 = mNoResetFlg0 & ~4u;
    }
    if (mActorKeepEquip.mActor == nullptr || lkT60_endRate(&frameCtrl) < 0.01f) {
        if (mActorKeepEquip.mActor == nullptr) {
            mProcVar0 = 0;
            mNoResetFlg0 = mNoResetFlg0 & ~4u;
        }
        if (lkT60_countBranch(mCurProc, 6, mProcVar0)) {
            /* true60 (the 30 Hz timer rule; first-step AI-timer for Link): the end wait counts 30 Hz frames on the frame's FIRST step,
             * the wait branch held over the frame after the count's 0 */
            if (mProcVar0 > 0 && lkT60_countStep()) {
                mProcVar0 = (s16)(mProcVar0 - 1);
                lkT60_counted(mCurProc, 6, mProcVar0);
            }
        } else {
            mNormalSpeed = 0.0f;
            mDirection = Link07::DIR_RIGHT;
            checkNextMode(0);
            return TRUE;
        }
    } else if (frameCtrl.getFrame() > 27.0f) { /* HD: HIO folded */
        f32 sp = mNormalSpeed;
        mNormalSpeed = 0.0f;
        u8 dir = mDirection;
        mDirection = 3;
        if (checkNextMode(1)) {
            return TRUE;
        }
        mDirection = dir;
        mNormalSpeed = sp;
    }
    if (changeCutReverseProc(Link07::ANM_CUTRER)) {
        return TRUE;
    }
    mRootMoveMode = 1;
    if (mpAttnActorLockOn != nullptr) {
        setShapeAngleToAtnActor();
        s16 a = shape_angle.y;
        mProcVar2 = a;
        current.angle.y = a;
    } else {
        cLib_addCalcAngleS(&shape_angle.y, mProcVar2, 0x1E, 0x3CDF, 0x1F40); /* HD: HIO folded */
        current.angle.y = shape_angle.y;
    }
    if (lkT60_pass(&frameCtrl, 8.0f)) {
        mNormalSpeed = gabi::fmadds(std::fabs((f32)speedF), 0.4f, 11.0f);
    }
    if (lkT60_pass(&frameCtrl, 6.0f)) {
        frameCtrl.setRate(0.9f);
    }
    f32 f = frameCtrl.getFrame();
    if (!(f < 7.0f) && f < 13.0f) {
        if (!(mNoResetFlg0 & daPyFlg0_CUT_AT_FLG)) {
            setResetFlg0(resetFlg0() | 1);
            seStartSwordCut(Link07::JA_SE_LK_SW_KAZEKIRI_S);
        }
        setResetFlg0(resetFlg0() | 2);
    }
    LKT60_CHASE_S(6, &mNormalSpeed, &mCurProc, cLib_addCalc_l(&mNormalSpeed, 0.0f, 0.8f, 2.6f, 0.5f)); /* true60: frame-exact */
    return TRUE;
}

/* 0243ED14 */
BOOL daPy_lk_c::procWeaponSideSwing() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    if ((mItemButton & 2) /* swordButton() */ && mActorKeepEquip.mActor != nullptr) {
        mNoResetFlg0 = mNoResetFlg0 | 4;
    } else {
        mNoResetFlg0 = mNoResetFlg0 & ~4u;
    }
    if (lkT60_endRate(&frameCtrl) < 0.01f || mActorKeepEquip.mActor == nullptr) {
        mNormalSpeed = 0.0f;
        mDirection = Link07::DIR_RIGHT;
        checkNextMode(0);
        return TRUE;
    }
    if (frameCtrl.getFrame() > 69.0f) { /* HD: HIO folded */
        f32 sp = mNormalSpeed;
        mNormalSpeed = 0.0f;
        u8 dir = mDirection;
        mDirection = 3;
        if (checkNextMode(1)) {
            return TRUE;
        }
        mDirection = dir;
        mNormalSpeed = sp;
    }
    if (changeCutReverseProc(Link07::ANM_CUTREL)) {
        return TRUE;
    }
    if (mpAttnActorLockOn != nullptr) {
        setShapeAngleToAtnActor();
        s16 a = shape_angle.y;
        mProcVar2 = a;
        current.angle.y = a;
    } else {
        cLib_addCalcAngleS(&shape_angle.y, mProcVar2, 0x1E, 0x3CDF, 0x1F40);
        current.angle.y = shape_angle.y;
    }
    f32 f = frameCtrl.getFrame();
    if (!(f < 25.0f) && f < 32.0f) {
        if (!(mNoResetFlg0 & daPyFlg0_CUT_AT_FLG)) {
            setResetFlg0(resetFlg0() | 1);
            seStartSwordCut(Link07::JA_SE_LK_SW_KAZEKIRI_S);
        }
        setResetFlg0(resetFlg0() | 2);
    }
    return TRUE;
}

/* 0243EF08 */
BOOL daPy_lk_c::procWeaponFrontSwing_init() {
    commonProcInit(Link07::daPyProc_WEAPON_FRONT_SWING_e);
    setSingleMoveAnime(Link07::ANM_HAMSWINGBHIT, 3.2f, 0.0f, 0xB, 0.0f); /* HD: HIO folded */
    mNormalSpeed = 0.0f;
    current.angle.y = shape_angle.y;
    Link07::voiceStart(this, 1);
    seStartSwordCut(Link07::JA_SE_LK_HAMMER_SWING); /* HD */
    if (!lk_attentionLock(mpAttention)) {           /* GameCube: both branches end with mProcVar2 = shape_angle.y */
        (void)(f32)mStickDistance;
    }
    mProcVar2 = shape_angle.y;
    setBlurPosResource(0x288 /* _HAMMERFRONT_POS */);
    setEnemyWeaponAtParam(0);
    mProcVar0 = 0;
    setResetFlg0(resetFlg0() | 3);
    return TRUE;
}

enum : u32 {
    LK_HD_0255BE0C =
        0x0255BE0C, /* unnamed by the matcher: an HD stage check (d_kankyo) that tints the water particles */
};
/* HD: the water particles take the particle manager's colour (pa + 0xF0..0xF2) as prm and env colour */
static inline void lk_tintWaterEmitter(u32 em) {
    u32 pa = gabi::ea(dComIfGp_getParticle());
    u8 g = gabi::load<u8>(pa + 0xF1), r = gabi::load<u8>(pa + 0xF0), b = gabi::load<u8>(pa + 0xF2);
    gabi::at<Link07::Emitter>(em)->mGlobalPrmColor.r = r;
    gabi::at<Link07::Emitter>(em)->mGlobalPrmColor.g = g;
    gabi::at<Link07::Emitter>(em)->mGlobalPrmColor.b = b;
    u8 g2 = gabi::load<u8>(pa + 0xF1), r2 = gabi::load<u8>(pa + 0xF0), b2 = gabi::load<u8>(pa + 0xF2);
    gabi::at<Link07::Emitter>(em)->mGlobalEnvColor.g = g2;
    gabi::at<Link07::Emitter>(em)->mGlobalEnvColor.r = r2;
    gabi::at<Link07::Emitter>(em)->mGlobalEnvColor.b = b2;
}

/* 0243DBFC */
BOOL daPy_lk_c::procBottleOpen() {
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    setShipRidePosUseItem();
    u32 self = gabi::ea(this);
    if (Link07::underHeap(this, 0).mIdx == Link07::dRes_INDEX_LKANM_BCK_BINOPENPRE_e) {
        if (lkT60_endRate(&frameCtrl) < 0.01f) {
            if (mEquipItem == Link07::dItemNo_FAIRY_BOTTLE_e) {
                setSingleMoveAnime(Link07::ANM_BINOPENB, 1.0f, 0.0f, 0x7C, 5.0f); /* HD: HIO folded */
            } else {
                setSingleMoveAnime(Link07::ANM_BINOPENA, 1.0f, 0.0f, 0x45, 5.0f);
            }
        } else if (lkT60_pass(&frameCtrl, 32.0f)) {
            m355E = 0;
            mRightHandIdx = 8; /* HANDS_JNT_CL_RHANDC_e */
        }
    } else {
        u32 em = gabi::ea(mProcEffectEcallBack0.mpEmitter.get());
        if (em != 0 && mProcVar2 == 0 && em + 0x1AC != 0 /* getParticleList() */ &&
            gabi::ea(gabi::at<Link07::Emitter>(em)->mpLastParticle.get()) != 0 /* getLast() */) {
            u32 ptcl =
                gabi::ea(gabi::at<Link07::Emitter>(em)->mpLastParticle->mpObject.get()); /* getLast()->getObject() */
            f32 py = gabi::at<Link07::Particle>(ptcl)->mGlobalPosition.y;                /* getGlobalPosition() */
            f32 pz = gabi::at<Link07::Particle>(ptcl)->mGlobalPosition.z;
            f32 px = gabi::at<Link07::Particle>(ptcl)->mGlobalPosition.x;
            gabi::Local<cXyz> pos;       /* sp+0x18 (GameCube sp64) */
            gabi::Local<cXyz> start;     /* sp+0x24 (GameCube sp58) */
            gabi::Local<be<f32>> waterY; /* sp+0x3C */
            mGndChkPos.z = pz;
            f32 y100 = py + 100.0f;
            pos->x = px;
            mGndChkPos.x = px;
            mGndChkPos.y = y100;
            pos->y = y100;
            BOOL inWater = FALSE;
            pos->z = pz;
            f64 g1 = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk);
            lk_xyz_copy(gabi::at<cXyz>(self + 0xCB0), pos);                /* mLavaGndChk.SetPos() */
            f64 g2 = Link07_groundCrossUnrounded(dComIfG_Bgsp(), mGndChk); /* (GameCube bug kept: mGndChk again) */
            f64 top;
            BOOL splash;
            if (Link07_getWaterY(pos.get(), waterY.get()) && (f64)(f32)*waterY > g1) {
                f32 w = *waterY;
                if ((f64)w > g2) {
                    top = w;
                    inWater = TRUE;
                } else {
                    top = g2;
                }
            } else {
                top = g1 > g2 ? g1 : g2;
            }
            splash = top > (f64)(f32)(py + 15.0f);
            if (splash) {
                pos->y = (f32)top;
                mProcVar2 = 1;
                dPa_control_c* pa = dComIfGp_getParticle();
                u32 em2 = gabi::ea(dPa_control_set(
                    pa, 1, Link07::ID_IT_JN_WP_SHIBUKI, pos, nullptr, gabi::at<cXyz>(0x10036188) /* splash_scale */,
                    0xFF, nullptr, -1, gabi::at<GXColor>(self + 0x1A8), gabi::at<GXColor>(self + 0x1A8), nullptr));
                if (em2 != 0) {
                    gabi::at<Link07::Emitter>(em2)->mMaxFrame = 0x14; /* setMaxFrame() */
                    gabi::at<Link07::Emitter>(em2)->mRate = 8.0f;     /* setRate() */
                    if (Link07_checkDaylightPresetHD()) {
                        lk_tintWaterEmitter(em2);
                    }
                }
                if (inWater) {
                    dPa_control_c* pa2 = dComIfGp_getParticle();
                    dPa_control_set(pa2, 5, Link07::ID_IT_JN_WP_HAMON03, pos, nullptr,
                                    gabi::at<cXyz>(0x10036194) /* ripple_scale */, 0xFF,
                                    gabi::at<dPa_levelEcallBack>(0x1047B2E4 /* mSingleRippleEcallBack */), -1, nullptr,
                                    nullptr, nullptr);
                    start->x = pos->x;
                    start->y = pos->y;
                    start->z = pos->z;
                } else {
                    f32 x = pos->x, yy = pos->y, z = pos->z;
                    mProcVar0 = 1;
                    m370C.z = z;
                    m370C.x = x;
                    start->x = x;
                    m370C.y = yy;
                    start->y = yy;
                    start->z = z;
                }
                cM3dGLin_SetStartEnd(gabi::at<cM3dGCps>(gabi::ea(mAtCps[1].mCps)), start.get(), pos.get());
                mAtCps[1].mGObjAt.mVec.x = 0.0f; /* mAtCps[1].SetAtVec(0) */
                gabi::at<Link07::CapsuleGeometry>(gabi::ea(mAtCps[1].mCps))->mRadius =
                    50.0f; /* mAtCps[1].SetR(50.0f) */
                mAtCps[1].mGObjAt.mVec.y = 0.0f;
                mAtCps[1].mGObjAt.mVec.z = 0.0f;
            } else {
                pos->y = py;
            }
            u32 mtx = lk_getAnmMtx(gabi::ea(mpCLModel.get()), Link07::CL_JNT_CL_LHANDA_e);
            gabi::Local<cXyz> d;                      /* sp+0x40 */
            gabi::Local<cXyz> vec;                    /* sp+0x4C (GameCube sp40) */
            start->x = gabi::at<Mtx34>(mtx)->m[0][3]; /* mDoMtx_multVecZero */
            start->y = gabi::at<Mtx34>(mtx)->m[1][3];
            start->z = gabi::at<Mtx34>(mtx)->m[2][3];
            cXyz_mi(pos, d, start);
            lk_xyz_copy(vec, d);
            cM3dGLin_SetStartEnd(gabi::at<cM3dGCps>(gabi::ea(mAtCps[0].mCps)), start.get(), pos.get());
            lk_xyz_copy(gabi::at<cXyz>(self + 0x7B98), vec); /* mAtCps[0].SetAtVec() */
            mProcVar3 = 1;
        }
        if (lkT60_endRate(&frameCtrl) < 0.01f) {
            Link07_clearActorKeep(&mActorKeepRope);
            if (mDemo.mDemoType == 5 /* checkSpecialDemoMode() */) {
                lk_endEventCamera(this);
                dComIfGp_event_reset();
                endDemoMode();
            } else {
                dComIfGp_evmng_cutEnd(mStaffIdx);
            }
        } else if (mProcVar4 == 0) {
            u16 item = mEquipItem;
            BOOL water = (item == Link07::dItemNo_WATER_BOTTLE_e || item == Link07::dItemNo_FOREST_WATER_e);
            if (water && lkT60_pass(&frameCtrl, 9.0f)) {
                seStartOnlyReverb(Link07::JA_SE_LK_SPRINKLE_WATER);
                u32 mtx = lk_getAnmMtx(gabi::ea(mpCLModel.get()), Link07::CL_JNT_CL_LHANDA_e);
                Link07_makeMtxFollowEmitterColor(&mProcEffectEcallBack0, Link07::ID_AK_JN_SPILLWATER00, mtx, &current.pos, self + 0x1A8,
                                                 self + 0x1A8);
                if (Link07_checkDaylightPresetHD() && gabi::ea(mProcEffectEcallBack0.mpEmitter.get()) != 0) {
                    u32 pa = gabi::ea(dComIfGp_getParticle());
                    u32 e = gabi::ea(mProcEffectEcallBack0.mpEmitter.get());
                    u8 g = gabi::at<Link07::ParticleManager>(pa)->mGlobalColor.g,
                       r = gabi::at<Link07::ParticleManager>(pa)->mGlobalColor.r,
                       b = gabi::at<Link07::ParticleManager>(pa)->mGlobalColor.b;
                    gabi::at<Link07::Emitter>(e)->mGlobalPrmColor.r = r;
                    gabi::at<Link07::Emitter>(e)->mGlobalPrmColor.g = g;
                    gabi::at<Link07::Emitter>(e)->mGlobalPrmColor.b = b;
                    u8 g2 = gabi::at<Link07::ParticleManager>(pa)->mGlobalColor.g,
                       r2 = gabi::at<Link07::ParticleManager>(pa)->mGlobalColor.r;
                    u32 e2 = gabi::ea(mProcEffectEcallBack0.mpEmitter.get());
                    u8 b2 = gabi::at<Link07::ParticleManager>(pa)->mGlobalColor.b;
                    gabi::at<Link07::Emitter>(e2)->mGlobalEnvColor.g = g2;
                    gabi::at<Link07::Emitter>(e2)->mGlobalEnvColor.r = r2;
                    gabi::at<Link07::Emitter>(e2)->mGlobalEnvColor.b = b2;
                }
                s32 spl = 0; /* dCcG_At_Spl_UNK0 */
                if (mEquipItem != 0x56) {
                    mForestWaterUseTimer = 3;
                    setNoResetFlg1(noResetFlg1() | daPyFlg1_FOREST_WATER_USE);
                    spl = 4; /* dCcG_At_Spl_UNK4 */
                }
                Link07_setAttackParamWord(this, Link07::AT_TYPE_WATER, 0, spl, 0, 0, 0, 5.0f);
            } else {
                item = mEquipItem;
                BOOL empty;
                if (item == 0x57) {
                    empty = !(frameCtrl.getFrame() < 0.0f); /* HD: HIO folded */
                } else if (item == 0x59) {
                    empty = FALSE;
                } else {
                    empty = !(frameCtrl.getFrame() < 15.0f);
                }
                if (empty) {
                    u16 demo = mDemo.mDemoType;
                    Link07::models(this).mpBottleContentsModel = nullptr;
                    mProcVar4 = 1;
                    u32 itemSave = dComIfGs_ea() + SAVE_OFF(mSavedata.mPlayer.mPlayerItem);
                    if (demo == 5) {
                        Link07_setEquipBottleItemEmpty(itemSave, (u32)mReadyItemBtn);
                    } else if (Link07::gameInfo()->play.mEvtCtrl.mTalkButton == 1 /* dTalkBtn_X_e */) {
                        Link07_setEquipBottleItemEmpty(dComIfGs_ea() + SAVE_OFF(mSavedata.mPlayer.mPlayerItem),
                                                       0 /* dItemBtn_X_e */);
                    } else {
                        u32 slot = Link07::gameInfo()->play.mEvtCtrl.mTalkButton == 2 /* dTalkBtn_Y_e */ ? 1 : 2;
                        Link07_setEquipBottleItemEmpty(dComIfGs_ea() + SAVE_OFF(mSavedata.mPlayer.mPlayerItem), slot);
                    }
                    if (mEquipItem == 0x57) {
                        mModeFlg = mModeFlg | 0x8000000;
                        u32 fairy = Link07_makeFairyWord(this, gabi::ea(&mLeftHandPos), 2);
                        Link07_setActorKeepWord(&mActorKeepRope, fairy);
                    } else if (mEquipItem == Link07::dItemNo_FIREFLY_BOTTLE_e) {
                        fopAcM_create(Link07::fpcNm_NH_e, 1, gabi::at<cXyz>(self + 0x3F0), current.roomNo, &shape_angle,
                                      nullptr, -1, 0);
                    }
                }
            }
        } else if (frameCtrl.getFrame() > 40.0f) {
            Link07_endMtxFollow(&mProcEffectEcallBack0);
        }
    }
    /* true60 (the 30 Hz timer rule / 8): the wet marks repeat every 3 frames (two draws each): on the frame's step */
    if (mProcVar0 > 0 && lk07_perFrame()) {
        mProcVar0 = (s16)(mProcVar0 - 1);
        if (mProcVar0 == 0) {
            gabi::Local<cXyz> mark; /* sp+0x30 */
            f32 r1 = cM_rndFX(45.0f);
            f32 x = gabi::fadds_ppc(m370C.x, r1);
            f32 y = m370C.y;
            f32 r2 = cM_rndFX(45.0f);
            f32 z = gabi::fadds_ppc(m370C.z, r2);
            mark->x = x;
            mark->y = y;
            mark->z = z;
            Link07_createKyActor(Link07::fpcNm_WATER_MARK_e, 1, mark.get(), 0, 0);
            mProcVar0 = 3;
        }
    }
    return TRUE;
}

enum : u32 {
    LK_HD_023D83D8 =
        0x023D83D8, /* unnamed by the matcher: HD, stops Link's water-drop emitters (actor_condition bit 4) */
};
/* the tact audio helpers (m_Do_audio): f1 results kept unrounded where the code computes with them */

static inline u32 ppc_divwu_l(u32 a, u32 b) { return b ? a / b : 0; }

/* true60 (UI succ12 2026-11-22; Command Melody -> Medli, route with WWHD_T60_EVENTS60=1):
 * Link's update clears the button statuses (Do / R / B: play.mAStatus) at its start on EVERY step (d_a_player_main_04
 * execute), and procTactWait sets the B status RETURN (7, read by the HUD meter's conduct test, dMeter statusCheck) in its
 * body. When the judge's match starts the match wait (mProcVar1 = 30 / 15) on the frame's first step, the frame's later
 * steps take the held count branch (site 7, first-step AI-timer) and return before that set: the tick30 meter (dMeter_Execute, once a
 * frame from the draw) then saw B status 0x35 instead of A's 7 and hid the B button (hud +0x3E bit 2) a frame early
 * (uiFQ2: A sets mProcVar1 30 in frame 3713, its meter clears the bit in 3714; B in 3713 = its own match frame).
 * Form: the frame's later steps whose held return skips the body keep the B status the first step's update left (A's
 * frame-end value); a frame whose first step counted (the next frames) is unchanged (A's update returns there too).
 * NC WWHD_T60_TACTWAITSTS_NEGCTRL=1. dt 1: the original. */
struct Lk07TactWaitStatus {
    uint32_t stamp;
    u8 value;
    bool valid;
};
static Lk07TactWaitStatus s_lk07TactWaitStatus;
static inline bool lk07_tactWaitStsNegctrl() {
#if defined(GABI_GAME_BUILD) && GABI_T60
    static const bool nc = [] { const char* e = getenv("WWHD_T60_TACTWAITSTS_NEGCTRL"); return e && e[0] == '1'; }();
    return nc;
#else
    return false;
#endif
}
/* the match wait was set on this step: the B status the update has left so far (nothing later in it changes it) */
static inline void lk07_tactWaitSet() {
    if (t60::dt() == 1.0f) {
        return;
    }
    s_lk07TactWaitStatus.stamp = t60_step_counter();
    s_lk07TactWaitStatus.value = dComIfGp_getBStatus_l();
    s_lk07TactWaitStatus.valid = true;
}
/* a later step of the frame that set the match wait: back to that update's B status */
static inline void lk07_tactWaitHeldStatus() {
    if (t60::dt() == 1.0f || lk07_tactWaitStsNegctrl()) {
        return;
    }
    const Lk07TactWaitStatus& l = s_lk07TactWaitStatus;
    if (l.valid && t60_step_counter() - l.stamp < t60::steps()) {
        dComIfGp_setBStatus_l(l.value);
    }
}

/* true60: the metronome reads TACT_INPUT and mProcVar3 before Link's next frame starts.
 * The song lesson reads the same pair. execute clears mResetFlg0 on each step, but the judge
 * runs only once. Keep the judged note through the rest of this frame using the executor's latch.
 * NC WWHD_T60_TACTINPUT_NEGCTRL=1. dt 1: the original. */
static inline bool lk07_tactInputHeld(u32 player) {
    if (lkT60_countStep()) {
        return false;
    }
#if defined(GABI_GAME_BUILD) && GABI_T60
    static const bool nc = [] { const char* e = getenv("WWHD_T60_TACTINPUT_NEGCTRL"); return e && e[0] == '1'; }();
    if (nc) {
        return false;
    }
#endif
    const u32 mask = daPy_py_c::daPyRFlg0_TACT_INPUT;
    return (t60py::status_frame(player, mask) & mask) != 0;
}

/* 0243A094 */
BOOL daPy_lk_c::procTactWait() {
    u32 self = gabi::ea(this);
    if (actor_condition & 4) { /* HD */
        offBodyEffect();
    }
    setShipRidePosUseItem();
    /* true60 (the 30 Hz timer rule / 11; the first-step AI-timer rule for Link): the baton's frame counts (match wait
     * mProcVar1, count-up, timeout m35AC, input holds m35A4 / m35A8, beat counter m35A0, judge delay mProcVar0) count
     * 30 Hz frames on the frame's FIRST step, with the input they are judged against (first-step input): the count, the beat test
     * (m35A0 against the audio's beat length), the judge and the decisions they drive fall in the same update as at 30 Hz.
     * A count that ends on the first step holds its branch over the frame's later steps (the match wait's end: site 7;
     * the input holds' release: sites 8 / 9, applied by the next frame's first step as by the original's next update).
     * The ambient play (a sound, no logic) once a frame on the frame's first step, before the tests. */
    if (lk07_tactAmbientStep()) {
        Link07_tactAmbientPlay();
    }
    s32 p6 = mProcVar6;
    if (p6 == -4) {
        dComIfGp_evmng_cutEnd(mStaffIdx);
        return TRUE;
    }
    const bool inputHeld = lk07_tactInputHeld(self);
    if (inputHeld) {
        onResetFlg0(daPyRFlg0_TACT_INPUT); /* before the match wait returns on the last note */
    }
    s16 p1 = mProcVar1;
    if (lkT60_countBranch(mCurProc, 7, p1)) {
        if (!lkT60_countStep()) {
            lk07_tactWaitHeldStatus(); /* true60 */
            return TRUE;
        }
        p1 = (s16)(p1 - 1);
        mProcVar1 = p1;
        lkT60_counted(mCurProc, 7, p1);
        if (mProcVar6 == -5) {
            f32 t = m35A0 + 1.0f;
            p1 = mProcVar1;
            m35A0 = t;
        }
        if (p1 != 0) {
            return TRUE;
        }
        p6 = mProcVar6;
        if (p6 == -5 || p6 == 6 || p6 == 7) {
            dComIfGp_evmng_cutEnd(mStaffIdx);
            Link07::gameInfo()->play.mMetronome = 0; /* dComIfGp_setMetronomeOff() */
            return TRUE;
        }
        if (p6 == -1 || p6 == -3 || p6 >= 0) {
            procTactPlay_init(mProcVar7, p6 == -1, p6 >= 0);
        }
        return TRUE;
    }
    if (p1 < -1 && lkT60_countStep()) { /* HD: a short count-up before the wait reacts */
        p1 = (s16)(p1 + 1);
        mProcVar1 = p1;
        p6 = mProcVar6;
    }
    if ((u32)p6 == 1 || ((u32)p6 >= 5 && (u32)p6 <= 7)) {
        f32 t = m35AC;
        if (!(t < 0.0f) && lkT60_countStep()) {
            m35AC = t - 1.0f;
            p6 = mProcVar6;
        }
        if (p6 == 5) {
            dComIfGp_setBStatus_l(Link07::dActStts_RETURN_e); /* HD: the B status (GameCube: A) */
        }
        p1 = mProcVar1;
    } else if (p6 != -5) {
        dComIfGp_setBStatus_l(7);
        p1 = mProcVar1;
    }
    BOOL cancel = TRUE;
    if (!checkTactCancelTrigger()) {
        // HD: cancels once Link falls during the count-up; the port's Classic Wind Waker skips that (port_hooks.h)
        if (!(p1 < -1) || mAcch.ChkGroundHit() || PORT_CLASSIC_TACT()) {
            cancel = FALSE;
        }
    }
    if (p1 == 0 || (cancel && dComIfGp_getBStatus_l() == 7) || !(m35AC > 0.0f)) {
        if (p1 != 0 && mProcVar1 != 0) {
            resetActAnimeUpper(Link07::UPPER_MOVE2_e, -1.0f);
            resetActAnimeUpper(Link07::UPPER_MOVE1_e, -1.0f);
            /* true60 (sound form; glue-sound check N-step spec: 2 starts over 2 steps): the cancel holds until the
             * event manager ends the procedure (the next frame), so each update of the frame repeats it: the cancel
             * sound once per frame, on the tick30 step */
            if (lk07_perFrame())
                Link07_seStartSystem(Link07::JA_SE_TAKT_USE_CANCEL);
        }
        Link07::gameInfo()->play.mMetronome = 0; /* dComIfGp_setMetronomeOff() */
        if (cancel && mProcVar6 == 5) {
            m35AC = -1000.0f;
        }
        if (mProcVar6 == -1) {
            dComIfGp_event_reset();
            lk_endEventCamera(this);
            endDemoMode();
        } else {
            dComIfGp_evmng_cutEnd(mStaffIdx);
        }
        Link07_tactReset();
        return TRUE;
    }
    s32 right, left;
    BOOL count;
    u8 tactOn = l_hdSystem.mpSystem->mpTactInput->mTactOn; /* HD */
    if (tactOn != 0 && mProcVar6 != -5) {
        right = Link07_tactDirection(1, (s32)mProcVar2);
        left = Link07_tactDirection(0, (s32)mProcVar3);
        if (left == 0) { /* HD: the GamePad input */
            left = Link07_cursorStateWord(gabi::ea(l_pad.mpPad.get()));
        }
        count = m3624 != 0;
        Link07_tactSetVolume(mStickDistance * cM_scos(mStickAngle));
    } else {
        right = mProcVar2;
        left = mProcVar3;
        count = tactOn != 0;
    }
    if (count && lkT60_countStep()) { /* HD: GameCube counts every frame */
        m35A0 = m35A0 + 1.0f;
    }
    if ((u32)right != (u32)(s32)mProcVar2) {
        f32 w = m35A4;
        const bool releaseHeld = right == 0 && lkT60_countHeld(mCurProc, 8, (s32)w); /* true60: first-step AI-timer hold */
        if ((!(w > 0.0f) && !releaseHeld) || right != 0) {
            setActAnimeUpper((u32)getTactPlayRightArmAnm(right), Link07::UPPER_MOVE1_e, 0.08f, 0.0f, -1, 4.0f);
            if (right == 0 || right == 2 || right == 4) {
                mFrameCtrlUpper[1].setRate(0.8f);
                mFrameCtrlUpper[1].setFrame(mFrameCtrlUnder[0].getFrame());
            }
            s16 r = mProcVar2;
            if (r == 4 || r == 2 || right == 4 || right == 2) {
                Link07_tactReset();
                Link07_tactSetBeat(right);
                mProcVar5 = 0;
                m35A0 = 0.0f;
                Link07_initOldFrameMorf((u32)m_old_fdata, 5.0f, 0, 0x2A);
                m3624 = 0;
                mProcVar0 = -1;
            }
            mProcVar2 = (s16)right;
            lk_anmRatio_set(self + 0x5828, 0.0f); /* mAnmRatioUpper[UPPER_MOVE1_e].setRatio(0.0f) */
            if (mProcVar2 != 0) {
                m35A4 = 2.0f;
            }
        } else if (lkT60_countStep()) {
            m35A4 = w - 1.0f;
            lkT60_counted(mCurProc, 8, (s32)m35A4);
        }
    } else if (mProcVar2 != 0) {
        m35A4 = 2.0f;
    }
    BOOL beatSet = FALSE;
    f64 beat;
    f32 cnt;
    /* A later stick change must not replace the judged direction or restart its release timer. */
    if (!inputHeld && (u32)left != (u32)(s32)mProcVar3) {
        f32 w = m35A8;
        const bool releaseHeld = left == 0 && lkT60_countHeld(mCurProc, 9, (s32)w); /* true60: first-step AI-timer hold */
        if ((!(w > 0.0f) && !releaseHeld) || left != 0) {
            setActAnimeUpper((u32)getTactPlayLeftArmAnm(left), Link07::UPPER_MOVE2_e, 1.0f, 0.0f, -1,
                             4.0f); /* HD: HIO folded */
            mProcVar3 = (s16)left;
            lk_anmRatio_set(self + 0x5838, 0.0f); /* mAnmRatioUpper[UPPER_MOVE2_e].setRatio(0.0f) */
            Link07_tactArmSoundPlay(left);
            if (mProcVar3 != 0) {
                m35A8 = 2.0f;
                if (mProcVar5 == 0) { /* HD: the first input starts the beat */
                    m3624 = Link07_tactGetBeatWord();
                    f64 bf = Link07_tactGetBeatFramesUnrounded();
                    cnt = (f32)bf;
                    m35A0 = cnt;
                    beat = Link07_tactGetBeatFramesUnrounded();
                    beatSet = TRUE;
                }
            }
        } else {
            cnt = m35A0;
            if (lkT60_countStep()) {
                m35A8 = w - 1.0f;
                lkT60_counted(mCurProc, 9, (s32)m35A8);
            }
            beat = Link07_tactGetBeatFramesUnrounded();
            beatSet = TRUE;
        }
    } else if (!inputHeld && mProcVar3 != 0) {
        m35A8 = 2.0f;
    }
    if (!beatSet) {
        cnt = m35A0;
        beat = Link07_tactGetBeatFramesUnrounded();
    }
    s16 p0;
    bool beatCounted = false;
    /* true60 (first-step AI-timer for Link): the beat test once a frame, on the counting step; the baton's flash (the brk frame) it
     * sets holds over the frame's later steps as over the original's frame */
    const bool beatStep = lkT60_countStep();
    if (beatStep && !((f64)cnt < beat)) {
        Link07_tactMetronomePlay((s32)mProcVar5, (s32)mProcVar3);
        /* mpEquipItemBrk->setFrame(getFrameMax() - 0.001f) (HD brkAnm at +0x48F8, its end frame at +0xA) */
        anm_setFrame_hd(gabi::ea(&Link07::models(this).mEquipItemBrk),
                        (f32)Link07::models(this).mEquipItemBrk.mEndFrame - 0.001f, 0x10, 0x20);
        mProcVar0 = 3;
        f64 bf = Link07_tactGetBeatFramesUnrounded();
        f32 nc = (f32)((f64)(f32)m35A0 - bf);
        u32 m24 = m3624;
        m35A0 = nc;
        if (m24 != 0) { /* HD: a countdown of beats (GameCube toggles 0/1) */
            p0 = mProcVar0;
            m3624 = m24 - 1;
            beatCounted = true;
        }
    } else if (beatStep) {
        anm_setFrame_hd(self + 0x48F8, 0.0f, 0x10, 0x20); /* mpEquipItemBrk->setFrame(0.0f) */
    }
    if (!beatCounted) {
        p0 = mProcVar0;
    }
    if (p0 >= 0) {
        if (p0 > 0 && lkT60_countStep()) {
            p0 = (s16)(p0 - 1);
            mProcVar0 = p0;
        }
        if (p0 == 0) {
            s32 judge = Link07_tactJudge((s32)mProcVar5, (s32)mProcVar3);
            mProcVar7 = judge;
            s16 p5 = (s16)(mProcVar5 + 1);
            mProcVar5 = p5;
            s32 nbeat = Link07_tactGetBeatSignedWord();
            u32 rf = resetFlg0();
            s32 song = mProcVar6;
            if (!(p5 < nbeat)) {
                mProcVar5 = 0;
            }
            setResetFlg0(rf | daPyRFlg0_TACT_INPUT);
            mProcVar0 = -1;
            BOOL match = FALSE;
            if (song >= 0) {
                match = (u32)song == (u32)mProcVar7;
            } else if (song == -1 || song == -3) {
                s32 j = mProcVar7;
                match = j >= 0 && j != 6 && j != 7 && dComIfGs_isTact((u8)j);
            }
            if (match) {
                mProcVar1 = 0x1E;
                lk07_tactWaitSet(); /* true60 */
                Link07_seStartSystem(Link07::JA_SE_WTAKT_MATCH_SIGNAL);
                m35A0 = 0.0f;
            } else {
                mProcVar7 = -1;
                if (mProcVar6 == -5) {
                    s16 m4 = (s16)(mProcVar4 + 1);
                    mProcVar4 = m4;
                    if (m4 == 6) {
                        mProcVar1 = 0xF;
                        lk07_tactWaitSet(); /* true60 */
                    }
                } else if (mProcVar6 == -2) {
                    s16 m4 = (s16)(mProcVar4 + 1);
                    mProcVar4 = m4;
                    if (m4 == 5) {
                        m35A0 = 0.0f;
                        mProcVar1 = 0x1E;
                        lk07_tactWaitSet(); /* true60 */
                    }
                }
            }
        }
    }
    mFrameCtrlUpper[2].setRate(1.0f); /* HD: HIO folded */
    if (mProcVar1 >= 0) {
        return TRUE;
    }
    /* the arm swing frame follows the global frame counter in beats */
    f32 two = (f32)(Link07_tactGetBeatFramesUnrounded() * 2.0);
    u32 period;
    if (two < 2147483648.0f) {
        period = (u32)gabi::ftoi(two);
    } else {
        period = (u32)gabi::ftoi(two - 2147483648.0f) + 0x80000000u;
    }
    u32 frm = l_frameCounter;
    f32 phase = (f32)(frm - ppc_divwu_l(frm, period) * period);
    if (t60::dt() != 1.0f) { /* true60 (the 60 Hz counter rule): the arm swing at the step's phase of the 30 Hz counter */
        phase = phase - lk07CounterLag();
        if (phase < 0.0f) {
            phase = phase + (f32)period;
        }
    }
    f32 r = (f32)((f64)phase / (f64)(f32)(Link07_tactGetBeatFramesUnrounded() * 2.0));
    mFrameCtrlUnder[0].setFrame(r * (f32)mFrameCtrlUnder[0].getEnd());
    mFrameCtrlUpper[1].setFrame(r * (f32)mFrameCtrlUpper[1].getEnd());
    gabi::at<Link07::AnmRatioPack>(gabi::ea(mAnmRatioUnder))->mAnmTransform->mFrame = mFrameCtrlUnder[0].getFrame();
    Link07::FrameAnimation* up = gabi::at<Link07::AnmRatioPack>(gabi::ea(mAnmRatioUpper))[1].mAnmTransform;
    if (up != 0) {
        up->mFrame = mFrameCtrlUpper[1].getFrame();
    }
    return TRUE;
}

/* clamp a GHS s16 accumulator to +-lim */
static inline s16 lk_clampS(s32 v, s32 lim) { return (s16)(v > lim ? lim : (v < -lim ? -lim : v)); }

/* true60 (the mixed-pair hit-flag rule): the wind cylinder's TG hit from a wind source (fans, gusts, tornadoes: an
 * unconverted party, a mixed pair) is set by the tick30 collision Move only and read on the next frame's first step;
 * that step's Move clears it. The 30 Hz game sees the hit (and its push vector) for the whole frame, so the first
 * step's hit and vector hold over the frame's other steps (a later step's own hit still counts). A frame whose first
 * step did not come here (the glide started on a later step) uses the step's own hit. dt 1: the hit itself. */
static bool s_lk07WindHeld;
static uint32_t s_lk07WindFrame;
/* host floats (2026-11-19 beprobe: a host cXyz static accessed the guest word at ea(host address)) */
struct Lk07WindXyz { f32 x, y, z; };
static Lk07WindXyz s_lk07WindVec;
static inline bool lk07_windTgHit(dCcD_Cyl* cyl, cXyz* vec) {
    const bool hit = cyl->ChkTgHit();
    if (hit) {
        lk_xyz_copy(vec, &cyl->mGObjTg.mRVec);
    }
    if (t60::dt() == 1.0f) {
        return hit;
    }
    const uint32_t now = t60_step_counter();
    if (t60::first_step()) {
        s_lk07WindFrame = now;
        s_lk07WindHeld = hit;
        if (hit) {
            s_lk07WindVec.x = vec->x;
            s_lk07WindVec.y = vec->y;
            s_lk07WindVec.z = vec->z;
        }
        return hit;
    }
    if (!hit && s_lk07WindHeld && now - s_lk07WindFrame < t60::steps()) {
        vec->x = s_lk07WindVec.x;
        vec->y = s_lk07WindVec.y;
        vec->z = s_lk07WindVec.z;
        return true;
    }
    if (hit && !s_lk07WindHeld && now - s_lk07WindFrame < t60::steps() && !lkT60Glide::windHitNc())
        return false; /* true60 (d_a_player_glide_t60.h): a hit first seen on a later step is the next frame's */
    return hit;
}

/* 02438E78 */
BOOL daPy_lk_c::procFanGlide() {
    u32 self = gabi::ea(this);
    J3DFrameCtrl& frameCtrl = mFrameCtrlUnder[0];
    if (mProcVar1 != 0 && lkT60_countStep()) { /* true60 (the 30 Hz timer rule; first-step AI-timer for Link): the cancel lock counts
                                                 * 30 Hz frames on the frame's first step (before its test: no hold) */
        mProcVar1 = (s16)(mProcVar1 - 1);
    }
    if (lkT60_pass(&frameCtrl, 4.0f)) {
        dPa_control_c* pa = dComIfGp_getParticle();
        u32 em = gabi::ea(dPa_control_set(pa, 1, Link07::ID_AK_JN_LEAFPARACHUTE00, &current.pos, nullptr, nullptr, 0xFF,
                                          nullptr, -1, nullptr, nullptr, nullptr));
        if (em != 0) {
            u32 mtx = lk_getAnmMtx(gabi::ea(mpCLModel.get()), Link07::CL_JNT_HEAD_JNT_e);
            Link07_setParticleMatrix(gabi::at<Mtx34>(mtx), em + 0x1F0, em + 0x22C); /* setGlobalRTMatrix() */
        }
    }
    if (lkT60_endRate(&frameCtrl) < 0.01f && mProcVar6 == 0 &&
        gabi::ea(mProcEffectEcallBack0.mpEmitter.get()) == 0 /* mProcEffectEcallBack0.getEmitter() */) {
        u32 mtx = lk_getAnmMtx(gabi::ea(mpCLModel.get()), 0xF);
        Link07_makeMtxFollowEmitter(&mProcEffectEcallBack0, Link07::ID_AK_JN_LEAFPARACHUTE01, mtx, &current.pos, nullptr);
    }
    if (!(frameCtrl.getFrame() > 2.0f) && mProcVar6 == 0) {
        return TRUE;
    }
    if (mAcch.ChkGroundHit()) {
        if (checkHeavyStateOn()) {
            return changeLandProc(0.6f); /* HD: HIO folded */
        }
        return procLand_init(0.6f, 1);
    }
    if (checkJumpFlower() || checkJumpRideShip()) {
        return TRUE;
    }
    /* true60 (check item, the 30 Hz timer rule): the water-skim sound repeats on a 6-frame countdown: on the frame's step */
    if (gabi::ea(gabi::at<daPy_mtxFollowEcallBack_c>(gabi::ea(mRippleEcallBack))->mpEmitter.get()) != 0 /* mRippleEcallBack.getEmitter() */ &&
        lk07_perFrame()) {
        if (mProcVar5 == 0) {
            seStartOnlyReverb(Link07::JA_SE_LK_FAN_CHUTE_WATER);
            mProcVar5 = 6;
        } else {
            mProcVar5 = (s16)(mProcVar5 - 1);
        }
    }
    if (mProcVar0 <= 0) {
        lkT60Glide::start(); /* true60: the start frame (d_a_player_glide_t60.h) */
        if (!checkHeavyStateOn()) {
            maxFallSpeed = -2.0f; /* HD: HIO folded */
            if (mProcVar0 == 0) {
                mProcVar0 = 1;
                mNormalSpeed = 12.0f;
                speed.y = 15.0f;
                return TRUE;
            }
            speed.y = 15.0f;
        }
        mProcVar0 = 1;
        return TRUE;
    }
    if (lkT60Glide::startFrame()) { /* true60: the start frame's later steps: the start only */
        return TRUE;
    }
    /* true60 (the 30 Hz timer rule): the magic drain (one point per 40 frames) counts 30 Hz frames: on the frame's step */
    if (!dComIfGp_event_runCheck_l() && lkT60_countStep()) { /* first-step AI-timer for Link: the drain on the frame's first step */
        s32 m7 = mProcVar7 - 1;
        mProcVar7 = m7;
        if (m7 == 0 && dComIfGs_getMagic() != 0 /* dComIfGs_getMagic() >= 1 */) {
            be<s16>& magicCount = Link07::gameInfo()->play.mItemMagicCount;
            magicCount = (s16)(magicCount - 1); /* dComIfGp_setItemMagicCount(-1) */
            mProcVar7 = 0x28;
        }
    }
    BOOL close = FALSE;
    if (mProcVar1 == 0) {
        dComIfGp_setDoStatus_l(Link07::dActStts_CANCEL_e);
        if (mProcVar1 == 0 && (mItemTrigger & 3) /* doTrigger() || cancelTrigger() */) {
            close = TRUE;
        }
    }
    if (!close && dComIfGs_getMagic() == 0 && mProcVar7 == 0) {
        close = TRUE;
    }
    if (close) {
        f32 x = current.pos.x, y = current.pos.y;
        mProcStartPos.x = x;
        f32 z = current.pos.z;
        mProcStartPos.y = y;
        mProcStartPos.z = z;
        mFallStartY = y;
        seStartOnlyReverb(Link07::JA_SE_LK_FAN_CHUTE_CLOSE);
        if (mItemTrigger & 2 /* swordTrigger() */) {
            setAnimeEquipSword(0);
        }
        return procFall_init(2, 6.0f); /* HD: HIO folded */
    }
    if (lkT60Glide::gravityCheck() && speed.y < -gravity && !checkHeavyStateOn()) { /* true60: frame start */
        gravity = -0.5f;
        maxFallSpeed = -2.0f;
    }
    if (checkSetItemTrigger(Link07::dItemNo_DEKU_LEAF_e, 1) && lkT60_endRate(&frameCtrl) < 0.01f && mProcVar6 == 0) {
        setSingleMoveAnime(Link07::ANM_USEFANB, 0.5f, 1.0f, 0xD, 0.0f);
        u32 res = getItemAnimeResource(Link07::dRes_INDEX_LKANM_BCK_FANBA_e);
        Link07_setParachuteAnimation(gabi::ea(Link07::models(this).mpParachuteFanMorf.get()), res, 0, 0.0f, 0.5f, 1.0f,
                                     13.0f, 0);
        gravity = -2.5f;
        Link07::voiceStart(this, 5);
        seStartOnlyReverb(Link07::JA_SE_LK_FAN_CHUTE_RISE);
        mFanWindSphTimer = 5;
    }
    if (mAcch.ChkWallHit() && lkT60Glide::wallStep()) { /* true60 (d_a_player_glide_t60.h) */
        for (s32 i = 0; i < 3; i++) {
            dBgS_AcchCir& circle = mAcchCir[i];
            if (circle.ChkWallHit() && cLib_distanceAngleS(current.angle.y, circle.GetWallAngleY()) > 0x6000) {
                mNormalSpeed = -mNormalSpeed;
                break;
            }
        }
    }
    if (checkHeavyStateOn()) {
        cLib_chaseF(&mNormalSpeed, 0.0f, 0.08000000566f); /* HD: HIO folded (0.1f * 0.8f) */
    }
    gabi::Local<be<f32>> windPow; /* sp+0x18 */
    gabi::Local<cXyz> v;          /* sp+0x28 (GameCube local_54) */
    gabi::Local<cXyz> windDir;    /* sp+0x34 (GameCube local_60) */
    Link07_getAllWindVector(gabi::ea(&mHeadTopPos), windDir.get(), windPow.get());
    s32 diff = (s16)(mMoveTargetAngleY - shape_angle.y);
    {
        f32 stick = mStickDistance;
        LKT60_CHASE_S(7, &mNormalSpeed, &mCurProc,
                      cLib_addCalc_l(&mNormalSpeed, (12.0f * stick) * cM_scos(diff), 0.5f, gabi::fmadds(0.4f, stick, 0.1f),
                                     0.01f)); /* HD: HIO folded; true60: frame-exact */
        if (lkT60Glide::s_nc) {
            cLib_addCalcAngleS(&mProcVar2, (s16)gabi::ftoi((512.0f * mStickDistance) * cM_ssin(diff)), 5, 0x40, 8);
        } else { /* true60: frame-exact (d_a_player_glide_t60.h) */
            LKT60_CHASE_S(11, &mProcVar2, &mCurProc,
                          cLib_addCalcAngleS(&mProcVar2, (s16)gabi::ftoi((512.0f * mStickDistance) * cM_ssin(diff)), 5,
                                             0x40, 8));
        }
    }
    f32 step;
    if (lk07_windTgHit(&mWindCyl, v)) { /* *mWindCyl.GetTgRVecP (true60: the frame's hit, the mixed-pair hit-flag rule) */
        f64 len = Link07_sqrtUnrounded(PSVECSquareMag(v));
        if (len > 50.0) {
            PSVECScale(v, v, (f32)(50.0 / len));
        }
        step = 20.0f;
        *windPow = 1.0f;
        if (mProcVar6 == 0) {
            mProcVar6 = 1;
            setSingleMoveAnime(Link07::ANM_USEFANB2, 1.0f, 0.0f, -1, 3.0f);
            u32 res = getItemAnimeResource(Link07::dRes_INDEX_LKANM_BCK_FANB2A_e);
            Link07_setParachuteAnimation(gabi::ea(Link07::models(this).mpParachuteFanMorf.get()), res, 0, 3.0f, 1.0f,
                                         0.0f, -1.0f, 0);
        }
    } else {
        f32 p = *windPow * 1.5f;
        *windPow = p;
        if (!(p < 1.0f)) {
            p = 1.0f;
            *windPow = p;
        }
        f32 py = p * 0.5f;
        f32 pxz = p * 9.4f; /* HD: HIO folded */
        v->y = py * windDir->y;
        v->x = pxz * windDir->x;
        v->z = pxz * windDir->z;
        step = 3.0f;
        if (mProcVar6 != 0) {
            mProcVar6 = 0;
            setSingleMoveAnime(Link07::ANM_USEFANB, 0.5f, 12.999f, 0xD, 5.0f);
            u32 res = getItemAnimeResource(Link07::dRes_INDEX_LKANM_BCK_FANBA_e);
            Link07_setParachuteAnimation(gabi::ea(Link07::models(this).mpParachuteFanMorf.get()), res, 0, 5.0f, 0.5f,
                                         12.999f, 13.0f, 0);
        }
    }
    /* true60 (rule (a)): the glide's wind speed chased once per frame (first step, dt 1) and held: the steps
     * below add dt of the frame-end speed (the original adds the frame-end speed once) */
    LKT60_CHASE_S(8, &mWindSpeed.x, &mCurProc, cLib_addCalc_l(&mWindSpeed.x, v->x, 0.5f, step, 1.0f));
    LKT60_CHASE_S(9, &mWindSpeed.y, &mCurProc, cLib_addCalc_l(&mWindSpeed.y, v->y, 0.5f, step, 1.0f));
    LKT60_CHASE_S(10, &mWindSpeed.z, &mCurProc, cLib_addCalc_l(&mWindSpeed.z, v->z, 0.5f, step, 1.0f));
    /* true60 (the per-step movement rule / 3): the wind's move (posMove leaves it to the glide) and the turn mProcVar2 per
     * frame: dt of them per step (the turn with the integer carry) */
    if (t60::dt() == 1.0f) {
        PSVECAdd(&current.pos, &mWindSpeed, &current.pos);
    } else {
        const f32 dt = t60::dt();
        current.pos.x = current.pos.x + mWindSpeed.x * dt;
        current.pos.y = current.pos.y + mWindSpeed.y * dt;
        current.pos.z = current.pos.z + mWindSpeed.z * dt;
    }
    const s16 lkGlideWhole = (s16)(shape_angle.y + mProcVar2); /* true60: the frame's whole turn */
    s16 a = (s16)(shape_angle.y + lk07_share(s_lk07FanTurn, mProcVar2));
    shape_angle.y = a;
    current.angle.y = lkT60Glide::moveAngle(a, lkGlideWhole); /* true60: the move's frame-end heading */
    f32 s = cM_ssin(a), c = cM_scos(a);
    f32 mz = mWindSpeed.z, mx = mWindSpeed.x;
    f32 lx = gabi::fmsubs(mx, c, mz * s);
    f32 lz = gabi::fmadds(mx, s, mz * c);
    f32 f4 = -(lx * 0.02f);
    f32 f3 = lz * 0.02f;
    if (f4 > 1.0f) {
        f4 = 1.0f;
    } else if (f4 < -1.0f) {
        f4 = -1.0f;
    }
    if (f3 > 1.0f) {
        f3 = 1.0f;
    } else if (f3 < -1.0f) {
        f3 = -1.0f;
    }
    /* true60 (the 30 Hz visual-motion rule): the glide's body lean and waist sway (two integer chases with a momentum
     * of the last update's move, mProcVar3 / mProcVar4) and the leaf's flutter (three RNG draws a frame, the per-step chance rule) are
     * visual only: they run on the frame's step as one 30 Hz update (its chases at dt 1) and hold over the frame's other
     * steps (joint angles relative to the body). dt 1: every update (the original). */
    if (!lk07_perFrame()) {
        return TRUE;
    }
    const f32 lk07PrevDt = t60_set_dt(1.0f);
    s16 targetX = (s16)gabi::ftoi(gabi::fmadds(mNormalSpeed, 0.02f, f3) * 6144.0f);
    s16 targetZ = (s16)gabi::ftoi(gabi::fmadds(f4, 6144.0f, (f32)(-(mProcVar2 * 8))));
    s16 prev = m34F2;
    cLib_addCalcAngleS(&m34F2, targetX, 5, 0x800, 0x100);
    s32 d = (s16)(m34F2 - prev);
    s32 m3 = mProcVar3;
    mWaistAngleZ = (s16)((mWaistAngleZ + m3) - d);
    mProcVar3 = lk_clampS((s16)(m3 + (d >> 1)), 0x380);
    cLib_addCalcAngleS(&mWaistAngleZ, 0, 5, 0x80, 0x30);
    cLib_addCalcAngleS(&mProcVar3, 0, 5, 0x50, 0x30);
    if (mWaistAngleZ > 0x2000) {
        mWaistAngleZ = 0x2000;
    } else if (mWaistAngleZ < -0x2000) {
        mWaistAngleZ = -0x2000;
    }
    s16 prev2 = m34F4;
    cLib_addCalcAngleS(&m34F4, targetZ, 5, 0x800, 0x100);
    s32 d2 = (s16)(prev2 - m34F4);
    s32 m4 = mProcVar4;
    mWaistAngleY = (s16)((mWaistAngleY + m4) - d2);
    mProcVar4 = lk_clampS((s16)(m4 + d2), 0x380);
    cLib_addCalcAngleS(&mWaistAngleY, 0, 5, 0x80, 0x30);
    cLib_addCalcAngleS(&mProcVar4, 0, 5, 0x50, 0x30);
    if (mWaistAngleY > 0x2000) {
        mWaistAngleY = 0x2000;
    } else if (mWaistAngleY < -0x2000) {
        mWaistAngleY = -0x2000;
    }
    f32 pow = *windPow * 0.75f;
    f32 base = pow + 1.5f;
    *windPow = pow;
    f32 s1 = cM_ssin(m355C);
    f64 r1 = Link07_rndFXUnrounded(0.3f);
    m3600 = (f32)((f64)(f32)(base + r1) * (f64)s1);
    f32 s2 = cM_ssin(m355C);
    f64 r2 = Link07_rndFXUnrounded(100.0f);
    m355E = (s16)gabi::ftoi((f32)((f64)(f32)(r2 + 600.0) * (f64)s2));
    f32 pw = *windPow;
    f64 r3 = Link07_rndUnrounded();
    f32 hi = gabi::fmadds(3000.0f, pw, 12000.0f);
    f32 lo = gabi::fmadds(2000.0f, pw, 6000.0f);
    f32 add = (f32)((f64)hi * r3 + (f64)lo);
    m355C = (s16)gabi::ftoi((f32)((f64)(f32)m355C + (f64)add));
    t60_set_dt(lk07PrevDt);
    return TRUE;
}

/* ---- rope swing (procRopeSwing and its HD turn check) ---- */
/* ---- local bindings (SHARED-CANDIDATE) ---- */
static inline s16 cM_rad2s_l(f32 x) { return Link07_rad2s(x); }
static inline f32 cM_fsin_l(f32 x) { return cM_ssin((u16)cM_rad2s_l(x)); }
static inline f32 cM_fcos_l(f32 x) { return cM_scos((u16)cM_rad2s_l(x)); }
static inline BOOL cLib_chaseS_l(be<s16>* v, s16 target, s16 step) { return Link07_chaseAngle(v, target, step); }
static inline void mDoMtx_ZrotS_l(Mtx34* m, s16 z) { Link07_rotateZ(m, z); }
static inline void mDoMtx_ZXYrotS_l(Mtx34* m, s16 x, s16 y, s16 z) { Link07_rotateZXY(m, x, y, z); }
/* strcmp(dComIfGp_getStartStageName(), str) == 0 through two sead::SafeString objects (HD) */
static inline BOOL lk_safeStageIs(u32 str) {
    gabi::Local<SafeString> name;
    gabi::Local<SafeString> stage;
    name->__vtbl = gc_tu.safeString;
    name->mTextPtr = str;
    u32 play = dComIfGp_ea();
    stage->__vtbl = gc_tu.safeString;
    stage->mTextPtr = play + 0x5134;
    gabi::call_ptr(gabi::load<u32>(name->__vtbl + 0x14), name.get());
    gabi::call_ptr(gabi::load<u32>(name->__vtbl + 0x14), name.get());
    u32 a = name->mTextPtr;
    gabi::call_ptr(gabi::load<u32>(stage->__vtbl + 0x14), stage.get());
    u32 b = stage->mTextPtr;
    if (a == b) {
        return TRUE;
    }
    u32 p = name->mTextPtr;
    u32 q = stage->mTextPtr;
    for (u32 n = 0x40001; n != 0; n--) {
        u8 c = gabi::load<u8>(p);
        if (c != gabi::load<u8>(q)) {
            return FALSE;
        }
        if (c == 0) {
            return TRUE;
        }
        p++;
        q++;
    }
    return FALSE;
}
/* m_pbCalc[PART_UNDER_e]->getRatio(1) (HD: per-joint table) */
static inline f32 lk_underRatio(u32 calc) {
    return *gabi::at<Link07::BlendCalc>(calc)->mpJointWeights->mpUnderRatio.get();
}
/* GHS function-static cXyz with its guard word */
static inline void lk_staticXyz(int slot, f32 x, f32 y, f32 z) {
    if (l_rope_guards.mInitialized[slot] == 0) {
        l_rope_guards.mInitialized[slot] = 1;
        l_rope_offsets.mPosition[slot].x = x;
        l_rope_offsets.mPosition[slot].y = y;
        l_rope_offsets.mPosition[slot].z = z;
    }
}
struct lk_xyz5 {
    cXyz v[5];
};

/* 0243460C */
/* HD-only: would turning the swing (yaw by m6922) hit a wall? Simulates the swing
 * position with the current swing values, sweeps two body-side rays from the rope along the
 * rope to the foot, restores everything and returns FALSE when the ray on the turn side hits. */
BOOL daPy_lk_c::checkRopeSwingTurn(cXyz* foot, f32 swingX, f32 swingZ) {
    s16 saveCurAngX = current.angle.x;
    s16 saveVar2 = mProcVar2;
    s16 saveShpX = shape_angle.x;
    f32 savePosX = current.pos.x;
    s16 saveCurAngY = current.angle.y;
    s16 saveCurAngZ = current.angle.z;
    s16 saveShpY = shape_angle.y;
    s16 saveShpZ = shape_angle.z;
    f32 savePosY = current.pos.y;
    f32 savePosZ = current.pos.z;
    s16 maxSwing = 12000;
    if (checkSpecialRope()) {
        maxSwing = 1500;
    }
    if (mProcVar2 > maxSwing) {
        mProcVar2 = maxSwing;
    }
    f32 sx = cM_fsin_l(swingX);
    s16 rx = (s16)gabi::ftoi((f32)(-(s32)mProcVar2) * sx);
    f32 sz = cM_fsin_l(swingZ);
    s16 rz = (s16)gabi::ftoi((f32)(s32)mProcVar3 * sz);
    s16 target;
    if (mProcVar0 != 0) {
        f32 s = cM_fsin_l(swingX);
        f32 add = (f32)(s32)mProcVar2 * 0.5f * (f32)(s32)mProcVar0 * lk_underRatio(m_pbCalc[0]);
        target = (s16)gabi::ftoi(gabi::fmadds((f32)(-(s32)mProcVar2), s, add));
    } else {
        f32 s = cM_fsin_l(swingX - 0.62831855f);
        target = (s16)gabi::ftoi((f32)(-(s32)mProcVar2) * s);
    }
    if (lkT60RopeBlend::simOnCopy()) { /* true60 (part 2, d_a_player_ropeblend_t60.h) */
        gabi::Local<be<s16>> lkSimX;
        *lkSimX = (s16)shape_angle.x;
        cLib_addCalcAngleS(lkSimX.get(), target, 8, 0xC00, 0x100);
    } else {
        cLib_addCalcAngleS(&shape_angle.x, target, 8, 0xC00, 0x100);
    }
    gabi::Local<cXyz> down; /* sp+0x1C */
    down->x = 0.0f;
    down->y = -m35A0;
    down->z = 0.0f;
    mDoMtx_stack_c::transS(mRopePos.x, mRopePos.y, mRopePos.z);
    mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), rx, shape_angle.y, rz);
    PSMTXMultVec(mDoMtx_stack_c::get(), down, &current.pos);
    gabi::Local<lk_xyz5> line; /* sp+0x68: rope point, then 4 foot points along the swing */
    line->v[0].x = mRopePos.x;
    line->v[0].y = mRopePos.y - m35A0;
    line->v[0].z = mRopePos.z;
    f32 frx = (f32)rx;
    for (int i = 1; i <= 4; i++) {
        f32 t = (f32)i * 0.25f;
        gabi::Local<cXyz> p; /* sp+0x10 */
        mDoMtx_stack_c::transS(mRopePos.x, mRopePos.y, mRopePos.z);
        mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), (s16)gabi::ftoi(frx * t), shape_angle.y, rz);
        PSMTXMultVec(mDoMtx_stack_c::get(), down, p);
        mDoMtx_stack_c::transS(p->x, p->y, p->z);
        f32 s = cM_fsin_l(swingX + m35A4);
        mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), (s16)gabi::ftoi((f32)(-(s32)mProcVar2) * s * t), shape_angle.y,
                       rz);
        PSMTXMultVec(mDoMtx_stack_c::get(), foot, &line->v[i]);
    }
    lk_staticXyz(0, 0.0f, -105.0f, 0.0f);
    lk_staticXyz(1, 15.0f, 0.0f, 0.0f);
    lk_staticXyz(2, 30.0f, 0.0f, 0.0f);
    lk_staticXyz(3, -30.0f, 0.0f, 0.0f);
    cXyz* body = &l_rope_offsets.mPosition[0];
    cXyz* foot2 = &l_rope_offsets.mPosition[1];
    cXyz* left = &l_rope_offsets.mPosition[2];
    cXyz* right = &l_rope_offsets.mPosition[3];
    gabi::Local<cXyz> l0, r0, l1, r1; /* sp+0x50, 0x5C, 0x28, 0x34 */
    cXyz_pl(body, l0, left);
    cXyz_pl(body, r0, right);
    cXyz_pl(foot2, l1, left);
    cXyz_pl(foot2, r1, right);
    mDoMtx_ZXYrotS_l(mDoMtx_stack_c::get(), 0, shape_angle.y, 0);
    gabi::Local<lk_xyz5> lp; /* sp+0xA4 */
    gabi::Local<lk_xyz5> rp; /* sp+0xE0 */
    PSMTXMultVec(mDoMtx_stack_c::get(), l0, &lp->v[0]);
    PSMTXMultVec(mDoMtx_stack_c::get(), r0, &rp->v[0]);
    for (int i = 1; i <= 4; i++) {
        PSMTXMultVec(mDoMtx_stack_c::get(), l1, &lp->v[i]);
        PSMTXMultVec(mDoMtx_stack_c::get(), r1, &rp->v[i]);
    }
    for (int i = 0; i < 5; i++) {
        PSVECAdd(&lp->v[i], &line->v[i], &lp->v[i]);
        PSVECAdd(&rp->v[i], &line->v[i], &rp->v[i]);
    }
    BOOL hitL = FALSE;
    BOOL hitR = FALSE;
    for (int i = 0; i < 4; i++) {
        dBgS_LinChk_Set(mLinkLinChk, &lp->v[i], &lp->v[i + 1], this);
        hitL |= cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk);
        dBgS_LinChk_Set(mLinkLinChk, &rp->v[i], &rp->v[i + 1], this);
        hitR |= cBgS_LineCross(dComIfG_Bgsp(), mLinkLinChk);
    }
    BOOL ret;
    if ((hitL &&
         gabi::fmuls_ppc((f32)(s32)gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed,
                         m35A8) > 0.0f) ||
        (hitR &&
         gabi::fmuls_ppc((f32)(s32)gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed,
                         m35A8) < 0.0f)) {
        ret = FALSE;
    } else {
        ret = TRUE;
    }
    shape_angle.x = saveShpX;
    shape_angle.y = saveShpY;
    shape_angle.z = saveShpZ;
    current.angle.x = saveCurAngX;
    current.angle.y = saveCurAngY;
    mProcVar2 = saveVar2;
    current.pos.y = savePosY;
    current.pos.z = savePosZ;
    current.pos.x = savePosX;
    current.angle.z = saveCurAngZ;
    return ret;
}

/* 02435580 */
BOOL daPy_lk_c::procRopeSwing() {
    if (checkHangRopeActorNull()) {
        return TRUE;
    }
    /* true60 (d_a_player_ropelet_t60.h): a let-go on an earlier step runs the frame whole at dt 1 */
    lkT60_ropeLetNote(this, &gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed);
    if (t60::dt() != 1.0f && lkT60_ropeLetRedo(this, &gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed,
                                               (u32)(u8)mItemTrigger, lk_safeStageIs(gabi::guest_str("ADMumi")) != FALSE)) {
        const float lkT60Dt0 = t60_set_dt(1.0f);
        const BOOL lkT60R = procRopeSwing();
        t60_set_dt(lkT60Dt0);
        return lkT60R;
    }
    gabi::Local<cXyz> toe; /* sp+0x38 */
    {
        u32 mtx = lk_getAnmMtx(gabi::ea(mpCLModel.get()), Link07::CL_JNT_RTOE_JNT_e);
        toe->x = gabi::at<Mtx34>(mtx)->m[0][3];
        toe->y = gabi::at<Mtx34>(mtx)->m[1][3];
        toe->z = gabi::at<Mtx34>(mtx)->m[2][3];
    }
    lk_xyz_copy(&mRopePos, &mActorKeepRope.mActor->current.pos);
    f32 swingX = gabi::fmuls_ppc(m35A8, m35A4);
    f32 swingZ = gabi::fmuls_ppc(m35AC, m35A4);
    mDoMtx_ZrotS_l(mDoMtx_stack_c::get(), (s16)-shape_angle.z);
    mDoMtx_XrotM(mDoMtx_stack_c::get(), (s16)-shape_angle.x);
    mDoMtx_YrotM(mDoMtx_stack_c::get(), (s16)-shape_angle.y);
    mDoMtx_stack_transM(-current.pos.x, -current.pos.y, -current.pos.z);
    gabi::Local<cXyz> localToe; /* sp+0x5C */
    PSMTXMultVec(mDoMtx_stack_c::get(), toe, localToe);

    f32 addX;
    f32 addZ;
    if (checkSpecialRope()) {
        addX = gabi::fadds_ppc(0.0f, 1.0f);
        addZ = addX;
    } else {
        f32 fx;
        if (!(0.0f > swingX) && !(swingX > 1.5707964f)) {
            fx = gabi::fmuls_ppc(-0.45f, cM_fsin_l(swingX));
        } else if (!(swingX > -1.5707964f)) {
            fx = gabi::fmuls_ppc(0.45f, cM_fsin_l(swingX));
        } else {
            fx = 0.0f;
        }
        if (!(0.0f > swingZ) && !(swingZ > 1.5707964f)) {
            addZ = gabi::fmadds(-0.45f, cM_fsin_l(swingZ), 1.0f);
        } else if (!(swingZ > -1.5707964f)) {
            addZ = gabi::fmadds(0.45f, cM_fsin_l(swingZ), 1.0f);
        } else {
            addZ = gabi::fadds_ppc(0.0f, 1.0f);
        }
        addX = gabi::fadds_ppc(fx, 1.0f);
    }
    f32 scale = m35A4;
    /* true60 (the per-step movement rule): the swing phases advance addX / addZ per frame: dt of it per step.
     * (pair, link pos 2.387 @227, a phase lag of ~0.1 frame at the swing's bottom): the rate
     * (1 -+ 0.45 sin of the phase) is A's once a frame, taken on the frame's first step from the frame-start phase and
     * held for the frame's later steps (each adds dt of it), so the frame's phase add is A's; a later step evaluating
     * the half-moved phase integrated the nonlinear rate differently. LK07_SWINGRATE_NEGCTRL: the per-step rate. */
    if (t60::dt() != 1.0f) {
#if !defined(LK07_SWINGRATE_NEGCTRL)
        static struct { f32 x, z; uint32_t stamp; bool valid; } s_rate;
        const uint32_t now = t60_step_counter();
        if (t60::first_step()) {
            s_rate.x = addX;
            s_rate.z = addZ;
            s_rate.stamp = now;
            s_rate.valid = true;
        } else if (s_rate.valid && now - s_rate.stamp < (uint32_t)t60::steps()) {
            addX = s_rate.x;
            addZ = s_rate.z;
        }
#endif
        addX = addX * t60::dt();
        addZ = addZ * t60::dt();
    }
    m35A8 = gabi::fadds_ppc(m35A8, addX);
    f32 x = gabi::fmuls_ppc(m35A8, scale);
    m35AC = gabi::fadds_ppc(m35AC, addZ);
    swingZ = gabi::fmuls_ppc(m35AC, scale);
    gabi::Local<be<f32>> sp10; /* sp+0x10 */
    if (!(x < 3.1415927f)) {
        x = gabi::fsubs_ppc(x, 6.2831855f);
        *sp10 = x;
        m35A8 = x / scale;
    } else {
        *sp10 = x;
    }
    if (!(swingZ < 3.1415927f)) {
        swingZ = gabi::fsubs_ppc(swingZ, 6.2831855f);
        m35AC = swingZ / m35A4;
    }
    u32 mode = mModeFlg;
    if ((mode & 0x400) && lkT60_endRate(&mFrameCtrlUnder[0]) < 0.01f) {
        mModeFlg = (mode & ~0x400u) | 0x100;
        setTextureAnime(8, 0);
    }
    setBlendRopeMoveAnime(0);

    s16 maxSwing;
    s16 chaseStep;
    s16 addStep;
    if (checkSpecialRope()) {
        maxSwing = 1500; /* HD: HIO folded (12000 / 8) */
        chaseStep = 4;
        addStep = 8;
    } else {
        maxSwing = 12000;
        chaseStep = 0x20;
        addStep = 0x40;
    }
    /* HD: no swing input on the stage "ADMumi" */
    if (!lk_safeStageIs(gabi::guest_str("ADMumi"))) {
        dComIfGp_setRStatus_l(Link07::dActStts_STOP_e);
        /* HD: m6922 = sideways turn speed of the swing */
        if (std::abs((s32)gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed) > 0x10) {
            cLib_addCalcAngleS(&gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed, 0, 5, 0x40, 5);
        } else {
            gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed = 0;
        }
        if (mItemButton & 0x40 /* spActionButton() */) {
            s16 step = (s16)(chaseStep * 10);
            cLib_chaseS_l(&mProcVar2, 0, step);
            cLib_chaseS_l(&mProcVar3, 0, step);
        } else {
            cLib_chaseS_l(&mProcVar3, 0, chaseStep);
            f32 absX = std::fabs((f32)*sp10);
            if (mStickDistance > 0.05f) {
                s32 dir = getDirectionFromAngle(mStickAngle);
                if (dir == 0 || dir == 1) {
                    f32 c = std::fabs(cM_fcos_l(absX));
                    /* true60: the pump, addStep x |cos| per frame (ftoi of the sum: the per-frame amount is the truncated
                     * add; at dt 1 the original expression) */
                    if (t60::dt() == 1.0f) {
                        mProcVar2 = (s16)gabi::ftoi(gabi::fmadds((f32)(s32)addStep, c, (f32)(s32)mProcVar2));
#if !defined(LK07_SWINGRATE_NEGCTRL)
                    } else if (true) {
                        /* the pump once a frame on the tick30 step (its phase = A's frame-end phase), A's expression */
                        if (t60::tick30())
                            mProcVar2 = (s16)gabi::ftoi(gabi::fmadds((f32)(s32)addStep, c, (f32)(s32)mProcVar2));
#endif
                    } else {
                        s32 full = gabi::ftoi(gabi::fmadds((f32)(s32)addStep, c, (f32)(s32)mProcVar2)) - (s32)mProcVar2;
                        mProcVar2 = (s16)((s32)mProcVar2 + lk07_share(s_lk07SwingPump, full));
                    }
                }
                BOOL turning = FALSE;
                s16 target = 0;
                if (dir == Link07::DIR_LEFT) {
                    f32 stick = mStickDistance;
                    s16 lim = (s16)gabi::ftoi(170.0f * stick);
                    s16 cur = gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed;
                    if (lim > cur) {
                        s16 v = (s16)(cur + lk07_share(s_lk07SwingRamp, gabi::ftoi(32.0f * stick))); /* true60: per frame */
                        if (v > lim) {
                            v = lim;
                        }
                        gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed = v;
                        target = v;
                    } else {
                        target = lim;
                    }
                    turning = TRUE;
                } else if (dir == Link07::DIR_RIGHT) {
                    f32 stick = mStickDistance;
                    s16 lim = (s16)gabi::ftoi(-170.0f * stick);
                    s16 cur = gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed;
                    if (lim < cur) {
                        s16 v = (s16)(cur - lk07_share(s_lk07SwingRamp, gabi::ftoi(32.0f * stick))); /* true60: per frame */
                        if (v < lim) {
                            v = lim;
                        }
                        gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed = v;
                        target = v;
                    } else {
                        target = lim;
                    }
                    turning = TRUE;
                }
                if (!checkRopeSwingTurn(localToe, *sp10, swingZ)) {
                    gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed = 0;
                } else if (turning) {
                    cLib_addCalcAngleS(&gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed, target, 3,
                                       0x30, 0x10);
                    s16 sy = shape_angle.y;
                    f64 roof;
                    if (gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))->mRopeTurnSpeed > 0) {
                        roof = Link07_ropeRoofUnrounded(this, (s32)(s16)(sy + 0x2000));
                    } else {
                        roof = Link07_ropeRoofUnrounded(this, (s32)(s16)(sy - 0x2000));
                    }
                    if ((f32)(roof + -55.0) > current.pos.y) {
                        s16 y = (s16)(shape_angle.y +
                                      lk07_share(s_lk07SwingTurn, gabi::at<Link07::PlayerRopeTurnWork>(gabi::ea(this))
                                                                      ->mRopeTurnSpeed)); /* true60: the turn per frame */
                        shape_angle.y = y;
                        current.angle.y = y;
                    }
                }
            } else {
                cLib_chaseS_l(&mProcVar2, 0, chaseStep);
            }
        }
    }
    if (mProcVar2 > maxSwing) {
        mProcVar2 = maxSwing;
    }

    gabi::Local<be<s16>> sp14; /* sp+0x14 */
    f32 sx = cM_fsin_l(*sp10);
    *sp14 = (s16)gabi::ftoi((f32)(-(s32)mProcVar2) * sx);
    f32 sz = cM_fsin_l(swingZ);
    s16 rz = (s16)gabi::ftoi((f32)(s32)mProcVar3 * sz);
    s16 target;
    if (mProcVar0 != 0) {
        f32 s = cM_fsin_l(*sp10);
        f32 add = (f32)(s32)mProcVar2 * 0.5f * (f32)(s32)mProcVar0 * lk_underRatio(m_pbCalc[0]);
        target = (s16)gabi::ftoi(gabi::fmadds((f32)(-(s32)mProcVar2), s, add));
    } else {
        f32 s = cM_fsin_l(*sp10 - 0.62831855f);
        target = (s16)gabi::ftoi((f32)(-(s32)mProcVar2) * s);
    }
    cLib_addCalcAngleS(&shape_angle.x, target, 8, 0xC00, 0x100);
    f32 c = cM_fcos_l(swingZ);
    f32 st = cM_fsin_l(swingZ - 1.0995574f);
    s16 tz = (s16)gabi::ftoi((f32)(s32)mProcVar3 * st);
    s16 maxStep = (s16)gabi::ftoi(gabi::fmadds(2048.0f, c, 1024.0f));
    s16 minStep = (s16)gabi::ftoi(gabi::fmadds(128.0f, c, 128.0f));
    cLib_addCalcAngleS(&shape_angle.z, tz, 8, maxStep, minStep);
    gabi::Local<cXyz> down; /* sp+0x44 */
    down->x = 0.0f;
    down->y = -m35A0;
    down->z = 0.0f;
    mDoMtx_stack_c::transS(mRopePos.x, mRopePos.y, mRopePos.z);
    mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), *sp14, shape_angle.y, rz);
    PSMTXMultVec(mDoMtx_stack_c::get(), down, &current.pos);
    mDoMtx_stack_c::transS(current.pos.x, current.pos.y, current.pos.z);
    f32 s2 = cM_fsin_l(gabi::fadds_ppc(*sp10, m35A4));
    mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), (s16)gabi::ftoi((f32)(-(s32)mProcVar2) * s2), shape_angle.y, rz);
    gabi::Local<cXyz> sp50; /* sp+0x50 */
    PSMTXMultVec(mDoMtx_stack_c::get(), localToe, sp50);
    if (!checkRopeSwingWall(toe, sp50, (s16*)sp14.get(), (f32*)sp10.get())) {
        lk_staticXyz(4, 0.0f, -105.0f, 0.0f); /* local_height_offset */
        mDoMtx_stack_c::transS(current.pos.x, current.pos.y, current.pos.z);
        mDoMtx_ZXYrotM(mDoMtx_stack_c::get(), shape_angle.x, shape_angle.y, shape_angle.z);
        PSMTXMultVec(mDoMtx_stack_c::get(), &l_rope_offsets.mPosition[4], sp50);
        if (!checkRopeSwingWall(&current.pos, sp50, (s16*)sp14.get(), (f32*)sp10.get())) {
            resetFootEffect();
        }
    }

    f32 ratio = (f32)(s32)mProcVar2 / (f32)(s32)maxSwing;
    if (changeRopeEndProc(0)) {
        f32 r = m35A0 / 5000.0f; /* HD: HIO folded (100 * 50) */
        if (r < 1.0f) {
            r = 1.0f;
        }
        ratio = gabi::fmuls_ppc(ratio, r);
        BOOL slow = FALSE;
        /* HD: slower release on "Asoko" until event bit 0x520 */
        if (lk_safeStageIs(gabi::guest_str("Asoko")) && !dSv_event_isEventBit(dComIfGs_getEvent(), 0x520)) {
            slow = TRUE;
        }
        f32 a = *sp10;
        if (slow) {
            mNormalSpeed = gabi::fmuls_ppc(10.0f, ratio);
        } else {
            mNormalSpeed = gabi::fmuls_ppc(15.0f, ratio);
        }
        if (std::fabs(a) > 1.5707964f) {
            current.angle.y = (s16)(shape_angle.y + 0x8000);
        }
        speed.y = gabi::fmuls_ppc(30.0f, ratio);
        procFall_init(0, 6.0f); /* HD: HIO folded */
        setNoResetFlg1(noResetFlg1() | 0x8000000);
    } else if (mProcVar2 == 0 && mProcVar3 == 0) {
        procRopeHangWait_init(0);
    } else if (ratio > 0.6f) {
        if (cM_fcos_l(*sp10) > 0.77f && lk07_perFrame()) { /* true60: the swing sound's per-frame start, once a frame */
            mDoAud_seStart(Link07::JA_SE_LK_ROPE_SWING_F, &mRopePos, 0, mReverb);
        }
    }
    return TRUE;
}
/* WWHD glue (tools/verify/autoglue.py)
ext 023DFDD8 BOOL daPy_lk_c::commonProcInit(int)
ext 023E0A04 BOOL daPy_lk_c::setSingleMoveAnime(int, f32, f32, int, f32)
ext 023E14A0 void daPy_lk_c::setBlendMoveAnime(f32)
ext 023DE7E8 BOOL daPy_lk_c::setActAnimeUpper(u32, int, f32, f32, int, f32)
ext 023DC6A4 BOOL daPy_lk_c::resetActAnimeUpper(int, f32)
ext 023DCF8C void daPy_lk_c::freeGrabItem()
ext 0241F470 void daPy_lk_c::initGrabNextMode()
ext 023E9F60 void daPy_lk_c::setAnimeEquipSword(BOOL)
ext 02417538 void daPy_lk_c::setSpeedAndAngleAtn()
ext 0241650C void daPy_lk_c::setSpeedAndAngleNormal(s16)
ext 023DBBE8 BOOL daPy_lk_c::checkGrabSpecialHeavyState()
ext 023EA1AC BOOL daPy_lk_c::checkNextActionGrab()
ext 023F14E0 BOOL daPy_lk_c::checkNextMode(int)
ext 0242D888 void daPy_lk_c::setWeaponBlur()
ext 0242D8DC BOOL daPy_lk_c::procGrabUp_init()
ext 0242DA4C BOOL daPy_lk_c::procGrabMiss_init()
ext 027F3F94 u32 Link07_getJointTree(void*)
ext 027E0174 s32 Link07_getJointCount(u32, s32)
ext 023DDEEC u32 daPy_lk_c::getItemAnimeResource(u32)
ext 023DC63C void Link07_clearActorKeep(daPy_actorKeep_l*)
ext 023E9D50 BOOL daPy_lk_c::changeDragonShield(int)
ext 02418E00 BOOL daPy_lk_c::changeFrontWallTypeProc()
ext 0241C898 BOOL daPy_lk_c::changeLandProc(f32)
ext 02421FBC BOOL daPy_lk_c::changeSwimUpProc()
ext 023EB6C8 BOOL daPy_lk_c::checkBossGomaStage()
ext 0241A578 BOOL daPy_lk_c::checkFanGlideProc(int)
ext 02427370 BOOL daPy_lk_c::checkItemModeActorPointer()
ext 023EB510 BOOL daPy_lk_c::checkNextActionBoomerangReady()
ext 023EB208 BOOL daPy_lk_c::checkNextActionBowReady()
ext 023EAD5C BOOL daPy_lk_c::checkNextActionHookshotReady()
ext 023E9AF4 BOOL daPy_lk_c::checkSetItemTrigger(int, int)
ext 023D69CC BOOL daPy_lk_c::checkShipNotNormalMode()
ext 023EBCB0 BOOL daPy_lk_c::checkSightLine(f32, cXyz*)
ext 0241CB30 BOOL daPy_lk_c::checkSpecialRope()
ext 02415EF0 BOOL daPy_lk_c::checkSubjectEnd(BOOL)
ext 023FE918 BOOL daPy_lk_c::checkSwimFallCheck()
ext 023DC7AC void daPy_lk_c::deleteEquipItem(BOOL)
ext 023E4E2C void daPy_lk_c::endFlameDamageEmitter()
ext 023DCA80 void daPy_lk_c::freeRopeItem()
ext 023F8858 f32 daPy_lk_c::getSwimTimerRate()
ext 023F19D0 void daPy_lk_c::initShipBaseAnime()
ext 023F1B90 void daPy_lk_c::initShipCraneAnime()
ext 023EAB40 BOOL daPy_lk_c::itemTrigger()
ext 023DF600 void daPy_lk_c::makeItemType()
ext 023EE710 BOOL daPy_lk_c::procBackJump_init()
ext 023EF280 BOOL daPy_lk_c::procBottleDrink_init(u16)
ext 023EF3E0 BOOL daPy_lk_c::procBottleOpen_init(u16)
ext 023EDD9C BOOL daPy_lk_c::procBottleSwing_init(int)
ext 023F6564 BOOL daPy_lk_c::procFall_init(int, f32)
ext 023EEB70 BOOL daPy_lk_c::procFoodSet_init()
ext 023EED74 BOOL daPy_lk_c::procFoodThrow_init()
ext 02417D30 BOOL daPy_lk_c::procHangStart_init()
ext 0241D040 BOOL daPy_lk_c::procRopeSwing_init(fopAc_ac_c*, s16)
ext 023F1AC8 BOOL daPy_lk_c::procShipCannon_init()
ext 023F1C68 BOOL daPy_lk_c::procShipCrane_init()
ext 023F1E60 BOOL daPy_lk_c::procShipPaddle_init()
ext 023ECA94 BOOL daPy_lk_c::procShipReady_init()
ext 023F1D84 BOOL daPy_lk_c::procShipSteer_init()
ext 02412E58 BOOL daPy_lk_c::procSwimMove_init(int)
ext 023F8B00 BOOL daPy_lk_c::procSwimWait_init(int)
ext 023E92A0 BOOL daPy_lk_c::procTactWait_init(int)
ext 023DF9C0 void daPy_lk_c::resetFootEffect()
ext 023E55A4 void daPy_lk_c::setBlurPosResource(u16)
ext 02416E90 BOOL daPy_lk_c::setBodyAngleToCamera()
ext 02427230 void daPy_lk_c::setBodyAngleXReadyAnime()
ext 023DEA24 void daPy_lk_c::setBowModel()
ext 023E7BEC void daPy_lk_c::setBowReadyAnime()
ext 023F51D0 BOOL daPy_lk_c::setDamagePoint(f32)
ext 023E6A58 void daPy_lk_c::setExtraFinishCutAtParam(u8)
ext 0241D6CC void daPy_lk_c::setFallVoice()
ext 02416230 void daPy_lk_c::setNormalSpeedF(f32, f32, f32, f32)
ext 023DEDE4 void daPy_lk_c::setPhotoBoxModel()
ext 023DED8C void daPy_lk_c::setScopeModel()
ext 02419C70 void daPy_lk_c::setShapeAngleToAtnActor()
ext 023E287C void daPy_lk_c::setShipRidePos(int)
ext 02416B70 void daPy_lk_c::setSpeedAndAngleAtnActor()
ext 02412C30 void daPy_lk_c::setSwimMoveAnime(int)
ext 02412D54 void daPy_lk_c::setSwimTail()
ext 023F8924 void daPy_lk_c::setSwimTimerStartStop()
ext 023EC260 BOOL daPy_lk_c::setTalkStatus()
ext 023DD768 void daPy_lk_c::setTextureAnime(u32, int)
ext 023FD4E4 BOOL daPy_lk_c::startRestartRoom(u32, int, f32, int)
ext 023DFAAC void daPy_lk_c::swimOutAfter(BOOL)
ext 0200658C u32 Link07_constructAngle(be<s16>*, s16)
ext 02006804 s16 Link07_invertAngle(u32)
ext 020076E0 BOOL Link07_holdSpecialPadButton(s32)
ext 020195B0 s16 Link07_atan2sUnrounded(f64, f32)
ext 0201971C f64 Link07_atan2Unrounded(f32, f64)
ext 020CECF0 f64 Link07_getBoomerangFlyMax(u32)
ext 0216EEB8 BOOL Link07_setRopeTargetPos(u32, cXyz*, be<f32>*, be<f32>*)
ext 024EF398 u32 Link07_getPolyId2(dBgS*, u32)
ext 024EF6E8 f64 Link07_roofHeight(dBgS*, void*)
ext 02515470 void Link07_forceCameraLock(u32, u32)
ext 025160DC BOOL Link07_checkAttackHit(u32)
ext 025B4CB8 u8 Link07_getSalvageKind(u32, u32)
ext 025CB374 void Link07_startShock(u32, s32, s32, cXyz*)
ext 025D744C BOOL Link07_orderTalkEvent(daPy_lk_c*, fopAc_ac_c*)
ext 025D7C6C fopAc_ac_c* Link07_getTalkPartner(daPy_lk_c*)
ext 025E1988 void Link07_seStartSystem(u32)
ext 025E871C void Link07_changeSwordBck(u32, u32)
ext 027DF40C void Link07_updateFrameFunctor(u32)
ext 028F4384 f64 Link07_sqrtUnrounded(f32)
ext 023EC724 int daPy_lk_c::orderTalk()
ext 023EAA80 int daPy_lk_c::getReadyItem()
ext 02416FA8 void daPy_lk_c::setBlendSubjectMoveAnimeHD()
ext 025D68A0 s32 Link07_seenActorAngleY(daPy_lk_c*, u32)
ext 02415AF8 BOOL Link07_checkScopeEnd(daPy_lk_c*)
ext 023D6188 void Link07_setShipBStatus()
ext 028E8DE8 f32 Link07_squareDistance(const cXyz*, const cXyz*)
ext 0253EC0C void Link07_orderEvent(u32, s32, s32, s32, s32, daPy_lk_c*, u32, s32, s32)
ext 025E1EF0 void Link07_tactSetVolume(f32)
ext 025E1E94 void Link07_tactReset()
ext 025E1F14 void Link07_tactAmbientPlay()
ext 025E1F58 void Link07_tactMelodyPlay(s32)
ext 025E1E88 void Link07_taktModeMuteOff()
ext 025E1EA0 void Link07_tactSetStickPos(s32, s32)
ext 025E1EC0 void Link07_tactPlayArmSwing(s32, s32)
ext 025E1E7C void Link07_taktModeMute()
ext 025E1ED4 void Link07_tactStopArmSwing()
ext 025E1EB4 void Link07_tactPlay()
ext 025E1EE0 void Link07_tactSetBeat(s32)
ext 025E1F48 void Link07_tactArmSoundPlay(s32)
ext 025E1F20 void Link07_tactMetronomePlay(s32, s32)
ext 025E1F34 s32 Link07_tactJudge(s32, s32)
ext 0254045C s32 Link07_tactFreeMStickWord(u32, s32)
ext 02540468 s32 Link07_tactFreeCStickWord(u32, s32)
ext 026185A0 s32 Link07_cursorStateWord(u32)
ext 025E1EFC u32 Link07_tactGetBeatWord()
ext 025E1EFC s32 Link07_tactGetBeatSignedWord()
ext 025E1F08 f64 Link07_tactGetBeatFramesUnrounded()
ext 02433E0C f64 Link07_ropeRoofUnrounded(daPy_lk_c*, s32)
ext 02008974 f64 Link07_groundCrossUnrounded(dBgS*, void*)
ext 028E8DE8 f64 Link07_squareDistanceUnrounded(const cXyz*, const cXyz*)
ext 02019918 f64 Link07_rndFXUnrounded(f32)
ext 02019788 f64 Link07_rndUnrounded()
ext 020195B0 s16 Link07_atan2sSecondUnrounded(f32, f64)
ext 028F4384 f64 Link07_sqrtDoubleArgument(f64)
ext 02018808 void cM3dGLin_SetStartEnd(cM3dGCps*, const cXyz*, const cXyz*)
ext 024EF0F4 s32 Link07_getAttributeCodeWord(dBgS*, u32)
ext 024EEABC BOOL Link07_checkMoveBG(dBgS*, u32)
ext 025D9F70 BOOL Link07_getWaterY(const cXyz*, be<f32>*)
ext 0257E6EC BOOL Link07_checkGustWind()
ext 02560C84 BOOL Link07_checkDayNightTactStop()
ext 0255F458 void Link07_setSoundPosition(const cXyz*, s32, u32, s32)
ext 025E1A40 void Link07_seStartMaterial(u32, const cXyz*, u32, s32)
ext 025F7DB0 s32 Link07_messageSet(u32, s32, s32)
ext 024F8044 u32 Link07_cameraBody()
ext 0253E860 void Link07_endEventCamera(u32, u32)
ext 025C11DC u32 Link07_roomStatus(u32, s32)
ext 027170AC void Link07_saveTactSongResult(u32, u32)
ext 025F795C u32 Link07_messageStatus(u32)
ext 025F74D0 void Link07_setMessageStatus(u32, s32)
ext 025445B8 BOOL Link07_eventStartCheckOld(u32, u32)
ext 0254457C BOOL Link07_eventEndCheckOld(u32, u32)
ext 025C58D8 void Link07_deleteTimerRequest(u32)
ext 025C3DE4 void Link07_turnRestart()
ext 023D4688 void Link07_changePlayer(daPy_lk_c*, u32)
ext 025D57E4 void Link07_deleteActorByID(u32)
ext 024EBD10 u32 Link07_catchTargetFromID(u32, u32)
ext 025E162C s32 Link07_tactDirection(s32, s32)
ext 025E3F3C void Link07_initOldFrameMorf(u32, f32, s32, s32)
ext 0200ECD4 f64 Link07_addCalcUnrounded(be<f32>*, f32, f32, f32, f32)
ext 025A87C0 u32 Link07_setSimpleLandHD(dPa_control_c*, s32, const cXyz*, s32, f32, f32, f32, u32, be<s32>*, u32)
ext 028249B0 void Link07_setParticleMatrix(const Mtx34*, u32, u32)
ext 0257DC9C void Link07_setSquall(const cXyz*, s32, s32, f32, f32, f32, f32, f32)
ext 025B5578 void Link07_setEquipBottleItemIn(u32, u32, u32)
ext 025B58B8 void Link07_setEquipBottleItemEmpty(u32, u32)
ext 025B6120 void Link07_resetItemRecordTimer(u32, u32)
ext 025D7774 void Link07_orderCatchEvent(daPy_lk_c*, u32)
ext 025DADA4 void Link07_createKyActor(s32, s32, const cXyz*, s32, s32)
ext 0257E1B8 void Link07_getAllWindVector(u32, cXyz*, be<f32>*)
ext 025E4A98 void Link07_setParachuteAnimation(u32, u32, s32, f32, f32, f32, f32, s32)
ext 025B998C void Link07_setTurnRestart(u32, const cXyz*, s32, s32, u32, const cXyz*, s32, s32)
ext 024EFC54 u32 Link07_pushPullCallback(u32, u32, daPy_lk_c*, s32, s32)
ext 0253E70C void Link07_startBottleEventCamera(u32, s32, u32, u32, be<s32>*, s32)
ext 02019510 s16 Link07_rad2s(f32)
ext 0200F564 BOOL Link07_chaseAngle(be<s16>*, s16, s16)
ext 025F181C void Link07_rotateZ(Mtx34*, s16)
ext 025F1AA4 void Link07_rotateZXY(Mtx34*, s16, s16, s16)
ext 024EECAC u32 Link07_materialSoundWord(dBgS*, u32)
ext 024EECAC s32 Link07_materialSoundSignedWord(dBgS*, u32)
ext 023EF260 int daPy_lk_c::changeBottleDrinkFace(int)
ext 0241FBCC BOOL daPy_lk_c::checkEndMessage(u32)
ext 023DBC24 BOOL daPy_lk_c::checkHeavyStateOn()
ext 023F13A0 BOOL daPy_lk_c::checkJumpFlower()
ext 0241C344 BOOL daPy_lk_c::checkJumpRideShip()
ext 023E91E4 BOOL daPy_lk_c::checkNextRopeMode()
ext 023E26EC int daPy_lk_c::checkShipRideUseItem(int)
ext 023F2048 void daPy_lk_c::endDemoMode()
ext 023E2E18 void daPy_lk_c::initShipRideUseItem(int, int)
ext 0241C714 BOOL daPy_lk_c::procLand_init(f32, int)
ext 023ECF74 BOOL daPy_lk_c::procPushPullWait_init(int)
ext 0241C244 BOOL daPy_lk_c::procShipJumpRide_init()
ext 02412948 BOOL daPy_lk_c::procTactPlayEnd_init(int)
ext 023E47D4 BOOL daPy_lk_c::procVomitJump_init(int)
ext 023E81E4 void daPy_lk_c::setBlendAtnMoveAnime(f32)
ext 0241CBB0 void daPy_lk_c::setBlendRopeMoveAnime(int)
ext 023DF0FC void daPy_lk_c::setBottleModel(u32)
ext 023ED2CC void daPy_lk_c::setEnemyWeaponAtParam(BOOL)
ext 023E3850 void daPy_lk_c::setFrontWallType()
ext 023E2DC4 void daPy_lk_c::setShipRidePosUseItem()
ext 023DEF04 void daPy_lk_c::setTactModel()
ext 02419CC8 void Link07_setSpeedAndAngleAtnActorHD(daPy_lk_c*)
ext 023EBCB0 BOOL Link07_checkSightLineUnrounded(daPy_lk_c*, f64, cXyz*)
ext 023E7D6C s16 Link07_getGroundAngleWord(daPy_lk_c*, u32, s32)
ext 0241D040 BOOL Link07_initRopeSwingWord(daPy_lk_c*, u32, s32)
ext 023D4538 void Link07_endMtxFollow(daPy_mtxFollowEcallBack_c*)
ext 023D457C void Link07_makeMtxFollowEmitter(daPy_mtxFollowEcallBack_c*, u32, u32, const cXyz*, const csXyz*)
ext 023D460C void Link07_makeMtxFollowEmitterColor(daPy_mtxFollowEcallBack_c*, u32, u32, const cXyz*, u32, u32)
ext 023E47C4 void Link07_makeMtxPosFollowEmitterColor(void*, u32, u32, const cXyz*, const csXyz*, u32, s32)
ext 023E5600 void Link07_setAttackParamWord(daPy_lk_c*, u32, s32, s32, u32, u32, u32, f32)
ext 023F73B8 u32 Link07_makeFairyWord(daPy_lk_c*, u32, s32)
ext 023DE638 void Link07_setActorKeepWord(daPy_actorKeep_l*, u32)
ext 0255BE0C BOOL Link07_checkDaylightPresetHD()
ext 023D83D8 void daPy_lk_c::offBodyEffect()
data l_hammer_guards 1046D240
data l_hammer_smoke_kusa_particle_scale 1046D24C
data l_hammer_emitter_scale 1046D258
data l_hammer_emitter_trans 1046D264
data l_smokeWindOff 1047B299
data m_maba_flg 101CEF18
data m_maba_timer 101CEF19
data l_frameCounter 101FF560
data l_hdSystem 101F8344
data l_messageManager 101F4B5C
str 100361A0 "Type"
str 100361A8 "Omori"
str 1003613C "ADMumi" in 02435580
str 10036134 "Asoko"
str 1003615C "Adanmae"
str 100360E8
data l_salvage_registry 10475634
data l_rope_scales 1046D20C
data l_rope_guards 1046D22C
data l_rope_offsets 1046CDD8
data l_pad 101F5088
data l_ship_buttons 100360D4
data l_ship_ledge 10034FB4
data l_ship_redge 10034FA8
*/
