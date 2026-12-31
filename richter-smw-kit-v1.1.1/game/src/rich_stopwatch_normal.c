/* rich_stopwatch_normal.c - normal Stopwatch (PLW 6) game + render.
 *
 * Implements session19 updateStopwatch/stopwatchPost/stopwatchVisuals and
 * the E56 circle in Q16 integer arithmetic (research_w7_stopwatch.md
 * SS2/SS4/SS5, verify_w7_stopwatch.md C1-C14 + N1-N5), and renders the
 * body/digits through lazy per-frame bakes plus solid ring/strip stamps
 * from the W3 stopwatch art (stopwatch_frames[3], stopwatch_tiles[50],
 * stopwatch_pal[3]).  See rich_stopwatch_normal.h for the full contract.
 * Whole file is guarded by RICHTER_PORT like the other Boxes modules.
 *
 * Tick order inside RichStopwatchN_Tick (session19 stepPlayer order):
 *   1. deferred ember RNG draws (factory created last tick, draws now)
 *   2. circle update (pre-existing circles only)
 *   3. watch update (pre-existing watch only; newborns skip - N2 guard)
 *   4. births due this tick: pending circle (born T+1), then the watch
 *      spawn event (born T, spawn-tick post-tail only, no update)
 *   5. freeze sync to fsm->freeze_timer
 * Existing entities update BEFORE a same-tick spawn birth, mirroring
 * updateProjectiles -> trySubweapon -> updateFactories.
 */
#ifdef RICHTER_PORT
#include "rich_stopwatch_normal.h"

#include <string.h>

#include "rich_subweapon_art.h"
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h"     /* RICH_SUB_HOME_FIRST / LIMIT */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_agunea_game.h"   /* rich_ag_rcos / rich_ag_rsin tables */
#include "rich_agunea_draw.h"   /* RichAgDraw_LastEntries (arbitration) */
#include "richter_sfx.h"

/* Defined in richter_step.c / common_rtl.c (axe-module TU pattern). */
void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

/* ---- render constants --------------------------------------------------- */

#define SW_PAL_BODY    4u    /* stopwatch_pal[0] 0x17F, prio 13 */
#define SW_PAL_DIGIT   5u    /* stopwatch_pal[1] 0x186, prio 14 */
#define SW_PAL_SOLID   6u    /* custom solid row, prio 15 (ring/strip) */
#define SW_PAL_PRIO_BODY   13u
#define SW_PAL_PRIO_DIGIT  14u
#define SW_PAL_PRIO_SOLID  15u
#define SW_OBJ_PRIO    3u    /* above background (weapon pattern) */

/* Solid phases for logical id 6 (index 1..15 all carry the phase word;
 * the solid tile itself uses only index 1).  8-bit colours >>3 to BGR555:
 * ring grey (0x40,0x40,0x40), strip pale (200,210,255), flash (0x40,0x40,0x60). */
#define SW_SOLID_RING_WORD   0x2108u
#define SW_SOLID_PALE_WORD   0x7F59u
#define SW_SOLID_FLASH_WORD  0x3108u

#define SW_BODY_BAKE   32    /* 32x32 destination centred on the body */
#define SW_DIGIT_BAKE_W 16
#define SW_DIGIT_BAKE_H 80

/* ---- state --------------------------------------------------------------- */

typedef struct RichSwNWatch {
  uint8_t  active;
  uint8_t  step;        /* 1..7 (session19 step) */
  int8_t   swFacing;    /* -1 left / +1 right (hysteresis state) */
  uint8_t  sw90;        /* RNG reseed latch */
  uint8_t  sw92;        /* tens-branch flag (unreachable; parity record) */
  int32_t  sw80;        /* growth angle -> step-3 tilt angle (s16 in native) */
  int32_t  sw82;        /* growth scale 0..100 */
  int32_t  sw7E;        /* digit pop timer 0..80 */
  int32_t  swT;         /* digit value / strip timer (int8 in native) */
  int32_t  sw84;        /* 16.16 bob accumulator (s32 wrap semantics) */
  int32_t  sw88;        /* bob velocity accumulator */
  int32_t  fixX, fixY;  /* Q16 authoritative position */
  uint32_t birthTick;
} RichSwNWatch;

typedef struct RichSwNCircle {
  uint8_t  active, dead;
  int32_t  cx_q16, cy_q16; /* frozen spawn centre (never follows player) */
  int32_t  size;           /* 0x20 at spawn, +0x18 per update */
  int32_t  timer;
  uint32_t bornTick;
} RichSwNCircle;

typedef struct RichSwNCell {
  uint8_t  kind;        /* 0 body quadrant, 1 digit cell, 2 solid */
  uint8_t  quad;        /* body quadrant 0..3 / digit cell row */
  uint8_t  k1, k2, k3, k4;
  uint16_t home;
  uint8_t  tiles[4][32];
} RichSwNCell;

