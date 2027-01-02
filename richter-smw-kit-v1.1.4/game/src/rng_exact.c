/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* rng_exact.c - T01 (Wave 1) RNG exact TU. Integer-only; no allocation,
 * no I/O, no libc rand(), no engine globals. Every statement cites the
 * engine/trace line it transliterates. See rng_exact.h for full citations.
 */
#include "rng_exact.h"

/* First-10 pinned outputs from seed 1 (derived by hand; see RNG_TESTS.md).
 * MathRandom: raw uint32 xorshift32 states (trace-gate L41-43).
 * PsxRng:     (state>>>16)&0x7FFF (engine L1307). */
static const uint32_t kMathRandomFirst10[10] = {
  270369u, 67634689u, 2647435461u, 307599695u, 2398689233u,
  745495504u, 632435482u, 435756210u, 2005365029u, 2916098932u
};
static const uint32_t kPsxFirst10[10] = {
  16838u, 5758u, 10113u, 17515u, 31051u,
  5627u, 23010u, 7419u, 16212u, 4086u
};

/* -------------------------------------------------- Math.random stream */

void MathRandom_Init(MathRandomState *s)
{
  /* seedRandom(sc.seed || 1) at trace-gate L135 -> seed 1 by default. */
  MathRandom_Seed(s, RNG_EXACT_DEFAULT_SEED);
}

void MathRandom_Seed(MathRandomState *s, uint32_t seed)
{
  /* trace-gate L39: rngState = (n >>> 0) || 0x9e3779b9.
   * The C uint32_t parameter already represents n>>>0 exactly. */
  s->state = seed ? seed : RNG_EXACT_MR_ZERO_FALLBACK;
  /* T01 harness diagnostic: seeding starts a fresh stream epoch. */
  s->draws = 0u;
}

uint32_t MathRandom_NextU32(MathRandomState *s)
{
  uint32_t x = s->state;

  /* trace-gate L40-45, verbatim bit order:
   *   rngState ^= rngState << 13; rngState >>>= 0;   (L41)
   *   rngState ^= rngState >>> 17;                   (L42, logical shift)
   *   rngState ^= rngState << 5;  rngState >>>= 0;   (L43)
   * On uint32_t, `<<` wraps mod 2^32 and `>>` is logical, so C matches
   * JS >>> exactly; no int64 or float is involved. */
  x ^= x << RNG_EXACT_MR_SHIFT1;
  x ^= x >> RNG_EXACT_MR_SHIFT2;
  x ^= x << RNG_EXACT_MR_SHIFT3;

  s->state = x;
  s->draws += 1u;                 /* T01 counter: exactly 1 per advance */
  return x;
}

double MathRandom(MathRandomState *s)
{
  /* trace-gate L44: `return rngState / 4294967296;`. Consumes exactly one
   * advance. (double)uint32 / 2^32 is exact in IEEE-754 double. */
  return (double)MathRandom_NextU32(s) / RNG_EXACT_MR_DENOM;
}

uint64_t MathRandom_DrawCount(const MathRandomState *s)
{
  return s->draws;
}

/* ------------------------------------------------------- PSX LCG stream */

void PsxRng_Init(PsxRng *r)
{
  /* engine L1301 default seed 1; world.aguneaRng at L1288. */
  PsxRng_Seed(r, RNG_EXACT_DEFAULT_SEED);
}

void PsxRng_Seed(PsxRng *r, uint32_t seed)
{
  /* engine L1303 `state: seed >>> 0` and L1304 `seed(value){...>>>0}`. */
  r->state = seed;
  r->draws = 0u;                  /* T01 harness diagnostic reset */
}

uint32_t PsxRng_Next(PsxRng *r)
{
  /* engine L1306:
   *   state = (Math.imul(state, 0x41C64E6D) + 0x3039) >>> 0;
   * Math.imul returns the low 32 bits of the product; the +0x3039 and >>>0
   * are also mod 2^32. C uint32_t multiply+add is the same mod-2^32 ring. */
  r->state = r->state * RNG_EXACT_PSX_MUL + RNG_EXACT_PSX_ADD;

  /* engine L1307: return (state >>> 16) & 0x7FFF. `>>` on uint32_t is
   * logical, so it equals JS >>> here. */
  r->draws += 1u;                 /* T01 counter: exactly 1 per advance */
  return (r->state >> RNG_EXACT_PSX_OUT_SHIFT) & RNG_EXACT_PSX_OUT_MASK;
}

uint64_t PsxRng_DrawCount(const PsxRng *r)
{
  return r->draws;
}

/* ------------------------------------------------------------ self-test */

int RngExact_VerifyFirst10(void)
{
  MathRandomState m;
  PsxRng p;
  uint32_t i;

  MathRandom_Init(&m);
  PsxRng_Init(&p);
  if (MathRandom_DrawCount(&m) != 0u || PsxRng_DrawCount(&p) != 0u) return 0;
  if (m.state != RNG_EXACT_DEFAULT_SEED || p.state != RNG_EXACT_DEFAULT_SEED) return 0;

  for (i = 0u; i < 10u; ++i) {
    if (MathRandom_NextU32(&m) != kMathRandomFirst10[i]) return 0;
    if (PsxRng_Next(&p)          != kPsxFirst10[i])      return 0;
    /* exact 1 increment per call, checked after every draw */
    if (MathRandom_DrawCount(&m) != (uint64_t)i + 1u) return 0;
    if (PsxRng_DrawCount(&p)     != (uint64_t)i + 1u) return 0;
  }

  /* Math.random() projection (trace-gate L44): one draw, exact division. */
  {
    MathRandomState m2;
    double d;
    MathRandom_Init(&m2);
    d = MathRandom(&m2);
    if (MathRandom_DrawCount(&m2) != 1u) return 0;
    if (d != (double)kMathRandomFirst10[0] / RNG_EXACT_MR_DENOM) return 0;
  }

  /* seed API resets state and counter (Fresh epoch). trace-gate L39 also
   * maps explicit 0 to the 0x9e3779b9 module default. */
  MathRandom_Seed(&m, 7u);
  PsxRng_Seed(&p, 7u);
  if (m.state != 7u || p.state != 7u) return 0;
  if (MathRandom_DrawCount(&m) != 0u || PsxRng_DrawCount(&p) != 0u) return 0;
  MathRandom_Seed(&m, 0u);
  if (m.state != RNG_EXACT_MR_ZERO_FALLBACK) return 0;
  if (MathRandom_DrawCount(&m) != 0u) return 0;

  return 1;
}
