/* =====================================================================
 * T10 -- Brandish arm exact (implementation).
 * See arm_exact.h for engine.js line citations and scope.
 * Pure integer logic: no floats, no SMW globals, no draw calls.
 * ===================================================================== */
#include "arm_exact.h"

/* --- 54 frame entries, verbatim from engine.js L2505-2512 --------------
 * Row 0 standR  L2506 D_80155CE0  / pl_whip.c:492
 * Row 1 standL  L2507 D_80155CF4  / pl_whip.c:493
 * Row 2 crouchR L2508 D_80155CB8  / pl_whip.c:490
 * Row 3 crouchL L2509 D_80155CCC  / pl_whip.c:491
 * Row 4 airR    L2510 D_80155D08  / pl_whip.c:494
 * Row 5 airL    L2511 D_80155D1C  / pl_whip.c:495
 * Column = D_80175080 aim 0..8 (engine L2503, L2643).
 */
const int BRANDISH_ARM_FRAMES[ARM_FRAME_TABLES][ARM_FRAMES_PER_TABLE] = {
    /* standR */ {  1,  2,  4,  8,  6,  3,  9,  5,  7 },
    /* standL */ {  1,  2,  8,  4,  6,  9,  3,  7,  5 },
    /* crouchR*/ { 10, 11, 13, 17, 15, 12, 18, 14, 16 },
    /* crouchL*/ { 10, 11, 17, 13, 15, 18, 12, 16, 14 },
    /* airR   */ { 19, 20, 22, 26, 24, 21, 27, 23, 25 },
    /* airL   */ { 19, 20, 26, 22, 24, 27, 21, 25, 23 },
};

/* --- ARM_DRAW_PIVOT, verbatim engine.js L2520-2548 ---------------------
 * index f-1 -> {pivotDrawX, pivotDrawY, sizeDrawW, sizeDrawH}.
 * DATA ONLY: the tile draw belongs to T15 (render seam). No logic here
 * reads this table; it is exported so T15 can consume the exact numbers.
 */
const int ARM_DRAW_PIVOT[ARM_PIVOT_FRAMES][4] = {
    /*  1 */ {  0, -14, 16, 16 }, /* L2521 */
    /*  2 */ {  0, -17, 16, 15 }, /* L2522 */
    /*  3 */ { -3, -16, 24, 16 }, /* L2523 */
    /*  4 */ { -3, -16, 24, 16 }, /* L2524 */
    /*  5 */ {  0, -13, 16, 16 }, /* L2525 */
    /*  6 */ { -2, -17, 16, 24 }, /* L2526 */
    /*  7 */ { -2, -14, 16, 16 }, /* L2527 */
    /*  8 */ { -2, -14, 16, 16 }, /* L2528 */
    /*  9 */ { -1, -14, 16, 15 }, /* L2529 */
    /* 10 */ {  1,  -1, 16, 16 }, /* L2530 */
    /* 11 */ {  1,  -4, 16, 15 }, /* L2531 */
    /* 12 */ { -2,  -3, 24, 16 }, /* L2532 */
    /* 13 */ { -2,  -3, 24, 16 }, /* L2533 */
    /* 14 */ {  1,   0, 16, 16 }, /* L2534 */
    /* 15 */ { -1,  -4, 16, 24 }, /* L2535 */
    /* 16 */ { -1,  -1, 16, 16 }, /* L2536 */
    /* 17 */ { -1,  -1, 16, 16 }, /* L2537 */
    /* 18 */ {  0,  -1, 16, 15 }, /* L2538 */
    /* 19 */ {  0, -16, 16, 16 }, /* L2539 */
    /* 20 */ {  0, -19, 16, 15 }, /* L2540 */
    /* 21 */ { -3, -18, 24, 16 }, /* L2541 */
    /* 22 */ { -3, -18, 24, 16 }, /* L2542 */
    /* 23 */ {  0, -15, 16, 16 }, /* L2543 */
    /* 24 */ { -2, -19, 16, 24 }, /* L2544 */
    /* 25 */ { -2, -16, 16, 16 }, /* L2545 */
    /* 26 */ { -2, -16, 16, 16 }, /* L2546 */
    /* 27 */ { -1, -16, 16, 15 }, /* L2547 */
};

/* --- ARM_TRIM_TOP_ROW, verbatim engine.js L2553 -----------------------
 * {2:true, 9:true, 11:true, 18:true, 20:true, 27:true}.
 * Index 0 unused; DATA ONLY for T15 (bank2 part flag 0x20 => h--/uvTop++).
 */
