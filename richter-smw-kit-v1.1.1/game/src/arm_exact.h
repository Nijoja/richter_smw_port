/* =====================================================================
 * T10 -- Brandish arm exact: frame tables + live stance derivation.
 * Owner files (ONLY these three may be edited by T10):
 *   harness/arm_exact.h, harness/arm_exact.c, harness/ARM_TESTS.md
 *
 * Source of truth: session19 out/session19/runtime/engine.js
 *   SHA-1 2B81D599..., 10715 lines. Whip ranges verified byte-identical
 *   to hud-demo/runtime/engine.js; line numbers below match that copy.
 *
 * Cited lines:
 *   L2505-2512  BRANDISH_ARM_FRAMES  (6 tables x 9 entries = 54 ints)
 *   L2520-2548  ARM_DRAW_PIVOT       (27 frames x [px,py,w,h])  [data for T15]
 *   L2549-2553  ARM_TRIM_TOP_ROW     (frames 2,9,11,18,20,27)   [data for T15]
 *   L2622-2644  updateBrandishArm    (aim, facing/pos copy, LIVE stance,
 *                                     frame = table[aim])
 *   L2646-2649  brandishNeutralFrame (table[0] = 1 / 10 / 19)
 *
 * SCOPE IN : arm frame selection + stance derivation only.
 * SCOPE OUT: rope stepping (T09/T11), aim path derivation (T08),
 *            arm tile draw / pivot use / trim use (T15 render seam).
 * The ARM_DRAW_PIVOT / ARM_TRIM_TOP_ROW tables are carried here verbatim
 * as DATA ONLY for T15; no draw logic exists in this TU.
 *
 * FORBIDDEN: cached entry stance, per-tick rotation, palette/z as logic.
 * The stance is recomputed from the player on EVERY arm_update() call;
 * arm->stance is always overwritten, never used as an input.
 * ===================================================================== */
#ifndef ARM_EXACT_H
#define ARM_EXACT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- exact sizes (engine.js L2505-2512, L2520-2548) ------------------ */
#define ARM_FRAMES_PER_TABLE 9   /* D_80175080 in 0..8 (engine L2503) */
#define ARM_FRAME_TABLES     6   /* standR/L, crouchR/L, airR/L */
#define ARM_PIVOT_FRAMES     27  /* bank2 arm poses 1..27 (engine L2516) */
#define ARM_MAX_AIM          8   /* table index bound */

/* --- stance / facing codes --------------------------------------------
 * Stance ordinal order matches the engine key order:
 *   stand  -> "stand"   (PL_S_STAND = 0, engine L2623)
 *   crouch -> "crouch"  (PL_S_CROUCH, engine L2623, L2639)
 *   air    -> "air"     (!grounded / step==0, engine L2623, L2640)
 * Facing index: table suffix is (p.facing < 0 ? "L" : "R") (engine L2642),
 * so RIGHT (p.facing >= 0) is pair-slot 0 and LEFT (p.facing < 0) slot 1. */
typedef enum {
    ARM_STANCE_STAND  = 0,
    ARM_STANCE_CROUCH = 1,
    ARM_STANCE_AIR    = 2
} ArmStance;

typedef enum {
    ARM_FACING_RIGHT = 0,  /* table suffix "R" : p.facing >= 0 */
    ARM_FACING_LEFT  = 1   /* table suffix "L" : p.facing <  0 */
} ArmFacing;

/* table ordinal = stance * 2 + facing_index (0..5) (engine L2642). */
enum {
    ARM_TBL_STAND_R  = 0,  /* engine L2506, D_80155CE0, pl_whip.c:492 */
    ARM_TBL_STAND_L  = 1,  /* engine L2507, D_80155CF4, pl_whip.c:493 */
    ARM_TBL_CROUCH_R = 2,  /* engine L2508, D_80155CB8, pl_whip.c:490 */
    ARM_TBL_CROUCH_L = 3,  /* engine L2509, D_80155CCC, pl_whip.c:491 */
    ARM_TBL_AIR_R    = 4,  /* engine L2510, D_80155D08, pl_whip.c:494 */
    ARM_TBL_AIR_L    = 5   /* engine L2511, D_80155D1C, pl_whip.c:495 */
};

/* --- caller-owned views (no SMW globals in this TU) -------------------
 * These mirror only the fields updateBrandishArm reads (engine L2628-2643).
 * The caller (stepplayer_exact, T11) fills them from live PLAYER/whip state. */
typedef struct {
    int         facing;   /* p.facing: +1 right / -1 left (engine L2633) */
    int32_t     x;        /* p.x, copied verbatim to arm.x  (engine L2634) */
    int32_t     y;        /* p.y, copied verbatim to arm.y  (engine L2634) */
    int         grounded; /* p.grounded (engine L2640) */
    const char *state;    /* p.state; "crouch" => crouch    (engine L2639) */
    const char *animKey;  /* p.animKey; brandish_crouch / brandish_air
                           * (engine L2639-2640). NULL allowed. */
} ArmPlayerView;

