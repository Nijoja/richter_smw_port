#!/usr/bin/env python3
"""Extract native RIC/DRA tables used by the Richter lab.

Reads the subweapon table (RIC.BIN 0x18688, 31 x 20 B), the DRA enemy-def
table (DRA.BIN 0x8900, 400 x 40 B), and the container/breakable row, then
prints the same 61-line evidence block that Session-17 recorded. With --out
the block is also written to a file (UTF-8/LF by default).

Inputs can be taken from the owned disc (--disc) or straight from extracted
overlays (--dra/--ric). Missing --dra/--ric paths fall back to the disc when
one is available, then to <lab>/session_backup/session1. The disc and BIOS
are never copied.

Usage:
  python tools/extract-native-tables.py --dra <DRA.BIN> --ric <RIC.BIN> --out <file>
  python tools/extract-native-tables.py --disc <track1.bin> --out <file>
Env:
  SOTN_DISC, SOTN_DRA, SOTN_RIC
"""
from __future__ import annotations

import argparse
import hashlib
import os
import struct
import sys
from pathlib import Path

SECTOR = 2352
DATA_OFF = 24
DATA_LEN = 2048

PINNED = {
    "RIC.BIN": (236120, "0d7d237e3bf8af55ce978d3a434e61ee26243ad9e8b839b3bf2e2d932f23e8ab"),
    "DRA.BIN": (1153136, "6cb1383b5b94e0bcad041af9856853907226091c184071917a739b91734af66b"),
}

TOOL_DIR = Path(__file__).resolve().parent
LAB = TOOL_DIR.parents[2]          # richter_lab
WORKSPACE = TOOL_DIR.parents[3]    # "SotN MODs"
DEFAULT_DISC = WORKSPACE / "Game Files" / "Castlevania - Symphony of the Night (USA) (Track 1).bin"
DEFAULT_S1 = LAB / "session_backup" / "session1"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def check_bin(name: str, data: bytes) -> None:
    want_len, want_sha = PINNED[name]
    if len(data) != want_len:
        raise SystemExit(f"FATAL {name} size {len(data)} != {want_len}")
    got = sha256(data)
    if got != want_sha:
        raise SystemExit(f"FATAL {name} sha256 {got} != {want_sha}")


