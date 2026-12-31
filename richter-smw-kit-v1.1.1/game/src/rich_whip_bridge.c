#ifdef RICHTER_PORT
#include "rich_whip_bridge.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "richter_anim.h"
#include "spawn_exact.h"
#include "step2_exact.h"
#include "update2_exact.h"
#include "step1_exact.h"
#include "aim_exact.h"
#include "arm_exact.h"
#include "rng_exact.h"
#include "gte_exact.h"
#include "rich_flame_fx.h"

/* Canonical Q16 rope (chain 0..7 + midpoints 8..14) and step-1 view.
 * The brief names these s_whip/s_whip_live in richter_step.c; the
 * implementation keeps the storage here and richter_step.c passes the
 * s_out/s_fsm/fin pointers to the tick below. */
static u2_whip s_whip;
static uint8_t s_whip_live;
static Step1Whip s_whip_s1;
static ArmState s_arm;
static PsxRng s_rng;
static uint8_t s_rng_ready;
static int32_t s_origin_x_q16, s_origin_y_q16;

static uint32_t rich_whip_rand(void *ctx)
{
  return PsxRng_Next((PsxRng *)ctx);
}

/* u2 seg-step seam: adapt T05 Step2_SegStep to u2's callback shape. */
static void rich_whip_seg_step(u2_whip *w, int32_t i,
                               int32_t aimFx, int32_t aimFy,
                               int32_t pose, int32_t poseTimer,
                               int32_t facing, void *rng)
{
  Step2Ctx ctx;
  Step2Seg seg;
  Step2Seg anchorSeg;
  const Step2Seg *anchor = NULL;
  if (!w) return;
  ctx.rngCtx = rng;
  ctx.rand = rich_whip_rand;
  ctx.rcos = Gte_Rcos;
  ctx.rsin = Gte_Rsin;
  ctx.ratan2 = Gte_Ratan2;
  ctx.whipRandDraws = 0;
  seg.fx = w->segs[i].fx;
  seg.fy = w->segs[i].fy;
  seg.pfx = w->segs[i].pfx;
  seg.pfy = w->segs[i].pfy;
  seg.vx = w->segs[i].vx;
  seg.vy = w->segs[i].vy;
  seg.x = w->segs[i].x;
  seg.y = w->segs[i].y;
  seg.unk8C = w->segs[i].unk8C;
  if (i > 0) {
    anchorSeg.fx = w->segs[i - 1].fx;
    anchorSeg.fy = w->segs[i - 1].fy;
    anchorSeg.pfx = w->segs[i - 1].pfx;
    anchorSeg.pfy = w->segs[i - 1].pfy;
    anchorSeg.vx = w->segs[i - 1].vx;
    anchorSeg.vy = w->segs[i - 1].vy;
    anchorSeg.x = w->segs[i - 1].x;
    anchorSeg.y = w->segs[i - 1].y;
    anchorSeg.unk8C = w->segs[i - 1].unk8C;
    anchor = &anchorSeg;
  }
  Step2_SegStep(&ctx, &seg, anchor, i, aimFx, aimFy, pose, poseTimer, facing);
  w->segs[i].fx = seg.fx;
  w->segs[i].fy = seg.fy;
  w->segs[i].pfx = seg.pfx;
  w->segs[i].pfy = seg.pfy;
  w->segs[i].vx = seg.vx;
  w->segs[i].vy = seg.vy;
  w->segs[i].x = seg.x;
  w->segs[i].y = seg.y;
  w->segs[i].unk8C = seg.unk8C;
}

static const char *rich_whip_state_str(uint8_t st)
{
  const char *s = rich_fsm_state_name(st);
  return s ? s : "stand";
}

static const char *rich_whip_clip_str(uint8_t clip)
{
  if (clip >= RICH_ANIM_CLIP_COUNT) return "stand";
  return rich_clip_names[clip].name ? rich_clip_names[clip].name : "stand";
}

static void rich_whip_sync_u2_to_s1_fields(void)
{
  s_whip_s1.life = s_whip.life;
  s_whip_s1.tick = s_whip.tick;
  s_whip_s1.unkA6 = s_whip.unkA6;
  s_whip_s1.unk88 = s_whip.unk88;
  s_whip_s1.unk8C = s_whip.unk8C;
  s_whip_s1.unk84 = s_whip.unk84;
  s_whip_s1.aim = s_whip.aim;
  s_whip_s1.step = (uint8_t)s_whip.step;
  s_whip_s1.active = s_whip.active;
}

