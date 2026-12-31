/* rich_rebound_normal.h - normal Rebound Stone (PL_W 7, E42, BP50) for the
 * Richter-in-SMW subweapon port.  Item Crash (PL_W 25 / E48/E49/E50/E61) is a
 * separate module; this file implements only the normal stone.
 *
 * Behaviour is transcribed from session19 `engine.js` updateReboundStone
 * (8166-8346) with native C `ric\2F8E8.c:9-298` + `rebound_stone.h:7-23` as
 * tiebreaker.  The mandatory verify corrections applied here are: native
 * X-probe Bounce1 masks (not session19's mistranscribed 0x6000 masks),
 * sequential-if probe tables, grunt RNG draw/check on the successful throw
 * event only, BP42 draws consumed in-core at materialisation (+1/+4/+7),
 * pure read-only Map16 probe (never the reactive RichSub_HitBlock), spawn
 * slot zero-init, and `rich_fsm_projectile_end(fsm, 7)` exactly once per
 * stone despawn and once per recognised pool drop.
 *
 * Integration contract (later step wires this into rich_subweapon.c):
 *   - Call RichReboundN_Reset() from RichSub_Reset() (level load funnel).
 *   - Call RichReboundN_Tick(fsm, out, (uint32_t)fsm->tick) once per gameplay
 *     tick after the FSM step.  Throw detection is the one-tick event
 *     `out->spawn_subweapon == 7`; PLW7 must be excluded from the legacy
 *     RichSubPend/debug-bolt path and from the W1 timer crash path.
 *   - Call RichReboundN_Draw() from RichSub_Draw and RichReboundN_Upload()
 *     from RichSub_Upload (mode-20 only, before the VRAM pager).  VRAM
 *     homes overlap Agunea's span, so exactly one family may draw/upload per
 *     frame: while RichReboundN_Count() > 0 suppress Agunea draw+upload and
 *     use this module, otherwise Agunea proceeds unchanged.
 *   - RichReboundN_OnAttempt() exists only for dispatch symmetry.  It is a
 *     deliberate no-op: the pre-guard attempt hook must NOT consume RNG,
 *     because the grunt draw belongs to the successful throw (verify row 12).
 *   - SFX ids this module plays via RichSfxPlay: 0x60C swish (already
 *     loaded), 0x6F9/0x6FA/0x6FB throw-voice buckets 0/1/2 (already loaded),
 *     0x6A4 bounce tink (NOT yet in richter_sfx.c - integration must add
 *     0x6A4 to RICH_SFX_IDS and ship sfx/sfx_0x6A4.wav).  Crash ids
 *     0x623/0x636/0x6FC belong to the crash module, not this one.
 *
 * Render notes: rebound_frames[2] is prim-only (0 tiles), so LINE_G2
 * segments are rasterised procedurally (33 angle bases like Agunea's rotated
 * tiles) into a dynamic per-frame tile pool; grey fade uses a synthesised
 * 15-level palette row registered on logical id 3 only on frames that
 * actually emit a tile (see the .c for the ghost-stage-3 gating policy).
 */
#ifndef RICH_REBOUND_NORMAL_H
#define RICH_REBOUND_NORMAL_H

#ifdef RICHTER_PORT

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_RB_PLW          7u
#define RICH_RB_CHAIN_LIMIT  3u
#define RICH_RB_MAX_STONES   3u
#define RICH_RB_PRIMS        16u

/* SFXREF ids played by this module. */
#define RICH_RB_SFX_SWISH    0x60Cu
#define RICH_RB_SFX_TINK     0x6A4u
#define RICH_RB_SFX_VO_A     0x6F9u
#define RICH_RB_SFX_VO_B     0x6FAu
#define RICH_RB_SFX_VO_C     0x6FBu

/* Clear all stones, pending BP50 spawns, BP42 factories and the draw cache.
 * RNG seed resets to 1 (session19/agunea LCG convention). */
void RichReboundN_Reset(void);

/* One gameplay tick.  `tick` is the FSM tick for this frame.  Internal order
 * mirrors session19: existing stones update+hit-test, then the throw event
 * (grunt draw), then factories in reverse creation order (BP50 spawns at
 * throw+3, BP42 child draws at bounce+1/+4/+7). */
void RichReboundN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit OAM entries for live stones (low pool 0..63) and register the grey
 * palette row if anything is emitted this frame. */
void RichReboundN_Draw(void);

/* Upload this frame's dynamic line tiles.  No-op when nothing was drawn
 * (upload only while active).  Caller must keep the mode-20 gate. */
void RichReboundN_Upload(void);

/* Number of live stones (step 1 or step 2 tail).  Pending spawns excluded. */
int RichReboundN_Count(void);

/* Dispatch-symmetry hook for the pre-guard attempt path; intentionally does
 * nothing (see header comment).  Safe to call for every PLW7 attempt. */
void RichReboundN_OnAttempt(void);

#endif /* RICHTER_PORT */
#endif /* RICH_REBOUND_NORMAL_H */
