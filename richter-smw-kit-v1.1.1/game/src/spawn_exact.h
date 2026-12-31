/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* spawn_exact.h -- T04 exact TU: createWhip + handAnchor ONLY.
 *
 * Self-contained translation unit owned by T04. The orchestrator is the
 * sole builder/tester/integrator; this TU does no I/O, no allocation, no
 * SMW globals, no RNG draws.
 *
 * Engine source of truth: hud-demo/runtime/engine.js (the tasking cites
 * out/session19/runtime/engine.js, which does not exist in this tree; the
 * INDEX records the hud-demo whip ranges as verified identical to the
 * session19 copy, SHA-1 2B81D599...).  Anchors:
 *   createWhip  L861-886
 *   handAnchor  L2026-2034
 *   HAND_STAND / HAND_CROUCH constants  L501-502  (hud-demo/data/whip.json
 *               handStand / handCrouch, 7x2 each)
 *   WHIP_SEGMENTS=15  L506  (whip.json:92)
 *   WHIP_LIFE_EXTRA=8  L509
 *   animTotalTicks  L493-495  (whip clips: anims.json steps [2,2,2,2,2,2,16]
 *               => 28; life = 28 + 8 = 36, DERIVED not hardcoded)
 *   createPlayer doubles x/y/facing  L837-840
 *   flame freeze  L864-867  (poison read once at FACTORY time)
 *
 * SCOPE IN  (this TU):
 *   - handAnchor table selection + anchor math (L2026-2034).
 *   - createWhip segment/rope initialization (L861-886): all 15 segments
 *     snapped to the hand, hit=0, seg=i, fx/fy/pfx/pfy = round(hand*65536),
 *     unk8C=0x500; rope life=animTotalTicks+8, active=1, tick=0, step=2,
 *     unk88=0, unk8C=0x500, unk84=0, aim=0, unkA6=0; flame flag frozen
 *     from poisonTimer>0 at spawn.
 *
 * SCOPE OUT (other agents own these; this TU must not be called for them):
 *   - updateWhip / whipSegStep2 / midpoints / life decrement (T05, T06).
 *   - hit tests + segment hitbox (T07).
 *   - flame palette/opacity/blend VALUES + per-tick palette write + flame
 *     spawn stream (T16).  At spawn this TU sets the neutral non-flame
 *     palette (0x138) / opacity (0x80) / blend (0) and, when flame is on,
 *     the palette constant 0x160; it does NOT compute whipFireOpacity
 *     (L546-549, needs g_GameTimer + rsinF) -- T16 overwrites opacity/blend
 *     for flame segments (i != 7) with 0x30 / whipFireOpacity.
 *
 * FORBIDDEN (deliberately absent): origin-relative screen anchor, any
 * "handAir" table (engine uses stand table for air -- L499-500, PS1_GAPS
 * A5), any per-draw counter (createWhip consumes ZERO RNG draws -- RNG.md).
 */
#ifndef SPAWN_EXACT_H
#define SPAWN_EXACT_H

#include <stdint.h>

/* ---- exact constants (every value cites engine.js) -------------------- */
#define SPAWN_SEGMENTS            15    /* L506 WHIP_SEGMENTS (whip.json:92) */
#define SPAWN_HAND_TABLE_LEN      7     /* L2028 table.length (whip.json rows) */
#define SPAWN_LIFE_EXTRA          8     /* L509 WHIP_LIFE_EXTRA */
#define SPAWN_UNK8C_INIT          0x500 /* L876 (per seg) / L882 (rope) */
#define SPAWN_PAL_NORMAL          0x138 /* L873 non-flame palette */
#define SPAWN_PAL_FIRE            0x160 /* L520/L873 WHIP_FIRE_PALETTE */
#define SPAWN_OPACITY_NEUTRAL     0x80  /* L874 non-flame / i==7 opacity */
#define SPAWN_BLEND_NEUTRAL       0     /* L875 non-flame / i==7 blend */
#define SPAWN_STEP_ATTACK         2     /* L882 rope step (normal attack) */
#define SPAWN_WHIP_ANIM_TICKS     28    /* anims.json [2,2,2,2,2,2,16] sum;
                                           derived, never assigned to life
                                           directly -- see spawnAnimTotalTicks */

/* Hand tables, verbatim 7x2 from whip.json handStand/handCrouch (L501-502).
 * Left-facing: x = player.x - facing*o[0], y = player.y + o[1] (L2033). */
extern const int32_t SPAWN_HAND_STAND[SPAWN_HAND_TABLE_LEN][2];
extern const int32_t SPAWN_HAND_CROUCH[SPAWN_HAND_TABLE_LEN][2];

/* Whip clip step durations from anims.json (2x6 + 16 = 28). Exposed so the
 * orchestrator can DERIVE animTotalTicks rather than hardcode 36. */
