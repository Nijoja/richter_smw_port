/* rich_dagger_crash.h - Thousand Edge (crash id 21, PLW1 dagger) live module.
 *
 * Standalone crash-only implementation for the SMW port.  Integration
 * (later step, not part of this deliverable) wires these six entry points
 * into the rich_subweapon dispatcher:
 *
 *   RichSub_Tick()   -> RichDaggerC_Tick(fsm, out, fsm->tick) once per
 *                       gameplay tick, AFTER rich_fsm_step() (the FSM has
 *                       already produced out->spawn_crash==21 on the
 *                       activation tick).  Crash 21 must stay excluded
 *                       from the legacy kCrashTicks/kCrashLatch path
 *                       (kCrashTicks[21]==kCrashLatch[21]==0 already); the
 *                       FSM self-exits the 512-tick throw-daggers lock via
 *                       its own throw_timer/unk4E, and this module never
 *                       calls rich_fsm_crash_latch().
 *   RichSub_Draw()   -> RichDaggerC_Draw() AFTER RichAgDraw_Frame(), and
 *                       only inside the !s_on (non-probe) branch, so the
 *                       palette ids 4/5 register last-wins only while a
 *                       dagger is live (verify C5/C7).
 *   RichSub_Upload() -> RichDaggerC_Upload() (already mode-20 gated at the
 *                       single smw_rtl.c call site; this module additionally
 *                       no-ops while no dagger is live).
 *   RichSub_Reset() -> RichDaggerC_Reset() (level load).
 *   RichSub_LiveCount() -> add RichDaggerC_Count().
 *
 * Behaviour source (research_w13_dagger.md + verify_w13_dagger.md C1-C9,
 * native RicEntitySubwpnKnife pl_subweapons.c:424-645):
 *   - BP44 factory: amount 128, delay 8 (decremented on the creation
 *     tick), timerCycle 4, origin 9 (SUBWEAPON_CRASH_PARTICLE,
 *     paramsBase 0x100).  First dagger at T+7, then one every 4 ticks.
 *     The 512-tick player lock sets unk4E at T0+513 before the factory
 *     pass, so 127 spawns are reachable; amount stays 128 (do not retune).
 *   - Each new dagger reads the LIVE player facing/position at its spawn
 *     tick (mid-crash turns flip the stream); in-flight daggers keep
 *     their launch vx/facing forever.
 *   - Flight: 8 substeps x 1 px (exactly 8 px/tick, vy=0, no lifetime
 *     cap); wall sensor at centre-y, probe point x +/- 8 px; bounce
 *     timer=64, vx=-(vx>>3), vy=-2.5, gravity +0.125 afterwards, no
 *     collision in bounce (63 moving updates, dies on the 64th).
 *   - Hits are PRE-MOVE (box centre x+dir*4, half 4x2): a front-point
 *     block break (C4) or a sprite hit freezes the dagger (step 3,
 *     timer 4) without moving it that tick.
 *
 * SFX ids used here (RichSfxPlay): 0x60C swish per spawn (already
 * loaded), 0x6FC yell once at activation (already loaded), 0x6A4 wall
 * tink NATIVE id (research D1; the oracle's 0x623 loses).  Integration
 * MUST add 0x6A4 to richter_sfx.c s_ids (11 -> 12) and ship
 * sfx/sfx_0x6A4.wav from the session19 pack, or wall tinks stay silent.
 * No RNG is consumed by this module (no grunt draw: that belongs to the
 * normal PLW1 throw at its spawn event; no spark draws here either -
 * see verify C6 decision note in rich_dagger_crash.c).
 */
#ifndef RICH_DAGGER_CRASH_H
#define RICH_DAGGER_CRASH_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_DAGGERC_CRASH_ID   21u
/* Pool slots.  Lifetime spawns are capped at 127 by the lock arithmetic
 * above; simultaneous live daggers are bounded by cadence x max life
 * (~17 worst case, all-bounce).  128 slots covers every reachable spawn
 * with headroom, per the W13 brief (lessons S3 "128-dagger pool"). */
#define RICH_DAGGERC_POOL_MAX   128

#define RICH_DAGGERC_SFX_SWISH  0x60Cu
#define RICH_DAGGERC_SFX_YELL   0x6FCu
#define RICH_DAGGERC_SFX_TINK   0x6A4u

/* Clear all ents + factory + draw state (level load).  The native crash
 * offset counter is process-lifetime and intentionally survives this
 * reset (research D5 / verify D5). */
void RichDaggerC_Reset(void);

/* One gameplay tick, after the FSM step.  `tick` is the caller's tick
 * stamp (fsm->tick); the module keeps its own counter for the
 * spawn-tick skip and flicker phase so cadence never depends on the
 * stamp's origin.  Detects activation via out->spawn_crash==21. */
void RichDaggerC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's OAM entries (low pool 0..63, oldest first, newest
 * dropped when the budget exhausts) and register palettes 4/5 (+6 for
 * trail frames).  Call after RichAgDraw_Frame(). */
void RichDaggerC_Draw(void);

/* Upload the 4 dagger/trail singles to their VRAM homes.  No-op while
 * RichDaggerC_Count()==0.  Mode-20 gating stays with the caller. */
void RichDaggerC_Upload(void);

/* Number of live dagger ents (diagnostics + upload gate). */
int RichDaggerC_Count(void);

/* Attempt-time hook: intentionally a no-op.  Crash activation plays the
 * yell from the spawn event in RichDaggerC_Tick, and there is no
 * attempt-time RNG/SFX for crashes (verify S6.6: no draw at attempt). */
void RichDaggerC_OnAttempt(void);

/* Diagnostics mirroring rich_agunea_draw.h probe getters. */
int RichDaggerC_LastEntries(void);
int RichDaggerC_LastDropped(void);

#endif /* RICH_DAGGER_CRASH_H */
