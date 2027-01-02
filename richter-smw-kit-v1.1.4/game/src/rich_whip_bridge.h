/* rich_whip_bridge.h - M3 whip/brandish bridge to exact harness TUs.
 *
 * One rope, one live flag.  Called from richter_step.c after rich_fsm_step()
 * and before publish/hitbox/trace.  This TU contains only adaptors and
 * state; all segment physics is in the copied harness TUs (spawn_exact,
 * step2_exact, update2_exact, step1_exact, aim_exact, arm_exact,
 * rng_exact, gte_exact) which are byte-identical to
 * port/gen/exact_tasks/harness/.  No SMW globals are read/written here
 * except through the pointers passed to rich_whip_bridge_tick().
 *
 * Engine anchors (hud-demo/runtime/engine.js, byte-identical whip ranges
 * to session19 per exact_tasks/INDEX.md):
 *   spawn   T04 createWhip L861-886 + handAnchor L2026-2034
 *   step2   T05 whipSegStep2 + T06 updateWhip shell L2260-2500
 *   step1   T09 step-1 float block L2323-2462
 *   arm     T10 updateBrandishArm L2622-2644
 *   aim     T08 brandishAimFromInput L2598-2620
 *
 * Type conversions (Q16 <-> double):
 *   player x/y double = (double)out->x_q16 / 65536.0 (and y likewise).
 *   Step1 double x/y are (double)fx / 65536.0 on entry sync and
 *     fx = Step1_RoundQ16(x) thereafter (T09 F).
 *   u2/Step2 Q16 velocities are copied between views only at spawn/entry
 *     (spawn is all zero; entry zeroes velocities per L2935).
 *
 * Step deferral hand-off T06 -> T09 (brandish-agent contract S1.4):
 *   step1 iff (out->unk46 == 2 || rope.step == 1) (engine L2326).
 *   u2_update returns U2_STEP1 WITHOUT touching state on such ticks; the
 *   bridge then runs the full step-1 tick (head + velocity + chain + life)
 *   so tick++/unkA6-- happen exactly once per tick, never twice, never
 *   skipped (update2_exact.h design note).
 */
#ifndef RICH_WHIP_BRIDGE_H
#define RICH_WHIP_BRIDGE_H

#include <stdint.h>
#include "richter_fsm.h"

/* Reset bridge state (live=0, arm inactive, PSX RNG reseeded to 1).
 * Called from rich_step_reset(). */
void rich_whip_bridge_reset(void);

/* Advance the rope by one gated tick.  Must be called after
 * rich_fsm_step() and before rich_step_publish()/hitbox/trace, with the
 * post-step outputs.  out/fsm/fin are the live s_out/s_fsm/fin objects
 * from richter_step.c.  Spawns iff out->spawn_whip && !live (T11 one-rope
 * rule; the FSM already applied the three engine spawn guards); the
 * spawn tick does NOT step the rope (T11: ground entries advance after
 * create, air does not; 28-tick anim yields 27 ground update rows).
 * Otherwise, while live, steps once per tick (step2 or step1 by
 * unk46/step) and updates the arm after the rope (T10).  Kills only via
 * the engine life rule inside the update (T06 tail / step-1 life block):
 * unk46==0 kills after the final pass, unk46==2 clamps life >= 1, else
 * life-- / dead<=0 kills.  No bridge timeout kill. */
void rich_whip_bridge_tick(const RichFsmOut *out,
                           const RichFsm *fsm,
                           const RichFsmInput *fin);

/* Rope segments for draw and trace.  fx/fy are Q16 int32 (engine fx/fy,
 * L871/L2252); segs 8..14 are the midpoint overlays ((a.fx+b.fx)>>1,
 * L2432-2433).  When not live, fx/fy are zeroed and return value is 0.
 * step/aim are the rope step (2 or 1) and step-1 aim.  arm_frame is the
 * current brandish arm animCurFrame (1..27) or 0 when no arm is active.
 * Any of fx/fy/step/aim/arm_frame may be NULL.  Returns 1 when live. */
int rich_step_whip_segs(int32_t fx[15], int32_t fy[15],
                        int32_t *step, int32_t *aim, int32_t *arm_frame);

/* Arm pose for the render seam (T10 pivot + trim are in rich_whip_emit).
 * x_q16/y_q16 are the verbatim player Q16 (engine L2634); facing is the
 * raw +1/-1 (engine L2633).  Returns 1 when the arm is active, else 0.
 * frame is the same animCurFrame as above (1..27 or 0).  Any output may
 * be NULL. */
int rich_step_whip_arm(int32_t *x_q16, int32_t *y_q16,
                       int32_t *facing, int32_t *frame);

/* Player origin used for this tick's rope/arm Q16 coords. The draw maps
 * segment (fx - origin) into the SAME screen origin as the body sprite, so
 * rope/arm cannot drift from the drawn hand during falls/scroll. */
void rich_whip_bridge_origin(int32_t *x_q16, int32_t *y_q16);

#endif /* RICH_WHIP_BRIDGE_H */
