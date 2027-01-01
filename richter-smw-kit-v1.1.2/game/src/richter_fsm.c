#ifdef RICHTER_PORT
/* richter_fsm.c - tick-exact Richter state machine for the SMW port.
 *
 * Ported from hud-demo/runtime/engine.js (see richter_fsm.h for citations).
 * Integer 16.16 throughout; every engine constant used by the traced
 * scenarios is exactly representable in 16.16 (binary fractions), so the
 * arithmetic is exact, not an approximation.
 *
 * Units: Q16 px, y down, 60 Hz.  PAD_* masks match game.h as used by
 * engine.js checkBladeDashInput/checkHighJumpInput.
 */
#include "richter_fsm.h"

/* ---- combat/economy link seam -------------------------------------------
 * Deliberately not #including another package's header (CONTRACT.md); these
 * three functions are the only cross-package calls.  Costs and crash ids are
 * owned by combat; the spend helper is owned by economy. */
extern uint8_t rich_subweapon_cost(uint8_t plw);
extern uint8_t rich_subweapon_crash_cost(uint8_t plw);
extern int rich_spend(uint8_t *hearts, uint8_t cost);
/* W4: Agunea RNG grunt draw on every valid trySubweapon attempt (even when a
 * later guard rejects).  Implemented in rich_subweapon.c. */
extern void RichSub_OnSubweaponAttempt(uint8_t plw);

/* ---- engine.js constants, exact 16.16 ---------------------------------- */
#define FIX_WALK 81920            /* 1.25  */
#define FIX_RUN 147456            /* 2.25  */
#define FIX_SLIDE 360448          /* 5.5   */
#define FIX_JUMP_VY (-356352)     /* -5.4375 */
#define FIX_HIGH_JUMP_VY (-491520)   /* -7.5 */
#define FIX_HIGH_JUMP_RESET_VY (-393216) /* -6 */
#define FIX_HIGH_JUMP_GRAVITY 24576 /* 0x6000/65536 = 0.375 */
#define FIX_HIGH_JUMP_EXIT_VY 32768 /* +0.5 */
#define FIX_SLIDE_KICK_VY (-131072) /* -2 */
#define FIX_SLIDE_KICK_GRAVITY 4096 /* 0x1000/65536 */
#define FIX_SLIDE_KICK_TURN_SPEED 196608 /* 3 */
#define FIX_BACKFLIP_VY (-172032)  /* -2.625 */
#define FIX_BACKFLIP_VX 98304      /* 1.5 */
#define FIX_SLIDE_KICK_BOUNCE_VY (-294912) /* -4.5 */
#define FIX_BLADE_DASH_SPEED 360448 /* 5.5 */
#define FIX_BLADE_DASH_DECEL 7168  /* 0x1C00/65536 */
#define FIX_FALL_INIT_VY 131072    /* 2 */
#define FIX_MAX_FALL_VY 458752     /* 7 */
#define FIX_GRAVITY_NORMAL 14336   /* 28/128 */
#define FIX_GRAVITY_JUMP_HOLD 2867 /* 5.6/128, unreachable band */
#define FIX_HARD_LAND_VY 450560    /* 6.875 */
#define FIX_DECEL_GROUND 8192      /* 0.125 */
#define FIX_DECEL_AIR 4096         /* 1/16 */
#define FIX_24PX 1572864
#define FIX_3_8PX 24576
#define FIX_NEG_1_8PX (-8192)
#define FIX_1_5PX 98304
#define FIX_HALF_PX 32768

/* ---- PAD bits (engine.js:2655-2660) ------------------------------------ */
#define PAD_CROSS 0x0040u
#define PAD_SQUARE 0x0080u
#define PAD_UP 0x1000u
#define PAD_RIGHT 0x2000u
#define PAD_DOWN 0x4000u
#define PAD_LEFT 0x8000u
#define PAD_DIRS (PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT)

/* ---- native step classes for combo gates (engine nativeStepFor) -------- */
enum {
    NSTEP_STAND,
    NSTEP_WALK,
    NSTEP_CROUCH,
    NSTEP_JUMP,
    NSTEP_FALL,
    NSTEP_SLIDE,
    NSTEP_SLIDE_KICK,
    NSTEP_RUN,
    NSTEP_HIT,
    NSTEP_CRASH
};

/* subweapons.json rows 1..9: [3]=chainLimit, [7]=blueprint.  Duplicated
 * deliberately with this source citation (CONTRACT.md rule): the FSM is not
 * allowed to include combat's header.  plw 0 is PL_W_NONE. */
static const uint8_t RICH_FSM_SUB_CHAIN[10] = { 0, 3, 3, 1, 4, 2, 1, 3, 3, 1 };
static const uint8_t RICH_FSM_SUB_BLUEPRINT[10] = { 0, 43, 19, 6, 2, 61, 63, 50, 49, 51 };
/* SUBWEAPON_DEFS[plw][10]: crash ids, index 0 = PL_W_NONE with crash row 15. */
static const uint8_t RICH_FSM_CRASH_ID[10] = { 15, 21, 20, 16, 12, 26, 27, 25, 24, 28 };
#define RICH_FSM_NONE_CRASH_COST 15 /* subweapons.json row 15 heartCost */

static const char *const RICH_FSM_STATE_NAMES[RICH_FSM_STATE_COUNT] = {
    "stand", "walk", "run", "stop_run", "crouch", "jump", "fall", "slide",
    "slide_kick", "slide_kick_air", "backflip", "high_jump", "blade_dash",
    "whip", "brandish", "subweapon_throw", "throw_daggers", "flame_whip",
    "stand_in_air", "hydrostorm", "subweapon_crash", "stun"
};

/* ------------------------------------------------------------------ misc */

static void fsm_zero(RichFsm *f)
{
    unsigned char *p = (unsigned char *)f;
    unsigned long i;
    for (i = 0; i < sizeof(RichFsm); i++) p[i] = 0;
}

static int32_t fsm_abs32(int32_t v)
{
    return v < 0 ? -v : v;
}

static int32_t fsm_move_toward(int32_t v, int32_t target, int32_t delta)
{
    if (v < target) {
        v += delta;
        return v > target ? target : v;
    }
    if (v > target) {
        v -= delta;
        return v < target ? target : v;
    }
    return target;
}

static void fsm_set_anim(RichFsm *f, uint8_t clip)
{
    rich_anim_start(&f->anim, clip);
}

static void fsm_advance(RichFsm *f)
{
    (void)rich_anim_tick(&f->anim);
}

static void fsm_set_state_anim(RichFsm *f, uint8_t state, uint8_t clip)
{
    f->state = state;
    fsm_set_anim(f, clip);
}

static uint8_t fsm_native_step(uint8_t state)
{
    switch (state) {
    case RICH_FSM_WALK: return NSTEP_WALK;
    case RICH_FSM_CROUCH: return NSTEP_CROUCH;
    case RICH_FSM_JUMP:
    case RICH_FSM_SLIDE_KICK_AIR:
    case RICH_FSM_BACKFLIP: return NSTEP_JUMP;
    case RICH_FSM_FALL: return NSTEP_FALL;
    case RICH_FSM_SLIDE: return NSTEP_SLIDE;
    case RICH_FSM_SLIDE_KICK: return NSTEP_SLIDE_KICK;
    case RICH_FSM_RUN:
    case RICH_FSM_STOP_RUN: return NSTEP_RUN;
    case RICH_FSM_STUN: return NSTEP_HIT;
    case RICH_FSM_STAND_IN_AIR: return NSTEP_WALK;
    case RICH_FSM_THROW_DAGGERS:
    case RICH_FSM_FLAME_WHIP:
    case RICH_FSM_HYDROSTORM: return NSTEP_CRASH;
    default: return NSTEP_STAND;
    }
}

/* --------------------------------------------------------------- physics */

static int fsm_solid_total(const RichFsm *f)
{
    if (f->solid_count != 0) return (int)f->solid_count;
    return f->use_flat_ground ? 1 : 0;
}

static void fsm_solid_at(const RichFsm *f, int i, RichFsmSolid *s)
{
    if (f->solid_count != 0) {
        *s = f->solids[i];
        return;
    }
    /* Synthetic floor far wider than the 1920px demo level. */
    s->x = -536870912;              /* -8192 px */
    s->y = f->flat_ground_y;
    s->w = 1073741824;              /* 16384 px */
    s->h = 16777216;                /* 256 px */
}

