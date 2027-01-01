/* rich_stopwatch_crash.c - Stopwatch crash (id 27, PLW 6 crash):
 * E57 controller, 4x E55 watches, 2x E58 timers per watch, BP4
 * embers.  See rich_stopwatch_crash.h for the full spec, tick
 * absolutes (births T+1/+18/+35/+52, latch event T+27, FSM exit
 * T+28, freeze clear T+584), the freeze-hook design, render plan
 * and the mandatory integration contract.
 *
 * Transcription sources (session19 engine.js is the executable
 * spec; native 319C4.c agrees except the deleted S15 paths):
 *   spawn/post/updateStopwatch 4236-4250, 4650-4895; controller/
 *   timer 5038-5063; controller spawn 4274-4280; factory pipeline
 *   4030-4089 (entity-created factories skip their creation tick).
 * Crash ending per session19 S15: step 4 -> 5 always (normal strip
 * + BP4 embers); native step4->7 + E64 sparkle + E65 lightning are
 * intentionally absent (budgeted, never uploaded/drawn).
 */
#ifdef RICHTER_PORT
#include "rich_stopwatch_crash.h"

#include <string.h>

#include "rich_subweapon.h"          /* RICH_SUB_HOME_FIRST */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_subweapon_art.h"      /* stopwatch_frames/tiles/pal */
#include "rich_oam_alloc.h"          /* RichOam_AllocLow, RichOam_WriteEx */
#include "rich_palette.h"            /* RichPal_Register */
#include "rich_agunea_draw.h"        /* RichAgDraw_LastEntries */
#include "rich_agunea_math_tables.h" /* RICH_AG_RCOS/RSIN (session19 tables) */
#include "richter_sfx.h"             /* RichSfxPlay */

/* Bridges declared locally, mirroring rich_axe_crash.c practice. */
void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

#define SW_Q16_ONE          65536
#define SW_SLOT_LO          ((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u) /* 0x52 */
#define SW_SLOT_HI          0x1FFu
#define SW_HUD_LO           0x1EAu    /* HUD icon span 0x1EA..0x1FF: never */
#define SW_PEND_WATCH       0u
#define SW_PEND_TIMER       1u
#define SW_PEND_EMBER       2u
#define SW_STREAM_BODY      0u
#define SW_STREAM_DIGIT     1u
#define SW_STREAM_STRIP     2u

/* ---- state ------------------------------------------------------------ */

typedef struct SwCast {
  uint8_t  active;
  uint16_t castId;
  uint8_t  lastIndex;   /* session19 world.swLastIndex for this cast */
  uint8_t  latched;     /* rich_fsm_crash_latch already issued */
} SwCast;

typedef struct SwCtrl {
  uint8_t  active;
  uint8_t  step;        /* 2..8 */
  uint8_t  crashIndex;  /* next watch index to queue (1..4) */
  uint16_t castId;
  int16_t  timer;       /* wait counter for even steps */
  int32_t  x_q16, y_q16;/* frozen at creation (player pos at T) */
  int8_t   facing;
  uint32_t born, done, serial;
} SwCtrl;

typedef struct SwWatch {
  uint8_t  active;
  uint8_t  step;        /* 1..7 */
  uint8_t  crashIndex;  /* 1..4 */
  uint16_t castId;
  int8_t   swFacing;    /* own facing, hysteresis state */
  uint8_t  sw90;        /* RNG reseed latch */
  uint8_t  sw92;        /* tens-digit arm (never set live) */
  uint8_t  fixValid;
  int32_t  sw84;        /* Q16 accumulator (signed, wraps) */
  int32_t  sw88;        /* Q16 velocity */
  int32_t  sw80;        /* s16 angle */
  int32_t  sw82;        /* growth percent */
  int32_t  sw7E;        /* digit cadence counter */
  int32_t  swT;         /* digit timer / strip timer */
  int32_t  fixX, fixY;  /* Q16 lerp state (authoritative) */
  int32_t  x_q16, y_q16;
  uint32_t born, done, serial;
  /* Visual record (recomputed by every post). */
  int32_t  drawX, drawY;         /* body centre, world px */
  int32_t  halfW, halfH;
  uint8_t  digitHidden;
  int32_t  digit;                /* swT % 10 */
  int32_t  digitCX, digitCY;     /* units box centre (ax, py), world px */
  int32_t  digitBoxW, digitBoxH;
  uint8_t  stripOn, stripFlash;
  int32_t  stripFw, stripFh;
  uint16_t stripClutRec;         /* 0x17F / 0x15F record (verify C5) */
  /* Bake caches (RAM only; VRAM rewritten every active frame). */
  uint8_t  bodyKeyValid, bodyBucket, bodyHw, bodyHh, bodyFacingLeft;
  uint8_t  bodyTiles[4][4][32];
  uint8_t  digitKeyValid, digitVal, digitBoxWc, digitBoxHc;
  uint8_t  digitTiles[4][4][32];
} SwWatch;

typedef struct SwTimer {
  uint8_t  active;
  uint8_t  step;        /* 1..3 */
  uint8_t  crashIndex;  /* owning watch index */
  uint8_t  sub;         /* 0 = A (W+1), 1 = B (W+3) */
  uint8_t  latchEligible;
  uint16_t castId;
  int32_t  timer;       /* unk7C wedge incoming value 0..24 */
  uint32_t born, done, serial;
} SwTimer;

typedef struct SwEmber {
  uint8_t  active;
  int32_t  x_q16, y_q16, vy_q16;
  int32_t  life;        /* generic decoration timer, 31 */
  uint32_t born, done, serial;
} SwEmber;

typedef struct SwPend {
  uint8_t  active;
  uint8_t  kind;        /* SW_PEND_* */
  uint8_t  crashIndex;
  uint8_t  sub;
  uint16_t castId;
  int8_t   facing;
  uint32_t due;         /* s_now tick to materialise */
  uint32_t factSerial;  /* creation order (factories run reverse) */
  int32_t  x_q16, y_q16;
} SwPend;

typedef struct SwMap {
  uint8_t  kind;        /* SW_STREAM_* */
  uint8_t  slot;        /* watch pool index (0xFF for strip) */
  uint8_t  quad;        /* 0..3 (0xFF for strip) */
  uint16_t home;        /* 2x2 cell slot (0x6000 page relative) */
} SwMap;

static SwCast  s_cast[RICH_SW_MAX_CASTS];
static SwCtrl  s_ctrl[RICH_SW_MAX_CTRL];
static SwWatch s_watch[RICH_SW_MAX_WATCH];
static SwTimer s_timer[RICH_SW_MAX_TIMERS];
static SwEmber s_ember[RICH_SW_MAX_EMBERS];
static SwPend  s_pend[RICH_SW_MAX_PEND];