static RichSwNWatch  s_watch;
static RichSwNCircle s_circle;
static uint8_t  s_circlePending;
static uint32_t s_circleDueTick;
static int32_t  s_circlePendCx, s_circlePendCy;
static uint8_t  s_pendingEmberDraws;
static uint8_t  s_freezeActive;
static uint8_t  s_attemptPending;
static uint32_t s_lastTick;
static int32_t  s_viewX, s_viewY;
static uint32_t s_rng;
static uint8_t  s_ready;

static uint8_t s_bodySrc[24][16];    /* decoded body indices */
static uint8_t s_digitSrc[16][104];  /* decoded digit sheet indices */
static uint8_t s_srcReady;

static uint8_t s_bodyBake[SW_BODY_BAKE][SW_BODY_BAKE];
static uint8_t s_bodyKeyValid;
static uint8_t s_bodyKeyBucket, s_bodyKeyHw, s_bodyKeyHh, s_bodyKeyFace;
static uint8_t s_bodyBlank[4];

static uint8_t s_digitBake[SW_DIGIT_BAKE_H][SW_DIGIT_BAKE_W];
static uint8_t s_digitKeyValid;
static uint8_t s_digitKeyDigit, s_digitKeyW, s_digitKeyH;

static uint8_t s_solidGrid[16][16];
static uint16_t s_palSolidRing[16], s_palSolidPale[16], s_palSolidFlash[16];

static RichSwNCell s_stream[RICH_STOPWATCH_N_STREAM_CELLS];
static int      s_streamCount;
static uint8_t  s_streamValid;
static uint8_t  s_blocked;      /* Agunea emitted entries this frame */
static int      s_entries, s_dropped;
static uint8_t  s_bodyPalDone, s_digitPalDone, s_solidPalDone;

/* ---- small helpers ------------------------------------------------------- */

static void sw_ensure_init(void)
{
  int i;
  if (s_ready) return;
  s_ready = 1;
  s_rng = 1u;
  memset(s_solidGrid, 1, sizeof(s_solidGrid));
  for (i = 0; i < 16; i++) {
    s_palSolidRing[i] = (i == 0) ? 0u : (uint16_t)SW_SOLID_RING_WORD;
    s_palSolidPale[i] = (i == 0) ? 0u : (uint16_t)SW_SOLID_PALE_WORD;
    s_palSolidFlash[i] = (i == 0) ? 0u : (uint16_t)SW_SOLID_FLASH_WORD;
  }
}

/* BIOS LCG copy (engine.js:1301-1310); stopwatch-private stream. */
static uint16_t sw_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

/* Floor division for b > 0 (JS >> / Math.floor semantics; C / truncates
 * toward zero, which differs for negative numerators). */
static int32_t sw_floor_div(int32_t a, int32_t b)
{
  int32_t q = a / b;
  int32_t r = a % b;
  if (r != 0 && r < 0) q--;
  return q;
}

static int32_t sw_wrap_add(int32_t a, int32_t b)
{
  return (int32_t)((uint32_t)a + (uint32_t)b);
}

static int32_t sw_px(int32_t q16)
{
  return sw_floor_div(q16, 65536);
}

/* Digit sheetX remap (engine.js:4650-4657): 8*d with 0 -> 0x50. */
static int sw_digit_sheet_x(int d)
{
  static const uint8_t kSheetX[10] = { 80, 8, 16, 24, 32, 40, 48, 56, 64, 72 };
  if (d < 0) d = -d;
  return (int)kSheetX[d % 10];
}

/* ---- source art decode ---------------------------------------------------- */

/* Decode one frame's groups into an index grid placed by pivot offset
 * (body 16x24 pivot (8,12); digit sheet 104x16 pivot (52,4)).  Tiles are
 * the deduped stopwatch_f1 payloads assembled through the group table,
 * never raw tile order (research SS5.3 / verify C12). */
static void sw_decode_frame(const RichSubFrame *fr, uint8_t *dst,
                            int dstW, int dstH, int stride)
{
  int g, q, r, c, plane;
  memset(dst, 0, (size_t)stride * (size_t)dstH);
  if (!fr->groups) return;
  for (g = 0; g < (int)fr->groupCount; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    int nq = (grp->w == 16u && grp->h == 16u) ? 4 : 1;
    if (grp->flags & RICH_SUB_F_BLANK) continue;
    for (q = 0; q < nq; q++) {
      uint16_t ti = grp->tile[q];
      const uint8_t *tile = (ti != RICH_SUB_BLANK_TILE && ti < 50u)
                              ? stopwatch_tiles[ti] : RICH_SUB_ZERO_TILE;
      int ox = (int)grp->x + (int)fr->pivotX + ((nq == 4) ? (q & 1) * 8 : 0);
      int oy = (int)grp->y + (int)fr->pivotY + ((nq == 4) ? (q >> 1) * 8 : 0);
      for (r = 0; r < 8; r++) {
        for (c = 0; c < 8; c++) {
          int x = ox + c, y = oy + r, idx = 0;
          if (x < 0 || x >= dstW || y < 0 || y >= dstH) continue;
          for (plane = 0; plane < 4; plane++)
            idx |= (int)(((tile[(plane >> 1) * 16 + r * 2 + (plane & 1)] >>
                           (7 - c)) & 1u) << plane);
          dst[y * stride + x] = (uint8_t)idx;
        }
      }
    }
  }
}