/* bodyBoxOf/hurtboxOf in Q16.  rich_hurt_place() is emitted as a pixel-space
 * helper (it adds RichHurtRow.x/y as raw units), so this module scales the
 * same rich_hurt[] rows by 65536 once instead of calling it with Q16 input. */
static RichHurtBox fsm_hurt_box(const RichFsm *f)
{
    uint8_t row = rich_anim_hurt(&f->anim);
    const RichHurtRow *r;
    RichHurtBox b;

    if (row >= RICH_ANIM_HURT_COUNT) row = 0;
    r = &rich_hurt[row];
    b.cx = f->x + (f->facing < 0 ? -(int32_t)r->x : (int32_t)r->x) * 65536;
    b.cy = f->y + (int32_t)r->y * 65536;
    b.halfW = (int16_t)((uint16_t)r->w * RICH_ANIM_HITBOX_SCALE);
    b.halfH = (int16_t)((uint16_t)r->h * RICH_ANIM_HITBOX_SCALE);
    return b;
}

/* bodyBoxOf: hurtbox half-extents, feet-anchored bottom, fallback 6x20. */
static void fsm_body_box(const RichFsm *f, int32_t *cx, int32_t *cy,
                         int32_t *half_w, int32_t *half_h)
{
    RichHurtBox hb = fsm_hurt_box(f);
    int32_t feet = f->y + (int32_t)FIX_24PX;
    int32_t hw = hb.halfW ? (int32_t)hb.halfW * 65536 : 6 * 65536;
    int32_t hh = hb.halfH ? (int32_t)hb.halfH * 65536 : 20 * 65536;
    *half_w = hw;
    *half_h = hh;
    *cx = hb.halfW ? hb.cx : f->x;
    *cy = feet - hh;
}

static int fsm_aabb_overlap(int32_t ax0, int32_t ay0, int32_t ax1, int32_t ay1,
                            int32_t bx0, int32_t by0, int32_t bx1, int32_t by1)
{
    return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
}

static void fsm_physics(RichFsm *f)
{
    RichFsmSolid s;
    int32_t cx, cy, hw, hh, x0, y0, x1, y1;
    int32_t left, right, up, down, mn;
    int n, i;

    /* Host-physics mode: SMW owns collision.  rich_fsm_sync() supplies x/y
     * and grounded before the next tick; landing transitions therefore trail
     * SotN physics by one tick (documented seam). */
    if (f->host_physics) return;

    n = fsm_solid_total(f);

    /* Depenetrate any pre-existing overlap before moving (engine.js:2127). */
    for (i = 0; i < n; i++) {
        fsm_solid_at(f, i, &s);
        fsm_body_box(f, &cx, &cy, &hw, &hh);
        x0 = cx - hw; x1 = cx + hw; y0 = cy - hh; y1 = cy + hh;
        if (!fsm_aabb_overlap(x0, y0, x1, y1, s.x, s.y, s.x + s.w, s.y + s.h))
            continue;
        left = x1 - s.x;
        right = (s.x + s.w) - x0;
        up = y1 - s.y;
        down = (s.y + s.h) - y0;
        mn = left;
        if (right < mn) mn = right;
        if (up < mn) mn = up;
        if (down < mn) mn = down;
        if (mn == down) {
            f->y += down;
        } else if (mn == up) {
            f->y -= up;
        } else if (mn == left) {
            f->x -= left;
            f->vx = 0;
        } else {
            f->x += right;
            f->vx = 0;
        }
    }

    /* X move + resolve. */
    f->x += f->vx;
    for (i = 0; i < n; i++) {
        int32_t rx;
        fsm_solid_at(f, i, &s);
        fsm_body_box(f, &cx, &cy, &hw, &hh);
        x0 = cx - hw; x1 = cx + hw; y0 = cy - hh; y1 = cy + hh;
        if (!fsm_aabb_overlap(x0, y0, x1, y1, s.x, s.y, s.x + s.w, s.y + s.h))
            continue;
        rx = cx - f->x;
        if (f->vx > 0) f->x = s.x - hw - rx;
        else if (f->vx < 0) f->x = s.x + s.w + hw - rx;
        f->vx = 0;
    }

    /* Y move + resolve. */
    f->y += f->vy;
    f->grounded = 0;
    for (i = 0; i < n; i++) {
        fsm_solid_at(f, i, &s);
        fsm_body_box(f, &cx, &cy, &hw, &hh);
        x0 = cx - hw; x1 = cx + hw; y0 = cy - hh; y1 = cy + hh;
        if (x0 < s.x + s.w && x1 > s.x && fsm_abs32(y1 - s.y) <= 655 &&
            f->vy >= 0 && y0 < s.y) {
            f->grounded = 1;
        }
    }
    for (i = 0; i < n; i++) {
        fsm_solid_at(f, i, &s);
        fsm_body_box(f, &cx, &cy, &hw, &hh);
        x0 = cx - hw; x1 = cx + hw; y0 = cy - hh; y1 = cy + hh;
        if (!fsm_aabb_overlap(x0, y0, x1, y1, s.x, s.y, s.x + s.w, s.y + s.h))
            continue;
        if (f->vy >= 0 && (y1 - s.y) < FIX_24PX) {
            int32_t bottom = cy + hh;
            f->y -= (bottom - s.y);
            f->grounded = 1;
        } else if (f->vy < 0) {
            int32_t top = cy - hh;
            f->y += (s.y + s.h) - top;
        } else {
            f->vy = 0;
        }
    }
    if (f->grounded && f->vy > 0) f->vy = 0;
}

/* ------------------------------------------------------------ enemy contact */

static void fsm_enemy_box(const RichFsm *f, int32_t *x0, int32_t *y0,
                          int32_t *x1, int32_t *y1)
{
    *x0 = f->enemy_cx - (int32_t)f->enemy_half_w * 65536;
    *x1 = f->enemy_cx + (int32_t)f->enemy_half_w * 65536;
    *y0 = f->enemy_bottom - (int32_t)f->enemy_half_h * 2 * 65536;
    *y1 = f->enemy_bottom;
}

static void fsm_touch_enemy(RichFsm *f)
{
    RichHurtBox hb;
    int32_t x0, y0, x1, y1;
    int32_t ex0, ey0, ex1, ey1;

    if (f->state == RICH_FSM_SLIDE || f->state == RICH_FSM_SLIDE_KICK ||
        f->state == RICH_FSM_BLADE_DASH || f->state == RICH_FSM_HIGH_JUMP)
        return;
    if (!f->enemy_enabled || f->enemy_dead) return;

    hb = fsm_hurt_box(f);
    x0 = hb.cx - (int32_t)hb.halfW * 65536;
    x1 = hb.cx + (int32_t)hb.halfW * 65536;
    y0 = hb.cy - (int32_t)hb.halfH * 65536;
    y1 = hb.cy + (int32_t)hb.halfH * 65536;
    fsm_enemy_box(f, &ex0, &ey0, &ex1, &ey1);
    if (!fsm_aabb_overlap(x0, y0, x1, y1, ex0, ey0, ex1, ey1)) return;
    if (f->state == RICH_FSM_STUN) return;

    /* Prototype stun + knockback (engine.js:3705-3733). */
    f->state = RICH_FSM_STUN;
    f->step_s = 0;
    fsm_set_anim(f, RICH_CLIP_STUN);
    f->unk46 = 0;
    f->unk44 = 0;
    f->vx = (f->x < f->enemy_cx ? -1 : 1) * (3 * 65536);
    f->vy = -98304; /* -1.5 */
    f->grounded = 0;
}