static uint8_t  s_ready;
static uint32_t s_rng;              /* self-contained BIOS LCG, seed 1 */
static uint32_t s_now;              /* Tick-call clock */
static uint32_t s_tickParam;        /* last tick argument (diagnostic) */
static uint32_t s_nextSerial;
static uint32_t s_nextFact;
static uint16_t s_castSeq;
static int32_t  s_freezeCount;
static int32_t  s_playerX, s_playerY;   /* Q16, last Tick snapshot */
static int32_t  s_playerFacing;
static int32_t  s_viewX, s_viewY;       /* px, last Tick camera snapshot */
static int32_t  s_dropPend, s_dropWatch, s_dropTimer, s_dropEmber;

/* Per-frame stream state (reset by every RichStopwatchC_Draw). */
static SwMap    s_map[RICH_SW_STREAM_CELLS];
static int      s_mapN;
static int      s_entries, s_dropped;
static uint8_t  s_palBodyDone, s_palDigitDone, s_palSolidDone;
static uint16_t s_palSolid[16];
static int      s_streamValid;    /* Draw mapped cells this frame */
static int      s_wasActive;      /* Count()>0 at Draw time */

/* Decoded source images (palette indices, row-major). */
static uint8_t  s_bodySrc[24][16];
static uint8_t  s_digitSheet[16][104];
static uint8_t  s_srcReady;

/* Solid strip tile: every pixel index 1 (plane 0 only). */
static const uint8_t s_solidTile[32] = {
  0xFF,0, 0xFF,0, 0xFF,0, 0xFF,0, 0xFF,0, 0xFF,0, 0xFF,0, 0xFF,0,
  0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0
};

/* ---- small helpers ---------------------------------------------------- */

/* Self-contained copy of the session19 BIOS LCG (engine.js:1301-1310;
 * same copy as rich_rebound_crash.c).  Draw discipline is exact;
 * stream identity vs the shared oracle stream is the documented
 * per-module divergence (see header). */
static uint16_t sw_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

/* floor(v / 65536): arithmetic-shift semantics, sign-safe. */
static int32_t sw_floor_q16(int32_t v)
{
  int64_t w = (int64_t)v;
  if (w >= 0) return (int32_t)(w / 65536);
  return (int32_t)(-(((-w) + 65535) / 65536));
}

/* floor(n / d) for d > 0. */
static int32_t sw_floor_div(int32_t n, int32_t d)
{
  if (n >= 0) return n / d;
  return -((-n + d - 1) / d);
}

static SwCast *sw_find_cast(uint16_t castId)
{
  int i;
  for (i = 0; i < RICH_SW_MAX_CASTS; i++)
    if (s_cast[i].active && s_cast[i].castId == castId) return &s_cast[i];
  return 0;
}

static SwWatch *sw_find_watch(uint16_t castId, int crashIndex)
{
  int i;
  for (i = 0; i < RICH_SW_MAX_WATCH; i++)
    if (s_watch[i].active && s_watch[i].castId == castId &&
        (int)s_watch[i].crashIndex == crashIndex)
      return &s_watch[i];
  return 0;
}

/* ---- factory queue ---------------------------------------------------- */

static void sw_queue_pend(uint8_t kind, uint32_t due, uint16_t castId,
                          uint8_t crashIndex, uint8_t sub,
                          int32_t x, int32_t y, int8_t facing)
{
  int i;
  for (i = 0; i < RICH_SW_MAX_PEND; i++) {
    if (!s_pend[i].active) {
      SwPend *p = &s_pend[i];
      memset(p, 0, sizeof(*p));
      p->active = 1u;
      p->kind = kind;
      p->crashIndex = crashIndex;
      p->sub = sub;
      p->castId = castId;
      p->facing = facing;
      p->due = due;
      p->factSerial = ++s_nextFact;
      p->x_q16 = x;
      p->y_q16 = y;
      return;
    }
  }
  s_dropPend++;
}

/* ---- visuals (stopwatchVisuals) --------------------------------------- */

static void sw_visuals(SwWatch *w)
{
  int32_t posX = sw_floor_q16(w->x_q16);
  int32_t posY = sw_floor_q16(w->y_q16);
  int32_t e, hw2, ex;

  w->drawX = posX + (w->swFacing < 0 ? 6 : -6);
  w->drawY = posY - sw_floor_q16(w->sw84);
  if (w->step < 3u) {
    w->halfW = (w->sw82 * 8) / 100;    /* trunc: operands >= 0 */
    w->halfH = (w->sw82 * 12) / 100;
  } else {
    w->halfW = 8;
    w->halfH = 12;
  }

  w->digitHidden = !((w->step == 3u) && (w->swT < 5)) ? 1u : 0u;
  w->digit = (int32_t)(w->swT % 10);
  if (w->digit < 0) w->digit += 10;
  w->digitBoxW = 0;
  w->digitBoxH = 0;
  w->digitCX = 0;
  w->digitCY = 0;
  if (w->step < 4u) {
    int32_t ax = posX - (w->swFacing < 0 ? 4 : -4);
    int32_t py = posY - 14;
    e = w->sw7E;
    if (e < 8) { hw2 = e / 2; ex = 7 - e; }
    else if (e >= 0x48) { hw2 = (0x50 - e) / 2; ex = e - 0x48; }
    else { hw2 = 5; ex = 0; }
    /* Units branch only: sw92 (tens) is unreachable live because
     * swT starts at 5 and only decrements before the step-3 arm
     * sets sw92 = (swT>=10) == 0 whenever swT<5. */
    w->digitCX = ax;
    w->digitCY = py;
    w->digitBoxW = 2 * hw2;
    w->digitBoxH = 2 * (8 + ex);
  }

  w->stripOn = 0u;
  w->stripFlash = 0u;
  w->stripFw = 0;
  w->stripFh = 0;
  w->stripClutRec = 0x17Fu;
  if (w->step >= 5u) {
    int32_t fw = 8 - w->swT;
    int32_t fh = (w->swT << 5) + 12;
    if (fw <= 0) fw = 1;
    if (fh >= 0x80) fh = 0x80;
    w->stripOn = 1u;
    w->stripFw = fw;
    w->stripFh = fh;
    w->stripFlash = (w->step == 6u || (w->step == 5u && w->swT >= 4)) ? 1u : 0u;
    w->stripClutRec = (w->step == 5u && w->swT >= 4) ? 0x15Fu : 0x17Fu;
  }
}

/* ---- post (stopwatchPost) --------------------------------------------- */