static void sw_ensure_sources(void)
{
  if (s_srcReady) return;
  sw_decode_frame(&stopwatch_frames[0], &s_bodySrc[0][0], 16, 24, 16);
  sw_decode_frame(&stopwatch_frames[1], &s_digitSrc[0][0], 104, 16, 104);
  s_srcReady = 1u;
}

/* ---- lazy bakes ------------------------------------------------------------ */

/* Body bake (research SS5.2): 32x32 destination centred on the visual
 * centre; inverse-rotate by the 11.25-degree angle bucket and sample the
 * 16x24 source scaled to 2hw x 2hh, pre-mirroring the source when the
 * watch faces right (canvas R*S order).  Doubled pixel-centre coords so
 * the floor divisions below are exact nearest-neighbour samples. */
static void sw_ensure_body_bake(uint8_t bucket, int hw, int hh, uint8_t faceRight)
{
  int dx, dy, q;
  int32_t cosA, sinA;
  uint32_t ang;
  if (s_bodyKeyValid && s_bodyKeyBucket == bucket &&
      s_bodyKeyHw == (uint8_t)hw && s_bodyKeyHh == (uint8_t)hh &&
      s_bodyKeyFace == faceRight)
    return;
  sw_ensure_sources();
  ang = ((uint32_t)bucket << 7) & 0xFFFu;
  cosA = rich_ag_rcos((int32_t)ang);
  sinA = rich_ag_rsin((int32_t)ang);
  for (dy = 0; dy < SW_BODY_BAKE; dy++) {
    int32_t Y = 2 * dy - (SW_BODY_BAKE - 1);
    for (dx = 0; dx < SW_BODY_BAKE; dx++) {
      int32_t X = 2 * dx - (SW_BODY_BAKE - 1);
      int32_t tx2 = cosA * X + sinA * Y;   /* R(-A)*d x, x4096 doubled units */
      int32_t ty2 = -sinA * X + cosA * Y;
      int32_t u, v;
      uint8_t idx = 0;
      if (hw > 0 && hh > 0) {
        if (faceRight) tx2 = -tx2;
        u = sw_floor_div(tx2, 1024 * hw) + 8;
        v = sw_floor_div(ty2 * 3, 2048 * hh) + 12;
        if (u >= 0 && u < 16 && v >= 0 && v < 24)
          idx = s_bodySrc[v][u];
      }
      s_bodyBake[dy][dx] = idx;
    }
  }
  for (q = 0; q < 4; q++) {
    int x, y, blank = 1;
    for (y = 0; y < 16 && blank; y++)
      for (x = 0; x < 16; x++)
        if (s_bodyBake[(q >> 1) * 16 + y][(q & 1) * 16 + x]) { blank = 0; break; }
    s_bodyBlank[q] = (uint8_t)blank;
  }
  s_bodyKeyValid = 1u;
  s_bodyKeyBucket = bucket;
  s_bodyKeyHw = (uint8_t)hw;
  s_bodyKeyHh = (uint8_t)hh;
  s_bodyKeyFace = faceRight;
}

/* Digit bake (research SS5.3): NN-scale the 6x9 glyph crop (sheetX,0)
 * into boxW x boxH.  Row 0 is blank in the sheet and digit 0's opaque
 * rows are y=2..8 inside the same 9-row crop, so verbatim 9-row sampling
 * matches the session19 drawImage pixel-exactly. */
static void sw_ensure_digit_bake(int digit, int boxW, int boxH)
{
  int dx, dy, sheetX;
  if (s_digitKeyValid && s_digitKeyDigit == (uint8_t)digit &&
      s_digitKeyW == (uint8_t)boxW && s_digitKeyH == (uint8_t)boxH)
    return;
  sw_ensure_sources();
  sheetX = sw_digit_sheet_x(digit);
  memset(s_digitBake, 0, sizeof(s_digitBake));
  if (boxW > 0 && boxH > 0 && boxW <= SW_DIGIT_BAKE_W && boxH <= SW_DIGIT_BAKE_H) {
    for (dy = 0; dy < boxH; dy++) {
      int sy = ((2 * dy + 1) * 9) / (2 * boxH);
      for (dx = 0; dx < boxW; dx++) {
        int sx = ((2 * dx + 1) * 6) / (2 * boxW);
        s_digitBake[dy][dx] = s_digitSrc[sy][sheetX + sx];
      }
    }
  }
  s_digitKeyValid = 1u;
  s_digitKeyDigit = (uint8_t)digit;
  s_digitKeyW = (uint8_t)boxW;
  s_digitKeyH = (uint8_t)boxH;
}

/* ---- watch post / switch --------------------------------------------------- */

/* stopwatchPost (engine.js:4770-4834) for the normal watch (idx 0: the
 * anchor is always the player).  fixX/fixY are set at birth before the
 * first call.  Visuals are recomputed at draw time from these fields. */