/* attackBoxOf + applySpecialHit (engine.js:2055-2073, 3662-3688). */
static void fsm_attack_box(const RichFsm *f, int32_t *cx, int32_t *cy,
                           int32_t *hw, int32_t *hh)
{
    uint8_t step = f->anim.step;
    uint8_t pose = rich_anim_pose(&f->anim);
    int32_t fx = f->facing < 0 ? -1 : 1;

    *hw = 0; *hh = 0; *cx = 0; *cy = 0;
    if (f->state == RICH_FSM_SLIDE) {
        if (step < 2 || step > 7) return;
        *cx = f->x + fx * (20 * 65536);
        *cy = f->y + 12 * 65536;
        *hw = 9 * 65536; *hh = 9 * 65536;
    } else if (f->state == RICH_FSM_SLIDE_KICK) {
        *cx = f->x + fx * (20 * 65536);
        *cy = f->y + (pose == 140 ? 0 : 12 * 65536);
        *hw = 9 * 65536; *hh = 9 * 65536;
    } else if (f->state == RICH_FSM_BLADE_DASH) {
        if (step > 18) return;
        *cx = f->x;
        *cy = f->y;
        *hw = 20 * 65536; *hh = 20 * 65536;
    } else if (f->state == RICH_FSM_HIGH_JUMP) {
        *cx = f->x + fx * (12 * 65536);
        *cy = f->y - 26 * 65536;
        *hw = 12 * 65536; *hh = 12 * 65536;
    }
}

static void fsm_apply_special_hit(RichFsm *f)
{
    int32_t cx, cy, hw, hh;
    int32_t ex0, ey0, ex1, ey1;
    int hit;

    if (f->state != RICH_FSM_SLIDE && f->state != RICH_FSM_SLIDE_KICK &&
        f->state != RICH_FSM_BLADE_DASH && f->state != RICH_FSM_HIGH_JUMP)
        return;
    fsm_attack_box(f, &cx, &cy, &hw, &hh);
    if (hw == 0 && hh == 0) return;
    if (!f->enemy_enabled) return;

    fsm_enemy_box(f, &ex0, &ey0, &ex1, &ey1);
    hit = fsm_aabb_overlap(cx - hw, cy - hh, cx + hw, cy + hh,
                           ex0, ey0, ex1, ey1);
    if (f->state == RICH_FSM_SLIDE_KICK) {
        if (hit) f->unk44 |= 0x80;
        /* else: sticky — mirrors live latch (richter_step.c) */
    }
    if (f->enemy_dead) return;
    if (hit && f->enemy_hitbox_state != 0 && !f->special_hit_done) {
        f->special_hit_done = 1;
        if (f->enemy_hp > 0) f->enemy_hp--;
        f->enemy_flash = 12;
        if (f->enemy_hp == 0) f->enemy_dead = 1;
    }
}

static uint8_t fsm_attack_box_id(const RichFsm *f)
{
    uint8_t step = f->anim.step;
    uint8_t pose = rich_anim_pose(&f->anim);

    if (f->state == RICH_FSM_WHIP) return 0; /* normal segment box 0..27 */
    if (f->state == RICH_FSM_SLIDE)
        return (step >= 2 && step <= 7) ? 2 : RICH_FSM_NO_ATTACK_BOX;
    if (f->state == RICH_FSM_SLIDE_KICK) return pose == 140 ? 3 : 4;
    if (f->state == RICH_FSM_BLADE_DASH)
        return step <= 18 ? 5 : RICH_FSM_NO_ATTACK_BOX;
    if (f->state == RICH_FSM_HIGH_JUMP) return 6;
    return RICH_FSM_NO_ATTACK_BOX;
}

/* -------------------------------------------------------------- actions */

static void fsm_do_jump(RichFsm *f, int moving, int from_run)
{
    if (moving) {
        fsm_set_anim(f, RICH_CLIP_JUMP_MOVE);
        f->vx = f->facing * (from_run ? FIX_RUN : FIX_WALK);
        f->unk44 = from_run ? 0x10 : 0;
    } else {
        fsm_set_anim(f, RICH_CLIP_JUMP_STAND);
        f->vx = 0;
        f->unk44 = 4;
    }
    f->state = RICH_FSM_JUMP;
    f->step_s = 0;
    f->vy = FIX_JUMP_VY;
    f->grounded = 0;
    f->jump_age = 0;
    f->fall_jump_timer = 0;
}

static void fsm_do_high_jump(RichFsm *f)
{
    fsm_set_anim(f, RICH_CLIP_HIGH_JUMP);
    f->state = RICH_FSM_HIGH_JUMP;
    f->step_s = 0;
    f->high_jump_timer = 0;
    f->vx = f->facing * FIX_WALK;
    f->vy = FIX_HIGH_JUMP_VY;
    f->grounded = 0;
    f->jump_age = 0;
    f->fall_jump_timer = 0;
    f->high_stage = 0;
    f->high_entry_tick = f->tick;
    f->special_hit_done = 0;
}

static void fsm_do_backflip(RichFsm *f, int32_t vy)
{
    f->vx = f->facing * (-FIX_BACKFLIP_VX);
    f->vy = vy;
    f->unk44 = (uint8_t)((f->unk44 | 0x0A) & ~0x04);
    f->state = RICH_FSM_BACKFLIP;
    f->step_s = 2;
    fsm_set_anim(f, RICH_CLIP_BACKFLIP);
    f->fall_jump_timer = 0;
}

static void fsm_do_slide_kick(RichFsm *f)
{
    f->state = RICH_FSM_SLIDE_KICK;
    f->step_s = 0;
    fsm_set_anim(f, RICH_CLIP_SLIDE_KICK);
    f->y -= 4 * 65536;
    f->vy = FIX_SLIDE_KICK_VY;
    f->vx = f->facing * FIX_SLIDE;
    f->unk44 = 0;
    f->special_hit_done = 0;
}

static void fsm_do_blade_dash(RichFsm *f)
{
    f->state = RICH_FSM_BLADE_DASH;
    f->step_s = 0;
    fsm_set_anim(f, RICH_CLIP_BLADE_DASH);
    f->vx = f->facing * FIX_BLADE_DASH_SPEED;
    f->vy = 0;
    f->special_hit_done = 0;
    f->unk46 = 5;
    f->blade_entry_tick = f->tick;
    f->fall_jump_timer = 0;
}

/* trySubweapon (engine.js:5613-5645).  1 = throw started this tick. */
static int fsm_try_subweapon(RichFsm *f, const RichFsmInput *in)
{
    uint8_t id, cost;

    if (!in->up) return 0;
    id = f->subweapon;
    if (id == 0 || id > 9) return 0;
    /* engine.js:5619 draws the Agunea grunt RNG before blueprint/chain/heart
     * guards; the port hook consumes it at the same point and stores it for
     * the spawn SFX when the throw succeeds. */
    RichSub_OnSubweaponAttempt(id);
    if (RICH_FSM_SUB_BLUEPRINT[id] == 0) return 0;
    if (f->projectile_live[id] >= RICH_FSM_SUB_CHAIN[id]) return 0;
    cost = rich_subweapon_cost(id);
    if (f->hearts < cost) return 0;
    if (f->unk72 && id != 9) return 0;
    if (!rich_spend(&f->hearts, cost)) return 0;
    if (f->unk72) return 0; /* engine deducts before the ceiling gate */
    f->pl_t10 = 4;
    f->unk46 = 3;
    f->step_s = 0x42;
    f->ev_spawn_subweapon = id;
    if (f->projectile_live[id] < 255) f->projectile_live[id]++;
    if (f->grounded) {
        f->state = RICH_FSM_STAND;
        fsm_set_anim(f, RICH_CLIP_SUBWEAPON_GROUND);
    } else {
        f->state = RICH_FSM_JUMP;
        fsm_set_anim(f, RICH_CLIP_SUBWEAPON_AIR);
        f->fall_jump_timer = 0;
    }
    return 1;
}

