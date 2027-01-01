/* rich_agunea_draw.c - W4 Agunea rendering (OAM, palettes, VRAM upload).
 *
 * Consumes RichAgState from rich_agunea_game.c and the W3 art tables in
 * rich_subweapon_art.c (agunea_frames[31], agunea_tiles[100],
 * agunea_pal[3][16]).  Frozen interface: rich_agunea_draw.h.
 *
 * VRAM layout: one 2x2 cell (16x16 OAM home) per unique 16x16 group,
 * deduplicated by the group's 4 tile indices, in bank 0 rows 6..14 at
 * even columns 0,2,..,14 (slot = row*16 + col, 0x60..0xEE).  The pager
 * reads a 16x16 entry at slot home H from slots H, H+1, H+16, H+17, so
 * each group's tiles TL,TR,BL,BR are uploaded to 0x6000 + slot*0x10.
 * Frame 30 (agunea_flash) gets NO native homes: its 64x64 disc is
 * downscaled at upload into 5 staged discs (16 homes, see below).
 * Rotated hit/crash tiles (below) continue into the spare bank-0 cells
 * and then bank-1 cells (slots 0x100.., top-left rows <= 14 so the
 * +17 member stays in bank 1): with the 12 unique groups of frames
 * 1..29, crash homes take 18 spare bank-0 cells, hit homes take the
 * remaining 9 bank-0 cells plus bank-1 cells 0..44, and the flash
 * stages take bank-1 cells 45..60 (100 homes total; bank-1 cells
 * 61..63 are the HUD item icon's and are never allocated).
 * Home slots therefore stay inside the allowed RICH_SUB_HOME_FIRST..
 * RICH_SUB_HOME_LIMIT slot range (0x52..0x1FF) and never overlap.
 *
 * Draw order (OAM budget is the low pool 0..63 only; overflow drops
 * deterministically and never touches base entries):
 *   1. shots (line + head)          - the projectile itself
 *   2. crash circle (flash, strips) - the crash effect core
 *   3. hit bolts (kind 0)           - contact feedback on the target
 *   4. crash bolts (kind 1)         - decorative strips, fill remainder
 * Crash bolts would otherwise flood the budget (30 entries per bolt).
 *
 * Visual approximations (SNES sprites have no scaling / line prims):
 *   - The shot's PRIM_LINE_G2 is rasterised as a thin 1-px horizontal row
 *     (8x8 single-tile segments, two brightness steps) from ox to x; there
 *     is no projectile sprite/head, matching native's near-invisible shot.
 *   - The crash flash is a staged disc: the full 64x64 agunea_flash
 *     texture (transparent corners) minified at upload into centred
 *     W8/W12/W16/W32/W48 stages keyed to flashHalf, drawn with a
 *     per-frame faded blue-grey row (agunea_pal[2] x quad0 rgb) and
 *     skipped entirely at flashFade <= 0 (native additive black).
 *   - Circle quads are anchored at the mean of their 4 corners (the
 *     quad centre).  Hit-bolt quads keep that centre anchor but emit a
 *     direction-rotated copy of the native hitbolt art (see
 *     ag_draw_hit_bolts): the 12 px segment direction comes from the
 *     start/end edge midpoints, so successive rotated bands meet at
 *     the shared edge instead of floating as horizontal dashes.
 *     Crash-bolt segments are rasterised from their start-edge
 *     midpoint S to their end-edge midpoint E with rotated copies of
 *     the native crashstrip (pre-flash) / hitbolt (post-flash) art
 *     (see ag_draw_crash_bolts): tiles are centred along S->E at most
 *     16 px apart (Chebyshev) and each tile's streak runs along the
 *     segment direction through its centre, so the first tile covers
 *     S, the last covers E (the junction shared with the neighbouring
 *     segment) and consecutive streaks meet at the shared tile edge.
 *     Crash bolts add the player-delta offset.
 */
#ifdef RICHTER_PORT
#include "rich_agunea_draw.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rich_subweapon_art.h"
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h" /* RICH_SUB_HOME_FIRST / RICH_SUB_HOME_LIMIT */

/* SmwCopyToVram(uint16, const uint8*, int) is defined in common_rtl.c
 * (declared in smw_rtl.h); declare the uint16_t/uint8_t-identical
 * prototype here to keep this TU free of the SMW mirror headers. */
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

/* Logical palette ids (RichFixPalette assigns free CGRAM rows). */
#define AG_PAL_BLUE  4u  /* RICH_AG_CLUT_BLUE  -> s_agPalBlue (below), prio 10 */
#define AG_PAL_WHITE 5u  /* RICH_AG_CLUT_WHITE -> agunea_pal[1], prio 11 */
#define AG_PAL_FLASH 6u  /* RICH_AG_CLUT_FLASH -> s_flashPal (faded agunea_pal[2] row), prio 12 */
#define AG_PRIO      3u  /* SNES OBJ priority: above background */

#define AG_MAX_ENTRIES   64   /* low OAM pool 0..63 */
#define AG_F_BLANK_TILE  RICH_SUB_BLANK_TILE

/* Registered BLUE row (logical id 4): word-identical to the generated
 * agunea_pal[0] except indices 5/6, which the generated yellow ramp
 * (0x2F5F = R31 G26 B11, 0x57DF = R31 G30 B21) rendered the shot line
 * yellow.  No bolt tile uses indices 1..7 (hitbolt tiles 0..22 and
 * crashstrip tiles 23..42 use only indices 8..15), so crash/hit/circle
 * colours are unchanged.  Indices 5/6 instead carry the native
 * PRIM_LINE_G2 purple gradient (engine.js:1572 line = [0x60,0,0x80];
 * :1794 rr = (line[0]*t)>>3, bb = (line[2]*t)>>3, G = 0): dim (index 5)
 * is the t = 0.5 step (R6 G0 B8 = 0x2006), bright (index 6) the fresh
 * head t = 1 (R12 G0 B16 = 0x400C), BGR555 = B<<10 | G<<5 | R.  The
 * per-tick -4 fade (engine.js:1618) stays unmodelled, as before. */
static const uint16_t s_agPalBlue[16] = {
  0x0000, 0x015B, 0x019C, 0x121D, 0x169E, 0x2006, 0x400C, 0x7FFF,
  0x6900, 0x6D40, 0x7180, 0x7604, 0x7A85, 0x7F4B, 0x7FD5, 0x7FFF
};

/* 8x8 single-tile raster of the native PRIM_LINE_G2 gradient: 1-pixel row
 * at tile row 3, 8 pixels wide, palette indices 5 (dim, origin side) and
 * 6 (bright, head side) of the registered blue row s_agPalBlue.
 * SNES 4bpp planar layout: rows
 * 0..7 in planes 0/1 then planes 2/3.  Row 3: plane0 byte6, plane1 byte7,
 * plane2 byte22, plane3 byte23. */