static void sw_post(const RichFsmOut *out)
{
  RichSwNWatch *e = &s_watch;
  if (e->step < 5u) {
    int32_t tx = sw_wrap_add(out->x_q16,
                             (out->facing < 0) ? (8 << 16) : -(8 << 16));
    int32_t ty = sw_wrap_add(out->y_q16, -(16 << 16));
    int32_t du;
    du = (int32_t)(((int64_t)tx - (int64_t)e->fixX) / 12);
    e->fixX = sw_wrap_add(e->fixX, du);
    du = (int32_t)(((int64_t)ty - (int64_t)e->fixY) / 4);
    e->fixY = sw_wrap_add(e->fixY, du);
    /* Facing hysteresis (engine.js:4796-4807), txF = anchor Q16. */
    {
      int wantLeft = (out->facing < 0);
      int curLeft = (e->swFacing < 0);
      if (wantLeft != curLeft) {
        int64_t dx = (int64_t)tx - (int64_t)e->fixX;
        if (dx < 65536 && dx > -65536)
          e->swFacing = wantLeft ? -1 : 1;
        else if (!curLeft && tx < e->fixX)
          e->swFacing = wantLeft ? -1 : 1;
        else if (curLeft && e->fixX < tx)
          e->swFacing = wantLeft ? -1 : 1;
      }
    }
  }
  if (e->step < 3u) {
    if (e->sw82 < 0x64) e->sw82 += 4;
    if (e->sw80 < 0x1000) e->sw80 += 0x80;
  }
  if (e->step >= 3u && e->step < 5u) {
    if (e->sw84 <= 0x100000) {
      uint16_t r1 = sw_rng_next();
      uint16_t r2;
      if (e->sw90) {
        e->sw88 = (int32_t)(((r1 % 0x40u) + 0x200u) * 0x100u);
        e->sw90 = 0u;
      } else {
        e->sw88 = (int32_t)(((r1 % 0x80u) + 0x100u) * 0x100u);
      }
      r2 = sw_rng_next();
      if (e->sw80 >= 0) e->sw80 = -(int32_t)((r2 % 0x40u) + 0x40u);
      else              e->sw80 =  (int32_t)((r2 % 0x40u) + 0x40u);
    }
    e->sw84 = sw_wrap_add(e->sw84, e->sw88);
    e->sw88 = sw_wrap_add(e->sw88, -0x4000);
  }
}

/* updateStopwatch switch (engine.js:4835-4895).  Returns 1 when this
 * update is the step-7 despawn tick (caller clears freeze + chain).
 * The step6->7 transition tick still runs the (no-op) post and draws
 * nothing, matching session19. */
static int sw_update_watch(const RichFsmOut *out)
{
  RichSwNWatch *e = &s_watch;
  int died = 0;
  switch (e->step) {
    case 1:
      e->sw84 = sw_wrap_add(e->sw84, 0x18000);
      if (e->sw84 >= 0x1A0000) e->step = 2u;
      break;
    case 2:
      e->sw84 = sw_wrap_add(e->sw84, -0x10000);
      if (e->sw84 <= 0x100000) {
        e->swT = 5;
        RichSfxPlay((uint16_t)RICH_STOPWATCH_N_SFX_TICK);
        e->step = 3u;
      }
      break;
    case 3:
      e->sw7E++;
      if (e->sw7E > 0x50) {
        RichSfxPlay((uint16_t)RICH_STOPWATCH_N_SFX_TICK);
        e->sw7E = 0;
        e->sw90 = 1u;
        e->swT--;
        if (e->swT < 0) e->step = 4u;
      }
      if (e->swT < 5 && e->step == 3u)
        e->sw92 = (e->swT >= 10) ? 1u : 0u;  /* UV arm; tens unreachable */
      break;
    case 4: {
      int32_t dir = (e->swFacing < 0) ? 6 : -6;
      int32_t hi = sw_floor_div(e->sw84, 65536);
      e->fixX = sw_wrap_add(e->fixX, dir << 16);
      e->fixY = sw_wrap_add(e->fixY, -(hi << 16));
      e->swT = 0;
      e->step = 5u;
      break;
    }
    case 5:
      e->swT++;
      if (e->swT >= 4) {
        RichSfxPlay((uint16_t)RICH_STOPWATCH_N_SFX_TINK);
        e->step = 6u;
      }
      break;
    case 6:
      e->swT++;
      if (e->swT > 14) {
        /* BP4 ember factory (entity-created): its single RNG draw is
         * consumed by next tick's factory phase (deferred count). */
        s_pendingEmberDraws = 1u;
        e->step = 7u;
      }
      break;
    case 7:
      died = 1;
      break;
    default:
      break;
  }
  if (!died) sw_post(out);
  return died;
}

/* spawnFactoryChild ENT_STOPWATCH, normal (engine.js:4236-4250) + the
 * spawn-tick post tail.  Caller guarantees no live watch. */
