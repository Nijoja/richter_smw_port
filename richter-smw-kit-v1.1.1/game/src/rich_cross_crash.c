/* rich_cross_crash.c - Grand Cross (crash id 12) root/column, beams,
 * particles.  See rich_cross_crash.h for the integration contract,
 * arbitration rules and named residuals.
 *
 * Logic transcription (session19 engine.js == native pl_crash_cross.c /
 * pl_subweapon_cross.c E13/E12/E32, as specified by research_w6 +
 * verify_w6 mandatory corrections):
 *   E13 root   engine.js:9764-9864.  Steps 0/1/2/3/4 transcribed into
 *              xcc_spawn_root / xcc_update_root incl. the step-4 death
 *              returning BEFORE the tail (no crash-lock refresh, no
 *              hit test that tick) and the tail recomputing the prim
 *              rect + hitbox every non-death tick.  posX/posY are kept
 *              as .hi integers (the session F32 hi/lo pair: lo stays 0
 *              for the root because every write is SetHi).
 *   E12 beam   engine.js:9999-10128 + fixed GTE 9966-9998.  Step 0
 *              (spawn frame, no motion) sets posY.hi=352,
 *              velY=FIX(-6), unk7C=0, unk7E=0x400, SFX 0x661 and the
 *              UV/band init loop (flip cases verbatim from
 *              10027-10076, session negation form
 *              -((rcos*0x60)>>12) per verify correction 13).
 *              Per tick: posY.hi<-64 dies; posY.hi<0 accelerates
 *              velY -= FIX(0.5); posY += velY (Q16); counters += 0x60;
 *              fixed-GTE projection (RotY*RotZ*RotX, 12-bit terms,
 *              trunc-toward-zero divisions in int64 -- verify
 *              correction 18), nclip = signed volume of the rotated
 *              (v0,v1,v2) triangle, hidden iff nclip<0; priority from
 *              the ORIGIN z (z<16 -> 0x1F6, z>998 -> 0x10, else
 *              0xD0-(z-0x50)).  hitboxOff derives from the projected
 *              ORIGIN (0,0,0) BEFORE the quad loop overwrites prim 0,
 *              exactly as the session code.  Quad corner order
 *              v2 = vec[q[3]], v3 = vec[q[2]] (10109-10110).
 *   E32 parts  engine.js:9869-9926.  Step 0 timer=0xC0 and return;
 *              per tick --timer==0 dies; activation when timer>8 &&
 *              !(timer&3) on the first r0==0 slot; draws in order
 *              temp=rand&0x3F, g0=(rand%237)+9, g1=0xF0-(rand&0x20);
 *              g3=((temp&0xFF)>>2)+4; else-branch g1-=g3, hide when
 *              b0>=6 || g1<0x18; half = b0>=3 ? 4 : 8; UV row
 *              HOLY_CROSS_UV_ANIM[b0]; if(!(tick&1)) b0++ AFTER the
 *              box/UV write.  Player Z priority uses the session
 *              fallback 148 (the port carries no zPriority field;
 *              the value only feeds the native prim priority, which
 *              the SNES draw order does not use).
 *   Factories  engine.js:4022-4024,4048-4089 (verify corrections
 *              2/11/25): entity-created factories skip the creation
 *              tick, delay-0 spawns on the first processed tick,
 *              then delay resets to timerCycle (24).  BP14 spawn X
 *              is the root screen X frozen at QUEUE time, converted
 *              back through the view at each spawn tick.
 *   Fade hold  GRAND_CROSS_FADE_CENTRE (engine.js:10490, x100) is
 *              transcribed (s_fadeStartNow / s_fadeAlpha100 diagnostic)
 *              and applied full-screen by RichCrossC_ScreenFxApply
 *              (Phase C CGRAM lerp-to-white, rebound pattern), shared
 *              with the step-4 wash centre.
 *
 * Tables below are transcribed from engine.js:9244-9250 (44 vecs,
 * 46 quads of the 48-entry session table, 46 UV rows, UV-anim rows).
 * These drive the GTE projection/hitbox only; the drawn beam shape
 * comes from the baked rich_gc_beam_art frames (generated from the
 * same tables), indexed by originZ/theta/ty at update time.
 *
 * Rendering notes are in the header.  In short: streamed layout
 * (64 deduped homes/frame) of baked beam-frame cells + gradient
 * column segments + particle spark tiles in the Agunea cell span,
 * centre/front-first OAM with low-then-high spill, id-3 column
 * palette (own logical id), plus the Phase C CGRAM wash/fade.
 */
#ifdef RICHTER_PORT
#include "rich_cross_crash.h"

#include <string.h>

#include "rich_agunea_math_tables.h" /* RICH_AG_RCOS/RSIN (local wrappers) */
#include "rich_agunea_draw.h"        /* RichAgDraw_LastEntries */
#include "rich_oam_alloc.h"          /* RichOam_AllocLow/WriteEx, flips */
#include "rich_palette.h"            /* RichPal_Register */
#include "rich_subweapon.h"          /* RichSub_DamageRect/HitBlock */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_subweapon_art.h"      /* grand_cross_*, cross_* art */
#include "richter_sfx.h"             /* RichSfxPlay */
#include "rich_gc_beam_art.h"        /* gc_beam_frames/subtiles/cellsub */
#include "snes/snes.h"               /* Ppu.cgram[256] */
#include "variables.h"               /* misc_game_mode, flag_pause, misc_display_message */
#include "common_rtl.h"              /* extern Ppu *g_ppu */

void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

#define XCC_Q16            65536
#define XCC_SLOT_LO        ((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u) /* 0x52 */
#define XCC_SLOT_HI        0x1E9u   /* HUD span 0x1EA..0x1FF excluded */
#define XCC_BEAM_QUADS     46
#define XCC_BEAM_VECS      44
#define XCC_MAX_FACT       4
#define XCC_PLAYER_Z       148      /* session ||148 fallback (see header) */

/* Streamed VRAM homes (Stage 2, verify 4B.2): distinct tile payloads
 * recorded per frame, homes from xcc_pool_home(stream index). */
#define XCC_STREAM_CELLS   64
#define XCC_STREAM_BEAM    1u       /* key = cellId (key0 lo, key1 hi) */
#define XCC_STREAM_COLSEG  2u       /* key0 = column segment index */
#define XCC_STREAM_PARTQ   3u       /* key0 = b0 (0..2) */
#define XCC_STREAM_PARTS   4u       /* key0 = b0 (3..5) */
#define XCC_MAX_COL_SEGS   32
#define XCC_POOL_LOW_ONLY  0
#define XCC_POOL_LOW_HIGH  1        /* low first, then high-ascending spill */
#define XCC_POOL_HIGH_ONLY 2        /* wash phase after its low cap */

/* ---- transcribed session19 tables (engine.js:9244-9250) ------------------ */

static const int16_t s_beamVecs[XCC_BEAM_VECS][4] = {
  { -8, -32, -4, 0 }, { 8, -32, -4, 0 }, { 8, -16, -4, 0 }, { -8, -16, -4, 0 },
  { -24, -48, 4, 0 }, { -8, -48, 4, 0 }, { -8, -32, 4, 0 }, { -24, -32, 4, 0 },
  { 8, -48, 4, 0 }, { 24, -48, 4, 0 }, { 24, -32, 4, 0 }, { 8, -32, 4, 0 },
  { -24, -16, 4, 0 }, { -8, -16, 4, 0 }, { -8, 0, 4, 0 }, { -24, 0, 4, 0 },
  { 8, -16, 4, 0 }, { 24, -16, 4, 0 }, { 24, 0, 4, 0 }, { 8, 0, 4, 0 },
  { 8, -72, -4, 0 }, { 8, -72, 4, 0 }, { 8, -48, -4, 0 }, { 8, 0, -4, 0 },
  { 8, 72, 4, 0 }, { 8, 72, -4, 0 }, { -24, -32, -4, 0 }, { 24, -32, -4, 0 },
  { -8, -72, 4, 0 }, { -48, -32, 4, 0 }, { -48, -16, 4, 0 }, { 48, -16, 4, 0 },
  { 48, -32, 4, 0 }, { -8, 72, 4, 0 }, { -8, -72, -4, 0 }, { -8, -48, -4, 0 },
  { -8, 0, -4, 0 }, { -8, 72, -4, 0 }, { -24, -16, -4, 0 }, { 24, -16, -4, 0 },
  { 48, -32, -4, 0 }, { 48, -16, -4, 0 }, { -48, -32, -4, 0 }, { -48, -16, -4, 0 }
};

static const uint8_t s_beamQuads[XCC_BEAM_QUADS][4] = {
  { 0, 1, 2, 3 }, { 4, 5, 6, 7 }, { 8, 9, 10, 11 }, { 12, 13, 14, 15 },
  { 16, 17, 18, 19 }, { 6, 5, 4, 7 }, { 10, 9, 8, 11 }, { 14, 13, 12, 15 },
  { 18, 17, 16, 19 }, { 11, 8, 5, 6 }, { 13, 6, 7, 12 }, { 17, 10, 11, 16 },
  { 19, 16, 13, 14 }, { 16, 11, 6, 13 }, { 20, 21, 8, 22 }, { 22, 8, 11, 1 },
  { 2, 16, 19, 23 }, { 23, 19, 24, 25 }, { 7, 6, 0, 26 }, { 11, 10, 27, 1 },
  { 8, 21, 28, 5 }, { 12, 7, 29, 30 }, { 31, 32, 10, 17 }, { 24, 19, 14, 33 },
  { 5, 28, 34, 35 }, { 6, 5, 35, 0 }, { 14, 13, 3, 36 }, { 33, 14, 36, 37 },
  { 3, 13, 12, 38 }, { 39, 17, 16, 2 }, { 3, 2, 23, 36 }, { 36, 23, 25, 37 },
  { 34, 20, 22, 35 }, { 35, 22, 1, 0 }, { 40, 32, 31, 41 }, { 28, 21, 20, 34 },
  { 30, 29, 42, 43 }, { 25, 24, 33, 37 }, { 29, 7, 26, 42 }, { 38, 12, 30, 43 },
  { 10, 32, 40, 27 }, { 41, 31, 17, 39 }, { 26, 0, 3, 38 }, { 1, 27, 39, 2 },
  { 42, 26, 38, 43 }, { 27, 40, 41, 39 }
};

