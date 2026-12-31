/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* T02 - byte-identical GTE trig translation unit (Wave 1).
 * Pure integer / table lookup implementation.  No libm, no Taylor. */
#include "gte_exact.h"
#include "gte_exact_tables.h"

/* rot360 = HolyCrossROT(360) = 4096 (engine L9190, cite L9126). */
#define GTE_ROT360 4096

/* HolyCrossWrapAngle, engine L9189-9195.
 * C `%` and JS `%` both take the sign of the dividend, so this is the
 * exact verbatim wrap.  For int32 inputs the result equals `a & 0xFFF`
 * (mod 2^12 in two's complement) - the brief's mask formulation - but
 * the wrap is kept literal so the engine line maps 1:1. */
static int32_t gte_wrap(int32_t a)
{
  if (a <= -GTE_ROT360 || a >= GTE_ROT360) a = a % GTE_ROT360;
  if (a < 0) a += GTE_ROT360;
  if (a == GTE_ROT360) a = 0;
  return a;
}

int32_t Gte_Rcos(int32_t a)
{
  /* whipRcos -> HolyCrossRcos, engine L2256 -> L9196. */
  return (int32_t)GTE_EXACT_COS[gte_wrap(a)];
}

int32_t Gte_Rsin(int32_t a)
{
  /* whipRsin -> HolyCrossRsin, engine L2257 -> L9197. */
  return (int32_t)GTE_EXACT_SIN[gte_wrap(a)];
}

int32_t Gte_Ratan2(int32_t y, int32_t x)
{
  /* LIVE engine definition L8060-8074 (the L1318-1324 twin is dead via
   * JS hoisting).  Inputs are FIX integers; only ratio and sign matter
   * (engine L8054-8056).  The index is computed in s64, which equals
   * Math.trunc(dx*1024/dy) for non-negative dx/dy and cannot wrap the
   * way the dead twin's int32 `(a << 10)` would. */
  int64_t dx, dy;
  int32_t ret, lookup;
  int flag0, flag1;

  if (y == 0 && x == 0) return 0; /* L8063 */

  flag0 = (x < 0); /* decomp: flag0 = (dy < 0), engine L8061 */
  flag1 = (y < 0); /* decomp: flag1 = (dx < 0), engine L8061 */
  dx = flag1 ? -(int64_t)y : (int64_t)y; /* |y|, L8062 */
  dy = flag0 ? -(int64_t)x : (int64_t)x; /* |x|, L8062 */

  if (dx < dy) { /* L8065-8067 */
    lookup = (int32_t)((dx * 1024) / dy); /* 0..1023 */
    ret = (int32_t)GTE_EXACT_RATAN[lookup];
  } else { /* L8068-8070 */
    lookup = (int32_t)((dy * 1024) / dx); /* 0..1024 */
    ret = 0x400 - (int32_t)GTE_EXACT_RATAN[lookup];
  }

  if (flag0) ret = 0x800 - ret; /* L8072 */
  if (flag1) ret = -ret;        /* L8073 */
  return ret;
}
