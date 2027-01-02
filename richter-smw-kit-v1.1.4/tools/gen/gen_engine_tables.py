#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generate rich_agunea_math_tables.h and gte_exact_tables.h.

Reads <pack>/data/gte_trig.json (cos[]/sin[], 4096 entries each) and the
engine.js named by --engine (rcosF/rsinF definitions plus the
AGUNEA_ATAN_FIX and RV_RATAN_DIFF_HEX bitsets), and writes both headers
to --out. The two headers carry the same three arrays under different
names, guards and formatting:

  rich_agunea_math_tables.h   RICH_AG_RCOS / RICH_AG_RSIN / RICH_AG_ATAN
  gte_exact_tables.h          GTE_EXACT_COS / GTE_EXACT_SIN / GTE_EXACT_RATAN

Cos/sin values come from the pack file and are cross-checked entry by
entry against the engine's JS Math.round formulas; the atan/ratan table
is built both ways from the engine bitsets and the two expansions must
agree on all 1025 entries. Any disagreement is a hard failure.

Usage:
  python gen_engine_tables.py --pack <pack_dir> --engine <engine.js> --out <out_dir>
"""

from __future__ import annotations

import argparse
import json
import math
import re
from pathlib import Path

N_TRIG = 4096
N_ATAN = 1025
PER_LINE = 16


def fail(msg: str) -> None:
    raise SystemExit("gen_engine_tables: " + msg)


def js_round(x: float) -> int:
    """JS Math.round for the ranges used here (round half towards +inf)."""
    return math.floor(x + 0.5)


def load_pack_trig(pack_dir: Path):
    path = pack_dir / "data" / "gte_trig.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        fail("missing input: %s" % path)
    except json.JSONDecodeError as exc:
        fail("invalid JSON in %s: %s" % (path, exc))
    if not isinstance(data, dict):
        fail("%s: top level is not an object" % path)
    if data.get("scale", 4096) != 4096:
        fail("%s: scale %r, expected 4096" % (path, data.get("scale")))
    if data.get("angleMask", 4095) != 4095:
        fail("%s: angleMask %r, expected 4095" % (path, data.get("angleMask")))
    out = {}
    for key in ("cos", "sin"):
        values = data.get(key)
        if not isinstance(values, list) or len(values) != N_TRIG:
            fail("%s: %s must be a list of %d entries" % (path, key, N_TRIG))
        checked = []
        for i, v in enumerate(values):
            if not isinstance(v, int) or isinstance(v, bool):
                fail("%s: %s[%d] is not an int: %r" % (path, key, i, v))
            if not (-4096 <= v <= 4096):
                fail("%s: %s[%d]=%d outside int16 trig range" % (path, key, i, v))
            checked.append(v)
        out[key] = checked
    return out["cos"], out["sin"]


def check_trig_against_engine(cos, sin) -> None:
    for i in range(N_TRIG):
        c = js_round(math.cos(i * math.pi * 2 / 0x1000) * 0x1000)
        if c != cos[i]:
            fail("pack cos[%d]=%d != engine rcosF %d" % (i, cos[i], c))
        s = js_round(math.sin(i * math.pi * 2 / 0x1000) * 0x1000)
        if s != sin[i]:
            fail("pack sin[%d]=%d != engine rsinF %d" % (i, sin[i], s))


def load_engine_atan(engine_path: Path):
    try:
        text = engine_path.read_text(encoding="utf-8", errors="replace")
    except OSError as exc:
        fail("cannot read engine: %s" % exc)

    cos_pat = (r"Math\.round\(\s*Math\.cos\(\s*a\s*\*\s*Math\.PI\s*\*\s*2"
               r"\s*/\s*0x1000\s*\)\s*\*\s*0x1000\s*\)")
    sin_pat = (r"Math\.round\(\s*Math\.sin\(\s*a\s*\*\s*Math\.PI\s*\*\s*2"
               r"\s*/\s*0x1000\s*\)\s*\*\s*0x1000\s*\)")
    if not re.search(r"function\s+rcosF\b", text) or not re.search(cos_pat, text):
        fail("engine: rcosF definition not found")
    if not re.search(r"function\s+rsinF\b", text) or not re.search(sin_pat, text):
        fail("engine: rsinF definition not found")

    m = re.search(r"AGUNEA_ATAN_FIX\s*=\s*\"([0-9a-fA-F]+)\"", text)
    if not m:
        fail("engine: AGUNEA_ATAN_FIX not found")
    fix_hex = m.group(1)
    if len(fix_hex) != 257:
        fail("engine: AGUNEA_ATAN_FIX has %d hex chars, expected 257"
             % len(fix_hex))

    m = re.search(r"RV_RATAN_DIFF_HEX\s*=\s*\"([0-9a-fA-F]+)\"", text)
    if not m:
        fail("engine: RV_RATAN_DIFF_HEX not found")
    diff_hex = m.group(1)
    if len(diff_hex) != 256:
        fail("engine: RV_RATAN_DIFF_HEX has %d hex chars, expected 256"
             % len(diff_hex))

    # AGUNEA_ATAN: rounded atan(i/1024) in 1/2048ths of a turn's quadrant,
    # plus the per-entry fix bit (low bit first within each hex digit).
    ag = []
    for i in range(N_ATAN):
        base = js_round(math.atan(i / 1024) * 2048 / math.pi)
        bit = (int(fix_hex[i >> 2], 16) >> (i & 3)) & 1
        ag.append(base + bit)

    # RV_RATAN_TBL: cumulative expansion of the 0/1 diff bits
    # (low bit first within each byte), T[0] = 0.
    ratan = [0]
    for i in range(1024):
        byte = int(diff_hex[(i >> 3) * 2:(i >> 3) * 2 + 2], 16)
        ratan.append(ratan[-1] + ((byte >> (i & 7)) & 1))

    if len(ratan) != N_ATAN or ratan[0] != 0 or ratan[-1] != 512:
        fail("engine: RV_RATAN expansion shape wrong (len=%d, last=%r)"
             % (len(ratan), ratan[-1] if ratan else None))
    for i in range(N_ATAN):
        if ratan[i] != ag[i]:
            fail("engine atan tables disagree at %d: RV_RATAN=%d AGUNEA=%d"
                 % (i, ratan[i], ag[i]))
    return ratan


def format_table(name: str, ctype: str, values, trailing_comma: bool) -> str:
    lines = ["static const %s %s[%d] = {" % (ctype, name, len(values))]
    for start in range(0, len(values), PER_LINE):
        chunk = values[start:start + PER_LINE]
        is_last = start + PER_LINE >= len(values)
        line = "  " + ", ".join(str(v) for v in chunk)
        if not is_last or trailing_comma:
            line += ","
        lines.append(line)
    lines.append("};")
    return "\n".join(lines) + "\n"


def render_agunea(cos, sin, atan) -> str:
    header = (
        "/* rich_agunea_math_tables.h - generated from hud-demo/runtime/engine.js\n"
        " * rcosF/rsinF/AGUNEA_ATAN (engine.js:1311-1324), exact JS Math.round.\n"
        " * Do not hand-edit. */\n"
        "#ifndef RICH_AGUNEA_MATH_TABLES_H\n"
        "#define RICH_AGUNEA_MATH_TABLES_H\n"
        "\n"
    )
    tables = (
        format_table("RICH_AG_RCOS", "int16_t", cos, trailing_comma=False)
        + "\n"
        + format_table("RICH_AG_RSIN", "int16_t", sin, trailing_comma=False)
        + "\n"
        + format_table("RICH_AG_ATAN", "int16_t", atan, trailing_comma=False)
    )
    return header + tables + "\n#endif /* RICH_AGUNEA_MATH_TABLES_H */\n"


def render_gte(cos, sin, ratan) -> str:
    header = (
        "/* SPDX-License-Identifier: AGPL-3.0-or-later */\n"
        "/* GENERATED DATA - byte-identical engine GTE trig; do not hand-edit. */\n"
        "/* COS/SIN: hud-demo/data/gte_trig.json (cos[], sin[]; 4096 x int16,\n"
        " *   4096 = 1.0, angle mask 0xFFF). Verified maxErr 0 vs\n"
        " *   Math.round(cos(i*PI/2048)*4096) / Math.round(sin(i*PI/2048)*4096). */\n"
        "/* RATAN: engine.js L8044-8053 RV_RATAN_DIFF_HEX diff-bit expansion\n"
        " *   (1025 x uint16, T[0]=0, T[1024]=512), cross-checked diff 0 against\n"
        " *   the dead L1316-1317 AGUNEA_ATAN + AGUNEA_ATAN_FIX build. */\n"
        "#ifndef GTE_EXACT_TABLES_H\n"
        "#define GTE_EXACT_TABLES_H\n"
        "\n"
        "#include <stdint.h>\n"
        "\n"
    )
    tables = (
        format_table("GTE_EXACT_COS", "int16_t", cos, trailing_comma=True)
        + "\n"
        + format_table("GTE_EXACT_SIN", "int16_t", sin, trailing_comma=True)
        + "\n"
        + format_table("GTE_EXACT_RATAN", "uint16_t", ratan, trailing_comma=True)
    )
    return header + tables + "\n#endif /* GTE_EXACT_TABLES_H */\n"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--pack", required=True,
                    help="pack directory (data/gte_trig.json)")
    ap.add_argument("--engine", required=True,
                    help="path to the exact engine.js to read tables from")
    ap.add_argument("--out", required=True,
                    help="output directory for rich_agunea_math_tables.h and "
                         "gte_exact_tables.h")
    args = ap.parse_args(argv)

    pack_dir = Path(args.pack)
    engine_path = Path(args.engine)
    out_dir = Path(args.out)
    if not pack_dir.is_dir():
        ap.error("--pack is not a directory: %s" % pack_dir)
    if not engine_path.is_file():
        ap.error("--engine is not a file: %s" % engine_path)

    cos, sin = load_pack_trig(pack_dir)
    atan = load_engine_atan(engine_path)
    check_trig_against_engine(cos, sin)

    artifacts = {
        "rich_agunea_math_tables.h": render_agunea(cos, sin, atan),
        "gte_exact_tables.h": render_gte(cos, sin, atan),
    }
    out_dir.mkdir(parents=True, exist_ok=True)
    for name, text in artifacts.items():
        (out_dir / name).write_text(text, encoding="utf-8", newline="\n")
        print("wrote %s (%d B)" % (out_dir / name, len(text.encode("utf-8"))))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
