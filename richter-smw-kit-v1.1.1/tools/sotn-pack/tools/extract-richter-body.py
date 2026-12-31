#!/usr/bin/env python3
"""Extract Richter's 212 body-only pose PNGs (assets/poses/).

Ported from ``session_backup/session2/characters/richter/export_richter_body.py``.
Only the pose path is kept (the archived script also wrote sprites, contact
sheets and GIF sequences, which are not pack assets).

Native path (all offsets are RIC.BIN file offsets, VRAM base 0x8013C000):

* sprite pointer table 0x20, 197 entries -> ``spriteData`` = ``[w,h,dx,dy,
  packed 4bpp pixels]``; row-major, low nibble = even x
  (decomp ``4B758.c`` player draw path).
* bank0 pose table 0x170AC, entry 0 NULL, entries 1..212 -> AluFrame at
  0x17400 + (pose-1)*8 = ``{u16 frame, s16 pivotX, s16 pivotY, s16 clut}``;
  ``frame & 0x8000`` is the player flag and ``frame & 0x7FFF`` is the sprite
  index.
* palette = F_GAME2.BIN CLUT bank 32 at 0x40400 (PAL_RICHTER 0x120 ->
  bank = palette - 0x100); RGB555 -> RGB888 ``(c<<3)|(c>>2)``; index 0 or a
  zero CLUT word is transparent.
* anchored canvas 80x80, entity origin (32,40); sprite pasted at
  ``origin + (pivotX + dx, pivotY + dy)``.

The live PNGs were written by the Session-2 Pillow build; ``png_canonical``
reproduces their exact IDAT stream (see that module).  Decoded pixels are
unchanged.

Usage:
  python tools/extract-richter-body.py [--ric PATH] [--fgame2 PATH] [--disc PATH] [--out DIR]

Env: SOTN_RIC, SOTN_FGAME2, SOTN_DISC, SOTN_POSE_OUT
Defaults: ../../../session_backup/session1/{RIC,F_GAME2}.BIN
          ../assets/poses (the live asset directory)
"""
import argparse
import os
import struct
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from png_canonical import save_png_canonical  # noqa: E402
from psx_iso import Disc  # noqa: E402

TOOLS = Path(__file__).resolve().parent
SESSION = TOOLS.parent
REPO = SESSION.parents[1]
DEFAULT_DISC = REPO.parent / "Game Files" / "Castlevania - Symphony of the Night (USA) (Track 1).bin"

RAM_BASE = 0x8013C000
SPRITE_TABLE_OFF = 0x20
SPRITE_COUNT = 197
BANK0_HEADER_OFF = 0x170AC
BANK0_ENTRY_COUNT = 213
POSE_COUNT = 212
BANK0_DATA_OFF = 0x17400
CLUT_OFF = 0x40400
CANVAS_W = CANVAS_H = 80
ORIGIN_X, ORIGIN_Y = 32, 40


def psx5551_to_rgb888(v):
    r5, g5, b5 = v & 0x1F, (v >> 5) & 0x1F, (v >> 10) & 0x1F
    return ((r5 << 3) | (r5 >> 2), (g5 << 3) | (g5 >> 2), (b5 << 3) | (b5 >> 2))


def load_palette(f2):
    raw = [struct.unpack("<H", f2[CLUT_OFF + i * 2:CLUT_OFF + i * 2 + 2])[0]
           for i in range(16)]
    rgba = []
    for i, v in enumerate(raw):
        if i == 0 or v == 0:
            rgba.append((0, 0, 0, 0))
        else:
            rgba.append((*psx5551_to_rgb888(v), 255))
    return raw, rgba


