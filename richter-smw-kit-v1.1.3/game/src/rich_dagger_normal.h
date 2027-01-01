/* rich_dagger_normal.h - normal Dagger (PL_W 1) for the SMW port.
 *
 * Self-contained module (deliverable: this header + rich_dagger_normal.c).
 * Integration wires it into the host later; expected wiring:
 *
 *   rich_subweapon.c:RichSub_Tick()
 *     - PLW 1 must bypass the legacy RichSubPend / generic-bolt path
 *       exactly like PLW 9 (integration excludes spawn_subweapon==1).
 *     - Call RichDaggerN_Tick(fsm, out, (uint32_t)fsm->tick) once per
 *       gameplay tick after rich_fsm_step (e.g. beside the Agunea tick).
 *   rich_subweapon.c:RichSub_Draw() (!RICHTER_W2_PROBE branch only, C7)
 *     - Call RichDaggerN_Draw() AFTER RichAgDraw_Frame (dagger palette
 *       rows 4/5 are last-wins; register only while a dagger is live).
 *   rich_subweapon.c:RichSub_Upload()
 *     - Call RichDaggerN_Upload() (existing mode-20 gate in smw_rtl.c is
 *       the single call site; this uploads only while a dagger is live).
 *   rich_subweapon.c:RichSub_Reset()
 *     - Call RichDaggerN_Reset() (clears ents/factories; never calls
 *       rich_fsm_projectile_end -- the FSM is zeroed separately).
 *   rich_subweapon.c:RichSub_LiveCount()
 *     - Add RichDaggerN_Count().
 *   richter_sfx.c
 *     - Add SFX id 0x6A4 to s_ids (11 -> 12) and ship sfx/sfx_0x6A4.wav
 *       (native SFX_UI_SUBWEAPON_TINK, research divergence D1; do NOT
 *       load the oracle's 0x623 for this).  0x60C and the grunt ids
 *       0x6F9/0x6FA/0x6FB are already loaded.  Until 0x6A4 is loaded,
 *       RichSfxPlay(0x6A4) is a silent no-op.
 *
 * RichDaggerN_OnAttempt() is intentionally a no-op: per the verified
 * spec the PLW1 grunt RNG draw happens exactly once at the successful
 * throw event (out->spawn_subweapon==1, hearts already spent), never at
 * attempt time.  This module draws it there from a self-contained LCG
 * (same algorithm/seed as the Agunea stream, reset in
 * RichDaggerN_Reset); if integration prefers the shared s_ag stream in
 * rich_subweapon.c, remove the grunt draw inside RichDaggerN_Tick and
 * draw there instead -- exactly one draw, never both.
 */
#ifndef RICH_DAGGER_NORMAL_H
#define RICH_DAGGER_NORMAL_H

#ifdef RICHTER_PORT
#include <stdint.h>
#include "richter_fsm.h"

/* Clear all daggers/factories (level load).  Does not touch the FSM
 * projectile counter and does not reset any crash counter (this module
 * is normal PLW 1 only; there is no crash-offset counter here). */
void RichDaggerN_Reset(void);

/* Advance one gameplay tick.  `tick` must be the monotonic FSM tick
 * (fsm->tick); it drives the BP43 factory delay, the spawn-tick draw
 * suppression, and the CLUT flicker phase.  Called every gameplay tick
 * after rich_fsm_step. */
void RichDaggerN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's dagger OAM entries (low pool) and register palette
 * rows 4/5 (and trail row 6 when free).  Call after RichAgDraw_Frame. */
void RichDaggerN_Draw(void);

/* Upload dagger tiles to VRAM homes 0x52..0x55 (0x6520..), but only
 * while RichDaggerN_Count() > 0.  Mode-20 gating is the caller's. */
void RichDaggerN_Upload(void);

/* Number of live dagger entities (factories pending spawn excluded). */
int RichDaggerN_Count(void);

/* Attempt hook (see header note): deliberately does nothing. */
void RichDaggerN_OnAttempt(void);

#endif /* RICHTER_PORT */
#endif /* RICH_DAGGER_NORMAL_H */