static void sw_post(SwWatch *w)
{
  if (w->step < 5u) {
    int32_t tx, ty;
    SwWatch *prev = 0;
    int wantLeft, curLeft;

    if (w->crashIndex < 2u) {
      tx = s_playerX + (s_playerFacing < 0 ? (8 * SW_Q16_ONE) : -(8 * SW_Q16_ONE));
      ty = s_playerY - (16 * SW_Q16_ONE);
    } else if ((prev = sw_find_watch(w->castId, (int)w->crashIndex - 1)) != 0) {
      tx = prev->x_q16 + (s_playerFacing < 0 ? (16 * SW_Q16_ONE) : -(16 * SW_Q16_ONE));
      ty = prev->y_q16 - (16 * SW_Q16_ONE);
    } else {
      tx = w->x_q16;
      ty = w->y_q16;
    }
    if (!w->fixValid) {
      w->fixX = w->x_q16;
      w->fixY = w->y_q16;
      w->fixValid = 1u;
    }
    /* C truncating division == JS Math.trunc (session19 :4788-4789). */
    w->fixX = (int32_t)((uint32_t)w->fixX +
                        (uint32_t)((tx - w->fixX) / 12));
    w->fixY = (int32_t)((uint32_t)w->fixY +
                        (uint32_t)((ty - w->fixY) / 4));
    w->x_q16 = w->fixX;
    w->y_q16 = w->fixY;

    /* Facing hysteresis (engine.js:4796-4807). */
    wantLeft = (s_playerFacing < 0);
    if (w->crashIndex >= 2u && prev) wantLeft = (prev->swFacing < 0);
    curLeft = (w->swFacing < 0);
    if (wantLeft != curLeft) {
      int32_t df = tx - w->fixX;
      if (df < 0) df = -df;
      if (df < SW_Q16_ONE) w->swFacing = wantLeft ? -1 : 1;
      else if (!curLeft && tx < w->fixX) w->swFacing = wantLeft ? -1 : 1;
      else if (curLeft && w->fixX < tx) w->swFacing = wantLeft ? -1 : 1;
    }
  }
  if (w->step < 3u) {
    if (w->sw82 < 0x64) w->sw82 += 4;
    if (w->sw80 < 0x1000) w->sw80 += 0x80;
  }
  if (w->step >= 3u && w->step < 5u) {
    if (w->sw84 <= 0x100000) {
      uint16_t r1 = sw_rng_next();
      uint16_t r2;
      if (w->sw90) {
        w->sw88 = (int32_t)(((r1 % 0x40u) + 0x200u) * 0x100u);
        w->sw90 = 0u;
      } else {
        w->sw88 = (int32_t)(((r1 % 0x80u) + 0x100u) * 0x100u);
      }
      r2 = sw_rng_next();
      if (w->sw80 >= 0) w->sw80 = -(int32_t)((r2 % 0x40u) + 0x40u);
      else w->sw80 = (int32_t)((r2 % 0x40u) + 0x40u);
    }
    w->sw84 = (int32_t)((uint32_t)w->sw84 + (uint32_t)w->sw88);
    w->sw88 = (int32_t)((uint32_t)w->sw88 - 0x4000u);
  }
  sw_visuals(w);
}

/* ---- per-kind updates --------------------------------------------------- */

static void sw_watch_update(SwWatch *w, RichFsm *fsm)
{
  if (w->step == 1u) {
    w->sw84 = (int32_t)((uint32_t)w->sw84 + 0x18000u);
    if (w->sw84 >= 0x1A0000) w->step = 2u;
  } else if (w->step == 2u) {
    w->sw84 = (int32_t)((uint32_t)w->sw84 - 0x10000u);
    if (w->sw84 <= 0x100000) {
      w->swT = 5;
      RichSfxPlay((uint16_t)RICH_SW_SFX_TICK);
      w->step = 3u;
    }
  } else if (w->step == 3u) {
    w->sw7E++;
    if (w->sw7E > 0x50) {
      RichSfxPlay((uint16_t)RICH_SW_SFX_TICK);
      w->sw7E = 0;
      w->sw90 = 1u;
      w->swT--;
      if (w->swT < 0) w->step = 4u;
    }
    if (w->swT < 5 && w->step == 3u)
      w->sw92 = (w->swT >= 10) ? 1u : 0u;   /* UV arm; tens unreachable */
  } else if (w->step == 4u) {
    /* One-tick hop from the LIVE pre-post sw84 (never hardcoded). */
    if (w->fixValid) {
      w->fixX = (int32_t)((uint32_t)w->fixX +
                          (uint32_t)((w->swFacing < 0 ? 6 : -6) << 16));
      w->fixY = (int32_t)((uint32_t)w->fixY -
                          (uint32_t)sw_floor_q16(w->sw84) * 65536u);
      w->x_q16 = w->fixX;
      w->y_q16 = w->fixY;
    } else {
      w->x_q16 += (w->swFacing < 0 ? (6 * SW_Q16_ONE) : -(6 * SW_Q16_ONE));
      w->y_q16 -= (sw_floor_q16(w->sw84) * SW_Q16_ONE);
    }
    w->swT = 0;
    w->step = 5u;   /* S15: normal strip path, always (no E64/E65) */
  } else if (w->step == 5u) {
    w->swT++;
    if (w->swT >= 4) {
      RichSfxPlay((uint16_t)RICH_SW_SFX_TINK);
      w->step = 6u;
    }
  } else if (w->step == 6u) {
    w->swT++;
    if (w->swT > 14) {
      /* BP4 ember factory at the watch position (entity-created:
       * materialises next tick in the factories phase). */
      sw_queue_pend((uint8_t)SW_PEND_EMBER, s_now + 1u, w->castId,
                    w->crashIndex, 0u, w->x_q16, w->y_q16, w->swFacing);
      w->step = 7u;
    }
  } else if (w->step == 7u) {
    SwCast *cast = sw_find_cast(w->castId);
    uint8_t lastIdx = cast ? cast->lastIndex : (uint8_t)RICH_SW_WATCHES_PER_CAST;
    if (w->crashIndex == lastIdx && s_freezeCount > 0) s_freezeCount--;
    if (fsm && fsm->projectile_live[RICH_SW_PLW] > 0u)
      fsm->projectile_live[RICH_SW_PLW]--;
    w->active = 0u;   /* slot clear + dead; returns before post */
    return;
  }
  sw_post(w);
}

static void sw_ctrl_update(SwCtrl *c)
{
  if (c->step == 1u || c->step == 3u || c->step == 5u || c->step == 7u) {
    c->crashIndex++;
    /* Watch factory at the controller's frozen position/facing. */
    sw_queue_pend((uint8_t)SW_PEND_WATCH, s_now + 1u, c->castId,
                  c->crashIndex, 0u, c->x_q16, c->y_q16, c->facing);
    c->timer = 0;
    c->step++;
  } else if (c->step == 2u || c->step == 4u || c->step == 6u) {
    if (++c->timer > 15) c->step++;
  } else if (c->step == 8u) {
    c->active = 0u;
  }
}

static void sw_timer_update(SwTimer *t, RichFsm *fsm)
{
  /* Literal engine.js:5053-5063 (step1 falls through into step2). */
  if (t->step == 1u) t->step = 2u;
  if (t->step == 2u) {
    if (++t->timer >= 0x18) t->step = 3u;
  } else if (t->step == 3u) {
    t->active = 0u;
    if (t->latchEligible) {
      SwCast *cast = sw_find_cast(t->castId);
      if (cast && !cast->latched) {
        cast->latched = 1u;
        if (fsm) rich_fsm_crash_latch(fsm);   /* event tick L */
      }
    }
    return;
  }
}

static void sw_ember_update(SwEmber *e)
{
  /* vx == 0 (session19 eid5 spawn sets vy only). */
  e->y_q16 = (int32_t)((uint32_t)e->y_q16 + (uint32_t)e->vy_q16);
  if (--e->life <= 0) e->active = 0u;
}