/* tryCrash (engine.js:5646-5724).  1 = crash started this tick. */
static int fsm_try_crash(RichFsm *f)
{
    uint8_t eq, crash_id, cost;

    eq = f->subweapon;
    crash_id = RICH_FSM_CRASH_ID[eq];
    if (eq == 3 && f->pl_t3 > 0) return 0;          /* holy water */
    if (eq == 6 && f->freeze_timer > 0) return 0;   /* stopwatch */
    cost = (eq == 0) ? RICH_FSM_NONE_CRASH_COST
                     : rich_subweapon_crash_cost(eq);
    if (f->hearts < cost) return 0;
    if (!rich_spend(&f->hearts, cost)) return 0;

    f->unk46 = 4;
    f->unk4e = 0;
    f->vx = 0;
    f->vy = 0;
    f->pl_t12 = 4;
    f->ev_spawn_crash = crash_id;

    switch (eq) {
    case 0: /* PL_W_NONE -> flame_whip */
        f->state = RICH_FSM_FLAME_WHIP;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_FLAME_WHIP);
        break;
    case 1: /* dagger rain */
        f->state = RICH_FSM_THROW_DAGGERS;
        f->step_s = 0;
        f->throw_timer = 0;
        fsm_set_anim(f, RICH_CLIP_THROW_DAGGERS);
        break;
    case 2: /* axe */
    case 4: /* cross */
        f->state = RICH_FSM_STAND_IN_AIR;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_STAND_IN_AIR);
        f->vy = f->unk72 ? 0 : -307200; /* -4.6875 */
        break;
    case 3: /* holy water */
        f->state = RICH_FSM_HYDROSTORM;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_FINGER_UP);
        break;
    case 5: /* bible */
    case 6: /* stopwatch */
        f->state = RICH_FSM_SUBWEAPON_CRASH;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_CRASH_BIBLE);
        break;
    default: /* rebound / vibhuti / agunea / unknown -> finger_up */
        f->state = RICH_FSM_SUBWEAPON_CRASH;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_FINGER_UP);
        break;
    }
    return 1;
}

/* checkBladeDashInput (engine.js:2678-2708). */
static void fsm_check_blade_combo(RichFsm *f, uint16_t pressed, uint16_t tapped)
{
    uint16_t pressed_dirs = pressed & PAD_DIRS;
    uint16_t fwd_bit = (f->facing < 0) ? PAD_LEFT : PAD_RIGHT;

    if (f->blade_stage == 0) {
        if (tapped == PAD_UP) {
            f->blade_timer = 20;
            f->blade_stage = 1;
        }
    } else if (f->blade_stage == 1) {
        if (pressed_dirs == PAD_DOWN) {
            f->blade_timer = 20;
            f->blade_stage = 2;
        } else if (--f->blade_timer == 0) {
            f->blade_stage = 0;
        }
    } else if (f->blade_stage == 2) {
        if (pressed_dirs == (uint16_t)(PAD_DOWN | fwd_bit)) {
            f->blade_timer = 20;
            f->blade_stage = 3;
        } else if (--f->blade_timer == 0) {
            f->blade_stage = 0;
        }
    } else if (f->blade_stage == 3) {
        uint8_t step;
        if (--f->blade_timer == 0) f->blade_stage = 0;
        step = fsm_native_step(f->state);
        if (step == NSTEP_STAND || step == NSTEP_WALK || step == NSTEP_CROUCH ||
            step == NSTEP_JUMP || step == NSTEP_FALL) {
            if (f->unk72) {
                f->blade_stage = 0;
            } else if (f->unk46 == 0 && (tapped & PAD_SQUARE)) {
                fsm_do_blade_dash(f);
            }
        }
    }
}

/* checkHighJumpInput (engine.js:2709-2730). */
static void fsm_check_high_combo(RichFsm *f, uint16_t tapped)
{
    if (f->high_stage == 0) {
        if ((tapped & PAD_DOWN) && f->pad_held_prev == 0) {
            f->high_timer = 16;
            f->high_stage = 1;
        }
    } else if (f->high_stage == 1) {
        if (tapped & PAD_UP) {
            f->high_timer = 16;
            f->high_stage = 2;
        } else if (--f->high_timer == 0) {
            f->high_stage = 0;
        }
    } else if (f->high_stage == 2) {
        if (f->high_timer && --f->high_timer == 0) {
            f->high_stage = 0;
        } else if ((tapped & PAD_CROSS) && f->unk46 == 0) {
            uint8_t step = fsm_native_step(f->state);
            int ok = (step == NSTEP_CROUCH || step == NSTEP_STAND ||
                      (step == NSTEP_JUMP && f->vy > 65536) ||
                      step == NSTEP_FALL);
            if (ok) {
                if (f->unk72) f->high_stage = 0;
                else {
                    fsm_do_high_jump(f);
                    f->high_stage = 0;
                }
            }
        }
    }
}

/* ------------------------------------------------------------- dispatch */

static void fsm_whip_lock(RichFsm *f, const RichFsmInput *in)
{
    /* stance switch while pose < 3 (engine.js:2897-2901) */
    if (f->grounded && f->anim.step < 3 && f->anim.clip == RICH_CLIP_WHIP_STAND &&
        in->down) {
        f->state = RICH_FSM_CROUCH;
        fsm_set_anim(f, RICH_CLIP_WHIP_CROUCH);
    } else if (f->grounded && f->anim.step < 3 &&
               f->anim.clip == RICH_CLIP_WHIP_CROUCH && !in->down) {
        f->state = RICH_FSM_STAND;
        fsm_set_anim(f, RICH_CLIP_WHIP_STAND);
    }
    fsm_advance(f);
    if (!f->grounded) {
        f->vy += FIX_GRAVITY_NORMAL;
        if (f->vy > FIX_MAX_FALL_VY) f->vy = FIX_MAX_FALL_VY;
    } else {
        f->vy = 0;
        f->vx = (f->vx * 4) / 5; /* engine *0.8; vx is 0 for every entry */
    }
    fsm_physics(f);

    if (f->anim.ended) {
        if (in->attack_held && f->step_s == 0x40) {
            uint8_t stance;
            if (!f->grounded) stance = 2;
            else if (f->anim.clip == RICH_CLIP_WHIP_CROUCH ||
                     f->state == RICH_FSM_CROUCH) stance = 1;
            else stance = 0;
            f->unk46 = 2;
            f->step_s = 0x41;
            if (stance == 2) fsm_set_anim(f, RICH_CLIP_BRANDISH_AIR);
            else if (stance == 1) fsm_set_anim(f, RICH_CLIP_BRANDISH_CROUCH);
            else fsm_set_anim(f, RICH_CLIP_BRANDISH_STAND);
            return;
        }
        f->unk46 = 0;
        if (!f->grounded) {
            f->state = RICH_FSM_JUMP;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_AIR_TAIL);
        } else if (f->anim.clip == RICH_CLIP_WHIP_CROUCH ||
                   (in->down && f->state == RICH_FSM_CROUCH)) {
            f->state = RICH_FSM_CROUCH;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_CROUCH_HOLD);
        } else {
            f->state = RICH_FSM_STAND;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_STAND);
        }
    }
    if (f->was_grounded && !f->grounded && !f->anim.ended &&
        f->state != RICH_FSM_FALL) {
        f->state = RICH_FSM_FALL;
        /* lock fall-off is native PL_S_JUMP, not RicSetFall (pl_collision.c:150-166) */
        f->fall_jump_timer = 0;
    }
    fsm_touch_enemy(f);
}

static void fsm_brandish_lock(RichFsm *f, const RichFsmInput *in)
{
    uint8_t pre_grounded;
    int32_t pre_vy;

    fsm_advance(f);
    f->vx = 0;
    if (!f->grounded) {
        f->vy += FIX_GRAVITY_NORMAL;
        if (f->vy > FIX_MAX_FALL_VY) f->vy = FIX_MAX_FALL_VY;
    }
    pre_grounded = f->grounded;
    pre_vy = f->vy;
    fsm_physics(f);
    if (!pre_grounded && f->grounded) {
        if (pre_vy > FIX_HARD_LAND_VY) {
            f->state = RICH_FSM_CROUCH;
            fsm_set_anim(f, RICH_CLIP_BRANDISH_CROUCH);
        } else {
            f->state = RICH_FSM_STAND;
            fsm_set_anim(f, RICH_CLIP_BRANDISH_STAND);
        }
        f->vy = 0;
    } else if (pre_grounded && !f->grounded) {
        f->state = RICH_FSM_JUMP;
        fsm_set_anim(f, RICH_CLIP_WHIP_AIR);
    }
    fsm_touch_enemy(f);
    if (!in->attack_held) {
        f->unk46 = 0;
        f->step_s = 0;
        if (!f->grounded) {
            f->state = RICH_FSM_JUMP;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_AIR_TAIL);
        } else if (f->anim.clip == RICH_CLIP_BRANDISH_CROUCH ||
                   f->state == RICH_FSM_CROUCH) {
            f->state = RICH_FSM_CROUCH;
            fsm_set_anim(f, RICH_CLIP_CROUCH_HOLD);
        } else {
            f->state = RICH_FSM_STAND;
            fsm_set_anim(f, RICH_CLIP_STAND);
        }
    }
}

