#!/usr/bin/env python3
"""Extract the 27 arm + 2 whip spritebank2 PNGs (assets/arm, assets/whip).

Ported from ``session_backup/session2/characters/richter_whip/extract_whip.py``.
Only the arm/whip renders are kept; the archived script also wrote a contact
sheet, a composite and six orphan 8x8 parts that are not pack assets.

Native path:

* RIC.BIN spritebank2 pointer table at file 0x17D24 (VRAM base 0x8013C000).
  Entry 0 is NULL; poses 1..36 each store ``u16 count`` followed by
  ``count`` parts of 11 x s16:
  ``flags,x,y,w,h,clut,tileset,left,top,right,bottom``.
* bits 0..3 of ``tileset + 0x46`` select tpage/quadrant; for the arm/whip the
  result is F_GAME2.BIN page 6.  Rect = ``(left, top, right-left,
  bottom-top)`` in page pixels (128x128, 4bpp, low nibble first).
* palettes: arm = PAL_RICHTER 0x120 -> bank 32; whip = 0x138 -> bank 56.
  RGB555 -> RGB888 ``(c<<3)|(c>>2)``; index 0 transparent.
* poses 1..27 are ``arm``, 30 and 31 are ``whip``.  Pose 35 (holy water) and
  the orphan poses are intentionally not written.

The live PNGs used the Session-2 Pillow IDAT stream; ``png_canonical``
reproduces it byte-for-byte without changing pixels.

Usage:
  python tools/extract-whip-art.py [--ric PATH] [--fgame2 PATH] [--disc PATH] [--out DIR]

Env: SOTN_RIC, SOTN_FGAME2, SOTN_DISC, SOTN_WHIP_ART_OUT
Defaults: ../../../session_backup/session1/{RIC,F_GAME2}.BIN; ../assets
          (writes ``<out>/arm`` and ``<out>/whip``)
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

BASE = 0x8013C000
BANK2_OFF = 0x17D24
PAGE6_OFF = 6 * 8192
CLUT_OFF = 262144
WIDTH = HEIGHT = 128
PAGE_BYTES = 8192
UNK5A = 0x46


def psx5_to_8(v):
    return ((v << 3) | (v >> 2)) & 0xFF


def read_palette(f2, bank):
    out = []
    base = CLUT_OFF + bank * 0x20
    for i in range(16):
        v = struct.unpack("<H", f2[base + i * 2:base + i * 2 + 2])[0]
        out.append((psx5_to_8(v & 0x1F), psx5_to_8((v >> 5) & 0x1F),
                    psx5_to_8((v >> 10) & 0x1F), 0 if i == 0 else 255))
    return out


def page_indices(f2, page):
    packed = f2[page * PAGE_BYTES:(page + 1) * PAGE_BYTES]
    if len(packed) != PAGE_BYTES:
        raise SystemExit(f"F_GAME2 page {page} out of range")
    idx = bytearray(WIDTH * HEIGHT)
    idx[0::2] = bytes(v & 0xF for v in packed)
    idx[1::2] = bytes(v >> 4 for v in packed)
    return idx


def render_rect(indices, rect, palette):
    x, y, w, h = rect
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for row in range(h):
        for col in range(w):
            px[col, row] = palette[indices[(y + row) * WIDTH + (x + col)]]
    return img


def bank2_parts(ric):
    parts = []
    i = 0
    while True:
        off = BANK2_OFF + i * 4
        (ptr,) = struct.unpack("<I", ric[off:off + 4])
        if i == 0:
            if ptr != 0:
                raise SystemExit("spritebank2 entry 0 is not NULL")
        elif not (BASE <= ptr < BASE + len(ric)):
            break
        else:
            fo = ptr - BASE
            (count,) = struct.unpack("<H", ric[fo:fo + 2])
            if not 1 <= count <= 4:
                raise SystemExit(f"spritebank2 pose {i}: part count {count}")
            for k in range(count):
                vals = struct.unpack("<11h", ric[fo + 2 + k * 22:fo + 2 + k * 22 + 22])
                (flags, x, y, w, h, clut, tileset,
                 left, top, right, bottom) = vals
                if right - left != w or bottom - top != h:
                    raise SystemExit(f"spritebank2 pose {i}: UV/size mismatch")
                parts.append({"pose": i, "part": k, "tileset": tileset,
                              "rect": [left, top, w, h]})
        i += 1
        if i > 200:
            raise SystemExit("spritebank2 header runaway")
    return parts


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
    out = Path(args.out or os.environ.get("SOTN_WHIP_ART_OUT") or (SESSION / "assets"))
    (out / "arm").mkdir(parents=True, exist_ok=True)
    (out / "whip").mkdir(parents=True, exist_ok=True)

    indices = page_indices(f2, 6)
    arm_pal = read_palette(f2, 32)
    whip_pal = read_palette(f2, 56)
    parts = bank2_parts(ric)
    poses = sorted({p["pose"] for p in parts})
    if poses[-1] != 36:
        raise SystemExit(f"spritebank2 last pose {poses[-1]} != 36")

    arm = whip = 0
    for part in parts:
        pose = part["pose"]
        if pose in (30, 31):
            role, palette = "whip", whip_pal
        elif 1 <= pose <= 27:
            role, palette = "arm", arm_pal
        else:
            continue
        img = render_rect(indices, part["rect"], palette)
        name = f"bank2_pose{pose:02d}_p{part['part']}_{role}.png"
        save_png_canonical(img, out / role / name)
        if role == "arm":
            arm += 1
        else:
            whip += 1

    if arm != 27 or whip != 2:
        raise SystemExit(f"expected 27 arm + 2 whip, wrote {arm} + {whip}")
    print(f"PASS arm {arm}/27, whip {whip}/2 -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
