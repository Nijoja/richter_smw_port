/* rich_vibhuti_crash.h - Vibhuti crash (crash id 24, PLW 8 crash) only.
 *
 * Self-contained crash module: BP54 -> E46 spark controller + BP55 -> E47
 * clouds.  The normal Vibhuti shards (PLW 8, E43) are a different wave and
 * are NOT implemented here; this file only reserves OAM for them ahead of
 * the clouds (reservation order shards > sparks > clouds, crash side).
 *
 * Integration contract (fixed, wired by the integration step, not here):
 *   - RichVibhutiC_Tick(fsm, out, tick) once per gameplay tick after the
 *     FSM step; activation is the one-tick out->spawn_crash == 24 event.
 *     Legacy rich_subweapon.c kCrashTicks[24]/kCrashLatch[24] must be
 *     zeroed/bypassed by integration so the only latch is this module's
 *     press+129 rich_fsm_crash_latch(fsm) call (no legacy RichSubPend use).
 *   - RichVibhutiC_Draw() after RichAgDraw_Frame() in RichSub_Draw
 *     (production path): cloud entries claim logical palette id 5 last
 *     (synthesised row from the grey 0x19E ramp, LIFT 10 / weight 0.75),
 *     spark entries use logical id 4 index 15 (white under Ag/VibhutiN/
 *     dagger_pal[0]/axe_pal[0], pale under axe parity-1) and never
 *     register id 4.
 *   - RichVibhutiC_Upload() after RichAgDraw_Upload() in RichSub_Upload;
 *     the mode-20 gate stays at the single smw_rtl.c call site.  Upload is
 *     internally gated on RichVibhutiC_Count() > 0 and time-multiplexes
 *     the Agunea cell-pool area (see .c VRAM plan).
 *   - RichVibhutiC_Reset() from RichSub_Reset (level load / pipe / death
 *     funnel); pause freezes implicitly because Tick stops being called.
 *   - RichVibhutiC_Count() adds into RichSub_LiveCount.
 *   - RichVibhutiC_OnAttempt() is a documented no-op for this crash wave:
 *     Vibhuti draws no RNG on an attempt (the normal-throw grunt draw is
 *     successful-throw-only and belongs to the normal wave; the crash
 *     yell 0x6FC is played here only on the successful spawn_crash event,
 *     so integration must NOT also play it for id 24).
 *
 * SFX ids played by this module via RichSfxPlay: 0x6FC (yell, already in
 * the loader) and 0x672 (noise sweep every 8th shared-timer tick; needs
 * one new loader id + sfx/sfx_0x672.wav at integration time).
 *
 * Sources: research_w11_vibhuti.md SS2.4/SS5, verify_w11_vibhuti.md
 * C2-C5/C8-C10, native DEC ric/2F8E8.c:790-941 E46/E47 (statement match
 * with session19 engine.js:8712-8866).
 */
#ifndef RICH_VIBHUTI_CRASH_H
#define RICH_VIBHUTI_CRASH_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_VIBHUTI_C_CRASH_ID   24u
#define RICH_VIBHUTI_C_SFX_YELL   0x6FCu /* VO_YELL at crash activation */
#define RICH_VIBHUTI_C_SFX_SWEEP  0x672u /* noise sweep, shared timer %8 */

void RichVibhutiC_Reset(void);
void RichVibhutiC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);
void RichVibhutiC_Draw(void);
void RichVibhutiC_Upload(void);
int  RichVibhutiC_Count(void);
void RichVibhutiC_OnAttempt(void);

#endif /* RICH_VIBHUTI_CRASH_H */