/* ---- materialisation (factories phase) ---------------------------------- */

static void sw_spawn_watch(const SwPend *p, RichFsm *fsm)
{
  int i;
  SwWatch *w = 0;
  SwCast *cast;

  for (i = 0; i < RICH_SW_MAX_WATCH; i++)
    if (!s_watch[i].active) { w = &s_watch[i]; break; }
  if (!w) { s_dropWatch++; return; }

  memset(w, 0, sizeof(*w));
  w->active = 1u;
  w->step = 1u;
  w->crashIndex = p->crashIndex;
  w->castId = p->castId;
  w->swFacing = (p->facing < 0) ? -1 : 1;
  w->x_q16 = p->x_q16;
  w->y_q16 = p->y_q16;
  w->born = s_now;
  w->done = s_now;
  w->serial = ++s_nextSerial;

  cast = sw_find_cast(p->castId);
  if (cast) cast->lastIndex = p->crashIndex;   /* world.swLastIndex */

  RichSfxPlay((uint16_t)RICH_SW_SFX_ALERT);
  if (p->crashIndex < 2u) s_freezeCount++;     /* freeze set at birth */
  if (fsm && fsm->projectile_live[RICH_SW_PLW] < 255u)
    fsm->projectile_live[RICH_SW_PLW]++;

  /* BP66 timers (entity factory at W: A due W+1, B due W+3). */
  sw_queue_pend((uint8_t)SW_PEND_TIMER, s_now + 1u, p->castId,
                p->crashIndex, 0u, p->x_q16, p->y_q16, p->facing);
  sw_queue_pend((uint8_t)SW_PEND_TIMER, s_now + 3u, p->castId,
                p->crashIndex, 1u, p->x_q16, p->y_q16, p->facing);

  sw_post(w);   /* spawn-tick tail (no switch update this tick) */
}

static void sw_spawn_timer(const SwPend *p)
{
  int i;
  SwTimer *t = 0;
  for (i = 0; i < RICH_SW_MAX_TIMERS; i++)
    if (!s_timer[i].active) { t = &s_timer[i]; break; }
  if (!t) { s_dropTimer++; return; }
  memset(t, 0, sizeof(*t));
  t->active = 1u;
  t->step = 1u;
  t->crashIndex = p->crashIndex;
  t->sub = p->sub;
  t->castId = p->castId;
  t->latchEligible = (p->crashIndex == 1u && p->sub == 0u) ? 1u : 0u;
  t->born = s_now;
  t->done = s_now;
  t->serial = ++s_nextSerial;
}

static void sw_spawn_ember(const SwPend *p)
{
  int i;
  SwEmber *e = 0;
  uint16_t r;
  for (i = 0; i < RICH_SW_MAX_EMBERS; i++)
    if (!s_ember[i].active) { e = &s_ember[i]; break; }
  if (!e) { s_dropEmber++; return; }
  r = sw_rng_next();   /* eid5 spawn draw (engine.js:4349), factories phase */
  memset(e, 0, sizeof(*e));
  e->active = 1u;
  e->x_q16 = p->x_q16;
  e->y_q16 = p->y_q16;
  e->vy_q16 = (int32_t)(32768 + (r & 0xFFFu));  /* 0.5 + (r&0xFFF)/65536 px/t */
  e->life = 31;
  e->born = s_now;
  e->done = s_now;
  e->serial = ++s_nextSerial;
}

static void sw_process_factories(RichFsm *fsm)
{
  for (;;) {
    int best = -1, i;
    uint32_t bestSerial = 0;
    SwPend copy;
    for (i = 0; i < RICH_SW_MAX_PEND; i++) {
      if (s_pend[i].active && s_pend[i].due <= s_now &&
          (best < 0 || s_pend[i].factSerial > bestSerial)) {
        best = i;
        bestSerial = s_pend[i].factSerial;
      }
    }
    if (best < 0) return;
    copy = s_pend[best];
    s_pend[best].active = 0u;
    if (copy.kind == (uint8_t)SW_PEND_WATCH) sw_spawn_watch(&copy, fsm);
    else if (copy.kind == (uint8_t)SW_PEND_TIMER) sw_spawn_timer(&copy);
    else if (copy.kind == (uint8_t)SW_PEND_EMBER) sw_spawn_ember(&copy);
  }
}

/* ---- public: reset / attempt / count / freeze --------------------------- */

static void sw_reset_internal(void)
{
  memset(s_cast, 0, sizeof(s_cast));
  memset(s_ctrl, 0, sizeof(s_ctrl));
  memset(s_watch, 0, sizeof(s_watch));
  memset(s_timer, 0, sizeof(s_timer));
  memset(s_ember, 0, sizeof(s_ember));
  memset(s_pend, 0, sizeof(s_pend));
  memset(s_map, 0, sizeof(s_map));
  s_rng = 1u;
  s_now = 0;
  s_tickParam = 0;
  s_nextSerial = 0;
  s_nextFact = 0;
  s_castSeq = 0;
  s_freezeCount = 0;
  s_playerX = 0;
  s_playerY = 0;
  s_playerFacing = 1;
  s_viewX = 0;
  s_viewY = 0;
  s_dropPend = s_dropWatch = s_dropTimer = s_dropEmber = 0;
  s_mapN = 0;
  s_entries = 0;
  s_dropped = 0;
  s_palBodyDone = s_palDigitDone = s_palSolidDone = 0u;
  s_streamValid = 0;
  s_wasActive = 0;
  /* s_bodySrc/s_digitSheet/s_srcReady persist (immutable art). */
  s_ready = 1u;
}

static void sw_ensure_init(void)
{
  if (!s_ready) sw_reset_internal();
}

void RichStopwatchC_Reset(void)
{
  sw_reset_internal();
}

void RichStopwatchC_OnAttempt(void)
{
  /* Deliberate no-op (see header): no pre-guard RNG/SFX draw on
   * the crash path.  Lazy-init only, so an attempt-hook call
   * before the first Reset/Tick leaves clean state. */
  sw_ensure_init();
}

int RichStopwatchC_Count(void)
{
  int i, n = 0;
  sw_ensure_init();
  for (i = 0; i < RICH_SW_MAX_CTRL; i++) if (s_ctrl[i].active) n++;
  for (i = 0; i < RICH_SW_MAX_WATCH; i++) if (s_watch[i].active) n++;
  for (i = 0; i < RICH_SW_MAX_TIMERS; i++) if (s_timer[i].active) n++;
  return n;
}

int RichStopwatchC_FreezeActive(void)
{
  sw_ensure_init();
  return s_freezeCount > 0 ? 1 : 0;
}

/* ---- tick ---------------------------------------------------------------- */