static void sw_birth_watch(const RichFsmOut *out, uint32_t tick)
{
  RichSwNWatch *e = &s_watch;
  memset(e, 0, sizeof(*e));
  e->active = 1u;
  e->step = 1u;
  e->swFacing = (out->facing < 0) ? -1 : 1;
  e->fixX = out->x_q16;
  e->fixY = out->y_q16;
  e->birthTick = tick;
  /* BP64 circle factory (entity, createdTick T): born T+1 at the spawn
   * position captured NOW (pre-post), origin 0 (never follows). */
  s_circlePending = 1u;
  s_circleDueTick = tick + 1u;
  s_circlePendCx = out->x_q16;
  s_circlePendCy = out->y_q16;
  memset(&s_circle, 0, sizeof(s_circle));
  s_freezeActive = 1u;
  RichSfxPlay((uint16_t)RICH_STOPWATCH_N_SFX_ALERT);
  sw_post(out);
}

/* ---- public tick ------------------------------------------------------------ */

void RichStopwatchN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  uint8_t wasFrozen;
  if (!fsm || !out) return;
  sw_ensure_init();
  s_lastTick = tick;
  rich_step_camera(&s_viewX, &s_viewY);
  s_attemptPending = 0u;
  wasFrozen = s_freezeActive;

  /* 1. Deferred ember draws from last tick's factory phase. */
  while (s_pendingEmberDraws > 0u) {
    (void)sw_rng_next();
    s_pendingEmberDraws = (uint8_t)(s_pendingEmberDraws - 1u);
  }

  /* 2. Circle update (pre-existing circles; newborns born in phase 4). */
  if (s_circle.active && !s_circle.dead && s_circle.bornTick != tick) {
    s_circle.size += 0x18;
    s_circle.timer++;
    if (s_circle.timer > 0x1E) {
      s_circle.dead = 1u;
      s_circle.active = 0u;
    }
  }

  /* 3. Watch update (pre-existing watch; newborn guard per N2). */
  if (s_watch.active && s_watch.birthTick != tick) {
    if (sw_update_watch(out)) {
      /* Step 7: freeze clear (idx 0), chain balance, despawn. */
      s_freezeActive = 0u;
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_STOPWATCH_N_PLW);
      s_watch.active = 0u;
    }
  }

  /* 4a. Circle birth due this tick (no update this tick). */
  if (s_circlePending && tick >= s_circleDueTick) {
    memset(&s_circle, 0, sizeof(s_circle));
    s_circle.active = 1u;
    s_circle.cx_q16 = s_circlePendCx;
    s_circle.cy_q16 = s_circlePendCy;
    s_circle.size = 0x20;
    s_circle.timer = 0;
    s_circle.bornTick = tick;
    s_circlePending = 0u;
  }

  /* 4b. Watch birth on the successful-throw tick (post-tail only). */
  if (out->spawn_subweapon == (uint8_t)RICH_STOPWATCH_N_PLW) {
    if (s_watch.active) {
      /* Unreachable under chainLimit 1 (FSM refuses the throw): balance
       * the chain increment the FSM made for this event and keep the
       * live watch untouched. */
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_STOPWATCH_N_PLW);
    } else {
      sw_birth_watch(out, tick);
    }
  }

  /* 5. Freeze sync for the FSM crash gate (recast legal next tick). */
  if (s_freezeActive) fsm->freeze_timer = 255u;
  else if (wasFrozen) fsm->freeze_timer = 0u;
}

/* ---- VRAM streaming pool -----------------------------------------------------
 * Borrowed homes, set-identical to the axe module's enumeration of the
 * Agunea footprint minus the HUD span (bank-0 cells indices 0..38, bank-1
 * cells 0..60 indices 39..99 - HUD cells 61..63 at 0x1EA/0x1EC/0x1EE are
 * never issued - index 100 = line cell 0xE0).  The 34-cell cap binds long
 * before the line cell; a single normal watch needs at most 10 cells. */
static uint16_t sw_pool_home(int idx)
{
  int cell;
  if (idx >= 27 && idx <= 30 && RICH_SPARK_DISC_ACTIVE())
    return 0xFFFFu; /* eject sparkle disc reserve (bank-0 cells 27-30) */
  if (idx >= 31 && RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE())
    return 0xFFFFu; /* Bible strip reserve; idx>=39 are bank-1 (hidden anyway) */
  if (idx >= 39 && idx < 100) {
    cell = idx - 39;
    return (uint16_t)(0x100u + (uint16_t)(((cell / 8) * 2) * 16 + (cell % 8) * 2));
  }
  if (idx == 100) return 0xE0u;
  if (idx < 0 || idx >= 39) return 0xFFFFu;
  cell = idx;
  if (cell >= 32) cell++; /* skip bank-0 cell 32 (home 0xE0 line cell) */
  return (uint16_t)(((6 + (cell / 8) * 2) * 16) + (cell % 8) * 2);
}

