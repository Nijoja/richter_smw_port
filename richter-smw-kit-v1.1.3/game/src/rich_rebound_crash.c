/* rich_rebound_crash.c - Rebound Stone Item Crash (crash id 25),
 * E48/E49/E50/E61.  See rich_rebound_crash.h for the integration
 * contract, tick order, pool-drop policy, RNG ownership and the
 * Agunea upload-arbitration requirement.
 *
 * Logic transcription (native C first, session19 engine.js agrees
 * except where noted):
 *   E48  319C4.c:286-323 == engine.js:8454-8490, switch transcribed
 *        literally including fallthroughs.  NB: on the case-1 -> case-3
 *        fallthrough the step FIELD is still 1, so the spawn block's
 *        step++ makes it 2 (first gap), giving THREE volleys queued at
 *        E48 ticks 19/30/41, embers at 29/40/51 and the step-7 latch at
 *        tick 67 (E50 step 0 at tick 68; C7 measured windows E48 f1-67 /
 *        E50 f69-102 corroborate this count).  research_w12_rebound.md
 *        section 2.4 / verify_w12_rebound.md traced only two volleys
 *        (latch at 56) by treating case labels as field values across
 *        that fallthrough; code wins over both summaries here.
 *   E49  319C4.c:11-179 == engine.js:8496-8602.  20 LINE_G2 prims,
 *        precise spawn FIX(40) vs drawn -0x1C preserved, fixed angles
 *        [0xF80,0x100,0x700,0x880], steer clamp +/-0x80 toward screen
 *        (128,0) at 16 px/tick, preciseY<0 head death, trail shift
 *        prim[4+i] <- prim[i] (i=0..15) after the heads.  RV ratan2
 *        (libgte diff table, engine.js:8032-8063) is ported verbatim
 *        below with int64 lookup maths (verify condition 7); rcos/rsin
 *        reuse the Agunea tables via rich_ag_rcos/rich_ag_rsin, which
 *        are the identical functions in both oracle modules.
 *        E61/BP69 anchor: NATIVE current head position (each head's
 *        precise hi at spawn time, 319C4.c:157-160), not session19's
 *        stale wrapper position (verify correction row 1).
 *   E50  319C4.c:182-284 == engine.js:8607-8682.  Radius +0x20/tick,
 *        handoff >0x120 sets the 0x80 half-extent (256x256) box at
 *        screen (128,128); geometry (x2/y2/x3/y3) is rewritten only
 *        while step<2, so the frozen radius after handoff is the last
 *        computed 0x120 -- the renderer reads the stored prims and
 *        never recomputes.  unk7C/unk7E clamps run every step incl. 0;
 *        a negative unk7E clamp advances step (3->4), which is what
 *        ends the tail.
 *   E61  2F8E8.c:943-960 == engine.js:8687-8702.  Prim-less, no SFX,
 *        no RNG; step1 timer>3 dead.  Damage (native params id 25:
 *        4x4 half-extents, nFI 32) is applied here as an invisible
 *        parcel; it is never drawn (C7 negative instruction).
 *   BP4  embers (FACTORY(BP_EMBERS,1) at 319C4.c:309): one entity-5
 *        child, consuming one in-core RNG draw at materialisation
 *        (verify row 5).  The child visual is deferred/log-only, as
 *        in the W4-era plan; its draw is the only RNG use in this
 *        module.  BP42 (2F8E8.c:234, bounce debris of the NORMAL
 *        stone) belongs to the normal-rebound module, not here.
 *
 * Hit tests (post-update, pre-existing entities only; session19
 * post-move semantics): the container pass runs regardless of the
 * per-entity invuln counter (verify row 7) and is implemented with
 * RichSub_HitBlock samples (E61 centre; E50 centre + inset corners).
 * A whole-256px tile sweep for E50 is deferred to integration; the
 * pass structure (containers first, invuln-independent) is the
 * contract.  The sprite pass (RichSub_DamageRect) runs only when
 * invuln==0 and sets invuln=32 on a hit, so E50 (remaining life < 32
 * after handoff) damages effectively once.
 *
 * Rendering (prim-only; rebound_frames[2] have 0 tiles):
 *   E49 LINE_G2 segments are rasterised as Agunea-style 16x16
 *   thin-line tiles (33 undirected angle bases + VFLIP, tiles centred
 *   along each segment at <=16 px Chebyshev spacing).  Grey levels
 *   are palette indices of the synthesised id-3 ramp (1..15,
 *   quantised from 0..255 prim greys by the research formula
 *   clamped1..15), so tiles are generated per (kind, base, level)
 *   into a per-frame dynamic pool of at most 64 homes; requests
 *   beyond 64 unique variants drop by first-use priority and are
 *   counted.  Tile bytes are cached nowhere: Upload regenerates and
 *   re-DMAs every recorded variant each mode-20 upload while live
 *   (verify row 13).  The E50 fan is NOT drawn with OAM: it is a
 *   per-frame saturating-additive CGRAM wash applied by
 *   RichReboundC_ScreenFxApply from the stored unk7C/unk7E greys and
 *   the frozen stored radius (native-additive; session19's opaque
 *   fill is its labelled placeholder, divergent by design).  The
 *   wash is a uniform approximation of the native radial gradient,
 *   coverage-scaled so the whole screen lifts uniformly.
 *   VRAM homes come from the shared weapon span, slots >= 0x52
 *   (RICH_SUB_HOME_FIRST), and no home member slot ever falls in the
 *   HUD span 0x1EA-0x1FF (home+17 < 0x1EA is enforced in the pool
 *   builder and re-checked at upload).  Homes overlap Agunea's:
 *   Upload/Draw here must REPLACE Agunea's for the frame whenever
 *   RichReboundC_Count()>0 (see header).
 */
#ifdef RICHTER_PORT
#include "rich_rebound_crash.h"

#include <string.h>

#include "rich_subweapon.h"   /* RichSub_DamageRect/HitBlock, home limits */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_oam_alloc.h"   /* RichOam_AllocLow/WriteEx, flips */
#include "rich_palette.h"     /* RichPal_Register */
#include "rich_agunea_game.h" /* rich_ag_rcos / rich_ag_rsin */
#include "richter_sfx.h"      /* RichSfxPlay */
#include "snes/snes.h"    /* Ppu.cgram[256] */
#include "variables.h"    /* misc_game_mode, flag_pause, misc_display_message */
#include "common_rtl.h"   /* extern Ppu *g_ppu */

/* SmwCopyToVram is common_rtl.c (declared in smw_rtl.h, as Agunea's
 * draw does not include the SMW mirror headers here either). */
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);
void rich_step_camera(int32_t *x, int32_t *y);

#define RB_Q16_ONE        65536
#define RB_SCREEN_CX      128
#define RB_SCREEN_CY_DMG  128
#define RB_PAL_ID         3u     /* grey ramp; see header conflict note */
#define RB_PAL_PRIO       13u
#define RB_OBJ_PRIO       3u
#define RB_MAX_OAM        64     /* low pool 0..63 */
#define RB_MAX_FACT       32
#define RB_MAX_REQ        64     /* dynamic tile-variant pool (homes) */
#define RB_LINE_BASES     33
#define RB_REQ_LINE       0u

