#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Build the Richter pose atlas: palette, 4bpp tiles, OAM lists, pose table.

Reads <pack>/assets/poses/pose_%03d_bodyonly.png and <pack>/data/anims.json,
writes to --out:

  richter_atlas.h   declarations (contract types + extern arrays)
  richter_atlas.c   rich_pal / rich_tiles / rich_oam / rich_poses / rich_pose_used
  atlas.json        per-pose bbox, feet anchor, OAM slice, tile count
  preview.png       the used poses re-composited from tiles + OAM, 4x nearest

The generated .c is emitted unwrapped; the packaging pipeline adds the
RICHTER_PORT wrapper around it.

The default build encodes only the poses referenced by data/anims.json (104 of
212). The other 108 rich_poses slots stay zeroed and flagged 0 in
rich_pose_used, so anim steps keep working against the unchanged pose-id space
(1..212) while rich_tiles/rich_oam carry no dead data. `--all` emits all 212
poses for development comparison.

Rules that make the output deterministic (see README):
  * palette: index 0 = transparent, 1..15 = the 15 opaque RGB colours sorted by
    descending pixel count over all 212 poses, ties by ascending BGR555 word.
  * tiles: canvas-aligned 8x8 grid (origin = 80x80 canvas top-left), only tiles
    that contain at least one opaque pixel; a pose's tiles are visited y then x.
  * global tile dedupe: first appearance in pose-id order, then y,x.
  * OAM entry: (x, y) = tile grid origin in canvas pixels, 8x8, pal/prio/flip 0.

Usage:
  python build_atlas.py --pack <pack_dir> --out <out_dir>
  python build_atlas.py --pack <pack_dir> --out <out_dir> --all
  python build_atlas.py --pack <pack_dir> --out <out_dir> --check
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

# --- constants -----------------------------------------------------------
CANVAS = 80
TILE = 8
N_POSES = 212
PAL_SIZE = 16
N_COLOURS = 15          # opaque colours, indices 1..15

# preview layout (render_preview below is the single definition of the sheet)
PREVIEW_COLS = 8
PREVIEW_CELL_W = 88
PREVIEW_CELL_H = 104
PREVIEW_PAD = 4
PREVIEW_SCALE = 4
BG_A = (40, 44, 60)
BG_B = (52, 56, 72)
BG_EDGE = (24, 24, 32)
GRID = (70, 74, 96)
LABEL = (226, 226, 232)
BBOX = (60, 140, 90)
ANCHOR = (236, 64, 200)

# --- C types -------------------------------------------------------------
# Field order is fixed by CONTRACT.md; the atlas needs only RichOam/RichPose.
RICH_OAM_FIELDS = ("x", "y", "tile", "pal", "prio", "hflip", "vflip")
RICH_POSE_FIELDS = ("w", "h", "ax", "ay", "oamFirst", "oamCount", "hurtRow")

OAM_SIZE = 10   # sizeof(RichOam): 2*int16 + uint16 + 4*uint8
POSE_SIZE = 10  # sizeof(RichPose): 8 bytes of payload + 2 bytes tail padding


# --- encoding helpers ----------------------------------------------------
def bgr555(rgb):
    r, g, b = rgb
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


def rgb555_expand(word):
    """BGR555 -> RGB888, same expansion as hud-extraction/tools/hudextract.py."""
    r = (word & 0x1F) * 255 // 31
    g = ((word >> 5) & 0x1F) * 255 // 31
    b = ((word >> 10) & 0x1F) * 255 // 31
    return (r, g, b)


def encode_tile(block):
    """8x8 uint8 palette indices -> 32 B SNES 4bpp planar.

    bytes 0..15  : plane 0/1 row-interleaved (row0 p0, row0 p1, ...)
    bytes 16..31 : plane 2/3 row-interleaved
    Bit 7 of each plane byte is the leftmost pixel.
    """
    out = bytearray(32)
    for r in range(TILE):
        p0 = p1 = p2 = p3 = 0
        for x in range(TILE):
            v = int(block[r, x])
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