/* Pack one 16x16 cell (4 tiles TL,TR,BL,BR) from an index grid. */
static void sw_pack(const uint8_t *grid, int stride, int gw, int gh,
                    int ox, int oy, uint8_t out[4][32])
{
  int q, r, c, plane;
  memset(out, 0, 128);
  for (q = 0; q < 4; q++) {
    int qx = ox + ((q & 1) * 8), qy = oy + ((q >> 1) * 8);
    for (r = 0; r < 8; r++) {
      for (c = 0; c < 8; c++) {
        int gx = qx + c, gy = qy + r, idx = 0;
        if (gx >= 0 && gx < gw && gy >= 0 && gy < gh)
          idx = grid[gy * stride + gx];
        if (!idx) continue;
        for (plane = 0; plane < 4; plane++)
          out[q][(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
            (uint8_t)(((idx >> plane) & 1) << (7 - c));
      }
    }
  }
}

static int sw_pack_blank(const uint8_t packed[4][32])
{
  int i, k;
  for (i = 0; i < 4; i++)
    for (k = 0; k < 32; k++)
      if (packed[i][k]) return 0;
  return 1;
}

/* Find-or-allocate a stream cell for a packed cell.  Returns the cell
 * index, or -1 for a blank cell (nothing to draw) / cap / bad home. */
static int sw_stream_cell(uint8_t kind, uint8_t quad,
                          uint8_t k1, uint8_t k2, uint8_t k3, uint8_t k4,
                          const uint8_t packed[4][32])
{
  int i;
  uint16_t home;
  uint16_t slotLo = (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u);
  uint16_t slotHi = (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u);
  for (i = 0; i < s_streamCount; i++) {
    RichSwNCell *cell = &s_stream[i];
    if (cell->kind == kind && cell->quad == quad &&
        cell->k1 == k1 && cell->k2 == k2 && cell->k3 == k3 && cell->k4 == k4)
      return i;
  }
  if (sw_pack_blank(packed)) return -1;
  if (s_streamCount >= RICH_STOPWATCH_N_STREAM_CELLS) return -1;
  home = sw_pool_home(s_streamCount);
  if (home == 0xFFFFu || home < slotLo || home > slotHi - 17u) return -1;
  i = s_streamCount++;
  memset(&s_stream[i], 0, sizeof(s_stream[i]));
  s_stream[i].kind = kind;
  s_stream[i].quad = quad;
  s_stream[i].k1 = k1; s_stream[i].k2 = k2;
  s_stream[i].k3 = k3; s_stream[i].k4 = k4;
  s_stream[i].home = home;
  memcpy(s_stream[i].tiles, packed, 128);
  return i;
}

/* ---- draw helpers ------------------------------------------------------------ */

static int sw_culled16(int sx, int sy)
{
  return sx < -16 || sx > 255 || sy < 0 || sy >= 224;
}

/* One OAM entry.  Offscreen entries are culled silently (Agunea rule);
 * budget failures and Agunea-blocked entries count as dropped. */
static int sw_emit(int sx, int sy, uint16_t home, uint8_t pal, uint8_t is16)
{
  uint8_t slot;
  int xlim = is16 ? -16 : -8;
  if (sx < xlim || sx > 255 || sy < 0 || sy >= 224) return 0;
  if (s_blocked) {
    s_dropped++;
    return 0;
  }
  if (s_entries >= RICH_STOPWATCH_N_MAX_DRAW) {
    s_dropped++;
    return 0;
  }
  if (RichOam_AllocLow(&slot, 1) < 1) {
    s_dropped++;
    return 0;
  }
  RichOam_WriteEx(slot, sx, sy, home, pal, (uint8_t)SW_OBJ_PRIO, 0u, is16);
  s_entries++;
  return 1;
}

static void sw_reg_body(void)
{
  if (!s_blocked && !s_bodyPalDone) {
    RichPal_Register((uint8_t)SW_PAL_BODY, stopwatch_pal[0],
                     (uint8_t)SW_PAL_PRIO_BODY);
    s_bodyPalDone = 1u;
  }
}

static void sw_reg_digit(void)
{
  if (!s_blocked && !s_digitPalDone) {
    RichPal_Register((uint8_t)SW_PAL_DIGIT, stopwatch_pal[1],
                     (uint8_t)SW_PAL_PRIO_DIGIT);
    s_digitPalDone = 1u;
  }
}

/* phase: 0 ring grey, 1 strip pale, 2 strip flash.  Ring and strip
 * phases are disjoint in time for the normal watch (ring T+1..31,
 * strip from update 516), so one registration per frame suffices. */
static void sw_reg_solid(int phase)
{
  const uint16_t *row;
  if (s_blocked || s_solidPalDone) return;
  row = (phase == 0) ? s_palSolidRing
      : (phase == 1) ? s_palSolidPale : s_palSolidFlash;
  RichPal_Register((uint8_t)SW_PAL_SOLID, row, (uint8_t)SW_PAL_PRIO_SOLID);
  s_solidPalDone = 1u;
}

static int sw_solid_cell(void)
{
  uint8_t packed[4][32];
  sw_pack(&s_solidGrid[0][0], 16, 16, 16, 0, 0, packed);
  return sw_stream_cell(2u, 0u, 0u, 0u, 0u, 0u, packed);
}

static void sw_draw_body(void)
{
  const RichSwNWatch *e = &s_watch;
  int hw, hh, q, posX, posY, cx, cy;
  uint8_t bucket, faceRight;
  if (e->step < 3u) {
    hw = (int)((e->sw82 * 8) / 100);
    hh = (int)((e->sw82 * 12) / 100);
  } else {
    hw = 8; hh = 12;
  }
  if (hw <= 0 || hh <= 0) return;  /* spawn-tick 0x0: native DRAW_HIDE (D4) */
  bucket = (uint8_t)(((uint32_t)e->sw80 & 0xFFFu) >> 7);
  faceRight = (e->swFacing >= 0) ? 1u : 0u;
  sw_ensure_body_bake(bucket, hw, hh, faceRight);
  posX = sw_px(e->fixX);
  posY = sw_px(e->fixY);
  cx = posX + ((e->swFacing < 0) ? 6 : -6) - (int)s_viewX;
  cy = posY - (int)sw_floor_div(e->sw84, 65536) - (int)s_viewY;
  for (q = 0; q < 4; q++) {
    int sx = cx - 16 + ((q & 1) * 16);
    int sy = cy - 16 + ((q >> 1) * 16);
    uint8_t packed[4][32];
    int idx;
    if (s_bodyBlank[q]) continue;
    if (sw_culled16(sx, sy)) continue;
    sw_pack(&s_bodyBake[0][0], SW_BODY_BAKE, SW_BODY_BAKE, SW_BODY_BAKE,
            (q & 1) * 16, (q >> 1) * 16, packed);
    idx = sw_stream_cell(0u, (uint8_t)q, bucket, (uint8_t)hw, (uint8_t)hh,
                         faceRight, packed);
    if (idx < 0) {
      s_dropped++;
      continue;
    }
    sw_reg_body();
    (void)sw_emit(sx, sy, s_stream[idx].home, (uint8_t)SW_PAL_BODY, 1u);
  }
}

static void sw_draw_digits(void)
{
  const RichSwNWatch *e = &s_watch;
  int posX, posY, py, e7, ax, hw2, ex, boxW, boxH, boxX, boxY, rows, r;
  if (!(e->step == 3u && e->swT < 5 && e->swT >= 0)) return;
  posX = sw_px(e->fixX);
  posY = sw_px(e->fixY);
  py = posY - 14;
  e7 = (int)e->sw7E;
  ax = posX - ((e->swFacing < 0) ? 4 : -4);
  if (e7 < 8) {
    hw2 = e7 / 2;
    ex = 7 - e7;
  } else if (e7 >= 0x48) {
    hw2 = (0x50 - e7) / 2;
    ex = e7 - 0x48;
  } else {
    hw2 = 5;
    ex = 0;
  }
  boxW = hw2 * 2;
  boxH = 16 + ex * 2;
  if (boxW < 4 || boxH <= 0) return;  /* bake gate drops w=2 slivers */
  if (boxW > SW_DIGIT_BAKE_W || boxH > SW_DIGIT_BAKE_H) return;
  sw_ensure_digit_bake((int)e->swT, boxW, boxH);
  boxX = ax - hw2;
  boxY = py - 8 - ex;
  rows = (boxH + 15) / 16;
  for (r = 0; r < rows; r++) {
    int sx = boxX - (int)s_viewX;
    int sy = boxY + r * 16 - (int)s_viewY;
    uint8_t packed[4][32];
    int idx;
    if (sw_culled16(sx, sy)) continue;
    sw_pack(&s_digitBake[0][0], SW_DIGIT_BAKE_W, boxW, boxH, 0, r * 16, packed);
    if (sw_pack_blank(packed)) continue;
    idx = sw_stream_cell(1u, (uint8_t)r, (uint8_t)e->swT, (uint8_t)boxW,
                         (uint8_t)boxH, 0u, packed);
    if (idx < 0) {
      s_dropped++;
      continue;
    }
    sw_reg_digit();
    (void)sw_emit(sx, sy, s_stream[idx].home, (uint8_t)SW_PAL_DIGIT, 1u);
  }
}

static void sw_draw_strip(void)
{
  const RichSwNWatch *e = &s_watch;
  int fw, fh, posX, posY, cols, left, top, nrows, r, c, homeIdx, flash;
  if (e->step < 5u || e->step >= 7u) return;
  fw = 8 - (int)e->swT;
  if (fw <= 0) fw = 1;
  fh = ((int)e->swT << 5) + 12;
  if (fh >= 0x80) fh = 0x80;
  flash = (e->step == 6u || (e->step == 5u && e->swT >= 4)) ? 1 : 0;
  homeIdx = sw_solid_cell();
  if (homeIdx < 0) {
    s_dropped++;
    return;
  }
  sw_reg_solid(flash ? 2 : 1);
  posX = sw_px(e->fixX);
  posY = sw_px(e->fixY);
  cols = (fw > 4) ? 2 : 1;
  left = posX - cols * 4;
  top = posY - fh;
  nrows = (2 * fh + 7) / 8;
  for (r = 0; r < nrows; r++) {
    for (c = 0; c < cols; c++) {
      int sx = left + c * 8 - (int)s_viewX;
      int sy = top + r * 8 - (int)s_viewY;
      (void)sw_emit(sx, sy, s_stream[homeIdx].home, (uint8_t)SW_PAL_SOLID, 0u);
    }
  }
}

static void sw_draw_ring(void)
{
  int cx, cy, rmid, n, i, k, homeIdx;
  if (!s_circle.active || s_circle.dead) return;
  homeIdx = sw_solid_cell();
  if (homeIdx < 0) {
    s_dropped++;
    return;
  }
  sw_reg_solid(0);
  cx = sw_px(s_circle.cx_q16) - (int)s_viewX;
  cy = sw_px(s_circle.cy_q16) - (int)s_viewY;
  rmid = (int)s_circle.size - 16;
  if (rmid < 0) rmid = 0;
  n = (int)(((int64_t)rmid * 3927 + 159999) / 160000);  /* ceil(r*0.3927/16) */
  if (n < 1) n = 1;
  for (i = 0; i < 16; i++) {
    for (k = 0; k < n; k++) {
      int32_t ang = (int32_t)(i * 0x100 + ((2 * k + 1) * 0x100) / (2 * n));
      int32_t sn = rich_ag_rsin(ang & 0xFFF);
      int32_t cs = rich_ag_rcos(ang & 0xFFF);
      int px = cx + (int)sw_floor_div(sn * rmid, 4096);
      int py = cy - (int)sw_floor_div(cs * rmid, 4096);
      if (px < -8 || px > 263 || py < -8 || py > 231) continue;
      (void)sw_emit(px - 8, py - 8, s_stream[homeIdx].home,
                    (uint8_t)SW_PAL_SOLID, 1u);
    }
  }
}

/* ---- public draw / upload / misc ------------------------------------------- */

void RichStopwatchN_Draw(void)
{
  sw_ensure_init();
  s_entries = 0;
  s_dropped = 0;
  s_streamCount = 0;
  s_streamValid = 0u;
  s_bodyPalDone = 0u;
  s_digitPalDone = 0u;
  s_solidPalDone = 0u;
  /* Agunea arbitration (axe precedent): while Agunea emitted any entry
   * this frame the borrowed homes and palette ids 4/5/6 belong to it -
   * emit nothing, register nothing (drops counted for diagnostics). */
  s_blocked = (RichAgDraw_LastEntries() > 0) ? 1u : 0u;

  if (s_watch.active) {
    if (s_watch.step >= 5u) {
      sw_draw_strip();
    } else {
      /* Front-to-back OAM allocation: digits (front) before body, so
       * glyphs stay visible over the rotating body on SNES rules. */
      sw_draw_digits();
      sw_draw_body();
    }
  }
  /* Ring allocated last: dropped first under budget pressure. */
  sw_draw_ring();

  s_streamValid = (!s_blocked && s_streamCount > 0) ? 1u : 0u;
}

void RichStopwatchN_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k;
  uint16_t slotLo, slotHi;
  if (!s_streamValid) return;
  slotLo = (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u);
  slotHi = (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u);
  for (i = 0; i < s_streamCount; i++) {
    uint16_t home = s_stream[i].home;
    if (home == 0xFFFFu || home < slotLo || home > slotHi - 17u) continue;
    for (k = 0; k < 4; k++) {
      uint16_t slot = (uint16_t)(home + kOff[k]);
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)),
                    s_stream[i].tiles[k], 32);
    }
  }
  s_streamValid = 0u; /* consumed; a stale second call is a no-op */
}

