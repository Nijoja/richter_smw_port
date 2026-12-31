/* richter_fsm.h - standalone Richter gameplay state machine for the SMW port.
 *
 * Package: statemap_c.  Integer-only C89/C99, no allocation, no I/O, no
 * floats.  World positions/velocities are 16.16 fixed point (1 px = 65536).
 *
 * Behaviour source: hud-demo/runtime/engine.js updatePlayerState (L2765-3579),
 * doJump/doHighJump/doBackflip/doSlideKick/doBladeDash (L3581-3650),
 * checkBladeDashInput/checkHighJumpInput (L2678-2730), trySubweapon/tryCrash
 * (L5613-5724) and physicsStep (L2119-2192).  State/clip table:
 * out/statemap/states.json + STATES.md.  Clip/step driver: out/anim.
 *
 * Two integration modes:
 *   1. Full SotN physics (default): rich_fsm_step() integrates x/y against the
 *      configured solids and reports the final pose/velocity.  This is the
 *      tick-exact mode used by the golden-trace harness.
 *   2. Host physics: set fsm->host_physics = 1, apply out->vx_q16/vy_q16 with
 *      the host game's collision, then call rich_fsm_sync() before the next
 *      tick.  Landing transitions then happen on the following tick (one-tick
 *      seam, documented in README.md); pose/clip selection still comes from
 *      this module.
 *
 * out->override_vx/override_vy say the SotN machine owns that axis this tick
 * (locks, specials, skid, knockback, airborne gravity).  Ordinary stand/walk
 * locomotion leaves override_vx = 0 so SMW can substitute its own ground
 * movement if desired.
 */
#ifndef RICHTER_FSM_H
#define RICHTER_FSM_H

#include <stdint.h>
#include "richter_anim.h"

#define RICH_FSM_Q16_ONE 65536
#define RICH_FSM_FEET_DY 24            /* pack.json anchors.feetDy */
#define RICH_FSM_FALL_JUMP_WINDOW 8   /* PL_T_5 arm value (pl_setstep.c:105) */
#define RICH_FSM_STATE_COUNT 22
#define RICH_FSM_NO_ATTACK_BOX 0xFF

/* Clip ids are anims.json file order (richter_anim.h).  Kept as macros so a
 * caller can key on names without a table scan. */
#define RICH_CLIP_STAND 0
#define RICH_CLIP_WALK 1
#define RICH_CLIP_RUN 2
#define RICH_CLIP_STOP_RUN 3
#define RICH_CLIP_CROUCH_IN 4
#define RICH_CLIP_CROUCH_HOLD 5
#define RICH_CLIP_CROUCH_HARD 6
#define RICH_CLIP_STAND_UP 7
#define RICH_CLIP_JUMP_STAND 8
#define RICH_CLIP_JUMP_MOVE 9
#define RICH_CLIP_AIR_TAIL 10
#define RICH_CLIP_FALL 11
#define RICH_CLIP_LAND_RUN 12
#define RICH_CLIP_WHIP_STAND 13
#define RICH_CLIP_WHIP_CROUCH 14
#define RICH_CLIP_WHIP_AIR 15
#define RICH_CLIP_BRANDISH_STAND 16
#define RICH_CLIP_BRANDISH_CROUCH 17
#define RICH_CLIP_BRANDISH_AIR 18
#define RICH_CLIP_SLIDE 19
#define RICH_CLIP_SLIDE_KICK 20
#define RICH_CLIP_SLIDE_KICK_AIR 21
#define RICH_CLIP_BACKFLIP 22
#define RICH_CLIP_HIGH_JUMP 23
#define RICH_CLIP_BLADE_DASH 24
#define RICH_CLIP_STUN 25
#define RICH_CLIP_PRESS_UP 26
#define RICH_CLIP_SUBWEAPON_GROUND 27
#define RICH_CLIP_SUBWEAPON_AIR 28
#define RICH_CLIP_THROW_DAGGERS 29
#define RICH_CLIP_STAND_IN_AIR 30
#define RICH_CLIP_FINGER_UP 31
#define RICH_CLIP_CRASH_BIBLE 32
#define RICH_CLIP_FLAME_WHIP 33

