#!/usr/bin/env python3
"""Extract the 11 cloche container poses + preview sheet.

Ported from ``session_backup/session4/extract_sprites.py``.

Native path (``config/assets.us.yaml`` + ``e_subweapon_container.h``):

* NZ0.BIN layout ``e_cloche_g`` cmpgfx 0xCC34:0xD788, 128x128 4bpp,
  palette ``e_cloche_p`` at 0x162DC (16 x RGB555).
* ``sotn.Inflate`` port (decomp ``inflate.go``) expands the 8 KiB page;
  low nibble first; palette ``c * 255 // 31``; index 0 transparent,
  STP -> alpha 127.
* 11 pose crops are the documented spritebank NZ12 rects.  In-game the
  palette selector adds a bank offset; bank 0 is baked here.

Usage:
  python tools/extract-cloche.py [--disc PATH] [--nz0 PATH] [--out DIR]

Env: SOTN_DISC, SOTN_NZ0, SOTN_CLOCHE_OUT
Defaults: disc from ../../../Game Files; ../assets/subweapon_sprites
"""
import argparse
import os
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from psx_iso import Disc  # noqa: E402

TOOLS = Path(__file__).resolve().parent
SESSION = TOOLS.parent
REPO = SESSION.parents[1]
DEFAULT_DISC = REPO.parent / "Game Files" / "Castlevania - Symphony of the Night (USA) (Track 1).bin"

CLOCHE_START, CLOCHE_END = 0xCC34, 0xD788
PAL_OFF = 0x162DC

POSES = [
    (1, 0, 0, 48, 104, -24, -104),
    (2, 48, 0, 48, 32, -24, -32),
    (3, 96, 0, 32, 32, -16, -16),
    (4, 48, 32, 24, 32, -12, -16),
    (5, 72, 32, 16, 32, -8, -16),
    (6, 104, 32, 16, 24, -8, -11),
    (7, 88, 48, 16, 16, -8, -8),
    (8, 88, 32, 16, 16, -8, -8),
    (9, 56, 72, 8, 8, -4, -4),
    (10, 48, 72, 8, 8, -4, -4),
    (11, 48, 64, 8, 8, -4, -4),
]


def inflate(src):
    src_pos = 8
    dst_pos = 0
    dictionary = src[:src_pos]
    read_flag = 0
    write_flag = 0
    dst = bytearray()

    def read_nibble():
        nonlocal read_flag, src_pos
        if read_flag == 0:
            read_flag = 1
            return (src[src_pos] >> 4) & 15
        read_flag = 0
        v = src[src_pos] & 15
        src_pos += 1
        return v

    def write_nibble(ch):
        nonlocal write_flag, dst_pos
        if write_flag == 0:
            write_flag = 1
            dst.append(ch)
        else:
            write_flag = 0
            dst_pos += 1
            dst[dst_pos - 1] += (ch & 15) << 4

    while True:
        op = read_nibble()
        if op == 0:
            amount = (read_nibble() << 4) + (read_nibble() + 0x13)
            for _ in range(amount):
                write_nibble(0)
        elif op == 1:
            write_nibble(read_nibble())
        elif op == 2:
            ch = read_nibble()
            write_nibble(ch)
            write_nibble(ch)
        elif op == 3:
            write_nibble(read_nibble())
            write_nibble(read_nibble())
        elif op == 4:
            write_nibble(read_nibble())
            write_nibble(read_nibble())
            write_nibble(read_nibble())
        elif op == 5:
            ch = read_nibble()
            for _ in range(read_nibble() + 3):
                write_nibble(ch)
        elif op == 6:
            for _ in range(read_nibble() + 3):
                write_nibble(0)
        elif op == 15:
            return bytes(dst)
        else:
            kind = dictionary[op - 7] & 0xF0
            amount = dictionary[op - 7] & 0x0F
            if kind == 0x10:
                write_nibble(amount & 15)
            elif kind == 0x20:
                write_nibble(amount & 15)
                write_nibble(amount & 15)
            elif kind == 0x60:
                for _ in range((amount & 15) + 3):
                    write_nibble(0)


def rgb555(c, index=1):
    if index == 0:
        return (0, 0, 0, 0)
    a = 127 if (c & 0x8000) else 255
    return (((c >> 0) & 0x1F) * 255 // 31, ((c >> 5) & 0x1F) * 255 // 31,
            ((c >> 10) & 0x1F) * 255 // 31, a)


def _first(paths):
    for p in paths:
        if p and Path(p).is_file():
            return Path(p)
    return None


def load_nz0(args):
    p = _first([args.nz0, os.environ.get("SOTN_NZ0")])
    if p:
        return p.read_bytes()
    disc_path = _first([args.disc, os.environ.get("SOTN_DISC"), DEFAULT_DISC])
    if not disc_path:
        raise SystemExit("NZ0.BIN not supplied and no --disc/SOTN_DISC found")
    disc = Disc(disc_path)
    try:
        _, lba, size = disc.find("NZ0.BIN")
        print(f"INFO NZ0.BIN <- {disc.path} lba {lba}")
        return disc.read_file(lba, size)
    finally:
        disc.close()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--disc")
    ap.add_argument("--nz0")
    ap.add_argument("--out")
    args = ap.parse_args(argv)
    out = Path(args.out or os.environ.get("SOTN_CLOCHE_OUT") or
               (SESSION / "assets/subweapon_sprites"))
    out.mkdir(parents=True, exist_ok=True)
    blob = load_nz0(args)
    if len(blob) != 309120:
        raise SystemExit(f"NZ0.BIN: expected 309120 bytes, got {len(blob)}")
    raw = inflate(blob[CLOCHE_START:CLOCHE_END])
    if len(raw) != 8192:
        raise SystemExit(f"cloche cmpgfx inflated to {len(raw)} bytes, expected 8192")
    pal = [rgb555(blob[PAL_OFF + 2 * i] | (blob[PAL_OFF + 2 * i + 1] << 8), i)
           for i in range(16)]
    indices = bytearray(128 * 128)
    indices[0::2] = bytes(v & 0xF for v in raw)
    indices[1::2] = bytes(v >> 4 for v in raw)
    sheet = Image.new("RGBA", (128, 128))
    sheet.putdata([pal[i] for i in indices])
    sheet.save(out / "cloche_sheet.png")
    for num, rx, ry, w, h, _ox, _oy in POSES:
        sheet.crop((rx, ry, rx + w, ry + h)).save(out / f"cloche_pose{num:02d}.png")
    print(f"PASS cloche 11 poses + sheet -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