void RichStopwatchC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i;
  int freezeWas;
  int spawnCrash;

  sw_ensure_init();
  if (!fsm || !out) return;
  s_now++;
  s_tickParam = tick;
  freezeWas = (s_freezeCount > 0);
  rich_step_camera(&s_viewX, &s_viewY);
  s_playerX = out->x_q16;
  s_playerY = out->y_q16;
  s_playerFacing = (int32_t)out->facing;
  spawnCrash = ((unsigned)out->spawn_crash == RICH_SW_CRASH_ID);

  /* Phase A: updates of pre-existing entities, reverse serial order
   * (session19 reverse projectiles loop).  Newborns (born == s_now)
   * never reach this loop -- they are created in phases B/C below
   * (verify N2 newborn guard). */
  for (;;) {
    int kind = -1, idx = -1;
    uint32_t bestSerial = 0;
    for (i = 0; i < RICH_SW_MAX_CTRL; i++)
      if (s_ctrl[i].active && s_ctrl[i].born < s_now &&
          s_ctrl[i].done != s_now && s_ctrl[i].serial > bestSerial) {
        bestSerial = s_ctrl[i].serial; kind = 0; idx = i;
      }
    for (i = 0; i < RICH_SW_MAX_WATCH; i++)
      if (s_watch[i].active && s_watch[i].born < s_now &&
          s_watch[i].done != s_now && s_watch[i].serial > bestSerial) {
        bestSerial = s_watch[i].serial; kind = 1; idx = i;
      }
    for (i = 0; i < RICH_SW_MAX_TIMERS; i++)
      if (s_timer[i].active && s_timer[i].born < s_now &&
          s_timer[i].done != s_now && s_timer[i].serial > bestSerial) {
        bestSerial = s_timer[i].serial; kind = 2; idx = i;
      }
    for (i = 0; i < RICH_SW_MAX_EMBERS; i++)
      if (s_ember[i].active && s_ember[i].born < s_now &&
          s_ember[i].done != s_now && s_ember[i].serial > bestSerial) {
        bestSerial = s_ember[i].serial; kind = 3; idx = i;
      }
    if (kind < 0) break;
    if (kind == 0) {
      s_ctrl[idx].done = s_now;
      sw_ctrl_update(&s_ctrl[idx]);
    } else if (kind == 1) {
      s_watch[idx].done = s_now;
      sw_watch_update(&s_watch[idx], fsm);
    } else if (kind == 2) {
      s_timer[idx].done = s_now;
      sw_timer_update(&s_timer[idx], fsm);
    } else {
      s_ember[idx].done = s_now;
      sw_ember_update(&s_ember[idx]);
    }
  }

  /* Phase B: crash attempt (player-created BP65 spawns the same
   * tick in session19; the controller exists at end of T, first
   * update T+1).  Step 0->1 fallthrough queues watch 1 due T+1
   * and leaves the controller at step 2. */
  if (spawnCrash) {
    SwCtrl *c = 0;
    SwCast *cast = 0;
    RichSfxPlay((uint16_t)RICH_SW_SFX_YELL);
    for (i = 0; i < RICH_SW_MAX_CASTS; i++)
      if (!s_cast[i].active) { cast = &s_cast[i]; break; }
    for (i = 0; i < RICH_SW_MAX_CTRL; i++)
      if (!s_ctrl[i].active) { c = &s_ctrl[i]; break; }
    if (cast && c) {
      uint16_t castId;
      s_castSeq = (uint16_t)(s_castSeq + 1u);
      if (s_castSeq == 0u) s_castSeq = 1u;   /* never reuse id 0 */
      castId = s_castSeq;
      memset(cast, 0, sizeof(*cast));
      cast->active = 1u;
      cast->castId = castId;
      cast->lastIndex = 1u;   /* watch 1 queued below (session19 fallthrough) */
      cast->latched = 0u;
      memset(c, 0, sizeof(*c));
      c->active = 1u;
      c->step = 2u;
      c->crashIndex = 1u;
      c->timer = 0;
      c->castId = castId;
      c->x_q16 = out->x_q16;
      c->y_q16 = out->y_q16;
      c->facing = (int8_t)out->facing;
      c->born = s_now;
      c->done = s_now;
      c->serial = ++s_nextSerial;
      sw_queue_pend((uint8_t)SW_PEND_WATCH, s_now + 1u, castId, 1u, 0u,
                    c->x_q16, c->y_q16, c->facing);
    } else {
      /* Unreachable under the FSM crash lock + freeze gate (2
       * casts of headroom).  Fail-safe: latch so the lock can
       * never wedge on a dropped controller. */
      rich_fsm_crash_latch(fsm);
    }
  }

  /* Phase C: factories due this tick (births post-tail only,
   * timer activations, ember RNG draws). */
  sw_process_factories(fsm);

  /* Cast-record sweep: free a cast slot once its controller,
   * watches, timers and pendings are all gone (normally the
   * tick after watch 4's step 7 / its ember materialises), so
   * sequential casts can reuse the 2 cast slots indefinitely. */
  for (i = 0; i < RICH_SW_MAX_CASTS; i++) {
    int j, busy;
    if (!s_cast[i].active) continue;
    busy = 0;
    for (j = 0; j < RICH_SW_MAX_CTRL && !busy; j++)
      if (s_ctrl[j].active && s_ctrl[j].castId == s_cast[i].castId) busy = 1;
    for (j = 0; j < RICH_SW_MAX_WATCH && !busy; j++)
      if (s_watch[j].active && s_watch[j].castId == s_cast[i].castId) busy = 1;
    for (j = 0; j < RICH_SW_MAX_TIMERS && !busy; j++)
      if (s_timer[j].active && s_timer[j].castId == s_cast[i].castId) busy = 1;
    for (j = 0; j < RICH_SW_MAX_PEND && !busy; j++)
      if (s_pend[j].active && s_pend[j].castId == s_cast[i].castId) busy = 1;
    if (!busy) s_cast[i].active = 0u;
  }

  /* Freeze sync (post-decrement position: rich_fsm_step already
   * ran).  Integration may recompute from the OR of both
   * stopwatch modules -- see header item 3. */
  if (s_freezeCount > 0) {
    fsm->freeze_timer = 255u;
  } else if (freezeWas) {
    fsm->freeze_timer = 0u;   /* own clear tick only */
  }
  (void)s_tickParam;
}

/* ---- VRAM cell pool (Agunea universe, HUD span excluded) -------------- */

/* Cell index -> home slot, in the Agunea layout allocation order
 * (rich_agunea_draw.c ag_build_layout/ag_next_home; same generator
 * as rich_axe_crash.c): indices 0..38 bank-0 cells (rows 6..14,
 * even cols, skipping home 0xE0), 39..99 bank-1 cells 0..60, 100
 * the 0xE0 line cell.  HUD cells 61..63 (slots 0x1EA..0x1FF) are
 * NEVER produced.  The stream cap (33) only reaches bank-0 cells. */
static uint16_t sw_pool_home(int idx)
{
  int seen, c, b, row, col;
  if (idx >= 27 && idx <= 30 && RICH_SPARK_DISC_ACTIVE())
    return 0xFFFFu; /* eject sparkle disc reserve (bank-0 cells 27-30) */
  if (idx >= 31 && RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE())
    return 0xFFFFu; /* Bible strip reserve; idx>=39 are bank-1 (hidden anyway) */
  if (idx < 0) return 0xFFFFu;
  if (idx == 100) return 0xE0u;
  if (idx > 100) return 0xFFFFu;
  seen = 0;
  for (c = 0; c < 40; c++) {
    uint16_t home;
    row = 6 + (c / 8) * 2;
    col = (c % 8) * 2;
    home = (uint16_t)(row * 16 + col);
    if (home == 0xE0u) continue;
    if (seen == idx) return home;
    seen++;
  }
  b = idx - seen;
  row = (b / 8) * 2;
  col = (b % 8) * 2;
  return (uint16_t)(0x100u + (uint16_t)(row * 16 + col));
}