static void fsm_subweapon_lock(RichFsm *f)
{
    fsm_advance(f);
    if (!f->grounded) {
        f->vy += FIX_GRAVITY_NORMAL;
        if (f->vy > FIX_MAX_FALL_VY) f->vy = FIX_MAX_FALL_VY;
    } else {
        f->vy = 0;
        f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
    }
    fsm_physics(f);
    if (f->anim.ended) {
        f->unk46 = 0;
        f->step_s = 0;
        if (!f->grounded) {
            f->state = RICH_FSM_JUMP;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_AIR_TAIL);
        } else {
            f->state = RICH_FSM_STAND;
            fsm_set_anim(f, RICH_CLIP_STAND);
        }
    }
    if (f->was_grounded && !f->grounded && !f->anim.ended &&
        f->state != RICH_FSM_FALL && f->state != RICH_FSM_JUMP) {
        f->state = RICH_FSM_FALL;
        /* lock fall-off is native PL_S_JUMP, not RicSetFall (pl_collision.c:150-166) */
        f->fall_jump_timer = 0;
    }
    fsm_touch_enemy(f);
}

static void fsm_crash_lock(RichFsm *f, const RichFsmInput *in)
{
    uint8_t crashed = f->state;

    if (crashed == RICH_FSM_THROW_DAGGERS) {
        if (f->step_s == 0) {
            f->throw_timer = 0x200;
            f->step_s = 1;
        } else {
            if (in->left && !in->right) f->facing = -1;
            else if (in->right && !in->left) f->facing = 1;
            if (--f->throw_timer == 0) {
                f->unk46 = 0;
                f->unk4e = 1;
                f->state = RICH_FSM_STAND;
                f->step_s = 0;
                fsm_set_anim(f, RICH_CLIP_STAND);
            }
        }
        if (in->jump_tapped && f->unk46 == 4) {
            fsm_do_jump(f, 0, 0);
            f->unk46 = 0;
            f->unk4e = 1;
            f->throw_timer = 0;
        } else if (!f->grounded && f->unk46 == 4) {
            f->state = RICH_FSM_FALL;
            f->fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
            fsm_set_anim(f, RICH_CLIP_FALL);
            f->vy = FIX_FALL_INIT_VY;
            f->unk46 = 0;
            f->unk4e = 1;
            f->throw_timer = 0;
        }
        if (f->unk46 == 4) fsm_advance(f);
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (crashed == RICH_FSM_STAND_IN_AIR) {
        if (f->step_s == 0) {
            f->vy += 14336; /* 0x3800/65536 */
            if (f->vy > 0) {
                f->vy = 0;
                f->step_s = 1;
            }
        } else if (f->latch_at_tick_start) {
            f->unk46 = 0;
            f->state = RICH_FSM_JUMP;
            f->step_s = 0;
            f->unk44 = 0;
            fsm_set_anim(f, RICH_CLIP_AIR_TAIL);
        }
        if (f->unk72) f->vy = 0;
        if (f->unk46 == 4) fsm_advance(f);
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (crashed == RICH_FSM_FLAME_WHIP) {
        if (f->anim.ended || !f->grounded) {
            int airborne = (!f->grounded && !f->anim.ended);
            f->unk46 = 0;
            f->poison_timer = 0x800;
            if (airborne) {
                f->state = RICH_FSM_FALL;
                f->fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
                fsm_set_anim(f, RICH_CLIP_FALL);
            } else {
                f->state = RICH_FSM_STAND;
                f->step_s = 0;
                fsm_set_anim(f, RICH_CLIP_STAND);
            }
        } else {
            fsm_advance(f);
        }
        if (!f->grounded && f->unk46 == 4) f->vy += FIX_GRAVITY_NORMAL;
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (crashed == RICH_FSM_HYDROSTORM) {
        if (f->anim.ended) {
            f->unk46 = 0;
            f->state = RICH_FSM_STAND;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_STAND);
        } else if (!f->grounded) {
            f->unk46 = 0;
            f->state = RICH_FSM_FALL;
            f->fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
            fsm_set_anim(f, RICH_CLIP_FALL);
        } else {
            fsm_advance(f);
        }
        if (f->unk46 == 4 && !f->grounded) f->vy += FIX_GRAVITY_NORMAL;
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    /* generic subweapon crash: latch-only or airborne, never anim timeout */
    if (f->latch_at_tick_start) {
        f->unk46 = 0;
        f->state = RICH_FSM_STAND;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_STAND);
    } else if (!f->grounded) {
        f->unk46 = 0;
        f->state = RICH_FSM_FALL;
        f->fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
        fsm_set_anim(f, RICH_CLIP_FALL);
    } else {
        fsm_advance(f);
    }
    if (f->unk46 == 4 && !f->grounded) f->vy += FIX_GRAVITY_NORMAL;
    fsm_physics(f);
    fsm_touch_enemy(f);
}

static void fsm_stun_state(RichFsm *f)
{
    fsm_advance(f);
    f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
    if (!f->grounded) f->vy += FIX_GRAVITY_NORMAL;
    fsm_physics(f);
    if (f->grounded) f->vy = 0;
    if (f->anim.ended) {
        f->state = RICH_FSM_STAND;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_STAND);
    }
    fsm_touch_enemy(f);
}

static void fsm_slide_kick_state(RichFsm *f, const RichFsmInput *in)
{
    int32_t prev_vx;

    if ((in->attack_held || in->attack_tapped) && (f->unk44 & 0x80)) {
        fsm_do_backflip(f, FIX_SLIDE_KICK_BOUNCE_VY);
        fsm_physics(f);
        return;
    }
    fsm_advance(f);
    prev_vx = f->vx;
    f->vx = fsm_move_toward(f->vx, 0, 4096); /* 0.0625 */
    if ((prev_vx < 0 && in->right) || (prev_vx > 0 && in->left)) {
        f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
    }
    f->vy += FIX_SLIDE_KICK_GRAVITY;
    if (f->vy > FIX_MAX_FALL_VY) f->vy = FIX_MAX_FALL_VY;
    fsm_physics(f);
    if (f->grounded) {
        int32_t nvx = f->vx / 2;
        f->facing = (int8_t)-f->facing;
        f->state = RICH_FSM_CROUCH;
        f->step_s = 4;
        fsm_set_anim(f, RICH_CLIP_LAND_RUN);
        f->vx = nvx;
        f->vy = 0;
        f->fall_jump_timer = 0;
    } else if ((f->vx < 0 && (f->vx > -FIX_SLIDE_KICK_TURN_SPEED || f->vx == 0)) ||
               (f->vx > 0 && (f->vx < FIX_SLIDE_KICK_TURN_SPEED || f->vx == 0))) {
        f->facing = (int8_t)-f->facing;
        f->vx /= 2;
        f->state = RICH_FSM_SLIDE_KICK_AIR;
        f->step_s = 2;
        fsm_set_anim(f, RICH_CLIP_SLIDE_KICK_AIR);
        f->unk44 = 0x0A;
        f->fall_jump_timer = 0;
    } else if (f->anim.ended) {
        f->state = RICH_FSM_FALL;
        fsm_set_anim(f, RICH_CLIP_FALL);
        f->fall_jump_timer = 0;
    }
    fsm_apply_special_hit(f);
}

static void fsm_blade_dash_state(RichFsm *f)
{
    if (f->blade_entry_tick != f->tick) fsm_advance(f);
    f->vx = fsm_move_toward(f->vx, 0, FIX_BLADE_DASH_DECEL);
    if (f->grounded) f->vy = 0;
    fsm_physics(f);
    fsm_apply_special_hit(f);
    if (f->anim.ended) {
        f->unk46 = 0;
        f->state = RICH_FSM_STAND;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_STAND);
        f->vx = 0;
        f->fall_jump_timer = 0;
        if (!f->grounded) {
            f->state = RICH_FSM_FALL;
            f->fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
            fsm_set_anim(f, RICH_CLIP_FALL);
            f->vy = FIX_FALL_INIT_VY;
        }
    } else if (!f->grounded && f->anim.step >= 18) {
        f->unk46 = 0;
        f->state = RICH_FSM_FALL;
        f->fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
        fsm_set_anim(f, RICH_CLIP_FALL);
        f->vx = 0;
        f->vy = FIX_FALL_INIT_VY;
    }
}

