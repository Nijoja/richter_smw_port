#!/usr/bin/env python3
"""Extract the 32 Session-9/11/15/16 sub-weapon sprite extras.

These are the files added to ``assets/subweapon_sprites`` after the Session-4
base extractor.  They are consolidated here from four archived generators so a
public source-only tree needs one tool and one command:

* ``session_backup/session15/tools/extract-s15-cross.py`` —
  ``proj_cross.png`` (alpha-255 native rebake) and ``proj_cross_1b1.png``.
* ``session_backup/session11/.../N1-dagger/generate_bundle.py`` — the six
  opaque dagger bakes.
* ``session_backup/session11/.../N2-axe/generate_bundle.py`` — red/purple axe.
* ``session_backup/session11/.../N4-cross/generate_bundle.py`` — six spark
  texels (also copied to the crash particle names).
* ``session_backup/session11/.../N5-bible/generate_bundle.py`` — seven
  pre-darkened bible-page bakes.
* ``session_backup/session16/tools/extract-s16-bible.py`` — the 0x19F
  gray-ramp crash book.
* The 64x104 crash-cross beam atlases (0x1AD/0x1AE/0x1AF) use the same page
  16 bbox as the Session-4 ``proj_crash_cross_beam.png``; the three CLUT
  variants are baked here from the documented rect.

All decodes use the established F_GAME2 layout: 32 x 128x128 4bpp pages +
8 KiB CLUT at 0x40000, ``page = (tpage-0x18)*4 + quadrant``, bank =
palette-0x100, low nibble first, index 0 transparent.  Alpha conventions are
per file and documented inline (opaque 255 for the s15/s16/N1 bakes; legacy
STP 127 elsewhere).

Usage:
  python tools/extract-subweapon-extra.py [--ric PATH] [--fgame2 PATH] [--disc PATH] [--out DIR]

Env: SOTN_RIC, SOTN_FGAME2, SOTN_DISC, SOTN_EXTRA_OUT
Defaults: repo ``session_backup/session1`` overlays; ../assets/subweapon_sprites
"""
import argparse
import os
import shutil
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
CLUT_OFF = PAGE_COUNT * PAGE_BYTES
VRAM_BASE = 0x8013C000
SPRITEBANK1_HOFF = 0x17AA0
UNK5A_CROSS = 0x66

# pl_blueprints.c uv_anim_801548F4[6][8] (E04 spark rows).
UV_ROWS = [
    [0, 80, 16, 80, 0, 96, 16, 96],
    [16, 80, 32, 80, 16, 96, 32, 96],
    [112, 64, 128, 64, 112, 80, 128, 80],
    [112, 48, 120, 48, 112, 56, 120, 56],
    [120, 48, 128, 48, 120, 56, 128, 56],
    [112, 56, 120, 56, 119, 64, 120, 64],
]
BIBLE_STEPS = [0x60, 0x58, 0x50, 0x48, 0x40, 0x38, 0x30]