static int sw_map_find(uint8_t kind, uint8_t slot, uint8_t quad)
{
  int i;
  for (i = 0; i < s_mapN; i++)
    if (s_map[i].kind == kind && s_map[i].slot == slot &&
        s_map[i].quad == quad)
      return i;
  return -1;
}

/* ---- source decode (body 16x24, digit sheet 104x16) -------------------- */

static uint8_t sw_tile_pixel(const uint8_t *tile, int c, int r)
{
  int idx = 0, plane;
  for (plane = 0; plane < 4; plane++)
    idx |= (int)(((tile[(plane >> 1) * 16 + r * 2 + (plane & 1)] >>
                   (7 - c)) & 1u) << plane);
  return (uint8_t)idx;
}

/* Decode one frame group into a row-major index buffer (dstW wide),
 * group origin at (ox,oy) in buffer pixels.  Blank tiles stay 0. */
static void sw_decode_group(const RichSubGroup *grp,
                            uint8_t *dst, int dstW, int dstH,
                            int ox, int oy)
{
  int q, r, c;
  if (!grp) return;
  for (q = 0; q < 4; q++) {
    uint16_t ti;
    const uint8_t *tile;
    int tx, ty;
    if (grp->w == 16u && grp->h == 16u) { tx = (q & 1) * 8; ty = (q >> 1) * 8; }
    else if (grp->w == 8u && grp->h == 8u) { if (q != 0) continue; tx = 0; ty = 0; }
    else continue;
    ti = grp->tile[q];
    tile = (ti != RICH_SUB_BLANK_TILE && ti < 50u) ? stopwatch_tiles[ti]
                                                  : RICH_SUB_ZERO_TILE;
    for (r = 0; r < 8; r++) {
      for (c = 0; c < 8; c++) {
        int x = ox + tx + c, y = oy + ty + r;
        if (x < 0 || y < 0 || x >= dstW || y >= dstH) continue;
        dst[y * dstW + x] = sw_tile_pixel(tile, c, r);
      }
    }
  }
}

static void sw_build_sources(void)
{
  int g;
  const RichSubFrame *body;
  const RichSubFrame *digits;
  if (s_srcReady) return;
  memset(s_bodySrc, 0, sizeof(s_bodySrc));
  memset(s_digitSheet, 0, sizeof(s_digitSheet));
  body = &stopwatch_frames[0];    /* stopwatch_body, pivot (8,12) */
  digits = &stopwatch_frames[1]; /* stopwatch_digits, pivot (52,4) */
  if (body->groups) {
    for (g = 0; g < (int)body->groupCount; g++)
      sw_decode_group(&body->groups[g], &s_bodySrc[0][0], 16, 24,
                      (int)body->groups[g].x + (int)body->pivotX,
                      (int)body->groups[g].y + (int)body->pivotY);
  }
  if (digits->groups) {           /* groups == stopwatch_f1_g[8] */
    for (g = 0; g < (int)digits->groupCount; g++)
      sw_decode_group(&digits->groups[g], &s_digitSheet[0][0], 104, 16,
                      (int)digits->groups[g].x + (int)digits->pivotX,
                      (int)digits->groups[g].y + (int)digits->pivotY);
  }
  s_srcReady = 1u;
}

/* Encode quadrant q (0=TL,1=TR,2=BL,3=BR) of a 32x32 index image as
 * one 16x16 cell: out[sub] = 8x8 tile, sub 0=TL,1=TR,2=BL,3=BR. */