/* {u, v, w, h, flagByte}; clut = (flagByte&0xF)+0x1A0, flip =
 * flagByte&0xF0 (engine.js:9250). */
static const uint16_t s_beamUV[XCC_BEAM_QUADS][5] = {
  { 56, 8, 16, 16, 13 }, { 88, 8, 16, 16, 14 }, { 88, 8, 16, 16, 30 },
  { 88, 8, 16, 16, 46 }, { 88, 8, 16, 16, 62 }, { 88, 8, 16, 16, 78 },
  { 88, 8, 16, 16, 94 }, { 88, 8, 16, 16, 110 }, { 88, 8, 16, 16, 126 },
  { 104, 8, 16, 16, 78 }, { 104, 8, 16, 16, 46 }, { 104, 8, 16, 16, 14 },
  { 104, 8, 16, 16, 110 }, { 104, 24, 16, 16, 78 }, { 104, 48, 16, 16, 14 },
  { 104, 48, 16, 16, 14 }, { 104, 48, 16, 16, 14 }, { 104, 48, 16, 16, 14 },
  { 104, 48, 16, 16, 14 }, { 104, 48, 16, 16, 14 }, { 104, 48, 16, 16, 78 },
  { 104, 48, 16, 16, 78 }, { 104, 48, 16, 16, 78 }, { 104, 48, 16, 16, 78 },
  { 104, 48, 16, 16, 78 }, { 104, 48, 16, 16, 78 }, { 104, 48, 16, 16, 78 },
  { 104, 48, 16, 16, 78 }, { 104, 48, 16, 16, 78 }, { 104, 48, 16, 16, 78 },
  { 56, 24, 16, 16, 15 }, { 56, 40, 16, 72, 15 }, { 80, 32, 16, 24, 15 },
  { 80, 56, 16, 16, 15 }, { 112, 72, 8, 8, 15 }, { 112, 72, 8, 8, 15 },
  { 112, 72, 8, 8, 79 }, { 112, 72, 8, 8, 79 }, { 80, 80, 24, 8, 15 },
  { 80, 80, 24, 8, 79 }, { 80, 80, 24, 8, 31 }, { 80, 80, 24, 8, 95 },
  { 104, 88, 16, 16, 15 }, { 104, 88, 16, 16, 31 }, { 80, 88, 24, 16, 15 },
  { 80, 88, 24, 16, 31 }
};

/* HOLY_CROSS_UV_ANIM (engine.js:9245): rows are [u0,v0,u1,v1,u2,v2,u3,v3]. */
static const uint16_t s_uvAnim[6][8] = {
  { 0, 80, 16, 80, 0, 96, 16, 96 },
  { 16, 80, 32, 80, 16, 96, 32, 96 },
  { 112, 64, 128, 64, 112, 80, 128, 80 },
  { 112, 48, 120, 48, 112, 56, 120, 56 },
  { 120, 48, 128, 48, 120, 56, 128, 56 },
  { 112, 56, 120, 56, 119, 64, 120, 64 }
};

/* GRAND_CROSS_FADE_CENTRE x100 (engine.js:10490): 248.00 x9, then
 * 243.70, 237.23, 230.13, then -7.86/pair to 150.27 (35 entries). */
static const int32_t s_fadeCentre100[35] = {
  24800, 24800, 24800, 24800, 24800, 24800, 24800, 24800, 24800,
  24370, 24370, 23723, 23723, 23013, 23013, 22227, 22227, 21427, 21427,
  20627, 20627, 19827, 19827, 19027, 19027, 18227, 18227, 17427, 17427,
  16627, 16627, 15827, 15827, 15027, 15027
};

/* ---- state --------------------------------------------------------------- */

typedef struct XccBeamQuad {
  int16_t x[4], y[4];        /* projected corners (screen px, p0..p3) */
  uint8_t u[4], v[4];        /* step-0 UV init (flip cases, verbatim) */
  uint8_t rectW, rectH;      /* UV row w/h (texture extent) */
  uint8_t band;              /* 0 = 1AD/1AE (pal[0]), 1 = 1AF (pal[1]) */
  uint8_t hidden;            /* nclip < 0, or not yet projected */
  uint16_t priority;         /* native prim priority (origin-z band) */
} XccBeamQuad;

typedef struct XccBeam {
  uint8_t active;
  uint8_t projected;         /* cleared on spawn tick (prims HIDE) */
  uint8_t pad[2];
  uint32_t serial, born;
  int32_t step;
  int32_t posXq, posYq;      /* screen Q16 (hi is the session field) */
  int32_t velYq;
  int32_t unk7C, unk7E;      /* rotation counters (+0x60/tick) */
  int32_t hitOffX, hitOffY;  /* origin-derived, updated per tick */
  int32_t originZ;           /* projected origin z (beam draw order) */
  uint8_t frameIdx;          /* baked gc_beam_frames index (0..95) */
  uint8_t padF;
  int32_t invuln;
  XccBeamQuad quads[XCC_BEAM_QUADS];
} XccBeam;

typedef struct XccRoot {
  uint8_t active;
  uint8_t pad[3];
  uint32_t serial, born;
  int32_t step;
  int32_t unk7C, unk7E, unk80, unk82, unk84;
  int32_t posXhi, posYhi;    /* session .hi fields (integers) */
  int32_t hitW, hitH, hitOffX;
  int32_t invuln;
  int32_t primLeft, primTop, primW, primH; /* tail prim rect (screen) */
} XccRoot;

typedef struct XccPartSlot {
  uint8_t r0;                /* active */
  uint8_t r1;                /* primed (initialised) */
  uint8_t b0;                /* anim frame 0..6 */
  uint8_t pad;
  int32_t g0, g1, g3;        /* centre x/y, rise/tick */
  int32_t priority;
  uint16_t u[4], v[4];       /* UV row snapshot for this tick */
} XccPartSlot;

typedef struct XccParticles {
  uint8_t active;
  uint8_t pad[3];
  uint32_t serial, born;
  int32_t step, timer;
  XccPartSlot slots[RICH_CROSSC_PART_SLOTS];
} XccParticles;

typedef struct XccFact {
  uint8_t active;
  uint8_t bp;
  uint8_t pad[2];
  uint32_t serial, eligible;
  int32_t amountLeft, delay, cycle;
  int32_t frozenWorldX, frozenWorldY; /* queue-time world px */
} XccFact;

static XccRoot s_root;
static XccBeam s_beams[RICH_CROSSC_MAX_BEAMS];
static XccParticles s_parts;
static XccFact s_fact[XCC_MAX_FACT];

static uint8_t s_ready;
static uint32_t s_rng;              /* BIOS LCG seed 1 (documented copy) */
static uint32_t s_now;              /* Tick-call clock (pause-safe) */
static uint32_t s_effTick;          /* last tick argument (parity clock) */
static uint32_t s_nextSerial, s_nextFactSerial;
static int32_t s_viewX, s_viewY;
static int32_t s_playerScrX, s_playerScrY; /* screen px snapshot */
static uint8_t s_rootPend;          /* player BP13 queued this tick */
static uint32_t s_fadeStartNow;     /* s_now of root death (0 = none) */
static int32_t s_fadeAlpha100;      /* diagnostic fade value */
static int32_t s_dropBeam, s_dropPart, s_dropFact, s_recycleRoot;

/* Draw/layout state. */
static uint8_t s_colSrc[48];        /* decoded 48x1 column ramp indices */
static uint16_t s_partQuadTile[3][4];
static uint16_t s_partSingleTile[6];
static uint8_t s_colSeg[XCC_MAX_COL_SEGS][128]; /* gradient column cells */
static uint8_t s_colSegReady[XCC_MAX_COL_SEGS];
static uint8_t s_streamKind[XCC_STREAM_CELLS];
static uint8_t s_streamKey0[XCC_STREAM_CELLS];
static uint8_t s_streamKey1[XCC_STREAM_CELLS];
static uint16_t s_streamHome[XCC_STREAM_CELLS];
static int s_streamCount;
static int s_staticReady;
static int s_entries, s_dropped, s_drawValid, s_poolDead;
static uint8_t s_palDone[8];
static int     s_beamIdxCache[RICH_CROSSC_MAX_BEAMS];
static int     s_nbCache;
static int     s_beamEmitted;      /* front+rest shared beam cell count */
static uint8_t s_frontDone;        /* 1 = front phase ran this frame */

/* CGRAM wash/fade state (Phase C, rebound pattern). s_fxPristine is
 * the intended display CGRAM captured after RichFixPalette and
 * diff-refreshed every Apply; s_fxLastOut is what the wash last
 * wrote, so vanilla/pager/NMI rewrites are adopted, never compounded.
 * s_fxTicked is set at the end of RichCrossC_Tick and consumed by
 * the next Apply (one SmwDrawPpuFrame per logic frame). */
static uint16_t s_fxPristine[256];
static uint16_t s_fxLastOut[256];
static Ppu *s_fxOwner;
static uint8_t s_fxValid;
static uint8_t s_fxTicked;

/* ---- small helpers ------------------------------------------------------- */

static int32_t xcc_abs32(int32_t v) { return v < 0 ? -v : v; }