static void fsm_airborne(RichFsm *f, const RichFsmInput *in, int want)
{
    RichAnim *a = &f->anim;
    int32_t land_vy, land_vx;

    if (f->state == RICH_FSM_HIGH_JUMP) {
        f->high_jump_timer++;
        if (f->step_s == 0) {
            if (f->high_jump_timer > 28) {
                f->step_s = 1;
                f->vy = FIX_HIGH_JUMP_RESET_VY;
            }
        } else if (f->step_s == 1) {
            f->vy += FIX_HIGH_JUMP_GRAVITY;
            if (f->vy > FIX_HIGH_JUMP_EXIT_VY) {
                f->state = RICH_FSM_FALL;
                f->fall_jump_timer = 0;
                fsm_set_anim(f, RICH_CLIP_FALL);
            }
        } else if (f->step_s == 2) {
            if (f->high_jump_timer > 4) {
                f->state = RICH_FSM_FALL;
                f->fall_jump_timer = 0;
                fsm_set_anim(f, RICH_CLIP_FALL);
            }
        }
    } else if (f->state == RICH_FSM_JUMP ||
               f->state == RICH_FSM_SLIDE_KICK_AIR) {
        int32_t g = FIX_GRAVITY_NORMAL;
        if (f->vy < FIX_3_8PX && f->vy > FIX_NEG_1_8PX && f->jump_held)
            g = FIX_GRAVITY_JUMP_HOLD;
        f->vy += g;
    } else {
        f->vy += FIX_GRAVITY_NORMAL;
    }
    if (f->vy > FIX_MAX_FALL_VY) f->vy = FIX_MAX_FALL_VY;

    if (want != 0) {
        int32_t target = want * (f->unk44 == 0x10 ? FIX_RUN : FIX_WALK);
        f->vx = fsm_move_toward(f->vx, target, FIX_DECEL_AIR);
    } else {
        f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_AIR);
    }

    if ((f->state == RICH_FSM_JUMP || f->state == RICH_FSM_SLIDE_KICK_AIR) &&
        f->vy > 0 && f->anim.clip != RICH_CLIP_FALL) {
        f->state = RICH_FSM_FALL;
        f->fall_jump_timer = 0;
        fsm_set_anim(f, RICH_CLIP_FALL);
    }
    if (!(f->state == RICH_FSM_HIGH_JUMP && f->high_entry_tick == f->tick))
        fsm_advance(f);
    if (f->anim.ended && (f->state == RICH_FSM_BACKFLIP ||
                          f->state == RICH_FSM_SLIDE_KICK_AIR)) {
        f->state = RICH_FSM_FALL;
        f->fall_jump_timer = 0;
        fsm_set_anim(f, RICH_CLIP_FALL);
    }

    land_vy = f->vy;
    (void)land_vy;
    land_vx = f->vx;
    {
        int was_falling_fast = f->vy > FIX_HARD_LAND_VY;
        fsm_physics(f);
        if (f->grounded) {
            f->vy = 0;
            if (fsm_abs32(land_vx) > FIX_1_5PX) {
                f->state = RICH_FSM_CROUCH;
                f->step_s = 4;
                fsm_set_anim(f, RICH_CLIP_LAND_RUN);
            } else if (was_falling_fast) {
                f->state = RICH_FSM_CROUCH;
                f->step_s = 4;
                fsm_set_anim(f, RICH_CLIP_CROUCH_HARD);
            } else if (in->down) {
                f->state = RICH_FSM_CROUCH;
                f->step_s = 0;
                fsm_set_anim(f, RICH_CLIP_CROUCH_HOLD);
            } else if (want != 0) {
                f->state = RICH_FSM_WALK;
                f->step_s = 0;
                fsm_set_anim(f, RICH_CLIP_WALK);
            } else {
                f->state = RICH_FSM_STAND;
                f->step_s = 0;
                fsm_set_anim(f, RICH_CLIP_STAND);
            }
            f->unk44 = 0;
            f->jump_age = 0;
            f->fall_jump_timer = 0;
        } else {
            int air_special = (f->state == RICH_FSM_JUMP ||
                               f->state == RICH_FSM_SLIDE_KICK_AIR ||
                               f->state == RICH_FSM_HIGH_JUMP ||
                               f->state == RICH_FSM_BACKFLIP);
            if (!air_special && f->state != RICH_FSM_FALL) {
                f->fall_jump_timer = (f->state == RICH_FSM_SLIDE) ? 0 : RICH_FSM_FALL_JUMP_WINDOW;
                f->state = RICH_FSM_FALL;
                fsm_set_anim(f, RICH_CLIP_FALL);
                if (f->vy < FIX_FALL_INIT_VY) f->vy = FIX_FALL_INIT_VY;
            }
            {
                int air_jump_family = (f->state == RICH_FSM_JUMP ||
                                       f->state == RICH_FSM_SLIDE_KICK_AIR ||
                                       f->state == RICH_FSM_FALL ||
                                       f->state == RICH_FSM_BACKFLIP);
                if (air_jump_family && in->high_jump_tapped) {
                    fsm_do_high_jump(f);
                } else if (air_jump_family && in->blade_dash_tapped) {
                    fsm_do_blade_dash(f);
                } else if ((f->state == RICH_FSM_JUMP ||
                            f->state == RICH_FSM_SLIDE_KICK_AIR) &&
                           a->step < 2 && f->jump_age <= 11 && in->jump_tapped) {
                    fsm_do_backflip(f, FIX_BACKFLIP_VY);
                } else if (f->state == RICH_FSM_FALL && f->fall_jump_timer > 0 &&
                           in->jump_tapped) {
                    fsm_do_jump(f, want != 0, 0);
                } else if (in->attack_tapped && f->state != RICH_FSM_HIGH_JUMP) {
                    if (f->unk46 == 0 && in->up && fsm_try_subweapon(f, in)) {
                        /* subweapon lock latched */
                    } else {
                        f->state = RICH_FSM_JUMP;
                        f->step_s = 0x40;
                        f->unk46 = 1;
                        fsm_set_anim(f, RICH_CLIP_WHIP_AIR);
                        f->ev_spawn_whip = 1;
                        f->fall_jump_timer = 0;
                    }
                }
            }
        }
    }
    fsm_apply_special_hit(f);
    fsm_touch_enemy(f);
}

static void fsm_crouch_state(RichFsm *f, const RichFsmInput *in, int want)
{
    if (in->high_jump_tapped) {
        fsm_do_high_jump(f);
        fsm_physics(f);
        fsm_apply_special_hit(f);
        fsm_touch_enemy(f);
        return;
    }
    if (in->blade_dash_tapped) {
        fsm_do_blade_dash(f);
        fsm_physics(f);
        fsm_apply_special_hit(f);
        return;
    }
    if (in->down && in->jump_tapped) {
        f->state = RICH_FSM_SLIDE;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_SLIDE);
        f->vx = f->facing * FIX_SLIDE;
        f->special_hit_done = 0;
        fsm_advance(f);
        fsm_physics(f);
        fsm_apply_special_hit(f);
        fsm_touch_enemy(f);
        return;
    }
    if (in->jump_tapped) {
        fsm_do_jump(f, want != 0, 0);
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (in->attack_tapped) {
        if (f->unk46 == 0 && in->up && fsm_try_subweapon(f, in)) {
            fsm_physics(f);
            fsm_touch_enemy(f);
            return;
        }
        if (in->crash_tapped && fsm_try_crash(f)) {
            fsm_physics(f);
            fsm_touch_enemy(f);
            return;
        }
        f->unk46 = 1;
        f->step_s = 0x40;
        fsm_set_anim(f, RICH_CLIP_WHIP_CROUCH);
        f->vx = 0;
        f->ev_spawn_whip = 1;
        fsm_advance(f);
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (in->crash_tapped && fsm_try_crash(f)) {
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (in->down) {
        if (f->anim.clip == RICH_CLIP_CROUCH_IN ||
            f->anim.clip == RICH_CLIP_CROUCH_HARD ||
            f->anim.clip == RICH_CLIP_LAND_RUN) {
            fsm_advance(f);
            if (f->anim.ended) {
                fsm_set_anim(f, RICH_CLIP_CROUCH_HOLD);
                f->step_s = 0;
            }
        } else {
            fsm_advance(f);
            if (f->anim.ended) fsm_set_anim(f, RICH_CLIP_CROUCH_HOLD);
        }
        f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
    } else {
        int recovery = (f->anim.clip == RICH_CLIP_LAND_RUN ||
                        f->anim.clip == RICH_CLIP_CROUCH_HARD);
        if (recovery && !f->anim.ended) {
            fsm_advance(f);
            f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
        } else if (want != 0) {
            f->state = RICH_FSM_WALK;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_WALK);
            fsm_advance(f);
        } else {
            f->state = RICH_FSM_STAND;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_STAND_UP);
            fsm_advance(f);
            if (f->state == RICH_FSM_STAND &&
                f->anim.clip == RICH_CLIP_STAND_UP && f->anim.ended)
                fsm_set_anim(f, RICH_CLIP_STAND);
        }
    }
    fsm_physics(f);
    fsm_touch_enemy(f);
}

