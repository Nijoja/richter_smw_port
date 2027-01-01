/* rich_whip_emit.c - T15 render seam emit (applied for visibility).
 * Maps logic fx/fy to SNES OAM.  No logic writes (RENDER_SEAM.md S1).
 * kArmPivot below is verbatim ARM_DRAW_PIVOT from harness arm_exact.c
 * (engine L2520-2548) / RENDER_EMIT.patch; values are identical to
 * RICH_ARM_FRAME pivot fields, so position math is unchanged.
 * Block/tile/trim use rich_whip_sprites.h/.c (SPRITE_EXTRACT.md S1/S2/S7,
 * session19 frozen) so charnum follows RICH_ARM_BLOCK_TILE_START and
 * trim matches ARM_TRIM_TOP_ROW {2,9,11,18,20,27} via
 * RICH_ARM_FRAME.trimTop (af->trimTop). kArmTrim was removed (it was
 * log-only and disagreed with the frame table on 4 frames).
 * Emit order: arm FIRST, then rope singles 0..7 (no pairing), then
 * opportunistic link-tile connectors at seg-pair midpoints. */
#include "rich_whip_emit.h"
#include "rich_whip_sprites.h"

static const int kArmPivot[27][4] = {
  {  0, -14, 16, 16 },
  {  0, -17, 16, 15 },
  { -3, -16, 24, 16 },
  { -3, -16, 24, 16 },
  {  0, -13, 16, 16 },
  { -2, -17, 16, 24 },
  { -2, -14, 16, 16 },
  { -2, -14, 16, 16 },
  { -1, -14, 16, 15 },
  {  1,  -1, 16, 16 },
  {  1,  -4, 16, 15 },
  { -2,  -3, 24, 16 },
  { -2,  -3, 24, 16 },
  {  1,   0, 16, 16 },
  { -1,  -4, 16, 24 },
  { -1,  -1, 16, 16 },
  { -1,  -1, 16, 16 },
  {  0,  -1, 16, 15 },
  {  0, -16, 16, 16 },
  {  0, -19, 16, 15 },
  { -3, -18, 24, 16 },
  { -3, -18, 24, 16 },
  {  0, -15, 16, 16 },
  { -2, -19, 16, 24 },
  { -2, -16, 16, 16 },
  { -2, -16, 16, 16 },
  { -1, -16, 16, 15 }
};

/* S2.1 free-scan: highs 127->74 then lows 0..63 iff free (0xF0).  Never
 * 64..73 (player window).  Whip-first (runs before ghost scan). */
static uint8_t whip_scan_highs(uint8_t *oam, uint8_t *size_buf,
                              uint8_t *idx, uint8_t *free_total)
{
  uint8_t n = 0;
  uint8_t total = 0;
  uint8_t i;
  if (!oam || !idx) {
    if (free_total) *free_total = 0;
    return 0;
  }
  for (i = 127; i >= 74; i--) {
    if (oam[(uint16_t)i * 4u + 1u] == 0xF0u) {
      total++;
      if (n < RICH_WHIP_EMIT_ENTRY_CAP) {
        idx[n++] = i;
        if (size_buf) size_buf[i] = 0;
      }
    }
    if (i == 74) break;
  }
  if (free_total) *free_total = total;
  return n;
}

static uint8_t whip_scan_lows(uint8_t *oam, uint8_t *size_buf,
                              uint8_t *idx, uint8_t *free_total)
{
  uint8_t n = 0;
  uint8_t total = 0;
  uint8_t i;
  if (!oam || !idx) {
    if (free_total) *free_total = 0;
    return 0;
  }
  for (i = 0; i < 64; i++) {
    if (oam[(uint16_t)i * 4u + 1u] == 0xF0u) {
      total++;
      if (n < RICH_WHIP_EMIT_ENTRY_CAP) {
        idx[n++] = i;
        if (size_buf) size_buf[i] = 0;
      }
    }
  }
  if (free_total) *free_total = total;
  return n;
}
/* S5 edge hide: x<0 | x+w>256 | y<0 | y>=224.  No partials. */
static uint8_t whip_hidden(int x0, int y0, int w, int h)
{
  (void)h;
  if (x0 < 0) return 1;
  if (x0 + w > 256) return 1;
  if (y0 < 0) return 1;
  if (y0 >= 224) return 1;
  return 0;
}

