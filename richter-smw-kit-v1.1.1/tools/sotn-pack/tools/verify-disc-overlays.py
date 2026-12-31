#!/usr/bin/env python3
"""Read RIC/DRA/F_GAME/F_GAME2 from the owned disc in memory and compare them
byte-for-byte with on-disk overlays. Read-only: nothing is written.

Usage:
  python tools/verify-disc-overlays.py --disc <track1.bin> --session1-dir <dir>
Env:
  SOTN_DISC, SOTN_SESSION1
Defaults fall back to ../../../Game Files/<owned Track 1>.bin and
../../../session_backup/session1 relative to this tool. The disc and BIOS are
never copied.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import struct
import sys
from pathlib import Path

TOOL_DIR = Path(__file__).resolve().parent
LAB = TOOL_DIR.parents[2]                  # richter_lab
WORKSPACE = TOOL_DIR.parents[3]            # "SotN MODs"
DEFAULT_DISC = WORKSPACE / "Game Files" / "Castlevania - Symphony of the Night (USA) (Track 1).bin"
DEFAULT_S1 = LAB / "session_backup" / "session1"

DATA_LEN = 2048
WANT = {"RIC.BIN", "DRA.BIN", "F_GAME.BIN", "F_GAME2.BIN"}


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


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

    def sector(self, lba: int) -> bytes:
        self.f.seek(lba * self.sector_size + self.data_off)
        return self.f.read(DATA_LEN)

    def records(self, lba: int, size: int):
        data = bytearray()
        for i in range((size + DATA_LEN - 1) // DATA_LEN):
            data += self.sector(lba + i)
        p = 0
        while p < len(data):
            ln = data[p]
            if ln == 0:
                p = (p // DATA_LEN + 1) * DATA_LEN
                continue
            if ln < 34 or p + ln > len(data):
                break
            rec = data[p:p + ln]
            raw_name = rec[33:33 + rec[32]]
            if raw_name not in (b"\x00", b"\x01"):
                yield (raw_name.decode("ascii", "replace").split(";")[0],
                       struct.unpack_from("<I", rec, 2)[0],
                       struct.unpack_from("<I", rec, 10)[0],
                       bool(rec[25] & 2))
            p += ln

    def walk(self, lba: int, size: int, prefix: str = ""):
        for name, elba, elen, isdir in self.records(lba, size):
            p = prefix + "/" + name
            if isdir:
                yield from self.walk(elba, elen, p)
            else:
                yield p, elba, elen

    def read_file(self, lba: int, size: int) -> bytes:
        out = bytearray()
        for i in range((size + DATA_LEN - 1) // DATA_LEN):
            out += self.sector(lba + i)
        return bytes(out[:size])


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", default=os.environ.get("SOTN_DISC") or str(DEFAULT_DISC),
                    help="owned Track 1 image (or SOTN_DISC)")
    ap.add_argument("--session1-dir", default=os.environ.get("SOTN_SESSION1") or str(DEFAULT_S1),
                    help="directory with RIC.BIN/DRA.BIN/F_GAME.BIN/F_GAME2.BIN")
    args = ap.parse_args()

    disc = Path(args.disc)
    s1 = Path(args.session1_dir)
    if not disc.exists():
        print(f"FATAL disc not found: {disc}")
        return 2

    fail = 0
    iso = Iso(disc)
    try:
        root_lba = struct.unpack_from("<I", iso.pvd, 158)[0]
        root_size = struct.unpack_from("<I", iso.pvd, 166)[0]
        found = {}
        for path, lba, size in iso.walk(root_lba, root_size):
            base = path.rsplit("/", 1)[-1].upper()
            if base in WANT:
                found[base] = (path, lba, size)
        for base in sorted(WANT):
            if base not in found:
                print("FAIL missing " + base)
                fail += 1
                continue
            path, lba, size = found[base]
            disc_bytes = iso.read_file(lba, size)
            disk_path = s1 / base
            if not disk_path.exists():
                print(f"FAIL {base} local overlay missing: {disk_path}")
                fail += 1
                continue
            disk_bytes = disk_path.read_bytes()
            dsha = sha256(disc_bytes)
            lsha = sha256(disk_bytes)
            ok = disc_bytes == disk_bytes
            if not ok:
                fail += 1
            print(("PASS " if ok else "FAIL ") + f"{base} iso={path} lba={lba} size={size} "
                  f"disc_sha256={dsha} disk_size={len(disk_bytes)} disk_sha256={lsha} "
                  f"byte_identical={ok}")
    finally:
        iso.f.close()
    print("ALL DISC OVERLAY CHECKS PASS" if fail == 0 else f"FAILURES={fail}")
    return 0 if fail == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
