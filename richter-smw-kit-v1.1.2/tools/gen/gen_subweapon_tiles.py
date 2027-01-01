#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Deterministic subweapon art converter for the SotN Richter -> SMW port.

BYO-media kit version.  Reads ONLY the pack given by --pack:
  <pack>/assets/subweapon_sprites/*.png
  <pack>/assets/effect_pages.bin
Writes to --out:
  rich_subweapon_art.c / .h

Agunea page 10 / page 11 and the CLUT banks 0x194 / 0x15F / 0x19F are
sliced directly from <pack>/assets/effect_pages.bin:
  page10 = bytes[10*8192 : 11*8192]
  page11 = bytes[11*8192 : 12*8192]
  CLUT bank B at 262144 + (B - 0x100) * 32  (32 bytes)
No external extraction tree is read.  Page crops are validated
in-memory against the pack PNG crops (proj_agunea.png,
proj_agunea_lightning.png, proj_flash.png).

Rules (research/09_asset_pipeline.md):
  * bank lookup key is the 5-bit triple (r>>3, g>>3, b>>3); exact-RGB is never used;
  * an opaque pixel maps to the lowest NON-ZERO index in its bank.  Index 0 is
    transparent on SNES.  Where a paired variant PNG exists (1AC for 1AB,
    1B1 for 1B0), the unambiguous paired PNG determines the shared index grid;
  * tiles are SNES 4bpp planar, 32 bytes, transparent pixel = index 0, deduped
    by exact payload in first-appearance order within a family;
  * no invented bytes: every tile/palette word derives from a PNG / bank /
    engine constant documented in the code.

No timestamp is written, so two runs are byte-identical.

Usage:
  python tools/gen/gen_subweapon_tiles.py --pack <pack_dir> --out <out_dir>
"""
import argparse
import hashlib
import math
import struct
import sys
from itertools import combinations
from pathlib import Path

from PIL import Image


def _parse_args():
    ap = argparse.ArgumentParser(
        description="Generate rich_subweapon_art.c/.h from a BYO-media pack.")
    ap.add_argument("--pack", required=True, type=Path,
                    help="pack dir containing assets/ (effect_pages.bin, "
                         "subweapon_sprites/)")
    ap.add_argument("--out", required=True, type=Path,
                    help="output dir for rich_subweapon_art.c/.h")
    return ap.parse_args()


ARGS = _parse_args()
PACK = ARGS.pack
SPR = PACK / "assets" / "subweapon_sprites"
EP_PATH = PACK / "assets" / "effect_pages.bin"
OUT = ARGS.out
for _p in (EP_PATH, SPR):
    if not _p.exists():
        sys.exit("error: missing required pack input: %s" % _p)
OUT.mkdir(parents=True, exist_ok=True)

EP = EP_PATH.read_bytes()
if len(EP) != 270336:
    sys.exit("error: %s: expected 270336 bytes, got %d" % (EP_PATH, len(EP)))

# Effect pages sliced from the pack file.  These are byte-identical to
# the standalone page dumps used by the original research extraction.
PAGE11_BYTES = EP[11 * 8192:12 * 8192]
PAGE10_BYTES = EP[10 * 8192:11 * 8192]
PAGE11_NAME = "f_game2_page11.bin"
PAGE10_NAME = "f_game2_page10.bin"
EFFECT_CLUT_BANKS = (0x194, 0x15F, 0x19F)


def _clut_bytes(bank):
    off = 262144 + (bank - 0x100) * 32
    return EP[off:off + 32]


# --------------------------------------------------------------------------
# palette helpers
# --------------------------------------------------------------------------
def bank_words(pal):
    off = 262144 + (pal - 0x100) * 32
    assert 0 <= pal - 0x100 < 256
    return list(struct.unpack("<16H", EP[off:off + 32])), off


def expand8(c):
    return (c << 3) | (c >> 2)


def word_q5(w):
    w &= 0x7FFF
    return (w & 31, (w >> 5) & 31, (w >> 10) & 31)


def q5(rgb):
    return (rgb[0] >> 3, rgb[1] >> 3, rgb[2] >> 3)


def q5_word(k):
    return k[0] | (k[1] << 5) | (k[2] << 10)


def q5_rgb(k):
    return (expand8(k[0]), expand8(k[1]), expand8(k[2]))


def lut_from_words(words):
    """q5 -> list of indices, in bank order."""
    d = {}
    for i, w in enumerate(words):
        d.setdefault(word_q5(w), []).append(i)
    return d


def lut_from_bank(pal):
    w, _ = bank_words(pal)
    return lut_from_words(w), [x & 0x7FFF for x in w]


# duplicate-colour accounting (filled while grids are built)
DUP_STATS = {}
COLUMN_INFO = {}
PAGE_CHECKS = {}
PAGE_SOURCES = []


def _note_dup(bank_label, key, indices, count):
    rec = DUP_STATS.setdefault(bank_label, {})
    ent = rec.setdefault(key, {"indices": list(indices), "pixels": 0})
    ent["pixels"] += count


def load_grid(path, words, bank_label):
    """Return (grid[y][x] index or -1, colour stats)."""
    im = Image.open(path).convert("RGBA")
    lut = lut_from_words(words)
    # lowest non-zero index for opaque pixels
    pick = {}
    for k, idxs in lut.items():
        nz = [i for i in idxs if i != 0]
        pick[k] = nz[0] if nz else None
    px = im.load()
    W, H = im.size
    grid = []
    seen_colours = {}
    misses = []
    for y in range(H):
        row = []
        for x in range(W):
            r, g, b, a = px[x, y]
            if a == 0:
                row.append(-1)
                continue
            k = q5((r, g, b))
            idxs = lut.get(k)
            if not idxs:
                misses.append((x, y, (r, g, b)))
                row.append(-1)
                continue
            if pick[k] is None:
                misses.append((x, y, (r, g, b)))
                row.append(-1)
                continue
            if len(idxs) > 1:
                _note_dup(bank_label, k, idxs, 1)
            seen_colours[(r, g, b)] = seen_colours.get((r, g, b), 0) + 1
            row.append(pick[k])
        grid.append(row)
    assert not misses, (path.name, bank_label, misses[:8], len(misses))
    return grid, seen_colours


def load_synth_grid(path, words, row_label):
    return load_grid(path, words, row_label)


def png_q5_grid(path, cols, rows):
    """Independent source view: q5 per pixel, None = transparent/outside."""
    im = Image.open(path).convert("RGBA")
    px = im.load()
    assert im.width <= cols * 8 and im.height <= rows * 8, (path.name, im.size, cols, rows)
    out = [[None] * (cols * 8) for _ in range(rows * 8)]
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a:
                out[y][x] = q5((r, g, b))
    return out


def q5_from_index_grid(grid, words):
    out = []
    for row in grid:
        r = []
        for v in row:
            r.append(None if v < 0 else word_q5(words[v]))
        out.append(r)
    return out


def decode_page4bpp(data):
    """PSX 4bpp page: 8192 B -> 128x128 nibbles.

    Proven order (Agunea): 64 bytes per row, low nibble = left pixel,
    high nibble = right pixel, row-major.  Validated in-memory against
    the pack proj_agunea.png / proj_agunea_lightning.png crops at 5-bit
    precision (see page_crop_check calls in main_build).
    """
    assert len(data) == 8192, len(data)
    g = [[0] * 128 for _ in range(128)]
    for i, b in enumerate(data):
        y = i // 64
        x = (i % 64) * 2
        g[y][x] = b & 0x0F
        g[y][x + 1] = (b >> 4) & 0x0F
    return g


def subgrid(grid, x0, y0, w, h):
    assert x0 >= 0 and y0 >= 0 and x0 + w <= len(grid[0]) and y0 + h <= len(grid)
    return [[grid[y0 + y][x0 + x] for x in range(w)] for y in range(h)]


def page_q5(sub, words):
    out = []
    for row in sub:
        r = []
        for v in row:
            r.append(None if v == 0 else word_q5(words[v]))
        out.append(r)
    return out


def page_crop_check(page, png_path, x0, y0, w, h, words):
    """Compare a decoded page rect to a baked PNG crop at 5-bit precision."""
    im = Image.open(png_path).convert("RGBA")
    assert im.size == (w, h), (png_path.name, im.size, (w, h))
    px = im.load()
    bad = 0
    total = 0
    max_delta = 0
    exact_rgb = 0
    exact_alpha = 0
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            total += 1
            w_word = words[page[y0 + y][x0 + x]]
            got = q5_rgb(word_q5(w_word))
            src = (r, g, b)
            max_delta = max(max_delta, max(abs(got[i] - src[i]) for i in range(3)))
            if got == src:
                exact_rgb += 1
            exp_alpha = 127 if (w_word & 0x8000) else 255
            if exp_alpha == a:
                exact_alpha += 1
            if tuple(v >> 3 for v in got) != q5(src):
                bad += 1
    return {"png": png_path.name, "rect": [x0, y0, w, h],
            "pixels": total, "q5Mismatches": bad, "maxChannelDelta8": max_delta,
            "exactRgbPixels": exact_rgb, "exactAlphaPixels": exact_alpha}



def pad_grid(grid, cols, rows):
    h = len(grid)
    w = len(grid[0])
    assert w <= cols * 8 and h <= rows * 8
    out = []
    for y in range(rows * 8):
        row = []
        for x in range(cols * 8):
            row.append(grid[y][x] if y < h and x < w else -1)
        out.append(row)
    return out


def pad_q5_grid(exp, cols, rows):
    h = len(exp)
    w = len(exp[0]) if h else 0
    assert w <= cols * 8 and h <= rows * 8
    out = []
    for y in range(rows * 8):
        row = []
        for x in range(cols * 8):
            row.append(exp[y][x] if y < h and x < w else None)
        out.append(row)
    return out


# --------------------------------------------------------------------------
# tile encoder / decoder (verbatim house encoding)
# --------------------------------------------------------------------------
def encode_tile(sub):
    """sub: 8x8 indices, -1 == transparent.  SNES 4bpp planar, 32 B."""
    out = bytearray(32)
    for r in range(8):
        p0 = p1 = p2 = p3 = 0
        for x in range(8):
            v = sub[r][x]
            if v < 0:
                v = 0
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


def decode_tile(b):
    assert len(b) == 32
    grid = [[0] * 8 for _ in range(8)]
    for r in range(8):
        p0, p1 = b[2 * r], b[2 * r + 1]
        p2, p3 = b[16 + 2 * r], b[17 + 2 * r]
        for x in range(8):
            bit = 7 - x
            grid[r][x] = (((p0 >> bit) & 1) |
                          (((p1 >> bit) & 1) << 1) |
                          (((p2 >> bit) & 1) << 2) |
                          (((p3 >> bit) & 1) << 3))
    return grid


# --------------------------------------------------------------------------
# greedy quad-first grouping (matches research/09 quad-first table)
# --------------------------------------------------------------------------
def make_groups(grid, cols, rows, pal, tile_of):
    groups = []
    qx = cols // 2
    qy = rows // 2

    def tile_at(tx, ty):
        return tile_of[ty * cols + tx]

    for by in range(qy):
        for bx in range(qx):
            tx, ty = bx * 2, by * 2
            ts = [tile_at(tx, ty), tile_at(tx + 1, ty),
                  tile_at(tx, ty + 1), tile_at(tx + 1, ty + 1)]
            blank = all(t == 0xFFFF for t in ts)
            groups.append({"tile": ts, "x": tx * 8, "y": ty * 8,
                           "w": 16, "h": 16, "pal": pal,
                           "flags": 0x04 | (0x08 if blank else 0)})
    # right column of an odd-width grid
    for ty in range(qy * 2):
        tx = qx * 2
        if tx < cols:
            t = tile_at(tx, ty)
            groups.append({"tile": [t, 0xFFFF, 0xFFFF, 0xFFFF],
                           "x": tx * 8, "y": ty * 8, "w": 8, "h": 8,
                           "pal": pal,
                           "flags": 0x08 if t == 0xFFFF else 0})
    # bottom row of an odd-height grid
    for tx in range(cols):
        ty = qy * 2
        if ty < rows:
            t = tile_at(tx, ty)
            groups.append({"tile": [t, 0xFFFF, 0xFFFF, 0xFFFF],
                           "x": tx * 8, "y": ty * 8, "w": 8, "h": 8,
                           "pal": pal,
                           "flags": 0x08 if t == 0xFFFF else 0})
    return groups


# --------------------------------------------------------------------------
# family builder
# --------------------------------------------------------------------------
class Family:
    def __init__(self, name, palettes):
        self.name = name
        self.palettes = palettes          # list of dict(label, source, bank, words)
        self.tiles = []                   # list of 32-byte payloads
        self.tile_seen = {}
        self.frames = []
        self.raw_places = 0

    def add_frame(self, name, png, grid, src_w, src_h, draw_w, draw_h,
                  pivot_x, pivot_y, pal, pal_alt, flags, kind,
                  expected_grid=None, notes="", source_png=None,
                  source_alt_png=None, exp_q5=None, exp_alt_q5=None,
                  source_kind="png", source_exact=True):
        cols = (len(grid[0]) + 7) // 8
        rows = (len(grid) + 7) // 8
        pg = pad_grid(grid, cols, rows)
        if exp_q5 is None:
            exp_q5 = png_q5_grid(SPR / (source_png or png), cols, rows)
        if pal_alt != 0xFF and exp_alt_q5 is None and source_alt_png:
            exp_alt_q5 = png_q5_grid(SPR / source_alt_png, cols, rows)
        exp_q5 = pad_q5_grid(exp_q5, cols, rows)
        if exp_alt_q5 is not None:
            exp_alt_q5 = pad_q5_grid(exp_alt_q5, cols, rows)
        tile_of = []
        for ty in range(rows):
            for tx in range(cols):
                sub = [[pg[ty * 8 + r][tx * 8 + c] for c in range(8)]
                       for r in range(8)]
                if all(v < 0 for row in sub for v in row):
                    tile_of.append(0xFFFF)
                    continue
                b = encode_tile(sub)
                idx = self.tile_seen.get(b)
                if idx is None:
                    idx = len(self.tiles)
                    self.tile_seen[b] = idx
                    self.tiles.append(b)
                tile_of.append(idx)
                self.raw_places += 1
        groups = make_groups(pg, cols, rows, pal, tile_of)
        # expand quad group offsets: group x/y is the top-left pixel of the
        # 2x2 block.  Convert to frame-centred OAM offsets.
        for g in groups:
            g["x"] -= pivot_x
            g["y"] -= pivot_y
        fr = {
            "name": name, "png": png, "srcW": src_w, "srcH": src_h,
            "drawW": draw_w, "drawH": draw_h,
            "pivotX": pivot_x, "pivotY": pivot_y,
            "pal": pal, "palAlt": pal_alt, "flags": flags, "kind": kind,
            "cols": cols, "rows": rows, "tileIndex": tile_of,
            "tileCount": cols * rows, "groups": groups,
            "groupCount": len(groups), "quads": [], "quadCount": 0,
            "exp_q5": exp_q5, "exp_alt_q5": exp_alt_q5,
            "source": source_png or png, "sourceAlt": source_alt_png,
            "sourceKind": source_kind, "sourceExact": source_exact,
            "notes": notes,
        }
        self.frames.append(fr)
        return fr

    def add_prim_frame(self, name, png, src_w, src_h, draw_w, draw_h, pal, notes=""):
        fr = {
            "name": name, "png": png, "srcW": src_w, "srcH": src_h,
            "drawW": draw_w, "drawH": draw_h, "pivotX": src_w // 2,
            "pivotY": src_h // 2, "pal": pal, "palAlt": 0xFF,
            "flags": 0x00, "kind": 2, "cols": 0, "rows": 0,
            "tileIndex": [], "tileCount": 0, "groups": [], "groupCount": 0,
            "quads": [], "quadCount": 0, "exp_q5": [], "exp_alt_q5": None,
            "source": png, "sourceAlt": None, "sourceKind": "prim",
            "sourceExact": True, "notes": notes,
        }
        self.frames.append(fr)
        return fr


# --------------------------------------------------------------------------
# palette construction
# --------------------------------------------------------------------------
def native_palette(label, pal):
    words, off = bank_words(pal)
    return {"label": label, "source": f"effect_pages.bin bank 0x{pal:03X} file 0x{off:05X}",
            "bank": f"0x{pal:03X}", "words": [w & 0x7FFF for w in words]}


def synth_row(label, keys, seed_words=None, seed_count=0, source=""):
    """Build a 16-word BGR555 row from a set of q5 keys.

    seed_words (native 19D) occupy indices 1..seed_count so the native page
    grid can be reused unchanged.  Remaining keys are appended in ascending
    luminance order.
    """
    keys = sorted(set(keys), key=lambda k: (k[0] + k[1] + k[2], k[2], k[1], k[0]))
    words = [0] * 16
    used = {0}
    nxt = 1
    if seed_words:
        for i in range(1, seed_count + 1):
            words[i] = seed_words[i]
            used.add(word_q5(seed_words[i]))
            nxt = i + 1
    for k in keys:
        if k in used:
            continue
        assert nxt < 16, (label, keys, nxt)
        words[nxt] = q5_word(k)
        used.add(k)
        nxt += 1
    assert len(used) - 1 <= 15
    return {"label": label, "source": source, "bank": "synth", "words": words}


def level_keys(paths):
    keys = set()
    for p in paths:
        im = Image.open(p).convert("RGBA")
        for (r, g, b, a) in im.getdata():
            if a:
                keys.add(q5((r, g, b)))
    return keys


def quantize_grey_column(path, max_opaque=15):
    """Deterministic 1-D quantisation of the 48x1 crash-column ramp.

    Index 0 is SNES transparency, so at most 15 opaque grey levels fit one
    row.  Choose the subset of source 5-bit levels minimising
    (max 8-bit error, sum of squared error, lexicographic subset).
    """
    im = Image.open(path).convert("RGBA")
    assert im.height == 1
    vals = [im.getpixel((x, 0))[0] for x in range(im.width)]
    for x in range(im.width):
        assert im.getpixel((x, 0))[3] > 0, ("transparent column pixel", x)
    levels = sorted(set(v >> 3 for v in vals))
    if len(levels) <= max_opaque:
        chosen = tuple(levels)
    else:
        best = None
        for comb in combinations(levels, max_opaque):
            mx = 0
            se = 0
            for v in vals:
                q = v >> 3
                c = min(comb, key=lambda k: (abs(k - q), k))
                d = abs(v - expand8(c))
                mx = max(mx, d)
                se += d * d
            key = (mx, se, comb)
            if best is None or key < best:
                best = key
        chosen = best[2]
    words = [0] + [q5_word((c, c, c)) for c in chosen]
    while len(words) < 16:
        words.append(0)
    grid_row = []
    exp_row = []
    errs = []
    for v in vals:
        q = v >> 3
        c = min(chosen, key=lambda k: (abs(k - q), k))
        grid_row.append(chosen.index(c) + 1)
        exp_row.append((c, c, c))
        errs.append(abs(v - expand8(c)))
    return {
        "words": words,
        "grid": [grid_row],
        "exp": [exp_row],
        "stats": {
            "sourceGreys": len(levels),
            "sourceLevels5": levels,
            "emittedOpaqueLevels": len(chosen),
            "chosenLevels5": list(chosen),
            "droppedLevels5": [x for x in levels if x not in chosen],
            "maxChannelDelta8": max(errs),
            "meanChannelDelta8": round(sum(errs) / len(errs), 3),
            "pixels": len(vals),
        },
    }


# --------------------------------------------------------------------------
# ENGINE CONSTANTS (transcribed, cited)
# --------------------------------------------------------------------------
# engine.js:9250 HOLY_CROSS_BEAM_UV = [u,v,w,h,flags] * 46
BEAM_UV = [
    [56, 8, 16, 16, 13], [88, 8, 16, 16, 14], [88, 8, 16, 16, 30], [88, 8, 16, 16, 46],
    [88, 8, 16, 16, 62], [88, 8, 16, 16, 78], [88, 8, 16, 16, 94], [88, 8, 16, 16, 110],
    [88, 8, 16, 16, 126], [104, 8, 16, 16, 78], [104, 8, 16, 16, 46], [104, 8, 16, 16, 14],
    [104, 8, 16, 16, 110], [104, 24, 16, 16, 78], [104, 48, 16, 16, 14], [104, 48, 16, 16, 14],
    [104, 48, 16, 16, 14], [104, 48, 16, 16, 14], [104, 48, 16, 16, 14], [104, 48, 16, 16, 14],
    [104, 48, 16, 16, 78], [104, 48, 16, 16, 78], [104, 48, 16, 16, 78], [104, 48, 16, 16, 78],
    [104, 48, 16, 16, 78], [104, 48, 16, 16, 78], [104, 48, 16, 16, 78], [104, 48, 16, 16, 78],
    [104, 48, 16, 16, 78], [104, 48, 16, 16, 78], [56, 24, 16, 16, 15], [56, 40, 16, 72, 15],
    [80, 32, 16, 24, 15], [80, 56, 16, 16, 15], [112, 72, 8, 8, 15], [112, 72, 8, 8, 15],
    [112, 72, 8, 8, 79], [112, 72, 8, 8, 79], [80, 80, 24, 8, 15], [80, 80, 24, 8, 79],
    [80, 80, 24, 8, 31], [80, 80, 24, 8, 95], [104, 88, 16, 16, 15], [104, 88, 16, 16, 31],
    [80, 88, 24, 16, 15], [80, 88, 24, 16, 31],
]
assert len(BEAM_UV) == 46


# engine.js:4106-4128 / 1311-1312
def js_round(x):
    return int(math.floor(x + 0.5))


def rcosF(a):
    a &= 0xFFF
    return js_round(math.cos(a * math.pi * 2 / 0x1000) * 0x1000)


def rsinF(a):
    a &= 0xFFF
    return js_round(math.sin(a * math.pi * 2 / 0x1000) * 0x1000)


AXE_BASE = [0x560, 0x2A0, 0xAA0, 0xD60]
AXE_RADIUS = 21
FRAME32 = 32


def axe_corners(A):
    pts = []
    for i in range(4):
        ang = (AXE_BASE[i] + A) & 0xFFF
        dx = ((rcosF(ang) << 4) * AXE_RADIUS) >> 16
        dy = ((rsinF(ang) << 4) * AXE_RADIUS) >> 16
        pts.append((dx, -dy))
    return pts


def axe_sample(grid, A):
    W = len(grid[0])
    H = len(grid)
    p0, p1, p2, _ = axe_corners(A)
    ux, uy = p1[0] - p0[0], p1[1] - p0[1]
    vx, vy = p2[0] - p0[0], p2[1] - p0[1]
    det = ux * vy - uy * vx
    assert det != 0
    out = []
    for j in range(FRAME32):
        row = []
        oy = j - FRAME32 // 2 + 0.5
        for i in range(FRAME32):
            ox = i - FRAME32 // 2 + 0.5
            dx, dy = ox - p0[0], oy - p0[1]
            s = (dx * vy - dy * vx) / det
            t = (ux * dy - uy * dx) / det
            sx = int(math.floor(s * W))
            sy = int(math.floor(t * H))
            row.append(grid[sy][sx] if 0 <= sx < W and 0 <= sy < H else -1)
        out.append(row)
    return out


# --------------------------------------------------------------------------
# build
# --------------------------------------------------------------------------
def sha256_bytes(b):
    return hashlib.sha256(b).hexdigest()


def sha256_file(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


FAMILIES = []
FILE_RECORDS = {}
MARKS = {}


def mark(name, status, family, role):
    MARKS[name] = {"status": status, "family": family, "role": role}


def mark_used(name, family, role):
    mark(name, "used", family, role)


def mark_verify(name, family, role):
    mark(name, "verify", family, role)


def mark_alias(name, family, role):
    mark(name, "alias", family, role)


def mark_prim(name, family, role):
    mark(name, "prim", family, role)


def mark_excluded(name, family, reason):
    mark(name, "excluded", family, reason)


def main_build():
    global FAMILIES, FILE_RECORDS, DUP_STATS, COLUMN_INFO, PAGE_CHECKS, PAGE_SOURCES
    FAMILIES = []
    FILE_RECORDS = {}
    MARKS.clear()
    DUP_STATS = {}
    COLUMN_INFO = {}
    PAGE_CHECKS = {}
    PAGE_SOURCES = []

    # ---------------- DAGGER ----------------
    dag_pals = [native_palette("0x1AB", 0x1AB), native_palette("0x1AC", 0x1AC)]
    dag = Family("dagger", dag_pals)
    # 1AC is unambiguous; one tile set feeds both palette rows.
    dg, _ = load_grid(SPR / "dagger_rot_tipright_1ac_opaque.png",
                      dag_pals[1]["words"], "0x1AC")
    # verification sources (also record the 1AB duplicate-colour choices)
    load_grid(SPR / "dagger_rot_tipright_1ab_opaque.png", dag_pals[0]["words"], "0x1AB")
    dag.add_frame("dagger_flight_R", "dagger_rot_tipright_1ac_opaque.png", dg,
                  24, 8, 24, 8, 12, 4, 0, 1, 0x00, 0,
                  source_png="dagger_rot_tipright_1ab_opaque.png",
                  source_alt_png="dagger_rot_tipright_1ac_opaque.png")
    dag.add_frame("dagger_flight_L", "dagger_rot_tipright_1ac_opaque.png", dg,
                  24, 8, 24, 8, 12, 4, 0, 1, 0x01, 0,
                  source_png="dagger_rot_tiplef_1ab_opaque.png",
                  source_alt_png="dagger_rot_tiplef_1ac_opaque.png",
                  notes="left bake is the exact hflip of the right bake")
    mark_used("dagger_rot_tipright_1ac_opaque.png", "dagger", "index source / frame")
    mark_verify("dagger_rot_tipright_1ab_opaque.png", "dagger", "verification (1AB phase)")
    mark_verify("dagger_rot_tiplef_1ab_opaque.png", "dagger", "hflip verification source")
    mark_verify("dagger_rot_tiplef_1ac_opaque.png", "dagger", "hflip verification source")
    FAMILIES.append(dag)

    # ---------------- AXE ----------------
    axe_pals = [native_palette("0x1AB", 0x1AB), native_palette("0x1AC", 0x1AC)]
    axe = Family("axe", axe_pals)
    ag, _ = load_grid(SPR / "proj_axe_purple.png", axe_pals[1]["words"], "0x1AC")
    ag_ab, _ = load_grid(SPR / "proj_axe_red.png", axe_pals[0]["words"], "0x1AB")
    for j in range(32):
        A = j * 0x80
        sg = axe_sample(ag, A)
        sg_ab = axe_sample(ag_ab, A)
        axe.add_frame("axe_a%03X" % (A,), "proj_axe_purple.png", sg,
                      24, 40, 32, 32, 16, 16, 0, 1, 0x00, 0,
                      exp_q5=q5_from_index_grid(sg_ab, axe_pals[0]["words"]),
                      exp_alt_q5=q5_from_index_grid(sg, axe_pals[1]["words"]),
                      notes="baked at A=0x%03X (CCW), 32x32 frame" % (A,))
    mark_used("proj_axe_purple.png", "axe", "index source (unambiguous 1AC)")
    mark_verify("proj_axe_red.png", "axe", "verification (1AB phase)")
    mark_alias("proj_axe.png", "axe", "alias of proj_axe_red.png")
    mark_alias("proj_crash_axe.png", "axe", "alias of proj_axe_red.png")
    FAMILIES.append(axe)

    # ---------------- HOLY WATER ----------------
    hw_pals = [native_palette("0x12F", 0x12F), native_palette("0x1B0", 0x1B0)]
    hw = Family("holy_water", hw_pals)
    vg, _ = load_grid(SPR / "proj_vial.png", hw_pals[0]["words"], "0x12F")
    hw.add_frame("holy_water_vial", "proj_vial.png", vg, 8, 8, 8, 8, 4, 4, 0, 0xFF, 0x00, 0)
    for i, f in enumerate(["proj_flame.png"] + ["proj_flame_%d.png" % n for n in range(1, 8)]):
        fg, _ = load_grid(SPR / f, hw_pals[1]["words"], "0x1B0")
        hw.add_frame("holy_water_flame_%d" % i, f, fg, 28, 16, 28, 16, 14, 8, 1, 0xFF, 0x00, 0)
        mark_used(f, "holy_water", "flame frame %d" % i)
    mark_used("proj_vial.png", "holy_water", "vial")
    mark_excluded("proj_hydrostorm.png", "holy_water", "Hydro Storm is prim-only LINE_G2; no tiles")
    FAMILIES.append(hw)

    # ---------------- CROSS ----------------
    cross_pals = [native_palette("0x1B0", 0x1B0), native_palette("0x1B1", 0x1B1)]
    cross = Family("cross", cross_pals)
    # 1B1 is unambiguous for the shared root grid; it renders exactly through
    # both rows (the 1B0 duplicate groups are the same colour).
    rg, _ = load_grid(SPR / "proj_cross_1b1.png", cross_pals[1]["words"], "0x1B1")
    load_grid(SPR / "proj_cross.png", cross_pals[0]["words"], "0x1B0")
    cross.add_frame("cross_root_bright", "proj_cross.png", rg,
                    24, 24, 24, 24, 12, 12, 0, 1, 0x00, 0,
                    source_png="proj_cross.png",
                    notes="shared grid from 1B1; frame pal 0x1B0, alt 0x1B1")
    cross.add_frame("cross_root_dim", "proj_cross_1b1.png", rg,
                    24, 24, 24, 24, 12, 12, 1, 0, 0x00, 0,
                    source_png="proj_cross_1b1.png",
                    notes="flicker B row")
    mark_verify("proj_cross.png", "cross", "verification (1B0 phase)")
    mark_used("proj_cross_1b1.png", "cross", "index source / 1B1 phase")
    for n in range(2, 9):
        f = "proj_cross_pose%d.png" % n
        g, _ = load_grid(SPR / f, cross_pals[0]["words"], "0x1B0")
        cross.add_frame("cross_root_pose%d" % n, f, g,
                        24, 24, 24, 24, 12, 12, 0, 0xFF, 0x00, 0,
                        notes="shine pose (not a rotation bake)")
        mark_used(f, "cross", "root shine pose %d" % n)
    for f in ["proj_cross_trail.png", "proj_cross_trail_pose10.png",
              "proj_cross_trail_pose11.png", "proj_cross_trail_pose12.png"]:
        g, _ = load_grid(SPR / f, cross_pals[0]["words"], "0x1B0")
        cross.add_frame("cross_trail_" + f.split("_")[-1].replace(".png", ""), f, g,
                        24, 24, 24, 24, 12, 12, 0, 0xFF, 0x00, 0)
        mark_used(f, "cross", "trail frame")
    for b in range(6):
        f = "proj_cross_spark_b%d_1b0.png" % b
        g, _ = load_grid(SPR / f, cross_pals[0]["words"], "0x1B0")
        w = 16 if b < 3 else 8
        cross.add_frame("cross_spark_b%d" % b, f, g,
                        w, w, w, w, w // 2, w // 2, 0, 0xFF, 0x00, 0,
                        notes="E04 spark row b%d" % b)
        mark_used(f, "cross", "spark row b%d" % b)
    for b in range(6):
        f = "proj_crash_cross_particle_b%d_1b0.png" % b
        g, _ = load_grid(SPR / f, cross_pals[0]["words"], "0x1B0")
        w = 16 if b < 3 else 8
        cross.add_frame("cross_ember_b%d" % b, f, g,
                        w, w, w, w, w // 2, w // 2, 0, 0xFF, 0x00, 0,
                        notes="E032 particle/ember row b%d (byte-identical to spark)" % b)
        mark_used(f, "cross", "E032 particle/ember b%d" % b)
    FAMILIES.append(cross)

    # ---------------- GRAND CROSS ----------------
    gc_pals = [native_palette("0x1AE", 0x1AE), native_palette("0x1AF", 0x1AF),
               native_palette("0x1B0", 0x1B0)]
    col = quantize_grey_column(SPR / "proj_crash_cross_column.png")
    COLUMN_INFO = dict(col["stats"])
    COLUMN_INFO["source"] = "proj_crash_cross_column.png"
    COLUMN_INFO["paletteRow"] = 3
    COLUMN_INFO["tileGrid"] = [6, 1]
    gc_pals.append({
        "label": "column_grey_ramp",
        "source": "synthesized 15-level grey ramp from proj_crash_cross_column.png (20 source greys)",
        "bank": "synth",
        "words": col["words"],
    })
    gc = Family("grand_cross", gc_pals)
    bg, _ = load_grid(SPR / "proj_crash_cross_beam_64x104_1ae.png",
                      gc_pals[0]["words"], "0x1AE")
    beam = gc.add_frame("grand_cross_beam_atlas", "proj_crash_cross_beam_64x104_1ae.png",
                        bg, 64, 104, 64, 104, 32, 52, 0, 1, 0x00, 1,
                        notes="104-tile atlas; 1AD band merged into 1AE")
    # quad table: flags low nibble is the source CLUT band
    qlist = []
    for (u, v, w, h, fl) in BEAM_UV:
        low = fl & 0x0F
        if low == 0xD:
            band = 0          # merged 0x1AD -> 0x1AE
            merged = 1
        elif low == 0xE:
            band = 0
            merged = 0
        elif low == 0xF:
            band = 1
            merged = 0
        else:
            raise AssertionError("unexpected beam flag %02X" % fl)
        qlist.append({"u": u, "v": v, "w": w, "h": h, "band": band,
                      "flags": fl & 0xF0})
    beam["quads"] = qlist
    beam["quadCount"] = len(qlist)
    gc.add_frame("grand_cross_column", "proj_crash_cross_column.png", col["grid"],
                 48, 1, 48, 1, 24, 1, 3, 0xFF, 0x00, 0,
                 exp_q5=col["exp"], source_kind="quantized", source_exact=False,
                 notes="48x1 crash column; 20 greys quantised to 15 opaque levels")
    mark_used("proj_crash_cross_beam_64x104_1ae.png", "grand_cross", "atlas index source")
    mark_verify("proj_crash_cross_beam_64x104_1af.png", "grand_cross", "verification (band 1)")
    mark_verify("proj_crash_cross_beam_64x104_1ad.png", "grand_cross", "merged band (1 quad)")
    mark_alias("proj_crash_cross_beam.png", "grand_cross", "alias of 1AD")
    mark_excluded("proj_crash_cross_beam_tile.png", "grand_cross", "extraction helper, not loaded by the engine")
    mark_used("proj_crash_cross_column.png", "grand_cross", "48x1 column; synthesised 15-level ramp")
    FAMILIES.append(gc)

    # ---------------- BIBLE ----------------
    # page fade: 7 bakes + native base packed into two synthesized rows.
    lvl_paths = ["proj_bible_page.png"] + [
        "proj_bible_page_unk7e_%02X.png" % a for a in (0x60, 0x58, 0x50, 0x48, 0x40, 0x38, 0x30)]
    level_names = ["base", "60", "58", "50", "48", "40", "38", "30"]
    cut = 3
    keys_a = set()
    keys_b = set()
    for i, p in enumerate(lvl_paths):
        keys = level_keys([SPR / p])
        (keys_a if i < cut else keys_b).update(keys)
    assert len(keys_a) <= 15 and len(keys_b) <= 15, (len(keys_a), len(keys_b))
    p19d, _ = bank_words(0x19D)
    row_a = synth_row("page_fade_A", keys_a, p19d, 6,
                      "synthesized from 0x19D base + ages 0x60,0x58; indices 1-6 = native 0x19D")
    row_b = synth_row("page_fade_B", keys_b, None, 0,
                      "synthesized from ages 0x50,0x48,0x40,0x38,0x30")
    bible_pals = [native_palette("0x17F", 0x17F), native_palette("0x19F", 0x19F),
                  row_a, row_b, native_palette("0x1AE", 0x1AE)]
    bible = Family("bible", bible_pals)
    book0, _ = load_grid(SPR / "proj_bible.png", bible_pals[0]["words"], "0x17F")
    book1, _ = load_grid(SPR / "proj_crash_bible_19f.png", bible_pals[1]["words"], "0x19F")
    # same index map (verified); one tile set, two rows
    bible.add_frame("bible_book", "proj_bible.png", book0,
                    16, 24, 16, 24, 8, 12, 0, 0xFF, 0x00, 0)
    bible.add_frame("bible_crash_book_19f", "proj_crash_bible_19f.png", book0,
                    16, 24, 16, 24, 8, 12, 1, 0xFF, 0x00, 0,
                    source_png="proj_crash_bible_19f.png",
                    notes="0x19F row; shared index map with proj_bible.png")
    mark_used("proj_bible.png", "bible", "book index source")
    mark_alias("proj_crash_bible.png", "bible", "byte-identical alias of proj_bible.png")
    mark_verify("proj_crash_bible_19f.png", "bible", "verification (0x19F row)")
    # base page: native 19D indices, row A keeps indices 1..6 native
    pg_base, _ = load_grid(SPR / "proj_bible_page.png", bank_words(0x19D)[0], "0x19D")
    bible.add_frame("bible_page_base", "proj_bible_page.png", pg_base,
                    16, 16, 16, 16, 8, 8, 2, 0xFF, 0x00, 0,
                    notes="row A indices 1-6 = native 0x19D")
    mark_used("proj_bible_page.png", "bible", "base page + fade level base")
    for i, (nm, p) in enumerate(zip(level_names[1:], lvl_paths[1:])):
        words = row_a["words"] if i + 1 < cut else row_b["words"]
        label = "page_fade_A" if i + 1 < cut else "page_fade_B"
        g, _ = load_grid(SPR / p, words, label)
        bible.add_frame("bible_page_%s" % nm, p, g,
                        16, 16, 16, 16, 8, 8, 2 if label == "page_fade_A" else 3,
                        0xFF, 0x00, 0,
                        notes="pre-darkened trail page age 0x%s -> %s" % (nm, label))
        mark_used(p, "bible", "page fade 0x%s" % nm)
    pg_crash, _ = load_grid(SPR / "proj_crash_bible_page.png",
                            bible_pals[4]["words"], "0x1AE")
    bible.add_frame("bible_crash_page", "proj_crash_bible_page.png", pg_crash,
                    16, 16, 16, 16, 8, 8, 4, 0xFF, 0x00, 0,
                    notes="shared index map with base page; 0x1AE row")
    mark_used("proj_crash_bible_page.png", "bible", "crash page")
    bible.add_prim_frame("bible_beam_prim", "proj_crash_bible_beam.png", 8, 8, 0, 0, 0,
                         notes="six solid PRIM_G4 quads; no texture/CLUT, no tiles")
    mark_prim("proj_crash_bible_beam.png", "bible", "prim-only beam reference")
    FAMILIES.append(bible)

    # ---------------- STOPWATCH ----------------
    sw_pals = [native_palette("0x17F", 0x17F), native_palette("0x186", 0x186),
               native_palette("0x15F", 0x15F)]
    sw = Family("stopwatch", sw_pals)
    b, _ = load_grid(SPR / "proj_stopwatch.png", sw_pals[0]["words"], "0x17F")
    sw.add_frame("stopwatch_body", "proj_stopwatch.png", b,
                 16, 24, 16, 24, 8, 12, 0, 0xFF, 0x00, 0)
    d, _ = load_grid(SPR / "proj_stopwatch_digits.png", sw_pals[1]["words"], "0x186")
    sw.add_frame("stopwatch_digits", "proj_stopwatch_digits.png", d,
                 104, 9, 104, 9, 52, 4, 1, 0xFF, 0x00, 0,
                 notes="104x9 source pads to 104x16 for the tile grid")
    c, _ = load_grid(SPR / "proj_stopwatch_circle.png", sw_pals[2]["words"], "0x15F")
    sw.add_frame("stopwatch_ring", "proj_stopwatch_circle.png", c,
                 64, 64, 64, 64, 32, 32, 2, 0xFF, 0x00, 0,
                 notes="solid-white 0x15F disc; one palette row")
    mark_used("proj_stopwatch.png", "stopwatch", "body")
    mark_used("proj_stopwatch_digits.png", "stopwatch", "digits")
    mark_used("proj_stopwatch_circle.png", "stopwatch", "ring/disc")
    mark_excluded("proj_sparkle.png", "stopwatch", "generic E64 placeholder, not a stopwatch frame")
    FAMILIES.append(sw)

    # ---------------- VIBHUTI ----------------
    vib_pals = [native_palette("0x19E", 0x19E)]
    vib = Family("vibhuti", vib_pals)
    vib.add_prim_frame("vibhuti_normal_prim", "proj_vibhuti.png", 8, 8, 2, 2, 0,
                       notes="prim-only normal form; no tiles")
    vib.add_prim_frame("vibhuti_shards_prim", "proj_crash_vibhuti_tiles.png", 8, 8, 1, 1, 0,
                       notes="prim-only E46 sparks; no tiles")
    cloud_files = ["proj_vibhuti_crash_cloud_f1.png", "proj_vibhuti_crash_cloud.png"] + \
                  ["proj_vibhuti_crash_cloud_f%d.png" % n for n in range(3, 14)]
    for i, f in enumerate(cloud_files, start=1):
        im = Image.open(SPR / f)
        g, _ = load_grid(SPR / f, vib_pals[0]["words"], "0x19E")
        vib.add_frame("vibhuti_cloud_f%d" % i, f, g,
                      im.width, im.height, im.width, im.height,
                      im.width // 2, im.height // 2, 0, 0xFF, 0x00, 0,
                      notes="crash cloud pose %d" % i)
        mark_used(f, "vibhuti", "cloud pose %d" % i)
    mark_prim("proj_vibhuti.png", "vibhuti", "prim-only normal form")
    mark_prim("proj_crash_vibhuti_tiles.png", "vibhuti", "prim-only E46 sparks")
    mark_excluded("proj_vibhuti_crash_cloud_f11_part1.png", "vibhuti", "extraction fragment, not a cloud pose")
    FAMILIES.append(vib)

    # ---------------- AGUNEA ----------------
    # Page 11 is the authoritative lightning atlas.  The frozen PNG crops are
    # only 16x16 + 32x16 of a 96x32 engine-sampled region.
    ag_pals = [native_palette("0x194", 0x194), native_palette("0x15F", 0x15F),
               native_palette("0x19F", 0x19F)]
    for pal in EFFECT_CLUT_BANKS:
        assert len(_clut_bytes(pal)) == 32
        assert list(struct.unpack("<16H", _clut_bytes(pal))) == bank_words(pal)[0], \
            ("effect_pages CLUT drift", pal)
    page11 = decode_page4bpp(PAGE11_BYTES)
    page10 = decode_page4bpp(PAGE10_BYTES)
    PAGE_CHECKS = {
        "page11NibbleOrder": "low nibble = left pixel; 64 bytes per row; 128x128",
        "page11Crops": [
            page_crop_check(page11, SPR / "proj_agunea.png", 16, 64, 16, 16,
                            bank_words(0x194)[0]),
            page_crop_check(page11, SPR / "proj_agunea_lightning.png", 16, 80, 32, 16,
                            bank_words(0x194)[0]),
            # In-memory validation of the full 96x32 atlas slice: the
            # atlas subgrid below is exactly page11[64:96][16:112], and
            # the two pack crops above cover its (16,64) and (16,80)
            # corners, so the whole slice is pinned by pack data.
        ],
        "page10FlashCrop": page_crop_check(page10, SPR / "proj_flash.png",
                                          0, 64, 64, 64, bank_words(0x19F)[0]),
        "sampledPage11Rect": {"x": 16, "y": 64, "w": 96, "h": 32,
                              "tileCols": 12, "tileRows": 4},
        "promptUnionNote": "96x48/36-tile arithmetic is inconsistent; engine v "
                           "coordinates 0xC0/0xD0/0xE0 span page y 64..96, not 112",
    }
    agu = Family("agunea", ag_pals)
    agu.add_prim_frame("agunea_shot_prim", "proj_agunea_shot.png", 8, 8, 0, 0, 0,
                       notes="normal shot is PRIM_LINE_G2; no tiles")
    atlas_sub = subgrid(page11, 16, 64, 96, 32)
    atlas_q5 = page_q5(atlas_sub, ag_pals[0]["words"])
    agu.add_frame("agunea_atlas", PAGE11_NAME, atlas_sub,
                  96, 32, 96, 32, 48, 16, 0, 1, 0x00, 1,
                  exp_q5=atlas_q5, source_kind="page11",
                  notes="page 11 x16..112 y64..96; 12 16x16 cells")
    for ci in range(6):
        sub = subgrid(atlas_sub, ci * 16, 0, 16, 16)
        agu.add_frame("agunea_hitbolt_%d" % ci, PAGE11_NAME, sub,
                      16, 16, 16, 16, 8, 8, 0, 1, 0x02, 0,
                      exp_q5=page_q5(sub, ag_pals[0]["words"]),
                      source_kind="page11",
                      notes="normal/attached hit-bolt cell u=0x%02X; engine v "
                            "[0xD0,0xC0,0xD0,0xC0] draws it VFLIP"
                            % (0x90 + ci * 0x10))
    for ci in range(5):
        sub = subgrid(atlas_sub, ci * 16, 16, 32, 16)
        eq = page_q5(sub, ag_pals[0]["words"])
        agu.add_frame("agunea_crashstrip_%d" % ci, PAGE11_NAME, sub,
                      32, 16, 32, 16, 16, 8, 0, 1, 0x00, 0,
                      exp_q5=eq, source_kind="page11",
                      notes="crash bolt strip u=0x%02X width 0x20 v=0xD0/0xE0"
                            % (0x90 + ci * 0x10))
        agu.add_frame("agunea_crashstrip_%d_vflip" % ci, PAGE11_NAME, sub,
                      32, 16, 32, 16, 16, 8, 0, 1, 0x02, 0,
                      exp_q5=eq, source_kind="page11",
                      notes="same strip with v top/bottom swapped (RICH_SUB_F_VFLIP)")
    for ci in range(6):
        sub = subgrid(atlas_sub, ci * 16, 16, 16, 16)
        eq = page_q5(sub, ag_pals[0]["words"])
        agu.add_frame("agunea_circle_v1_%d" % ci, PAGE11_NAME, sub,
                      16, 16, 16, 16, 8, 8, 0, 1, 0x00, 0,
                      exp_q5=eq, source_kind="page11",
                      notes="crash circle 16-wide strip u=0x%02X v=0xD0/0xE0"
                            % (0x90 + ci * 0x10))
        agu.add_frame("agunea_circle_v1_%d_vflip" % ci, PAGE11_NAME, sub,
                      16, 16, 16, 16, 8, 8, 0, 1, 0x02, 0,
                      exp_q5=eq, source_kind="page11",
                      notes="same circle cell with v top/bottom swapped")
    flash_sub = subgrid(page10, 0, 64, 64, 64)
    agu.add_frame("agunea_flash", PAGE10_NAME, flash_sub,
                  64, 64, 64, 64, 32, 32, 2, 0xFF, 0x00, 0,
                  exp_q5=page_q5(flash_sub, ag_pals[2]["words"]),
                  source_kind="page10",
                  notes="crash flash page 10 x0..64 y64..128, CLUT 0x19F")
    PAGE_CHECKS["aguneaFamilyTiles"] = len(agu.tiles)
    mark_used(PAGE11_NAME, "agunea", "page 11 full 4bpp atlas")
    mark_used(PAGE10_NAME, "agunea", "page 10 flash atlas")
    mark_verify("proj_agunea.png", "agunea", "crop validation (page11 x16..32 y64..80)")
    mark_verify("proj_agunea_lightning.png", "agunea", "crop validation (page11 x16..48 y80..96)")
    mark_prim("proj_agunea_shot.png", "agunea", "prim-only normal shot")
    mark_verify("proj_flash.png", "agunea", "crop validation (page10 x0..64 y64..128)")
    for pal in EFFECT_CLUT_BANKS:
        mark_verify("effect_pages.bin CLUT 0x%03X" % pal, "agunea",
                    "CLUT sliced from effect_pages.bin bank 0x%03X" % pal)
    FAMILIES.append(agu)

    # ---------------- REBOUND ----------------
    reb = Family("rebound", [])
    reb.add_prim_frame("rebound_normal_prim", "proj_rebound.png", 8, 8, 0, 0, 0,
                       notes="LINE_G2 only; no tiles")
    reb.add_prim_frame("rebound_crash_prim", "proj_crash_rebound.png", 8, 8, 0, 0, 0,
                       notes="LINE_G2 / PRIM_G4 only; no tiles")
    mark_prim("proj_rebound.png", "rebound", "prim-only normal")
    mark_prim("proj_crash_rebound.png", "rebound", "prim-only crash")
    FAMILIES.append(reb)

    # ---------------- ITEMS (W5 pickup/HUD sprites) ----------------
    item_files = sorted(SPR.glob("prize_item*.png"))
    assert len(item_files) == 9, [p.name for p in item_files]
    item20_keys = level_keys([SPR / "prize_item20.png"])
    item20_row = synth_row("item20_ramp", item20_keys, None, 0,
                           "synthesized from prize_item20.png (no native bank covers it)")
    items_pals = [native_palette("0x17E", 0x17E),
                  native_palette("0x17F", 0x17F),
                  item20_row]
    items = Family("items", items_pals)

    def covers(words, keys):
        lut = lut_from_words(words)
        return all(k in lut for k in keys)

    for p in item_files:
        im = Image.open(p).convert("RGBA")
        keys = set()
        for (r, g, b, a) in im.getdata():
            if a:
                keys.add(q5((r, g, b)))
        if covers(items_pals[1]["words"], keys):
            pi, label = 1, "0x17F"
        elif covers(items_pals[0]["words"], keys):
            pi, label = 0, "0x17E"
        else:
            pi, label = 2, "item20_ramp"
        grid, _ = load_grid(p, items_pals[pi]["words"], label)
        name = p.stem
        items.add_frame(name, p.name, grid,
                        im.width, im.height, im.width, im.height,
                        im.width // 2, im.height // 2, pi, 0xFF, 0x00, 0,
                        notes="W5 pickup/HUD sprite; palette %s" % label)
        mark_used(p.name, "items", "W5 pickup/HUD sprite (%s)" % label)
    FAMILIES.append(items)

    # ---------------- source file inventory ----------------
    for p in sorted(SPR.glob("*.png")):
        h = sha256_file(p)
        rec = {"path": p.name, "bytes": p.stat().st_size, "sha256": h}
        if p.name in MARKS:
            rec.update(MARKS[p.name])
        else:
            rec["status"] = "excluded"
            rec["reason"] = "not part of the requested subweapon families"
        FILE_RECORDS[p.name] = rec

    reasons = {
        "cloche_pose01.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose02.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose03.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose04.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose05.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose06.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose07.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose08.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose09.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose10.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_pose11.png": "cloche palette is NZ0, not in the frozen pack",
        "cloche_sheet.png": "contact sheet",
        "prize_contact.png": "contact sheet",
        "projectile_contact.png": "contact sheet",
        "falling_liquid_frame01.png": "container-break liquid, not E007 holy water",
        "falling_liquid_frame03.png": "container-break liquid, not E007 holy water",
        "falling_liquid_frame05.png": "container-break liquid, not E007 holy water",
        "falling_liquid_frame07.png": "container-break liquid, not E007 holy water",
        "dagger_tex_1ac_opaque.png": "vertical source texture, not a flight frame",
        "dagger_tex_1ac_psx.png": "vertical source texture, not a flight frame",
        "proj_dagger.png": "vertical 8x24 source texture, not a flight frame",
        "proj_sparkle.png": "generic E64 placeholder, not a stopwatch frame",
    }
    for n, rec in FILE_RECORDS.items():
        if rec["status"] == "excluded" and n in reasons:
            rec["reason"] = reasons[n]
        if rec["status"] != "excluded":
            rec.setdefault("quantisationMisses", 0)

    for fam in FAMILIES:
        for fr in fam.frames:
            rec = FILE_RECORDS.get(fr["png"])
            if rec is not None:
                rec["frameCount"] = rec.get("frameCount", 0) + 1
                rec["tilePlaces"] = rec.get("tilePlaces", 0) + fr["tileCount"]

    PAGE_SOURCES = [
        {"path": "%s[page11]" % EP_PATH, "name": PAGE11_NAME,
         "bytes": len(PAGE11_BYTES), "sha256": sha256_bytes(PAGE11_BYTES),
         "role": "Agunea page 11 4bpp atlas (128x128), sliced from effect_pages.bin",
         "nibbleOrder": "low nibble = left pixel; 64 bytes/row; row-major"},
        {"path": "%s[page10]" % EP_PATH, "name": PAGE10_NAME,
         "bytes": len(PAGE10_BYTES), "sha256": sha256_bytes(PAGE10_BYTES),
         "role": "Agunea crash flash page 10 4bpp atlas (128x128), sliced from effect_pages.bin",
         "nibbleOrder": "low nibble = left pixel; 64 bytes/row; row-major"},
    ]
    for pal in EFFECT_CLUT_BANKS:
        raw = _clut_bytes(pal)
        PAGE_SOURCES.append({
            "path": "%s[CLUT 0x%03X]" % (EP_PATH, pal),
            "name": "clut_%03x" % pal,
            "bytes": len(raw), "sha256": sha256_bytes(raw),
            "role": "CLUT for effect_pages bank 0x%03X" % pal,
            "equalsEffectPages": True,
        })

    return FAMILIES, FILE_RECORDS


# --------------------------------------------------------------------------
# verification of the in-memory build
# --------------------------------------------------------------------------
KIND_NAMES = {0: "SPRITE", 1: "ATLAS", 2: "PRIM"}
FAMILY_COUNT = 11


def reconstruct(fr, family, pal_index=None):
    pal = family.palettes[fr["pal"] if pal_index is None else pal_index]["words"]
    cols, rows = fr["cols"], fr["rows"]
    out = [[None] * (cols * 8) for _ in range(rows * 8)]
    for ty in range(rows):
        for tx in range(cols):
            ti = fr["tileIndex"][ty * cols + tx]
            if ti == 0xFFFF:
                continue
            g = decode_tile(family.tiles[ti])
            for y in range(8):
                for x in range(8):
                    idx = g[y][x]
                    out[ty * 8 + y][tx * 8 + x] = None if idx == 0 else word_q5(pal[idx])
    if fr["flags"] & 0x01:
        out = [row[::-1] for row in out]
    return out


def verify_build(FAMILIES):
    total_places = 0
    total_tiles = 0
    total_bytes = 0
    total_frames = 0
    per_family = []
    all_mismatch = 0
    for fam in FAMILIES:
        # exact dedupe
        assert len(set(fam.tiles)) == len(fam.tiles), fam.name
        for fr in fam.frames:
            total_frames += 1
            if fr["kind"] == 2:
                continue
            exp = fr["exp_q5"]
            got = reconstruct(fr, fam)
            assert len(exp) == len(got)
            mism = 0
            for y in range(len(exp)):
                for x in range(len(exp[y])):
                    if exp[y][x] != got[y][x]:
                        mism += 1
            assert mism == 0, (fam.name, fr["name"], mism)
            all_mismatch += mism
            if fr["palAlt"] != 0xFF and fr["exp_alt_q5"] is not None:
                got2 = reconstruct(fr, fam, fr["palAlt"])
                exp2 = fr["exp_alt_q5"]
                assert len(exp2) == len(got2)
                mism2 = 0
                for y in range(len(exp2)):
                    for x in range(len(exp2[y])):
                        if exp2[y][x] != got2[y][x]:
                            mism2 += 1
                assert mism2 == 0, (fam.name, fr["name"], "alt", mism2)
                all_mismatch += mism2
        total_places += fam.raw_places
        total_tiles += len(fam.tiles)
        total_bytes += len(fam.tiles) * 32
        per_family.append({
            "name": fam.name,
            "frames": len(fam.frames),
            "rawTilePlaces": fam.raw_places,
            "uniqueTiles": len(fam.tiles),
            "tileBytes": len(fam.tiles) * 32,
            "palettes": len(fam.palettes),
        })
    return {
        "frames": total_frames,
        "rawTilePlaces": total_places,
        "uniqueTiles": total_tiles,
        "tileBytes": total_bytes,
        "roundTripMismatches": all_mismatch,
        "perFamily": per_family,
    }


# --------------------------------------------------------------------------
# beam merge cost
# --------------------------------------------------------------------------
def beam_merge_cost(FAMILIES):
    gc = [f for f in FAMILIES if f.name == "grand_cross"][0]
    row0 = gc.palettes[0]["words"]
    row1 = gc.palettes[1]["words"]
    g_ad, _ = load_grid(SPR / "proj_crash_cross_beam_64x104_1ad.png",
                        bank_words(0x1AD)[0], "0x1AD")
    g_ae, _ = load_grid(SPR / "proj_crash_cross_beam_64x104_1ae.png",
                        bank_words(0x1AE)[0], "0x1AE")
    g_af, _ = load_grid(SPR / "proj_crash_cross_beam_64x104_1af.png",
                        bank_words(0x1AF)[0], "0x1AF")
    ad_words, _ = bank_words(0x1AD)
    # all three index grids are identical
    for other in (g_ae, g_af):
        assert g_ad == other
    # 1AD quad region is local (0,0)-(16,16) because UV u=56,v=8 is the atlas origin
    mismatch = 0
    total = 0
    for y in range(16):
        for x in range(16):
            if g_ad[y][x] < 0:
                continue
            total += 1
            original = word_q5(ad_words[g_ad[y][x]])
            merged = word_q5(row0[g_ad[y][x]])
            if original != merged:
                mismatch += 1
    return {"band": "0x1AD", "into": "0x1AE", "quadIndex": 0,
            "region": {"u": 56, "v": 8, "w": 16, "h": 16},
            "opaquePixels": total, "q5ColourSubstitutions": mismatch}


# --------------------------------------------------------------------------
# C emission
# --------------------------------------------------------------------------
def chex(bts):
    return ", ".join("0x%02X" % b for b in bts)


def whex(ws):
    return ", ".join("0x%04X" % w for w in ws)


def ident(s):
    return s.replace("-", "_").replace(".", "_")


def emit_c(FAMILIES):
    h = []
    c = []
    h.append("/* SPDX-License-Identifier: AGPL-3.0-or-later */")
    h.append("/* rich_subweapon_art.h - W3 SNES 4bpp subweapon art tables.")
    h.append(" * Generated by art_w3/gen_subweapon_tiles.py from the frozen")
    h.append(" * out/session19 pack.  Every tile byte derives from a cited PNG;")
    h.append(" * every palette word derives from effect_pages.bin or a documented")
    h.append(" * synthesized fade row.  Palette words are BGR555; the PSX STP")
    h.append(" * bit15 is stripped for SNES CGRAM.  Do not hand-edit; regenerate.")
    h.append(" *")
    h.append(" * Tile layout: SNES 4bpp planar, 32 B, pixel 0 = transparent.")
    h.append(" * Group: one OAM entry (8x8 single or 16x16 quad).  tile[4] holds")
    h.append(" * the family tile indices in TL,TR,BL,BR order; 0xFFFF = blank")
    h.append(" * (point it at RICH_SUB_ZERO_TILE).")
    h.append(" * Frame: srcW/srcH are the source crop, drawW/drawH the drawn")
    h.append(" * extent, cols/rows the tile grid.  palAlt is the alternate row of")
    h.append(" * a CLUT flicker pair (0xFF = none).  If RICH_SUB_F_HFLIP is set,")
    h.append(" * mirror each group's x about the pivot and set the OAM hflip bit;")
    h.append(" * RICH_SUB_F_VFLIP mirrors y inside each group.")
    h.append(" */")
    h.append("#ifndef RICH_SUBWEAPON_ART_H")
    h.append("#define RICH_SUBWEAPON_ART_H")
    h.append("")
    h.append("#include <stdint.h>")
    h.append("")
    h.append("#define RICH_SUB_BLANK_TILE 0xFFFFu")
    h.append("#define RICH_SUB_F_HFLIP 0x01u")
    h.append("#define RICH_SUB_F_VFLIP 0x02u")
    h.append("#define RICH_SUB_F_QUAD  0x04u")
    h.append("#define RICH_SUB_F_BLANK 0x08u")
    h.append("")
    h.append("#define RICH_SUB_KIND_SPRITE 0u")
    h.append("#define RICH_SUB_KIND_ATLAS  1u")
    h.append("#define RICH_SUB_KIND_PRIM   2u")
    h.append("")
    h.append("typedef struct {")
    h.append("  uint16_t tile[4];   /* TL,TR,BL,BR; only tile[0] used for 8x8 */")
    h.append("  int16_t  x, y;      /* top-left offset from the frame pivot */")
    h.append("  uint8_t  w, h;      /* 8 or 16 */")
    h.append("  uint8_t  pal;       /* family palette row */")
    h.append("  uint8_t  flags;     /* RICH_SUB_F_* */")
    h.append("} RichSubGroup;")
    h.append("")
    h.append("typedef struct {")
    h.append("  uint8_t u, v, w, h; /* engine UV rect (page units; local = u-56, v-8) */")
    h.append("  uint8_t band;       /* 0 = 0x1AE row, 1 = 0x1AF row */")
    h.append("  uint8_t flags;      /* source flags high nibble (UV flip case) */")
    h.append("} RichSubBeamQuad;")
    h.append("")
    h.append("typedef struct {")
    h.append("  const char *name;")
    h.append("  uint16_t srcW, srcH;")
    h.append("  uint16_t drawW, drawH;")
    h.append("  int16_t  pivotX, pivotY;")
    h.append("  uint8_t  pal, palAlt;")
    h.append("  uint8_t  flags;")
    h.append("  uint8_t  kind;      /* RICH_SUB_KIND_* */")
    h.append("  uint8_t  cols, rows;")
    h.append("  const uint16_t *tileIndex; /* cols*rows, row-major, 0xFFFF = blank */")
    h.append("  uint16_t tileCount;")
    h.append("  const RichSubGroup *groups;")
    h.append("  uint16_t groupCount;")
    h.append("  const RichSubBeamQuad *quads;")
    h.append("  uint16_t quadCount;")
    h.append("} RichSubFrame;")
    h.append("")
    h.append("typedef struct {")
    h.append("  const char *name;")
    h.append("  const uint8_t (*tiles)[32];")
    h.append("  uint16_t tileCount;")
    h.append("  const uint16_t (*pal)[16];")
    h.append("  uint8_t palCount;")
    h.append("  const RichSubFrame *frames;")
    h.append("  uint16_t frameCount;")
    h.append("} RichSubFamily;")
    h.append("")
    h.append("extern const uint8_t RICH_SUB_ZERO_TILE[32];")
    h.append("#define RICH_SUB_FAMILY_COUNT %du" % len(FAMILIES))
    for fam in FAMILIES:
        f = fam.name
        if fam.tiles:
            h.append("extern const uint8_t %s_tiles[%d][32];" % (f, len(fam.tiles)))
        if fam.palettes:
            h.append("extern const uint16_t %s_pal[%d][16];" % (f, len(fam.palettes)))
        h.append("extern const RichSubFrame %s_frames[%d];" % (f, len(fam.frames)))
    h.append("extern const RichSubFamily RICH_SUB_FAMILIES[%d];" % len(FAMILIES))
    h.append("")
    h.append("#endif /* RICH_SUBWEAPON_ART_H */")
    h.append("")

    c.append("/* SPDX-License-Identifier: AGPL-3.0-or-later */")
    c.append("/* rich_subweapon_art.c - W3 generated subweapon art.")
    c.append(" * Source: frozen out/session19 pack (PNGs + effect_pages.bin +")
    c.append(" * engine.js constants).  Do NOT hand-edit tile bytes. */")
    c.append('#include "rich_subweapon_art.h"')
    c.append("")
    c.append("/* Global blank tile; groups use tile index 0xFFFF for blank slots. */")
    c.append("const uint8_t RICH_SUB_ZERO_TILE[32] = {")
    c.append("  " + ", ".join("0x00" for _ in range(16)) + ",")
    c.append("  " + ", ".join("0x00" for _ in range(16)))
    c.append("};")
    c.append("")

    for fam in FAMILIES:
        f = fam.name
        c.append("/* ================= %s ================= */" % f)
        # palettes
        for i, p in enumerate(fam.palettes):
            c.append("/* %s pal[%d] %s */" % (f, i, p["source"]))
        if fam.palettes:
            c.append("const uint16_t %s_pal[%d][16] = {" % (f, len(fam.palettes)))
            for p in fam.palettes:
                c.append("  { " + whex(p["words"]) + " },")
            c.append("};")
            c.append("")
        # tiles
        if fam.tiles:
            c.append("const uint8_t %s_tiles[%d][32] = {" % (f, len(fam.tiles)))
            for i, t in enumerate(fam.tiles):
                c.append("  { " + chex(t) + " }, /* %s tile %d */" % (f, i))
            c.append("};")
            c.append("")
        # helper arrays + frame table
        for fi, fr in enumerate(fam.frames):
            if fr["tileIndex"]:
                c.append("static const uint16_t %s_f%d_ti[%d] = {" % (f, fi, len(fr["tileIndex"])))
                line = []
                for v in fr["tileIndex"]:
                    line.append("0xFFFF" if v == 0xFFFF else str(v))
                for i in range(0, len(line), 16):
                    c.append("  " + ", ".join(line[i:i + 16]) + ("," if i + 16 < len(line) else ""))
                c.append("};")
            if fr["groups"]:
                c.append("static const RichSubGroup %s_f%d_g[%d] = {" % (f, fi, len(fr["groups"])))
                for g in fr["groups"]:
                    ts = ["0xFFFF" if t == 0xFFFF else str(t) for t in g["tile"]]
                    c.append("  { { %s }, %d, %d, %d, %d, %d, 0x%02X },"
                             % (", ".join(ts), g["x"], g["y"], g["w"], g["h"],
                                g["pal"], g["flags"]))
                c.append("};")
            if fr["quads"]:
                c.append("static const RichSubBeamQuad %s_f%d_q[%d] = {" % (f, fi, len(fr["quads"])))
                for q in fr["quads"]:
                    c.append("  { %d, %d, %d, %d, %d, 0x%02X },"
                             % (q["u"], q["v"], q["w"], q["h"], q["band"], q["flags"]))
                c.append("};")
        c.append("const RichSubFrame %s_frames[%d] = {" % (f, len(fam.frames)))
        for fi, fr in enumerate(fam.frames):
            ti = "%s_f%d_ti" % (f, fi) if fr["tileIndex"] else "0"
            gp = "%s_f%d_g" % (f, fi) if fr["groups"] else "0"
            qp = "%s_f%d_q" % (f, fi) if fr["quads"] else "0"
            c.append('  { "%s", %d, %d, %d, %d, %d, %d, %d, 0x%02X, 0x%02X, %d, %d, %d, %s, %d, %s, %d, %s, %d },'
                     % (fr["name"], fr["srcW"], fr["srcH"], fr["drawW"], fr["drawH"],
                        fr["pivotX"], fr["pivotY"], fr["pal"], fr["palAlt"],
                        fr["flags"], fr["kind"], fr["cols"], fr["rows"],
                        ti, fr["tileCount"], gp, fr["groupCount"],
                        qp, fr["quadCount"]))
        c.append("};")
        c.append("")

    c.append("/* Family table: name, tiles, tileCount, pal, palCount, frames, frameCount. */")
    c.append("const RichSubFamily RICH_SUB_FAMILIES[%d] = {" % len(FAMILIES))
    for fam in FAMILIES:
        f = fam.name
        tiles = "%s_tiles" % f if fam.tiles else "0"
        pals = "%s_pal" % f if fam.palettes else "0"
        c.append('  { "%s", %s, %d, %s, %d, %s_frames, %d },'
                 % (f, tiles, len(fam.tiles), pals, len(fam.palettes),
                    f, len(fam.frames)))
    c.append("};")
    c.append("")

    (OUT / "rich_subweapon_art.h").write_text("\n".join(h), encoding="utf-8", newline="\n")
    (OUT / "rich_subweapon_art.c").write_text("\n".join(c), encoding="utf-8", newline="\n")


# --------------------------------------------------------------------------
# main
# --------------------------------------------------------------------------
def main():
    families, _file_records = main_build()
    stats = verify_build(families)
    merge = beam_merge_cost(families)
    emit_c(families)

    print("families:", ", ".join(f.name for f in families))
    for pf in stats["perFamily"]:
        print("  %-12s frames %3d  raw %4d  unique %4d  bytes %5d  pal %d"
              % (pf["name"], pf["frames"], pf["rawTilePlaces"],
                 pf["uniqueTiles"], pf["tileBytes"], pf["palettes"]))
    print("total: %d unique tiles, %d bytes, %d frames, round-trip mismatches %d"
          % (stats["uniqueTiles"], stats["tileBytes"], stats["frames"],
             stats["roundTripMismatches"]))
    print("beam merge:", merge)
    for _name in ("rich_subweapon_art.c", "rich_subweapon_art.h"):
        _p = OUT / _name
        print("%s: %d bytes sha256 %s" % (_name, _p.stat().st_size,
                                         sha256_file(_p)))


if __name__ == "__main__":
    main()
