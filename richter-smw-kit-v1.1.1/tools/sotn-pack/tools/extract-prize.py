#!/usr/bin/env python3
"""Extract the 9 prize icons + 4 falling-liquid frames + contact sheet.

Ported from ``session_backup/session4/extract_prize.py``.  The spriteset
parser, part->GPU mapping, palette rule and alpha-trim are unchanged.

Native path:

* DRA.BIN ``ANIMSET_DRA`` table at 0x3B70: ``[2] = 0x800CFF10`` (falling
  liquid), ``[3] = 0x800D0F68`` (prize drops).
* Spriteset: u32 pointer table terminated by the earliest sprite pointer,
  then ``u16 count`` + ``count * 11 x s16`` parts per frame.
* ``4B758.c`` mapping: ``tpage = (tileset + unk5A) >> 2``, quadrant from
  ``tileset & 3``; F_GAME tpages 24..31 -> file pages 0..31 (2x2 quadrants
  per tpage); edge flags 4/8/0x10/0x20 trim one pixel; flags 1/2 flip V/H;
  CLUT = ``part.clut + entity.palette`` or ``entity.palette & 0x7fff`` when
  the PAL_UNK flag is set.
* CLUT = F_GAME.BIN 0x40000 + (palette-0x100)*32, RGB555 5->8 by
  ``c * 255 // 31``; index 0 transparent, STP -> alpha 127.

Prize ids 14..22 use the first frame of their 8-frame loop; falling liquid
uses frames 1/3/5/7 with entity palette 0x816D.

Usage:
  python tools/extract-prize.py [--dra PATH] [--fgame PATH] [--disc PATH]
      [--out DIR] [--manifest]

Env: SOTN_DRA, SOTN_FGAME, SOTN_DISC, SOTN_PRIZE_OUT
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

DRA_BASE = 0x800A0000
GAME_END = 0x801F8000
SPRITESET_BANKS = [
    (0x2FF10, "D_800CFF10"), (0x30F68, "D_800D0F68"), (0x32BF4, "D_800D2BF4"),
    (0x32CF8, "D_800D2CF8"), (0x32FFC, "D_800D2FFC"), (0x3327C, "D_800D327C"),
    (0x33428, "D_800D3428"), (0x334B8, "D_800D34B8"), (0x3372C, "D_800D372C"),
    (0x33B88, "D_800D3B88"), (0x35628, "D_800D5628"), (0x356AC, "D_800D56AC"),
    (0x35868, "D_800D5868"), (0x3684C, "D_800D684C"),
]
ANIMSET_TABLE_OFF = 0x3B70
ITEM_FRAMES = {
    14: list(range(0x42, 0x4A)), 15: list(range(0x3A, 0x42)),
    16: list(range(0x2A, 0x32)), 17: list(range(0x32, 0x3A)),
    18: list(range(0x4A, 0x52)), 19: list(range(0x52, 0x5A)),
    20: list(range(0x5A, 0x62)), 21: list(range(0x62, 0x6A)),
    22: list(range(0x6A, 0x72)),
}
ITEM_NAMES = {
    14: "dagger", 15: "axe", 16: "cross", 17: "holywater", 18: "stopwatch",
    19: "bible", 20: "rebound", 21: "vibhuti", 22: "agunea",
}
FALLING_FRAMES = [1, 3, 5, 7]
FGAME_CLUT_OFF = 0x40000
PAGE_BYTES = 8192


def rgb555(c, index=1):
    if index == 0:
        return (0, 0, 0, 0)
    a = 127 if (c & 0x8000) else 255
    return (((c >> 0) & 0x1F) * 255 // 31, ((c >> 5) & 0x1F) * 255 // 31,
            ((c >> 10) & 0x1F) * 255 // 31, a)


def _flat(img):
    try:
        return list(img.get_flattened_data())
    except AttributeError:
        return list(img.getdata())


def parse_spriteset(blob, file_off):
    base = DRA_BASE
    ptrs = []
    earliest = GAME_END
    cur = base + file_off
    while cur < earliest:
        v = struct.unpack_from("<I", blob, cur - base)[0]
        ptrs.append(v)
        if v != 0:
            earliest = min(earliest, v)
        cur += 4
    frames = []
    for p in ptrs:
        if p == 0:
            frames.append(None)
            continue
        fo = p - base
        count = struct.unpack_from("<H", blob, fo)[0]
        if count >= 0x8000:
            rest = struct.unpack_from("<hhh", blob, fo + 2)
            frames.append({"player": True, "flags": count, "rest": rest,
                           "file_off": fo})
            continue
        parts = []
        for j in range(count):
            vals = struct.unpack_from("<11h", blob, fo + 2 + j * 22)
            parts.append({
                "flags": vals[0], "x": vals[1], "y": vals[2],
                "w": vals[3], "h": vals[4], "clut": vals[5],
                "tileset": vals[6], "left": vals[7], "top": vals[8],
                "right": vals[9], "bottom": vals[10],
            })
        frames.append({"player": False, "count": count, "parts": parts,
                       "file_off": fo, "ptr": p})
    return ptrs, frames


def fgame_palette(fgame, palette_id):
    bank = palette_id - 0x100
    off = FGAME_CLUT_OFF + bank * 32
    vals = struct.unpack_from("<16H", fgame, off)
    return [rgb555(vals[i], i) for i in range(16)], off


def fgame_page_indices(fgame, page):
    raw = fgame[page * PAGE_BYTES:(page + 1) * PAGE_BYTES]
    if len(raw) != PAGE_BYTES:
        raise SystemExit(f"F_GAME page {page} out of range")
    indices = bytearray(128 * 128)
    indices[0::2] = bytes(v & 0xF for v in raw)
    indices[1::2] = bytes(v >> 4 for v in raw)
    return indices


def render_part(fgame, part, entity_palette):
    flags = part["flags"]
    unk5a = 0
    tpage_field = part["tileset"] + unk5a
    unk0 = tpage_field & 3
    tpage_num = tpage_field >> 2
    w, h = part["w"], part["h"]
    xp, yp = part["x"], part["y"]
    if flags & 4:
        w -= 1
        if flags & 2:
            xp += 1
    if flags & 8:
        h -= 1
        if flags & 1:
            yp += 1
    if flags & 0x10:
        w -= 1
        if not (flags & 2):
            xp += 1
    if flags & 0x20:
        h -= 1
        if not (flags & 1):
            yp += 1
    u0, v0, u1, v1 = part["left"], part["top"], part["right"], part["bottom"]
    if unk0 & 1:
        u0 += 0x80
        u1 += 0x80
    if unk0 & 2:
        v0 += 0x80
        v1 += 0x80
    if flags & 4:
        u1 -= 1
    if flags & 8:
        v1 -= 1
    if flags & 0x10:
        u0 += 1
    if flags & 0x20:
        v0 += 1
    if u1 - u0 != w or v1 - v0 != h:
        raise SystemExit(f"prize part UV/size mismatch: {part} {w}x{h}")
    if entity_palette & 0x8000:
        eff_pal = entity_palette & 0x7FFF
    else:
        eff_pal = part["clut"] + entity_palette
    if not 24 <= tpage_num <= 31:
        raise SystemExit(f"tpage {tpage_num} outside F_GAME range")
    group = tpage_num - 24
    quad = (1 if u0 >= 128 else 0) + (2 if v0 >= 128 else 0)
    page = group * 4 + quad
    lu, lv = u0 % 128, v0 % 128
    if lu + w > 128 or lv + h > 128:
        raise SystemExit(f"prize part outside page: {part}")
    pal, _ = fgame_palette(fgame, eff_pal)
    indices = fgame_page_indices(fgame, page)
    img = Image.new("RGBA", (w, h))
    img.putdata([pal[indices[(lv + yy) * 128 + (lu + xx)]]
                 for yy in range(h) for xx in range(w)])
    if flags & 2:
        img = img.transpose(Image.FLIP_LEFT_RIGHT)
    if flags & 1:
        img = img.transpose(Image.FLIP_TOP_BOTTOM)
    return img, {"eff_width": w, "eff_height": h,
                 "eff_offsetx": xp, "eff_offsety": yp}


def render_frame(fgame, frame, entity_palette):
    items = [render_part(fgame, part, entity_palette) for part in frame["parts"]]
    minx = min(i[1]["eff_offsetx"] for i in items)
    miny = min(i[1]["eff_offsety"] for i in items)
    maxx = max(i[1]["eff_offsetx"] + i[1]["eff_width"] for i in items)
    maxy = max(i[1]["eff_offsety"] + i[1]["eff_height"] for i in items)
    canvas = Image.new("RGBA", (maxx - minx, maxy - miny), (0, 0, 0, 0))
    for img, info in items:
        canvas.paste(img, (info["eff_offsetx"] - minx,
                           info["eff_offsety"] - miny), img)
    bbox = canvas.split()[3].getbbox()
    if bbox:
        canvas = canvas.crop(bbox)
    nonzero = sum(1 for p in _flat(canvas) if p[3] > 0)
    return canvas, nonzero


def _first(paths):
    for p in paths:
        if p and Path(p).is_file():
            return Path(p)
    return None


def load_blobs(args):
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

    dra = need(args.dra, "SOTN_DRA", "session_backup/session1/DRA.BIN", "DRA.BIN")
    fgame = need(args.fgame, "SOTN_FGAME", "session_backup/session1/F_GAME.BIN", "F_GAME.BIN")
    if disc is not None:
        disc.close()
    return dra, fgame


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--dra")
    ap.add_argument("--fgame")
    ap.add_argument("--disc")
    ap.add_argument("--out")
    ap.add_argument("--manifest", action="store_true")
    args = ap.parse_args(argv)

    out = Path(args.out or os.environ.get("SOTN_PRIZE_OUT") or
               (SESSION / "assets/subweapon_sprites"))
    out.mkdir(parents=True, exist_ok=True)
    dra, fgame = load_blobs(args)
    if len(dra) != 1153136:
        raise SystemExit(f"DRA.BIN: expected 1153136 bytes, got {len(dra)}")
    if len(fgame) != 270336:
        raise SystemExit(f"F_GAME.BIN: expected 270336 bytes, got {len(fgame)}")

    table = [struct.unpack_from("<I", dra, ANIMSET_TABLE_OFF + i * 4)[0]
             for i in range(18)]
    if table[2] != 0x800CFF10 or table[3] != 0x800D0F68:
        raise SystemExit("D_800A3B70 animset table mismatch")
    parsed = {}
    for off, name in SPRITESET_BANKS:
        _, frames = parse_spriteset(dra, off)
        parsed[name] = frames
    prize_frames = parsed["D_800D0F68"]
    liquid_frames = parsed["D_800CFF10"]
    if len(prize_frames) != 161 or len(liquid_frames) != 68:
        raise SystemExit("prize/liquid bank frame count mismatch")

    files = []
    contact_imgs = []
    for item_id in range(14, 23):
        rep = ITEM_FRAMES[item_id][0]
        frame = prize_frames[rep]
        if not frame or frame["player"]:
            raise SystemExit(f"prize item {item_id}: frame {rep} unusable")
        img, nonzero = render_frame(fgame, frame, 0)
        name = f"prize_item{item_id}.png"
        img.save(out / name)
        contact_imgs.append(img)
        files.append({"file": name, "itemId": item_id,
                      "subweapon": ITEM_NAMES[item_id],
                      "frame": rep, "size": list(img.size),
                      "nonzero_pixels": nonzero})
    for rep in FALLING_FRAMES:
        frame = liquid_frames[rep]
        if not frame or frame["player"]:
            raise SystemExit(f"falling liquid frame {rep} unusable")
        img, nonzero = render_frame(fgame, frame, 0x816D)
        name = f"falling_liquid_frame{rep:02d}.png"
        img.save(out / name)
        files.append({"file": name, "kind": "falling_liquid",
                      "frame": rep, "size": list(img.size),
                      "nonzero_pixels": nonzero})

    gap = 4
    cw = sum(i.size[0] for i in contact_imgs) + gap * (len(contact_imgs) - 1)
    ch = max(i.size[1] for i in contact_imgs)
    sheet = Image.new("RGBA", (cw, ch), (0, 0, 0, 0))
    x = 0
    for im in contact_imgs:
        sheet.paste(im, (x, 0), im)
        x += im.size[0] + gap
    sheet.save(out / "prize_contact.png")

    if args.manifest:
        (out / "prize_manifest.json").write_text(
            json.dumps({"files": files,
                        "contact_sheet": {"file": "prize_contact.png",
                                          "size": list(sheet.size)}},
                       indent=2) + "\n", encoding="utf-8")
    print(f"PASS prize {len(files)} frames + contact sheet -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
