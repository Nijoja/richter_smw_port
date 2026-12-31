/* rich_flame_fx.c - BP_20 emitted flames + BP_EMBERS bursts (transcribes
 * session19 engine.js spawnWhipFlame/updateWhipFire/updateWhip flame block,
 * S19:894-975, 2275-2320). Cosmetic only: no hit tests, no per-particle SFX. */
#include "rich_flame_fx.h"

#ifdef RICHTER_PORT

#include <string.h>

#include "rich_whip_sprites.h" /* RICH_FIRE_TILES (even frames uploaded) */
#include "rich_subweapon.h"    /* RichSub_FlameHomeBlocked (C3 guard) */

void SmwCopyToVram(uint16_t, const uint8_t *, int); /* holy precedent */

static RichFlame s_flame[RICH_FLAME_MAX];
static RichFlameEmber s_ember[RICH_FLAME_MAX_EMBER];
static uint8_t s_spawned[8];
static uint8_t s_armed[15];
static int32_t s_prevAim;
static int s_armIndex, s_armTimer;

static const int32_t kPoseTimer[8] = { 16, 14, 12, 10, 8, 6, 4, 2 }; /* D_80155C78[0..7] */
static const uint8_t kOrder[15] = { 0, 8, 1, 9, 2, 10, 3, 11, 4, 12, 5, 13, 6, 14, 7 };
static const uint16_t kHome[4] = { 0x160u, 0x162u, 0x164u, 0x166u }; /* bank-1 cells 24..27 (C13: slots, not byte addrs) */
static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u };
/* 1-px ember tile: index-1 pixel at (0,0) (plane0 row0 byte0=0x80). */
static const uint8_t kEmberTile[32] = { 0x80 };

static void flame_spawn_one(int32_t fx, int32_t fy, RichFlameRng rng, void *ctx)
{
  uint32_t r = rng(ctx); /* draw FIRST even when pool full (stream sync) */
  int i;
  for (i = 0; i < RICH_FLAME_MAX; i++) {
    if (!s_flame[i].active) {
      s_flame[i].active = 1;
      s_flame[i].emberDone = 0;
      s_flame[i].t = 0;
      s_flame[i].fx = fx;
      s_flame[i].fy = fy;
      s_flame[i].vy = (int32_t)(r & 0x3FFFu) - 0x10000;
      return;
    }
  }
}

/* C11: engine variant 0 (1x1, unkA=3, no fade, cap-16 kill) implemented;
 * the whip-fire.json 4x4/fade description is a different variant. */
static void ember_burst(const RichFlame *f, int32_t prevFy, RichFlameRng rng, void *ctx)
{
  int k;
  for (k = 0; k < 8; k++) {
    uint32_t j1 = rng(ctx), j2 = rng(ctx), j3 = rng(ctx), j4 = rng(ctx); /* all draws consumed */
    int i;
    for (i = 0; i < RICH_FLAME_MAX_EMBER; i++) {
      if (!s_ember[i].active) {
        int32_t ex = (f->fx >> 16) + (int32_t)(j1 & 0xFu) - 7;
        int32_t ey = (prevFy >> 16) - (int32_t)(j2 & 0xFu);
        s_ember[i].active = 1;
        s_ember[i].t = 0;
        s_ember[i].cap = 16;
        s_ember[i].delay = (int32_t)(j4 & 0xFu) + 16;
        s_ember[i].fx = ex << 16;
        s_ember[i].fy = ey << 16;
        s_ember[i].vy = -49152 - (int32_t)(j3 & 0x7FFFu);
        break;
      }
    }
  }
}

void RichFlame_Tick(RichFlameRng rng, void *ctx)
{
  int i;
  for (i = 0; i < RICH_FLAME_MAX; i++) {
    RichFlame *f = &s_flame[i];
    int32_t prevFy;
    int32_t fr;
    if (!f->active) continue;
    prevFy = f->fy;
    f->fy += f->vy;
    f->t++;
    fr = (f->t >> 1) > 7 ? 7 : (f->t >> 1);
    if (!f->emberDone && fr == 5 && (f->t & 1u)) {
      f->emberDone = 1;
      if (rng(ctx) & 1u) ember_burst(f, prevFy, rng, ctx);
    }
    if (f->t >= 16) f->active = 0;
  }
  for (i = 0; i < RICH_FLAME_MAX_EMBER; i++) {
    RichFlameEmber *e = &s_ember[i];
    if (!e->active) continue;
    if (e->t == 0) { e->t = 1; continue; } /* allocate-only tick */
    e->fy += e->vy;
    e->t++;
    if (--e->cap <= 0) { e->active = 0; continue; }
    if (--e->delay < 0) e->active = 0; /* unreachable by construction (C15) */
  }
}

