/* rich_bible_normal.c - normal Bible (PLW 5) game + render, self-contained.
 *
 * Implements session19 updateBible (engine.js:4589-4649) / updateDecoration
 * trail pages (engine.js:4337-4341,5404-5412) / ENT_BIBLE+BP62 spawn in Q16
 * integer arithmetic (research_w8_bible.md SS2, verify_w8_bible.md M1/M3/M4)
 * and draws the W3 bakes (bible_frames[0], bible_frames[3..9],
 * bible_tiles[38], bible_pal rows 0/2/3) to fixed VRAM homes overlapping
 * Agunea's rotated-hit region.  See rich_bible_normal.h for the full spec,
 * integration contract, recorded M5/M6 decisions and do-not-retune list.
 * Whole file is guarded by RICHTER_PORT like the other family modules.
 *
 * Tick order inside RichBibleN_Tick (mirrors session19 stepPlayer order as
 * adapted to the post-FSM port snapshot; research SS2.1/SS4.3):
 *   1. snapshot tick/view/camera; lag centre = previous Tick's out pos
 *   2. projectile phase, books in reverse spawn order: invuln-- (top of
 *      turn), handler (step machine, orbit on the LAGGED centre or eject
 *      ballistics, trail factory at the post-move pos, swish, step-4
 *      offscreen death, box sync), hit test, despawn bookkeeping
 *   3. trail page updates (alpha -= 8, timer--; dead pages freed here,
 *      before materialisation - verify M1 order)
 *   4. factory materialisation: pending pages created on EARLIER ticks
 *      become active (timer 7, alpha 0x60, no update this tick)
 *   5. throw event: out->spawn_subweapon==5 (one grunt RNG draw, then the
 *      book spawns at the lagged centre with current facing; it does not
 *      update or hit-test this tick and its quad stays hidden)
 *   6. lag register stores THIS tick's out pos, unconditionally (C8)
 */
#ifdef RICHTER_PORT
#include "rich_bible_normal.h"

#include <string.h>

#include "rich_subweapon_art.h"
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h"     /* RICH_SUB_HOME_FIRST/LIMIT, RichSub_DamageRect */
#include "rich_agunea_game.h"   /* rich_ag_rcos / rich_ag_rsin (rcosF/rsinF) */
#include "rich_agunea_draw.h"   /* RichAgDraw_LastEntries (arbitration) */
#include "richter_sfx.h"
#include "richter_step.h"       /* rich_step_camera */
#include "rich_vram_pager.h"

/* Defined in common_rtl.c; local declaration keeps this TU free of the
 * SMW mirror headers (Axe/Vibhuti pattern). */
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

/* SMW RAM, read-only here: player_current_layer_priority byte
 * (variables.h:358, g_ram+0x13F9); local extern mirrors
 * rich_rebound_normal.c:61 (uint8 is uint8_t, types.h:19) and keeps
 * this TU free of the variables.h macro surface. */
extern uint8_t g_ram[0x20000];
#define BIBLE_N_LAYER_PRIO_ADDR 0x13F9u

/* ---- render constants --------------------------------------------------- */

/* Logical palette ids (research SS5.2): book 7, fadeA 6, fadeB 5. */
#define BIBLE_N_PAL_BOOK   7u
#define BIBLE_N_PAL_FADE_A 6u
#define BIBLE_N_PAL_FADE_B 5u
#define BIBLE_N_PAL_PRIO_BOOK   11u
#define BIBLE_N_PAL_PRIO_FADE_A 12u
#define BIBLE_N_PAL_PRIO_FADE_B 13u
#define BIBLE_N_OBJ_PRIO_FRONT  3u
#define BIBLE_N_OBJ_PRIO_BEHIND 3u  /* was 2u: behind-body is achieved by OAM
                                       index (high pool), not priority bits;
                                       bits rank sprites vs BG only, and prio 2
                                       would sink behind entries behind
                                       BG1/BG2 priority-1 tiles (ppu.c ladder).
                                       See rich_axe_crash.h RICH_AXEC_PRIO note. */
#define BIBLE_N_MAX_DRAW   64    /* internal emit counter cap (peak real draw 20);
                                    the shared low/high pools are the real limits */

/* Fixed VRAM homes (slot numbers, 0x6000-page relative).  16x16 cells are
 * Agunea bank-1 rotated-hit cells 7..14 (SS5.3 overlap plan): cell 7 =
 * 0x10E, cells 8..14 = 0x120,0x122,...,0x12C (home = 0x100 + row*16 + col,
 * row=(cell/8)*2, col=(cell%8)*2; members home,+1,+16,+17 stay in bank 1).
 * Book-bottom singles use slots 0x52/0x53 (the dagger pair slots; the
 * 0x56..0x5F HUD world span is reserved, and dagger overlap is accepted,
 * as bible-crash singles already do).  Every slot is in
 * [0x52,0x1FF]; the HUD span 0x1EA..0x1FF is never touched. */
#define BIBLE_N_HOME_BOOK      0x10Eu   /* cell 7: book top 16x16 */
#define BIBLE_N_HOME_BOOK_LO_A 0x52u    /* book bottom-left 8x8 (dagger pair slot) */
#define BIBLE_N_HOME_BOOK_LO_B 0x53u    /* book bottom-right 8x8 (dagger pair slot) */
/* Page-age cell homes, age idx 0..6 (alphas 0x60..0x30). */
static const uint16_t s_biblePageHome[RICH_BIBLE_N_TRAIL_LIFE] = {
  0x120u, 0x122u, 0x124u, 0x126u, 0x128u, 0x12Au, 0x12Cu
};
#define BIBLE_N_HOME_BOOK_STRIP  0xCEu
static const uint16_t s_biblePageHomeStrip[RICH_BIBLE_N_TRAIL_LIFE] = {
  0xE2u, 0xE4u, 0xE6u, 0xE8u, 0xEAu, 0xECu, 0xEEu
};

