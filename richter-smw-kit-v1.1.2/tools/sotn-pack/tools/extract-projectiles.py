#!/usr/bin/env python3
"""Extract the base sub-weapon projectile PNGs (assets/subweapon_sprites/proj_*).

Ported from ``session_backup/session4/extract_projectiles.py`` (the Session-4
extractor).  The render tables, tpage/CLUT arithmetic and PNG encoding are
unchanged; the ISO->BIN audit section and the Markdown report are not needed
for asset reproduction.

Native path:

* F_GAME2.BIN = 32 x 128x128 4bpp pages + 8 KiB CLUT at 0x40000.
  ``page = (tpage - 0x18) * 4 + quadrant`` (bit0 = u>=128, bit1 = v>=128);
  page rect = ``(u % 128, v % 128, w, h)``; CLUT bank = palette - 0x100;
  RGB555 ``(c & 0x1f) * 255 // 31``, index 0 transparent, STP -> alpha 127.
* Spritebank: ``packed = tileset + unk5A``, ``page = (packed>>2 - 0x18)*4 +
  (packed&3)``, rect = ``(Left, Top, Right-Left, Bottom-Top)``; RIC banks
  1/2 at 0x17AA0 / 0x17D24; DRA bank 14 at 0x356AC (F_GAME page 25).
* The crash-cross column is a 48-word RGB555 LoadImage gradient found in
  RIC.BIN (``pl_subweapon_cross.c``).

Outputs: the 59 ``proj_*.png`` textures plus ``projectile_contact.png``.
``--manifest`` additionally writes ``projectile_manifest.json``.

Usage:
  python tools/extract-projectiles.py [--ric PATH] [--fgame PATH]
      [--fgame2 PATH] [--disc PATH] [--out DIR] [--manifest]

Env: SOTN_RIC, SOTN_FGAME, SOTN_FGAME2, SOTN_DISC, SOTN_PROJ_OUT
Defaults: repo ``session_backup/session1`` overlays; ../assets/subweapon_sprites
"""
import argparse
import json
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