class Iso:
    """Minimal read-only ISO9660 reader for raw 2352 or cooked 2048 images."""

    def __init__(self, path: Path):
        self.f = open(path, "rb")
        self.sector_size = 0
        self.data_off = 0
        for sector_size in (2352, 2048):
            data_off = 24 if sector_size == 2352 else 0
            self.f.seek(16 * sector_size + data_off)
            pvd = self.f.read(DATA_LEN)
            if len(pvd) >= 6 and pvd[1:6] == b"CD001":
                self.sector_size = sector_size
                self.data_off = data_off
                self.pvd = pvd
                break
        if not self.sector_size:
            raise SystemExit("FATAL not an ISO9660 image (no CD001 at sector 16)")

    def sector(self, n: int) -> bytes:
        self.f.seek(n * self.sector_size + self.data_off)
        return self.f.read(DATA_LEN)

    def records(self, lba: int, size: int):
        data = bytearray()
        for i in range((size + DATA_LEN - 1) // DATA_LEN):
            data += self.sector(lba + i)
        i = 0
        while i < len(data):
            ln = data[i]
            if ln == 0:
                i = (i // DATA_LEN + 1) * DATA_LEN
                continue
            if ln < 34 or i + ln > len(data):
                break
            rec = data[i:i + ln]
            name_len = rec[32]
            name = rec[33:33 + name_len].decode("ascii", "replace")
            if name not in ("\x00", "\x01"):
                yield name.split(";")[0], struct.unpack_from("<I", rec, 2)[0], \
                    struct.unpack_from("<I", rec, 10)[0], rec[25]
            i += ln

    def walk(self, lba: int, size: int, prefix: str = ""):
        for name, rlba, rsize, flags in self.records(lba, size):
            p = prefix + "/" + name
            if flags & 2:
                yield from self.walk(rlba, rsize, p)
            else:
                yield p, rlba, rsize

    def read_file(self, lba: int, size: int) -> bytes:
        out = bytearray()
        for i in range((size + DATA_LEN - 1) // DATA_LEN):
            out += self.sector(lba + i)
        return bytes(out[:size])


def find_disc_entries(disc: Path):
    iso = Iso(disc)
    found = {}
    for path, lba, size in iso.walk(struct.unpack_from("<I", iso.pvd, 158)[0],
                                    struct.unpack_from("<I", iso.pvd, 166)[0]):
        base = path.rsplit("/", 1)[-1].upper()
        if base in PINNED and base not in found:
            found[base] = (path, lba, size)
    return iso, found


def build_evidence(ric: bytes, dra: bytes, ric_prov: str, dra_prov: str) -> list[str]:
    lines: list[str] = []
    lines.append(ric_prov)
    lines.append(dra_prov)
    lines.append("")

    # --- RIC subweapons: 31 x 20 B -----------------------------------------
    off = 0x18688
    lines.append("RIC.BIN subweapons at " + hex(off))
    for i in range(31):
        raw = ric[off + i * 0x14: off + (i + 1) * 0x14]
        atk, heart, elem, chain, nfi, stun, anim, bp, hbstate, hiteffect, crash, unk11, room = \
            struct.unpack("<hhHBBHBBHHBBH", raw)
        lines.append(f"{i:2d}: atk={atk:3d} heart={heart:5d} elem={elem:#06x} chain={chain} "
                     f"nfi={nfi:3d} stun={stun:3d} bp={bp:3d} hbstate={hbstate:#06x} "
                     f"hitEffect={hiteffect:#04x} crash={crash}")

    # --- DRA enemydefs[0]: 40 B -------------------------------------------
    off = 0x8900
    fmt = "<IhhHh" + "H" * 11 + "BBI"
    lines.append("")
    lines.append("DRA.BIN enemydefs[0] at " + hex(off))
    vals = struct.unpack(fmt, dra[off:off + 0x28])
    if not (vals[1] == 32767 and vals[5] == 2 and vals[16] == 8 and vals[17] == 8 and vals[18] == 0xAD202000):
        raise SystemExit("FATAL container/breakable row changed: " + repr(vals))
    lines.append(repr(dict(name_ptr=hex(vals[0]), hp=vals[1], atk=vals[2], elem=hex(vals[3]),
                           defense=vals[4], hitbox_state=hex(vals[5]), level=vals[10],
                           exp=vals[11], hitbox_width=vals[16], hitbox_height=vals[17],
                           flags=hex(vals[18]))))
    for i in range(5):
        vals = struct.unpack(fmt, dra[off + i * 0x28: off + (i + 1) * 0x28])
        lines.append(f"{i} hp {vals[1]} atk {vals[2]} elem {hex(vals[3])} def {vals[4]} "
                     f"hbstate {hex(vals[5])} w {vals[16]} h {vals[17]} flags {hex(vals[18])}")

    # --- unique hitboxState census over 400 entries -----------------------
    counts: dict[int, int] = {}
    examples: dict[int, list[tuple]] = {}
    for i in range(400):
        vals = struct.unpack_from(fmt, dra, off + i * 0x28)
        st = vals[5]
        counts[st] = counts.get(st, 0) + 1
        examples.setdefault(st, []).append((i, vals[1], vals[2], vals[16], vals[17]))
    lines.append("")
    lines.append("DRA.BIN enemydefs unique hitboxState values (400 entries):")
    if len(counts) != 16 or sum(counts.values()) != 400:
        raise SystemExit(f"FATAL hitboxState census {len(counts)} states / {sum(counts.values())} entries")
    for st in sorted(counts):
        lines.append(f"  {st:#06x} count={counts[st]:3d} first5(id,hp,atk,w,h)={examples[st][:5]}")
    return lines


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", help="owned Track 1 image (or SOTN_DISC)")
    ap.add_argument("--dra", help="extracted DRA.BIN (or SOTN_DRA)")
    ap.add_argument("--ric", help="extracted RIC.BIN (or SOTN_RIC)")
    ap.add_argument("--out", help="write the evidence block to this file")
    ap.add_argument("--encoding", choices=("utf-8", "utf-16"), default="utf-8",
                    help="output encoding (default utf-8, LF)")
    args = ap.parse_args()

    disc_arg = args.disc or os.environ.get("SOTN_DISC")
    disc = Path(disc_arg) if disc_arg else (DEFAULT_DISC if DEFAULT_DISC.exists() else None)
    dra_path = Path(args.dra or os.environ.get("SOTN_DRA") or (DEFAULT_S1 / "DRA.BIN"))
    ric_path = Path(args.ric or os.environ.get("SOTN_RIC") or (DEFAULT_S1 / "RIC.BIN"))

    ric = dra = None
    ric_prov = dra_prov = ""
    lba_map = {}

    if disc is not None and Path(disc).exists():
        iso, found = find_disc_entries(Path(disc))
        for base in ("RIC.BIN", "DRA.BIN"):
            if base not in found:
                raise SystemExit(f"FATAL disc: missing {base}")
            path, lba, size = found[base]
            lba_map[base] = (path, lba, size)
        try:
            if ric_path.exists():
                ric = ric_path.read_bytes()
                check_bin("RIC.BIN", ric)
                ric_prov = f"FOUND {lba_map['RIC.BIN'][0]} lba {lba_map['RIC.BIN'][1]} size {len(ric)}"
            else:
                path, lba, size = lba_map["RIC.BIN"]
                ric = iso.read_file(lba, size)
                check_bin("RIC.BIN", ric)
                ric_prov = f"FOUND {path} lba {lba} size {len(ric)}"
            if dra_path.exists():
                dra = dra_path.read_bytes()
                check_bin("DRA.BIN", dra)
                dra_prov = f"FOUND {lba_map['DRA.BIN'][0]} lba {lba_map['DRA.BIN'][1]} size {len(dra)}"
            else:
                path, lba, size = lba_map["DRA.BIN"]
                dra = iso.read_file(lba, size)
                check_bin("DRA.BIN", dra)
                dra_prov = f"FOUND {path} lba {lba} size {len(dra)}"
        finally:
            iso.f.close()
    else:
        if not ric_path.exists():
            raise SystemExit(f"FATAL RIC.BIN not found: {ric_path}")
        if not dra_path.exists():
            raise SystemExit(f"FATAL DRA.BIN not found: {dra_path}")
        ric = ric_path.read_bytes()
        dra = dra_path.read_bytes()
        check_bin("RIC.BIN", ric)
        check_bin("DRA.BIN", dra)
        ric_prov = f"FOUND /BIN/RIC.BIN lba - size {len(ric)}"
        dra_prov = f"FOUND /DRA.BIN lba - size {len(dra)}"

    lines = build_evidence(ric, dra, ric_prov, dra_prov)
    if len(lines) != 61:
        raise SystemExit(f"FATAL evidence block has {len(lines)} lines, expected 61 content lines (62 split parts incl. trailing newline)")
    text = "\n".join(lines) + "\n"

    sys.stdout.write(text)
    if args.out:
        out = Path(args.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        with open(out, "w", encoding=args.encoding, newline="\n") as f:
            f.write(text)
        print(f"INFO wrote {out} ({len(lines)} content lines, {args.encoding})", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