static uint16_t xcc_rng_next(void)
{
  /* engine.js HolyCross BIOS rand: state = state*0x41C64E6D+0x3039,
   * out = (state>>16)&0x7FFF.  Self-contained copy (seed 1); drawn
   * only by particle activations, in temp->g0->g1 order. */
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static int32_t xcc_rcos(int32_t a)
{
  return (int32_t)RICH_AG_RCOS[a & 0xFFF];
}

static int32_t xcc_rsin(int32_t a)
{
  return (int32_t)RICH_AG_RSIN[a & 0xFFF];
}

/* Session19 JS >>12 on the (possibly negative) trans products is an
 * arithmetic (floor) shift; reproduce with int64 division-free form. */
static int32_t xcc_shr12(int32_t v)
{
  if (v >= 0) return v >> 12;
  return -(int32_t)(((int64_t)(-v) + 4095) >> 12);
}

static int32_t xcc_clamp255(int32_t v)
{
  if (v < 0) return 0;
  if (v > 0xFF) return 0xFF;
  return v;
}

/* ---- containers / sprites (screen px in, world px to the bridges) -------- */

static void xcc_hit_containers(int32_t cxS, int32_t cyS, int32_t hw, int32_t hh)
{
  int32_t dx, dy;
  if (hw <= 0 || hh <= 0) return;
  for (dy = -hh; ; dy += 16) {
    int32_t yy = dy;
    if (yy > hh) yy = hh;
    for (dx = -hw; ; dx += 16) {
      int32_t xx = dx;
      if (xx > hw) xx = hw;
      (void)RichSub_HitBlock((int16_t)(cxS + xx + s_viewX),
                             (int16_t)(cyS + yy + s_viewY));
      if (xx >= hw) break;
    }
    if (yy >= hh) break;
  }
}

static int xcc_hit_sprites(int32_t cxS, int32_t cyS, int32_t hw, int32_t hh,
                           int32_t *invuln, int32_t nfi)
{
  if (hw <= 0 || hh <= 0 || *invuln > 0) return 0;
  if (RichSub_DamageRectKind((int16_t)(cxS + s_viewX), (int16_t)(cyS + s_viewY),
                         (int16_t)hw, (int16_t)hh, RICH_SUB_DMG_CRASH) > 0) {
    *invuln = nfi;
    return 1;
  }
  return 0;
}

/* ---- factories ----------------------------------------------------------- */

static void xcc_queue_factory(uint8_t bp, int32_t amount, int32_t cycle,
                              int32_t frozenWorldX, int32_t frozenWorldY)
{
  int i;
  for (i = 0; i < XCC_MAX_FACT; i++) {
    if (!s_fact[i].active) {
      memset(&s_fact[i], 0, sizeof(s_fact[i]));
      s_fact[i].active = 1u;
      s_fact[i].bp = bp;
      s_fact[i].serial = ++s_nextFactSerial;
      /* Entity-created: skips the creation tick's factory pass. */
      s_fact[i].eligible = s_now + 1u;
      s_fact[i].amountLeft = amount;
      s_fact[i].delay = 0;
      s_fact[i].cycle = cycle;
      s_fact[i].frozenWorldX = frozenWorldX;
      s_fact[i].frozenWorldY = frozenWorldY;
      return;
    }
  }
  s_dropFact++;
}

/* ---- root (E13) ---------------------------------------------------------- */

static void xcc_root_tail(RichFsm *fsm)
{
  int32_t left, right;
  s_root.hitH = (int32_t)(int16_t)(s_root.unk7E & 0xFFFF);
  if (s_root.step == 4) {
    left = xcc_clamp255(s_root.posXhi - s_root.unk7C);
    right = xcc_clamp255(s_root.posXhi + s_root.unk7C);
    s_root.hitW = (right - left) >> 1;
    s_root.hitOffX = ((left + right) >> 1) - s_root.posXhi;
  } else {
    s_root.hitW = s_root.unk7C;
    s_root.hitOffX = 0;
  }
  s_root.primLeft = s_root.posXhi - s_root.unk7C;
  s_root.primTop = 120 - s_root.hitH;
  s_root.primH = s_root.unk82 & 0xFF;
  if (s_root.step == 4) {
    s_root.primLeft = left;
    s_root.primW = right - left;
  } else {
    s_root.primW = s_root.unk80 & 0xFF;
  }
  if (fsm) fsm->pl_t3 = 2u;   /* setCrashLock(2), non-death ticks only */
}

/* Step 0 runs on the spawn frame (session hcSpawn). */
static void xcc_spawn_root(RichFsm *fsm)
{
  memset(&s_root, 0, sizeof(s_root));
  s_fadeStartNow = 0; s_fadeAlpha100 = 0;   /* C6: no stale fade lift on re-fire */
  s_root.active = 1u;
  s_root.serial = ++s_nextSerial;
  s_root.born = s_now;
  s_root.posYhi = 120;
  s_root.posXhi = s_playerScrX;
  s_root.unk80 = 1;
  s_root.step = 0;
  RichSfxPlay((uint16_t)RICH_CROSSC_SFX_ROOT);  /* 0x6DF first */
  RichSfxPlay((uint16_t)RICH_CROSSC_SFX_BANG);  /* 0x636 second */
  s_root.step = 1;
  xcc_root_tail(fsm);
}

/* Returns 0 when the root died this tick (no tail, no hit test). */
static int xcc_update_root(RichFsm *fsm)
{
  int32_t left, right, inc;
  s_root.posYhi = 120;
  s_root.posXhi = s_playerScrX;
  switch (s_root.step) {
    case 1:
      s_root.unk7E = (s_root.unk7E + 3) & 0xFFFF;
      s_root.unk82 = (s_root.unk82 + 6) & 0xFF;
      if ((s_root.unk7E & 0xFF) >= 0x70) {
        xcc_queue_factory((uint8_t)RICH_CROSSC_BP_BEAMS, 6, 24,
                          s_root.posXhi + s_viewX, 120 + s_viewY);
        xcc_queue_factory((uint8_t)RICH_CROSSC_BP_PARTICLES, 1, 0,
                          s_root.posXhi + s_viewX, 120 + s_viewY);
        s_root.step = 2;
      }
      break;
    case 2:
      if (s_effTick & 1u) {
        s_root.unk7C += 1;
        s_root.unk80 = (s_root.unk80 + 2) & 0xFF;
        if (s_root.unk80 >= 0x2C) {
          s_root.step = 3;
          s_root.unk84 = 0x80;
        }
      }
      break;
    case 3:
      if (--s_root.unk84 == 0) {
        /* setFade(NONE): adapter no-op (session), kept as such. */
        left = xcc_clamp255(s_root.posXhi - s_root.unk7C);
        right = xcc_clamp255(s_root.posXhi + s_root.unk7C);
        (void)left; (void)right;
        RichSfxPlay((uint16_t)RICH_CROSSC_SFX_APPEAR);
        s_root.step = 4;
      }
      break;
    case 4:
      inc = (3 * (xcc_abs32(s_root.posXhi - 128) + 128)) / 112;
      s_root.unk7C += inc;
      left = xcc_clamp255(s_root.posXhi - s_root.unk7C);
      right = xcc_clamp255(s_root.posXhi + s_root.unk7C);
      if (right - left > 0xF8) {
        s_root.active = 0u;              /* DestroyEntity (dead) */
        s_fadeStartNow = s_now;          /* grandFadeStart latch */
        if (fsm) rich_fsm_crash_latch(fsm); /* endCrash: unk4E = 1 */
        return 0;                        /* before the tail */
      }
      break;
    default:
      break; /* step 0 runs only at spawn */
  }
  xcc_root_tail(fsm);
  return 1;
}

static void xcc_hit_root(void)
{
  int32_t cxS, cyS;
  if (!s_root.active || s_root.hitW <= 0 || s_root.hitH <= 0) return;
  cxS = s_root.posXhi + s_root.hitOffX;
  cyS = 120;
  /* Containers first, regardless of invuln; sprites gated. */
  xcc_hit_containers(cxS, cyS, s_root.hitW, s_root.hitH);
  (void)xcc_hit_sprites(cxS, cyS, s_root.hitW, s_root.hitH,
                        &s_root.invuln, (int32_t)RICH_CROSSC_NFI_ROOT);
}

/* ---- beams (E12) --------------------------------------------------------- */

typedef struct XccVec3 { int32_t x, y, z; } XccVec3;

static void xcc_beam_rotate(const int32_t m[3][3], const XccVec3 *t,
                            const int16_t v[4], XccVec3 *out)
{
  out->x = (int32_t)(((int64_t)m[0][0] * v[0] + (int64_t)m[0][1] * v[1] +
                      (int64_t)m[0][2] * v[2]) / 4096) + t->x;
  out->y = (int32_t)(((int64_t)m[1][0] * v[0] + (int64_t)m[1][1] * v[1] +
                      (int64_t)m[1][2] * v[2]) / 4096) + t->y;
  out->z = (int32_t)(((int64_t)m[2][0] * v[0] + (int64_t)m[2][1] * v[1] +
                      (int64_t)m[2][2] * v[2]) / 4096) + t->z;
}

static void xcc_beam_project(const int32_t m[3][3], const XccVec3 *t,
                             int32_t posXhi, const int16_t v[4], XccVec3 *out)
{
  int32_t den;
  xcc_beam_rotate(m, t, v, out);
  den = out->z + 320;
  if (den == 0) {
    out->x = posXhi;
    out->y = 120;
    return;
  }
  out->x = posXhi + (int32_t)(((int64_t)320 * out->x) / den);
  out->y = 120 + (int32_t)(((int64_t)320 * out->y) / den);
  /* z keeps the rotated rz (session project returns z: r.z). */
}

static int64_t xcc_beam_nclip(const int32_t m[3][3], const XccVec3 *t,
                              const int16_t a[4], const int16_t b[4],
                              const int16_t c[4])
{
  XccVec3 A, B, C;
  xcc_beam_rotate(m, t, a, &A);
  xcc_beam_rotate(m, t, b, &B);
  xcc_beam_rotate(m, t, c, &C);
  return (int64_t)A.x * ((int64_t)B.y * C.z - (int64_t)B.z * C.y) -
         (int64_t)A.y * ((int64_t)B.x * C.z - (int64_t)B.z * C.x) +
         (int64_t)A.z * ((int64_t)B.x * C.y - (int64_t)B.y * C.x);
}

/* Step 0 (spawn tick; no motion, prims hidden). */
static void xcc_spawn_beam(int32_t frozenWorldX)
{
  XccBeam *e = 0;
  int i;
  for (i = 0; i < RICH_CROSSC_MAX_BEAMS; i++)
    if (!s_beams[i].active) { e = &s_beams[i]; break; }
  if (!e) { s_dropBeam++; return; }  /* beams never deadlock the FSM */
  memset(e, 0, sizeof(*e));
  e->active = 1u;
  e->projected = 0u;
  e->serial = ++s_nextSerial;
  e->born = s_now;
  e->posXq = (frozenWorldX - s_viewX) * XCC_Q16;
  e->posYq = 352 * XCC_Q16;              /* F32SetHi(posY, 0x160), lo 0 */
  e->velYq = -6 * XCC_Q16;               /* FIX(-6.0) */
  e->unk7C = 0;
  e->unk7E = 0x400;
  e->originZ = 0;
  e->frameIdx = 0u;                    /* spawn-tick draw gated by projected */
  e->step = 1;
  RichSfxPlay((uint16_t)RICH_CROSSC_SFX_BEAM);
  for (i = 0; i < XCC_BEAM_QUADS; i++) {
    XccBeamQuad *q = &e->quads[i];
    const uint16_t *row = s_beamUV[i];
    int32_t u0 = row[0], v0 = row[1], w = row[2], h = row[3];
    q->hidden = 1u;
    q->rectW = (uint8_t)w;
    q->rectH = (uint8_t)h;
    q->band = ((row[4] & 0xFu) == 0xFu) ? 1u : 0u; /* clut 1AF vs 1AD/1AE */
    switch (row[4] & 0xF0u) {
      case 0x10:
        q->u[0] = (uint8_t)(u0 + w); q->v[0] = (uint8_t)v0;
        q->u[1] = (uint8_t)u0;       q->v[1] = (uint8_t)v0;
        q->u[2] = (uint8_t)(u0 + w); q->v[2] = (uint8_t)(v0 + h);
        q->u[3] = (uint8_t)u0;       q->v[3] = (uint8_t)(v0 + h);
        break;
      case 0x20:
        q->u[0] = (uint8_t)u0;       q->v[0] = (uint8_t)(v0 + h);
        q->u[1] = (uint8_t)(u0 + w); q->v[1] = (uint8_t)(v0 + h);
        q->u[2] = (uint8_t)u0;       q->v[2] = (uint8_t)v0;
        q->u[3] = (uint8_t)(u0 + w); q->v[3] = (uint8_t)v0;
        break;
      case 0x30:
        q->u[0] = (uint8_t)(u0 + w); q->v[0] = (uint8_t)(v0 + h);
        q->u[1] = (uint8_t)u0;       q->v[1] = (uint8_t)(v0 + h);
        q->u[2] = (uint8_t)(u0 + w); q->v[2] = (uint8_t)v0;
        q->u[3] = (uint8_t)u0;       q->v[3] = (uint8_t)v0;
        break;
      case 0x40:
        q->u[3] = (uint8_t)u0;       q->v[3] = (uint8_t)v0;
        q->u[1] = (uint8_t)(u0 + w); q->v[1] = (uint8_t)v0;
        q->u[2] = (uint8_t)(u0 + w); q->v[2] = (uint8_t)(v0 + h);
        q->u[0] = (uint8_t)u0;       q->v[0] = (uint8_t)(v0 + h);
        break;
      case 0x50:
        q->u[3] = (uint8_t)(u0 + w); q->v[3] = (uint8_t)v0;
        q->u[1] = (uint8_t)(u0 + w); q->v[1] = (uint8_t)(v0 + h);
        q->u[2] = (uint8_t)u0;       q->v[2] = (uint8_t)(v0 + h);
        q->u[0] = (uint8_t)u0;       q->v[0] = (uint8_t)v0;
        break;
      case 0x60:
        q->u[3] = (uint8_t)u0;       q->v[3] = (uint8_t)(v0 + h);
        q->u[1] = (uint8_t)(u0 + w); q->v[1] = (uint8_t)(v0 + h);
        q->u[2] = (uint8_t)(u0 + w); q->v[2] = (uint8_t)v0;
        q->u[0] = (uint8_t)u0;       q->v[0] = (uint8_t)v0;
        break;
      case 0x70:
        q->u[3] = (uint8_t)(u0 + w); q->v[3] = (uint8_t)(v0 + h);
        q->u[1] = (uint8_t)u0;       q->v[1] = (uint8_t)(v0 + h);
        q->u[2] = (uint8_t)u0;       q->v[2] = (uint8_t)v0;
        q->u[0] = (uint8_t)(u0 + w); q->v[0] = (uint8_t)v0;
        break;
      default:
        q->u[0] = (uint8_t)u0;       q->v[0] = (uint8_t)v0;
        q->u[1] = (uint8_t)(u0 + w); q->v[1] = (uint8_t)v0;
        q->u[2] = (uint8_t)u0;       q->v[2] = (uint8_t)(v0 + h);
        q->u[3] = (uint8_t)(u0 + w); q->v[3] = (uint8_t)(v0 + h);
        break;
    }
  }
}

static void xcc_update_beam(XccBeam *e)
{
  int32_t m[3][3];
  XccVec3 trans, origin;
  int32_t cy, sy, cz, sz, cx, sx, posXhi, posYhi, z;
  int i;
  posYhi = e->posYq >> 16;
  if (posYhi < -64) { e->active = 0u; e->projected = 0u; return; }
  if (posYhi < 0) e->velYq -= XCC_Q16 / 2;   /* FIX(0.5) */
  e->posYq += e->velYq;
  posYhi = e->posYq >> 16;
  posXhi = e->posXq >> 16;
  e->unk7C += 0x60;
  e->unk7E += 0x60;
  trans.x = -xcc_shr12(xcc_rcos(e->unk7C) * 0x60);
  trans.y = posYhi - 128;
  trans.z = xcc_shr12(xcc_rsin(e->unk7C) * 0x60) + 384;
  /* rot = {vx:0, vy:unk7E, vz:0x40}; matrix RotY*RotZ*RotX (12-bit). */
  cy = xcc_rcos(e->unk7E); sy = xcc_rsin(e->unk7E);
  cz = xcc_rcos(0x40);     sz = xcc_rsin(0x40);
  cx = xcc_rcos(0);        sx = xcc_rsin(0);
  m[0][0] = (int32_t)(((int64_t)cy * cz) / 4096);
  m[0][1] = (int32_t)(((int64_t)sx * sy * cz) / 16777216) -
            (int32_t)(((int64_t)cx * sz) / 4096);
  m[0][2] = (int32_t)(((int64_t)sx * cz) / 4096) +
            (int32_t)(((int64_t)cx * sy * sz) / 16777216);
  m[1][0] = (int32_t)(((int64_t)cy * sz) / 4096);
  m[1][1] = (int32_t)(((int64_t)sx * sy * sz) / 16777216) +
            (int32_t)(((int64_t)cx * cz) / 4096);
  m[1][2] = (int32_t)(((int64_t)sx * sz) / 4096) -
            (int32_t)(((int64_t)cx * sy * cz) / 16777216);
  m[2][0] = -sy;
  m[2][1] = (int32_t)(((int64_t)sx * cy) / 4096);
  m[2][2] = (int32_t)(((int64_t)cx * cy) / 4096);

  {
    static const int16_t kZero[4] = { 0, 0, 0, 0 };
    xcc_beam_project(m, &trans, posXhi, kZero, &origin);
  }
  z = origin.z;
  e->hitOffX = origin.x - posXhi;
  e->hitOffY = origin.y - posYhi;
  e->originZ = z;
  {
    int ty = (int)(e->posYq >> 16) - 128;
    int tb = ty < -64 ? 0 : (ty > 64 ? 2 : 1);
    e->frameIdx = (uint8_t)(((e->unk7C + 0x40) >> 7 & 31) + tb * 32);
  }

  for (i = 0; i < XCC_BEAM_QUADS; i++) {
    XccBeamQuad *q = &e->quads[i];
    const int16_t *v0 = s_beamVecs[s_beamQuads[i][0]];
    const int16_t *v1 = s_beamVecs[s_beamQuads[i][1]];
    const int16_t *v2 = s_beamVecs[s_beamQuads[i][3]]; /* prim.x2 = vec[3] */
    const int16_t *v3 = s_beamVecs[s_beamQuads[i][2]]; /* prim.x3 = vec[2] */
    XccVec3 p0, p1, p2, p3;
    q->hidden = 1u;
    if (xcc_beam_nclip(m, &trans, v0, v1, v2) < 0) continue;
    xcc_beam_project(m, &trans, posXhi, v0, &p0);
    xcc_beam_project(m, &trans, posXhi, v1, &p1);
    xcc_beam_project(m, &trans, posXhi, v2, &p2);
    xcc_beam_project(m, &trans, posXhi, v3, &p3);
    q->x[0] = (int16_t)p0.x; q->y[0] = (int16_t)p0.y;
    q->x[1] = (int16_t)p1.x; q->y[1] = (int16_t)p1.y;
    q->x[2] = (int16_t)p2.x; q->y[2] = (int16_t)p2.y;
    q->x[3] = (int16_t)p3.x; q->y[3] = (int16_t)p3.y;
    q->hidden = 0u;
    if (z < 16) q->priority = 0x1F6u;
    else if (z > 998) q->priority = 0x10u;
    else q->priority = (uint16_t)((0xD0 - (z - 0x50)) & 0xFFFF);
  }
  e->projected = 1u;
}

static void xcc_hit_beam(XccBeam *e)
{
  int32_t cxS, cyS;
  if (!e->active || !e->projected) return;
  cxS = (e->posXq >> 16) + e->hitOffX;
  cyS = (e->posYq >> 16) + e->hitOffY;
  xcc_hit_containers(cxS, cyS, RICH_CROSSC_BEAM_HALF_W, RICH_CROSSC_BEAM_HALF_H);
  (void)xcc_hit_sprites(cxS, cyS, RICH_CROSSC_BEAM_HALF_W, RICH_CROSSC_BEAM_HALF_H,
                        &e->invuln, (int32_t)RICH_CROSSC_NFI_BEAM);
}

/* ---- particles (E32) ----------------------------------------------------- */

static void xcc_spawn_particles(void)
{
  if (s_parts.active) { s_dropPart++; return; } /* safe drop (no latch) */
  memset(&s_parts, 0, sizeof(s_parts));
  s_parts.active = 1u;
  s_parts.serial = ++s_nextSerial;
  s_parts.born = s_now;
  s_parts.timer = 0xC0;
  s_parts.step = 1;
}

static void xcc_update_particles(void)
{
  int i;
  if (!s_parts.active) return;
  if (--s_parts.timer == 0) { s_parts.active = 0u; return; }
  if (s_parts.timer > 8 && !(s_parts.timer & 3)) {
    for (i = 0; i < RICH_CROSSC_PART_SLOTS; i++) {
      if (!s_parts.slots[i].r0) {
        s_parts.slots[i].r0 = 1u;
        s_parts.slots[i].r1 = 0u;
        break;
      }
    }
  }
  for (i = 0; i < RICH_CROSSC_PART_SLOTS; i++) {
    XccPartSlot *s = &s_parts.slots[i];
    int b;
    if (!s->r0) continue;
    if (s->r1 == 0u) {
      int32_t temp = (int32_t)(xcc_rng_next() & 0x3F);
      s->g0 = (int32_t)(xcc_rng_next() % 237u) + 9;
      s->g1 = 0xF0 - (int32_t)(xcc_rng_next() & 0x20);
      s->b0 = 0u;
      s->priority = XCC_PLAYER_Z + temp - 0x20;
      s->g3 = ((temp & 0xFF) >> 2) + 4;
      s->r1++;
    } else {
      s->g1 -= s->g3;
      if (s->b0 >= 6u || s->g1 < 0x18) s->r0 = 0u; /* DRAW_HIDE overwrite */
    }
    if (!s->r0) continue;
    b = (int)(s->b0);
    if (b >= 0 && b < 6) {
      s->u[0] = s_uvAnim[b][0]; s->v[0] = s_uvAnim[b][1];
      s->u[1] = s_uvAnim[b][2]; s->v[1] = s_uvAnim[b][3];
      s->u[2] = s_uvAnim[b][4]; s->v[2] = s_uvAnim[b][5];
      s->u[3] = s_uvAnim[b][6]; s->v[3] = s_uvAnim[b][7];
    }
    if (!(s_effTick & 1u)) s->b0 = (uint8_t)(s->b0 + 1u);
  }
}

/* ---- factory phase ------------------------------------------------------- */

static void xcc_process_factories(RichFsm *fsm)
{
  int order[XCC_MAX_FACT];
  int i, j, n = 0;
  /* Player BP13 first (created last in session reverse-factory order;
   * delay 0, spawns + step 0 on the acceptance tick). */
  if (s_rootPend) {
    s_rootPend = 0u;
    if (!s_root.active) xcc_spawn_root(fsm);
    else s_recycleRoot++; /* acceptance already gated; defensive only */
  }
  for (i = 0; i < XCC_MAX_FACT; i++)
    if (s_fact[i].active) order[n++] = i;
  for (i = 0; i < n; i++)
    for (j = i + 1; j < n; j++)
      if (s_fact[order[j]].serial > s_fact[order[i]].serial) {
        int t = order[i]; order[i] = order[j]; order[j] = t;
      }
  for (i = 0; i < n; i++) {
    XccFact *f = &s_fact[order[i]];
    if (!f->active) continue;
    if (s_now < f->eligible) continue;      /* entity-created skip */
    if (f->delay > 0) {
      f->delay--;
      if (f->delay > 0) continue;
    }
    if (f->bp == RICH_CROSSC_BP_BEAMS) {
      xcc_spawn_beam(f->frozenWorldX);
    } else if (f->bp == RICH_CROSSC_BP_PARTICLES) {
      xcc_spawn_particles();
    }
    f->amountLeft--;
    if (f->amountLeft <= 0) f->active = 0u;
    else f->delay = f->cycle;
  }
}

/* ---- reset / public tick ------------------------------------------------- */

static void xcc_reset_internal(void)
{
  memset(&s_root, 0, sizeof(s_root));
  memset(s_beams, 0, sizeof(s_beams));
  memset(&s_parts, 0, sizeof(s_parts));
  memset(s_fact, 0, sizeof(s_fact));
  memset(s_colSrc, 0, sizeof(s_colSrc));
  memset(s_partQuadTile, 0xFF, sizeof(s_partQuadTile));
  memset(s_partSingleTile, 0xFF, sizeof(s_partSingleTile));
  memset(s_colSeg, 0, sizeof(s_colSeg));
  memset(s_colSegReady, 0, sizeof(s_colSegReady));
  memset(s_streamKind, 0, sizeof(s_streamKind));
  memset(s_streamKey0, 0, sizeof(s_streamKey0));
  memset(s_streamKey1, 0, sizeof(s_streamKey1));
  memset(s_streamHome, 0, sizeof(s_streamHome));
  s_streamCount = 0;
  s_staticReady = 0;
  /* Phase C: clear fx flags only; CGRAM is deliberately NOT touched
   * here (mode-exit restore is ScreenFxApply's job, rebound rule). */
  s_fxValid = 0;
  s_fxTicked = 0;
  s_fxOwner = 0;
  s_rng = 1u;
  s_now = 0;
  s_effTick = 0;
  s_nextSerial = 0;
  s_nextFactSerial = 0;
  s_viewX = 0; s_viewY = 0;
  s_playerScrX = 0; s_playerScrY = 0;
  s_rootPend = 0u;
  s_fadeStartNow = 0;
  s_fadeAlpha100 = 0;
  s_dropBeam = s_dropPart = s_dropFact = 0;
  s_recycleRoot = 0;
  s_entries = 0; s_dropped = 0; s_drawValid = 0; s_poolDead = 0;
  s_frontDone = 0; s_nbCache = 0; s_beamEmitted = 0;
  memset(s_palDone, 0, sizeof(s_palDone));
  s_ready = 1u;
}

static void xcc_ensure_init(void)
{
  if (!s_ready) xcc_reset_internal();
}

void RichCrossC_Reset(void)
{
  xcc_reset_internal();
}

void RichCrossC_OnAttempt(void)
{
  /* Deliberate no-op (see header): no pre-guard draw in tryCrash. */
  xcc_ensure_init();
}

int RichCrossC_Count(void)
{
  int i, n = 0;
  xcc_ensure_init();
  if (s_root.active) n++;
  for (i = 0; i < RICH_CROSSC_MAX_BEAMS; i++)
    if (s_beams[i].active) n++;
  if (s_parts.active) n++;
  return n;
}

int RichCrossC_BodyCopyActive(void)
{ return (s_root.active && (s_root.step == 2u || s_root.step == 3u)) ? 1 : 0; }

void RichCrossC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i;
  xcc_ensure_init();
  if (!fsm || !out) return;
  s_now++;
  s_effTick = tick ? tick : (uint32_t)fsm->tick;
  rich_step_camera(&s_viewX, &s_viewY);
  s_playerScrX = (int32_t)(out->x_q16 >> 16) - s_viewX;
  s_playerScrY = (int32_t)(out->y_q16 >> 16) - s_viewY;

  /* 1. Updates+hits of pre-existing entities (verify correction 2).
   *    invuln-- precedes each entity's own update (session19 generic
   *    loop, engine.js:5488); entities born this tick (born ==
   *    s_now, created in phases 2-3) are untouched.  Session19
   *    iterates projectiles in REVERSE spawn order, so: beams
   *    (newest), then particles, then the root.  The only RNG draws
   *    (particle activations) therefore precede this tick's
   *    factory-spawn SFX/draws as in session19. */
  for (i = RICH_CROSSC_MAX_BEAMS - 1; i >= 0; i--) {
    XccBeam *e = &s_beams[i];
    if (!e->active || e->born >= s_now) continue;
    if (e->invuln > 0) e->invuln--;
    xcc_update_beam(e);
    if (e->active) xcc_hit_beam(e);
  }
  if (s_parts.active && s_parts.born < s_now) xcc_update_particles();
  if (s_root.active && s_root.born < s_now) {
    int alive;
    if (s_root.invuln > 0) s_root.invuln--;
    alive = xcc_update_root(fsm);
    if (alive) xcc_hit_root();
  }

  /* Fade-hold diagnostic latch value (overlay itself deferred). */
  if (s_fadeStartNow != 0u) {
    uint32_t d = s_now - s_fadeStartNow;
    s_fadeAlpha100 = (d < 35u) ? s_fadeCentre100[d] : 0;
  }

  /* 2. Spawn acceptance (session player phase). */
  if ((unsigned)out->spawn_crash == RICH_CROSSC_CRASH_ID) {
    if (!s_root.active && !s_rootPend) {
      RichSfxPlay((uint16_t)RICH_CROSSC_SFX_VOICE); /* 0x701 */
      s_rootPend = 1u;
    }
    /* Duplicate while a root is live: ignored (verify #17); the
     * live root still guarantees the latch.  No voice, no RNG. */
  }

  /* 3. Factory pass (BP13 same tick; entity factories next tick+). */
  xcc_process_factories(fsm);
  s_fxTicked = 1u;   /* Phase C: consumed by next ScreenFxApply */
}