static void rich_whip_sync_s1_to_u2_fields(void)
{
  s_whip.life = s_whip_s1.life;
  s_whip.tick = s_whip_s1.tick;
  s_whip.unkA6 = s_whip_s1.unkA6;
  s_whip.unk88 = s_whip_s1.unk88;
  s_whip.unk8C = s_whip_s1.unk8C;
  s_whip.unk84 = s_whip_s1.unk84;
  s_whip.aim = s_whip_s1.aim;
  s_whip.step = (int32_t)s_whip_s1.step;
  s_whip.active = s_whip_s1.active;
}

/* Entry sync (u2 -> s1): integer px, so the first step-1 displacement is
 * the one-tick step (fx>>16)-(pfx>>16), not the spawn-to-current jump.
 * Engine L2935 zeroes velocities here; positions/kind are the seam. */
static void rich_whip_copy_u2_to_s1(void)
{
  int i;
  for (i = 0; i < 8; i++) {
    s_whip_s1.seg[i].fx = s_whip.segs[i].fx;
    s_whip_s1.seg[i].fy = s_whip.segs[i].fy;
    s_whip_s1.seg[i].pfx = s_whip.segs[i].pfx;
    s_whip_s1.seg[i].pfy = s_whip.segs[i].pfy;
    s_whip_s1.seg[i].x = (double)(s_whip.segs[i].fx >> 16);
    s_whip_s1.seg[i].y = (double)(s_whip.segs[i].fy >> 16);
    s_whip_s1.seg[i].px = (double)(s_whip.segs[i].pfx >> 16);
    s_whip_s1.seg[i].py = (double)(s_whip.segs[i].pfy >> 16);
    s_whip_s1.seg[i].vx = 0.0;
    s_whip_s1.seg[i].vy = 0.0;
  }
}

static void rich_whip_copy_s1_to_u2(void)
{
  int i;
  for (i = 0; i < 8; i++) {
    s_whip.segs[i].fx = s_whip_s1.seg[i].fx;
    s_whip.segs[i].fy = s_whip_s1.seg[i].fy;
    s_whip.segs[i].pfx = s_whip_s1.seg[i].pfx;
    s_whip.segs[i].pfy = s_whip_s1.seg[i].pfy;
    s_whip.segs[i].x = s_whip_s1.seg[i].fx >> 16;
    s_whip.segs[i].y = s_whip_s1.seg[i].fy >> 16;
  }
  for (i = 8; i < 15; i++) {
    int32_t ax = s_whip.segs[i - 8].fx + s_whip.segs[i - 7].fx;
    int32_t ay = s_whip.segs[i - 8].fy + s_whip.segs[i - 7].fy;
    s_whip.segs[i].fx = ax >> 1;
    s_whip.segs[i].fy = ay >> 1;
    s_whip.segs[i].pfx = s_whip.segs[i].fx;
    s_whip.segs[i].pfy = s_whip.segs[i].fy;
    s_whip.segs[i].x = s_whip.segs[i].fx >> 16;
    s_whip.segs[i].y = s_whip.segs[i].fy >> 16;
    s_whip.segs[i].vx = 0;
    s_whip.segs[i].vy = 0;
  }
}

static int32_t rich_whip_pose_timer(int32_t pose, int32_t animTime)
{
  int32_t dur;
  if (pose < 0 || pose >= SPAWN_HAND_TABLE_LEN) return 0;
  dur = SPAWN_WHIP_STEP_DURATIONS[pose];
  if (animTime < 0 || animTime > dur) return 0;
  return dur - animTime;
}