#define RB_FLAG_UNK20000  0x00020000u
#define RB_FLAG_KEEP      0x04000000u /* KEEP_ALIVE_OFFCAMERA */
#define RB_FLAG_HAS_PRIMS 0x00800000u
#define RB_DRAW_HIDE      0x08u

#define RB_BP_E48         RICH_RB_BP56_E48
#define RB_BP_E49         RICH_RB_BP57_E49
#define RB_BP_E50         RICH_RB_BP58_E50
#define RB_BP_E61         RICH_RB_BP69_E61
#define RB_BP_EMBERS      RICH_RB_BP4_EMBERS

/* ---- state -------------------------------------------------------------- */

typedef struct RbPrim {
  int16_t x0, y0, x1, y1, x2, y2, x3, y3;
  uint8_t r0, g0, b0, r1, g1, b1, r2, g2, b2, r3, g3, b3;
  uint16_t priority, drawMode;
  uint16_t timer, delay;
  int32_t angle;                    /* E49 heads (0..0xFFF) */
  int32_t preciseX, preciseY;       /* E49 heads, screen Q16 */
  int32_t velocityX, velocityY;     /* E49 heads, Q16/tick */
  uint8_t hidden;
} RbPrim;

typedef struct RbCtrl {             /* E48 */
  uint8_t active;
  uint32_t serial, born, done;
  uint32_t flags;
  int32_t step, t;
  int32_t posX, posY;               /* screen Q16 */
} RbCtrl;

typedef struct RbShot {             /* E49 */
  uint8_t active;
  uint32_t serial, born, done;
  uint32_t flags;
  int32_t step;
  int32_t posX, posY;               /* screen Q16 (hi = last head precise hi) */
  int32_t unk90, unk8C, unk8E;
  int32_t lines[4];
  RbPrim prims[20];
} RbShot;

typedef struct RbExp {              /* E50 */
  uint8_t active;
  uint32_t serial, born, done;
  uint32_t flags;
  int32_t step;
  int32_t posX, posY;               /* screen Q16 */
  int32_t hitW, hitH;               /* half-extents, 0 until handoff */
  int32_t invuln;
  int32_t unk7C, unk7E, unk80, unk82, unk84, unk86;
  RbPrim prims[16];
} RbExp;

typedef struct RbPart {             /* E61 */
  uint8_t active;
  uint32_t serial, born, done;
  uint32_t flags;
  int32_t step, timer;
  int32_t invuln;
  int32_t posX, posY;               /* screen Q16 precise (native anchor) */
} RbPart;

typedef struct RbFact {             /* entity-created factory queue */
  uint8_t active, bp;
  int16_t param;
  uint32_t eligible, serial;
  int32_t sx, sy;                   /* screen Q16 */
} RbFact;

typedef struct RbReq {
  uint8_t kind, base, level;   /* base 0..32 for LINE */
  int8_t  clipLo, clipHi;      /* generated-tile dominant-axis interval */
  uint8_t domY;
  uint16_t home;
} RbReq;

static RbCtrl s_ctrl[RICH_RB_MAX_CTRL];
static RbShot s_shot[RICH_RB_MAX_SHOTS];
static RbExp  s_exp[RICH_RB_MAX_EXPLOSIONS];
static RbPart s_part[RICH_RB_MAX_PARTICLES];
static RbFact s_fact[RB_MAX_FACT];

static uint8_t  s_ready;
static uint32_t s_rng;              /* BIOS LCG, seed 1 (documented copy) */
static uint32_t s_tickLocal;        /* gameplay ticks since Reset */
static uint32_t s_tickParam;        /* last tick argument (diagnostic) */
static uint32_t s_nextSerial;
static uint32_t s_nextFactSerial;
static int32_t  s_viewX, s_viewY;
static int32_t  s_playerScrX, s_playerScrY; /* screen Q16 snapshot */

static int32_t  s_dropShot, s_dropExp, s_dropPart, s_dropFact;
static int32_t  s_recycleCtrl;      /* E48 recycle count (must stay 0) */

/* Draw/upload state. */
static uint16_t s_poolHome[RB_MAX_REQ];
static int      s_poolCount;
static RbReq    s_req[RB_MAX_REQ];
static int      s_reqCount;
static int      s_entries, s_dropped, s_palDone;

/* E50 full-screen wash state (ScreenFxApply). s_fxPristine is the
 * intended display CGRAM captured after RichFixPalette and
 * diff-refreshed every Apply; s_fxLastOut is what the wash last
 * wrote, so vanilla/pager/NMI rewrites (all absolute writes) are
 * adopted and can never compound. s_fxTicked is set at the end of
 * RichReboundC_Tick and consumed by the next Apply: exactly one
 * SmwDrawPpuFrame runs per logic frame in the host loop, so
 * consuming it there is safe (a hypothetical second draw would
 * merely restore display for that draw, snapshot retained). */
static uint16_t s_fxPristine[256];
static uint16_t s_fxLastOut[256];
static Ppu     *s_fxOwner;
static uint8_t  s_fxValid;
static uint8_t  s_fxTicked;

#define RB_FX_GAIN1000 1000 /* live-tune 850..1000; peak add5 23 at 1000 */
static const uint16_t kDiscFrac1000[10] = /* r = 0,32,...,288; pixel-centre
                                            coverage over 256x224 @ (128,0) */
  { 0, 28, 112, 253, 449, 628, 789, 943, 1000, 1000 };

static int rb_fx_add5_any(int *outAdd5)
{
  int i, best = 0, live = 0;
  for (i = 0; i < RICH_RB_MAX_EXPLOSIONS; i++) {
    const RbExp *e = &s_exp[i];
    int r, idx, c, e7, mean8, scaled8, add5;
    if (!e->active) continue;
    live++;
    r = (int)e->prims[0].x2 - RB_SCREEN_CX;   /* stored, frozen */
    if (r <= 0) continue;
    idx = (r + 16) / 32; if (idx > 9) idx = 9;
    c = e->unk7C; if (c < 0) c = 0; else if (c > 255) c = 255;
    e7 = e->unk7E; if (e7 < 0) e7 = 0; else if (e7 > 255) e7 = 255;
    mean8 = (c + e7) / 2;                     /* disc mean of radial law */
    scaled8 = (mean8 * (int)kDiscFrac1000[idx]) / 1000;
    scaled8 = (scaled8 * RB_FX_GAIN1000) / 1000;
    add5 = (scaled8 * 31 + 127) / 255;        /* 8-bit grey -> 5-bit add */
    if (add5 > best) best = add5;             /* max, never sum */
  }
  *outAdd5 = best;
  return live;
}