/* ---- VRAM layout --------------------------------------------------------- */

/* Cell index -> home slot, Agunea allocation order (rich_agunea_
 * draw.c / axe_pool_home): bank-0 cells 0..38 (rows 6..14 even cols,
 * skipping the 0xE0 line cell), then bank-1 cells 0..60.  HUD cells
 * 61..63 (slots 0x1EA..) are never produced.  Stream homes are taken
 * from this enumeration by stream index (idx < 64). */
static uint16_t xcc_pool_home(int idx)
{
  int seen = 0, c, b, row, col;
  if (idx >= 27 && idx <= 30 && RICH_SPARK_DISC_ACTIVE())
    return 0xFFFFu; /* eject sparkle disc reserve (bank-0 cells 27-30) */
  if (idx >= 31 && RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE())
    return 0xFFFFu; /* Bible strip reserve; idx>=39 are bank-1 (hidden anyway) */
  if (idx < 0 || idx >= 100) return 0xFFFFu;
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

/* Free-low probe budget (Stage 1, verify C6): RichOam_AllocLow is
 * scan-only (claims nothing), so this is the total low spend left
 * for this frame after HUD/blink/whip pre-claims. */
static int xcc_free_low(void)
{
  uint8_t p[64];
  return RichOam_AllocLow(p, 64);
}

static int xcc_tile_pix(const uint8_t *tile, int x, int y)
{
  int idx = 0, p;
  for (p = 0; p < 4; p++)
    idx |= (int)(((tile[(p >> 1) * 16 + y * 2 + (p & 1)] >> (7 - x)) & 1u) << p);
  return idx;
}

static void xcc_pack_pix(uint8_t out[128], int xx, int yy, int idx)
{
  int q, lx, ly, p;
  if (!idx) return;
  q = (yy >> 3) * 2 + (xx >> 3);      /* TL,TR,BL,BR quadrants */
  lx = xx & 7; ly = yy & 7;
  for (p = 0; p < 4; p++)
    out[q * 32 + (p >> 1) * 16 + ly * 2 + (p & 1)] |=
      (uint8_t)(((idx >> p) & 1) << (7 - lx));
}

/* Retained static decodes (split out of the old layout builder):
 * the 48x1 column ramp indices and the particle spark tile indices.
 * Beam/column tile payloads are streamed per frame instead (Stage 2). */
static void xcc_build_static(void)
{
  int g, b, t;
  if (s_staticReady) return;
  memset(s_colSrc, 0, sizeof(s_colSrc));
  memset(s_partQuadTile, 0xFF, sizeof(s_partQuadTile));
  memset(s_partSingleTile, 0xFF, sizeof(s_partSingleTile));
  /* Decode the 48x1 column ramp (frame 1, six 8x8 singles, row 0). */
  {
    const RichSubFrame *fr = &grand_cross_frames[1];
    for (g = 0; g < 6 && g < (int)fr->groupCount; g++) {
      uint16_t ti = fr->groups[g].tile[0];
      int x;
      if (ti == RICH_SUB_BLANK_TILE || ti >= 104u) continue;
      for (x = 0; x < 8; x++)
        s_colSrc[g * 8 + x] = (uint8_t)xcc_tile_pix(grand_cross_tiles[ti], x, 0);
    }
  }
  /* Particle sparks (cross_frames 13..18 = GC particle payloads). */
  for (b = 0; b < 3; b++) {
    const RichSubFrame *fr = &cross_frames[13 + b];
    if (fr->groups && fr->groupCount >= 1)
      for (t = 0; t < 4; t++) s_partQuadTile[b][t] = fr->groups[0].tile[t];
  }
  for (b = 3; b < 6; b++) {
    const RichSubFrame *fr = &cross_frames[13 + b];
    if (fr->groups && fr->groupCount >= 1)
      s_partSingleTile[b] = fr->groups[0].tile[0];
  }
  s_staticReady = 1;
}

/* Stream record alloc with dedupe by (kind, key0, key1).  Returns the
 * 16x16 home slot for this frame, or 0xFFFF when the 64-cell stream
 * pool is full (callers drop the cell and continue). */
static uint16_t xcc_stream_alloc(uint8_t kind, uint8_t key0, uint8_t key1)
{
  int i;
  uint16_t home;
  for (i = 0; i < s_streamCount; i++) {
    if (s_streamKind[i] == kind && s_streamKey0[i] == key0 &&
        s_streamKey1[i] == key1)
      return s_streamHome[i];
  }
  if (s_streamCount >= XCC_STREAM_CELLS) { s_dropped++; return 0xFFFFu; }
  home = xcc_pool_home(s_streamCount);
  if (home == 0xFFFFu) { s_dropped++; return 0xFFFFu; }
  s_streamKind[s_streamCount] = kind;
  s_streamKey0[s_streamCount] = key0;
  s_streamKey1[s_streamCount] = key1;
  s_streamHome[s_streamCount] = home;
  s_streamCount++;
  return home;
}

/* Additive-emulation column ramp (verify3 FINAL): native greys 41..197
 * (alpha 127, drawn "lighter" natively) re-expressed as opaque levels
 * over a mid background. idx15 = white core / wash / hairline. Levels
 * 14,15,16,17,18,19,20,21,22,23,24,26,27,29,31 (idx14 smoothed 28->29:
 * max step 17/255 at hold width, same as the native ramp). */
static const uint16_t s_colPalBright[16] = {
  0x0000,0x39CE,0x3DEF,0x4210,0x4631,0x4A52,0x4E73,0x5294,
  0x56B5,0x5AD6,0x5EF7,0x6318,0x6B5A,0x6F7B,0x77BD,0x7FFF,
};
/* Fallback if captures blow out in bright rooms: FINAL - 2 levels
 * (primW45 mean 175, edge 99, centre/wash 239). One-table swap. */
static const uint16_t s_colPalBrightDim[16] = {
  0x0000,0x318C,0x35AD,0x39CE,0x3DEF,0x4210,0x4631,0x4A52,
  0x4E73,0x5294,0x56B5,0x5AD6,0x6318,0x6739,0x6F7B,0x77BD,
};
/* Beam rows, k=1/8 toward white per channel: v + ((31-v)+4)/8;
 * idx0 stays transparent. Runtime-only lift: the baked indices were
 * nearest-assigned against grand_cross_pal[0]/[1]; if the generator is
 * ever re-run, fold this lift into PAL_ROWS_Q5/BANK_Q5 to match. */
static const uint16_t s_beamPalA[16] = { 0x0000,0x14A7,0x2D0B,0x39D2,
  0x35B1,0x3190,0x2D6F,0x10E9,0x110E,0x1131,0x1D95,0x11B8,0x1E5E,
  0x3ABF,0x579F,0x388E };
static const uint16_t s_beamPalB[16] = { 0x0000,0x2D0B,0x14A5,0x31B0,
  0x4277,0x571C,0x6B7C,0x294D,0x1CC9,0x1CED,0x2150,0x2592,0x3217,
  0x3E99,0x3DEF,0x56B5 };

/* ---- draw ---------------------------------------------------------------- */

static void xcc_pal_lazy(uint8_t pal)
{
  if (pal >= 8u || s_palDone[pal]) return;
  if (pal == RICH_CROSSC_PAL_BEAM_A)
    RichPal_Register(pal, s_beamPalA, 10u);          /* was grand_cross_pal[0] */
  else if (pal == RICH_CROSSC_PAL_BEAM_B)
    RichPal_Register(pal, s_beamPalB, 11u);          /* was grand_cross_pal[1] */
  else if (pal == RICH_CROSSC_PAL_PARTICLE)
    RichPal_Register(pal, grand_cross_pal[2], 12u);
  else if (pal == RICH_CROSSC_PAL_COLUMN)
    RichPal_Register(pal, s_colPalBright, 13u);      /* was grand_cross_pal[3] */
  else
    return;
  s_palDone[pal] = 1u;
}

/* Pool-aware emit (Stage 1 A.2). pool: 0 = low only, 1 = low then
 * high-ascending spill, 2 = high only (wash after its low cap).
 * Returns 1 emitted (low), 2 emitted (high), 0 culled/invalid,
 * -1 pool exhausted.  Low-only failure sets s_poolDead; high-spill
 * callers drop the cell and continue instead of aborting. */
static int xcc_emit16_pool(int sx, int sy, uint16_t home, uint8_t pal,
                           uint8_t flip, uint8_t is16, int pool)
{
  uint8_t slot;
  if (home == 0xFFFFu) { s_dropped++; return 0; }
  if (is16) {
    if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) return 0;
  } else {
    if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) return 0;
  }
  if (pool == XCC_POOL_LOW_ONLY || pool == XCC_POOL_LOW_HIGH) {
    if (RichOam_AllocLow(&slot, 1) >= 1) {
      xcc_pal_lazy(pal);
      RichOam_WriteEx(slot, sx, sy, home, pal,
                      (uint8_t)RICH_CROSSC_PRIO, flip, is16);
      s_entries++;
      return 1;
    }
    if (pool == XCC_POOL_LOW_ONLY) {
      s_dropped++; s_poolDead = 1; return -1;
    }
  }
  if (pool == XCC_POOL_LOW_HIGH || pool == XCC_POOL_HIGH_ONLY) {
    if (RichOam_AllocHighAsc(&slot, 1) >= 1) {
      xcc_pal_lazy(pal);
      RichOam_WriteEx(slot, sx, sy, home, pal,
                      (uint8_t)RICH_CROSSC_PRIO, flip, is16);
      s_entries++;
      return 2;
    }
  }
  s_dropped++;
  return -1;
}