/* 22 gameplay states from states.json.  dead/dead_prologue are deliberately
 * out of scope (STATE_REVIEW.md: unreachable in shipped gameplay). */
typedef enum RichFsmState {
    RICH_FSM_STAND = 0,
    RICH_FSM_WALK,
    RICH_FSM_RUN,
    RICH_FSM_STOP_RUN,
    RICH_FSM_CROUCH,
    RICH_FSM_JUMP,
    RICH_FSM_FALL,
    RICH_FSM_SLIDE,
    RICH_FSM_SLIDE_KICK,
    RICH_FSM_SLIDE_KICK_AIR, /* clip group; engine keeps string state "jump" */
    RICH_FSM_BACKFLIP,
    RICH_FSM_HIGH_JUMP,
    RICH_FSM_BLADE_DASH,
    RICH_FSM_WHIP,
    RICH_FSM_BRANDISH,
    RICH_FSM_SUBWEAPON_THROW,
    RICH_FSM_THROW_DAGGERS,
    RICH_FSM_FLAME_WHIP,
    RICH_FSM_STAND_IN_AIR,
    RICH_FSM_HYDROSTORM,
    RICH_FSM_SUBWEAPON_CRASH,
    RICH_FSM_STUN
} RichFsmState;

/* Axis-aligned level solid, Q16 pixels, y down.  The test harness feeds the
 * hud-demo LEVEL.solids rectangle set; SMW integration can feed its own. */
typedef struct RichFsmSolid {
    int32_t x, y, w, h;
} RichFsmSolid;

/* One tick of pad state.  Held levels + explicit rising edges, matching the
 * trace harness input object and engine.js pn_pressed/pn_tapped derivation.
 * "up" is the held level; up_tapped only feeds the native combo parser. */
typedef struct RichFsmInput {
    uint8_t left, right, down, up;
    uint8_t jump_held, attack_held;
    uint8_t left_tapped, right_tapped, down_tapped, up_tapped;
    uint8_t jump_tapped, attack_tapped, crash_tapped;
    uint8_t high_jump_tapped;  /* prototype V shortcut (engine.js:3314) */
    uint8_t blade_dash_tapped; /* prototype B shortcut (engine.js:3323) */
} RichFsmInput;

/* Physics-override output.  spawn_* are one-tick events: spawn_subweapon and
 * spawn_crash carry the PL_W / crash id (0 = none); spawn_whip is a flag.
 * attack_box_id is an index into combat's RICH_ATTACK_BOXES[] or 0xFF. */
typedef struct RichFsmOut {
    int32_t vx_q16, vy_q16;
    uint8_t override_vx, override_vy;
    uint8_t spawn_whip;
    uint8_t spawn_subweapon;
    uint8_t spawn_crash;
    uint8_t hurt_row;
    uint8_t pose;
    uint8_t clip;
    uint8_t clip_loops;     /* rich_clip_meta[clip].mode == RICH_ANIM_LOOP */
    uint16_t clip_ticks;    /* rich_clips[clip].ticks */
    uint8_t attack_box_id;
    int8_t facing;
    uint8_t state;
    uint8_t step_s;
    uint8_t unk46;
    uint8_t anim_step;
    uint8_t anim_ended;
    uint8_t grounded;
    uint8_t hearts;
    uint8_t subweapon;
    int32_t x_q16, y_q16;
} RichFsmOut;