static void fsm_slide_state(RichFsm *f, const RichFsmInput *in)
{
    if (in->crash_tapped && fsm_try_crash(f)) {
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    fsm_advance(f);
    f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
    if (in->jump_tapped && f->anim.step < 5) {
        fsm_do_slide_kick(f);
    } else if (in->down && in->jump_tapped) {
        f->state = RICH_FSM_SLIDE;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_SLIDE);
        f->vx = f->facing * FIX_SLIDE;
        f->special_hit_done = 0;
    } else if (f->anim.ended) {
        f->state = RICH_FSM_STAND;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_STAND);
    }
    fsm_physics(f);
    if (!f->grounded && f->state == RICH_FSM_SLIDE) {
        f->state = RICH_FSM_FALL;
        f->fall_jump_timer = 0;
        fsm_set_anim(f, RICH_CLIP_FALL);
        f->vy = FIX_FALL_INIT_VY;
    }
    fsm_apply_special_hit(f);
    fsm_touch_enemy(f);
}

static void fsm_grounded(RichFsm *f, const RichFsmInput *in, int want)
{
    f->vy = 0;

    if (f->state == RICH_FSM_STAND || f->state == RICH_FSM_WALK ||
        f->state == RICH_FSM_RUN) {
        if (in->high_jump_tapped) {
            fsm_do_high_jump(f);
            fsm_physics(f);
            f->high_jump_timer++;
            fsm_apply_special_hit(f);
            fsm_touch_enemy(f);
            return;
        }
        if (in->blade_dash_tapped) {
            fsm_do_blade_dash(f);
            fsm_physics(f);
            fsm_apply_special_hit(f);
            return;
        }
    }

    if (in->crash_tapped && (f->state == RICH_FSM_STAND ||
                             f->state == RICH_FSM_WALK ||
                             f->state == RICH_FSM_RUN)) {
        if (fsm_try_crash(f)) {
            fsm_physics(f);
            fsm_touch_enemy(f);
            return;
        }
    }

    if ((f->state == RICH_FSM_STAND || f->state == RICH_FSM_WALK ||
         f->state == RICH_FSM_RUN) && in->down && in->jump_tapped) {
        f->state = RICH_FSM_SLIDE;
        f->step_s = 0;
        fsm_set_anim(f, RICH_CLIP_SLIDE);
        f->vx = f->facing * FIX_SLIDE;
        f->special_hit_done = 0;
        fsm_advance(f);
        fsm_physics(f);
        fsm_apply_special_hit(f);
        fsm_touch_enemy(f);
        return;
    }

    if (f->state == RICH_FSM_SLIDE) {
        fsm_slide_state(f, in);
        return;
    }
    if (f->state == RICH_FSM_CROUCH) {
        fsm_crouch_state(f, in, want);
        return;
    }

    /* Shared stand/walk/run checks: JUMP -> ATTACK -> CROUCH. */
    if (in->jump_tapped) {
        fsm_do_jump(f, want != 0, f->state == RICH_FSM_RUN);
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (in->attack_tapped) {
        if (f->unk46 == 0 && in->up && fsm_try_subweapon(f, in)) {
            fsm_physics(f);
            fsm_touch_enemy(f);
            return;
        }
        f->state = RICH_FSM_STAND;
        f->unk46 = 1;
        f->step_s = 0x40;
        fsm_set_anim(f, RICH_CLIP_WHIP_STAND);
        f->vx = 0;
        f->ev_spawn_whip = 1;
        fsm_advance(f);
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }
    if (in->down && !in->jump_tapped) {
        int was_run = (f->state == RICH_FSM_RUN);
        f->state = RICH_FSM_CROUCH;
        f->step_s = 1;
        fsm_set_anim(f, RICH_CLIP_CROUCH_IN);
        if (was_run) f->vx = 0;
        fsm_advance(f);
        fsm_physics(f);
        fsm_touch_enemy(f);
        return;
    }

    if (f->state == RICH_FSM_STAND) {
        if (want != 0) {
            f->state = RICH_FSM_WALK;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_WALK);
            f->vx = want * FIX_WALK;
        } else if (f->unk46 == 0 && in->up) {
            if (f->anim.clip != RICH_CLIP_PRESS_UP) {
                f->step_s = 1;
                fsm_set_anim(f, RICH_CLIP_PRESS_UP);
            } else {
                fsm_advance(f);
            }
            f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
        } else {
            if (f->anim.clip == RICH_CLIP_PRESS_UP)
                fsm_set_anim(f, RICH_CLIP_STAND);
            fsm_advance(f);
            if (f->anim.clip == RICH_CLIP_STAND_UP && f->anim.ended)
                fsm_set_anim(f, RICH_CLIP_STAND);
            f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
        }
    } else if (f->state == RICH_FSM_WALK) {
        if (want == 0) {
            f->state = RICH_FSM_STAND;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_STAND);
            f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
        } else {
            fsm_advance(f);
            f->vx = want * FIX_WALK;
        }
    } else if (f->state == RICH_FSM_RUN) {
        if (want == 0 || f->vx * want < 0) {
            f->state = RICH_FSM_STOP_RUN;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_STOP_RUN);
            fsm_advance(f);
        } else {
            fsm_advance(f);
            f->vx = want * FIX_RUN;
        }
    } else if (f->state == RICH_FSM_STOP_RUN) {
        fsm_advance(f);
        f->vx = fsm_move_toward(f->vx, 0, FIX_DECEL_GROUND);
        if (f->anim.ended) {
            f->state = RICH_FSM_STAND;
            f->step_s = 0;
            fsm_set_anim(f, RICH_CLIP_STAND);
        }
    } else {
        f->state = RICH_FSM_STAND;
        fsm_set_anim(f, RICH_CLIP_STAND);
    }

    fsm_physics(f);
    if (!f->grounded) {
        f->state = RICH_FSM_FALL;
        f->fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
        fsm_set_anim(f, RICH_CLIP_FALL);
        f->vy = FIX_FALL_INIT_VY;
    }
    fsm_touch_enemy(f);
}

/* --------------------------------------------------------------- public */

void rich_fsm_init(RichFsm *f, uint8_t hearts, uint8_t subweapon)
{
    if (!f) return;
    fsm_zero(f);
    f->x = 120 * 65536;
    f->y = 436 * 65536;
    f->facing = 1;
    f->grounded = 1;
    f->was_grounded = 1;
    f->use_flat_ground = 1;
    f->flat_ground_y = 460 * 65536;
    f->host_physics = 0;
    f->state = RICH_FSM_STAND;
    f->step_s = 0;
    f->unk46 = 0;
    f->unk44 = 0;
    f->fall_jump_timer = 0;
    f->hearts = hearts;
    f->subweapon = subweapon;
    f->double_tap_dir = 0;
    f->anim.clip = RICH_CLIP_STAND;
    f->anim.step = 0;
    f->anim.ended = 0;
    f->anim.time = 0;
}