/* Generate one gradient column segment tile (16x16, 128B) on demand.
 * src samples the decoded 48x1 ramp clamped to [0,47]; wash forces
 * level 15 solid; non-wash guards idx<1 to 1 (no transparent holes
 * at the ramp ends). */
/* seg = storage slot (masked last-row tiles use slot 16+col);
 * col = horizontal ramp column (gx derives from col, NOT seg);
 * clipH = emit only the top clipH tile rows (16 = full tile).
 * Invariant: within one Draw frame wash/primW/primH are fixed and
 * each slot maps to one (col, clipH), so s_colSegReady stays sound. */
static void xcc_colseg_ensure(int seg, int wash, int clipH, int col)
{
  int x, y, den;
  if (seg < 0 || seg >= XCC_MAX_COL_SEGS) return;
  if (s_colSegReady[seg]) return;
  if (clipH < 1) clipH = 1;
  if (clipH > 16) clipH = 16;
  memset(s_colSeg[seg], 0, 128);
  den = (int)s_root.primW - 1;
  if (den < 1) den = 1;
  for (y = 0; y < clipH; y++) {
    for (x = 0; x < 16; x++) {
      int gx = col * 16 + x;
      int src, idx;
      if (gx >= (int)s_root.primW) continue; /* beyond width: transparent idx 0 */
      src = ((int)s_root.primW == 1) ? 24 : (gx * 47) / den;
      if (src < 0) src = 0;
      if (src > 47) src = 47;
      idx = wash ? 15 : (int)s_colSrc[src];
      if (!wash && idx < 1) idx = 1;
      xcc_pack_pix(s_colSeg[seg], x, y, idx);
    }
  }
  s_colSegReady[seg] = 1u;
}