static void rich_whip_do_spawn(const RichFsmOut *out, const RichFsm *fsm)
{
  SpawnWhip tmp;
  SpawnPlayer p;
  int32_t ticks28;
  int i;
  p.x = (double)out->x_q16 / 65536.0;
  p.y = (double)out->y_q16 / 65536.0;
  p.facing = (int32_t)out->facing;
  p.animStep = (int32_t)out->anim_step;
  p.state = rich_whip_state_str(out->state);
  p.animKey = rich_whip_clip_str(out->clip);
  p.poisonTimer = (int32_t)fsm->poison_timer;
  ticks28 = spawnAnimTotalTicks(SPAWN_WHIP_STEP_DURATIONS, SPAWN_HAND_TABLE_LEN);
  spawnCreateWhip(&tmp, &p, ticks28);
  for (i = 0; i < 15; i++) {
    s_whip.segs[i].fx = tmp.segs[i].fx;
    s_whip.segs[i].fy = tmp.segs[i].fy;
    s_whip.segs[i].pfx = tmp.segs[i].pfx;
    s_whip.segs[i].pfy = tmp.segs[i].pfy;
    s_whip.segs[i].vx = 0;
    s_whip.segs[i].vy = 0;
    s_whip.segs[i].x = tmp.segs[i].fx >> 16;
    s_whip.segs[i].y = tmp.segs[i].fy >> 16;
    s_whip.segs[i].unk8C = tmp.segs[i].unk8C;
    s_whip.segs[i].hit = 0;
  }
  s_whip.life = tmp.life;
  s_whip.tick = tmp.tick;
  s_whip.unkA6 = tmp.unkA6;
  s_whip.unk88 = tmp.unk88;
  s_whip.unk8C = tmp.unk8C;
  s_whip.unk84 = tmp.unk84;
  s_whip.aim = tmp.aim;
  s_whip.step = tmp.step;
  s_whip.active = tmp.active;
  s_whip.flame = tmp.flame;
  Step1_Init(&s_whip_s1);
  for (i = 0; i < 8; i++) {
    s_whip_s1.seg[i].fx = tmp.segs[i].fx;
    s_whip_s1.seg[i].fy = tmp.segs[i].fy;
    s_whip_s1.seg[i].pfx = tmp.segs[i].pfx;
    s_whip_s1.seg[i].pfy = tmp.segs[i].pfy;
    s_whip_s1.seg[i].x = (double)(tmp.segs[i].fx >> 16);
    s_whip_s1.seg[i].y = (double)(tmp.segs[i].fy >> 16);
    s_whip_s1.seg[i].px = s_whip_s1.seg[i].x;
    s_whip_s1.seg[i].py = s_whip_s1.seg[i].y;
    s_whip_s1.seg[i].vx = 0.0;
    s_whip_s1.seg[i].vy = 0.0;
    s_whip_s1.seg[i].hit = 0;
  }
  s_whip_s1.unk84 = tmp.unk84;
  s_whip_s1.unkA6 = tmp.unkA6;
  s_whip_s1.unk8C = tmp.unk8C;
  s_whip_s1.unk88 = tmp.unk88;
  s_whip_s1.aim = tmp.aim;
  s_whip_s1.life = tmp.life;
  s_whip_s1.tick = tmp.tick;
  s_whip_s1.active = tmp.active;
  s_whip_s1.step = (uint8_t)tmp.step;
  memset(&s_arm, 0, sizeof(s_arm));
  RichFlame_BridgeResetLatches(); /* C10: latches only, pools survive */
  s_whip_live = 1;
}

static void rich_whip_brandish_mutate(const RichFsmOut *out)
{
  int i;
  s_whip.step = 1;
  s_whip.unk88 = (out->facing < 0) ? 3 : 2;
  s_whip.unk8C = 0x600;
  s_whip.unk84 = 0;
  s_whip.aim = 0;
  for (i = 0; i < 15; i++) {
    s_whip.segs[i].vx = 0;
    s_whip.segs[i].vy = 0;
  }
  rich_whip_copy_u2_to_s1();
  s_whip_s1.step = 1;
  s_whip_s1.unk88 = s_whip.unk88;
  s_whip_s1.unk8C = s_whip.unk8C;
  s_whip_s1.unk84 = 0;
  s_whip_s1.aim = 0;
  s_arm.active = 1;
  s_arm.aim = 0;
  s_arm.facing = (int32_t)out->facing;
  s_arm.x = out->x_q16;
  s_arm.y = out->y_q16;
  {
    ArmPlayerView pv;
    pv.facing = (int32_t)out->facing;
    pv.x = out->x_q16;
    pv.y = out->y_q16;
    pv.grounded = (int)out->grounded;
    pv.state = rich_whip_state_str(out->state);
    pv.animKey = rich_whip_clip_str(out->clip);
    s_arm.stance = arm_stance_from_player(&pv);
    s_arm.animCurFrame = arm_neutral_frame(s_arm.stance,
        s_arm.facing < 0 ? ARM_FACING_LEFT : ARM_FACING_RIGHT);
  }
}