#define AG_LINE_HOME_DIM    0xE0u
#define AG_LINE_HOME_BRIGHT 0xE1u
static const uint8_t s_agLineDim[32] = {
  0,0, 0,0, 0,0, 0xFF,0x00, 0,0, 0,0, 0,0, 0,0,
  0,0, 0,0, 0,0, 0xFF,0x00, 0,0, 0,0, 0,0, 0,0
};
static const uint8_t s_agLineBright[32] = {
  0,0, 0,0, 0,0, 0x00,0xFF, 0,0, 0,0, 0,0, 0,0,
  0,0, 0,0, 0,0, 0xFF,0x00, 0,0, 0,0, 0,0, 0,0
};

/* Rotated lightning tiles: nine direction-quantised copies (undirected
 * slopes of 0, 11.25, ..., 90 degrees; the other slopes are OAM VFLIP
 * mirrors, see ag_bolt_orientation) of the actual generated hitbolt /
 * crashstrip art, made at upload time by nearest-neighbour rotation of
 * the decoded 16x16 source image about the tile centre.  Base angle 0
 * reproduces the source image pixel-for-pixel.  Palette indices are
 * preserved per pixel (hitbolt 8..15, crashstrip 8/9, transparent 0),
 * so the blue/white rows render exactly as the unrotated stamps did.
 * Homes are allocated by ag_build_layout (see the layout budget there);
 * tile bytes are generated only at upload time, like the old bars. */
#define AG_BOLT_BASE_COUNT 9
#define AG_HIT_VARIANT_COUNT 6   /* agunea_hitbolt_0..5 (frames 2..7) */
#define AG_CRASH_CELL_COUNT 2    /* agunea_crashstrip_0 halves (frame 8) */
static const int16_t s_agBoltCos[AG_BOLT_BASE_COUNT] = {
  4096, 4017, 3784, 3406, 2896, 2276, 1567, 799, 0
};
static const int16_t s_agBoltSin[AG_BOLT_BASE_COUNT] = {
  0, 799, 1567, 2276, 2896, 3406, 3784, 4017, 4096
};

/* Decoded 16x16 source images (palette indices, row-major [y][x]).
 * Hit sources are the displayed art: the hitbolt frames carry VFLIP,
 * which the old ag_draw_group applied as an OAM flip, so the flip is
 * baked in here and base angle 0 matches the previously approved
 * horizontal stamp exactly.  Crash sources are the unflipped
 * crashstrip_0 left/right halves: in the generated tiles every column
 * of a half is crossed by the streak, and both edge columns carry it
 * at the centre rows 7..8, so rotated copies still enter/exit each
 * tile through the along-track edge centres (see ag_draw_crash_bolts). */
static uint8_t s_hitSrc[AG_HIT_VARIANT_COUNT][16][16];
static uint8_t s_crashSrc[AG_CRASH_CELL_COUNT][16][16];
static int s_srcReady;

/* Decoded 64x64 agunea_flash index image (frame 30, page-10 disc art)
 * and its upload-time downscaled stages: the full texture minified to
 * width W inside a CxC canvas of 16x16 groups (W8/W12 sit centred in
 * 16px canvases; W16/W32/W48 fill theirs).  1+1+1+4+9 = 16 homes. */
static uint8_t s_flashSrc[64][64];
#define AG_FLASH_STAGE_COUNT 5
static const uint8_t s_flashStageW[AG_FLASH_STAGE_COUNT] =
  { 8u, 12u, 16u, 32u, 48u };
static const uint8_t s_flashStageCanvas[AG_FLASH_STAGE_COUNT] =
  { 16u, 16u, 16u, 32u, 48u };
static const uint8_t s_flashStageHomes[AG_FLASH_STAGE_COUNT] =
  { 1u, 1u, 1u, 4u, 9u };

/* Source pixel index for an along/across coordinate t (trig scaled by
 * 4096, doubled pixel-centre coords: 1 px = 8192 units): pixel s
 * covers t/8192 in [s-8, s-7), so s = floor(t/8192 + 8). */
static int ag_src_index(int64_t t)
{
  int64_t n = t + 65536;
  return (int)(n >= 0 ? (n / 8192) : -(((-n) + 8191) / 8192));
}

static void ag_decode_src16(const RichSubGroup *grp,
                            uint8_t dst[16][16], int srcVflip)
{
  int q, r, c, plane, y;
  uint8_t tmp[16];

  for (q = 0; q < 4; q++) {
    uint16_t ti = grp->tile[q];
    const uint8_t *tile = (ti != RICH_SUB_BLANK_TILE && ti < 100u)
                            ? agunea_tiles[ti]
                            : RICH_SUB_ZERO_TILE;
    int ox = (q & 1) * 8, oy = (q >> 1) * 8; /* TL,TR,BL,BR */
    for (r = 0; r < 8; r++) {
      for (c = 0; c < 8; c++) {
        int idx = 0;
        for (plane = 0; plane < 4; plane++)
          idx |= (int)(((tile[(plane >> 1) * 16 + r * 2 + (plane & 1)] >>
                         (7 - c)) & 1u) << plane);
        dst[oy + r][ox + c] = (uint8_t)idx;
      }
    }
  }
  if (srcVflip) {
    for (y = 0; y < 8; y++) {
      memcpy(tmp, dst[y], 16);
      memcpy(dst[y], dst[15 - y], 16);
      memcpy(dst[15 - y], tmp, 16);
    }
  }
}

static void ag_build_sources(void)
{
  int v, cell;

  if (s_srcReady) return;
  for (v = 0; v < AG_HIT_VARIANT_COUNT; v++) {
    const RichSubFrame *fr = &agunea_frames[2 + v];
    const RichSubGroup *grp;
    if (!fr->groups || fr->groupCount < 1) continue;
    grp = &fr->groups[0];
    ag_decode_src16(grp, s_hitSrc[v],
                    ((fr->flags | grp->flags) & RICH_SUB_F_VFLIP) != 0);
  }
  {
    const RichSubFrame *fr = &agunea_frames[8]; /* agunea_crashstrip_0 */
    if (fr->groups) {
      for (cell = 0; cell < AG_CRASH_CELL_COUNT; cell++) {
        const RichSubGroup *grp;
        if (cell >= (int)fr->groupCount) continue;
        grp = &fr->groups[cell];
        ag_decode_src16(grp, s_crashSrc[cell],
                        ((fr->flags | grp->flags) & RICH_SUB_F_VFLIP) != 0);
      }
    }
  }
  {
    /* agunea_flash (frame 30): 16 groups row-major over the 64x64
     * texture at offsets -32..+16, no flip flags; decoded per group
     * into its 16x16 quadrant of s_flashSrc. */
    const RichSubFrame *fr = &agunea_frames[30];
    if (fr->groups) {
      int g, x, y;
      for (g = 0; g < 16 && g < (int)fr->groupCount; g++) {
        const RichSubGroup *grp = &fr->groups[g];
        uint8_t tmp[16][16];
        int gx = (int)grp->x + 32, gy = (int)grp->y + 32;
        if (gx < 0 || gy < 0 || gx > 48 || gy > 48) continue;
        ag_decode_src16(grp, tmp,
                        ((fr->flags | grp->flags) & RICH_SUB_F_VFLIP) != 0);
        for (y = 0; y < 16; y++)
          for (x = 0; x < 16; x++)
            s_flashSrc[gy + y][gx + x] = tmp[y][x];
      }
    }
  }
  s_srcReady = 1;
}

