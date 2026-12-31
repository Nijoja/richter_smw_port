#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Grand Cross beam pre-render generator (Stage 2, verify spec 4B.1).

BYO-media kit version.  Deterministic, read-only inputs; writes to --out:
  rich_gc_beam_art.c / .h

Inputs (all via CLI, no live-tree paths):
  * <pack>/assets/subweapon_sprites/ beam atlas PNGs (64x104, CLUTs 1AD/1AE/1AF)
  * <pack>/assets/effect_pages.bin CLUT banks 0x1AD/0x1AE/0x1AF
  * <src-dir>/rich_cross_crash.c : s_beamVecs[44] / s_beamQuads[46] /
    s_beamUV[46] parsed (no hand transcription)
  * --trig rich_agunea_math_tables.h : RICH_AG_RCOS/RSIN[4096] parsed
  * --subweapon-art rich_subweapon_art.c : grand_cross_pal[0..1] parsed
    and cross-checked against effect_pages banks 0x1AE/0x1AF

Frame family (verify 4B.1 steps 1-2, C5): 32 theta steps x 3 ty bands
(theta = step<<7, unk7E = theta+0x400, ty in {-128,0,+128}) = 96 frames,
unless the ledger gates force the documented fallbacks.  Exact integer
SMW xcc_update_beam matrix / xcc_beam_project / xcc_shr12 semantics.

No timestamp is written, so two runs are byte-identical.

Usage:
  python tools/gen/gen_gc_beam_tiles.py --pack <pack_dir> \
      --src-dir <game/src dir> --subweapon-art <rich_subweapon_art.c> \
      --trig <rich_agunea_math_tables.h> --out <out_dir>
