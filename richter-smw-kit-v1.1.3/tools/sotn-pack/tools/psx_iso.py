#!/usr/bin/env python3
"""Minimal ISO9660 reader for the owned Symphony of the Night Track 1 image.

Read-only. Supports the two layouts the lab encounters:

* raw Mode 2 / 2352-byte sectors (user data at byte 24, 2048 bytes)
* cooked 2048-byte sectors (user data at byte 0)

The class mirrors ``session_backup/session1/psxiso.py`` (same directory-record
walk and same ``extract`` loop) with a layout probe so a cooked image also
works. No ISO is written or copied.

Used by ``extract-projectiles.py``, ``extract-prize.py``,
``extract-cloche.py`` and ``extract-sfx.py`` when a BIN is not supplied
directly.
"""
import struct


class Disc:
    def __init__(self, path):
        self.path = str(path)
        self.f = open(path, "rb")
        size = self.f.seek(0, 2)
        self.f.seek(0)
        if size % 2352 == 0 and size // 2352 > 16:
            self.sector_size, self.data_off, self.data_len = 2352, 24, 2048
        elif size % 2048 == 0 and size // 2048 > 16:
            self.sector_size, self.data_off, self.data_len = 2048, 0, 2048
        else:
            self.f.close()
            raise SystemExit(f"{path}: not a raw-2352 or cooked-2048 Track 1 image")
        pvd = self.sector(16)
        if not (pvd[0] == 1 and pvd[1:6] == b"CD001"):
            self.f.close()
            raise SystemExit(f"{path}: ISO9660 PVD not found")

    def close(self):
        self.f.close()

    def sector(self, lba):
        self.f.seek(lba * self.sector_size)
        s = self.f.read(self.sector_size)
        return s[self.data_off:self.data_off + self.data_len]

    def pvd(self):
        return self.sector(16)

    def root_rec(self):
        return self.pvd()[156:156 + 34]

    def _iter(self, lba, size):
        off = 0
        while off < size:
            d = self.sector(lba + off // self.data_len)
            p = off % self.data_len
            ln = d[p]
            if ln == 0:
                off = (off // self.data_len + 1) * self.data_len
                continue
            r = d[p:p + ln]
            flags = r[25]
            nm = r[33:33 + r[32]]
            elba = struct.unpack("<I", r[2:6])[0]
            elen = struct.unpack("<I", r[10:14])[0]
            off += ln
            if nm in (b"\x00", b"\x01"):
                continue
            yield _fname(nm), elba, elen, bool(flags & 2)

    def walk(self, acc=None, lba=None, size=None):
        if acc is None:
            acc = []
            r = self.root_rec()
            lba = struct.unpack("<I", r[2:6])[0]
            size = struct.unpack("<I", r[10:14])[0]
        for nm, elba, elen, isdir in self._iter(lba, size):
            if isdir:
                acc.append((nm + "/", elba, elen, True))
                self.walk(acc, elba, elen)
            else:
                acc.append((nm, elba, elen, False))
        return acc

    def read_file(self, lba, size):
        out = bytearray()
        rem, pos = size, lba
        while rem > 0:
            blk = self.sector(pos)
            n = min(len(blk), rem)
            out += blk[:n]
            rem -= n
            pos += 1
        return bytes(out)

    def extract(self, lba, size, dest):
        import os
        os.makedirs(os.path.dirname(dest) or ".", exist_ok=True)
        with open(dest, "wb") as o:
            rem, pos = size, lba
            while rem > 0:
                blk = self.sector(pos)
                n = min(len(blk), rem)
                o.write(blk[:n])
                rem -= n
                pos += 1

    def find(self, name):
        """Return (iso_name, lba, size) for the first file whose name starts
        with ``name`` (ISO names carry a ``;1`` version suffix)."""
        for nm, lba, size, isdir in self.walk():
            if not isdir and nm.startswith(name):
                return nm, lba, size
        raise FileNotFoundError(name)


def _fname(raw):
    out = []
    for c in raw:
        out.append("_" if c == 0 else ("." if c == 1 else chr(c)))
    return "".join(out)
