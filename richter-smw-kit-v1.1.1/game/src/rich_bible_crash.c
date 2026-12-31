/* rich_bible_crash.c - Bible crash (id 26) book/pages/beam behaviour
 * and render.  See rich_bible_crash.h for the full spec, the exact
 * update schedule (park after U8, latch at U168, book death U192,
 * beam 120 updates), the Agunea VRAM/palette arbitration rules, and
 * the mandatory integration contract.  Crash-only module: the
 * normal Bible book/trail (PLW 5) is out of scope here.
 */
#include "rich_bible_crash.h"

#ifdef RICHTER_PORT

#include <string.h>

#include "rich_subweapon.h"      /* RichSub_DamageRect, RICH_SUB_HOME_FIRST */
#include "rich_subweapon_art.h"  /* bible_frames, bible_tiles, bible_pal */
#include "rich_oam_alloc.h"      /* RichOam_AllocLow, RichOam_WriteEx */
#include "rich_palette.h"        /* RichPal_Register */
#include "rich_agunea_game.h"    /* rich_ag_rcos / rich_ag_rsin */
#include "rich_agunea_draw.h"    /* RichAgDraw_LastEntries */
#include "richter_sfx.h"         /* RichSfxPlay */

/* Bridges declared locally, mirroring rich_axe_crash.c practice (no
 * shared header edits from this module). */
void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

#define BC_Q16_ONE        65536
#define BC_SLOT_LO        ((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u) /* 0x52 */
#define BC_SLOT_HUD_LO    0x1EAu  /* first HUD-owned slot (exclusive) */
#define BC_SLOT_COUNT     (0x1E9u - 0x52u + 1u)
#define BC_PAGES          6
#define BC_BEAM_QUADS     6
#define BC_MAX_CAND       288

/* ---- state ------------------------------------------------------------ */

typedef struct RichBibleCPage {
  int32_t x, y;    /* world px, floor of the Q16 book pos + offset */
  int32_t half;    /* perspective half (drawn fixed 16x16) */
} RichBibleCPage;

typedef struct RichBibleCBook {
  uint8_t  active;
  uint8_t  step;        /* session19 1..9 */
  int8_t   facing;      /* spawn facing, kept forever */
  int16_t  timer;       /* bcUnk82, reused by steps 2/3/7/8 */
  int16_t  fade;        /* bcUnk84: 0x40 -> 0 in step 4 */
  int16_t  phase;       /* bcUnk7C spin, &0xFFF */
  int16_t  radius;      /* bcUnk80: +4 step 6, -2 step 9 */
  int16_t  tilt;        /* bcUnk7E basis: +/-0x200 */
  int16_t  volume;      /* bcVolume: 0x60, -4 per quarter hit */
  int32_t  x_q16, y_q16, vx_q16, vy_q16;
  int32_t  decay_q16;   /* bcUnk88 in Q16 (+/-1.5 px/tick) */
  uint32_t bornTick;    /* s_now of the spawn tick (no update then) */
  uint32_t updates;     /* updates executed (U counter, diagnostic) */
} RichBibleCBook;

typedef struct RichBibleCBeamQuad {
  int32_t xy[8];        /* world px: far_i, near_i, far_j, near_j */
  uint8_t rgbNear[3];   /* near colour triple @i, 0..96 per channel */
  uint8_t rgbFar[3];    /* far colour triple @j (verify C1 order) */
} RichBibleCBeamQuad;

typedef struct RichBibleCBeam {
  uint8_t  active;
  uint8_t  step;         /* session19 1..3 */
  uint8_t  hitboxState;  /* 0 until age 60, then 2 */
  uint8_t  quadHidden;   /* 1 on the spawn frame (BB-3), cleared U1 */
  uint8_t  invuln;
  int8_t   facing;
  int16_t  stretchRate;  /* bbUnk7C: +/-16 */
  int32_t  off;          /* bbUnk7E: far-edge x offset, init +/-2 */
  int32_t  age;          /* bbUnk80: counts in every step */
  int32_t  x, y;         /* origin px (parked book pos, outlives book) */
  int32_t  boxCx, boxCy, halfW, halfH;
  uint32_t bornTick;     /* s_now of materialisation (no update then) */
  RichBibleCBeamQuad quads[BC_BEAM_QUADS];
} RichBibleCBeam;

typedef struct RichBibleCPend {
  uint8_t  active;
  int8_t   facing;
  int32_t  x, y;         /* factory pos frozen at queue time (px) */
  uint32_t eligibleTick; /* queue tick + 1 (entity-factory latency) */
} RichBibleCPend;

static RichBibleCBook  s_book;
static RichBibleCBeam  s_beam;
static RichBibleCPend  s_pend;
/* Shared pages (written by the book, read by the beam).  Never
 * cleared with the book slot: the beam reads the stale U191 pages
 * on the book death tick (verify C3).  Zeroed only by Reset/spawn. */
static RichBibleCPage  s_pages[BC_PAGES];

static uint8_t  s_ready;
static uint32_t s_now;        /* own tick clock (Tick calls since Reset) */
static uint32_t s_tickParam;  /* last tick argument (diagnostic) */
static int32_t  s_viewX, s_viewY;

/* Per-frame draw state (reset by every RichBibleC_Draw). */
static int      s_entries, s_dropped;
static uint8_t  s_palDone[8];
static uint16_t s_fadePal[16];   /* scaled 0x19F row for this frame */
static uint16_t s_beamPal[16];   /* synth hue ramp row */
static uint8_t  s_beamPalBuilt;

/* ---- VRAM layout (static lazy, Agunea bank-1 cell order) ------------- */