/* One 8x8 quadrant of the baseIdx-rotated copy of src (16x16 indices).
 * Inverse mapping: each destination pixel centre (doubled coords
 * X,Y in -15..15) is rotated back by the base angle (T along track,
 * P across, trig scaled by 4096) and sampled nearest-neighbour
 * (ag_src_index); samples outside the source square stay transparent.
 * Base 0 and base 8 (90 degrees) are exact pixel permutations. */
static void ag_rot_tile_bytes(const uint8_t src[16][16], int baseIdx,
                              int quad, uint8_t out[32])
{
  int c, r, plane;
  int cosA = s_agBoltCos[baseIdx], sinA = s_agBoltSin[baseIdx];
  int ox = (quad & 1) * 8, oy = (quad >> 1) * 8; /* TL,TR,BL,BR */

  memset(out, 0, 32);
  for (r = 0; r < 8; r++) {
    for (c = 0; c < 8; c++) {
      int64_t X = 2 * (ox + c) - 15;
      int64_t Y = 2 * (oy + r) - 15;
      int64_t T = (int64_t)cosA * X + (int64_t)sinA * Y;
      int64_t P = -(int64_t)sinA * X + (int64_t)cosA * Y;
      int sx = ag_src_index(T);
      int sy = ag_src_index(P);
      int idx;
      if (sx < 0 || sx > 15 || sy < 0 || sy > 15) continue;
      idx = src[sy][sx];
      if (!idx) continue;
      for (plane = 0; plane < 4; plane++)
        out[(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
          (uint8_t)(((idx >> plane) & 1) << (7 - c));
    }
  }
}

/* One 8x8 quadrant of one 16x16 group of a scaled flash-disc stage.
 * Destination canvas pixel (group gx,gy; quad ox,oy; pixel c,r) maps
 * to the W-wide disc area centred in the canvas (offset (C-W)/2;
 * outside W stays transparent), sampled floor-nearest from the 64x64
 * source.  4bpp encoding identical to ag_rot_tile_bytes. */
static void ag_flash_tile_bytes(int stage, int group, int quad,
                                uint8_t out[32])
{
  int canvas, w, off, n, gx, gy, ox, oy, c, r, plane;

  memset(out, 0, 32);
  if (stage < 0 || stage >= AG_FLASH_STAGE_COUNT) return;
  canvas = (int)s_flashStageCanvas[stage];
  w = (int)s_flashStageW[stage];
  n = canvas >> 4;
  if (group < 0 || group >= n * n) return;
  if (quad < 0 || quad > 3) return;
  gx = group % n;
  gy = group / n;
  ox = (quad & 1) * 8;
  oy = (quad >> 1) * 8;
  off = (canvas - w) >> 1;
  for (r = 0; r < 8; r++) {
    for (c = 0; c < 8; c++) {
      int dx = gx * 16 + ox + c - off;
      int dy = gy * 16 + oy + r - off;
      int idx;
      if (dx < 0 || dx >= w || dy < 0 || dy >= w) continue;
      idx = (int)s_flashSrc[(dy * 64) / w][(dx * 64) / w];
      if (!idx) continue;
      for (plane = 0; plane < 4; plane++)
        out[(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
          (uint8_t)(((idx >> plane) & 1) << (7 - c));
    }
  }
}

/* ---- static layout cache ------------------------------------------------ */

static uint16_t s_home[31][16];        /* per (frame,group) VRAM slot home */
static uint16_t s_uniqTile[128][4];    /* unique groups by tile quad */
static uint16_t s_uniqHome[128];
static int      s_uniqCount;
static uint16_t s_crashHome[AG_CRASH_CELL_COUNT][AG_BOLT_BASE_COUNT];
static uint16_t s_hitHome[AG_HIT_VARIANT_COUNT][AG_BOLT_BASE_COUNT];
static uint16_t s_flashHome[AG_FLASH_STAGE_COUNT][9]; /* [stage][group] */
static int      s_layoutReady;
static int      s_upGroups;            /* 16x16 homes uploaded (uniq + rotated + flash stages) */
static int      s_homeMin, s_homeMax;  /* slot range of the layout */

/* ---- per-frame diagnostics ---------------------------------------------- */

static int s_entries;                  /* entries written this frame */
static int s_dropped;                  /* wanted entries dropped (budget) */
static int s_palMask;                  /* bitmask of registered logical ids */
static uint16_t s_flashPal[16];        /* per-frame faded flash row (logical id 6) */
static int s_flashPalDone;             /* logical id 6 registered this frame */
static int s_suppressed;               /* host arbitration: skip this frame */

/* ---- RICHTER_AG_PROBE: ag_probe.csv ------------------------------------- */

static FILE   *s_probe;
static uint8_t s_probeTried, s_probeOn;

/* ---- layout builder ----------------------------------------------------- */

/* Next free 2x2 cell home: bank-0 cells (rows 6..14, skipping the
 * row-14 col-0 line-single cell) first, then bank-1 cells (rows
 * 0..14 step 2).  A bank-1 home keeps its +1/+16/+17 members in
 * bank 1, and the pager/OAM page bit already handle homes >= 0x100.
 * Bank-1 cells 61..63 are reserved for the HUD item icon (slots
 * 0x1EA..0x1FF, richter_draw.c) and are never allocated here. */
static uint16_t ag_next_home(int *cell, int *bcell,
                             uint16_t slotLo, uint16_t slotHi)
{
  while (*cell < 40) {
    int row = 6 + ((*cell) / 8) * 2;
    int col = ((*cell) % 8) * 2;
    uint16_t home = (uint16_t)(row * 16 + col);
    (*cell)++;
    if (home == (uint16_t)AG_LINE_HOME_DIM) continue;
    if (home < slotLo || home > slotHi) continue;
    return home;
  }
  while (*bcell < 61) { /* cells 61..63: HUD item icon, never allocated */
    int row = ((*bcell) / 8) * 2;
    int col = ((*bcell) % 8) * 2;
    uint16_t home = (uint16_t)(0x100u + (uint16_t)(row * 16 + col));
    (*bcell)++;
    if (home < slotLo || home > slotHi) continue;
    return home;
  }
  return 0xFFFFu;
}

static void ag_build_layout(void)
{
  int f, g, k, cell;
  uint16_t slotLo, slotHi;
  int homeMin, homeMax;

  if (s_layoutReady) return;

  slotLo = (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u);  /* 0x52 */
  slotHi = (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u);  /* 0x1FF */

  memset(s_home, 0xFF, sizeof(s_home));
  s_uniqCount = 0;
  cell = 0;
  homeMin = 0xFFFF;
  homeMax = 0;

  for (f = 1; f < 31; f++) {
    const RichSubFrame *fr = &agunea_frames[f];
    int ng = (int)fr->groupCount;
    if (!fr->groups) continue;
    if (f == 30) continue; /* agunea_flash: staged scaled discs below, not native homes */
    if (ng > 16) ng = 16;
    for (g = 0; g < ng; g++) {
      const RichSubGroup *grp = &fr->groups[g];
      uint16_t home = 0xFFFFu;
      int found = -1;
      if (grp->flags & RICH_SUB_F_BLANK) continue;
      if (grp->w != 16 || grp->h != 16) continue;
      if (grp->tile[0] == AG_F_BLANK_TILE && grp->tile[1] == AG_F_BLANK_TILE &&
          grp->tile[2] == AG_F_BLANK_TILE && grp->tile[3] == AG_F_BLANK_TILE)
        continue;
      for (k = 0; k < s_uniqCount; k++) {
        if (s_uniqTile[k][0] == grp->tile[0] &&
            s_uniqTile[k][1] == grp->tile[1] &&
            s_uniqTile[k][2] == grp->tile[2] &&
            s_uniqTile[k][3] == grp->tile[3]) {
          found = k;
          break;
        }
      }
      if (found >= 0) {
        home = s_uniqHome[found];
      } else {
        int row, col;
        if (s_uniqCount >= 128) continue;
        /* Cell rows step by 2 tile rows (6,8,10,12,14): a 2x2 cell at
         * row r occupies slots r and r+1, so the next cell row must
         * start at r+2 or the bottom tiles would be overwritten. */
        row = 6 + (cell / 8) * 2;
        if (row > 14) continue;              /* 5 cell rows x 8 cols */
        col = (cell % 8) * 2;
        home = (uint16_t)(row * 16 + col);
        cell++;
        if (home < slotLo || home > slotHi) continue;
        s_uniqTile[s_uniqCount][0] = grp->tile[0];
        s_uniqTile[s_uniqCount][1] = grp->tile[1];
        s_uniqTile[s_uniqCount][2] = grp->tile[2];
        s_uniqTile[s_uniqCount][3] = grp->tile[3];
        s_uniqHome[s_uniqCount] = home;
        s_uniqCount++;
      }
      s_home[f][g] = home;
      if ((int)home < homeMin) homeMin = (int)home;
      if ((int)home > homeMax) homeMax = (int)home;
    }
  }

  /* Rotated lightning homes + flash-stage homes: continue the frozen
   * cell allocation (12 unique groups of frames 1..29 end at bank-0
   * cell 11; frame 30 is skipped above) into the remaining free 2x2
   * cells, skipping the row-14 col-0 cell whose members (slots
   * 0xE0/0xE1) hold the shot-line singles.  Budget with the frozen
   * art: bank 0 offers 40 cells - 12 groups - 1 skipped = 27 spare
   * homes, bank 1 offers 61 usable cells (64 - 3 HUD cells 61..63,
   * guarded in ag_next_home); crash needs 2 cells x 9 angles = 18
   * homes, hit needs 6 variants x 9 angles = 54 homes and the flash
   * stages need 16 homes, i.e. 88 <= 88 spare cells.  Crash takes
   * bank-0 cells 12..29 first, hit takes the remaining bank-0 cells
   * plus bank-1 cells 0..44, then the flash stages take bank-1
   * cells 45..60 (last home slot 0x1E8, last member slot 0x1F9);
   * total 12 + 88 = 100 homes, HUD cells 61..63 untouched.
   * The 9 retired smooth-bar homes are reused by this allocation.
   * Five crashstrip variants x 9 angles (45 homes) cannot also fit
   * alongside the 54 hit homes, so crash rotates only the two
   * crashstrip_0 halves and alternates them along a segment (both
   * enter/exit at the centre rows; see ag_draw_crash_bolts). */
  {
    int bcell = 0, ci, bi, si, gi, assigned = 0;
    memset(s_crashHome, 0xFF, sizeof(s_crashHome));
    memset(s_hitHome, 0xFF, sizeof(s_hitHome));
    memset(s_flashHome, 0xFF, sizeof(s_flashHome));
    for (ci = 0; ci < AG_CRASH_CELL_COUNT; ci++) {
      for (bi = 0; bi < AG_BOLT_BASE_COUNT; bi++) {
        uint16_t home = ag_next_home(&cell, &bcell, slotLo, slotHi);
        s_crashHome[ci][bi] = home;
        if (home == 0xFFFFu) continue;
        assigned++;
        if ((int)home < homeMin) homeMin = (int)home;
        if ((int)home > homeMax) homeMax = (int)home;
      }
    }
    for (ci = 0; ci < AG_HIT_VARIANT_COUNT; ci++) {
      for (bi = 0; bi < AG_BOLT_BASE_COUNT; bi++) {
        uint16_t home = ag_next_home(&cell, &bcell, slotLo, slotHi);
        s_hitHome[ci][bi] = home;
        if (home == 0xFFFFu) continue;
        assigned++;
        if ((int)home < homeMin) homeMin = (int)home;
        if ((int)home > homeMax) homeMax = (int)home;
      }
    }
    /* Crash-flash disc stages (see ag_flash_tile_bytes): 16 homes
     * after the hit homes, i.e. bank-1 cells 45..60. */
    for (si = 0; si < AG_FLASH_STAGE_COUNT; si++) {
      for (gi = 0; gi < (int)s_flashStageHomes[si]; gi++) {
        uint16_t home = ag_next_home(&cell, &bcell, slotLo, slotHi);
        s_flashHome[si][gi] = home;
        if (home == 0xFFFFu) continue;
        assigned++;
        if ((int)home < homeMin) homeMin = (int)home;
        if ((int)home > homeMax) homeMax = (int)home;
      }
    }
    s_upGroups = s_uniqCount + assigned;
  }
  s_homeMin = (s_uniqCount > 0) ? homeMin : 0;
  s_homeMax = (s_uniqCount > 0) ? homeMax : 0;
  s_layoutReady = 1;
}

/* ---- public reset / upload ---------------------------------------------- */

void RichAgDraw_Reset(void)
{
  int i;
  for (i = 0; i < 31; i++) memset(s_home[i], 0xFF, sizeof(s_home[i]));
  memset(s_crashHome, 0xFF, sizeof(s_crashHome));
  memset(s_hitHome, 0xFF, sizeof(s_hitHome));
  memset(s_flashHome, 0xFF, sizeof(s_flashHome));
  memcpy(s_flashPal, agunea_pal[2], sizeof(s_flashPal));
  s_srcReady = 0;
  s_uniqCount = 0;
  s_layoutReady = 0;
  s_upGroups = 0;
  s_homeMin = 0;
  s_homeMax = 0;
  s_entries = 0;
  s_dropped = 0;
  s_palMask = 0;
  s_flashPalDone = 0;
  s_suppressed = 0;
  if (s_probe) {
    fclose(s_probe);
    s_probe = 0;
  }
  s_probeTried = 0;
  s_probeOn = 0;
}

void RichAgDraw_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR slots */
  int i, k;

  ag_build_layout();
  for (i = 0; i < s_uniqCount; i++) {
    uint16_t home = s_uniqHome[i];
    for (k = 0; k < 4; k++) {
      uint16_t ti = s_uniqTile[i][k];
      const uint8_t *src = RICH_SUB_ZERO_TILE;
      uint16_t slot = (uint16_t)(home + kOff[k]);
      if (ti != AG_F_BLANK_TILE && ti < 100u)
        src = agunea_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
    }
  }
  /* Free single-tile slots above the group cells (row 14, col 0/1; the
   * unique layout uses 12 groups ending at row 8, and the rotated/
   * stage allocation skips this cell); the pager fetches 8x8 singles
   * directly from these homes. */
  SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(AG_LINE_HOME_DIM << 4)),
                s_agLineDim, 32);
  SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(AG_LINE_HOME_BRIGHT << 4)),
                s_agLineBright, 32);
  /* Rotated native lightning tiles (generated from the decoded
   * hitbolt/crashstrip sources, see ag_rot_tile_bytes). */
  ag_build_sources();
  for (i = 0; i < AG_CRASH_CELL_COUNT; i++) {
    int bi;
    for (bi = 0; bi < AG_BOLT_BASE_COUNT; bi++) {
      uint16_t home = s_crashHome[i][bi];
      if (home == 0xFFFFu) continue;
      if (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home)) continue;
      for (k = 0; k < 4; k++) {
        uint8_t tileBytes[32];
        ag_rot_tile_bytes(s_crashSrc[i], bi, k, tileBytes);
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)((home + kOff[k]) << 4)),
                      tileBytes, 32);
      }
    }
  }
  for (i = 0; i < AG_HIT_VARIANT_COUNT; i++) {
    int bi;
    for (bi = 0; bi < AG_BOLT_BASE_COUNT; bi++) {
      uint16_t home = s_hitHome[i][bi];
      if (home == 0xFFFFu) continue;
      if (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home)) continue;
      for (k = 0; k < 4; k++) {
        uint8_t tileBytes[32];
        ag_rot_tile_bytes(s_hitSrc[i], bi, k, tileBytes);
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)((home + kOff[k]) << 4)),
                      tileBytes, 32);
      }
    }
  }
  /* Scaled flash-disc stages (generated from the decoded 64x64
   * agunea_flash source, see ag_flash_tile_bytes; s_flashSrc was
   * filled by ag_build_sources above). */
  {
    int stage, group;
    for (stage = 0; stage < AG_FLASH_STAGE_COUNT; stage++) {
      int ngroups = (int)s_flashStageHomes[stage];
      for (group = 0; group < ngroups; group++) {
        uint16_t home = s_flashHome[stage][group];
        if (home == 0xFFFFu) continue;
        for (k = 0; k < 4; k++) {
          uint8_t tileBytes[32];
          ag_flash_tile_bytes(stage, group, k, tileBytes);
          SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)((home + kOff[k]) << 4)),
                        tileBytes, 32);
        }
      }
    }
  }
}