/* ---- state --------------------------------------------------------------- */

typedef struct RichBibleNBook {
  uint8_t  active, dead, step;    /* step 1..4 (session19 numbering) */
  uint8_t  unk86;                 /* 0 pre-U1, 1 orbit, 2 eject/ballistic */
  int8_t   facing;                /* frozen spawn facing (-1/+1) */
  uint8_t  quadHidden;            /* 1 on the spawn frame only */
  uint8_t  hitboxState;           /* 2 for life (book never loses it) */
  uint8_t  hitEnemy, hitFlags;
  uint8_t  invuln;
  uint8_t  zFront;                /* last orbit zFront; retained in eject */
  uint8_t  pad;
  int16_t  unk82;                 /* tilt angle, -0x200..0x200 */
  int16_t  unk84;                 /* tilt velocity, +/-0x20 */
  uint16_t unk80;                 /* spin angle, &0xFFF */
  uint16_t unk7C;                 /* orbit/eject tick count, 0..300 */
  uint16_t unk7E;                 /* radius, 0..48 */
  int16_t  zSign;                 /* last orbit p3 (trace record) */
  int32_t  x_q16, y_q16, vx_q16, vy_q16;
  int32_t  boxCx_q16, boxCy_q16;  /* handler-tail box centre (= x,y) */
  uint32_t spawnTick;
  uint32_t seq;                   /* spawn order (reverse update pass) */
} RichBibleNBook;

/* Unified pending+active page pool (verify M1: 18 slots, peak 9/book). */
#define BIBLE_N_PAGE_FREE    0u
#define BIBLE_N_PAGE_PENDING 1u   /* BP62 factory created, spawns next tick */
#define BIBLE_N_PAGE_ACTIVE  2u   /* materialised, drawn, ageing */

typedef struct RichBibleNPage {
  uint8_t  state;                 /* BIBLE_N_PAGE_* */
  uint8_t  front;                 /* book zFront at creation (native D7) */
  uint8_t  timer;                 /* 7 at materialisation, -- per update */
  int16_t  trailAlpha;            /* 0x60 at spawn, -8 per update */
  int16_t  x, y;                  /* frozen pixel pos (post-move snapshot) */
  uint32_t createdTick;           /* pending creation tick (factory latency) */
  uint32_t spawnTick;             /* materialisation tick */
  uint32_t seq;                   /* creation order (draw: newest first) */
  uint32_t ownerSeq;              /* owning book seq (trace) */
} RichBibleNPage;

static RichBibleNBook s_book[RICH_BIBLE_N_MAX_BOOKS];
static RichBibleNPage s_page[RICH_BIBLE_N_MAX_PAGES];
static uint32_t s_lastTick;
static int32_t  s_viewX, s_viewY;          /* tick snapshot (logic) */
static int32_t  s_prevX_q16, s_prevY_q16;  /* lag register (previous out) */
static uint8_t  s_prevValid;
static uint32_t s_rng;
static uint8_t  s_ready;
static uint8_t  s_attemptPending;
static uint32_t s_bookSeq, s_pageSeq;
static int      s_pageDropsPending;        /* trail spawns dropped on full pool */

static int      s_entries, s_dropped;
static uint8_t  s_drawValid;               /* Draw emitted -> Upload may run */
static uint8_t  s_palBookDone, s_palFadeADone, s_palFadeBDone;

/* ---- small helpers ------------------------------------------------------- */

static void bible_ensure_init(void)
{
  if (!s_ready) {
    s_ready = 1;
    s_rng = 1u;
  }
}

/* BIOS LCG copy (engine.js:1301-1310 formula); Bible-local stream, see the
 * RNG note in rich_bible_normal.h.  Used only for the throw-grunt bucket. */
static uint16_t bible_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static void bible_grunt(void)
{
  uint16_t b = (uint16_t)(bible_rng_next() % 6u);
  if (b == 0u) RichSfxPlay((uint16_t)RICH_BIBLE_N_SFX_VO_A);
  else if (b == 1u) RichSfxPlay((uint16_t)RICH_BIBLE_N_SFX_VO_B);
  else if (b == 2u) RichSfxPlay((uint16_t)RICH_BIBLE_N_SFX_VO_C);
  /* buckets 3..5 silent (session19 SGrunt) */
}

/* offscreenKill (engine.js:4016-4019): screen-space, strict bounds. */
static int bible_offscreen_px(int32_t bx, int32_t by)
{
  int32_t sx = bx - s_viewX;
  int32_t sy = by - s_viewY;
  return sx > 288 || sx < -32 || sy > 256 || sy < -16;
}

static int bible_page_age_idx(int16_t alpha)
{
  int a = (int)alpha;
  if (a > 0x60) a = 0x60;
  if (a < 0x30) a = 0x30;   /* clamp like the session19 file selection */
  return (0x60 - a) >> 3;   /* -8 steps: ages 0..6 */
}

/* ---- trail factory (BP62) -------------------------------------------------- */