void RichReboundC_ScreenFxApply(void)
{
  int i, add5 = 0, live;
  uint8_t ticked, frozen;
  if (!g_ppu) return;
  if (s_fxOwner && s_fxOwner != g_ppu) { s_fxValid = 0; s_fxTicked = 0; }
  s_fxOwner = g_ppu;
  live = rb_fx_add5_any(&add5);
  ticked = s_fxTicked; s_fxTicked = 0;
  frozen = (flag_pause || misc_display_message) ? 1u : 0u;
  if (!s_fxValid) {
    if (!live || add5 == 0) return;
    memcpy(s_fxPristine, g_ppu->cgram, sizeof(s_fxPristine));
    memcpy(s_fxLastOut,  g_ppu->cgram, sizeof(s_fxLastOut));
    s_fxValid = 1;
  } else {
    /* Adopt anything vanilla rewrote since our last output
     * (pager rows, animated/indexed slices, full mirror copies,
     * mode-transition writes) before any restore decision. */
    for (i = 0; i < 256; i++)
      if (g_ppu->cgram[i] != s_fxLastOut[i]) s_fxPristine[i] = g_ppu->cgram[i];
  }
  if (!live || misc_game_mode != 20 || (!ticked && !frozen)) {
    /* Restore display to the adopted intended palette. Keep the
     * snapshot across transient gate-closes in mode 20 (death,
     * pipe, climb, locks): it keeps diff-refreshing above and the
     * wash resumes seamlessly. Invalidate only when the effect is
     * over or the mode has been left. */
    memcpy(g_ppu->cgram, s_fxPristine, sizeof(s_fxPristine));
    memcpy(s_fxLastOut,  s_fxPristine, sizeof(s_fxLastOut));
    if (!live || misc_game_mode != 20) s_fxValid = 0;
    return;
  }
  /* Pause/message fall through with ticked==0: E50 state is frozen,
   * so the same add5 is re-applied — a stable frozen wash. */
  for (i = 0; i < 256; i++) {
    uint16_t w = s_fxPristine[i], r, g, b;
    r = (uint16_t)(w & 31u); g = (uint16_t)((w >> 5) & 31u); b = (uint16_t)((w >> 10) & 31u);
    if ((r += (uint16_t)add5) > 31u) r = 31u;
    if ((g += (uint16_t)add5) > 31u) g = 31u;
    if ((b += (uint16_t)add5) > 31u) b = 31u;
    g_ppu->cgram[i] = s_fxLastOut[i] =
      (uint16_t)((w & 0x8000u) | r | (uint16_t)(g << 5) | (uint16_t)(b << 10));
  }
}

/* ---- small helpers ------------------------------------------------------ */

static int32_t rb_abs32(int32_t v) { return v < 0 ? -v : v; }

static int rb_div_round(int32_t num, int32_t den) /* den > 0 */
{
  return num >= 0 ? (int)((num + den/2) / den)
                  : -(int)((-num + den/2) / den);
}

