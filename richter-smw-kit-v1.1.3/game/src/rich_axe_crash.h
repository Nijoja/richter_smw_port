/* rich_axe_crash.h - Spiral Axe (crash id 20, PLW 2 crash) behaviour.
 *
 * Self-contained crash module for the Richter-in-SMW subweapon port.
 * Implements BP41 -> E37 exactly as verified in
 * reports/research_w10_axe.md + reports/verify_w10_axe.md (mandatory
 * corrections of verify section 7 applied):
 *
 *   - Activation tick T (FSM one-tick out->spawn_crash == 20):
 *     BP41 factory, delay 32, origin 2 (FOLLOW_PLAYER), 8 children.
 *     The factory is decremented on its creation tick, so the 8 axes
 *     exist coincident at end of T+31, first update T+32.
 *   - 8x8 coincident fan: params 0..7, spawn (playerX, playerY-12px),
 *     travelAngle = params<<9 (45-degree fan), spin = travel + 0xC00,
 *     axeVel = 16, vx = vy = 0 until first update.
 *   - Crash steps (updates counted from first update at T+32):
 *       step 1: 25 updates, vel 16..40 used then ++ (41 exits to step 2
 *               on the same tick, still moving with step-1 increments),
 *               travel +0xC0, spin +0x80;
 *       step 2: 16 updates, vel holds 41, travel +0xC0, spin +0x80,
 *               --unkA2==0 -> unkA2=8, step 3 (still +0xC0 that tick),
 *               and the step-3 trail gate fires on that transition
 *               tick (session19 u41 capture, verify correction 6a);
 *       step 3: vel used then += 2 (uncapped), travel +0x28, spin +0x80,
 *               --unkA2==0 at update 49 (= T+80) latches.
 *     Vel per tick uses the PRE-increment travel angle:
 *       vx_q16 = vel * rcos(travel), vy_q16 = -vel * rsin(travel)
 *     (rcos/rsin are the +-4096 tables behind rich_ag_rcos/rsin).
 *   - Latch: on the params==0 axis reaching unkA2==0, play
 *     0x635 (TELEPORT_BANG_A) THEN 0x62F (WEAPON_APPEAR) and call
 *     rich_fsm_crash_latch(fsm) exactly once for that axis.  Every
 *     axis clears keepAlive at its own unkA2==0 (all 8 hit it the
 *     same tick in the normal full-fan case, so this is observably
 *     identical to native/session19; the FSM call itself is issued
 *     only by params==0 so a pool-short straggler from cast 1 can
 *     never re-latch a later cast's lock).  Timing: RichAxeC_Tick
 *     runs after rich_fsm_step, so setting unk4e during T+80 is
 *     picked up by the FSM latch_at_tick_start snapshot at T+81
 *     and the crash lock releases at T+81.  Integration MUST zero
 *     the legacy kCrashTicks[20] placeholder (it would otherwise
 *     latch at T+48) and must exclude id 20 from the legacy pending
 *     path; this module never relies on that timer.
 *   - No tile collision of any kind (no RichSub_HitBlock).
 *   - Hitbox 24x24 (half 12x12) at the handler-tail box centre:
 *     RichSub_DamageRect(cx, cy, 12, 12) per axis per tick while
 *     invuln==0, after the handler move, honouring the session19
 *     per-projectile invuln cadence (hit sets invuln=32, decremented
 *     at the start of that axis's next-tick processing, so the next
 *     hit is possible exactly 32 ticks later).  Containers are
 *     stubbed to 0 (host has no projectile container pass wired yet;
 *     session19 runs containers before the invuln gate but there is
 *     no live equivalent to call).  Reflect is always 0 on the live
 *     bridge (natively unreachable for axe, verify section 3.3).
 *   - Death: after latch (keepAlive==0) the strict offscreen box
 *     [-32,288]x[-16,256] culls each axis (screen-Y > 256 included).
 *     Pre-latch axes are keepAlive (offcamera) and never culled.
 *   - Trails capture ONLY in step 3 (including the u41 transition
 *     tick, session19 semantics), every 3rd tick (poseTimer 0->2),
 *     frozen centre + bake (j,flip) of THIS tick's head (capture
 *     after the head move/spin update -- the P1b order), each ghost
 *     visible exactly 10 ticks including its capture tick.
 *   - RNG: crash axe consumes NO RNG draws in session19 or native
 *     C.  This module keeps no RNG state at all (self-contained;
 *     RichAxeC_OnAttempt is therefore a deliberate no-op).
 *
 * Render (RichAxeC_Draw / RichAxeC_Upload), W3 bake art
 * (axe_frames[32], axe_tiles[326][32], axe_pal[2][16]):
 *   - Bake selection for crash (always axeFacingLeft==0):
 *     j = ((-spin) & 0xFFF) >> 7, OAM hflip = 1; groups at frame
 *     offsets (-16,-16),(0,-16),(-16,0),(0,0) with the group column
 *     mirrored (gx -> -gx-16) under hflip.  Ghosts reuse the frozen
 *     (j,flip) captured with the frozen centre.
 *   - Draw gate: skip an axis entirely while tick == factoryTick or
 *     tick == factoryTick+1 (session19).  Per-group cull: silently
 *     skip (not counted dropped) outside sx in [-16,255],
 *     sy in [0,224) -- sy<0 groups are culled whole (verify
 *     correction 4; RichOam_WriteEx would write them hidden and
 *     waste stream cells).
 *   - VRAM: per-frame streaming, cap RICH_AXEC_STREAM_CELLS (40)
 *     2x2 cells.  The pool is the Agunea cell universe in its
 *     allocation order (bank-0 rows 6..14 even columns skipping the
 *     0xE0 line cell = 39 cells, then bank-1 cells 0..60 = 61 cells,
 *     then the 0xE0 line cell; 101 total), borrowed ONLY while
 *     RichAgDraw_LastEntries() == 0 this frame.  HUD cells 61..63
 *     (slots 0x1EA..0x1FF) are NEVER in the pool (verify correction
 *     1).  NOTE: rich_agunea_draw.c has no cell-home export yet
 *     (verify correction 9); axe_pool_home() below mirrors that
 *     allocation order arithmetically -- when the integrator adds
 *     RichAgDraw_CellHomes(), replace the generator with it (the
 *     sequence must stay identical).  Homes are slots >= 0x60,
 *     i.e. VRAM >= 0x6520, members home+17 <= 0x1FF by construction.
 *   - Palette: logical ids 4 (head, prio 10, axe_pal[parity]),
 *     5/6 (young/old ghosts, prio 11/12, axe_pal[parity] channels
 *     scaled by the chosen quantisation (71,71,87)/(39,39,111) per
 *     c*rgb_c/128 clamped 31, index 0 stays 0 -- a documented
 *     render-track approximation, not derived means; verify
 *     correction 10).  Parity = (tick>>1)&1 (period-4 flicker).
 *     Registration is LAZY on first successful emit of each id,
 *     and NO palette id is registered (and nothing is emitted)
 *     while Agunea entries > 0 this frame (verify correction 2:
 *     RichPal_Register is last-wins and Agunea registers 4/5
 *     unconditionally, so axe must stay silent in overlap frames).
 *   - Drop order (deterministic): heads first (cast order, then
 *     params 0..7), head-atomic (a head whose visible groups do not
 *     fit the stream-cell cap or the high OAM pool drops whole);
 *     then ghosts youngest-first per axis, whole-ghost atomic.
 *     OAM claims only the high pool 74..127 ascending via
 *     RichOam_AllocHighAsc (behind the body window 64..73 in PPU
 *     evaluation order).
 *   - Upload: RichAxeC_Upload writes the mapped cells
 *     (home,+1,+16,+17) from axe_tiles (blank -> RICH_SUB_ZERO_TILE)
 *     only if this frame's Draw mapped cells (s_streamValid) and
 *     Agunea entries are still 0; it is a no-op in gated frames.
 *
 * Integration contract (later wiring step, all mandatory):
 *   1. RichSub_Tick: call RichAxeC_Tick(fsm, out, fsm->tick) every
 *      gameplay tick after rich_fsm_step (the legacy Agunea block's
 *      position is fine).  Detection is internal: the module itself
 *      watches out->spawn_crash == 20, plays the 0x6FC yell on that
 *      tick, and calls rich_fsm_crash_latch(fsm) at T+80.  Do NOT
 *      also play the yell for id 20 in the dispatcher.
 *   2. Zero kCrashTicks[20] (or otherwise gate id 20 out of the
 *      legacy crash controller AND out of the generic pending/bolt
 *      path): the module latch at T+80 is the only latch.
 *   3. RichSub_Draw: RichAgDraw_Frame(...) FIRST, then
 *      RichAxeC_Draw() (the Agunea-entries arbitration reads this
 *      frame's RichAgDraw_LastEntries()).
 *   4. RichSub_Upload (mode-20 site only, before the pager):
 *      upload Agunea ONLY if RichAgDraw_LastEntries() > 0, then
 *      RichAxeC_Upload().  An unconditional Agunea upload into the
 *      borrowed homes would clobber the axe stream.
 *   5. RichSub_Reset: RichAxeC_Reset().  LiveCount: += RichAxeC_Count().
 *   6. SFX loader: RichSfxPlay must know 0x635 and 0x62F (add ids +
 *      WAVs next to the shipped 0x6FC; see richter_sfx.c).  No other
 *      ids are used by this module (0x611 reflect clang is never
 *      triggered live; 0x60C is normal-axe only).
 *
 * Canonical references: research_w10_axe.md sections 2.2/2.4/2.6/2.7,
 * 4.1 (crash subset), 5.2-5.5 as corrected by verify_w10_axe.md
 * section 1 (corrections 1,2,4,6a,9,10,14) and section 7.
 */