/* One factory per book update while unk86!=0, at the book's CURRENT
 * (post-move - verify M4) pixel position.  Entity-created: materialises
 * next tick (createdTick < tick gate in the materialisation phase) at the
 * frozen pos.  Pool-full drops this one spawn (unreachable at chain 2 with
 * the M1 18-slot pool) and is counted for diagnostics. */
static void bible_trail_create(const RichBibleNBook *b, uint32_t tick)
{
  int i;
  for (i = 0; i < RICH_BIBLE_N_MAX_PAGES; i++) {
    RichBibleNPage *pg = &s_page[i];
    if (pg->state != BIBLE_N_PAGE_FREE) continue;
    memset(pg, 0, sizeof(*pg));
    pg->state = BIBLE_N_PAGE_PENDING;
    pg->front = b->zFront;
    pg->timer = (uint8_t)RICH_BIBLE_N_TRAIL_LIFE;
    pg->trailAlpha = (int16_t)RICH_BIBLE_N_TRAIL_ALPHA0;
    pg->x = (int16_t)(b->x_q16 >> 16);
    pg->y = (int16_t)(b->y_q16 >> 16);
    pg->createdTick = tick;
    pg->seq = ++s_pageSeq;
    pg->ownerSeq = b->seq;
    return;
  }
  s_pageDropsPending++;
}

/* ---- book handler (updateBible) -------------------------------------------- */

/* Returns 1 when the book dies this tick (step-4 offscreen only).  The
 * trail factory is created BEFORE the death test, so a death-tick pending
 * survives in the independent page pool (verify C4).  lagX/lagY_q16 is the
 * lagged player centre for this tick (verify M3 / research SS2.1). */
static int bible_update_book(RichBibleNBook *b, uint32_t tick,
                             int32_t lagX_q16, int32_t lagY_q16)
{
  int dead = 0;
  int zSignValid = 0;
  int32_t zSign = 0;

  b->dead = 0u;
  if (b->step == 1u) {
    b->unk86 = 1u;
    b->step = 2u;
    /* fall through into step 2 this same update (D1) */
  }
  if (b->step == 2u) {
    b->unk7C = (uint16_t)(b->unk7C + 1u);
    b->unk7E = (uint16_t)(b->unk7E + 1u);
    if (b->unk7E >= RICH_BIBLE_N_RADIUS_MAX) b->step = 3u;
  } else if (b->step == 3u) {
    b->unk7C = (uint16_t)(b->unk7C + 1u);
    if (b->unk7C >= RICH_BIBLE_N_EJECT_TICK) {
      /* keepAlive cleared here: offscreen cull applies from now on. */
      b->vx_q16 = (b->facing < 0) ? (-12 << 16) : (12 << 16);
      b->vy_q16 = (-12 << 16);
      RichSfxPlay((uint16_t)RICH_BIBLE_N_SFX_SCRAPE);   /* 0x6B2 once */
      b->unk86 = (uint8_t)(b->unk86 + 1u);              /* 1 -> 2 */
      b->step = 4u;
    }
  }

  if (b->unk86 == 1u) {
    /* Orbit - transcribed literally (engine.js:4614-4630); s4=0 preserved
     * (native PSP-workaround value, D2).  All shifts arithmetic >>12. */
    int32_t s2 = rich_ag_rsin((int32_t)b->unk80);
    int32_t s1 = rich_ag_rcos((int32_t)b->unk80);
    int32_t p5 = (s2 * (int32_t)b->unk7E) >> 12;
    int32_t p3 = (s1 * (int32_t)b->unk7E) >> 12;
    int32_t p7 = (s1 * p5 + s2 * p3);
    int32_t sp48 = (s1 * p3 - s2 * p5);
    int32_t p6, s4b;
    p5 = p7 >> 12;
    p3 = sp48 >> 12;
    zSign = p3;
    zSignValid = 1;                       /* bibleZSign (front iff < 0) */
    s2 = rich_ag_rsin((int32_t)b->unk82);
    s1 = rich_ag_rcos((int32_t)b->unk82);
    p7 = ((s1 * p5) ) >> 12;              /* dx (s2*s4 term is s2*0) */
    p6 = ((- s2 * p5)) >> 12;
    s4b = p6;
    p6 = (b->facing < 0) ? (((s1 * s4b + s2 * p3)) >> 12)
                         : (((s1 * s4b - s2 * p3)) >> 12);   /* dy */
    b->unk80 = (uint16_t)(((uint32_t)b->unk80 +
                 (b->facing < 0 ? 0x80u : (uint32_t)(0u - 0x80u))) & 0xFFFu);
    {
      int32_t tilt = (int32_t)b->unk82 + (int32_t)b->unk84;
      b->unk82 = (int16_t)tilt;
      if (tilt >= RICH_BIBLE_N_TILT_MAX || tilt <= -RICH_BIBLE_N_TILT_MAX)
        b->unk84 = (int16_t)(-b->unk84);
    }
    b->x_q16 = lagX_q16 + (p7 << 16);
    b->y_q16 = lagY_q16 + (p6 << 16);
  } else if (b->unk86 == 2u) {
    b->x_q16 += b->vx_q16;
    b->y_q16 += b->vy_q16;
    b->vy_q16 -= (2 << 16);
  }

  if (b->unk86 != 0u) {
    if (zSignValid) {
      /* p3 < 0 -> front.  Do NOT invert (research SS2.3 / PATCH S3).  In
       * eject zSignValid is 0: zFront/zSign retain their last orbit values. */
      b->zFront = (zSign < 0) ? 1u : 0u;
      b->zSign = (int16_t)zSign;
    }
    b->quadHidden = 0u;
    /* Verify M4 order: trail factory at the POST-move position, ... */
    bible_trail_create(b, tick);
    /* ... then swish (orbit AND eject, per book; two books may double it). */
    if ((tick % 10u) == 0u)
      RichSfxPlay((uint16_t)RICH_BIBLE_N_SFX_SWISH);    /* 0x8C3 */
  }

  /* ... then the step-4-only offscreen test (KEEP books never die here). */
  if (b->step == 4u &&
      bible_offscreen_px(b->x_q16 >> 16, b->y_q16 >> 16))
    dead = 1;
  b->boxCx_q16 = b->x_q16;   /* box sync happens even on the death tick */
  b->boxCy_q16 = b->y_q16;
  return dead;
}