/* ---- diagnostics -------------------------------------------------------- */

void RichAgDraw_SetSuppressed(int on) { s_suppressed = on ? 1 : 0; }

int RichAgDraw_LastEntries(void) { return s_entries; }
int RichAgDraw_LastDropped(void) { return s_dropped; }
int RichAgDraw_LastPaletteMask(void) { return s_palMask; }

/* ---- emit helpers ------------------------------------------------------- */

/* Per-frame flash palette row (logical id 6, prio 12): session19's
 * texel modulation min(31, texel_ch * rgb_ch >> 7) per BGR555 channel
 * of agunea_pal[2], with rgb from quad 0 (game tail: r=g=fade*127/100,
 * b=fade*255/100).  Index 0 stays 0 (transparent).  Exact formula at
 * every fade: at low fades the rim indices quantise to black words
 * but stay opaque (non-zero tile indices) -- no hide threshold beyond
 * the flashFade<=0 skip in ag_draw_circles.  Callers build this only
 * while !s_flashPalDone so the first circle emitted this frame wins:
 * RichPal_Register stores a pointer to s_flashPal, so rebuilding for
 * a second circle would retroactively recolour the first. */
static void ag_flash_pal_build(const RichAgQuad *q0)
{
  int i;
  s_flashPal[0] = 0u;
  for (i = 1; i < 16; i++) {
    uint16_t word = agunea_pal[2][i];
    int ch[3];
    int k;
    ch[0] = (int)(word & 0x1Fu);
    ch[1] = (int)((word >> 5) & 0x1Fu);
    ch[2] = (int)((word >> 10) & 0x1Fu);
    for (k = 0; k < 3; k++) {
      int v = (ch[k] * (int)q0->rgb[k]) >> 7;
      ch[k] = v > 31 ? 31 : v;
    }
    s_flashPal[i] = (uint16_t)(ch[0] | (ch[1] << 5) | (ch[2] << 10));
  }
}