static uint8_t  s_layoutReady;
static uint8_t  s_occ[BC_SLOT_COUNT];      /* slots 0x52..0x1E9 */
static uint16_t s_bookTopHome, s_pageHome;
static uint16_t s_botHome[2];              /* book bottom singles */
static uint16_t s_beamHome[16];            /* colour indices 1..15 */

static int32_t bc_abs32(int32_t v) { return v < 0 ? -v : v; }

static int16_t bc_clamp16(int32_t v)
{
  if (v > 32767) return 32767;
  if (v < -32768) return -32768;
  return (int16_t)v;
}

static int bc_slot_ok(uint16_t slot)
{
  return slot >= (uint16_t)BC_SLOT_LO && slot < (uint16_t)BC_SLOT_HUD_LO;
}

/* Next 2x2 cell home in Agunea bank-1 order (rows 0,2,4,... even
 * cols).  A home is accepted only when all four member slots stay
 * below the HUD span 0x1EA (i.e. home+17 < 0x1EA). */
static uint16_t bc_next_quad_home(int *cell)
{
  while (*cell < 64) {
    int c = (*cell)++;
    uint16_t home = (uint16_t)(0x100u + (uint16_t)(((c / 8) * 2) * 16 +
                                                     (c % 8) * 2));
    if (home + 17u >= (uint16_t)BC_SLOT_HUD_LO) continue;
    if (home < (uint16_t)BC_SLOT_LO) continue;
    return home;
  }
  return 0xFFFFu;
}

static void bc_mark_quad(uint16_t home)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u };
  int k;
  for (k = 0; k < 4; k++) {
    uint16_t s = (uint16_t)(home + kOff[k]);
    if (s >= (uint16_t)BC_SLOT_LO && s <= 0x1E9u)
      s_occ[s - (uint16_t)BC_SLOT_LO] = 1u;
  }
}

/* Crash-only slice (verify M2 recount): quad cells for the book top
 * (tiles 0-3), the crash page (tiles 6-9) and the 15 beam-solid
 * colour cells (60 slots), plus 2 singles for the book bottom
 * (tiles 4,5): 70 slots.  The Agunea line-single slots 0xE0/0xE1
 * are reserved before the singles scan. */
static void bc_build_layout(void)
{
  uint16_t alloc[17];
  int cell = 0, i, cursor;

  if (s_layoutReady) return;
  memset(s_occ, 0, sizeof(s_occ));
  s_occ[0xE0u - (uint16_t)BC_SLOT_LO] = 1u;
  s_occ[0xE1u - (uint16_t)BC_SLOT_LO] = 1u;
  for (i = (int)RICH_HUD2_FIRST; i <= (int)RICH_HUD2_SPARKLE_HOME; i++)
    s_occ[i - (int)BC_SLOT_LO] = 1u;   /* HUD world span 0x56..0x5F: never (defensive) */
  s_bookTopHome = s_pageHome = 0xFFFFu;
  s_botHome[0] = s_botHome[1] = 0xFFFFu;
  for (i = 1; i < 16; i++) s_beamHome[i] = 0xFFFFu;

  for (i = 0; i < 17; i++) {
    alloc[i] = bc_next_quad_home(&cell);
    if (alloc[i] != 0xFFFFu) bc_mark_quad(alloc[i]);
  }
  s_bookTopHome = alloc[0];
  s_pageHome = alloc[1];
  for (i = 1; i < 16; i++) s_beamHome[i] = alloc[1 + i];

  cursor = (int)BC_SLOT_LO;
  for (i = 0; i < 2; i++) {
    while (cursor <= 0x1E9 && s_occ[cursor - (int)BC_SLOT_LO]) cursor++;
    if (cursor > 0x1E9) break;
    s_botHome[i] = (uint16_t)cursor;
    s_occ[cursor - (int)BC_SLOT_LO] = 1u;
    cursor++;
  }
  s_layoutReady = 1u;
}

/* ---- crash-book update -------------------------------------------------- */

/* Pages recompute (session19 :4941-4954 transcribed; tilt-d == 0
 * term kept).  Division is C truncating division, matching JS
 * Math.trunc (divisor s2 > 0 always on this path). */
static void bc_recompute_pages(void)
{
  static const int16_t kAngles[BC_PAGES] = {
    0x400, 0x6AB, 0x955, 0xC00, 0xEAB, 0x1155
  };
  int32_t sp44 = rich_ag_rsin((int32_t)s_book.tilt);
  int32_t sp4C = rich_ag_rcos((int32_t)s_book.tilt);
  int32_t bx = s_book.x_q16 >> 16;
  int32_t by = s_book.y_q16 >> 16;
  int k;

  for (k = 0; k < BC_PAGES; k++) {
    int32_t ang = ((int32_t)s_book.phase + (int32_t)kAngles[k]) & 0xFFF;
    int32_t sp48 = (rich_ag_rsin(ang) * (int32_t)s_book.radius) >> 12;
    int32_t sp40 = (rich_ag_rcos(ang) * (int32_t)s_book.radius) >> 12;
    int32_t s6 = ((sp4C * 0 + sp44 * sp40) >> 12);
    int32_t s2 = ((sp4C * sp40 - sp44 * 0) >> 12) + 0x200;
    int32_t s5;
    s6 = (s6 << 9) / s2;
    s5 = (sp48 << 9) / s2;
    s_pages[k].x = bx + s6;
    s_pages[k].y = by + s5;
    s_pages[k].half = s2 ? (0x1000 / s2) : 8;
  }
}