void rich_whip_bridge_reset(void)
{
  memset(&s_whip, 0, sizeof(s_whip));
  s_whip_live = 0;
  s_origin_x_q16 = 0;
  s_origin_y_q16 = 0;
  Step1_Init(&s_whip_s1);
  memset(&s_arm, 0, sizeof(s_arm));
  PsxRng_Init(&s_rng);
  s_rng_ready = 1;
  RichFlame_Reset();
}

void rich_whip_bridge_tick(const RichFsmOut *out,
                           const RichFsm *fsm,
                           const RichFsmInput *fin)
{
  int isStep1;
  if (!out || !fsm) return;
  if (!s_rng_ready) rich_whip_bridge_reset();
  RichFlame_Tick(rich_whip_rand, &s_rng); /* C2: before spawn/live early-returns */
  /* Origin for body-relative draw mapping (set before spawn so both agree). */
  s_origin_x_q16 = out->x_q16;
  s_origin_y_q16 = out->y_q16;
  if (out->spawn_whip && !s_whip_live) {
    rich_whip_do_spawn(out, fsm);
    return;
  }
  if (!s_whip_live) return;
  if (s_whip.active == 0) {
    s_whip_live = 0;
    s_arm.active = 0;
    return;
  }
  if (out->unk46 == 2 && s_whip.step == 2) {
    rich_whip_brandish_mutate(out);
  }
  isStep1 = (out->unk46 == 2 || s_whip.step == 1);
  if (isStep1) {
    Step1Player sp;
    AimExactInput ain;
    int32_t s0;
    int ox, oy;
    double aimX, aimY;
    double px, py;
    AimExactStance stance;
    int32_t ffx[8], ffy[8];
    int bi;
    const char *st = rich_whip_state_str(out->state);
    const char *ak = rich_whip_clip_str(out->clip);
    rich_whip_sync_u2_to_s1_fields();
    if (fin) {
      ain.up = (uint8_t)(fin->up != 0);
      ain.down = (uint8_t)(fin->down != 0);
      ain.left = (uint8_t)(fin->left != 0);
      ain.right = (uint8_t)(fin->right != 0);
    } else {
      ain.up = 0; ain.down = 0; ain.left = 0; ain.right = 0;
    }
    s0 = (int32_t)AimExact_AimFromInput(ain, (uint8_t)s_whip_s1.unk88,
                                        (uint8_t)s_whip_s1.aim);
    if (s0 < 0) s0 = 0;
    if (s0 > 8) s0 = 8;
    if ((st && strcmp(st, "crouch") == 0) ||
        (ak && strcmp(ak, "brandish_crouch") == 0)) {
      stance = AIM_STANCE_CROUCH;
    } else if (!out->grounded ||
               (ak && strcmp(ak, "brandish_air") == 0)) {
      stance = AIM_STANCE_AIR;
    } else {
      stance = AIM_STANCE_STAND;
    }
    AimExact_AimOffset(stance, (int8_t)out->facing, (uint8_t)s0, &ox, &oy);
    px = (double)out->x_q16 / 65536.0;
    py = (double)out->y_q16 / 65536.0;
    aimX = px + (double)ox;
    aimY = py + (double)oy;
    sp.x = px;
    sp.y = py;
    sp.facing = (int32_t)out->facing;
    sp.unk46 = (int32_t)out->unk46;
    /* C1/C9: brandish check on pre-step unk88, anchors = s1 segs pre-step. */
    for (bi = 0; bi < 8; bi++) { ffx[bi] = s_whip_s1.seg[bi].fx; ffy[bi] = s_whip_s1.seg[bi].fy; }
    RichFlame_BrandishTick(s_whip.flame, s_whip_s1.unk88, ffx, ffy, rich_whip_rand, &s_rng);
    Step1_TickStandalone(&s_whip_s1, &sp, s0, aimX, aimY);
    rich_whip_copy_s1_to_u2();
    rich_whip_sync_s1_to_u2_fields();
    if (s_whip.active == 0) {
      s_whip_live = 0;
      s_arm.active = 0;
      return;
    }
    if (s_arm.active) {
      ArmPlayerView pv;
      ArmWhipView wv;
      pv.facing = (int32_t)out->facing;
      pv.x = out->x_q16;
      pv.y = out->y_q16;
      pv.grounded = (int)out->grounded;
      pv.state = rich_whip_state_str(out->state);
      pv.animKey = rich_whip_clip_str(out->clip);
      wv.active = 1;
      wv.step = s_whip.step;
      wv.aim = s_whip.aim;
      arm_update(&s_arm, &pv, &wv, s0);
    }
  } else {
    u2_player_snap snap;
    SpawnPlayer hp;
    double hx, hy;
    int rc;
    int32_t ffx[8], ffy[8];
    int bi;
    const char *st = rich_whip_state_str(out->state);
    const char *ak = rich_whip_clip_str(out->clip);
    hp.x = (double)out->x_q16 / 65536.0;
    hp.y = (double)out->y_q16 / 65536.0;
    hp.facing = (int32_t)out->facing;
    hp.animStep = (int32_t)out->anim_step;
    hp.state = st;
    hp.animKey = ak;
    hp.poisonTimer = (int32_t)fsm->poison_timer;
    spawnHandAnchor(&hp, &hx, &hy);
    snap.xq16 = out->x_q16;
    snap.yq16 = out->y_q16;
    snap.facing = (int32_t)out->facing;
    snap.animStep = (int32_t)out->anim_step;
    snap.animTime = (int32_t)fsm->anim.time;
    snap.poseTimer = rich_whip_pose_timer((int32_t)out->anim_step,
                                          (int32_t)fsm->anim.time);
    snap.handFx = spawnRoundQ16(hx);
    snap.handFy = spawnRoundQ16(hy);
    snap.unk46 = (int32_t)out->unk46;
    snap.crouchTable = (uint8_t)spawnIsCrouch(st, ak);
    snap.flame = s_whip.flame;
    /* C9: crack anchors = s_whip.segs pre-u2_update (end of last tick). */
    for (bi = 0; bi < 8; bi++) { ffx[bi] = s_whip.segs[bi].fx; ffy[bi] = s_whip.segs[bi].fy; }
    RichFlame_CrackTick(s_whip.flame, (int)snap.animStep, snap.poseTimer, ffx, ffy, rich_whip_rand, &s_rng);
    rc = u2_update(&s_whip, &snap, rich_whip_seg_step, &s_rng);
    if (rc == U2_DEAD) {
      s_whip_live = 0;
      s_arm.active = 0;
    }
  }
}

