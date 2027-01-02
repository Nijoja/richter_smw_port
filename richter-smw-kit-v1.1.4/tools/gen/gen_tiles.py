#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generate rich_whip_sprites.h/.c from a BYO-media pack ONLY.

Reads: <pack>/assets/{arm,whip,whip_fire} + effect_pages.bin banks.
Engine constants are transcribed verbatim below, cited inline.
No disc access. No invented bytes.

Usage:
  python tools/gen/gen_tiles.py --pack <pack_dir> --out <out_dir>

Output line endings are CRLF, matching the golden batch files.
"""
import argparse, hashlib, json, struct, sys
from pathlib import Path
from PIL import Image

def _parse_args():
    ap = argparse.ArgumentParser(
        description="Generate rich_whip_sprites.c/.h from a BYO-media pack.")
    ap.add_argument("--pack", required=True, type=Path,
                    help="pack dir containing assets/ (arm, whip, whip_fire, effect_pages.bin)")
    ap.add_argument("--out", required=True, type=Path,
                    help="output dir for rich_whip_sprites.c/.h")
    return ap.parse_args()

ARGS = _parse_args()
PACK = ARGS.pack
OUT = ARGS.out
for _p in (PACK / "assets" / "effect_pages.bin", PACK / "assets" / "arm",
           PACK / "assets" / "whip", PACK / "assets" / "whip_fire"):
    if not _p.exists():
        sys.exit("error: missing required pack input: %s" % _p)
OUT.mkdir(parents=True, exist_ok=True)

def sha256(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def sz(p): return Path(p).stat().st_size

# ---- palettes from effect_pages.bin (pack F_GAME2 copy) ----
EP = (PACK / "assets" / "effect_pages.bin").read_bytes()
if len(EP) != 270336:
    sys.exit("error: effect_pages.bin: expected 270336 bytes, got %d" % len(EP))
def bank(pal):
    off = 262144 + (pal - 0x100) * 32
    return list(struct.unpack("<16H", EP[off:off+32])), off
PAL = {}
for pal in (0x120, 0x138, 0x148):
    w, off = bank(pal)
    PAL[pal] = (w, off)
# 0x160/0x170 from whip-fire.json (pack, DRA-sourced bakes)
WF = json.loads((PACK / "assets" / "whip_fire" / "whip-fire.json").read_text())
ROPE_PHASES = [list(map(int, ph)) for ph in WF["ropePhaseCluts"]]  # decimal -> int
# json stores decimal ints; convert check vs hex expectation
assert ROPE_PHASES[0][1] == 0x819D, ROPE_PHASES[0]
FLAME_CLUTS = [[int(x, 16) for x in cl] for cl in WF["flameCluts"]]
NORMAL_CLUT_JSON = [int(x, 16) for x in WF["normalClut"]]
assert PAL[0x138][0][10:16] == [0x1084,0x2529,0x39CE,0x4E73,0x6318,0x77BD]
assert NORMAL_CLUT_JSON == PAL[0x138][0], (NORMAL_CLUT_JSON, PAL[0x138][0])
# engine WHIP_FIRE_WORDS (engine.js L524-530) must equal ROPE_PHASES
ENG_FIRE = [
 [0x0000,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF],
 [0x0000,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F],
 [0x0000,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E],
 [0x0000,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D],
 [0x0000,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D],
]
for p in range(5):
    assert list(ROPE_PHASES[p]) == ENG_FIRE[p], p

def expand8(c): return (c << 3) | (c >> 2)
def word_rgb(w):
    w &= 0x7FFF
    return (expand8(w & 31), expand8((w >> 5) & 31), expand8((w >> 10) & 31))

# arm index map from native 0x120 bank (strip STP bit15)
ARM_WORDS, ARM_OFF = PAL[0x120]
rgb2idx = {}
for i, w in enumerate(ARM_WORDS):
    rgb2idx.setdefault(word_rgb(w), i)
# duplicates after strip? check: 0x0000(idx0) vs 0x8000->0x0000(idx1) collide as black.
# alpha distinguishes: transparent->0, opaque black->1.
ARM_WORDS_SNES = [w & 0x7FFF for w in ARM_WORDS]

def encode_tile(grid8):
    out = bytearray(32)
    for r in range(8):
        p0=p1=p2=p3=0
        for x in range(8):
            v = grid8[r][x]
            bit = 7 - x
            p0 |= ((v >> 0) & 1) << bit
            p1 |= ((v >> 1) & 1) << bit
            p2 |= ((v >> 2) & 1) << bit
            p3 |= ((v >> 3) & 1) << bit
        out[2*r]=p0; out[2*r+1]=p1; out[16+2*r]=p2; out[17+2*r]=p3
    return bytes(out)

def tiles_from_grid(grid, W, H):
    # grid: list of rows of indices, W x H. Tiles row-major 8x8.
    tiles = []
    for ty in range(H // 8):
        for tx in range(W // 8):
            g = [[grid[ty*8+r][tx*8+c] for c in range(8)] for r in range(8)]
            tiles.append(encode_tile(g))
    return tiles

# ---- ARM ----
ARM_PIVOT = {  # engine.js L2520-2548 [pivotX,pivotY,w,h]
 1:[0,-14,16,16],2:[0,-17,16,15],3:[-3,-16,24,16],4:[-3,-16,24,16],
 5:[0,-13,16,16],6:[-2,-17,16,24],7:[-2,-14,16,16],8:[-2,-14,16,16],
 9:[-1,-14,16,15],10:[1,-1,16,16],11:[1,-4,16,15],12:[-2,-3,24,16],
 13:[-2,-3,24,16],14:[1,0,16,16],15:[-1,-4,16,24],16:[-1,-1,16,16],
 17:[-1,-1,16,16],18:[0,-1,16,15],19:[0,-16,16,16],20:[0,-19,16,15],
 21:[-3,-18,24,16],22:[-3,-18,24,16],23:[0,-15,16,16],24:[-2,-19,16,24],
 25:[-2,-16,16,16],26:[-2,-16,16,16],27:[-1,-16,16,15]}
TRIM = {2,9,11,18,20,27}

arm_frames = {}   # frame -> dict(bytes tiles, block first-seen, ...)
arm_hashes = {}
for f in range(1, 28):
    p = PACK / "assets" / "arm" / f"bank2_pose{f:02d}_p0_arm.png"
    arm_hashes[f] = (str(p), sha256(p), sz(p))
    im = Image.open(p).convert("RGBA")
    W, H = im.size
    px = im.load()
    pivot = ARM_PIVOT[f]
    assert W == pivot[2], (f, W, pivot)
    assert H == pivot[3] or H == 16, (f, H, pivot)
    grid = []
    for y in range(H):
        row = []
        for x in range(W):
            r, g, b, a = px[x, y]
            if a == 0:
                row.append(0)
            elif (r, g, b) == (0, 0, 0):
                row.append(1)  # opaque black: native 0x120 index 1 (0x8000)
            else:
                assert (r, g, b) in rgb2idx, (f, x, y, (r, g, b))
                row.append(rgb2idx[(r, g, b)])
        grid.append(row)
    if f in TRIM:
        grid = grid[1:16]  # drop top row (uvTop++), rows 1..15 -> 15 rows
        grid.append([0]*W)  # transparent pad to 16 rows (8-aligned)
    pv = ARM_PIVOT[f]
    tiles = tiles_from_grid(grid, pv[2], pv[3] if pv[3] % 8 == 0 else 16)
    # trimmed h=15 -> tile rows use 16-row padded grid; count = (w/8)*(16/8)= for 16 wide: 4
    arm_frames[f] = {"tiles": tiles, "pivot": pv, "trim": f in TRIM, "png": f"assets/arm/bank2_pose{f:02d}_p0_arm.png"}
# dedupe blocks by tile bytes
blocks = []  # list of (key, tiles, frames list)
seen = {}
for f in range(1, 28):
    key = b"".join(arm_frames[f]["tiles"])
    if key in seen:
        blocks[seen[key]][2].append(f)
    else:
        seen[key] = len(blocks)
        blocks.append((key, arm_frames[f]["tiles"], [f]))

# ---- ROPE ----
WHIP_GRAY = {0x21:10, 0x4A:11, 0x73:12, 0x9C:13, 0xC6:14, 0xEF:15}
rope_tiles = []
for pose, name in ((30, "bank2_pose30_p0_whip.png"), (31, "bank2_pose31_p0_whip.png")):
    p = PACK / "assets" / "whip" / name
    im = Image.open(p).convert("RGBA")
    assert im.size == (8, 8), im.size
    px = im.load()
    grid = []
    for y in range(8):
        row = []
        for x in range(8):
            r, g, b, a = px[x, y]
            if a == 0: row.append(0)
            else: row.append(WHIP_GRAY.get(r, 0))  # engine whipPlane: R only
        grid.append(row)
    rope_tiles.append(tiles_from_grid(grid, 8, 8)[0])

# ---- FIRE ----
fire_tiles = []   # 8 frames x 4 tiles
fire_hashes = []
for i in range(8):
    p = PACK / "assets" / "whip_fire" / f"whipFire{i}.png"
    fire_hashes.append((f"assets/whip_fire/whipFire{i}.png", sha256(p), sz(p)))
    im = Image.open(p)  # P mode: indices direct
    assert im.mode == "P" and im.size == (16, 16), (im.mode, im.size)
    idx = list(im.getdata())  # row-major, length 256
    grid = [idx[y*16:(y+1)*16] for y in range(16)]
    fire_tiles.extend(tiles_from_grid(grid, 16, 16))

# ember: solid 4x4 RGB C0/60/00 (from whip-fire.json native note); word:
EMBER_RGB = (0xC0, 0x60, 0x00)
def rgb_to555(r, g, b): return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)
EMBER_WORD = rgb_to555(*EMBER_RGB)

# VRAM map
VRAM_ROPE = 0x6240
VRAM_ARM = 0x6280
ARM_BLOCK_TILES = sum(len(t) for _, t, _ in blocks)
VRAM_FIRE = VRAM_ARM + ARM_BLOCK_TILES * 32
VRAM_END = VRAM_FIRE + len(fire_tiles) * 32

def chex(bts): return ", ".join(f"0x{b:02X}" for b in bts)
def whex(ws): return ", ".join(f"0x{w:04X}" for w in ws)

# ---- .h/.c ----
hdr = []
hdr.append("/* SPDX-License-Identifier: AGPL-3.0-or-later */")
hdr.append("/* rich_whip_sprites.h - SNES 4bpp whip/arm/flame sprite data.")
hdr.append(" * Source (frozen, read-only): out/session19/ pack.")
hdr.append(" * Every tile byte derives ONLY from the PNGs cited in rich_whip_sprites.c;")
hdr.append(" * palette words derive ONLY from effect_pages.bin banks / whip-fire.json.")
hdr.append(" * port/out/whip_sim RICH_WHIP_TILES (invented handle/link/tip/spark) is")
hdr.append(" * NOT referenced here (RENDER_SEAM.md S3.2 rejection stands).")
hdr.append(" * Physics is untouched: draw positions are fx>>16 / fy>>16 exactly.")
hdr.append(" */")
hdr.append("#ifndef RICH_WHIP_SPRITES_H")
hdr.append("#define RICH_WHIP_SPRITES_H")
hdr.append("")
hdr.append("#include <stdint.h>")
hdr.append("")
hdr.append("/* SNES OBJ palette/CGRAM rows (OBJ pal index in OAM 0x30 flags).")
hdr.append(" * pal0 is reserved for the body (rich_pal, richter_draw.c RichFixPalette).")
hdr.append(" * Whip/arm/flame rows must NOT reuse rich_pal unless indices are remapped;")
hdr.append(" * this header ships native-bank indices (see SPRITE_EXTRACT.md S5). */")
hdr.append("#define RICH_PAL_ARM      1u /* 0x120 PAL_RICHTER */")
hdr.append("#define RICH_PAL_ROPE     2u /* 0x138 normal / 0x160 flame (phased) */")
hdr.append("#define RICH_PAL_ROPE148  3u /* 0x148 brandish hold (unrendered in engine) */")
hdr.append("#define RICH_PAL_FIRE     4u /* 0x170 flame A/B */")
hdr.append("")
hdr.append("/* VRAM tile bases (32 B per 8x8 4bpp tile). Character number = base/32")
hdr.append(" * with VSEL/VADDR stride 0x10 words per tile (0x6240->0x24nn).")
hdr.append(" * Slots 0x6240-0x6270 (4x placeholders) and 0x6280 (1x arm placeholder)")
hdr.append(" * in rich_whip_emit.h are SUPERSEDED by the map below. */")
hdr.append(f"#define RICH_VRAM_ROPE 0x{VRAM_ROPE:04X}u /* 2 tiles */")
hdr.append(f"#define RICH_VRAM_ARM  0x{VRAM_ARM:04X}u /* {ARM_BLOCK_TILES} tiles ({len(blocks)} blocks) */")
hdr.append(f"#define RICH_VRAM_FIRE 0x{VRAM_FIRE:04X}u /* {len(fire_tiles)} tiles (8 frames x 4) */")
hdr.append(f"#define RICH_VRAM_END  0x{VRAM_END:04X}u")
hdr.append("")
hdr.append("/* Rope tiles: index 0 = bank2 pose30 (0x1E, segs 0-6/8-14),")
hdr.append(" * index 1 = bank2 pose31 (0x1F, seg 7 tip). Pivot (-3,-3), 8x8. */")
hdr.append("extern const uint8_t RICH_ROPE_TILES[2][32];")
hdr.append("/* Arm blocks: 9 unique PNG sets (frames repeat every 9); frame table")
hdr.append(" * maps 1..27 -> block + pivot/size + trim. */")
hdr.append(f"#define RICH_ARM_BLOCK_COUNT {len(blocks)}")
hdr.append(f"extern const uint8_t RICH_ARM_TILES[{len(blocks)}][32]; /* blocks concatenated below in .c */")
hdr.append("/* Per-frame: block id, tile count, pivotDraw, sizeDraw, trimTop (0/1). */")
hdr.append("typedef struct { uint8_t block, tileCount, trimTop; int8_t pivotX, pivotY; uint8_t w, h; } RichArmFrame;")
hdr.append("extern const RichArmFrame RICH_ARM_FRAME[28]; /* [0] unused */")
hdr.append("/* Fire frames 0..7: first tile of the 2x2 quad (mirrors baked in PNG). */")
hdr.append("typedef struct { uint8_t tileFirst; uint8_t tileCount; int8_t pivotX, pivotY; uint16_t clut, tpage; uint8_t u0, v0; } RichFireFrame;")
hdr.append("extern const RichFireFrame RICH_FIRE_FRAME[8];")
hdr.append(f"extern const uint8_t RICH_FIRE_TILES[{len(fire_tiles)}][32];")
hdr.append("")
hdr.append("/* Native palettes (BGR555, STP bit15 stripped for SNES CGRAM;")
hdr.append(" * index 0 is the transparent colour, keyed on pixel value 0). */")
hdr.append("extern const uint16_t RICH_PAL_0120[16]; /* effect_pages.bin 0x40400 */")
hdr.append("extern const uint16_t RICH_PAL_0138[16]; /* effect_pages.bin 0x40700 */")
hdr.append("extern const uint16_t RICH_PAL_0148[16]; /* effect_pages.bin 0x40900 */")
hdr.append("extern const uint16_t RICH_PAL_0160[5][16]; /* whip-fire.json ropePhaseCluts */")
hdr.append("extern const uint16_t RICH_PAL_0170[2][16]; /* whip-fire.json flameCluts A/B */")
hdr.append("/* Ember solid (PRIM_TILE_ALT 1x1, no texture): word + draw params. */")
hdr.append(f"#define RICH_EMBER_WORD 0x{EMBER_WORD:04X}u /* C0/60/00 */")
hdr.append("")
hdr.append("/* Connector: PRIM_LINE_G2, line-only (NO texture bytes exist). */")
hdr.append("/* Per tick (pl_whip.c L467-478): x0=fx>>16, y0=fy>>16,")
hdr.append(" * x1=prevX>>16, y1=prevY>>16 (seg -> previous). */")
hdr.append("typedef struct { uint8_t r0,g0,b0,r1,g1,b1; uint16_t drawMode; } RichLinePrim;")
hdr.append("extern const RichLinePrim RICH_WHIP_CONNECTOR; /* r0=7F r1=1F, priority PLAYER+2 (+4 in pose 4) */")
hdr.append("")
hdr.append("#endif /* RICH_WHIP_SPRITES_H */")
hdr.append("")

c = []
c.append("/* SPDX-License-Identifier: AGPL-3.0-or-later */")
c.append("/* rich_whip_sprites.c - generated from frozen session19 pack. */")
c.append("/* Do NOT hand-edit tile bytes; regenerate (gen_tiles.py) or mark BLOCKED. */")
c.append('#include "rich_whip_sprites.h"')
c.append("")
def emit_palette(name, words, src):
    c.append(f"/* {src} */")
    c.append(f"const uint16_t {name}[16] = {{")
    for i in range(0, 16, 4):
        c.append("  " + whex(words[i:i+4]) + ("," if i < 12 else ""))
    c.append("};")
    c.append("")
emit_palette("RICH_PAL_0120", ARM_WORDS_SNES, "0x120 PAL_RICHTER, effect_pages.bin file 0x40400 (262144+32*32), STP stripped")
emit_palette("RICH_PAL_0138", [w & 0x7FFF for w in PAL[0x138][0]], "0x138 normal rope, effect_pages.bin file 0x40700; == whip-fire.json normalClut, STP stripped")
emit_palette("RICH_PAL_0148", [w & 0x7FFF for w in PAL[0x148][0]], "0x148 brandish, effect_pages.bin file 0x40900, STP stripped")
c.append("/* 0x160 flame rope: whip-fire.json ropePhaseCluts == engine.js WHIP_FIRE_WORDS L524-530 */")
c.append("const uint16_t RICH_PAL_0160[5][16] = {")
for p in range(5):
    c.append("  {" + whex([w & 0x7FFF for w in ROPE_PHASES[p]]) + "},")
c.append("};")
c.append("")
c.append("/* 0x170 flame: whip-fire.json flameCluts A=DRA 0x368D4 B=DRA 0x368F4 */")
c.append("const uint16_t RICH_PAL_0170[2][16] = {")
for p in range(2):
    c.append("  {" + whex([w & 0x7FFF for w in FLAME_CLUTS[p]]) + "},")
c.append("};")
c.append("")
c.append("/* Connector gradient: pl_whip.c L223-228; drawMode L230-231 */")
c.append("const RichLinePrim RICH_WHIP_CONNECTOR = { 0x7F,0x7F,0x7F, 0x1F,0x1F,0x1F, 0x0035u }; /* drawMode 0x35 = DRAW_TPAGE2|DRAW_TPAGE|DRAW_COLORS|DRAW_TRANSP (game.h:79/81/83/84) */")
c.append("")
c.append("/* Rope tiles (SNES 4bpp planar, 8x8, 32 B each) */")
c.append(f"/* [0] pose30 0x1E segs 0-6,8-14; [1] pose31 0x1F seg7. Pivot -3,-3. */")
c.append("const uint8_t RICH_ROPE_TILES[2][32] = {")
for idx in range(2):
    c.append("  {" + chex(rope_tiles[idx]) + "},")
c.append("};")
c.append("")
# ARM tiles: emit as flat concatenation with block comments. Header declares [blocks][32]?? fix: flat is [N][32].
# Correct header decl to flat [N][32]:
# (rewrite header entry count to total tiles)
total_arm_tiles = ARM_BLOCK_TILES
# flatten blocks in order
c.append(f"/* Arm tiles: {len(blocks)} blocks ({total_arm_tiles} tiles total). */")
flat_arm = []
for bi, (key, tiles, frames) in enumerate(blocks):
    flat_arm.extend(tiles)
c.append(f"const uint8_t RICH_ARM_TILES[{total_arm_tiles}][32] = {{")
pos = 0
for bi, (key, tiles, frames) in enumerate(blocks):
    c.append(f"  /* block {bi} frames {frames} tiles[{pos}] */")
    for t in tiles:
        c.append("  {" + chex(t) + "},")
    pos += len(tiles)
c.append("};")
c.append("")
# map frame->block and tile count & vram offsets need block tile start
block_start = {}
off = 0
for bi, (key, tiles, frames) in enumerate(blocks):
    block_start[bi] = off
    off += len(tiles)
c.append("const uint8_t RICH_ARM_BLOCK_TILE_START[9] = {")
for bi, (key, tiles, frames) in enumerate(blocks):
    c.append(f"  {block_start[bi]}, /* block {bi} frames {frames} */")
c.append("};")
c.append("")
c.append("/* Arm frames: [frame] = {block, tileCount, trimTop, pivotX, pivotY, w, h} (h=15 rows in 16-row tiles) */")
c.append("const RichArmFrame RICH_ARM_FRAME[28] = {")
c.append("  {0,0,0, 0,0, 0,0}, /* [0] unused (animCurFrame 0 dummy) */")
frame_block = {}
frame_tiles_count = {}
for bi, (key, tiles, frames) in enumerate(blocks):
    for f in frames:
        frame_block[f] = bi
        frame_tiles_count[f] = len(tiles)
for f in range(1, 28):
    pv = ARM_PIVOT[f]
    c.append(f"  {{{frame_block[f]},{frame_tiles_count[f]},{1 if f in TRIM else 0}, {pv[0]},{pv[1]}, {pv[2]},{pv[3]}}}, /* frame {f} */")
c.append("};")
c.append("")
c.append(f"/* Fire tiles: 8 frames x 4 tiles (2x2 quads). Frames 1/3/5/7 are baked mirrors (PNG bytes). */")
c.append(f"const uint8_t RICH_FIRE_TILES[{len(fire_tiles)}][32] = {{")
for i, t in enumerate(fire_tiles):
    c.append("  {" + chex(t) + "}," + f" /* frame {i//4} tile {i%4} */")
c.append("};")
c.append("")
c.append("const RichFireFrame RICH_FIRE_FRAME[8] = {")
for i in range(8):
    fr = WF["frames"][i]
    c.append(f"  {{{i*4},4, -8,-10, 0x{fr['clut'][2:]}, 0x{fr['tpage'][2:]}, {fr['u0']},{fr['v0']}}}, /* pose {fr['pose']} dra {fr['draFileOff']} */")
c.append("};")
c.append("")

# fix header: ARM_TILES decl should be flat [total][32]
hdr_txt = "\n".join(hdr)
hdr_txt = hdr_txt.replace(
    f"extern const uint8_t RICH_ARM_TILES[{len(blocks)}][32]; /* blocks concatenated below in .c */",
    f"extern const uint8_t RICH_ARM_TILES[{total_arm_tiles}][32]; /* {len(blocks)} blocks flattened, see RICH_ARM_FRAME */")
# add tile-start table decl
hdr_txt = hdr_txt.replace(
    "extern const RichArmFrame RICH_ARM_FRAME[28];",
    "extern const uint8_t RICH_ARM_BLOCK_TILE_START[9]; /* flat index of each block */\nextern const RichArmFrame RICH_ARM_FRAME[28];")
(OUT / "rich_whip_sprites.h").write_bytes(hdr_txt.replace("\n", "\r\n").encode("utf-8"))
(OUT / "rich_whip_sprites.c").write_bytes("\n".join(c).replace("\n", "\r\n").encode("utf-8"))
print("wrote h/c; arm blocks", len(blocks), "tiles", total_arm_tiles, "fire", len(fire_tiles), "vram", hex(VRAM_ROPE), hex(VRAM_ARM), hex(VRAM_FIRE), hex(VRAM_END))
print("arm palette off", hex(ARM_OFF), "138 off", hex(PAL[0x138][1]), "148 off", hex(PAL[0x148][1]))
print("blocks:", [(b[2], len(b[1])) for b in blocks])