def rgb555(c, index=1):
    if index == 0:
        return (0, 0, 0, 0)
    a = 127 if (c & 0x8000) else 255
    return (((c >> 0) & 0x1F) * 255 // 31, ((c >> 5) & 0x1F) * 255 // 31,
            ((c >> 10) & 0x1F) * 255 // 31, a)


class Pages:
    def __init__(self, blob, name):
        self.blob = blob
        self.name = name
        if len(blob) != PAGE_COUNT * PAGE_BYTES + 8192:
            raise SystemExit(f"{name}: expected 270336 bytes, got {len(blob)}")

    def palette(self, bank):
        base = CLUT_OFF + bank * 32
        return [rgb555(struct.unpack("<H", self.blob[base + 2 * i:base + 2 * i + 2])[0], i)
                for i in range(16)]

    def page(self, page, bank):
        raw = self.blob[page * PAGE_BYTES:(page + 1) * PAGE_BYTES]
        if len(raw) != PAGE_BYTES:
            raise SystemExit(f"{self.name}: page {page} out of range")
        idx = bytearray(128 * 128)
        idx[0::2] = bytes(v & 0xF for v in raw)
        idx[1::2] = bytes(v >> 4 for v in raw)
        pal = self.palette(bank)
        img = Image.new("RGBA", (128, 128))
        img.putdata([pal[i] for i in idx])
        return img

    def crop(self, page, bank, rect):
        x, y, w, h = rect
        return self.page(page, bank).crop((x, y, x + w, y + h))


def opaque(img):
    out = Image.new("RGBA", img.size)
    out.putdata([(0, 0, 0, 0) if a == 0 else (r, g, b, 255)
                 for (r, g, b, a) in _flat(img)])
    return out


def _flat(img):
    try:
        return list(img.get_flattened_data())
    except AttributeError:
        return list(img.getdata())


def cross_rect(ric):
    ptr = struct.unpack("<I", ric[SPRITEBANK1_HOFF + 1 * 4:SPRITEBANK1_HOFF + 1 * 4 + 4])[0]
    fo = ptr - VRAM_BASE
    cnt = struct.unpack("<h", ric[fo:fo + 2])[0]
    if cnt != 1:
        raise SystemExit(f"cross pose1: expected 1 part, got {cnt}")
    vals = [struct.unpack("<h", ric[fo + 2 + j * 2:fo + 4 + j * 2])[0] for j in range(11)]
    _flags, _px, _py, w, h, _clut, tileset, left, top, right, bottom = vals
    packed = tileset + UNK5A_CROSS
    page = ((packed >> 2) - 0x18) * 4 + (packed & 3)
    rect = [left, top, right - left, bottom - top]
    if rect != [0, 0, 24, 24] or page != 6:
        raise SystemExit(f"cross pose1 unexpected: page {page} rect {rect}")
    return page, rect


def tpage_rect(tpage, u, v, w, h):
    quad = (1 if u >= 128 else 0) + (2 if v >= 128 else 0)
    return (tpage - 0x18) * 4 + quad, [u % 128, v % 128, w, h]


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
    ap.add_argument("--ric")
    ap.add_argument("--fgame2")
    ap.add_argument("--disc")
    ap.add_argument("--out")
    args = ap.parse_args(argv)

    ric = load_bin(args, args.ric, "SOTN_RIC", REPO / "session_backup/session1/RIC.BIN", "RIC.BIN")
    f2 = load_bin(args, args.fgame2, "SOTN_FGAME2", REPO / "session_backup/session1/F_GAME2.BIN", "F_GAME2.BIN")
    if len(ric) != 236120:
        raise SystemExit(f"RIC.BIN: expected 236120 bytes, got {len(ric)}")
    pages = Pages(f2, "F_GAME2.BIN")
    out = Path(args.out or os.environ.get("SOTN_EXTRA_OUT") or
               (SESSION / "assets/subweapon_sprites"))
    out.mkdir(parents=True, exist_ok=True)
    written = []

    def save(img, name):
        img.save(out / name)
        written.append(name)

    # --- Session 15 cross root atlases (alpha 255) ---
    page, rect = cross_rect(ric)
    for palette_id, name in ((0x1B0, "proj_cross.png"), (0x1B1, "proj_cross_1b1.png")):
        img = opaque(pages.crop(page, palette_id - 0x100, rect))
        save(img, name)

    # --- N1 dagger opaque bakes (page 16, x=24..32, y=0..24) ---
    for bank, tag in ((171, "1ab"), (172, "1ac")):
        vert = opaque(pages.crop(16, bank, (24, 0, 8, 24)))
        if tag == "1ac":
            save(vert, f"dagger_tex_{tag}_opaque.png")
            save(pages.crop(16, bank, (24, 0, 8, 24)), f"dagger_tex_{tag}_psx.png")
        # Live tiplef bakes are PIL TRANSPOSE (main-diagonal flip); tipright
        # is ROTATE_270.  Both are exact pixel copies, no resampling.
        save(vert.transpose(Image.TRANSPOSE), f"dagger_rot_tiplef_{tag}_opaque.png")
        save(vert.transpose(Image.ROTATE_270), f"dagger_rot_tipright_{tag}_opaque.png")

    # --- N2 axe phase bakes ---
    save(pages.crop(16, 171, (0, 0, 24, 40)), "proj_axe_red.png")
    save(pages.crop(16, 172, (0, 0, 24, 40)), "proj_axe_purple.png")

    # --- N4 cross sparks (and the byte-identical crash particles) ---
    for b, row in enumerate(UV_ROWS):
        u0, v0, u1, v1, u2, v2, u3, v3 = row
        p, r = tpage_rect(0x1A, u0, v0, u1 - u0, v2 - v0)
        name = f"proj_cross_spark_b{b}_1b0.png"
        save(pages.crop(p, 176, r), name)
        shutil.copyfile(out / name, out / f"proj_crash_cross_particle_b{b}_1b0.png")
        written.append(f"proj_crash_cross_particle_b{b}_1b0.png")

    # --- 64x104 crash-cross beam atlases (same rect as proj_crash_cross_beam) ---
    for bank, tag in ((173, "1ad"), (174, "1ae"), (175, "1af")):
        save(pages.crop(16, bank, (56, 8, 64, 104)),
             f"proj_crash_cross_beam_64x104_{tag}.png")

    # --- N5 bible-page pre-darkened trail bakes ---
    trail = pages.crop(16, 157, (32, 0, 16, 16))

    def scale(v, u):
        return min(255, int(v * u / 128 + 0.5))

    for u in BIBLE_STEPS:
        img = Image.new("RGBA", trail.size)
        img.putdata([(scale(r, u), scale(g, u), scale(b, u), a)
                     for (r, g, b, a) in _flat(trail)])
        save(img, f"proj_bible_page_unk7e_{u:02X}.png")

    # --- Session 16 0x19F gray-ramp crash book (opaque) ---
    p, r = tpage_rect(0x1E, 0x98, 0xD8, 16, 24)
    save(opaque(pages.crop(p, 0x19F - 0x100, r)), "proj_crash_bible_19f.png")

    print(f"PASS subweapon extras {len(written)} -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
