#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generate the Richter `anim` package from a pack directory.

Writes (deterministic, LF, ASCII) to --out:
    richter_anim.h    shared types + constants + API
    richter_anim.c    steps/clips/meta/names/hurt tables + driver
    anim_expected.h   independent expected-walk fixture for test_anim.c
    feet.json         per-used-pose draw anchor + atlas-bbox delta

Inputs are read-only: <pack>/data/{anims,hitboxes,spriteframes}.json,
<pack>/pack.json and <pack>/assets/poses/pose_%03d_bodyonly.png.

The generated .c is emitted unwrapped; the packaging pipeline adds the
RICHTER_PORT wrapper around it.

Usage:
    python build_anim.py --pack <pack_dir> --out <out_dir>
"""

from __future__ import annotations

import argparse
import json
import struct
import zlib
from pathlib import Path

# --- target numbers (frozen input; validated loudly) ---------------------
N_CLIPS = 34
N_STEPS = 261
N_TICKS = 2744
N_POSES_USED = 104
N_HURT = 18
CANVAS_W = 80
CANVAS_H = 80
POSE_ORIGIN = (32, 40)   # pack.json anchors.poseOrigin
HITBOX_SCALE = 1         # pack.json anchors.hitboxScale


def fail(msg: str) -> None:
    raise SystemExit("build_anim: " + msg)


def load_inputs(pack_dir):
    pack_dir = Path(pack_dir)
    try:
        anims = json.loads((pack_dir / "data" / "anims.json").read_text(encoding="utf-8"))
        hitboxes = json.loads((pack_dir / "data" / "hitboxes.json").read_text(encoding="utf-8"))
        spriteframes = json.loads((pack_dir / "data" / "spriteframes.json").read_text(encoding="utf-8"))
        pack = json.loads((pack_dir / "pack.json").read_text(encoding="utf-8"))
    except FileNotFoundError as exc:
        fail("missing input: %s" % exc)
    except json.JSONDecodeError as exc:
        fail("invalid JSON in pack: %s" % exc)

    if pack.get("anchors", {}).get("poseOrigin") != {"x": POSE_ORIGIN[0], "y": POSE_ORIGIN[1]}:
        fail("pack.json poseOrigin changed: %r" % (pack.get("anchors", {}).get("poseOrigin"),))
    if pack.get("anchors", {}).get("hitboxScale") != HITBOX_SCALE:
        fail("pack.json hitboxScale changed: %r" % (pack.get("anchors", {}).get("hitboxScale"),))
    if len(hitboxes) != N_HURT:
        fail("hitboxes.json has %d rows, expected %d" % (len(hitboxes), N_HURT))

    clips = []
    steps = []
    for name, obj in anims.items():
        mode = obj.get("mode")
        if mode not in ("loop", "end"):
            fail("clip %s has mode %r" % (name, mode))
        raw_steps = obj.get("steps") or []
        if not raw_steps:
            fail("clip %s has no steps" % name)
        first = len(steps)
        total = 0
        for step in raw_steps:
            if len(step) != 3:
                fail("clip %s step is not [pose,hurt,dur]: %r" % (name, step))
            pose, hurt, dur = (int(v) for v in step)
            if not (1 <= pose <= 212):
                fail("clip %s pose %d outside 1..212" % (name, pose))
            if not (0 <= hurt < N_HURT):
                fail("clip %s hurt row %d outside 0..17" % (name, hurt))
            if not (1 <= dur <= 255):
                fail("clip %s duration %d outside 1..255" % (name, dur))
            steps.append((pose, hurt, dur))
            total += dur
        mode_num = 1 if mode == "loop" else 0
        loop_start = int(obj.get("loopStart", 0))
        if mode_num == 1 and not (0 <= loop_start < len(raw_steps)):
            fail("clip %s loopStart %d outside 0..%d" % (name, loop_start, len(raw_steps) - 1))
        if mode_num == 0 and "loopStart" in obj:
            fail("end-mode clip %s unexpectedly has loopStart" % name)
        clips.append({
            "name": name,
            "symbol": str(obj.get("symbol", "")),
            "first": first,
            "count": len(raw_steps),
            "ticks": total,
            "mode": mode_num,
            "loopStart": loop_start,
        })

    if len(clips) != N_CLIPS:
        fail("%d clips, expected %d" % (len(clips), N_CLIPS))
    if len(steps) != N_STEPS:
        fail("%d steps, expected %d" % (len(steps), N_STEPS))
    tick_sum = sum(c["ticks"] for c in clips)
    if tick_sum != N_TICKS:
        fail("%d ticks, expected %d" % (tick_sum, N_TICKS))
    used = sorted({s[0] for s in steps})
    if len(used) != N_POSES_USED:
        fail("%d distinct poses, expected %d" % (len(used), N_POSES_USED))

    frames = spriteframes.get("frames", {})
    for pose in used:
        if str(pose) not in frames:
            fail("spriteframes.json has no frame for pose %d" % pose)

    return anims, hitboxes, frames, clips, steps, used


def s8(v: int) -> int:
    """engine.js:453 -- raw hitbox bytes are signed 8-bit."""
    v = int(v) & 0xFF
    return v - 256 if v > 127 else v


def png_alpha_bbox(path: Path):
    """Decode an 8-bit RGBA non-interlaced PNG and return an inclusive alpha bbox.

    Standard library only (zlib + struct), so a clean checkout needs no Pillow.
    Returns (x0, y0, x1, y1) with x1/y1 inclusive, matching the atlas package's
    `bbox_of` (gen/atlas/build_atlas.py:216-218).
    """
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        fail("%s: not a PNG" % path)
    pos = 8
    idat = bytearray()
    w = h = bd = ct = inter = -1
    while pos + 12 <= len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            w, h, bd, ct, _comp, _filt, inter = struct.unpack(">IIBBBBB", chunk)
        elif ctype == b"IDAT":
            idat += chunk
        elif ctype == b"IEND":
            break
    if (bd, ct, inter) != (8, 6, 0):
        fail("%s: expected 8-bit RGBA non-interlaced, got bd=%d ct=%d inter=%d"
             % (path, bd, ct, inter))
    raw = zlib.decompress(bytes(idat))
    stride = w * 4
    need = h * (stride + 1)
    if len(raw) != need:
        fail("%s: decompressed %d bytes, expected %d" % (path, len(raw), need))

    prev = bytearray(stride)
    minx, miny, maxx, maxy = w, h, -1, -1
    k = 0
    for y in range(h):
        f = raw[k]
        k += 1
        line = bytearray(raw[k:k + stride])
        k += stride
        if f == 1:
            for x in range(4, stride):
                line[x] = (line[x] + line[x - 4]) & 255
        elif f == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 255
        elif f == 3:
            for x in range(stride):
                a = line[x - 4] if x >= 4 else 0
                line[x] = (line[x] + ((a + prev[x]) >> 1)) & 255
        elif f == 4:
            for x in range(stride):
                a = line[x - 4] if x >= 4 else 0
                b = prev[x]
                c = prev[x - 4] if x >= 4 else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        elif f != 0:
            fail("%s: bad PNG filter %d on row %d" % (path, f, y))
        for x in range(w):
            alpha = line[x * 4 + 3]
            if alpha not in (0, 255):
                fail("%s: partial alpha %d at (%d,%d)" % (path, alpha, x, y))
            if alpha:
                if x < minx:
                    minx = x
                if x > maxx:
                    maxx = x
                if y < miny:
                    miny = y
                if y > maxy:
                    maxy = y
        prev = line
    if maxx < 0:
        fail("%s: pose has no opaque pixels" % path)
    return minx, miny, maxx, maxy


def build_feet(clips, steps, frames, used, poses_dir):
    """Per-used-pose 80x80 draw anchor and the delta from the atlas bbox anchor.

    engine.js:7563 blits the whole 80x80 pose PNG at
        (player.x - POSE_ORIGIN.x, player.y - POSE_ORIGIN.y)
    so the canvas pixel that sits on the player is always (32,40).
    player-draw.js:62-64 places a native frame at (player.x + pivotX,
    player.y + pivotY); the atlas bakes that frame at canvas
    (32 + pivotX, 40 + pivotY).  Every used pose's alpha bbox must lie inside
    that native-frame rectangle, which proves the canvas offset.

    The atlas bbox anchor is the inclusive alpha bbox bottom-centre
    ((x0 + x1)//2, y1), the same formula as out/atlas rich_poses[].ax/ay.
    delta = drawAnchor - atlasAnchor, i.e. add delta to the atlas ax/ay to
    recover the engine's (32,40) placement.
    """
    poses = []
    for pose in used:
        frame = frames[str(pose)]
        w, h = int(frame["w"]), int(frame["h"])
        pivot_x, pivot_y = int(frame["xPivot"]), int(frame["yPivot"])
        frame_left = POSE_ORIGIN[0] + pivot_x
        frame_top = POSE_ORIGIN[1] + pivot_y
        path = poses_dir / ("pose_%03d_bodyonly.png" % pose)
        x0, y0, x1, y1 = png_alpha_bbox(path)
        if not (frame_left <= x0 and x1 <= frame_left + w - 1
                and frame_top <= y0 and y1 <= frame_top + h - 1):
            fail("pose %d bbox %r is outside native frame rect %r"
                 % (pose, (x0, y0, x1, y1),
                    (frame_left, frame_top, w, h)))
        ax = (x0 + x1) // 2
        ay = y1
        poses.append({
            "pose": pose,
            "atlasIndex": pose - 1,
            "drawAnchor": [POSE_ORIGIN[0], POSE_ORIGIN[1]],
            "bbox": [x0, y0, x1, y1],
            "atlasAnchor": [ax, ay],
            "delta": [POSE_ORIGIN[0] - ax, POSE_ORIGIN[1] - ay],
            "nativeFrame": [frame_left, frame_top, w, h],
        })
    return {
        "schema": "richter-port/1",
        "package": "anim",
        "canvas": [CANVAS_W, CANVAS_H],
        "drawAnchor": [POSE_ORIGIN[0], POSE_ORIGIN[1]],
        "drawAnchorRule": "canvas pixel (32,40) is the player position; right-facing draws at (player.x-32, player.y-40), left-facing mirrors about that pixel (engine.js:7561-7563)",
        "derivation": "player-draw.js:62-64 places the native frame at (player.x + pivotX, player.y + pivotY); the atlas bakes that frame at canvas (32 + pivotX, 40 + pivotY), so the player lands on canvas (32,40) for every pose",
        "bboxAnchorRule": "inclusive alpha bbox bottom-centre: [(bbox.x0 + bbox.x1) // 2, bbox.y1]",
        "nativeFrameRule": "right-facing native frame rect in the 80x80 canvas: [32+pivotX, 40+pivotY, w, h] (player-draw.js:62-64); left-facing mirrors about the (32,40) anchor",
        "deltaRule": "delta = drawAnchor - atlasAnchor; engineAnchor = atlasAnchor + delta = (32,40)",
        "justification": (
            "engine.js:7563 pins the 80x80 canvas at POSE_ORIGIN for every pose, "
            "while the atlas bbox feet anchor rises with tucked/airborne silhouettes; "
            "the per-pose delta restores the fixed engine placement."
        ),
        "count": len(poses),
        "poses": poses,
    }


# --- C emission ----------------------------------------------------------
def mode_name(mode: int) -> str:
    return "RICH_ANIM_LOOP" if mode else "RICH_ANIM_END"


def mode_text(mode: int) -> str:
    return "loop" if mode else "end"


def render_header() -> str:
    return """/* Generated by gen/anim/build_anim.py -- do not edit.
 * Richter clip-step driver for the native SMW port. Contract: port/CONTRACT.md
 *
 * Source: out/session19/data/anims.json (%d clips / %d steps / %d ticks),
 *         out/session19/data/hitboxes.json (%d rows),
 *         out/session19/pack.json anchors (poseOrigin 32,40; hitboxScale 1).
 * Clip ids are anims.json file order. Mode 0 = end, 1 = loop.
 *
 * The engine pins canvas pixel (32,40) to the player position
 * (engine.js:7561-7563; mirrored for facing<0); hurtboxes use the player
 * position directly, not that canvas's bbox anchor (engine.js:455-463, 2047).
 */
#ifndef RICHTER_ANIM_H
#define RICHTER_ANIM_H

#include <stdint.h>

#define RICH_ANIM_CLIP_COUNT %d
#define RICH_ANIM_STEP_COUNT %d
#define RICH_ANIM_TOTAL_TICKS %du
#define RICH_ANIM_HURT_COUNT %d
#define RICH_ANIM_POSE_COUNT 212
#define RICH_ANIM_USED_POSE_COUNT %d
#define RICH_ANIM_HITBOX_SCALE %d

#ifndef RICH_ANIM_TYPES_DEFINED
#define RICH_ANIM_TYPES_DEFINED
typedef struct { uint8_t pose, hurt; uint8_t dur; } RichStep;
typedef struct { uint8_t first, count; uint16_t ticks; } RichClip;
typedef struct { int8_t x, y; uint8_t w, h; } RichHurtRow;
#endif

typedef enum RichAnimMode {
    RICH_ANIM_END = 0,
    RICH_ANIM_LOOP = 1
} RichAnimMode;

/* RichClip's contract layout has no mode/loopStart, so they live here. */
typedef struct { uint8_t mode; uint8_t loopStart; } RichClipMeta;

/* Clip-name/symbol table. `clip` is the index into rich_clips[]. */
typedef struct { const char *name; const char *symbol; uint8_t clip; } RichClipName;

/* Same shape as engine.js hurtboxFor(): centre + half-extents, world px. */
typedef struct { int32_t cx, cy; int16_t halfW, halfH; } RichHurtBox;

typedef struct {
    uint8_t clip;
    uint8_t step;
    uint8_t ended;   /* end-mode completion already signalled */
    uint16_t time;   /* ticks spent in the current step, 0..dur-1 */
} RichAnim;

extern const RichStep rich_steps[RICH_ANIM_STEP_COUNT];
extern const RichClip rich_clips[RICH_ANIM_CLIP_COUNT];
extern const RichClipMeta rich_clip_meta[RICH_ANIM_CLIP_COUNT];
extern const RichClipName rich_clip_names[RICH_ANIM_CLIP_COUNT];
extern const RichHurtRow rich_hurt[RICH_ANIM_HURT_COUNT];

/* setAnim (engine.js:2037-2042). Invalid clip clamps to 0. */
void rich_anim_start(RichAnim *a, uint8_t clip);
/* advanceAnim (engine.js:2078-2095) plus an end latch.
 * Returns 1 on a loop wrap or the first end-clip completion, else 0. */
int rich_anim_tick(RichAnim *a);
/* curStep/poseOf/hitboxOf (engine.js:2044-2046). */
uint8_t rich_anim_pose(const RichAnim *a);
uint8_t rich_anim_hurt(const RichAnim *a);
/* animTotalTicks (engine.js:493-495). Invalid clip clamps to 0. */
uint16_t rich_anim_ticks(uint8_t clip);

/* hurtboxFor (engine.js:455-463). `row` is clamped to row 0 when >= 18.
 * x/y are the player position, NOT the pose canvas bbox anchor. */
RichHurtBox rich_hurt_place(uint8_t row, int32_t x, int32_t y, int8_t facing);

#endif /* RICHTER_ANIM_H */
""" % (N_CLIPS, N_STEPS, N_TICKS, N_HURT,
       N_CLIPS, N_STEPS, N_TICKS, N_HURT, N_POSES_USED, HITBOX_SCALE)


def render_steps(clips, steps) -> str:
    lines = ["const RichStep rich_steps[RICH_ANIM_STEP_COUNT] = {"]
    for ci, clip in enumerate(clips):
        lines.append("    /* %03d %s: %d steps, %d ticks, mode %s%s */"
                     % (ci, clip["name"], clip["count"], clip["ticks"],
                        mode_text(clip["mode"]),
                        ", loopStart %d" % clip["loopStart"] if clip["mode"] else ""))
        for i in range(clip["count"]):
            pose, hurt, dur = steps[clip["first"] + i]
            lines.append("    { %d, %d, %d }," % (pose, hurt, dur))
    lines.append("};")
    return "\n".join(lines)


def render_clips(clips) -> str:
    lines = ["const RichClip rich_clips[RICH_ANIM_CLIP_COUNT] = {",
             "    /* first, count, ticks */"]
    for ci, clip in enumerate(clips):
        lines.append("    { %d, %d, %d }, /* %03d %s */"
                     % (clip["first"], clip["count"], clip["ticks"], ci, clip["name"]))
    lines.append("};")
    return "\n".join(lines)


def render_meta(clips) -> str:
    lines = ["const RichClipMeta rich_clip_meta[RICH_ANIM_CLIP_COUNT] = {",
             "    /* mode, loopStart */"]
    for ci, clip in enumerate(clips):
        lines.append("    { %s, %d }, /* %03d %s */"
                     % (mode_name(clip["mode"]), clip["loopStart"], ci, clip["name"]))
    lines.append("};")
    return "\n".join(lines)


def render_names(clips) -> str:
    lines = ["const RichClipName rich_clip_names[RICH_ANIM_CLIP_COUNT] = {"]
    for ci, clip in enumerate(clips):
        lines.append('    { "%s", "%s", %d }, /* %03d */'
                     % (clip["name"], clip["symbol"], ci, ci))
    lines.append("};")
    return "\n".join(lines)


def render_hurt(hitboxes) -> str:
    lines = ["const RichHurtRow rich_hurt[RICH_ANIM_HURT_COUNT] = {",
             "    /* x, y, w, h. x/y are int8: raw bytes > 127 are emitted signed. */"]
    for r, raw in enumerate(hitboxes):
        x, y, w, h = (int(v) for v in raw)
        lines.append("    { %d, %d, %d, %d }, /* %d raw [%d, %d, %d, %d] */"
                     % (s8(x), s8(y), w & 0xFF, h & 0xFF, r, x, y, w, h))
    lines.append("};")
    return "\n".join(lines)


def render_source(clips, steps, hitboxes) -> str:
    return """/* Generated by gen/anim/build_anim.py -- do not edit.
 * Tables and tick-exact step driver for the Richter native port.
 * Contract: port/CONTRACT.md. Source of truth: out/session19/data/*.json.
 */
#include "richter_anim.h"

""" + render_steps(clips, steps) + "\n\n" + render_clips(clips) + "\n\n" \
        + render_meta(clips) + "\n\n" + render_names(clips) + "\n\n" \
        + render_hurt(hitboxes) + """

static uint8_t rich_clip_index(uint8_t clip)
{
    return clip < RICH_ANIM_CLIP_COUNT ? clip : 0;
}

void rich_anim_start(RichAnim *a, uint8_t clip)
{
    if (!a) return;
    a->clip = rich_clip_index(clip);
    a->step = 0;
    a->ended = 0;
    a->time = 0;
}

int rich_anim_tick(RichAnim *a)
{
    const RichClip *c;
    const RichStep *s;

    if (!a) return 0;
    if (a->ended) return 0;

    a->clip = rich_clip_index(a->clip);
    c = &rich_clips[a->clip];
    s = &rich_steps[(uint16_t)c->first + a->step];

    a->time++;
    if (a->time < s->dur) return 0;
    a->time = 0;

    if ((uint16_t)a->step + 1 < c->count) {
        a->step++;
        return 0;
    }

    if (rich_clip_meta[a->clip].mode == RICH_ANIM_LOOP) {
        a->step = rich_clip_meta[a->clip].loopStart;
        return 1;
    }

    a->ended = 1;
    return 1;
}

uint8_t rich_anim_pose(const RichAnim *a)
{
    const RichClip *c;
    uint8_t step;

    if (!a) return 0;
    c = &rich_clips[rich_clip_index(a->clip)];
    step = a->step < c->count ? a->step : (uint8_t)(c->count - 1);
    return rich_steps[(uint16_t)c->first + step].pose;
}

uint8_t rich_anim_hurt(const RichAnim *a)
{
    const RichClip *c;
    uint8_t step;

    if (!a) return 0;
    c = &rich_clips[rich_clip_index(a->clip)];
    step = a->step < c->count ? a->step : (uint8_t)(c->count - 1);
    return rich_steps[(uint16_t)c->first + step].hurt;
}

uint16_t rich_anim_ticks(uint8_t clip)
{
    return rich_clips[rich_clip_index(clip)].ticks;
}

RichHurtBox rich_hurt_place(uint8_t row, int32_t x, int32_t y, int8_t facing)
{
    const RichHurtRow *r;
    RichHurtBox b;

    if (row >= RICH_ANIM_HURT_COUNT) row = 0; /* engine.js:456 fallback */
    r = &rich_hurt[row];

    /* engine.js:461-463. facing < 0 mirrors offX; facing 0 is right. */
    b.cx = x + (facing < 0 ? -(int32_t)r->x : (int32_t)r->x);
    b.cy = y + (int32_t)r->y;
    b.halfW = (int16_t)((uint16_t)r->w * RICH_ANIM_HITBOX_SCALE);
    b.halfH = (int16_t)((uint16_t)r->h * RICH_ANIM_HITBOX_SCALE);
    return b;
}
"""


def render_expected(clips, steps, hitboxes) -> str:
    out = ["""/* Generated by gen/anim/build_anim.py -- do not edit.
 * Expected-walk oracle for gen/anim/test_anim.c, re-derived from
 * out/session19/data/anims.json + hitboxes.json. 2744 samples.
 */
#ifndef RICHTER_ANIM_EXPECTED_H
#define RICHTER_ANIM_EXPECTED_H

#include <stdint.h>

#define EXP_CLIP_COUNT %d
#define EXP_STEP_COUNT %d
#define EXP_TICK_COUNT %d
#define EXP_HURT_COUNT %d
#define EXP_USED_POSE_COUNT %d

typedef struct { uint8_t pose, hurt; uint8_t dur; } ExpStep;
typedef struct { uint8_t pose, hurt; } ExpSample;

static const ExpStep exp_steps[EXP_STEP_COUNT] = {""" % (
        N_CLIPS, N_STEPS, N_TICKS, N_HURT, N_POSES_USED)]
    for ci, clip in enumerate(clips):
        out.append("    /* %03d %s */" % (ci, clip["name"]))
        for i in range(clip["count"]):
            pose, hurt, dur = steps[clip["first"] + i]
            out.append("    { %d, %d, %d }," % (pose, hurt, dur))
    out.append("};\n")

    def u8_array(name, values):
        return ("static const uint8_t %s[EXP_CLIP_COUNT] = {\n    %s\n};"
                % (name, ", ".join(str(v) for v in values)))

    out.append(u8_array("exp_clip_first", [c["first"] for c in clips]))
    out.append("")
    out.append(u8_array("exp_clip_count", [c["count"] for c in clips]))
    out.append("")
    out.append("static const uint16_t exp_clip_ticks[EXP_CLIP_COUNT] = {\n    %s\n};"
               % ", ".join(str(c["ticks"]) for c in clips))
    out.append("")
    out.append(u8_array("exp_clip_mode", [c["mode"] for c in clips]))
    out.append("")
    out.append(u8_array("exp_clip_loop", [c["loopStart"] for c in clips]))
    out.append("")

    name_lits = ", ".join('"%s"' % c["name"] for c in clips)
    sym_lits = ", ".join('"%s"' % c["symbol"] for c in clips)
    out.append("static const char *const exp_clip_name[EXP_CLIP_COUNT] = {\n    %s\n};"
               % name_lits)
    out.append("")
    out.append("static const char *const exp_clip_symbol[EXP_CLIP_COUNT] = {\n    %s\n};"
               % sym_lits)
    out.append("")

    rows = []
    for raw in hitboxes:
        x, y, w, h = (int(v) for v in raw)
        rows.append("{ %d, %d, %d, %d }" % (s8(x), s8(y), w & 0xFF, h & 0xFF))
    out.append("static const int8_t exp_hurt[EXP_HURT_COUNT][4] = {\n    %s\n};"
               % ",\n    ".join(rows))
    out.append("")

    samples = []
    for clip in clips:
        for i in range(clip["count"]):
            pose, hurt, _dur = steps[clip["first"] + i]
            for _ in range(_dur):
                samples.append("{ %d, %d }" % (pose, hurt))
    if len(samples) != N_TICKS:
        fail("expected walk has %d samples, expected %d" % (len(samples), N_TICKS))
    out.append("static const ExpSample exp_walk[EXP_TICK_COUNT] = {")
    for i, sample in enumerate(samples):
        out.append("    %s," % sample)
    out.append("};")
    out.append("")
    out.append("#endif /* RICHTER_ANIM_EXPECTED_H */")
    out.append("")
    return "\n".join(out)


def render_feet_json(feet) -> str:
    return json.dumps(feet, indent=2, ensure_ascii=True) + "\n"


def main(argv=None) -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--pack", required=True,
                    help="pack directory (data/{anims,hitboxes,spriteframes}.json, "
                         "pack.json, assets/poses/)")
    ap.add_argument("--out", required=True,
                    help="output directory for richter_anim.{c,h} (+ fixtures)")
    args = ap.parse_args(argv)

    pack_dir = Path(args.pack)
    out_dir = Path(args.out)
    if not pack_dir.is_dir():
        ap.error("--pack is not a directory: %s" % pack_dir)

    anims, hitboxes, frames, clips, steps, used = load_inputs(pack_dir)
    feet = build_feet(clips, steps, frames, used,
                      pack_dir / "assets" / "poses")

    artifacts = {
        "richter_anim.h": render_header(),
        "richter_anim.c": render_source(clips, steps, hitboxes),
        "anim_expected.h": render_expected(clips, steps, hitboxes),
        "feet.json": render_feet_json(feet),
    }
    out_dir.mkdir(parents=True, exist_ok=True)
    for name, text in artifacts.items():
        (out_dir / name).write_bytes(text.encode("utf-8"))

    loops = sum(1 for c in clips if c["mode"])
    print("anim: %d clips (%d loop / %d end), %d steps, %d ticks, %d used poses, %d hurt rows"
          % (len(clips), loops, len(clips) - loops, len(steps),
             sum(c["ticks"] for c in clips), len(used), len(hitboxes)))
    for name in artifacts:
        print("wrote %s (%d B)" % (out_dir / name,
                                   len(artifacts[name].encode("utf-8"))))


if __name__ == "__main__":
    main()