static uint16_t rb_rng_next(void)
{
  /* engine.js createPsxRng (8021-8024): shared-stream copy owned by
   * this module; only BP4 materialisation (and nothing in
   * E48/E49/E50/E61 proper) draws it. */
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

/* RV ratan2 (engine.js:8032-8063, libgte ratan.c): 128-byte diff-bit
 * table expanded once; lookup uses int64 (precise inputs are Q16). */
static int32_t s_ratanTbl[1025];
static uint8_t s_ratanReady;
static const char s_ratanDiffHex[] =
  "6b5bdbdad6b6b6b6b5adad6d6d6d6b6b6b6b6b6b6d6dadadb5b6d65a6b6badb55a"
  "6badd55aabb55aad56abd56ad56ad5aa55ad6a55ab6a55d5aaaa56555555d5aaaa"
  "aa2a55555555a5aa2a5595aa5255aa54a54a954aa54aa5522a95522aa5944a2925a"
  "5949252524a4a4a4a52929294242549529224499224499224499244";

static int rb_hexval(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return 0;
}

static int32_t rb_ratan2(int32_t yIn, int32_t xIn)
{
  int flag0, flag1, ret;
  int64_t dx, dy, lookup;
  int i;
  if (!s_ratanReady) {
    s_ratanTbl[0] = 0;
    for (i = 0; i < 1024; i++) {
      int bytePos = (i >> 3) * 2;
      int byte = (rb_hexval(s_ratanDiffHex[bytePos]) << 4) |
                 rb_hexval(s_ratanDiffHex[bytePos + 1]);
      s_ratanTbl[i + 1] = s_ratanTbl[i] + ((byte >> (i & 7)) & 1);
    }
    s_ratanReady = 1;
  }
  flag0 = (xIn < 0);
  flag1 = (yIn < 0);
  dx = flag1 ? -(int64_t)yIn : (int64_t)yIn;
  dy = flag0 ? -(int64_t)xIn : (int64_t)xIn;
  if (dx == 0 && dy == 0) return 0;
  if (dx < dy) {
    lookup = (dx * 1024) / dy;
    ret = (int)s_ratanTbl[lookup];
  } else {
    lookup = (dy * 1024) / dx;
    ret = 0x400 - (int)s_ratanTbl[lookup];
  }
  if (flag0) ret = 0x800 - ret;
  if (flag1) ret = -ret;
  return ret;
}

/* ---- factory queue ------------------------------------------------------ */

static void rb_queue_factory(uint8_t bp, int16_t param, int32_t sx, int32_t sy)
{
  int i;
  for (i = 0; i < RB_MAX_FACT; i++) {
    if (!s_fact[i].active) {
      memset(&s_fact[i], 0, sizeof(s_fact[i]));
      s_fact[i].active = 1u;
      s_fact[i].bp = bp;
      s_fact[i].param = param;
      /* Entity-created factories skip the creation tick and first
       * decrement next tick; delay 0 then spawns on that tick. */
      s_fact[i].eligible = s_tickLocal + 1u;
      s_fact[i].serial = ++s_nextFactSerial;
      s_fact[i].sx = sx;
      s_fact[i].sy = sy;
      return;
    }
  }
  s_dropFact++;
}

/* ---- spawns / materialisation (step 0 runs on the spawn tick) ----------- */

static RbShot *rb_alloc_shot(void)
{
  int i;
  for (i = 0; i < RICH_RB_MAX_SHOTS; i++)
    if (!s_shot[i].active) return &s_shot[i];
  return 0;
}

static RbExp *rb_alloc_exp(void)
{
  int i;
  for (i = 0; i < RICH_RB_MAX_EXPLOSIONS; i++)
    if (!s_exp[i].active) return &s_exp[i];
  return 0;
}

static RbPart *rb_alloc_part(void)
{
  int i;
  for (i = 0; i < RICH_RB_MAX_PARTICLES; i++)
    if (!s_part[i].active) return &s_part[i];
  return 0;
}

static void rb_e50_bottom(RbExp *e);

static void rb_spawn_shot(void)
{
  static const int32_t kAngles[4] = { 0xF80, 0x100, 0x700, 0x880 };
  RbShot *e = rb_alloc_shot();
  RbPrim *p;
  int32_t px, py, brightness;
  int i;
  if (!e) { s_dropShot++; return; }   /* E49 drop is safe: no latch */
  memset(e, 0, sizeof(*e));           /* explicit slot zero-init */
  e->active = 1u;
  e->serial = ++s_nextSerial;
  e->born = s_tickLocal;
  e->done = s_tickLocal;
  e->flags = RB_FLAG_KEEP | RB_FLAG_HAS_PRIMS;
  px = s_playerScrX >> 16;
  py = s_playerScrY >> 16;
  for (i = 0; i < 4; i++) {
    p = &e->prims[i];
    p->preciseX = s_playerScrX;
    p->preciseY = s_playerScrY - (40 * RB_Q16_ONE); /* FIX(40) native */
    p->priority = 194u;
    p->drawMode = RB_DRAW_HIDE;
    p->hidden = 1u;
    p->x0 = p->x1 = (int16_t)px;
    p->y0 = p->y1 = (int16_t)(py - 0x1C);           /* drawn -28, preserved */
    p->r0 = p->g0 = p->b0 = 0x80u;
    p->r1 = p->g1 = p->b1 = 0x70u;
    p->angle = kAngles[i];
    p->delay = 1u;
  }
  e->lines[0] = 4; e->lines[1] = 8; e->lines[2] = 12; e->lines[3] = 16;
  brightness = 0x80;
  for (i = 4; i < 20; i++) {
    if ((i % 4) == 0) brightness -= 0x10;
    p = &e->prims[i];
    p->priority = 0xC2u;
    p->drawMode = RB_DRAW_HIDE;
    p->hidden = 1u;
    p->x0 = p->x1 = (int16_t)px;
    p->y0 = p->y1 = (int16_t)(py - 0x1C);
    p->r0 = p->g0 = p->b0 = (uint8_t)brightness;
    p->r1 = p->g1 = p->b1 = (uint8_t)(brightness - 0x10);
  }
  e->unk90 = 4;
  e->unk8C = 0;
  e->unk8E = 0;
  RichSfxPlay((uint16_t)RICH_RB_SFX_VOLLEY);
  e->step = 1;
}

static void rb_spawn_explosion(void)
{
  RbExp *e = rb_alloc_exp();
  int i;
  if (!e) { s_dropExp++; return; }    /* latch already fired; safe drop */
  memset(e, 0, sizeof(*e));
  e->active = 1u;
  e->serial = ++s_nextSerial;
  e->born = s_tickLocal;
  e->done = s_tickLocal;
  e->flags = RB_FLAG_KEEP | RB_FLAG_HAS_PRIMS;
  for (i = 0; i < 16; i++) {
    RbPrim *p = &e->prims[i];
    p->priority = 0xC2u;
    p->drawMode = 0x435u; /* DITHERING|TPAGE2|TPAGE|COLORS|TRANSP */
    p->x0 = p->x1 = RB_SCREEN_CX;
    p->y0 = p->y1 = 0;
    /* x2/y2/x3/y3: session19 zeroes (native uninitialised); the
     * step-0 bottom update below overwrites them this same tick. */
  }
  e->unk7C = 0x40;
  e->unk7E = 0;
  e->unk84 = 0;
  e->unk80 = 0x10;
  e->unk82 = 8;
  RichSfxPlay((uint16_t)RICH_RB_SFX_BANG);
  e->step = 1;
  rb_e50_bottom(e);                   /* bottom update runs incl. step 0 */
}

static void rb_spawn_particle(int32_t sx, int32_t sy)
{
  RbPart *e = rb_alloc_part();
  if (!e) { s_dropPart++; return; }   /* invisible parcel; safe drop */
  memset(e, 0, sizeof(*e));
  e->active = 1u;
  e->serial = ++s_nextSerial;
  e->born = s_tickLocal;
  e->done = s_tickLocal;
  e->flags = RB_FLAG_KEEP;
  e->posX = sx;   /* native per-head precise hi (Q16 precise stored) */
  e->posY = sy;
  e->step = 1;    /* step 0 done at materialisation */
  e->timer = 0;
  e->invuln = 0;
}

static void rb_materialize(const RbFact *f)
{
  switch (f->bp) {
    case RB_BP_E49: rb_spawn_shot(); break;
    case RB_BP_E50: rb_spawn_explosion(); break;
    case RB_BP_E61: rb_spawn_particle(f->sx, f->sy); break;
    case RB_BP_EMBERS:
      /* BP4 amount 1: consume the session19 generic-decoration draw
       * in-core at materialisation (verify row 5).  No visual entity
       * is spawned by this module (entity-5 debris deferred). */
      (void)rb_rng_next();
      break;
    default: break;
  }
}

static void rb_process_factories(void)
{
  /* Reverse creation order (session19 updateFactories). */
  for (;;) {
    int best = -1, i;
    uint32_t bestSerial = 0;
    RbFact copy;
    for (i = 0; i < RB_MAX_FACT; i++) {
      if (s_fact[i].active && s_fact[i].eligible <= s_tickLocal &&
          (best < 0 || s_fact[i].serial > bestSerial)) {
        best = i;
        bestSerial = s_fact[i].serial;
      }
    }
    if (best < 0) return;
    copy = s_fact[best];
    s_fact[best].active = 0u;
    rb_materialize(&copy);
  }
}

/* ---- per-kind updates --------------------------------------------------- */

static void rb_update_ctrl(RbCtrl *e, RichFsm *fsm)
{
  /* Literal transcription of 319C4.c:286-323 (see header note on the
   * three-volley count that falls out of the fallthroughs). */
  switch (e->step) {
    case 0:
      e->flags = RB_FLAG_UNK20000 | RB_FLAG_KEEP;
      e->step++;
      e->t = 0x14;
      /* fallthrough */
    case 1:
      if (--e->t) break;
      /* fallthrough (step 1 with t == 0) */
    case 3:
    case 5:
      rb_queue_factory((uint8_t)RB_BP_E49, 0, e->posX, e->posY);
      e->step++;
      /* fallthrough */
    case 2:
    case 4:
    case 6:
      e->t++;
      if (e->t > 10) {
        e->t = 0;
        e->posX = RB_SCREEN_CX * RB_Q16_ONE;  /* FIX(128) */
        e->posY = 0;
        rb_queue_factory((uint8_t)RB_BP_EMBERS, 1, e->posX, e->posY);
        e->step++;
      }
      break;
    case 7:
      e->t++;
      if (e->t > 15) {
        e->active = 0u;               /* DestroyEntity */
        if (fsm) rich_fsm_crash_latch(fsm);  /* g_Player.unk4E = 1 */
        rb_queue_factory((uint8_t)RB_BP_E50, 0, e->posX, e->posY);
      }
      break;
    default:
      break;
  }
}

static void rb_update_shot(RbShot *e)
{
  RbPrim *p;
  int i, startIdx;
  switch (e->step) {
    case 1: {
      e->unk8E = 1;
      switch (e->unk8C) {
        case 0: startIdx = 0; break;
        case 1: startIdx = (int)e->lines[0]; break;
        case 2: startIdx = (int)e->lines[1]; break;
        case 3: startIdx = (int)e->lines[2]; break;
        default: startIdx = (int)e->lines[3]; break;
      }
      for (i = 0; i < 4; i++) {
        e->prims[startIdx + i].drawMode =
          (uint16_t)(e->prims[startIdx + i].drawMode & (uint16_t)~RB_DRAW_HIDE);
        e->prims[startIdx + i].hidden = 0u;
      }
      e->unk8C++;
      if (e->unk8C > 4) e->step++;
      break;
    }
    case 2:
      if (e->unk90 == 0) e->step++;
      break;
    case 3:
      e->unk90++;
      if (e->unk90 > 4) { e->active = 0u; return; } /* dead: no steering */
      break;
    default:
      break; /* step 0 runs only at materialisation */
  }
  if (!e->unk8E) return;
  for (i = 0; i < 4; i++) {
    int32_t target, ang;
    p = &e->prims[i];
    if (!p->delay) continue;
    p->x1 = p->x0;
    p->y1 = p->y0;
    p->x0 = (int16_t)(p->preciseX >> 16);
    p->y0 = (int16_t)(p->preciseY >> 16);
    target = rb_ratan2(p->preciseY, (RB_SCREEN_CX * RB_Q16_ONE) - p->preciseX) & 0xFFF;
    ang = p->angle - target;
    if (rb_abs32(ang) > 0x800) ang += (ang < 0) ? 0x1000 : -0x1000;
    if (ang >= 0) ang = (ang > 0x80) ? 0x80 : ang;
    else ang = (ang < -0x80) ? -0x80 : ang;
    p->angle = (p->angle - ang) & 0xFFF;
    p->velocityX = rich_ag_rcos(p->angle) << 8;    /* 16 px/tick */
    p->velocityY = -(rich_ag_rsin(p->angle) << 8);
    p->preciseX += p->velocityX;
    p->preciseY += p->velocityY;
    /* Native: entity pos hi = this head's precise hi (lo preserved
     * by rvSetHi in session19).  BP69 anchor uses THIS head's current
     * precise position (verify row 1), queued below. */
    e->posX = (e->posX & 0xFFFF) | (p->preciseX & (int32_t)0xFFFF0000);
    e->posY = (e->posY & 0xFFFF) | (p->preciseY & (int32_t)0xFFFF0000);
    rb_queue_factory((uint8_t)RB_BP_E61, 0, p->preciseX, p->preciseY);
    if (p->preciseY < 0) {
      p->delay = 0u;
      p->drawMode = (uint16_t)(p->drawMode | RB_DRAW_HIDE);
      p->hidden = 1u;
      e->unk90--;
    }
  }
  /* Trail shift: prim[4+i] copies prim[i].x1/y1 (i = 0..15), running
   * even for hidden groups and after all heads died. */
  for (i = 0; i < 16; i++) {
    RbPrim *tp = &e->prims[e->lines[0] + i];
    RbPrim *sp = &e->prims[i];
    tp->x1 = tp->x0;
    tp->y1 = tp->y0;
    tp->x0 = sp->x1;
    tp->y0 = sp->y1;
  }
}

static void rb_e50_bottom(RbExp *e)
{
  int i;
  e->unk7C += e->unk80;
  if (e->unk7C > 0xFF) { e->unk7C = 0xFF; e->unk80 = 0; }
  else if (e->unk7C < 0) { e->unk7C = 0; e->unk80 = 0; }
  e->unk7E += e->unk82;
  if (e->unk7E > 0xFF) { e->unk7E = 0xFF; e->unk82 = 0; }
  else if (e->unk7E < 0) {
    e->unk7E = 0;
    e->unk82 = 0;
    e->step += 1;
  }
  for (i = 0; i < 16; i++) {
    RbPrim *p = &e->prims[i];
    p->b0 = p->b1 = (uint8_t)e->unk7C;
    p->r0 = p->r1 = p->g0 = p->g1 = (uint8_t)e->unk7C;
    p->b2 = p->b3 = (uint8_t)e->unk7E;
    p->r2 = p->r3 = p->g2 = p->g3 = (uint8_t)e->unk7E;
    if (e->step < 2) {
      p->x2 = (int16_t)(((rich_ag_rcos(i << 7) * e->unk84) >> 0xC) + RB_SCREEN_CX);
      p->x3 = (int16_t)(((rich_ag_rcos((i + 1) << 7) * e->unk84) >> 0xC) + RB_SCREEN_CX);
      p->y2 = (int16_t)((rich_ag_rsin(i << 7) * e->unk84) >> 0xC);
      p->y3 = (int16_t)((rich_ag_rsin((i + 1) << 7) * e->unk84) >> 0xC);
    }
  }
}

static void rb_update_exp(RbExp *e)
{
  switch (e->step) {
    case 1:
      e->unk84 += 0x20;
      if (e->unk84 > 0x120) {
        /* subweaponId 29 params set only here: attack 10, element
         * 0x20, hitboxState 2, nFI 32 (trace-level constants). */
        e->posX = RB_SCREEN_CX * RB_Q16_ONE;
        e->posY = RB_SCREEN_CY_DMG * RB_Q16_ONE;
        e->hitW = RICH_RB_E50_HALF;
        e->hitH = RICH_RB_E50_HALF;
        e->step++;
      }
      break;
    case 2:
      e->unk86++;
      if (e->unk86 == 5) e->unk80 = -0x18;
      else if (e->unk86 >= 0xF) {
        e->unk82 = -0x18;
        e->step++;
      }
      break;
    case 3:
      break;
    case 4:
      e->active = 0u;
      return;                         /* dead: no bottom update */
    default:
      break;                          /* step 0: materialisation only */
  }
  rb_e50_bottom(e);
}

/* ---- hit tests (post-update; containers ignore invuln) ------------------ */

static void rb_hit_exp(RbExp *e)
{
  int32_t cx, cy;
  if (!e->active || e->hitW <= 0 || e->hitH <= 0) return;
  cx = (e->posX >> 16) + s_viewX;
  cy = (e->posY >> 16) + s_viewY;
  /* Container pass, unconditional on invuln (samples; see header). */
  (void)RichSub_HitBlock((int16_t)cx, (int16_t)cy);
  (void)RichSub_HitBlock((int16_t)(cx - 120), (int16_t)(cy - 120));
  (void)RichSub_HitBlock((int16_t)(cx + 120), (int16_t)(cy - 120));
  (void)RichSub_HitBlock((int16_t)(cx - 120), (int16_t)(cy + 120));
  (void)RichSub_HitBlock((int16_t)(cx + 120), (int16_t)(cy + 120));
  if (e->invuln > 0) return;
  if (RichSub_DamageRectKind((int16_t)cx, (int16_t)cy,
                         (int16_t)e->hitW, (int16_t)e->hitH,
                         RICH_SUB_DMG_CRASH) > 0) {
    e->invuln = (int32_t)RICH_RB_NFI_E50; /* > remaining life: once */
  }
}

static void rb_hit_part(RbPart *e)
{
  int32_t cx, cy;
  if (!e->active) return;
  cx = (e->posX >> 16) + s_viewX;
  cy = (e->posY >> 16) + s_viewY;
  (void)RichSub_HitBlock((int16_t)cx, (int16_t)cy); /* containers first */
  if (e->invuln > 0) return;
  if (RichSub_DamageRectKind((int16_t)cx, (int16_t)cy,
                         (int16_t)RICH_RB_E61_HALF,
                         (int16_t)RICH_RB_E61_HALF,
                         RICH_SUB_DMG_CRASH) > 0) {
    e->invuln = (int32_t)RICH_RB_NFI_E61;
  }
}

/* ---- reset / init ------------------------------------------------------- */

static void rb_build_homes(void)
{
  int idx = 0, row, colCell, rowB;
  if (s_poolCount > 0) return;
  /* Bank-0 cells (rows 6..14 step 2), skipping the row-14 col-0 cell
   * Agunea uses for its shot-line singles. */
  for (rowB = 0; rowB < 5 && idx < RB_MAX_REQ; rowB++) {
    row = 6 + rowB * 2;
    for (colCell = 0; colCell < 8 && idx < RB_MAX_REQ; colCell++) {
      int home = row * 16 + colCell * 2;
      if (home == 0xE0) continue;
      if (home < (int)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u)) continue;
      if (home > (int)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u)) continue;
      s_poolHome[idx++] = (uint16_t)home;
    }
  }
  /* Bank-1 cells (rows 0..12 step 2).  A home is accepted only when
   * all four member slots stay below the HUD span 0x1EA..0x1FF. */
  for (rowB = 0; rowB < 7 && idx < RB_MAX_REQ; rowB++) {
    row = rowB * 2;
    for (colCell = 0; colCell < 8 && idx < RB_MAX_REQ; colCell++) {
      int home = 0x100 + row * 16 + colCell * 2;
      if (home + 17 >= 0x1EA) continue;
      if (home > (int)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u)) continue;
      s_poolHome[idx++] = (uint16_t)home;
    }
  }
  s_poolCount = idx;
}