/* One 16x16 entry at screen (sx,sy).  Clearly offscreen sprites are
 * culled silently (not counted as dropped); budget failures are. */
static void ag_emit(int sx, int sy, uint16_t home, uint8_t pal, uint8_t flips)
{
  uint8_t slot;
  if (home == 0xFFFFu) {
    s_dropped++;
    return;
  }
  if (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home)) { s_dropped++; return; }
  if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) return;
  if (s_entries >= AG_MAX_ENTRIES) {
    s_dropped++;
    return;
  }
  if (RichOam_AllocLow(&slot, 1) < 1) {
    s_dropped++;
    return;
  }
  /* Logical id 6 is shared with the ghost fade stage; only claim it (and
   * override its default ghost palette source) on frames that actually
   * draw a flash entry, so normal frames leave ghosts untouched.  The
   * row is s_flashPal, built by the flash draw path from this frame's
   * first circle before its first emit (see ag_flash_pal_build). */
  if (pal == AG_PAL_FLASH && !s_flashPalDone) {
    RichPal_Register((uint8_t)AG_PAL_FLASH, s_flashPal, 12u);
    s_flashPalDone = 1;
    s_palMask |= (1 << AG_PAL_FLASH);
  }
  RichOam_WriteEx(slot, sx, sy, home, pal, AG_PRIO, flips, 1u);
  s_entries++;
}