"""
import argparse
import hashlib
import math
import re
import struct
import sys
from pathlib import Path

from PIL import Image


def _parse_args():
    ap = argparse.ArgumentParser(
        description="Generate rich_gc_beam_art.c/.h (Grand Cross beam).")
    ap.add_argument("--pack", required=True, type=Path,
                    help="pack dir containing assets/")
    ap.add_argument("--src-dir", required=True, type=Path,
                    help="handwritten game/src dir containing rich_cross_crash.c")
    ap.add_argument("--subweapon-art", required=True, type=Path,
                    help="generated rich_subweapon_art.c")
    ap.add_argument("--trig", required=True, type=Path,
                    help="generated rich_agunea_math_tables.h")
    ap.add_argument("--out", required=True, type=Path,
                    help="output dir for rich_gc_beam_art.c/.h")
    return ap.parse_args()


ARGS = _parse_args()
OUT = ARGS.out
PACK = ARGS.pack
SPR = PACK / "assets" / "subweapon_sprites"
EP_PATH = PACK / "assets" / "effect_pages.bin"
CRASH_C = ARGS.src_dir / "rich_cross_crash.c"
TRIG_H = ARGS.trig
SUBART_C = ARGS.subweapon_art
ATLAS_FILES = {
    0x1AD: SPR / "proj_crash_cross_beam_64x104_1ad.png",
    0x1AE: SPR / "proj_crash_cross_beam_64x104_1ae.png",
    0x1AF: SPR / "proj_crash_cross_beam_64x104_1af.png",
}
for _p in (CRASH_C, TRIG_H, SUBART_C, EP_PATH, *ATLAS_FILES.values()):
    if not _p.exists():
        sys.exit("error: missing required input: %s" % _p)
OUT.mkdir(parents=True, exist_ok=True)

CANVAS_W, CANVAS_H = 64, 96          # verify 4B.1 step 2
CANVAS_OX, CANVAS_OY = -32, -48      # canvas pixel (0,0) <-> rel (-32,-48)
ATLAS_BBOX_X, ATLAS_BBOX_Y = 56, 8   # ENG CRASH_CROSS_BEAM_BBOX
FEASIBLE_TY_MIN, FEASIBLE_TY_MAX = -192, 224  # beam death .. first-tick ty

EP = EP_PATH.read_bytes()
if len(EP) != 270336:
    sys.exit("error: %s: expected 270336 bytes, got %d" % (EP_PATH, len(EP)))


def sha256_bytes(b):
    return hashlib.sha256(b).hexdigest()


def sha256_file(p):
    return sha256_bytes(Path(p).read_bytes())


# ---------------------------------------------------------------------------
# C-source table parsing (no hand transcription)
# ---------------------------------------------------------------------------
def _parse_int_table(text, name, context):
    """Parse `name[...][...] = { {..}, .. };` -> list of int rows."""
    m = re.search(re.escape(name) + r"(?:\[[^\]]*\])+\s*=\s*\{(.*?)\n\};",
                  text, re.S)
    if not m:
        raise SystemExit("error: table %s not found in %s" % (name, context))
    rows = []
    for body in re.findall(r"\{([^{}]*)\}", m.group(1)):
        rows.append([int(v.strip(), 0) for v in body.split(",") if v.strip()])
    return rows


def _parse_int_array(text, name):
    m = re.search(re.escape(name) + r"(?:\[[^\]]*\])+\s*=\s*\{(.*?)\};",
                  text, re.S)
    if not m:
        raise SystemExit("error: array %s not found" % name)
    return [int(v, 0) for v in re.findall(r"-?\d+", m.group(1))]


CRASH_TEXT = CRASH_C.read_text(encoding="utf-8", errors="replace")
BEAM_VECS = _parse_int_table(CRASH_TEXT, "s_beamVecs", "rich_cross_crash.c")
BEAM_QUADS = _parse_int_table(CRASH_TEXT, "s_beamQuads", "rich_cross_crash.c")
BEAM_UV = _parse_int_table(CRASH_TEXT, "s_beamUV", "rich_cross_crash.c")
if not (len(BEAM_VECS) == 44 and all(len(r) == 4 for r in BEAM_VECS)):
    raise SystemExit("error: s_beamVecs: expected 44 rows of 4, got %d rows" % len(BEAM_VECS))
if not (len(BEAM_QUADS) == 46 and all(len(r) == 4 for r in BEAM_QUADS)):
    raise SystemExit("error: s_beamQuads: expected 46 rows of 4, got %d rows" % len(BEAM_QUADS))
if not (len(BEAM_UV) == 46 and all(len(r) == 5 for r in BEAM_UV)):
    raise SystemExit("error: s_beamUV: expected 46 rows of 5, got %d rows" % len(BEAM_UV))

TRIG_TEXT = TRIG_H.read_text(encoding="utf-8", errors="replace")
RCOS = _parse_int_array(TRIG_TEXT, "RICH_AG_RCOS")
RSIN = _parse_int_array(TRIG_TEXT, "RICH_AG_RSIN")
if not (len(RCOS) == 4096 and len(RSIN) == 4096):
    raise SystemExit("error: trig tables: expected 4096 entries each, got %d/%d"
                     % (len(RCOS), len(RSIN)))

# grand_cross_pal[0] = bank 1AE words, [1] = bank 1AF (W3 art).
_gc_rows = _parse_int_table(SUBART_C.read_text(encoding="utf-8",
                                               errors="replace"),
                            "grand_cross_pal", "rich_subweapon_art.c")
if not (len(_gc_rows) == 4 and all(len(r) == 16 for r in _gc_rows)):
    raise SystemExit("error: grand_cross_pal: expected 4 rows of 16, got %d rows"
                     % len(_gc_rows))
GRAND_CROSS_PAL = [[w & 0x7FFF for w in row] for row in _gc_rows]


# ---------------------------------------------------------------------------
# palette helpers (W3 bank_words method, gen_subweapon_tiles.py)
# ---------------------------------------------------------------------------
def bank_words(pal):
    off = 262144 + (pal - 0x100) * 32
    assert 0 <= pal - 0x100 < 256
    return [w & 0x7FFF for w in struct.unpack("<16H", EP[off:off + 32])]


def word_q5(w):
    w &= 0x7FFF
    return (w & 31, (w >> 5) & 31, (w >> 10) & 31)


def q5(rgb):
    return (rgb[0] >> 3, rgb[1] >> 3, rgb[2] >> 3)


BANK_WORDS = {b: bank_words(b) for b in (0x1AD, 0x1AE, 0x1AF)}
assert GRAND_CROSS_PAL[0] == BANK_WORDS[0x1AE], "gc pal[0] != bank 1AE"
assert GRAND_CROSS_PAL[1] == BANK_WORDS[0x1AF], "gc pal[1] != bank 1AF"
PAL_ROWS_Q5 = {0: [word_q5(w) for w in GRAND_CROSS_PAL[0]],
               1: [word_q5(w) for w in GRAND_CROSS_PAL[1]]}
BANK_Q5 = {b: [word_q5(w) for w in BANK_WORDS[b]]
           for b in (0x1AD, 0x1AE, 0x1AF)}


def load_atlas(bank):
    """Return (grid, stats). grid[y][x] = None (transparent/miss) or
    (bank_index, q5_colour); bank_index = lowest non-zero index in the
    bank with that 5-bit colour (W3 rule)."""
    words = BANK_WORDS[bank]
    lut = {}
    for i, w in enumerate(words):
        lut.setdefault(word_q5(w), []).append(i)
    pick = {}
    for k, idxs in lut.items():
        nz = [i for i in idxs if i != 0]
        pick[k] = nz[0] if nz else None
    im = Image.open(ATLAS_FILES[bank]).convert("RGBA")
    assert im.size == (64, 104), (ATLAS_FILES[bank].name, im.size)
    px = im.load()
    grid, misses, opaque, colours = [], 0, 0, set()
    for y in range(104):
        row = []
        for x in range(64):
            r, g, b, a = px[x, y]
            if a == 0:
                row.append(None)
                continue
            opaque += 1
            k = q5((r, g, b))
            colours.add(k)
            idx = pick.get(k)
            if idx is None:
                misses += 1
                row.append(None)
            else:
                row.append((idx, k))
        grid.append(row)
    stats = {"bank": "0x%03X" % bank, "path": ATLAS_FILES[bank].name,
             "width": 64, "height": 104, "opaquePixels": opaque,
             "distinctQ5Colours": len(colours), "misses": misses}
    return grid, stats


ATLASES = {}
ATLAS_STATS = {}
for _bank in (0x1AD, 0x1AE, 0x1AF):
    ATLASES[_bank], ATLAS_STATS["0x%03X" % _bank] = load_atlas(_bank)


# ---------------------------------------------------------------------------
# exact SMW GTE (rich_cross_crash.c xcc_shr12 / matrix / rotate / project)
# ---------------------------------------------------------------------------
def trunc_div(n, d):
    """C int64 division: truncates toward zero."""
    q = abs(n) // abs(d)
    return q if (n >= 0) == (d >= 0) or n == 0 else -q


def shr12(v):
    """xcc_shr12: floor shift by 12 for possibly-negative v."""
    if v >= 0:
        return v >> 12
    return -(((-v) + 4095) >> 12)


def rcos(a):
    return RCOS[a & 0xFFF]


def rsin(a):
    return RSIN[a & 0xFFF]


class GTE:
    """One baked (theta, ty) projector: trans + RotY(unk7E).RotZ(0x40).RotX(0)."""

    def __init__(self, theta, ty):
        unk7e = theta + 0x400
        self.trans = (-shr12(rcos(theta) * 0x60), ty,
                      shr12(rsin(theta) * 0x60) + 384)
        cy, sy = rcos(unk7e), rsin(unk7e)
        cz, sz = rcos(0x40), rsin(0x40)
        cx, sx = rcos(0), rsin(0)
        # exact integer ops from rich_cross_crash.c:616-628 (per-term trunc)
        self.m = [
            [trunc_div(cy * cz, 4096),
             trunc_div(sx * sy * cz, 16777216) - trunc_div(cx * sz, 4096),
             trunc_div(sx * cz, 4096) + trunc_div(cx * sy * sz, 16777216)],
            [trunc_div(cy * sz, 4096),
             trunc_div(sx * sy * sz, 16777216) + trunc_div(cx * cz, 4096),
             trunc_div(sx * sz, 4096) - trunc_div(cx * sy * cz, 16777216)],
            [-sy,
             trunc_div(sx * cy, 4096),
             trunc_div(cx * cy, 4096)],
        ]

    def rotate(self, v):
        m, t = self.m, self.trans
        return (
            trunc_div(m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], 4096) + t[0],
            trunc_div(m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2], 4096) + t[1],
            trunc_div(m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2], 4096) + t[2],
        )

    def project(self, v):
        rx, ry, rz = self.rotate(v)
        den = rz + 320
        if den == 0:                      # posXhi=0, base y=120 (4B.1 step 2)
            return (0, 120, rz)
        return (trunc_div(320 * rx, den), 120 + trunc_div(320 * ry, den), rz)

    def nclip(self, a, b, c):
        ax, ay, az = self.rotate(a)
        bx, by, bz = self.rotate(b)
        cx, cy, cz = self.rotate(c)
        return (ax * (by * cz - bz * cy) - ay * (bx * cz - bz * cx)
                + az * (bx * cy - by * cx))


def origin_priority(z):
    if z < 16:
        return 0x1F6
    if z > 998:
        return 0x10
    return (0xD0 - (z - 0x50)) & 0xFFFF


def flip_uvs(row):
    """Per-quad corner UVs; switch verbatim from rich_cross_crash.c:542-592
    (hi nibble of s_beamUV flag byte). Returns (u[4], v[4])."""
    u0, v0, w, h, fl = row
    u, v = [0] * 4, [0] * 4
    sw = fl & 0xF0
    if sw == 0x10:
        u[0], v[0] = u0 + w, v0
        u[1], v[1] = u0, v0
        u[2], v[2] = u0 + w, v0 + h
        u[3], v[3] = u0, v0 + h
    elif sw == 0x20:
        u[0], v[0] = u0, v0 + h
        u[1], v[1] = u0 + w, v0 + h
        u[2], v[2] = u0, v0
        u[3], v[3] = u0 + w, v0
    elif sw == 0x30:
        u[0], v[0] = u0 + w, v0 + h
        u[1], v[1] = u0, v0 + h
        u[2], v[2] = u0 + w, v0
        u[3], v[3] = u0, v0
    elif sw == 0x40:
        u[3], v[3] = u0, v0
        u[1], v[1] = u0 + w, v0
        u[2], v[2] = u0 + w, v0 + h
        u[0], v[0] = u0, v0 + h
    elif sw == 0x50:
        u[3], v[3] = u0 + w, v0
        u[1], v[1] = u0 + w, v0 + h
        u[2], v[2] = u0, v0 + h
        u[0], v[0] = u0, v0
    elif sw == 0x60:
        u[3], v[3] = u0, v0 + h
        u[1], v[1] = u0 + w, v0 + h
        u[2], v[2] = u0 + w, v0
        u[0], v[0] = u0, v0
    elif sw == 0x70:
        u[3], v[3] = u0 + w, v0 + h
        u[1], v[1] = u0, v0 + h
        u[2], v[2] = u0 + w, v0
        u[0], v[0] = u0, v0
    else:
        u[0], v[0] = u0, v0
        u[1], v[1] = u0 + w, v0
        u[2], v[2] = u0 + w, v0 + h
        u[3], v[3] = u0, v0 + h
    return u, v


def js_round(x):
    """JS Math.round (half toward +infinity), as used for atlas sampling."""
    return int(math.floor(x + 0.5))


# ---------------------------------------------------------------------------
# bake one frame to a canvas of (band, bank, bank_index, q5_colour) / None
# band: 0 = 1AD(mgd)/1AE, 1 = 1AF.  bank: source CLUT 0x1AD/0x1AE/0x1AF.
# ---------------------------------------------------------------------------
def bake_canvas(theta, ty, extents):
    gte = GTE(theta, ty)
    ox, oy, oz = gte.project((0, 0, 0))
    prio = origin_priority(oz)
    canvas = [[None] * CANVAS_W for _ in range(CANVAS_H)]
    visible = []
    for qi, q in enumerate(BEAM_QUADS):
        v0 = BEAM_VECS[q[0]]
        v1 = BEAM_VECS[q[1]]
        v2 = BEAM_VECS[q[3]]          # prim corner 2 = vec[q[3]]
        v3 = BEAM_VECS[q[2]]          # prim corner 3 = vec[q[2]]
        if gte.nclip(v0, v1, v2) < 0:
            continue
        pts = [gte.project(v) for v in (v0, v1, v2, v3)]
        xs = [p[0] - ox for p in pts]
        ys = [p[1] - oy for p in pts]
        for rx, ry in zip(xs, ys):
            extents[0] = min(extents[0], rx)
            extents[1] = max(extents[1], rx)
            extents[2] = min(extents[2], ry)
            extents[3] = max(extents[3], ry)
            assert CANVAS_OX <= rx <= -CANVAS_OX and CANVAS_OY <= ry <= -CANVAS_OY, \
                ("visible corner outside 64x96 canvas", theta, ty, qi, rx, ry)
        us, vs = flip_uvs(BEAM_UV[qi])
        visible.append((prio, qi, xs, ys, us, vs))
    # pack painter order: priority ascending (ENG:6906).  All quads of
    # one beam share the origin-z priority, so the stable sort keeps quad
    # order; later quads overwrite earlier ones where alpha > 0.
    visible.sort(key=lambda t: t[0])
    for _prio, qi, xs, ys, us, vs in visible:
        bank = {0xD: 0x1AD, 0xE: 0x1AE, 0xF: 0x1AF}[BEAM_UV[qi][4] & 0xF]
        band = 1 if bank == 0x1AF else 0
        u0, v0 = us[0], vs[0]
        u1, v1 = us[1], vs[1]
        u2, v2 = us[2], vs[2]
        x0, y0 = xs[0], ys[0]
        x1, y1 = xs[1], ys[1]
        x2, y2 = xs[2], ys[2]
        # forward affine screen = (a*u + b*v + e, c*u + d*v + f), ENG:737-755
        det = u0 * (v1 - v2) + u1 * (v2 - v0) + u2 * (v0 - v1)
        if det == 0:
            continue
        a = (x0 * (v1 - v2) + x1 * (v2 - v0) + x2 * (v0 - v1)) / det
        b = (u0 * (x1 - x2) + u1 * (x2 - x0) + u2 * (x0 - x1)) / det
        e = (u0 * (v1 * x2 - v2 * x1) + u1 * (v2 * x0 - v0 * x2)
             + u2 * (v0 * x1 - v1 * x0)) / det
        c = (y0 * (v1 - v2) + y1 * (v2 - v0) + y2 * (v0 - v1)) / det
        d = (u0 * (y1 - y2) + u1 * (y2 - y0) + u2 * (y0 - y1)) / det
        f = (u0 * (v1 * y2 - v2 * y1) + u1 * (v2 * y0 - v0 * y2)
             + u2 * (v0 * y1 - v1 * y0)) / det
        det2 = a * d - b * c
        if det2 == 0:
            continue
        umin, umax = min(us), max(us)
        vmin, vmax = min(vs), max(vs)
        atlas = ATLASES[bank]
        cx0 = max(0, min(xs) - CANVAS_OX)
        cx1 = min(CANVAS_W - 1, max(xs) - CANVAS_OX)
        cy0 = max(0, min(ys) - CANVAS_OY)
        cy1 = min(CANVAS_H - 1, max(ys) - CANVAS_OY)
        # footprint_any_v1 (verify2 4A): footprint radius from the inverse
        # affine, per quad (constant for the quad).
        dudx = d / det2
        dvdx = -c / det2
        dudy = -b / det2
        dvdy = a / det2
        R = min(6, max(1, math.ceil(max(abs(dudx), abs(dvdx),
                                         abs(dudy), abs(dvdy)))))
        for cyy in range(cy0, cy1 + 1):
            # Pixel (cx,cy) is sampled at rel (cx-32, cy-48): the integer
            # screen coordinate of the (trunc-to-int) projected corners.
            # See bake_canvas notes in the module docstring.
            Y = cyy + CANVAS_OY
            for cxx in range(cx0, cx1 + 1):
                X = cxx + CANVAS_OX
                dx, dy = X - e, Y - f
                u = (dx * d - b * dy) / det2
                v = (a * dy - dx * c) / det2
                cu = js_round(u) - ATLAS_BBOX_X
                cv = js_round(v) - ATLAS_BBOX_Y
                cand = []
                for sx in range(cu - R, cu + R + 1):
                    if not (umin - ATLAS_BBOX_X <= sx < umax - ATLAS_BBOX_X):
                        continue
                    if not (0 <= sx < 64):
                        continue
                    for sy in range(cv - R, cv + R + 1):
                        if not (vmin - ATLAS_BBOX_Y <= sy < vmax - ATLAS_BBOX_Y):
                            continue
                        if not (0 <= sy < 104):
                            continue
                        Xc = a * (sx + ATLAS_BBOX_X) + b * (sy + ATLAS_BBOX_Y) + e
                        Yc = c * (sx + ATLAS_BBOX_X) + d * (sy + ATLAS_BBOX_Y) + f
                        if abs(Xc - X) <= 0.5 and abs(Yc - Y) <= 0.5:
                            cand.append((sx, sy))
                if not cand:
                    # Magnified quad: no texel centre in this pixel, fall
                    # back to the single nearest-texel sample (same clips).
                    sx, sy = cu, cv
                    if not (umin - ATLAS_BBOX_X <= sx < umax - ATLAS_BBOX_X):
                        continue
                    if not (vmin - ATLAS_BBOX_Y <= sy < vmax - ATLAS_BBOX_Y):
                        continue
                    if not (0 <= sx < 64 and 0 <= sy < 104):
                        continue
                    cell = atlas[sy][sx]
                    if cell is None:
                        continue
                    idx, col = cell
                    canvas[cyy][cxx] = (band, bank, idx, col)
                    continue
                sr = sg = sb = n_op = 0
                for sx, sy in cand:
                    cell = atlas[sy][sx]
                    if cell is None:
                        continue
                    q = cell[1]
                    sr += q[0]
                    sg += q[1]
                    sb += q[2]
                    n_op += 1
                if n_op == 0:
                    continue
                # Round-mean q5 per channel (half up, exact integer form).
                avg = ((2 * sr + n_op) // (2 * n_op),
                       (2 * sg + n_op) // (2 * n_op),
                       (2 * sb + n_op) // (2 * n_op))
                idx, _dist = nearest_in_row(avg, BANK_Q5[bank])
                canvas[cyy][cxx] = (band, bank, idx, avg)
    return canvas, len(visible), prio


# ---------------------------------------------------------------------------
# cells: dominant band per 16px cell, colour remap into dominant row
# ---------------------------------------------------------------------------
def nearest_in_row(col, row_q5):
    """Nearest index 1..15 in 5-bit RGB Euclidean; tie -> lowest index."""
    best_i, best_d = None, None
    for i in range(1, 16):
        oc = row_q5[i]
        dist = ((col[0] - oc[0]) ** 2 + (col[1] - oc[1]) ** 2
                + (col[2] - oc[2]) ** 2)
        if best_d is None or dist < best_d:
            best_i, best_d = i, dist
    return best_i, best_d


def cells_from_canvas(canvas, agg):
    """Return placements [{col,row,pal,grid16}] sorted centre-out.
    agg accumulates cross-band / 1AD counters (shared across frames)."""
    out = []
    for row in range(6):
        for col in range(4):
            pix = [canvas[row * 16 + yy][col * 16 + xx]
                   for yy in range(16) for xx in range(16)]
            opaque = [p for p in pix if p is not None]
            if not opaque:
                continue
            agg["canvasOpaquePixels"] += len(opaque)
            for p in opaque:
                if p[1] == 0x1AD:
                    agg["oneAdPaintedPixels"] += 1
            nb0 = sum(1 for p in opaque if p[0] == 0)
            dom = 0 if nb0 >= len(opaque) - nb0 else 1   # tie -> band 0
            dom_bank = 0x1AE if dom == 0 else 0x1AF
            grid = [[0] * 16 for _ in range(16)]
            for yy in range(16):
                for xx in range(16):
                    p = canvas[row * 16 + yy][col * 16 + xx]
                    if p is None:
                        continue
                    _band, bank, idx, colr = p
                    if bank == dom_bank:
                        assert 1 <= idx <= 15
                        grid[yy][xx] = idx
                    else:
                        ni, dist2 = nearest_in_row(colr, PAL_ROWS_Q5[dom])
                        grid[yy][xx] = ni
                        agg["crossBandPixels"] += 1
                        key = "0x%03X->0x%03X" % (bank, dom_bank)
                        agg["crossByBank"][key] = \
                            agg["crossByBank"].get(key, 0) + 1
                        if bank == 0x1AD:
                            agg["crossFrom1ADPixels"] += 1
                        oc = PAL_ROWS_Q5[dom][ni]
                        md = max(abs(colr[k] - oc[k]) for k in range(3))
                        if md > agg["crossMaxDelta5"]:
                            agg["crossMaxDelta5"] = md
                        if dist2 > agg["crossMaxEuclidSq5"]:
                            agg["crossMaxEuclidSq5"] = dist2
                        if md > 0:
                            agg["crossColourChangedPixels"] += 1
            out.append({"col": col, "row": row, "pal": dom, "grid": grid})

    def sort_key(pl):
        cx = pl["col"] * 16 + 8 + CANVAS_OX   # cell centre, rel canvas origin
        cy = pl["row"] * 16 + 8 + CANVAS_OY
        return (cx * cx + cy * cy, pl["row"], pl["col"])

    out.sort(key=sort_key)
    return out


def encode_tile(sub):
    """8x8 palette indices (-1/0 transparent) -> 32B SNES 4bpp planar."""
    out = bytearray(32)
    for r in range(8):
        p0 = p1 = p2 = p3 = 0
        for x in range(8):
            v = sub[r][x]
            if v < 0:
                v = 0
            assert 0 <= v <= 15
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


# ---------------------------------------------------------------------------
# configs / frame selection (runtime mapping for timeline estimate + audit)
# ---------------------------------------------------------------------------
CONFIGS = [
    {"name": "primary_3ty_x32theta", "tyBands": [-128, 0, 128],
     "thetaSteps": 32,
     "tyIntervals": [(-10 ** 9, -65), (-64, 64), (65, 10 ** 9)]},
    {"name": "fallback1_2ty_x32theta", "tyBands": [-96, 96],
     "thetaSteps": 32,
     "tyIntervals": [(-10 ** 9, -1), (0, 10 ** 9)]},
    {"name": "fallback2_2ty_x24theta", "tyBands": [-96, 96],
     "thetaSteps": 24,
     "tyIntervals": [(-10 ** 9, -1), (0, 10 ** 9)]},
]


def bake_theta(step, steps):
    return (step * 4096 + steps // 2) // steps


def select_frame(cfg, ty, unk7c):
    tb = None
    for i, (lo, hi) in enumerate(cfg["tyIntervals"]):
        if lo <= ty <= hi:
            tb = i
            break
    assert tb is not None
    steps = cfg["thetaSteps"]
    # floor((angle + half_step) / step_angle) mod steps; for 32 steps this
    # is exactly ((unk7C + 0x40) >> 7) & 31.  Angle reduced mod 4096 first.
    step = (((unk7c & 0xFFF) + 4096 // (2 * steps)) * steps // 4096) % steps
    return tb * steps + step


def corner_rel(theta, ty):
    gte = GTE(theta, ty)
    ox, oy, _oz = gte.project((0, 0, 0))
    out = []
    for v in BEAM_VECS:
        x, y, _z = gte.project(v)
        out.append((x - ox, y - oy))
    return out


def quantisation_audit(cfg):
    steps = cfg["thetaSteps"]
    half_theta = 4096 // (2 * steps)
    n_ty = len(cfg["tyBands"])

    def run(ty_samples_for_band):
        mx = mxx = mxy = 0
        worst = None
        for tb, ty_bake in enumerate(cfg["tyBands"]):
            for step in range(steps):
                theta_bake = bake_theta(step, steps)
                baked = corner_rel(theta_bake, ty_bake)
                for dth in (-half_theta, half_theta):
                    for ty in ty_samples_for_band(tb, ty_bake):
                        exact = corner_rel(theta_bake + dth, ty)
                        for vi in range(44):
                            dx = abs(baked[vi][0] - exact[vi][0])
                            dy = abs(baked[vi][1] - exact[vi][1])
                            mxx = max(mxx, dx)
                            mxy = max(mxy, dy)
                            if max(dx, dy) > mx:
                                mx = max(dx, dy)
                                worst = {"tyBand": tb, "thetaStep": step,
                                         "thetaBake": theta_bake,
                                         "thetaExact": theta_bake + dth,
                                         "tyBake": ty_bake, "tyExact": ty,
                                         "vecIndex": vi,
                                         "bakedRel": list(baked[vi]),
                                         "exactRel": list(exact[vi]),
                                         "dx": dx, "dy": dy}
        return {"maxDevAxis": mx, "maxDevX": mxx, "maxDevY": mxy,
                "worst": worst}

    if n_ty == 3:
        prim = run(lambda _tb, b: [max(FEASIBLE_TY_MIN, b - 64),
                                   min(FEASIBLE_TY_MAX, b + 64)])
        prim_method = ("theta = step<<7 +/- 0x40 combined with "
                       "ty = tyBake +/- 64 (the 128-wide ty-band half-width "
                       "and theta half-step of verify 4B.1/C5); all 44 vec "
                       "corners, rel to projected origin")
    else:
        def _band_ends(tb, _b):
            lo, hi = cfg["tyIntervals"][tb]
            return [max(lo, FEASIBLE_TY_MIN), min(hi, FEASIBLE_TY_MAX)]
        prim = run(_band_ends)
        prim_method = ("theta +/- half-step combined with ty at the "
                       "runtime band-interval endpoints (feasible range "
                       "clipped); all 44 vec corners, rel to origin")

    def _extreme_ends(tb, _b):
        lo, hi = cfg["tyIntervals"][tb]
        return [max(lo, FEASIBLE_TY_MIN), min(hi, FEASIBLE_TY_MAX)]

    extreme = run(_extreme_ends)
    extreme["method"] = ("theta +/- half-step combined with ty at feasible "
                         "runtime-band interval endpoints "
                         "[-192,-65]/[-64,64]/[65,224] for the primary "
                         "config; informational (spawn ty up to +224 sits "
                         "96 from bake +128, outside the +/-64 band)")
    prim["method"] = prim_method
    return prim, extreme


# ---------------------------------------------------------------------------
# peak stream-homes estimate (documented timeline simulation)
# ---------------------------------------------------------------------------
def beam_age_states():
    """[(ty, unk7C)] per update age 1..life, exact posY/velY recurrence."""
    pos_yq = 352 * 65536
    vel = -6 * 65536
    unk7c = 0
    states = [None]   # age 0 = spawn tick (hidden)
    while True:
        if (pos_yq >> 16) < -64:
            break
        if (pos_yq >> 16) < 0:
            vel -= 65536 // 2
        pos_yq += vel
        unk7c += 0x60
        states.append(((pos_yq >> 16) - 128, unk7c))
    return states


def column_segments_by_tick(max_tick):
    """Root column segment count (16px segments across primW) per tick,
    posX=128 centre assumption; step1 queue tick = 38, step2 odd-tick
    widen to 45, step3 128t hold, step4 inc=3/tick to width>248 death."""
    segs = [0] * (max_tick + 1)
    step, unk7e, unk80, unk7c, hold = 1, 0, 1, 0, 0
    width = 1
    segs[0] = 1
    for tick in range(1, max_tick + 1):
        if step == 1:
            unk7e += 3
            width = 1
            if (unk7e & 0xFF) >= 0x70:
                step = 2
        elif step == 2:
            if tick & 1:
                unk7c += 1
                unk80 = (unk80 + 2) & 0xFF
                if unk80 >= 0x2C:
                    step = 3
            width = unk80
        elif step == 3:
            width = 45
            hold += 1
            if hold >= 128:
                step = 4
                unk7c = 22
        elif step == 4:
            unk7c += 3
            left = max(0, min(255, 128 - unk7c))
            right = max(0, min(255, 128 + unk7c))
            width = right - left
            if width > 248:
                width = 0
                step = 5
        segs[tick] = (width + 15) // 16 if width > 0 else 0
    return segs


def peak_stream_estimate(cfg, frames):
    states = beam_age_states()
    spawn_ticks = [39 + 24 * i for i in range(6)]  # queue38 + skip + cycle24
    max_tick = 320
    col_segs = column_segments_by_tick(max_tick)
    peak = peak_beams = -1
    peak_tick = None
    peak_detail = None
    for tick in range(max_tick + 1):
        cells = set()
        n_beams = 0
        for s in spawn_ticks:
            age = tick - s
            if 1 <= age < len(states):
                ty, unk7c = states[age]
                fi = select_frame(cfg, ty, unk7c)
                n_beams += 1
                for pl in frames[fi]["places"]:
                    cells.add(pl["cell"])
        part_allow = 6 if 40 <= tick <= 232 else 0
        total = len(cells) + col_segs[tick] + part_allow
        if len(cells) > peak_beams:
            peak_beams = len(cells)
        if total > peak:
            peak = total
            peak_tick = tick
            peak_detail = {"tick": tick, "beamDistinctCells": len(cells),
                           "beamsAlive": n_beams,
                           "columnSegments": col_segs[tick],
                           "particleKindsAllowance": part_allow}
    return {"peakStreamHomesEstimate": peak,
            "peakBeamDistinctCells": peak_beams,
            "peakAt": peak_detail,
            "method": ("timeline sim: 6 beams spawn t=39+24k, posY/velY/"
                       "unk7C recurrence exact; distinct beam cellIds live "
                       "that tick + column 16px segments that tick (root "
                       "sim, posX=128) + 6 particle-kind allowance while "
                       "particles live (t=40..232)")}


# ---------------------------------------------------------------------------
# build one config
# ---------------------------------------------------------------------------
def build_config(cfg):
    steps = cfg["thetaSteps"]
    agg = {"canvasOpaquePixels": 0, "oneAdPaintedPixels": 0,
           "crossBandPixels": 0, "crossFrom1ADPixels": 0,
           "crossColourChangedPixels": 0, "crossMaxDelta5": 0,
           "crossMaxEuclidSq5": 0, "crossByBank": {}}
    subtiles = [bytes(32)]              # index 0 = blank subtile (spec 4B.1.6)
    sub_seen = {bytes(32): 0}
    cell_sigs = []
    cell_seen = {}
    frames = []
    vis_counts = []
    extents = [10 ** 9, -10 ** 9, 10 ** 9, -10 ** 9]
    placements_counts = []
    for ty_bake in cfg["tyBands"]:
        for step in range(steps):
            theta = bake_theta(step, steps)
            canvas, nvis, _prio = bake_canvas(theta, ty_bake, extents)
            vis_counts.append(nvis)
            cells = cells_from_canvas(canvas, agg)
            placements_counts.append(len(cells))
            places = []
            for cell in cells:
                grid = cell["grid"]
                sig = []
                for (sy, sx) in ((0, 0), (0, 8), (8, 0), (8, 8)):  # TL TR BL BR
                    sub = [[grid[sy + r][sx + c] for c in range(8)]
                           for r in range(8)]
                    payload = encode_tile(sub)
                    idx = sub_seen.get(payload)
                    if idx is None:
                        idx = len(subtiles)
                        sub_seen[payload] = idx
                        subtiles.append(payload)
                    sig.append(idx)
                sig = tuple(sig)
                cid = cell_seen.get(sig)
                if cid is None:
                    cid = len(cell_sigs)
                    cell_seen[sig] = cid
                    cell_sigs.append(sig)
                places.append({"col": cell["col"], "row": cell["row"],
                               "pal": cell["pal"], "cell": cid})
            frames.append({"anchorDx": -32, "anchorDy": -48,
                           "places": places})
    total_px = agg["canvasOpaquePixels"]
    prim_audit, extreme_audit = quantisation_audit(cfg)
    peak = peak_stream_estimate(cfg, frames)
    ledger = {
        "frames": len(frames),
        "thetaSteps": steps,
        "tyBandsBake": list(cfg["tyBands"]),
        "placementsTotal": sum(placements_counts),
        "placementsMax": max(placements_counts),
        "placementsMin": min(placements_counts),
        "placementsMean": round(sum(placements_counts)
                                 / len(placements_counts), 6),
        "uniqueSubtilesIncludingBlank0": len(subtiles),
        "subtilePayloadBytes": len(subtiles) * 32,
        "uniqueCells": len(cell_sigs),
        "cellSubBytes": len(cell_sigs) * 8,
        "visibleQuadsPerFrameMin": min(vis_counts),
        "visibleQuadsPerFrameMax": max(vis_counts),
        "visibleQuadsPerFrameMean": round(sum(vis_counts)
                                           / len(vis_counts), 6),
        "canvasOpaquePixelsTotal": total_px,
        "oneAdPaintedPixels": agg["oneAdPaintedPixels"],
        "crossBandPixels": agg["crossBandPixels"],
        "crossBandPercent": round(100.0 * agg["crossBandPixels"] / total_px, 6)
        if total_px else 0.0,
        "crossByBank": agg["crossByBank"],
        "crossFrom1ADPixels": agg["crossFrom1ADPixels"],
        "crossColourChangedPixels": agg["crossColourChangedPixels"],
        "crossColourChangedPercent": round(
            100.0 * agg["crossColourChangedPixels"] / total_px, 6)
        if total_px else 0.0,
        "crossMaxChannelDelta5": agg["crossMaxDelta5"],
        "crossMaxEuclideanSq5": agg["crossMaxEuclidSq5"],
        "peakStreamHomesEstimate": peak["peakStreamHomesEstimate"],
        "peakStreamDetail": peak,
        "visibleCornerRelExtents": {"minX": extents[0], "maxX": extents[1],
                                    "minY": extents[2], "maxY": extents[3]},
    }
    return {"cfg": cfg, "frames": frames, "subtiles": subtiles,
            "cellSigs": cell_sigs, "ledger": ledger,
            "quantisation": {"primary": prim_audit,
                             "feasibleExtremes": extreme_audit}}


def fallback_triggered(result):
    led = result["ledger"]
    return (led["uniqueSubtilesIncludingBlank0"] > 2600
            or led["peakStreamHomesEstimate"] > 64)


# ---------------------------------------------------------------------------
# C/H emission (verify 4B.2 final struct, exactly)
# ---------------------------------------------------------------------------
def generate_texts(result):
    cfg = result["cfg"]
    frames = result["frames"]
    subtiles = result["subtiles"]
    cell_sigs = result["cellSigs"]
    led = result["ledger"]
    n_frames = len(frames)
    max_places = led["placementsMax"]

    h_lines = [
        "/* SPDX-License-Identifier: AGPL-3.0-or-later */",
        "/* rich_gc_beam_art.h - generated Grand Cross beam frames.",
        " * Generated by art_w3/gen_gc_beam_tiles.py (verify spec 4B.1).",
        " * Do NOT hand-edit; regenerate.  See gc_beam_manifest.json.",
        " *",
        " * Frame index: tyBand * GC_BEAM_THETA_STEPS + thetaStep,",
        " * theta = thetaStep << 7 for the primary 32-step config.",
        " * GcBeamPlace.cell is a gc_beam_cellsub index (0xFFFF = blank;",
        " * blank cells are omitted from placement lists).  Pal:",
        " * 0 = band A (grand_cross_pal[0], logical id 4),",
        " * 1 = band B (grand_cross_pal[1], logical id 5).",
        " * Subtile 0 in gc_beam_subtiles is the all-zero blank subtile.",
        " */",
        "#ifndef RICH_GC_BEAM_ART_H",
        "#define RICH_GC_BEAM_ART_H",
        "",
        "#include <stdint.h>",
        "",
        "#define GC_BEAM_FRAME_COUNT %du" % n_frames,
        "#define GC_BEAM_THETA_STEPS %du" % cfg["thetaSteps"],
        "#define GC_BEAM_TY_BAND_COUNT %du" % len(cfg["tyBands"]),
        "#define GC_BEAM_SUBTILE_COUNT %du" % len(subtiles),
        "#define GC_BEAM_CELL_COUNT %du" % len(cell_sigs),
        "#define GC_BEAM_PLACE_MAX %du" % max_places,
        "#define GC_BEAM_CANVAS_W 64u",
        "#define GC_BEAM_CANVAS_H 96u",
        "#define GC_BEAM_BLANK_CELL 0xFFFFu",
        "#define GC_BEAM_BLANK_SUBTILE 0u",
        "",
        "typedef struct { uint8_t col, row, pal; uint16_t cell; } GcBeamPlace;",
        "typedef struct { int8_t anchorDx, anchorDy; uint8_t count;",
        "  const GcBeamPlace *places; } GcBeamFrame;",
        "",
        "extern const GcBeamFrame gc_beam_frames[%d];" % n_frames,
        "extern const uint8_t gc_beam_subtiles[%d][32];" % len(subtiles),
        "extern const uint16_t gc_beam_cellsub[%d][4];" % len(cell_sigs),
        "",
        "#endif /* RICH_GC_BEAM_ART_H */",
        "",
    ]
    h_text = "\n".join(h_lines)

    c_lines = [
        "/* SPDX-License-Identifier: AGPL-3.0-or-later */",
        "/* rich_gc_beam_art.c - generated Grand Cross beam frames.",
        " * Generated by art_w3/gen_gc_beam_tiles.py (verify spec 4B.1).",
        " * Do NOT hand-edit tile bytes; regenerate.",
        " * Config: %s, %d frames, %d unique subtiles (incl. blank 0),"
        % (cfg["name"], n_frames, len(subtiles)),
        " * %d unique cells.  Subtile payloads are 32B SNES 4bpp planar." % len(cell_sigs),
        " */",
        '#include "rich_gc_beam_art.h"',
        "",
        "const uint8_t gc_beam_subtiles[%d][32] = {" % len(subtiles),
    ]
    for i, payload in enumerate(subtiles):
        hex_bytes = ", ".join("0x%02X" % b for b in payload)
        c_lines.append("  { %s }, /* gc_beam_subtiles[%d] */" % (hex_bytes, i))
    c_lines.append("};")
    c_lines.append("")
    c_lines.append("const uint16_t gc_beam_cellsub[%d][4] = {" % len(cell_sigs))
    for i, sig in enumerate(cell_sigs):
        c_lines.append("  { %d, %d, %d, %d }, /* gc_beam_cellsub[%d] */"
                       % (sig[0], sig[1], sig[2], sig[3], i))
    c_lines.append("};")
    c_lines.append("")
    dummy_needed = any(len(fr["places"]) == 0 for fr in frames)
    if dummy_needed:
        c_lines.append("static const GcBeamPlace gc_beam_empty_places[1] = {"
                       " { 0, 0, 0, GC_BEAM_BLANK_CELL } };")
        c_lines.append("")
    for fi, fr in enumerate(frames):
        if fr["places"]:
            c_lines.append("static const GcBeamPlace gc_beam_f%03d_places[%d] = {"
                           % (fi, len(fr["places"])))
            for pl in fr["places"]:
                c_lines.append("  { %d, %d, %d, %d },"
                               % (pl["col"], pl["row"], pl["pal"], pl["cell"]))
            c_lines.append("};")
    c_lines.append("")
    c_lines.append("const GcBeamFrame gc_beam_frames[%d] = {" % n_frames)
    for fi, fr in enumerate(frames):
        ptr = ("gc_beam_f%03d_places" % fi) if fr["places"] \
            else "gc_beam_empty_places"
        c_lines.append("  { %d, %d, %d, %s }, /* frame %d */"
                       % (fr["anchorDx"], fr["anchorDy"],
                          len(fr["places"]), ptr, fi))
    c_lines.append("};")
    c_lines.append("")
    c_text = "\n".join(c_lines)
    return h_text, c_text


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------
def main():
    attempts = []
    selected = None
    for ci, cfg in enumerate(CONFIGS):
        result = build_config(cfg)
        led = result["ledger"]
        attempts.append({"config": cfg["name"],
                         "frames": led["frames"],
                         "uniqueSubtilesIncludingBlank0":
                             led["uniqueSubtilesIncludingBlank0"],
                         "peakStreamHomesEstimate":
                             led["peakStreamHomesEstimate"],
                         "placementsMax": led["placementsMax"],
                         "triggeredFallback": fallback_triggered(result)
                         and ci < len(CONFIGS) - 1})
        selected = result
        if not fallback_triggered(result):
            break
    cfg = selected["cfg"]
    led = selected["ledger"]
    quant = selected["quantisation"]

    h_text, c_text = generate_texts(selected)
    h_bytes = h_text.encode("utf-8")
    c_bytes = c_text.encode("utf-8")
    det_hash = sha256_bytes(c_bytes + b"\n" + h_bytes)

    miss_1ae = ATLAS_STATS["0x1AE"]["misses"]
    miss_1af = ATLAS_STATS["0x1AF"]["misses"]
    miss_1ad = ATLAS_STATS["0x1AD"]["misses"]
    if miss_1ae != 0 or miss_1af != 0:
        sys.exit("error: 5-bit colour misses in 1AE/1AF atlases: %d/%d"
                 % (miss_1ae, miss_1af))

    (OUT / "rich_gc_beam_art.h").write_bytes(h_bytes)
    (OUT / "rich_gc_beam_art.c").write_bytes(c_bytes)

    print("config                  : %s" % cfg["name"])
    print("frames                  : %d" % led["frames"])
    print("placements max/min/mean : %d / %d / %.3f (total %d)"
          % (led["placementsMax"], led["placementsMin"],
             led["placementsMean"], led["placementsTotal"]))
    print("unique subtiles         : %d (%d bytes incl. blank 0)"
          % (led["uniqueSubtilesIncludingBlank0"], led["subtilePayloadBytes"]))
    print("unique cells            : %d" % led["uniqueCells"])
    print("peak stream homes est.  : %d (detail: %s)"
          % (led["peakStreamHomesEstimate"], led["peakStreamDetail"]["peakAt"]))
    print("visible quads/frame     : min %d max %d mean %.3f"
          % (led["visibleQuadsPerFrameMin"], led["visibleQuadsPerFrameMax"],
             led["visibleQuadsPerFrameMean"]))
    print("corner rel extents      : x %d..%d y %d..%d"
          % (led["visibleCornerRelExtents"]["minX"],
             led["visibleCornerRelExtents"]["maxX"],
             led["visibleCornerRelExtents"]["minY"],
             led["visibleCornerRelExtents"]["maxY"]))
    print("quantisation primary    : max %d px/axis (x %d y %d)"
          % (quant["primary"]["maxDevAxis"], quant["primary"]["maxDevX"],
             quant["primary"]["maxDevY"]))
    print("quantisation extremes   : max %d px/axis (x %d y %d)"
          % (quant["feasibleExtremes"]["maxDevAxis"],
             quant["feasibleExtremes"]["maxDevX"],
             quant["feasibleExtremes"]["maxDevY"]))
    print("cross-band remapped     : %d px = %.3f%% (colour-changed %.3f%%, "
          "max channel delta %d/31)"
          % (led["crossBandPixels"], led["crossBandPercent"],
             led["crossColourChangedPercent"], led["crossMaxChannelDelta5"]))
    print("1AD painted pixels      : %d (misses %d)"
          % (led["oneAdPaintedPixels"], miss_1ad))
    print("determinism sha256      : %s" % det_hash)
    print("fallbacks used          : %s" % (len(attempts) > 1))
    for _name in ("rich_gc_beam_art.c", "rich_gc_beam_art.h"):
        _p = OUT / _name
        print("%s: %d bytes sha256 %s" % (_name, _p.stat().st_size,
                                         sha256_file(_p)))


if __name__ == "__main__":
    main()