static int xcc_col_is_core(int col)
{
  int relLeft, centre;
  if (s_root.primW <= 48) return 1;
  centre = (int)(s_root.primW / 2);
  relLeft = col * 16;
  return (relLeft + 16 > centre - 24 && relLeft < centre + 24) ? 1 : 0;
}

/* Centre-out column draw. mode 0 = core (low only, cap coreCap),
 * 1 = extensions (low then high spill, high cap), 2 = wash
 * (centre-out all cols, low cap then high spill, total cap). */
static void xcc_draw_column(int mode, int coreCap)
{
  int cols, rows, order[XCC_MAX_COL_SEGS];
  int oi, col, row, emitted = 0, lowEmitted = 0, highEmitted = 0;
  int wash = (mode == 2) ? 1 : 0;
  if (!s_root.active || s_root.primW <= 0 || s_root.primH <= 0) return;
  cols = (int)((s_root.primW + 15) / 16);
  if (cols > XCC_MAX_COL_SEGS) cols = XCC_MAX_COL_SEGS;
  rows = (int)((s_root.primH + 15) / 16);
  {
    int c0 = cols / 2, n = 0, d;
    order[n++] = c0;
    for (d = 1; n < cols; d++) {
      if (c0 - d >= 0) order[n++] = c0 - d;
      if (n < cols && c0 + d < cols) order[n++] = c0 + d;
    }
  }
  for (oi = 0; oi < cols; oi++) {
    int isCore;
    col = order[oi];
    isCore = xcc_col_is_core(col);
    if (mode == 0 && !isCore) continue;
    if (mode == 1 && isCore) continue;
    for (row = 0; row < rows; row++) {
      int sx = (int)s_root.primLeft + col * 16;
      int sy = (int)s_root.primTop + row * 16;
      uint16_t home;
      int seg, key1, clipH, pool, r;
      if (mode == 0 && s_poolDead) return;
      if (mode == 0 && emitted >= coreCap) return;
      if (wash && emitted >= RICH_CROSSC_WASH_CAP) return;
      if (wash && lowEmitted >= RICH_CROSSC_WASH_LOW_CAP &&
          highEmitted >= RICH_CROSSC_WASH_HIGH_CAP) return;
      if (mode == 1 && highEmitted >= RICH_CROSSC_HIGH_SPILL_CAP) return;
      if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) continue;
      seg = col; key1 = 0; clipH = 16;
      if (row == rows - 1) {
        int rem = (int)s_root.primH - row * 16;
        if (rem > 0 && rem < 16 && cols <= 16 &&
            col + 16 < XCC_MAX_COL_SEGS) {
          seg = col + 16;      /* masked-tile slot 16..31 (cols<=16) */
          key1 = rem;          /* distinct stream key from full tile */
          clipH = rem;         /* keep top rem rows of the tile */
        }
      }
      home = xcc_stream_alloc((uint8_t)XCC_STREAM_COLSEG,
                              (uint8_t)seg, (uint8_t)key1);
      if (home == 0xFFFFu) continue;   /* stream full: drop cell */
      xcc_colseg_ensure(seg, wash, clipH, col);
      if (mode == 0) pool = XCC_POOL_LOW_ONLY;
      else if (mode == 1) pool = XCC_POOL_LOW_HIGH;
      else pool = (lowEmitted < RICH_CROSSC_WASH_LOW_CAP)
                  ? XCC_POOL_LOW_ONLY : XCC_POOL_HIGH_ONLY;
      r = xcc_emit16_pool(sx, sy, home, (uint8_t)RICH_CROSSC_PAL_COLUMN,
                          0u, 1u, pool);
      if (r < 0 && wash && pool == XCC_POOL_LOW_ONLY &&
          highEmitted < RICH_CROSSC_WASH_HIGH_CAP) {
        /* Low pool exhausted before the wash low cap: spill high. */
        r = xcc_emit16_pool(sx, sy, home, (uint8_t)RICH_CROSSC_PAL_COLUMN,
                            0u, 1u, XCC_POOL_HIGH_ONLY);
      }
      if (r > 0) {
        emitted++;
        if (r == 1) lowEmitted++;
        else highEmitted++;
      } else if (r < 0) {
        if (mode == 0) return;          /* low-only core: pool dead */
        /* high-spill callers drop per-cell and continue */
      }
    }
  }
}