int RichStopwatchN_Count(void)
{
  return s_watch.active ? 1 : 0;
}

int RichStopwatchN_FreezeActive(void)
{
  return s_freezeActive ? 1 : 0;
}

void RichStopwatchN_OnAttempt(void)
{
  /* Pre-guard PLW6 attempt marker only.  No RNG draw here (session19
   * stopwatch alert/SFX are success-only at birth; the generic throw-grunt
   * draw for this weapon is not consumed by this module - see the RNG
   * note in the header).  Safe from RichSub_OnSubweaponAttempt or not. */
  sw_ensure_init();
  s_attemptPending = 1u;
}

int RichStopwatchN_LastEntries(void) { return s_entries; }
int RichStopwatchN_LastDropped(void) { return s_dropped; }

void RichStopwatchN_Reset(void)
{
  sw_ensure_init();
  memset(&s_watch, 0, sizeof(s_watch));
  memset(&s_circle, 0, sizeof(s_circle));
  s_circlePending = 0u;
  s_circleDueTick = 0u;
  s_circlePendCx = 0;
  s_circlePendCy = 0;
  s_pendingEmberDraws = 0u;
  s_freezeActive = 0u;
  s_attemptPending = 0u;
  s_lastTick = 0u;
  s_viewX = 0;
  s_viewY = 0;
  s_rng = 1u;
  s_ready = 1u;
  s_srcReady = 0u;
  s_bodyKeyValid = 0u;
  s_digitKeyValid = 0u;
  s_streamCount = 0;
  s_streamValid = 0u;
  s_blocked = 0u;
  s_entries = 0;
  s_dropped = 0;
  s_bodyPalDone = 0u;
  s_digitPalDone = 0u;
  s_solidPalDone = 0u;
}

#endif /* RICHTER_PORT */
