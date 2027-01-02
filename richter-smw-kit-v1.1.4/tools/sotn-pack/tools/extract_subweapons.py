#!/usr/bin/env python3
"""Extract Richter subweapon + blueprint tables from RIC.BIN.

Pinned inputs/outputs (US disc /BIN/RIC.BIN -> pack data):
  RIC.BIN 236,120 B sha256 0d7d237e...f23e8ab
  subweapons RIC[0x18688:0x188F4] 31 x 20 B
  blueprints RIC[0x18A6C:0x18C40] 78 x 6 B

The live runtime stores compact row arrays. This tool writes those as
subweapons.json / blueprints.json (exact byte match to data/*.json), plus the
full Session-4 records as *.rich.json and YAML for audit.

Usage:
  python tools/extract_subweapons.py --ric <RIC.BIN> --out <dir>
Env:
  SOTN_RIC
The output directory defaults to work/subweapons-out; the tool never edits
data/ unless --out is pointed there explicitly.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import struct
from pathlib import Path

TOOL_DIR = Path(__file__).resolve().parent
SESSION = TOOL_DIR.parent
LAB = TOOL_DIR.parents[2]

SUB_OFF, SUB_END = 0x18688, 0x188F4
BP_OFF, BP_END = 0x18A6C, 0x18C40
RIC_LEN = 236120
RIC_SHA256 = "0d7d237e3bf8af55ce978d3a434e61ee26243ad9e8b839b3bf2e2d932f23e8ab"

SUB_KEYS = ["attack", "heartCost", "attackElement", "chainLimit", "nFramesInvincibility",
            "stunFrames", "anim", "blueprint", "hitboxState", "hitEffect", "crashId",
            "unk11", "entityRoomIndex"]
BP_KEYS = ["entity", "amount", "nPerCycle", "timerCycle", "kind", "origin",
           "timerDelay", "incParamsKind", "isNonCritical"]

RIC_SUBWEAPONS = ["PL_W_NONE","PL_W_DAGGER","PL_W_AXE","PL_W_HOLYWATER","PL_W_CROSS",
"PL_W_BIBLE","PL_W_STOPWATCH","PL_W_REBNDSTONE","PL_W_VIBHUTI","PL_W_AGUNEA","PL_W_10",
"PL_W_HOLYWATER_FLAMES","PL_W_CRASH_CROSS","PL_W_CRASH_CROSS_BEAM","PL_W_WHIP","PL_W_15",
"PL_W_HYDROSTORM","PL_W_BIBLE_BEAM","PL_W_KICK","PL_W_19","PL_W_20","PL_W_21","PL_W_HIGHJUMP",
"PL_W_23","PL_W_CRASH_VIBHUTI","PL_W_CRASH_REBOUND_STONE","PL_W_CRASH_AGUNEA","PL_W_27","PL_W_28",
"PL_W_CRASH_REBOUND_EXPLOSION","PL_W_30"]
RIC_BLUEPRINTS = ["BP_SKID_SMOKE","BP_SMOKE_PUFF","BP_SUBWPN_CROSS","BP_SUBWPN_CROSS_PARTICLES",
"BP_EMBERS","BP_5","BP_SUBWPN_HOLYWATER","BP_HOLYWATER_FIRE","BP_HIT_BY_FIRE","BP_HOLYWATER_FLAMES",
"BP_WHIP","BP_MULTIPLE_EMBERS","BP_HYDROSTORM","BP_CRASH_CROSS","BP_CRASH_CROSSES_ONLY",
"BP_NOT_IMPLEMENTED_1","BP_NOT_IMPLEMENTED_2","BP_ARM_BRANDISH_WHIP","BP_18","BP_AXE","BP_20",
"BP_NOT_IMPLEMENTED_3","BP_REVIVAL_COLUMN","BP_MARIA_POWERS_APPLIED","BP_SLIDE","BP_25","BP_BLADE_DASH",
"BP_BLUE_CIRCLE","BP_BLUE_SPHERE","BP_MARIA","BP_MARIA_POWERS_INVOKED","BP_31","BP_NOT_IMPLEMENTED_4",
"BP_RIC_BLINK","BP_CRASH_CROSS_PARTICLES","BP_35","BP_36","BP_37","BP_38","BP_39","BP_HOLYWATER_GLASS",
"BP_CRASH_AXE","BP_42","BP_SUBWPN_DAGGER","BP_CRASH_DAGGER","BP_HIGH_JUMP","BP_HIT_BY_CUT","BP_HIT_BY_ICE",
"BP_HIT_BY_THUNDER","BP_VIBHUTI","BP_REBOUND_STONE","BP_AGUNEA","BP_AGUNEA_HIT_ENEMY","BP_DEATH_BY_FIRE",
"BP_CRASH_VIBHUTI","BP_VIBHUTI_CRASH_CLOUD","BP_CRASH_REBOUND_STONE","BP_57",
"BP_CRASH_REBOUND_STONE_EXPLOSION","BP_CRASH_BIBLE","BP_CRASH_BIBLE_BEAM","BP_BIBLE","BP_BIBLE_TRAIL",
"BP_SUBWPN_STOPWATCH","BP_STOPWATCH_CIRCLE","BP_CRASH_STOPWATCH","BP_66","BP_CRASH_AGUNEA",
"BP_CRASH_AGUNEA_THUNDER","BP_CRASH_REBOUND_STONE_PARTICLES","BP_HIT_BY_DARK","BP_HIT_BY_HOLY",
"BP_AGUNEA_THUNDER","BP_CRASH_STOPWATCH_LIGHTNING","BP_SMOKE_PUFF_2","BP_SKID_SMOKE_2","BP_SKID_SMOKE_3","BP_TELEPORT"]
RIC_ENTITIES = ["E_NONE","E_FACTORY","E_SMOKE_PUFF","E_SUBWPN_CROSS","E_80169C10","E_HIT_BY_CUT_BLOOD",
"E_SUBWPN_CROSS_TRAIL","E_SUBWPN_HOLY_WATER","E_SUBWPN_HOLY_WATER_FLAME","E_80161C2C","E_WHIP",
"E_CRASH_HYDROSTORM","E_CRASH_CROSS_BEAM","E_CRASH_CROSS_ROTATING","E_NOT_IMPLEMENTED_1","E_NOT_IMPLEMENTED_2",
"E_ARM_BRANDISH_WHIP","E_80167964","E_DUMMY_18","E_80161EF8","E_NOT_IMPLEMENTED_3","E_REVIVAL_COLUMN",
"E_APPLY_MARIA_POWER_ANIM","E_SLIDE_KICK","E_BLADE_DASH","E_801623E0","E_80162604","E_MARIA","E_MARIA_POWERS",
"E_80160F0C","E_NOT_IMPLEMENTED_4","E_BLINK_WHITE","E_SUBWPN_CRASH_CROSS_PARTICLES","E_801641A0",
"E_SHRINKING_POWERUP_RING","E_HOLYWATER_BREAK_GLASS","E_SUBWPN_AXE","E_CRASH_AXE","E_SUBWPN_DAGGER","E_80160D2C",
"E_HIT_BY_ICE","E_HIT_BY_LIGHTNING","E_SUBWPN_REBOUND_STONE","E_SUBWPN_VIBHUTI","E_SUBWPN_AGUNEA",
"E_SUBWPN_AGUNEA_HIT_ENEMY","E_CRASH_VIBHUTI","E_CRASH_VIBHUTI_CLOUD","E_CRASH_REBOUND_STONE","E_8016D9C4",
"E_CRASH_REBOUND_STONE_EXPLOSION","E_CRASH_BIBLE","E_CRASH_BIBLE_BEAM","E_SUBWPN_BIBLE","E_SUBWPN_BIBLE_TRAIL",
"E_SUBWPN_STOPWATCH","E_SUBWPN_STOPWATCH_CIRCLE","E_CRASH_STOPWATCH","E_8016F198","E_AGUNEA_CIRCLE",
"E_AGUNEA_LIGHTNING","E_CRASH_REBOUND_STONE_PARTICLES","E_HIT_BY_DARK","E_HIT_BY_HOLY",
"E_CRASH_STOPWATCH_DONE_PARTICLE","E_CRASH_STOPWATCH_LIGHTNING","E_TELEPORT","E_DUMMY_66"]
BP_KINDS = ["B_DECORATION","B_WEAPON","B_WEAPON_UNIQUE","B_EFFECTS","B_WHIP","B_CUTSCENE_MARIA","B_WEAPON_CHILDREN","B_KIND_7"]
BP_ORIGINS = ["B_ORIGIN_DEFAULT","B_ORIGIN_FOLLOW_CAMERA","B_ORIGIN_FOLLOW_PLAYER",
"B_ORIGIN_FOLLOW_PLAYER_WHILE_PLAYER_IS_HIT","B_ORIGIN_FOLLOW_PLAYER_WHILE_PLAYER_IS_RUNNING",
"B_ORIGIN_5","B_ORIGIN_6","B_ORIGIN_FOLLOW_PLAYER_WHILE_PLAYER_IS_NOT_HIT","B_ORIGIN_FOLLOW_PARENT_ENTITY",
"B_ORIGIN_SUBWEAPON_CRASH_PARTICLE"]
ELEMENTS = [(0x1,"ELEMENT_UNK_1"),(0x2,"ELEMENT_UNK_2"),(0x4,"ELEMENT_UNK_4"),(0x8,"ELEMENT_UNK_8"),
(0x10,"ELEMENT_UNK_10"),(0x20,"ELEMENT_HIT"),(0x40,"ELEMENT_CUT"),(0x80,"ELEMENT_POISON"),
(0x100,"ELEMENT_CURSE"),(0x200,"ELEMENT_STONE"),(0x400,"ELEMENT_WATER"),(0x800,"ELEMENT_DARK"),
(0x1000,"ELEMENT_HOLY"),(0x2000,"ELEMENT_ICE"),(0x4000,"ELEMENT_THUNDER"),(0x8000,"ELEMENT_FIRE")]


def sha256(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def dumps(obj) -> str:
    return json.dumps(obj, indent=2) + "\n"


def write_text(path: Path, text: str, crlf: bool = False) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text.replace("\n", "\r\n") if crlf else text)


def dump_yaml(path: Path, title: str, rows: list[dict], crlf: bool = False) -> None:
    lines = [f"# {title} - extracted from RIC.BIN via extract_subweapons.py",
             f"# subweapons: RIC[0x{SUB_OFF:04X}:0x{SUB_END:04X}] 31x0x14 | blueprints: RIC[0x{BP_OFF:04X}:0x{BP_END:04X}] 78x6"]
    for r in rows:
        lines.append(f"{r['id']}: {r['name']}")
        for k in r:
            if k in ("id", "name"):
                continue
            v = r[k]
            if isinstance(v, list) and v and isinstance(v[0], int):
                lines.append(f"  {k}: [{', '.join(map(str, v))}]")
            elif isinstance(v, list):
                lines.append(f"  {k}: [{', '.join(v)}]")
            else:
                lines.append(f"  {k}: {v}")
    write_text(path, "\n".join(lines) + "\n", crlf)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ric", default=os.environ.get("SOTN_RIC") or str(LAB / "session_backup" / "session1" / "RIC.BIN"),
                    help="input RIC.BIN (or SOTN_RIC)")
    ap.add_argument("--out", default=str(SESSION / "work" / "subweapons-out"),
                    help="output directory (default work/subweapons-out)")
    ap.add_argument("--crlf", action="store_true",
                    help="write rich JSON/YAML with CRLF (reproduces Session-4 byte hashes); compact JSON stays LF")
    args = ap.parse_args()

    ric_path = Path(args.ric)
    out = Path(args.out)
    if not ric_path.exists():
        print(f"FATAL RIC.BIN not found: {ric_path}")
        return 1
    data = ric_path.read_bytes()
    if len(data) != RIC_LEN:
        print(f"FATAL RIC.BIN size {len(data)} != {RIC_LEN}")
        return 1
    got_sha = sha256(data)
    if got_sha != RIC_SHA256:
        print(f"FATAL RIC.BIN sha256 {got_sha} != {RIC_SHA256}")
        return 1
    print(f"RIC.BIN {len(data)} sha256 {got_sha}")

    subs, bps = [], []
    sub_bytes = data[SUB_OFF:SUB_END]
    assert len(sub_bytes) == 620, len(sub_bytes)
    for i in range(31):
        r = sub_bytes[i * 20:(i + 1) * 20]
        (attack, heart, elem, chain, nfi, stun, anim, bp, hstate, heff, crash, unk11, ent_room) = \
            struct.unpack("<hhHBBHBBHHBBH", r)
        assert bp < 78 and crash < 31, (i, bp, crash)
        el_names = [n for bit, n in ELEMENTS if elem & bit]
        subs.append({"id": i, "name": RIC_SUBWEAPONS[i], "attack": attack, "heartCost": heart,
                     "attackElement": elem, "attackElementNames": el_names, "chainLimit": chain,
                     "nFramesInvincibility": nfi, "stunFrames": stun, "anim": anim,
                     "blueprint": bp, "blueprintName": RIC_BLUEPRINTS[bp], "hitboxState": hstate,
                     "hitEffect": heff, "crashId": crash, "crashName": RIC_SUBWEAPONS[crash],
                     "unk11": unk11, "entityRoomIndex": ent_room, "rawHex": r.hex()})

    bp_bytes = data[BP_OFF:BP_END]
    assert len(bp_bytes) == 468, len(bp_bytes)
    for i in range(78):
        r = bp_bytes[i * 6:(i + 1) * 6]
        entity, amount, flags, tcycle, kindorigin, delay = r
        assert entity < 68, (i, entity)
        bps.append({"id": i, "name": RIC_BLUEPRINTS[i], "entity": entity, "entityName": RIC_ENTITIES[entity],
                    "amount": amount, "nPerCycle": flags & 0x3F, "incParamsKind": (flags >> 6) & 1,
                    "isNonCritical": (flags >> 7) & 1, "timerCycle": tcycle,
                    "kind": kindorigin & 7, "kindName": BP_KINDS[kindorigin & 7],
                    "origin": (kindorigin >> 3) & 31,
                    "originName": BP_ORIGINS[(kindorigin >> 3) & 31] if ((kindorigin >> 3) & 31) < len(BP_ORIGINS) else f"B_ORIGIN_{((kindorigin >> 3) & 31)}",
                    "timerDelay": delay, "raw": list(r), "rawHex": r.hex()})

    sub_rows = [[r[k] for k in SUB_KEYS] for r in subs]
    bp_rows = [[r[k] for k in BP_KEYS] for r in bps]

    sub_json = dumps(sub_rows)
    bp_json = dumps(bp_rows)
    write_text(out / "subweapons.json", sub_json)
    write_text(out / "blueprints.json", bp_json)
    write_text(out / "subweapons.rich.json", dumps(subs), args.crlf)
    write_text(out / "blueprints.rich.json", dumps(bps), args.crlf)
    dump_yaml(out / "subweapons.yaml", "SubweaponDef", subs, args.crlf)
    dump_yaml(out / "blueprints.yaml", "FactoryBlueprint", bps, args.crlf)

    manifest = {
        "ric": str(ric_path),
        "ricSize": len(data),
        "ricSha256": got_sha,
        "subweapons": {"off": hex(SUB_OFF), "end": hex(SUB_END), "rows": 31, "recordSize": 20,
                       "compactBytes": len(sub_json.encode()), "compactSha256": sha256(sub_json.encode())},
        "blueprints": {"off": hex(BP_OFF), "end": hex(BP_END), "rows": 78, "recordSize": 6,
                       "compactBytes": len(bp_json.encode()), "compactSha256": sha256(bp_json.encode())},
        "validated": True,
    }
    write_text(out / "extraction_manifest.json", dumps(manifest), args.crlf)

    print(f"PASS subweapons.json {len(sub_json.encode())} bytes sha256 {sha256(sub_json.encode())}")
    print(f"PASS blueprints.json {len(bp_json.encode())} bytes sha256 {sha256(bp_json.encode())}")
    print(f"INFO wrote rich JSON/YAML + extraction_manifest.json in {out}" + (" (CRLF)" if args.crlf else " (LF)"))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