void RichFlame_CrackTick(int flame, int animStep, int32_t poseTimer,
                         const int32_t fx[8], const int32_t fy[8],
                         RichFlameRng rng, void *ctx)
{
  int i;
  if (!flame || animStep != 6) return;
  for (i = 0; i < 8; i++) {
    if (!s_spawned[i] && poseTimer == kPoseTimer[i]) {
      s_spawned[i] = 1;
      flame_spawn_one(fx[i], fy[i], rng, ctx);
    }
  }
}

void RichFlame_BrandishTick(int flame, int32_t unk88Pre,
                            const int32_t fx[8], const int32_t fy[8],
                            RichFlameRng rng, void *ctx)
{
  int i;
  if (!flame) return;
  /* C1: trigger compares the PRE-step unk88 (last tick's s0) against the
   * latch (init 0, session19 undefined|0), not this tick's new aim. */
  if (unk88Pre != s_prevAim) { s_prevAim = unk88Pre; s_armIndex = 0; s_armTimer = 15; }
  if (s_armTimer > 0) {
    if (s_armIndex < 15) s_armed[kOrder[s_armIndex]] = 4;
    s_armIndex++;
    s_armTimer--;
  }
  for (i = 0; i < 8; i += 2) {
    if (s_armed[i] > 0) { s_armed[i] = 0; flame_spawn_one(fx[i], fy[i], rng, ctx); }
  }
}

void RichFlame_Reset(void)
{
  memset(s_flame, 0, sizeof(s_flame));
  memset(s_ember, 0, sizeof(s_ember));
  memset(s_spawned, 0, sizeof(s_spawned));
  memset(s_armed, 0, sizeof(s_armed));
  s_prevAim = 0;
  s_armIndex = 0;
  s_armTimer = 0;
}

void RichFlame_BridgeResetLatches(void)
{
  /* C10: latches + walk only; pools survive rope death / re-attack. */
  memset(s_spawned, 0, sizeof(s_spawned));
  memset(s_armed, 0, sizeof(s_armed));
  s_prevAim = 0;
  s_armIndex = 0;
  s_armTimer = 0;
}

int RichFlame_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_FLAME_MAX; i++)
    if (s_flame[i].active) n++;
  return n;
}

int RichFlame_EmberCount(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_FLAME_MAX_EMBER; i++)
    if (s_ember[i].active) n++;
  return n;
}

int RichFlame_SlotActive(int i)
{
  if (i < 0 || i >= RICH_FLAME_MAX) return 0;
  return s_flame[i].active ? 1 : 0;
}

int32_t RichFlame_SlotFx(int i)
{
  if (i < 0 || i >= RICH_FLAME_MAX) return 0;
  return s_flame[i].fx;
}

int32_t RichFlame_SlotFy(int i)
{
  if (i < 0 || i >= RICH_FLAME_MAX) return 0;
  return s_flame[i].fy;
}

uint8_t RichFlame_SlotT(int i)
{
  if (i < 0 || i >= RICH_FLAME_MAX) return 0;
  return s_flame[i].t;
}

int RichFlame_SlotActiveEmber(int i)
{
  if (i < 0 || i >= RICH_FLAME_MAX_EMBER) return 0;
  return s_ember[i].active ? 1 : 0;
}

int32_t RichFlame_SlotFxEmber(int i)
{
  if (i < 0 || i >= RICH_FLAME_MAX_EMBER) return 0;
  return s_ember[i].fx;
}

int32_t RichFlame_SlotFyEmber(int i)
{
  if (i < 0 || i >= RICH_FLAME_MAX_EMBER) return 0;
  return s_ember[i].fy;
}

void RichFlame_Upload(void)
{
  int c, k;
  if (!RichFlame_Count() && !RichFlame_EmberCount()) return;
  if (RichSub_FlameHomeBlocked()) return; /* C3/C4: never clobber live weapon art */
  for (c = 0; c < 4; c++) {
    for (k = 0; k < 4; k++) {
      SmwCopyToVram((uint16_t)(0x6000u + ((kHome[c] + kOff[k]) << 4)),
                    RICH_FIRE_TILES[c * 8 + k], 32); /* even frames 0/2/4/6; odd via hflip */
    }
  }
  SmwCopyToVram((uint16_t)(0x6000u + (RICH_FLAME_EMBER_HOME << 4)), kEmberTile, 32);
}

#endif /* RICHTER_PORT */
