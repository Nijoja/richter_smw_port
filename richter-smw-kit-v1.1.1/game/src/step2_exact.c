/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* step2_exact.c - T05.  Exact Q16 transliteration of ONE whip segment step.
 *
 * Every statement below cites engine.js (hud-demo/runtime/engine.js).
 * Pure integer arithmetic: no Taylor, no isqrt, no Math.cos/sin, no libm.
 * RNG / trig enter only through Step2Ctx (T01 / T02); no private stream.
 */
#include "step2_exact.h"

/* WHIP_VEL (engine L505 <- whip.json whipVel L62-91), pre-scaled by FIX.
 * L2228-2229 = Math.round(v[i]*FIX); each product is an exact integer,
 * including 2.5*65536 = 163840, so this table IS that round.
 * Entries 0/1 are never read by the step (pose 0/1 take the RNG branch)
 * but are kept so the table matches WHIP_VEL verbatim. */
static const int32_t kStep2WhipVelQ16[STEP2_WHIP_VEL_N][2] = {
  {   262144,  131072 }, /* [4, 2]    (whip.json L63-69) */
  {   262144, -163840 }, /* [4, -2.5] (whip.json L69) */
  {  1048576,       0 }, /* [16, 0] */
  {  1048576,       0 }, /* [16, 0] */
  { -1310720,       0 }, /* [-20, 0] */
  { -2097152,       0 }, /* [-32, 0] */
  { -3407872,       0 }  /* [-52, 0] */
};

/* JS `x | 0` / `x >> n` coerce the (double) operand to int32 first:
 * ToInt32 = modulo 2^32, interpreted as signed.  C's int64 products below
 * are exact (JS doubles are exact for magnitudes < 2^53), so lowering the
 * low 32 bits reproduces the engine bit-for-bit even when an intermediate
 * product exceeds 2^31 (e.g. ddx*(ddx>>16) for a far-away anchor).
 * A plain int64>>16 would NOT: JS wraps before shifting. */
static int32_t step2_to_i32(int64_t v)
{
  uint32_t u = (uint32_t)(uint64_t)v; /* low 32 bits, mod 2^32 */
  if (u & 0x80000000u) return (int32_t)((uint64_t)u - 0x100000000ULL);
  return (int32_t)u;
}

/* ToInt32(v) >> n with an arithmetic (sign-preserving) shift, written with
 * only unsigned operations so the result is fully defined in C. */
static int32_t step2_shr(int64_t v, unsigned n)
{
  uint32_t u = (uint32_t)(uint64_t)v;
  if (n == 0u) return step2_to_i32(u);
  if (u & 0x80000000u) u = (u >> n) | (0xFFFFFFFFu << (32u - n));
  else u >>= n;
  return step2_to_i32(u);
}