def decode_tile(tile):
    """32 B SNES 4bpp planar -> 8x8 uint8 palette indices (inverse of above)."""
    block = np.zeros((TILE, TILE), np.uint8)
    for r in range(TILE):
        p0 = tile[2 * r]
        p1 = tile[2 * r + 1]
        p2 = tile[16 + 2 * r]
        p3 = tile[17 + 2 * r]
        for x in range(TILE):
            bit = 7 - x
            block[r, x] = (((p3 >> bit) & 1) << 3 | ((p2 >> bit) & 1) << 2
                           | ((p1 >> bit) & 1) << 1 | ((p0 >> bit) & 1))
    return block


def png_bytes(img):
    """Deterministic PNG bytes (no timestamp/text chunks)."""
    import io
    buf = io.BytesIO()
    img.save(buf, format="PNG", optimize=False)
    return buf.getvalue()


# --- inputs --------------------------------------------------------------
def pose_path(pose_dir, pid):
    return pose_dir / ("pose_%03d_bodyonly.png" % pid)


def load_poses(pose_dir):
    imgs = {}
    for pid in range(1, N_POSES + 1):
        path = pose_path(pose_dir, pid)
        if not path.is_file():
            raise SystemExit("missing pose PNG: %s" % path)
        rgba = np.array(Image.open(path).convert("RGBA"), dtype=np.uint8)
        if rgba.shape != (CANVAS, CANVAS, 4):
            raise SystemExit("%s: expected %dx%d RGBA, got %s"
                             % (path.name, CANVAS, CANVAS, rgba.shape))
        alpha = rgba[:, :, 3]
        if not np.isin(alpha, (0, 255)).all():
            raise SystemExit("%s: partial alpha (atlas needs binary alpha)"
                             % path.name)
        imgs[pid] = rgba
    return imgs


def used_pose_ids(anims_path):
    if not anims_path.is_file():
        raise SystemExit("missing anims.json: %s" % anims_path)
    anims = json.loads(anims_path.read_text(encoding="utf-8"))
    used = set()
    for clip in anims.values():
        for step in clip["steps"]:
            used.add(int(step[0]))
    return used


def build_palette(imgs):
    """Exact RGBA->index map. Returns (colours, words, counts).

    colours[i] is the RGB of index i+1; words[i] its BGR555 word.
    """
    counts = {}
    for rgba in imgs.values():
        flat = rgba.reshape(-1, 4)
        opaque = flat[flat[:, 3] > 0]
        cols, cc = np.unique(opaque, axis=0, return_counts=True)
        for c, n in zip(cols, cc):
            key = (int(c[0]), int(c[1]), int(c[2]))
            counts[key] = counts.get(key, 0) + int(n)
    if len(counts) != N_COLOURS:
        raise SystemExit("expected %d opaque colours, found %d"
                         % (N_COLOURS, len(counts)))
    order = sorted(counts, key=lambda c: (-counts[c], bgr555(c)))
    words = [bgr555(c) for c in order]
    if len(set(words)) != N_COLOURS:
        raise SystemExit("two source colours collapse to one BGR555 word")
    return order, words, counts


def quantize(rgba, colours):
    """RGBA -> uint8 index map, 0 = transparent. Exact, no nearest-colour."""
    lut = {c: i + 1 for i, c in enumerate(colours)}
    h, w = rgba.shape[:2]
    idx = np.zeros((h, w), np.uint8)
    opaque = rgba[:, :, 3] > 0
    flat = rgba[:, :, :3]
    for c, i in lut.items():
        hit = (flat[:, :, 0] == c[0]) & (flat[:, :, 1] == c[1]) \
            & (flat[:, :, 2] == c[2]) & opaque
        idx[hit] = i
    mapped = np.zeros((h, w), bool)
    for c in lut:
        mapped |= (flat[:, :, 0] == c[0]) & (flat[:, :, 1] == c[1]) \
            & (flat[:, :, 2] == c[2])
    if (opaque & ~mapped).any():
        raise SystemExit("opaque pixel with an unmapped colour")
    if (idx[~opaque] != 0).any():
        raise SystemExit("transparent pixel got a palette index")
    return idx