/* ---- projectile hit test -------------------------------------------------- */
/* Order mirrors engine projectileHit as adapted live: containers first
 * (stubbed 0 - no SMW container pass for projectiles yet, W14), then the
 * invuln gate, then the persistent dummy (FSM fields), then live SMW
 * sprites via the shared corrected AABB bridge.  Reflect is permanently 0
 * live (verify M5 decision: RichFsm has no hitEffect/flags, so hitFlags=1
 * on any enemy hit and the 0x611 clang never plays); dummy respawn is
 * oracle-fed (this module only sets hp/flash/dead).  The book never dies
 * from hitting (singleHit false); pages have no hitbox at all. */
static void bible_hit_test(RichBibleNBook *b, RichFsm *fsm)
{
  int32_t bx, by, x0, y0, x1, y1;
  if (b->invuln > 0u) return;
  bx = b->boxCx_q16 >> 16;
  by = b->boxCy_q16 >> 16;
  x0 = bx - RICH_BIBLE_N_HALF;
  y0 = by - RICH_BIBLE_N_HALF;
  x1 = bx + RICH_BIBLE_N_HALF;
  y1 = by + RICH_BIBLE_N_HALF;

  if (fsm && fsm->enemy_enabled && !fsm->enemy_dead &&
      fsm->enemy_hitbox_state) {
    int32_t e_cx = fsm->enemy_cx >> 16;
    int32_t e_bottom = fsm->enemy_bottom >> 16;
    int32_t ex0 = e_cx - (int32_t)fsm->enemy_half_w;
    int32_t ey0 = e_bottom - 2 * (int32_t)fsm->enemy_half_h;
    int32_t ex1 = e_cx + (int32_t)fsm->enemy_half_w;
    int32_t ey1 = e_bottom;
    if (x0 < ex1 && x1 > ex0 && y0 < ey1 && y1 > ey0) {
      b->invuln = (uint8_t)RICH_BIBLE_N_NFI;
      if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
      fsm->enemy_flash = 12u;
      if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;  /* respawn: oracle-fed */
      b->hitEnemy = 1u;
      b->hitFlags = 1u;   /* reflect deferred (M5): never 2 live */
      return;
    }
  }

  if (RichSub_DamageRect((int16_t)bx, (int16_t)by,
                         (int16_t)RICH_BIBLE_N_HALF,
                         (int16_t)RICH_BIBLE_N_HALF) > 0) {
    b->invuln = (uint8_t)RICH_BIBLE_N_NFI;
    b->hitEnemy = 1u;
    b->hitFlags = 1u;
  }
}

/* ---- public tick ------------------------------------------------------------ */

