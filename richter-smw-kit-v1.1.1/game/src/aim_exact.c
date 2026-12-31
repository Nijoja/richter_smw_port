/* aim_exact.c — T08 verbatim aim tables + helpers.
 *
 * Every initializer is transcribed from session19 engine.js; citations are
 * engine.js lines. Do not re-fit, symmetrise, prioritise, or substitute native
 * guesses. This TU deliberately contains no stepper, arm, or rope logic.
 */
#include "aim_exact.h"

#if AIM_EXACT_ASSERT_TO_STDERR
#include <stdio.h>
#endif

/* BRANDISH_AIM_PATH (L2559-2569), 9 rows x 9 columns = 81 values.
 * Rows: none, up, right, left, down, upRight, upLeft, downRight, downLeft.
 * Columns: live whip.unk88 0..8. D_80155B2C_* symbol per row. */
const uint8_t AIM_EXACT_PATH[AIM_EXACT_PATH_COUNT][AIM_EXACT_S0_COUNT] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 0 }, /* none:      D_80155B2C_8, L2560 */
    { 1, 1, 5, 6, 0, 1, 1, 0, 0 }, /* up:        D_80155B2C_0, L2561 */
    { 2, 5, 2, 0, 7, 2, 0, 2, 0 }, /* right:     D_80155B2C_1, L2562 */
    { 3, 6, 0, 3, 8, 0, 3, 0, 3 }, /* left:      D_80155B2C_2, L2563 */
    { 4, 0, 7, 8, 4, 0, 0, 4, 4 }, /* down:      D_80155B2C_3, L2564 */
    { 5, 5, 5, 0, 0, 5, 1, 2, 0 }, /* upRight:   D_80155B2C_4, L2565 */
    { 6, 6, 0, 6, 0, 1, 6, 0, 3 }, /* upLeft:    D_80155B2C_5, L2566 */
    { 7, 0, 7, 0, 7, 1, 0, 7, 4 }, /* downRight: D_80155B2C_6, L2567 */
    { 8, 0, 0, 8, 8, 4, 3, 7, 8 }, /* downLeft:  D_80155B2C_7, L2568 */
};

/* Step-1 aim target offsets (L2574-2588). */
const int8_t AIM_EXACT_WHIP_AIM_STAND_L[9][2] = { /* D_801559E4, L2574-2577 */
    { -15, -4 }, { -14, -14 }, { -9, -6 }, { -18, -6 }, { -9, 2 },
    { -11, -9 }, { -16, -10 }, { -7, 0 }, { -14, 0 },
};
/* D_80155A08, L2578: 10 entries verbatim. Index 9 (value 0) is never read:
 * aim s0 is 0..8 (L2559-2569). Kept because the native table has 10 entries. */
const int8_t AIM_EXACT_WHIP_AIM_STAND_R_X[10] = {
    15, 14, 18, 9, 9, 16, 11, 14, 7, 0,
};
const int8_t AIM_EXACT_WHIP_AIM_CROUCH_L[9][2] = { /* D_80155A1C, L2579-2582 */
    { -15, 9 }, { -14, -1 }, { -9, 7 }, { -18, 9 }, { -9, 15 },
    { -11, 4 }, { -16, 3 }, { -7, 13 }, { -14, 13 },
};
const int8_t AIM_EXACT_WHIP_AIM_CROUCH_R_X[9] = { /* D_80155A40, L2583 */
    15, 14, 18, 9, 9, 16, 11, 14, 7,
};
const int8_t AIM_EXACT_WHIP_AIM_AIR_L[9][2] = { /* D_80155A54, L2584-2587 */
    { -15, -6 }, { -14, -16 }, { -9, -8 }, { -18, -6 }, { -9, 0 },
    { -11, -11 }, { -16, -12 }, { -7, -2 }, { -14, -2 },
};
const int8_t AIM_EXACT_WHIP_AIM_AIR_R_X[9] = { /* D_80155A78, L2588 */
    15, 14, 18, 9, 9, 16, 11, 14, 7,
};

