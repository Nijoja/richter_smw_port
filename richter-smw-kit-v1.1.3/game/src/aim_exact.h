/* aim_exact.h — T08: engine-exact brandish aim path + aim tables.
 *
 * Source of truth: session19 hud-demo/runtime/engine.js (byte-identical to the
 * 10715-line session19 copy). All line citations below are engine.js lines.
 * Every initializer in aim_exact.c is a verbatim transcription; nothing here
 * is re-fit, symmetrised, prioritised, or replaced with a native guess.
 *
 * Scope IN  : BRANDISH_AIM_PATH, WHIP_AIM_* offsets, WHIP_AIM_VEL,
 *             AimFromInput, AimOffset (stance/facing/s0), AimVelocity (s0).
 * Scope OUT : stepper, arm frames/draw, rope lifetime, ratan2 pull, radius.
 *
 * Coordinate domain: offsets are integer px added to PLAYER.pos (engine
 * p.x/p.y float px domain); velocities are px/tick binary64 doubles.
 */
#ifndef PORT_GEN_EXACT_TASKS_T08_AIM_EXACT_H
#define PORT_GEN_EXACT_TASKS_T08_AIM_EXACT_H

#include <stdint.h>

#define AIM_EXACT_PATH_COUNT 9 /* 9 D-pad paths, L2559-2569 */
#define AIM_EXACT_S0_COUNT   9 /* 9 unk88 / aim states, L2559-2569 */

/* Path id == row index in AIM_EXACT_PATH. The engine's string keys map as
 * below; table rows are kept in the canonical D_80155B2C_0..8 order. */
typedef enum AimExactPath {
    AIM_PATH_NONE       = 0, /* "none":      D_80155B2C_8, L2560 */
    AIM_PATH_UP         = 1, /* "up":        D_80155B2C_0, L2561 */
    AIM_PATH_RIGHT      = 2, /* "right":     D_80155B2C_1, L2562 */
    AIM_PATH_LEFT       = 3, /* "left":      D_80155B2C_2, L2563 */
    AIM_PATH_DOWN       = 4, /* "down":      D_80155B2C_3, L2564 */
    AIM_PATH_UP_RIGHT   = 5, /* "upRight":   D_80155B2C_4, L2565 */
    AIM_PATH_UP_LEFT    = 6, /* "upLeft":    D_80155B2C_5, L2566 */
    AIM_PATH_DOWN_RIGHT = 7, /* "downRight": D_80155B2C_6, L2567 */
    AIM_PATH_DOWN_LEFT  = 8  /* "downLeft":  D_80155B2C_7, L2568 */
} AimExactPath;

/* Live stance selector for AimExact_AimOffset. The engine derives this from
 * player state/anim at L2332-2333; this TU takes the resolved stance so no
 * FSM/clip ids are invented here. Stored order 0/1/2 is harness-only. */
typedef enum AimExactStance {
    AIM_STANCE_STAND  = 0,
    AIM_STANCE_CROUCH = 1,
    AIM_STANCE_AIR    = 2
} AimExactStance;

/* Raw D-pad levels (engine input.up/down/left/right, L2599-2600). Any nonzero
 * byte is held; tapped edges are never consulted by this path. */
typedef struct AimExactInput {
    uint8_t up, down, left, right;
} AimExactInput;

/* --- Verbatim tables (defined in aim_exact.c) ----------------------------- */

/* BRANDISH_AIM_PATH: [path][unk88 0..8] (L2559-2569), 81 values.
 * Row order: none, up, right, left, down, upRight, upLeft, downRight, downLeft. */
extern const uint8_t AIM_EXACT_PATH[AIM_EXACT_PATH_COUNT][AIM_EXACT_S0_COUNT];

/* Step-1 aim target offsets from PLAYER.pos, px (L2571-2588).
 * Left-facing tables carry signed x/y; right-facing tables hold x only
 * (y comes from the matching left table, L2336-2343). */
extern const int8_t AIM_EXACT_WHIP_AIM_STAND_L[9][2];   /* D_801559E4, L2574-2577 */
extern const int8_t AIM_EXACT_WHIP_AIM_STAND_R_X[10];   /* D_80155A08, L2578; idx 9 unused, kept verbatim */
extern const int8_t AIM_EXACT_WHIP_AIM_CROUCH_L[9][2];  /* D_80155A1C, L2579-2582 */
extern const int8_t AIM_EXACT_WHIP_AIM_CROUCH_R_X[9];   /* D_80155A40, L2583 */
extern const int8_t AIM_EXACT_WHIP_AIM_AIR_L[9][2];     /* D_80155A54, L2584-2587 */
extern const int8_t AIM_EXACT_WHIP_AIM_AIR_R_X[9];      /* D_80155A78, L2588 */

/* WHIP_AIM_VEL D_80155AE4 (L2589-2594): [s0][0]=velocityY, [s0][1]=velocityX
 * (native assignment L2380-2381). All entries are exact binary64 fractions. */
extern const double AIM_EXACT_WHIP_AIM_VEL[9][2];

/* --- Functions ------------------------------------------------------------ */

/* ASSERT diagnostic from L2606. Default on; define to 0 to build with no
 * stdio dependency. It is diagnostic only — the RETURN value is the contract. */
#ifndef AIM_EXACT_ASSERT_TO_STDERR
#define AIM_EXACT_ASSERT_TO_STDERR 1
#endif

/* brandishAimFromInput (L2598-2620). Precondition 0 <= unk88 <= 8 (engine
 * indexes without a bounds check). On up+down or left+right the ASSERT fires:
 * emit the native diagnostic and return prev_aim (stack residue), never a
 * silently prioritised direction (L2605-2608). */
uint8_t AimExact_AimFromInput(AimExactInput in, uint8_t unk88, uint8_t prev_aim);

/* Aim offset for a live s0 (L2334-2344). Air y is taken from STAND_L[s0][1],
 * NOT from AIR_L — verbatim. facing < 0 selects a left table, else right.
 * Precondition 0 <= s0 <= 8. */
void AimExact_AimOffset(AimExactStance stance, int8_t facing, uint8_t s0,
                        int *ox_px, int *oy_px);

/* Raw WHIP_AIM_VEL read for s0 0..8 (L2378-2382): *vy = imp[0], *vx = imp[1].
 * s0==0 gives exactly (0.0, 0.0); the engine's separate ratan2 neutral pull
 * (L2366-2376) is rope logic and out of this TU's scope. */
void AimExact_AimVelocity(uint8_t s0, double *vy_px, double *vx_px);

#endif /* PORT_GEN_EXACT_TASKS_T08_AIM_EXACT_H */