static void rb_reset_internal(void)
{
  memset(s_ctrl, 0, sizeof(s_ctrl));
  memset(s_shot, 0, sizeof(s_shot));
  memset(s_exp, 0, sizeof(s_exp));
  memset(s_part, 0, sizeof(s_part));
  memset(s_fact, 0, sizeof(s_fact));
  memset(s_req, 0, sizeof(s_req));
  s_rng = 1u;
  s_tickLocal = 0;
  s_tickParam = 0;
  s_nextSerial = 0;
  s_nextFactSerial = 0;
  s_viewX = 0; s_viewY = 0;
  s_playerScrX = 0; s_playerScrY = 0;
  s_dropShot = s_dropExp = s_dropPart = s_dropFact = 0;
  s_recycleCtrl = 0;
  s_reqCount = 0;
  s_entries = 0; s_dropped = 0; s_palDone = 0;
  /* C2: clear FX snapshot flags only; CGRAM is deliberately NOT
   * touched here (the level-load palette copy already owns CGRAM;
   * mode-exit restore is ScreenFxApply's job). */
  s_fxValid = 0; s_fxTicked = 0; s_fxOwner = 0;
  s_poolCount = 0;
  rb_build_homes();
  (void)rb_ratan2(0, 0);              /* build the diff table now */
  s_ready = 1u;
}