void RichBibleN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int orderBook[RICH_BIBLE_N_MAX_BOOKS];
  int orderPage[RICH_BIBLE_N_MAX_PAGES];
  int i, j, n;
  int32_t lagX_q16, lagY_q16;

  if (!fsm || !out) return;
  bible_ensure_init();
  s_lastTick = tick;
  rich_step_camera(&s_viewX, &s_viewY);
  s_attemptPending = 0u; /* marker only; grunt draw below is the sole draw */

  /* Lag snapshot for THIS tick: previous Tick's post-FSM pos (the player
   * pos before this tick's physics).  On the very first Tick after Reset
   * there is no previous snapshot: fall back to the current out pos. */
  lagX_q16 = s_prevValid ? s_prevX_q16 : out->x_q16;
  lagY_q16 = s_prevValid ? s_prevY_q16 : out->y_q16;

  /* 2. Projectile phase: books in reverse spawn order (session19 reverse
   * array loop).  Pages were spawned after their books natively, so they
   * would update before the books; page order is unobservable (frozen
   * quads, no SFX) except death-before-materialise, kept below. */
  n = 0;
  for (i = 0; i < RICH_BIBLE_N_MAX_BOOKS; i++)
    if (s_book[i].active) orderBook[n++] = i;
  for (i = 1; i < n; i++) {           /* descending seq bubble sort */
    int v = orderBook[i];
    j = i - 1;
    while (j >= 0 && s_book[orderBook[j]].seq < s_book[v].seq) {
      orderBook[j + 1] = orderBook[j];
      j--;
    }
    orderBook[j + 1] = v;
  }
  for (i = 0; i < n; i++) {
    RichBibleNBook *b = &s_book[orderBook[i]];
    int dead;
    if (!b->active) continue;
    if (b->invuln > 0u) b->invuln = (uint8_t)(b->invuln - 1u);  /* loop top */
    dead = bible_update_book(b, tick, lagX_q16, lagY_q16);
    if (dead) {
      /* No hit test on the death tick (session loop gates on !dead).
       * The trail pending created this tick survives in the page pool. */
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_BIBLE_N_PLW);
      b->active = 0u;
      b->dead = 1u;
      continue;
    }
    if (b->hitboxState != 0u)
      bible_hit_test(b, fsm);
  }

  /* 3. Trail page updates (after books; newest first - deterministic).
   * alpha -= 8, timer--; a page reaching timer 0 dies BEFORE this frame's
   * draw (7th update, alpha would be 0x28). */
  n = 0;
  for (i = 0; i < RICH_BIBLE_N_MAX_PAGES; i++)
    if (s_page[i].state == BIBLE_N_PAGE_ACTIVE) orderPage[n++] = i;
  for (i = 1; i < n; i++) {
    int v = orderPage[i];
    j = i - 1;
    while (j >= 0 && s_page[orderPage[j]].seq < s_page[v].seq) {
      orderPage[j + 1] = orderPage[j];
      j--;
    }
    orderPage[j + 1] = v;
  }
  for (i = 0; i < n; i++) {
    RichBibleNPage *pg = &s_page[orderPage[i]];
    if (pg->state != BIBLE_N_PAGE_ACTIVE) continue;
    pg->trailAlpha = (int16_t)(pg->trailAlpha - RICH_BIBLE_N_TRAIL_ALPHA_STEP);
    if (pg->timer > 0u) pg->timer = (uint8_t)(pg->timer - 1u);
    if (pg->timer == 0u) {
      memset(pg, 0, sizeof(*pg));   /* state = FREE; slot reusable next tick */
    }
  }

  /* 4. Factory materialisation: entity-created pendings from EARLIER
   * ticks only (createdTick == tick pendings skip this tick - session19
   * createdTick factory latency).  Newborn pages do not update this tick
   * and are drawn this frame at alpha 0x60. */
  for (i = 0; i < RICH_BIBLE_N_MAX_PAGES; i++) {
    RichBibleNPage *pg = &s_page[i];
    if (pg->state != BIBLE_N_PAGE_PENDING) continue;
    if ((int32_t)(tick - pg->createdTick) <= 0) continue;
    pg->state = BIBLE_N_PAGE_ACTIVE;
    pg->timer = (uint8_t)RICH_BIBLE_N_TRAIL_LIFE;
    pg->trailAlpha = (int16_t)RICH_BIBLE_N_TRAIL_ALPHA0;
    pg->spawnTick = tick;
  }

  /* 5. Throw event (successful PLW5 only; FSM already counted the throw
   * against chainLimit 2 and charged 5 hearts).  One grunt RNG draw here
   * (success-only, session19 SGrunt placement - after the projectile
   * phase above, so this tick's swishes/scrapes precede the grunt). */
  if (out->spawn_subweapon == (uint8_t)RICH_BIBLE_N_PLW) {
    RichBibleNBook *b = 0;
    bible_grunt();
    for (i = 0; i < RICH_BIBLE_N_MAX_BOOKS; i++) {
      if (!s_book[i].active) { b = &s_book[i]; break; }
    }
    if (!b) {
      /* Alloc-fail fail-safe (unreachable under the FSM chain gate with
       * pool == chainLimit): balance the FSM count same tick. */
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_BIBLE_N_PLW);
    } else {
      memset(b, 0, sizeof(*b));
      b->active = 1u;
      b->step = 1u;
      b->unk86 = 0u;
      b->hitboxState = 2u;
      b->quadHidden = 1u;                 /* spawn-frame quad hidden */
      b->facing = out->facing;            /* current-tick facing (M3) */
      b->unk84 = (out->facing < 0) ? (int16_t)RICH_BIBLE_N_TILT_VEL
                                   : (int16_t)(-RICH_BIBLE_N_TILT_VEL);
      /* unk80/82/7C/7E = 0 (memset); vx=vy=0. */
      b->x_q16 = lagX_q16;                /* M3: lagged spawn position */
      b->y_q16 = lagY_q16;
      b->boxCx_q16 = b->x_q16;
      b->boxCy_q16 = b->y_q16;
      b->spawnTick = tick;
      b->seq = ++s_bookSeq;
      /* No spawn SFX; no update/hit test until next tick. */
    }
  }

  /* 6. Lag register: unconditional store of THIS tick's post-FSM snapshot
   * (verify C8) - the next tick's orbit centre / spawn position. */
  s_prevX_q16 = out->x_q16;
  s_prevY_q16 = out->y_q16;
  s_prevValid = 1u;
}

/* ---- VRAM homes ------------------------------------------------------------- */

static uint16_t bible_home_for(int frameIdx, int groupIdx)
{
  const int strip = RichVramPager_BossStripActive();
  if (frameIdx == 0) {
    if (groupIdx == 0) return (uint16_t)(strip ? BIBLE_N_HOME_BOOK_STRIP
                                                : BIBLE_N_HOME_BOOK);
    if (groupIdx == 1) return (uint16_t)BIBLE_N_HOME_BOOK_LO_A; /* unchanged */
    if (groupIdx == 2) return (uint16_t)BIBLE_N_HOME_BOOK_LO_B; /* unchanged */
    return 0xFFFFu;
  }
  if (frameIdx >= 3 && frameIdx <= 9) {
    int ageIdx = frameIdx - 3;
    if (groupIdx == 0 && ageIdx >= 0 && ageIdx < RICH_BIBLE_N_TRAIL_LIFE)
      return (uint16_t)(strip ? s_biblePageHomeStrip[ageIdx]
                               : s_biblePageHome[ageIdx]);
  }
  return 0xFFFFu;
}