/* One 8x8 entry (normal-shot line raster); same budget/culling rules. */
static void ag_emit8(int sx, int sy, uint16_t home, uint8_t pal, uint8_t flips)
{
  uint8_t slot;
  if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) return;
  if (s_entries >= AG_MAX_ENTRIES) {
    s_dropped++;
    return;
  }
  if (RichOam_AllocLow(&slot, 1) < 1) {
    s_dropped++;
    return;
  }
  RichOam_WriteEx(slot, sx, sy, home, pal, AG_PRIO, flips, 0u);
  s_entries++;
}

/* Draw one frame group at a pivot anchor (screen coords).  Frame and
 * group HFLIP/VFLIP flags mirror the group offset about the pivot and
 * set the OAM flip bits; extraFlips is ORed in for callers that need
 * an additional mirror. */
static void ag_draw_group(int frameIdx, int groupIdx,
                          int anchorX, int anchorY,
                          uint8_t logicalPal, uint8_t extraFlips)
{
  const RichSubFrame *fr;
  const RichSubGroup *grp;
  uint8_t fl, both;
  int gx, gy;

  if (frameIdx < 0 || frameIdx >= 31) return;
  fr = &agunea_frames[frameIdx];
  if (!fr->groups || groupIdx < 0 || groupIdx >= (int)fr->groupCount) return;
  if (groupIdx >= 16) return;
  grp = &fr->groups[groupIdx];
  if (grp->flags & RICH_SUB_F_BLANK) return;
  if (grp->tile[0] == AG_F_BLANK_TILE && grp->tile[1] == AG_F_BLANK_TILE &&
      grp->tile[2] == AG_F_BLANK_TILE && grp->tile[3] == AG_F_BLANK_TILE)
    return;

  gx = grp->x;
  gy = grp->y;
  fl = extraFlips;
  both = (uint8_t)(fr->flags | grp->flags);
  if (both & RICH_SUB_F_HFLIP) {
    gx = -(int)grp->x - (int)grp->w;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_H);
  }
  if (both & RICH_SUB_F_VFLIP) {
    gy = -(int)grp->y - (int)grp->h;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_V);
  }
  ag_emit(anchorX + gx, anchorY + gy, s_home[frameIdx][groupIdx],
          logicalPal, fl);
}

/* ---- quad helpers ------------------------------------------------------- */

static uint8_t ag_clut_pal(uint8_t clut)
{
  if (clut == RICH_AG_CLUT_WHITE) return (uint8_t)AG_PAL_WHITE;
  if (clut == RICH_AG_CLUT_FLASH) return (uint8_t)AG_PAL_FLASH;
  return (uint8_t)AG_PAL_BLUE;
}

static int ag_variant(uint16_t u0, int maxv)
{
  int v = ((int)u0 - 0x90) >> 4;
  if (v < 0) v = 0;
  if (v > maxv) v = maxv;
  return v;
}

/* Quantise a segment direction to the nearest multiple of 11.25 degrees
 * (undirected) and select the base directional tile + OAM flips for it.
 * Integer-only: within the dominant-axis octant the angle from the
 * dominant axis is picked by comparing minor/major against tan() at the
 * 5.625-degree boundaries (0.0985, 0.3033, 0.5345, 0.8207).  Slopes
 * past 90 degrees (undirected) are the VFLIP mirror of a base slope.
 * Worst-case angle error is 5.625 degrees, so a bar through a tile
 * centre deviates from the true segment line by <= ~1.1 px at any
 * point inside the tile (<= 11.3 px from the centre) -- inside the
 * core's half-width, and two neighbours meeting near a shared edge or
 * segment junction overlap instead of leaving a gap. */
static void ag_bolt_orientation(int dvx, int dvy, int *baseIdx,
                                uint8_t *flips)
{
  static const int kTanBnd[4] = { 985, 3033, 5345, 8207 }; /* x10000 */
  int adx = dvx < 0 ? -dvx : dvx;
  int ady = dvy < 0 ? -dvy : dvy;
  int a = adx >= ady ? adx : ady;
  int b = adx >= ady ? ady : adx;
  int k = 0, i;

  if (a > 0) {
    int r = (b * 10000) / a;
    for (i = 0; i < 4; i++)
      if (r > kTanBnd[i]) k++;
  }
  *flips = 0u;
  if (adx >= ady) {
    *baseIdx = k; /* 0..45 deg from the x axis */
  } else {
    *baseIdx = 8 - k; /* 45..90 deg from the x axis */
  }
  if (dvx * dvy < 0) *flips = (uint8_t)RICH_OAM_FLIP_V;
}

/* Quad centre: mean of the 4 corners (s16 world coords). */
static int32_t ag_quad_cx(const RichAgQuad *q)
{
  return ((int32_t)q->xy[0] + q->xy[2] + q->xy[4] + q->xy[6]) / 4;
}

static int32_t ag_quad_cy(const RichAgQuad *q)
{
  return ((int32_t)q->xy[1] + q->xy[3] + q->xy[5] + q->xy[7]) / 4;
}

static int ag_quad_visible(const RichAgQuad *q)
{
  return !q->hidden && ((q->drawMode & 0x08u) == 0u);
}

/* ---- shots -------------------------------------------------------------- */

static void ag_draw_shots(const RichAgState *st)
{
  int i;
  for (i = 0; i < RICH_AG_MAX_SHOTS; i++) {
    const RichAgShot *sh = &st->shots[i];
    int hx, sy0, sx0, k;
    if (!sh->active || sh->dead) continue;
    /* Engine draws nothing while agStep 0 (line/geometry not initialized)
     * or after lineHidden.  Native normal shot is PRIM_LINE_G2 only: a
     * horizontal gradient line from frozen origin to posX; there is no
     * projectile sprite or head quad. */
    if (sh->agStep < 1 || sh->lineHidden) continue;
    sx0 = (int)(sh->ox - st->viewX);
    sy0 = (int)(sh->oy - st->viewY);
    hx = (int)(sh->x - st->viewX);
    /* Tile row 3 is the 1-px line row; y offset -3 puts it on oy. */
    if (hx >= sx0) {
      for (k = 0; k < 48; k++) {
        int tx = sx0 + k * 8;
        uint16_t home;
        if (tx >= hx + 4) break;
        home = ((hx - tx) < 24) ? AG_LINE_HOME_BRIGHT : AG_LINE_HOME_DIM;
        ag_emit8(tx, sy0 - 3, home, (uint8_t)AG_PAL_BLUE, 0u);
      }
    } else {
      for (k = 0; k < 48; k++) {
        int tx = sx0 - 8 - k * 8;
        uint16_t home;
        if (tx <= hx - 8) break;
        home = ((tx - hx) < 24) ? AG_LINE_HOME_BRIGHT : AG_LINE_HOME_DIM;
        ag_emit8(tx, sy0 - 3, home, (uint8_t)AG_PAL_BLUE, 0u);
      }
    }
  }
}