def bbox_of(idx):
    ys, xs = np.where(idx != 0)
    return int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())


# --- build ---------------------------------------------------------------
class Atlas:
    def __init__(self, pack_dir, include_all=False):
        self.include_all = include_all
        self.pack_dir = Path(pack_dir)
        self.pose_dir = self.pack_dir / "assets" / "poses"
        self.anims_path = self.pack_dir / "data" / "anims.json"
        self.imgs = load_poses(self.pose_dir)
        self.used = used_pose_ids(self.anims_path)
        self.colours, self.words, self.colour_counts = build_palette(self.imgs)
        self.idx = {pid: quantize(rgba, self.colours)
                    for pid, rgba in self.imgs.items()}
        self.tile_index = {}     # 32-byte tile -> global index
        self.tiles = []
        self.oam = []
        self.poses = []          # 212 entries, dicts

        for pid in range(1, N_POSES + 1):
            if pid not in self.used and not include_all:
                # Keep the full id space: unused slots are zero, never shifted.
                self.poses.append({
                    "id": pid,
                    "used": 0,
                    "bbox": [0, 0, 0, 0],
                    "w": 0,
                    "h": 0,
                    "ax": 0,
                    "ay": 0,
                    "oamFirst": 0,
                    "oamCount": 0,
                    "tileCount": 0,
                    "hurtRow": 0,
                })
                continue
            idx = self.idx[pid]
            x0, y0, x1, y1 = bbox_of(idx)
            first = len(self.oam)
            for ty in range(y0 // TILE, y1 // TILE + 1):
                for tx in range(x0 // TILE, x1 // TILE + 1):
                    block = idx[ty * TILE:ty * TILE + TILE,
                                tx * TILE:tx * TILE + TILE]
                    if not block.any():
                        continue        # fully transparent tile: nothing to draw
                    data = encode_tile(block)
                    if data not in self.tile_index:
                        self.tile_index[data] = len(self.tiles)
                        self.tiles.append(data)
                    self.oam.append((tx * TILE, ty * TILE,
                                     self.tile_index[data], 0, 0, 0, 0))
            self.poses.append({
                "id": pid,
                "used": 1 if pid in self.used else 0,
                "bbox": [x0, y0, x1, y1],
                "w": x1 - x0 + 1,
                "h": y1 - y0 + 1,
                "ax": (x0 + x1) // 2,
                "ay": y1,
                "oamFirst": first,
                "oamCount": len(self.oam) - first,
                "tileCount": len(self.oam) - first,
                "hurtRow": 0,
            })

    # -- JSON -------------------------------------------------------------
    def atlas_json(self):
        by_id = {p["id"]: p for p in self.poses}
        used_tiles = set()
        for p in self.poses:
            if not p["used"]:
                continue
            for e in self.oam[p["oamFirst"]:p["oamFirst"] + p["oamCount"]]:
                used_tiles.add(e[2])
        doc = {
            "schema": "richter-port/1",
            "package": "atlas",
            "build": "all" if self.include_all else "used-only",
            "canvas": CANVAS,
            "palette": [{
                "index": 0,
                "rgba": [0, 0, 0, 0],
                "bgr555": "0x0000",
                "rgb888": [0, 0, 0],
                "pixels": 0,
            }] + [{
                "index": i + 1,
                "rgba": [c[0], c[1], c[2], 255],
                "bgr555": "0x%04X" % self.words[i],
                "rgb888": list(rgb555_expand(self.words[i])),
                "pixels": self.colour_counts[c],
            } for i, c in enumerate(self.colours)],
            "counts": {
                "poses": N_POSES,
                "encodedPoses": sum(1 for p in self.poses if p["oamCount"] > 0),
                "usedPoses": sum(p["used"] for p in self.poses),
                "uniqueTiles": len(self.tiles),
                "usedTiles": len(used_tiles),
                "oamEntries": len(self.oam),
                "usedOamEntries": sum(p["oamCount"] for p in self.poses
                                      if p["used"]),
            },
            "poses": [by_id[pid] for pid in range(1, N_POSES + 1)],
        }
        return doc

    # -- preview ----------------------------------------------------------
    def preview_image(self):
        return render_preview([0] + self.words, self.tiles, self.oam,
                              self.poses)

    # -- C ----------------------------------------------------------------
    def header_text(self):
        if self.include_all:
            build_note = [
                " * Full build (--all): all 212 poses are encoded. This layout is",
                " * for development comparison only; the shipping build trims to the",
                " * poses that data/anims.json references.",
            ]
        else:
            n_used = sum(p["used"] for p in self.poses)
            build_note = [
                " * Default build: only the %d poses referenced by data/anims.json are"
                % n_used,
                " * encoded. rich_tiles/rich_oam hold used-pose data only; the %d"
                % (N_POSES - n_used),
                " * unused rich_poses slots are zero (w=h=0, ax=ay=0, oamFirst=0,",
                " * oamCount=0, hurtRow=0) and their rich_pose_used flag is 0. Pose ids",
                " * are unchanged (1..212). Use --all for the full dev atlas.",
            ]
        lines = [
            "/* Generated by gen/atlas/build_atlas.py -- do not edit.",
            " * Richter pose atlas for the native SMW port. Contract: port/CONTRACT.md",
            " *",
            " *   rich_pal[16]        BGR555, index 0 transparent, 1..15 the body colours",
            " *   rich_tiles[][32]    SNES 4bpp planar, deduped, first-appearance order",
            " *   rich_oam[]          8x8 tiles at integer canvas pixels, pal/prio/flip 0",
            " *   rich_poses[212]     index = pose id - 1; ax/ay = feet anchor",
            " *   rich_pose_used[212] 1 = referenced by data/anims.json (%d poses)"
            % sum(p["used"] for p in self.poses),
            " *",
        ] + build_note + [
            " *",
            " * ax = (bbox x0 + x1) / 2, ay = bbox y1 (bottom-centre, y down).",
            " * NOTE: palette index 7 is opaque black and its BGR555 word is 0x0000,",
            " * the same word as the transparent slot. Transparency is tile pixel",
            " * value 0, never the palette word; do not key alpha off rich_pal[0].",
            " *",
            " * hurtRow is 0: the hurtbox row is per animation step (RichStep.hurt),",
            " * not a property of the pose. OAM x/y are relative to the top-left of the",
            " * 80x80 pose canvas; subtract ax/ay to draw at the feet anchor.",
            " */",
            "#ifndef RICHTER_ATLAS_H",
            "#define RICHTER_ATLAS_H",
            "",
            "#include <stdint.h>",
            "",
            "#ifndef RICH_PORT_TYPES_DEFINED",
            "#define RICH_PORT_TYPES_DEFINED",
            "typedef struct { int16_t x, y; uint16_t tile; uint8_t pal, prio, hflip, vflip; } RichOam;",
            "typedef struct { uint8_t w, h; int8_t ax, ay; uint16_t oamFirst, oamCount; uint8_t hurtRow; } RichPose;",
            "#endif",
            "",
            "#define RICH_POSE_COUNT %d" % N_POSES,
            "#define RICH_TILE_COUNT %d" % len(self.tiles),
            "#define RICH_OAM_COUNT %d" % len(self.oam),
            "#define RICH_PAL_COUNT %d" % PAL_SIZE,
            "#define RICH_ATLAS_ALL_POSES %d" % (1 if self.include_all else 0),
            "",
            "extern const uint16_t rich_pal[16];",
            "extern const uint8_t rich_tiles[][32];",
            "extern const RichOam rich_oam[];",
            "extern const RichPose rich_poses[212];",
            "extern const uint8_t rich_pose_used[212];",
            "",
            "#endif /* RICHTER_ATLAS_H */",
            "",
        ]
        return "\n".join(lines)

    def source_text(self):
        out = []
        out.append("/* Generated by gen/atlas/build_atlas.py -- do not edit. */")
        out.append('#include "richter_atlas.h"')
        out.append("")

        out.append("const uint16_t rich_pal[16] = {")
        words16 = [0] + self.words
        for i in range(0, PAL_SIZE, 4):
            row = ", ".join("0x%04X" % w for w in words16[i:i + 4])
            out.append("    " + row + ",")
        out.append("};")
        out.append("")

        out.append("/* %d unique tiles, %d B each, SNES 4bpp planar. */"
                   % (len(self.tiles), 32))
        out.append("const uint8_t rich_tiles[RICH_TILE_COUNT][32] = {")
        for i, tile in enumerate(self.tiles):
            body = ", ".join("0x%02X" % b for b in tile)
            out.append("    { %s }, /* %04d */" % (body, i))
        out.append("};")
        out.append("")

        out.append("/* %d entries; x/y are canvas pixels, tiles are 8x8. */"
                   % len(self.oam))
        out.append("const RichOam rich_oam[RICH_OAM_COUNT] = {")
        for p in self.poses:
            if not p["oamCount"]:
                continue
            out.append("    /* pose %03d: %d tiles @ oam %d */"
                       % (p["id"], p["oamCount"], p["oamFirst"]))
            for e in self.oam[p["oamFirst"]:p["oamFirst"] + p["oamCount"]]:
                out.append("    { %d, %d, %d, %d, %d, %d, %d },"
                           % e)
        out.append("};")
        out.append("")

        out.append("/* index = pose id - 1. w/h = alpha bbox, ax/ay = feet anchor. */")
        out.append("/* Unused slots are all zero; their OAM slice is empty. */")
        out.append("const RichPose rich_poses[RICH_POSE_COUNT] = {")
        for p in self.poses:
            out.append("    { %d, %d, %d, %d, %d, %d, %d }, /* pose %03d%s */"
                       % (p["w"], p["h"], p["ax"], p["ay"], p["oamFirst"],
                          p["oamCount"], p["hurtRow"], p["id"],
                          "" if p["used"] else " unused"))
        out.append("};")
        out.append("")

        out.append("/* 1 = referenced by data/anims.json (%d of %d). */"
                   % (sum(p["used"] for p in self.poses), N_POSES))
        out.append("const uint8_t rich_pose_used[RICH_POSE_COUNT] = {")
        row = []
        for p in self.poses:
            row.append("%d" % p["used"])
            if len(row) == 16:
                out.append("    " + ", ".join(row) + ",")
                row = []
        if row:
            out.append("    " + ", ".join(row) + ",")
        out.append("};")
        out.append("")
        return "\n".join(out)

    # -- manifest ---------------------------------------------------------
    def rel(self, path):
        return Path(os.path.relpath(Path(path).resolve(),
                                     self.pack_dir.resolve())).as_posix()

    def unused_ids(self):
        return [p["id"] for p in self.poses if not p["used"]]

    def manifest(self, files):
        inputs = {}
        for pid in range(1, N_POSES + 1):
            p = pose_path(self.pose_dir, pid)
            inputs[self.rel(p)] = hashlib.sha1(p.read_bytes()).hexdigest()
        inputs[self.rel(self.anims_path)] = hashlib.sha1(
            self.anims_path.read_bytes()).hexdigest()
        summary = build_summary(self)
        counts = {
            "poses": N_POSES,
            "encodedPoses": summary["encodedPoses"],
            "usedPoses": sum(p["used"] for p in self.poses),
            "uniqueTiles": summary["uniqueTiles"],
            "usedTiles": self._used_tile_count(),
            "oamEntries": summary["oamEntries"],
            "paletteColours": N_COLOURS + 1,
            "tileBytes": summary["tileBytes"],
            "oamBytes": summary["oamBytes"],
            "poseBytes": summary["poseBytes"],
            "binaryBytes": summary["binaryBytes"],
            "worstPoseTiles": summary["worstPoseTiles"],
            "worstPoseId": summary["worstPoseId"],
            "clips": self._clip_count(),
            "ticks": self._ticks(),
        }
        unused = self.unused_ids()
        return {
            "schema": "richter-port/1",
            "package": "atlas",
            "build": "all" if self.include_all else "used-only",
            "inputs": inputs,
            "counts": counts,
            "unusedPoses": {
                "count": len(unused),
                "ids": unused,
                "notes": {
                    "61": "unimplemented standing kick",
                    "189": "damage-type composite",
                },
                "duplicatePngs": 42,
            },
            "files": [{
                "path": name,
                "bytes": len(data),
                "sha1": hashlib.sha1(data).hexdigest(),
            } for name, data in sorted(files.items())],
        }

    def _used_tile_count(self):
        used = set()
        for p in self.poses:
            if p["used"]:
                for e in self.oam[p["oamFirst"]:p["oamFirst"] + p["oamCount"]]:
                    used.add(e[2])
        return len(used)

    def _clip_count(self):
        return len(json.loads(self.anims_path.read_text(encoding="utf-8")))

    def _ticks(self):
        anims = json.loads(self.anims_path.read_text(encoding="utf-8"))
        return sum(int(s[2]) for c in anims.values() for s in c["steps"])


# --- preview renderer -----------------------------------------------------
def render_preview(words, tiles, oam, poses, scale=PREVIEW_SCALE):
    """Composite every used pose from tiles+OAM and lay out a labelled sheet.

    `words` is the 16-entry BGR555 palette (index 0 transparent), `tiles` a
    sequence of 32-byte tiles, `oam` of 7-tuples, `poses` of dicts with
    id/used/bbox/ax/ay/oamFirst/oamCount. Only the tile array and the OAM
    entries feed the artwork, so this doubles as a visual rebuild.
    """
    if len(words) != PAL_SIZE:
        raise ValueError("render_preview needs the 16-entry palette")
    used = [p for p in poses if p["used"]]
    rows = (len(used) + PREVIEW_COLS - 1) // PREVIEW_COLS
    width = PREVIEW_COLS * PREVIEW_CELL_W
    height = rows * PREVIEW_CELL_H
    img = Image.new("RGB", (width, height), BG_EDGE)
    px = img.load()
    rgb = [(0, 0, 0)] + [rgb555_expand(w) for w in words[1:]]

    for slot, pose in enumerate(used):
        cx = (slot % PREVIEW_COLS) * PREVIEW_CELL_W + PREVIEW_PAD
        cy = (slot // PREVIEW_COLS) * PREVIEW_CELL_H + PREVIEW_PAD
        for y in range(CANVAS):
            for x in range(CANVAS):
                px[cx + x, cy + y] = BG_A if ((x // 4 + y // 4) & 1) else BG_B
        for e in oam[pose["oamFirst"]:pose["oamFirst"] + pose["oamCount"]]:
            ex, ey, ti = e[0], e[1], e[2]
            block = decode_tile(tiles[ti])
            for y in range(TILE):
                for x in range(TILE):
                    v = int(block[y, x])
                    if v:
                        px[cx + ex + x, cy + ey + y] = rgb[v]

    draw = ImageDraw.Draw(img)
    for slot, pose in enumerate(used):
        cx = (slot % PREVIEW_COLS) * PREVIEW_CELL_W + PREVIEW_PAD
        cy = (slot // PREVIEW_COLS) * PREVIEW_CELL_H + PREVIEW_PAD
        draw.rectangle([cx - 1, cy - 1, cx + CANVAS, cy + CANVAS], outline=GRID)
        x0, y0, x1, y1 = pose["bbox"]
        draw.rectangle([cx + x0, cy + y0, cx + x1, cy + y1], outline=BBOX)
        ax, ay = pose["ax"], pose["ay"]
        draw.line([cx + ax - 2, cy + ay, cx + ax + 2, cy + ay], fill=ANCHOR)
        draw.line([cx + ax, cy + ay - 2, cx + ax, cy + ay + 2], fill=ANCHOR)
        draw.text((cx + 1, cy + CANVAS + 3),
                  "%03d %dt" % (pose["id"], pose["oamCount"]), fill=LABEL)

    if scale != 1:
        img = img.resize((width * scale, height * scale), Image.NEAREST)
    return img


def build_summary(atlas):
    """Headline counts for one build mode (used by the manifest/README)."""
    tile_bytes = len(atlas.tiles) * 32
    oam_bytes = len(atlas.oam) * OAM_SIZE
    pose_bytes = N_POSES * POSE_SIZE
    total_bytes = (tile_bytes + oam_bytes + pose_bytes + PAL_SIZE * 2
                   + N_POSES)
    worst = max(atlas.poses, key=lambda p: (p["oamCount"], -p["id"]))
    return {
        "mode": "all" if atlas.include_all else "used-only",
        "encodedPoses": sum(1 for p in atlas.poses if p["oamCount"] > 0),
        "uniqueTiles": len(atlas.tiles),
        "oamEntries": len(atlas.oam),
        "tileBytes": tile_bytes,
        "oamBytes": oam_bytes,
        "poseBytes": pose_bytes,
        "paletteBytes": PAL_SIZE * 2,
        "poseUsedBytes": N_POSES,
        "binaryBytes": total_bytes,
        "worstPoseTiles": worst["oamCount"],
        "worstPoseId": worst["id"],
    }


# --- driver --------------------------------------------------------------
def build(pack_dir, include_all=False):
    """Build everything in memory. Returns (files dict, atlas)."""
    atlas = Atlas(pack_dir, include_all=include_all)
    files = {
        "richter_atlas.h": atlas.header_text().encode("utf-8"),
        "richter_atlas.c": atlas.source_text().encode("utf-8"),
        "atlas.json": (json.dumps(atlas.atlas_json(), indent=1) + "\n")
        .encode("utf-8"),
        "preview.png": png_bytes(atlas.preview_image()),
    }
    return files, atlas


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--pack", required=True,
                    help="pack directory (assets/poses + data/anims.json)")
    ap.add_argument("--out", required=True,
                    help="output directory for richter_atlas.{c,h} (+ atlas.json, "
                         "preview.png, manifest.json)")
    ap.add_argument("--all", action="store_true",
                    help="encode all 212 poses (dev build; the default trims to "
                         "the poses referenced by data/anims.json)")
    ap.add_argument("--check", action="store_true",
                    help="compare a fresh build against the files in --out")
    args = ap.parse_args(argv)

    pack_dir = Path(args.pack)
    out_dir = Path(args.out)
    if not pack_dir.is_dir():
        ap.error("--pack is not a directory: %s" % pack_dir)

    files, atlas = build(pack_dir, include_all=args.all)

    if args.check:
        bad = 0
        for name, data in sorted(files.items()):
            path = out_dir / name
            if not path.is_file():
                print("MISSING %s" % path)
                bad += 1
                continue
            if path.read_bytes() != data:
                print("DIFFERS %s" % path)
                bad += 1
        print("determinism (%s): %s"
              % ("all" if args.all else "used-only", "FAIL" if bad else "OK"))
        return 1 if bad else 0

    out_dir.mkdir(parents=True, exist_ok=True)
    for name, data in sorted(files.items()):
        (out_dir / name).write_bytes(data)
    manifest = atlas.manifest(files)
    (out_dir / "manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    print("wrote %s" % out_dir)
    for name in sorted(files) + ["manifest.json"]:
        print("  %-18s %7d B" % (name, (out_dir / name).stat().st_size))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