/* One crash-book update.  Returns 1 on the death tick (step 9
 * radius <= 0: early return, volume/pages skipped this tick). */
static int bc_book_update(RichFsm *fsm)
{
  RichBibleCBook *b = &s_book;
  int dead = 0;

  b->updates++;

  if (b->step == 1u) b->step = 2u;
  if (b->step == 2u) {
    b->x_q16 += b->vx_q16;
    b->y_q16 += b->vy_q16;
    b->vx_q16 -= b->decay_q16;
    b->vy_q16 -= BC_Q16_ONE / 2;               /* -0.5 px/tick */
    if (++b->timer >= 8) { b->timer = 0; b->step = 3u; }
  } else if (b->step == 3u) {
    if (++b->timer > 5) { b->timer = 0; b->step = 4u; }
  } else if (b->step == 4u) {
    b->fade = (int16_t)(b->fade - 4);
    if (b->fade <= 0) b->step = 5u;
  } else if (b->step == 5u) {
    b->step = 6u;                              /* fallthrough (once) */
    b->phase = (int16_t)((b->phase + 0x80) & 0xFFF);
    b->radius = (int16_t)(b->radius + 4);
    if (b->radius >= 0x30) b->step = 7u;
  } else if (b->step == 6u) {
    b->phase = (int16_t)((b->phase + 0x80) & 0xFFF);
    b->radius = (int16_t)(b->radius + 4);
    if (b->radius >= 0x30) b->step = 7u;
  } else if (b->step == 7u) {
    b->phase = (int16_t)((b->phase + 0x80) & 0xFFF);
    if (++b->timer >= 0x1E) {
      /* BP60 beam factory (entity-created: materialises next tick
       * in the factory phase, at this parked pos/facing). */
      s_pend.active = 1u;
      s_pend.facing = b->facing;
      s_pend.x = b->x_q16 >> 16;
      s_pend.y = b->y_q16 >> 16;
      s_pend.eligibleTick = s_now + 1u;
      b->timer = 0;
      b->step = 8u;
    }
  } else if (b->step == 8u) {
    b->phase = (int16_t)((b->phase + 0x80) & 0xFFF);
    if (++b->timer >= 0x60) {
      if (fsm) rich_fsm_crash_latch(fsm);      /* p.unk4E = 1 (U168) */
      b->step = 9u;
    }
  } else if (b->step == 9u) {
    b->phase = (int16_t)((b->phase + 0x80) & 0xFFF);
    b->radius = (int16_t)(b->radius - 2);
    if (b->radius <= 0) dead = 1;
  } else {
    b->step = 1u;
  }
  if (dead) return 1;                          /* no volume/pages */

  /* Volume SFX (verify C2): play at the current volume, decay only
   * inside this quarter+step<9 gate; vol-0 calls continue.  The
   * staging RichSfxPlay has no volume argument (see header). */
  if (b->phase == 0x100 || b->phase == 0x500 ||
      b->phase == 0x900 || b->phase == 0xD00) {
    if (b->step < 9u) {
      RichSfxPlay((uint16_t)RICH_BIBLEC_SFX_VOLUME);
      if (b->step >= 5u) b->volume = (int16_t)(b->volume - 4);
      if (b->volume < 0) b->volume = 0;
    }
  }

  bc_recompute_pages();
  return 0;
}

/* ---- beam update -------------------------------------------------------- */

/* FSM training dummy (harness parity with Agunea/Vibhuti
 * projectileHit): strict AABB of the beam box vs the dummy box.
 * Session19 1-HP placeholder: hp--, flash 12, dead at hp 0.  No
 * respawn here (oracle-fed, verify M5b); no reflect (M5a deferred). */
static int bc_beam_dummy_hit(RichFsm *fsm, int32_t cx, int32_t cy,
                             int32_t hw, int32_t hh)
{
  int32_t x0, y0, x1, y1, ex0, ey0, ex1, ey1;
  if (!fsm || !fsm->enemy_enabled || fsm->enemy_dead ||
      !fsm->enemy_hitbox_state)
    return 0;
  x0 = cx - hw; y0 = cy - hh; x1 = cx + hw; y1 = cy + hh;
  ex0 = (fsm->enemy_cx >> 16) - (int32_t)fsm->enemy_half_w;
  ey0 = (fsm->enemy_bottom >> 16) - 2 * (int32_t)fsm->enemy_half_h;
  ex1 = (fsm->enemy_cx >> 16) + (int32_t)fsm->enemy_half_w;
  ey1 = (fsm->enemy_bottom >> 16);
  if (x0 < ex1 && x1 > ex0 && y0 < ey1 && y1 > ey0) {
    if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
    fsm->enemy_flash = 12u;
    if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;
    return 1;
  }
  return 0;
}

/* Beam painter colour: |rsin(arg)*96 >> 12| - arithmetic shift
 * BEFORE abs, transcribed exactly (session19 :4999-5004). */
static int bc_beam_chan(int32_t age, int32_t mult, int idx)
{
  int32_t v = (rich_ag_rsin(age * mult + idx * 256) * 96) >> 12;
  return (int)(v < 0 ? -v : v);
}