extern const int32_t SPAWN_WHIP_STEP_DURATIONS[SPAWN_HAND_TABLE_LEN];

/* ---- caller-supplied player snapshot (engine `player` object reduced to
 * the fields read by handAnchor/createWhip; doubles match L837-838). ------ */
typedef struct {
  double      x;           /* player.x  (L838, double px) */
  double      y;           /* player.y  (L838, double px) */
  int32_t     facing;      /* +1 right, -1 left (L840) */
  int32_t     animStep;    /* player.animStep (L2029, L870 seg index source) */
  const char *state;       /* player.state, e.g. "stand"/"crouch" (L845, L2027) */
  const char *animKey;     /* player.animKey, e.g. "whip_stand" (L846, L2027) */
  int32_t     poisonTimer; /* player.poisonTimer (L855, L867) */
} SpawnPlayer;

/* ---- one whip segment. Field order mirrors the engine object literal at
 * L869-877 exactly (x,y,vx,vy,px,py,hit,seg,fx,fy,pfx,pfy,palette,opacity,
 * blend,unk8C) so "hash all seg fields" is unambiguous. ------------------- */
typedef struct {
  double   x, y;             /* = hand.x, hand.y (L870) */
  double   vx, vy;           /* = 0 at spawn (L870) */
  double   px, py;           /* = hand.x, hand.y (L870) */
  uint8_t  hit;              /* = 0 (L870) */
  int8_t   seg;              /* = i (L870) */
  int32_t  fx, fy;           /* round(hand * 65536) (L871) */
  int32_t  pfx, pfy;         /* round(hand * 65536) (L872) */
  uint16_t palette;          /* 0x138 / 0x160 (L873); T16 owns flame VALUES */
  uint8_t  opacity;          /* 0x80 neutral (L874); T16 owns flame value */
  uint8_t  blend;            /* 0 neutral (L875); T16 owns flame value */
  uint16_t unk8C;            /* 0x500 (L876) */
} SpawnSeg;

/* ---- rope state; shape/order mirrors engine return object L881-885. ---- */
typedef struct {
  SpawnSeg segs[SPAWN_SEGMENTS];
  int32_t  life;                       /* animTotalTicks + 8 (L881) */
  uint8_t  active;                     /* true (L881) */
  int32_t  tick;                       /* 0 (L881) */
  int32_t  step;                       /* 2 (L882) */
  int32_t  unk88;                      /* 0 (L882) */
  int32_t  unk8C;                      /* 0x500 (L882, rope-level) */
  int32_t  unk84;                      /* 0 (L882) */
  int32_t  aim;                        /* 0 (L882) */
  int32_t  unkA6;                      /* 0 (L882) */
  uint8_t  flame;                      /* frozen poisonTimer>0 (L867/L883) */
  uint8_t  flameSpawned[SPAWN_SEGMENTS]; /* false x15 (L884) */
  uint8_t  brandishArmed[SPAWN_SEGMENTS];/* 0 x15 (L885) */
} SpawnWhip;

/* ---- API -------------------------------------------------------------- */

/* JS Math.round (half up) of a double * 65536 -> Q16 int32.  Exposed so the
 * orchestrator can compute expected fx/fy for any (non-)integer pose. */
int32_t spawnRoundQ16(double v);

/* Sum of step durations: animTotalTicks (L493-495). n<=0 -> 0. */
int32_t spawnAnimTotalTicks(const int32_t *durations, int n);

/* handAnchor crouch predicate, verbatim L2027:
 * state=="crouch" || animKey in {"whip_crouch","crouch_hold","crouch_in"}.
 * Returns 1 for HAND_CROUCH, 0 for HAND_STAND. NULL-safe. */
int spawnIsCrouch(const char *state, const char *animKey);

/* handAnchor, L2026-2034. Writes double world-px hand coords to *hx/*hy
 * (either may be NULL). idx = min(animStep, 6); x = p.x - facing*o[0],
 * y = p.y + o[1]. No lower clamp exists in the engine (animStep>=0 always);
 * idx<0 is clamped to 0 for C memory safety and cannot affect valid input. */
void spawnHandAnchor(const SpawnPlayer *p, double *hx, double *hy);

/* createWhip, L861-886. `animTotalTicks` is the engine
 * animTotalTicks(player.animKey) value (28 for whip_stand/crouch/air);
 * life = animTotalTicks + SPAWN_LIFE_EXTRA.  The flame flag is frozen here
 * from p->poisonTimer>0; later changes to p->poisonTimer do NOT change
 * w->flame.  The caller owns the SpawnWhip storage. */
void spawnCreateWhip(SpawnWhip *w, const SpawnPlayer *p,
                     int32_t animTotalTicks);

#endif /* SPAWN_EXACT_H */