static void sw_encode_cell(const uint8_t img[32][32], int q, uint8_t out[4][32])
{
  int qx = (q & 1) * 16, qy = (q >> 1) * 16;
  int sub, r, c, plane;
  memset(out, 0, 128); /* NOT sizeof(out): parameter decays to pointer */
  for (sub = 0; sub < 4; sub++) {
    int ox = qx + (sub & 1) * 8;
    int oy = qy + (sub >> 1) * 8;
    for (r = 0; r < 8; r++) {
      for (c = 0; c < 8; c++) {
        int idx = img[oy + r][ox + c];
        if (!idx) continue;
        for (plane = 0; plane < 4; plane++)
          out[sub][(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
            (uint8_t)(((idx >> plane) & 1) << (7 - c));
      }
    }
  }
}

/* ---- lazy bakes --------------------------------------------------------- */

/* Body bake (32 buckets x 11.25 degrees; inverse-rotate + NN scale;
 * source x pre-mirrored iff facing right -- canvas R*S, research
 * SS5.2).  Doubled-coord floor sampling per ag_src_index. */
static void sw_gen_body(SwWatch *w)
{
  uint8_t img[32][32];
  int bucket, ang, cosA, sinA, facingLeft, dx, dy, q;
  int aa;

  aa = w->sw80 % 4096;
  if (aa < 0) aa += 4096;
  bucket = aa >> 7;
  ang = bucket << 7;
  cosA = (int)RICH_AG_RCOS[ang & 0xFFF];
  sinA = (int)RICH_AG_RSIN[ang & 0xFFF];
  facingLeft = (w->swFacing < 0) ? 1 : 0;

  if (w->bodyKeyValid && (int)w->bodyBucket == bucket &&
      (int)w->bodyHw == (int)w->halfW && (int)w->bodyHh == (int)w->halfH &&
      (int)w->bodyFacingLeft == facingLeft)
    return;

  memset(img, 0, sizeof(img));
  for (dy = 0; dy < 32; dy++) {
    int DY = 2 * dy - 31;
    for (dx = 0; dx < 32; dx++) {
      int DX = 2 * dx - 31;
      int rxNum = cosA * DX + sinA * DY;    /* inverse-rotated, /4096 */
      int ryNum = -sinA * DX + cosA * DY;
      int su, sv;
      if (!facingLeft) rxNum = -rxNum;      /* pre-mirror iff right */
      su = sw_floor_div(rxNum * 4 + 8 * 4096 * (int)w->halfW,
                        4096 * (int)w->halfW);
      sv = sw_floor_div(ryNum * 6 + 12 * 4096 * (int)w->halfH,
                        4096 * (int)w->halfH);
      if (su >= 0 && su < 16 && sv >= 0 && sv < 24)
        img[dy][dx] = s_bodySrc[sv][su];
    }
  }
  for (q = 0; q < 4; q++) sw_encode_cell(img, q, w->bodyTiles[q]);
  w->bodyKeyValid = 1u;
  w->bodyBucket = (uint8_t)bucket;
  w->bodyHw = (uint8_t)w->halfW;
  w->bodyHh = (uint8_t)w->halfH;
  w->bodyFacingLeft = (uint8_t)facingLeft;
}

/* Digit bake: NN scale of the 6x9 glyph crop into the pop box,
 * centred in 32x32 (research SS5.3). */
static void sw_gen_digit(SwWatch *w)
{
  uint8_t img[32][32];
  int sheetX, dx, dy, q;
  int digit = (int)w->digit;
  int boxW = (int)w->digitBoxW;
  int boxH = (int)w->digitBoxH;

  if (w->digitKeyValid && (int)w->digitVal == digit &&
      (int)w->digitBoxWc == boxW && (int)w->digitBoxHc == boxH)
    return;

  sheetX = (digit == 0) ? 80 : 8 * digit;   /* stopwatchDigitSheetX */
  memset(img, 0, sizeof(img));
  for (dy = 0; dy < 32; dy++) {
    int DY = 2 * dy - 31;
    int sy = sw_floor_div(DY * 9 + 9 * boxH, 2 * boxH);
    for (dx = 0; dx < 32; dx++) {
      int DX = 2 * dx - 31;
      int sx = sw_floor_div(DX * 3 + 3 * boxW, boxW);
      if (sx >= 0 && sx < 6 && sy >= 0 && sy < 9)
        img[dy][dx] = s_digitSheet[sy][sheetX + sx];
    }
  }
  for (q = 0; q < 4; q++) sw_encode_cell(img, q, w->digitTiles[q]);
  w->digitKeyValid = 1u;
  w->digitVal = (uint8_t)digit;
  w->digitBoxWc = (uint8_t)boxW;
  w->digitBoxHc = (uint8_t)boxH;
}

/* ---- emit helpers --------------------------------------------------------- */

static const int kSwQx[4] = { -16, 0, -16, 0 };
static const int kSwQy[4] = { -16, -16, 0, 0 };

/* Visible quadrants of a 32x32 bake centred at screen (cx,cy).
 * Cull is silent and per-quadrant: sx [-16,255], sy [0,224). */
static int sw_vis_quads(int cx, int cy, uint8_t *vq, int *vx, int *vy)
{
  int q, n = 0;
  for (q = 0; q < 4; q++) {
    int sx = cx + kSwQx[q];
    int sy = cy + kSwQy[q];
    if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) continue;
    vq[n] = (uint8_t)q;
    vx[n] = sx;
    vy[n] = sy;
    n++;
  }
  return n;
}

/* Emit one whole 32x32 bake atomically (body or digit): if the
 * stream-cell cap or the low OAM pool cannot cover every visible
 * quadrant, nothing is emitted and the quadrants count dropped.
 * slot = watch pool index.  Returns entries emitted. */
static int sw_emit_bake(uint8_t kind, uint8_t slot, int cx, int cy)
{
  uint8_t vq[4];
  int vx[4], vy[4];
  uint16_t homes[4];
  uint8_t idx[4];
  int n, i, need;

  n = sw_vis_quads(cx, cy, vq, vx, vy);
  if (n == 0) return 0;

  need = 0;
  for (i = 0; i < n; i++)
    if (sw_map_find(kind, slot, vq[i]) < 0) need++;
  if (s_mapN + need > (int)RICH_SW_STREAM_CELLS) {
    s_dropped += n;
    return 0;
  }
  if (RichOam_AllocLow(idx, n) < n) {
    s_dropped += n;
    return 0;
  }

  /* Palette ids are registered only after the atomic gates pass. */
  if (kind == (uint8_t)SW_STREAM_BODY && !s_palBodyDone) {
    RichPal_Register((uint8_t)RICH_SW_PAL_BODY, stopwatch_pal[0], 13u);
    s_palBodyDone = 1u;
  } else if (kind == (uint8_t)SW_STREAM_DIGIT && !s_palDigitDone) {
    RichPal_Register((uint8_t)RICH_SW_PAL_DIGIT, stopwatch_pal[1], 14u);
    s_palDigitDone = 1u;
  }

  for (i = 0; i < n; i++) {
    int mi = sw_map_find(kind, slot, vq[i]);
    if (mi < 0) {
      mi = s_mapN++;
      s_map[mi].kind = kind;
      s_map[mi].slot = slot;
      s_map[mi].quad = vq[i];
      s_map[mi].home = sw_pool_home(mi);
    }
    homes[i] = s_map[mi].home;
  }
  {
    int emitted = 0;
    for (i = 0; i < n; i++) {
      uint8_t pal = (kind == (uint8_t)SW_STREAM_BODY)
                      ? (uint8_t)RICH_SW_PAL_BODY : (uint8_t)RICH_SW_PAL_DIGIT;
      if (homes[i] == 0xFFFFu) continue; /* Bible strip reserve (pool guard) */
      RichOam_WriteEx(idx[i], vx[i], vy[i], homes[i], pal,
                      (uint8_t)RICH_SW_PRIO, 0u, 1u);
      emitted++;
    }
    s_entries += emitted;
    return emitted;
  }
}

static uint16_t sw_rgb555(int r8, int g8, int b8)
{
  int r = (r8 * 31 + 127) / 255;
  int g = (g8 * 31 + 127) / 255;
  int b = (b8 * 31 + 127) / 255;
  return (uint16_t)((b << 10) | (g << 5) | r);
}

/* Build the per-frame solid palette row from the strip phase of the
 * first stamp emitted this frame (pale pre-flash rgba(200,210,255)
 * / flash (0x40,0x40,0x60); session19 :7056-7058).  Strip windows of
 * successive watches are disjoint (births 17 ticks apart, window
 * 15 ticks), so one phase row per frame suffices. */
static void sw_build_solid_pal(int flash)
{
  int i;
  uint16_t w = flash ? sw_rgb555(0x40, 0x40, 0x60)
                     : sw_rgb555(200, 210, 255);
  s_palSolid[0] = 0u;
  for (i = 1; i < 16; i++) s_palSolid[i] = w;
}

/* Emit one watch's strip stamps (1 column x ceil(2fh/16) rows at the
 * entity centre; per-stamp drops on budget). */
static void sw_emit_strip(SwWatch *w)
{
  int cx = (int)sw_floor_q16(w->x_q16) - (int)s_viewX;
  int cy = (int)sw_floor_q16(w->y_q16) - (int)s_viewY;
  int x0 = cx - (int)w->stripFw;
  int rows = (int)((2 * w->stripFh + 15) / 16);
  int r;

  for (r = 0; r < rows; r++) {
    int sx = x0;
    int sy = cy - (int)w->stripFh + r * 16;
    int mi;
    uint8_t slot;
    if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) continue; /* culled */
    mi = sw_map_find((uint8_t)SW_STREAM_STRIP, 0xFFu, 0xFFu);
    if (mi < 0) {
      if (s_mapN >= (int)RICH_SW_STREAM_CELLS) { s_dropped++; continue; }
      mi = s_mapN++;
      s_map[mi].kind = (uint8_t)SW_STREAM_STRIP;
      s_map[mi].slot = 0xFFu;
      s_map[mi].quad = 0xFFu;
      s_map[mi].home = sw_pool_home(mi);
    }
    if (s_map[mi].home == 0xFFFFu) { s_dropped++; continue; }
    if (RichOam_AllocLow(&slot, 1) < 1) { s_dropped++; continue; }
    if (!s_palSolidDone) {
      sw_build_solid_pal(w->stripFlash ? 1 : 0);
      RichPal_Register((uint8_t)RICH_SW_PAL_SOLID, s_palSolid, 15u);
      s_palSolidDone = 1u;
    }
    RichOam_WriteEx(slot, sx, sy, s_map[mi].home,
                    (uint8_t)RICH_SW_PAL_SOLID, (uint8_t)RICH_SW_PRIO,
                    0u, 1u);
    s_entries++;
  }
}