static void bc_beam_paint(void)
{
  int i;
  s_beam.quadHidden = 0u;
  for (i = 0; i < BC_BEAM_QUADS; i++) {
    int j = (i + 2) >= BC_BEAM_QUADS ? (i + 2) - BC_BEAM_QUADS : (i + 2);
    RichBibleCBeamQuad *q = &s_beam.quads[i];
    /* Verify C1: near (20,15,10)@i, far (15,10,20)@j. */
    q->xy[0] = s_pages[i].x + s_beam.off;
    q->xy[1] = s_pages[i].y;
    q->xy[2] = s_pages[i].x;
    q->xy[3] = s_pages[i].y;
    q->xy[4] = s_pages[j].x + s_beam.off;
    q->xy[5] = s_pages[j].y;
    q->xy[6] = s_pages[j].x;
    q->xy[7] = s_pages[j].y;
    q->rgbNear[0] = (uint8_t)bc_beam_chan(s_beam.age, 20, i);
    q->rgbNear[1] = (uint8_t)bc_beam_chan(s_beam.age, 15, i);
    q->rgbNear[2] = (uint8_t)bc_beam_chan(s_beam.age, 10, i);
    q->rgbFar[0] = (uint8_t)bc_beam_chan(s_beam.age, 15, j);
    q->rgbFar[1] = (uint8_t)bc_beam_chan(s_beam.age, 10, j);
    q->rgbFar[2] = (uint8_t)bc_beam_chan(s_beam.age, 20, j);
  }
}

/* One beam update (pre-existing beam only).  The age-120 tick
 * deactivates with an early return: no painter/hitbox/hit test. */
static void bc_beam_update(RichFsm *fsm)
{
  RichBibleCBeam *e = &s_beam;
  int32_t maxY = 0, half;
  int j;

  if (e->step == 1u) {
    if (++e->age >= 0x3C) {
      e->hitboxState = 2u;
      RichSfxPlay((uint16_t)RICH_BIBLEC_SFX_BEAM_APPEAR); /* 0x62F */
      RichSfxPlay((uint16_t)RICH_BIBLEC_SFX_BEAM_BANG);   /* 0x635 */
      e->step = 2u;
    }
  } else if (e->step == 2u) {
    e->age++;
    e->off += e->stretchRate;
    /* Screen-space exit test (do not retune; verify C6: no age cap
     * is added in step 2). */
    if ((s_pages[1].x - s_viewX) + e->off < -0x50 ||
        (s_pages[1].x - s_viewX) + e->off > 0x150)
      e->step = 3u;
  } else if (e->step == 3u) {
    if (++e->age >= 0x78) { e->active = 0u; return; }
  } else {
    e->active = 0u;
    return;
  }

  bc_beam_paint();

  for (j = 0; j < BC_PAGES; j++) {
    int32_t ay = bc_abs32(s_pages[j].y);
    if (ay > maxY) maxY = ay;
  }
  half = e->off / 2;                       /* C trunc toward zero */
  e->halfW = bc_abs32(half);
  e->boxCx = e->x + half;
  e->boxCy = e->y;
  e->halfH = maxY - e->y;                  /* absolute Y (verify C7) */
  if (e->halfH < 0) e->halfH = 0;

  /* Damage: beam only (book/pages have no hitbox).  Containers are
   * stubbed (session19 container pass deferred to W14 - no live
   * container call wired yet).  nfi 32 per projectile. */
  if (e->hitboxState != 0u && e->halfW > 0 && e->halfH > 0 &&
      e->invuln == 0u) {
    if (bc_beam_dummy_hit(fsm, e->boxCx, e->boxCy, e->halfW, e->halfH) ||
        RichSub_DamageRectKind(bc_clamp16(e->boxCx), bc_clamp16(e->boxCy),
                           bc_clamp16(e->halfW),
                           bc_clamp16(e->halfH), RICH_SUB_DMG_CRASH) > 0)
      e->invuln = (uint8_t)RICH_BIBLEC_BEAM_NFI;
  }
}

static void bc_spawn_beam(void)
{
  memset(&s_beam, 0, sizeof(s_beam));
  s_beam.active = 1u;
  s_beam.step = 1u;
  s_beam.hitboxState = 0u;
  s_beam.quadHidden = 1u;                  /* session19 spawn frame */
  s_beam.facing = s_pend.facing;
  s_beam.stretchRate = (int16_t)(s_pend.facing < 0 ? -16 : 16);
  s_beam.off = s_pend.facing < 0 ? -2 : 2;
  s_beam.age = 0;
  s_beam.x = s_pend.x;
  s_beam.y = s_pend.y;
  s_beam.boxCx = s_pend.x;
  s_beam.boxCy = s_pend.y;
  s_beam.bornTick = s_now;
}

static void bc_spawn_book(const RichFsmOut *out)
{
  int k;
  memset(&s_book, 0, sizeof(s_book));
  /* Singleton replace semantics (verify C12): a live beam/pending
   * from the previous cast is dropped with the old book. */
  memset(&s_beam, 0, sizeof(s_beam));
  memset(&s_pend, 0, sizeof(s_pend));

  s_book.active = 1u;
  s_book.step = 1u;
  s_book.facing = (int8_t)(out->facing < 0 ? -1 : 1);
  /* M3: crash book spawns at the current live player pos. */
  s_book.x_q16 = out->x_q16;
  s_book.y_q16 = out->y_q16;
  s_book.vx_q16 = (s_book.facing < 0 ? (12 * BC_Q16_ONE)
                                     : (-12 * BC_Q16_ONE));
  s_book.vy_q16 = -4 * BC_Q16_ONE;
  s_book.decay_q16 = s_book.facing < 0 ? (3 * (BC_Q16_ONE / 2))
                                       : (-3 * (BC_Q16_ONE / 2));
  s_book.tilt = (int16_t)(s_book.facing < 0 ? -0x200 : 0x200);
  s_book.fade = 0x40;
  s_book.volume = 0x60;
  s_book.bornTick = s_now;

  for (k = 0; k < BC_PAGES; k++) {
    s_pages[k].x = out->x_q16 >> 16;
    s_pages[k].y = out->y_q16 >> 16;
    s_pages[k].half = 8;
  }
}