/* ---- draw helpers ------------------------------------------------------------ */

/* Agunea-rule cull (verify C11 inherited limitation): groups with sy<0
 * vanish whole and are NOT counted dropped; RichOam_WriteEx hides them. */
static int bible_culled(int sx, int sy)
{
  return sx < -16 || sx > 255 || sy < 0 || sy >= 224;
}

/* Resolve one group to a screen position (pre-cull).  Returns 1 for a
 * drawable (valid, non-blank) group.  Frame/group flip flags mirror the
 * group offset and set OAM flip bits (Axe pattern); bible frames carry
 * none, and facing never flips the book/page art (research SS5.5). */
static int bible_group_pos(int frameIdx, int g, int csx, int csy,
                           int *sx, int *sy, uint8_t *flips, int *is16)
{
  const RichSubFrame *fr;
  const RichSubGroup *grp;
  uint8_t both, fl;
  int gx, gy;
  if (frameIdx < 0 || frameIdx >= 12) return 0;
  fr = &bible_frames[frameIdx];
  if (!fr->groups || g < 0 || g >= (int)fr->groupCount) return 0;
  grp = &fr->groups[g];
  if (grp->flags & RICH_SUB_F_BLANK) return 0;
  if (grp->tile[0] == RICH_SUB_BLANK_TILE && grp->tile[1] == RICH_SUB_BLANK_TILE &&
      grp->tile[2] == RICH_SUB_BLANK_TILE && grp->tile[3] == RICH_SUB_BLANK_TILE)
    return 0;
  if (grp->w == 16u && grp->h == 16u) *is16 = 1;
  else if (grp->w == 8u && grp->h == 8u) *is16 = 0;
  else return 0;
  gx = grp->x;
  gy = grp->y;
  fl = 0u;
  both = (uint8_t)(fr->flags | grp->flags);
  if (both & RICH_SUB_F_HFLIP) {
    gx = -(int)grp->x - (int)grp->w;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_H);
  }
  if (both & RICH_SUB_F_VFLIP) {
    gy = -(int)grp->y - (int)grp->h;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_V);
  }
  *sx = csx + gx;
  *sy = csy + gy;
  *flips = fl;
  return 1;
}

/* Emit one group: front entries claim the low pool (0..63, evaluate before
 * the body window 64..73); behind entries claim highs ascending (74..127,
 * evaluate after the body window). No low-pool fallback on high exhaustion
 * (counted drop; a fallback would reintroduce the always-over-body bug
 * intermittently). Registers that row's palette lazily (only rows actually
 * emitted this frame). palKind: 0 book id7, 1 fadeA id6, 2 fadeB id5. */
static int bible_emit(int sx, int sy, uint16_t home, uint8_t pal,
                      uint8_t flips, uint8_t prio, int is16, int palKind,
                      int front)
{
  uint8_t slot;
  uint8_t effPrio;
  uint8_t lp;
  if (bible_culled(sx, sy)) return 0;      /* silent; callers pre-cull */
  if (s_entries >= BIBLE_N_MAX_DRAW) {
    s_dropped++;
    return 0;
  }
  if (front) {
    if (RichOam_AllocLow(&slot, 1) < 1) {
      s_dropped++;
      return 0;
    }
  } else {
    if (RichOam_AllocHighAsc(&slot, 1) < 1) {
      s_dropped++;
      return 0;
    }
  }
  if (palKind == 0 && !s_palBookDone) {
    RichPal_Register((uint8_t)BIBLE_N_PAL_BOOK, bible_pal[0],
                     (uint8_t)BIBLE_N_PAL_PRIO_BOOK);
    s_palBookDone = 1u;
  } else if (palKind == 1 && !s_palFadeADone) {
    RichPal_Register((uint8_t)BIBLE_N_PAL_FADE_A, bible_pal[2],
                     (uint8_t)BIBLE_N_PAL_PRIO_FADE_A);
    s_palFadeADone = 1u;
  } else if (palKind == 2 && !s_palFadeBDone) {
    RichPal_Register((uint8_t)BIBLE_N_PAL_FADE_B, bible_pal[3],
                     (uint8_t)BIBLE_N_PAL_PRIO_FADE_B);
    s_palFadeBDone = 1u;
  }
  /* Layer priority (pipe occlusion), mirroring body/blink
   * (richter_draw.c:1215-1218,1385-1387): lp 1/2 -> prio 1, behind
   * BG1/BG2 priority-1 tiles; lp 0/>=3 keeps prio (3 in both pools).
   * Both pools: lp ranks sprites vs BG, pool ranks sprites vs body. */
  lp = g_ram[BIBLE_N_LAYER_PRIO_ADDR];
  effPrio = (lp == 1u || lp == 2u) ? 1u : prio;
  RichOam_WriteEx(slot, sx, sy, home, pal, effPrio, flips,
                  (uint8_t)(is16 ? 1u : 0u));
  s_entries++;
  return 1;
}

static int bible_pal_kind(int frameIdx)
{
  if (frameIdx == 0) return 0;
  if (frameIdx == 3 || frameIdx == 4) return 1;   /* ages 0x60/0x58 */
  return 2;                                       /* ages 0x50..0x30 */
}