/* WHIP_AIM_VEL D_80155AE4 (L2591-2594): [s0][0]=vy, [s0][1]=vx. */
const double AIM_EXACT_WHIP_AIM_VEL[9][2] = {
    {  0.0,   0.0 }, /* s0=0, neutral (table value only) */
    { -2.5,   0.0 }, /* s0=1 */
    { -0.125, 2.0 }, /* s0=2 */
    { -0.125,-2.0 }, /* s0=3 */
    {  0.5,   0.0 }, /* s0=4 */
    { -2.0,   1.5 }, /* s0=5 */
    { -2.0,  -1.5 }, /* s0=6 */
    {  0.5,   1.5 }, /* s0=7 */
    {  0.5,  -1.5 }, /* s0=8 */
};

uint8_t AimExact_AimFromInput(AimExactInput in, uint8_t unk88, uint8_t prev_aim)
{
    int up = in.up != 0, down = in.down != 0;
    int left = in.left != 0, right = in.right != 0;
    int path;

    /* pl_whip.c:109-110 ASSERT (L2605-2608): keep prevAim / stack residue,
     * never re-prioritise a direction. */
    if ((up && down) || (left && right)) {
#if AIM_EXACT_ASSERT_TO_STDERR
        fprintf(stderr, "pl_whip.c:109-110 ASSERT aimPath up+down / left+right\n");
#endif
        return prev_aim;
    }

    if (up && right) path = AIM_PATH_UP_RIGHT;    /* L2610 */
    else if (up && left) path = AIM_PATH_UP_LEFT; /* L2611 */
    else if (down && right) path = AIM_PATH_DOWN_RIGHT; /* L2612 */
    else if (down && left) path = AIM_PATH_DOWN_LEFT;   /* L2613 */
    else if (up) path = AIM_PATH_UP;              /* L2614 */
    else if (down) path = AIM_PATH_DOWN;          /* L2615 */
    else if (right) path = AIM_PATH_RIGHT;        /* L2616 */
    else if (left) path = AIM_PATH_LEFT;          /* L2617 */
    else path = AIM_PATH_NONE;                    /* L2618 */

    return AIM_EXACT_PATH[path][unk88]; /* L2619 */
}

void AimExact_AimOffset(AimExactStance stance, int8_t facing, uint8_t s0,
                        int *ox_px, int *oy_px)
{
    int left = facing < 0;

    switch (stance) {
    case AIM_STANCE_CROUCH: /* L2335-2337 */
        *ox_px = left ? AIM_EXACT_WHIP_AIM_CROUCH_L[s0][0]
                      : AIM_EXACT_WHIP_AIM_CROUCH_R_X[s0];
        *oy_px = AIM_EXACT_WHIP_AIM_CROUCH_L[s0][1];
        break;
    case AIM_STANCE_AIR: /* L2338-2340: y from STAND_L[s0][1], verbatim */
        *ox_px = left ? AIM_EXACT_WHIP_AIM_AIR_L[s0][0]
                      : AIM_EXACT_WHIP_AIM_AIR_R_X[s0];
        *oy_px = AIM_EXACT_WHIP_AIM_STAND_L[s0][1];
        break;
    case AIM_STANCE_STAND:
    default: /* L2341-2343 */
        *ox_px = left ? AIM_EXACT_WHIP_AIM_STAND_L[s0][0]
                      : AIM_EXACT_WHIP_AIM_STAND_R_X[s0];
        *oy_px = AIM_EXACT_WHIP_AIM_STAND_L[s0][1];
        break;
    }
}

void AimExact_AimVelocity(uint8_t s0, double *vy_px, double *vx_px)
{
    /* Native assignment L2380-2381: velocityY = AE4[s0].x, velocityX =
     * AE4[s0].y. No smoothing, no swap correction, no invented vector. */
    *vy_px = AIM_EXACT_WHIP_AIM_VEL[s0][0];
    *vx_px = AIM_EXACT_WHIP_AIM_VEL[s0][1];
}
