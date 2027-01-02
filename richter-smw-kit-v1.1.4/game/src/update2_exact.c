/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* update2_exact.c - T06: exact step-2 updateWhip shell.
 * Engine source: hud-demo/runtime/engine.js (see update2_exact.h header).
 * Integer-only; no libm, no allocation, no I/O, no SMW globals.
 * See UPDATE2_TESTS.md for quantization/wiring. Orchestrator is sole tester.
 */
#include "update2_exact.h"

/* Arithmetic-shift assumption (EXACT_PORT_SPEC.md S1.1): every `>>` below
 * (midpoint Q16 halves and the px floors) is an arithmetic shift on gcc,
 * clang and tcc. C99 leaves negative right-shift implementation-defined but
 * all target toolchains floor; no other rewrite is needed. */
int u2_update(u2_whip *w, const u2_player_snap *snap,
              u2_seg_step_fn seg_step, void *rng)
{
  int32_t pose, poseTimer;
  int i;

  /* Engine L2262: if (!w || !w.active) return; -> DEAD, state untouched.
   * (The caller normally gates this, but the TU is defensive.) */
  if (w == 0 || w->active == 0) return U2_DEAD;
  if (snap == 0) return U2_DEAD;

  /* Engine L2326: const step1 = p.unk46 === 2 || w.step === 1.
   * STEP1 DEFERRAL (S1.4 / brandish-agent contract): return BEFORE the
   * tick++/unkA6-- head, the loop, the midpoints and the life tail. The
   * brandish agent owns the whole tick in this mode, including tick++ and
   * the life clamp, so this TU must not touch any field here. Returning
   * later (e.g. after the head) would double-apply tick++. */
  if (snap->unk46 == 2 || w->step == 1) return U2_STEP1;

  /* Defensive: only the step-2 path needs the T05 callback. Checked AFTER
   * the deferral gate so a step-1 tick never reports DEAD just because the
   * caller (correctly) supplied no seg-step function for it. */
  if (seg_step == 0) return U2_DEAD;

  /* Engine L2389-2391: whipPose = p.animStep|0; whipPoseTimer from the
   * anim step duration - animTime, else 0. Caller supplies both values. */
  pose      = snap->animStep;
  poseTimer = snap->poseTimer;

  /* Engine L2267 / L2268-2269: w.tick++; if (w.unkA6 > 0) w.unkA6--;
   * Exactly once per (non-deferred) tick, including the unk46==0 exit
   * row (engine does not gate the head on unk46). */
  w->tick++;
  if (w->unkA6 > 0) w->unkA6--;

  /* Engine L2392-2437: one pass over all 15 segment slots.
   *   !step1 && i<=7 (L2394-2398) -> whipSegStep2 with
   *       aimFx = Math.round(aimX*65536), aimFy likewise. In step 2
   *       aimX/Y == hand.x/y (L2327; only the step-1 block edits them),
   *       and the hand is integer px from the tables (L2026-2034), so
   *       the round is an identity: the caller's handFx/handFy are exact.
   *   i>7 (L2426-2437) -> midpoint overlay. */
  for (i = 0; i < U2_SEGMENTS; i++) {
    if (i < U2_CHAIN_POINTS) {
      seg_step(w, i,
               snap->handFx, snap->handFy,
               pose, poseTimer, snap->facing, rng);
    } else {
      /* pl_whip.c:415-421 midpoint overlay, engine L2427-2437.
       * a = segs[i-8], b = segs[i-7] (L2428-2429); the authoritative
       * position is the Q16 arithmetic-shift average (L2432-2433):
       *   s.fx = (a.fx + b.fx) >> 1;  s.fy = (a.fy + b.fy) >> 1;
       * The engine's float s.x/s.y = (a.x+b.x)/2 (L2430-2431) are DRAW-ONLY
       * (midpoints are recomputed from segs 0..7 every tick and hits skip
       * i>7 at L2467). This TU stores integer px, so s.x/y = fx/fy >> 16
       * (the floored draw px), within 1px of the engine float average;
       * no physics line re-reads it. */
      u2_seg *a = &w->segs[i - 8];
      u2_seg *b = &w->segs[i - 7];
      u2_seg *s = &w->segs[i];
      s->fx  = (a->fx + b->fx) >> 1;  /* L2432: arithmetic floor */
      s->fy  = (a->fy + b->fy) >> 1;  /* L2433 */
      s->x   = s->fx >> 16;           /* floored draw-px (L2430) */
      s->y   = s->fy >> 16;           /* floored draw-px (L2431) */
      s->pfx = s->fx;                 /* L2434 */
      s->pfy = s->fy;
      s->vx  = 0;                     /* L2435 */
      s->vy  = 0;                     /* L2436 */
      /* px/py/unk8C/hit are NOT written for midpoints by the engine. */
    }
    /* Hit tests (L2463-2486, `if (i > 7) continue;` L2467) and the step-1
     * chain pass (L2440-2462) are OUT (T07 / brandish agent). Step-2 owns
     * its radius clamp inside the T05 seg-step function (L2244-2251). */
  }

  /* Engine L2488-2500: destruction. Order is load-bearing: the unk46==0
   * exit row receives exactly ONE final physics pass above, THEN dies
   * here (no retract tail). Never pre-check life before stepping, never
   * add a timeout/bridge kill, never step past this engine final pass. */
  if (snap->unk46 == 0) {           /* L2491-2493 */
    w->active = 0;
    return U2_DEAD;                 /* caller: world.whip = null */
  }
  if (snap->unk46 == 2) {           /* L2494-2495: hold, clamp >= 1.
                                     * UNREACHABLE via this entry (the
                                     * deferral gate returned U2_STEP1);
                                     * kept only for transcription
                                     * completeness - S1.4. */
    if (w->life < 1) w->life = 1;
  } else {                          /* L2496-2499 */
    w->life--;
    if (w->life <= 0) {
      w->active = 0;
      return U2_DEAD;               /* caller: world.whip = null */
    }
  }
  return U2_ALIVE;
}