/* ---- public reset / tick ---------------------------------------------- */

static void bc_reset_internal(void)
{
  memset(&s_book, 0, sizeof(s_book));
  memset(&s_beam, 0, sizeof(s_beam));
  memset(&s_pend, 0, sizeof(s_pend));
  memset(s_pages, 0, sizeof(s_pages));
  memset(s_palDone, 0, sizeof(s_palDone));
  memset(s_fadePal, 0, sizeof(s_fadePal));
  memset(s_beamPal, 0, sizeof(s_beamPal));
  memset(s_occ, 0, sizeof(s_occ));
  s_beamPalBuilt = 0u;
  s_layoutReady = 0u;
  s_bookTopHome = s_pageHome = 0xFFFFu;
  s_botHome[0] = s_botHome[1] = 0xFFFFu;
  s_now = 0;
  s_tickParam = 0;
  s_viewX = 0;
  s_viewY = 0;
  s_entries = 0;
  s_dropped = 0;
  s_ready = 1u;
}

static void bc_ensure_init(void)
{
  if (!s_ready) bc_reset_internal();
}

void RichBibleC_Reset(void)
{
  bc_reset_internal();
}

void RichBibleC_OnAttempt(void)
{
  /* Documented no-op: the crash consumes no RNG/grunt draw on any
   * attempt path (session19 tryCrash has no SGrunt; the yell is
   * played on the successful spawn_crash event in Tick). */
  bc_ensure_init();
}

int RichBibleC_Count(void)
{
  int n = 0;
  if (s_book.active) n++;
  if (s_beam.active) n++;
  if (s_pend.active) n++;
  return n;
}

void RichBibleC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int bookWas, beamWas;

  bc_ensure_init();
  if (!fsm || !out) return;
  s_tickParam = tick;
  s_now++;
  rich_step_camera(&s_viewX, &s_viewY);

  bookWas = s_book.active && s_book.bornTick < s_now;
  beamWas = s_beam.active && s_beam.bornTick < s_now;

  /* 1. Beam invuln-- for the pre-existing beam (session19 loop-top;
   *    a beam materialised this tick is untouched). */
  if (beamWas && s_beam.invuln > 0u) s_beam.invuln = (uint8_t)(s_beam.invuln - 1u);

  /* 2. Crash book update (BB-2: book before beam) + volume + pages.
   *    Death tick frees the slot but keeps the stale pages. */
  if (bookWas) {
    if (bc_book_update(fsm)) s_book.active = 0u;
  }

  /* 3. Beam update (reads this tick's pages, or the stale U191
   *    pages on the book death tick). */
  if (beamWas && s_beam.active) bc_beam_update(fsm);

  /* 4. Crash attempt (session19 player phase, after projectiles):
   *    yell + singleton book spawn/replace.  The new book is
   *    just-spawned: no update/hit test this tick. */
  if ((unsigned)out->spawn_crash == RICH_BIBLEC_CRASH_ID) {
    RichSfxPlay((uint16_t)RICH_BIBLEC_SFX_YELL);
    bc_spawn_book(out);
  }

  /* 5. Factory phase: a beam pending queued on an earlier tick
   *    materialises now (spawn frame hidden, first update next
   *    tick).  A pending queued this tick waits (eligible+1). */
  if (s_pend.active && s_now >= s_pend.eligibleTick) {
    bc_spawn_beam();
    s_pend.active = 0u;
  }
}

/* ---- draw -------------------------------------------------------------- */

typedef struct RichBibleCEnt {
  int sx, sy;
  uint16_t home;
  uint8_t is16;
} RichBibleCEnt;

/* Synth hue ramp (15 entries, indices 1..15; HSV hue wheel,
 * S=1 V=31 in 5-bit channels) as (r,g,b) triples. */
static const uint8_t s_beamRampRGB[16][3] = {
  { 0, 0, 0 },
  { 31, 0, 0 }, { 31, 12, 0 }, { 31, 25, 0 }, { 25, 31, 0 },
  { 12, 31, 0 }, { 0, 31, 0 }, { 0, 31, 12 }, { 0, 31, 25 },
  { 0, 25, 31 }, { 0, 12, 31 }, { 0, 0, 31 }, { 12, 0, 31 },
  { 25, 0, 31 }, { 31, 0, 25 }, { 31, 0, 12 }
};

/* Scaled 0x19F row for the current fade: per-channel
 * (c*bcUnk84 + 64)/128, index 0 stays 0 (verify C10 rounding; the
 * U26-U29 tail stays near-black, documented residual). */
static void bc_build_fade_pal(void)
{
  int i;
  for (i = 0; i < 16; i++) {
    uint16_t w = bible_pal[1][i];
    uint16_t r, g, b;
    if (i == 0) { s_fadePal[i] = 0u; continue; }
    r = (uint16_t)(((w & 31u) * (uint16_t)s_book.fade + 64u) / 128u);
    g = (uint16_t)(((((w >> 5) & 31u) * (uint16_t)s_book.fade) + 64u) / 128u);
    b = (uint16_t)(((((w >> 10) & 31u) * (uint16_t)s_book.fade) + 64u) / 128u);
    if (r > 31u) r = 31u;
    if (g > 31u) g = 31u;
    if (b > 31u) b = 31u;
    s_fadePal[i] = (uint16_t)(r | (uint16_t)(g << 5) | (uint16_t)(b << 10));
  }
}