static uint8_t bible_pal_id(int palKind)
{
  if (palKind == 0) return (uint8_t)BIBLE_N_PAL_BOOK;
  if (palKind == 1) return (uint8_t)BIBLE_N_PAL_FADE_A;
  return (uint8_t)BIBLE_N_PAL_FADE_B;
}

/* Draw one whole frame (book or one page) centred on (cx,cy) world px. */
static void bible_draw_frame(int frameIdx, int32_t cx, int32_t cy, int front)
{
  const RichSubFrame *fr;
  int csx = (int)(cx - s_viewX);
  int csy = (int)(cy - s_viewY);
  int palKind = bible_pal_kind(frameIdx);
  uint8_t prio = front ? (uint8_t)BIBLE_N_OBJ_PRIO_FRONT
                       : (uint8_t)BIBLE_N_OBJ_PRIO_BEHIND;
  int g, ng;
  if (frameIdx < 0 || frameIdx >= 12) return;
  fr = &bible_frames[frameIdx];
  ng = (int)fr->groupCount;
  for (g = 0; g < ng; g++) {
    int sx, sy, is16;
    uint8_t fl;
    uint16_t home;
    if (!bible_group_pos(frameIdx, g, csx, csy, &sx, &sy, &fl, &is16))
      continue;
    if (bible_culled(sx, sy)) continue;
    home = bible_home_for(frameIdx, g);
    if (home == 0xFFFFu) { s_dropped++; continue; }
    bible_emit(sx, sy, home, bible_pal_id(palKind), fl, prio, is16, palKind, front);
  }
}

/* Count (non-culled) groups of one frame for the Agunea-blocked frame so
 * the suppression is visible in diagnostics; emits/registers nothing. */
static int bible_count_frame(int frameIdx, int32_t cx, int32_t cy)
{
  const RichSubFrame *fr;
  int csx = (int)(cx - s_viewX);
  int csy = (int)(cy - s_viewY);
  int g, ng, n = 0;
  if (frameIdx < 0 || frameIdx >= 12) return 0;
  fr = &bible_frames[frameIdx];
  ng = (int)fr->groupCount;
  for (g = 0; g < ng; g++) {
    int sx, sy, is16;
    uint8_t fl;
    if (!bible_group_pos(frameIdx, g, csx, csy, &sx, &sy, &fl, &is16))
      continue;
    if (bible_culled(sx, sy)) continue;
    n++;
  }
  return n;
}

static void bible_count_blocked(void)
{
  int i;
  for (i = 0; i < RICH_BIBLE_N_MAX_BOOKS; i++) {
    const RichBibleNBook *b = &s_book[i];
    if (!b->active || b->dead || b->quadHidden) continue;
    s_dropped += bible_count_frame(0, b->x_q16 >> 16, b->y_q16 >> 16);
  }
  for (i = 0; i < RICH_BIBLE_N_MAX_PAGES; i++) {
    const RichBibleNPage *pg = &s_page[i];
    if (pg->state != BIBLE_N_PAGE_ACTIVE) continue;
    s_dropped += bible_count_frame(3 + bible_page_age_idx(pg->trailAlpha),
                                   pg->x, pg->y);
  }
}

/* ---- public draw / upload / misc ------------------------------------------- */

void RichBibleN_Draw(void)
{
  int bookOrder[RICH_BIBLE_N_MAX_BOOKS];
  int pageOrder[RICH_BIBLE_N_MAX_PAGES];
  int i, j, n;

  s_entries = 0;
  s_dropped = s_pageDropsPending;   /* pool-full trail drops since last Draw */
  s_pageDropsPending = 0;
  s_drawValid = 0u;
  s_palBookDone = 0u;
  s_palFadeADone = 0u;
  s_palFadeBDone = 0u;
  if (!s_ready) return;
  rich_step_camera(&s_viewX, &s_viewY);

  /* Family arbitration (verify M6): while Agunea emitted any entry this
   * frame, its homes/palettes own the shared region - Bible is invisible
   * this frame (counted dropped) instead of garbling the other family.
   * rich_subweapon.c must call RichAgDraw_Frame immediately before this. */
  if (RichAgDraw_LastEntries() > 0) {
    bible_count_blocked();
    return;
  }

  /* Books first (deterministic drop order), oldest first.  Spawn-frame
   * books (quadHidden) draw nothing, matching the session19 quad record. */
  n = 0;
  for (i = 0; i < RICH_BIBLE_N_MAX_BOOKS; i++)
    if (s_book[i].active) bookOrder[n++] = i;
  for (i = 1; i < n; i++) {
    int v = bookOrder[i];
    j = i - 1;
    while (j >= 0 && s_book[bookOrder[j]].seq > s_book[v].seq) {
      bookOrder[j + 1] = bookOrder[j];
      j--;
    }
    bookOrder[j + 1] = v;
  }
  for (i = 0; i < n; i++) {
    const RichBibleNBook *b = &s_book[bookOrder[i]];
    if (b->dead || b->quadHidden) continue;
    bible_draw_frame(0, b->x_q16 >> 16, b->y_q16 >> 16, (int)b->zFront);
  }

  /* Pages newest-first (age idx ascending, then creation seq descending -
   * the two-book round-robin of research SS5.5 to within tie order).
   * Effective pool is clamped by the owner book's CURRENT flag in the
   * emit loop below so a live cover always occludes its own trail
   * (bible_paper_over_cover_rca.md / _verify.md). */
  n = 0;
  for (i = 0; i < RICH_BIBLE_N_MAX_PAGES; i++)
    if (s_page[i].state == BIBLE_N_PAGE_ACTIVE) pageOrder[n++] = i;
  for (i = 1; i < n; i++) {
    int v = pageOrder[i];
    j = i - 1;
    while (j >= 0) {
      const RichBibleNPage *a = &s_page[pageOrder[j]];
      const RichBibleNPage *w = &s_page[v];
      int aa = bible_page_age_idx(a->trailAlpha);
      int aw = bible_page_age_idx(w->trailAlpha);
      int after;
      if (aa != aw) after = aa > aw;
      else after = a->seq < w->seq;
      if (!after) break;
      pageOrder[j + 1] = pageOrder[j];
      j--;
    }
    pageOrder[j + 1] = v;
  }
  for (i = 0; i < n; i++) {
    const RichBibleNPage *pg = &s_page[pageOrder[i]];
    int effFront;
    int bi;
    if (pg->state != BIBLE_N_PAGE_ACTIVE) continue;
    /* Cover occludes its own trail: a front-frozen page must not claim
     * the low pool while its owner book is currently behind (low < body
     * window 64..73 < high would paint it over the cover and the body
     * at front->behind flips). Demote it to the high pool, where the
     * earlier-emitted book keeps the lower index. Behind-created pages
     * stay behind (never promoted); ownerless tail pages (book dead)
     * keep their frozen tier -- no live cover of their own exists. */
    effFront = (int)pg->front;
    for (bi = 0; bi < RICH_BIBLE_N_MAX_BOOKS; bi++) {
      const RichBibleNBook *own = &s_book[bi];
      if (own->active && own->seq == pg->ownerSeq) {
        if (!own->zFront) effFront = 0;
        break;
      }
    }
    bible_draw_frame(3 + bible_page_age_idx(pg->trailAlpha),
                     pg->x, pg->y, effFront);
  }

  s_drawValid = (s_entries > 0) ? 1u : 0u;
}

