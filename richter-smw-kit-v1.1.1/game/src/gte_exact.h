/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* T02 - byte-identical GTE trig translation unit (Wave 1).
 *
 * Public API for the exact US libgte rsin/rcos + ratan2 path used by the
 * whip step-2 projection.  Every returned number comes from the generated
 * tables in gte_exact_tables.h; there is no Math.cos/Math.sin/Math.atan,
 * no Taylor series and no libm call anywhere in this TU.
 *
 * Engine anchors (hud-demo/runtime/engine.js):
 *   L2255-2257  whipRcos / whipRsin -> HolyCrossRcos / HolyCrossRsin
 *   L9189-9195  HolyCrossWrapAngle (rot360 = 4096 = HolyCrossROT(360))
 *   L9196-9197  HolyCrossRcos / HolyCrossRsin table lookup
 *   L9163-9188  table provenance (gte_trig.json, round-to-nearest, 4096=1.0)
 *   L8044-8053  RV_RATAN_DIFF_HEX -> RV_RATAN_TBL (1025 entries)
 *   L8060-8074  LIVE ratan2F (L1318-1324 is dead code, rejected)
 */
#ifndef GTE_EXACT_H
#define GTE_EXACT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Table cardinalities (same as the generated header). */
#define GTE_TRIG_COUNT  4096 /* engine L9177: gt.cos.length === 0x1000 */
#define GTE_RATAN_COUNT 1025 /* L8046-8052: t[0] + 1024 expansions */

/* HolyCrossRcos(a) = COS[HolyCrossWrapAngle(a)].
 * engine L2256 -> L9196.  Equivalent to COS[a & 0xFFF] for every int32 a;
 * the full wrap (L9189-9195) is applied verbatim in gte_exact.c. */
int32_t Gte_Rcos(int32_t a);

/* HolyCrossRsin(a) = SIN[HolyCrossWrapAngle(a)].
 * engine L2257 -> L9197.  Equivalent to SIN[a & 0xFFF] for every int32 a. */
int32_t Gte_Rsin(int32_t a);

/* LIVE ratan2F(y, x), engine L8060-8074, in 0x1000 units.
 * dx = |y|, dy = |x|; (dx*1024)/dy or (dy*1024)/dx is an exact s64
 * division (== Math.trunc for non-negative operands); sign fixups at
 * L8072-8073; (0,0) -> 0 at L8063.  The dead L1318-1324 twin and its
 * AGUNEA_ATAN table are NOT used, but were verified diff 0 against the
 * live table at authoring time. */
int32_t Gte_Ratan2(int32_t y, int32_t x);

/* Compatibility aliases (macros only - no duplicate link symbols). */
#define GteExact_Rcos   Gte_Rcos
#define GteExact_Rsin   Gte_Rsin
#define GteExact_Ratan2 Gte_Ratan2
#define gte_rcos        Gte_Rcos
#define gte_rsin        Gte_Rsin
#define gte_ratan2      Gte_Ratan2

#ifdef __cplusplus
}
#endif

#endif /* GTE_EXACT_H */