/* One baked beam frame: cells stamped at the projected origin plus
 * the frame anchor and the per-cell col/row offset.  Places are in
 * generator centre-out order, so truncation keeps the beam centre. */
static void xcc_draw_beam_cells(const XccBeam *e, int pool, int *beamEmitted)
{
  const GcBeamFrame *fr;
  int i;
  if (e->frameIdx >= GC_BEAM_FRAME_COUNT) return;
  fr = &gc_beam_frames[e->frameIdx];
  if (!fr->places) return;
  for (i = 0; i < (int)fr->count; i++) {
    const GcBeamPlace *pl = &fr->places[i];
    int sx, sy, r;
    uint16_t home;
    uint8_t pal;
    if (pl->cell == GC_BEAM_BLANK_CELL ||
        pl->cell >= GC_BEAM_CELL_COUNT) continue;
    if (pool == XCC_POOL_LOW_ONLY && s_poolDead) return;
    if (*beamEmitted >= RICH_CROSSC_BEAM_CAP) return;
    sx = (int)(e->posXq >> 16) + e->hitOffX + (int)fr->anchorDx +
         (int)pl->col * 16;
    sy = (int)(e->posYq >> 16) + e->hitOffY + (int)fr->anchorDy +
         (int)pl->row * 16;
    if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) continue;
    home = xcc_stream_alloc((uint8_t)XCC_STREAM_BEAM,
                            (uint8_t)(pl->cell & 0xFFu),
                            (uint8_t)(pl->cell >> 8));
    if (home == 0xFFFFu) continue;     /* stream full: drop cell */
    pal = pl->pal ? (uint8_t)RICH_CROSSC_PAL_BEAM_B
                  : (uint8_t)RICH_CROSSC_PAL_BEAM_A;
    r = xcc_emit16_pool(sx, sy, home, pal, 0u, 1u, pool);
    if (r > 0) {
      (*beamEmitted)++;
    } else if (r < 0 && pool == XCC_POOL_LOW_ONLY) {
      return;                          /* front beam: pool dead */
    }
    /* high-spill callers drop per-cell and continue */
  }
}

static void xcc_draw_particles(void)
{
  int i, emitted = 0;
  if (!s_parts.active) return;
  for (i = 0; i < RICH_CROSSC_PART_SLOTS; i++) {
    const XccPartSlot *s = &s_parts.slots[i];
    int sx, sy, r;
    uint16_t home;
    if (!s->r0) continue;
    if (emitted >= RICH_CROSSC_PART_CAP) return;
    if (s->b0 < 3u) {
      sx = (int)s->g0 - 8; sy = (int)s->g1 - 8;
      if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) continue;
      home = xcc_stream_alloc((uint8_t)XCC_STREAM_PARTQ, s->b0, 0u);
      if (home == 0xFFFFu) continue;
      r = xcc_emit16_pool(sx, sy, home,
                          (uint8_t)RICH_CROSSC_PAL_PARTICLE, 0u, 1u,
                          XCC_POOL_LOW_HIGH);
    } else if (s->b0 < 6u) {
      sx = (int)s->g0 - 4; sy = (int)s->g1 - 4;
      if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) continue;
      home = xcc_stream_alloc((uint8_t)XCC_STREAM_PARTS, s->b0, 0u);
      if (home == 0xFFFFu) continue;
      r = xcc_emit16_pool(sx, sy, home,
                          (uint8_t)RICH_CROSSC_PAL_PARTICLE, 0u, 0u,
                          XCC_POOL_LOW_HIGH);
    } else {
      continue;
    }
    if (r > 0) emitted++;
    /* r < 0: high-spill caller drops per-cell and continues */
  }
}