void rich_fsm_set_flat_ground(RichFsm *f, int32_t y_q16)
{
    if (!f) return;
    f->flat_ground_y = y_q16;
    f->use_flat_ground = 1;
    f->solids = 0;
    f->solid_count = 0;
}

void rich_fsm_set_solids(RichFsm *f, const RichFsmSolid *solids, uint16_t count)
{
    if (!f) return;
    f->solids = solids;
    f->solid_count = count;
    f->use_flat_ground = (count == 0);
}

void rich_fsm_set_position(RichFsm *f, int32_t x_q16, int32_t y_q16)
{
    if (!f) return;
    f->x = x_q16;
    f->y = y_q16;
}

void rich_fsm_set_enemy(RichFsm *f, uint8_t enabled, int32_t cx_q16,
                        int32_t bottom_q16, uint16_t half_w, uint16_t half_h,
                        uint8_t hp, uint8_t hitbox_state)
{
    if (!f) return;
    f->enemy_enabled = enabled;
    f->enemy_cx = cx_q16;
    f->enemy_bottom = bottom_q16;
    f->enemy_half_w = half_w;
    f->enemy_half_h = half_h;
    f->enemy_hp = hp;
    f->enemy_hitbox_state = hitbox_state;
    f->enemy_dead = 0;
    f->enemy_flash = 0;
}

void rich_fsm_sync(RichFsm *f, int32_t x_q16, int32_t y_q16, uint8_t grounded)
{
    if (!f) return;
    f->x = x_q16;
    f->y = y_q16;
    f->grounded = grounded ? 1 : 0;
}

void rich_fsm_hurt_center_q16(const RichFsm *f, int32_t *cx_q16, int32_t *cy_q16)
{
    RichHurtBox b;
    if (!f) {
        if (cx_q16) *cx_q16 = 0;
        if (cy_q16) *cy_q16 = 0;
        return;
    }
    b = fsm_hurt_box(f);
    if (cx_q16) *cx_q16 = b.cx;
    if (cy_q16) *cy_q16 = b.cy;
}

void rich_fsm_projectile_end(RichFsm *f, uint8_t plw)
{
    if (!f) return;
    if (plw > 9) return;
    if (f->projectile_live[plw] > 0) f->projectile_live[plw]--;
}

void rich_fsm_crash_latch(RichFsm *f)
{
    if (!f) return;
    f->unk4e = 1;
}

const char *rich_fsm_state_name(uint8_t state)
{
    if (state >= RICH_FSM_STATE_COUNT) return 0;
    return RICH_FSM_STATE_NAMES[state];
}

void rich_fsm_step(RichFsm *f, const RichFsmInput *in, RichFsmOut *out)
{
    uint16_t pressed = 0, tapped = 0;
    int want;

    if (!f || !in) return;

    f->ev_spawn_whip = 0;
    f->ev_spawn_subweapon = 0;
    f->ev_spawn_crash = 0;

    f->tick++;
    f->jump_held = in->jump_held ? 1 : 0;
    f->agunea_held = (in->up && in->attack_held) ? 1 : 0;

    if (in->left) pressed |= PAD_LEFT;
    if (in->right) pressed |= PAD_RIGHT;
    if (in->down) pressed |= PAD_DOWN;
    if (in->up) pressed |= PAD_UP;
    if (in->attack_held || in->attack_tapped) pressed |= PAD_SQUARE;
    if (in->jump_held || in->jump_tapped) pressed |= PAD_CROSS;

    tapped = pressed & (uint16_t)(f->pad_held_prev ^ pressed);
    if (in->left_tapped) tapped |= PAD_LEFT;
    if (in->right_tapped) tapped |= PAD_RIGHT;
    if (in->down_tapped) tapped |= PAD_DOWN;
    if (in->up_tapped) tapped |= PAD_UP;
    if (in->attack_tapped) tapped |= PAD_SQUARE;
    if (in->jump_tapped) tapped |= PAD_CROSS;

    fsm_check_blade_combo(f, pressed, tapped);
    fsm_check_high_combo(f, tapped);
    f->pad_held_prev = pressed;

    if (f->run_timer > 0) f->run_timer--;
    if (f->double_tap_timer > 0) f->double_tap_timer--;
    if (!f->grounded) f->jump_age++;
    if (f->fall_jump_timer > 0) f->fall_jump_timer--;

    if (f->freeze_timer > 0) f->freeze_timer--;
    if (f->poison_timer > 0) f->poison_timer--;
    if (f->pl_t10 > 0) f->pl_t10--;
    if (f->pl_t12 > 0) f->pl_t12--;
    if (f->pl_t3 > 0) f->pl_t3--;
    f->latch_at_tick_start = f->unk4e;

    /* Facing follows held direction unless locked/attacking/skidding. */
    if (f->unk46 == 0 && f->state != RICH_FSM_STUN &&
        f->state != RICH_FSM_SLIDE && f->state != RICH_FSM_SLIDE_KICK &&
        f->state != RICH_FSM_BLADE_DASH && f->state != RICH_FSM_BACKFLIP &&
        f->state != RICH_FSM_STOP_RUN) {
        if (in->left && !in->right) f->facing = -1;
        else if (in->right && !in->left) f->facing = 1;
    }

    /* Double-tap run (engine.js:2871-2883). */
    {
        int can_double = (f->unk46 == 0 && f->grounded &&
                          (f->state == RICH_FSM_STAND ||
                           f->state == RICH_FSM_WALK));
        if ((in->left_tapped || in->right_tapped) && can_double) {
            int8_t dir = in->left_tapped ? -1 : 1;
            if (f->double_tap_dir == dir && f->double_tap_timer > 0) {
                f->state = RICH_FSM_RUN;
                fsm_set_anim(f, RICH_CLIP_RUN);
                f->run_timer = 40;
            }
            f->double_tap_dir = dir;
            f->double_tap_timer = 12;
        }
    }

    f->was_grounded = f->grounded;

    if (f->unk46 == 1) {
        fsm_whip_lock(f, in);
    } else if (f->unk46 == 2) {
        fsm_brandish_lock(f, in);
    } else if (f->unk46 == 3) {
        fsm_subweapon_lock(f);
    } else if (f->unk46 == 4) {
        fsm_crash_lock(f, in);
    } else if (f->state == RICH_FSM_STUN) {
        fsm_stun_state(f);
    } else if (f->state == RICH_FSM_SLIDE_KICK) {
        fsm_slide_kick_state(f, in);
    } else if (f->state == RICH_FSM_BLADE_DASH) {
        fsm_blade_dash_state(f);
    } else if (!f->grounded) {
        want = (in->left ? -1 : 0) + (in->right ? 1 : 0);
        fsm_airborne(f, in, want);
    } else {
        want = (in->left ? -1 : 0) + (in->right ? 1 : 0);
        fsm_grounded(f, in, want);
    }

    if (!out) return;
    out->vx_q16 = f->vx;
    out->vy_q16 = f->vy;
    out->spawn_whip = f->ev_spawn_whip;
    out->spawn_subweapon = f->ev_spawn_subweapon;
    out->spawn_crash = f->ev_spawn_crash;
    out->hurt_row = rich_anim_hurt(&f->anim);
    out->pose = rich_anim_pose(&f->anim);
    out->clip = f->anim.clip;
    out->clip_loops = (rich_clip_meta[out->clip].mode == RICH_ANIM_LOOP) ? 1 : 0;
    out->clip_ticks = rich_clips[out->clip].ticks;
    out->attack_box_id = fsm_attack_box_id(f);
    out->facing = f->facing;
    out->state = f->state;
    out->step_s = f->step_s;
    out->unk46 = f->unk46;
    out->anim_step = f->anim.step;
    out->anim_ended = f->anim.ended;
    out->grounded = f->grounded;
    out->hearts = f->hearts;
    out->subweapon = f->subweapon;
    out->x_q16 = f->x;
    out->y_q16 = f->y;

    out->override_vx = 1;
    if (f->state == RICH_FSM_STAND || f->state == RICH_FSM_WALK ||
        f->state == RICH_FSM_JUMP || f->state == RICH_FSM_FALL ||
        f->state == RICH_FSM_SLIDE_KICK_AIR)
        out->override_vx = 0;
    out->override_vy = f->grounded ? 0 : 1;
}

#endif /* RICHTER_PORT */
