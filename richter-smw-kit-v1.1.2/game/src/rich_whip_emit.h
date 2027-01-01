/* rich_whip_emit.h - T15 render seam emit (applied for visibility).
 * Owner: RENDER_EMIT.patch shape; this file implements it for real
 * (not a stub).  Post-logic draw mapping only: it never simulates,
 * steps, ages, or re-derives the rope.  Inputs are logic outputs
 * (segs fx/fy, arm frame/facing/pos); outputs are SNES OAM bytes +
 * a per-frame drop log.  See RENDER_SEAM.md.
 * Core rule (RENDER_SEAM.md S1): draw_x = fx>>16, draw_y = fy>>16
 * (arithmetic shift, floor on negatives).  No analytic chain, no
 * COUNT_PER_STEP schedule in this TU.
 * Tiles are session19-extracted (SPRITE_EXTRACT.md, rich_whip_sprites.h/.c
 * verbatim copies in this folder).  Rope: RICH_ROPE_TILES[0]=pose30 link,
 * [1]=pose31 tip. Arm: RICH_ARM_TILES 42 tiles at 0x6280. Palettes:
 * rope RICH_PAL_0138 on OBJ pal 2, arm RICH_PAL_0120 on OBJ pal 1 (see
 * SPRITE_EXTRACT.md S5/S7; row 0 stays body rich_pal, never recolour).
 * Emit order (shared 16-entry cap, RICH_WHIP_EMIT_ENTRY_CAP):
 *   1. Brandish arm FIRST (4 tiles for 16x16/16x15 pivots, 6 for
 *      24x16/16x24; per-tile 8x8 OBJs, linear-upload safe), then rope
 *      segs 0..7 as individual 8x8 singles (NO 16x16 pairing: a 16x16
 *      OBJ fetches C,C+1,C+16,C+17 which cannot represent a rope
 *      chain and read as sparse dots). Arm shows during brandish;
 *      the rope reads as a dense prefix (tail/tip drops first under
 *      starvation, never sparse mid-chain). With cap 8 an arm-6
 *      frame leaves room for 2 rope singles (arm-4 for 4); the clip
 *      is logged via dropped_lo/tip_dropped (cap starvation).
 *   2. Opportunistic solid-chain connectors: after the singles, the
 *      already-uploaded link tile (0x24) is repeated at the midpoint
 *      of each consecutive emitted seg pair when OAM slots remain.
 *      Under the 8 cap this only fits when fewer than 8 singles were
 *      visible (e.g. arm inactive plus edge-hidden segs); a full
 *      on-screen chain plus active arm fills the cap.
 * Connector/flame alpha stay BLOCKED (SPRITE_EXTRACT.md S8.1/S8.2):
 * PRIM_LINE_G2 gradient line and per-sprite flame alpha have no
 * session19 tile bytes / SNES draw method; no gradient line data
 * is invented here.
 * C89/C99 integer only (plus int64-free).  No SMW globals here.
 */
#ifndef RICH_WHIP_EMIT_H
#define RICH_WHIP_EMIT_H

#include <stdint.h>

#define RICH_WHIP_EMIT_SEGS_TOTAL 15
#define RICH_WHIP_EMIT_CHAIN 8
#define RICH_WHIP_EMIT_ENTRY_CAP 16
#define RICH_WHIP_EMIT_Y_BIAS 0
#define RICH_WHIP_EMIT_TILE_PIVOT 3

/* Rope tiles (SPRITE_EXTRACT.md S1, engine drawWhipFB L1012):
 * LINK = pose30 0x1E (segs 0-6/8-14), TIP = pose31 0x1F (seg 7).
 * Both 8x8, pivot (-3,-3). Old HANDLE/LINK/TIP/SPARK superseded. */
#define RICH_WHIP_EMIT_TILE_LINK 0x24u /* RICH_ROPE_TILES[0] at 0x6240 */
#define RICH_WHIP_EMIT_TILE_TIP  0x25u /* RICH_ROPE_TILES[1] at 0x6250 */
/* Arm tiles: 42 tiles flat at 0x6280, charnum 0x28..0x51. */
#define RICH_WHIP_EMIT_TILE_ARM_BASE 0x28u
#define RICH_WHIP_EMIT_VRAM_ROPE 0x6240u
#define RICH_WHIP_EMIT_VRAM_ARM  0x6280u
/* OBJ palette rows (OAM palette bits <<1 onto FLAGS base 0x30;
 * values match rich_whip_sprites.h RICH_PAL_ARM/ROPE; CGRAM
 * 0x80+16*pal. Row 0 (0x80) stays body). */
#define RICH_WHIP_EMIT_PAL_ARM  1u /* 0x120, CGRAM 0x90 */
#define RICH_WHIP_EMIT_PAL_ROPE 2u /* 0x138, CGRAM 0xA0 */

#define RICH_WHIP_EMIT_FLAGS 0x30u
#define RICH_WHIP_EMIT_HFLIP 0x40u
#define RICH_WHIP_EMIT_TILEHIGH 0x01u

typedef struct {
  int32_t  fx, fy;
  uint16_t palette;
  uint16_t opacity;
  uint16_t blend;
} RichWhipEmitSeg;

typedef struct {
  uint8_t active;
  int8_t  facing;
  int32_t x_q16, y_q16;
  uint8_t frame;
} RichWhipEmitArm;

typedef struct {
  uint8_t segs_total;
  uint8_t segs_emitted;
  uint8_t entries;
  uint8_t dropped_lo;
  uint8_t dropped_hi;
  uint8_t arm_emitted;
  uint8_t arm_dropped;
  uint8_t free_count;
  uint8_t tip_dropped;
  uint8_t n_flame;
  uint8_t arm_frame;
  uint8_t arm_trim;
  int16_t arm_x, arm_y;
  uint8_t arm_w, arm_h;
} RichWhipEmitLog;

/* Emit one frame.  facingLeft is emitter convention:
 * (player_facing_direction & 1) ^ 1, 0=right, 1=left.
 * cam_x/cam_y are mirror_current_layer1_xpos/ypos verbatim.
 * size_buf may be NULL.  Returns non-hidden entries (0..16). */
uint8_t RichWhipEmit_Step(const RichWhipEmitSeg *segs,
                         const RichWhipEmitArm *arm,
                         int16_t cam_x, int16_t cam_y,
                         uint8_t facingLeft, uint8_t *oam,
                         uint8_t *size_buf, RichWhipEmitLog *log);

#endif /* RICH_WHIP_EMIT_H */