void RichBibleN_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  static const int kFrames[8] = { 0, 3, 4, 5, 6, 7, 8, 9 };
  const uint16_t slotLo = (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u);
  const uint16_t slotHi = (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u);
  int fi, g;
  if (!s_drawValid) return;
  s_drawValid = 0u;                 /* consumed; a stale second call no-ops */
  if (RichBibleN_Count() <= 0) return;
  for (fi = 0; fi < 8; fi++) {
    int frameIdx = kFrames[fi];
    const RichSubFrame *fr = &bible_frames[frameIdx];
    int ng = (int)fr->groupCount;
    for (g = 0; g < ng; g++) {
      const RichSubGroup *grp = &fr->groups[g];
      uint16_t home = bible_home_for(frameIdx, g);
      if (home == 0xFFFFu) continue;
      if (grp->w == 16u && grp->h == 16u) {
        int k;
        if (home < slotLo || home > slotHi || (uint32_t)home + 17u > slotHi)
          continue;
        if (home >= 0x1EAu) continue;   /* HUD span 0x1EA..0x1FF: never */
        for (k = 0; k < 4; k++) {
          uint16_t ti = grp->tile[k];
          const uint8_t *src = RICH_SUB_ZERO_TILE;
          uint16_t slot = (uint16_t)(home + kOff[k]);
          if (ti != RICH_SUB_BLANK_TILE && ti < 38u)
            src = bible_tiles[ti];
          SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
        }
      } else if (grp->w == 8u && grp->h == 8u) {
        uint16_t ti = grp->tile[0];
        const uint8_t *src = RICH_SUB_ZERO_TILE;
        if (home < slotLo || home > slotHi) continue;
        if (home >= 0x1EAu) continue;
        if (ti != RICH_SUB_BLANK_TILE && ti < 38u)
          src = bible_tiles[ti];
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(home << 4)), src, 32);
      }
    }
  }
}

int RichBibleN_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_BIBLE_N_MAX_BOOKS; i++)
    if (s_book[i].active) n++;
  for (i = 0; i < RICH_BIBLE_N_MAX_PAGES; i++)
    if (s_page[i].state != BIBLE_N_PAGE_FREE) n++;  /* active + pending (C4) */
  return n;
}

void RichBibleN_OnAttempt(void)
{
  /* Pre-guard PLW5 attempt marker only.  No RNG draw here (session19 Bible
   * grunt is success-only, unlike Agunea's pre-guard draw) and no SFX:
   * RichBibleN_Tick draws/plays at the spawn_subweapon==5 success point. */
  bible_ensure_init();
  s_attemptPending = 1u;
}

int RichBibleN_LastEntries(void) { return s_entries; }
int RichBibleN_LastDropped(void) { return s_dropped; }

void RichBibleN_Reset(void)
{
  memset(s_book, 0, sizeof(s_book));
  memset(s_page, 0, sizeof(s_page));
  s_lastTick = 0u;
  s_viewX = 0;
  s_viewY = 0;
  s_prevX_q16 = 0;
  s_prevY_q16 = 0;
  s_prevValid = 0u;
  s_rng = 1u;
  s_ready = 1u;
  s_attemptPending = 0u;
  s_bookSeq = 0u;
  s_pageSeq = 0u;
  s_pageDropsPending = 0;
  s_entries = 0;
  s_dropped = 0;
  s_drawValid = 0u;
  s_palBookDone = 0u;
  s_palFadeADone = 0u;
  s_palFadeBDone = 0u;
}

#endif /* RICHTER_PORT */