def decode_sprite(ric, file_off, palette_rgba):
    w, h = ric[file_off], ric[file_off + 1]
    dx = struct.unpack("<b", ric[file_off + 2:file_off + 3])[0]
    dy = struct.unpack("<b", ric[file_off + 3:file_off + 4])[0]
    data_off = file_off + 4
    data_len = h * w // 2
    data = ric[data_off:data_off + data_len]
    if len(data) != data_len:
        raise SystemExit(f"sprite at {file_off:#x}: short pixel data")
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y in range(h):
        for x in range(w):
            byte = data[y * (w // 2) + x // 2]
            idx = (byte & 0xF) if (x % 2 == 0) else (byte >> 4)
            px[x, y] = palette_rgba[idx]
    return img


def _first(paths):
    for p in paths:
        if p and Path(p).is_file():
            return Path(p)
    return None


def load_bin(args, flag, env, default, iso_name):
    p = _first([flag, os.environ.get(env), default])
    if p:
        return p.read_bytes()
    disc_path = _first([args.disc, os.environ.get("SOTN_DISC"), DEFAULT_DISC])
    if not disc_path:
        raise SystemExit(f"{iso_name} not found and no --disc/SOTN_DISC supplied")
    disc = Disc(disc_path)
    try:
        _, lba, size = disc.find(iso_name)
        print(f"INFO {iso_name} <- {disc.path} lba {lba}")
        return disc.read_file(lba, size)
    finally:
        disc.close()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--ric", default=None)
    ap.add_argument("--fgame2", default=None)
    ap.add_argument("--disc", default=None)
    ap.add_argument("--out", default=None)
    args = ap.parse_args(argv)

    ric = load_bin(args, args.ric, "SOTN_RIC", REPO / "session_backup/session1/RIC.BIN", "RIC.BIN")
    f2 = load_bin(args, args.fgame2, "SOTN_FGAME2", REPO / "session_backup/session1/F_GAME2.BIN", "F_GAME2.BIN")
    if len(ric) != 236120:
        raise SystemExit(f"RIC.BIN: expected 236120 bytes, got {len(ric)}")
    if len(f2) != 270336:
        raise SystemExit(f"F_GAME2.BIN: expected 270336 bytes, got {len(f2)}")
    out = Path(args.out or os.environ.get("SOTN_POSE_OUT") or (SESSION / "assets/poses"))
    out.mkdir(parents=True, exist_ok=True)

    palette_raw, palette_rgba = load_palette(f2)
    if palette_raw[0] != 0:
        raise SystemExit("PAL_RICHTER entry 0 is not zero")

    # sprite table (197 entries; aliases preserved)
    sprite_offsets = []
    for i in range(SPRITE_COUNT):
        off = SPRITE_TABLE_OFF + i * 4
        ptr = struct.unpack("<I", ric[off:off + 4])[0]
        if not (RAM_BASE <= ptr < RAM_BASE + len(ric)):
            raise SystemExit(f"sprite {i}: pointer {ptr:#x} out of range")
        sprite_offsets.append(ptr - RAM_BASE)
    if sprite_offsets != sorted(sprite_offsets):
        raise SystemExit("sprite table is not monotonic")
    if sprite_offsets[0] != SPRITE_TABLE_OFF + SPRITE_COUNT * 4:
        raise SystemExit("first sprite data does not follow the table")

    images = {}
    for idx, off in enumerate(sprite_offsets):
        if idx not in images:
            images[idx] = decode_sprite(ric, off, palette_rgba)

    written = 0
    for pose in range(1, BANK0_ENTRY_COUNT):
        hdr = BANK0_HEADER_OFF + pose * 4
        ptr = struct.unpack("<I", ric[hdr:hdr + 4])[0]
        data_off = ptr - RAM_BASE
        if data_off != BANK0_DATA_OFF + (pose - 1) * 8:
            raise SystemExit(f"pose {pose}: unexpected AluFrame offset {data_off:#x}")
        frame_u16 = struct.unpack("<H", ric[data_off:data_off + 2])[0]
        if not (frame_u16 & 0x8000):
            raise SystemExit(f"pose {pose}: player flag missing")
        sprite_idx = frame_u16 & 0x7FFF
        if sprite_idx >= SPRITE_COUNT:
            raise SystemExit(f"pose {pose}: sprite index {sprite_idx} out of range")
        ox = struct.unpack("<h", ric[data_off + 2:data_off + 4])[0]
        oy = struct.unpack("<h", ric[data_off + 4:data_off + 6])[0]
        spr = images[sprite_idx]
        img = Image.new("RGBA", (CANVAS_W, CANVAS_H), (0, 0, 0, 0))
        img.paste(spr, (ORIGIN_X + ox + struct.unpack("<b", ric[sprite_offsets[sprite_idx] + 2:sprite_offsets[sprite_idx] + 3])[0],
                        ORIGIN_Y + oy + struct.unpack("<b", ric[sprite_offsets[sprite_idx] + 3:sprite_offsets[sprite_idx] + 4])[0]), spr)
        save_png_canonical(img, out / f"pose_{pose:03d}_bodyonly.png")
        written += 1

    print(f"PASS poses {written}/{POSE_COUNT} -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