#ifndef RICH_AXE_CRASH_H
#define RICH_AXE_CRASH_H

#ifdef RICHTER_PORT

#include <stdint.h>
#include "richter_fsm.h"

/* Identity (research section 1). */
#define RICH_AXEC_PLW              2u   /* PL_W_AXE (normal; crash parent) */
#define RICH_AXEC_CRASH_ID         20u  /* PL_W_20 Spiral Axe */
#define RICH_AXEC_BP_CRASH         41u  /* BP_CRASH_AXE -> E37 */
#define RICH_AXEC_ENT_CRASH        37u  /* ENT_CRASH_AXE */
#define RICH_AXEC_DELAY            32u  /* BP41 timerDelay */
#define RICH_AXEC_AXES_PER_CAST    8u   /* BP41 amount, 8/cycle */
#define RICH_AXEC_NFI              32u  /* subweapon row nfi (both rows) */
#define RICH_AXEC_HALF             12   /* hitbox half extents, px */
#define RICH_AXEC_ATTACK_NATIVE    50   /* native row 2 attack (row 20 = 40
                                           in session19 but unused live;
                                           RicSetSubweaponParams may double
                                           it under invincible-scene, then
                                           scale -- moot for one-shot SMW
                                           damage; verify correction 7) */

/* Pools.  16 axes = two casts (a second cast may start at T+81 while
 * cast-1 axes are still flying out; a third overlapping cast is
 * beyond the screen-cull horizon, so pool-full on the crash factory
 * retries next tick preserving spawnIndex -- verify correction 14). */
