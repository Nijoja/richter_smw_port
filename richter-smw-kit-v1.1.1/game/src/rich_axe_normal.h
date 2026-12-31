/* rich_axe_normal.h - normal Axe (PLW 2, BP19 -> ENT_AXE 36) for the SMW port.
 *
 * Self-contained game + render module (single translation unit
 * rich_axe_normal.c).  No other staging file is modified by this wave; a
 * later integration step wires the fixed interface below into
 * rich_subweapon.c.  Spec: reports/research_w10_axe.md (session19 oracle
 * engine.js logic in Q16) as corrected by reports/verify_w10_axe.md SS7.
 *
 * Behaviour (normal axe only; crash/Spiral Axe is a separate module):
 *   - BP19 delay 8, origin 3 (follow player, cancel on stun).  Tick offsets
 *     (T = tick of out->spawn_subweapon==2): factory decrements on T, child
 *     exists end of T+7, first move T+8, first visible T+9 (2 updates).
 *   - Spawn at (playerX, playerY-12px) with throw-tick facing frozen in the
 *     pending factory: vx = facing*2 px/tick, vy = -6, spin init 0x400
 *     (axeFacingLeft==1, player facing right) or 0xC00 (mirrored).
 *   - Step 1 FLYING: spin -/+0x80 by axeFacingLeft, swish 0x60C when
 *     (spin & 0x3FF)==0 with vol envelope 0x7F,0x77,... (-8 per swish),
 *     gravity 34/128 cap 8, no tile collision ever, screen-Y>256 death with
 *     early return skipping the box-centre update.
 *   - Step 2 BOUNCE (only via hitFlags==2, unreachable live - see below):
 *     spin reversed +0xC0 step, gravity 18/128 cap 8, no swish.
 *   - 24x24 AABB (half 12), nfi invuln 32 (next enemy hit at hit+32),
 *     chainLimit 3 owned by the FSM projectile_live[2] gate; this module
 *     balances it with rich_fsm_projectile_end(fsm,2) exactly once per
 *     throw (despawn, stun-cancel, or pool-full cancel).
 *   - Trail ghosts: capture every 3 ticks AFTER this tick's head-corner
 *     computation (P1b order), 10-tick fade (D_80155E70 steps), 4 slots.
 *   - 32-angle W3 bakes: right (axeFacingLeft==1): j=(spin>>7)&31, no flip;
 *     left/crash-mirror: j=((-spin)&0xFFF)>>7 + OAM hflip.  Bounce odd 0x40
 *     angles truncate to the lower bake (<=5.625 deg, non-damaging frames).
 *
 * Verify corrections applied here (verify_w10_axe.md SS1/SS7):
 *   - HUD bank-1 cells 61-63 (slots 0x1EA..0x1FF) are NEVER used.  The axe
 *     streaming pool is Agunea's 100 window cells + line cell 0xE0 (101),
 *     usable ONLY on frames where RichAgDraw_LastEntries()==0; otherwise
 *     the axe is invisible that frame (heads dropped whole, counted).
 *   - Palette ids 4/5/6 are registered ONLY while Agunea entries==0
 *     (RichPal_Register is last-wins; Agunea registers 4/5 every frame).
 *   - Per-entry OAM cull sy<0 (Agunea rule; RichOam_WriteEx hides sy<0).
 *   - PLW2 must be excluded by INTEGRATION from the legacy pending/bolt
 *     path in rich_subweapon.c (this module does not use RichSubPend).
 *   - Dummy reflect decision (b): RichFsm has no hitEffect/flags fields,
 *     so dummy reflect == 0 and live SMW reflect == 0 always.  The
 *     session19 reflect mechanism (clang + next-tick bounce conversion)
 *     is implemented for stub parity but never fires live; 0x611 is
 *     therefore not needed by this module.  Natively the axe can never
 *     reflect (attacker hitEffect 0x81&0x7F==1); bounce is dead code there.
 *   - Ceiling (verify #5): FSM-side only; a ceiling-rejected throw emits
 *     no spawn event and charges no heart.  This module sees successes only.
 *
 * Integration contract (later step; this file changes nothing shared):
 *   1. RichSub_Reset:      + RichAxeN_Reset();
 *   2. RichSub_Tick:       + RichAxeN_Tick(fsm, out, fsm->tick) after the
 *      FSM step (before/after Agunea tick is order-irrelevant except RNG);
 *      exclude plw==2 from RichSubPend/ent_spawn_bolt/bolt loop.
 *   3. RichSub_Draw:       RichAgDraw_Frame(...) FIRST, then
 *      RichAxeN_Draw();  (module reads RichAgDraw_LastEntries()).
 *   4. RichSub_Upload:     if (RichAgDraw_LastEntries() > 0)
 *      RichAgDraw_Upload();  RichAxeN_Upload();
 *      Gating the Agunea upload is MANDATORY: its unconditional upload
 *      would overwrite the axe stream cells in the same homes.  The axe
 *      upload is itself gated by its per-frame stream-valid flag.
 *   5. RichSub_OnSubweaponAttempt: may forward plw==2 to
 *      RichAxeN_OnAttempt() (pre-guard, currently a no-draw marker; the
 *      axe grunt RNG draw is post-guard at the successful spawn, unlike
 *      Agunea PLW9).  Safe whether or not integration calls it.
 *   6. RichSub_LiveCount:  + RichAxeN_Count();
 *
 * SFX ids used: 0x60C (spawn + periodic step-1 swish; ALREADY loaded) and
 * throw grunts 0x6F9/0x6FA/0x6FB on buckets 0-2 (ALREADY loaded).  No new
 * ids are required for the normal axe.  Optional/future only: 0x611 clang
 * (never played live).  Crash ids 0x635/0x62F/0x6FC belong to the crash
 * module, not this one.  RichSfxPlay has no volume parameter, so the
 * periodic swish plays at fixed volume while the axeVol envelope state is
 * maintained exactly (research SS4.5 fallback); spawn swish is full volume.
 *
 * RNG: self-contained BIOS-LCG copy (state = state*0x41C64E6D + 0x3039,
 * seed 1 at Reset) used ONLY for the throw-grunt bucket at a successful
 * spawn.  It is NOT the shared Agunea stream (s_ag is static inside
 * rich_subweapon.c and unreachable here), so mixed-weapon grunt sequences
 * may diverge from session19; flight/spawn consume no RNG at all.
 *
 * Attack value note (verify #7): native base attack is 50 (row PLW2;
 * crash also reads row 2 natively), DOUBLED under PL_T_INVINCIBLE_SCENE
 * and scaled by func_800FD664.  Moot live (SMW damage is one-shot), but
 * do not copy 50 bare into a future HP model.
 */