/* Rope tile select (SPRITE_EXTRACT.md S1, engine drawWhipFB L1012
 * `tex = (i===7) ? t31 : t30`, canvas drawWhip L7805-7819 same):
 * seg 7 -> pose31 tip tile (RICH_ROPE_TILES[1], 0x1F), all other
 * segs -> pose30 link tile (RICH_ROPE_TILES[0], 0x1E), both pivot
 * (-3,-3). There is no handle/spark tile in session19 (old
 * RICH_WHIP_TILES class rejected). Flame 0x160 non-tip DRAW_HIDE
 * is BLOCKED (SPRITE_EXTRACT.md S8.2, no per-sprite alpha on SNES);
 * flame still selects the same two tiles (tip tile kept opaque),
 * `flame` param kept for log call-site stability. The flame rope
 * palette itself is switched caller-side (RichWhipEmit registers the
 * 5-phase RICH_PAL_0160 rotation for logical id 2 via RichPal_Register
 * when the live whip is flame). Nav spot: native
 * pl_whip.c L204-208 (animCurFrame 0x1F iff psp_s4==7). */
static uint8_t whip_tile_for(uint8_t seg, uint8_t flame)
{
  (void)flame;
  if (seg == 7) return RICH_WHIP_EMIT_TILE_TIP;
  return RICH_WHIP_EMIT_TILE_LINK;
}

static void whip_write(uint8_t *oam, uint8_t *size_buf, uint8_t slot,
                       int x0, int y0, uint16_t charnum,
                       uint8_t hflip, uint8_t is16, uint8_t pal)
{
  uint16_t e = (uint16_t)slot * 4u;
  uint8_t fl = RICH_WHIP_EMIT_FLAGS;
  fl = (uint8_t)(fl | (uint8_t)((uint16_t)pal << 1));
  if (hflip) fl = (uint8_t)(fl | RICH_WHIP_EMIT_HFLIP);
  if (charnum & 0x100u) fl = (uint8_t)(fl | RICH_WHIP_EMIT_TILEHIGH);
  oam[e + 0u] = (uint8_t)(x0 & 0xFF);
  oam[e + 1u] = (uint8_t)(y0 & 0xFF);
  oam[e + 2u] = (uint8_t)(charnum & 0xFFu);
  oam[e + 3u] = fl;
  if (size_buf) size_buf[slot] = (uint8_t)((is16 ? 2u : 0u) |
                       (uint8_t)(((uint16_t)x0 >> 8) & 1u));
}