#define RICH_AXEC_MAX_AXES         16
#define RICH_AXEC_MAX_PEND         4
#define RICH_AXEC_TRAIL_SLOTS      4

/* Crash step machine (research section 2.7). */
#define RICH_AXEC_VEL0             16   /* axeVel init (1.0 px/tick) */
#define RICH_AXEC_VEL_EXIT         0x28 /* step1 exits when axeVel > this */
#define RICH_AXEC_STEP2_TICKS      16   /* unkA2 loaded on step1 exit */
#define RICH_AXEC_STEP3_TICKS      8    /* unkA2 loaded on step2 exit */
#define RICH_AXEC_TRAVEL_S12       0xC0 /* travel step, steps 1-2 */
#define RICH_AXEC_TRAVEL_S3        0x28 /* travel step, step 3 */
#define RICH_AXEC_SPIN_STEP        0x80 /* spin step, every step */

/* SFX ids (RichSfxPlay).  0x6FC already loaded; 0x635/0x62F must be
 * added by integration (loader ids + WAVs). */
#define RICH_AXEC_SFX_YELL         0x6FCu /* activation tick T */
#define RICH_AXEC_SFX_BANG         0x635u /* latch, params==0, first */
#define RICH_AXEC_SFX_APPEAR       0x62Fu /* latch, params==0, second */

/* Render budgets (research 5.5 as corrected by verify 1/2/4). */
#define RICH_AXEC_STREAM_CELLS     40   /* 2x2 cell homes per frame */
#define RICH_AXEC_PAL_HEAD         4u   /* prio 10 */
#define RICH_AXEC_PAL_GHOST_YOUNG  5u   /* prio 11, ghost age 0..4 */
#define RICH_AXEC_PAL_GHOST_OLD    6u   /* prio 12, ghost age 5..9 */
#define RICH_AXEC_PRIO             3u   /* SNES OBJ priority bits: kept at 3 deliberately —
                                           behind-body is achieved by OAM index, not priority
                                           bits (bits rank sprites vs BG layers only; prio 2
                                           would hide axes behind BG1/BG2 priority-1 tiles).
                                           See axe_crash_layering_verify.md. */

/* Clear all crash state (level load / reset).  Also clears the
 * per-frame stream map so a stale upload can never fire. */
void RichAxeC_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step
 * with the same (fsm, out) pair plus tick = fsm->tick.  Detects
 * activation via the one-tick out->spawn_crash == 20 (no pending
 * state is kept across calls from out; the BP41 pending below is
 * module-internal).  Plays 0x6FC on the activation tick and calls
 * rich_fsm_crash_latch(fsm) at T+80 (see header latch note). */
void RichAxeC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's crash-axe OAM entries (high pool ascending only) and lazily
 * register palette ids 4/5/6.  Call once per mode-20 frame AFTER
 * RichAgDraw_Frame (arbitration reads RichAgDraw_LastEntries()).
 * Silent (no entries, no palette) while Agunea entries > 0. */
void RichAxeC_Draw(void);

/* Upload this frame's streamed cells to VRAM.  Call from
 * RichSub_Upload (mode-20 gate lives at the smw_rtl.c call site),
 * after the gated Agunea upload and before RichVramPager_Frame.
 * No-op unless this frame's Draw mapped cells. */
void RichAxeC_Upload(void);

/* Live crash axes (0..16; pendings not counted). */
int RichAxeC_Count(void);

/* Attempt hook, kept for dispatcher symmetry.  Deliberate no-op:
 * the crash axe consumes no grunt/RNG draw on any attempt path
 * (session19 tryCrash has no SGrunt; activation is detected in
 * RichAxeC_Tick). */
void RichAxeC_OnAttempt(void);

#endif /* RICHTER_PORT */
#endif /* RICH_AXE_CRASH_H */