/* ---- crash circle ------------------------------------------------------- */

static void ag_draw_circle_quads(const RichAgCircle *c, const RichAgState *st,
                                 int firstQuad)
{
  int qi;
  for (qi = firstQuad; qi < 4; qi++) {
    const RichAgQuad *q = &c->quads[qi];
    int variant, vflip, frameIdx;
    int ax, ay;
    if (!ag_quad_visible(q)) continue;
    variant = ag_variant(q->u[0], 5);
    vflip = (q->v[0] == 0xE0u) ? 1 : 0;
    frameIdx = 18 + variant * 2 + vflip;
    ax = (int)(ag_quad_cx(q) - st->viewX);
    ay = (int)(ag_quad_cy(q) - st->viewY);
    ag_draw_group(frameIdx, 0, ax, ay, ag_clut_pal(q->clut), 0u);
  }
}

static void ag_draw_circles(const RichAgState *st)
{
  int i;
  for (i = 0; i < RICH_AG_MAX_CIRCLES; i++) {
    const RichAgCircle *c = &st->circles[i];
    const RichAgQuad *q0;
    int ax, ay, flash;
    if (!c->active || c->dead) continue;
    q0 = &c->quads[0];
    flash = (q0->clut == RICH_AG_CLUT_FLASH) ||
            (c->flashInit && q0->clut == RICH_AG_CLUT_FLASH);
    ax = (int)(c->x - st->viewX);
    ay = (int)(c->y - st->viewY);
    if (flash) {
      /* Staged flash disc (native: full 64x64 texture minified into
       * the 2*flashHalf quad every tick).  Stage by flashHalf:
       * h<=4 -> W8, h=6 -> W12, h=8..10 -> W16, h=12..20 -> W32,
       * h>=22 -> W48 (reachable h are even; chosen stage is the
       * nearest native width).  Centred on the circle centre at any
       * size; skipped at flashFade<=0 (native rgb-0 additive black
       * is invisible). */
      if (c->flashFade > 0) {
        int stage = (c->flashHalf <= 4) ? 0 :
                    (c->flashHalf <= 6) ? 1 :
                    (c->flashHalf <= 10) ? 2 :
                    (c->flashHalf <= 20) ? 3 : 4;
        int canvas = (int)s_flashStageCanvas[stage];
        int n = canvas >> 4, gx, gy;
        if (!s_flashPalDone) ag_flash_pal_build(q0);
        for (gy = 0; gy < n; gy++)
          for (gx = 0; gx < n; gx++)
            ag_emit(ax - (canvas >> 1) + gx * 16,
                    ay - (canvas >> 1) + gy * 16,
                    s_flashHome[stage][gy * n + gx],
                    (uint8_t)AG_PAL_FLASH, 0u);
      }
      /* quad0 strip art is replaced by the flash; quads 1..3 remain. */
      ag_draw_circle_quads(c, st, 1);
    } else {
      ag_draw_circle_quads(c, st, 0);
    }
  }
}

/* ---- lightnings (hit bolts kind 0, crash bolts kind 1) ------------------ */

static void ag_draw_hit_bolts(const RichAgState *st)
{
  int li, qi;
  /* Round-robin quad index across live hit bolts so several simultaneous
   * bolts share the 64-entry low pool instead of only the oldest one.
   * One entry per quad, as before, but the tile is the native hitbolt
   * art rotated to the segment direction: hit quads are a true chain
   * of 12x16 patches sharing edges (rich_agunea_game.c), with corners
   * start-A=(xy0,xy1), start-B=(xy2,xy3), end-A=(xy4,xy5),
   * end-B=(xy6,xy7) -- note this ordering differs from crash quads.
   * Direction runs between the edge midpoints S=((xy0+xy2)/2,
   * (xy1+xy3)/2) and E=((xy4+xy6)/2,(xy5+xy7)/2); the anchor stays the
   * corner mean (= the S-E midpoint).  The rotated band extends +-8 px
   * along the track from the centre, so it overlaps its neighbours
   * (12 px apart) by ~4 px at every shared edge for any heading;
   * quantisation error (<=5.625 degrees) moves the band by <1 px at
   * the tile edge, inside the band thickness.  Variant qi%6, palette
   * phases and the round-robin order are unchanged.
   * Flips are directed, not the undirected flips returned by
   * ag_bolt_orientation (kept there only for its baseIdx selection):
   * base tiles 0..8 are built from source art whose along-track u
   * runs source-left->source-right (top->bottom for the vertical
   * base 8), so flips = (dvx<0 ? HFLIP : 0) | (dvy<0 ? VFLIP : 0)
   * makes u run start->end in every quadrant (right-down: none,
   * left-down: H, left-up: H+V, right-up: V) as in native.  The
   * undirected flips aligned the centreline but ran u backwards for
   * dvx<0 segments, reversing entry/exit rows and spurs at every
   * joint.  Crash bolts are unaffected: they keep the undirected
   * flips returned by ag_bolt_orientation. */
  for (qi = 0; qi < RICH_AG_MAX_QUADS; qi++) {
    for (li = 0; li < (int)st->lightningCount; li++) {
      const RichAgLightning *l = &st->lightnings[li];
      const RichAgQuad *q;
      int ax, ay, sx, sy, ex, ey, dvx, dvy, baseIdx;
      uint8_t flips;
      if (l->kind != 0u || l->pending || l->dead) continue;
      if (qi >= (int)l->nquads) continue;
      q = &l->quads[qi];
      if (!ag_quad_visible(q)) continue;
      ax = (int)(ag_quad_cx(q) - st->viewX);
      ay = (int)(ag_quad_cy(q) - st->viewY);
      sx = (int)(((int32_t)q->xy[0] + q->xy[2]) / 2 - st->viewX);
      sy = (int)(((int32_t)q->xy[1] + q->xy[3]) / 2 - st->viewY);
      ex = (int)(((int32_t)q->xy[4] + q->xy[6]) / 2 - st->viewX);
      ey = (int)(((int32_t)q->xy[5] + q->xy[7]) / 2 - st->viewY);
      dvx = ex - sx;
      dvy = ey - sy;
      ag_bolt_orientation(dvx, dvy, &baseIdx, &flips);
      /* Directed flips only (see block comment): keep baseIdx from
       * the undirected quantiser, discard its flips.  Crash bolts
       * (ag_draw_crash_bolts) still use those undirected flips. */
      flips = (uint8_t)((dvx < 0 ? RICH_OAM_FLIP_H : 0u) |
                        (dvy < 0 ? RICH_OAM_FLIP_V : 0u));
      ag_emit(ax - 8, ay - 8, s_hitHome[qi % 6][baseIdx],
              ag_clut_pal(q->clut), flips);
    }
  }
}