static void bc_pal_lazy(uint8_t pal)
{
  if (pal >= 8u || s_palDone[pal]) return;
  if (pal == RICH_BIBLEC_PAL_BOOK) {
    RichPal_Register(pal, bible_pal[0], 11u);
  } else if (pal == RICH_BIBLEC_PAL_BOOK_FADE) {
    bc_build_fade_pal();
    RichPal_Register(pal, s_fadePal, 10u);
  } else if (pal == RICH_BIBLEC_PAL_PAGE) {
    RichPal_Register(pal, bible_pal[4], 10u);
  } else if (pal == RICH_BIBLEC_PAL_BEAM) {
    int i;
    if (!s_beamPalBuilt) {
      for (i = 0; i < 16; i++) {
        s_beamPal[i] = (uint16_t)(s_beamRampRGB[i][0] |
                                  ((uint16_t)s_beamRampRGB[i][1] << 5) |
                                  ((uint16_t)s_beamRampRGB[i][2] << 10));
      }
      s_beamPalBuilt = 1u;
    }
    RichPal_Register(pal, s_beamPal, 13u);
  } else {
    return;
  }
  s_palDone[pal] = 1u;
}

static int bc_cull16(int sx, int sy)
{
  return sx >= -16 && sx <= 255 && sy >= 0 && sy < 224;
}

static int bc_cull8(int sx, int sy)
{
  return sx >= -8 && sx <= 255 && sy >= 0 && sy <= 0xEF;
}

static int bc_group_blank(const RichSubGroup *grp)
{
  if (grp->flags & RICH_SUB_F_BLANK) return 1;
  if (grp->w == 16 && grp->h == 16)
    return grp->tile[0] == RICH_SUB_BLANK_TILE &&
           grp->tile[1] == RICH_SUB_BLANK_TILE &&
           grp->tile[2] == RICH_SUB_BLANK_TILE &&
           grp->tile[3] == RICH_SUB_BLANK_TILE;
  return grp->tile[0] == RICH_SUB_BLANK_TILE;
}

/* Book (atomic): frame 0 steps 2-3 / frame 1 step 4.  If the
 * visible groups do not fit the low pool the whole book drops. */
static void bc_emit_book(void)
{
  int frameIdx = (s_book.step >= 4u) ? 1 : 0;
  uint8_t pal = (frameIdx == 1) ? (uint8_t)RICH_BIBLEC_PAL_BOOK_FADE
                                : (uint8_t)RICH_BIBLEC_PAL_BOOK;
  const RichSubFrame *fr = &bible_frames[frameIdx];
  RichBibleCEnt vis[3];
  uint8_t idx[3];
  int cx = (int)(s_book.x_q16 >> 16) - (int)s_viewX;
  int cy = (int)(s_book.y_q16 >> 16) - (int)s_viewY;
  int g, n = 0, got, i;

  if (!fr->groups) return;
  for (g = 0; g < (int)fr->groupCount && n < 3; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    int sx, sy;
    uint16_t home;
    if (bc_group_blank(grp)) continue;
    sx = cx + (int)grp->x;
    sy = cy + (int)grp->y;
    if (grp->w == 16 && grp->h == 16) {
      home = s_bookTopHome;
      if (home == 0xFFFFu || !bc_cull16(sx, sy)) continue;
      vis[n].is16 = 1u;
    } else if (grp->w == 8 && grp->h == 8) {
      home = (g == 1) ? s_botHome[0] : s_botHome[1];
      if (home == 0xFFFFu || !bc_cull8(sx, sy)) continue;
      vis[n].is16 = 0u;
    } else {
      continue;
    }
    vis[n].sx = sx;
    vis[n].sy = sy;
    vis[n].home = home;
    n++;
  }
  if (n == 0) return;
  got = RichOam_AllocLow(idx, n);
  if (got < n) { s_dropped += n; return; }
  bc_pal_lazy(pal);
  for (i = 0; i < n; i++) {
    RichOam_WriteEx(idx[i], vis[i].sx, vis[i].sy, vis[i].home, pal,
                    (uint8_t)RICH_BIBLEC_PRIO, 0u, vis[i].is16);
    s_entries++;
  }
}

static void bc_emit_pages(void)
{
  int k;
  for (k = 0; k < BC_PAGES; k++) {
    uint8_t slot;
    int sx, sy;
    if (s_pageHome == 0xFFFFu) { s_dropped++; continue; }
    sx = (int)s_pages[k].x - (int)s_viewX - 8;
    sy = (int)s_pages[k].y - (int)s_viewY - 8;
    if (!bc_cull16(sx, sy)) continue;
    if (RichOam_AllocLow(&slot, 1) < 1) { s_dropped++; continue; }
    bc_pal_lazy((uint8_t)RICH_BIBLEC_PAL_PAGE);
    RichOam_WriteEx(slot, sx, sy, s_pageHome,
                    (uint8_t)RICH_BIBLEC_PAL_PAGE,
                    (uint8_t)RICH_BIBLEC_PRIO, 0u, 1u);
    s_entries++;
  }
}

/* Beam rasteriser candidates (file-static to keep Draw off a large
 * stack frame).  Deduped by screen tile top-left across quads. */
typedef struct RichBibleCCand {
  int32_t sx, sy;
  uint8_t quad, ord, colour;
} RichBibleCCand;

static RichBibleCCand s_cands[BC_MAX_CAND];
static int s_candN;

