#!/usr/bin/env python3
"""Extract the four stopwatch-crash textures into assets/stopwatch/.

Ported from ``session_backup/session15/tools/extract-s15-stopwatch.py``; the
decode and alpha conventions are unchanged.

Source: F_GAME2.BIN layout (``assets/effect_pages.bin`` is byte-identical):
32 x 128x128 4bpp pages + 8 KiB CLUT.  ``page = (tpage-0x18)*4 + quadrant``
(bit0 = u>=128, bit1 = v>=128); rect = ``(u%128, v%128, w, h)``; CLUT bank =
palette-0x100 at ``32*8192 + bank*32``; low nibble first; index 0
transparent; STP -> alpha 127, else 255; RGB = ``(5bit * 255) // 31``.

Tiles (decomp ``src/ric/319C4.c``):

* ``star_19f_a.png``: tpage 0x1A, clut 0x19F, u 0x00..0x3F, v 0xC0..0xFF
  -> page 10 rect (0,64,64,64).
* ``star_19f_b.png``: same page, u 0x40..0x7F -> rect (64,64,64,64).
* ``shard_194.png``: tpage 0x1A, clut 0x194, u 0x90, v 0xC0, 64x17
  -> page 11 rect (16,64,64,17).
* ``shard_194_e.png``: u 0xD0 variant -> page 11 rect (80,64,16,17).

Usage:
  python tools/extract-stopwatch.py [--bin PATH] [--disc PATH] [--out DIR]

Env: SOTN_EFFECT_PAGES, SOTN_DISC, SOTN_STOPWATCH_OUT
Default bin: ../assets/effect_pages.bin; default out: ../assets/stopwatch
"""
import argparse
import hashlib
import os
import struct
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from psx_iso import Disc  # noqa: E402

TOOLS = Path(__file__).resolve().parent
SESSION = TOOLS.parent
REPO = SESSION.parents[1]
DEFAULT_DISC = REPO.parent / "Game Files" / "Castlevania - Symphony of the Night (USA) (Track 1).bin"

PAGE_BYTES = 8192
PAGE_COUNT = 32
EXPECTED_BIN_BYTES = PAGE_COUNT * PAGE_BYTES + 8192

TILES = [
    {"name": "star_19f_a.png", "tpage": 0x1A, "clut": 0x19F, "u": 0x00, "v": 0xC0, "w": 64, "h": 64},
    {"name": "star_19f_b.png", "tpage": 0x1A, "clut": 0x19F, "u": 0x40, "v": 0xC0, "w": 64, "h": 64},
    {"name": "shard_194.png", "tpage": 0x1A, "clut": 0x194, "u": 0x90, "v": 0xC0, "w": 64, "h": 17},
    {"name": "shard_194_e.png", "tpage": 0x1A, "clut": 0x194, "u": 0xD0, "v": 0xC0, "w": 16, "h": 17},
]


def rgb555(word, index=1):
    if index == 0:
        return (0, 0, 0, 0)
    a = 127 if (word & 0x8000) else 255
    return (((word >> 0) & 0x1F) * 255 // 31,
            ((word >> 5) & 0x1F) * 255 // 31,
            ((word >> 10) & 0x1F) * 255 // 31, a)


class EffectPages:
    def __init__(self, blob, name="effect_pages.bin"):
        if len(blob) != EXPECTED_BIN_BYTES:
            raise SystemExit(f"{name}: expected {EXPECTED_BIN_BYTES} bytes, got {len(blob)}")
        self.blob = blob

    def palette(self, bank):
        base = PAGE_COUNT * PAGE_BYTES + bank * 32
        return [rgb555(struct.unpack("<H", self.blob[base + 2 * i:base + 2 * i + 2])[0], i)
                for i in range(16)]

    def crop(self, p, bank, rect):
        raw = self.blob[p * PAGE_BYTES:(p + 1) * PAGE_BYTES]
        pal = self.palette(bank)
        idx = bytearray(128 * 128)
        idx[0::2] = bytes(v & 15 for v in raw)
        idx[1::2] = bytes(v >> 4 for v in raw)
        img = Image.new("RGBA", (128, 128))
        img.putdata([pal[i] for i in idx])
        x, y, w, h = rect
        return img.crop((x, y, x + w, y + h))


def tpage_page(tpage, u, v):
    quad = (1 if u >= 128 else 0) + (2 if v >= 128 else 0)
    return (tpage - 0x18) * 4 + quad, u % 128, v % 128


def _first(paths):
    for p in paths:
        if p and Path(p).is_file():
            return Path(p)
    return None


def load_effect_pages(args):
    p = _first([args.bin, os.environ.get("SOTN_EFFECT_PAGES")])
    if p:
        return p.read_bytes(), str(p)
    disc_path = _first([args.disc, os.environ.get("SOTN_DISC"), DEFAULT_DISC])
    if not disc_path:
        raise SystemExit("effect_pages.bin not supplied and no --disc/SOTN_DISC found")
    disc = Disc(disc_path)
    try:
        _, lba, size = disc.find("F_GAME2.BIN")
        print(f"INFO F_GAME2.BIN <- {disc.path} lba {lba}")
        return disc.read_file(lba, size), f"{disc.path}:F_GAME2.BIN"
    finally:
        disc.close()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--bin")
    ap.add_argument("--disc")
    ap.add_argument("--out")
    args = ap.parse_args(argv)
    blob, source = load_effect_pages(args)
    print(f"{source}: {len(blob)} bytes sha256={hashlib.sha256(blob).hexdigest()}")
    ep = EffectPages(blob)
    out = Path(args.out or os.environ.get("SOTN_STOPWATCH_OUT") or
               (SESSION / "assets/stopwatch"))
    out.mkdir(parents=True, exist_ok=True)
    for tile in TILES:
        page, pu, pv = tpage_page(tile["tpage"], tile["u"], tile["v"])
        img = ep.crop(page, tile["clut"] - 0x100, (pu, pv, tile["w"], tile["h"]))
        if img.size != (tile["w"], tile["h"]):
            raise SystemExit(f"{tile['name']}: unexpected size {img.size}")
        img.save(out / tile["name"])
        print(f"PASS {tile['name']} {img.size[0]}x{img.size[1]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