void Step2_SegStep(Step2Ctx *ctx, Step2Seg *s, const Step2Seg *anchor,
                   int32_t i, int32_t aimFx, int32_t aimFy,
                   int32_t pose, int32_t poseTimer, int32_t facing)
{
  int32_t startFx, startFy, dfx, dfy, vx, vy, fx, fy;
  int32_t anchorFx, anchorFy, ddx, ddy, rad, ang, lhs, rhs, idx;
  int32_t rcosA, rsinA;
  uint32_t rdraw;

  /* L2201 FIX is folded into the table and the literal constants. */
  (void)STEP2_FIX;

  if (i == 0) { /* L2202-2208: seg 0 snaps to the aim, zeroes velocity. */
    s->fx  = step2_to_i32(aimFx);  /* aimFx|0, L2203 */
    s->fy  = step2_to_i32(aimFy);  /* aimFy|0, L2203 */
    s->pfx = s->fx;                /* L2204 */
    s->pfy = s->fy;                /* L2204 */
    s->vx  = 0;                    /* L2205 */
    s->vy  = 0;                    /* L2205 */
    s->x   = step2_shr(s->fx, 16); /* fx>>16, L2206 (arithmetic/floor) */
    s->y   = step2_shr(s->fy, 16); /* L2206 */
    return;                        /* no RNG draw, no trig (L2202-2208) */
  }

  /* L2209-2212: previous-start deltas, then latch the current start. */
  startFx = s->fx;                              /* startFx = s.fx|0, L2209 */
  startFy = s->fy;                              /* L2209 */
  dfx = step2_to_i32((int64_t)startFx - s->pfx); /* L2210 */
  dfy = step2_to_i32((int64_t)startFy - s->pfy); /* L2211 */
  s->pfx = startFx;                             /* L2212 */
  s->pfy = startFy;                             /* L2212 */

  /* L2213-2215: routing radius by pose (mutually exclusive poses). */
  if (pose == 4) s->unk8C = (uint16_t)STEP2_UNK8C_POSE4; /* L2213 0x3C0 */
  if (pose == 5) /* L2214: (unk8C || 0x500) + 0xC0 */
    s->unk8C = (uint16_t)((s->unk8C ? s->unk8C : STEP2_UNK8C_INIT)
                          + STEP2_UNK8C_POSE5_INC);
  /* L2215: 0x10-poseTimer is a JS number compared with integer i. */
  if (pose == 6 && i == (0x10 - poseTimer))
    s->unk8C = (uint16_t)STEP2_UNK8C_POSE6; /* L2215 0x600 */

  /* L2216-2231: per-pose velocity.  Exactly one whipRand draw for pose 0
   * or 1; zero draws for poses 2..6. */
  vx = 0;
  vy = 0;
  if (pose == 0) { /* L2217-2220 */
    int32_t a;
    ctx->whipRandDraws++;           /* counter proof: 1 draw */
    rdraw = ctx->rand(ctx->rngCtx); /* whipRand(world), L551/L2218 */
    a = (int32_t)(rdraw & 0x3FFu) - 0x200; /* &0x3FF then -0x200, L2218 */
    vx = step2_shr((int64_t)ctx->rcos(a) * 0x800, 4); /* L2219 */
    vy = step2_to_i32(-(int64_t)step2_shr((int64_t)ctx->rsin(a) * 0x800, 4)); /* L2220 */
  } else if (pose == 1) { /* L2221-2225 */
    int32_t a;
    ctx->whipRandDraws++;           /* counter proof: 1 draw */
    rdraw = ctx->rand(ctx->rngCtx); /* L2222 */
    a = (int32_t)(rdraw & 0x3FFu) - 0x400; /* &0x3FF then -0x400, L2222 */
    vx = step2_shr((int64_t)ctx->rcos(a) * 0x800, 4); /* L2223 */
    vy = step2_to_i32(-(int64_t)step2_shr((int64_t)ctx->rsin(a) * 0x800, 3)); /* L2224: >>3 */
    s->unk8C = (uint16_t)STEP2_UNK8C_POSE1; /* L2225 0x600 */
  } else { /* L2226-2231 */
    idx = pose;
    if (idx > STEP2_WHIP_VEL_N - 1) idx = STEP2_WHIP_VEL_N - 1; /* Math.min, L2227 */
    if (idx < 0) idx = 0; /* engine has no lower clamp; animStep >= 0 */
    vx = kStep2WhipVelQ16[idx][0]; /* Math.round(v[0]*FIX), L2228 */
    vy = kStep2WhipVelQ16[idx][1]; /* Math.round(v[1]*FIX), L2229 */
    if (pose == 4 && poseTimer == 1)
      vx = (int32_t)STEP2_POSE4_VX_Q16; /* L2230 -8*FIX */
  }

  /* L2232: facing flip (only vx). */
  if (facing > 0) vx = step2_to_i32(-(int64_t)vx);

  /* L2233: (vx/2)|0, (vy/2)|0 -- C integer / truncates toward zero,
   * which is exactly JS `|0` on a half-integer double. */
  vx = step2_to_i32(vx / 2);
  vy = step2_to_i32(vy / 2);
  s->vx = vx; /* L2234 */
  s->vy = vy; /* L2234 */

  /* L2235-2236: s.fx + ((dfx*3/4)|0), same for y.  s64 intermediate is
   * exact; step2_to_i32 reproduces the JS |0 coercion. */
  fx = step2_to_i32((int64_t)s->fx + step2_to_i32(((int64_t)dfx * 3) / 4));
  fy = step2_to_i32((int64_t)s->fy + step2_to_i32(((int64_t)dfy * 3) / 4));

  /* L2237: `if (vy < 8*FIX || vy < 0)` (second clause subsumed by first).
   * The gravity add is written back to s.vy a SECOND time. */
  if (vy < STEP2_GRAVITY_LIM_Q16 || vy < 0) {
    vy = step2_to_i32((int64_t)vy + STEP2_GRAVITY_Q16);
    s->vy = vy;
  }

  fx = step2_to_i32((int64_t)fx + vx); /* L2238 */
  fy = step2_to_i32((int64_t)fy + vy); /* L2239 */

  /* L2240-2243: anchor is the previous segment, already updated this
   * tick by the caller (so the outer loop must run i ascending). */
  anchorFx = anchor->fx; /* |0, L2240 */
  anchorFy = anchor->fy; /* L2241 */
  ddx = step2_to_i32((int64_t)fx - anchorFx); /* L2242 */
  ddy = step2_to_i32((int64_t)fy - anchorFy); /* L2243 */

  /* L2244-2251: radius clamp.
   *   lhs = (rad*rad)>>16
   *   rhs = ((ddy*(ddy>>16))>>16) + ((ddx*(ddx>>16))>>16)
   * All shifts use the JS semantics (ToInt32 first) -- see step2_shr.
   * NO sqrt / isqrt / normalisation is used. */
  rad = s->unk8C ? (int32_t)s->unk8C : STEP2_UNK8C_INIT; /* L2244 */
  lhs = step2_shr((int64_t)rad * (int64_t)rad, 16);      /* L2245 */
  rhs = step2_to_i32((int64_t)step2_shr((int64_t)ddy * (int64_t)step2_shr(ddy, 16), 16)
                   + (int64_t)step2_shr((int64_t)ddx * (int64_t)step2_shr(ddx, 16), 16));
                                                          /* L2246 */
  if (lhs < rhs) { /* L2247 */
    ang = ctx->ratan2(step2_to_i32(-(int64_t)ddy), ddx); /* ratan2F(-ddy,ddx), L2248 */
    rcosA = ctx->rcos(ang);                              /* whipRcos, L2256 */
    rsinA = ctx->rsin(ang);                              /* whipRsin, L2257 */
    fx = step2_to_i32((int64_t)anchorFx + step2_shr((int64_t)rcosA * (int64_t)rad, 4)); /* L2249 */
    fy = step2_to_i32((int64_t)anchorFy - step2_shr((int64_t)rsinA * (int64_t)rad, 4)); /* L2250 */
  }

  s->fx = fx;                /* L2252 */
  s->fy = fy;                /* L2252 */
  s->x  = step2_shr(fx, 16); /* fx>>16, L2253 */
  s->y  = step2_shr(fy, 16); /* L2253 */
}