static void ag_draw_crash_bolts(const RichAgState *st)
{
  int li, qi;
  /* Round-robin quad index across all live crash bolts: 8 bolts x 15 quads
   * would otherwise let the oldest bolts consume the whole 64-entry low
   * pool; round-robin shows early segments of every bolt deterministically.
   * Each quad emits 1..4 directional tiles (see below) -- no more than
   * the previous stamp form -- so the same early segments of every bolt
   * stay visible, now chained end to end. */
  for (qi = 0; qi < RICH_AG_MAX_QUADS; qi++) {
    for (li = 0; li < (int)st->lightningCount; li++) {
      const RichAgLightning *l = &st->lightnings[li];
      const RichAgQuad *q;
      int32_t dx, dy;
      int sx, sy, ex, ey, dvx, dvy, mc, n, k, baseIdx;
      uint8_t flips;
      if (l->kind != 1u || l->pending || l->dead) continue;
      if (qi >= (int)l->nquads) continue;
      q = &l->quads[qi];
      if (!ag_quad_visible(q)) continue;
      /* Crash-bolt quads were materialised against the player position
       * at the ready tick; the engine re-offsets by the player delta. */
      dx = st->playerPx - l->playerX;
      dy = st->playerPy - l->playerY;
      /* Native segments (engine.js:1447-1452) run from the start-edge
       * midpoint S=(xy0+xy4)/2,(xy1+xy5)/2 to the end-edge midpoint
       * E=(xy2+xy6)/2,(xy3+xy7)/2, length 16..63 along an arbitrary
       * direction, and chained segments share endpoints.  Rasterise
       * S->E with slope-matched rotated 16x16 tiles (same placement
       * geometry as the retired smooth bars): n tiles are centred
       * along S->E at (2k+1)/(2n) with Chebyshev spacing <= 16 px,
       * each tile's streak following the segment direction (quantised
       * to 11.25 degrees) through its centre.  Both crashstrip halves
       * carry their streak through the centre rows at both edge
       * columns, and the hitbolt band crosses both edge columns near
       * the centre, so consecutive tiles -- and the junction tiles of
       * neighbouring segments -- meet at the centreline instead of
       * leaving the gaps of the old axis-aligned stamps.  Tile art by
       * phase: before the step-2 row swap (v pair 0xD0/0xE0) the
       * native texels are the crashstrip row, so tile k alternates
       * the two crashstrip_0 halves by (variant + k); after the swap
       * (v pair 0xC0/0xD0, the white flash tick and the blue fade that
       * follow) the native texels are the hitbolt row over the same
       * 32-wide window, so tile k alternates hit variants
       * variant / variant+1.  The native across-track v-flip choice
       * is not reproduced (it would need mirrored rotated tiles);
       * the meander side may be mirrored, the centreline is not. */
      sx = (int)(((int32_t)q->xy[0] + q->xy[4]) / 2 + dx - st->viewX);
      sy = (int)(((int32_t)q->xy[1] + q->xy[5]) / 2 + dy - st->viewY);
      ex = (int)(((int32_t)q->xy[2] + q->xy[6]) / 2 + dx - st->viewX);
      ey = (int)(((int32_t)q->xy[3] + q->xy[7]) / 2 + dy - st->viewY);
      dvx = ex - sx;
      dvy = ey - sy;
      mc = dvx < 0 ? -dvx : dvx;
      if ((dvy < 0 ? -dvy : dvy) > mc) mc = (dvy < 0 ? -dvy : dvy);
      n = (mc + 15) / 16;
      if (n < 1) n = 1;
      if (n > 4) n = 4;
      ag_bolt_orientation(dvx, dvy, &baseIdx, &flips);
      {
        int variant = ag_variant(q->u[0], 4); /* native crash variant 0..4 */
        int shifted = (q->v[0] == 0xC0u || q->v[2] == 0xC0u);
        for (k = 0; k < n; k++) {
          int px = sx + (dvx * (2 * k + 1)) / (2 * n);
          int py = sy + (dvy * (2 * k + 1)) / (2 * n);
          uint16_t home = shifted
            ? s_hitHome[variant + (k & 1)][baseIdx]
            : s_crashHome[(variant + k) & 1][baseIdx];
          ag_emit(px - 8, py - 8, home, ag_clut_pal(q->clut), flips);
        }
      }
    }
  }
}

/* ---- probe -------------------------------------------------------------- */

static void ag_probe_row(const RichAgState *st)
{
  if (!s_probeTried) {
    s_probeTried = 1;
    s_probeOn = getenv("RICHTER_AG_PROBE") != 0;
    if (s_probeOn) {
      s_probe = fopen("ag_probe.csv", "w");
      if (s_probe) {
        fprintf(s_probe,
                "tick,viewX,viewY,entries,dropped,palMask,uploadGroups,"
                "homeMin,homeMax\n");
        fflush(s_probe);
      }
    }
  }
  if (s_probeOn && s_probe) {
    fprintf(s_probe, "%ld,%ld,%ld,%d,%d,%02x,%d,%d,%d\n",
            (long)st->tick, (long)st->viewX, (long)st->viewY,
            s_entries, s_dropped, (unsigned)s_palMask,
            s_upGroups, s_homeMin, s_homeMax);
    fflush(s_probe);
  }
}

/* ---- per-frame entry ---------------------------------------------------- */

void RichAgDraw_Frame(const RichAgState *st)
{
  s_entries = 0;
  s_dropped = 0;
  s_palMask = 0;
  s_flashPalDone = 0;
  if (s_suppressed) return; /* another family owns VRAM this frame */
  if (!st) return;

  ag_build_layout();

  RichPal_Register((uint8_t)AG_PAL_BLUE, s_agPalBlue, 10u);
  RichPal_Register((uint8_t)AG_PAL_WHITE, agunea_pal[1], 11u);
  s_palMask = (1 << AG_PAL_BLUE) | (1 << AG_PAL_WHITE);

  ag_draw_shots(st);
  ag_draw_circles(st);
  ag_draw_hit_bolts(st);
  ag_draw_crash_bolts(st);

  ag_probe_row(st);
}
#endif /* RICHTER_PORT */