typedef struct {
    int active;  /* w && w.active; NULL whip == all-zero view */
    int step;    /* w.step; only step == 1 uses w.aim (engine L2632) */
    int aim;     /* w.aim: FRESH value produced by rope THIS tick */
} ArmWhipView;

typedef struct {
    int     active;       /* copied from world.arm.active; guards arm_update */
    int     aim;          /* resolved aim (0..8), engine L2632 */
    int     facing;       /* verbatim p.facing, engine L2633 */
    int     stance;       /* LIVE derived stance, engine L2641 (never an input) */
    int32_t x, y;         /* verbatim p.x/p.y, engine L2634 */
    int     animCurFrame; /* BRANDISH_ARM_FRAMES[stance][facing][aim], L2643 */
} ArmState;

/* --- verbatim data -----------------------------------------------------
 * Flat 6x9: row order = ARM_TBL_* enum above, column = aim 0..8.
 * 54 ints, exactly engine.js L2506-2511.
 * ARM_DRAW_PIVOT[f-1] = {pivotDrawX, pivotDrawY, sizeDrawW, sizeDrawH}
 *   for arm frame f = 1..27 (engine L2521-2547).
 * ARM_TRIM_TOP_ROW[f] = 1 for f in {2,9,11,18,20,27}, else 0
 *   (engine L2553); index 0 unused. DATA ONLY -- consumed by T15. */
extern const int          BRANDISH_ARM_FRAMES[ARM_FRAME_TABLES][ARM_FRAMES_PER_TABLE];
extern const int          ARM_DRAW_PIVOT[ARM_PIVOT_FRAMES][4];
extern const unsigned char ARM_TRIM_TOP_ROW[ARM_PIVOT_FRAMES + 1];

/* --- pure selectors ----------------------------------------------------
 * arm_stance_from_player: exact engine L2639-2640 precedence, recomputed
 *   from the player view on every call (no cached entry stance):
 *     crouch  iff state == "crouch" OR animKey == "brandish_crouch"
 *     air     iff !grounded        OR animKey == "brandish_air"
 *     stand   otherwise
 *   Crouch takes precedence over air (the two ifs are sequential in JS).
 * arm_table_index: (stance*2) + facing_index, valid codes only; for any
 *   out-of-range input the function clamps into the 0..5 table range so a
 *   malformed caller can never read past the arrays.
 * arm_frame_at / arm_frame_for: table[aim] with aim clamped to 0..8.
 * arm_neutral_frame: table[0] => 1 (stand) / 10 (crouch) / 19 (air),
 *   for either facing (engine L2646-2649). */
int arm_stance_from_player(const ArmPlayerView *p);
int arm_table_index(int stance, int facing);
int arm_frame_at(int table_index, int aim);
int arm_frame_for(int stance, int facing, int aim);
int arm_neutral_frame(int stance, int facing);

/* Raw-facing convenience: these take the engine's p.facing convention
 * (+1 right / -1 left) instead of the ArmFacing index, applying the exact
 * `< 0 ? "L" : "R"` test of engine L2642. Useful for a stance x facing x aim
 * matrix driven straight from player-facing values. */
int arm_frame_for_raw(int stance, int raw_facing, int aim);
int arm_neutral_frame_raw(int stance, int raw_facing);

/* --- full update (mirror of updateBrandishArm, engine L2625-2644) ------
 * Order is load-bearing and matches the engine:
 *   1) if (!arm || !arm->active) return;             (engine L2627)
 *   2) aim = (w && w->step == 1) ? w->aim            (engine L2632)
 *                               : fallback_aim;       [T08 aim-from-input]
 *      ==> the rope MUST be stepped first; w->aim is the fresh value from
 *          THIS tick. arm->aim from a previous tick is never consulted.
 *   3) facing/x/y copied verbatim                    (engine L2633-2634)
 *   4) stance = arm_stance_from_player(p); arm->stance = stance (L2639-2641)
 *   5) arm->animCurFrame = BRANDISH_ARM_FRAMES[stance*2+facingIdx][aim]
 *                                                    (engine L2642-2643)
 * `w` may be NULL (equivalent to `w && w.step===1` being false).
 * `fallback_aim` is produced by brandishAimFromInput (T08, harness/aim_exact.c)
 * and is used only on non-step-1 ticks; it is NOT recomputed here.
 * No rotation, palette, z-order, or cached stance participates. */
void arm_update(ArmState *arm, const ArmPlayerView *p,
                const ArmWhipView *w, int fallback_aim);

#ifdef __cplusplus
} /* extern "C" */
#endif
#endif /* ARM_EXACT_H */