static void rb_ensure_init(void)
{
  if (!s_ready) rb_reset_internal();
}

void RichReboundC_Reset(void)
{
  rb_reset_internal();
}

int RichReboundC_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_RB_MAX_CTRL; i++) if (s_ctrl[i].active) n++;
  for (i = 0; i < RICH_RB_MAX_SHOTS; i++) if (s_shot[i].active) n++;
  for (i = 0; i < RICH_RB_MAX_EXPLOSIONS; i++) if (s_exp[i].active) n++;
  for (i = 0; i < RICH_RB_MAX_PARTICLES; i++) if (s_part[i].active) n++;
  return n;
}

void RichReboundC_OnAttempt(void)
{
  /* Intentionally a no-op.  There is no pre-guard RNG draw in the
   * crash family (E48/E49/E50/E61 draw nothing), and the rebound
   * throw grunt is drawn on the SUCCESS event by the normal-stone
   * module (verify row 12), not here.  Integration may call this
   * from trySubweapon for symmetry with Agunea; it must not draw. */
}

/* ---- tick --------------------------------------------------------------- */

void RichReboundC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i;
  rb_ensure_init();
  if (!fsm || !out) return;
  s_tickParam = tick;
  s_tickLocal++;
  rich_step_camera(&s_viewX, &s_viewY);
  s_playerScrX = (int32_t)((int64_t)out->x_q16 - ((int64_t)s_viewX << 16));
  s_playerScrY = (int32_t)((int64_t)out->y_q16 - ((int64_t)s_viewY << 16));

  /* 1. invuln-- for pre-existing damage entities only (entities
   *    materialised later this tick are unaffected this tick). */
  for (i = 0; i < RICH_RB_MAX_EXPLOSIONS; i++)
    if (s_exp[i].active && s_exp[i].invuln > 0) s_exp[i].invuln--;
  for (i = 0; i < RICH_RB_MAX_PARTICLES; i++)
    if (s_part[i].active && s_part[i].invuln > 0) s_part[i].invuln--;

  /* 2. Updates of existing entities, reverse serial order, with the
   *    post-update hit test interleaved per entity.  Entities born
   *    this tick (born == s_tickLocal) never reach this loop: they
   *    are created in phases 3-4, after updates. */
  for (;;) {
    int kind = -1, idx = -1;
    uint32_t bestSerial = 0;
    for (i = 0; i < RICH_RB_MAX_CTRL; i++)
      if (s_ctrl[i].active && s_ctrl[i].born < s_tickLocal &&
          s_ctrl[i].done != s_tickLocal && s_ctrl[i].serial > bestSerial) {
        bestSerial = s_ctrl[i].serial; kind = 0; idx = i;
      }
    for (i = 0; i < RICH_RB_MAX_SHOTS; i++)
      if (s_shot[i].active && s_shot[i].born < s_tickLocal &&
          s_shot[i].done != s_tickLocal && s_shot[i].serial > bestSerial) {
        bestSerial = s_shot[i].serial; kind = 1; idx = i;
      }
    for (i = 0; i < RICH_RB_MAX_EXPLOSIONS; i++)
      if (s_exp[i].active && s_exp[i].born < s_tickLocal &&
          s_exp[i].done != s_tickLocal && s_exp[i].serial > bestSerial) {
        bestSerial = s_exp[i].serial; kind = 2; idx = i;
      }
    for (i = 0; i < RICH_RB_MAX_PARTICLES; i++)
      if (s_part[i].active && s_part[i].born < s_tickLocal &&
          s_part[i].done != s_tickLocal && s_part[i].serial > bestSerial) {
        bestSerial = s_part[i].serial; kind = 3; idx = i;
      }
    if (kind < 0) break;
    if (kind == 0) {
      s_ctrl[idx].done = s_tickLocal;
      rb_update_ctrl(&s_ctrl[idx], fsm);
    } else if (kind == 1) {
      s_shot[idx].done = s_tickLocal;
      rb_update_shot(&s_shot[idx]);
      /* E49 has no hitbox ever (width/height stay 0). */
    } else if (kind == 2) {
      s_exp[idx].done = s_tickLocal;
      rb_update_exp(&s_exp[idx]);
      rb_hit_exp(&s_exp[idx]);
    } else {
      s_part[idx].done = s_tickLocal;
      s_part[idx].timer++;
      if (s_part[idx].timer > 3) s_part[idx].active = 0u;
      rb_hit_part(&s_part[idx]);
    }
  }

  /* 3. Crash attempt (session19 order: updates -> attempts ->
   *    factories).  Yell + E48 step0/1 run on this same tick. */
  if (out->spawn_crash == RICH_RB_CRASH_ID) {
    RbCtrl *e = 0;
    RichSfxPlay((uint16_t)RICH_RB_SFX_YELL);
    for (i = 0; i < RICH_RB_MAX_CTRL; i++)
      if (!s_ctrl[i].active) { e = &s_ctrl[i]; break; }
    if (!e) {
      /* Never-drop guarantee: recycle the oldest controller only
       * after forcing its latch, so the crash lock can never
       * deadlock on a dropped E48.  Unreachable with 8 slots in
       * any traced scenario; counted for the trace. */
      int oldest = -1;
      uint32_t oldestSerial = 0xFFFFFFFFu;
      for (i = 0; i < RICH_RB_MAX_CTRL; i++)
        if (s_ctrl[i].active && s_ctrl[i].serial < oldestSerial) {
          oldestSerial = s_ctrl[i].serial; oldest = i;
        }
      if (oldest >= 0) {
        rich_fsm_crash_latch(fsm);
        s_recycleCtrl++;
        e = &s_ctrl[oldest];
      }
    }
    if (e) {
      memset(e, 0, sizeof(*e));
      e->active = 1u;
      e->serial = ++s_nextSerial;
      e->born = s_tickLocal;
      e->done = s_tickLocal;
      e->posX = s_playerScrX;
      e->posY = s_playerScrY;
      e->step = 0;
      rb_update_ctrl(e, fsm);  /* step0 -> step1 fallthrough, t 20->19 */
    }
  }

  /* 4. Factories queued by earlier ticks materialise now (reverse
   *    creation order); factories queued this tick wait until the
   *    next tick's phase 4 (eligible = creation+1). */
  rb_process_factories();
  s_fxTicked = 1u;
}