static int bc_quantise_beam(int r96, int g96, int b96)
{
  int r5 = (r96 * 31 + 48) / 96;
  int g5 = (g96 * 31 + 48) / 96;
  int b5 = (b96 * 31 + 48) / 96;
  int best = 1, bestD = 0x7FFFFFFF, k;
  if (r5 < 0) r5 = 0; else if (r5 > 31) r5 = 31;
  if (g5 < 0) g5 = 0; else if (g5 > 31) g5 = 31;
  if (b5 < 0) b5 = 0; else if (b5 > 31) b5 = 31;
  for (k = 1; k < 16; k++) {
    int dr = r5 - (int)s_beamRampRGB[k][0];
    int dg = g5 - (int)s_beamRampRGB[k][1];
    int db = b5 - (int)s_beamRampRGB[k][2];
    int d = dr * dr + dg * dg + db * db;
    if (d < bestD) { bestD = d; best = k; }
  }
  return best;
}

static int bc_beam_colour_idx(const RichBibleCBeamQuad *q,
                              int32_t tNum, int32_t tDen)
{
  int r96, g96, b96, c;
  int nearC[3], farC[3], val[3];
  for (c = 0; c < 3; c++) {
    nearC[c] = q->rgbNear[c];
    farC[c] = q->rgbFar[c];
    val[c] = nearC[c] + (farC[c] - nearC[c]) * (int)tNum / (int)tDen;
    if (val[c] < 0) val[c] = 0;
    if (val[c] > 96) val[c] = 96;
  }
  r96 = val[0]; g96 = val[1]; b96 = val[2];
  return bc_quantise_beam(r96, g96, b96);
}

static void bc_cand_add(int32_t sx, int32_t sy, uint8_t quad, uint8_t ord,
                        uint8_t colour)
{
  int i;
  if (colour < 1u || colour > 15u) return;
  for (i = 0; i < s_candN; i++)
    if (s_cands[i].sx == sx && s_cands[i].sy == sy) return; /* dedupe */
  if (s_candN >= BC_MAX_CAND) { s_dropped++; return; }
  s_cands[s_candN].sx = sx;
  s_cands[s_candN].sy = sy;
  s_cands[s_candN].quad = quad;
  s_cands[s_candN].ord = ord;
  s_cands[s_candN].colour = colour;
  s_candN++;
}

/* Parallelogram point test for one grid centre against the quad
 * pi + t*(pj-pi) + u*(off,0).  On success *tNum/*tDen (den > 0) is
 * the along-quad parameter used for the colour gradient. */
static int bc_quad_contains(int32_t cx, int32_t cy, int32_t pix, int32_t piy,
                            int32_t pjx, int32_t pjy, int32_t off,
                            int32_t *tNum, int32_t *tDen)
{
  int32_t dx = pjx - pix, dy = pjy - piy;
  int32_t wx = cx - pix, wy = cy - piy;
  int32_t denom = -dy * off;          /* cross(d, e) */
  int32_t tn = -wy * off;             /* cross(w, e) */
  int32_t un = dx * wy - dy * wx;     /* cross(d, w) */
  if (denom == 0) return 0;           /* degenerate (zero-area) quad */
  if (denom < 0) { denom = -denom; tn = -tn; un = -un; }
  if (tn < 0 || tn > denom || un < 0 || un > denom) return 0;
  *tNum = tn;
  *tDen = denom;
  return 1;
}

static void bc_emit_beam(void)
{
  int qi, ord, maxOrd = 0;
  int32_t off = s_beam.off;

  s_candN = 0;
  for (qi = 0; qi < BC_BEAM_QUADS; qi++) {
    int j = (qi + 2) >= BC_BEAM_QUADS ? (qi + 2) - BC_BEAM_QUADS
                                      : (qi + 2);
    const RichBibleCBeamQuad *q = &s_beam.quads[qi];
    int32_t pix = s_pages[qi].x - s_viewX;
    int32_t piy = s_pages[qi].y - s_viewY;
    int32_t pjx = s_pages[j].x - s_viewX;
    int32_t pjy = s_pages[j].y - s_viewY;
    int ordForQuad = 0;

    if (bc_abs32(off) >= 16) {
      /* Grid fill: 16x16 tiles on the 16 px screen grid whose
       * centre is inside the quad (16x16 solid entries, M2). */
      int32_t ty, tx;
      for (ty = 0; ty < 224; ty += 16) {
        for (tx = -16; tx < 256; tx += 16) {
          int32_t tNum = 0, tDen = 1;
          uint8_t colour;
          if (!bc_quad_contains(tx + 8, ty + 8, pix, piy, pjx, pjy,
                                off, &tNum, &tDen))
            continue;
          colour = (uint8_t)bc_beam_colour_idx(q, tNum, tDen);
          bc_cand_add(tx, ty, (uint8_t)qi, (uint8_t)ordForQuad, colour);
          ordForQuad++;
        }
      }
    } else {
      /* Thin step-1 marks: tiles centred along the chord
       * pi+off/2 -> pj+off/2, spaced <= 16 px Chebyshev. */
      int32_t halfOff = off / 2;
      int32_t dx = pjx - pix, dy = pjy - piy;
      int32_t cheb = bc_abs32(dx) > bc_abs32(dy) ? bc_abs32(dx)
                                                 : bc_abs32(dy);
      int32_t n = (cheb + 15) / 16;
      int32_t k;
      if (n < 1) n = 1;
      if (n > 16) n = 16;
      for (k = 0; k < n; k++) {
        int32_t tNum = 2 * k + 1, tDen = 2 * n;
        int32_t cx = pix + halfOff + (dx * tNum) / tDen;
        int32_t cy = piy + (dy * tNum) / tDen;
        int32_t sx = cx - 8, sy = cy - 8;
        uint8_t colour;
        if (!bc_cull16((int)sx, (int)sy)) continue;
        colour = (uint8_t)bc_beam_colour_idx(q, tNum, tDen);
        bc_cand_add(sx, sy, (uint8_t)qi, (uint8_t)ordForQuad, colour);
        ordForQuad++;
      }
    }
    if (ordForQuad > maxOrd) maxOrd = ordForQuad;
  }

  /* Round-robin across quads; dropped once the low pool runs out
   * (HUD/whip pre-claims make the effective budget < 64, C11). */
  for (ord = 0; ord < maxOrd; ord++) {
    for (qi = 0; qi < BC_BEAM_QUADS; qi++) {
      int i, found = -1;
      uint8_t slot;
      for (i = 0; i < s_candN; i++) {
        if ((int)s_cands[i].quad == qi && (int)s_cands[i].ord == ord) {
          found = i;
          break;
        }
      }
      if (found < 0) continue;
      if (s_beamHome[s_cands[found].colour] == 0xFFFFu) {
        s_dropped++;
        continue;
      }
      if (RichOam_AllocLow(&slot, 1) < 1) { s_dropped++; continue; }
      bc_pal_lazy((uint8_t)RICH_BIBLEC_PAL_BEAM);
      RichOam_WriteEx(slot, (int)s_cands[found].sx,
                      (int)s_cands[found].sy,
                      s_beamHome[s_cands[found].colour],
                      (uint8_t)RICH_BIBLEC_PAL_BEAM,
                      (uint8_t)RICH_BIBLEC_PRIO, 0u, 1u);
      s_entries++;
    }
  }
}