static void xcc_draw_begin(void)
{
  int i, j;
  s_entries = 0;
  s_dropped = 0;
  s_drawValid = 0;
  s_poolDead = 0;
  s_streamCount = 0;
  s_beamEmitted = 0;
  s_nbCache = 0;
  memset(s_palDone, 0, sizeof(s_palDone));
  memset(s_colSegReady, 0, sizeof(s_colSegReady));
  if (RichCrossC_Count() <= 0) return;
  xcc_build_static();
  /* Live beams sorted by originZ ascending (front claims first). */
  for (i = 0; i < RICH_CROSSC_MAX_BEAMS; i++)
    if (s_beams[i].active && s_beams[i].projected)
      s_beamIdxCache[s_nbCache++] = i;
  for (i = 0; i < s_nbCache; i++)
    for (j = i + 1; j < s_nbCache; j++)
      if (s_beams[s_beamIdxCache[j]].originZ <
          s_beams[s_beamIdxCache[i]].originZ) {
        int t = s_beamIdxCache[i];
        s_beamIdxCache[i] = s_beamIdxCache[j];
        s_beamIdxCache[j] = t;
      }
}

void RichCrossC_DrawFront(void)
{
  xcc_ensure_init();
  if (s_frontDone) return;              /* one front phase per frame */
  s_frontDone = 1u;
  xcc_draw_begin();
  if (RichCrossC_Count() <= 0) return;
  /* Do NOT gate on RichAgDraw_LastEntries(): it still holds last
   * frame's value here. GC live => RichSub_Draw suppresses Agunea
   * this frame (rich_subweapon.c:617,629); mirror it so the upload
   * gate reads 0. RichSub_Draw resets the flag at entry (:610). */
  RichAgDraw_SetSuppressed(1);
  if (s_nbCache > 0)
    xcc_draw_beam_cells(&s_beams[s_beamIdxCache[0]],
                        XCC_POOL_LOW_ONLY, &s_beamEmitted);
}

void RichCrossC_Draw(void)
{
  int i, wash, coreCap;
  xcc_ensure_init();
  if (!s_frontDone) RichCrossC_DrawFront();   /* fallback: hook skipped */
  s_frontDone = 0u;                            /* consumed every path */
  if (RichCrossC_Count() <= 0) { s_drawValid = (s_entries > 0) ? 1 : 0; return; }
  s_poolDead = 0;   /* front abort must not masquerade as core abort */
  wash = (s_root.active && s_root.primW > 120) ? 1 : 0;
  if (wash) {
    xcc_draw_column(2, 0);             /* wash centre-out */
    for (i = 1; i < s_nbCache; i++)
      xcc_draw_beam_cells(&s_beams[s_beamIdxCache[i]],
                          XCC_POOL_HIGH_ONLY, &s_beamEmitted);
    xcc_draw_particles();
  } else {
    /* Recount AFTER front beam (and after blink/wash copy claims,
     * which ran between the phases): free lows actually remaining. */
    coreCap = xcc_free_low();
    if (coreCap > RICH_CROSSC_COL_CORE_CAP) coreCap = RICH_CROSSC_COL_CORE_CAP;
    if (coreCap < 0) coreCap = 0;
    xcc_draw_column(0, coreCap);       /* column core centre-out */
    for (i = 1; i < s_nbCache; i++)
      xcc_draw_beam_cells(&s_beams[s_beamIdxCache[i]],
                          XCC_POOL_HIGH_ONLY, &s_beamEmitted);
    xcc_draw_particles();
    xcc_draw_column(1, 0);             /* column extensions */
  }
  s_drawValid = (s_entries > 0) ? 1 : 0;
}

/* ---- Phase C: CGRAM wash + fade hold ------------------------------------- */

static int xcc_fx_centre(void)         /* 0..248, 0 = inactive */
{
  if (s_root.active && s_root.step == 4 && s_root.primW > 120) {
    int c = ((int)s_root.primW - 120) * 248 / 128;   /* 121->1 ... 248->248 */
    return c > 248 ? 248 : c;
  }
  if (s_fadeStartNow) {
    uint32_t d = s_now - s_fadeStartNow;
    if (d < 35u) return (int)(s_fadeCentre100[d] / 100);
    if (d < 45u) return (int)(150u * (45u - d) / 10u); /* tail: 150,135..15 */
  }
  return 0;
}

void RichCrossC_ScreenFxApply(void)
{
  int i, centre;
  uint8_t ticked, frozen;
  if (!g_ppu) return;
  if (s_fxOwner && s_fxOwner != g_ppu) { s_fxValid = 0; s_fxTicked = 0; }
  s_fxOwner = g_ppu;
  centre = xcc_fx_centre();
  ticked = s_fxTicked; s_fxTicked = 0;
  frozen = (flag_pause || misc_display_message) ? 1u : 0u;
  if (!s_fxValid) {
    if (centre == 0) return;
    memcpy(s_fxPristine, g_ppu->cgram, sizeof(s_fxPristine));
    memcpy(s_fxLastOut,  g_ppu->cgram, sizeof(s_fxLastOut));
    s_fxValid = 1;
  } else {
    /* Adopt anything vanilla rewrote since our last output before
     * any restore decision (rebound precedent). */
    for (i = 0; i < 256; i++)
      if (g_ppu->cgram[i] != s_fxLastOut[i]) s_fxPristine[i] = g_ppu->cgram[i];
  }
  if (centre == 0 || misc_game_mode != 20 || (!ticked && !frozen)) {
    /* Restore display to the adopted intended palette. Keep the
     * snapshot across transient gate-closes in mode 20; invalidate
     * only when the effect is over or the mode has been left. */
    memcpy(g_ppu->cgram, s_fxPristine, sizeof(s_fxPristine));
    memcpy(s_fxLastOut,  s_fxPristine, sizeof(s_fxLastOut));
    if (centre == 0 || misc_game_mode != 20) s_fxValid = 0;
    return;
  }
  /* Pause/message fall through with ticked==0: GC state is frozen,
   * so the same centre is re-applied -- a stable frozen lift.
   * Per channel: add = ((31-ch)*centre+127)/255 toward white. */
  for (i = 0; i < 256; i++) {
    uint16_t w = s_fxPristine[i];
    int r = (int)(w & 31u);
    int g = (int)((w >> 5) & 31u);
    int b = (int)((w >> 10) & 31u);
    r += ((31 - r) * centre + 127) / 255;
    g += ((31 - g) * centre + 127) / 255;
    b += ((31 - b) * centre + 127) / 255;
    if (r > 31) r = 31;
    if (g > 31) g = 31;
    if (b > 31) b = 31;
    g_ppu->cgram[i] = s_fxLastOut[i] =
      (uint16_t)((w & 0x8000u) | (uint16_t)r |
                 (uint16_t)(g << 5) | (uint16_t)(b << 10));
  }
}

/* ---- upload -------------------------------------------------------------- */

void RichCrossC_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u };
  int i, k;
  xcc_ensure_init();
  if (RichCrossC_Count() <= 0) return;   /* upload only while active */
  if (!s_drawValid) return;              /* gated/empty frame: no writes */
  if (RichAgDraw_LastEntries() > 0) { s_drawValid = 0; return; }
  if (s_streamCount == 0) { s_drawValid = 0; return; } /* reserve: no writes */
  xcc_build_static();
  for (i = 0; i < s_streamCount; i++) {
    uint16_t home = s_streamHome[i];
    uint8_t kind = s_streamKind[i];
    if (kind == (uint8_t)XCC_STREAM_BEAM) {
      uint16_t cell = (uint16_t)((uint16_t)s_streamKey0[i] |
                                 ((uint16_t)s_streamKey1[i] << 8));
      if (cell >= GC_BEAM_CELL_COUNT) continue;
      for (k = 0; k < 4; k++) {
        uint16_t slot = (uint16_t)(home + kOff[k]);
        if (slot < XCC_SLOT_LO || slot > XCC_SLOT_HI) continue;
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)),
                      gc_beam_subtiles[gc_beam_cellsub[cell][k]], 32);
      }
    } else if (kind == (uint8_t)XCC_STREAM_COLSEG) {
      int seg = (int)s_streamKey0[i];
      if (seg < 0 || seg >= XCC_MAX_COL_SEGS) continue;
      for (k = 0; k < 4; k++) {
        uint16_t slot = (uint16_t)(home + kOff[k]);
        if (slot < XCC_SLOT_LO || slot > XCC_SLOT_HI) continue;
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)),
                      &s_colSeg[seg][k * 32], 32);
      }
    } else if (kind == (uint8_t)XCC_STREAM_PARTQ) {
      int b = (int)s_streamKey0[i];
      if (b < 0 || b >= 3) continue;
      for (k = 0; k < 4; k++) {
        uint16_t ti = s_partQuadTile[b][k];
        uint16_t slot = (uint16_t)(home + kOff[k]);
        const uint8_t *src = RICH_SUB_ZERO_TILE;
        if (slot < XCC_SLOT_LO || slot > XCC_SLOT_HI) continue;
        if (ti != RICH_SUB_BLANK_TILE && ti < 44u) src = cross_tiles[ti];
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
      }
    } else if (kind == (uint8_t)XCC_STREAM_PARTS) {
      int b = (int)s_streamKey0[i];
      uint16_t ti;
      const uint8_t *src = RICH_SUB_ZERO_TILE;
      if (b < 3 || b >= 6) continue;
      if (home < XCC_SLOT_LO || home > XCC_SLOT_HI) continue;
      ti = s_partSingleTile[b];
      if (ti != RICH_SUB_BLANK_TILE && ti < 44u) src = cross_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(home << 4)), src, 32);
    }
  }
  s_drawValid = 0;
}

#endif /* RICHTER_PORT */