/* Active watch pool indices, ascending birth serial (drop order). */
static int sw_collect_watches(uint8_t *order, int maxOrder)
{
  int i, k, n = 0;
  for (i = 0; i < RICH_SW_MAX_WATCH; i++) {
    if (!s_watch[i].active) continue;
    if (n < maxOrder) order[n++] = (uint8_t)i;
  }
  for (i = 0; i < n; i++) {
    for (k = i + 1; k < n; k++) {
      if (s_watch[order[k]].serial < s_watch[order[i]].serial) {
        uint8_t tmp = order[i];
        order[i] = order[k];
        order[k] = tmp;
      }
    }
  }
  return n;
}

/* ---- draw ------------------------------------------------------------------- */

void RichStopwatchC_Draw(void)
{
  uint8_t order[RICH_SW_MAX_WATCH];
  int norder, oi;

  sw_ensure_init();
  s_mapN = 0;
  s_entries = 0;
  s_dropped = 0;
  s_palBodyDone = s_palDigitDone = s_palSolidDone = 0u;
  s_streamValid = 0;
  s_wasActive = (RichStopwatchC_Count() > 0) ? 1 : 0;
  if (!s_wasActive) return;

  sw_build_sources();

  /* Agunea arbitration (header): while Agunea drew entries this
   * frame the borrowed homes and palette ids 4/5/6 are Agunea's --
   * emit nothing, register nothing, count the would-be entries
   * dropped.  Requires RichAgDraw_Frame to have run first. */
  if (RichAgDraw_LastEntries() > 0) {
    uint8_t vq[4];
    int vx[4], vy[4];
    norder = sw_collect_watches(order, RICH_SW_MAX_WATCH);
    for (oi = 0; oi < norder; oi++) {
      SwWatch *w = &s_watch[order[oi]];
      if (w->step < 5u && w->halfW > 0 && w->halfH > 0)
        s_dropped += sw_vis_quads((int)w->drawX - (int)s_viewX,
                                  (int)w->drawY - (int)s_viewY, vq, vx, vy);
      if (w->stripOn) {
        int cx = (int)sw_floor_q16(w->x_q16) - (int)s_viewX;
        int cy = (int)sw_floor_q16(w->y_q16) - (int)s_viewY;
        int sx = cx - (int)w->stripFw;
        int rows = (int)((2 * w->stripFh + 15) / 16);
        int r;
        for (r = 0; r < rows; r++) {
          int sy = cy - (int)w->stripFh + r * 16;
          if (sx >= -16 && sx <= 255 && sy >= 0 && sy < 224) s_dropped++;
        }
      }
      if (!w->digitHidden && w->step < 4u && w->digitBoxW >= 4)
        s_dropped += sw_vis_quads((int)w->digitCX - (int)s_viewX,
                                  (int)w->digitCY - (int)s_viewY, vq, vx, vy);
    }
    return;
  }

  norder = sw_collect_watches(order, RICH_SW_MAX_WATCH);

  /* 1. Bodies (birth order, whole-watch atomic). */
  for (oi = 0; oi < norder; oi++) {
    SwWatch *w = &s_watch[order[oi]];
    uint8_t vq[4];
    int vx[4], vy[4];
    if (w->step >= 5u) continue;                 /* strip replaces body */
    if (w->halfW <= 0 || w->halfH <= 0) continue; /* 0x0: draw nothing */
    if (sw_vis_quads((int)w->drawX - (int)s_viewX,
                     (int)w->drawY - (int)s_viewY, vq, vx, vy) == 0)
      continue;
    sw_gen_body(w);
    (void)sw_emit_bake((uint8_t)SW_STREAM_BODY, order[oi],
                       (int)w->drawX - (int)s_viewX,
                       (int)w->drawY - (int)s_viewY);
  }

  /* 2. Strips (birth order, per-stamp). */
  for (oi = 0; oi < norder; oi++) {
    SwWatch *w = &s_watch[order[oi]];
    if (!w->stripOn) continue;
    sw_emit_strip(w);
  }

  /* 3. Digits (birth order, whole-watch atomic). */
  for (oi = 0; oi < norder; oi++) {
    SwWatch *w = &s_watch[order[oi]];
    uint8_t vq[4];
    int vx[4], vy[4];
    if (w->digitHidden || w->step >= 4u) continue;
    if (w->digitBoxW < 4 || w->digitBoxH <= 0) continue;
    if (sw_vis_quads((int)w->digitCX - (int)s_viewX,
                     (int)w->digitCY - (int)s_viewY, vq, vx, vy) == 0)
      continue;
    sw_gen_digit(w);
    (void)sw_emit_bake((uint8_t)SW_STREAM_DIGIT, order[oi],
                       (int)w->digitCX - (int)s_viewX,
                       (int)w->digitCY - (int)s_viewY);
  }

  /* E58 timers, controller and embers draw nothing. */
  s_streamValid = (s_mapN > 0) ? 1 : 0;
}

/* ---- upload ------------------------------------------------------------------- */

void RichStopwatchC_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k;

  sw_ensure_init();
  if (!s_streamValid || !s_wasActive) return;  /* only while active */
  if (RichAgDraw_LastEntries() > 0) {
    /* Same-frame arbitration re-check: Agunea owns the homes. */
    s_streamValid = 0;
    return;
  }
  for (i = 0; i < s_mapN; i++) {
    uint16_t home = s_map[i].home;
    for (k = 0; k < 4; k++) {
      uint16_t slot = (uint16_t)(home + kOff[k]);
      const uint8_t *src = s_solidTile;
      if (slot < (uint16_t)SW_SLOT_LO || slot > (uint16_t)SW_SLOT_HI)
        continue;                              /* defensive */
      if (slot >= (uint16_t)SW_HUD_LO) continue; /* HUD span: never */
      if (s_map[i].kind == (uint8_t)SW_STREAM_STRIP) {
        src = s_solidTile;
      } else if (s_map[i].slot < (uint8_t)RICH_SW_MAX_WATCH) {
        const SwWatch *w = &s_watch[s_map[i].slot];
        src = (s_map[i].kind == (uint8_t)SW_STREAM_BODY)
                ? w->bodyTiles[s_map[i].quad & 3u][k]
                : w->digitTiles[s_map[i].quad & 3u][k];
      } else {
        continue;
      }
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
    }
  }
  s_streamValid = 0;
}

#endif /* RICHTER_PORT */