void RichBibleC_Draw(void)
{
  bc_ensure_init();
  s_entries = 0;
  s_dropped = 0;
  memset(s_palDone, 0, sizeof(s_palDone));
  if (RichBibleC_Count() <= 0) return;
  bc_build_layout();

  /* Agunea arbitration (verify M6): while Agunea drew entries this
   * frame the borrowed homes and shared palette ids are Agunea's -
   * emit nothing, register nothing.  (LastEntries is this frame's
   * count only if the caller ran RichAgDraw_Frame first.) */
  if (RichAgDraw_LastEntries() > 0) {
    if (s_book.active && s_book.step >= 2u && s_book.step < 5u)
      s_dropped += 3;
    if (s_book.active && s_book.step >= 4u) s_dropped += BC_PAGES;
    if (s_beam.active && !s_beam.quadHidden) s_dropped += BC_BEAM_QUADS;
    return;
  }

  /* Deterministic emit/drop order: book -> pages -> beam. */
  if (s_book.active && s_book.step >= 2u && s_book.step < 5u)
    bc_emit_book();
  if (s_book.active && s_book.step >= 4u)
    bc_emit_pages();
  if (s_beam.active && !s_beam.quadHidden)
    bc_emit_beam();
}

/* ---- upload ------------------------------------------------------------- */

static void bc_upload_slot(uint16_t slot, const uint8_t *src)
{
  if (!bc_slot_ok(slot)) return;      /* >= 0x52, never HUD span */
  SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
}

static void bc_upload_quad_tiles(uint16_t home, const uint8_t *const tiles[4])
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int k;
  for (k = 0; k < 4; k++)
    bc_upload_slot((uint16_t)(home + kOff[k]), tiles[k]);
}

/* Solid colour tile: every pixel is palette index `idx` (1..15). */
static void bc_upload_quad_solid(uint16_t home, int idx)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u };
  uint8_t tile[32];
  int plane, r, k;
  memset(tile, 0, sizeof(tile));
  for (plane = 0; plane < 4; plane++) {
    uint8_t byte = ((idx >> plane) & 1) ? 0xFFu : 0u;
    for (r = 0; r < 8; r++)
      tile[(plane >> 1) * 16 + r * 2 + (plane & 1)] = byte;
  }
  for (k = 0; k < 4; k++)
    bc_upload_slot((uint16_t)(home + kOff[k]), tile);
}

void RichBibleC_Upload(void)
{
  const uint8_t *bookTiles[4];
  const uint8_t *pageTiles[4];
  int i;

  bc_ensure_init();
  /* Gated on live crash state; the mode-20 gate itself lives at the
   * single RichSub_Upload call site in smw_rtl.c.  Must run after
   * the gated Agunea upload (LastEntries==0 frames only in practice,
   * re-checked here) and before RichVramPager_Frame. */
  if (RichBibleC_Count() <= 0) return;
  if (RichAgDraw_LastEntries() > 0) return;
  bc_build_layout();

  bookTiles[0] = bible_tiles[0];
  bookTiles[1] = bible_tiles[1];
  bookTiles[2] = bible_tiles[2];
  bookTiles[3] = bible_tiles[3];
  pageTiles[0] = bible_tiles[6];
  pageTiles[1] = bible_tiles[7];
  pageTiles[2] = bible_tiles[8];
  pageTiles[3] = bible_tiles[9];

  if (s_bookTopHome != 0xFFFFu)
    bc_upload_quad_tiles(s_bookTopHome, bookTiles);
  if (s_pageHome != 0xFFFFu)
    bc_upload_quad_tiles(s_pageHome, pageTiles);
  if (s_botHome[0] != 0xFFFFu) bc_upload_slot(s_botHome[0], bible_tiles[4]);
  if (s_botHome[1] != 0xFFFFu) bc_upload_slot(s_botHome[1], bible_tiles[5]);
  for (i = 1; i < 16; i++) {
    if (s_beamHome[i] != 0xFFFFu) bc_upload_quad_solid(s_beamHome[i], i);
  }
}

#endif /* RICHTER_PORT */
