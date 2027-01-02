#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generate rich_holy_extra_art.c/.h (Holy Water flame/glass tiles).

BYO-media kit version.  Reads ONLY the pack given by --pack:
  <pack>/assets/effect_pages.bin
    page 11 = bytes[11*8192 : 12*8192]   (64 bytes/row, low nibble = left
                                          pixel; 128x128 nibbles)
    CLUT bank 0x1B0 at 262144 + (0x1B0 - 0x100) * 32  (32 bytes)

Writes to --out:
  rich_holy_extra_art.c / .h   (CRLF line endings, matching golden)

Bake recipe (research_w9_holy_hydro.md SS5.4):
  Per phase p = 0..7 (UV table D_80155D9C; texX/texY below) and slice
  i = 0..3 (GT4 quad top->bottom):
    tile16(tx, ty) = crop(cx = (27 - 7i) - (ty*7 >> 4), cy = tx)
  with crop origin pageX = texX - 28, pageY = texY, then split into
  TL/TR/BL/BR SNES 4bpp tiles.  Phases 0..3 use texX=28, texY=16*p;
  phases 4..7 use texX=60, texY=16*(p-4).
  Slice 0 only: texel colour scaled by ty/15 (per 5-bit channel,
  integer floor: c*ty//15) and remapped to the nearest CLUT 0x1B0
  colour at 5-bit (index 0 excluded, ties to the lowest index).
  Slices 1..3 use the page nibble index directly.

  Glass: the 4 offset-table triangles (D_80155D64) rasterised into
  8x8 tiles with the carrier at tile centre (4, 4); a pixel is filled
  iff its integer lattice point lies inside (inclusive) the triangle.
  Shade 0 = dim = CLUT 0x1B0 index 10, shade 1 = bright = index 1.

Palette indices are CLUT 0x1B0 indices; no per-flame tint bake
(accepted Agunea-style deviation, research SS5.4).

The generated .c/.h header comments are reproduced verbatim from
the golden files (they describe the original bake provenance); this
generator itself reads nothing beyond the pack file above.

Usage:
  python tools/gen/gen_holy_extra_art.py --pack <pack_dir> --out <out_dir>
"""
import argparse
import hashlib
import struct
import sys
from pathlib import Path


def _parse_args():
    ap = argparse.ArgumentParser(
        description="Generate rich_holy_extra_art.c/.h from a BYO-media pack.")
    ap.add_argument("--pack", required=True, type=Path,
                    help="pack dir containing assets/effect_pages.bin")
    ap.add_argument("--out", required=True, type=Path,
                    help="output dir for rich_holy_extra_art.c/.h")
    return ap.parse_args()


ARGS = _parse_args()
PACK = ARGS.pack
EP_PATH = PACK / "assets" / "effect_pages.bin"
OUT = ARGS.out
if not EP_PATH.exists():
    sys.exit("error: missing required pack input: %s" % EP_PATH)
OUT.mkdir(parents=True, exist_ok=True)

EP = EP_PATH.read_bytes()
if len(EP) != 270336:
    sys.exit("error: %s: expected 270336 bytes, got %d" % (EP_PATH, len(EP)))

PAGE11 = EP[11 * 8192:12 * 8192]
if len(PAGE11) != 8192:
    sys.exit("error: effect_pages.bin too short for page 11")

CLUT_OFF = 262144 + (0x1B0 - 0x100) * 32
CLUT_WORDS = list(struct.unpack("<16H", EP[CLUT_OFF:CLUT_OFF + 32]))


def _q5(word):
    word &= 0x7FFF
    return (word & 31, (word >> 5) & 31, (word >> 10) & 31)


PAL_Q5 = [_q5(w) for w in CLUT_WORDS]

# Phase UV origins (texX, texY): phases 0..3 at x=28, phases 4..7 at x=60.
PHASES = [(28, 0), (28, 16), (28, 32), (28, 48),
          (60, 0), (60, 16), (60, 32), (60, 48)]

# Glass offset table: [x0, y0, x1, y1, x2, y2] per shape (research SS5.4).
GLASS_OFFSETS = [
    [2, -2, 0, -4, 0, 0],
    [-3, -3, -1, 1, 2, 0],
    [-4, -3, 2, -2, -2, 2],
    [-1, 0, 0, -4, 3, 3],
]
GLASS_DIM_INDEX = 10
GLASS_BRIGHT_INDEX = 1


def decode_page(data):
    """8192 B PSX 4bpp page -> 128x128 nibbles, low nibble = left pixel."""
    if len(data) != 8192:
        sys.exit("error: page decode: expected 8192 bytes, got %d" % len(data))
    grid = [[0] * 128 for _ in range(128)]
    for i, byte in enumerate(data):
        y = i // 64
        x = (i % 64) * 2
        grid[y][x] = byte & 0x0F
        grid[y][x + 1] = (byte >> 4) & 0x0F
    return grid


PAGE = decode_page(PAGE11)


def nearest_pal_index(rgb_q5):
    """Nearest CLUT 0x1B0 index in 1..15 at 5-bit; ties -> lowest index."""
    best_i, best_d = None, None
    for i in range(1, 16):
        col = PAL_Q5[i]
        dist = ((rgb_q5[0] - col[0]) ** 2 + (rgb_q5[1] - col[1]) ** 2
                + (rgb_q5[2] - col[2]) ** 2)
        if best_d is None or dist < best_d:
            best_i, best_d = i, dist
    return best_i


def flame_tile16(phase, slice_i):
    tex_x, tex_y = PHASES[phase]
    origin_x = tex_x - 28
    grid = [[0] * 16 for _ in range(16)]
    for ty in range(16):
        for tx in range(16):
            cx = (27 - 7 * slice_i) - ((ty * 7) >> 4)
            cy = tx
            px = origin_x + cx
            py = tex_y + cy
            if not (0 <= px < 128 and 0 <= py < 128):
                sys.exit("error: flame bake out of page bounds: phase %d "
                         "slice %d -> (%d,%d)" % (phase, slice_i, px, py))
            nib = PAGE[py][px]
            if slice_i == 0 and nib != 0:
                scaled = tuple(c * ty // 15 for c in PAL_Q5[nib])
                grid[ty][tx] = nearest_pal_index(scaled)
            else:
                grid[ty][tx] = nib
    return grid


def encode_tile(sub):
    """8x8 palette indices -> 32 B SNES 4bpp planar."""
    out = bytearray(32)
    for r in range(8):
        p0 = p1 = p2 = p3 = 0
        for x in range(8):
            v = sub[r][x]
            if not 0 <= v <= 15:
                sys.exit("error: palette index out of range: %d" % v)
            bit = 7 - x
            p0 |= ((v >> 0) & 1) << bit
            p1 |= ((v >> 1) & 1) << bit
            p2 |= ((v >> 2) & 1) << bit
            p3 |= ((v >> 3) & 1) << bit
        out[2 * r] = p0
        out[2 * r + 1] = p1
        out[16 + 2 * r] = p2
        out[17 + 2 * r] = p3
    return bytes(out)


def split16(grid):
    """16x16 index grid -> [TL, TR, BL, BR] 32-byte SNES tiles."""
    out = []
    for oy, ox in ((0, 0), (0, 8), (8, 0), (8, 8)):
        sub = [row[ox:ox + 8] for row in grid[oy:oy + 8]]
        out.append(encode_tile(sub))
    return out


def _cross(ax, ay, bx, by, cx, cy):
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)


def glass_tile(shape, shade):
    o = GLASS_OFFSETS[shape]
    verts = [(4 + o[0], 4 + o[1]), (4 + o[2], 4 + o[3]), (4 + o[4], 4 + o[5])]
    index = GLASS_DIM_INDEX if shade == 0 else GLASS_BRIGHT_INDEX
    (ax, ay), (bx, by), (cx, cy) = verts
    grid = [[0] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            d1 = _cross(ax, ay, bx, by, x, y)
            d2 = _cross(bx, by, cx, cy, x, y)
            d3 = _cross(cx, cy, ax, ay, x, y)
            has_neg = d1 < 0 or d2 < 0 or d3 < 0
            has_pos = d1 > 0 or d2 > 0 or d3 > 0
            if not (has_neg and has_pos):
                grid[y][x] = index
    return encode_tile(grid)


def _hex_row(payload):
    return ", ".join("0x%02X" % b for b in payload)


H_LINES = [
    "/* rich_holy_extra_art.h - rebuilt Holy Water flame/glass tiles.",
    " *",
    " * Generated offline from the N3 bundle disc bytes",
    " * (flame_page11_raw.bin / flame_strip_60x64_indices.bin, strip rect",
    " * page [0,0,60,64], CLUT 0x1B0 = holy_water_pal[1]) following",
    " * research_w9_holy_hydro.md SS5.4 bake recipe.  The W3 28x16 flame",
    " * crops in rich_subweapon_art.c are incomplete (wrong geometry); these",
    " * tiles are the transposed GT4 slice bakes.  Do not hand-edit; regenerate",
    " * from the strip with the recipe in the .c header.",
    " *",
    " * rich_holy_flame_tiles[phase*4+slice][quad]: phase = global tick&7",
    " * (0..7), slice = GT4 quad 0..3 top->bottom, quad = TL,TR,BL,BR 8x8",
    " * SNES 4bpp tiles of one 16x16 entry.",
    " * rich_holy_glass_tiles[shape*2+shade]: shape 0..3 (glass offset",
    " * table), shade 0 = dim (pal[1] idx10), 1 = bright (pal[1] idx1).",
    " */",
    "#ifndef RICH_HOLY_EXTRA_ART_H",
    "#define RICH_HOLY_EXTRA_ART_H",
    "",
    "#include <stdint.h>",
    "",
    "extern const uint8_t rich_holy_flame_tiles[32][4][32];",
    "extern const uint8_t rich_holy_glass_tiles[8][32];",
    "",
    "#endif /* RICH_HOLY_EXTRA_ART_H */",
]

C_HEAD = [
    "/* rich_holy_extra_art.c - rebuilt Holy Water flame/glass tiles.",
    " *",
    " * Generated offline (python3) from N3 disc bytes",
    " * flame_strip_60x64_indices.bin (== flame_page11_raw.bin decoded",
    " * at page [0,0,60,64], 64B/row low-nibble-left; cross-checked",
    " * byte-identical to the packed strip).  Bake per phase p",
    " * (UV table D_80155D9C) and slice i (GT4 quad top->bottom):",
    " *   tile16(tx,ty) = crop(cx = (27-7i) - (ty*7>>4), cy = tx)",
    " * with crop origin pageX = texX-28, pageY = texY, then split",
    " * into TL/TR/BL/BR SNES 4bpp tiles.  Slice 0 only: texel",
    " * colour scaled by ty/15 (prim0 top verts RGB 0) and remapped",
    " * to the nearest holy_water_pal[1] colour (idx 0 excluded).",
    " * Glass: offset-table triangles at carrier tile centre (4,4),",
    " * dim = pal[1] idx10, bright = pal[1] idx1 (verify C10).",
    " * Palette indices are CLUT 0x1B0 indices; no per-flame tint",
    " * bake (native means R~0x4F G~0x8F B~0xAE vs neutral: accepted",
    " * Agunea-style deviation, research SS5.4).",
    " * Do not hand-edit. */",
    '#include "rich_holy_extra_art.h"',
    "",
    "/* [phase*4+slice][TL,TR,BL,BR] 16x16 flame slice groups. */",
    "const uint8_t rich_holy_flame_tiles[32][4][32] = {",
]


def build_texts():
    c_lines = list(C_HEAD)
    for phase in range(8):
        for slice_i in range(4):
            c_lines.append("  /* phase %d slice %d */" % (phase, slice_i))
            c_lines.append("  {")
            for payload in split16(flame_tile16(phase, slice_i)):
                c_lines.append("    { %s }," % _hex_row(payload))
            c_lines.append("  },")
    c_lines.append("};")
    c_lines.append("")
    c_lines.append("/* [shape*2+shade] 8x8 glass shard tiles; shade 0=dim 1=bright. */")
    c_lines.append("const uint8_t rich_holy_glass_tiles[8][32] = {")
    for shape in range(4):
        for shade, shade_name in ((0, "dim"), (1, "bright")):
            c_lines.append("  { %s }, /* shape %d %s */"
                           % (_hex_row(glass_tile(shape, shade)), shape, shade_name))
    c_lines.append("};")
    h_text = "\r\n".join(H_LINES) + "\r\n"
    c_text = "\r\n".join(c_lines) + "\r\n"
    return h_text, c_text


def main():
    h_text, c_text = build_texts()
    for name, text in (("rich_holy_extra_art.h", h_text),
                       ("rich_holy_extra_art.c", c_text)):
        path = OUT / name
        path.write_bytes(text.encode("utf-8"))
        print("%s: %d bytes sha256 %s"
              % (name, path.stat().st_size,
                 hashlib.sha256(path.read_bytes()).hexdigest()))


if __name__ == "__main__":
    main()
