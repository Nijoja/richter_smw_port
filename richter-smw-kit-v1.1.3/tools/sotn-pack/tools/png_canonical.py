#!/usr/bin/env python3
"""Canonical PNG re-encode for the two Session-2 art extractors.

Why this exists
---------------
The 212 pose PNGs and the 29 arm/whip PNGs were written by the Session-2
Pillow build.  Every pixel is reproducible today, but Pillow 12 writes the
same filtered scanlines through zlib with the default strategy, while the
live files used zlib level 6 + ``Z_FILTERED``.  Decoded pixels are identical;
only the IDAT deflate stream differs.

``save_png_canonical``:

1. lets Pillow write its (stable) filter-selected scanlines into memory;
2. re-deflates that exact filtered stream with zlib level 6 and
   ``Z_FILTERED`` (the historical libpng setting);
3. writes one IDAT chunk with the same IHDR/colour type as Pillow chose.

It does not touch pixels, palettes, or chunk metadata.  All other extractors
use plain ``Image.save`` because their live files already match the current
Pillow encoder byte-for-byte.

Cross-platform note (v1.1.3): the DEFLATE stream produced in step 2 depends on
the zlib implementation Python links against.  CPython on Windows and on
Debian/Ubuntu uses stock zlib and reproduces the recorded bytes; distros that
ship zlib-ng as the system zlib (e.g. Fedora 40+) emit a different (equally
valid) IDAT stream, so the PNG file size/sha256 can differ even though the
decoded RGBA pixels are identical.  ``verify-assets.cjs`` therefore falls back
to comparing decoded RGBA8 pixels against ``data/png_rgba.json`` when the PNG
bytes differ (the generators read pixels, never the compressed bytes).

Requires Pillow (tested with 12.1.1) and Python's zlib.
"""
import io
import struct
import zlib


def _chunks(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    i = 8
    while i < len(data):
        n = struct.unpack(">I", data[i:i + 4])[0]
        typ = data[i + 4:i + 8]
        yield typ, data[i + 8:i + 8 + n]
        i += 12 + n


def canonical_png_bytes(img):
    buf = io.BytesIO()
    img.save(buf, format="PNG")
    data = buf.getvalue()
    ihdr = None
    idat = bytearray()
    tail = []
    for typ, payload in _chunks(data):
        if typ == b"IHDR":
            ihdr = payload
        elif typ == b"IDAT":
            idat += payload
        elif typ == b"IEND":
            tail.append((typ, payload))
    if ihdr is None:
        raise ValueError("PNG has no IHDR")
    raw = zlib.decompress(bytes(idat))
    comp = zlib.compressobj(6, zlib.DEFLATED, 15, 8, zlib.Z_FILTERED)
    stream = comp.compress(raw) + comp.flush()
    out = bytearray(b"\x89PNG\r\n\x1a\n")
    for typ, payload in ((b"IHDR", ihdr), (b"IDAT", stream)):
        out += struct.pack(">I", len(payload)) + typ + payload
        out += struct.pack(">I", zlib.crc32(typ + payload) & 0xFFFFFFFF)
    for typ, payload in tail:
        out += struct.pack(">I", len(payload)) + typ + payload
        out += struct.pack(">I", zlib.crc32(typ + payload) & 0xFFFFFFFF)
    return bytes(out)


def save_png_canonical(img, path):
    with open(path, "wb") as f:
        f.write(canonical_png_bytes(img))
