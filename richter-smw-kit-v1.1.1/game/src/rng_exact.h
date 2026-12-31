/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* rng_exact.h - T01 (Wave 1) RNG exact TU: the TWO engine PRNG cores only.
 *
 * Source of truth (file:line citations):
 *   hud-demo/runtime/engine.js
 *     L551       whipRand(world) -> world.aguneaRng.next() else
 *                Math.floor(Math.random()*0x8000)   [fallback unreachable]
 *     L1301-1310 createPsxRng(seed = 1): state=seed>>>0 (L1303);
 *                seed(value){state=value>>>0} (L1304);
 *                next(){ state=(imul(state,0x41C64E6D)+0x3039)>>>0 (L1306);
 *                        return (state>>>16)&0x7FFF (L1307) }
 *                (identical duplicate at L8029-8038)
 *     L1277/L1288 createWorld(aguneaSeed=1) -> aguneaRng=createPsxRng(aguneaSeed)
 *     L6384      full reset reseeds the world stream with seed(1)
 *   port/trace/trace-gate.cjs
 *     L38        rngState = 0x9e3779b9 (module default)
 *     L39        seedRandom(n): rngState = (n >>> 0) || 0x9e3779b9
 *     L40-45     Math.random(): xorshift32 <<13 / >>>17 / <<5, return
 *                rngState / 4294967296
 *     L135       runScenario: seedRandom(sc.seed || 1)  [default seed 1]
 *   port/gen/whip_exact_physics/RNG.md S1-S5 - RNG discipline / draw order.
 *   port/gen/whip_exact_physics/REJECTED.md R3 - private default-1 stream
 *   rejected: the ONE world stream must be caller-owned and shared.
 *   port/gen/whip_exact_parity/PARITY_HARNESS_SPEC.md S4 L75-78 - harness
 *   naming contract (MathRandom() / PsxRng) and consumption order.
 *
 * The tasking cites out/session19/runtime/engine.js; that path is absent in
 * this tree. hud-demo/runtime/engine.js is the copy in hand and its anchors
 * coincide with the cited lines (see whip_exact_physics/richter_whip_exact.h
 * header and exact_tasks/INDEX.md S0). All constants below are copied from
 * the lines named above; no value is tuned or approximated.
 *
 * BOUNDARY (T01 scope, brief T01 L4):
 *   IN  - the two PRNG cores, their seed APIs, and per-stream draw counters.
 *   OUT - flame spawns, SGrunt bucket, whipRand call sites, and ALL global
 *         draw ordering. Callers own every call (RNG.md S4/S5, PARITY S4).
 *   No float RNG: both cores are integer-only (uint32_t) with C unsigned
 *   wrap. MathRandom() divides the integer state by 2^32 exactly; it is a
 *   presentation projection of trace-gate's Math.random(), not a float RNG.
 */
#ifndef RNG_EXACT_H
#define RNG_EXACT_H

#include <stdint.h>

/* Engine-verbatim constants (each cites its source line). */
#define RNG_EXACT_DEFAULT_SEED      1u          /* engine L1301 seed=1; trace-gate L135 seed||1 */
#define RNG_EXACT_MR_ZERO_FALLBACK  0x9E3779B9u  /* trace-gate L39: (n>>>0)||0x9e3779b9 */
#define RNG_EXACT_MR_SHIFT1         13           /* trace-gate L41: rngState<<13 */
#define RNG_EXACT_MR_SHIFT2         17           /* trace-gate L42: rngState>>>17 (logical) */
#define RNG_EXACT_MR_SHIFT3         5            /* trace-gate L43: rngState<<5 */
#define RNG_EXACT_MR_DENOM          4294967296.0 /* trace-gate L44: /4294967296 */
#define RNG_EXACT_PSX_MUL           0x41C64E6Du  /* engine L1306: Math.imul(...,0x41C64E6D) */
#define RNG_EXACT_PSX_ADD           0x3039u      /* engine L1306 */
#define RNG_EXACT_PSX_OUT_SHIFT     16           /* engine L1307: state>>>16 */
#define RNG_EXACT_PSX_OUT_MASK      0x7FFFu      /* engine L1307: &0x7FFF */

/* trace-gate.cjs L38-45 xorshift32 stream that replaces Math.random.
 * `state` = rngState (L38). `draws` is a T01 harness diagnostic only: it is
 * not a game-world value and never affects the sequence. */
typedef struct {
  uint32_t state;
  uint64_t draws;
} MathRandomState;

/* engine.js L1301-1310 createPsxRng() object (world.aguneaRng, L1288).
 * `state` = .state (L1303). `draws` is a T01 harness diagnostic only. */
typedef struct {
  uint32_t state;
  uint64_t draws;
} PsxRng;

/* ---- MathRandom stream (trace-gate.cjs L38-45) ---- */

/* Equivalent of seedRandom(1) at runScenario (L135): state=1, draws=0. */
void MathRandom_Init(MathRandomState *s);

/* Equivalent of seedRandom(n) (L39): state=(n>>>0)||0x9e3779b9; draws=0.
 * In C the uint32_t parameter already is n>>>0. Seeding starts a NEW stream
 * epoch and resets the harness draw counter to zero. */
void MathRandom_Seed(MathRandomState *s, uint32_t seed);

/* One exact xorshift32 advance; returns the raw uint32 state (the integer
 * output used by quantized acceptance). L41-43. draws += 1. */
uint32_t MathRandom_NextU32(MathRandomState *s);

/* Equivalence of Math.random() (L40-45): consumes exactly one advance and
 * returns state/2^32 as a double. The division by a power of two is exact
 * in IEEE-754 double (<=32 significand bits); it is not an approximation. */
double MathRandom(MathRandomState *s);

uint64_t MathRandom_DrawCount(const MathRandomState *s);

/* ---- PsxRng stream (engine.js L1301-1310) ---- */

/* createPsxRng() default seed 1 (L1301, via createWorld L1288). */
void PsxRng_Init(PsxRng *r);

/* createPsxRng(seed) / .seed(value) (L1301, L1303-1304): state=seed>>>0,
 * draws=0. C uint32_t parameter already is seed>>>0. */
void PsxRng_Seed(PsxRng *r, uint32_t seed);

/* createPsxRng().next() (L1305-1308): LCG step then 15-bit output.
 * draws += 1. C uint32_t multiply/add wraps mod 2^32 exactly as
 * Math.imul + >>>0 do in the engine. */
uint32_t PsxRng_Next(PsxRng *r);

uint64_t PsxRng_DrawCount(const PsxRng *r);

/* Pure self-check (no I/O): pins the first 10 outputs of both streams from
 * seed 1, the +1/call counters, seed reset, zero-seed fallback and the
 * MathRandom() double projection. Returns 1 on success, 0 on any mismatch.
 * The orchestrator may ignore this and print/hash its own values. */
int RngExact_VerifyFirst10(void);

#endif /* RNG_EXACT_H */