const unsigned char ARM_TRIM_TOP_ROW[ARM_PIVOT_FRAMES + 1] = {
    0, /* 0 unused */
    0, 1, 0, 0, 0, 0, 0, 0, 1, 0, /* 1..10  (2, 9) */
    1, 0, 0, 0, 0, 0, 0, 1, 0, 1, /* 11..20 (11, 18, 20) */
    0, 0, 0, 0, 0, 0, 1,          /* 21..27 (27) */
};

/* Exact C-string equality including the NULL cases allowed by the view. */
static int arm_streq(const char *a, const char *b)
{
    if (a == b) return 1;
    if (!a || !b) return 0;
    while (*a && *b) {
        if (*a != *b) return 0;
        ++a; ++b;
    }
    return *a == *b;
}

/* engine.js L2639-2640, sequential order preserved (crouch wins over air):
 *   const stance = (p.state === "crouch" || p.animKey === "brandish_crouch")
 *     ? "crouch"
 *     : (!p.grounded || p.animKey === "brandish_air") ? "air" : "stand";
 */
int arm_stance_from_player(const ArmPlayerView *p)
{
    if (!p) return ARM_STANCE_STAND;
    if (arm_streq(p->state, "crouch") ||
        arm_streq(p->animKey, "brandish_crouch")) {
        return ARM_STANCE_CROUCH;
    }
    if (!p->grounded || arm_streq(p->animKey, "brandish_air")) {
        return ARM_STANCE_AIR;
    }
    return ARM_STANCE_STAND;
}

/* table ordinal = stance*2 + (facing < 0 ? L : R), engine L2642.
 * `facing` here is the ArmFacing INDEX (R=0, L=1), NOT raw p.facing.
 * Out-of-range values are clamped so the arrays are never over-read;
 * valid inputs are returned unchanged. */
int arm_table_index(int stance, int facing)
{
    if (stance < 0) stance = 0;
    else if (stance > 2) stance = 2;
    if (facing < 0) facing = 0;
    else if (facing > 1) facing = 1;
    return stance * 2 + facing;
}

int arm_frame_at(int table_index, int aim)
{
    if (table_index < 0) table_index = 0;
    else if (table_index >= ARM_FRAME_TABLES) table_index = ARM_FRAME_TABLES - 1;
    if (aim < 0) aim = 0;
    else if (aim >= ARM_FRAMES_PER_TABLE) aim = ARM_FRAMES_PER_TABLE - 1;
    return BRANDISH_ARM_FRAMES[table_index][aim];
}

int arm_frame_for(int stance, int facing, int aim)
{
    return arm_frame_at(arm_table_index(stance, facing), aim);
}

/* engine.js L2646-2649: table[0] -> 1 / 10 / 19 for stand/crouch/air,
 * identical for both facings (both entry rows start with the same value). */
int arm_neutral_frame(int stance, int facing)
{
    return arm_frame_for(stance, facing, 0);
}

int arm_frame_for_raw(int stance, int raw_facing, int aim)
{
    return arm_frame_for(stance, raw_facing < 0 ? ARM_FACING_LEFT
                                               : ARM_FACING_RIGHT, aim);
}

int arm_neutral_frame_raw(int stance, int raw_facing)
{
    return arm_neutral_frame(stance, raw_facing < 0 ? ARM_FACING_LEFT
                                                    : ARM_FACING_RIGHT);
}

/* Full mirror of updateBrandishArm (engine L2625-2644). See header for the
 * load-bearing 5-step order. No arm->stance is ever read as an input. */
void arm_update(ArmState *arm, const ArmPlayerView *p,
                const ArmWhipView *w, int fallback_aim)
{
    int stance, facing_index, aim;

    if (!arm || !arm->active) return;              /* engine L2627 */
    if (!p) return;                                /* caller contract: p != NULL */

    /* engine L2632: (w && w.step === 1) ? w.aim : aimFromInput(...).
     * w->aim MUST be the fresh value from the rope stepped THIS tick;
     * T09/T11 run before this call. arm->aim from a previous tick is not
     * consulted. fallback_aim is T08's brandishAimFromInput result. */
    aim = (w && w->step == 1) ? w->aim : fallback_aim;

    arm->aim = aim;                                /* engine L2632 */

    /* engine L2633-2634: verbatim copy, no rotation/mirror math here. */
    arm->facing = p->facing;
    arm->x = p->x;
    arm->y = p->y;

    /* engine L2635-2641: live stance, re-derived every tick. */
    stance = arm_stance_from_player(p);
    arm->stance = stance;

    facing_index = (p->facing < 0) ? ARM_FACING_LEFT : ARM_FACING_RIGHT;
    /* For all valid aims (0..8) this is exactly engine L2643. The clamp only
     * prevents an out-of-range caller from reading past the 9-entry row. */
    arm->animCurFrame = arm_frame_at(stance * 2 + facing_index, aim);
}