/* ---- rendering ---------------------------------------------------------- */

/* Grey ramp: index 0 transparent, 1..15 = grey5 levels 2,4,...,31
 * (rounded k*31/15), r=g=b, BGR555. */
#define RB_GREY(v) ((uint16_t)(((uint16_t)(v) << 10) | ((uint16_t)(v) << 5) | (uint16_t)(v)))
static const uint16_t s_greyPal[16] = {
  0x0000,
  RB_GREY(2), RB_GREY(4), RB_GREY(6), RB_GREY(8), RB_GREY(10),
  RB_GREY(12), RB_GREY(14), RB_GREY(17), RB_GREY(19), RB_GREY(21),
  RB_GREY(23), RB_GREY(25), RB_GREY(27), RB_GREY(29), RB_GREY(31)
};

static int rb_grey_level(int32_t grey)
{
  int idx;
  if (grey < 0) grey = 0;
  if (grey > 255) grey = 255;
  idx = 1 + (int)((grey * 14 + 127) / 255);
  if (idx < 1) idx = 1;
  if (idx > 15) idx = 15;
  return idx;
}

static uint16_t rb_request_home(uint8_t kind, uint8_t base, uint8_t level,
                                int clipLo, int clipHi, int domY)
{
  int i;
  for (i = 0; i < s_reqCount; i++)
    if (s_req[i].kind == kind && s_req[i].base == base && s_req[i].level == level &&
        s_req[i].clipLo == (int8_t)clipLo && s_req[i].clipHi == (int8_t)clipHi &&
        s_req[i].domY == (uint8_t)domY)
      return s_req[i].home;
  if (s_reqCount >= RB_MAX_REQ || s_reqCount >= s_poolCount) {
    s_dropped++;                      /* >64 unique variants: drop */
    return 0xFFFFu;
  }
  s_req[s_reqCount].kind = kind;
  s_req[s_reqCount].base = base;
  s_req[s_reqCount].level = level;
  s_req[s_reqCount].clipLo = (int8_t)clipLo;
  s_req[s_reqCount].clipHi = (int8_t)clipHi;
  s_req[s_reqCount].domY = (uint8_t)domY;
  s_req[s_reqCount].home = s_poolHome[s_reqCount];
  s_reqCount++;
  return s_req[s_reqCount - 1].home;
}

static void rb_emit16(int sx, int sy, uint16_t home, uint8_t flips)
{
  uint8_t slot;
  if (home == 0xFFFFu) { s_dropped++; return; }
  if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
      RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
      (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) { s_dropped++; return; }
  if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) return; /* culled */
  if (s_entries >= RB_MAX_OAM) { s_dropped++; return; }
  if (RichOam_AllocLow(&slot, 1) < 1) { s_dropped++; return; }
  /* Claim logical palette id 3 only on frames that actually emit
   * (Agunea flash-gating precedent); see header for the residual
   * ghost-stage tint overlap this accepts. */
  if (!s_palDone) {
    RichPal_Register((uint8_t)RB_PAL_ID, s_greyPal, (uint8_t)RB_PAL_PRIO);
    s_palDone = 1;
  }
  RichOam_WriteEx(slot, sx, sy, home, (uint8_t)RB_PAL_ID,
                  (uint8_t)RB_OBJ_PRIO, flips, 1u);
  s_entries++;
}

/* Segment preparation / round-robin emission (Agunea crash-bolt
 * geometry: tiles centred along the segment, Chebyshev <=16 px,
 * 33 undirected angle bases + VFLIP for negative slopes). */
typedef struct RbSeg {
  int32_t x0, y0, x1, y1, g0, g1, n, base;
  uint8_t flips;
} RbSeg;

static const int16_t s_boltCos[RB_LINE_BASES] = {
  4096,4091,4076,4052,4017,3973,3920,3857,
  3784,3703,3612,3513,3406,3290,3166,3035,2896,2751,2598,2440,2276,2106,1931,
  1751,1567,1380,1189,995,799,601,401,201,0
};
static const int16_t s_boltSin[RB_LINE_BASES] = {
  0,201,401,601,799,995,1189,1380,1567,1751,
  1931,2106,2276,2440,2598,2751,2896,3035,3166,3290,3406,3513,3612,3703,3784,
  3857,3920,3973,4017,4052,4076,4091,4096
};

/* Undirected-slope quantiser (0..90 deg in 2.8125 deg steps, 33 bases). */
static void rb_bolt_orientation(int dvx, int dvy, int *baseIdx, uint8_t *flips)
{
  static const int kTanBnd[16] = { 245, 738, 1233, 1735, 2246, 2767, 3304, 3857, 4433, 5034, 5665, 6332, 7043, 7804, 8626, 9521 }; /* x10000, tan((k+1/2)*2.8125deg) */
  int adx = dvx < 0 ? -dvx : dvx;
  int ady = dvy < 0 ? -dvy : dvy;
  int a = adx >= ady ? adx : ady;
  int b = adx >= ady ? ady : adx;
  int k = 0, i;
  if (a > 0) {
    int r = (b * 10000) / a;
    for (i = 0; i < 16; i++) if (r > kTanBnd[i]) k++;
  }
  *flips = 0u;
  if (adx >= ady) *baseIdx = k;
  else *baseIdx = 32 - k;
  if (dvx * dvy < 0) *flips = (uint8_t)RICH_OAM_FLIP_V;
}