typedef struct RichFsm {
    /* --- simulation --- */
    int32_t x, y;      /* Q16 world px */
    int32_t vx, vy;    /* Q16 px/tick */
    int8_t facing;     /* +1 right, -1 left */
    uint8_t grounded;
    uint8_t was_grounded;
    uint8_t host_physics; /* 0 = run SotN physicsStep internally (default) */
    const RichFsmSolid *solids;
    uint16_t solid_count;
    int32_t flat_ground_y; /* used when solids == NULL */
    uint8_t use_flat_ground;

    /* --- state machine --- */
    uint8_t state;
    uint8_t step_s;
    uint8_t unk46;
    uint8_t unk44;
    uint8_t unk4e;
    uint8_t unk72;
    uint8_t latch_at_tick_start;
    RichAnim anim;
    uint32_t tick;
    uint16_t jump_age;
    uint8_t fall_jump_timer; /* PL_T_5 analogue: >0 = fall-jump window open */
    uint8_t jump_held;
    uint8_t agunea_held;
    uint16_t run_timer;
    int8_t double_tap_dir; /* -1/0/+1 */
    uint16_t double_tap_timer;
    uint16_t pad_held_prev; /* PAD_* mask */

    /* native combo parser stages (engine comboButtons[0..1]) */
    uint8_t blade_stage;
    int16_t blade_timer;
    uint8_t high_stage;
    int16_t high_timer;
    uint32_t blade_entry_tick;
    uint32_t high_entry_tick;

    /* timers used by the state machine */
    uint16_t high_jump_timer;
    uint16_t throw_timer;
    uint16_t poison_timer;
    uint8_t pl_t3;   /* holy-water hydrostorm block */
    uint8_t pl_t10;
    uint8_t pl_t12;
    uint8_t freeze_timer; /* stopwatch crash block */
    uint8_t special_hit_done;

    /* --- economy / loadout --- */
    uint8_t hearts;
    uint8_t subweapon; /* PL_W: 0 none, 1..9 */
    uint8_t projectile_live[10]; /* live normal projectiles per PL_W (chainLimit) */

    /* --- training dummy / enemy contact (touchEnemy + applySpecialHit) --- */
    uint8_t enemy_enabled;
    uint8_t enemy_dead;
    uint8_t enemy_hp;
    uint8_t enemy_hitbox_state;
    uint8_t enemy_flash;
    int32_t enemy_cx;
    int32_t enemy_bottom;
    uint16_t enemy_half_w;
    uint16_t enemy_half_h;

    /* --- one-tick event latches (copied to RichFsmOut, cleared each step) --- */
    uint8_t ev_spawn_whip;
    uint8_t ev_spawn_subweapon;
    uint8_t ev_spawn_crash;
} RichFsm;

/* Initialise at the hud-demo spawn: x=120px, y=436px (feet on y=460), stand,
 * facing right, 99 hearts, PL_W_NONE.  Default level is a flat y=460 floor. */
void rich_fsm_init(RichFsm *f, uint8_t hearts, uint8_t subweapon);

/* Level setup.  y is Q16.  set_solids(NULL,0) restores the flat floor. */
void rich_fsm_set_flat_ground(RichFsm *f, int32_t y_q16);
void rich_fsm_set_solids(RichFsm *f, const RichFsmSolid *solids, uint16_t count);
void rich_fsm_set_position(RichFsm *f, int32_t x_q16, int32_t y_q16);

/* Training-dummy contact.  cx/bottom are Q16, half extents are pixels. */
void rich_fsm_set_enemy(RichFsm *f, uint8_t enabled, int32_t cx_q16,
                        int32_t bottom_q16, uint16_t half_w, uint16_t half_h,
                        uint8_t hp, uint8_t hitbox_state);

/* Host-physics mode: feed back the post-collision state before the next tick.
 * Ignored while host_physics == 0. */
void rich_fsm_sync(RichFsm *f, int32_t x_q16, int32_t y_q16, uint8_t grounded);

/* Current hurtbox centre in Q16 world px (engine hurtboxOf(p).cx/cy).  Uses
 * the current animation step's hurt row, facing, and f->x/f->y. */
void rich_fsm_hurt_center_q16(const RichFsm *f, int32_t *cx_q16, int32_t *cy_q16);

/* A normal subweapon projectile for `plw` left play (chainLimit gate). */
void rich_fsm_projectile_end(RichFsm *f, uint8_t plw);

/* External crash entity completed (engine's `p.unk4E = 1` finish latch).
 * Call after rich_fsm_step() on the tick the combat/projectile system says
 * the crash finished; the lock exits on the following player tick, matching
 * the engine's player-before-entities order. */
void rich_fsm_crash_latch(RichFsm *f);

/* Advance exactly one 60 Hz tick and fill `out` (may be NULL). */
void rich_fsm_step(RichFsm *f, const RichFsmInput *in, RichFsmOut *out);

/* Lower-case state name ("stand", ...); NULL for an out-of-range id. */
const char *rich_fsm_state_name(uint8_t state);

#endif /* RICHTER_FSM_H */