#ifndef RICH_AXE_NORMAL_H
#define RICH_AXE_NORMAL_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_AXE_N_PLW            2u
#define RICH_AXE_N_BP             19u
#define RICH_AXE_N_ENT            36u
#define RICH_AXE_N_CHAIN          3u
#define RICH_AXE_N_NFI            32u
#define RICH_AXE_N_HALF           12
#define RICH_AXE_N_DELAY          8u    /* BP19 timerDelay */
#define RICH_AXE_N_MAX_ENT        8     /* live pool headroom over chain 3 */
#define RICH_AXE_N_MAX_PEND       4
#define RICH_AXE_N_TRAIL_SLOTS    4
#define RICH_AXE_N_TRAIL_LIFE     10u   /* D_80155E70 steps, incl. capture tick */

/* Q16 motion constants - dyadic exact (34/128 px = 17408, 18/128 = 9216). */
#define RICH_AXE_N_VX0_Q16        (2 << 16)
#define RICH_AXE_N_VY0_Q16        (-6 << 16)
#define RICH_AXE_N_GRAV1_Q16      17408
#define RICH_AXE_N_GRAV2_Q16      9216
#define RICH_AXE_N_VYMAX_Q16      (8 << 16)
#define RICH_AXE_N_BOUNCE_VY_Q16  (-3 << 16)
#define RICH_AXE_N_ATTACK_NATIVE  50    /* base row value only - see caveat above */

/* SFX ids (SFXREF).  0x60C/0x6F9-0x6FB already in richter_sfx.c. */
#define RICH_AXE_N_SFX_SWISH      0x60Cu
#define RICH_AXE_N_SFX_CLANG      0x611u  /* reflect mechanism only; never live */
#define RICH_AXE_N_SFX_VO_A       0x6F9u
#define RICH_AXE_N_SFX_VO_B       0x6FAu
#define RICH_AXE_N_SFX_VO_C       0x6FBu

/* Per-frame VRAM streaming cap (distinct 16x16 homes).  Verify SS7.7:
 * if a busy-room VRAM_PAGER abort reproduces, reduce this - never retune
 * motion constants. */
#define RICH_AXE_N_STREAM_CELLS   40

#ifdef RICHTER_PORT

/* Clear all state (entities, factories, RNG seed 1, stream map).
 * Call from RichSub_Reset (level load / pipe / death reload path). */
void RichAxeN_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step with
 * that tick's fsm/out and tick = fsm->tick.  Detects the throw via the
 * one-tick out->spawn_subweapon==2 event; spawn position/facing snapshot
 * comes from out->x_q16/out->y_q16/out->facing (hurt centre is Agunea's
 * origin and is intentionally not used for the axe spawn). */
void RichAxeN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's axe OAM entries (high pool ascending 74..127, behind body window 64..73) and lazily register palette
 * ids 4/5/6.  MUST be called after RichAgDraw_Frame: emits nothing and
 * registers nothing while RichAgDraw_LastEntries() > 0. */
void RichAxeN_Draw(void);

/* Upload this frame's streamed axe tiles to their borrowed homes.
 * No-op unless RichAxeN_Draw ran this frame and allocated cells.
 * Call from RichSub_Upload (mode-20 only at the smw_rtl.c call site),
 * after the Agunea upload gate described above. */
void RichAxeN_Upload(void);

/* Live (spawned, non-pending) axe count.  Pendings are excluded, matching
 * session19 countProjectiles. */
int RichAxeN_Count(void);

/* Pre-guard attempt marker (PLW2).  Intentionally draws NO RNG and plays
 * nothing: the axe grunt draw is post-guard in session19 (success only),
 * taken in RichAxeN_Tick at the spawn event.  Safe to call or omit. */
void RichAxeN_OnAttempt(void);

/* Diagnostics from the last RichAxeN_Draw (0 before the first). */
int RichAxeN_LastEntries(void);
int RichAxeN_LastDropped(void);

#endif /* RICHTER_PORT */
#endif /* RICH_AXE_NORMAL_H */