static int rb_seg_add(RbSeg *list, int count, int maxCount,
                      int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                      int32_t g0, int32_t g1)
{
  int32_t dx = x1 - x0, dy = y1 - y0, mc, n;
  if (count >= maxCount) return count;
  if (rb_abs32(dx) + rb_abs32(dy) < 2) return count; /* speckle gate */
  mc = rb_abs32(dx) > rb_abs32(dy) ? rb_abs32(dx) : rb_abs32(dy);
  n = (mc + 15) / 16;
  if (n < 1) n = 1;
  if (n > 16) n = 16;
  list[count].x0 = x0; list[count].y0 = y0;
  list[count].x1 = x1; list[count].y1 = y1;
  list[count].g0 = g0; list[count].g1 = g1;
  list[count].n = n;
  rb_bolt_orientation((int)dx, (int)dy, (int *)&list[count].base,
                      &list[count].flips);
  return count + 1;
}

static void rb_seg_emit_tile(const RbSeg *s, int ord)
{
  int32_t dx = s->x1 - s->x0, dy = s->y1 - s->y0;
  int32_t px = s->x0 + rb_div_round(dx * (2 * ord + 1), 2 * (int)s->n);
  int32_t py = s->y0 + rb_div_round(dy * (2 * ord + 1), 2 * (int)s->n);
  int32_t grey = (s->g0 * (2 * ((int)s->n - ord) - 1) +
                  s->g1 * (2 * ord + 1)) / (2 * (int)s->n); /* unchanged */
  int domY = rb_abs32(dy) > rb_abs32(dx);
  int clipLo, clipHi;
  uint16_t home;
  /* C1: cull / entry-cap BEFORE requesting a home (mirrors rb_emit16). */
  if ((px - 8) < -16 || (px - 8) > 255 || (py - 8) < 0 || (py - 8) >= 224)
    return;                                   /* silent cull */
  if (s_entries >= RB_MAX_OAM) { s_dropped++; return; }
  clipLo = domY ? (s->y0 < s->y1 ? s->y0 - py : s->y1 - py)
                : (s->x0 < s->x1 ? s->x0 - px : s->x1 - px);
  clipHi = domY ? (s->y0 > s->y1 ? s->y0 - py : s->y1 - py)
                : (s->x0 > s->x1 ? s->x0 - px : s->x1 - px);
  if (clipLo < -8) clipLo = -8;
  if (clipHi > 7) clipHi = 7;
  if (domY && (s->flips & RICH_OAM_FLIP_V)) {
    int t = clipLo; clipLo = -1 - clipHi; clipHi = -1 - t;
  }
  if (clipLo > clipHi) /* unreachable guard (C2) */
    clipLo = clipHi = (domY && (s->flips & RICH_OAM_FLIP_V)) ? -1 : 0;
  home = rb_request_home((uint8_t)RB_REQ_LINE, (uint8_t)s->base,
                         (uint8_t)rb_grey_level(grey), clipLo, clipHi, domY);
  rb_emit16((int)px - 8, (int)py - 8, home, s->flips);
}

static void rb_draw_segs_rr(const RbSeg *list, int count)
{
  int ord, i, maxN = 0;
  for (i = 0; i < count; i++) if (list[i].n > maxN) maxN = (int)list[i].n;
  for (ord = 0; ord < maxN; ord++)
    for (i = 0; i < count; i++)
      if (ord < list[i].n) rb_seg_emit_tile(&list[i], ord);
}

void RichReboundC_Draw(void)
{
  RbSeg heads[RICH_RB_MAX_SHOTS * 4];
  RbSeg trails[RICH_RB_MAX_SHOTS * 16];
  int nh = 0, nt = 0, i, j;
  rb_ensure_init();
  s_entries = 0;
  s_dropped = 0;
  s_reqCount = 0;
  s_palDone = 0;
  if (RichReboundC_Count() <= 0) return;

  /* 1. E49 heads (round-robin), then trails (round-robin).
   *    E50 fan fill is the CGRAM wash in RichReboundC_ScreenFxApply
   *    — no OAM here. */
  for (i = 0; i < RICH_RB_MAX_SHOTS; i++) {
    const RbShot *e = &s_shot[i];
    if (!e->active) continue;
    for (j = 0; j < 4; j++) {
      const RbPrim *p = &e->prims[j];
      if (p->hidden) continue;
      nh = rb_seg_add(heads, nh, RICH_RB_MAX_SHOTS * 4,
                      p->x0, p->y0, p->x1, p->y1, p->r0, p->r1);
    }
    for (j = 4; j < 20; j++) {
      const RbPrim *p = &e->prims[j];
      if (p->hidden) continue;
      nt = rb_seg_add(trails, nt, RICH_RB_MAX_SHOTS * 16,
                      p->x0, p->y0, p->x1, p->y1, p->r0, p->r1);
    }
  }
  rb_draw_segs_rr(heads, nh);
  rb_draw_segs_rr(trails, nt);

  /* E48, E50 and E61 draw nothing here (E48/E61 have no prims;
   * E50 is the ScreenFxApply CGRAM wash). */
}

/* ---- upload ------------------------------------------------------------- */

static void rb_gen_tile_bytes(const RbReq *rq, int quad, uint8_t out[32])
{
  int c, r, plane;
  int ox = (quad & 1) * 8, oy = (quad >> 1) * 8; /* TL,TR,BL,BR */
  memset(out, 0, 32);
  for (r = 0; r < 8; r++) {
    for (c = 0; c < 8; c++) {
      int gx = ox + c, gy = oy + r, idx = 0;
      /* Thin line through the tile centre at the base angle:
       * pixel centre (doubled coords) within half a pixel of the
       * across-track axis, asymmetric tie-break (-0.5, +0.5] px so
       * axis-aligned bases light exactly one centre row/column. */
      int doff = rq->domY ? gy - 8 : gx - 8;
      if (doff < rq->clipLo || doff > rq->clipHi) continue;
      int64_t X = 2 * gx - 15, Y = 2 * gy - 15;
      int64_t P = -(int64_t)s_boltSin[rq->base] * X +
                  (int64_t)s_boltCos[rq->base] * Y;
      if (P > -4096 && P <= 4096) idx = rq->level;
      if (!idx) continue;
      for (plane = 0; plane < 4; plane++)
        out[(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
          (uint8_t)(((idx >> plane) & 1) << (7 - c));
    }
  }
}

void RichReboundC_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k;
  rb_ensure_init();
  if (RichReboundC_Count() <= 0) return;  /* upload only while active */
  if (s_reqCount <= 0) return;            /* windup: nothing recorded yet */
  for (i = 0; i < s_reqCount; i++) {
    uint16_t home = s_req[i].home;
    if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
        (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) continue;
    for (k = 0; k < 4; k++) {
      uint8_t tileBytes[32];
      uint16_t slot = (uint16_t)(home + kOff[k]);
      /* Defensive window check: slots >= 0x52 (RICH_SUB_HOME_FIRST)
       * and never the HUD span 0x1EA-0x1FF. */
      if (slot < (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u)) continue;
      if (slot >= 0x1EAu) continue;
      rb_gen_tile_bytes(&s_req[i], k, tileBytes);
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), tileBytes, 32);
    }
  }
}

#endif /* RICHTER_PORT */