int rich_step_whip_segs(int32_t fx[15], int32_t fy[15],
                        int32_t *step, int32_t *aim, int32_t *arm_frame)
{
  int i;
  if (!s_whip_live) {
    if (fx) for (i = 0; i < 15; i++) fx[i] = 0;
    if (fy) for (i = 0; i < 15; i++) fy[i] = 0;
    if (step) *step = 0;
    if (aim) *aim = 0;
    if (arm_frame) *arm_frame = 0;
    return 0;
  }
  if (fx) for (i = 0; i < 15; i++) fx[i] = s_whip.segs[i].fx;
  if (fy) for (i = 0; i < 15; i++) fy[i] = s_whip.segs[i].fy;
  if (step) *step = s_whip.step;
  if (aim) *aim = s_whip.aim;
  if (arm_frame) *arm_frame = s_arm.active ? (int32_t)s_arm.animCurFrame : 0;
  return 1;
}

int rich_step_whip_arm(int32_t *x_q16, int32_t *y_q16,
                       int32_t *facing, int32_t *frame)
{  if (!s_arm.active) {
    if (x_q16) *x_q16 = 0;
    if (y_q16) *y_q16 = 0;
    if (facing) *facing = 0;
    if (frame) *frame = 0;
    return 0;
  }
  if (x_q16) *x_q16 = s_arm.x;
  if (y_q16) *y_q16 = s_arm.y;
  if (facing) *facing = s_arm.facing;
  if (frame) *frame = (int32_t)s_arm.animCurFrame;
  return 1;
}

int rich_step_whip_flame(void) {
  return (s_whip_live && s_whip.flame) ? 1 : 0;
}

void rich_whip_bridge_origin(int32_t *x_q16, int32_t *y_q16)
{
  if (x_q16) *x_q16 = s_origin_x_q16;
  if (y_q16) *y_q16 = s_origin_y_q16;
}

#endif /* RICHTER_PORT */
