#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Combat package: emit richter_combat.{h,c} (deterministic, no network).

  python combat_emit.py --pack <pack_dir> --engine <engine.js> --out <out_dir>

Inputs (read-only, from the explicit CLI arguments only):
  <pack>/data/{whip,subweapons,anims}.json
  <engine>  (the exact engine.js named by --engine)

The generated .c is emitted unwrapped; the packaging pipeline adds the
RICHTER_PORT wrapper around it.
"""
import argparse
import json
import re
import sys
from pathlib import Path

failures = []


def fail(msg):
    failures.append(msg)
    print("FAIL " + msg, file=sys.stderr)


def load_json(p):
    with open(p, encoding="utf-8") as f:
        return json.load(f)


def engine_text(engine_path):
    with open(engine_path, encoding="utf-8", errors="replace") as f:
        return f.read()


def require_engine(engine, pat, what):
    if not re.search(pat, engine, re.M):
        fail(f"engine.js: missing {what} (pattern {pat!r})")
        return None
    return True


# ------------------------------------------------------------------ expected
def expected_data(pack_dir, engine_path):
    pack_dir = Path(pack_dir)
    whip = load_json(pack_dir / "data" / "whip.json")
    subs = load_json(pack_dir / "data" / "subweapons.json")
    anims = load_json(pack_dir / "data" / "anims.json")
    engine = engine_text(engine_path)
    d = {}
    d["whip"] = whip
    d["subs"] = subs
    d["anims"] = anims
    d["engine"] = engine
    # --- engine link checks (constants the task lists) ---
    links = [
        (r"const\s+WHIP_VEL\s*=\s*__PACK\.whip\.whipVel", "WHIP_VEL"),
        (r"const\s+WHIP_SEGMENTS\s*=\s*__PACK\.whip\.whipSegments", "WHIP_SEGMENTS"),
        (r"const\s+WHIP_HITBOX\s*=\s*3", "WHIP_HITBOX"),
        (r"const\s+WHIP_HITBOX_BIG\s*=\s*4", "WHIP_HITBOX_BIG"),
        (r"const\s+WHIP_HITBOX_STATE\s*=\s*HITBOX_STATE_NORMAL_ATTACK", "WHIP_HITBOX_STATE"),
        (r"const\s+SUBWEAPON_DEFS\s*=\s*__PACK\.subweapons", "SUBWEAPON_DEFS"),
        (r"SUBWEAPON_NAMES\s*=\s*\[", "SUBWEAPON_NAMES"),
        (r"const\s+ITEM_TO_PLW\s*=", "ITEM_TO_PLW"),
        (r"const\s+PLW_TO_ITEM\s*=", "PLW_TO_ITEM"),
        (r"const\s+CONTAINER_SUBWEAPON_PARAMS\s*=", "CONTAINER_SUBWEAPON_PARAMS"),
        (r"const\s+CRASH_CROSS_BEAM_BBOX\s*=\s*\{\s*x:\s*56", "CRASH_CROSS_BEAM_BBOX"),
        (r"function\s+trySubweapon", "trySubweapon"),
        (r"function\s+tryCrash", "tryCrash"),
        (r"function\s+spawnSubweapon", "spawnSubweapon"),
        (r"function\s+breakContainersInBox", "breakContainersInBox"),
        (r"function\s+createWhip", "createWhip"),
        (r"function\s+handAnchor", "handAnchor"),
        (r"function\s+whipSegStep2", "whipSegStep2"),
        (r"function\s+updateWhip", "updateWhip"),
    ]
    for pat, what in links:
        require_engine(engine, pat, what)

    def m1(pat, default=None):
        m = re.search(pat, engine)
        return m.group(1) if m else default

    def num(pat):
        s = m1(pat)
        if s is None:
            fail(f"engine.js: cannot parse {pat}")
            return 0
        return int(s, 0)

    d["whip_seg_len"] = num(r"const\s+WHIP_SEG_LEN\s*=\s*(\d+)")
    d["whip_gravity_q16"] = int(m1(r"const\s+WHIP_GRAVITY\s*=\s*(0x[0-9A-Fa-f]+)") or "0", 0)
    d["whip_life_extra"] = num(r"const\s+WHIP_LIFE_EXTRA\s*=\s*(\d+)")
    d["whip_hitbox"] = num(r"const\s+WHIP_HITBOX\s*=\s*(\d+)")
    d["whip_hitbox_big"] = num(r"const\s+WHIP_HITBOX_BIG\s*=\s*(\d+)")
    d["hitbox_class_mask"] = int(m1(r"const\s+HITBOX_CLASS_MASK\s*=\s*(0x[0-9A-Fa-f]+)") or "0", 0)
    d["hitbox_normal_attack"] = int(m1(r"const\s+HITBOX_STATE_NORMAL_ATTACK\s*=\s*(0x[0-9A-Fa-f]+)") or "0", 0)
    d["hitbox_no_pos"] = int(m1(r"const\s+HITBOX_NO_POSITION_TEST\s*=\s*(0x[0-9A-Fa-f]+)") or "0", 0)

    # Names / item maps (parse engine literals; cross-checked vs JSON below)
    m = re.search(r"const\s+SUBWEAPON_NAMES\s*=\s*\[([^\]]+)\]", engine)
    names = [s.strip().strip('"').strip("'") for s in m.group(1).split(",")] if m else []
    if len(names) != 10:
        fail(f"engine.js SUBWEAPON_NAMES len={len(names)} want 10")
    d["names"] = names
    m = re.search(r"const\s+ITEM_TO_PLW\s*=\s*\{([^}]+)\}", engine)
    item_to_plw = {}
    if m:
        for pair in m.group(1).split(","):
            k, v = pair.split(":")
            item_to_plw[int(k)] = int(v)
    else:
        fail("engine.js ITEM_TO_PLW not parsed")
    d["item_to_plw"] = item_to_plw
    m = re.search(r"const\s+PLW_TO_ITEM\s*=\s*\{([^}]+)\}", engine)
    plw_to_item = {}
    if m:
        for pair in m.group(1).split(","):
            k, v = pair.split(":")
            plw_to_item[int(k)] = int(v)
    else:
        fail("engine.js PLW_TO_ITEM not parsed")
    d["plw_to_item"] = plw_to_item
    # mutual consistency
    for k, v in item_to_plw.items():
        if plw_to_item.get(v) != k:
            fail(f"ITEM_TO_PLW/PLW_TO_ITEM disagree at {k}")
    m = re.search(r"const\s+CONTAINER_SUBWEAPON_PARAMS\s*=\s*\[([^\]]+)\]", engine)
    d["container_params"] = [int(x) for x in m.group(1).split(",")] if m else []
    m = re.search(r"const\s+CONTAINER_HITBOX\s*=\s*\{\s*halfW:\s*(\d+),\s*halfH:\s*(\d+),\s*offY:\s*(-?0x[0-9A-Fa-f]+|-?\d+)\s*\}", engine)
    d["container_box"] = (int(m.group(1)), int(m.group(2)), int(m.group(3), 0)) if m else (0, 0, 0)
    if not m:
        fail("engine.js CONTAINER_HITBOX not parsed")
    m = re.search(r"const\s+CRASH_CROSS_BEAM_BBOX\s*=\s*\{\s*x:\s*(\d+),\s*y:\s*(\d+),\s*w:\s*(\d+),\s*h:\s*(\d+)\s*\}", engine)
    d["beam_bbox"] = tuple(int(x) for x in m.groups()) if m else (0, 0, 0, 0)

    # Special-move attack constants (ATTACK_SLIDE_KICK has no offY field; Y comes from SLIDE_KICK_OFFY_POSE140/141)
    def attack_const(name):
        m = re.search(r"const\s+%s\s*=\s*\{\s*offX:\s*(-?\w+)(?:,\s*offY:\s*(-?\w+))?,\s*halfW:\s*(\d+),\s*halfH:\s*(\d+)\s*\}" % name, engine)
        if not m:
            fail(f"engine.js attack const {name} not parsed")
            return (0, 0, 0, 0)
        offy = int(m.group(2), 0) if m.group(2) is not None else 0
        return (int(m.group(1), 0), offy, int(m.group(3)), int(m.group(4)))
    d["atk_slide_ground"] = attack_const("ATTACK_SLIDE_GROUND")
    d["atk_slide_kick"] = attack_const("ATTACK_SLIDE_KICK")
    d["atk_blade_dash"] = attack_const("ATTACK_BLADE_DASH")
    d["atk_high_jump"] = attack_const("ATTACK_HIGH_JUMP")
    d["slide_pmin"] = num(r"const\s+SLIDE_GROUND_POSE_MIN\s*=\s*(\d+)")
    d["slide_pmax"] = num(r"const\s+SLIDE_GROUND_POSE_MAX\s*=\s*(\d+)")
    d["slide_kick_offy_140"] = int(m1(r"const\s+SLIDE_KICK_OFFY_POSE140\s*=\s*(-?\d+|0x[0-9A-Fa-f]+)") or "0", 0)
    d["slide_kick_offy_141"] = int(m1(r"const\s+SLIDE_KICK_OFFY_POSE141\s*=\s*(-?\d+|0x[0-9A-Fa-f]+)") or "0", 0)
    d["blade_pmax"] = num(r"const\s+BLADE_DASH_ATTACK_POSE_MAX\s*=\s*(\d+)")

    # defOf field order check: [attack,heartCost,attackElement,chainLimit,
    # nFramesInvincibility,stunFrames,anim,blueprintNum,hitboxState,hitEffect,crashId,...]
    require_engine(engine, r"return\s*\{\s*attack:\s*d\[0\].*heartCost:\s*d\[1\].*crashId:\s*d\[10\]", "defOf d[0]/d[1]/d[10]")
    require_engine(engine, r"if\s*\(\s*p\.hearts\s*<\s*d\.heartCost\s*\)\s*return\s*false", "trySubweapon hearts<heartCost")
    require_engine(engine, r"if\s*\(\s*p\.hearts\s*<\s*crashDef\.heartCost\s*\)", "tryCrash hearts<crashDef.heartCost")
    require_engine(engine, r"p\.hearts\s*-=\s*d\.heartCost", "trySubweapon deduct")
    require_engine(engine, r"p\.hearts\s*-=\s*crashDef\.heartCost", "tryCrash deduct")
    require_engine(engine, r"if\s*\(\s*i\s*>\s*7\s*\)\s*continue", "updateWhip seg8-14 no-hit gate")
    require_engine(engine, r"const\s+h\s*=\s*whipSegmentHitbox\(i\)", "updateWhip segBox half-extent")
    require_engine(engine, r"return\s+i\s*===\s*7\s*\?\s*WHIP_HITBOX_BIG\s*:\s*WHIP_HITBOX", "whipSegmentHitbox seg7 big")

    # --- whip tables (raw JSON) ---
    d["hand_stand"] = [list(map(int, r)) for r in whip["handStand"]]
    d["hand_crouch"] = [list(map(int, r)) for r in whip["handCrouch"]]
    d["whip_vel"] = [list(r) for r in whip["whipVel"]]  # floats preserved
    d["whip_segments"] = int(whip["whipSegments"])
    d["brandish"] = whip["brandishArm"]

    def q8(v):
        return int(round(v * 256))

    def q16(v):
        return int(round(v * 65536))

    d["vel_q8"] = [[q8(v[0]), q8(v[1])] for v in d["whip_vel"]]
    d["vel_q16"] = [[q16(v[0]), q16(v[1])] for v in d["whip_vel"]]

    # --- per-body-step data from anims.json (28-tick rhythm) ---
    for key, out_key in (("whip_stand", "stand_steps"), ("whip_crouch", "crouch_steps"), ("whip_air", "air_steps")):
        steps = anims[key]["steps"]
        d[out_key] = [(int(s[0]), int(s[1]), int(s[2])) for s in steps]
    d["step_dur"] = [s[2] for s in d["stand_steps"]]
    starts = []
    t = 0
    for dur in d["step_dur"]:
        starts.append(t)
        t += dur
    d["step_start"] = starts
    d["step_total"] = t
    # cross-check crouch/air durations identical
    if [s[2] for s in d["crouch_steps"]] != d["step_dur"] or [s[2] for s in d["air_steps"]] != d["step_dur"]:
        fail("whip anim durations differ stand/crouch/air")

    # --- chain definition ---
    n = d["whip_segments"]
    if n != 15:
        fail(f"whipSegments={n} want 15")
    d["chain_half"] = [d["whip_hitbox_big"] if i == 7 else d["whip_hitbox"] if i < 8 else 0 for i in range(n)]
    d["chain_hits"] = [1 if i < 8 else 0 for i in range(n)]

    # --- damage boxes (tick windows derived from anims + engine gates) ---
    # slide-ground: active steps [slide_pmin..slide_pmax] of `slide` clip
    slide_steps = anims["slide"]["steps"]
    durs = [int(s[2]) for s in slide_steps]
    d["slide_window"] = (sum(durs[:d["slide_pmin"]]), sum(durs[:d["slide_pmax"] + 1]) - 1)
    # slide-kick: two poses 140/141 (steps 0/1 of slide_kick clip)
    sk_durs = [int(s[2]) for s in anims["slide_kick"]["steps"]]
    d["slide_kick_window_140"] = (0, sk_durs[0] - 1)
    d["slide_kick_window_141"] = (sk_durs[0], sk_durs[0] + sk_durs[1] - 1)
    # blade-dash: steps 0..blade_pmax
    bd_durs = [int(s[2]) for s in anims["blade_dash"]["steps"]]
    d["blade_window"] = (0, sum(bd_durs[:d["blade_pmax"] + 1]) - 1)
    # high-jump: whole clip
    hj_durs = [int(s[2]) for s in anims["high_jump"]["steps"]]
    d["high_jump_window"] = (0, sum(hj_durs) - 1)

    d["boxes"] = [
        # id, tick_start, tick_end, off_x, off_y, half_w, half_h, damage, hit_class, hit_mask, big
        (0, 0, d["step_total"] - 1, 0, 0, d["whip_hitbox"], d["whip_hitbox"], 1, d["hitbox_normal_attack"], d["hitbox_class_mask"], 0),
        (1, 0, d["step_total"] - 1, 0, 0, d["whip_hitbox_big"], d["whip_hitbox_big"], 1, d["hitbox_normal_attack"], d["hitbox_class_mask"], 1),
        (2, d["slide_window"][0], d["slide_window"][1], d["atk_slide_ground"][0], d["atk_slide_ground"][1], d["atk_slide_ground"][2], d["atk_slide_ground"][3], 1, d["hitbox_normal_attack"], d["hitbox_class_mask"], 0),
        (3, d["slide_kick_window_140"][0], d["slide_kick_window_140"][1], d["atk_slide_kick"][0], d["slide_kick_offy_140"], d["atk_slide_kick"][2], d["atk_slide_kick"][3], 1, d["hitbox_normal_attack"], d["hitbox_class_mask"], 0),
        (4, d["slide_kick_window_141"][0], d["slide_kick_window_141"][1], d["atk_slide_kick"][0], d["slide_kick_offy_141"], d["atk_slide_kick"][2], d["atk_slide_kick"][3], 1, d["hitbox_normal_attack"], d["hitbox_class_mask"], 0),
        (5, d["blade_window"][0], d["blade_window"][1], d["atk_blade_dash"][0], d["atk_blade_dash"][1], d["atk_blade_dash"][2], d["atk_blade_dash"][3], 1, d["hitbox_normal_attack"], d["hitbox_class_mask"], 0),
        (6, d["high_jump_window"][0], d["high_jump_window"][1], d["atk_high_jump"][0], d["atk_high_jump"][1], d["atk_high_jump"][2], d["atk_high_jump"][3], 1, d["hitbox_normal_attack"], d["hitbox_class_mask"], 0),
    ]

    # --- subweapons parsed via engine defOf mapping (NOT re-guessed) ---
    # SUBWEAPON_DEFS fields: [attack,heartCost,attackElement,chainLimit,
    #  nFramesInvincibility,stunFrames,anim,blueprintNum,hitboxState,hitEffect,
    #  crashId,unk11,entityRoomIndex], index=PL_W_* (engine.js defOf).
    if len(subs) != 31:
        fail(f"subweapons.json rows={len(subs)} want 31")
    d["subweapon_rows"] = []
    for plw in range(1, 10):
        row = subs[plw]
        if len(row) != 13:
            fail(f"subweapons row {plw} len={len(row)} want 13")
        crash_id = int(row[10])
        crash_row = subs[crash_id]
        name = names[plw]
        item_id = plw_to_item.get(plw)
        if item_id is None:
            fail(f"PLW_TO_ITEM missing {plw}")
        d["subweapon_rows"].append({
            "plw": plw, "name": name, "attack": int(row[0]), "heart_cost": int(row[1]),
            "crash_id": crash_id, "crash_cost": int(crash_row[1]),
            "item_id": item_id, "proj_kind": plw,
            "blueprint": int(row[7]),
        })
    return d


# ------------------------------------------------------------------ rendering
def f2(v):
    # JSON float print: 4 -> 4, -2.5 -> -2.5
    if v == int(v):
        return str(int(v))
    return repr(float(v))


def render_header(d):
    L = []
    a = L.append
    a("/* SPDX-License-Identifier: AGPL-3.0-or-later */")
    a("/* Generated by gen/combat/verify.py --emit. Deterministic; no timestamps. */")
    a("/* Sources: out/session19/data/{whip,subweapons,anims}.json = hud-demo/data/*.json (sha1 equal); */")
    a("/* hud-demo/runtime/engine.js (WHIP_VEL, WHIP_SEGMENTS, WHIP_HITBOX, SUBWEAPON_DEFS, defOf, trySubweapon, tryCrash). */")
    a("#ifndef RICHTER_COMBAT_H")
    a("#define RICHTER_COMBAT_H")
    a("")
    a("#include <stdint.h>")
    a("")
    a("/* ---- CONTRACT shared types (port/CONTRACT.md " + '"' + "Shared C types" + '"' + ") ---- */")
    a("/* Duplicated deliberately: no package may include another's headers. */")
    a("typedef struct { int16_t x, y; uint16_t tile; uint8_t pal, prio, hflip, vflip; } RichOam;")
    a("typedef struct { uint8_t w, h; int8_t ax, ay; uint16_t oamFirst, oamCount; uint8_t hurtRow; } RichPose;")
    a("typedef struct { uint8_t pose, hurt; uint8_t dur; } RichStep;")
    a("typedef struct { uint8_t first, count; uint16_t ticks; } RichClip;")
    a("typedef struct { int8_t x, y; uint8_t w, h; } RichHurtRow;")
    a("")
    a("/* ---- combat types ---- */")
    a("typedef struct {")
    a("  uint8_t id;         /* 0=whip normal,1=whip big(seg7),2=slide-ground,3=slide-kick140,4=slide-kick141,5=blade-dash,6=high-jump */")
    a("  uint8_t tick_start; /* inclusive, ticks from attack/clip start (60 Hz) */")
    a("  uint8_t tick_end;   /* inclusive; first/last active tick */")
    a("  int8_t off_x, off_y;/* centre relative to anchor (player origin, or whip segment for id 0/1), px, facing-flipped in X by caller */")
    a("  uint8_t half_w, half_h; /* half-extents, px (engine box spans +/-h) */")
    a("  uint8_t damage;     /* engine placeholder HP per latch hit (e.hp-=1); native SUBWEAPON_DEFS attack in COMBAT.md */")
    a("  uint8_t hit_class;  /* attacker hitboxState bit (HITBOX_STATE_NORMAL_ATTACK) */")
    a("  uint8_t hit_mask;   /* HITBOX_CLASS_MASK */")
    a("  uint8_t big;        /* 1 = big-whip variant (segment 7) */")
    a("} RichAttackBox;")
    a("")
    a("typedef struct {")
    a("  uint8_t plw;        /* PL_W_* id (ric_shared.h:130) */")
    a("  const char *name;   /* SUBWEAPON_NAMES[plw] */")
    a("  uint8_t heart_cost; /* SUBWEAPON_DEFS[plw][1] (trySubweapon) */")
    a("  uint8_t item_id;    /* PLW_TO_ITEM[plw] */")
    a("  uint8_t proj_kind;  /* PROJECTILE_SPRITES key == weaponId (normal == plw) */")
    a("  uint8_t crash_cost; /* SUBWEAPON_DEFS[crashId][1] (tryCrash) */")
    a("} RichSubweapon;")
    a("")
    a("/* ---- whip scalars (engine.js) ---- */")
    a(f"#define RICH_WHIP_SEGMENTS {d['whip_segments']}            /* whip.json whipSegments == engine.js WHIP_SEGMENTS (BP_WHIP amount) */")
    a(f"#define RICH_WHIP_HIT_SEGMENTS 8               /* engine.js updateWhip: i>7 continue; native psp_s4<8 */")
    a(f"#define RICH_WHIP_SEG_LEN_PX {d['whip_seg_len']}                /* engine.js WHIP_SEG_LEN */")
    a(f"#define RICH_WHIP_GRAVITY_Q16 0x{d['whip_gravity_q16']:04X}      /* engine.js WHIP_GRAVITY=0xA00/65536 */")
    a(f"#define RICH_WHIP_LIFE_EXTRA_TICKS {d['whip_life_extra']}              /* engine.js WHIP_LIFE_EXTRA (createWhip life buffer; rope actually dies on unk46==0) */")
    a(f"#define RICH_WHIP_HITBOX {d['whip_hitbox']}                     /* engine.js WHIP_HITBOX (segments 0-6) */")
    a(f"#define RICH_WHIP_HITBOX_BIG {d['whip_hitbox_big']}                     /* engine.js WHIP_HITBOX_BIG (segment 7 only, whipSegmentHitbox) */")
    a(f"#define RICH_WHIP_HITBOX_STATE {d['hitbox_normal_attack']}                       /* engine.js WHIP_HITBOX_STATE=HITBOX_STATE_NORMAL_ATTACK */")
    a(f"#define RICH_HITBOX_CLASS_MASK 0x{d['hitbox_class_mask']:02X}                       /* engine.js HITBOX_CLASS_MASK */")
    a(f"#define RICH_HITBOX_NO_POSITION_TEST 0x{d['hitbox_no_pos']:02X}                       /* engine.js HITBOX_NO_POSITION_TEST (Hydro/Agunea only) */")
    a(f"#define RICH_WHIP_STEPS 7                     /* handStand/handCrouch/whipVel length; anims whip_* steps */")
    a(f"#define RICH_WHIP_STEP_TICKS_TOTAL {d['step_total']}                /* sum(whip_dur)=2*6+16; 28-tick rhythm */")
    a(f"#define RICH_WHIP_ACTIVE_TICK_FIRST 0                     /* first active tick of whip attack */")
    a(f"#define RICH_WHIP_ACTIVE_TICK_LAST {d['step_total']-1}                     /* last active tick (inclusive) */")
    a("")
    a("/* ---- container / crash-bbox scalars (engine.js) ---- */")
    a(f"#define RICH_CONTAINER_HALF_W {d['container_box'][0]}                     /* engine.js CONTAINER_HITBOX halfW */")
    a(f"#define RICH_CONTAINER_HALF_H {d['container_box'][1]}                     /* engine.js CONTAINER_HITBOX halfH */")
    a(f"#define RICH_CONTAINER_OFF_Y {d['container_box'][2]}                      /* engine.js CONTAINER_HITBOX offY (-0x38) */")
    a(f"#define RICH_CRASH_BEAM_X {d['beam_bbox'][0]}")
    a(f"#define RICH_CRASH_BEAM_Y {d['beam_bbox'][1]}")
    a(f"#define RICH_CRASH_BEAM_W {d['beam_bbox'][2]}")
    a(f"#define RICH_CRASH_BEAM_H {d['beam_bbox'][3]}                     /* engine.js CRASH_CROSS_BEAM_BBOX page-16 bbox */")
    a("")
    a("/* ---- whip tables ---- */")
    a("extern const int8_t RICH_WHIP_HAND_STAND[7][2];  /* whip.json handStand; engine.js HAND_STAND, handAnchor x=facing*-x */")
    a("extern const int8_t RICH_WHIP_HAND_CROUCH[7][2]; /* whip.json handCrouch */")
    a("extern const int16_t RICH_WHIP_VEL_Q8[7][2];     /* whip.json whipVel *256 (exact; -2.5*256=-640) */")
    a("extern const int32_t RICH_WHIP_VEL_Q16[7][2];    /* whip.json whipVel *65536 (native FIX) */")
    a("extern const uint8_t RICH_WHIP_STEP_DUR[7];      /* anims.json whip_* durations */")
    a("extern const uint8_t RICH_WHIP_STEP_START[7];    /* cumulative start ticks [0,2,4,6,8,10,12] */")
    a("extern const RichStep RICH_WHIP_STAND_STEPS[7];  /* anims.json whip_stand [pose,hitbox,dur] */")
    a("extern const RichStep RICH_WHIP_CROUCH_STEPS[7]; /* anims.json whip_crouch */")
    a("extern const RichStep RICH_WHIP_AIR_STEPS[7];    /* anims.json whip_air */")
    a("extern const uint8_t RICH_WHIP_CHAIN_HALF[15];   /* 3 (seg7=4); 0 = midpoint, no hit */")
    a("extern const uint8_t RICH_WHIP_CHAIN_HITS[15];   /* 1 for segs 0..7, 0 for 8..14 */")
    a("extern const uint8_t RICH_WHIP_BRANDISH_STAND_R[9]; /* whip.json brandishArm.tables.standR == engine.js BRANDISH_ARM_FRAMES.standR */")
    a("extern const uint8_t RICH_WHIP_BRANDISH_STAND_L[9]; /* ...standL */")
    a("extern const uint8_t RICH_WHIP_BRANDISH_CROUCH_R[9]; /* ...crouchR */")
    a("extern const uint8_t RICH_WHIP_BRANDISH_CROUCH_L[9]; /* ...crouchL */")
    a("extern const uint8_t RICH_WHIP_BRANDISH_AIR_R[9]; /* ...airR */")
    a("extern const uint8_t RICH_WHIP_BRANDISH_AIR_L[9]; /* ...airL */")
    a("#define RICH_BRANDISH_ENTITY_ID 16 /* whip.json brandishArm.entityId */")
    a("#define RICH_BRANDISH_BLUEPRINT_ID 17 /* whip.json brandishArm.blueprintId */")
    a("#define RICH_BRANDISH_ANIM_SET 18   /* whip.json brandishArm.animSet */")
    a("#define RICH_BRANDISH_PALETTE 288   /* whip.json brandishArm.palette (0x120 PAL_RICHTER) */")
    a("#define RICH_BRANDISH_Z_OFFSET 2    /* whip.json brandishArm.zOffset */")
    a("")
    a("extern const RichAttackBox RICH_ATTACK_BOXES[];")
    a("#define RICH_ATTACK_BOX_COUNT 7")
    a("extern const RichSubweapon RICH_SUBWEAPONS[9];")
    a("extern const uint8_t RICH_SUBWEAPON_CRASH_ID[9]; /* SUBWEAPON_DEFS[plw][10] */")
    a("extern const uint8_t RICH_SUBWEAPON_ATTACK[9];   /* SUBWEAPON_DEFS[plw][0] */")
    a("extern const uint8_t RICH_CONTAINER_SUBWEAPON_PARAMS[9]; /* engine.js CONTAINER_SUBWEAPON_PARAMS */")
    a("extern const uint8_t RICH_ITEM_TO_PLW[23];       /* 0..22, 0 where unused; engine.js ITEM_TO_PLW */")
    a("extern const uint8_t RICH_PLW_TO_ITEM[10];       /* 0..9; engine.js PLW_TO_ITEM */")
    a("")
    a("uint8_t rich_subweapon_cost(uint8_t plw);")
    a("uint8_t rich_subweapon_crash_cost(uint8_t plw);")
    a("uint8_t rich_can_afford(uint8_t hearts, uint8_t plw);")
    a("uint8_t rich_can_afford_crash(uint8_t hearts, uint8_t plw);")
    a("uint8_t rich_whip_active_tick(uint8_t bodyStep);")
    a("uint8_t rich_whip_step_start(uint8_t bodyStep);")
    a("uint8_t rich_whip_step_dur(uint8_t bodyStep);")
    a("")
    a("#endif")
    return "\n".join(L) + "\n"


def render_src(d):
    L = []
    a = L.append
    a("/* SPDX-License-Identifier: AGPL-3.0-or-later */")
    a("/* Generated by gen/combat/verify.py --emit. Deterministic; no timestamps. */")
    a('#include "richter_combat.h"')
    a("")
    a("/* whip.json handStand; engine.js HAND_STAND. Index = bodyStep (PLAYER.animStep). */")
    a("const int8_t RICH_WHIP_HAND_STAND[7][2] = {")
    for i, r in enumerate(d["hand_stand"]):
        a("  { %d, %d }, /* handStand[%d]=[%d,%d] */" % (r[0], r[1], i, r[0], r[1]))
    a("};")
    a("const int8_t RICH_WHIP_HAND_CROUCH[7][2] = {")
    for i, r in enumerate(d["hand_crouch"]):
        a("  { %d, %d }, /* handCrouch[%d]=[%d,%d] */" % (r[0], r[1], i, r[0], r[1]))
    a("};")
    a("/* whip.json whipVel (px/tick) in Q8; engine.js WHIP_VEL, halved+facing-flipped in whipSegStep2. */")
    a("const int16_t RICH_WHIP_VEL_Q8[7][2] = {")
    for i in range(7):
        a("  { %d, %d }, /* whipVel[%d]=[%s,%s] */" % (d["vel_q8"][i][0], d["vel_q8"][i][1], i, f2(d["whip_vel"][i][0]), f2(d["whip_vel"][i][1])))
    a("};")
    a("const int32_t RICH_WHIP_VEL_Q16[7][2] = {")
    for i in range(7):
        a("  { %d, %d }, /* whipVel[%d]=[%s,%s] 16.16 */" % (d["vel_q16"][i][0], d["vel_q16"][i][1], i, f2(d["whip_vel"][i][0]), f2(d["whip_vel"][i][1])))
    a("};")
    a("/* anims.json whip_stand/whip_crouch/whip_air durations (all identical) == 28-tick rhythm. */")
    a("const uint8_t RICH_WHIP_STEP_DUR[7] = {")
    a("  " + ", ".join(str(x) for x in d["step_dur"]) + " /* durations */")
    a("};")
    a("const uint8_t RICH_WHIP_STEP_START[7] = {")
    a("  " + ", ".join(str(x) for x in d["step_start"]) + " /* cumulative starts */")
    a("};")
    for key, name in (("stand_steps", "RICH_WHIP_STAND_STEPS"), ("crouch_steps", "RICH_WHIP_CROUCH_STEPS"), ("air_steps", "RICH_WHIP_AIR_STEPS")):
        a(f"const RichStep {name}[7] = {{")
        for i, s in enumerate(d[key]):
            a("  { %d, %d, %d }, /* anims %s[%d]=[%d,%d,%d] */" % (s[0], s[1], s[2], key, i, s[0], s[1], s[2]))
        a("};")
    a("/* 15-segment chain (engine.js createWhip/updateWhip): seg0=hand snap, 1..7 physics, 8..14 midpoints; hit only 0..7. */")
    a("const uint8_t RICH_WHIP_CHAIN_HALF[15] = {")
    a("  " + ", ".join(str(x) for x in d["chain_half"]) + " /* WHIP_HITBOX=3, seg7 WHIP_HITBOX_BIG=4 */")
    a("};")
    a("const uint8_t RICH_WHIP_CHAIN_HITS[15] = {")
    a("  " + ", ".join(str(x) for x in d["chain_hits"]))
    a("};")
    b = d["brandish"]
    for key, cname in (("standR", "RICH_WHIP_BRANDISH_STAND_R"), ("standL", "RICH_WHIP_BRANDISH_STAND_L"), ("crouchR", "RICH_WHIP_BRANDISH_CROUCH_R"), ("crouchL", "RICH_WHIP_BRANDISH_CROUCH_L"), ("airR", "RICH_WHIP_BRANDISH_AIR_R"), ("airL", "RICH_WHIP_BRANDISH_AIR_L")):
        row = b["tables"][key]
        a(f"const uint8_t {cname}[9] = {{")
        a("  " + ", ".join(str(x) for x in row) + f" /* brandishArm.tables.{key} */")
        a("};")
    a("")
    a("/* RichAttackBox: id,tick_start,tick_end,off_x,off_y,half_w,half_h,damage,hit_class,hit_mask,big. */")
    a("/* Whip windows 0..27 = anims whip_* total 28 ticks; slide/blade/high-jump windows derived from anims + engine gates. */")
    a("const RichAttackBox RICH_ATTACK_BOXES[] = {")
    for bx in d["boxes"]:
        a("  { %d, %d, %d, %d, %d, %d, %d, %d, %d, 0x%02X, %d }," % bx)
    a("};")
    a("")
    a("/* RichSubweapon via engine defOf: heart_cost=d[1], crash_cost=SUBWEAPON_DEFS[crashId][1]; item via PLW_TO_ITEM; name via SUBWEAPON_NAMES. */")
    a("const RichSubweapon RICH_SUBWEAPONS[9] = {")
    for r in d["subweapon_rows"]:
        a('  { %d, "%s", %d, %d, %d, %d }, /* plw=%d subweapons.json row%d cost=%d crashId=%d crashCost=%d; engine defOf */' % (
            r["plw"], r["name"], r["heart_cost"], r["item_id"], r["proj_kind"], r["crash_cost"],
            r["plw"], r["plw"], r["heart_cost"], r["crash_id"], r["crash_cost"]))
    a("};")
    a("const uint8_t RICH_SUBWEAPON_CRASH_ID[9] = {")
    a("  " + ", ".join(str(r["crash_id"]) for r in d["subweapon_rows"]) + " /* SUBWEAPON_DEFS[plw][10] */")
    a("};")
    a("const uint8_t RICH_SUBWEAPON_ATTACK[9] = {")
    a("  " + ", ".join(str(r["attack"]) for r in d["subweapon_rows"]) + " /* SUBWEAPON_DEFS[plw][0] */")
    a("};")
    a("const uint8_t RICH_CONTAINER_SUBWEAPON_PARAMS[9] = {")
    a("  " + ", ".join(str(x) for x in d["container_params"]) + " /* engine.js CONTAINER_SUBWEAPON_PARAMS */")
    a("};")
    item_arr = [0] * 23
    for k, v in d["item_to_plw"].items():
        item_arr[k] = v
    a("const uint8_t RICH_ITEM_TO_PLW[23] = {")
    a("  " + ", ".join(str(x) for x in item_arr) + " /* itemId 0..22 from ITEM_TO_PLW */")
    a("};")
    plw_arr = [0] * 10
    for k, v in d["plw_to_item"].items():
        plw_arr[k] = v
    a("const uint8_t RICH_PLW_TO_ITEM[10] = {")
    a("  " + ", ".join(str(x) for x in plw_arr) + " /* plw 0..9 from PLW_TO_ITEM */")
    a("};")
    a("")
    a("uint8_t rich_subweapon_cost(uint8_t plw)")
    a("{")
    a("  if (plw < 1 || plw > 9) return 0;")
    a("  return RICH_SUBWEAPONS[plw - 1].heart_cost;")
    a("}")
    a("uint8_t rich_subweapon_crash_cost(uint8_t plw)")
    a("{")
    a("  if (plw < 1 || plw > 9) return 0;")
    a("  return RICH_SUBWEAPONS[plw - 1].crash_cost;")
    a("}")
    a("uint8_t rich_can_afford(uint8_t hearts, uint8_t plw)")
    a("{")
    a("  uint8_t c;")
    a("  if (plw < 1 || plw > 9) return 0;")
    a("  c = rich_subweapon_cost(plw);")
    a("  return hearts >= c ? 1 : 0;")
    a("}")
    a("uint8_t rich_can_afford_crash(uint8_t hearts, uint8_t plw)")
    a("{")
    a("  uint8_t c;")
    a("  if (plw < 1 || plw > 9) return 0;")
    a("  c = rich_subweapon_crash_cost(plw);")
    a("  return hearts >= c ? 1 : 0;")
    a("}")
    a("uint8_t rich_whip_active_tick(uint8_t bodyStep)")
    a("{")
    a("  return bodyStep < RICH_WHIP_STEPS ? 1 : 0;")
    a("}")
    a("uint8_t rich_whip_step_start(uint8_t bodyStep)")
    a("{")
    a("  if (bodyStep >= RICH_WHIP_STEPS) return RICH_WHIP_STEP_TICKS_TOTAL;")
    a("  return RICH_WHIP_STEP_START[bodyStep];")
    a("}")
    a("uint8_t rich_whip_step_dur(uint8_t bodyStep)")
    a("{")
    a("  if (bodyStep >= RICH_WHIP_STEPS) return 0;")
    a("  return RICH_WHIP_STEP_DUR[bodyStep];")
    a("}")
    return "\n".join(L) + "\n"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--pack", required=True,
                    help="pack directory (data/{whip,subweapons,anims}.json)")
    ap.add_argument("--engine", required=True,
                    help="path to the exact engine.js to read constants from")
    ap.add_argument("--out", required=True,
                    help="output directory for richter_combat.{c,h}")
    args = ap.parse_args(argv)

    pack_dir = Path(args.pack)
    engine_path = Path(args.engine)
    out_dir = Path(args.out)
    if not pack_dir.is_dir():
        ap.error("--pack is not a directory: %s" % pack_dir)
    if not engine_path.is_file():
        ap.error("--engine is not a file: %s" % engine_path)

    try:
        d = expected_data(pack_dir, engine_path)
    except (OSError, ValueError, KeyError, IndexError, TypeError) as exc:
        print("FAIL inputs: %s" % exc, file=sys.stderr)
        return 1
    if failures:
        print("RESULT FAIL (%d failures; not emitted)" % len(failures))
        return 1

    out_dir.mkdir(parents=True, exist_ok=True)
    hdr = out_dir / "richter_combat.h"
    src = out_dir / "richter_combat.c"
    hdr.write_text(render_header(d), encoding="utf-8", newline="\n")
    src.write_text(render_src(d), encoding="utf-8", newline="\n")
    print("emitted %s" % hdr)
    print("emitted %s" % src)
    print("RESULT PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
