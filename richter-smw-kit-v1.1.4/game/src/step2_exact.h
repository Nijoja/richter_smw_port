/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* step2_exact.h - T05.  ONE exact whip segment step, Q16 integer only.
 *
 * Source of truth: hud-demo/runtime/engine.js
 *   whipSegStep2 L2200-2254; whipRcos/Rsin L2255-2257 ->
 *   HolyCrossRcos/Rsin L9196-9197; ratan2F (live) L8060-8074;
 *   whipRand L551 (world.aguneaRng.next()); createPsxRng L1301-1310;
 *   WHIP_VEL L505 (hud-demo/data/whip.json whipVel L62-91).
 * The brief cites out/session19/runtime/engine.js; that path is absent from
 * this tree, so the byte-identical whip ranges of the hud-demo copy are used
 * (see INDEX.md / richter_whip_exact.h for the same provenance note).
 *
 * Scope IN  : one call = one segment advance for pose 0..6 (engine L2200-2254).
 * Scope OUT : the i-loop, midpoints (L2427-2437), hits (L2463-2486), life
 *             (L2488-2500), aim/step-1 physics (L2326-2425), flame writes.
 *             The caller owns those; this TU never loops or allocates.
 *
 * No Taylor, no isqrt, no Math.cos/sin, no libm.  Trig / RNG are supplied as
 * callbacks wired by the orchestrator to T02 / T01 respectively; there is NO
 * private RNG stream (the banned "default-1" stream of whip_sim R3).
 */
#ifndef STEP2_EXACT_H
#define STEP2_EXACT_H

#include <stdint.h>

/* ---- constants, verbatim from engine.js (value = engine literal) -------- */
#define STEP2_FIX             65536     /* L2201 const FIX */
#define STEP2_GRAVITY_Q16     0x0A00    /* L2237 literal (2560) */
#define STEP2_GRAVITY_LIM_Q16 (8 * STEP2_FIX) /* L2237 vy < 8*FIX */
#define STEP2_UNK8C_INIT      0x500     /* L2244 fallback, L876/L882 spawn */
#define STEP2_UNK8C_POSE4     0x3C0     /* L2213 */
#define STEP2_UNK8C_POSE1     0x600     /* L2225 */
#define STEP2_UNK8C_POSE6     0x600     /* L2215 (pose 6 tip) */
#define STEP2_UNK8C_POSE5_INC 0xC0      /* L2214 */
#define STEP2_POSE4_VX_Q16    (-8 * STEP2_FIX) /* L2230 -8*FIX = -524288 */
#define STEP2_WHIP_VEL_N     7         /* L2227 WHIP_VEL.length (whip.json) */

/* ---- segment state touched by the step (engine segment object, L869-877) - */
typedef struct {
  int32_t fx, fy;      /* Q16 position (L2203/2206/2252) */
  int32_t pfx, pfy;    /* Q16 previous-tick start (L2204/2212) */
  int32_t vx, vy;      /* Q16 velocity (L2205/2234/2237) */
  int32_t x, y;        /* integer px = fx>>16 / fy>>16 (L2206/2253) */
  uint16_t unk8C;      /* routing radius (L2213-2215/2225/2244) */
} Step2Seg;

/* ---- external functions (wired by orchestrator; no private copies) ------ */
/* whipRand, engine L551: world.aguneaRng.next() -> T01 PsxRng next(),
 * returns (state>>>16)&0x7FFF.  rngCtx is the T01 stream object. */
typedef uint32_t (*Step2RandFn)(void *rngCtx);
/* HolyCrossRcos/Rsin, engine L9196-9197, via T02's 4096-entry GTE tables
 * (angle is wrapped mod 0x1000; a may be negative). */
typedef int32_t (*Step2TrigFn)(int32_t angle);
/* ratan2F live definition, engine L8060-8074 -> T02's ratan2. */
typedef int32_t (*Step2Ratan2Fn)(int32_t y, int32_t x);

/* Per-call context.  whipRandDraws is incremented ONCE immediately before
 * each rand() call, and never elsewhere, so a caller can prove:
 * pose 0/1 -> exactly 1 draw per seg (i>0); poses 2-6 -> 0 draws;
 * i == 0 -> 0 draws for every pose.  Reset it to 0 before a measured call. */
typedef struct {
  void            *rngCtx;
  Step2RandFn      rand;
  Step2TrigFn      rcos;
  Step2TrigFn      rsin;
  Step2Ratan2Fn    ratan2;
  uint32_t         whipRandDraws;
} Step2Ctx;

/* Advance one segment.  s must be non-NULL.  anchor is &previous segment
 * (already updated this tick, engine L2240); for i==0 pass NULL (unused).
 * aimFx/aimFy are Q16 and are snapped only for i==0 (L2203). */
void Step2_SegStep(Step2Ctx *ctx, Step2Seg *s, const Step2Seg *anchor,
                   int32_t i, int32_t aimFx, int32_t aimFy,
                   int32_t pose, int32_t poseTimer, int32_t facing);

#endif /* STEP2_EXACT_H */