uint8_t RichWhipEmit_Step(const RichWhipEmitSeg *segs,
                         const RichWhipEmitArm *arm,
                         int16_t cam_x, int16_t cam_y,
                         uint8_t facingLeft, uint8_t *oam,
                         uint8_t *size_buf, RichWhipEmitLog *log)
{
  RichWhipEmitLog tmp;
  RichWhipEmitLog *L = log ? log : &tmp;
  uint8_t idx[RICH_WHIP_EMIT_ENTRY_CAP];
  uint8_t armIdx[RICH_WHIP_EMIT_ENTRY_CAP];
  uint8_t narm, ak = 0;
  uint8_t nfree, written = 0, i, k = 0;
  uint8_t dropped_lo = 0, n_flame = 0;
  uint8_t vis[8];
  int sx[8], sy[8];
  for (i = 0; i < sizeof(*L); i++) ((uint8_t *)L)[i] = 0;
  L->segs_total = RICH_WHIP_EMIT_SEGS_TOTAL;
  L->dropped_hi = 0x7Fu;
  for (i = 0; i < 8; i++) vis[i] = 0;
  nfree = whip_scan_highs(oam, size_buf, idx, &L->free_count);
  narm = whip_scan_lows(oam, size_buf, armIdx, NULL);
  if (!oam) {
    for (i = 0; i < 8; i++) dropped_lo = (uint8_t)(dropped_lo | (uint8_t)(1u << i));
    L->dropped_lo = dropped_lo;
    L->tip_dropped = 1;
    return 0;
  }
  if (!segs) {
    for (i = 0; i < 8; i++) dropped_lo = (uint8_t)(dropped_lo | (uint8_t)(1u << i));
    L->dropped_lo = dropped_lo;
    L->tip_dropped = 1;
  } else {
    for (i = 0; i < 15; i++) {
      if (segs[i].palette == 0x160u) n_flame++;
    }
    L->n_flame = n_flame;
    for (i = 0; i < 8; i++) {
      sx[i] = ((int)(segs[i].fx >> 16)) - (int)cam_x;
      sy[i] = ((int)(segs[i].fy >> 16)) - (int)cam_y + RICH_WHIP_EMIT_Y_BIAS;
    }
  }

  /* ARM FIRST (priority): arm tiles claim OAM before the rope so the
   * brandish arm shows in clips 16-18; the rope takes what remains.
   * Arm cost is 4-6 entries (16x16/16x15 -> 4, 24x16/16x24 -> 6).
   * Hidden tiles are skipped without consuming an OAM slot, so
   * edge-hiding never starves the visible tiles. */
  if (arm && arm->active && arm->frame >= 1u && arm->frame <= 27u) {
    const int *pv = kArmPivot[arm->frame - 1u];
    const RichArmFrame *af = &RICH_ARM_FRAME[arm->frame];
    int px = pv[0], py = pv[1], aw = pv[2], ah = pv[3];
    int ax, ay, x0, y0;
    uint8_t block, flatBase, tilesAcross, tilesDown, ty, tx;
    uint8_t flipped, armEmitted, armDropped, armFull;
    L->arm_frame = arm->frame;
    L->arm_trim = af->trimTop;
    L->arm_w = (uint8_t)aw;
    L->arm_h = (uint8_t)ah;
    ax = (int)(arm->x_q16 >> 16);
    ay = (int)(arm->y_q16 >> 16);
    /* Position math UNCHANGED (facing span 4B758.c:377-401, pivot
     * table; canvas +1 quirk NOT used). */
    if (arm->facing < 0) x0 = (ax - (int)cam_x) - px - aw;
    else x0 = (ax - (int)cam_x) + px;
    y0 = (ay - (int)cam_y + RICH_WHIP_EMIT_Y_BIAS) + py;
    L->arm_x = (int16_t)x0;
    L->arm_y = (int16_t)y0;
    /* Arm tiles (SPRITE_EXTRACT.md S2/S7): block = af->block,
     * charnum = 0x28 + RICH_ARM_BLOCK_TILE_START[block] + flat.
     * Flat order is row-major (gen_tiles.py ty-outer/tx-inner), so
     * flat = flatBase + ty * tilesAcross + tx matches the upload.
     * 24-wide pivots need 3 tiles wide (tilesAcross = aw/8).
     * Emitted as one 8x8 OBJ per 8x8 tile (4 for 16x16/16x15,
     * 6 for 24x16/16x24) at (x0+tx*8, y0+ty*8). Tiles are uploaded
     * LINEARLY (VRAM 0x6280 + flat*0x10, T-ACCEPT-5 order), so
     * per-tile OBJs are the only layout that renders correctly.
     * Trimmed frames use row-shifted tiles as shipped (top row
     * dropped, pad transparent; h=15 -> 2 rows). */
    block = af->block;
    flatBase = RICH_ARM_BLOCK_TILE_START[block];
    tilesAcross = (uint8_t)(aw / 8);
    tilesDown = (uint8_t)((ah == 15) ? 2 : (ah / 8));
    flipped = (arm->facing < 0) ? 1u : 0u;
    armEmitted = 0; armDropped = 0; armFull = 0;
    for (ty = 0; ty < tilesDown && !armFull; ty++) {
      for (tx = 0; tx < tilesAcross; tx++) {
        uint16_t flat = (uint16_t)(flatBase + ty * tilesAcross + tx);
        uint16_t charnum = (uint16_t)(RICH_WHIP_EMIT_TILE_ARM_BASE + flat);
        int txDraw = flipped ? (tilesAcross - 1u - tx) : tx;
        int tileX = x0 + txDraw * 8;
        int tileY = y0 + ty * 8;
        if (whip_hidden(tileX, tileY, 8, 8)) {
          armDropped = 1;
          continue;
        }
        if (ak >= narm) { armDropped = 1; armFull = 1; break; }
        whip_write(oam, size_buf, armIdx[ak], tileX, tileY,
                   charnum, flipped, 0, RICH_WHIP_EMIT_PAL_ARM);
        armEmitted = 1;
        ak++;
        written++;
      }
    }
    L->arm_emitted = armEmitted;
    L->arm_dropped = armDropped;
  }

  /* ROPE: segs 0..7 as individual 8x8 singles (NO 16x16 pairing).
   * Pairing is removed: a 16x16 OBJ fetches C,C+1,C+16,C+17 from
   * the linear upload which cannot represent the chain segment two
   * points away, and greedy pairing left sparse dots/gaps in
   * smoke-sprites/whip2.png. Order 0..7 keeps the hand dense; if
   * OAM is starved the tail (tip) drops first (dropped_lo bits at
   * high i), never sparse mid-chain. Hidden/edge entries are
   * skipped without consuming an OAM slot. fx>>16 positions are
   * untouched (RENDER_SEAM.md S1). */
  if (segs) {
    for (i = 0; i < 8; i++) {
      int x0 = sx[i] - RICH_WHIP_EMIT_TILE_PIVOT;
      int y0 = sy[i] - RICH_WHIP_EMIT_TILE_PIVOT;
      uint8_t flame;
      if (whip_hidden(x0, y0, 8, 8)) {
        dropped_lo = (uint8_t)(dropped_lo | (uint8_t)(1u << i));
        continue;
      }
      if (k >= nfree) {
        dropped_lo = (uint8_t)(dropped_lo | (uint8_t)(1u << i));
        continue;
      }
      flame = (segs[i].palette == 0x160u) ? 1u : 0u;
      whip_write(oam, size_buf, idx[k], x0, y0,
                 whip_tile_for(i, flame), facingLeft, 0,
                 RICH_WHIP_EMIT_PAL_ROPE);
      vis[i] = 1;
      k++;
      written++;
    }
  }
  /* Opportunistic connectors: repeat the already-uploaded link tile
   * (0x24, session19 bytes only) at the midpoint of each consecutive
   * emitted seg pair, if OAM slots remain. Under the shared 8 cap
   * this fits only when fewer than 8 singles were visible; a full
   * on-screen chain plus an active arm fills the cap and connectors
   * are skipped (documented cap starvation, not a silent gap).
   * The native connector is PRIM_LINE_G2 (SPRITE_EXTRACT.md S3/S8.1)
   * with NO tile bytes; it stays BLOCKED and no gradient line data
   * is invented here. */
  if (segs) {
    for (i = 0; i + 1u < 8u; i++) {
      int cx, cy;
      if (!vis[i] || !vis[(uint8_t)(i + 1u)]) continue;
      if (k >= nfree) break;
      cx = (sx[i] + sx[(uint8_t)(i + 1u)]) / 2 - RICH_WHIP_EMIT_TILE_PIVOT;
      cy = (sy[i] + sy[(uint8_t)(i + 1u)]) / 2 - RICH_WHIP_EMIT_TILE_PIVOT;
      if (whip_hidden(cx, cy, 8, 8)) continue;
      whip_write(oam, size_buf, idx[k], cx, cy,
                 RICH_WHIP_EMIT_TILE_LINK, facingLeft, 0,
                 RICH_WHIP_EMIT_PAL_ROPE);
      k++;
      written++;
    }
  }
  L->dropped_lo = dropped_lo;
  { uint8_t e = 0;
    for (i = 0; i < 8; i++) if (vis[i]) e++;
    L->segs_emitted = e; }
  L->tip_dropped = (uint8_t)((dropped_lo >> 7) & 1u);
  L->entries = written;
  return written;
}