def rgb555(c, index=1):
    if index == 0:
        return (0, 0, 0, 0)
    a = 127 if (c & 0x8000) else 255
    return (((c >> 0) & 0x1F) * 255 // 31, ((c >> 5) & 0x1F) * 255 // 31,
            ((c >> 10) & 0x1F) * 255 // 31, a)


class GameFile:
    """32 pages x 128x128 4bpp + 8 KiB CLUT at 0x40000 (F_GAME2/F_GAME)."""

    def __init__(self, blob, name):
        self.blob = blob
        self.name = name
        if len(blob) != 32 * 8192 + 8192:
            raise SystemExit(f"{name}: expected 270336 bytes, got {len(blob)}")

    def palette(self, bank):
        base = 32 * 8192 + bank * 32
        return [rgb555(struct.unpack("<H", self.blob[base + 2 * i:base + 2 * i + 2])[0], i)
                for i in range(16)]

    def page_raw(self, p):
        return self.blob[p * 8192:(p + 1) * 8192]

    def render_page(self, p, bank):
        raw = self.page_raw(p)
        pal = self.palette(bank)
        idx = bytearray(128 * 128)
        idx[0::2] = bytes(v & 15 for v in raw)
        idx[1::2] = bytes(v >> 4 for v in raw)
        img = Image.new("RGBA", (128, 128))
        img.putdata([pal[i] for i in idx])
        return img

    def crop(self, p, bank, rect):
        x, y, w, h = rect
        return self.render_page(p, bank).crop((x, y, x + w, y + h))


def tpage_page(tpage, u, v):
    quad = (1 if u >= 128 else 0) + (2 if v >= 128 else 0)
    page = (tpage - 0x18) * 4 + quad
    return page, u % 128, v % 128, quad


def spritebank_page(tileset, unk5a):
    packed = tileset + unk5a
    tpage = packed >> 2
    quad = packed & 3
    return (tpage - 0x18) * 4 + quad, tpage, quad


def bank_of(palette_id):
    return palette_id - 0x100


def _flat(img):
    try:
        return list(img.get_flattened_data())
    except AttributeError:
        return list(img.getdata())


def _first(paths):
    for p in paths:
        if p and Path(p).is_file():
            return Path(p)
    return None


def load_inputs(args):
    disc = None

    def need(flag, env, rel, iso_name):
        nonlocal disc
        p = _first([flag, os.environ.get(env), REPO / rel])
        if p:
            return p.read_bytes()
        if disc is None:
            disc_path = _first([args.disc, os.environ.get("SOTN_DISC"), DEFAULT_DISC])
            if not disc_path:
                raise SystemExit(f"{rel} not found and no --disc/SOTN_DISC supplied")
            disc = Disc(disc_path)
        _, lba, size = disc.find(iso_name)
        print(f"INFO {iso_name} <- {disc.path} lba {lba}")
        return disc.read_file(lba, size)

    ric = need(args.ric, "SOTN_RIC", "session_backup/session1/RIC.BIN", "RIC.BIN")
    fgame = need(args.fgame, "SOTN_FGAME", "session_backup/session1/F_GAME.BIN", "F_GAME.BIN")
    fgame2 = need(args.fgame2, "SOTN_FGAME2", "session_backup/session1/F_GAME2.BIN", "F_GAME2.BIN")
    if disc is not None:
        disc.close()
    return fgame2, fgame, ric


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--ric")
    ap.add_argument("--fgame")
    ap.add_argument("--fgame2")
    ap.add_argument("--disc")
    ap.add_argument("--out")
    ap.add_argument("--manifest", action="store_true")
    args = ap.parse_args(argv)

    out = Path(args.out or os.environ.get("SOTN_PROJ_OUT") or
               (SESSION / "assets/subweapon_sprites"))
    out.mkdir(parents=True, exist_ok=True)
    fg2_bytes, fg_bytes, ric = load_inputs(args)
    fg2 = GameFile(fg2_bytes, "F_GAME2.BIN")
    fg = GameFile(fg_bytes, "F_GAME.BIN")
    print(f"F_GAME2 {len(fg2.blob)} F_GAME {len(fg.blob)} RIC {len(ric)}")

    entities = []

    def add(name, png, status, **kw):
        e = {"name": name, "png": png, "status": status}
        e.update(kw)
        entities.append(e)

    def save_crop(gf, page, bank, rect, png):
        img = gf.crop(page, bank, rect)
        img.save(out / png)
        nz = sum(1 for px in _flat(img) if px[3] > 0)
        if nz <= 0:
            raise SystemExit(f"{png}: no non-transparent pixels")
        return nz

    def gt4(name, png, src, tpage, u, v, w, h, palette_id, drawn):
        page, pu, pv, quad = tpage_page(tpage, u, v)
        bank = bank_of(palette_id)
        nz = save_crop(fg2, page, bank, (pu, pv, w, h), png)
        add(name, png, "confirmed", entity_source=src, prim="PRIM_GT4",
            tpage=hex(tpage), u=u, v=v, w=w, h=h, quadrant=quad, page=page,
            page_rect=[pu, pv, w, h], source_bin="F_GAME2.BIN",
            palette_id=hex(palette_id), clut_bank=bank,
            clut_file_offset=32 * 8192 + bank * 32, drawn_size=drawn,
            nonzero_pixels=nz)

    # 1. Dagger / Axe (tpage 0x1C -> page 16)
    gt4("dagger", "proj_dagger.png", "src/ric/pl_subweapons.c:482",
        0x1C, 24, 0, 8, 24, 0x1AB, [24, 8])
    gt4("axe", "proj_axe.png", "src/ric/pl_subweapons.c:62",
        0x1C, 0, 0, 24, 40, 0x1AB, [42, 42])
    gt4("crash_axe", "proj_crash_axe.png", "src/ric/pl_subweapons.c:263",
        0x1C, 0, 0, 24, 40, 0x1AB, [42, 42])
    # 2. Bible book / page / crash variants
    gt4("bible", "proj_bible.png", "src/ric/319C4.c:2070",
        0x1E, 152, 216, 16, 24, 0x17F, [16, 24])
    gt4("crash_bible", "proj_crash_bible.png", "src/ric/319C4.c:484",
        0x1E, 152, 216, 16, 24, 0x17F, [16, 24])
    gt4("bible_page", "proj_bible_page.png", "src/ric/319C4.c:2008",
        0x1C, 32, 0, 16, 16, 0x19D, [16, 16])
    gt4("crash_bible_page", "proj_crash_bible_page.png", "src/ric/319C4.c:494",
        0x1C, 32, 0, 16, 16, 0x1AE, [16, 16])
    # 3. Stopwatch
    gt4("stopwatch", "proj_stopwatch.png", "src/ric/319C4.c:1614",
        0x1E, 152, 192, 16, 24, 0x17F, [16, 24])
    page, pu, pv, quad = tpage_page(0x1A, 0x18, 0x40)
    nz = save_crop(fg2, page, bank_of(0x186), (pu, pv, 104, 9), "proj_stopwatch_digits.png")
    add("stopwatch_digits", "proj_stopwatch_digits.png", "confirmed",
        entity_source="src/ric/319C4.c:1701", prim="PRIM_GT4", page=page,
        page_rect=[pu, pv, 104, 9], nonzero_pixels=nz)
    gt4("stopwatch_circle", "proj_stopwatch_circle.png", "src/ric/319C4.c:1528",
        0x1A, 0, 192, 64, 64, 0x15F, [64, 64])
    # 4. Flame (8 variants, page 11)
    flame_tab = [(28, 0), (28, 16), (28, 32), (28, 48),
                 (60, 0), (60, 16), (60, 32), (60, 48)]
    for i, (tx, ty) in enumerate(flame_tab):
        gt4(f"flame_{i}", f"proj_flame_{i}.png" if i else "proj_flame.png",
            "src/ric/pl_subweapon_holywater.c:439",
            0x1A, 100 + tx, 128 + ty, 28, 16, 0x1B0, [16, 40])
    # 5. Agunea lightning / flash / sparkle
    gt4("agunea_lightning", "proj_agunea_lightning.png", "src/ric/319C4.c:1239",
        0x1A, 144, 208, 32, 16, 0x194, [32, 16])
    gt4("agunea", "proj_agunea.png", "src/ric/2F8E8.c:641",
        0x1A, 144, 192, 16, 16, 0x194, [16, 16])
    gt4("flash", "proj_flash.png", "src/ric/319C4.c:1433",
        0x1A, 0, 192, 64, 64, 0x19F, [128, 128])
    gt4("sparkle", "proj_sparkle.png", "src/ric/pl_blueprints.c:139",
        0x1A, 0, 80, 16, 16, 0x1B0, [12, 12])
    # 6. Crash-cross beam
    nz = save_crop(fg2, 16, bank_of(0x1AD), (56, 8, 64, 104),
                   "proj_crash_cross_beam.png")
    add("crash_cross_beam", "proj_crash_cross_beam.png", "confirmed",
        entity_source="src/ric/pl_crash_cross.c:90", prim="PRIM_GT4 x46",
        page=16, page_rect=[56, 8, 64, 104], nonzero_pixels=nz)
    gt4("crash_cross_beam_tile", "proj_crash_cross_beam_tile.png",
        "src/ric/pl_crash_cross.c:91", 0x1C, 56, 8, 16, 16, 0x1AD, [16, 16])
    # 7. Spritebank: Cross / Vial (RIC banks 1/2 -> page 6)
    def spritebank(name, png, src, bank_idx, pose, unk5a, palette_id):
        hoff = [0x170AC, 0x17AA0, 0x17D24, 0x181A8][bank_idx]
        ptr = struct.unpack("<I", ric[hoff + pose * 4:hoff + pose * 4 + 4])[0]
        foff = ptr - 0x8013C000
        cnt = struct.unpack("<h", ric[foff:foff + 2])[0]
        if cnt != 1:
            raise SystemExit(f"{name}: expected 1 part, got {cnt}")
        vals = [struct.unpack("<h", ric[foff + 2 + j * 2:foff + 4 + j * 2])[0]
                for j in range(11)]
        flags, px, py, w, h, _clut, tileset, left, top, right, bottom = vals
        page, tpage, quad = spritebank_page(tileset, unk5a)
        rect = [left, top, right - left, bottom - top]
        nz = save_crop(fg2, page, bank_of(palette_id), rect, png)
        add(name, png, "confirmed", entity_source=src, prim="spritebank",
            spritebank=f"RIC bank{bank_idx} pose{pose}",
            ric_pose_file_offset=hex(foff), page=page, page_rect=rect,
            nonzero_pixels=nz)
        return rect

    for pose in range(1, 9):
        spritebank(f"cross_pose{pose}", "proj_cross.png" if pose == 1
                   else f"proj_cross_pose{pose}.png",
                   "src/ric/pl_subweapon_cross.c:225", 1, pose, 0x66, 0x1B0)
    for pose in range(9, 13):
        spritebank(f"cross_trail_pose{pose}", "proj_cross_trail.png" if pose == 9
                   else f"proj_cross_trail_pose{pose}.png",
                   "src/ric/pl_subweapon_cross.c:419", 1, pose, 0x66, 0x1B0)
    spritebank("vial", "proj_vial.png", "src/ric/pl_subweapon_holywater.c:303",
               2, 0x23, 0x46, 0x12F)
    # 8. Spritebank DRA: Vibhuti crash cloud (F_GAME page 25)
    cloud_frames = [(0, 104, 24, 24), (0, 0, 40, 32), (40, 0, 40, 32),
                    (80, 0, 40, 32), (0, 32, 40, 40), (40, 32, 40, 40),
                    (80, 32, 40, 40), (0, 72, 40, 32), (40, 72, 32, 32),
                    (72, 72, 32, 32), (112, 104, 16, 16), (24, 104, 16, 24),
                    (40, 104, 16, 24)]
    for i, rect in enumerate(cloud_frames, start=1):
        png = "proj_vibhuti_crash_cloud.png" if i == 2 else f"proj_vibhuti_crash_cloud_f{i}.png"
        nz = save_crop(fg, 25, bank_of(0x19E), rect, png)
        add(f"vibhuti_crash_cloud_f{i}", png, "confirmed",
            entity_source="src/ric/2F8E8.c:796", prim="spritebank DRA14",
            page=25, page_rect=list(rect), nonzero_pixels=nz)
    nz = save_crop(fg, 25, bank_of(0x19E), (112, 72, 16, 32),
                   "proj_vibhuti_crash_cloud_f11_part1.png")
    add("vibhuti_crash_cloud_f11_part1", "proj_vibhuti_crash_cloud_f11_part1.png",
        "confirmed", entity_source="src/ric/2F8E8.c:796", page=25,
        page_rect=[112, 72, 16, 32], nonzero_pixels=nz)
    # 9. Crash-cross column: 48-word RGB555 LoadImage gradient in RIC.BIN
    seq = struct.pack("<48H", 0x94A5, 0x98C6, 0x9CE7, 0xA108, 0xA529, 0xA94A,
                      0xAD6B, 0xB18C, 0xB5AD, 0xB9CE, 0xBDEF, 0xC210, 0xC631,
                      0xCA52, 0xCE73, 0xD294, 0xD6B5, 0xDAD6, 0xDEF7, 0xE318,
                      0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318,
                      0xE318, 0xE318, 0xDEF7, 0xDAD6, 0xD6B5, 0xD294, 0xCE73,
                      0xCA52, 0xC631, 0xC210, 0xBDEF, 0xB9CE, 0xB5AD, 0xB18C,
                      0xAD6B, 0xA94A, 0xA529, 0xA108, 0x9CE7, 0x98C6, 0x94A5)
    idx = ric.find(seq)
    if idx < 0:
        raise SystemExit("crash_cross_img_data not found in RIC.BIN")
    vals = struct.unpack("<48H", seq)
    img = Image.new("RGBA", (48, 1))
    img.putdata([rgb555(v) for v in vals])
    img.save(out / "proj_crash_cross_column.png")
    add("crash_cross_column", "proj_crash_cross_column.png", "confirmed",
        entity_source="src/ric/pl_subweapon_cross.c:38", page_rect=[1, 120, 48, 1],
        source_bin="RIC.BIN", source_file_offset=idx)
    # 10. No-texture prims (placeholders; exact solid 8x8 tiles)
    def placeholder(name, png, src, prim):
        Image.new("RGBA", (8, 8), (255, 255, 255, 255)).save(out / png)
        add(name, png, "UNKNOWN_NO_TEXTURE", entity_source=src, prim=prim,
            nonzero_pixels=64)

    placeholder("rebound", "proj_rebound.png", "src/ric/2F8E8.c:31", "PRIM_LINE_G2 x16")
    placeholder("vibhuti", "proj_vibhuti.png", "src/ric/2F8E8.c:312", "PRIM_TILE_ALT x13")
    placeholder("agunea_shot", "proj_agunea_shot.png", "src/ric/2F8E8.c:499", "PRIM_LINE_G2")
    placeholder("hydrostorm", "proj_hydrostorm.png", "src/ric/pl_subweapon_holywater.c:124", "PRIM_LINE_G2 x32")
    placeholder("crash_rebound", "proj_crash_rebound.png", "src/ric/319C4.c:23", "PRIM_LINE_G2 x20 / PRIM_G4")
    placeholder("crash_bible_beam", "proj_crash_bible_beam.png", "src/ric/319C4.c:342", "PRIM_G4 x6")
    placeholder("crash_vibhuti_tiles", "proj_crash_vibhuti_tiles.png", "src/ric/2F8E8.c:854", "PRIM_TILE x9")
    # Contact sheet: fixed base entity list (independent of stale extra files
    # that a previous subweapon-extra run may have left in the directory).
    pngs = sorted(e["png"] for e in entities)
    cols, cell = 6, 96
    rows = (len(pngs) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * cell, rows * cell), (32, 32, 32, 255))
    for i, pn in enumerate(pngs):
        im = Image.open(out / pn).convert("RGBA")
        im.thumbnail((cell - 8, cell - 8), Image.NEAREST)
        sheet.paste(im, ((i % cols) * cell + 4, (i // cols) * cell + 4), im)
    sheet.save(out / "projectile_contact.png")

    for e in entities:
        p = out / e["png"]
        with Image.open(p) as im:
            im.load()
    if args.manifest:
        (out / "projectile_manifest.json").write_text(
            json.dumps({"entities": entities}, indent=2) + "\n", encoding="utf-8")
    print(f"PASS projectiles {len(pngs)} PNGs + contact sheet -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
