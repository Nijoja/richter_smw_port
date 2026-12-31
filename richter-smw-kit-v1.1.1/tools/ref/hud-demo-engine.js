/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Derivative port of sotn-decomp, Copyright (C) 2024 Luciano Ciccariello and
 * all contributors (AGPL-3.0-or-later).
 * GENERATED FILE -- DO NOT EDIT.
 * Generated from session11/pack-engine-merged.js by tools/port-engine.cjs.
 * Requires globalThis.__PACK (loaded via runtime/pack-loader.js); asset paths use the inlined __ASSET below.
 */ var __ASSET = (typeof globalThis !== "undefined" && globalThis.__ASSET) ? globalThis.__ASSET : ((typeof globalThis !== "undefined" && globalThis.AssetResolver &&    globalThis.AssetResolver.createAssetResolver)   ? globalThis.AssetResolver.createAssetResolver(__PACK)   : (function () {function slash(p) { return String(p == null ? "" : p).split(String.fromCharCode(92)).join("/"); }function pad(s, w) { var neg = s.charAt(0) === "-"; if (neg) s = s.slice(1); while (s.length < w) s = "0" + s; return neg ? "-" + s : s; }function render(t, v) {  var bag = v && typeof v === "object" ? v : { n: v, name: v }, out = "", i = 0, a, z, key, c, w, val, s;  while (i < t.length) {    a = t.indexOf("{", i); if (a < 0) { out += t.slice(i); break; }    out += t.slice(i, a); z = t.indexOf("}", a);    if (z < 0) throw new Error("asset-resolver: bad template: " + t);    key = t.slice(a + 1, z); c = key.indexOf(":"); w = -1;    if (c >= 0) { w = parseInt(key.slice(c + 1), 10); key = key.slice(0, c); }    if (!Object.prototype.hasOwnProperty.call(bag, key) || bag[key] === undefined || bag[key] === null)      throw new Error("asset-resolver: missing value {" + key + "}");    s = String(bag[key]); if (w >= 0) s = pad(s, w); out += s; i = z + 1;  }  if (out.indexOf("{") >= 0) throw new Error("asset-resolver: unsupported placeholder");  return out;}function factory(pack) {  if (!pack || typeof pack !== "object" || !pack.assets || typeof pack.assets !== "object")    throw new TypeError("asset-resolver: pack.assets is required");  var files = pack.assets.files || [], patterns = pack.assets.patterns || [];  var set = Object.create(null), pm = Object.create(null), i, r;  for (i = 0; i < files.length; i++) {    r = slash(typeof files[i] === "string" ? files[i] : files[i] && files[i].path);    if (r) set[r] = r;  }  for (i = 0; i < patterns.length; i++)    if (patterns[i] && typeof patterns[i].id === "string") pm[patterns[i].id] = patterns[i];  function pat(id) { var p = pm[id]; if (!p || typeof p.template !== "string") throw new Error("asset-resolver: unknown pattern: " + id); return p; }  function url(rel) { return "./" + rel; }  function file(rel) { var p = slash(rel); if (!set[p]) throw new Error("asset not in manifest: " + p); return url(p); }  function named(id, name) { var p = pat(id), rel = render(p.template, { name: name }); return set[rel] ? file(rel) : url(rel); }  return {    file: file,    byName: function (name) {      var b = slash(name).split("/").pop(), hits = Object.keys(set).filter(function (k) { return k.slice(k.lastIndexOf("/") + 1) === b; });      if (!hits.length) throw new Error("asset not in manifest: " + b);      if (hits.length > 1) throw new Error("ambiguous asset name: " + b);      return url(hits[0]);    },    pose: function (n) { return file(render(pat("pose").template, { n: n })); },    pattern: function (id, v) { var p = pat(id), rel = render(p.template, v); if (!set[rel]) throw new Error("asset not in manifest: " + rel); return url(rel); },    sprite: function (name) { return named("subweapon_sprite", name); },    sfx: function (name) { return named("sfx_sample", name); },    has: function (rel) { return !!set[slash(rel)]; },    list: function (id) { var p = pat(id), v = Array.isArray(p.values) ? p.values : [], o = [], k; for (k = 0; k < v.length; k++) o.push(file(render(p.template, v[k]))); return o; }  };}return { createAssetResolver: factory };})().createAssetResolver(__PACK));
// C6 Stopwatch Crash SOLVED COPY (draw-path fixes only; original session11 pack-engine.js untouched).
// Source: richter_lab/out/session11/v11-fullframe/walk-evidence-aesthetics/crash-C6-stopwatch/PATCH.md §7.1
//   + richter_lab/out/session11/v11-fullframe/extraction/crash-C6-stopwatch/manifest.json (draw_branch_spec).
// Applied: E58 iris-fan + E64 sparkle-fan branches, E65/(wid27) skips, E55 step-7 guard — all draw-only.
// Do NOT retune the 81-tick step-3 cadence (486 pure = 6x81; native 496 includes a global 10-tick stall, never hard-code 496).
// N5 Bible SOLVED COPY (constant-alpha fade fix; original richter_lab/out/session11/pack-engine.js untouched, no session11 edits).
// Source bundle: richter_lab/out/session11/v11-fullframe/extraction/N5-bible/{BIBLE_EXTRACTION.md,manifest.json,generate_bundle.py,page_alpha_audit.json}
// + richter_lab/out/session11/v11-fullframe/walk-evidence-aesthetics/N5-bible/PATCH.md S2 (double-fade ~0.375->0.19 vs native constant-alpha).
// N5 fade: E54 trail pages are native constant-alpha darkening (319C4.c:2020,2028,2035 PCOL=unk7E, CLUT 0x19D a=127 constant, RGB*=unk7E/128, eff alpha 127/255~0.498 every age). V11 multiplied baked a=127 by globalAlpha=trailAlpha/0x80 (double-fade). Solved copy selects one of 7 pre-darkened bakes proj_bible_page_unk7e_{60,58,50,48,40,38,30}.png (RGB*=unk7E/128, a=127) by trailAlpha and draws with globalAlpha=1. No fetch; Image src only, file:// safe (no readback).
// Do NOT retune spawn cadence (1/frame), life 7, +-8 quad, orbit/eject, or z-flip sign (bibleZSign<0 -> front, 319C4.c:2150; do-not-invert per PATCH S3). Hover H-box untouched (fresh in-engine).
// N3 Holy Water V11 solved copy (verification only; VIAL/FLAME/SHARD PASS in code, no logic change).
// Source: richter_lab/out/session11/pack-engine.js untouched; PATCH=walk-evidence-aesthetics/N3-holy-water/PATCH.md S6 (no engine edit; STP average :1279/:1295 only if headed stills hot vs native f60/f80).
// Extraction: v11-fullframe/extraction/N3-holy-water/ strip 60x64 page11 CLUT 0x1B0 UV/height + g-5/b-5/r-8 fade. V11 PNG count 0, headed strip missing, decision rule NOT triggered; flameTri :1279 + glassTri :1295 left unchanged.
// Verified: node --check passes; JSON windows fx-every-N3.json eid7/wid3 f8-98 eid8/wid11 f24-177 eid35/wid135 f20-39 hold. See SOLVED.md.
// C5 Crash Bible SOLVED COPY (book life/alpha + ENT52 beam G4 draw; original session11/pack-engine.js untouched).
// Source: richter_lab/out/session11/pack-engine.js untouched; PATCH=v11-fullframe/walk-evidence-aesthetics/crash-C5-bible/PATCH.md S5.
// Extraction: v11-fullframe/extraction/crash-C5-bible/ (book GT4 tpage 0x1E clut 0x17F->0x19F f2-30 UNK84 0x40->0; 6 page GT4s clut 0x1AE; beam PRIM_G4 x6 prio 0xC2 drawMode 0x435; f74-193 timeline).
// Applied: ENT51 book DRAW_HIDE (step<2||step>=5) consulted in draw() + clut/drawMode sync in updateBibleCrash; step-4 fade is native ABR=1 additive over the 0x19F bake (TINT unk84/128, alpha 1.0); ENT52 beam 6 solid G4 quads recorded in updateBibleBeam (:399-430) + draw branch continue before generic path (no UV/sprite).
// Verified: node --check passes; headless book visible f2-30, beam quads 6x f74-193. See SOLVED.md.

// Source bundle: extraction/C4-grand-cross/{GRAND_CROSS_EXTRACTION.md,manifest.json,generate_bundle.py}
// + richter_lab/out/session9/crash-left-everyframe-output/aesthetics/C4-grand-cross/PATCH.md (dead primW branch, 46 GT4, 48x1 wash).
// C4-1 primW sync: hcSync copies E013 ent.prims[0] extents (primW/primTop/primH/primLeft) so the :4164 column branch fires; branch now draws the 48x1 column tile (proj_crash_cross_column.png == crash_cross_img_data, white core 0xE318) at primLeft, NOT the beam sprite, no 96px clamp. White wash f228-245 comes free from step-4 overdraw (right-left>0xF8, 248px stretched tile); post-death fade hold is C4-5 below.
// C4-5 fade hold (V11 walk-evidence/extraction): one source-over white overlay after hydro keyed to E013 death (grandFadeStart), stepwise 248->150 over delta 0..34.
// C4-2 split E013/E012 sprites: ENT_CRASH_CROSS (13, root) draws only the stretched tile; ENT_CRASH_CROSS_BEAM (12) draws only the 46-quad GT4 raster. PROJECTILE_SPRITES[12] (96x160 proj_crash_cross_beam.png) is no longer reached for either entity (both draw branches `continue` before the generic sprite path).
// C4-3 E012 GT4 raster: iterates pr.prims (46 GT4, HIDE-aware), per-quad recorded x0..x3/y0..y3 + baked u/v (flip already in prim.u/v), tpage 0x1C, clut 0x1AD/0x1AE/0x1AF atlas by (flags low nibble)+0x1A0, stored priority bands. Affine per quad from the recorded corners (exact for a projected parallelogram; perspective residue ~z+-4 vs 384 depth). S15 XS-1: fixed-point GTE projector HolyCrossBeamProjectFixed is now the default (useFixedBeamGTE gate retired; trig via data/gte_trig.json byte-identical US libgte rsin/rcos). Double PLACEHOLDER HolyCrossBeamProject kept only as reference.
// C4-4 E032 raster: iterates pr.prims (32 GT4, tpage 0x1A, clut 0x1B0), draws 16x16 (b0<3) / 8x8 (b0>=3) at recorded (x0,y0)-(x1,y1) with b0..b5 baked PNGs (uv_anim rows), additive; generic magenta/line fallback is unreachable for prim-bearing E032.
// Do NOT retune E013 steps/timing, E012 spawn/motion, CLUT formula, UV/vector/quad tables, or BeamProject default math. setFade() stays a no-op; wash must track unk7C growth and stop at E013 death (f245).
// Richter HTML5 prototype - central port logic (vanilla JS, no dependencies).
// Data below is transcribed from the extracted Richter package and from
// sotn-decomp (AGPL-3.0-or-later). No C source is copied verbatim; control
// flow, formulas, and tables are ported/transcribed from the decompilation.
// File names and line numbers below are citations, not copied code.
// License: AGPL-3.0-or-later; provenance: derivative port of sotn-decomp.
// 1 tick = 1 update at 60 Hz (matches extracted sequence timing).
// C1 Thousand Edge SOLVED copy (session11/v11-fullframe/extraction/crash-C1-thousand-edge/solved):
//   tip -PI/2 for vx<0, LINE trail raster, dual-CLUT flicker (1AB/1AC).
//   BP44 128/1/4/8 + DAGGER_CRASH_OFFSETS verified unchanged (already correct).
//   Blink: 8-quad GT4 (RicEntityPlayerBlinkWhite Session14, D_80154FBC/D_80154F7C pinwheel vs slices, see draw ~5982).
//   — draw at :5228-5266; timing f1-116 exact. Prior header wording was stale
//   (V11 PATCH minimal fix, doc-only; no logic change here).
//   Opaque bakes: correct direct transposes are dagger_rot_*_opaque.png in this
//   bundle (staged V11 tiplef is FLIP_TOP_BOTTOM, spine sy4 vs native sy3).
//   Original session9/pack-engine.js untouched.
"use strict";
// S14 AXE-SOLVE build identity: demo.html asserts this string after load and
// the HUD prints it, so a stale file:// engine cache is visible immediately.
// Bump together with demo.html/pack.json ?v= when changing crash visibility.
globalThis.__SOTN_ENGINE_BUILD = "S18-EMBER-P0+HURTBOX 2026-11-24";

// C2 Spiral Axe SOLVED COPY (original session9/pack-engine.js untouched).
// Bundle: extraction/C2-spiral-axe/{SPIRAL_AXE_EXTRACTION.md,manifest.json}
// + aesthetics C2 PATCH.md (21.6x42, flicker, trail step3-only, spawn f32).
// Applied here: 22x42/angleBase (spin+0x2A0), flicker via quads[0].clut,
// GT4 trail raster (quads[1..4], step-3-only for crash), step gate + spawn lattice.
// ---- Session6 pack-engine patch (generated by build-pack-engine.py; do not edit) ----
// Pinned source: session5/characters/richter/sequences/prototype/game.js
// SHA256: 7001dd095b63b33111c6c1e12827b36d5313cdb997e521d8d60f727ea4d1d4ed (314768 bytes)
// Contract (browser bootstrap sets globalThis.RichterPack BEFORE this script loads):
//   RichterPack = { drawBody(ctx,pose,x,y,facing,scale):boolean, subweaponDefs, blueprintDefs, hitboxRaw,
//                   effectPages:ArrayBuffer (complete F_GAME2, 270336 bytes), audit(event,fields)?, bindAnimations(ANIMS)?,
//                   projectileImages?:Map<string,HTMLImageElement> }
// CommonJS Node harness: literal fallback is preserved (pack is ignored when `module` is defined).
// Audit events emitted by this generated file (via RichterPack.audit if present, else no-op):
//   pack-enabled {subweaponDefsLength, blueprintDefsLength, hitboxRawLength, effectPagesByteLength}
//   pack-disabled {reason, hasDrawBody?, hasDefs?, effectPagesByteLength?}
//   pose-loads-skipped {poseCount}
//   drawBody-throw {pose, error}
//   drawBody-miss {pose, x, y, facing, scale}
//   agunea-vram-from-pack {byteLength, source}
//   agunea-vram-pack-invalid {expectedByteLength, byteLength}
//   pack-projectile-image {name}
// bindAnimations is invoked by the exact injected line after ANIMS (loader audits its own substitutions).
var __RICHTER_PACK = null;
var __RICHTER_PACK_ENABLED = false;
function __richterPackAudit(event, fields) { try { var __p = (typeof globalThis !== "undefined") ? globalThis.RichterPack : null; if (__p && typeof __p.audit === "function") __p.audit(event, fields || {}); } catch (__e) {} }
(function () {
  try {
    if (typeof module !== "undefined") { __richterPackAudit("pack-disabled", { reason: "commonjs-node" }); return; }
    if (typeof globalThis === "undefined") return;
    var __p = globalThis.RichterPack;
    if (!__p || typeof __p !== "object") return;
    var __okDefs = Array.isArray(__p.subweaponDefs) && __p.subweaponDefs.length > 0 && Array.isArray(__p.blueprintDefs) && __p.blueprintDefs.length > 0 && Array.isArray(__p.hitboxRaw) && __p.hitboxRaw.length > 0;
    var __okPages = (__p.effectPages instanceof ArrayBuffer) && __p.effectPages.byteLength === 270336;
    var __okDraw = typeof __p.drawBody === "function";
    if (__okDefs && __okPages && __okDraw) {
      __RICHTER_PACK = __p;
      __RICHTER_PACK_ENABLED = true;
      __richterPackAudit("pack-enabled", { subweaponDefsLength: __p.subweaponDefs.length, blueprintDefsLength: __p.blueprintDefs.length, hitboxRawLength: __p.hitboxRaw.length, effectPagesByteLength: 270336 });
    } else {
      __richterPackAudit("pack-disabled", { reason: "invalid-shape", hasDrawBody: __okDraw, hasDefs: __okDefs, effectPagesByteLength: (__p.effectPages && typeof __p.effectPages.byteLength === "number") ? __p.effectPages.byteLength : null });
    }
  } catch (__e) {}
})();

// Track4 file:// taint firewall: every canvas image prefers __PACK.dataUris (data: URI) so
// getImageData never taints under file://. HTTP keeps file URLs (same-origin, no taint).
var __PACK_DATAURIS = (typeof __PACK !== 'undefined' && __PACK && __PACK.dataUris && typeof __PACK.dataUris === 'object') ? __PACK.dataUris : null;
function __packUrl(u) {
  if (!__PACK_DATAURIS) return u;
  var s = String(u == null ? '' : u);
  var clean = (s.charAt(0) === '.' && s.charAt(1) === '/') ? s.slice(2) : s;
  if (clean.charAt(0) === '/') clean = clean.slice(1);
  return __PACK_DATAURIS[clean] || u;
}
function loadImg(rel) { return __packUrl(rel); }
// NOTE: __ASSET keeps returning file paths (PROJECTILE_SPRITES basenames + projImgs keys
// depend on them). Every Image.src assigns via loadImg() so canvas images prefer dataUris.


// ---------------------------------------------------------------- constants
const TICK_HZ = 60;
const WALK_SPEED = 1.25;            // RicSetWalk / RicSetSpeedX FIX(1.25)
const RUN_SPEED = 2.25;             // RicSetRun FIX(2.25)
const SLIDE_SPEED = 5.5;            // RicSetSlide FIX(5.5)
const JUMP_VY = -5.4375;            // RicSetJump (non-prologue stage)
const HIGH_JUMP_VY = -7.5;          // RicSetHighJump FIX(-7.5) (used by V / Down,Up+X)
const HIGH_JUMP_TIMER_MAX = 28;     // RicStepHighJump high_jump_timer > 0x1C ends step 0
const HIGH_JUMP_RESET_VY = -6.0;    // RicStepHighJump -0x60000 on step0->1
const HIGH_JUMP_PHASE1_GRAVITY = 0x6000 / 65536; // RicStepHighJump +0x6000/tick (~0.375)
const HIGH_JUMP_EXIT_VY = 0.5;      // RicStepHighJump > 0x8000 hands over to JUMP (fall anim)
const SLIDE_KICK_VY = -2;           // RicSetSlideKick FIX(-2)
const SLIDE_KICK_GRAVITY = 0x1000 / 65536; // RicStepSlideKick velocityY += 0x1000 (~0.0625)
const SLIDE_KICK_TURN_SPEED = 3;    // RicStepSlideKick turn when |velocityX| < FIX(3)
const BACKFLIP_VY = -2.625;         // RicStepJump backflip FIX(-2.625)
const BACKFLIP_VX = 1.5;            // RicSetSpeedX(FIX(-1.5)): backward magnitude
const SLIDE_KICK_BOUNCE_VY = -4.5;  // slide-kick contact bounce FIX(-4.5)
// Direct-button shortcuts (prototype convenience, V/B) supplement the
// source combos below; they never replace the combo inputs.
const BLADE_DASH_SPEED = 5.5;       // RicSetBladeDash FIX(5.5)
const BLADE_DASH_DECEL = 0x1C00 / 65536; // RicStepBladeDash RicDecelerateX(0x1C00) (~0.109)
const BLADE_DASH_AIR_POSE = 18;     // RicStepBladeDash airborne fall at pose >= 0x12
const BACKFLIP_WINDOW = 11;         // PLAYER.pose < 2: first 8+3 ticks of the jump anim
const HIGH_JUMP_WINDOW = 16;        // CheckHighJumpInput timer 16
const BLADE_COMBO_WINDOW = 20;      // CheckBladeDashInput timer 20 per stage
const FALL_INIT_VY = 2;             // RicSetFall
const MAX_FALL_VY = 7;              // RicCheckInput clamp
const GRAVITY_NORMAL = 28 / 128;    // ~0.21875 / tick
const GRAVITY_JUMP_HOLD = 5.6 / 128; // ~0.04375 while rising + Cross held
const HARD_LAND_VY = 6.875;         // RicSetCrouch(1) threshold
const DECEL_GROUND = 0.125;         // RicDecelerateX FIX(0.125)
const DECEL_AIR = 1 / 16;           // RicDecelerateX FIX(1/16)
const DOUBLE_TAP_WINDOW = 12;       // PL_T_8-style double-tap window
const RUN_TIMER_MAX = 40;           // PL_T_RUN on RicSetRun
const FEET_DY = __PACK.manifest.anchors.feetDy;                 // entity origin -> feet (extent_rel)
const POSE_ORIGIN = __PACK.manifest.anchors.poseOrigin; // 80x80 pose canvas origin
// Scale factor vs native pose pixels (render + physics share coords).
const SPRITE_SCALE = __PACK.manifest.anchors.spriteScale;
// Native viewport at integer 3x: canvas is 768x720, effective view is
// exactly 256x240 world units (PS1 internal framebuffer). Integer zoom is
// load-bearing: drawAgunea() rasterizes into a bitmap ImageData buffer
// with shade(x,y) indexing data[(y*W+x)*4], so screen coords must be
// integers. The Session 8 fractional zoom (3/1.15) produced float screen
// coords whose float array indices wrote nowhere, blanking Agunea.
// Presentation only; physics and traces still use world coordinates.
const CAMERA_ZOOM = 3;

// Single source of truth for world->bitmap mapping. ALL draw code must go
// through these two helpers; any hand-rolled `x - cam` / raw y /
// setTransform(1,...) reintroduces scale-vs-draw mismatch (the Agunea
// crash bug). World draw code historically pre-centers X as `q.x - camX`
// and scales via the transform; Y is carried entirely by the transform
// offset. worldToScreen() encodes BOTH conventions identically, and
// applyCameraTransform() matches what world draws use. Result is rounded
// to integer bitmap pixels (Session 9) so the Agunea raster stays dense
// and shade() indices stay valid at integer zoom.
function applyCameraTransform(ctx, camY) {
  ctx.setTransform(CAMERA_ZOOM, 0, 0, CAMERA_ZOOM, 0, -CAMERA_ZOOM * camY);
}
function worldToScreen(x, y, camX, camY) {
  return [Math.round((x - camX) * CAMERA_ZOOM), Math.round((y - camY) * CAMERA_ZOOM)];
}

// ---------------------------------------------------------------- SFX
// Synth engine lives in audio.js (sample-free WebAudio, SFX_AUDIT.md trigger
// table). audio.js declares top-level const SFX / function createSfxEngine
// / shouldGrunt / gruntIdFor, so this file must NOT redeclare those names
// (classic scripts share the global lexical env -> SyntaxError). Locals
// below are SFXREF / SFXFACTORY / SFXSHOULD / SFXGRUNT. In the browser
// audio.js loads via <script> first and sets globals; in Node tests it
// is require()d. If neither is available (headless/older build) numeric
// fallbacks keep logic test-safe and every play call stays guarded by
// `world.sfx` (tests build worlds without it).
let SFXREF = null, SFXFACTORY = null, SFXSHOULD = null, SFXGRUNT = null;
try {
  if (typeof module !== "undefined" && typeof require === "function") {
    const A = require("./audio.js");
    SFXREF = A.SFX; SFXFACTORY = A.createSfxEngine;
    SFXSHOULD = A.shouldGrunt; SFXGRUNT = A.gruntIdFor;
  }
} catch (e) { /* fall through to globals/fallback */ }
if ((!SFXREF || !SFXFACTORY) && typeof globalThis !== "undefined") {
  if (!SFXREF && globalThis.SFX) SFXREF = globalThis.SFX;
  if (!SFXFACTORY && globalThis.createSfxEngine) SFXFACTORY = globalThis.createSfxEngine;
  if (!SFXSHOULD && globalThis.shouldGrunt) SFXSHOULD = globalThis.shouldGrunt;
  if (!SFXGRUNT && globalThis.gruntIdFor) SFXGRUNT = globalThis.gruntIdFor;
}
if (!SFXREF) {
  SFXREF = Object.freeze({
    WHIP_RATTLE_A: 0x602, WEAPON_SWISH_C: 0x60C, METAL_CLANG_E: 0x611,
    ELECTRICITY: 0x614, GLASS_C: 0x61B, GLASS_E: 0x61D, RIC_RSTONE_TINK: 0x623,
    ARROW_SHOT_A: 0x625, WEAPON_APPEAR: 0x62F, CONTAINER_BREAK: 0x632,
    CANDLE_HIT: 0x634, WHOOOSH: 0x67E, TELEPORT_BANG_A: 0x635,
    TELEPORT_BANG_B: 0x636, WALL_DEBRIS_B: 0x644, STOMP_HARD_B: 0x647,
    STOMP_SOFT_A: 0x64B, FIREBALL_SHOT_B: 0x661, THUNDER_B: 0x665,
    NOISE_SWEEP_DOWN_A: 0x672, HEART_PICKUP: 0x67A, ITEM_PICKUP: 0x67C,
    RIC_HOLY_WATER_ATTACK: 0x68A, RIC_CRASH_CROSS: 0x69F, CRASH_CROSS: 0x6DF,
    STOPWATCH_TICK: 0x6A1, UI_TINK: 0x6A4, UI_ALERT: 0x6AD,
    BIBLE_SCRAPE: 0x6B2, BIBLE_SWISH: 0x8C3, RIC_FLAME_WHIP: 0x6B5,
    VO_ATTACK_A: 0x6F9, VO_ATTACK_B: 0x6FA, VO_ATTACK_C: 0x6FB, VO_YELL: 0x6FC,
    VO_HYDRO_STORM: 0x700, VO_PAIN_A: 0x701, VO_PAIN_B: 0x702,
    VO_PAIN_C: 0x703, VO_PAIN_D: 0x704, RIC_WHIP_HIT: 0x705,
    RIC_WHIP_ATTACK: 0x706, RIC_SLIDE_SKID: 0x707, HYDRO_ATTACK: 0x708,
  });
}
if (!SFXSHOULD) {
  SFXSHOULD = function (rand01) {
    const r = (typeof rand01 === "number" && isFinite(rand01)) ? rand01 : 0;
    const clamped = r < 0 ? 0 : r >= 1 ? 0.999999 : r;
    return Math.floor(clamped * 6) < 3;
  };
}
if (!SFXGRUNT) {
  SFXGRUNT = function (rand01) {
    const r = (typeof rand01 === "number" && isFinite(rand01)) ? rand01 : 0;
    const clamped = r < 0 ? 0 : r >= 1 ? 0.999999 : r;
    const b = Math.floor(clamped * 6);
    if (b === 0) return SFXREF.VO_ATTACK_A;
    if (b === 1) return SFXREF.VO_ATTACK_B;
    if (b === 2) return SFXREF.VO_ATTACK_C;
    return null;
  };
}
// Guarded voice wrappers: silence when world.sfx is absent (tests).
function S(world, id) { if (world && world.sfx && SFXREF && id != null) world.sfx.playSfx(id); }
function SVP(world, id, vol, pan) { if (world && world.sfx) world.sfx.playSfxVolPan(id, vol, pan); }
function SGrunt(world) {
  // RicDoAttack (pl_setstep.c:253): sfxGrunt = rand() % 6 is consumed
  // unconditionally before subweapon/whip dispatch, even if no voice
  // plays (buckets 3-5) and even when audio is stubbed. Consume from the
  // shared BIOS stream so later RNG consumers stay in native order.
  if (!world) return;
  const bucket = world.aguneaRng ? world.aguneaRng.next() % 6 : Math.floor(Math.random() * 6);
  if (!world.sfx) return;
  const gid = bucket === 0 ? SFXREF.VO_ATTACK_A : bucket === 1 ? SFXREF.VO_ATTACK_B : bucket === 2 ? SFXREF.VO_ATTACK_C : null;
  if (gid != null) world.sfx.playSfx(gid);
}

// ---------------------------------------------------------------- hitboxes
// FrameProperty table, 18 entries x 4 bytes: [unk0, unk2, width, height]
// Verbatim raw values from the extracted catalog. Prototype treats
// width/height as half-extents and unk0/unk2 as signed center offsets
// from the entity origin (flip-aware in X). This single interpretation
// makes standing/run/crouch/slide boxes align with the sprite extents;
// if auditing finds a different unit, change HITBOX_SCALE only.
const HITBOX_SCALE = __PACK.manifest.anchors.hitboxScale;
const HITBOX_RAW = __PACK.hitboxes;

// Special-move attack entities (pl_blueprints.c) — separate from the
// per-pose hurtbox above (FrameProperty D_80155964 via UpdateAnim).
// Engine semantics (HitDetection, collision.h): center = pos + facing*offX,
// posY + offY; hitboxWidth/Height are half-extents (overlap tests sum the
// two radii). All values verbatim from the entity constructors:
//  RicEntitySlideKick (PL_S_SLIDE, "slide kick no jump"/ground slide):
//    hitboxOffX 0x14, hitboxOffY 0xC, hitboxWidth/Height 9,
//    hitboxState = timer, forced 0 while PLAYER.pose < 2,
//    DestroyEntity when PLAYER.pose > 7.
//  func_80160D2C (PL_S_SLIDE_KICK, airborne kick):
//    hitboxOffX 0x14, hitboxWidth/Height 9,
//    hitboxOffY 0 when PLAYER.animCurFrame == 140, 12 when == 141.
//  RicEntityBladeDash (PL_S_BLADEDASH):
//    hitboxOffX/hitboxOffY 0, hitboxWidth/Height 20,
//    DestroyEntity when PLAYER.pose > 18.
//  func_80160F0C (PL_S_HIGHJUMP, "uppercut"):
//    hitboxOffX 0xC, hitboxOffY -0x1A, hitboxWidth/Height 12.
const ATTACK_SLIDE_GROUND = { offX: 0x14, offY: 0xC, halfW: 9, halfH: 9 };
const SLIDE_GROUND_POSE_MIN = 2;
const SLIDE_GROUND_POSE_MAX = 7;
const ATTACK_SLIDE_KICK = { offX: 0x14, halfW: 9, halfH: 9 };
const SLIDE_KICK_OFFY_POSE140 = 0;
const SLIDE_KICK_OFFY_POSE141 = 12;
const ATTACK_BLADE_DASH = { offX: 0, offY: 0, halfW: 20, halfH: 20 };
const BLADE_DASH_ATTACK_POSE_MAX = 18;
const ATTACK_HIGH_JUMP = { offX: 0xC, offY: -0x1A, halfW: 12, halfH: 12 };

// --- extracted tables (RIC.BIN via extract_subweapons.py; do not edit by hand) ---
// SUBWEAPON_DEFS fields: [attack,heartCost,attackElement,chainLimit,nFramesInvincibility,stunFrames,anim,blueprintNum,hitboxState,hitEffect,crashId,unk11,entityRoomIndex] index=PL_W_* (ric_shared.h:130).
const SUBWEAPON_DEFS = __PACK.subweapons;
// BLUEPRINT_DEFS fields: [entityId,amount,nPerCycle,timerCycle,kind,origin,timerDelay,incParamsKind,isNonCritical] index=BP_* (ric_shared.h:44).
const BLUEPRINT_DEFS = __PACK.blueprints;
// Session 15 A9 sprite rectangles for blink geometry (data/spriteframes.json).
// Frames keyed by animCurFrame & 0x7FFF: {w,h,xPivot,yPivot,spriteIndex}.
// Semantics per tools/verify-s15-spriteframes.cjs (arbiter): selfX (world) =
// playerX - xPivot (facing-left) else playerX + xPivot; selfY = playerY + yPivot.
const SPRITEFRAMES = (typeof __PACK !== "undefined" && __PACK && __PACK.spriteframes && __PACK.spriteframes.frames) ? __PACK.spriteframes.frames : (typeof __PACK !== "undefined" && __PACK && __PACK.spriteframes && !__PACK.spriteframes.frames ? __PACK.spriteframes : {});

// --- Session 14: RicEntityPlayerBlinkWhite tables (pl_blueprints.c:1727-1751) ---
// Verbatim 24x10 D_80154FBC[][10] with columns [rIdx bIdx gIdx clut rDiv bDiv gDiv hold draw angleStep].
// Note green=dataPtr[6], blue=dataPtr[5] (swapped vs column order; :2057-2058).
// Embedded as JS literal per task (data worker owns data/*.json; engine works before wiring lands).
const D_80154FBC = [
  [0, 0, 0, 0x15F, 0x0100, 0x0100, 0x0100, 0x0060, 0x31, 0x200],
  [0, 2, 6, 0x15F, 0x0100, 0x0100, 0x0100, 0x0040, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x7000, 0x7000, 0x0040, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x7000, 0x0200, 0x0010, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x7000, 0x7000, 0x0010, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x7000, 0x0200, 0x7000, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x7000, 0x0100, 0x7002, 0x31, 0x100],
  [0, 0, 0, 0x15F, 0x0100, 0x0100, 0x7000, 0x0070, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x7000, 0x0200, 0x7006, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0200, 0x0200, 0x0400, 0x7001, 0x31, 0x200],
  [0, 0, 0, 0x166, 0x0100, 0x0100, 0x0100, 0x7005, 0x31, 0x200],
  [0, 0, 0, 0x102, 0x0100, 0x7000, 0x7000, 0x0040, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x7100, 0x0100, 0x7005, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x0100, 0x0100, 0x7005, 0x31, 0x200],
  [0, 0, 0, 0x102, 0x0100, 0x7000, 0x0200, 0x0040, 0x31, 0x200],
  [0, 0, 0, 0x102, 0x0100, 0x7000, 0x0100, 0x0040, 0x31, 0x200],
  [0, 0, 0, 0x102, 0x0100, 0x0100, 0x7000, 0x0000, 0x31, 0x200],
  [0, 0, 0, 0x102, 0x0400, 0x0100, 0x0400, 0x0000, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0100, 0x0100, 0x7000, 0x0000, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x0200, 0x0800, 0x0800, 0x7007, 0x31, 0x200],
  [0, 0, 0, 0x102, 0x0100, 0x0100, 0x0100, 0x0000, 0x31, 0x200],
  [0, 0, 0, 0x15F, 0x00C0, 0x00C0, 0x0100, 0x0010, 0x31, 0x200],
  [8, 0, 8, 0x165, 0x0100, 0x0100, 0x0100, 0x7007, 0x51, 0x200],
  [0, 0, 0, 0x168, 0x7100, 0x7100, 0x0200, 0x7007, 0x31, 0x200],
];
// --- Session18 P2 (merged onto P5): native damage element -> blink param ---
// Element constants/palettes are declared once in the P5 block below. Maps the
// exact RicStepHit branch sets (pl_steps.c:495-658):
//   0x46 THUNDER first, before the damageKind switch (:515-529);
//   0x43 FIRE / 0x44 CUT exclusive else-if arms (:613-629);
//   ICE spawns NO blink (:630-635) and is handled by the P5 PL_T_2 palette;
//   DARK (:637-644) and HOLY (:645-652) are independent ifs (no break), then
//   `if (!(damageEffect & 0xF840))` adds the generic 0x53 (:653-656).
//   0xF840 = FIRE|THUNDER|ICE|HOLY|DARK|CUT, so every element-specific arm
//   suppresses 0x53 and exactly one blink row is spawned per single element.
function blinkParamsForHit(damageEffect) {
  const fx = damageEffect | 0;
  if (fx & ELEMENT_THUNDER) return [0x46];
  if (fx & ELEMENT_FIRE) return [0x43];
  if (fx & ELEMENT_CUT) return [0x44];
  if (fx & ELEMENT_ICE) return [];
  const out = [];
  if (fx & ELEMENT_DARK) out.push(0x56);
  if (fx & ELEMENT_HOLY) out.push(0x57);
  if (!(fx & 0xF840)) out.push(0x53);
  return out;
}
// RicStepDead case 0: strict FIRE > THUNDER > ICE > generic else-if chain
// (:923-963); damageKind does not select a blink row.
function blinkParamsForDeath(damageEffects) {
  const fx = damageEffects | 0;
  if (fx & ELEMENT_FIRE) return [0x48];
  if (fx & ELEMENT_THUNDER) return [0x4C];
  if (fx & ELEMENT_ICE) return [0x4D];
  return [0x4A];
}
// Static phase table D_80154F7C[16] (pl_blueprints.c:1723-1725). Native persists
// across destroys (phase leak; PSP extern elsewhere); here module-level static.
// Initialised once to the post-step0 state (i+1)<<9 so the first update
// (step1, unk90=10) uses the same D as native step1 after its step0 prim
// loop increment (pl_blueprints.c:1827 reset + 2079/2099 increment). NEVER
// reset per-spawn (S15 §7.5 persistence; reset value is the module init).
const D_80154F7C = [512, 1024, 1536, 2048, 2560, 3072, 3584, 4096, 0, 0, 0, 0, 0, 0, 0, 0];
// --- Session 14: afterimage tables (d_1859C.c:16-20; ric.h:253-255) ---
// D_801545B0 (20B) countdown, D_801545C4 (16B) r0 decrement, D_801545D4 (16B) floor.
// C literal tail -1,-1 is 255 as u8; only [0..9] reached (MaxAfterImageIndex=10).
const D_801545B0 = [10, 8, 8, 6, 6, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 255, 255, 0, 0];
const D_801545C4 = [4, 4, 4, 4, 6, 6, 6, 6, 8, 8, 16, 16, 16, 16, 16, 16];
const D_801545D4 = [8, 12, 16, 20, 24, 28, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32];
const MaxAfterImages = 6; // game.h:2190 pool = 6 prim slots, 3 ghost entities E_AFTERIMAGE_1..3
const MaxAfterImageIndex = 10;
const NO_AFTERIMAGE = 0x8000000; // game.h:2197; pl_main.c status master kill
const PAL_RICHTER = 0x120; // palettes.h:61 PAL_RICHTER = 0x120 (PLAYER.palette; ghost palette y2)

// --- Session 18 P5: PL_T_2 damage palettes, including ELEMENT_ICE ----------
// Native: while g_Player.timers[PL_T_2] > 0, PLAYER.palette = damagePalette
// (pl_main.c:444-446); when the timer reaches 0 PAL_RICHTER is restored
// (pl_main.c:479-481). The body GT4 resolves the palette id through
// g_ClutIds[palette & 0x7FFF] (4B758.c:785-790), so PL_T_2 is a whole-body
// CLUT swap: not a tint overlay, not E31, and not a blend. The timer value and
// palette id per element are the RicStepHit table (pl_steps.c:515-657).
const PAL_FLAG = 0x8000;                // palettes.h:6-7
const ELEMENT_CUT = 0x40;               // game.h:306
const ELEMENT_DARK = 0x800;             // game.h:311
const ELEMENT_HOLY = 0x1000;            // game.h:312
const ELEMENT_ICE = 0x2000;             // game.h:313
const ELEMENT_THUNDER = 0x4000;         // game.h:314
const ELEMENT_FIRE = 0x8000;            // game.h:315
// pl_steps.c:653: !(damageEffect & 0xF840) selects the generic 0x53 blink.
const ELEMENT_RIC_BLINK_MASK = 0xF840;
const PAL_CC_FIRE_EFFECT = 0x160;       // palettes.h:87
const PAL_CC_DARK_EFFECT = 0x164;       // palettes.h:91
const PAL_CC_RED_EFFECT_A = 0x166;      // palettes.h:93
const PAL_CC_GREEN_EFFECT_A = 0x168;    // palettes.h:95
const PAL_CC_BLUE_EFFECT_A = 0x169;     // palettes.h:96 (ELEMENT_ICE)
// pl_steps.c:515-657, in source order. Values are the native (flagged)
// damagePalette words; touchEnemy stores the masked id, exactly as the engine
// already did for the 0x166 fallback. blink 0 = no E31 (ice only, :630-635:
// the ICE branch breaks before the 0x53 fallback at :653-656). The ice branch
// does spawn BP_HIT_BY_ICE at :631-632; that entity is not modelled here.
function ricDamageReaction(damageEffect) {
  const fx = damageEffect | 0;
  if (fx & ELEMENT_THUNDER) // :515-529 (no tint: PAL_RICHTER, 6f, 0x46)
    return { palette: PAL_FLAG | PAL_RICHTER, frames: 6, blink: 0x46 };
  if (fx & ELEMENT_FIRE) // :613-621
    return { palette: PAL_FLAG | PAL_CC_FIRE_EFFECT, frames: 0x10, blink: 0x43 };
  if (fx & ELEMENT_CUT) // :622-629
    return { palette: PAL_FLAG | PAL_CC_RED_EFFECT_A, frames: 0x10, blink: 0x44 };
  if (fx & ELEMENT_ICE) // :630-635 (12f, blue, no blink)
    return { palette: PAL_FLAG | PAL_CC_BLUE_EFFECT_A, frames: 0xC, blink: 0 };
  // :611-612 base, then dark (:637-644) / holy (:645-652), then :653-656.
  let palette = PAL_FLAG | PAL_CC_RED_EFFECT_A;
  let frames = 6;
  let blink = (fx & ELEMENT_RIC_BLINK_MASK) ? 0 : 0x53;
  if (fx & ELEMENT_DARK) { palette = PAL_FLAG | PAL_CC_DARK_EFFECT; frames = 0x10; blink = 0x56; }
  if (fx & ELEMENT_HOLY) { palette = PAL_FLAG | PAL_CC_GREEN_EFFECT_A; frames = 8; blink = 0x57; }
  return { palette, frames, blink };
}

// Palette 0x169 is NOT the static F_GAME2 table at runtime. The stage
// PAL_UNK_OP3 at d_37d8.c:161-166 copies a 256-word page (palettes 0x160..0x16F)
// from D_800D6AD4/6CD4/6ED4/70D4/72D4 at clut offset 0x1600 every 4 frames
// (4A538.c:143-180). Palette 0x169 is page words 0x90..0x9F (0x1600 + 9*0x10).
// Words below are DRA.BIN slice 9 of each page: page bases 0x36AD4/0x36CD4/
// 0x36ED4/0x370D4/0x372D4, slice byte offset +0x120. Entries 1..15 have STP=1;
// the body prim has ABE=0 (entity->blendMode 0, 4B758.c:791-796) so STP is
// inert here and the visible value is the 5-bit RGB. Do not substitute the
// F_GAME2 0x169 words (0x1C00/0x3400/...): they are overwritten before draw.
const ICE_PALETTE_PHASES = [
  [0x0000,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00],
  [0x0000,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400],
  [0x0000,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00],
  [0x0000,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400],
  [0x0000,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00,0xB400,0xCC00,0xE400,0xFC00,0x9C00],
].map((p) => new Uint16Array(p));
// Same 4-frame / 5-page counter the flame whip proved against the native CLUT
// probe (whipFirePhase; W3 native g_GameTimer 3850/3852/3856/3860).
function animatedEffectClut(paletteId, g_GameTimer) {
  // P5 scope: only the ice slice is wired. 0x160..0x16F share the mechanism;
  // the other slices stay on the static F_GAME2 words until separately proven.
  if (((paletteId | 0) & 0x7FFF) !== PAL_CC_BLUE_EFFECT_A) return null;
  return ICE_PALETTE_PHASES[whipFirePhase(g_GameTimer | 0)];
}

function s8(v) { return v > 127 ? v - 256 : v; }

function hurtboxFor(hitboxNo, x, y, facing) {
  const raw = HITBOX_RAW[hitboxNo] || HITBOX_RAW[0];
  const offX = s8(raw[0]);
  const offY = s8(raw[1]);
  const halfW = raw[2] * HITBOX_SCALE;
  const halfH = raw[3] * HITBOX_SCALE;
  const cx = x + (facing < 0 ? -offX : offX);
  const cy = y + offY;
  return { cx, cy, halfW, halfH, hitboxNo, raw: raw.slice() };
}

function aabbOf(box) {
  return { x0: box.cx - box.halfW, y0: box.cy - box.halfH, x1: box.cx + box.halfW, y1: box.cy + box.halfH };
}
function aabbOverlap(a, b) {
  return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0;
}

// ---------------------------------------------------------------- animations
// steps: [pose, hitboxNo, durationTicks]. Durations/poses/hitboxes are
// verbatim from the extracted catalog for these symbols.
// mode 'loop' = POSE_LOOP (repeat), 'end' = POSE_END (freeze + state
// continuation, resolved by the state machine, never chained here).
const ANIMS = __PACK.anims;
if (typeof document !== 'undefined' && globalThis.RichterPack) globalThis.RichterPack.bindAnimations(ANIMS);

// --- Session 13: brandish (held Square) body animations -------------------
// ric_anim_brandish_whip / D_80155738 / D_80155740 (pl_anims.c:90-92).
// Raw pose words 0x02D0 / 0x06D1 / 0x08D2 => frameNo 208/209/210 (bits 0-8)
// and hitboxNo 1/3/4 (bits 9-15). Each is a single 128-tick frame followed
// by POSE_END, so the body is held on that pose for the whole brandish.
// The orchestrator's rebundled pack supplies these keys; define them only
// when absent so this engine is self-consistent before rebundling.
if (!ANIMS.brandish_stand)  ANIMS.brandish_stand  = { symbol: "ric_anim_brandish_whip", mode: "end", steps: [[208, 1, 128]] };
if (!ANIMS.brandish_crouch) ANIMS.brandish_crouch = { symbol: "D_80155738",              mode: "end", steps: [[209, 3, 128]] };
if (!ANIMS.brandish_air)    ANIMS.brandish_air    = { symbol: "D_80155740",              mode: "end", steps: [[210, 4, 128]] };

// Total ticks helper (asserted in tests against the catalog).
function animTotalTicks(key) {
  return ANIMS[key].steps.reduce((a, s) => a + s[2], 0);
}

// ---------------------------------------------------------------- whip data
// Hand anchor tables indexed by body step index (PLAYER.pose).
// Stand/air table + crouch table; prototype uses crouch table only for
// crouch whip, stand table otherwise (documented simplification).
const HAND_STAND = __PACK.whip.handStand;
const HAND_CROUCH = __PACK.whip.handCrouch;
// Segment impulse velocities by body step (FIX values = px/tick),
// halved + facing-flipped in decomp step 2; prototype applies same.
const WHIP_VEL = __PACK.whip.whipVel;
const WHIP_SEGMENTS = __PACK.whip.whipSegments;              // BP_WHIP amount
const WHIP_SEG_LEN = 8;                // prototype chain length (px)
const WHIP_GRAVITY = 0xA00 / 65536;    // ~0.039 / tick (decomp 0xA00)
const WHIP_LIFE_EXTRA = 8;             // retract ticks after body anim
const WHIP_HITBOX = 3;                 // 3x3, segment 7 is 4x4
const WHIP_HITBOX_BIG = 4;

// ------------------------------------------------------- flame whip (native)
// pl_whip.c:479-487. PAL_CC_FIRE_EFFECT = 0x160 (palettes.h:87). The stage
// palette op d_37d8.c:161-166 rotates a 256-colour block at clut offset
// 0x1600 (palettes 0x160..0x16F) through five 16-colour pages every 4 frames
// (4A538.c:168-180; first 16 words of D_800D6AD4/6CD4/6ED4/70D4/72D4 in
// DRA.BIN 0x36AD4/0x36CD4/0x36ED4/0x370D4/0x372D4). Entries 1..15 carry
// STP=1 in the native tables; effect_pages stores the RGB without STP.
const WHIP_FIRE_PALETTE = 0x160;
// DRA.BIN 0x36AD4/0x36CD4/0x36ED4/0x370D4/0x372D4, first 16 words of each
// phase (BGR555 + STP). These are the exact words the stage PAL_UNK_OP3 writes
// to VRAM clut 0x1600 every 4 frames (d_37d8.c:161-166, 4A538.c:168-180).
const WHIP_FIRE_WORDS = [
  [0x0000,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF],
  [0x0000,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F],
  [0x0000,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E],
  [0x0000,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D],
  [0x0000,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D,0x921D,0x969E,0xAF5F,0xD7DF,0x819D]
];
// Mednafen/BizHawk LUT5to8 = floor(i*255/31). Do NOT use round(i*255/31):
// that is the Wave-1 off-by-one (239,99,0 vs native 238,98,0).
const LUT5to8 = Array.from({length:32},(_,i)=>Math.floor(i*255/31));
function whipWordRgb(w){ return [LUT5to8[w&31],LUT5to8[(w>>5)&31],LUT5to8[(w>>10)&31]]; }
const WHIP_FIRE_PHASES = WHIP_FIRE_WORDS.map((p)=>p.map(whipWordRgb));
// Normal 0x138 CLUT (PAL_UNK_138): gray ramp. Indices 0..9 unused (black);
// 10..15 are the 6 baked grades 0x21/4A/73/9C/C6/EF as nearest BGR555 grays
// (5-bit channels 4,9,14,19,24,29). drawWhipFB must use this for flame=false
// ropes; Wave 2 unconditionally drew WHIP_FIRE_WORDS, making 0x160 persistent.
const WHIP_NORMAL_WORDS = new Uint16Array([
  0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,
  0x1084,0x2529,0x39CE,0x4E73,0x6318,0x77BD
]);
// pl_whip.c:45-50: per-segment flicker phase offsets.
const D_80155C98 = [0,2,4,6,8,10,12,14,1,3,5,7,9,11,13,15];
function whipFireOpacity(seg, g_GameTimer) {
  const angle = (((g_GameTimer >> 2) & 7) + D_80155C98[seg]) * 512;
  return (rsinF(angle) >> 6) + 0x80;
}
function whipFirePhase(g_GameTimer) { return Math.floor((g_GameTimer | 0) / 4) % 5; }
function whipRand(world) { return world.aguneaRng ? world.aguneaRng.next() : Math.floor(Math.random() * 0x8000); }
// pl_whip.c:43-44: pose-6 flame spawn timeout per segment (255 = never).
const D_80155C78 = [16,14,12,10,8,6,4,2,15,13,11,9,7,5,3,255];
// grayscale palette-0x138 ramp -> 4bpp index (PAL_UNK_138 entries 10..15).
const WHIP_GRAY_TO_INDEX = { 0x21:10, 0x4A:11, 0x73:12, 0x9C:13, 0xC6:14, 0xEF:15 };

// ------------------------------------------------------- Wave 3 fire assets
// WFW1: 24B header | CLUT 0x170 (16 u16) | CLUT 0x138 normal (16 u16) |
//       5 x 16 u16 rope fire phases | 8 x 16B frame records |
//       4 x 256B 4bpp index planes.
// Frames are DRA animset 2 poses 1..8; poses 2/4/6/8 carry frameFlags bit 1
// (native horizontal mirror, 4B758.c:437-467). Pivot is (-8,-10), CLUT 0x170,
// source tpage 0x68 -> GPU page 0x1A (x=640,y=256), u=64/80/96/112 v=32.
const WHIP_FIRE_SPRITES = (function () {
  const u = (typeof __PACK !== "undefined" && __PACK && __PACK.whipFireSprites) || null;
  if (!u || u.length < 376) return null;
  if (!(u[0] === 0x57 && u[1] === 0x46 && u[2] === 0x57 && u[3] === 0x31)) return null;
  const dv = new DataView(u.buffer, u.byteOffset, u.byteLength);
  const version = dv.getUint16(4, true);
  const frameCount = dv.getUint16(6, true);
  const tileCount = dv.getUint16(8, true);
  const tw = dv.getUint16(10, true), th = dv.getUint16(12, true);
  const clutWords = dv.getUint16(14, true);
  const phaseCount = dv.getUint16(16, true);
  const flameClutCount = dv.getUint16(18, true);
  if (version !== 1 || frameCount !== 8 || tileCount !== 4 || tw !== 16 || th !== 16 ||
      clutWords !== 16 || phaseCount !== 5 || flameClutCount !== 2) return null;
  function clutAt(off) {
    const a = new Uint16Array(16);
    for (let i = 0; i < 16; i++) a[i] = dv.getUint16(off + i * 2, true);
    return a;
  }
  const flameCluts = [clutAt(24), clutAt(56)];
  const flameClut = flameCluts[0];
  const normalClut = clutAt(88);
  const phaseOff = 120;
  const phases = [];
  for (let p = 0; p < phaseCount; p++) phases.push(clutAt(phaseOff + p * 32));
  const frameOff = phaseOff + phaseCount * 32;   // 280
  const tilesOff = frameOff + frameCount * 16;   // 408
  if (u.length < tilesOff + tileCount * 256) return null;
  const frames = [];
  for (let i = 0; i < frameCount; i++) {
    const o = frameOff + i * 16;
    frames.push({
      tile: u[o], flip: u[o + 1], pivotX: dv.getInt8(o + 2), pivotY: dv.getInt8(o + 3),
      clut: dv.getUint16(o + 4, true), tpage: dv.getUint16(o + 6, true),
      u0: u[o + 8], v0: u[o + 9], flags: dv.getUint16(o + 10, true),
      sourceOff: dv.getUint32(o + 12, true)
    });
  }
  const tiles = [];
  for (let i = 0; i < tileCount; i++) {
    tiles.push({ w: tw, h: th, plane: u.subarray(tilesOff + i * 256, tilesOff + (i + 1) * 256) });
  }
  const frameTex = frames.map((f) => {
    const base = tiles[f.tile];
    if (!f.flip) return base;
    const m = new Uint8Array(tw * th);
    for (let y = 0; y < th; y++) for (let x = 0; x < tw; x++) m[y * tw + x] = base.plane[y * tw + (tw - 1 - x)];
    return { w: tw, h: th, plane: m };
  });
  return { frames, tiles, frameTex, flameCluts, flameClut, normalClut, phases, tilesOff };
})();

// CLUT 0x170 is a 2-phase PAL_UNK_OP3 animation (DRA d_37d8.c:153-159;
// D_800D68D4 / D_800D68F4, 4 frames each). Native runtime probe f183
// (g_GameTimer 3883) is phase B. The 0x170 op runs one 4-frame step out of
// phase with the 0x160 five-phase op, hence the +1.
function whipFire170Phase(g_GameTimer) {
  return (((g_GameTimer | 0) >> 2) + 1) & 1;
}

// BP_EMBERS variant 0 is D_80154D00 (pl_blueprints.c:965-967):
// {count 8, r 0xC0, g 0x60, b 0x00, w 1, h 1, priority 4, drawMode 0x0033,
// unkA 3, flags 0x08800000}; field order is include/game.h:1743-1756. It is
// therefore 8 solid 1x1 TILE_ALT prims, RGB C0/60/00, additive ABR=1
// (DRAW_TPAGE2|DRAW_TPAGE|DRAW_UNK02|DRAW_TRANSP), priority PLAYER+4
// (pl_blueprints.c:1037-1038). unkA=3 spawns around the flame and hides after
// a 16..31 tick prim delay, but the entity's own unk7C=0x1F double decrement
// (pl_blueprints.c:1019-1033,1118-1132) destroys the whole burst on update
// tick 16, so a prim lives min(delay+1, 16). It never fades
// (pl_blueprints.c:1059-1066,1178-1185).
const _whipEmberTex = { w: 1, h: 1, plane: new Uint8Array([1]) };
function whipEmberClut(r, g, b) {
  const a = new Uint16Array(16);
  a[1] = ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10);
  return a;
}

function whipSegmentHitbox(i) {
  return i === 7 ? WHIP_HITBOX_BIG : WHIP_HITBOX;
}

// ---------------------------------------------------------------- subweapons
// PL_W_* ids (ric_shared.h:130). SUBWEAPON_DEFS rows are the extracted
// RIC.BIN table (extract_subweapons.py); see SUBWEAPON_EXTRACTED_TABLES.md.
const PL_W_NONE = 0, PL_W_DAGGER = 1, PL_W_AXE = 2, PL_W_HOLYWATER = 3, PL_W_CROSS = 4;
const PL_W_BIBLE = 5, PL_W_STOPWATCH = 6, PL_W_REBNDSTONE = 7, PL_W_VIBHUTI = 8, PL_W_AGUNEA = 9;
const SUBWEAPON_NAMES = ["none", "dagger", "axe", "holy_water", "cross", "bible", "stopwatch", "rebound_stone", "vibhuti", "agunea"];
// subweapon_params[container params] -> prize itemId (e_subweapon_container.h:22);
// ITEM_TO_PLW[itemId] -> PL_W_* (aluric_subweapons_idx in e_collect.h:105).
const CONTAINER_SUBWEAPON_PARAMS = [22, 20, 16, 14, 19, 21, 15, 17, 18];
const ITEM_TO_PLW = { 14: 1, 15: 2, 16: 4, 17: 3, 18: 6, 19: 5, 20: 7, 21: 8, 22: 9 };
const PLW_TO_ITEM = { 1: 14, 2: 15, 3: 17, 4: 16, 5: 19, 6: 18, 7: 20, 8: 21, 9: 22 };
// Native EntitySubWeaponContainer: hitboxWidth 14, hitboxHeight 32,
// hitboxOffY -0x38 (src/st/e_subweapon_container.h:49-53). HitDetection
// stores hitboxWidth/Height as half-extents (src/st/collision.h:271-293),
// so the native half-extents are 14 and 32.
const CONTAINER_HITBOX = { halfW: 14, halfH: 32, offY: -0x38 };
const SHARDS_9 = [[0,-87,3,false],[-10,-70,7,true],[-11,-55,6,false],[7,-74,7,true],[10,-60,6,true],[-9,-39,5,false],[8,-41,4,false],[2,-49,5,true],[0,-66,7,true]];
const INITIAL_HEARTS = 99; // SotN Richter hard cap (hud-demo); costs deduct per extracted table.

// ---------------------------------------------------------------- projectiles
// Projectile sprite map (session5 wiring of session4 extraction).
// Source: session4/subweapon_sprites/PROJECTILE_EXTRACTION.md +
// projectile_manifest.json (GT4 tpage literals in src/ric/*, see
// extract_projectiles.py). Each entry is {file, w, h} or null when the
// source prim has no texture (PRIM_LINE_G2 / PRIM_TILE / PRIM_G4 solid).
// Draw sizes are the manifest drawn_size (engine quad), not the raw PNG
// crop. Rotation: axe/cross spin by pr.angle (0x1000 per turn, matching
// rcos/rsin in pl_subweapons.c); dagger is drawn rotated 90deg as the
// FLYING prim does (texture 8x24 -> quad 24x8, pl_subweapons.c:484-487);
// flame cycles 8 variants; crash cloud cycles DRA14 poses 1-13.
const PROJECTILE_SPRITES = {
  // normals (PL_W 1-9)
  [PL_W_DAGGER]: { file: __ASSET.file("assets/subweapon_sprites/proj_dagger.png").split("/").pop(), w: 24, h: 8 }, // C1: 24x8 drawn size only; rotation/CLUT via DAGGER_ROT_FILES (no rotate:"dagger").
  [PL_W_AXE]: { file: __ASSET.file("assets/subweapon_sprites/proj_axe_red.png").split("/").pop(), filePurple: __ASSET.file("assets/subweapon_sprites/proj_axe_purple.png").split("/").pop(), w: 22, h: 42, rotate: "angleBase" },
  [PL_W_HOLYWATER]: { file: __ASSET.file("assets/subweapon_sprites/proj_vial.png").split("/").pop(), w: 8, h: 8 },
  11: { file: __ASSET.file("assets/subweapon_sprites/proj_flame.png").split("/").pop(), w: 16, gt4Prim: true }, // N3 E008: 4-quad GT4 prim raster (drawHolyWaterPrims); no billboard/cycle/h — w16 is the quad width (pl_subweapon_holywater.c:558-565)
  [PL_W_CROSS]: { file: __ASSET.file("assets/subweapon_sprites/proj_cross.png").split("/").pop(), fileDim: __ASSET.file("assets/subweapon_sprites/proj_cross_1b1.png").split("/").pop(), w: 24, h: 24, rotate: "angle" }, // N4-cross CV2: file=0x1B0 bake (byte-identical to proj_cross_1b0.png / existing proj_cross.png); fileDim=0x1B1 bake. Swap by ((tick>>1)&1), root only (:348-352). 0x1B1 is dim-blue, NOT white.
  104: { files: [__ASSET.file("assets/subweapon_sprites/proj_cross_spark_b0_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b1_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b2_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b3_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b4_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b5_1b0.png").split("/").pop()], file: __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b0_1b0.png").split("/").pop(), w: 12, h: 12 }, // N4-cross CV3: E04 GT4 (func_80169C10, tpage 0x1A solid 0x1B0). files=b0..b5 uv rows; drawn 12x12 (b0<3) / 8x8 (b0>=3) via crossSparkFile (func_8015FDB0 offset 6/4). Generic timer cycle bypassed in draw().
  106: { file: __ASSET.file("assets/subweapon_sprites/proj_cross_trail.png").split("/").pop(), w: 24, h: 24, rotate: "angle" }, // N4-cross CV4: E06 dim silhouette, solid 0x1B0 (byte-identical to proj_cross_trail_1b0.png; 144px single idx13 (65,148,255)). trail_1b1 (16,74,180) is comparison-only and MUST NOT be drawn (:422).
  // NOTE: weaponId 105 (E05 BP_EMBERS RicEntityHitByCutBlood, TILE_ALT) intentionally has NO entry here. It is a shared non-textured TILE_ALT shadow (props D_80154D60 variant 6), not E04 GT4. Its null-fallback currently draws vx-directed bars; that residual is documented in SOLVED.md as out-of-scope (N4 GT4/trail scope). Do NOT conflate 105 with 104.
  [PL_W_BIBLE]: { file: __ASSET.file("assets/subweapon_sprites/proj_bible.png").split("/").pop(), w: 16, h: 24 },
  154: { file: __ASSET.file("assets/subweapon_sprites/proj_bible_page.png").split("/").pop(), w: 16, h: 16 }, // bible trail page E54 (GT4 tpage 0x1C clut 0x19D, 100+54 synthetic wid)
  [PL_W_STOPWATCH]: { file: __ASSET.file("assets/subweapon_sprites/proj_stopwatch.png").split("/").pop(), w: 16, h: 24, custom: "stopwatch" }, // E55 custom draw (rotated/offset body + digits/strip); file kept for loadProj, draw() bypasses generic path
  [PL_W_REBNDSTONE]: null, // UNKNOWN_NO_TEXTURE: PRIM_LINE_G2 x16 grey
  [PL_W_VIBHUTI]: null, // UNKNOWN_NO_TEXTURE: PRIM_TILE_ALT solid tiles
  [PL_W_AGUNEA]: null, // UNKNOWN_NO_TEXTURE (normal shot): PRIM_LINE_G2
  // crashes (SUBWEAPON_DEFS crashIds)
  20: { file: __ASSET.file("assets/subweapon_sprites/proj_crash_axe.png").split("/").pop(), filePurple: __ASSET.file("assets/subweapon_sprites/proj_axe_purple.png").split("/").pop(), w: 22, h: 42, rotate: "angleBase" }, // spiral axe (C2 SOLVED P0: repointed at existing identical bakes EEE…(red) + 90A…(purple) since proj_crash_axe_red/purple.png absent; P0 copy of crash pair into assets/ keeps crash names explicit at merge — see SOLVED.md)
  21: { file: __ASSET.file("assets/subweapon_sprites/proj_dagger.png").split("/").pop(), w: 24, h: 8 }, // thousand edge (C1: same 24x8 dagger bakes as PL_W_DAGGER).
  12: { file: __ASSET.file("assets/subweapon_sprites/proj_crash_cross_beam.png").split("/").pop(), w: 96, h: 160 }, // C4 SOLVED: E012 beam ONLY (split from E013). Unreached for ENT_CRASH_CROSS_BEAM (46-quad GT4 branch in draw() `continue`s first) and never for ENT_CRASH_CROSS (stretched-column branch `continue`s first). Kept as a named fallback / atlas reference; the old shared-sprite entanglement (both entities drawing this 96x160 stamp) is removed.
  26: { file: __ASSET.file("assets/subweapon_sprites/proj_crash_bible.png").split("/").pop(), file19F: __ASSET.file("assets/subweapon_sprites/proj_crash_bible_19f.png").split("/").pop(), w: 16, h: 24 }, // bible crash book
  16: null, // hydro storm: PRIM_LINE_G2 x32 rain, no texture
  24: { files: [__ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f1.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f3.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f4.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f5.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f6.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f7.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f8.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f9.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f10.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f11.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f12.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud_f13.png").split("/").pop()], file: __ASSET.file("assets/subweapon_sprites/proj_vibhuti_crash_cloud.png").split("/").pop(), w: 40, h: 32, cycle: 3 }, // vibhuti crash clouds (PL_W_CRASH_VIBHUTI 24)
  25: null, // rebound crash: PRIM_LINE_G2 + PRIM_G4, no texture
  27: null, // stopwatch crash: no hitbox, lightning flash only
  28: null, // agunea crash (PL_W_28): flash + 8 lightning bolts drawn as FX, no single sprite
  132: null, // C4 SOLVED: E032 crash-cross particles (ENT 32, wid 132) have no single sprite; the 32 GT4 prims (tpage 0x1A, clut 0x1B0) are drawn by the E032 GT4 branch in draw(). Explicit null (not a missing key) so projectileSpriteFor() has a defined no-texture result; the prim branch intercepts before the generic null/magenta path.
};
// Pure lookup for tests + draw(): returns sprite entry or null.
// Crash cross column + stopwatch circle are overlays drawn in draw().
function projectileSpriteFor(pr) {
  if (!pr) return null;
  return PROJECTILE_SPRITES[pr.weaponId] || null;
}
// --- C4 Grand Cross solved (pl_subweapon_cross.c / pl_crash_cross.c) ---
// E012 beam atlas: F_GAME2 page 16 bbox [56,8,64,104] baked per CLUT (manifest.json atlas).
// Per-quad CLUT is (row flags & 0xF) + 0x1A0: 0x1AD row 0 only, 0x1AE rows 1-29, 0x1AF rows 30-45.
// Indices are identical across the three bakes; only the palette differs. Do NOT retune to 0x15/0x1F/0x2F (low nibbles of row flags, not a palette id).
const CRASH_CROSS_BEAM_BBOX = { x: 56, y: 8, w: 64, h: 104 }; // page-16 bbox covering all 46 D_8015635C rects (x56..120, y8..112)
const CRASH_CROSS_BEAM_ATLAS_FILES = {
  0x1AD: __ASSET.file("assets/subweapon_sprites/proj_crash_cross_beam_64x104_1ad.png").split("/").pop(),
  0x1AE: __ASSET.file("assets/subweapon_sprites/proj_crash_cross_beam_64x104_1ae.png").split("/").pop(),
  0x1AF: __ASSET.file("assets/subweapon_sprites/proj_crash_cross_beam_64x104_1af.png").split("/").pop(),
};
function crashCrossBeamAtlasFile(clut) {
  return CRASH_CROSS_BEAM_ATLAS_FILES[(clut | 0) & 0xFFFF] || CRASH_CROSS_BEAM_ATLAS_FILES[0x1AE];
}
// E032 particles: page-8 uv_anim rows b0..b5 at clut 0x1B0 (pl_blueprints.c uv_anim_801548F4).
// Same texels as N4 E04; drawn box differs: E032 half 8/4 (16x16/8x8) vs N4 half 6/4.
const CRASH_CROSS_PARTICLE_FILES = [
  __ASSET.file("assets/subweapon_sprites/proj_crash_cross_particle_b0_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_crash_cross_particle_b1_1b0.png").split("/").pop(),
  __ASSET.file("assets/subweapon_sprites/proj_crash_cross_particle_b2_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_crash_cross_particle_b3_1b0.png").split("/").pop(),
  __ASSET.file("assets/subweapon_sprites/proj_crash_cross_particle_b4_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_crash_cross_particle_b5_1b0.png").split("/").pop(),
];
function crashCrossParticleForPrim(prim) {
  const b0 = Math.max(0, Math.min(5, (prim && prim.b0) | 0));
  return { file: CRASH_CROSS_PARTICLE_FILES[b0], b0, size: b0 < 3 ? 16 : 8 }; // drawn 16x16 (b0<3) / 8x8 (b0>=3), pl_subweapon_cross.c:522-526
}
// Affine mapping (u,v) page-UV -> (x,y) screen for one GT4 quad, from the recorded
// corners 0,1,2 (x = a*u+b*v+e, y = c*u+d*v+f). Exact when the projected quad is a
// parallelogram (affine projection of a planar rectangle); E012 perspective residue
// is small (vector z +-4 vs trans depth ~384). Returns null when degenerate.
function crashCrossAffineForQuad(prim) {
  if (!prim) return null;
  const u0 = prim.u0, v0 = prim.v0, u1 = prim.u1, v1 = prim.v1, u2 = prim.u2, v2 = prim.v2;
  const x0 = prim.x0, y0 = prim.y0, x1 = prim.x1, y1 = prim.y1, x2 = prim.x2, y2 = prim.y2;
  if ([u0, v0, u1, v1, u2, v2, x0, y0, x1, y1, x2, y2].some((n) => n == null || !isFinite(n))) return null;
  const det = u0 * (v1 - v2) + u1 * (v2 - v0) + u2 * (v0 - v1);
  if (!det) return null;
  const ax = (x0 * (v1 - v2) + x1 * (v2 - v0) + x2 * (v0 - v1)) / det;
  const bx = (u0 * (x1 - x2) + u1 * (x2 - x0) + u2 * (x0 - x1)) / det;
  const ex = (u0 * (v1 * x2 - v2 * x1) + u1 * (v2 * x0 - v0 * x2) + u2 * (v0 * x1 - v1 * x0)) / det;
  const cy = (y0 * (v1 - v2) + y1 * (v2 - v0) + y2 * (v0 - v1)) / det;
  const dy = (u0 * (y1 - y2) + u1 * (y2 - y0) + u2 * (y0 - y1)) / det;
  const fy = (u0 * (v1 * y2 - v2 * y1) + u1 * (v2 * y0 - v0 * y2) + u2 * (v0 * y1 - v1 * y0)) / det;
  if (![ax, bx, ex, cy, dy, fy].every(isFinite)) return null;
  const us = [prim.u0, prim.u1, prim.u2, prim.u3].filter((n) => n != null);
  const vs = [prim.v0, prim.v1, prim.v2, prim.v3].filter((n) => n != null);
  if (us.length < 4 || vs.length < 4) return null;
  return { a: ax, b: bx, c: cy, d: dy, e: ex, f: fy, uMin: Math.min(...us), uMax: Math.max(...us), vMin: Math.min(...vs), vMax: Math.max(...vs) };
}
// --- N1 dagger solved (H2/H4): dual-CLUT pre-rotated bakes ---
// FLYING quad is 24x8 (pl_subweapons.c:541-555) displaying the 8x24 texture
// rotated onto it. Texture top (tip, v=0) must land on sign(vx) x.
// tipLeft bake = CCW = -PI/2 (texture (0,-1) -> (-1,0)); tipRight = CW = +PI/2.
// Opaque bakes (alpha 255): flying GT4 drawMode is 0x02 (no DRAW_TRANSP), so
// GPU does not force 50% blending; *_psx50.png (alpha 127) is an extractor artefact.
// CLUT bank = ((tick>>1)&1)+0x1AB == pr.quads[0].clut (pl_subweapons.c:557).
const DAGGER_ROT_FILES = {
  tipLeftAb: __ASSET.file("assets/subweapon_sprites/dagger_rot_tiplef_1ab_opaque.png").split("/").pop(),
  tipLeftAc: __ASSET.file("assets/subweapon_sprites/dagger_rot_tiplef_1ac_opaque.png").split("/").pop(),
  tipRightAb: __ASSET.file("assets/subweapon_sprites/dagger_rot_tipright_1ab_opaque.png").split("/").pop(),
  tipRightAc: __ASSET.file("assets/subweapon_sprites/dagger_rot_tipright_1ac_opaque.png").split("/").pop(),
};
function daggerSpriteFile(pr, tick) {
  const tipLeft = (pr && pr.vx < 0);
  const clutBit = ((Number(tick) >> 1) & 1);
  return tipLeft
    ? (clutBit ? DAGGER_ROT_FILES.tipLeftAc : DAGGER_ROT_FILES.tipLeftAb)
    : (clutBit ? DAGGER_ROT_FILES.tipRightAc : DAGGER_ROT_FILES.tipRightAb);
}
// --- N4-cross solved (pl_subweapon_cross.c): CLUT flicker + E04 GT4 ---
// Root flicker (:348-352): ((g_GameTimer>>1)&1) ? PAL_UNK_1B0 : PAL_UNK_1B1, root only.
// world.tick is the g_GameTimer stand-in (same as axeQuads/daggerPrims). 2-frame period.
// Identical indices (204px, idx hist 0:372 10:16 11:16 12:24 13:12 14:60 15:76); only CLUT changes.
// 0x1B0 bright: outline (8,8,172), bright (8,8,255), (16,82,255), (65,148,255), (139,180,238), core (238,238,255).
// 0x1B1 dim-blue: (8,8,82), (8,8,148), (8,8,164), (16,74,180), (16,98,197), (65,131,205). NOT white; "pale/white" in aesthetics PATCH is the 280px blend at f92.
function crossRootFile(spec, tick) {
  if (!spec || !spec.fileDim) return spec ? spec.file : null;
  return (((Number(tick) || 0) >> 1) & 1) ? spec.file : (spec.fileDim || spec.file);
}
// E04 GT4 uv_anim rows (pl_blueprints.c:139-145 uv_anim_801548F4, bytes/uv_anim_801548F4.bin).
// Row b0: texels 16x16 (u1-u0=16, v2-v0=16), page 8; drawn half 6 (12x12) if b0<3 else 4 (8x8) (func_8015FDB0 offset). b1 parity advances b0 every 2nd frame (:183-186); b0 wraps 6->0 => destroy.
// Age is factory age (world.tick - factoryTick), NOT (life/timer) which counts down. Lifetime 12 ticks (lifeByEid[4]=12) = 6 rows x 2 ticks.
const CROSS_SPARK_FILES = [__ASSET.file("assets/subweapon_sprites/proj_cross_spark_b0_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b1_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b2_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b3_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b4_1b0.png").split("/").pop(), __ASSET.file("assets/subweapon_sprites/proj_cross_spark_b5_1b0.png").split("/").pop()];
const CROSS_SPARK_HALF = [6, 6, 6, 4, 4, 4];
function crossSparkFile(pr, tick) {
  const ft = (pr && typeof pr.factoryTick === "number") ? pr.factoryTick : 0;
  const age = Math.max(0, (Number(tick) || 0) - ft);
  const b0 = Math.floor(age / 2) % 6;
  return { file: CROSS_SPARK_FILES[b0], b0, size: (b0 < 3 ? 12 : 8), half: CROSS_SPARK_HALF[b0] };
}
// --- N5 Bible solved (constant-alpha fade; 319C4.c:1995-2037,2020,2028,2035) ---
// Native E54 trail: spawn unk7E=0x60 (96), -8/f through 7 visible steps
// (96,88,80,72,64,56,48), PCOL(prim)=unk7E sets vertex RGB=unk7E; DRAW_COLORS
// modulates texel RGB by unk7E/128 while CLUT 0x19D baked alpha stays 127
// (constant ~0.498 = 127/255 every age). V11 double-fade (globalAlpha=trailAlpha/0x80
// over baked a=127) gave eff alpha 0.3735->0.1868. Solved: draw pre-baked
// RGB*=unk7E/128 images at globalAlpha=1 so eff alpha stays 127/255 at every age.
// Copy these 7 PNGs from v11-fullframe/extraction/N5-bible/ into
// assets/subweapon_sprites/ alongside proj_bible_page.png (file://: Image src only,
// no fetch, no getImageData/readback). Cadence/life/+-8 quad untouched.
const BIBLE_PAGE_BAKE_FILES = [
  __ASSET.file("assets/subweapon_sprites/proj_bible_page_unk7e_60.png").split("/").pop(), // 0x60=96 newest
  __ASSET.file("assets/subweapon_sprites/proj_bible_page_unk7e_58.png").split("/").pop(), // 0x58=88
  __ASSET.file("assets/subweapon_sprites/proj_bible_page_unk7e_50.png").split("/").pop(), // 0x50=80
  __ASSET.file("assets/subweapon_sprites/proj_bible_page_unk7e_48.png").split("/").pop(), // 0x48=72
  __ASSET.file("assets/subweapon_sprites/proj_bible_page_unk7e_40.png").split("/").pop(), // 0x40=64
  __ASSET.file("assets/subweapon_sprites/proj_bible_page_unk7e_38.png").split("/").pop(), // 0x38=56
  __ASSET.file("assets/subweapon_sprites/proj_bible_page_unk7e_30.png").split("/").pop(), // 0x30=48 oldest
];
const BIBLE_PAGE_BAKE_ALPHA = 127 / 255; // ~0.498 constant (CLUT 0x19D)
function biblePageFileForTrail(pr) {
  const a = (pr && pr.trailAlpha !== undefined ? pr.trailAlpha : 0x60) | 0;
  const clamped = Math.max(0x30, Math.min(0x60, a));
  const idx = Math.max(0, Math.min(6, (((0x60 - clamped) / 8) | 0)));
  return BIBLE_PAGE_BAKE_FILES[idx];
}

// ---------------------------------------------------------------- world
const LEVEL = {
  width: 1920,
  height: 540,
  groundTop: 460, // feet line (origin y = groundTop - FEET_DY when resting)
  solids: [
    { x: 0, y: 460, w: 1920, h: 80 },    // ground
    { x: 650, y: 395, w: 420, h: 20 },   // raised platform (top 65px above ground, reachable with the 70px jump)
    { x: -40, y: 0, w: 40, h: 540 },     // left wall
    { x: 1920, y: 0, w: 40, h: 540 },    // right wall
  ],
};

function createPlayer(x, y) {
  return {
    x, y, vx: 0, vy: 0,
    facing: 1, // +1 right, -1 left
    facingLeft: 0, palette: PAL_RICHTER, animCurFrame: 1, zPriority: 148, // true PLAYER fields for afterimage capture (pl_utils.c Init reads these)
    damagePalette: PAL_RICHTER, plT2: 0, plT4: 0, enableColorBlend: false,
    cbCorners: [{ r: 0x60, g: 0x60, b: 0x60 }, { r: 0x60, g: 0x60, b: 0x60 }, { r: 0x60, g: 0x60, b: 0x60 }, { r: 0x60, g: 0x60, b: 0x60 }],
    blendMode: 0,
    state: "stand",
    animKey: "stand", animStep: 0, animTime: 0, animEnded: false,
    stepS: 0, unk46: 0, unk44: 0,
    grounded: false, wasGrounded: true,
    landVy: 0, landVx: 0,
    runTimer: 0, doubleTapTimer: 0, doubleTapDir: 0,
    jumpHeld: false,
    jumpAge: 0, comboTimer: 0, bladeStage: 0, bladeTimer: 0, specialHitDone: false,
    comboButtons: [{buttonsCorrect:0,timer:0},{buttonsCorrect:0,timer:0}], _padHeldPrev: 0,
    hearts: INITIAL_HEARTS, heartsMax: INITIAL_HEARTS, subWeapon: PL_W_NONE,
    unk4E: 0, unk72: false, poisonTimer: 0, flameCircleDone: false, plT10: 0, plT12: 0, plT3: 0, throwTimer: 0,
    plTInvincible: 0, plTInvincibleScene: 0, plTAfterImageDisable: 0, // Session14 PL_T_INVINCIBLE / _SCENE / _AFTERIMAGE_DISABLE
    tick: 0,
  };
}

function createWhip(player, world) {
  const segs = [];
  const hand = handAnchor(player);
  // pl_setstep.c:266-275: poisoned is read from PL_T_POISON at FACTORY time;
  // FACTORY(BP_WHIP, poisoned) puts 0x100 into every child's params. The
  // per-attack flame flag is therefore frozen for the rope's whole lifetime.
  const flame = (player.poisonTimer || 0) > 0;
  for (let i = 0; i < WHIP_SEGMENTS; i++) {
    segs.push({
      x: hand.x, y: hand.y, vx: 0, vy: 0, px: hand.x, py: hand.y, hit: 0, seg: i,
      fx: Math.round(hand.x * 65536), fy: Math.round(hand.y * 65536),
      pfx: Math.round(hand.x * 65536), pfy: Math.round(hand.y * 65536),
      palette: flame ? WHIP_FIRE_PALETTE : 0x138,
      opacity: (flame && i !== 7) ? whipFireOpacity(i, (world && world.g_GameTimer) || 0) : 0x80,
      blend: (flame && i !== 7) ? 0x30 : 0,
      unk8C: 0x500
    });
  }
  // Native RicEntityWhip keeps per-rope state in entity fields. `step: 2` is
  // the normal attack; pl_whip.c:88-99 forces it to 1 on brandish entry.
  return { segs, life: animTotalTicks(player.animKey) + WHIP_LIFE_EXTRA, active: true, tick: 0,
    step: 2, unk88: 0, unk8C: 0x500, unk84: 0, aim: 0, unkA6: 0,
    flame, palette: flame ? WHIP_FIRE_PALETTE : 0x138,
    flameSpawned: new Array(WHIP_SEGMENTS).fill(false),
    brandishArmed: new Array(WHIP_SEGMENTS).fill(0) };
}

// pl_whip.c:246-251 / 371-376 -> BP_20 -> entity 19 func_80161EF8
// (pl_blueprints.c:1309-1332): 8 animation frames x 2 ticks (life 16),
// velocityY = (rand() & 0x3FFF) - 0x10000 in 16.16, FLAG_POS_PLAYER_LOCKED,
// z PLAYER+4. On pose 6 (1-based) with poseTimer==1 and rand()&1 it spawns
// BP_EMBERS (entity 5, RicEntityHitByCutBlood variant 0 = D_80154D00: 8 x
// 1x1 TILE_ALT, RGB C0/60/00, unkA=3 spread/velocity/delay, additive; no fade).
function spawnWhipFlame(world, seg, i) {
  const rng = world.aguneaRng;
  const r = rng ? rng.next() : Math.floor(Math.random() * 0x4000);
  if (!world.whipFire) world.whipFire = [];
  const fx = (seg.fx != null) ? seg.fx : Math.round(seg.x * 65536);
  const fy = (seg.fy != null) ? seg.fy : Math.round(seg.y * 65536);
  world.whipFire.push({
    fx, fy, x: fx >> 16, y: fy >> 16,
    vy: (r & 0x3FFF) - 0x10000,
    t: 0, life: 16, seg: i, emberDone: false, rng: r,
    animFrame: 0, frameTicks: 2, sprite: 'whipFire0'
  });
}
function updateWhipFire(world) {
  if (world.whipFire && world.whipFire.length) {
    for (let i = world.whipFire.length - 1; i >= 0; i--) {
      const f = world.whipFire[i];
      // The BP_20 step 1 creates BP_EMBERS before its own posY update
      // (pl_blueprints.c:1320-1326), so the ember anchor is the pre-move
      // 16.16 position for this tick.
      const prevFy = f.fy;
      f.fy = (f.fy + f.vy) | 0;
      f.y = f.fy >> 16;
      f.t++;
      f.animFrame = Math.min(7, Math.floor(f.t / 2));
      f.sprite = 'whipFire' + f.animFrame;
      // Entity 19 pose 6 / poseTimer 1. Engine animFrame is 0-based, so the
      // 1-based native pose 6 is animFrame 5 (pl_blueprints.c:1320-1325).
      if (!f.emberDone && f.animFrame === 5 && (f.t & 1) === 1) {
        f.emberDone = true;
        const rng = world.aguneaRng;
        const r = rng ? rng.next() : Math.floor(Math.random() * 2);
        if (r & 1) {
          if (!world.whipEmbers) world.whipEmbers = [];
          for (let k = 0; k < 8; k++) {
            // D_80154D00 unkA=3, step 0 (pl_blueprints.c:1059-1066):
            //   posX = flameX + (rand()&0xF) - 7      -> -7..+8
            //   posY = flameY - (rand()&0xF)          -> -15..0
            //   velocityY = FIX(-0.75) - (rand()&0x7FFF)
            //   velocityX = parent->velocityX; BP_20 sets no velocityX -> 0
            //   delay = (rand()&0xF) + 0x10           -> 16..31
            const j1 = rng ? rng.next() : Math.floor(Math.random() * 0x8000);
            const j2 = rng ? rng.next() : Math.floor(Math.random() * 0x8000);
            const j3 = rng ? rng.next() : Math.floor(Math.random() * 0x8000);
            const j4 = rng ? rng.next() : Math.floor(Math.random() * 0x8000);
            const ex = (f.fx >> 16) + (j1 & 0xF) - 7;
            const ey = (prevFy >> 16) - (j2 & 0xF);
            world.whipEmbers.push({
              fx: ex << 16, fy: ey << 16, x: ex, y: ey,
              vx: 0, vy: -49152 - (j3 & 0x7FFF), // FIX(-0.75) = -49152
              w: 1, h: 1, delay: (j4 & 0xF) + 0x10, cap: 16, hidden: false,
              t: 0, seg: f.seg, r: 0xC0, g: 0x60, b: 0x00
            });
          }
        }
      }
      if (f.t >= f.life) world.whipFire.splice(i, 1);
    }
  }
  if (world.whipEmbers && world.whipEmbers.length) {
    for (let i = world.whipEmbers.length - 1; i >= 0; i--) {
      const e = world.whipEmbers[i];
      // BP_EMBERS step 0 only allocates the prims. Each later tick applies
      // posY += velocityY and hides the prim when --delay < 0
      // (pl_blueprints.c:1178-1185). unkA=3 has no colour/fade update and no
      // horizontal movement, so r/g/b and fx stay at their spawn values.
      // The entity itself decrements ext.et_8011E4BC.unk7C twice per tick
      // (0x1F and a switch fallthrough, pl_blueprints.c:1019-1033,1118-1132),
      // so DestroyEntity fires on update tick 16: the whole burst is capped at
      // 16 ticks and each prim lives min(delay+1, 16).
      if ((e.t | 0) === 0) { e.t = 1; continue; }
      e.fy = (e.fy + e.vy) | 0;
      e.y = e.fy >> 16;
      e.t++;
      if (e.cap == null) e.cap = 16;
      e.cap--;
      if (--e.delay < 0) e.hidden = true;
      if (e.cap <= 0) e.hidden = true;
      if (e.hidden) world.whipEmbers.splice(i, 1);
    }
  }
}


// Stage-2 5-bit whip rope. Native draws the rope through the entity GT4
// renderer into the same fb5 as the body; do NOT composite it on the 8-bit
// canvas. PSXRaster applies the native per-channel ModTexel + ABR=1 math.
const _whipPlaneCache = new Map();
function whipPlane(img) {
  if (!img || !img.complete || !img.naturalWidth) return null;
  const key = img.src || "";
  if (_whipPlaneCache.has(key)) return _whipPlaneCache.get(key);
  try {
    const c = document.createElement("canvas");
    c.width = img.naturalWidth; c.height = img.naturalHeight;
    const g = c.getContext("2d");
    g.drawImage(img, 0, 0);
    const d = g.getImageData(0, 0, c.width, c.height).data;
    const plane = new Uint8Array(c.width * c.height);
    for (let i = 0; i < plane.length; i++) {
      if (!d[i * 4 + 3]) { plane[i] = 0; continue; }
      const idx = WHIP_GRAY_TO_INDEX[d[i * 4]];
      plane[i] = (idx === undefined) ? 0 : idx;
    }
    const tex = { w: c.width, h: c.height, plane };
    _whipPlaneCache.set(key, tex);
    return tex;
  } catch (e) { _whipPlaneCache.set(key, null); return null; }
}
function drawWhipFB(fb, world, cameraX, cameraY, effectPages, img30, img31) {
  const w = world.whip;
  if (!w || !w.active || !fb || !globalThis.PSXRaster) return false;
  const flame = !!w.flame;
  const phase = whipFirePhase((world.g_GameTimer | 0));
  const clut = flame ? new Uint16Array(WHIP_FIRE_WORDS[phase % 5]) : WHIP_NORMAL_WORDS;
  const t30 = whipPlane(img30), t31 = whipPlane(img31);
  for (let i = 0; i < w.segs.length; i++) {
    const s = w.segs[i];
    const tex = i === 7 ? t31 : t30;
    if (!tex) continue;
    const sx = Math.floor(s.x - cameraX), sy = Math.floor(s.y - cameraY);
    const verts = [
      { x: sx - 3, y: sy - 3, u: 0, v: 0 },
      { x: sx + 5, y: sy - 3, u: 8, v: 0 },
      { x: sx - 3, y: sy + 5, u: 0, v: 8 },
      { x: sx + 5, y: sy + 5, u: 8, v: 8 }
    ];
    const o = (i === 7) ? 0x80 : (s.opacity | 0);
    const colors = [{ r: o, g: o, b: o }, { r: o, g: o, b: o }, { r: o, g: o, b: o }, { r: o, g: o, b: o }];
    globalThis.PSXRaster.drawGT4(fb, tex, clut, verts, colors,
      { colors: true, abe: flame ? (i !== 7) : false, abr: flame ? 1 : 0, clutStp: true, maskUV: true });
  }
  return true;
}
// BP_20 flames: 16x16 opaque GT4 at (posX-8, posY-10), frame = floor(t/2),
// CLUT 0x170, z PLAYER+4. Poses 2/4/6/8 use the pre-mirrored plane.
function drawWhipFireFB(fb, world, cameraX, cameraY) {
  const S = WHIP_FIRE_SPRITES;
  if (!S || !fb || !globalThis.PSXRaster) return false;
  const list = world.whipFire || [];
  for (let i = 0; i < list.length; i++) {
    const f = list[i];
    const tex = S.frameTex[Math.min(7, Math.floor((f.t | 0) / 2))];
    if (!tex) continue;
    const fx = ((f.fx != null ? (f.fx >> 16) : Math.floor(f.x))) - cameraX;
    const fy = ((f.fy != null ? (f.fy >> 16) : Math.floor(f.y))) - cameraY;
    const verts = [
      { x: fx - 8, y: fy - 10, u: 0, v: 0 },
      { x: fx + 8, y: fy - 10, u: 16, v: 0 },
      { x: fx - 8, y: fy + 6, u: 0, v: 16 },
      { x: fx + 8, y: fy + 6, u: 16, v: 16 }
    ];
    const clut = S.flameCluts[whipFire170Phase(world.g_GameTimer | 0)];
    globalThis.PSXRaster.drawGT4(fb, tex, clut, verts, null,
      { abe: false, clutStp: true });
  }
  return true;
}

// BP_EMBERS: 8 x solid 1x1 TILE_ALT, additive (ABR=1), priority PLAYER+4
// (D_80154D00: w/h 1, priority 4, drawMode 0x0033; pl_blueprints.c:965-967,
// 1037-1038). Each visible ember is exactly one native 5-bit pixel.
function drawWhipEmbersFB(fb, world, cameraX, cameraY) {
  if (!fb || !globalThis.PSXRaster) return false;
  const list = world.whipEmbers || [];
  for (let i = 0; i < list.length; i++) {
    const e = list[i];
    // unkA=3 hides the prim when delay expires (DRAW_HIDE); hidden prims are
    // not rendered and have no colour fade to apply.
    if (e.hidden) continue;
    const r = e.r | 0, g = e.g | 0, b = e.b | 0;
    const x = ((e.fx != null ? (e.fx >> 16) : Math.floor(e.x))) - cameraX;
    const y = ((e.fy != null ? (e.fy >> 16) : Math.floor(e.y))) - cameraY;
    const verts = [
      { x: x, y: y, u: 0, v: 0 },
      { x: x + 1, y: y, u: 1, v: 0 },
      { x: x, y: y + 1, u: 0, v: 1 },
      { x: x + 1, y: y + 1, u: 1, v: 1 }
    ];
    // Native PRIM_TILE_ALT is untextured solid colour with DRAW_TRANSP (bit 9)
    // and ABR=1 in drawMode 0x0033, so the B+F add applies to the whole 1x1
    // tile. PSXRaster only blends texels whose CLUT word has STP set; force STP
    // for this solid prim (the CLUT word stays the pure 5-bit C0/60/00 colour).
    globalThis.PSXRaster.drawGT4(fb, _whipEmberTex, whipEmberClut(r, g, b), verts, null,
      { abe: true, abr: 1, clutStp: true, stp: true });
  }
  return true;
}
function createEnemy() {
  // Training entity origin is explicit and independent of its collision box.
  // hitEffect: prototype stand-in for the damage source's element word
  // (native PLAYER.hitParams & ~0x1F, pl_main.c:546-547). 0 = no element, which
  // is the pre-P5 behaviour (PAL_CC_RED_EFFECT_A / 6f / 0x53 blink).
  return { x: 960, y: 440, cx: 960, bottom: 460, halfW: 8, halfH: 20, hp: 3, maxHp: 3,
    entityId: 1, hitboxState: 2, flash: 0, respawn: 0, dead: false, hitEffect: 0 };
}

// ---------------------------------------------- Session18 HURTBOX (default-on)
// Damage-test hazard: a visible box on the far side of the training room that
// cycles the native damage elements on a world.tick timer. It is created by
// every createWorld(), so it is present on a normal demo.html load with no
// query string and no key press. F2 is an optional hide/show for screenshots
// of the rest of the demo; it never changes the default (visible + active).
// While hidden no entity is created or updated, so the pre-patch demo path is
// restored exactly. F2 is a UI toggle only; the hazard is not a gameplay gate.
//
// Cycle (deterministic, purely from world.tick; 120 ticks = 2 s at 60 Hz):
//   [0,120)   FIRE     E31 0x43 row 3   palette 0x160 16f
//   [120,240) CUT      E31 0x44 row 4   palette 0x166 16f
//   [240,360) THUNDER  E31 0x46 row 6   palette 0x120  6f (no tint)
//   [360,480) DARK     E31 0x56 row 22  palette 0x164 16f (ABR-2 row)
//   [480,600) HOLY     E31 0x57 row 23  palette 0x168  8f
//   [600,720) ICE      no E31; P5 PL_T_2 0x169 12f
//   [720,840) GENERIC  E31 0x53 row 19  palette 0x166  6f
// All rows/palettes are the P2 table (pl_steps.c:495-658) and the P5 PL_T_2
// model. Layout uses the existing LEVEL ground (460) and the empty far-right
// floor, so the room itself is not modified.
const HURTBOX_CYCLE_TICKS = 120;
const HURTBOX_COOLDOWN_TICKS = 45; // hit-to-hit interval while standing inside
const HURTBOX_X = 1740;            // centre, far right of the 1920-wide stage
const HURTBOX_Y = 460;             // LEVEL.groundTop (feet line)
const HURTBOX_HALF_W = 24;
const HURTBOX_H = 64;
const HURTBOX_TYPES = [
  { id: "FIRE",    element: ELEMENT_FIRE,    row: 0x03, blink: 0x43, palette: 0x160, frames: 0x10, swatch: "#ff7a1a" },
  { id: "CUT",     element: ELEMENT_CUT,     row: 0x04, blink: 0x44, palette: 0x166, frames: 0x10, swatch: "#ff4d6a" },
  { id: "THUNDER", element: ELEMENT_THUNDER, row: 0x06, blink: 0x46, palette: 0x120, frames: 6,    swatch: "#ffe14d" },
  { id: "DARK",    element: ELEMENT_DARK,    row: 0x16, blink: 0x56, palette: 0x164, frames: 0x10, swatch: "#a56bff" },
  { id: "HOLY",    element: ELEMENT_HOLY,    row: 0x17, blink: 0x57, palette: 0x168, frames: 8,    swatch: "#6bffa8" },
  { id: "ICE",     element: ELEMENT_ICE,     row: 0x00, blink: 0x00, palette: 0x169, frames: 0xC,  swatch: "#4db8ff" },
  { id: "GENERIC", element: 0,               row: 0x13, blink: 0x53, palette: 0x166, frames: 6,    swatch: "#ff4d4d" },
];
// Default-on. F2 flips this at runtime; createWorld() reads it, so a hidden
// hazard is absent from newly created worlds and removed from the live one.
let hurtboxEnabled = true;
function isHurtboxEnabled() { return hurtboxEnabled; }
function hurtboxTypeAtTick(tick) {
  const n = HURTBOX_TYPES.length;
  const i = Math.floor((tick | 0) / HURTBOX_CYCLE_TICKS);
  return HURTBOX_TYPES[((i % n) + n) % n];
}
function hurtboxAabb(h) {
  return { x0: h.x - h.halfW, y0: h.y - h.h, x1: h.x + h.halfW, y1: h.y };
}
function createHurtboxState() {
  return { x: HURTBOX_X, y: HURTBOX_Y, halfW: HURTBOX_HALF_W, h: HURTBOX_H,
    cooldown: 0, hits: 0, lastType: null, lastHitTick: -1,
    type: hurtboxTypeAtTick(0).id };
}
function hurtboxStatusLine(world) {
  const h = world && world.hurtbox;
  if (!h) return null;
  const t = hurtboxTypeAtTick(world.tick);
  const row = (t.id === "ICE")
    ? "P5 PL_T_2 (no E31)"
    : "E31 row " + t.row + " (0x" + t.blink.toString(16).toUpperCase() + ")";
  const pal = "palette 0x" + t.palette.toString(16).toUpperCase() + " (" + t.frames + "f)";
  return "dmgtest: " + t.id + " | " + row + " | " + pal + " | F2 hide";
}
// Read-only diagnostic hook for the headed capture harness. Installed while
// the hazard is visible; it never writes simulation state.
function installHurtboxDebug(world) {
  if (typeof globalThis === "undefined") return;
  try {
    if (hurtboxEnabled && world) {
      globalThis.__SOTN_HURTBOX_DEBUG = {
        getWorld: function () { return world; },
        status: function () { return hurtboxStatusLine(world); },
      };
    } else {
      delete globalThis.__SOTN_HURTBOX_DEBUG;
    }
  } catch (e) { void e; }
}
function setHurtboxEnabled(world, on) {
  hurtboxEnabled = !!on;
  if (world) {
    if (hurtboxEnabled) { if (!world.hurtbox) world.hurtbox = createHurtboxState(); }
    else { try { delete world.hurtbox; } catch (e) { world.hurtbox = null; } }
  }
  installHurtboxDebug(world || null);
  return hurtboxEnabled;
}
function hurtboxApplyDamage(world, type) {
  const p = world.player;
  if (!p) return null;
  let spawned = null;
  if (type.element === ELEMENT_ICE) {
    // P5 path: native flagged 0x8169 damagePalette, 12-frame PL_T_2, NO E31
    // (pl_steps.c:630-635 breaks before the 0x53 fallback). The live 0x169
    // page words are installed for the hit frame and refreshed by the tick.
    p.unk46 = 0; world.arm = null; world.whip = null;
    p.state = "stun"; p.stepS = 0; setAnim(p, "stun");
    const rx = ricDamageReaction(ELEMENT_ICE);
    p.damagePalette = rx.palette;              // 0x8169 (flagged native word)
    p.plT2 = rx.frames;                        // 12
    p.palette = rx.palette & 0x7FFF;           // 0x169
    p.clutWords = animatedEffectClut(p.palette, world.g_GameTimer);
    spawned = [];
  } else {
    // P2 path: exact native RicStepHit element arm (palette + PL_T_2 + blink).
    spawned = RicStepHit(world, type.element, 2, 0, 0);
  }
  // Prototype knockback shared with dummy contact, so the 64-tick stun pose
  // cannot pin Richter inside the hazard forever.
  const h = world.hurtbox;
  if (h) {
    p.vx = (p.x < h.x ? -1 : 1) * 3;
    p.vy = -1.5;
    p.grounded = false;
  }
  return spawned;
}
function updateHurtbox(world) {
  const h = world && world.hurtbox;
  if (!h) return null;
  if (h.cooldown > 0) h.cooldown--;
  const t = hurtboxTypeAtTick(world.tick);
  h.type = t.id;
  const p = world.player;
  if (!p || h.cooldown > 0) return null;
  // Body box, not the per-pose hurtbox: the hazard tests the whole body.
  if (!aabbOverlap(aabbOf(bodyBoxOf(p)), hurtboxAabb(h))) return null;
  h.cooldown = HURTBOX_COOLDOWN_TICKS;
  h.hits++;
  h.lastType = t.id;
  h.lastHitTick = world.tick;
  return hurtboxApplyDamage(world, t);
}
// Draw the hazard box + swatch + label in world space. Called only when the
// entity exists; returns false (and draws nothing) otherwise.
function drawHurtboxWorld(ctx, world, cameraX) {
  const h = world && world.hurtbox;
  if (!h || !ctx) return false;
  const t = hurtboxTypeAtTick(world.tick);
  const x = h.x - (cameraX | 0);
  const y0 = h.y - h.h;
  const w = h.halfW * 2;
  ctx.save();
  // Translucent body: always distinguishable from the room palette.
  ctx.globalAlpha = 0.22;
  ctx.fillStyle = t.swatch;
  ctx.fillRect(x - h.halfW, y0, w, h.h);
  ctx.globalAlpha = 1;
  // Hazard border + solid top band (the "active" edge).
  ctx.strokeStyle = t.swatch;
  ctx.lineWidth = 1;
  if (typeof ctx.setLineDash === "function") ctx.setLineDash([4, 2]);
  ctx.strokeRect(x - h.halfW, y0, w, h.h);
  if (typeof ctx.setLineDash === "function") ctx.setLineDash([]);
  ctx.fillStyle = t.swatch;
  ctx.fillRect(x - h.halfW, y0, w, 3);
  // Label above the box: "DAMAGE TEST: <TYPE>" + swatch.
  const label = "DAMAGE TEST: " + t.id;
  const lx = x - h.halfW;
  const ly = y0 - 16;
  ctx.font = "8px monospace";
  ctx.textAlign = "left";
  const lw = (typeof ctx.measureText === "function") ? ctx.measureText(label).width : label.length * 4.8;
  ctx.fillStyle = "rgba(11,14,26,0.82)";
  ctx.fillRect(lx - 2, ly - 9, lw + 20, 13);
  ctx.fillStyle = t.swatch;
  ctx.fillRect(lx, ly - 7, 6, 6);
  ctx.fillStyle = "#ffffff";
  ctx.fillText(label, lx + 9, ly + 1);
  ctx.restore();
  return true;
}

function createContainers() {
  // RNO0 row pattern: 48px spacing, params descending 8->0, single y on
  // the platform top (LEVEL platform entry, y=395).
  const xs = [672, 720, 768, 816, 864, 912, 960, 1008, 1056];
  const out = [];
  for (let i = 0; i < 9; i++) {
    const params = 8 - i;
    const itemId = CONTAINER_SUBWEAPON_PARAMS[params];
    // hitboxState 2 = normal attack class, same as EntitySubWeaponContainer
    // (src/st/e_subweapon_container.h:53) and every candle/breakable.
    out.push({ x: xs[i], y: 395, params, itemId, weaponId: ITEM_TO_PLW[itemId], broken: false, phase: i * 17, hitboxState: 2 });
  }
  return out;
}
function createWorld(aguneaSeed = 1) {
  // `arm` is the slot-31 stand-in for RicEntityArmBrandishWhip (id 16).
  // It is NOT a second rope: the brandish spawns no BP_WHIP (pl_steps.c:86-87,
  // :246-247, :421-422). Null outside a brandish; the live whip in
  // `world.whip` is the only rope entity and keeps updating during brandish.
  const world = { player: createPlayer(120, 436), whip: null, arm: null, enemy: createEnemy(), tick: 0,
    containers: createContainers(), prizes: [], projectiles: [], particles: [],
    whipFire: [], whipEmbers: [], g_GameTimer: 0,
    lightnings: [], factories: [], daggerCrashCounter: 0, swSlots: [null, null, null], swLastIndex: 0, biblePagesPos: null,
    afterimage: createAfterimageState(),
    _nextPrimIndex: 0,
    aguneaRng: createPsxRng(aguneaSeed), freezeTimer: 0, sfx: null,
    hydroFade: null, // C3 Hydro BLUE_TINT latch {mode,startTick} set by params==1 setFade; null = no tint
    grandFadeStart: null }; // C4 Grand Cross fade-hold start tick (E013 death); null = no fade
  // Default-on damage-test hazard. Only F2's hide removes it (absent entirely:
  // no key, no state) for a clean capture of the rest of the demo.
  if (hurtboxEnabled) world.hurtbox = createHurtboxState();
  return world;
}

// ---------------------------------------------------------------- lightning FX
// SLUS_000.67 800160E4/800160F4 dispatch BIOS A(2Fh)/A(30h).
// SCPH1001.BIN ROM offsets 0x2200–0x2238 confirm the LCG and mask.
// PLACEHOLDER: non-Agunea game entities do not consume this prototype stream.
function createPsxRng(seed = 1) {
  return {
    state: seed >>> 0,
    seed(value) { this.state = value >>> 0; },
    next() {
      this.state = (Math.imul(this.state, 0x41C64E6D) + 0x3039) >>> 0;
      return (this.state >>> 16) & 0x7FFF;
    },
  };
}
function rcosF(a) { a &= 0xFFF; return Math.round(Math.cos(a * Math.PI * 2 / 0x1000) * 0x1000); }
function rsinF(a) { a &= 0xFFF; return Math.round(Math.sin(a * Math.PI * 2 / 0x1000) * 0x1000); }
// libgte/ratan.c:4–98,100–139. All entries are the rounded atan plus
// either 0 or 1; this bitset records the 189 +1 corrections (low bit first).
const AGUNEA_ATAN_FIX = "4842421290948404242121090908484848484848480909012124848012484901a4124801a012412412018040201820182050a00508204508a00051008aa0000000555555550000008aa00045008200500a0010a041820180418058040240048010012480001240480801010109080040021084000842000000000000000002900";
const AGUNEA_ATAN = Array.from({ length: 1025 }, (_, i) =>
  Math.round(Math.atan(i / 1024) * 2048 / Math.PI) + ((parseInt(AGUNEA_ATAN_FIX[i >> 2], 16) >> (i & 3)) & 1));
function ratan2F(y, x) {
  const a = Math.abs(y), b = Math.abs(x);
  if (!a && !b) return 0;
  let n = a < b ? AGUNEA_ATAN[Math.trunc((a << 10) / b)] : 0x400 - AGUNEA_ATAN[Math.trunc((b << 10) / a)];
  if (x < 0) n = 0x800 - n;
  return y < 0 ? -n : n;
}
const s16 = (x) => (x << 16) >> 16;
const pixel = Math.floor; // signed high half of 16.16, not truncation toward 0
const AGUNEA_BLUE = 0x194, AGUNEA_WHITE = 0x15F, AGUNEA_FLASH = 0x19F;
const AGUNEA_BP_SHOT = 51, AGUNEA_BP_HIT = 52, AGUNEA_BP_CIRCLE = 67, AGUNEA_BP_BOLT = 68;
const AGUNEA_SHOT_ENTITY = BLUEPRINT_DEFS[AGUNEA_BP_SHOT][0]; // 0x2C (2F8E8.c:610)
function aguneaReadyTick(world, bp) { return world.tick + Math.max(0, BLUEPRINT_DEFS[bp][6] - 1); }
function aguneaOrigin(p) { return [pixel(p.x), pixel(hurtboxOf(p).cy) - 8]; }
function aguneaScreen(world) {
  if (world.aguneaViewport) return world.aguneaViewport;
  // Scroll-following logic camera (session9 default restored).
  // Issue (x): session10's N9 fixture pin [666.5625,240] leaked here as the
  // GLOBAL default, freezing offscreenKill/Agunea-gate/rv kill windows at
  // world x [634.5625, 954.5625] while draw() camera follows the player.
  // Projectiles thrown from x<634.5625 died at the hand; shots flying past
  // x=954.5625 died mid-air -- incl. just at/above the dummy at x=960
  // (the "invisible wall"). Fixtures keep the native pin via
  // world.aguneaViewport (pinDaggerWalkLeftFixture).
  // Bounds (0, LEVEL.width-256 = 1664) mirror the render camera X.
  // S15 BOUNDS-1 (A4 §3.1): logic origin follows Richter in Y, preserving the
  // baseline (py=436 -> pixel(py)-136 = 300). The native box constants
  // ([-32,288]x[-16,256]) are unchanged; only their origin moves.
  return [Math.max(0, Math.min(LEVEL.width - 256, pixel(world.player.x) - 128)), Math.max(0, Math.min(LEVEL.height - 240, pixel(world.player.y) - 136))];
}
// HitDetection defender gate (src/st/collision.h:266-268): reject unless the
// defender's native screen anchor is strictly inside x (-32,288), y (-32,256).
function hydroOnScreen(world, x, y) {
  const [sx, sy] = aguneaScreen(world);
  const nx = x - sx, ny = y - sy;
  return nx > -32 && nx < 288 && ny > -32 && ny < 256;
}
// Same native gate as a world-space rect (H-debug / exports).
function hydroScreenRect(world) {
  const [sx, sy] = aguneaScreen(world);
  return { x0: sx - 32, y0: sy - 32, x1: sx + 288, y1: sy + 256 };
}

// ------------------------------------------------------- hitbox taxonomy
// HitDetection (src/st/collision.h:222-373) has two independent roles:
//   defender: g_Entities[64..192]  (stage entities: enemies, candles,
//             breakable containers; collision.h:248)
//   attacker: g_Entities[1..48]    (PLAYER + the B_WEAPON/B_WEAPON_UNIQUE/
//             B_WHIP entity slots; collision.h:276, pl_blueprints.c:568-576)
// A defender is hit only when (attacker->hitboxState & defender->hitboxState
// & 0x3E) is non-zero (collision.h:270-278). Bit 0x80 on the attacker skips
// the position test entirely (collision.h:280-284). Bit 0x01 on the defender
// is the separate "this body can hurt PLAYER" role (collision.h:339-373).
const HITBOX_CLASS_MASK = 0x3E;
const HITBOX_NO_POSITION_TEST = 0x80;
const HITBOX_STATE_PLAYER_CONTACT = 0x01;
const HITBOX_STATE_NORMAL_ATTACK = 0x02;
const HITBOX_STATE_NON_DAMAGING = 0x04;
const HITBOX_STATE_ARMORED = 0x08;
const HITBOX_STATE_BLEEDS = 0x10;
const HITBOX_STATE_SOUL_STEAL = 0x20;
// PL_W_WHIP subweapons_def[14].hitboxState = 2 (pl_whip.c:193-200).
const WHIP_HITBOX_STATE = HITBOX_STATE_NORMAL_ATTACK;
// PL_W_KICK (18), PL_W_BIBLE_BEAM (17), PL_W_HIGHJUMP (22) and PL_W_23 (23)
// all carry hitboxState 2 (pl_blueprints.c:732-733,795-796,821-822,760-761).
const SPECIAL_ATTACK_HITBOX_STATE = HITBOX_STATE_NORMAL_ATTACK;
function hitClassMatches(attackerState, defenderState) {
  return ((attackerState & defenderState & HITBOX_CLASS_MASK) !== 0);
}
function containerHitbox(c) {
  const cy = c.y + CONTAINER_HITBOX.offY;
  return { x0: c.x - CONTAINER_HITBOX.halfW, y0: cy - CONTAINER_HITBOX.halfH,
    x1: c.x + CONTAINER_HITBOX.halfW, y1: cy + CONTAINER_HITBOX.halfH };
}
// The native defender loop treats every stage breakable exactly like an
// enemy: class-bit match + (positional overlap OR 0x80 screen-wide hit).
// Containers break through hitParams/hitFlags, not through HP
// (e_subweapon_container.h:94-96, e_breakable.h:19-37).
function breakContainersInBox(world, box, attackerState) {
  let hit = null;
  for (const c of world.containers || []) {
    if (c.broken || !c.hitboxState) continue;
    if (!hitClassMatches(attackerState, c.hitboxState)) continue;
    // collision.h:266-268 gates every defender before the position test.
    const defenderX = c.x, defenderY = c.y + CONTAINER_HITBOX.offY;
    if (!hydroOnScreen(world, defenderX, defenderY)) continue;
    if (!(attackerState & HITBOX_NO_POSITION_TEST) &&
        !aabbOverlap(box, containerHitbox(c))) continue;
    breakContainer(world, c);
    if (!hit) hit = { x: c.x, y: c.y, entityId: 0, hp: 0, hitboxState: c.hitboxState };
  }
  return hit;
}
function aguneaQuad(u, v, brightness = 0x80, drawMode = 0x08) {
  return { xy: [0, 0, 0, 0, 0, 0, 0, 0], u, v, tpage: 0x1A,
    clut: AGUNEA_BLUE, rgb: [brightness, brightness, brightness], drawMode,
    get hidden() { return !!(this.drawMode & 0x08); },
    set hidden(value) { this.drawMode = value ? this.drawMode | 0x08 : this.drawMode & ~0x08; } };
}
function aguneaStrip(rng, variants, width, brightness, drawMode) {
  const u = 0x90 + (rng.next() % variants) * 0x10;
  const top = rng.next() % 2 ? 0xD0 : 0xE0;
  const bottom = 0xD0 + 0xE0 - top;
  return aguneaQuad([u, u + width, u, u + width], [top, top, bottom, bottom], brightness, drawMode);
}
// 319C4.c:1178–1196. The two discarded draws on the even branch matter.
function getAguneaAngle(arr, ang, depth, lenOut, rng) {
  ang = s16(ang + rng.next() % 256 - 0x80);
  lenOut.v = rng.next() % 48 + 0x10;
  arr[0] = arr[1]; arr[2] = arr[3];
  if (depth) {
    arr[1] = s16(arr[1] + ((rcosF(ang) * lenOut.v) >> 12));
    arr[3] = s16(arr[3] + ((rsinF(ang) * lenOut.v) >> 12));
    if (depth % 2) return getAguneaAngle(arr, ang - 0x140, depth >> 1, lenOut, rng);
    rng.next(); rng.next();
    return getAguneaAngle(arr, ang + 0x140, (depth - 1) >> 1, lenOut, rng);
  }
  return ang;
}
// 319C4.c:1228–1286. Reset the *start coordinates* and BIOS seed for
// each quad. The recursion itself creates the forks, not extra geometry.
function makeCrashBolt(cx, cy, octant, rng) {
  const quads = Array.from({ length: 15 }, () => aguneaStrip(rng, 5, 0x20, 0x80, 0x20C));
  const base = octant * 0x200 + rng.next() % 0x200 - 0x100;
  const seed = rng.next(); // PSP_RANDMASK is 0xFFFFFFFF on US PSX (game.h:30–32)
  quads.forEach((q, i) => {
    rng.seed(seed);
    const arr = [0, cx, 0, cy], len = { v: 0 };
    const a = getAguneaAngle(arr, base, i, len, rng);
    const x = arr[0], y = arr[2], c = rcosF(a), s = rsinF(a), d = len.v;
    const w0 = i === 0 ? 2 : 8, w1 = i < 7 ? 8 : 2;
    q.xy = [x + ((s * w0) >> 12), y + ((-c * w0) >> 12),
      x + ((c * d + s * w1) >> 12), y + ((s * d - c * w1) >> 12),
      x + ((-s * w0) >> 12), y + ((c * w0) >> 12),
      x + ((c * d - s * w1) >> 12), y + ((s * d + c * w1) >> 12)].map(s16);
    q.priority = 0xC1;
  });
  return { kind: "crash", octant, seed, quads, step: 1, count: 0 };
}
function setAguneaLight(q, n) { q.rgb = [n, n, n]; }
function updateCrashBolt(b) {
  // 319C4.c:1287–1340. Reveal falls through to the five-frame counter.
  if (b.step === 1) { for (const q of b.quads) q.hidden = false; b.step++; }
  switch (b.step) {
    case 2:
      if (++b.count > 4) {
        for (const q of b.quads) { q.v = q.v.map((v) => v - 0x10); q.clut = AGUNEA_WHITE; setAguneaLight(q, 0xFF); }
        b.count = 0; b.step++;
      }
      break;
    case 3:
    case 4:
    case 5:
      for (const q of b.quads) q.clut = b.step === 4 ? AGUNEA_WHITE : AGUNEA_BLUE;
      b.step++;
      break;
    case 6:
      for (const q of b.quads) setAguneaLight(q, 0x60 - b.count * 4);
      if (++b.count > 15) b.dead = true;
      break;
  }
}
// 2F8E8.c:607–685. Primitive 0 is a hidden seed; the other 39 slots
// are revealed by step 1. The facing-left addition in C is a no-op.
function makeHitBolt(player, parent, rng, [sx, sy] = [0, 0]) {
  const [x, y] = aguneaOrigin(player);
  const quads = Array.from({ length: 0x28 }, (_, i) => {
    const u = (i % 6) * 0x10 + 0x90;
    const q = aguneaQuad([u, u, u + 0x10, u + 0x10], [0xD0, 0xC0, 0xD0, 0xC0]);
    q.xy = [x, y, sx, sy, x, sy + (x - sx), sx, sy]; // source init writes screen posX to hidden y2
    q.priority = parent.zPriority ?? player.zPriority ?? 0x94;
    return q;
  });
  quads[0].xy = [x, y, x, sy - 0x10, x, y, x, y - 0x10];
  return { kind: "hit", parent, quads, step: 1, substep: 0, index: 0,
    angle: ((rng.next() & 0x3FF) - 0x200) & 0xFFF, turn: 0, repeat: 0 };
}
function updateHitBolt(world, b) {
  // 2F8E8.c:610–620, 686–787. No damage box is set by this entity.
  if (b.parent.entityId !== AGUNEA_SHOT_ENTITY && (b.step === 1 || b.step === 2)) b.step = 3;
  switch (b.step) {
    case 1:
      for (let i = 0; i < 2; i++) {
        const prev = b.quads[b.index].xy;
        const dx = s16(b.parent.x - prev[4]), dy = s16(b.parent.y - prev[5]);
        if (Math.abs(dx) < 8 && Math.abs(dy) < 8) { b.step++; break; }
        const near = Math.abs(dx) < 0x40 && Math.abs(dy) < 0x40;
        if (!b.repeat) {
          b.repeat = near ? 2 : 4;
          let delta = ratan2F(-dy, dx) - b.angle;
          if (delta > 0x800) delta = 0x1000 - delta;
          if (delta < -0x800) delta = 0x1000 + delta;
          b.turn = Math.trunc(delta / (near ? 2 : 4));
        }
        const a = (b.angle + b.turn + (near ? 0 : 0x180 - ((world.aguneaRng.next() & 3) << 8))) & 0xFFF;
        if (b.index + 1 === b.quads.length) { b.step++; return; }
        const x = prev[4] + ((rcosF(a) * 0xC) >> 12);
        const y = prev[5] - ((rsinF(a) * 0xC) >> 12);
        const q = b.quads[++b.index];
        q.xy = [prev[4], prev[5], prev[6], prev[7], x, y,
          x + ((0x10 * rcosF(a - 0x400)) >> 12), y - ((0x10 * rsinF(a - 0x400)) >> 12)].map(s16);
        q.drawMode = 0x06; // DRAW_COLORS | DRAW_UNK02 (2F8E8.c:745)
        b.angle = a; b.repeat--;
      }
      break;
    case 2:
      if (!b.substep) { for (const q of b.quads) q.clut = AGUNEA_WHITE; b.substep++; return; }
      for (const q of b.quads) { q.clut = AGUNEA_BLUE; setAguneaLight(q, 0x60); }
      b.substep = 0; b.step++;
      break;
    case 3:
      // 2F8E8.c:441–464, 771–784: threshold 16 inclusive when deciding
      // whether a primitive is still alive, including hidden primitives.
      let active = false;
      for (const q of b.quads) {
        const n = q.rgb[0] - 4;
        if (n >= 16) active = true;
        setAguneaLight(q, Math.max(n, 16));
      }
      if (!active) b.dead = true;
      break;
  }
}
function updateLightnings(world) {
  // Decorations allocate in reverse slot order (pl_blueprints.c:673),
  // while updates run in ascending slot order (:481): newest first.
  for (let i = world.lightnings.length - 1; i >= 0; i--) {
    const b = world.lightnings[i];
    if (b.factoryTick === world.tick) continue; // factories already updated this tick
    if (b.pending) {
      if (b.kind === "hit" && b.parent.entityId !== AGUNEA_SHOT_ENTITY) b.dead = true;
      else Object.assign(b, b.kind === "hit"
        ? makeHitBolt(world.player, b.parent, world.aguneaRng, aguneaScreen(world))
        : makeCrashBolt(b.x, b.y, b.octant, world.aguneaRng), { pending: false,
        playerX: pixel(world.player.x), playerY: pixel(world.player.y) });
    } else if (b.kind === "hit") updateHitBolt(world, b);
    else updateCrashBolt(b);
    if (b.dead) world.lightnings.splice(i, 1);
  }
}

function updateAguneaShot(world, pr) {
  const p = world.player, target = pr.parent;
  // 2F8E8.c:476–479. The training prototype has no transform state;
  // accept the original status bits when supplied by an adapter.
  if (p.status & 0x10007) { pr.dead = true; return; } // game.h:385–404
  switch (pr.agStep) {
    case 0:
      if (world.tick < pr.readyTick) return;
      [pr.x, pr.y] = aguneaOrigin(p);
      pr.ox = pr.x; pr.oy = pr.y;
      pr.dir = p.facing < 0 ? -1 : 1;
      pr.vx = pr.dir * 6;
      pr.box.halfW = pr.box.halfH = 4;
      pr.line = [0x60, 0, 0x80];
      pr.lineDrawMode = 0x331;
      pr.zPriority = p.zPriority ?? 0x94;
      pr.linePriority = pr.zPriority + 2;
      pr.entityId = AGUNEA_SHOT_ENTITY;
      pr.agStep = 1;
      S(world, SFXREF.WEAPON_SWISH_C);
      break;
    case 1: {
      // HitDetection runs before the entity update (dra/5087C.c:1421–1430).
      const [sx, sy] = aguneaScreen(world);
      pr.x += pr.vx;
      if (pr.x - sx < -0x40 || pr.x - sx > 0x140 || pr.y - sy < -0x20 || pr.y - sy > 0x120) pr.agStep = 2;
      if (pr.contact) { pr.parent = pr.contact; pr.agStep = 3; }
      break;
    }
    case 3:
      // 2F8E8.c:536–572: release sets step 4 but DOES NOT skip this tick.
      if (!p.aguneaHeld) pr.agStep = 4;
      if (!target.entityId || (pr.stickTick &&
        (target.hp > 0x7000 || !target.hp || !target.hitboxState))) { pr.agStep = 2; return; }
      pr.x = pixel(target.x); pr.y = pixel(target.y);
      if (pr.stickTick % 12 === 0) {
        const rng = world.aguneaRng;
        const x = pr.x + (rng.next() & 0xF) - 8, y = pr.y + (rng.next() & 0xF) - 8;
        if (p.hearts >= 5 || !pr.freeHitUsed) {
          if (p.hearts >= 5) p.hearts -= 5;
          else pr.freeHitUsed++;
          // BP52 follows PLAYER; HitEnemy uses the shot parent, so the
          // temporary factory x/y jitter is consumed but not used as aim.
          world.lightnings.push({ kind: "hit", blueprint: AGUNEA_BP_HIT, parent: pr, x, y, factoryTick: world.tick, pending: true });
          S(world, SFXREF.THUNDER_B);
        } else pr.agStep = 4;
      }
      pr.stickTick = s16(pr.stickTick + 1);
      break;
    case 4:
      pr.x = pixel(target.x); pr.y = pixel(target.y);
      pr.stickTick = s16(pr.stickTick + 1);
      if (pr.stickTick < 16) break;
      // C falls through without changing the step number.
    case 2:
      if (pr.line[0] < 5) { pr.dead = true; return; }
      break;
  }
  // 2F8E8.c:574–590: prim 0 RGB stays zero; only vertex 1 fades.
  pr.line = pr.line.map((c) => c >= 4 ? c - 4 : c);
  pr.lineHidden = pr.line[2] < 5;
  if (pr.lineHidden) pr.lineDrawMode |= 0x08;
  pr.box.cx = pr.x + pr.dir * 4; pr.box.cy = pr.y;
}

function updateAguneaCircle(world, pr) {
  const p = world.player, rng = world.aguneaRng;
  // 319C4.c:1351–1505, with BP67 delay in the US blueprint table.
  if (pr.crashStep === 0) {
    if (world.tick < pr.readyTick) return;
    pr.x = pixel(p.x); pr.y = pixel(p.y) - 0x20;
    pr.playerX = pixel(p.x); pr.playerY = pixel(p.y);
    const [, sy] = aguneaScreen(world);
    const quarter = Math.trunc((pr.y - sy) / 4);
    let x = pr.x, y = sy;
    pr.quads = Array.from({ length: 4 }, (_, i) => {
      const x0 = x, y0 = y;
      if (i < 3) {
        const a = rng.next() % 0x100 + 0x380;
        x += (rcosF(a) * quarter) >> 12;
        y += (rsinF(a) * quarter) >> 12;
      } else { x = pr.x; y = pr.y; }
      const q = aguneaStrip(rng, 6, 0x10, 0, 0x208), w = i < 3 ? 8 : 4;
      q.xy = [x0 - 8, y0, x - w, y, x0 + 8, y0, x + w, y];
      q.priority = 0xC2;
      return q;
    });
    pr.crashStep++;
  } else {
    const dx = pixel(p.x) - pr.playerX, dy = pixel(p.y) - pr.playerY;
    pr.x += dx; pr.y += dy; pr.playerX += dx; pr.playerY += dy;
    for (const q of pr.quads) for (let i = 0; i < 8; i += 2) { q.xy[i] += dx; q.xy[i + 1] += dy; }
    switch (pr.crashStep) {
      case 1:
        pr.quads[pr.crashT].hidden = false;
        if (++pr.crashT >= 4) { pr.crashT = 0; pr.crashStep++; }
        break;
      case 2:
        if (!pr.crashT) {
          // dra/4DA70.c:477–479: only bit 0x20 becomes GPU ABR (B+F).
          Object.assign(pr.quads[0], { u: [0, 0x3F, 0, 0x3F], v: [0xC0, 0xC0, 0xFF, 0xFF], clut: AGUNEA_FLASH, drawMode: 0x235 });
          pr.flashHalf = 2; pr.flashFade = 0x64;
        } else { pr.flashHalf += 2; pr.quads[pr.crashT].hidden = true; }
        if (++pr.crashT > 3) {
          pr.thunderShuffled = [0, 1, 2, 3, 4, 5, 6, 7];
          for (let i = 7; i > 0; i--) {
            const j = rng.next() % 8; // 319C4.c:1201–1208, not modulo i+1
            [pr.thunderShuffled[i], pr.thunderShuffled[j]] = [pr.thunderShuffled[j], pr.thunderShuffled[i]];
          }
          pr.crashT = 0; pr.crashStep++;
          S(world, SFXREF.THUNDER_B);
        }
        break;
      case 3:
        world.lightnings.push({ kind: "crash", blueprint: AGUNEA_BP_BOLT, x: pr.x, y: pr.y, octant: pr.thunderShuffled[pr.crashT],
          factoryTick: world.tick, pending: true });
        if (++pr.crashT > 7) { pr.box.halfW = pr.box.halfH = 0x80; pr.crashT = 0; pr.crashStep++; }
        break;
      case 4:
        if (++pr.crashT > 8) pr.crashStep++;
        break;
      case 5:
        pr.flashHalf += 2; pr.flashFade -= 10;
        if (pr.flashFade <= 0) { pr.box.halfW = pr.box.halfH = 0; pr.crashStep++; }
        break;
      case 6:
        p.unk4E = 1; pr.dead = true; return;
    }
  }
  if (pr.flashHalf) {
    const q = pr.quads[0], h = pr.flashHalf, { x, y } = pr;
    const rg = Math.trunc(pr.flashFade * 0x7F / 100);
    q.xy = [x - h, y - h, x + h, y - h, x - h, y + h, x + h, y + h];
    q.rgb = [rg, rg, Math.trunc(pr.flashFade * 0xFF / 100)];
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}

// GT4 uses two affine textured triangles (0,1,2 and 1,2,3). Use the
// indexed F_GAME2 texture/CLUT directly; PNG alpha loses the PSX STP bit.
// PLACEHOLDER: Canvas framebuffer + barycentric raster isn't the PSX GPU
// edge walker, dithering, or global ordering table. See SYNOPSIS §16.
function aguneaTexel(vram, u, v, clut) {
  u &= 0xFF; v &= 0xFF;
  const page = 8 + (u >> 7) + ((v >> 7) << 1); // tpage 0x1A
  const b = vram[page * 8192 + (v & 127) * 64 + ((u & 127) >> 1)];
  const i = 0x40000 + (clut - 0x100) * 32 + ((b >> ((u & 1) * 4)) & 15) * 2;
  return vram[i] | (vram[i + 1] << 8);
}
function drawAguneaFallback(ctx, quads, lines, cameraX, cameraY) {
  // Vector fallback for when pixel readback is unavailable (tainted canvas
  // on file:// in Chromium, headless/software canvas, or a stub ctx) or
  // when VRAM has not loaded yet. Keeps Agunea lines/bolts visible with
  // canvas strokes so one weapon never blanks the HUD, which draw()
  // produces after this call. Coordinates mirror the pixel path
  // (world X minus camera, Y direct, plus crash-bolt player delta).
  const cam = pixel(cameraX), cym = pixel(cameraY);
  ctx.save();
  for (const pr of lines) {
    const [x0, y0] = worldToScreen(pr.ox, pr.oy, cam, cym);
    const [x1, y1] = worldToScreen(pr.x, pr.y, cam, cym);
    ctx.strokeStyle = "#9f7fff";
    ctx.lineWidth = 2 * CAMERA_ZOOM;
    ctx.beginPath(); ctx.moveTo(x0, y0); ctx.lineTo(x1, y1); ctx.stroke();
  }
  for (const entry of quads) {
    const q = entry.q, dx = entry.dx || 0, dy = entry.dy || 0;
    ctx.strokeStyle = (q.clut === AGUNEA_WHITE || q.clut === AGUNEA_FLASH) ? "#ffffff" : "#7f9fff";
    ctx.lineWidth = 1 * CAMERA_ZOOM;
    ctx.beginPath();
    for (let i = 0; i < 4; i++) {
      const [x, y] = worldToScreen(q.xy[i * 2] + dx, q.xy[i * 2 + 1] + dy, cam, cym);
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.closePath(); ctx.stroke();
  }
  ctx.restore();
}
function drawAgunea(ctx, world, cameraX, vram, width, height, cameraY) {
  const quads = [], lines = [];
  // Equal-priority primitives are drawn in reverse primitive-buffer order.
  // Only Agunea weapons are rasterized here (their verified path); other
  // weapons' quads are capture records only (sprite remains the visual).
  for (const pr of world.projectiles) {
    if (pr.weaponId !== PL_W_AGUNEA && pr.weaponId !== 28) continue;
    if (pr.quads) for (const q of pr.quads.slice().reverse()) if (!q.hidden) quads.push({ q });
    if (pr.line && !pr.lineHidden) lines.push(pr);
  }
  for (const b of world.lightnings.slice().reverse()) {
    if (!b.quads) continue;
    const dx = b.kind === "crash" ? pixel(world.player.x) - b.playerX : 0;
    const dy = b.kind === "crash" ? pixel(world.player.y) - b.playerY : 0;
    for (const q of b.quads.slice().reverse()) if (!q.hidden) quads.push({ q, dx, dy });
  }
  // No VRAM (file:// fetch is skipped) with quads but no lines: draw the
  // bolt outlines now instead of nothing, so file:// file opens still
  // show Agunea lightning. Textured raster takes over once VRAM loads.
  if (!lines.length && !(vram && quads.length)) {
    if (quads.length) drawAguneaFallback(ctx, quads, [], cameraX, cameraY);
    return;
  }
  // Chromium treats file:// as cross-origin: drawing any file:// PNG
  // (poses, proj_cross.png, ...) taints the canvas and getImageData then
  // throws SecurityError. Raster into a fresh offscreen canvas instead
  // and blit with drawImage, which is allowed even on a tainted canvas.
  // Only when the offscreen path is unavailable (headless/stub ctx) fall
  // back to wireframe strokes so the HUD still draws.
  const cam = pixel(cameraX), cym = pixel(cameraY);
  const toX = (x) => worldToScreen(x, 0, cam, cym)[0];
  const toY = (y) => worldToScreen(0, y, cam, cym)[1];
  function raster(data, W, H) {
    function shade(x, y, r, g, b, additive) {
      x |= 0; y |= 0;
      if (x < 0 || x >= W || y < 0 || y >= H) return;
      const i = (y * W + x) * 4;
      if (additive) {
        r = Math.min(31, (data[i] >> 3) + r);
        g = Math.min(31, (data[i + 1] >> 3) + g);
        b = Math.min(31, (data[i + 2] >> 3) + b);
      }
      data[i] = (r << 3) | (r >> 2); data[i + 1] = (g << 3) | (g >> 2); data[i + 2] = (b << 3) | (b >> 2);
      data[i + 3] = 255;
    }
    for (const pr of lines) {
      // Session 9: step in screen (bitmap) pixels, not world units. The
      // Session 8 loop iterated len=max(|dx|,|dy|) world steps and then
      // mapped each step through worldToScreen (ZOOM apart), leaving
      // ZOOM-1 blank pixels between writes and truncating the line to
      // len*ZOOM screen length. Interpolating screen endpoints keeps the
      // line contiguous at integer zoom (Session 7 behavior, scaled).
      const x0 = toX(pr.ox), y0 = toY(pr.oy), x1 = toX(pr.x), y1 = toY(pr.y);
      const dx = x1 - x0, dy = y1 - y0, len = Math.max(Math.abs(dx), Math.abs(dy));
      for (let i = 0; i <= len; i++) {
        const t = len ? i / len : 0;
        const x = x0 + Math.round(dx * t), y = y0 + Math.round(dy * t);
        const rr = (pr.line[0] * t) >> 3, bb = (pr.line[2] * t) >> 3;
        // 1 PSX px = CAMERA_ZOOM bitmap px: plot the 3-px block perpendicular
        // to the segment, centred on the PSX row (y417 +-1 pre-pin, y573 +-1
        // with P1/P2 camY=240 for the N9 fixture).
        // Line is horizontal for Agunea (dy=0 => vertical block); keep generic.
        const invLen = len ? 1 / len : 0;
        const px = -dy * invLen, py = dx * invLen; // unit perpendicular
        for (let w = -1; w <= 1; w++) {
          const sx = Math.round(x + px * w), sy = Math.round(y + py * w);
          if (sx >= 0 && sx < W && sy >= 0 && sy < H) shade(sx, sy, rr, 0, bb, true);
        }
      }
    }
    const edge = (a, b, x, y) => (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
    const topLeft = (a, b) => b[1] < a[1] || (b[1] === a[1] && b[0] > a[0]);
    function triangle(q, a, b, c) {
      let area = edge(a, b, c[0], c[1]);
      if (!area) return;
      if (area < 0) { [b, c] = [c, b]; area = -area; }
      const ab = topLeft(a, b), bc = topLeft(b, c), ca = topLeft(c, a);
      for (let y = Math.max(0, Math.min(a[1], b[1], c[1])); y < Math.min(H, Math.max(a[1], b[1], c[1])); y++) {
        for (let x = Math.max(0, Math.min(a[0], b[0], c[0])); x < Math.min(W, Math.max(a[0], b[0], c[0])); x++) {
          const w0 = edge(b, c, x, y), w1 = edge(c, a, x, y), w2 = edge(a, b, x, y);
          if (w0 < 0 || (!w0 && !bc) || w1 < 0 || (!w1 && !ca) || w2 < 0 || (!w2 && !ab)) continue;
          const u = Math.floor((q.u[a[2]] * w0 + q.u[b[2]] * w1 + q.u[c[2]] * w2) / area);
          const v = Math.floor((q.v[a[2]] * w0 + q.v[b[2]] * w1 + q.v[c[2]] * w2) / area);
          const texel = aguneaTexel(vram, u, v, q.clut);
          if (!texel) continue;
          const mod = (shift, i) => Math.min(31, (((texel >> shift) & 31) * (q.drawMode & 4 ? q.rgb[i] : 0x80)) >> 7);
          shade(x, y, mod(0, 0), mod(5, 1), mod(10, 2), (q.drawMode & 1) && (texel & 0x8000));
        }
      }
    }
    if (vram) for (const { q, dx = 0, dy = 0 } of quads.sort((a, b) => a.q.priority - b.q.priority)) {
      const p = [0, 1, 2, 3].map((i) => [toX(q.xy[i * 2] + dx), toY(q.xy[i * 2 + 1] + dy), i]);
      triangle(q, p[0], p[1], p[2]); triangle(q, p[1], p[2], p[3]);
    }
  }
  let frame = null;
  try { frame = ctx.getImageData(0, 0, width, height); } catch (e) { frame = null; }
  if (frame && frame.data) {
    const data = frame.data;
    raster(data, width, height);
    try { ctx.putImageData(frame, 0, 0); return; } catch (e) { /* fall through to offscreen */ }
  }
  if (!vram) { drawAguneaFallback(ctx, quads, lines, cameraX, cameraY); return; }
  try {
    if (!drawAgunea._off) { drawAgunea._off = document.createElement("canvas"); drawAgunea._off.width = width; drawAgunea._off.height = height; }
    const off = drawAgunea._off;
    if (off.width !== width || off.height !== height) { off.width = width; off.height = height; }
    const octx = off.getContext("2d");
    const img = octx.createImageData(width, height);
    img.data.fill(0);
    raster(img.data, width, height);
    octx.putImageData(img, 0, 0);
    ctx.drawImage(off, 0, 0);
  } catch (e) { drawAguneaFallback(ctx, quads, lines, cameraX, cameraY); }
}

// ---------------------------------------------------------------------------
// N3 Holy Water prim raster (solved copy only).
// Flame E008 is NOT a sprite: 4 stacked PRIM_GT4 quads (pl_subweapon_holywater.c:466,
// 558-570) sampled from F_GAME2 page 11 via aguneaTexel(vram,u,v,0x1B0) with the
// prim UVs written by HolyCrossUpdateHolyWaterFlame from D_80155D9C[(g_GameTimer&7)*2..]
// (HOLY_CROSS_FLAME_UV, :6010-6011, consumed verbatim here — never re-derived from
// tick in the raster). Height (rsin timer sweep :6067-6074), x-wobble, tip tint
// (:6025-6030) and the g-5/b-5/r-8 fade (:6082-6088) all arrive via prim records.
// Glass E035 is solid PRIM_G4 triangles (D_80155D64; :46-68,6152-6153), no texture;
// TILE carriers (type 1, HIDE) are skipped. Prim x/y are screen HI coords
// (posX.hi-based); world = screen + protoScreen origin (sx,sy).
function holyWaterFlameQuads(world) {
  const [sx, sy] = protoScreen(world);
  const out = [];
  for (const pr of world.projectiles || []) {
    if (pr.entityId !== ENT_HOLY_FLAME && pr.weaponId !== 11) continue;
    if (!pr.prims) continue;
    for (const p of pr.prims) {
      if (p.drawMode & 0x08) continue; // DRAW_HIDE (kill / step 0)
      out.push({
        xy: [p.x0 + sx, p.y0 + sy, p.x1 + sx, p.y1 + sy, p.x2 + sx, p.y2 + sy, p.x3 + sx, p.y3 + sy],
        u: [p.u0, p.u1, p.u2, p.u3], v: [p.v0, p.v1, p.v2, p.v3],
        rgb: [[p.r0, p.g0, p.b0], [p.r1, p.g1, p.b1], [p.r2, p.g2, p.b2], [p.r3, p.g3, p.b3]],
        clut: p.clut || 0x1B0, drawMode: p.drawMode, priority: p.priority || 0,
      });
    }
  }
  return out;
}
function holyWaterGlassTris(world) {
  const [sx, sy] = protoScreen(world);
  const out = [];
  for (const pr of world.projectiles || []) {
    if (pr.entityId !== 35 && pr.weaponId !== 135) continue;
    if (!pr.prims) continue;
    for (const p of pr.prims) {
      if (p.type !== 3) continue; // PRIM_G4 shards only; skip TILE carriers (type 1)
      if (p.drawMode & 0x08) continue; // DRAW_HIDE
      out.push({
        xy: [p.x0 + sx, p.y0 + sy, p.x1 + sx, p.y1 + sy, p.x2 + sx, p.y2 + sy],
        rgb: [p.r0, p.g0, p.b0], drawMode: p.drawMode, priority: p.priority || 0,
      });
    }
  }
  return out;
}
function drawHolyWaterPrimFallback(ctx, flames, glasses, cameraX, cameraY) {
  // Outlines/solids only, never filled bars (BIT_IDENTICAL_PATCH_SPEC §1.2).
  // Glass needs no VRAM; flame GT4 needs texels, so without VRAM only its
  // quad outlines are stroked (same spirit as drawAguneaFallback).
  const cam = pixel(cameraX), cym = pixel(cameraY);
  ctx.save();
  for (const t of glasses) {
    const pts = [0, 1, 2].map((i) => worldToScreen(t.xy[i * 2], t.xy[i * 2 + 1], cam, cym));
    const r5 = Math.min(31, (31 * t.rgb[0]) >> 7), g5 = Math.min(31, (31 * t.rgb[1]) >> 7), b5 = Math.min(31, (31 * t.rgb[2]) >> 7);
    ctx.fillStyle = `rgb(${(r5 << 3) | (r5 >> 2)},${(g5 << 3) | (g5 >> 2)},${(b5 << 3) | (b5 >> 2)})`;
    ctx.beginPath(); ctx.moveTo(pts[0][0], pts[0][1]); ctx.lineTo(pts[1][0], pts[1][1]); ctx.lineTo(pts[2][0], pts[2][1]); ctx.closePath(); ctx.fill();
  }
  for (const q of flames) {
    ctx.strokeStyle = "#7f9fff";
    ctx.lineWidth = 1 * CAMERA_ZOOM;
    ctx.beginPath();
    for (let i = 0; i < 4; i++) {
      const [x, y] = worldToScreen(q.xy[i * 2], q.xy[i * 2 + 1], cam, cym);
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.closePath(); ctx.stroke();
  }
  ctx.restore();
}
function drawHolyWaterPrims(ctx, world, cameraX, vram, width, height, cameraY) {
  const flames = holyWaterFlameQuads(world);
  const glasses = holyWaterGlassTris(world);
  if (!flames.length && !glasses.length) return;
  const cam = pixel(cameraX), cym = pixel(cameraY);
  const toX = (x) => worldToScreen(x, 0, cam, cym)[0];
  const toY = (y) => worldToScreen(0, y, cam, cym)[1];
  if (!vram) { drawHolyWaterPrimFallback(ctx, flames, glasses, cameraX, cameraY); return; }
  function raster(data, W, H) {
    // PSX semi-transparency: ABR is the tpage bits 5-6 added by
    // RenderPrimitives (4DA70.c:477-479 tpage += drawMode & 0x60):
    //   0 = B/2 + F/2, 1 = B + F, 2 = B - F, 3 = B + F/4.
    // E008 drawMode 0x7F -> 0x1A+0x60 = 0x7A -> ABR 3; E035 TRANSP 0x37 ->
    // 0x1A+0x20 -> ABR 1; no DRAW_TRANSP -> opaque (abr -1).
    function shade(x, y, r, g, b, abr) {
      x |= 0; y |= 0;
      if (x < 0 || x >= W || y < 0 || y >= H) return;
      const i = (y * W + x) * 4;
      if (abr >= 0) {
        const bR = data[i] >> 3, bG = data[i + 1] >> 3, bB = data[i + 2] >> 3;
        if (abr === 0) {
          r = (bR + r) >> 1; g = (bG + g) >> 1; b = (bB + b) >> 1;
        } else if (abr === 1) {
          r = Math.min(31, bR + r); g = Math.min(31, bG + g); b = Math.min(31, bB + b);
        } else if (abr === 2) {
          r = Math.max(0, bR - r); g = Math.max(0, bG - g); b = Math.max(0, bB - b);
        } else {
          r = Math.min(31, bR + (r >> 2)); g = Math.min(31, bG + (g >> 2)); b = Math.min(31, bB + (b >> 2));
        }
      }
      data[i] = (r << 3) | (r >> 2); data[i + 1] = (g << 3) | (g >> 2); data[i + 2] = (b << 3) | (b >> 2);
      data[i + 3] = 255;
    }
    const edge = (a, b, x, y) => (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
    const topLeft = (a, b) => b[1] < a[1] || (b[1] === a[1] && b[0] > a[0]);
    function flameTri(q, a, b, c) {
      let area = edge(a, b, c[0], c[1]);
      if (!area) return;
      if (area < 0) { [b, c] = [c, b]; area = -area; }
      const ab = topLeft(a, b), bc = topLeft(b, c), ca = topLeft(c, a);
      for (let y = Math.max(0, Math.min(a[1], b[1], c[1])); y < Math.min(H, Math.max(a[1], b[1], c[1])); y++) {
        for (let x = Math.max(0, Math.min(a[0], b[0], c[0])); x < Math.min(W, Math.max(a[0], b[0], c[0])); x++) {
          const w0 = edge(b, c, x, y), w1 = edge(c, a, x, y), w2 = edge(a, b, x, y);
          if (w0 < 0 || (!w0 && !bc) || w1 < 0 || (!w1 && !ca) || w2 < 0 || (!w2 && !ab)) continue;
          const u = Math.floor((q.u[a[2]] * w0 + q.u[b[2]] * w1 + q.u[c[2]] * w2) / area);
          const v = Math.floor((q.v[a[2]] * w0 + q.v[b[2]] * w1 + q.v[c[2]] * w2) / area);
          const texel = aguneaTexel(vram, u, v, q.clut);
          if (!texel) continue;
          // Per-vertex GT4 colour (tip prim r0/r1=0 taper, fade-cooled verts).
          const cr = Math.floor((q.rgb[a[2]][0] * w0 + q.rgb[b[2]][0] * w1 + q.rgb[c[2]][0] * w2) / area);
          const cg = Math.floor((q.rgb[a[2]][1] * w0 + q.rgb[b[2]][1] * w1 + q.rgb[c[2]][1] * w2) / area);
          const cb = Math.floor((q.rgb[a[2]][2] * w0 + q.rgb[b[2]][2] * w1 + q.rgb[c[2]][2] * w2) / area);
          const useC = (q.drawMode & 4) ? [cr, cg, cb] : [0x80, 0x80, 0x80];
          const mod = (shift, i) => Math.min(31, (((texel >> shift) & 31) * useC[i]) >> 7);
          const abr = (q.drawMode & 1) && (texel & 0x8000) ? ((q.drawMode & 0x60) >> 5) : -1;
          shade(x, y, mod(0, 0), mod(5, 1), mod(10, 2), abr);
        }
      }
    }
    function glassTri(t, a, b, c) {
      // G4 solid: no UV/texel. Prim bytes are 8-bit vertex colours; 5-bit is
      // min(31,(31*v)>>7) (neutral 0x80 -> 31, same scale as mod() with texel 31).
      let area = edge(a, b, c[0], c[1]);
      if (!area) return;
      if (area < 0) { [b, c] = [c, b]; area = -area; }
      const ab = topLeft(a, b), bc = topLeft(b, c), ca = topLeft(c, a);
      const r5 = Math.min(31, (31 * t.rgb[0]) >> 7), g5 = Math.min(31, (31 * t.rgb[1]) >> 7), b5 = Math.min(31, (31 * t.rgb[2]) >> 7);
      for (let y = Math.max(0, Math.min(a[1], b[1], c[1])); y < Math.min(H, Math.max(a[1], b[1], c[1])); y++) {
        for (let x = Math.max(0, Math.min(a[0], b[0], c[0])); x < Math.min(W, Math.max(a[0], b[0], c[0])); x++) {
          const w0 = edge(b, c, x, y), w1 = edge(c, a, x, y), w2 = edge(a, b, x, y);
          if (w0 < 0 || (!w0 && !bc) || w1 < 0 || (!w1 && !ca) || w2 < 0 || (!w2 && !ab)) continue;
          shade(x, y, r5, g5, b5, (t.drawMode & 1) ? ((t.drawMode & 0x60) >> 5) : -1);
        }
      }
    }
    for (const q of flames.slice().sort((a, b) => a.priority - b.priority)) {
      const p = [0, 1, 2, 3].map((i) => [toX(q.xy[i * 2]), toY(q.xy[i * 2 + 1]), i]);
      flameTri(q, p[0], p[1], p[2]); flameTri(q, p[1], p[2], p[3]);
    }
    for (const t of glasses.slice().sort((a, b) => a.priority - b.priority)) {
      const p = [0, 1, 2].map((i) => [toX(t.xy[i * 2]), toY(t.xy[i * 2 + 1]), i]);
      glassTri(t, p[0], p[1], p[2]);
    }
  }
  let frame = null;
  try { frame = ctx.getImageData(0, 0, width, height); } catch (e) { frame = null; }
  if (frame && frame.data) {
    raster(frame.data, width, height);
    try { ctx.putImageData(frame, 0, 0); return; } catch (e) { /* fall through to offscreen */ }
  }
  try {
    if (!drawHolyWaterPrims._off) { drawHolyWaterPrims._off = document.createElement("canvas"); drawHolyWaterPrims._off.width = width; drawHolyWaterPrims._off.height = height; }
    const off = drawHolyWaterPrims._off;
    if (off.width !== width || off.height !== height) { off.width = width; off.height = height; }
    const octx = off.getContext("2d");
    const img = octx.createImageData(width, height);
    img.data.fill(0);
    raster(img.data, width, height);
    octx.putImageData(img, 0, 0);
    ctx.drawImage(off, 0, 0);
  } catch (e) { drawHolyWaterPrimFallback(ctx, flames, glasses, cameraX, cameraY); }
}

function handAnchor(player) {
  const table = (player.state === "crouch" || player.animKey === "whip_crouch" || player.animKey === "crouch_hold" || player.animKey === "crouch_in")
    ? HAND_CROUCH : HAND_STAND;
  const idx = Math.min(player.animStep, table.length - 1);
  const o = table[idx];
  // Tables are left-facing; negated for right-facing (matches the whip
  // composite simulation and the stored sprite arm sweep left -> right).
  return { x: player.x - player.facing * o[0], y: player.y + o[1] };
}

// ---------------------------------------------------------------- anim helpers
function setAnim(p, key) {
  p.animKey = key;
  p.animStep = 0;
  p.animTime = 0;
  p.animEnded = false;
}

function curStep(p) { return ANIMS[p.animKey].steps[p.animStep]; }
function poseOf(p) { return curStep(p)[0]; }
function hitboxOf(p) { return curStep(p)[1]; }
function hurtboxOf(p) { return hurtboxFor(hitboxOf(p), p.x, p.y, p.facing); }

// Source-true damaging box for specials, or null when the backing entity
// is inactive for the current state/pose (see ATTACK_* above). Returns
// {cx, cy, halfW, halfH, kind} in world coordinates so applySpecialHit()
// and the H debug view share one geometry. Does NOT fall back to the
// physics bodyBoxOf() — blade-dash's 20x20 reach and the 20px forward
// offsets only exist here.
function attackBoxOf(p) {
  if (!p || !ANIMS[p.animKey]) return null;
  const fx = (p.facing < 0 ? -1 : 1);
  if (p.state === "slide") {
    if (p.animStep < SLIDE_GROUND_POSE_MIN || p.animStep > SLIDE_GROUND_POSE_MAX) return null;
    return { cx: p.x + fx * ATTACK_SLIDE_GROUND.offX, cy: p.y + ATTACK_SLIDE_GROUND.offY, halfW: ATTACK_SLIDE_GROUND.halfW, halfH: ATTACK_SLIDE_GROUND.halfH, kind: "slide-ground" };
  }
  if (p.state === "slide_kick") {
    const offY = (poseOf(p) === 140) ? SLIDE_KICK_OFFY_POSE140 : SLIDE_KICK_OFFY_POSE141;
    return { cx: p.x + fx * ATTACK_SLIDE_KICK.offX, cy: p.y + offY, halfW: ATTACK_SLIDE_KICK.halfW, halfH: ATTACK_SLIDE_KICK.halfH, kind: "slide-kick" };
  }
  if (p.state === "blade_dash") {
    if (p.animStep > BLADE_DASH_ATTACK_POSE_MAX) return null;
    return { cx: p.x + ATTACK_BLADE_DASH.offX * fx, cy: p.y + ATTACK_BLADE_DASH.offY, halfW: ATTACK_BLADE_DASH.halfW, halfH: ATTACK_BLADE_DASH.halfH, kind: "blade-dash" };
  }
  if (p.state === "high_jump") {
    return { cx: p.x + fx * ATTACK_HIGH_JUMP.offX, cy: p.y + ATTACK_HIGH_JUMP.offY, halfW: ATTACK_HIGH_JUMP.halfW, halfH: ATTACK_HIGH_JUMP.halfH, kind: "high-jump" };
  }
  return null;
}

// Advance one tick. Sets animEnded when an END animation finishes its
// last step (freeze semantics; the caller decides the continuation).
function advanceAnim(p) {
  const anim = ANIMS[p.animKey];
  p.animTime++;
  const dur = anim.steps[p.animStep][2];
  if (p.animTime < dur) return false;
  p.animTime = 0;
  if (p.animStep < anim.steps.length - 1) {
    p.animStep++;
    return false;
  }
  // Last step finished.
  if (anim.mode === "loop") {
    p.animStep = (typeof anim.loopStart === "number") ? anim.loopStart : 0;
    return false;
  }
  p.animEnded = true;
  return true;
}

function moveToward(v, target, delta) {
  if (v < target) return Math.min(target, v + delta);
  if (v > target) return Math.max(target, v - delta);
  return target;
}

// ---------------------------------------------------------------- physics
// Floor/wall collision uses a feet-anchored body box (bottom = feet),
// while enemy hits use the per-pose hurtbox. This keeps grounded contact
// stable when the hurtbox height changes between poses (e.g. stand ->
// run shortens the hurtbox but feet stay on the ground).
function bodyBoxOf(p) {
  const hb = hurtboxOf(p);
  const bottom = p.y + FEET_DY;
  // Blade-dash source hitbox is 0 (empty box). Fall back to a stand-sized
  // box so dash physics / special-hit checks stay stable (prototype note).
  const halfW = hb.halfW || 6;
  const halfH = hb.halfH || 20;
  const cx = hb.halfW ? hb.cx : p.x;
  return { cx, cy: bottom - halfH, halfW, halfH, hitboxNo: hb.hitboxNo };
}

function physicsStep(p, world) {
  const solids = LEVEL.solids;
  // Depenetrate any pre-existing overlap before moving. A box can grow
  // into a solid without moving (e.g. low slide-kick/jump-tail box
  // switching to the tall fall box while scraped under the floating
  // platform). If the X pass ran first it would treat that Y penetration
  // as a side hit and eject the player to the platform edge. Resolving
  // along the minimum exit distance pushes back out the way it came in.
  {
    let hb0 = bodyBoxOf(p);
    let a0 = aabbOf(hb0);
    for (const s of solids) {
      if (!aabbOverlap(a0, { x0: s.x, y0: s.y, x1: s.x + s.w, y1: s.y + s.h })) continue;
      const left = a0.x1 - s.x;
      const right = (s.x + s.w) - a0.x0;
      const up = a0.y1 - s.y;
      const down = (s.y + s.h) - a0.y0;
      const min = Math.min(left, right, up, down);
      if (min === down) {
        p.y += down;
      } else if (min === up) {
        p.y -= up;
      } else if (min === left) {
        p.x -= left;
        p.vx = 0;
      } else {
        p.x += right;
        p.vx = 0;
      }
      hb0 = bodyBoxOf(p); a0 = aabbOf(hb0);
    }
  }
  // X move + resolve.
  p.x += p.vx;
  let hb = bodyBoxOf(p);
  let a = aabbOf(hb);
  for (const s of solids) {
    if (aabbOverlap(a, { x0: s.x, y0: s.y, x1: s.x + s.w, y1: s.y + s.h })) {
      if (p.vx > 0) p.x = s.x - hb.halfW - (hb.cx - p.x);
      else if (p.vx < 0) p.x = s.x + s.w + hb.halfW - (hb.cx - p.x);
      p.vx = 0;
      hb = bodyBoxOf(p); a = aabbOf(hb);
    }
  }
  // Y move + resolve.
  p.y += p.vy;
  p.grounded = false;
  hb = bodyBoxOf(p); a = aabbOf(hb);
  // Resting contact: bottom exactly on a solid top counts as grounded
  // (strict AABB would miss the zero-penetration case when standing).
  for (const s of solids) {
    if (a.x0 < s.x + s.w && a.x1 > s.x && Math.abs(a.y1 - s.y) < 0.01 && p.vy >= 0 && a.y0 < s.y) {
      p.grounded = true;
    }
  }
  for (const s of solids) {
    if (aabbOverlap(a, { x0: s.x, y0: s.y, x1: s.x + s.w, y1: s.y + s.h })) {
      if (p.vy >= 0 && (a.y1 - s.y) < 24) {
        // Land on top: align feet to solid top.
        const bottom = hb.cy + hb.halfH;
        p.y -= (bottom - s.y);
        p.grounded = true;
      } else if (p.vy < 0) {
        const top = hb.cy - hb.halfH;
        p.y += (s.y + s.h) - top;
      } else {
        // Side overlap after Y move: push out minimally.
        p.vy = 0;
      }
      hb = bodyBoxOf(p); a = aabbOf(hb);
    }
  }
  if (p.grounded && p.vy > 0) p.vy = 0;
}

// pl_whip.c:409-462 in exact 16.16. posX.val/posY.val are s32; prevX/prevY are
// the previous tick's start; sp44/sp40 use C truncation toward zero; gravity
// is 0xA00 after the per-pose velocity; the radius clamp compares
// (unk8C^2)>>16 against dx^2+dy^2 using arithmetic shifts. The 8 native
// segments form a 6px-spaced line during pose 6; the Wave 2 J-shape came from
// freed connector prims, not from the entity positions.
function whipSegStep2(s, i, w, aimFx, aimFy, pose, poseTimer, facing, world) {
  const FIX = 65536;
  if (i === 0) {
    s.fx = aimFx | 0; s.fy = aimFy | 0;
    s.pfx = s.fx; s.pfy = s.fy;
    s.vx = 0; s.vy = 0;
    s.x = s.fx >> 16; s.y = s.fy >> 16;
    return;
  }
  const startFx = s.fx | 0, startFy = s.fy | 0;
  const dfx = (startFx - s.pfx) | 0;
  const dfy = (startFy - s.pfy) | 0;
  s.pfx = startFx; s.pfy = startFy;
  if (pose === 4) s.unk8C = 0x3C0;
  if (pose === 5) s.unk8C = (s.unk8C || 0x500) + 0xC0;
  if (pose === 6 && i === (0x10 - poseTimer)) s.unk8C = 0x600;
  let vx, vy;
  if (pose === 0) {
    const a = (whipRand(world) & 0x3FF) - 0x200;
    vx = (whipRcos(a) * 0x800) >> 4;
    vy = -((whipRsin(a) * 0x800) >> 4);
  } else if (pose === 1) {
    const a = (whipRand(world) & 0x3FF) - 0x400;
    vx = (whipRcos(a) * 0x800) >> 4;
    vy = -((whipRsin(a) * 0x800) >> 3);
    s.unk8C = 0x600;
  } else {
    const v = WHIP_VEL[Math.min(pose, WHIP_VEL.length - 1)];
    vx = Math.round(v[0] * FIX);
    vy = Math.round(v[1] * FIX);
    if (pose === 4 && poseTimer === 1) vx = -8 * FIX;
  }
  if (facing > 0) vx = -vx;
  vx = (vx / 2) | 0; vy = (vy / 2) | 0;
  s.vx = vx; s.vy = vy;
  let fx = (s.fx + ((dfx * 3 / 4) | 0)) | 0;
  let fy = (s.fy + ((dfy * 3 / 4) | 0)) | 0;
  if (vy < 8 * FIX || vy < 0) { vy = (vy + 0xA00) | 0; s.vy = vy; }
  fx = (fx + vx) | 0;
  fy = (fy + vy) | 0;
  const anchorFx = w.segs[i - 1].fx | 0;
  const anchorFy = w.segs[i - 1].fy | 0;
  const ddx = (fx - anchorFx) | 0;
  const ddy = (fy - anchorFy) | 0;
  const rad = s.unk8C || 0x500;
  const lhs = (rad * rad) >> 16;
  const rhs = ((ddy * (ddy >> 16)) >> 16) + ((ddx * (ddx >> 16)) >> 16);
  if (lhs < rhs) {
    const ang = ratan2F(-ddy, ddx);
    fx = (anchorFx + ((whipRcos(ang) * rad) >> 4)) | 0;
    fy = (anchorFy - ((whipRsin(ang) * rad) >> 4)) | 0;
  }
  s.fx = fx; s.fy = fy;
  s.x = fx >> 16; s.y = fy >> 16;
}
// Exact US libgte rsin/rcos (pack.gte_trig); no Math.cos in the whip path.
function whipRcos(a) { return HolyCrossRcos(a); }
function whipRsin(a) { return HolyCrossRsin(a); }

// ---------------------------------------------------------------- whip update
function updateWhip(world, input) {
  const w = world.whip;
  if (!w || !w.active) return;
  const p = world.player;
  const hand = handAnchor(p);
  const stepIdx = Math.min(p.animStep, WHIP_VEL.length - 1);
  const vel = WHIP_VEL[stepIdx];
  w.tick++;
  // Native pl_whip.c:79-82: unkA6 counts down every tick for segment 0.
  if (w.unkA6 > 0) w.unkA6--;

  // pl_whip.c:479-487: flame palette is written at the END of every entity
  // update, so it wins over the normal pose-6 palette switch. Segments 0-6
  // and 8-14 also turn on ENTITY_OPACITY (DRAW_HIDE alias 0x08) and
  // BLEND_TRANSP|BLEND_ADD (0x30); the tip (psp_s4==7) only gets the CLUT.
  if (w.flame) {
    for (let i = 0; i < w.segs.length; i++) {
      const s = w.segs[i];
      s.palette = WHIP_FIRE_PALETTE;
      if (i !== 7) {
        s.opacity = whipFireOpacity(i, world.g_GameTimer | 0);
        s.blend = 0x30;
      } else {
        s.opacity = 0x80;
        s.blend = 0;
      }
    }
    // pl_whip.c:371-376: during the 16-tick crack pose, each segment fires
    // BP_20 once when PLAYER.poseTimer equals D_80155C78[segment].
    if (w.step === 2 && p.animStep === 6 && ANIMS[p.animKey] && ANIMS[p.animKey].steps[6]) {
      const poseTimer = ANIMS[p.animKey].steps[6][2] - p.animTime;
      for (let i = 0; i < 8 && i < w.segs.length; i++) {
        if (!w.flameSpawned[i] && D_80155C78[i] === poseTimer) {
          w.flameSpawned[i] = true;
          spawnWhipFlame(world, w.segs[i], i);
        }
      }
    }
    // pl_whip.c:236-251/278-282: in brandish step 1 an aim change spawns
    // BP_18 (entity 17). It walks D_80155D30 for 15 frames, setting
    // ext.whip.unkA4=4 on each segment; even segments then spawn BP_20.
    if (w.step === 1 && w.unk88 !== (w._prevAim | 0)) {
      w._prevAim = w.unk88;
      w.brandishArmIndex = 0;
      w.brandishArmTimer = 15;
    }
    if (w.step === 1) {
      if ((w.brandishArmTimer | 0) > 0) {
        const order = [0,8,1,9,2,10,3,11,4,12,5,13,6,14,7];
        const idx = w.brandishArmIndex | 0;
        if (idx < order.length) w.brandishArmed[order[idx]] = 4;
        w.brandishArmIndex = idx + 1;
        w.brandishArmTimer--;
      }
      for (let i = 0; i < 8 && i < w.segs.length; i += 2) {
        if ((w.brandishArmed[i] | 0) > 0) {
          spawnWhipFlame(world, w.segs[i], i);
          w.brandishArmed[i] = 0;
        }
      }
    }
  }

  // pl_whip.c:88-99 forces a live attack rope (step 2) into step 1 when the
  // player enters a brandish. Step 1 aims segment 0 from the D-pad and lets
  // the chain dangle with spring + gravity instead of the attack sweep.
  const step1 = p.unk46 === 2 || w.step === 1;
  let aimX = hand.x, aimY = hand.y;
  if (step1) {
    const s0 = brandishAimFromInput(input || {}, w.unk88, w.aim);
    w.aim = s0;                       // D_80175080 (pl_whip.c:463-465)
    if (world.arm) world.arm.aim = s0;
    const stance = (p.state === "crouch" || p.animKey === "brandish_crouch") ? "crouch"
      : (!p.grounded || p.animKey === "brandish_air") ? "air" : "stand";
    let ox, oy;
    if (stance === "crouch") {
      ox = p.facing < 0 ? WHIP_AIM_CROUCH_L[s0][0] : WHIP_AIM_CROUCH_R_X[s0];
      oy = WHIP_AIM_CROUCH_L[s0][1];
    } else if (stance === "air") {
      ox = p.facing < 0 ? WHIP_AIM_AIR_L[s0][0] : WHIP_AIM_AIR_R_X[s0];
      oy = WHIP_AIM_STAND_L[s0][1];
    } else {
      ox = p.facing < 0 ? WHIP_AIM_STAND_L[s0][0] : WHIP_AIM_STAND_R_X[s0];
      oy = WHIP_AIM_STAND_L[s0][1];
    }
    aimX = p.x + ox; aimY = p.y + oy;

    // Velocity update, pl_whip.c:252-309 (segments 0-7 share the rope state).
    if (w.unk84 > 0) {
      if (--w.unk84 === 0) {
        for (let j = 0; j < 8 && j < w.segs.length; j++) {
          const sj = w.segs[j];
          if (sj.vy < 0) sj.vy = 0;
          sj.vx = 0;
        }
      }
    } else {
      for (let j = 0; j < 8 && j < w.segs.length; j++) w.segs[j].vx *= 0.75;
    }
    if (w.unk88 !== s0) {
      // Native pl_whip.c:266-277: the rattle plays only on an aim change,
      // rate-limited by unkA6 (0x20), not on a fixed tick cadence.
      if (w.unkA6 === 0) {
        S(world, SFXREF.WHIP_RATTLE_A);
        w.unkA6 = 0x20;
      }
      if (s0 === 0) {
        // pl_whip.c:286-303: ratan2 toward the neutral (stand-table) aim
        // point, radius 0x80 = 0.5 px/tick, via the native libgte helpers.
        const nx = p.x + (p.facing < 0 ? WHIP_AIM_STAND_L[0][0] : WHIP_AIM_STAND_R_X[0]);
        const ny = p.y + WHIP_AIM_STAND_L[0][1];
        for (let j = 0; j < 8 && j < w.segs.length; j++) {
          const sj = w.segs[j];
          const angle = ratan2F(-(ny - sj.y), nx - sj.x);
          sj.vx = (0x80 * rcosF(angle)) / 16 / 65536;
          sj.vy = -(0x80 * rsinF(angle)) / 16 / 65536;
        }
      } else {
        const imp = WHIP_AIM_VEL[s0];
        for (let j = 0; j < 8 && j < w.segs.length; j++) {
          w.segs[j].vy = imp[0]; // native velocityY = AE4[s0].x
          w.segs[j].vx = imp[1]; // native velocityX = AE4[s0].y
        }
      }
      w.unk84 = 6;
      w.unk88 = s0;
    }
  }

  const whipPose = p.animStep | 0;
  const whipPoseTimer = ANIMS[p.animKey] && ANIMS[p.animKey].steps[whipPose]
    ? ANIMS[p.animKey].steps[whipPose][2] - p.animTime : 0;
  for (let i = 0; i < w.segs.length; i++) {
    const s = w.segs[i];
    if (!step1 && i <= 7) {
      // Exact pl_whip.c:409-462 16.16 step-2.
      whipSegStep2(s, i, w,
        Math.round(aimX * 65536), Math.round(aimY * 65536),
        whipPose, whipPoseTimer, p.facing, world);
    } else if (i === 0) {
      // pl_whip.c:412-414 - segment 0 snaps to the current target.
      s.x = aimX; s.y = aimY; s.vx = 0; s.vy = 0;
      s.fx = Math.round(s.x * 65536); s.fy = Math.round(s.y * 65536);
      s.pfx = s.fx; s.pfy = s.fy;
    } else if (i <= 7) {
      // Brandish step-1 float path retained (out of Wave 3 scope).
      const startX = s.x, startY = s.y;
      const dispX = s.x - s.px, dispY = s.y - s.py;
      s.px = startX; s.py = startY;
      const sp44 = dispX, sp40 = dispY;
      if (s.vy < 0.5) { s.x += sp44; s.y += sp40; }
      if (s.vy >= 0.5 && s.vy < 1.25) { s.x += sp44 * 15 / 16; s.y += sp40 * 15 / 16; }
      if (s.vy >= 1.25 || s.vy < 0) { s.x += sp44 * 13 / 16; s.y += sp40 * 13 / 16; }
      if (s.vy < 8) s.vy += WHIP_GRAVITY;
      s.x += s.vx;
      s.y += s.vy;
      const parent = w.segs[i - 1];
      const dx = s.x - parent.x, dy = s.y - parent.y;
      const d = Math.hypot(dx, dy);
      const radiusPx = (w.unk8C || 0x600) / 256;
      if (d > radiusPx && d > 0.001) {
        s.x = parent.x + dx / d * radiusPx;
        s.y = parent.y + dy / d * radiusPx;
      }
      s.fx = Math.round(s.x * 65536); s.fy = Math.round(s.y * 65536);
      s.pfx = Math.round(s.px * 65536); s.pfy = Math.round(s.py * 65536);
    } else {
      // Segments 8-14 are midpoint overlays (pl_whip.c:415-421).
      const a = w.segs[i - 8];
      const b = w.segs[i - 7];
      s.x = (a.x + b.x) / 2;
      s.y = (a.y + b.y) / 2;
      s.fx = (a.fx + b.fx) >> 1;
      s.fy = (a.fy + b.fy) >> 1;
      s.pfx = s.fx; s.pfy = s.fy;
      s.vx = 0;
      s.vy = 0;
    }
    // Chain constraint for the eight real whip points. Step 1 uses the
    // native radius clamp above; step 2 has its own radius clamp just above.
    if (step1 && i > 0 && i <= 7) {
      const prev = w.segs[i - 1];
      const dx = s.x - prev.x, dy = s.y - prev.y;
      const d = Math.hypot(dx, dy);
      if (d > WHIP_SEG_LEN && d > 0.001) {
        s.x = prev.x + dx / d * WHIP_SEG_LEN;
        s.y = prev.y + dy / d * WHIP_SEG_LEN;
      } else if (i > 7 && d < WHIP_SEG_LEN) {
        // Tail min-length: spread along the current spacing direction, or
        // along the previous segment's motion (or facing) if collapsed flat.
        let ux, uy;
        if (d > 0.5) {
          ux = dx / d; uy = dy / d;
        } else {
          const mvx = prev.x - prev.px, mvy = prev.y - prev.py;
          const md = Math.hypot(mvx, mvy);
          if (md > 0.5) { ux = mvx / md; uy = mvy / md; }
          else { ux = p.facing; uy = 0; }
        }
        s.x = prev.x + ux * WHIP_SEG_LEN;
        s.y = prev.y + uy * WHIP_SEG_LEN;
      }
    }
    // Hit test vs enemy. h is a half-extent (pl_whip.c hitboxWidth 3,
    // 4 for segment 7), so the box spans +/- h, not +/- h/2. Native step0
    // (:193-200) installs hitboxes only for psp_s4 < 8, so midpoint
    // segments 8-14 never hit; gate the test to chain points 0-7.
    if (i > 7) continue;
    const h = whipSegmentHitbox(i);
    const segBox = { x0: s.x - h, y0: s.y - h, x1: s.x + h, y1: s.y + h };
    const e = world.enemy;
    if (!e.dead && s.hit === 0) {
      const eBox = { x0: e.cx - e.halfW, y0: e.bottom - e.halfH * 2, x1: e.cx + e.halfW, y1: e.bottom };
      if (aabbOverlap(segBox, eBox)) {
        s.hit = 1;
        S(world, SFXREF.RIC_WHIP_HIT);
        e.hp -= 1;
        e.flash = 12;
        if (e.hp <= 0) { e.dead = true; e.respawn = 120; }
      }
    }
    // Whip segments are B_WHIP attackers with PL_W_WHIP hitboxState 2
    // (pl_whip.c:193-200); stage breakables are defenders with class 2
    // (e_subweapon_container.h:53, e_breakable.h:39, e_candle_table.c:49).
    // A native attacker may hit several different defenders in one pass, so
    // this is not gated on the per-segment enemy latch.
    if (breakContainersInBox(world, segBox, WHIP_HITBOX_STATE)) s.hit = 1;
  }
  // Native pl_whip.c:84-86 destroys the rope the moment g_Player.unk46
  // returns to 0. No retract tail: a non-brandish attack ends (unk46 1->0)
  // and the whip vanishes on that frame.
  if (world.player.unk46 === 0) {
    w.active = false; world.whip = null; return;
  }
  if (world.player.unk46 === 2) {
    if (w.life < 1) w.life = 1; // hold: do not age the rope out
  } else {
    w.life--;
    if (w.life <= 0) { w.active = false; world.whip = null; }
  }
}

// --- Session 13: brandish arm (RicEntityArmBrandishWhip, entity id 16) ----
// Six arm-frame tables from pl_whip.c:490-495, indexed by D_80175080 (0-8).
// Selection: stance (crouch / stand / air) then facing (left / right).
const BRANDISH_ARM_FRAMES = {
  standR:  [1, 2, 4, 8, 6, 3, 9, 5, 7],          // D_80155CE0 (pl_whip.c:492)
  standL:  [1, 2, 8, 4, 6, 9, 3, 7, 5],          // D_80155CF4 (pl_whip.c:493)
  crouchR: [10, 11, 13, 17, 15, 12, 18, 14, 16], // D_80155CB8 (pl_whip.c:490)
  crouchL: [10, 11, 17, 13, 15, 18, 12, 16, 14], // D_80155CCC (pl_whip.c:491)
  airR:    [19, 20, 22, 26, 24, 21, 27, 23, 25], // D_80155D08 (pl_whip.c:494)
  airL:    [19, 20, 26, 22, 24, 27, 21, 25, 23], // D_80155D1C (pl_whip.c:495)
};

// Per-frame draw geometry for the bank2 arm tiles:
//   frame -> [pivotDrawX, pivotDrawY, sizeDrawW, sizeDrawH]
// Verified from session2/characters/richter_whip/whip_frames.json
// (pivot_draw / size_draw for bank2 poses 1..27). Native renders every arm
// tile at its OWN pivot, not one shared [0,-14]; the crouch poses (10,11,14
// etc.) in particular sit near the shoulder with pivot y ~= -1, not -14.
const ARM_DRAW_PIVOT = {
  1:  [0, -14, 16, 16],
  2:  [0, -17, 16, 15],
  3:  [-3, -16, 24, 16],
  4:  [-3, -16, 24, 16],
  5:  [0, -13, 16, 16],
  6:  [-2, -17, 16, 24],
  7:  [-2, -14, 16, 16],
  8:  [-2, -14, 16, 16],
  9:  [-1, -14, 16, 15],
  10: [1, -1, 16, 16],
  11: [1, -4, 16, 15],
  12: [-2, -3, 24, 16],
  13: [-2, -3, 24, 16],
  14: [1, 0, 16, 16],
  15: [-1, -4, 16, 24],
  16: [-1, -1, 16, 16],
  17: [-1, -1, 16, 16],
  18: [0, -1, 16, 15],
  19: [0, -16, 16, 16],
  20: [0, -19, 16, 15],
  21: [-3, -18, 24, 16],
  22: [-3, -18, 24, 16],
  23: [0, -15, 16, 16],
  24: [-2, -19, 16, 24],
  25: [-2, -16, 16, 16],
  26: [-2, -16, 16, 16],
  27: [-1, -16, 16, 15],
};
// Bank2 part flags (whip_frames.json: flags==32 for frames 2/9/11/18/20/27).
// Native src/dra/4B758.c:371-376 + :434-435: bit 0x20 shortens the part by
// one row (h--) and skips the texture's top row (uvTop++), it does NOT
// vertical-flip. pivot_draw/size_draw already encode the h-1/y+1 result.
const ARM_TRIM_TOP_ROW = { 2: true, 9: true, 11: true, 18: true, 20: true, 27: true };

// D-pad aim path tables D_80155B2C_0..8 (pl_whip.c:29-40), each indexed by
// the live `whip.unk88` (native self->ext.whip.unk88). The path selects psp_s0,
// which drives both the rope aim target and the arm frame (D_80175080).
// Neutral is exact: D_80155B2C_8 is all zeros, so aim 0 -> frame 1/10/19.
const BRANDISH_AIM_PATH = {
  none:      [0, 0, 0, 0, 0, 0, 0, 0, 0], // D_80155B2C_8 (pl_whip.c:40)
  up:        [1, 1, 5, 6, 0, 1, 1, 0, 0], // D_80155B2C_0 (pl_whip.c:29)
  right:     [2, 5, 2, 0, 7, 2, 0, 2, 0], // D_80155B2C_1 (pl_whip.c:30)
  left:      [3, 6, 0, 3, 8, 0, 3, 0, 3], // D_80155B2C_2 (pl_whip.c:31)
  down:      [4, 0, 7, 8, 4, 0, 0, 4, 4], // D_80155B2C_3 (pl_whip.c:32)
  upRight:   [5, 5, 5, 0, 0, 5, 1, 2, 0], // D_80155B2C_4 (pl_whip.c:33)
  upLeft:    [6, 6, 0, 6, 0, 1, 6, 0, 3], // D_80155B2C_5 (pl_whip.c:34)
  downRight: [7, 0, 7, 0, 7, 1, 0, 7, 4], // D_80155B2C_6 (pl_whip.c:35)
  downLeft:  [8, 0, 0, 8, 8, 4, 3, 7, 8], // D_80155B2C_7 (pl_whip.c:36)
};

// Step-1 aim targets: pixel offsets added to PLAYER.pos (pl_whip.c:8-19).
// Left-facing tables carry signed x/y; right-facing tables hold only x (y
// comes from the matching left table).
const WHIP_AIM_STAND_L = [
  [-15, -4], [-14, -14], [-9, -6], [-18, -6], [-9, 2],
  [-11, -9], [-16, -10], [-7, 0], [-14, 0],
]; // D_801559E4
const WHIP_AIM_STAND_R_X = [15, 14, 18, 9, 9, 16, 11, 14, 7, 0]; // D_80155A08
const WHIP_AIM_CROUCH_L = [
  [-15, 9], [-14, -1], [-9, 7], [-18, 9], [-9, 15],
  [-11, 4], [-16, 3], [-7, 13], [-14, 13],
]; // D_80155A1C
const WHIP_AIM_CROUCH_R_X = [15, 14, 18, 9, 9, 16, 11, 14, 7]; // D_80155A40
const WHIP_AIM_AIR_L = [
  [-15, -6], [-14, -16], [-9, -8], [-18, -6], [-9, 0],
  [-11, -11], [-16, -12], [-7, -2], [-14, -2],
]; // D_80155A54
const WHIP_AIM_AIR_R_X = [15, 14, 18, 9, 9, 16, 11, 14, 7]; // D_80155A78
// Step-1 velocity impulses D_80155AE4, in px/tick. Native assigns
// velocityY = entry[0], velocityX = entry[1] (pl_whip.c:305-306).
const WHIP_AIM_VEL = [
  [0, 0], [-2.5, 0], [-0.125, 2], [-0.125, -2], [0.5, 0],
  [-2, 1.5], [-2, -1.5], [0.5, 1.5], [0.5, -1.5],
];
// unk8C is Q8 pixels (0x600 = 6 px); native clamp is at pl_whip.c:447-456.
const WHIP_STEP1_RADIUS = 0x600 / 256;

function brandishAimFromInput(input, unk88, prevAim) {
  const up = !!input.up, down = !!input.down;
  const left = !!input.left, right = !!input.right;
  // Native pl_whip.c:109-110 ASSERTs that up+down and left+right never
  // co-occur (physical PS controller limit); aimPath matching none leaves
  // psp_s0 undefined. Replicate the assert and keep the previous aim (the
  // stack-residue value), never a silently-prioritised direction.
  if ((up && down) || (left && right)) {
    console.assert(false, "pl_whip.c:109-110 ASSERT aimPath up+down / left+right");
    return (prevAim | 0) || 0;
  }
  let path;
  if (up && right) path = "upRight";
  else if (up && left) path = "upLeft";
  else if (down && right) path = "downRight";
  else if (down && left) path = "downLeft";
  else if (up) path = "up";
  else if (down) path = "down";
  else if (right) path = "right";
  else if (left) path = "left";
  else path = "none";
  return BRANDISH_AIM_PATH[path][unk88 | 0];
}

// Native pl_whip.c:501,510-528: facing copied from PLAYER each frame, table
// picked by stance (PL_S_CROUCH / PL_S_STAND=0 / air), animCurFrame = table[aim].
// No per-tick rotation: the arm sprite frame is only re-selected from aim.
function updateBrandishArm(world, input) {
  const arm = world.arm;
  if (!arm || !arm.active) return;
  const p = world.player;
  const w = world.whip;
  // pl_whip.c:463-465 writes D_80175080 from the rope seg-0 entity; the arm
  // reads that value. updateWhip() sets w.aim/arm.aim each tick before here.
  arm.aim = (w && w.step === 1) ? w.aim : brandishAimFromInput(input, w ? w.unk88 : 0, w ? w.aim : 0);
  arm.facing = p.facing; // +1 right / -1 left (native entity->facingLeft = PLAYER.facingLeft)
  arm.x = p.x; arm.y = p.y; // native posX/posY copied verbatim from PLAYER
  // Native RicEntityArmBrandishWhip re-picks the stance every frame from
  // PLAYER (PL_S_CROUCH / step==0 for air / else stand). arm.stance was only
  // the value captured at entry and goes stale if the player's state changes
  // mid-hold (e.g. crouch -> stand, or walking off a ledge into the air).
  const stance = (p.state === "crouch" || p.animKey === "brandish_crouch") ? "crouch"
    : (!p.grounded || p.animKey === "brandish_air") ? "air" : "stand";
  arm.stance = stance; // live PLAYER.step mirror (landing/fall switch tables)
  const table = BRANDISH_ARM_FRAMES[stance + (p.facing < 0 ? "L" : "R")];
  arm.animCurFrame = table[arm.aim];
}

function brandishNeutralFrame(stance, facing) {
  const table = BRANDISH_ARM_FRAMES[stance + (facing < 0 ? "L" : "R")];
  return table[0]; // 1 / 10 / 19
}

// ---------------------------------------------------------------- native combo parser (Session16)
// Bit values: game.h:197 PAD_CROSS=0x0040, game.h:198 PAD_SQUARE=0x0080,
// game.h:203-206 PAD_UP=0x1000 PAD_RIGHT=0x2000 PAD_DOWN=0x4000 PAD_LEFT=0x8000.
// CheckBladeDashInput pl_main.c:293-353 and CheckHighJumpInput pl_main.c:355-395.
const PAD_CROSS = 0x0040;
const PAD_SQUARE = 0x0080;
const PAD_UP = 0x1000;
const PAD_RIGHT = 0x2000;
const PAD_DOWN = 0x4000;
const PAD_LEFT = 0x8000;
function nativeStepFor(state) {
  if (state === "stand") return "STAND";
  if (state === "walk") return "WALK";
  if (state === "crouch") return "CROUCH";
  if (state === "jump") return "JUMP";
  if (state === "fall") return "FALL";
  if (state === "slide") return "SLIDE";
  if (state === "high_jump") return "HIGHJUMP";
  if (state === "blade_dash") return "BLADEDASH";
  if (state === "slide_kick") return "SLIDE_KICK";
  if (state === "backflip") return "JUMP";
  if (state === "run" || state === "stop_run") return "RUN";
  if (state === "stun") return "HIT";
  if (state === "stand_in_air") return "WALK";
  if (state === "throw_daggers" || state === "flame_whip" || state === "hydrostorm") return "CRASH";
  return "STAND";
}
function checkBladeDashInput(p, pad, world) {
  if (!p.comboButtons || !Array.isArray(p.comboButtons) || p.comboButtons.length < 2) p.comboButtons = [{buttonsCorrect:0,timer:0},{buttonsCorrect:0,timer:0}];
  if (!p.comboButtons[0] || typeof p.comboButtons[0].buttonsCorrect !== "number") p.comboButtons[0] = {buttonsCorrect:0,timer:0};
  if (!p.comboButtons[1] || typeof p.comboButtons[1].buttonsCorrect !== "number") p.comboButtons[1] = {buttonsCorrect:0,timer:0};
  const B = p.comboButtons[0];
  const pressed = pad.pressed & (PAD_UP|PAD_RIGHT|PAD_DOWN|PAD_LEFT); // pl_main.c:300
  const facingLeft = p.facing < 0 ? 1 : 0; // PLAYER.facingLeft sampled at tick start
  const fwdBit = facingLeft ? PAD_LEFT : PAD_RIGHT; // pl_main.c:301-307
  const downForward = PAD_DOWN | fwdBit; // pl_main.c:301-307
  const up = PAD_UP; // pl_main.c:308
  const down = PAD_DOWN; // pl_main.c:309
  if (B.buttonsCorrect === 0) {
    if (pad.tapped === up) { B.timer = 20; B.buttonsCorrect++; } // pl_main.c:313-316 exact
  } else if (B.buttonsCorrect === 1) {
    if (pressed === down) { B.timer = 20; B.buttonsCorrect++; } // pl_main.c:319-322
    else if (--B.timer === 0) { B.buttonsCorrect = 0; } // pl_main.c:324-326 success-before-decrement
  } else if (B.buttonsCorrect === 2) {
    if (pressed === downForward) { B.timer = 20; B.buttonsCorrect++; } // pl_main.c:329-332
    else if (--B.timer === 0) { B.buttonsCorrect = 0; } // pl_main.c:334-336
  } else if (B.buttonsCorrect === 3) {
    if (--B.timer === 0) { B.buttonsCorrect = 0; } // pl_main.c:339-341 decrement then activate
    const step = nativeStepFor(p.state);
    if (step === "STAND" || step === "WALK" || step === "CROUCH" || step === "JUMP" || step === "FALL") { // pl_main.c:342-344
      if (p.unk72) { B.buttonsCorrect = 0; } // pl_main.c:345-346
      else if (!p.unk46 && (pad.tapped & PAD_SQUARE)) { // pl_main.c:347-349
        doBladeDash(p, world); // RicSetBladeDash pl_setstep.c:458-469 (no combo reset)
        p._bladeEntryTick = p.tick; // entry tick: blade_dash branch must not advance (shortcut-entry parity, 61-tick dash)
      }
    }
  }
}
function checkHighJumpInput(p, pad, world) {
  if (!p.comboButtons || !Array.isArray(p.comboButtons) || p.comboButtons.length < 2) p.comboButtons = [{buttonsCorrect:0,timer:0},{buttonsCorrect:0,timer:0}];
  if (!p.comboButtons[0] || typeof p.comboButtons[0].buttonsCorrect !== "number") p.comboButtons[0] = {buttonsCorrect:0,timer:0};
  if (!p.comboButtons[1] || typeof p.comboButtons[1].buttonsCorrect !== "number") p.comboButtons[1] = {buttonsCorrect:0,timer:0};
  const B = p.comboButtons[1];
  if (B.buttonsCorrect === 0) {
    if ((pad.tapped & PAD_DOWN) && pad.heldPrev === 0) { B.timer = 16; B.buttonsCorrect++; } // pl_main.c:358-362 isolated tap
  } else if (B.buttonsCorrect === 1) {
    if (pad.tapped & PAD_UP) { B.timer = 16; B.buttonsCorrect++; } // pl_main.c:367-371 return: same-tick Cross ignored
    else if (--B.timer === 0) { B.buttonsCorrect = 0; } // pl_main.c:372-374
  } else if (B.buttonsCorrect === 2) {
    if (B.timer && --B.timer === 0) { B.buttonsCorrect = 0; } // pl_main.c:377-380 early return
    else if ((pad.tapped & PAD_CROSS) && !p.unk46) { // pl_main.c:381
      const step = nativeStepFor(p.state);
      const ok = step === "CROUCH" || step === "STAND" || (step === "JUMP" && p.vy > 1) || step === "FALL"; // pl_main.c:382-384 vy>FIX(1)
      if (ok) {
        if (p.unk72) { B.buttonsCorrect = 0; } // pl_main.c:385-390
        else { doHighJump(p, false, world); B.buttonsCorrect = 0; p._highEntryTick = p.tick; } // RicSetHighJump + pl_main.c:389 reset on success (timer left as decremented)
      }
    }
  }
}

// ---------------------------------------------------------------- state machine
// input: {left,right,down,up,jumpHeld, jumpTapped, attackTapped, leftTapped,
//   rightTapped, upTapped, downTapped, highJumpTapped, bladeDashTapped}
// Source combos (preserved): Down+X slide; X during slide = slide-kick;
// X early in jump = backflip; Down,Up+X = high jump;
// Up,Down,Forward+Square = blade dash.
// Direct shortcuts (prototype only, V/B): highJumpTapped=V,
// bladeDashTapped=B.
function stepPlayer(world, input) {
  updatePlayerState(world, input);
  // damage-test hazard (default-on). No-op (and no property) after F2 hides it;
  // runs after player physics so contact uses this tick's post-move body box,
  // and before updateFactories so a spawn and its E31 child share the tick
  // timing of the existing touchEnemy path.
  updateHurtbox(world);
  updateFactories(world);
  // Maintain true PLAYER fields for afterimage capture (pl_utils.c Init reads
  // PLAYER.animCurFrame / facingLeft / palette). animCurFrame is the pose PNG
  // id (ANIMS[animKey].steps[animStep][0]); palette is constant PAL_RICHTER
  // (palettes.h:61). Done before Init so the ring stores this tick's pose,
  // exactly like native capture after the step (pl_main.c:772).
  if (world.player) {
    world.player.animCurFrame = poseOf(world.player);
    world.player.facingLeft = world.player.facing < 0 ? 1 : 0;
    if (typeof world.player.palette !== "number") world.player.palette = PAL_RICHTER;
  }
  // Session14 afterimage lifecycle (pl_main.c:463 timer loop -> 495 expiry,
  // status gate -> 742 Disable, 772 Init, 811 Draw; order after step).
  if (isNoAfterimageState(world.player)) DisableAfterImage(world, 1, 4);
  InitRicAfterImage(world, input);
  DrawRicAfterImage(world);
  updateAgunea(world);
}
function updatePlayerState(world, input) {
  const p = world.player;
  p.tick++;
  world.tick++;
  world.g_GameTimer = (world.g_GameTimer | 0) + 1;
  p.jumpHeld = !!input.jumpHeld;
  p.aguneaHeld = !!(input.up && input.attackHeld);
  // Session16 native combo parser input (pl_main.c:499-513 edges).
  // Pad masks are built from the existing boolean input; explicit
  // *Tapped edges (Node test driver) are ORed in so the tapped mask is exact.
  const pn_heldPrev = p._padHeldPrev || 0;
  let pn_pressed = 0;
  if (input.left) pn_pressed |= PAD_LEFT;
  if (input.right) pn_pressed |= PAD_RIGHT;
  if (input.down) pn_pressed |= PAD_DOWN;
  if (input.up) pn_pressed |= PAD_UP;
  if (input.attackHeld || input.attackTapped) pn_pressed |= PAD_SQUARE;
  if (input.jumpHeld || input.jumpTapped) pn_pressed |= PAD_CROSS;
  let pn_tapped = pn_pressed & (pn_heldPrev ^ pn_pressed);
  if (input.leftTapped) pn_tapped |= PAD_LEFT;
  if (input.rightTapped) pn_tapped |= PAD_RIGHT;
  if (input.downTapped) pn_tapped |= PAD_DOWN;
  if (input.upTapped) pn_tapped |= PAD_UP;
  if (input.attackTapped) pn_tapped |= PAD_SQUARE;
  if (input.jumpTapped) pn_tapped |= PAD_CROSS;
  const pn_pad = { pressed: pn_pressed, tapped: pn_tapped, heldPrev: pn_heldPrev };
  if (!p.comboButtons || !Array.isArray(p.comboButtons) || p.comboButtons.length < 2) p.comboButtons = [{buttonsCorrect:0,timer:0},{buttonsCorrect:0,timer:0}];
  checkBladeDashInput(p, pn_pad, world);
  checkHighJumpInput(p, pn_pad, world);
  p.bladeStage = p.comboButtons[0].buttonsCorrect;
  p.bladeTimer = p.comboButtons[0].timer;
  p.comboTimer = p.comboButtons[1].timer;
  p._padHeldPrev = pn_pressed;

  if (p.runTimer > 0) p.runTimer--;
  if (p.doubleTapTimer > 0) p.doubleTapTimer--;
  // Eager combo decrements removed (was comboTimer-- / bladeTimer-- here):
  // the native parser owns the timers (decrement inside check* per pl_main.c).
  if (!p.grounded) p.jumpAge++;

  const e = world.enemy;
  if (world.freezeTimer > 0) world.freezeTimer--;
  if (p.poisonTimer > 0) {
    if (--p.poisonTimer === 0) {
      // PL_T_POISON 0x800 expiry: flame is frozen at FACTORY per rope
      // (createWhip reads poisonTimer once). A live fiery rope keeps its
      // spawn-frozen flame=true until its own life ends; the NEXT
      // createWhip reads 0 and spawns normal 0x138. Dead rope state must
      // not leak flame into the next spawn.
      if (!world.whip || !world.whip.active) { /* no live rope to preserve; next spawn normal */ }
    }
  }
  if (p.plT10 > 0) p.plT10--;
  if (p.plT12 > 0) p.plT12--;
  if (p.plT3 > 0) p.plT3--;
  if (p.plTInvincible > 0) p.plTInvincible--; // PL_T_INVINCIBLE (RicSetInvincibilityFrames kind1)
  if (p.plTInvincibleScene > 0) { p.plTInvincibleScene--; if (p.plTInvincibleScene === 0) RicSetInvincibilityFrames(world, 1, 16); } // PL_T_INVINCIBLE_SCENE expiry chain (pl_main.c timer loop)
  if (p.plTAfterImageDisable > 0) { DisableAfterImage(world, 0, 0); p.plTAfterImageDisable--; if (p.plTAfterImageDisable === 0) func_8015CC28(world); } // PL_T_AFTERIMAGE_DISABLE 4f re-enable
  // Track4 native PL_T_2 (damage palette) + PL_T_4 (4-corner shimmer); render-only
  // fields (pl_main.c:444-446,479-484,447-457,737). tickDigest unchanged.
  if (typeof p.plT2 !== "number") p.plT2 = 0;
  if (typeof p.plT4 !== "number") p.plT4 = 0;
  if (typeof p.damagePalette !== "number") p.damagePalette = PAL_RICHTER;
  if (typeof p.palette !== "number") p.palette = PAL_RICHTER;
  if (p.plT2 > 0) { p.palette = p.damagePalette & 0x7FFF; if (--p.plT2 === 0) p.palette = PAL_RICHTER; }
  // P5: while the ice palette is live its CLUT content cycles every 4 frames
  // (d_37d8.c:161-166); recompute from g_GameTimer, the counter the whip model
  // already proved against the native palette probe. Cleared when PL_T_2 ends.
  p.clutWords = (p.plT2 > 0 && (p.palette & 0x7FFF) === PAL_CC_BLUE_EFFECT_A)
    ? animatedEffectClut(p.palette, world.g_GameTimer) : null;
  if (p.plT4 > 0) {
    var _a = (world.tick & 0xF) * 256;
    var _c = function () { return Math.floor((rsinF(_a) + 0x1000) / 64) + 0x60; };
    if (!Array.isArray(p.cbCorners) || p.cbCorners.length < 4) p.cbCorners = [{ r: 0x60, g: 0x60, b: 0x60 }, { r: 0x60, g: 0x60, b: 0x60 }, { r: 0x60, g: 0x60, b: 0x60 }, { r: 0x60, g: 0x60, b: 0x60 }];
    var _v0 = _c(); p.cbCorners[0] = { r: _v0, g: _v0, b: _v0 }; _a += 0x200;
    var _v1 = _c(); p.cbCorners[1] = { r: _v1, g: _v1, b: _v1 }; _a += 0x200;
    var _v3 = _c(); p.cbCorners[3] = { r: _v3, g: _v3, b: _v3 }; _a += 0x200;
    var _v2 = _c(); p.cbCorners[2] = { r: _v2, g: _v2, b: _v2 };
    p.enableColorBlend = true;
    if (--p.plT4 === 0) p.enableColorBlend = false;
  }
  if (e.flash > 0) e.flash--;
  if (e.dead && e.respawn > 0) {
    e.respawn--;
    if (e.respawn === 0) { e.dead = false; e.hp = e.maxHp; }
  }
  // Native order: the player step runs before entity updates, so a latch
  // set by an entity this tick is only visible to the player step next
  // tick (e.g. finish latch f169, unlock f170). Snapshot it here.
  p._latchAtTickStart = p.unk4E;
  updateProjectiles(world);
  updatePrizes(world);
  updateParticles(world);
  updateWhipFire(world);

  // Native pl_whip.c:84-86: whip entity is destroyed when unk46 is 0.
  // updateWhip nulls it on the first post-attack tick; no retract tail.
  if (p.unk46 === 0 && world.whip) updateWhip(world, input);

  // Facing follows held direction unless attacking/whipping (unk46 gate),
  // stunned, or sliding/skidding (sprite must keep facing the slide/skid direction).
  if (p.unk46 === 0 && p.state !== "stun" && p.state !== "slide" && p.state !== "slide_kick" && p.state !== "blade_dash" && p.state !== "backflip" && p.state !== "stop_run") {
    if (input.left && !input.right) p.facing = -1;
    else if (input.right && !input.left) p.facing = 1;
  }

  // Double-tap detection (same direction tapped within window, grounded only).
  // Ignored while whipping or airborne so taps cannot prime a run through those states.
  const canDoubleTap = p.unk46 === 0 && p.grounded && (p.state === "stand" || p.state === "walk");
  if ((input.leftTapped || input.rightTapped) && canDoubleTap) {
    const dir = input.leftTapped ? -1 : 1;
    if (p.doubleTapDir === dir && p.doubleTapTimer > 0) {
      p.state = "run"; setAnim(p, "run"); p.runTimer = RUN_TIMER_MAX;
      // Run/sprint: DO NOT add func_8015CC28 here (native RicSetRun pl_setstep.c:47 has no
      // enable). Trail re-arms via PL_T_AFTERIMAGE_DISABLE 4f expiry after RUN begins.
    }
    p.doubleTapDir = dir;
    p.doubleTapTimer = DOUBLE_TAP_WINDOW;
  }

  // Session16: native combo parser runs every tick at the top of
  // updatePlayerState (before whip/state dispatch); old unlocked-only
  // trackers deleted here so whip/slide/stun prime the combo natively.

  const wasGrounded = p.grounded;

  // --- whip lockout (unk46 == 1) ---
  if (p.unk46 === 1) {
    DisableAfterImage(world, 1, 1); // RicStepStand/Jump/Crouch step_s 0x40 (pl_steps.c:71/214/407)
    // Grounded step_s 0x40 stance switches while pose < 3 (pl_steps.c:72-78
    // stand Down -> crouch whip; :408-414 crouch !Down -> stand whip).
    // animStep < 3 mirrors PLAYER.pose < 3 in the demo's frame model.
    if (p.grounded && p.animStep < 3 && p.animKey === "whip_stand" && input.down) {
      p.state = "crouch"; setAnim(p, "whip_crouch");
    } else if (p.grounded && p.animStep < 3 && p.animKey === "whip_crouch" && !input.down) {
      p.state = "stand"; setAnim(p, "whip_stand");
    }
    advanceAnim(p);
    if (!p.grounded) {
      p.vy += GRAVITY_NORMAL;
      if (p.vy > MAX_FALL_VY) p.vy = MAX_FALL_VY;
    } else {
      p.vy = 0; p.vx *= 0.8;
    }
    physicsStep(p, world);
    updateWhip(world, input);
    if (p.animEnded) {
      // Session 13 / native pl_steps.c:81-87 (stand), :416-422 (crouch),
      // :241-247 (air): if Square is still held when the attack pose ends,
      // this is the SECOND Square -> brandish. step_s 0x40 -> 0x41,
      // unk46 1 -> 2. Only the arm blueprint is spawned; NO rope (BP_WHIP)
      // is re-created -- world.whip stays alive and keeps updating.
      if (input.attackHeld && p.stepS === 0x40) {
        const stance = !p.grounded ? "air"
          : (p.animKey === "whip_crouch" || p.state === "crouch") ? "crouch" : "stand";
        p.unk46 = 2;
        p.stepS = 0x41;
        // pl_whip.c:88-99: a live step-2 rope is forced to step 1 with zero
        // velocity; unk88 is 2 facing right / 3 facing left, unk8C = 0x600.
        // The rope is NOT recreated and its life pin is left untouched.
        if (world.whip) {
          world.whip.step = 1;
          world.whip.unk88 = p.facing < 0 ? 3 : 2;
          world.whip.unk8C = 0x600;
          world.whip.unk84 = 0;
          world.whip.aim = 0;
          // Native also sets palette PAL_UNK_148 (pl_whip.c:92). The demo
          // records it; rope tiles are baked once from palette 0x138 and no
          // 0x148 bake ships in assets/, so the CLUT swap is unrendered.
          world.whip.palette = 0x148;
          for (const seg of world.whip.segs) { seg.vx = 0; seg.vy = 0; }
        }
        if (stance === "air") setAnim(p, "brandish_air");
        else if (stance === "crouch") setAnim(p, "brandish_crouch");
        else setAnim(p, "brandish_stand");
        world.arm = {
          active: true, slot: 31, aim: 0, stance,
          facing: p.facing, x: p.x, y: p.y,
          animCurFrame: brandishNeutralFrame(stance, p.facing),
        };
        return;
      }
      p.unk46 = 0;
      // Native pl_whip.c:84-86: rope entity is destroyed when unk46
      // returns to 0. Kill it on the same frame (no WHIP_LIFE_EXTRA
      // retract tail after a non-brandish attack ends).
      world.whip = null;
      if (!p.grounded) {
        // Air attack release: pl_steps.c:248-252 sets step_s = 0 and anim
        // D_80155528 (air_tail), step stays JUMP -- not the fall anim.
        p.state = "jump"; p.stepS = 0; setAnim(p, "air_tail");
      } else if (p.animKey === "whip_crouch" || (input.down && p.state === "crouch")) {
        p.state = "crouch"; p.stepS = 0; setAnim(p, "crouch_hold");
      } else {
        p.state = "stand"; p.stepS = 0; setAnim(p, "stand");
      }
    }
    // Walking off a ledge while whipping starts a fall (the whip animation
    // is kept until it ends; only the fall state is marked for landing).
    if (wasGrounded && !p.grounded && !p.animEnded && p.state !== "fall") {
      p.state = "fall";
    }
    // Enemy touch while whipping (no i-frames in prototype).
    touchEnemy(world);
    return;
  }

  // --- brandish hold (unk46 == 2, step_s == 0x41) --------------------------
  // Native pl_steps.c:94-101 / :430-437 / :255-262: hold the single-frame
  // body pose while Square is down. The rope continues updating; this branch
  // owns updateWhip because the retract gate at the top of updatePlayerState
  // is `unk46 === 0` (do NOT touch it -- no double-step). pl_whip.c:497-500
  // destroys the arm entity as soon as unk46 returns to 0 on release.
  if (p.unk46 === 2) {
    DisableAfterImage(world, 1, 1); // brandish hold step_s 0x41 (pl_steps.c:95/256/431)
    advanceAnim(p);
    p.vx = 0; // frozen in all three brandish stances
    if (!p.grounded) {
      p.vy += GRAVITY_NORMAL;
      if (p.vy > MAX_FALL_VY) p.vy = MAX_FALL_VY;
    }
    const holdPreGrounded = p.grounded, holdPreVy = p.vy;
    physicsStep(p, world);
    if (world.whip) updateWhip(world, input); // rope continues, owned here
    // Collision transitions while brandished (pl_collision.c):
    //   landed from the air (case 2, :98-118) -> stand/crouch brandish anim
    //   walked off a ledge (CHECK_FALL :156-160) -> JUMP + whip_air anim.
    if (!holdPreGrounded && p.grounded) {
      if (holdPreVy > HARD_LAND_VY) { p.state = "crouch"; setAnim(p, "brandish_crouch"); }
      else { p.state = "stand"; setAnim(p, "brandish_stand"); }
      p.vy = 0;
    } else if (holdPreGrounded && !p.grounded) {
      p.state = "jump"; setAnim(p, "whip_air");
    }
    touchEnemy(world);
    updateBrandishArm(world, input); // re-select arm frame from D-pad aim
    if (!input.attackHeld) {
      // Release -> arm + rope self-destruct (pl_whip.c:497-500 / :84-86):
      // unk46 = 0 kills both before the draw, no retract tail.
      p.unk46 = 0; p.stepS = 0; world.arm = null; world.whip = null;
      if (!p.grounded) { p.state = "jump"; p.stepS = 0; setAnim(p, "air_tail"); }
      else if (p.animKey === "brandish_crouch" || p.state === "crouch") {
        p.state = "crouch"; setAnim(p, "crouch_hold");
      } else {
        p.state = "stand"; setAnim(p, "stand");
      }
    }
    return;
  }

  // --- subweapon throw lock (unk46 == 3, D_801555E8 ground / D_80155638 air) ---
  if (p.unk46 === 3) {
    if (p.stepS === 0x42) DisableAfterImage(world, 1, 1); // step_s 0x42 whip tail (pl_steps.c:103/264); status master also covers stand/jump
    advanceAnim(p);
    if (!p.grounded) {
      p.vy += GRAVITY_NORMAL;
      if (p.vy > MAX_FALL_VY) p.vy = MAX_FALL_VY;
    } else {
      p.vy = 0; p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    }
    physicsStep(p, world);
    if (p.animEnded) {
      p.unk46 = 0; p.stepS = 0;
      if (!p.grounded) { p.state = "jump"; p.stepS = 0; setAnim(p, "air_tail"); }
      else { p.state = "stand"; setAnim(p, "stand"); }
    }
    if (wasGrounded && !p.grounded && !p.animEnded && p.state !== "fall" && p.state !== "jump") p.state = "fall";
    touchEnemy(world);
    return;
  }

  // --- item crash lock (unk46 == 4) ---
  // RicStepThrowDaggers / RicStepStandInAir / RicStepEnableFlameWhip /
  // RicStepHydrostorm / RicStepGenericSubwpnCrash (pl_steps.c). Anim-end
  // exits are checked BEFORE advanceAnim (poseTimer<0 semantics), which
  // adds the native +1 tick after the last pose frame.
  if (p.unk46 === 4) {
    const crashed = p.state;
    if (crashed === "throw_daggers") {
      if (p.stepS === 0) { p.throwTimer = 0x200; p.stepS = 1; }
      else {
        if (input.left && !input.right) p.facing = -1;
        else if (input.right && !input.left) p.facing = 1;
        if (--p.throwTimer === 0) { p.unk46 = 0; p.unk4E = 1; p.state = "stand"; p.stepS = 0; setAnim(p, "stand"); }
      }
      if (input.jumpTapped && p.unk46 === 4) { doJump(p, false, false); p.unk46 = 0; p.unk4E = 1; p.throwTimer = 0; }
      else if (!p.grounded && p.unk46 === 4) { p.state = "fall"; setAnim(p, "fall"); p.vy = FALL_INIT_VY; p.unk46 = 0; p.unk4E = 1; p.throwTimer = 0; }
      if (p.unk46 === 4) advanceAnim(p);
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    if (crashed === "stand_in_air") {
      if (p.stepS === 0) { p.vy += 0x3800 / 65536; if (p.vy > 0) { p.vy = 0; p.stepS = 1; } }
      else if (p._latchAtTickStart) { p.unk46 = 0; p.state = "jump"; p.stepS = 0; p.unk44 = 0; setAnim(p, "air_tail"); }
      if (p.unk72) p.vy = 0;
      if (p.unk46 === 4) advanceAnim(p);
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    if (crashed === "flame_whip") {
      // RicStepEnableFlameWhip: pose 181 first tick spawns E33 + appear;
      // anim end or airborne exits with blink + poison 0x800.
      if (poseOf(p) === 181 && p.animTime === 0 && !p.flameCircleDone) {
        p.flameCircleDone = true;
        createFactory(world, 35, { createdBy: "player", parent: p, x: p.x, y: p.y, facing: p.facing, tag: "flameCircle" });
        S(world, SFXREF.WEAPON_APPEAR);
      }
      if (p.animEnded || !p.grounded) {
        const airborne = !p.grounded && !p.animEnded;
        p.unk46 = 0; p.poisonTimer = 0x800;
        createFactory(world, 33, { createdBy: "player", paramsBase: 0x45 << 8, tag: "ricBlinkExit" });
        if (airborne) { p.state = "fall"; setAnim(p, "fall"); }
        else { p.state = "stand"; p.stepS = 0; setAnim(p, "stand"); }
        p.flameCircleDone = false;
      } else advanceAnim(p);
      if (!p.grounded && p.unk46 === 4) p.vy += GRAVITY_NORMAL;
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    if (crashed === "hydrostorm") {
      if (p.animEnded) { p.unk46 = 0; p.state = "stand"; p.stepS = 0; setAnim(p, "stand"); }
      else if (!p.grounded) { p.unk46 = 0; p.state = "fall"; setAnim(p, "fall"); }
      else advanceAnim(p);
      if (p.unk46 === 4 && !p.grounded) p.vy += GRAVITY_NORMAL;
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    // Generic subweapon crash (Rebound/Vibhuti/Bible/Stopwatch/Agunea):
    // exit only on the native unk4E latch or airborne, per
    // RicStepGenericSubwpnCrash. The anim is NOT a timeout.
    if (p._latchAtTickStart) {
      p.unk46 = 0;
      p.state = "stand"; p.stepS = 0; setAnim(p, "stand");
    } else if (!p.grounded) {
      p.unk46 = 0;
      p.state = "fall"; setAnim(p, "fall");
    } else advanceAnim(p);
    if (p.unk46 === 4 && !p.grounded) p.vy += GRAVITY_NORMAL;
    physicsStep(p, world);
    touchEnemy(world);
    return;
  }

  // --- stun ---
  if (p.state === "stun") {
    advanceAnim(p);
    p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    if (!p.grounded) p.vy += GRAVITY_NORMAL;
    physicsStep(p, world);
    if (p.grounded) p.vy = 0;
    if (p.animEnded) {
      p.state = "stand"; p.stepS = 0; setAnim(p, "stand");
      if (typeof p.plT4 !== "number") p.plT4 = 0;
      p.plT4 = 16; // Track4 PL_T_4 arm on leaving HIT (pl_main.c:737 falling edge), 16f shimmer
    }
    touchEnemy(world);
    return;
  }

  // --- slide kick (RicStepSlideKick; grounded or airborne) ---
  if (p.state === "slide_kick") {
    // Kick-bounce: Square held while the kick entity is in contact
    // (unk44 & 0x80, set by applySpecialHit) rebounds into the backflip.
    if (input.attackHeld && (p.unk44 & 0x80)) {
      doBackflip(p, SLIDE_KICK_BOUNCE_VY);
      physicsStep(p, world);
      return;
    }
    advanceAnim(p);
    const prevVx = p.vx;
    p.vx = moveToward(p.vx, 0, 0.0625); // RicDecelerateX FIX(0.0625)
    if ((prevVx < 0 && input.right) || (prevVx > 0 && input.left)) {
      p.vx = moveToward(p.vx, 0, DECEL_GROUND); // pressing against motion
    }
    p.vy += SLIDE_KICK_GRAVITY;
    if (p.vy > MAX_FALL_VY) p.vy = MAX_FALL_VY;
    p.landVy = p.vy; p.landVx = p.vx;
    physicsStep(p, world);
    if (p.grounded) {
      // Landing: halve X, flip facing, land_from_air_run crouch (kind 3).
      const nvx = p.vx / 2;
      p.facing = -p.facing;
      p.state = "crouch"; p.stepS = 4; setAnim(p, "land_run");
      p.vx = nvx; p.vy = 0;
    } else if ((p.vx < 0 && (p.vx > -SLIDE_KICK_TURN_SPEED || p.vx === 0)) ||
               (p.vx > 0 && (p.vx < SLIDE_KICK_TURN_SPEED || p.vx === 0))) {
      // Speed decayed (or wall stopped, vx zeroed by physics): flip
      // facing, halve X, continue as the D_80155788 air turn in jump.
      p.facing = -p.facing;
      p.vx /= 2;
      p.state = "jump"; p.stepS = 2; setAnim(p, "slide_kick_air");
      p.unk44 = 0xA;
    } else if (p.animEnded) {
      p.state = "fall"; setAnim(p, "fall");
    }
    applySpecialHit(world);
    return;
  }

  // --- blade dash (RicStepBladeDash; grounded or airborne) ---
  if (p.state === "blade_dash") {
    if (p._bladeEntryTick !== p.tick) advanceAnim(p); // combo entry: don't advance (matches shortcut entry, 61-tick dash)
    p.vx = moveToward(p.vx, 0, BLADE_DASH_DECEL);
    if (p.grounded) p.vy = 0; // airborne: no gravity until the fall below
    physicsStep(p, world);
    applySpecialHit(world);
    if (p.animEnded) {
      p.unk46 = 0; // pl_steps.c:1511-1517 clears RicSetBladeDash unk46=5
      p.state = "stand"; p.stepS = 0; setAnim(p, "stand"); p.vx = 0;
      if (!p.grounded) { p.state = "fall"; setAnim(p, "fall"); p.vy = FALL_INIT_VY; }
    } else if (!p.grounded && p.animStep >= BLADE_DASH_AIR_POSE) {
      // Pose >= 0x12 in the air: RicSetFall (X cleared, vy = 2).
      p.unk46 = 0; // pl_steps.c:1511-1517
      p.state = "fall"; setAnim(p, "fall"); p.vx = 0; p.vy = FALL_INIT_VY;
    }
    return;
  }

  // --- airborne (jump / fall) ---
  if (!p.grounded) {
    // Gravity: jump-hold branch while rising.
    // TODO(jump-hold): with GRAVITY_NORMAL steps of 0.21875 the vy band
    // [vy < 3/8 && vy > -1/8] is skipped in one tick (verified: hold vs tap
    // apex/rise both 70.3px, identical vy traces), so GRAVITY_JUMP_HOLD has
    // no observable effect. Do not change constants until the thresholds/
    // units are re-checked against pl_collision.c (no source copied here).
    if (p.state === "high_jump") {
      // RicStepHighJump (pl_steps.c:1531-1589): dedicated branch, no GRAVITY_NORMAL.
      if (typeof p.highJumpTimer !== "number") p.highJumpTimer = 0;
      p.highJumpTimer++; // pl_steps.c:1540
      if (p.stepS === 0) {
        // Zero-g phase: vy stays -7.5. Ceiling stepS2 omitted (no ceiling flag; trainer has none).
        if (p.highJumpTimer > HIGH_JUMP_TIMER_MAX) {
          p.stepS = 1;
          p.vy = HIGH_JUMP_RESET_VY; // -0x60000 (pl_steps.c:1563)
        }
      } else if (p.stepS === 1) {
        p.vy += HIGH_JUMP_PHASE1_GRAVITY; // +0x6000/tick (pl_steps.c:1572)
        if (p.vy > HIGH_JUMP_EXIT_VY) {
          p.state = "fall"; setAnim(p, "fall"); // D_80155534 (pl_steps.c:1586)
        }
      } else if (p.stepS === 2) {
        if (p.highJumpTimer > 4) {
          p.state = "fall"; setAnim(p, "fall"); // D_80155534 (pl_steps.c:1586)
        }
      }
    } else if (p.state === "jump") {
      const g = (p.vy < 3 / 8 && p.vy > -1 / 8 && p.jumpHeld) ? GRAVITY_JUMP_HOLD : GRAVITY_NORMAL;
      p.vy += g;
    } else {
      p.vy += GRAVITY_NORMAL;
    }
    if (p.vy > MAX_FALL_VY) p.vy = MAX_FALL_VY;
    // Air control toward walk/run speed.
    const want = (input.left ? -1 : 0) + (input.right ? 1 : 0);
    if (want !== 0) {
      const target = want * (p.unk44 === 0x10 ? RUN_SPEED : WALK_SPEED);
      p.vx = moveToward(p.vx, target, DECEL_AIR);
    } else {
      p.vx = moveToward(p.vx, 0, DECEL_AIR);
    }
    // Jump -> fall transition when descending (high_jump exits at vy>+0.5 above).
    if (p.state === "jump" && p.vy > 0 && p.animKey !== "fall") {
      p.state = "fall"; setAnim(p, "fall");
    }
    if (!(p.state === "high_jump" && p._highEntryTick === p.tick)) advanceAnim(p); // combo entry: don't advance (shortcut-entry parity)
    // Backflip / slide-kick-air end -> fall continuation (while airborne).
    if (p.animEnded && (p.state === "backflip" || p.state === "slide_kick_air")) {
      p.state = "fall"; setAnim(p, "fall");
    }
    const beforeY = p.y;
    void beforeY;
    p.landVy = p.vy; p.landVx = p.vx;
    const wasFallingFast = p.vy > HARD_LAND_VY;
    physicsStep(p, world);
    if (p.grounded) {
      p.vy = 0;
      S(world, wasFallingFast ? SFXREF.STOMP_HARD_B : SFXREF.STOMP_SOFT_A);
      // Landing branch (mirrors RicCheckInput CHECK_GROUND).
      if (Math.abs(p.landVx) > 1.5) {
        p.state = "crouch"; p.stepS = 4; setAnim(p, "land_run");
      } else if (wasFallingFast) {
        p.state = "crouch"; p.stepS = 4; setAnim(p, "crouch_hard");
      } else if (input.down) {
        p.state = "crouch"; p.stepS = 0; setAnim(p, "crouch_hold");
      } else if (want !== 0) {
        p.state = "walk"; p.stepS = 0; setAnim(p, "walk");
      } else {
        p.state = "stand"; p.stepS = 0; setAnim(p, "stand");
      }
      p.unk44 = 0;
      p.jumpAge = 0;
    } else {
      // Walked off ledge -> fall. Seed with the source fall-start
      // velocity (RicSetFall) instead of keeping near-zero momentum.
      // Airborne specials (high_jump/backflip/slide_kick_air) keep their state.
      const airSpecial = p.state === "jump" || p.state === "high_jump" || p.state === "backflip" || p.state === "slide_kick_air";
      if (!airSpecial && p.state !== "fall") {
        p.state = "fall"; setAnim(p, "fall");
        if (p.vy < FALL_INIT_VY) p.vy = FALL_INIT_VY;
      }
      // Air specials: native combos already fired at the top of
      // updatePlayerState (check* before dispatch); only the V/B
      // shortcuts remain here (separate from the native parser).
      const airJumpFamily = p.state === "jump" || p.state === "fall" || p.state === "backflip";
      if (airJumpFamily && input.highJumpTapped) {
        doHighJump(p, want !== 0, world);
      } else if (airJumpFamily && input.bladeDashTapped) {
        doBladeDash(p, world);
      // Backflip: X again early in a jump
      // only (source: PLAYER.pose < 2, i.e. animStep < 2 within
      // BACKFLIP_WINDOW; FALL takes a normal jump instead, below).
      } else if (p.state === "jump" &&
                 p.animStep < 2 && p.jumpAge <= BACKFLIP_WINDOW && input.jumpTapped) {
        doBackflip(p);
      } else if (p.state === "fall" && p.jumpAge <= 8 && input.jumpTapped) {
        // Fall-start jump (source RicStepFall PL_T_5 window, ~8 ticks).
        doJump(p, want !== 0, false);
      } else if (input.attackTapped && p.state !== "high_jump") {
        // Air subweapon (Up+Square) vs air whip (Square): Up-held wins.
        if (p.unk46 === 0 && input.up && trySubweapon(world, input)) {
          // trySubweapon already latched unk46=3 + air throw anim.
        } else {
          // Air whip (Square) — only on a fresh press, not while held.
          // RicStepHighJump has no attack check, so high_jump cannot
          // whip-cancel (backflip/jump/fall can, via RicStepJump/Fall).
          p.state = "jump"; p.stepS = 0x40; p.unk46 = 1;
          setAnim(p, "whip_air"); world.whip = createWhip(p, world);
          S(world, p.poisonTimer > 0 ? SFXREF.RIC_FLAME_WHIP : SFXREF.RIC_WHIP_ATTACK);
          SGrunt(world);
        }
      }
    }
    applySpecialHit(world);
    touchEnemy(world);
    return;
  }

  // --- grounded states ---
  p.vy = 0;
  const want = (input.left ? -1 : 0) + (input.right ? 1 : 0);

  // High jump / blade dash shortcuts (grounded stand/walk/run).
  // Native combos already fired at the top of updatePlayerState; only
  // the direct V/B shortcuts remain here (separate from native parser).
  if (p.state === "stand" || p.state === "walk" || p.state === "run") {
    if (input.highJumpTapped) {
      doHighJump(p, want !== 0, world);
      physicsStep(p, world);
      p.highJumpTimer++; // entry move is first step tick (RicMain: set then step same tick)
      applySpecialHit(world);
      touchEnemy(world);
      return;
    }
    if (input.bladeDashTapped) {
      doBladeDash(p, world);
      physicsStep(p, world);
      applySpecialHit(world);
      return;
    }
  }

  // Crash first in stand/walk/run (CHECK_CRASH precedes CHECK_SLIDE/JUMP/ATTACK).
  if (input.crashTapped && (p.state === "stand" || p.state === "walk" || p.state === "run")) {
    if (tryCrash(world, input)) {
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
  }

  // Slide entry: Down + Jump tap in stand/walk/run (RicCheckInput CHECK_SLIDE).
  if ((p.state === "stand" || p.state === "walk" || p.state === "run") && input.down && input.jumpTapped) {
    p.state = "slide"; p.stepS = 0; setAnim(p, "slide"); func_8015CC28(world); // RicSetSlide pl_setstep.c:439
    p.vx = p.facing * SLIDE_SPEED;
    p.specialHitDone = false;
    S(world, SFXREF.RIC_SLIDE_SKID);
    advanceAnim(p);
    physicsStep(p, world);
    applySpecialHit(world);
    touchEnemy(world);
    return;
  }

  if (p.state === "slide") {
    // Crash beats slide-kick in the slide (RicStepSlide CHECK_CRASH first).
    if (input.crashTapped && tryCrash(world, input)) {
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    advanceAnim(p);
    p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    // In the slide, X follows the source (Cross during the first five
    // slide poses); Down+X outside that window restarts the slide.
    if (input.jumpTapped && p.animStep < 5) {
      doSlideKick(p, world);
    } else if (input.down && input.jumpTapped) {
      p.state = "slide"; p.stepS = 0; setAnim(p, "slide"); func_8015CC28(world); // RicSetSlide restart
      p.vx = p.facing * SLIDE_SPEED;
      p.specialHitDone = false;
      S(world, SFXREF.RIC_SLIDE_SKID);
    } else if (p.animEnded) {
      p.state = "stand"; p.stepS = 0; setAnim(p, "stand");
    }
    physicsStep(p, world);
    // Sliding off a ledge starts a fall instead of sliding in mid-air.
    if (!p.grounded && p.state === "slide") {
      p.state = "fall"; setAnim(p, "fall"); p.vy = FALL_INIT_VY;
    }
    applySpecialHit(world);
    touchEnemy(world);
    return;
  }

  // (slide_kick / blade_dash are handled in the dedicated pre-airborne
  // branches above, since both can be airborne.)

  if (p.state === "crouch") {
    // Native combos already fired at the top of updatePlayerState; only
    // the V/B shortcuts remain (separate from the native parser).
    if (input.highJumpTapped) {
      doHighJump(p, want !== 0, world);
      physicsStep(p, world);
      applySpecialHit(world);
      touchEnemy(world);
      return;
    }
    if (input.bladeDashTapped) {
      doBladeDash(p, world);
      physicsStep(p, world);
      applySpecialHit(world);
      return;
    }
    // Crouch + Jump is a slide (source RicStepCrouch calls CHECK_SLIDE
    // before its fallback jump). This matters in real play: Down is usually
    // held long enough for Richter to enter crouch before X is tapped.
    if (input.down && input.jumpTapped) {
      p.state = "slide"; p.stepS = 0; setAnim(p, "slide"); func_8015CC28(world); // RicSetSlide pl_setstep.c:439
      p.vx = p.facing * SLIDE_SPEED;
      p.specialHitDone = false;
      S(world, SFXREF.RIC_SLIDE_SKID);
      advanceAnim(p);
      physicsStep(p, world);
      applySpecialHit(world);
      touchEnemy(world);
      return;
    }
    // Crouch + Jump = jump out (RicStepCrouch).
    if (input.jumpTapped) {
      doJump(p, want !== 0, false);
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    if (input.attackTapped) {
      if (p.unk46 === 0 && input.up && trySubweapon(world, input)) {
        physicsStep(p, world);
        touchEnemy(world);
        return;
      }
      // Direct crash check comes after Square in crouch (source order).
      if (input.crashTapped && tryCrash(world, input)) {
        physicsStep(p, world);
        touchEnemy(world);
        return;
      }
      p.unk46 = 1; p.stepS = 0x40; setAnim(p, "whip_crouch");
      p.vx = 0; world.whip = createWhip(p, world);
      S(world, p.poisonTimer > 0 ? SFXREF.RIC_FLAME_WHIP : SFXREF.RIC_WHIP_ATTACK);
      SGrunt(world);
      advanceAnim(p);
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    if (input.crashTapped && tryCrash(world, input)) {
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    if (input.down) {
      // Hold crouch (crouch-in plays once, then crouch_hold loops).
      if (p.animKey === "crouch_in" || p.animKey === "crouch_hard" || p.animKey === "land_run") {
        advanceAnim(p);
        if (p.animEnded) { setAnim(p, "crouch_hold"); p.stepS = 0; }
      } else {
        advanceAnim(p);
        if (p.animEnded) setAnim(p, "crouch_hold"); // freeze on pose 18
      }
      p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    } else {
      // Release: landing recovery (land_run/crouch_hard) must finish before
      // walking/standing up, otherwise the 16/18t landing pose shows for 1 tick.
      const recovery = p.animKey === "land_run" || p.animKey === "crouch_hard";
      if (recovery && !p.animEnded) {
        advanceAnim(p);
        p.vx = moveToward(p.vx, 0, DECEL_GROUND);
      } else if (want !== 0) {
        p.state = "walk"; p.stepS = 0; setAnim(p, "walk");
        advanceAnim(p);
      } else {
        p.state = "stand"; p.stepS = 0; setAnim(p, "stand_up");
        advanceAnim(p);
        if (p.state === "stand" && p.animKey === "stand_up" && p.animEnded) {
          setAnim(p, "stand");
        }
      }
    }
    physicsStep(p, world);
    touchEnemy(world);
    return;
  }

  // Stand / walk / run shared grounded checks. Native RicCheckInput order
  // (pl_collision.c:191-202) is JUMP -> ATTACK -> CROUCH; the old demo order
  // (CROUCH first) swallowed Down+Square into crouch and never started the
  // whip, breaking the stand -> crouch-brandish path via case 64 Down.
  // Jump entry (CHECK_JUMP).
  if (input.jumpTapped) {
    doJump(p, want !== 0, p.state === "run");
    physicsStep(p, world);
    touchEnemy(world);
    return;
  }
  // Subweapon entry (Up+Square inside RicDoAttack) vs whip entry.
  if (input.attackTapped) {
    if (p.unk46 === 0 && input.up && trySubweapon(world, input)) {
      physicsStep(p, world);
      touchEnemy(world);
      return;
    }
    // Native RicDoAttack (pl_setstep.c:290-301) forces PL_S_STAND for
    // stand/walk/run attacks; the arm stance table then reads step 0.
    p.state = "stand"; p.unk46 = 1; p.stepS = 0x40; setAnim(p, "whip_stand");
    p.vx = 0; world.whip = createWhip(p, world);
    S(world, p.poisonTimer > 0 ? SFXREF.RIC_FLAME_WHIP : SFXREF.RIC_WHIP_ATTACK);
    SGrunt(world);
    advanceAnim(p);
    physicsStep(p, world);
    touchEnemy(world);
    return;
  }
  // Crouch entry (CHECK_CROUCH) -- checked after ATTACK per native order.
  if (input.down && !input.jumpTapped) {
    const wasRun = p.state === "run";
    p.state = "crouch"; p.stepS = 1; setAnim(p, "crouch_in");
    if (wasRun) p.vx = 0;
    advanceAnim(p);
    physicsStep(p, world);
    touchEnemy(world);
    return;
  }

  if (p.state === "stand") {
    if (want !== 0) {
      // From stand, facing press -> walk (run via double-tap above).
      p.state = "walk"; p.stepS = 0; setAnim(p, "walk");
      p.vx = want * WALK_SPEED;
    } else if (p.unk46 === 0 && input.up) {
      // Up held during a brandish cannot route to press_up (native f31 su
      // stays brandished); the unk46 === 2 branch returns above anyway.
      if (p.animKey !== "press_up") { p.stepS = 1; setAnim(p, "press_up"); }
      else advanceAnim(p);
      p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    } else {
      if (p.animKey === "press_up") setAnim(p, "stand"); // press_up is a hold-loop; release returns to idle
      advanceAnim(p);
      // ric_anim_stand is POSE_END in source: it freezes on the last
      // pose (7) after its 591 ticks. Do not re-enter it here; inputs
      // above (walk/press_up) and the grounded checks before this
      // block still transition out. The stand_up getup anim (D_801554E0)
      // also runs in this state and DOES finish into stand.
      if (p.animKey === "stand_up" && p.animEnded) setAnim(p, "stand");
      p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    }
  } else if (p.state === "walk") {
    if (want === 0) {
      p.state = "stand"; p.stepS = 0; setAnim(p, "stand");
      p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    } else {
      advanceAnim(p);
      p.vx = want * WALK_SPEED;
    }
  } else if (p.state === "run") {
    if (want === 0 || p.vx * want < 0) {
      // Run release or reversal -> stop_run skid then stand (RicStepRun).
      // Reversal skids instead of snapping to the reverse run pose.
      p.state = "stop_run"; p.stepS = 0; setAnim(p, "stop_run");
      advanceAnim(p);
    } else {
      advanceAnim(p);
      p.vx = want * RUN_SPEED;
    }
  } else if (p.state === "stop_run") {
    advanceAnim(p);
    p.vx = moveToward(p.vx, 0, DECEL_GROUND);
    if (p.animEnded) {
      p.state = "stand"; p.stepS = 0; setAnim(p, "stand");
    }
  } else {
    p.state = "stand"; setAnim(p, "stand");
  }

  physicsStep(p, world);
  // Grounded but fell off ledge (walked off platform edge).
  if (!p.grounded) {
    p.state = "fall"; setAnim(p, "fall"); p.vy = FALL_INIT_VY;
  }
  touchEnemy(world);
}

function doJump(p, moving, fromRun) {
  if (moving) {
    setAnim(p, "jump_move");
    p.vx = p.facing * (fromRun ? RUN_SPEED : WALK_SPEED);
    p.unk44 = fromRun ? 0x10 : 0;
  } else {
    setAnim(p, "jump_stand");
    p.vx = 0;
    p.unk44 = 4;
  }
  p.state = "jump";
  p.stepS = 0;
  p.vy = JUMP_VY;
  p.grounded = false;
  p.jumpAge = 0;
}

function doHighJump(p, moving, world) {
  void moving; // RicSetHighJump always sets facing * FIX(1.25)
  setAnim(p, "high_jump");
  p.state = "high_jump";
  p.stepS = 0;
  p.highJumpTimer = 0; // RicSetHighJump g_Player.high_jump_timer = 0 (pl_setstep.c:149)
  p.vx = p.facing * WALK_SPEED;
  p.vy = HIGH_JUMP_VY;
  p.grounded = false;
  p.jumpAge = 0;
  if (p.comboButtons && p.comboButtons[1]) p.comboButtons[1].buttonsCorrect = 0; // pl_main.c:389 reset on success (timer left)
  p.comboTimer = (p.comboButtons && p.comboButtons[1]) ? p.comboButtons[1].timer : 0;
  p.specialHitDone = false;
  if (world) { S(world, SFXREF.VO_ATTACK_C); func_8015CC28(world); } // RicSetHighJump pl_setstep.c:151
}

function doBackflip(p, vy) {
  // RicStepJump backflip (and the slide-kick contact bounce, same anim):
  // backward FIX(-1.5) via RicSetSpeedX, vy FIX(-2.625) (bounce FIX(-4.5)),
  // unk44 |= 0xA with bit 4 cleared, step_s = 2. Facing does not flip.
  p.vx = p.facing * -BACKFLIP_VX;
  p.vy = (typeof vy === "number") ? vy : BACKFLIP_VY;
  p.unk44 = (p.unk44 | 0xA) & ~4;
  p.state = "backflip";
  p.stepS = 2;
  setAnim(p, "backflip");
}

function doSlideKick(p, world) {
  // RicSetSlideKick: unk44 = 0, vy FIX(-2), speed FIX(5.5), posY -= 4.
  p.state = "slide_kick";
  p.stepS = 0;
  setAnim(p, "slide_kick");
  p.y -= 4;
  p.vy = SLIDE_KICK_VY;
  p.vx = p.facing * SLIDE_SPEED;
  p.unk44 = 0;
  p.specialHitDone = false;
  if (world) { S(world, SFXREF.VO_ATTACK_B); func_8015CC28(world); } // RicSetSlideKick pl_setstep.c:451
}

function doBladeDash(p, world) {
  p.state = "blade_dash";
  p.stepS = 0;
  setAnim(p, "blade_dash");
  p.vx = p.facing * BLADE_DASH_SPEED;
  p.vy = 0;
  p.specialHitDone = false;
  p.unk46 = 5; // RicSetBladeDash pl_setstep.c:463 (cleared by blade-dash branch pl_steps.c:1511-1517)
  // comboButtons[0] intentionally NOT reset (native keeps stage 3 until expiry).
  if (p.comboButtons && p.comboButtons[0]) { p.bladeStage = p.comboButtons[0].buttonsCorrect; p.bladeTimer = p.comboButtons[0].timer; }
  if (world) { S(world, SFXREF.VO_ATTACK_C); S(world, SFXREF.RIC_SLIDE_SKID); func_8015CC28(world); } // RicSetBladeDash pl_setstep.c:466
}

// Native specials are B_WEAPON entities, not player-body hits:
//   RicEntitySlideKick   entity 23, PL_W_KICK       hitboxState 2, 9x9
//   func_80160D2C        entity 39, PL_W_23         hitboxState 2, 9x9
//   RicEntityBladeDash   entity 24, PL_W_BIBLE_BEAM hitboxState 2, 20x20
//   func_80160F0C        entity 29, PL_W_HIGHJUMP   hitboxState 2, 12x12
// (pl_blueprints.c:719-745,747-779,781-803,805-825; hitboxState copied by
// RicSetSubweaponParams at pl_blueprints.c:92-107). They therefore run
// through the same defender loop as the whip/subweapons and hit every
// stage entity whose hitboxState shares class bit 2, including candles and
// breakable containers. Keep the dummy path; add the container defenders.
function applySpecialHit(world) {
  const p = world.player;
  if (p.state !== "slide" && p.state !== "slide_kick" && p.state !== "blade_dash" && p.state !== "high_jump") return;
  const box = attackBoxOf(p);
  if (!box) return;
  const a = aabbOf(box);
  // Defender pass (collision.h:248-284): containers are stage entities with
  // hitboxState 2, so they break exactly like candles do.
  breakContainersInBox(world, a, SPECIAL_ATTACK_HITBOX_STATE);
  const e = world.enemy;
  if (e.dead) return;
  const eBox = { x0: e.cx - e.halfW, y0: e.bottom - e.halfH * 2, x1: e.cx + e.halfW, y1: e.bottom };
  const overlap = aabbOverlap(a, eBox);
  if (p.state === "slide_kick") {
    if (overlap) p.unk44 |= 0x80;
    else p.unk44 &= ~0x80;
  }
  // Defender class gate: an inactive/zero-state enemy is not hittable
  // (collision.h:250-252,270-278).
  const hittable = e.hitboxState && hitClassMatches(SPECIAL_ATTACK_HITBOX_STATE, e.hitboxState);
  if (overlap && hittable && !p.specialHitDone) {
    p.specialHitDone = true;
    e.hp -= 1;
    e.flash = 12;
    if (e.hp <= 0) { e.dead = true; e.respawn = 120; }
  }
}

function touchEnemy(world) {
  const p = world.player;
  // All four specials are attack states: contact with the dummy is a hit
  // (applySpecialHit via attackBoxOf), not a stun, mirroring their source
  // attack entities coexisting with the player hurtbox.
  if (p.state === "slide" || p.state === "slide_kick" || p.state === "blade_dash" || p.state === "high_jump") return;
  const e = world.enemy;
  if (e.dead) return;
  const hb = hurtboxOf(p);
  const a = aabbOf(hb);
  const eBox = { x0: e.cx - e.halfW, y0: e.bottom - e.halfH * 2, x1: e.cx + e.halfW, y1: e.bottom };
  if (aabbOverlap(a, eBox)) {
    // Simple stun + knockback (prototype stand-in for RicStepHit).
    // Knockback must clear the combined half-widths (6 + 8) or the player
    // stays overlapped after recovery and re-stuns indefinitely.
    if (p.state !== "stun") {
      S(world, Math.random() < 0.5 ? SFXREF.VO_PAIN_B : SFXREF.VO_PAIN_C);
      p.state = "stun"; p.stepS = 0; setAnim(p, "stun");
      // Native RicStepHit element response (pl_steps.c:515-657): damagePalette,
      // PL_T_2 frames and the E31 row are all element-dependent. Ice has NO
      // blink (the ICE branch breaks before the 0x53 fallback); it spawns
      // BP_HIT_BY_ICE instead, which this prototype does not model. The
      // prototype dummy carries no element word, so enemy.hitEffect stands in
      // for PLAYER.hitParams & ~0x1F (pl_main.c:546-547); default 0 keeps the
      // old PAL_CC_RED_EFFECT_A / 6f / 0x53 path byte-for-byte.
      const damageEffect = (world.enemy && typeof world.enemy.hitEffect === "number") ? world.enemy.hitEffect : 0;
      const rx = ricDamageReaction(damageEffect);
      // P2 mapper owns the spawn set (DARK|HOLY together = two independent
      // native ifs); P5 owns the palette/timer. For every single element the
      // two tables agree, and 0 (the dummy default) stays one 0x53 factory.
      for (const _bp of blinkParamsForHit(damageEffect)) {
        createFactory(world, 33, { createdBy: "player", paramsBase: _bp << 8, tag: "ricBlinkHit" });
      }
      p.damagePalette = rx.palette & 0x7FFF;
      p.plT2 = rx.frames;
      p.palette = p.damagePalette;
      p.clutWords = animatedEffectClut(p.palette, world.g_GameTimer);
      // Native RicStepHit case 0 -> RicResetPose() (pl_steps.c:441-446)
      // clears unk46; RicEntityWhip (:84-86) + RicEntityArmBrandishWhip
      // (:497-500) then destroy the rope + arm on their next update.
      p.unk46 = 0; world.arm = null; world.whip = null;
      p.vx = (p.x < e.cx ? -1 : 1) * 3;
      p.vy = -1.5;
      p.grounded = false;
    }
  }
}

// ---------------------------------------------- Session18 P2 hit/death blink
// Native event entry points for the blink rows that have no other engine
// caller. Ported surface = every E31 (BP_RIC_BLINK) spawn on the native branch
// plus the player-state side effects the branch performs alongside it. The
// prototype has no PL_S_DEAD state machine, so RicStepDead and
// RicStepDeadPrologue mark the state and spawn the effect but do not run the
// dissolve/revive choreography; the E31 entity itself is state-independent
// (FLAG_POS_PLAYER_LOCKED | FLAG_KEEP_ALIVE_OFFCAMERA, pl_blueprints.c:1823).
function spawnBlinkForParams(world, params, tag) {
  const out = [];
  for (const param of params) {
    out.push(createFactory(world, 33, { createdBy: "player", paramsBase: (param & 0xFF) << 8, tag }));
  }
  return out;
}
// pl_steps.c:495-658 case 0 (step_s 0). `prevStep`/`prevStepS` are accepted
// for signature parity; the prototype stun is the single damageKind-2 posture.
function RicStepHit(world, damageEffect, damageKind, prevStep, prevStepS) {
  const p = world.player;
  if (!p) return [];
  const fx = damageEffect | 0;
  p.unk46 = 0; world.arm = null; world.whip = null; // RicResetPose (:441-446)
  p.state = "stun"; p.stepS = 0; setAnim(p, "stun");
  // Native damage palette + PL_T_2 timer: THUNDER keeps PAL_RICHTER 6f
  // (:522-528), FIRE 0x160 16f (:619-620), CUT 0x166 16f (:627-628),
  // ICE 0x169 12f (:630-635; the flagged 0x8169 is kept on damagePalette and
  // masked at draw, per the P5 model), DARK 0x164 16f (:642-643),
  // HOLY 0x168 8f (:650-651), generic 0x166 6f (:611-612).
  if (fx & ELEMENT_THUNDER) { p.damagePalette = PAL_RICHTER; p.plT2 = 6; }
  else if (fx & ELEMENT_FIRE) { p.damagePalette = PAL_CC_FIRE_EFFECT; p.plT2 = 0x10; }
  else if (fx & ELEMENT_CUT) { p.damagePalette = PAL_CC_RED_EFFECT_A; p.plT2 = 0x10; }
  else if (fx & ELEMENT_ICE) { p.damagePalette = PAL_FLAG | PAL_CC_BLUE_EFFECT_A; p.plT2 = 0xC; }
  else if (fx & ELEMENT_DARK) { p.damagePalette = PAL_CC_DARK_EFFECT; p.plT2 = 0x10; }
  else if (fx & ELEMENT_HOLY) { p.damagePalette = PAL_CC_GREEN_EFFECT_A; p.plT2 = 8; }
  else { p.damagePalette = PAL_CC_RED_EFFECT_A; p.plT2 = 6; }
  p.palette = p.damagePalette & 0x7FFF;
  // P5: ICE needs the live 0x169 page words immediately; other ids resolve
  // through the static table and get null here.
  p.clutWords = animatedEffectClut(p.palette, world.g_GameTimer);
  return spawnBlinkForParams(world, blinkParamsForHit(fx), "ricBlinkHit");
}
// pl_steps.c:906-970 case 0. Ported: the blink row, the state mark (:969) and
// the playerDraw colour flush (:964-968). Dissolve steps 1-3 are not ported.
function RicStepDead(world, damageEffects, damageKind, prevStep, prevStepS) {
  const p = world.player;
  if (!p) return [];
  const fx = damageEffects | 0;
  p.unk46 = 0; world.arm = null; world.whip = null;
  // pl_steps.c:969 is step_s++ -> 1, but the prototype has no PL_S_DEAD
  // dissolve machine (case 1-3, :971-1050), so the step_s==3 hold gate
  // (:986, used by rows 0x4A/0x4C/0x4D) is set directly: the blink releases
  // after its native 26-frame alpha ramp instead of leaking forever.
  p.state = "dead"; p.stepS = 3;
  p.cbCorners = [
    { r: 0x80, g: 0x80, b: 0x80 }, { r: 0x80, g: 0x80, b: 0x80 },
    { r: 0x80, g: 0x80, b: 0x80 }, { r: 0x80, g: 0x80, b: 0x80 },
  ];
  p.enableColorBlend = true;
  return spawnBlinkForParams(world, blinkParamsForDeath(fx), "ricBlinkDead");
}
// pl_steps.c:1162-1279. Both row-9 spawns are the revive blink at case 0
// (:1173) and case 7 (:1275); this helper is the single spawn hook.
function RicStepDeadPrologue(world) {
  const p = world && world.player;
  if (!p) return [];
  p.unk46 = 0; world.arm = null; world.whip = null;
  p.state = "dead_prologue"; p.stepS = 0;
  RicSetInvincibilityFrames(world, 0, 4); // :1170 timers[PL_T_INVINCIBLE_SCENE] = 4
  return spawnBlinkForParams(world, [9], "ricBlinkDeadPrologue");
}

// ---------------------------------------------------------------- subweapons
// defOf(id) maps the extracted SUBWEAPON_DEFS row (indices above).
function defOf(id) {
  const d = SUBWEAPON_DEFS[id] || SUBWEAPON_DEFS[0];
  return { attack: d[0], heartCost: d[1], attackElement: d[2], chainLimit: d[3], nfi: d[4], stun: d[5], anim: d[6], blueprint: d[7], hitboxState: d[8], hitEffect: d[9], crashId: d[10] };
}
function countProjectiles(world, weaponId) {
  let n = 0;
  for (const pr of world.projectiles) if (pr.weaponId === weaponId) n++;
  return n;
}
function surfaceTopAt(x, y) {
  let best = null;
  for (const s of LEVEL.solids) {
    if (x >= s.x && x <= s.x + s.w && s.y >= y - 1) {
      if (best === null || s.y < best) best = s.y;
    }
  }
  return best === null ? LEVEL.groundTop : best;
}
function breakContainer(world, c) {
  if (!c || c.broken) return;
  // Glass break pair (e_misc.h:988): fixed CONTAINER_BREAK + positional
  // GLASS_E only if vol > 0. Pan/vol units are 0-127 / ±8 for VolPan.
  if (world.sfx) {
    world.sfx.playSfx(SFXREF.CONTAINER_BREAK);
    const dx = Math.abs(c.x - world.player.x) / 256;
    const pan = Math.max(-1, Math.min(1, (c.x - world.player.x) / 128));
    const vol = Math.max(0, Math.min(127, Math.round(127 * (1 - dx))));
    if (vol > 0) world.sfx.playSfxVolPan(SFXREF.GLASS_E, vol, Math.round(pan * 8));
  }
  c.broken = true;
  for (let i = 0; i < 9; i++) {
    const s = SHARDS_9[i];
    world.particles.push({ x: c.x + s[0], y: c.y + s[1], vx: s[0] * 0.05, vy: -1 - (i % 3), life: 40, kind: "shard", frame: s[2] });
  }
  for (let i = 0; i < 24; i++) {
    world.particles.push({ x: c.x + ((i % 7) - 3) * 3, y: (c.y - 20) - (i % 5) * 4, vx: 0, vy: 0.5, life: 30, kind: "liquid" });
  }
  // Child icon becomes a falling prize (EntityPrizeDrop conversion).
  world.prizes.push({ x: c.x, y: c.y - 72, vx: 0, vy: 0, itemId: c.itemId, landed: false, life: 0, kind: "weapon" });
}
function collectPrize(world, prize) {
  const p = world.player;
  const plw = ITEM_TO_PLW[prize.itemId] || PL_W_NONE;
  if (plw === PL_W_NONE) return;
  if (p.subWeapon === plw) {
    S(world, SFXREF.HEART_PICKUP);
    p.hearts = Math.min(p.heartsMax, p.hearts + 5);
  } else {
    if (p.subWeapon !== PL_W_NONE) {
      const oldItem = PLW_TO_ITEM[p.subWeapon];
      if (oldItem) {
        // Source: collect_subweapon.h CollectSubweapon — params=old item,
        // posY=PLAYER.posY+12, vy=-2.5, vx=backward 2 (step 7 sparkle drop).
        world.prizes.push({ x: p.x, y: p.y + 12, vx: -p.facing * 2, vy: -2.5, itemId: oldItem, landed: false, life: 0, kind: "weapon" });
      }
    }
    S(world, SFXREF.ITEM_PICKUP);
    p.subWeapon = plw;
  }
}
function updatePrizes(world) {
  const p = world.player;
  const hb = bodyBoxOf(p);
  const pa = aabbOf(hb);
  for (let i = world.prizes.length - 1; i >= 0; i--) {
    const z = world.prizes[i];
    z.life++;
    if (!z.landed) {
      z.vy += 0.125;
      z.x += z.vx; z.y += z.vy;
      const surf = surfaceTopAt(z.x, z.y);
      if (z.y >= surf - 4) { z.y = surf - 4; z.vy = 0; z.vx = 0; z.landed = true; }
    }
    const zb = { x0: z.x - 4, y0: z.y - 4, x1: z.x + 4, y1: z.y + 4 };
    // Collectable blink: blink 80/64 after land (source) — keep collectable in prototype.
    // Newly ejected prize is uncollectable while sparkleTimer runs (source
    // CollectSubweapon step 7, sparkleTimer=5); prevents instant re-swap.
    if (z.life > 5 && aabbOverlap(pa, zb)) {
      collectPrize(world, z);
      world.prizes.splice(i, 1);
    } else if (z.landed && z.life > 600) {
      world.prizes.splice(i, 1);
    }
  }
}
function updateParticles(world) {
  for (let i = world.particles.length - 1; i >= 0; i--) {
    const q = world.particles[i];
    q.life--;
    q.x += q.vx; q.y += q.vy;
    if (q.kind === "shard") q.vy += 0.125;
    if (q.life <= 0) world.particles.splice(i, 1);
  }
}
function projectileHit(world, pr) {
  const e = world.enemy;
  const a = aabbOf(pr.box);
  // Containers are defenders in the same HitDetection pass as the dummy
  // (collision.h:248-284). This is what native Hydrostorm uses: hitboxState
  // 0x82 = class bit 0x02 + no position test, so every on-screen candle/
  // container breaks even though the E011 entity has no box of its own
  // (pl_subweapon_holywater.c:111-217 leaves hitboxWidth/Height at 0).
  // This pass is NOT gated by pr.invuln: native invincibility is stored on
  // each defender as unk6D[attacker->enemyId] (collision.h:543-560), so an
  // enemy hit can never shield a candle.
  const containerHit = breakContainersInBox(world, a, pr.hitboxState);
  // One-hit per invincibility window (nFramesInvincibility cadence) for the
  // dummy's HP path. Containers above already broke; return null so the
  // Agunea contact latch does not acquire a container pseudo-target during
  // an enemy invincibility window.
  if (pr.invuln > 0) return false;
  let hit = null;
  if (!e.dead && e.hitboxState) {
    const eBox = { x0: e.cx - e.halfW, y0: e.bottom - e.halfH * 2, x1: e.cx + e.halfW, y1: e.bottom };
    // collision.h:248-284. hitboxState bit 0x80 = "hit without a position
    // test" (Hydrostorm subweapons.json[16].hitboxState = 0x82). The defender
    // must pass the native screen gate (collision.h:266-268) and share one
    // attack-class bit (collision.h:270-278: attacker & defender & 0x3E).
    const screenWide = (pr.hitboxState & 0x80) !== 0;
    const overlaps = screenWide
      ? (hydroOnScreen(world, e.x, e.y) && ((pr.hitboxState & e.hitboxState & 0x3E) !== 0))
      : aabbOverlap(a, eBox);
    if (overlaps) {
      pr.invuln = defOf(pr.weaponId).nfi || 4;
      e.hp -= 1; e.flash = 12;
      if (e.hp <= 0) { e.dead = true; e.respawn = 120; }
      hit = e; pr.hitEnemy = true;
      // HitDetection (collision.h:309-318): 1 on overlap, 2 only on
      // integer reflect (hitEffect 3/FLAG_UNK_4000 or 4/FLAG_UNK_8000).
      // Axe tests only 2 (pl_subweapons.c:115); 1 must not bounce it.
      const hitEffect = (e.hitEffect | 0) & 0x7F;
      const eFlags = e.flags | 0;
      if ((hitEffect === 3 && (eFlags & 0x4000)) || (hitEffect === 4 && (eFlags & 0x8000))) {
        pr.hitFlags = 2;
        S(world, SFXREF.METAL_CLANG_E);
      } else {
        pr.hitFlags = 1;
      }
      if (pr.singleHit) pr.dead = true;
    }
  }
  if (containerHit) {
    if (!hit) hit = containerHit;
    // Native HitDetection sets the attacker's hitFlags for any defender,
    // including candles. The dagger step machine keys its step-3 transition
    // off that hit (pl_subweapons.c:511-516), so stop it on the first
    // cloche/candle just as it stops on an enemy.
    if (pr.weaponId === PL_W_DAGGER || pr.weaponId === 21) pr.hitEnemy = true;
    if (pr.singleHit) pr.dead = true;
  }
  return hit;
}
function mkProjectile(weaponId, x, y, vx, vy, half, singleHit, opts) {
  const d = defOf(weaponId);
  const pr = { weaponId, x, y, vx, vy, angle: 0, step: 0, timer: 0, life: 0, invuln: 0, hitEnemy: false, hitFlags: 0,
    box: { cx: x, cy: y, halfW: half[0], halfH: half[1] }, singleHit: !!singleHit, dead: false, nfi: d.nfi || 4, kind: "proj",
    keepAlive: false, entityId: 0, params: 0, factoryTick: -1, justSpawned: false, facing: 1, hitboxState: d.hitboxState };
  if (opts) Object.assign(pr, opts);
  return pr;
}
// Native screen coordinates for bounds/offscreen checks. The prototype
// world is larger than the PSX stage; aguneaScreen() (shared with Agunea)
// gives the 256x240 logical viewport origin. Tests can pin it explicitly
// via world.aguneaViewport = [sx, sy] for a deterministic camera fixture.
// Native posX.i.hi / posY.i.hi are screen coordinates, NOT world Y.
// --- N1 H1: fixture viewport pin (fixture only, NOT a global camera) ---
// Derivation: demo player (840,436) - native player screen (173.4375,196)
// = (666.5625,240) (walk-evidence/N1-dagger/PATCH.md:83-84). With this pin
// demo dagger screens become 173.4375..-26.5625 (f8..f33), destroyed at f34
// by the already-exact offscreen bounds (pl_blueprints.c:490-492).
// After f72 native scroll moves -- dagger is dead by then, so no dagger
// behaviour depends on later scroll. Do NOT hardcode this as the global
// camera; the general fix is a scroll-following camera.
const DAGGER_FIXTURE_VIEWPORT = [666.5625, 240];
function pinDaggerWalkLeftFixture(world) {
  world.aguneaViewport = DAGGER_FIXTURE_VIEWPORT.slice();
  return world.aguneaViewport;
}
// --- N9 Agunea fixture viewport pin (fixture only, NOT a global camera) ---
// Same walk-left native framing as N1: demo player (840,436) - native
// player screen (173.4375,196) = (666.5625,240) (walk-evidence-aesthetics/
// N9-agunea/PATCH.md s4 + v11 extraction AGUNEA_EXTRACTION.md s3). Selects
// only via world.aguneaViewport; aguneaScreen() global default stays
// scroll-following. Do NOT re-globalise: Session10's global pin froze the
// kill window (issue (x)).
const AGUNEA_FIXTURE_VIEWPORT = [666.5625, 240];
function pinAguneaWalkLeftFixture(world) {
  world.aguneaViewport = AGUNEA_FIXTURE_VIEWPORT.slice();
  return world.aguneaViewport;
}
function protoScreen(world) { return aguneaScreen(world); }
function screenPos(world, x, y) { const [sx, sy] = protoScreen(world); return [x - sx, y - sy]; }
// Point-in-solid probe (prototype LEVEL.solids stand-in for tile
// CheckCollision). PLACEHOLDER: native tiles include slopes and many
// effect bits (EFFECT_SOLID/BLOCK/SIDE/slope encodings) that the flat
// training level does not model; only solid/block membership is probed.
function pointInSolid(x, y) {
  for (const s of LEVEL.solids) {
    if (x > s.x && x < s.x + s.w && y > s.y && y < s.y + s.h) return true;
  }
  return false;
}
// RicUpdatePlayerEntities offscreen destroy (pl_blueprints.c:490-493):
// entities without FLAG_KEEP_ALIVE_OFFCAMERA die when screen pos is
// outside [-32,288] x [-16,256] (strict > / < in source).
function offscreenKill(world, pr) {
  const [sx, sy] = screenPos(world, pr.x, pr.y);
  return sx > 288 || sx < -32 || sy > 256 || sy < -16;
}
// ---------------------------------------------------------------- factories
// RicEntityFactory (pl_blueprints.c:577-717) + RicCreateEntFactoryFromEntity
// (:540-560). Blueprint rows are the extracted table above. A player-created
// factory decrements its delay on the creation tick; an entity-created
// factory misses that frame's factory pass and first decrements next tick.
// Delay 0 spawns on the first processed tick. After a spawn cycle the
// delay resets to timerCycle. Child params = paramsBase + (incParamsKind ?
// global spawnIndex : per-cycle index), where paramsBase = (FACTORY param
// << 8). Facing is captured at factory creation (factory facingLeft is not
// updated by follow origins); position follows the origin rule at spawn.
function createFactory(world, bpId, opts = {}) {
  const bp = BLUEPRINT_DEFS[bpId];
  if (!bp || !world.factories) return null;
  const f = {
    blueprint: bpId, entityId: bp[0], amount: bp[1], nPerCycle: bp[2],
    timerCycle: bp[3], kind: bp[4], origin: bp[5], delay: bp[6],
    incParamsKind: bp[7], isNonCritical: bp[8],
    paramsBase: opts.paramsBase || 0, spawnIndex: 0,
    createdTick: world.tick, createdBy: opts.createdBy || "player",
    parent: opts.parent || null,
    facing: opts.facing !== undefined ? opts.facing : world.player.facing,
    x: opts.x !== undefined ? opts.x : world.player.x,
    y: opts.y !== undefined ? opts.y : world.player.y,
    crash: !!opts.crash, tag: opts.tag || null,
  };
  world.factories.push(f);
  return f;
}
function updateFactories(world) {
  const p = world.player;
  if (!world.factories) return;
  for (let i = world.factories.length - 1; i >= 0; i--) {
    const f = world.factories[i];
    if (f.createdBy === "entity" && f.createdTick === world.tick) continue;
    // Origin follow / cancel (pl_blueprints.c:618-659).
    if (f.origin === 9) { // SUBWEAPON_CRASH_PARTICLE
      if (p.unk4E) { world.factories.splice(i, 1); continue; }
      f.x = p.x; f.y = p.y;
    } else if (f.origin === 2) { // FOLLOW_PLAYER
      f.x = p.x; f.y = p.y;
    } else if (f.origin === 3) { // FOLLOW_PLAYER_WHILE_PLAYER_IS_HIT
      if (p.state === "stun") { world.factories.splice(i, 1); continue; }
      f.x = p.x; f.y = p.y;
    } else if (f.origin === 4) { // FOLLOW_PLAYER_WHILE_PLAYER_IS_RUNNING
      if (p.state !== "run") { world.factories.splice(i, 1); continue; }
      f.x = p.x; f.y = p.y;
    } else if (f.origin === 7) { // FOLLOW_PLAYER_WHILE_PLAYER_IS_NOT_HIT
      // Decomp literal: the factory lives only while PL_S_HIT. No live
      // Session-5 weapon path uses origin 7 (BP8/BP9 are unused in RIC),
      // so this branch does not affect the implemented weapons.
      if (p.state !== "stun") { world.factories.splice(i, 1); continue; }
      f.x = p.x; f.y = p.y;
    } else if (f.origin === 8) { // FOLLOW_PARENT_ENTITY
      if (f.parent) { f.x = f.parent.x; f.y = f.parent.y; }
    }
    // DEFAULT (0) / FOLLOW_CAMERA (1) / unused 5/6: position stays at the
    // creation position (source pos / parent pos at creation).
    if (f.delay > 0) {
      f.delay--;
      if (f.delay > 0) continue;
    }
    for (let k = 0; k < f.nPerCycle && f.spawnIndex < f.amount; k++) {
      const params = f.paramsBase + (f.incParamsKind ? f.spawnIndex : k);
      spawnFactoryChild(world, f, params);
      f.spawnIndex++;
    }
    if (f.spawnIndex >= f.amount) world.factories.splice(i, 1);
    else f.delay = f.timerCycle;
  }
}
// Native entity IDs (ric.h entity enum) for factory children.
const ENT_DAGGER = 38, ENT_AXE = 36, ENT_CRASH_AXE = 37, ENT_CROSS = 3, ENT_HOLY = 7, ENT_HOLY_FLAME = 8;
const ENT_BIBLE = 53, ENT_BIBLE_TRAIL = 54, ENT_STOPWATCH = 55, ENT_REBOUND = 42, ENT_VIBHUTI = 43, ENT_HYDRO = 11;
const ENT_CRASH_CROSS = 13, ENT_CRASH_CROSS_BEAM = 12, ENT_BIBLE_CRASH = 51, ENT_BIBLE_BEAM = 52;
const ENT_STOPWATCH_CRASH = 57, ENT_REBOUND_CRASH = 48, ENT_VIBHUTI_CRASH = 46;
const DAGGER_CRASH_OFFSETS = [-5, -9, -3, -13, -5, 1, -7, -1]; // D_80155E98 (C1 verified; counter reset-with-world is a documented divergence — native D_8017588C is boot-only)
const AXE_TRAIL_RGB = [[0x4F,0x4F,0x4F],[0x4F,0x4F,0x4F],[0x4F,0x4F,0x4F],[0x3F,0x3F,0x5F],[0x3F,0x3F,0x5F],[0x3F,0x3F,0x5F],[0x2F,0x2F,0x6F],[0x2F,0x2F,0x6F],[0x1F,0x1F,0x7F],[0x1F,0x1F,0x7F]]; // D_80155E70
// Shared ghost-slot model (same fields as the Richter afterimage ghost:
// frozen position/pose + r0/b0 colour-blend values + blendMode faint flag).
// The axe uses 4 primitive slots and its native D_80155E70 10-step table; the
// ring/publish/draw code is shared with the Richter ghost rasterizer.
function createGhostTrailSlots(n) {
  const out = [];
  for (let i = 0; i < n; i++) out.push({ a: 0, c: 0, copy: 0, xy: null, animCurFrame: 0, r0: 0, b0: 0, blendMode: 0 });
  return out;
}
function axeQuads(world, pr) {
  // Five GT4 prims (pl_subweapons.c:60-88, 154-222): quad 0 is the axe
  // (radius 21 at unk7C + base angles), quads 1-4 are trail copies with
  // fading RGB. Records only; the canvas sprite remains the visual
  // placeholder (see drawAgunea gating to Agunea weapons).
  const clut = ((world.tick >> 1) & 1) + 0x1AB;
  const quads = [];
  for (let i = 0; i < 5; i++) {
    // Main quad RGB is never written in step 0 (zeroed prim buffer);
    // trail drawMode is UNK_100|TPAGE2|TPAGE|HIDE|COLORS|TRANSP = 0x13D.
    quads.push({ xy: [0,0,0,0,0,0,0,0], u: [0,0x18,0,0x18], v: [0,0,0x28,0x28], tpage: 0x1C, clut,
      rgb: [0,0,0], drawMode: i===0 ? 0x100 : 0x13D, priority: (world.player.zPriority||0) - 2, hidden: i!==0 });
  }
  const facingLeft = !!pr.axeFacingLeft;
  const a = [0,0,0,0];
  if (facingLeft) { a[0]=0x560; a[1]=0x2A0; a[2]=0xAA0; a[3]=0xD60; }
  else { a[1]=0x560; a[0]=0x2A0; a[3]=0xAA0; a[2]=0xD60; }
  const x = Math.floor(pr.x), y = Math.floor(pr.y);
  for (let i = 0; i < 4; i++) {
    const ang = (a[i] + pr.angle) & 0xFFF;
    quads[0].xy[i*2] = x + (((rcosF(ang) << 4) * 21) >> 16);
    quads[0].xy[i*2+1] = y - (((rsinF(ang) << 4) * 21) >> 16);
  }
  quads[0].hidden = false;
  pr.quads = quads;
}
function daggerPrims(world, pr, init = false) {
  // Two prims (pl_subweapons.c:481-568, 610-636): GT4 dagger + LINE trail.
  const clut = init ? 0x1AB : ((world.tick >> 1) & 1) + 0x1AB;
  const x = Math.floor(pr.x), y = Math.floor(pr.y);
  const offX = pr.facing < 0 ? -12 : 12, offY = pr.facing < 0 ? -8 : 8;
  // UV order is source-literal: u0=u1=0x18, v0=v2=0x18, u2=u3=0x20,
  // v1=v3=0 (pl_subweapons.c:484-487). RGB is never written (zeroed).
  // CLUT parity uses world.tick as the g_GameTimer stand-in; the native
  // global-timer offset at capture is unresolved (BATCH1 N1/C1).
  // Initialization writes UVs and draw modes, not vertices. The first
  // flying update positions and reveals both primitives (pl_subweapons.c:481–566).
  // Bounce (step 2): rotating GT4 corners, grey 0x60 then fade -2/tick
  // (:587-636). Flight (step 1) records are unchanged.
  let xy = init ? [0, 0, 0, 0, 0, 0, 0, 0] : [x - offX, y - 4, x + offX, y - 4, x - offX, y + 4, x + offX, y + 4];
  let rgb = [0, 0, 0];
  let drawMode = init ? 0x0A : (pr.step === 2 ? 0x37 : 0x02);
  if (!init && pr.step === 2) {
    // Base angles per facing; pr.angle accumulates ROT(11.25)=0x80/tick.
    const a = pr.facing < 0 ? [0xD2, 0x800 - 0xD2, -0xD2, 0x800 + 0xD2] : [0x800 - 0xD2, 0xD2, 0x800 + 0xD2, -0xD2];
    xy = [0, 0, 0, 0, 0, 0, 0, 0];
    for (let i = 0; i < 4; i++) {
      const ang = (a[i] + (pr.angle || 0)) & 0xFFF;
      xy[i * 2] = x + ((rcosF(ang) * 0xCA0) >> 0x14);
      xy[i * 2 + 1] = y + ((rsinF(ang) * 0xCA0) >> 0x14);
    }
    // Grey at timer 0x20 (=0x60), below fades 2/tick; >0x20 stays full.
    const t = pr.timer | 0;
    const grey = t > 0x20 ? 0 : Math.max(0, 0x60 - (0x20 - t) * 2);
    if (grey > 0) rgb = [grey, grey, grey];
    else drawMode = 0x02;
  }
  pr.quads = [{ xy,
    u: [0x18, 0x18, 0x20, 0x20], v: [0x18, 0, 0x18, 0], tpage: 0x1C, clut, rgb, drawMode, priority: (world.player.zPriority || 0) + 2, hidden: init }];
  pr.linePrim = { x0: init ? 0 : x-offY, y0: init ? 0 : y-1, x1: init ? 0 : x - offX * Math.floor((pr.timer||0)/2), y1: init ? 0 : y-1, rgb: [0x7F,0x3F,0], hidden: init || pr.step !== 1 };
}
function spawnSubweapon(world, id) {
  // Back-compat wrapper (tests / older callers): normal throws now go
  // through the factory queue; Agunea keeps its verified immediate path.
  if (id === PL_W_AGUNEA) {
    const ag = mkProjectile(id, world.player.x, world.player.y, 0, 0, [0, 0], false);
    Object.assign(ag, { keepAlive: true, agStep: 0, entityId: 0, readyTick: aguneaReadyTick(world, AGUNEA_BP_SHOT), stickTick: 0, freeHitUsed: 0 });
    world.projectiles.push(ag);
    return;
  }
  const d = defOf(id);
  if (d.blueprint) createFactory(world, d.blueprint, { paramsBase: 0, createdBy: "player", tag: id, crash: false });
}
function spawnFactoryChild(world, f, params) {
  const p = world.player, rng = world.aguneaRng;
  const eid = f.entityId;
  let pr = null;
  const base = { entityId: eid, params, factoryTick: world.tick, justSpawned: true, facing: f.facing, dir: f.facing };
  // --- normal weapons ---
  if (eid === ENT_DAGGER) {
    const wid = f.blueprint === 44 ? 21 : PL_W_DAGGER;
    // RicEntitySubwpnKnife DAGGER_INIT reads PLAYER.facingLeft at spawn
    // (pl_subweapons.c:463) and RicSetSpeedX(FIX(8)) uses that facing (:499).
    // The factory's facingLeft is frozen at crash entry, so use the live
    // player facing; in-flight daggers keep their own vx/facing.
    const dfacing = p.facing;
    pr = mkProjectile(wid, f.x, f.y, 0, 0, [4, 2], false, base);
    pr.facing = dfacing; pr.dir = dfacing;
    if (params & 0xFF00) { pr.y += DAGGER_CRASH_OFFSETS[world.daggerCrashCounter & 7]; world.daggerCrashCounter++; }
    else pr.y -= 9;
    pr.vx = dfacing < 0 ? -8 : 8; pr.vy = 0; pr.step = 1; pr.timer = 0; pr.hitboxState = 2;
    pr.box.cx = pr.x + dfacing * 4; pr.box.cy = pr.y;
    pr.box.facingSign = dfacing;
    daggerPrims(world, pr, true);
    S(world, SFXREF.WEAPON_SWISH_C);
  } else if (eid === ENT_AXE) {
    pr = mkProjectile(PL_W_AXE, f.x, f.y, 0, 0, [12, 12], false, base);
    pr.axeFacingLeft = f.facing >= 0 ? 1 : 0; // (PLAYER.facingLeft + 1) & 1
    pr.angle = pr.axeFacingLeft ? 0x400 : 0xC00;
    pr.vx = f.facing * 2; pr.vy = -6; pr.y -= 12; pr.step = 1; pr.hitboxState = 2;
    pr.axeVol = 0x7F; pr.pose = 0; pr.poseTimer = 0; pr.trail = createGhostTrailSlots(4);
    axeQuads(world, pr);
    S(world, SFXREF.WEAPON_SWISH_C);
  } else if (eid === ENT_CRASH_AXE) {
    pr = mkProjectile(20, f.x, f.y, 0, 0, [12, 12], false, base);
    pr.axeFacingLeft = 0;
    pr.angle = (params & 0xFF) << 9; pr.spin = ((params & 0xFF) << 9) + 0xC00;
    pr.y -= 12; pr.step = 1; pr.hitboxState = 2; pr.axeVel = 16; pr.unkA2 = 0;
    pr.pose = 0; pr.poseTimer = 0; pr.trail = createGhostTrailSlots(4);
    axeQuads(world, pr);
    // Crash-axe quads use spin (unk7C), not angle, for the base offset.
    pr.angle = pr.spin; axeQuads(world, pr); pr.angle = (params & 0xFF) << 9;
  } else if (eid === ENT_CROSS) {
    pr = mkProjectile(PL_W_CROSS, f.x, f.y, 0, 0, [8, 8], false, base);
    pr.angle = 0xC00; pr.vx = f.facing * 3.5625; pr.vy = 0; pr.y -= 8; pr.step = 1; pr.hitboxState = 2;
    pr.crossDir = f.facing; pr.crossCount = 0; pr.crossTrailParent = pr;
    // N4-cross CV1: 64-ring world history (D_80175088[4][128] round-robin slot D_80175888&3, :202,205,221-223; ET_CrossBoomerang unk80/unk84, entity.h:1429-1446). Per-instance Float32Array(64*2) is the demo stand-in for the static ring; single-cross walk capture is identical. Demo pr.x/pr.y are already world, so native +scroll on write / -scroll on read cancel (no terms here). 5087C.c:1527-1542: unk68=0 + CAMERA_LOCKED (0x0C100000), NO PLAYER_LOCKED -> world=screen+scroll, dWorld=velocity. Do NOT player-lock.
    pr.crossHistory = new Float32Array(64 * 2); // world x,y pairs, unk80 index
    pr.crossHistIdx = 0; // unk80
    S(world, SFXREF.RIC_CRASH_CROSS);
    createFactory(world, 5, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: f.facing, tag: "crossTrail" });
  } else if (eid === ENT_HOLY || eid === ENT_HOLY_FLAME || eid === 35 || eid === ENT_HYDRO || eid === ENT_CRASH_CROSS || eid === ENT_CRASH_CROSS_BEAM || eid === 32) {
    // Holy/Cross module entities: shared factory schedules, module steps state.
    pr = hcSpawn(world, f, params, eid);
  } else if (eid === ENT_BIBLE) {
    pr = mkProjectile(PL_W_BIBLE, f.x, f.y, 0, 0, [6, 6], false, base);
    pr.bibleUnk84 = f.facing < 0 ? 0x20 : -0x20;
    pr.bibleUnk80 = 0; pr.bibleUnk82 = 0; pr.bibleUnk7C = 0; pr.bibleUnk7E = 0; pr.bibleUnk86 = 0;
    pr.step = 1; pr.hitboxState = 2;
    pr.quads = [{ xy: [f.x-8,f.y-12,f.x+8,f.y-12,f.x-8,f.y+12,f.x+8,f.y+12], u:[0x98,0xA8,0x98,0xA8], v:[0xD8,0xD8,0xF0,0xF0], tpage:0x1E, clut:0x17F, rgb:[0x80,0x80,0x80], drawMode:0x08, priority:(p.zPriority||0)+1, hidden:true }];
  } else if (eid === ENT_STOPWATCH) {
    pr = mkProjectile(PL_W_STOPWATCH, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.sw84 = 0; pr.sw80 = 0; pr.sw82 = 0; pr.sw7E = 0; pr.swT = 0; pr.sw90 = 0; pr.sw92 = 0; pr.sw88 = 0;
    pr.swFacing = f.facing < 0 ? -1 : 1; // watch's own facing (hysteresis state, 319C4.c:1800-1809); spawn facing seeds it
    pr.crashIndex = (params & 0xFF00) ? ((params >> 8) & 0xFF) : 0;
    pr.step = 1; pr.hitboxState = 0;
    if (pr.crashIndex) {
      if (!world.swSlots) world.swSlots = [null, null, null];
      world.swLastIndex = pr.crashIndex;
      if (pr.crashIndex < 4) world.swSlots[pr.crashIndex - 1] = pr;
      createFactory(world, 66, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: f.facing, tag: "swTimer" });
    } else createFactory(world, 64, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: f.facing, tag: "swCircle" });
    S(world, SFXREF.UI_ALERT);
    if (pr.crashIndex < 2) world.freezeTimer = 999999;
    stopwatchPost(world, pr);
  } else if (eid === ENT_REBOUND || eid === ENT_VIBHUTI || eid === ENT_REBOUND_CRASH || eid === 49 || eid === 50 || eid === 47 || eid === 61 || eid === ENT_VIBHUTI_CRASH) {
    // Rebound/Vibhuti module entities (rvStepEntity): step 0 runs inside
    // rvSpawn via the shared host. Float handlers for these IDs are gone.
    pr = rvSpawn(world, f, params, eid);
  } else if (eid === ENT_BIBLE_CRASH) {
    pr = mkProjectile(26, p.x, p.y, 0, 0, [0, 0], false, base);
    pr.vy = -4; pr.vx = f.facing < 0 ? 12 : -12;
    pr.bcUnk88 = f.facing < 0 ? 1.5 : -1.5; pr.bcUnk7E = f.facing < 0 ? -0x200 : 0x200;
    pr.bcUnk84 = 0x40; pr.bcUnk7C = 0; pr.bcUnk80 = 0; pr.bcUnk82 = 0; pr.bcVolume = 0x60;
    pr.pages = Array.from({length:6}, ()=>({x:p.x,y:p.y,half:8}));
    pr.step = 1; pr.hitboxState = 0;
    pr.quads = [{ xy:[p.x-8,p.y-12,p.x+8,p.y-12,p.x-8,p.y+12,p.x+8,p.y+12], u:[0x98,0xA8,0x98,0xA8], v:[0xD8,0xD8,0xF0,0xF0], tpage:0x1E, clut:0x17F, rgb:[0x40,0x40,0x40], drawMode:0x08, priority:0xC2, hidden:true }];
    pr.pageQuads = Array.from({length:6}, ()=>({ xy:[p.x-8,p.y-8,p.x+8,p.y-8,p.x-8,p.y+8,p.x+8,p.y+8], u:[0x20,0x30,0x20,0x30], v:[0,0,0x10,0x10], tpage:0x1C, clut:0x1AE, rgb:[0,0,0], drawMode:0x08, priority:0xC1, hidden:true }));
  } else if (eid === ENT_BIBLE_BEAM) {
    pr = mkProjectile(17, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.bbUnk7C = f.facing < 0 ? -16 : 16; pr.bbUnk7E = f.facing < 0 ? -2 : 2; pr.bbUnk80 = 0;
    pr.pages = f.parent && f.parent.pages ? f.parent.pages : Array.from({length:6}, ()=>({x:0,y:0}));
    pr.step = 1; pr.hitboxState = 0;
    // S15 BB-3 (A7 F3): native draws no beam prim on the spawn frame (step-0
    // bottom runs on the first update). Leave slots hidden/degenerate here so
    // the spawn frame paints 0 visible quads. First updateBibleBeam tick fills
    // them live via bibleBeamQuads(). Box stays [0,0] until then (render-only).
    pr.quads = Array.from({ length: 6 }, () => ({ xy: [0, 0, 0, 0, 0, 0, 0, 0], rgb: [0, 0, 0], rgbFar: [0, 0, 0], drawMode: 0x435, priority: 0xC2, hidden: true }));
  } else if (eid === ENT_STOPWATCH_CRASH) {
    pr = mkProjectile(27, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.swCrashIndex = 0; pr.swCrashTimer = 0; pr.step = 1; pr.hitboxState = 0;
    // Step 0 falls through to step 1 on the creation tick.
    pr.swCrashIndex = 1;
    createFactory(world, 63, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: f.facing, paramsBase: 1 << 8, tag: "swCrashWatch" });
    pr.swCrashTimer = 0; pr.step = 2;
  } else if (eid === 31) { // blink white (BP_RIC_BLINK) RicEntityPlayerBlinkWhite case 0
    if (func_80162E9C(world, { entityId: 31, params })) return null; // dedup: destroy spawn, native DestroyEntity
    pr = mkProjectile(131, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.blinkAlpha = 0; pr.blinkCount = 0;
    // upperParams=(params&0x7F00)>>8; dataPtr=D_80154FBC[upper&0x3F]; bit 0x40 = pinwheel (pl_blueprints.c:1810-1811)
    const upper = (params & 0x7F00) >> 8;
    pr.blinkUpper = upper;
    pr.blinkRow = upper & 0x3F;
    pr.blinkPinwheel = !!(upper & 0x40);
    pr.blinkRowData = D_80154FBC[pr.blinkRow]; // all 24 rows, any param path (2/0x40/0x47 + 0x43-0x4D/0x53/0x56/0x57/9)
    pr.blinkHold = pr.blinkRowData[7];
    pr.blinkAngleStep = pr.blinkRowData[9]; // unk8A
    // Native case0 falls through to unk82+=unk8A on the creation tick
    // (pl_blueprints.c:1894), so spawn starts at one angStep (512), matching
    // TSV frame0 unk82=512. Step0 D increment is the module init (post-step0).
    // Verts start zeroed (native step0 prim loop writes 0 at unk90=0), not null.
    // Track4 H12: native resets D_80154F7C[i]=i<<9 on EVERY E31 spawn (pl_blueprints.c:1827),
    // then the spawn-tick prim loop adds unk8A so the post-spawn tick sees (i<<9)+step.
    for (let _di = 0; _di < 8; _di++) { D_80154F7C[_di] = _di << 9; D_80154F7C[_di] += pr.blinkAngleStep; }
    pr.blinkUnk82 = pr.blinkAngleStep; pr.blinkVerts = Array.from({ length: 8 }, () => ({ r0: 0, g0: 0, b0: 0, r1: 0, g1: 0, b1: 0, r2: 0, g2: 0, b2: 0, r3: 0, g3: 0, b3: 0 })); pr.blinkClut = pr.blinkRowData[3];
    pr.blinkCount = pr.blinkHold >= 0x7000 ? 8 : pr.blinkHold;
    // Track4 native prim fields (pl_blueprints.c:1820-1840; 4DA70.c:477 tpage conversion).
    pr.blinkTpage = 0x18;
    pr.blinkClut = pr.blinkRowData[3];
    pr.blinkDrawMode = pr.blinkRowData[8] + 0x200 + 0x100 + 0x04;
    pr.blinkPriority = (world.player ? (world.player.zPriority || 148) : 148) + 2;
    if (typeof world._nextPrimIndex !== "number") world._nextPrimIndex = 0;
    pr.blinkPrimIndex = (typeof pr.primIndex === "number" && pr.primIndex >= 0) ? pr.primIndex : (world._nextPrimIndex += 8);
  } else if (eid === 34) { // shrinking power-up ring (Flame Whip)
    pr = mkProjectile(134, p.x, p.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.ring80 = 0x280; pr.ring82 = 0x280; pr.ring84 = 0x240; pr.ring86 = 0x240; pr.ring88 = 0xC0; pr.ring7E = 0; pr.ring7C = 0;
  } else if (eid === 33) { // flame-whip circle (func_801641A0)
    pr = mkProjectile(133, p.x, p.y - 8, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.circleW = 16; pr.circleH = 12; pr.circleShade = 128;
  } else if (eid === 35) { // holy water glass
    pr = mkProjectile(135, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.timer = 20;
  } else if (eid === 56) { // stopwatch circle
    pr = mkProjectile(156, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.circleSize = 0x20; pr.circleTimer = 0;
    // E56 centre is frozen at spawn (FLAG_POS_CAMERA_LOCKED, 319C4.c:1525; no pos store).
    // Keep a dedicated anchor so a future follow-the-player edit cannot silently move it.
    pr.swCircleCX = pr.x; pr.swCircleCY = pr.y;
    stopwatchCircleSectors(pr);
  } else if (eid === 58) { // stopwatch-crash timer entity (func_8016F198)
    pr = mkProjectile(158, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.timer = 0;
  } else if (eid === 64) { // stopwatch sparkle
    pr = mkProjectile(164, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.sparkTimer = 4;
  } else if (eid === 65) { // stopwatch lightning hitbox
    pr = mkProjectile(30, f.x, f.y, 0, 0, [8, 8], false, base);
    pr.step = 1; pr.hitboxState = 2; pr.timer = 0;
  } else if (eid === 32) { // crash cross particles
    pr = mkProjectile(132, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.timer = 0xC0;
  } else if (eid === ENT_BIBLE_TRAIL) { // RicEntitySubwpnBibleTrail E54: 1xGT4 16x16 frozen page
    pr = mkProjectile(100 + eid, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.timer = 7; pr.placeholderKind = eid;
    pr.trailAlpha = 0x60; pr.bibleTrailBrightness = 0x60; pr.bibleTrailUnk7C = 0;
    pr.quads = [{ xy:[f.x-8,f.y-8,f.x+8,f.y-8,f.x-8,f.y+8,f.x+8,f.y+8], u:[0x20,0x30,0x20,0x30], v:[0,0,0x10,0x10], tpage:0x1C, clut:0x19D, rgb:[0x60,0x60,0x60], drawMode:0x01|0x04|0x10|0x100, priority:(p.zPriority||0), hidden:false }];
  } else {
    // Generic decoration / effect child: correct factory cadence and a
    // bounded placeholder lifetime. Visuals are NOT source prims.
    const lifeByEid = {2:24, 4:12, 5:31, 6:200, 9:24, 54:7};
    pr = mkProjectile(100 + eid, f.x, f.y, 0, 0, [0, 0], false, base);
    pr.step = 1; pr.hitboxState = 0; pr.timer = lifeByEid[eid] || 24; pr.placeholderKind = eid;
    if (eid === 4) { pr.x += (rng.next() & 0xF) - 8; pr.y += (rng.next() & 0xF) - 4; pr.vy = 0.5; }
    if (eid === 5) { pr.vy = (rng.next() & 0xFFF) / 65536 + 0.5; }
    if (eid === 6) { pr.trailParent = f.parent || null; pr.angle = 0xC00; pr.trailHistIdx = 0; } // N4-cross CV1: child unk80 starts 0 (decomp zeroed). 4f BP5 stagger gives separation; do NOT seed with params (:447-453). Ring ptr is inherited via parent (:417-418) and read via parent.crossHistory in updateDecoration.
  }
  // S15 BOUNDS-2 (A4 §1b/§3.2): native KEEP (FLAG_KEEP_ALIVE_OFFCAMERA) per
  // entity. mkProjectile defaults keepAlive=false (zeroed native pool);
  // every KEEP entity below sets it true at step 0. The generic cull in
  // updateProjectiles (if (!pr.keepAlive && offscreenKill)) then matches
  // the native RicUpdatePlayerEntities rule exactly; own-bounds stay
  // additional checks. Crash axe (ENT_CRASH_AXE) and normal bible
  // (ENT_BIBLE) start true and clear to false at step3/step4;
  // hv: dagger false (no KEEP), normal axe/cross/crash-axe/bible/
  // stopwatch/rebound/agunea true, holy vial/flame/glass false,
  // vibhuti normal false, vibhuti cloud false, stopwatch circle (E56) false.
  if (pr) {
    if (eid === ENT_DAGGER || eid === ENT_HOLY || eid === ENT_HOLY_FLAME || eid === 35) pr.keepAlive = false;
    else if (eid === ENT_AXE || eid === ENT_CRASH_AXE || eid === ENT_CROSS || eid === ENT_HYDRO || eid === ENT_CRASH_CROSS || eid === ENT_CRASH_CROSS_BEAM || eid === 32 || eid === ENT_BIBLE || eid === ENT_BIBLE_CRASH || eid === ENT_BIBLE_BEAM || eid === ENT_STOPWATCH || eid === ENT_STOPWATCH_CRASH || eid === 58 || eid === 64 || eid === 65 || eid === ENT_REBOUND || eid === ENT_REBOUND_CRASH || eid === 49 || eid === 50 || eid === 61 || eid === ENT_VIBHUTI_CRASH || eid === 31 || eid === 34 || eid === 33 || eid === ENT_BIBLE_TRAIL) pr.keepAlive = true;
    else if (eid === ENT_VIBHUTI || eid === 47 || eid === 56) pr.keepAlive = false;
    else pr.keepAlive = true;
    if (pr.entityId === ENT_DAGGER) { pr.box.cx = pr.x + (pr.dir || pr.facing) * 4; pr.box.cy = pr.y; }
    else { pr.box.cx = pr.x; pr.box.cy = pr.y; }
    world.projectiles.push(pr);
  }
  return pr;
}
// ---------------------------------------------------------------- per-weapon updates
// Each handler runs the native step machine for one entity (pr.step is the
// decomp step). Positions are world floats; FIX velocities are px/tick.
// Tile collisions are probed against LEVEL.solids (see pointInSolid).
function updateDagger(world, pr) {
  // RicEntitySubwpnKnife (pl_subweapons.c:439-645), steps 1..3.
  // Step 1 FLYING: timer++, 8x1px sensor loop at probe +-8, wall bounce
  // timer64 vx=-(vx>>3) vy=-2.5, spark factory, SFX tink, step 2.
  // Hit (hitFlags==1, tested by the dispatch after this handler) -> step 3.
  pr.box.cx = pr.x + (pr.dir || 1) * 4; pr.box.cy = pr.y;
  if (pr.step === 1) {
    pr.timer++;
    const xCol = pr.vx > 0 ? 8 : -8;
    for (let i = 0; i < 8; i++) {
      pr.x += pr.vx > 0 ? 1 : -1;
      if (pointInSolid(pr.x + xCol, pr.y)) {
        pr.timer = 64; pr.vx = -(pr.vx / 8); pr.vy = -2.5;
        pr.box.halfW = 0; pr.box.halfH = 0; pr.hitboxState = 0;
        pr.x += xCol;
        createFactory(world, 42, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, tag: "daggerSpark" });
        pr.x -= xCol;
        S(world, SFXREF.RIC_RSTONE_TINK);
        pr.step = 2;
        // N1 H5: prim freeze on wall tick. Native returns BEFORE prim
        // writes (pl_subweapons.c:527-536); last flying prims persist.
        // (Bounce step-2 prims remain PLACEHOLDER -- see SOLVED.md.)
        return;
      }
    }
    daggerPrims(world, pr);
  } else if (pr.step === 2) { // BOUNCE
    if (--pr.timer === 0) { pr.dead = true; return; }
    pr.x += pr.vx; pr.y += pr.vy; pr.vy += 0.125;
    if (pr.facing < 0) pr.angle = (pr.angle + 0x80) & 0xFFF; else pr.angle = (pr.angle - 0x80) & 0xFFF; // rotate -/+ ROT(11.25)=0x80
    daggerPrims(world, pr);
  } else if (pr.step === 3) { // HIT_ENEMY: timer4 then destroy, no motion
    if (--pr.timer === 0) pr.dead = true;
  }
  pr.box.cx = pr.x + (pr.dir || 1) * 4; pr.box.cy = pr.y;
}
function updateAxe(world, pr) {
  // RicEntitySubwpnThrownAxe (pl_subweapons.c:21-223), steps 1 FLYING / 2 BOUNCE.
  if (pr.step === 1) {
    pr.angle = (pr.angle + (pr.axeFacingLeft ? -0x80 : 0x80)) & 0xFFF;
    if (!(pr.angle & 0x3FF)) {
      SVP(world, SFXREF.WEAPON_SWISH_C, pr.axeVol, 0);
      pr.axeVol = Math.max(0, pr.axeVol - 8);
    }
    pr.vy = Math.min(8, pr.vy + 34 / 128);
    pr.x += pr.vx; pr.y += pr.vy;
    axeQuads(world, pr); axeTrail(world, pr);
    if (screenPos(world, pr.x, pr.y)[1] > 0x100) { pr.dead = true; return; }
    // Wall/Reflect hit (hitFlags==2): enemy-reflect from HitDetection
    // (collision.h:309-318), NOT a tile probe. Axe has no CheckCollision.
    if (pr.hitFlags === 2) {
      pr.hitboxState = 0; pr.box.halfW = 0; pr.box.halfH = 0;
      pr.vx = -pr.vx / 2; pr.vy = -3; pr.step = 2;
    }
  } else if (pr.step === 2) {
    pr.angle = (pr.angle + (pr.axeFacingLeft ? 0xC0 : -0xC0)) & 0xFFF;
    pr.vy = Math.min(8, pr.vy + 18 / 128);
    pr.x += pr.vx; pr.y += pr.vy;
    axeQuads(world, pr); axeTrail(world, pr);
    if (screenPos(world, pr.x, pr.y)[1] > 0x100) pr.dead = true;
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function axeTrail(world, pr) {
  // Trail slots capture the main quad every 3 frames (poseTimer 0->2) and
  // fade over 10 frames through D_80155E70 (pl_subweapons.c:142-222).
  // IMPORTANT: axeQuads() rebuilds quads[1..4] every tick (native prims are
  // persistent), so the frozen slot geometry must be re-applied on EVERY
  // active tick, not only the capture tick. The old copy-once flag left older
  // ghosts with all-zero corners, which is why only a grey rectangle showed.
  if (!pr.trail) return;
  if (pr.poseTimer === 0) {
    const t = pr.trail[pr.pose];
    if (t && pr.quads && pr.quads[0]) {
      t.xy = pr.quads[0].xy.slice(); t.c = 0; t.a = 1; t.copy = 1;
      t.animCurFrame = pr.quads[0].animCurFrame || 0;
    }
    pr.pose = (pr.pose + 1) & 3; pr.poseTimer = 2;
  } else pr.poseTimer--;
  if (pr.quads) for (let i = 0; i < 4; i++) {
    const t = pr.trail[i], q = pr.quads[i + 1];
    if (!t || !q) continue;
    if (t.a) {
      // Shared ghost-slot publish: frozen geometry + native 10-step colour.
      if (t.xy) q.xy = t.xy.slice();
      t.copy = 0;
      const idx = t.c++;
      if (idx < 10) {
        const rgb = AXE_TRAIL_RGB[idx];
        q.rgb = rgb.slice();
        t.r0 = rgb[0]; t.b0 = rgb[2];
        t.blendMode = rgb[0] < 88 ? 16 : 0; // same faint threshold as Richter ghosts
        q.hidden = false;
      } else { t.a = 0; q.hidden = true; }
    }
  }
}
function updateCrashAxe(world, pr) {
  // RicEntityCrashAxe (pl_subweapons.c:227-422), steps 1..3.
  if (pr.travelAngle === undefined) pr.travelAngle = pr.angle;
  if (pr.step === 1) {
    const vel = pr.axeVel;
    pr.axeVel++;
    if (pr.axeVel > 0x28) { pr.unkA2 = 16; pr.step = 2; }
    const ang = pr.travelAngle;
    pr.travelAngle = (pr.travelAngle + 0xC0) & 0xFFF; pr.spin = (pr.spin + 0x80) & 0xFFF;
    pr.vx = (vel * rcosF(ang)) / 65536; pr.vy = -(vel * rsinF(ang)) / 65536;
    pr.x += pr.vx; pr.y += pr.vy;
  } else if (pr.step === 2) {
    if (--pr.unkA2 === 0) { pr.unkA2 = 8; pr.step = 3; }
    const vel = pr.axeVel, ang = pr.travelAngle;
    pr.travelAngle = (pr.travelAngle + 0xC0) & 0xFFF; pr.spin = (pr.spin + 0x80) & 0xFFF;
    pr.vx = (rcosF(ang) * vel) / 65536; pr.vy = -(rsinF(ang) * vel) / 65536;
    pr.x += pr.vx; pr.y += pr.vy;
  } else if (pr.step === 3) {
    if (--pr.unkA2 === 0) {
      if ((pr.params & 0xFF) === 0) { S(world, SFXREF.TELEPORT_BANG_A); S(world, SFXREF.WEAPON_APPEAR); }
      world.player.unk4E = 1; pr.keepAlive = false;
    }
    const vel = pr.axeVel;
    pr.axeVel += 2;
    const ang = pr.travelAngle;
    pr.travelAngle = (pr.travelAngle + 0x28) & 0xFFF; pr.spin = (pr.spin + 0x80) & 0xFFF;
    pr.vx = (rcosF(ang) * vel) / 65536; pr.vy = -(rsinF(ang) * vel) / 65536;
    pr.x += pr.vx; pr.y += pr.vy;
  }
  // Native order (pl_subweapons.c:349-421): the head quads are written first
  // (i=0), then the trail slots copy the CURRENT head geometry + D_80155E70
  // colour. Build the head before axeTrail so a capture freezes this tick's
  // corners, not last tick's. Crash trail remains step-3-only (native slots
  // stay DRAW_HIDE through steps 1-2).
  pr.angle = pr.spin; axeQuads(world, pr);
  if (pr.step === 3) axeTrail(world, pr);
  pr.box.cx = pr.x; pr.box.cy = pr.y;
  if (!pr.keepAlive && offscreenKill(world, pr)) pr.dead = true;
}
function updateCross(world, pr) {
  // RicEntitySubwpnCross (pl_subweapon_cross.c:208-362). Captured dir (not
  // live player facing); ROT(11.25)=0x80, ROT(22.5)=0x100; step 4 falls
  // through to step 5 in the same update. Screen bounds use the captured
  // facing and the logical screen X, per source.
  // Step 1 has NO break in C: the step-2 body (rotate/move/decel) runs
  // every frame from the first update (f9), while the step counter only
  // advances to 2 when PLAYER.pose == 1. PLAYER.pose is the animation
  // step index (stand animStep 1 after the throw lock), not the sprite
  // number — BATCH1 f9 move + f42 step-2 transition both follow from this.
  const p = world.player;
  const dir = pr.crossDir;
  const ax = dir * (1 / 16);
  pr.crossCount++;
  if (pr.step === 1) {
    if (p.animStep === 1) pr.step = 2;
    // fall through to the step-2 body in the same update (literal C)
    crossStep(world, pr, dir, ax, true);
  } else if (pr.step === 2 || pr.step === 3 || pr.step === 4 || pr.step === 5 || pr.step === 7) {
    crossStep(world, pr, dir, ax, false);
  }
  // Trail/particle factories (unk7E & 0xF cadence), steps 2..5 only.
  if (pr.step > 1 && pr.step < 6) {
    const c = pr.crossCount & 0xF;
    if (c === 1 || c === 6 || c === 11) createFactory(world, 3, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, tag: "crossParticle" });
    if (c === 4 || c === 8 || c === 12) createFactory(world, 4, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, paramsBase: 6 << 8, tag: "crossEmber" });
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
  // N4-cross CV1: history write (pl_subweapon_cross.c:353-359). ring[unk80].x = posX.i.hi + scrollX.i.hi (world); ring[unk80].y = posY.i.hi + scrollY.i.hi; unk80=(unk80+1)&0x3F. Write every live frame including step-7 drift. Skip the dead tick (native DestroyEntity returns before tail, :313-315). Demo pr.x/pr.y are already world, so no +/-scroll terms (they cancel identically).
  if (!pr.dead && pr.crossHistory) {
    const h = pr.crossHistory;
    const i = (pr.crossHistIdx & 0x3F);
    h[i * 2] = pr.x; h[i * 2 + 1] = pr.y;
    pr.crossHistIdx = (pr.crossHistIdx + 1) & 0x3F;
  }
}
function crossStep(world, pr, dir, ax, fromStep1) {
  const p = world.player;
  if (pr.step === 1 || pr.step === 2) {
    pr.angle = (pr.angle - 0x80) & 0xFFF;
    pr.x += pr.vx; pr.vx -= ax;
    if (Math.abs(pr.vx) < 0.75) pr.step = pr.step === 1 ? 2 : 3;
  } else if (pr.step === 3) {
    pr.angle = (pr.angle - 0x100) & 0xFFF;
    pr.x += pr.vx; pr.vx -= ax;
    if (Math.abs(pr.vx) > 0.75) pr.step = 4;
  } else if (pr.step === 4) {
    pr.vx -= ax;
    if (Math.abs(pr.vx) > 2.5) pr.step = 5;
    // fall through to step 5 handling in the same update
    crossStep5(world, pr, dir);
  } else if (pr.step === 5) {
    crossStep5(world, pr, dir);
  } else if (pr.step === 7) {
    if (--pr.crossTimer <= 0) { pr.dead = true; return; }
    pr.hitboxState = 0;
    pr.x += pr.vx;
  }
}
function crossStep5(world, pr, dir) {
  const p = world.player;
  const hb = hurtboxOf(p);
  const screenX = screenPos(world, pr.x, pr.y)[0];
  if (Math.abs(pr.x - hb.cx) < hb.halfW + 8 && Math.abs(pr.y - hb.cy) < hb.halfH + 8) {
    pr.step = 7; pr.crossTimer = 0x20;
    return;
  }
  // Source (pl_subweapon_cross.c:302-303): right-facing (facingLeft==0)
  // dies at screenX < -0x20, left-facing dies at screenX > 0x120.
  if ((dir > 0 && screenX < -0x20) || (dir < 0 && screenX > 0x120)) {
    pr.step = 7; pr.crossTimer = 0x20;
    return;
  }
  pr.angle = (pr.angle - 0x80) & 0xFFF;
  pr.x += pr.vx;
}
function updateBible(world, pr) {
  // RicEntitySubwpnBible (319C4.c:2038-2172), adapted from the delivered
  // bible-stopwatch port (slot scheduler replaced by the shared factory;
  // psp_s4=0 per the PSP workaround, Agunea rsin/rcos used instead of
  // the module's Math.sin LUT).
  const p = world.player;
  if (pr.step === 1) {
    pr.bibleUnk86 = 1;
    pr.step = 2;
    // fall through to step 2 in the same update
  }
  if (pr.step === 2) {
    pr.bibleUnk7C++; pr.bibleUnk7E++;
    if (pr.bibleUnk7E >= 0x30) pr.step = 3;
  } else if (pr.step === 3) {
    pr.bibleUnk7C++;
    if (pr.bibleUnk7C >= 0x12C) {
      // KEEP cleared (319C4.c:2104-2116): offscreen cull applies from here.
      pr.keepAlive = false;
      pr.vx = pr.facing < 0 ? -12 : 12; pr.vy = -12;
      S(world, SFXREF.BIBLE_SCRAPE);
      pr.bibleUnk86++; pr.step = 4;
    }
  }
  let bibleZSign = null;
  if (pr.bibleUnk86 === 1) {
    const s4 = 0;
    let s2 = rsinF(pr.bibleUnk80), s1 = rcosF(pr.bibleUnk80);
    let p5 = (s2 * pr.bibleUnk7E) >> 12, p3 = (s1 * pr.bibleUnk7E) >> 12;
    let p7 = (s1 * p5 + s2 * p3) | 0;
    const sp48 = (s1 * p3 - s2 * p5) | 0;
    p5 = p7 >> 12; p3 = sp48 >> 12;
    bibleZSign = p3;
    s2 = rsinF(pr.bibleUnk82); s1 = rcosF(pr.bibleUnk82);
    p7 = ((s1 * p5 + s2 * s4) | 0) >> 12;
    let p6 = ((s1 * s4 - s2 * p5) | 0) >> 12;
    const s4b = p6;
    p6 = pr.facing < 0 ? ((s1 * s4b + s2 * p3) | 0) >> 12 : ((s1 * s4b - s2 * p3) | 0) >> 12;
    pr.bibleUnk80 = (pr.bibleUnk80 + (pr.facing < 0 ? 0x80 : -0x80)) & 0xFFF;
    pr.bibleUnk82 = (pr.bibleUnk82 + pr.bibleUnk84) | 0;
    if (Math.abs(pr.bibleUnk82) >= 0x200) pr.bibleUnk84 = -pr.bibleUnk84;
    pr.x = p.x + p7; pr.y = p.y + p6;
  } else if (pr.bibleUnk86 === 2) {
    pr.x += pr.vx; pr.y += pr.vy; pr.vy -= 2;
  }
  if (pr.bibleUnk86) {
    if (bibleZSign !== null) {
      pr.zPriority = (p.zPriority || 0) + (bibleZSign < 0 ? 2 : -2);
      pr.bibleZFront = bibleZSign < 0;
    }
    if (pr.quads && pr.quads[0]) {
      pr.quads[0].xy = [pr.x-8, pr.y-12, pr.x+8, pr.y-12, pr.x-8, pr.y+12, pr.x+8, pr.y+12];
      pr.quads[0].hidden = false;
      if (pr.zPriority !== undefined) pr.quads[0].priority = pr.zPriority;
    }
    createFactory(world, 62, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, tag: "bibleTrail" });
    if (world.tick % 10 === 0) S(world, SFXREF.BIBLE_SWISH);
  }
  if (pr.step === 4 && offscreenKill(world, pr)) pr.dead = true;
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function stopwatchDigitSheetX(d) {
  // Sheet x inside proj_stopwatch_digits.png (104x9, page-8 rect [24,64,104,9]).
  // 319C4.c:1710-1717: psp_s1 = 8*(t%10) with 0 -> 0x50, u = psp_s1+0x18.
  // Sheet x = u-24 (manifest per_t table). d is the digit 0..9.
  let psp_s1 = 8 * d;
  if (psp_s1 === 0) psp_s1 = 0x50;
  return (psp_s1 + 0x18) - 24;
}
function stopwatchVisuals(world, pr) {
  // Visual-centre + prim records. Entity centre (pr.x/pr.y) is untouched here;
  // the drawn centre is pos+-6 / posY-(sw84>>16) (319C4.c:1835-1836, :1871-1872).
  // Records use world ints (C pos.i.hi); draw() converts x by -cameraX.
  const facingLeft = pr.swFacing < 0;
  const posX = Math.floor(pr.x), posY = Math.floor(pr.y);
  const cx = posX + (facingLeft ? 6 : -6), cy = posY - (pr.sw84 >> 16);
  pr.swDrawX = cx; pr.swDrawY = cy;
  let hw, hh;
  if (pr.step < 3) { hw = Math.trunc((pr.sw82 * 8) / 100); hh = Math.trunc((pr.sw82 * 12) / 100); }
  else { hw = 8; hh = 12; }
  pr.swHalfW = hw; pr.swHalfH = hh;
  const s = rsinF(pr.sw80), c = rcosF(pr.sw80);
  pr.swBody = {
    cx, cy, hw, hh, angle: pr.sw80,
    xy: [
      cx + ((c * -hw - s * -hh) >> 12), cy + ((s * -hw + c * -hh) >> 12),
      cx + ((c * hw - s * -hh) >> 12), cy + ((s * hw + c * -hh) >> 12),
      cx + ((c * -hw - s * hh) >> 12), cy + ((s * -hw + c * hh) >> 12),
      cx + ((c * hw - s * hh) >> 12), cy + ((s * hw + c * hh) >> 12),
    ],
    u: facingLeft ? [0x98, 0xA8, 0x98, 0xA8] : [0xA8, 0x98, 0xA8, 0x98],
    v: [0xC0, 0xC0, 0xD8, 0xD8], tpage: 0x1E, clut: 0x17F,
    priority: (world.player.zPriority || 0) + 1, hidden: !(pr.step >= 1),
  };
  // Digits (319C4.c:1901-1992): boxes at posY-14, pop/shrink from sw7E (unk7E).
  // Hidden until armed in step3 (t<5, :1695); geometry exists for step<4 but is
  // only visible once DRAW_HIDE is cleared. Two-digit (t>=10) never fires on
  // N6 (t starts 5, only decrements) but boxes are recorded verbatim.
  pr.swDigits = [];
  pr.swDigitHidden = !(pr.step === 3 && pr.swT < 5);
  if (pr.step < 4) {
    const py = posY - 14, e = pr.sw7E, pri = (world.player.zPriority || 0) + 3;
    if (pr.sw92) {
      let ax = posX - (facingLeft ? 10 : -4), hw2, ex;
      if (e < 8) { hw2 = Math.trunc(e / 2); ex = 7 - e; }
      else if (e >= 0x44) { hw2 = Math.max(0, Math.trunc((0x50 - (e + 4)) / 2)); ex = Math.min(8, e - 0x44); }
      else { hw2 = 4; ex = 0; }
      pr.swDigits.push({ kind: "tens", t: Math.trunc(pr.swT / 10), sheetX: stopwatchDigitSheetX(Math.trunc(pr.swT / 10)), box: [ax - hw2, py - 8 - ex, ax + hw2, py + 8 + ex], tpage: 0x1A, clut: 0x186, priority: pri, hidden: pr.swDigitHidden });
      ax = posX - (facingLeft ? 4 : -10);
      if (e < 0xC) { hw2 = Math.max(0, Math.trunc((e - 4) / 2)); ex = Math.max(0, 7 - (e - 4)); }
      else if (e >= 0x48) { hw2 = Math.trunc((0x50 - e) / 2); ex = -0x48 + e; }
      else { hw2 = 4; ex = 0; }
      pr.swDigits.push({ kind: "units", t: pr.swT % 10, sheetX: stopwatchDigitSheetX(pr.swT % 10), box: [ax - hw2, py - 8 - ex, ax + hw2, py + 8 + ex], tpage: 0x1A, clut: 0x186, priority: pri, hidden: pr.swDigitHidden });
    } else {
      const ax = posX - (facingLeft ? 4 : -4);
      let hw2, ex;
      if (e < 8) { hw2 = Math.trunc(e / 2); ex = 7 - e; }
      else if (e >= 0x48) { hw2 = Math.trunc((0x50 - e) / 2); ex = -0x48 + e; }
      else { hw2 = 5; ex = 0; }
      pr.swDigits.push({ kind: "units", t: pr.swT, sheetX: stopwatchDigitSheetX(pr.swT % 10), box: [ax - hw2, py - 8 - ex, ax + hw2, py + 8 + ex], tpage: 0x1A, clut: 0x186, priority: pri, hidden: pr.swDigitHidden });
    }
  }
  // Strip (319C4.c:1883-1900): fw=8-t (clamp>=1), fh=(t<<5)+12 (clamp 0x80).
  // S15 (user rule): crash watches use this normal strip too (step4->5 always,
  // see updateStopwatch); no separate crash despawn.
  pr.swStrip = null;
  if (pr.step >= 5) {
    let fw = 8 - pr.swT; if (fw <= 0) fw = 1;
    let fh = (pr.swT << 5) + 12; if (fh >= 0x80) fh = 0x80;
    pr.swStrip = { fw, fh, flash: (pr.step === 6 || (pr.step === 5 && pr.swT >= 4)), clut: (pr.step === 5 && pr.swT >= 4) ? 0x15F : 0x17F, rgb: [0x40, 0x40, 0x60] };
  }
}
function stopwatchCircleSectors(pr) {
  // E56 16-sector fan (319C4.c:1547-1578): outer size, inner size-0x20.
  // Centre is the frozen spawn pos; this helper never moves it.
  const cx = Math.floor(pr.swCircleCX !== undefined ? pr.swCircleCX : pr.x);
  const cy = Math.floor(pr.swCircleCY !== undefined ? pr.swCircleCY : pr.y);
  const size = pr.circleSize, inner = size - 0x20;
  const sectors = [];
  for (let i = 0; i < 16; i++) {
    let s0 = rsinF(i * 0x100), c0 = rcosF(i * 0x100);
    let s1 = rsinF((i + 1) * 0x100), c1 = rcosF((i + 1) * 0x100);
    sectors.push({ xy: [
      cx + ((s0 * size) >> 12), cy - ((c0 * size) >> 12),
      cx + ((s1 * size) >> 12), cy - ((c1 * size) >> 12),
      cx + ((s0 * inner) >> 12), cy - ((c0 * inner) >> 12),
      cx + ((s1 * inner) >> 12), cy - ((c1 * inner) >> 12),
    ] });
  }
  pr.swCircle = { cx, cy, size, inner, sectors };
}
// --- C6 Stopwatch Crash draw helpers (draw-only, no state/RNG) ---
// E58 iris fan (func_8016F198, 319C4.c:645-765): 16 screen-mapped GT4 wedges,
// centre (0x80, HalfHeight=120), startMod=unk7C*8, endMod=(unk7C>=4)?(unk7C-4)*8:0.
// Returns PSX screen coords (x 0..255, y 0..240); [] when unk7C==0 (native
// early-return :705-707). pr.timer == unk7C (1..24), kept step-identical by
// updateStopwatchTimer. Verified tick-for-tick against e58_iris_wedges.json.
function stopwatchIrisWedges(pr) {
  const t = Math.min(24, Math.max(0, pr.timer | 0));
  if (t <= 0) return [];
  const startMod = t * 8, endMod = t >= 4 ? (t - 4) * 8 : 0;
  const clampX = (v) => v < 0 ? 0 : (v > 0xFF ? 0xFF : v);
  const clampY = (v) => v < 0 ? 0 : (v > 240 ? 240 : v);
  const out = [];
  for (let i = 0; i < 16; i++) {
    const ax0 = rsinF(i * 0x100), ay0 = rcosF(i * 0x100);
    const ax1 = rsinF((i + 1) * 0x100), ay1 = rcosF((i + 1) * 0x100);
    out.push({
      x0: clampX(0x80 + ((ay0 * startMod) >> 12)), y0: clampY(120 + ((ax0 * startMod) >> 12)),
      x1: clampX(0x80 + ((ay1 * startMod) >> 12)), y1: clampY(120 + ((ax1 * startMod) >> 12)),
      x2: clampX(0x80 + ((ay0 * endMod) >> 12)), y2: clampY(120 + ((ax0 * endMod) >> 12)),
      x3: clampX(0x80 + ((ay1 * endMod) >> 12)), y3: clampY(120 + ((ax1 * endMod) >> 12)),
    });
  }
  return out;
}
// S15: E64 sparkle helper (stopwatchSparkleQuads) + the flat-fill star/cross/
// shard draws it fed are deleted. Crash watches use the normal swStrip
// despawn (updateStopwatch step4->5); the 0x19F/0x194 bakes under
// assets/stopwatch/ remain on disk but are no longer consumed by the crash
// path. E65 hitboxes that E64 spawned are intentionally gone (no E64).
function stopwatchPost(world, pr) {
  // Shared lerp/geometry tail of RicEntitySubwpnStopwatch (319C4.c:1774+).
  // Signed 16.16 lerp (BATCH1 N6): integer FIX division truncates toward
  // zero, giving -43690/65536 on the first frame, not float -2/3.
  // Position lerp toward the anchor; prim geometry is a record only.
  // N6 separation: hover branch below IS the verified trajectory
  // (walk-left.tsv watch -91.517 f24->f120 identical); do not retune.
  const p = world.player;
  if (pr.step < 5) {
    let tx, ty;
    if (pr.crashIndex < 2) {
      tx = p.x + (p.facing < 0 ? 8 : -8); ty = p.y - 16;
    } else if (world.swSlots && world.swSlots[pr.crashIndex - 2]) {
      const prev = world.swSlots[pr.crashIndex - 2];
      tx = prev.x + (p.facing < 0 ? 16 : -16); ty = prev.y - 16;
    } else { tx = pr.x; ty = pr.y; }
    if (pr.fixX === undefined) { pr.fixX = Math.round(pr.x * 65536) | 0; pr.fixY = Math.round(pr.y * 65536) | 0; }
    const txF = Math.round(tx * 65536) | 0, tyF = Math.round(ty * 65536) | 0;
    pr.fixX = (pr.fixX + Math.trunc((txF - pr.fixX) / 12)) | 0;
    pr.fixY = (pr.fixY + Math.trunc((tyF - pr.fixY) / 4)) | 0;
    pr.x = pr.fixX / 65536; pr.y = pr.fixY / 65536;
    // Facing hysteresis (319C4.c:1800-1809; crash chain :1810-1823): adopt the
    // anchor facing only when the watch crosses it or is within FIX(1).
    // walk-left N6 never flips facing so this is a no-op there (parity kept);
    // the step-4 +-6 hop uses the watch's own facing, so P3 is required for
    // hop identity. Replaces the old unconditional snap.
    if (pr.swFacing === undefined) pr.swFacing = pr.facing < 0 ? -1 : 1;
    let wantLeft = p.facing < 0;
    if (pr.crashIndex >= 2 && world.swSlots && world.swSlots[pr.crashIndex - 2]) {
      const prev = world.swSlots[pr.crashIndex - 2];
      wantLeft = (prev.swFacing !== undefined ? prev.swFacing : prev.facing) < 0;
    }
    const curLeft = pr.swFacing < 0;
    if (wantLeft !== curLeft) {
      if (Math.abs(txF - pr.fixX) < 65536) pr.swFacing = wantLeft ? -1 : 1;
      else if (!curLeft && txF < pr.fixX) pr.swFacing = wantLeft ? -1 : 1;
      else if (curLeft && pr.fixX < txF) pr.swFacing = wantLeft ? -1 : 1;
    }
  }
  if (pr.step < 3) {
    if (pr.sw82 < 0x64) pr.sw82 += 4;
    if (pr.sw80 < 0x1000) pr.sw80 += 0x80;
  }
  // Step-3/4 accumulator tail (319C4.c:1855-1870): runs every tick in the shared
  // 3<=step<5 tail after the switch. sw84 is signed 16.16 s32 (|0 wrap);
  // unk80 is s16 angle, unk88 FIXED velocity, unk90 reseed latch.
  // RNG: 2 draws in C order (unk88 then unk80) when sw84<=0x100000, else 0,
  // on the shared world.aguneaRng stream; no private stream. Until the PSX
  // rand() equivalence is audited the draw DISCIPLINE is source-exact but the
  // stream identity is UNRESOLVED (see SOLVED.md). This drives the step-3
  // visual jitter and the step-4 hop; walk-left 1..160 never reaches step 4,
  // so the hop magnitude itself is PLACEHOLDER-verified (formula only).
  if (pr.step >= 3 && pr.step < 5) {
    const rng = world.aguneaRng;
    if (pr.sw84 <= 0x100000) {
      if (pr.sw90) { pr.sw88 = ((rng.next() % 0x40) + 0x200) * 0x100; pr.sw90 = 0; }
      else { pr.sw88 = ((rng.next() % 0x80) + 0x100) * 0x100; }
      if (pr.sw80 >= 0) pr.sw80 = -((rng.next() % 0x40) + 0x40);
      else { pr.sw80 = (rng.next() % 0x40) + 0x40; }
    }
    pr.sw84 = (pr.sw84 + pr.sw88) | 0;
    pr.sw88 = (pr.sw88 - 0x4000) | 0;
  }
  stopwatchVisuals(world, pr);
}
function updateStopwatch(world, pr) {
  // RicEntitySubwpnStopwatch (319C4.c:1588-1993), from the delivered port.
  if (pr.step === 1) {
    pr.sw84 = (pr.sw84 + 0x18000) | 0;
    if (pr.sw84 >= 0x1A0000) pr.step = 2;
  } else if (pr.step === 2) {
    pr.sw84 = (pr.sw84 + 0xFFFF0000) | 0;
    if (pr.sw84 <= 0x100000) { pr.swT = 5; S(world, SFXREF.STOPWATCH_TICK); pr.step = 3; }
  } else if (pr.step === 3) {
    pr.sw7E++;
    if (pr.sw7E > 0x50) {
      S(world, SFXREF.STOPWATCH_TICK);
      pr.sw7E = 0; pr.sw90 = 1; pr.swT--;
      if (pr.swT < 0) { pr.step = 4; }
    }
    // Digit UV arming (319C4.c:1695-1719): t<5 gate, u=0x18+8*digit (0->0x50),
    // v 0x40-0x49, clut 0x186. Cadence above is UNCHANGED (81 ticks, sw7E>0x50);
    // t starts 5 at step2->3 so no digit draws at step-3 entry (f30+81=f111
    // pop-in, f120/f160 "4"). sw92 marks the (never-firing on N6) tens branch.
    // The 496f native vs 487f demo step-3 delta is UNRESOLVED: keep the 81-tick
    // cadence verbatim, do NOT hardcode 496/487 (candidates: step-2->3
    // fall-through / unk7E seed; see SOLVED.md).
    if (pr.swT < 5 && pr.step === 3) {
      pr.sw92 = pr.swT >= 10 ? 1 : 0;
      pr.swDigitUV = { t: pr.swT, tensU: pr.sw92 ? (8 * Math.trunc(pr.swT / 10)) + 0x18 : null, unitsU: (function (d) { let s = 8 * (d % 10); if (s === 0) s = 0x50; return s + 0x18; })(pr.swT), v: [0x40, 0x40, 0x49, 0x49], tpage: 0x1A, clut: 0x186 };
    }
  } else if (pr.step === 4) {
    // One-tick hop (319C4.c:1730-1731): posX+-6, posY-(sw84>>16). Derived from
    // the live accumulator, never hardcoded (-17 is forbidden). walk-left
    // 1..160 never reaches step 4 (still step 3 at f160/f320) so this hop is
    // PLACEHOLDER-verified by formula only; the lerp guard (step<5) freezes
    // the position from here on.
    if (pr.fixX !== undefined) {
      pr.fixX = (pr.fixX + ((pr.swFacing < 0 ? 6 : -6) << 16)) | 0;
      pr.fixY = (pr.fixY - ((pr.sw84 >> 16) << 16)) | 0;
      pr.x = pr.fixX / 65536; pr.y = pr.fixY / 65536;
    } else {
      pr.x += pr.swFacing < 0 ? 6 : -6;
      pr.y -= pr.sw84 >> 16;
    }
    pr.swT = 0;
    // S15 (user rule): crash watches disappear the same way as normal watches.
    // Always step=5 (normal strip step5/6->7); the native crashIndex step4->7
    // shortcut + E64 (BP72 swSparkle) spawn is intentionally removed, so no
    // second/placeholder despawn is created. E65 hitboxes from E64 shards are
    // therefore gone; step6 now spawns normal BP_EMBERS for crash watches.
    pr.step = 5;
  } else if (pr.step === 5) {
    pr.swT++;
    if (pr.swT >= 4) { S(world, SFXREF.UI_TINK); pr.step = 6; }
  } else if (pr.step === 6) {
    pr.swT++;
    if (pr.swT > 14) { createFactory(world, 4, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, paramsBase: 7 << 8, tag: "swEmber" }); pr.step = 7; }
  } else if (pr.step === 7) {
    if (pr.crashIndex === 0 || pr.crashIndex === (world.swLastIndex || 0)) world.freezeTimer = 0;
    if (pr.crashIndex && world.swSlots) world.swSlots[pr.crashIndex - 1] = null;
    pr.dead = true; return;
  }
  stopwatchPost(world, pr);
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function updateBibleCrash(world, pr) {
  // RicEntityCrashBible (319C4.c:445-643), from the delivered port.
  const p = world.player;
  if (pr.step === 1) { pr.step = 2; }
  if (pr.step === 2) {
    pr.x += pr.vx; pr.y += pr.vy;
    pr.vx -= pr.bcUnk88; pr.vy -= 0.5;
    if (++pr.bcUnk82 >= 8) { pr.bcUnk82 = 0; pr.step = 3; }
  } else if (pr.step === 3) {
    if (++pr.bcUnk82 > 5) { pr.bcUnk82 = 0; pr.step = 4; }
  } else if (pr.step === 4) {
    pr.bcUnk84 -= 4;
    if (pr.bcUnk84 <= 0) pr.step = 5;
  } else if (pr.step === 5) {
    pr.step = 6;
    // fall through to step 6 in the same update (319C4.c:545-556)
    pr.bcUnk7C = (pr.bcUnk7C + 0x80) & 0xFFF; pr.bcUnk80 += 4;
    if (pr.bcUnk80 >= 0x30) pr.step = 7;
  }
  else if (pr.step === 6) {
    pr.bcUnk7C = (pr.bcUnk7C + 0x80) & 0xFFF; pr.bcUnk80 += 4;
    if (pr.bcUnk80 >= 0x30) pr.step = 7;
  } else if (pr.step === 7) {
    pr.bcUnk7C = (pr.bcUnk7C + 0x80) & 0xFFF;
    if (++pr.bcUnk82 >= 0x1E) {
      createFactory(world, 60, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, tag: "bibleBeam" });
      pr.bcUnk82 = 0; pr.step = 8;
    }
  } else if (pr.step === 8) {
    pr.bcUnk7C = (pr.bcUnk7C + 0x80) & 0xFFF;
    if (++pr.bcUnk82 >= 0x60) { p.unk4E = 1; pr.step = 9; }
  } else if (pr.step === 9) {
    pr.bcUnk7C = (pr.bcUnk7C + 0x80) & 0xFFF; pr.bcUnk80 -= 2;
    if (pr.bcUnk80 <= 0) { pr.dead = true; return; }
  }
  if (pr.bcUnk7C === 0x100 || pr.bcUnk7C === 0x500 || pr.bcUnk7C === 0x900 || pr.bcUnk7C === 0xD00) {
    if (pr.step < 9) {
      SVP(world, SFXREF.ARROW_SHOT_A, Math.max(0, pr.bcVolume), 0);
      if (pr.step >= 5) pr.bcVolume -= 4;
      if (pr.bcVolume < 0) pr.bcVolume = 0;
    }
  }
  // Pages (screen-space offsets, shared with the beam via pr.pages).
  if (!world.biblePagesPos) world.biblePagesPos = pr.pages;
  else pr.pages = world.biblePagesPos;
  const sp44 = rsinF(pr.bcUnk7E), sp4C = rcosF(pr.bcUnk7E);
  const pageAngles = [0x400, 0x6AB, 0x955, 0xC00, 0xEAB, 0x1155];
  for (let k = 0; k < 6; k++) {
    const ang = (pr.bcUnk7C + pageAngles[k]) & 0xFFF;
    const sp48 = (rsinF(ang) * pr.bcUnk80) >> 12;
    const sp40 = (rcosF(ang) * pr.bcUnk80) >> 12;
    let s6 = ((sp4C * 0 + sp44 * sp40) | 0) >> 12;
    let s2 = ((sp4C * sp40 - sp44 * 0) | 0) >> 12;
    s2 = (s2 + 0x200) | 0;
    s6 = Math.trunc((s6 << 9) / s2);
    const s5 = Math.trunc((sp48 << 9) / s2);
    pr.pages[k].x = pr.x + s6; pr.pages[k].y = pr.y + s5;
    pr.pages[k].half = s2 ? Math.trunc(0x1000 / s2) : 8;
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
  if (pr.quads && pr.quads[0]) {
    const q = pr.quads[0];
    q.xy = [pr.x-8, pr.y-12, pr.x+8, pr.y-12, pr.x-8, pr.y+12, pr.x+8, pr.y+12];
    q.rgb = [pr.bcUnk84, pr.bcUnk84, pr.bcUnk84];
    q.priority = 0xC2;
    // C5 SOLVED (PATCH S5.1 + 319C4.c:484-548, :610-612): book GT4 is DRAW_HIDE
    // on step1 (cleared on the step-2 tick), visible f2-30 (steps 2-4), re-HIDED
    // from step5 (f31); CLUT 0x17F live -> PAL_UNK_19F + TPAGE2|TPAGE|COLORS|TRANSP
    // (0x35) from step4; vertex rgb = bcUnk84 (0x40 -> 0, -4/f step4). xy/priority
    // unchanged (16x24 upright, no rotate; ballistics untouched).
    const bookHidden = pr.step < 2 || pr.step >= 5;
    q.hidden = bookHidden;
    q.clut = pr.step >= 4 ? 0x19F : 0x17F;
    if (bookHidden) q.drawMode = (q.drawMode | 0x08);
    else q.drawMode = (q.drawMode & ~0x08);
    if (pr.step >= 4) q.drawMode = (q.drawMode | 0x35);
  }
  if (!pr.pageQuads) pr.pageQuads = Array.from({length:6}, ()=>({ xy:[0,0,0,0,0,0,0,0], u:[0x20,0x30,0x20,0x30], v:[0,0,0x10,0x10], tpage:0x1C, clut:0x1AE, rgb:[0,0,0], drawMode:0, priority:0xC1, hidden:true }));
  for (let k = 0; k < 6; k++) {
    const pg = pr.pages[k], pq = pr.pageQuads[k], half = pg.half || 8;
    pq.xy = [pg.x-half, pg.y-half, pg.x+half, pg.y-half, pg.x-half, pg.y+half, pg.x+half, pg.y+half];
    pq.tpage = 0x1C; pq.clut = 0x1AE; pq.priority = 0xC1;
    pq.hidden = pr.step < 4;
  }
}
// C5 SOLVED (PATCH S5.2): shared painter for the 6 solid ENT52 PRIM_G4
// (319C4.c:399-430). Quad i: page_i -> page_{(i+2)%6}; near edge
// (x1,y1)-(x3,y3) sits on the page pair, far edge (x0,y0)-(x2,y2) offset by
// bbUnk7E. Colours |rsin(unk80*{20,15,10}+i*256)*96>>12| with the far copy
// (j) swapping 20<->10. Solid colour, no UV/CLUT/tpage, priority 0xC2,
// drawMode 0x435 (TRANSP|COLORS|TPAGE|TPAGE2|DITHERING). rgb = near (r0==r1),
// rgbFar = far (r2==r3); r0=r1=C_i, r2=r3=C_j; gradient mid(v0,v1)->mid(v2,v3).
// Called at spawn (f74) and every updateBibleBeam tick. Hoisted (function
// declaration) so spawn may call it before this definition.
function bibleBeamQuads(pr) {
  if (!Array.isArray(pr.quads) || pr.quads.length !== 6) {
    pr.quads = Array.from({ length: 6 }, () => ({ xy: [0,0,0,0,0,0,0,0], rgb: [0,0,0], rgbFar: [0,0,0], drawMode: 0x435, priority: 0xC2, hidden: false }));
  }
  for (let i = 0; i < 6; i++) {
    const j = (i + 2) >= 6 ? (i + 2) - 6 : (i + 2);
    const pi = pr.pages[i], pj = pr.pages[j];
    const q = pr.quads[i];
    q.xy = [pi.x + pr.bbUnk7E, pi.y, pi.x, pi.y, pj.x + pr.bbUnk7E, pj.y, pj.x, pj.y];
    const nearR = Math.abs((rsinF(pr.bbUnk80 * 20 + i * 256) * 96) >> 12);
    const nearG = Math.abs((rsinF(pr.bbUnk80 * 15 + i * 256) * 96) >> 12);
    const nearB = Math.abs((rsinF(pr.bbUnk80 * 10 + i * 256) * 96) >> 12);
    const farR = Math.abs((rsinF(pr.bbUnk80 * 15 + j * 256) * 96) >> 12);
    const farG = Math.abs((rsinF(pr.bbUnk80 * 10 + j * 256) * 96) >> 12);
    const farB = Math.abs((rsinF(pr.bbUnk80 * 20 + j * 256) * 96) >> 12);
    q.rgb = [nearR, nearG, nearB];
    q.rgbFar = [farR, farG, farB];
    q.drawMode = 0x435; q.priority = 0xC2; q.hidden = false;
  }
}
function updateBibleBeam(world, pr) {
  // RicEntityCrashBibleBeam (319C4.c:331-435), from the delivered port.
  if (pr.step === 1) {
    if (++pr.bbUnk80 >= 0x3C) {
      pr.hitboxState = defOf(17).hitboxState;
      S(world, SFXREF.WEAPON_APPEAR); S(world, SFXREF.TELEPORT_BANG_A);
      pr.step = 2;
    }
  } else if (pr.step === 2) {
    pr.bbUnk80++; pr.bbUnk7E += pr.bbUnk7C;
    // Source tests the screen-absolute page X (319C4.c:386-389).
    const testX = screenPos(world, pr.pages[1].x, pr.pages[1].y)[0] + pr.bbUnk7E;
    if (testX < -0x50 || testX > 0x150) pr.step = 3;
  } else if (pr.step === 3) {
    if (++pr.bbUnk80 >= 0x78) { pr.dead = true; return; }
  }
  // C5 SOLVED (PATCH S5.2): 6 solid PRIM_G4 (319C4.c:399-430) recorded on pr.quads
  // (see bibleBeamQuads above). Keep the existing hitbox maths below
  // (319C4.c:431-434).
  bibleBeamQuads(pr);
  let maxY = 0;
  for (let j = 0; j < 6; j++) if (Math.abs(pr.pages[j].y) > maxY) maxY = Math.abs(pr.pages[j].y);
  const half = Math.trunc(pr.bbUnk7E / 2);
  pr.box.halfW = Math.abs(half);
  pr.box.cx = pr.x + half;
  pr.box.cy = pr.y;
  pr.box.halfH = Math.max(0, maxY - pr.y);
}
function updateStopwatchCrash(world, pr) {
  // RicEntityCrashStopwatch (319C4.c:1140-1176): odd steps spawn a watch,
  // even steps wait 16 frames. The finish latch is NOT set here (US);
  // the E58 timer entities set unk4E (see updateStopwatchTimer).
  if (pr.step === 1 || pr.step === 3 || pr.step === 5 || pr.step === 7) {
    pr.swCrashIndex++;
    createFactory(world, 63, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, paramsBase: pr.swCrashIndex << 8, tag: "swCrashWatch" });
    pr.swCrashTimer = 0; pr.step++;
  } else if (pr.step === 2 || pr.step === 4 || pr.step === 6) {
    if (++pr.swCrashTimer > 15) pr.step++;
  } else if (pr.step === 8) {
    pr.dead = true;
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function updateStopwatchTimer(world, pr) {
  // func_8016F198 (319C4.c:645-765): step 1 falls into step 2; 24 frames
  // later step 3 sets unk4E and destroys. This is the C6 finish latch.
  if (pr.step === 1) pr.step = 2;
  if (pr.step === 2) {
    if (++pr.timer >= 0x18) pr.step = 3;
  } else if (pr.step === 3) {
    world.player.unk4E = 1; pr.dead = true; return;
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function updateStopwatchCircle(world, pr) {
  // RicEntitySubwpnStopwatchCircle (319C4.c:1550-1556): size 0x20 at spawn,
  // +0x18/tick, destroy when timer>0x1E (31 live ticks f2..32). Centre frozen
  // at spawn; sectors recomputed every tick (319C4.c:1558-1578).
  if (pr.step === 1) {
    pr.circleSize += 0x18;
    if (++pr.circleTimer > 0x1E) { pr.dead = true; return; }
  }
  stopwatchCircleSectors(pr);
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
// S15: updateStopwatchSparkle (E64) deleted with its draw helper. E64 is
// never spawned (updateStopwatch step4->5 always, no BP72). Its E65 shard-
// lightning hitboxes are intentionally gone. BP72/BP73 defs stay in data.
// ---------------------------------------------------------------- Session14 blink + afterimage
// Native sources: RicEntityPlayerBlinkWhite (pl_blueprints.c:1752-2108),
// func_80162E9C (:1703), RicSetInvincibilityFrames (pl_utils.c:192),
// Init/Draw/DisableAfterImage + func_8015CC28 (pl_utils.c:6-233),
// lifecycle (pl_main.c:463/495/742/772/811).
function createAfterimageState() {
  const ring = [];
  for (let i = 0; i < MaxAfterImages; i++) ring.push({ r0: 0, g0: 0, b0: 0, x0: 0, y0: 0, x1: 0, y1: 0, x2: 0, y2: 0 });
  const ghosts = [];
  for (let i = 0; i < 3; i++) ghosts.push({ x: 0, y: 0, animCurFrame: 0, blendMode: 0, facingLeft: 0, palette: PAL_RICHTER, r0: 0, b0: 0, zPriority: 0 });
  // pose = capture countdown (2->1->0->capture), entityId = ring index 0..5 (E_AFTERIMAGE_1 ext fields)
  return { disableFlag: 0, resetFlag: 0, index: 0, timer: 0, pose: 0, entityId: 0, ring, ghosts };
}
function ensureAfterimage(world) {
  if (!world) return null;
  if (!world.afterimage) world.afterimage = createAfterimageState();
  return world.afterimage;
}
function RicSetInvincibilityFrames(world, kind, invincibilityFrames) {
  // pl_utils.c:192-201. kind 1 -> PL_T_INVINCIBLE (used by blink rows 0/7);
  // kind 0 also spawns BP_CRASH_DAGGER factory in native (not used by blink;
  // we only raise the scene timer there, no factory spin-up to keep goldens stable).
  // PL_T_INVINCIBLE plumbing was MISSING in engine; this is it (plTInvincible).
  // TODO(pl_T_INVINCIBLE collision): timer is set but touchEnemy does not yet
  // treat it as damage immunity (file reset: touchEnemy ~2604). Storing only
  // keeps tickDigest (player {x,y,vx,vy,state,...}) and golden 16/16 identical.
  if (!world || !world.player) return;
  const p = world.player;
  if (!kind) {
    if ((p.plTInvincibleScene || 0) <= invincibilityFrames) p.plTInvincibleScene = invincibilityFrames;
  } else if ((p.plTInvincible || 0) <= invincibilityFrames) {
    p.plTInvincible = invincibilityFrames;
  }
}
function func_80162E9C(world, self) {
  // pl_blueprints.c:1703-1717: same entityId+params scan (E_WEAPON..STAGE_ENTITY_START).
  // Returns true if another live E31 with identical params exists (duplicate).
  if (!world || !self) return false;
  for (const e of world.projectiles || []) {
    if (e === self) continue;
    if (e.dead) continue;
    if (e.entityId === self.entityId && e.params === self.params) return true;
  }
  return false;
}
function func_8015CC28(world) {
  // pl_utils.c:228-233 enable: disableFlag=resetFlag=index=timer=0 (pose/entityId untouched).
  const a = ensureAfterimage(world);
  if (!a) return;
  a.disableFlag = 0; a.resetFlag = 0; a.index = 0; a.timer = 0;
}
function enableAfterImage(world) { return func_8015CC28(world); }
function DisableAfterImage(world, resetAnims, arg1) {
  // pl_utils.c:204-226. resetAnims zeroes ghost frames + ring x1; always sets
  // disableFlag/index=10; arg1 bool (magnitude ignored in RIC) sets 4f lockout.
  const a = ensureAfterimage(world);
  if (!a) return;
  if (resetAnims) {
    a.resetFlag = 1;
    for (const g of a.ghosts) g.animCurFrame = 0;
    for (const prim of a.ring) prim.x1 = 0;
  }
  a.disableFlag = 1; a.index = MaxAfterImageIndex;
  if (arg1 && world && world.player) world.player.plTAfterImageDisable = 4;
}
function InitRicAfterImage(world, input) {
  // pl_utils.c:6-59 capture every 3rd call (pose countdown 2), 6-slot ring.
  const a = ensureAfterimage(world);
  if (!a) return;
  if (a.disableFlag) return;
  const p = world.player;
  const tapped = !!(input && (input.jumpTapped || input.attackTapped || input.crashTapped || input.highJumpTapped || input.bladeDashTapped || input.leftTapped || input.rightTapped || input.upTapped || input.downTapped));
  if (tapped || (p && p.vy > 0.5)) { // pad edge (GAMEBUTTONS) or velocityY>FIX(0.5)
    a.index = 0; a.timer = 0;
  } else {
    if (a.index >= MaxAfterImageIndex) return;
    if (a.timer === 0) a.timer = D_801545B0[a.index];
    if (--a.timer === 0) { a.index++; a.timer = D_801545B0[a.index]; }
  }
  if (a.pose) { a.pose--; return; }
  const prim = a.ring[a.entityId];
  if (prim && p) {
    prim.r0 = prim.g0 = prim.b0 = 0x80;
    prim.x0 = p.x; prim.y0 = p.y;
    prim.x1 = p.animCurFrame; prim.y1 = 0; // true PLAYER.animCurFrame (pose PNG id)
    prim.x2 = p.facingLeft; prim.y2 = p.palette; // true PLAYER.facingLeft / PLAYER.palette (PAL_RICHTER)
  }
  a.pose = 2;
  a.entityId = (a.entityId + 1) % MaxAfterImages;
}
function DrawRicAfterImage(world) {
  // pl_utils.c:62-114 fade + publish (parity (i^tick)&1, ghost i/2).
  const a = ensureAfterimage(world);
  if (!a || !world || !world.player) return;
  const resetAnim = a.resetFlag;
  const var_s5 = D_801545C4[a.index] || 0;
  const var_s3 = D_801545D4[a.index] || 0;
  for (let i = 0; i < MaxAfterImages; i++) {
    const prim = a.ring[i];
    if (prim.r0 > var_s3) prim.r0 -= var_s5;
    if (prim.r0 < 112 && prim.b0 < 240) prim.b0 += 6;
    prim.y1 = (prim.r0 < 88) ? 16 : 0; // blendMode 16 when faint
    if (prim.r0 <= var_s3) prim.x1 = 0; // dead frame
    if ((i ^ world.tick) & 1) {
      const g = a.ghosts[i >> 1];
      g.x = prim.x0; g.y = prim.y0; g.animCurFrame = prim.x1;
      g.blendMode = prim.y1; g.facingLeft = prim.x2; g.palette = prim.y2;
      g.zPriority = (world.player.zPriority || 148) - 2;
      g.r0 = prim.r0; g.b0 = prim.b0;
      if (resetAnim) { g.animCurFrame = 0; prim.x1 = 0; }
    }
  }
}
function isNoAfterimageState(p) {
  // pl_main.c:648-742 status gate: NO_AFTERIMAGE states. ON = slide/slide_kick/
  // blade_dash/high_jump/run/stop_run/stand_in_air (leave newStatus unassigned, slide sets CROUCH).
  // STAND_IN_AIR is ON (pl_main.c:695 standalone case does NOT assign newStatus; the 0x08000000
  // assignment at :694 belongs to the FLAME/HYDRO/DAGGERS/CRASH group that falls through INTO it).
  // Oracle proves ON: afterimage.tsv axe f0 ai_disable=0 idx=0 g1=19, f20 g1=126/g2=125.
  // SESSION14 axe fix: stand_in_air removed from OFF so the axe/cross func_8015CC28 enable survives
  // the gate and ghosts capture (every 3rd call) + publish (parity, 3 ghosts).
  // OFF = stand/walk/crouch/fall/jump/backflip/stun/flame/hydro/daggers/crash/dead/prologue/init.
  // Run/sprint does NOT call func_8015CC28 (negative finding): native re-arms
  // only via PL_T_AFTERIMAGE_DISABLE 4f expiry after RUN begins — do not add enable there.
  if (!p) return false;
  switch (p.state) {
    case "stand": case "walk": case "crouch": case "fall": case "jump": case "backflip":
    case "slide_kick_air": case "stun": case "flame_whip": case "hydrostorm":
    case "throw_daggers": case "subweapon_crash": case "dead": case "dead_prologue":
    case "init": case "boss_grab":
      return true;
    default:
      return false; // slide, slide_kick, blade_dash, high_jump, run, stop_run
  }
}
function updateBlink(world, pr) {
  // RicEntityPlayerBlinkWhite (pl_blueprints.c:1752-2108) + RicEntityPlayerBlinkWhite alias.
  // Step machine: 1 ramp unk90(+0xA to 0x100), 2 hold/gate (full 0x7000 switch,
  // unk80=8 refreshed so gated rows never count down), 3 fade (unk90-=10).
  // D_80154F7C is module-static (initialised once to i<<9, never reset per
  // spawn), += angleStep after each quad's vertex calc; unk82+=unk8A wobble;
  // rows 0/7 call RicSetInvincibilityFrames(1,10).
  pr.x = world.player.x; pr.y = world.player.y;
  const row = pr.blinkRowData || D_80154FBC[pr.blinkRow] || D_80154FBC[0];
  const hold = row[7];
  if (pr.step === 1) {
    pr.blinkAlpha = Math.min(0x100, pr.blinkAlpha + 0xA);
    if (pr.blinkAlpha >= 0x100) { pr.blinkAlpha = 0x100; pr.blinkCount = hold; pr.step = 2; }
  } else if (pr.step === 2) {
    if (hold >= 0x7000) {
      switch (hold) {
        case 0x7000: if (world.player.poisonTimer === 0) pr.step++; break; // PL_T_POISON
        case 0x7001: if ((world.player.plTInvincibleScene || 0) === 0) pr.step++; break; // PL_T_INVINCIBLE_SCENE
        case 0x7007: case 0x7002: if (world.player.state !== "stun") pr.step++; break; // PLAYER.step != PL_S_HIT
        case 0x7005: case 0x7006: if (world.player.stepS === 3) pr.step++; break; // PLAYER.step_s == 3
        case 0x7003: case 0x7004: break; // dead in RIC (no row uses them)
      }
      pr.blinkCount = 8; // refreshed each tick (native unk80=8)
    }
    if (--pr.blinkCount === 0) pr.step++;
  } else if (pr.step === 3) {
    pr.blinkAlpha -= 10;
    if (pr.blinkAlpha < 0) { pr.dead = true; return; }
  }
  pr.blinkUnk82 = (pr.blinkUnk82 || 0) + (pr.blinkAngleStep !== undefined ? pr.blinkAngleStep : row[9]);
  // Per-vertex colors chan(idx,div)=((rsin(D_80154F7C[(i+idx)%8])+0x1000)>>6)*unk90/div (0..128).
  // Green=dataPtr[6], blue=dataPtr[5] (swapped). Pinwheel: center routes 0; slices: top/bottom interp.
  const rIdx = row[0], bIdx = row[1], gIdx = row[2]; // note swapped order vs column labels
  const rDiv = row[4], bDiv = row[5], gDiv = row[6];
  const unk90 = pr.blinkAlpha;
  const angStep = (pr.blinkAngleStep !== undefined ? pr.blinkAngleStep : row[9]);
  const pinwheel = !!pr.blinkPinwheel;
  if (!pr.blinkVerts || pr.blinkVerts.length !== 8) pr.blinkVerts = [];
  const chan = (i, idx, div) => {
    if (!div) return 0;
    const base = (rsinF(D_80154F7C[((i + idx) % 8 + 8) % 8]) + 0x1000) >> 6;
    return Math.floor(base * unk90 / div);
  };
  for (let i = 0; i < 8; i++) {
    let r0, g0, b0, r1, g1, b1, r2, g2, b2, r3, g3, b3;
    if (pinwheel) {
      r0 = chan(i, rIdx, rDiv); g0 = chan(i, gIdx, gDiv); b0 = chan(i, bIdx, bDiv);
      r1 = chan(i, rIdx + 1, rDiv); g1 = chan(i, gIdx + 1, gDiv); b1 = chan(i, bIdx + 1, bDiv);
      r2 = g2 = b2 = r3 = g3 = b3 = 0;
    } else {
      r0 = r1 = chan(i, rIdx, rDiv); g0 = g1 = chan(i, gIdx, gDiv); b0 = b1 = chan(i, bIdx, bDiv);
      r2 = r3 = chan(i, rIdx + 1, rDiv); g2 = g3 = chan(i, gIdx + 1, gDiv); b2 = b3 = chan(i, bIdx + 1, bDiv);
    }
    pr.blinkVerts[i] = { r0, g0, b0, r1, g1, b1, r2, g2, b2, r3, g3, b3 };
    D_80154F7C[i] += angStep; // phase leak: persists across destroys
  }
  if (pr.blinkRow === 0 || pr.blinkRow === 7) RicSetInvincibilityFrames(world, 1, 10);
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function RicEntityPlayerBlinkWhite(world, pr) { return updateBlink(world, pr); }
// --- Session 15 blink geometry helpers (A3 §7 / A9 arbiter) -----------------
// Sprite rect from data/spriteframes.json. Returns canvas coordinates
// (80x80 pose canvas, player origin at POSE_ORIGIN) or null when the frame
// has no entry / pack lacks spriteframes (caller falls back to 80x80).
function blinkSpriteRect(player) {
  if (!player) return null;
  let poseId = null;
  if (typeof player.animCurFrame === "number" && player.animCurFrame !== 0) poseId = player.animCurFrame;
  else {
    try { poseId = poseOf(player); } catch (e) { poseId = (typeof player.animCurFrame === "number") ? player.animCurFrame : 0; }
  }
  const key = String((poseId & 0x7FFF) >>> 0);
  const sf = SPRITEFRAMES[key] || SPRITEFRAMES[String(poseId)];
  if (!sf || typeof sf.w !== "number" || typeof sf.h !== "number" || typeof sf.xPivot !== "number" || typeof sf.yPivot !== "number") return null;
  let facingLeft = false;
  if (typeof player.facingLeft === "number") facingLeft = player.facingLeft === 1;
  else if (typeof player.facing === "number") facingLeft = player.facing < 0;
  const w = sf.w * SPRITE_SCALE, h = sf.h * SPRITE_SCALE;
  const xPivot = sf.xPivot * SPRITE_SCALE, yPivot = sf.yPivot * SPRITE_SCALE;
  const rectX = POSE_ORIGIN.x * SPRITE_SCALE + (facingLeft ? -xPivot : xPivot);
  const rectY = POSE_ORIGIN.y * SPRITE_SCALE + yPivot;
  const left = facingLeft ? rectX - w : rectX;
  const top = rectY;
  return { poseId, w, h, xPivot, yPivot, rectX, rectY, left, top, facingLeft, sf };
}
// Native 8 GT4 quads in pose-canvas coords. Slice: vertical strips with
// floor(h*i/8) bands and left-facing +1 inclusive quirk (verifier exact).
// Pinwheel: 8 perimeter tiles, centre = rect centre + native wobble.
// Returned quads: {x0,y0,x1,y1,x2,y2,x3,y3} per TSV column order.
function blinkQuadsFor(pr, player) {
  const rect = blinkSpriteRect(player);
  if (!rect) return null;
  const unk82 = (pr && typeof pr.blinkUnk82 === "number") ? pr.blinkUnk82 : 0;
  const wobX = Math.floor(((rcosF(unk82) >> 4) * 3) / 4096);
  const wobY = Math.floor(((rsinF(unk82) >> 4) * 3 * 2) / 256);
  const w = rect.w, h = rect.h, rectX = rect.rectX, rectY = rect.rectY;
  const hw = Math.floor(w / 2), hh = Math.floor(h / 2);
  const cx = rectX + (rect.facingLeft ? -hw : hw) + wobX;
  const cy = rectY + hh - wobY;
  const pinwheel = !!(pr && pr.blinkPinwheel);
  const quads = [];
  if (!pinwheel) {
    for (let i = 0; i < 8; i++) {
      let x0, x1;
      if (rect.facingLeft) { x0 = rectX - w + 1; x1 = rectX + 1; }
      else { x0 = rectX; x1 = rectX + w; }
      const yTop = rectY + Math.floor(h * i / 8);
      const yBot = rectY + Math.floor(h * (i + 1) / 8);
      quads.push({ x0, y0: yTop, x1, y1: yTop, x2: x0, y2: yBot, x3: x1, y3: yBot });
    }
  } else {
    for (let i = 0; i < 8; i++) {
      let ax, ay, bx, by;
      if (!rect.facingLeft) {
        if (i === 0) { ax = rectX; ay = rectY; bx = rectX + hw; by = rectY; }
        else if (i === 1) { ax = rectX + hw; ay = rectY; bx = rectX + w; by = rectY; }
        else if (i === 2) { ax = rectX + w; ay = rectY; bx = rectX + w; by = rectY + hh; }
        else if (i === 3) { ax = rectX + w; ay = rectY + hh; bx = rectX + w; by = rectY + h; }
        else if (i === 4) { ax = rectX + w; ay = rectY + h; bx = rectX + hw; by = rectY + h; }
        else if (i === 5) { ax = rectX + hw; ay = rectY + h; bx = rectX; by = rectY + h; }
        else if (i === 6) { ax = rectX; ay = rectY + h; bx = rectX; by = rectY + hh; }
        else { ax = rectX; ay = rectY + hh; bx = rectX; by = rectY; }
      } else {
        if (i === 0) { ax = rectX; ay = rectY; bx = rectX - hw; by = rectY; }
        else if (i === 1) { ax = rectX - hw; ay = rectY; bx = rectX - w; by = rectY; }
        else if (i === 2) { ax = rectX - w; ay = rectY; bx = rectX - w; by = rectY + hh; }
        else if (i === 3) { ax = rectX - w; ay = rectY + hh; bx = rectX - w; by = rectY + h; }
        else if (i === 4) { ax = rectX - w; ay = rectY + h; bx = rectX - hw; by = rectY + h; }
        else if (i === 5) { ax = rectX - hw; ay = rectY + h; bx = rectX; by = rectY + h; }
        else if (i === 6) { ax = rectX; ay = rectY + h; bx = rectX; by = rectY + hh; }
        else { ax = rectX; ay = rectY + hh; bx = rectX; by = rectY; }
      }
      quads.push({ x0: ax, y0: ay, x1: bx, y1: by, x2: cx, y2: cy, x3: cx, y3: cy });
    }
  }
  return { rect, quads, center: { x: cx, y: cy }, wobX, wobY };
}
// White-silhouette texel (CLUT 0x15F): RGB 255 everywhere, alpha = pose alpha.
function blinkSilhouettePixel(r, g, b, a) { return [255, 255, 255, a]; }
// Subtractive ABR-2 single channel. v5Interp is Gouraud-interpolated vertex
// colour in the 0..31 domain (V>>2 per vertex); expanded *8 gives the 8-bit
// subtract amount (approx V*255/128 with V in 0..128). Output is clamped and
// 5-bit floored to native framebuffer steps (multiples of 8, max 248).
function blinkSubtractChannel(body, alphaByte, v5Interp) {
  const a = Math.max(0, Math.min(255, alphaByte)) / 255;
  const vExp = Math.max(0, Math.min(256, v5Interp)) * 8;
  const outRaw = body - a * vExp;
  const clamped = outRaw < 0 ? 0 : outRaw > 255 ? 255 : outRaw;
  return (Math.floor(clamped / 8) * 8);
}
function blinkVertexTo5(v) { return (v >> 2); }
function updatePowerRing(world, pr) {
  // RicEntityShrinkingPowerUpRing (pl_blueprints.c:2182-2336), Flame Whip
  // BP36 (variant 1). Radius counters are native; 32-prim geometry is a
  // PLACEHOLDER record (drawn as a shrinking ring).
  // unk7E is NOT masked: native w31 high passes 0xFFF (0x1A80 at f107);
  // rsinF masks its argument internally, so hue is unaffected. C0_SPEC §2.
  pr.x = world.player.x; pr.y = world.player.y;
  if (pr.step === 1) {
    pr.ring7E += 0x40;
    pr.ring86 -= 10;
    if (pr.ring86 < 0) { pr.ring86 = 0; pr.ring7C = 0x20; pr.step = 2; }
    pr.ring84 = pr.ring86; pr.ring82 -= 5; pr.ring80 -= 5;
  } else if (pr.step === 2) {
    pr.ring7E += 0x40;
    pr.ring82 -= 3; pr.ring80 -= 6;
    if (--pr.ring7C === 0) pr.step = 3;
  } else if (pr.step === 3) {
    pr.ring7E += 0x40;
    pr.ring82 -= 3; pr.ring80 -= 6; pr.ring88 -= 12;
    if (pr.ring88 < 0) { pr.dead = true; return; }
  }
  pr.ringRadius = pr.ring80 / 8;
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function updateFlameCircle(world, pr) {
  // func_801641A0 (pl_blueprints.c:2109-2163): expanding fire circle.
  // Width/height are half-extents (TSV w31, 16/12 at f109, +2/tick).
  // Prim grey decays 128 - 12/tick floored at 8 (128@f109 .. 8@f119 held;
  // C0_SPEC §3) — a prim-RGB decay, not a linear (129-f)/20 alpha.
  pr.x = world.player.x; pr.y = world.player.y - 8;
  if (pr.step === 1) {
    pr.circleW += 2; pr.circleH += 2;
    if (pr.circleW > 56) { pr.dead = true; return; }
    pr.circleShade = Math.max(8, (typeof pr.circleShade === "number" ? pr.circleShade : 128) - 12);
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function updateDecoration(world, pr) {
  // Placeholder effect lifetimes (factory cadence is native, visuals are
  // not source prims). Bible trails (E54) fade over 7 frames.
  if (pr.placeholderKind === 54) {
    pr.trailAlpha = (pr.trailAlpha === undefined ? 0x60 : pr.trailAlpha) - 8;
    pr.bibleTrailBrightness = pr.trailAlpha;
    if (pr.quads && pr.quads[0]) {
      pr.quads[0].xy = [pr.x-8, pr.y-8, pr.x+8, pr.y-8, pr.x-8, pr.y+8, pr.x+8, pr.y+8];
      pr.quads[0].rgb = [pr.trailAlpha, pr.trailAlpha, pr.trailAlpha];
      pr.quads[0].hidden = false;
    }
    if (--pr.timer <= 0) pr.dead = true;
  } else if (pr.placeholderKind === 6) {
    // Cross trail (RicEntitySubwpnCrossTrail, pl_subweapon_cross.c:409-454). Native reads parent world ring, NOT live parent.
    // Demo pr.x/pr.y are already world, so native world-scroll +scroll/-scroll cancel (no terms). Read own index, advance (&0x3F).
    // Lifetime already correct: parent step==7 -> step2 timer=(params+1)*4 (:432-435), destroy at 0. Spin -=0x80 (:431,438) already correct.
    const par = pr.trailParent;
    if (par && par.crossHistory) {
      // pl_subweapon_cross.c:447-453: pos = ring[child.unk80] - scroll (= world); child.unk80=(child.unk80+1)&0x3F.
      const h = par.crossHistory;
      const i = ((pr.trailHistIdx ?? 0) & 0x3F);
      pr.x = h[i * 2]; pr.y = h[i * 2 + 1];
      pr.trailHistIdx = (((pr.trailHistIdx ?? 0)) + 1) & 0x3F;
      pr.angle = (pr.angle - 0x80) & 0xFFF;
      if (par.step === 7 && pr.step === 1) { pr.step = 2; pr.timer = ((pr.params & 0xFF) + 1) * 4; }
    } else if (par) {
      // Fallback only when history missing (synthetic parent without spawn): live copy keeps one tick alive, never used in walk capture.
      pr.x = par.x; pr.y = par.y;
      pr.angle = (pr.angle - 0x80) & 0xFFF;
      if (par.step === 7 && pr.step === 1) { pr.step = 2; pr.timer = ((pr.params & 0xFF) + 1) * 4; }
    }
    if (pr.step === 2 && --pr.timer <= 0) pr.dead = true;
  } else {
    pr.x += pr.vx; pr.y += pr.vy;
    if (--pr.timer <= 0) pr.dead = true;
  }
  pr.box.cx = pr.x; pr.box.cy = pr.y;
}
function updateProjectiles(world) {
  const p = world.player;
  // S15 blink phase interleave: E31 updates must run in native primindex
  // order (b0 0x47 before b1 0x40). The generic reverse array order runs
  // 0x40 first (insertion [0x47,0x40] reversed), swapping D phases vs native.
  // Pre-update E31 in primindex order, then skip them in the generic loop.
  // Other projectiles keep their existing relative order; E31's hit tests are
  // no-ops (0-size box) so moving it ahead of the crash weapon is sim-neutral
  // except for the shared D_80154F7C interleave.
  {
    const e31s = (world.projectiles || []).filter((pr) => pr.entityId === 31 && !pr.dead);
    // Track4 M13: native updates in entity/primindex order (b0 before b1),
    // ascending blinkPrimIndex (OT addPrim order is for draw; sim order here).
    e31s.sort((a, b) => (((a.blinkPrimIndex !== undefined ? a.blinkPrimIndex : ((a.params || 0) >>> 8))) - ((b.blinkPrimIndex !== undefined ? b.blinkPrimIndex : ((b.params || 0) >>> 8)))));
    for (const pr of e31s) {
      if (pr.invuln > 0) pr.invuln--;
      if (pr.weaponId === PL_W_AGUNEA || pr.weaponId === 28) continue;
      updateBlink(world, pr);
      pr._s15BlinkTick = world.tick;
      if (pr.dead) {
        // Preserve the generic-loop splice semantics (line with `if (pr.dead) splice`).
        const idxDead = world.projectiles.indexOf(pr);
        if (idxDead >= 0) world.projectiles.splice(idxDead, 1);
      }
    }
  }
  // S15 BB-2 (A7 F2/H-A): native RicUpdatePlayerEntities runs in entity-ID
  // order, so E51 crash book writes bible_pages_pos before E52 beam reads it.
  // The generic reverse-index loop below hits the beam (pushed later) first and
  // lags the beam one tick. Pre-update the book here (its tail is a no-op:
  // box [0,0], KEEP so no offscreen cull, hit test needs halfW/halfH > 0),
  // then skip it in the generic loop. Beam box formula is untouched.
  {
    const books = (world.projectiles || []).filter((pr) => pr.entityId === ENT_BIBLE_CRASH && !pr.dead);
    for (const pr of books) {
      if (pr.invuln > 0) pr.invuln--;
      updateBibleCrash(world, pr);
      pr._s15BibleTick = world.tick;
      if (pr.dead) {
        const idxDead = world.projectiles.indexOf(pr);
        if (idxDead >= 0) world.projectiles.splice(idxDead, 1);
      }
    }
  }
  for (let i = world.projectiles.length - 1; i >= 0; i--) {
    const pr = world.projectiles[i];
    if (pr.entityId === 31 && pr._s15BlinkTick === world.tick) continue; // already updated above
    if (pr.entityId === ENT_BIBLE_CRASH && pr._s15BibleTick === world.tick) continue; // BB-2: already updated above (E51 before E52)
    const fx = (pr.vx < 0 ? -1 : 1);
    if (pr.invuln > 0) pr.invuln--;
    if (pr.weaponId === PL_W_AGUNEA || pr.weaponId === 28) continue; // Agunea has its own pre-update collision pass
    // Native per-weapon dispatch (see handlers above / below).
    let daggerFrozen = false;
    if (pr.weaponId === PL_W_DAGGER || pr.weaponId === 21) {
      // N1 H5: native hit test (hitFlags==1) returns BEFORE move/prim
      // writes (pl_subweapons.c:511-516). Pre-test on current box; freeze.
      if (pr.step === 1) {
        pr.hitEnemy = false;
        if (!pr.dead && pr.box.halfW > 0 && pr.box.halfH > 0 && pr.hitboxState !== 0) projectileHit(world, pr);
        if (pr.hitEnemy) { pr.step = 3; pr.timer = 4; pr.box.halfW = 0; pr.box.halfH = 0; pr.hitboxState = 0; daggerFrozen = true; }
      }
      if (!daggerFrozen) updateDagger(world, pr);
    } else if (pr.weaponId === PL_W_AXE) {
      updateAxe(world, pr);
    } else if (pr.weaponId === 20) {
      updateCrashAxe(world, pr);
    } else if (pr.weaponId === PL_W_CROSS) {
      updateCross(world, pr);
    } else if (pr.weaponId === PL_W_VIBHUTI) {
      // Vibhuti (ENT_VIBHUTI=43) is a rv module entity: updateVibhuti(self,host)
      // needs (pr.rv, rvHost), never (world, pr). Route via rvUpdate.
      rvUpdate(world, pr);
    } else if (pr.entityId === ENT_HOLY || pr.entityId === ENT_HOLY_FLAME || pr.entityId === 35 || pr.entityId === ENT_HYDRO || pr.entityId === ENT_CRASH_CROSS || pr.entityId === ENT_CRASH_CROSS_BEAM || pr.entityId === 32) {
      hcUpdate(world, pr);
    } else if (pr.entityId === ENT_BIBLE) {
      updateBible(world, pr);
    } else if (pr.entityId === ENT_STOPWATCH) {
      updateStopwatch(world, pr);
    } else if (pr.entityId === ENT_REBOUND || pr.entityId === ENT_VIBHUTI || pr.entityId === ENT_REBOUND_CRASH || pr.entityId === 49 || pr.entityId === 50 || pr.entityId === 47 || pr.entityId === 61 || pr.entityId === ENT_VIBHUTI_CRASH) {
      rvUpdate(world, pr);
    } else if (pr.entityId === ENT_CRASH_CROSS) {
      updateGrandCross(world, pr);
    } else if (pr.entityId === ENT_CRASH_CROSS_BEAM) {
      updateCrashCrossBeam(world, pr);
    } else if (pr.entityId === ENT_BIBLE_CRASH) {
      updateBibleCrash(world, pr);
    } else if (pr.entityId === ENT_BIBLE_BEAM) {
      updateBibleBeam(world, pr);
    } else if (pr.entityId === ENT_STOPWATCH_CRASH) {
      updateStopwatchCrash(world, pr);
    } else if (pr.entityId === ENT_REBOUND_CRASH) {
      updateReboundCrash(world, pr);
    } else if (pr.entityId === ENT_VIBHUTI_CRASH) {
      updateVibhutiCrash(world, pr);
    } else if (pr.entityId === ENT_HYDRO) {
      updateHydro(world, pr);
    } else if (pr.entityId === 47) {
      updateVibhutiCloud(world, pr);
    } else if (pr.entityId === 31) {
      updateBlink(world, pr);
    } else if (pr.entityId === 34) {
      updatePowerRing(world, pr);
    } else if (pr.entityId === 33) {
      updateFlameCircle(world, pr);
    } else if (pr.entityId === 35) {
      if (--pr.timer <= 0) pr.dead = true;
    } else if (pr.entityId === 56) {
      updateStopwatchCircle(world, pr);
    } else if (pr.entityId === 58) {
      updateStopwatchTimer(world, pr);
    } else if (pr.entityId === 65) {
      if (++pr.timer > 4) pr.dead = true;
      pr.box.cx = pr.x; pr.box.cy = pr.y;
    } else if (pr.entityId === 61) {
      if (++pr.timer > 3) pr.dead = true;
      pr.box.cx = pr.x; pr.box.cy = pr.y;
    } else if (pr.entityId === 32) {
      if (--pr.timer <= 0) pr.dead = true;
    } else if (pr.placeholderKind !== undefined) {
      updateDecoration(world, pr);
    } else {
      pr.x += pr.vx; pr.y += pr.vy;
      pr.box.cx = pr.x; pr.box.cy = pr.y;
    }
    // Native offscreen destroy for non-KEEP entities (pl_blueprints.c:490-493):
    // pr.keepAlive mirrors FLAG_KEEP_ALIVE_OFFCAMERA per entity (set in
    // spawnFactoryChild / hcSpawn / rvSpawn). KEEP entities keep their
    // native own-bounds (axe 0x100, cross X, bible-beam [-80,336], etc.)
    // as additional checks inside their handlers.
    if (!pr.dead && !pr.keepAlive && offscreenKill(world, pr)) pr.dead = true;
    // Hit tests (dummy + containers). Invisible (0-size) hits nothing.
    // N1 H5: dagger hit is pre-tested above (frozen); do not re-test after
    // move (would tick prims on the hit tick, contrary to :511-516). Native
    // detection lands on the next tick's pre-update. Preserve pre-hit record.
    {
      const isDagger = (pr.weaponId === PL_W_DAGGER || pr.weaponId === 21);
      if (isDagger && daggerFrozen) {
        // frozen above: prims untouched, step already 3 (pl_subweapons.c:511-515).
      } else if (isDagger) {
        // pre-test already ran for step 1; no post-move re-test.
        if (pr.step === 1 && !pr.hitEnemy) { /* keep false */ }
      } else {
        pr.hitEnemy = false;
        if (!pr.dead && pr.hitboxState !== 0 && ((pr.box.halfW > 0 && pr.box.halfH > 0) || (pr.hitboxState & 0x80))) projectileHit(world, pr);
      }
    }
    // Dagger: flying hit -> HIT_ENEMY step 3, timer 4, hitbox off
    // (pl_subweapons.c:511-515). The old singleHit flag killed it
    // instantly in projectileHit, bypassing this transition. Kept as a
    // safety net; with the N1 pre-test it is unreachable for dagger.
    if ((pr.weaponId === PL_W_DAGGER || pr.weaponId === 21) && pr.step === 1 && pr.hitEnemy) {
      pr.step = 3; pr.timer = 4; pr.box.halfW = 0; pr.box.halfH = 0; pr.hitboxState = 0;
    }
    if (pr.dead) world.projectiles.splice(i, 1);
  }
}
function updateAgunea(world) {
  for (let i = 0; i < world.projectiles.length;) {
    const pr = world.projectiles[i];
    if (pr.weaponId !== PL_W_AGUNEA && pr.weaponId !== 28) { i++; continue; }
    pr.hitEnemy = false;
    const [sx, sy] = aguneaScreen(world);
    const x = pr.box.cx - sx, y = pr.box.cy - sy;
    const contact = pr.readyTick !== world.tick && pr.box.halfW &&
      x >= -32 && x <= 288 && y >= -32 && y <= 256 && projectileHit(world, pr);
    // The dummy collision adapter supplies the struck entity, not its AABB center.
    pr.contact = contact || null;
    if (pr.weaponId === PL_W_AGUNEA) updateAguneaShot(world, pr);
    else updateAguneaCircle(world, pr);
    if (pr.dead) { pr.entityId = 0; world.projectiles.splice(i, 1); }
    else i++;
  }
  updateLightnings(world);
}
function trySubweapon(world, input) {
  const p = world.player;
  if (!input.up) return false;
  const id = p.subWeapon;
  if (id <= PL_W_NONE) return false;
  // pl_setstep.c:248–264: throw grunt is drawn before RicDoSubweapon().
  const agGrunt = id === PL_W_AGUNEA ? world.aguneaRng.next() % 6 : -1;
  const d = defOf(id);
  if (d.blueprint === 0) return false;
  if (countProjectiles(world, id) >= d.chainLimit) return false;
  if (p.hearts < d.heartCost) return false;
  if (p.unk72 && id !== PL_W_AGUNEA) return false;
  p.hearts -= d.heartCost;
  if (p.unk72) return false; // pl_setstep.c:214–219 charges before the ceiling gate
  p.plT10 = 4;
  p.unk46 = 3; p.stepS = 0x42;
  if (agGrunt === -1) SGrunt(world);
  else if (agGrunt < 3) S(world, [SFXREF.VO_ATTACK_A, SFXREF.VO_ATTACK_B, SFXREF.VO_ATTACK_C][agGrunt]);
  // Native entity SFX (swish / alert / etc.) plays in the child's step 0
  // at factory spawn, not at throw time. spawnSubweapon routes normal
  // weapons through the factory queue (delay from the blueprint table);
  // Agunea keeps its verified readyTick path.
  spawnSubweapon(world, id);
  if (p.grounded) {
    if (p.state === "run") { p.state = "stand"; }
    p.state = "stand"; setAnim(p, "subweapon_ground");
  } else {
    p.state = "jump"; setAnim(p, "subweapon_air");
  }
  p.state = p.grounded ? "stand" : "jump";
  if (p.grounded) setAnim(p, "subweapon_ground"); else setAnim(p, "subweapon_air");
  return true;
}
function tryCrash(world, input) {
  const p = world.player;
  const eq = p.subWeapon;
  const eqDef = defOf(eq);
  const crashId = eqDef.crashId;
  const crashDef = defOf(crashId);
  if (eq === PL_W_HOLYWATER && p.plT3 > 0) return false;
  if (eq === PL_W_STOPWATCH && world.freezeTimer > 0) return false;
  if (p.hearts < crashDef.heartCost) return false;
  p.hearts -= crashDef.heartCost;
  p.unk46 = 4; p.unk4E = 0; p.vx = 0; p.vy = 0; p.plT12 = 4;
  // RicDoCrash (pl_setstep.c:322-429): the crash factory and the
  // per-weapon blink factories are created here; entity SFX plays in the
  // children's step 0, not at activation. Agunea keeps its verified path
  // (including its blink placeholder) untouched.
  const blink = (param) => createFactory(world, 33, { createdBy: "player", paramsBase: param << 8, tag: "ricBlink" });
  switch (eq) {
    case PL_W_NONE:
      p.state = "flame_whip"; setAnim(p, "flame_whip"); p.stepS = 0;
      createFactory(world, 36, { createdBy: "player", paramsBase: 1 << 8, tag: "flameRing" });
      S(world, SFXREF.VO_YELL); break;
    case PL_W_DAGGER:
      p.state = "throw_daggers"; setAnim(p, "throw_daggers"); p.stepS = 0; p.throwTimer = 0;
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 1 << 8, tag: 21, crash: true });
      blink(2);
      S(world, SFXREF.VO_YELL); break;
    case PL_W_AXE:
      p.state = "stand_in_air"; setAnim(p, "stand_in_air"); p.stepS = 0; p.vy = p.unk72 ? 0 : -4.6875; func_8015CC28(world); // pl_setstep.c:379 axe stand-in-air
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: 20, crash: true });
      blink(2); // pl_setstep.c:382: SUBWPN_AXE spawns FACTORY(BP_RIC_BLINK, 2)
      S(world, SFXREF.VO_YELL); break;
    case PL_W_HOLYWATER:
      p.state = "hydrostorm"; setAnim(p, "finger_up"); p.stepS = 0;
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: 16, crash: true });
      blink(0x40); blink(0x47);
      S(world, SFXREF.VO_HYDRO_STORM); break;
    case PL_W_CROSS:
      p.state = "stand_in_air"; setAnim(p, "stand_in_air"); p.stepS = 0; p.vy = p.unk72 ? 0 : -4.6875; func_8015CC28(world); // pl_setstep.c:421 cross stand-in-air
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: 12, crash: true });
      blink(2);
      S(world, SFXREF.VO_PAIN_A); break;
    case PL_W_BIBLE:
      p.state = "subweapon_crash"; setAnim(p, "crash_bible"); p.stepS = 0;
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: 26, crash: true });
      blink(0x40); blink(0x47);
      S(world, SFXREF.VO_YELL); break;
    case PL_W_STOPWATCH:
      p.state = "subweapon_crash"; setAnim(p, "crash_bible"); p.stepS = 0;
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: 27, crash: true });
      blink(0x40); blink(0x47);
      S(world, SFXREF.VO_YELL); break;
    case PL_W_REBNDSTONE:
      p.state = "subweapon_crash"; setAnim(p, "finger_up"); p.stepS = 0;
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: 25, crash: true });
      blink(0x40); blink(0x47);
      S(world, SFXREF.VO_YELL); break;
    case PL_W_VIBHUTI:
      p.state = "subweapon_crash"; setAnim(p, "finger_up"); p.stepS = 0;
      createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: 24, crash: true });
      blink(0x40); blink(0x47);
      S(world, SFXREF.VO_YELL); break;
    case PL_W_AGUNEA: {
      // pl_setstep.c:395–403: finger up, two blink factories and yell.
      // PLACEHOLDER: the two Richter palette blink entities are not ported.
      p.state = "subweapon_crash"; setAnim(p, "finger_up"); p.stepS = 0;
      const cpr = mkProjectile(28, p.x, p.y - 32, 0, 0, [0, 0], false);
      Object.assign(cpr, { keepAlive: true, crashStep: 0, crashT: 0, flashHalf: 0, flashFade: 0, readyTick: aguneaReadyTick(world, AGUNEA_BP_CIRCLE) });
      world.projectiles.push(cpr);
      blink(0x40); blink(0x47);
      S(world, SFXREF.VO_YELL); break;
    }
    default:
      p.state = "subweapon_crash"; setAnim(p, "finger_up"); p.stepS = 0;
      if (crashDef.blueprint) createFactory(world, crashDef.blueprint, { createdBy: "player", paramsBase: 0, tag: crashId, crash: true });
      blink(0x40); blink(0x47);
      S(world, SFXREF.VO_YELL); break;
  }
  return true;
}

// ---------------------------------------------------------------- gamepad
// Gamepad API (W3C standard mapping): current evergreen browsers expose
// navigator.getGamepads(); pads typically appear only after a button press
// (gamepadconnected event + polling). This module polls once per frame and
// ORs the result with the keyboard state, so keyboard stays fully active.
// If navigator.getGamepads is missing (older browser, blocked iframe, or
// headless test runtime) every helper no-ops cleanly and input stays
// keyboard-only. Helpers below are pure (no window/navigator access) so
// they can be unit-tested in Node/GJS without a browser.
const GAMEPAD_AXIS_DEADZONE = 0.4;
// Standard-mapping button indices used (face cluster + shoulders/triggers):
// 0 bottom (Cross/A), 1 right (Circle/B), 2 left (Square/X), 3 top
// (Triangle/Y), 5 right bumper, 7 right trigger, 8 back/select, 9 start,
// 12/13/14/15 D-pad up/down/left/right. Left stick is axes[0]/axes[1].
function padButtonPressed(pad, idx) {
  if (!pad || !pad.buttons) return false;
  const b = pad.buttons[idx];
  if (!b) return false;
  if (typeof b === "boolean") return b;
  if (typeof b.pressed === "boolean") return b.pressed;
  if (typeof b.value === "number") return b.value > 0.5;
  return !!b;
}
function mapGamepadState(pad) {
  if (!pad) return null;
  const axes = pad.axes || [];
  const ax = (typeof axes[0] === "number" && isFinite(axes[0])) ? axes[0] : 0;
  const ay = (typeof axes[1] === "number" && isFinite(axes[1])) ? axes[1] : 0;
  // Jump on the right face cluster, whip on the left face cluster plus
  // shoulders/triggers so either thumb layout works on standard pads.
  // Start (9) toggles pause and Back (8) resets, mirroring KeyP/KeyR.
  return {
    left: padButtonPressed(pad, 14) || ax < -GAMEPAD_AXIS_DEADZONE,
    right: padButtonPressed(pad, 15) || ax > GAMEPAD_AXIS_DEADZONE,
    up: padButtonPressed(pad, 12) || ay < -GAMEPAD_AXIS_DEADZONE,
    down: padButtonPressed(pad, 13) || ay > GAMEPAD_AXIS_DEADZONE,
    jumpHeld: padButtonPressed(pad, 0) || padButtonPressed(pad, 1),
    // Triangle (3) is Item Crash in source, not Square; whip stays Square (2)+shoulders.
    attackHeld: padButtonPressed(pad, 2) || padButtonPressed(pad, 5) || padButtonPressed(pad, 7),
    crashHeld: padButtonPressed(pad, 3),
    pauseHeld: padButtonPressed(pad, 9),
    resetHeld: padButtonPressed(pad, 8),
  };
}
function getFirstGamepad(pads) {
  if (!pads) return null;
  for (let i = 0; i < pads.length; i++) {
    if (pads[i]) return pads[i];
  }
  return null;
}

// ---------------------------------------------------------------- pose URLs
// Page-relative path from index.html (sequences/prototype/):
//   ../../poses/pose_NNN_bodyonly.png -> <richter>/poses/pose_NNN_bodyonly.png
// Verified on disk: prototype/../.. == richter/, so ../../poses resolves to
// the extracted poses folder. Keep the URL relative (no leading slash) so it
// works both over http:// (from the package root) and file://
// (opening index.html directly). Serving prototype/ alone as the server root
// breaks this (poses are outside the served tree, 404) — the draw() missing-
// image placeholder + HUD serve status make that failure visible.
function poseUrl(pose) {
  const n = String(pose).padStart(3, "0");
  return __ASSET.pose(n);
}
// Whip tiles (also page-relative from index.html):
//   ../../../richter_whip/frames/... -> <characters>/richter_whip/frames/...
// This needs the package root (folder containing session2/) as the server
// root to resolve over http://, or file:// with the full tree. Serving
// richter/ alone covers poses but 404s these two tiles (degraded whip only).
const WHIP_URL_30 = __ASSET.file("assets/whip/bank2_pose30_p0_whip.png");
const WHIP_URL_31 = __ASSET.file("assets/whip/bank2_pose31_p0_whip.png");
function neededPoses() {
  const set = new Set();
  for (const k of Object.keys(ANIMS)) for (const s of ANIMS[k].steps) set.add(s[0]);
  return [...set].sort((a, b) => a - b);
}

// ---------------------------------------------------------------- input diagnostics
// Diagnostics only: these helpers never feed stepPlayer, so game controls
// are unchanged. `keys` is the same map initBrowser fills from
// KeyboardEvent (both code and key forms).
// Each logical action lists its aliases in both forms: e.code (layout-
// independent physical position, e.g. "KeyA") and normalized e.key
// (layout-correct character, e.g. "a"). Matching both keeps arrows/WASD
// reliable across layouts where e.code is empty or differs (AZERTY) or
// the browser emits only e.key. "code:N" entries are legacy keyCode
// fallbacks for browsers without e.code/e.key. Mappings below mirror
// the held() calls in initBrowser exactly.
// Special moves reuse these actions for the source combos (jumpHeld for
// slide_kick / backflip / high_jump, attackHeld for blade_dash) plus two
// direct shortcut keys (highJumpHeld=V, bladeDashHeld=B) that
// stepPlayer consumes as highJumpTapped / bladeDashTapped.
// Gamepad keeps its existing buttons: specials there are the source combos
// on those same buttons (see stepPlayer), so mapGamepadState is unchanged.
const INPUT_CODES = {
  left: ["ArrowLeft", "KeyA", "arrowleft", "a", "code:37", "code:65"],
  right: ["ArrowRight", "KeyD", "arrowright", "d", "code:39", "code:68"],
  down: ["ArrowDown", "KeyS", "arrowdown", "s", "code:40", "code:83"],
  up: ["ArrowUp", "KeyW", "arrowup", "w", "code:38", "code:87"],
  jumpHeld: ["KeyX", "Space", "KeyK", " ", "spacebar", "x", "k", "code:32", "code:88", "code:75"],
  attackHeld: ["KeyZ", "KeyJ", "z", "j", "code:90", "code:74"],
  crashHeld: ["KeyT", "t", "code:84"],
  highJumpHeld: ["KeyV", "v", "code:86"],
  bladeDashHeld: ["KeyB", "b", "code:66"],
};

function mapKeysToInput(keys) {
  function h(codes) { return codes.some((c) => !!keys[c]); }
  return {
    left: h(INPUT_CODES.left),
    right: h(INPUT_CODES.right),
    down: h(INPUT_CODES.down),
    up: h(INPUT_CODES.up),
    jumpHeld: h(INPUT_CODES.jumpHeld),
    attackHeld: h(INPUT_CODES.attackHeld),
    crashHeld: h(INPUT_CODES.crashHeld),
    highJumpHeld: h(INPUT_CODES.highJumpHeld),
    bladeDashHeld: h(INPUT_CODES.bladeDashHeld),
  };
}

// Special-move mapping (generic by action id; mirrors the stepPlayer
// combos — high jump Down,Up+X via comboTimer/HIGH_JUMP_WINDOW, blade dash
// Up,Down,Forward+Square via bladeStage 0-3, slide kick X in slide,
// backflip X early in jump). This table never feeds stepPlayer; the
// display-only buffer below and liveComboLine() mirror the live player
// timers so input timing is visible before/while the moves fire.
// Combo notation: direction tokens are facing-relative where noted
// (forward = facing direction) and map to INPUT_CODES via
// mapKeysToInput: "up"/"down" are ArrowUp/W, ArrowDown/S; "forward" /
// "back" are Right/D or Left/A depending on facing; "down-forward" is
// Down held with forward held; button "jump" is jumpHeld (X/Space/K),
// "attack" is attackHeld (Z/J).
const COMBO_BUFFER_WINDOW = 8;
const SPECIAL_MOVES = [
  { id: "slide_kick", label: "Slide kick", button: "jump", anim: "D_8015577C", context: "during slide", combo: [] },
  { id: "backflip", label: "Backflip", button: "jump", anim: "D_8015555C", context: "early in jump", combo: [] },
  { id: "high_jump", label: "High jump", button: "jump", anim: "ric_anim_high_jump", combo: ["down", "up"] },
  { id: "blade_dash", label: "Blade dash", button: "attack", anim: "ric_anim_blade_dash", combo: ["up", "down", "down-forward", "forward"] },
];

function specialMoveById(id) {
  for (const m of SPECIAL_MOVES) if (m.id === id) return m;
  return null;
}

// Facing-relative direction token for one tick of mapped input, e.g.
// "down", "forward", "down-forward", "up-back", or null when neutral /
// contradictory (up+down, left+right). Pure helper so tests and the
// browser buffer share the same tokenization.
function dirTokenFor(mapped, facing) {
  const m = mapped || {};
  const left = !!m.left, right = !!m.right, up = !!m.up, down = !!m.down;
  if (up && down) return null;
  if (left && right) return null;
  const fwd = facing < 0 ? left : right;
  const back = facing < 0 ? right : left;
  const vert = up ? "up" : down ? "down" : null;
  const horiz = fwd ? "forward" : back ? "back" : null;
  if (!vert && !horiz) return null;
  if (vert && !horiz) return vert;
  if (horiz && !vert) return horiz;
  return vert + "-" + horiz;
}

// Display-only combo buffer: records recent direction tokens (one per
// distinct held direction, deduped while held) so the HUD can show how
// far the player is into each directional combo (Up/Down/Forward
// progress). Never read by stepPlayer; the browser updates it from the
// already-merged keyboard+pad state each frame.
function createComboBuffer(windowSize) {
  const size = windowSize > 0 ? windowSize : COMBO_BUFFER_WINDOW;
  const buf = {
    history: [],
    prev: null,
    update(mapped, facing) {
      const tok = dirTokenFor(mapped || {}, facing);
      if (tok && tok !== buf.prev) {
        buf.history.push(tok);
        while (buf.history.length > size) buf.history.shift();
      }
      buf.prev = tok;
      return buf.history.slice();
    },
    clear() { buf.history.length = 0; buf.prev = null; },
  };
  return buf;
}

// Longest-prefix progress of one special move against the buffer
// history (subsequence match, gaps allowed within the window).
// Contextual moves (empty combo) report next = their context hint.
function comboProgress(buffer, move) {
  const hist = (buffer && buffer.history) || [];
  if (!move || !move.combo || move.combo.length === 0) {
    return { matched: 0, total: 0, next: move ? (move.context || "—") : "—", button: move ? move.button : "", ready: false, contextual: true };
  }
  let matched = 0;
  for (let i = 0; i < hist.length && matched < move.combo.length; i++) {
    if (hist[i] === move.combo[matched]) matched++;
  }
  const done = matched === move.combo.length;
  return { matched, total: move.combo.length, next: done ? move.button : move.combo[matched], button: move.button, ready: done, contextual: false };
}

// Static special-move legend lines (short enough for the canvas panel).
// sk/bf use X (jumpHeld); they have no separate shortcut key (C is unmapped).
function specialLegendLines() {
  return [
    "specials: hj D>U+X (V)  bd U>D>F+Z (B)",
    "specials: sk X@slide  bf X2@jump",
  ];
}

// Short token label for display: down-forward -> D-F, down -> D, etc.
function shortToken(tok) {
  const map = { up: "U", down: "D", forward: "F", back: "B" };
  return String(tok).split("-").map((p) => map[p] || p).join("-");
}

function buttonShort(move) {
  return move && move.button === "attack" ? "Z" : "X";
}

// Live buffering state from the actual player timers (display only).
// Mirrors stepPlayer: comboTimer arms Down,Up+X (high jump); bladeStage
// 0-3 tracks Up,Down,Forward (stage 3 = Forward+Square ready); jumpAge
// tracks the early-jump backflip window; state=="slide" arms the slide
// kick. Returns null when no player is supplied so headless callers
// without a world still work off the generic buffer alone.
function liveComboLine(p) {
  if (!p) return null;
  const hj = (p.comboTimer > 0 ? `hj ${p.comboTimer}/${HIGH_JUMP_WINDOW}` : `hj -/${HIGH_JUMP_WINDOW}`);
  const stage = p.bladeStage || 0;
  let bdNext = "";
  if (stage === 1) bdNext = " next:D";
  else if (stage === 2) bdNext = " next:F";
  else if (stage === 3) bdNext = " next:Z";
  const bd = `bd stage${stage}/3${bdNext}`;
  const inAir = p.state === "jump" || p.state === "high_jump" || p.state === "fall";
  const bf = inAir ? `bf ${p.jumpAge || 0}/${BACKFLIP_WINDOW}` : "bf --";
  const sk = p.state === "slide" ? "sk ready" : "sk --";
  return `live: ${hj} ${bd} ${bf} ${sk}`;
}

// Gamepad snapshot for on-screen diagnostics. This helper only reads the
// Gamepad API so a connected pad is visible with its buttons/stick
// readings; how pad input is mapped to movement is decided by the
// gamepad-control code, not by this diagnostic. getGamepads is injectable
// so this stays testable headlessly.
function pollGamepadDiag(getGamepads) {
  if (typeof getGamepads !== "function") return { connected: false, id: "", buttons: [], axes: [] };
  let pads;
  try { pads = getGamepads(); } catch (e) { return { connected: false, id: "", buttons: [], axes: [] }; }
  for (let i = 0; i < pads.length; i++) {
    const p = pads[i];
    if (p && p.connected) {
      const pressed = [];
      for (let b = 0; b < p.buttons.length; b++) {
        const btn = p.buttons[b];
        if (btn === true) { pressed.push(b); continue; }
        if (btn && (btn.pressed === true || (typeof btn.value === "number" && btn.value > 0.5))) pressed.push(b);
      }
      const axes = Array.from(p.axes || [], (v) => Math.round(v * 100) / 100);
      return { connected: true, id: p.id || "gamepad " + i, buttons: pressed, axes };
    }
  }
  return { connected: false, id: "", buttons: [], axes: [] };
}

function diagLines({ focused, keys, gamepad, lastKeyEvent, buffer, player }) {
  const m = mapKeysToInput(keys || {});
  const heldCodes = Object.keys(keys || {}).filter((c) => keys[c]).sort();
  const pad = gamepad || { connected: false, id: "", buttons: [], axes: [] };
  const padButtons = pad.buttons || [];
  const padAxesArr = pad.axes || [];
  const padBtn = padButtons.length ? padButtons.join(",") : "—";
  const padAxes = padAxesArr.length ? padAxesArr.map((v) => v.toFixed(2)).join(", ") : "—";
  const lines = [
    `focus: ${focused ? "FOCUSED" : "not focused (click canvas)"}`,
    `mapped: [${m.left ? "LEFT" : "----"}][${m.right ? "RIGHT" : "-----"}][${m.down ? "DOWN" : "----"}][${m.up ? "UP" : "--"}][${m.jumpHeld ? "JUMP" : "----"}][${m.attackHeld ? "ATK" : "---"}][${m.highJumpHeld ? "HJUMP" : "-----"}][${m.bladeDashHeld ? "DASH" : "----"}]`,
    `keys(physical): ${heldCodes.length ? heldCodes.join(" ") : "—"}`,
    `last: ${lastKeyEvent || "—"}`,
    pad.connected
      ? `pad: ${pad.id} btns:[${padBtn}] axes:[${padAxes}]`
      : "pad: none",
  ];
  // Newly mapped special moves + combo-buffer progress (display only).
  // When no buffer is supplied (headless callers), the static legend
  // still shows and the buffer line reports n/a instead of failing,
  // so existing callers stay compatible. When a player is supplied,
  // the live timer line mirrors the actual stepPlayer buffering
  // (comboTimer / bladeStage / jumpAge / slide) alongside the generic
  // history so Up/Down/Forward progress is visible either way.
  lines.push(specialLegendLines()[0]);
  lines.push(specialLegendLines()[1]);
  if (!buffer) {
    lines.push("buffer: n/a (no input)");
    lines.push("progress: hj -/2  bd -/4");
  } else {
    const hist = buffer.history || [];
    lines.push("buffer: " + (hist.length ? hist.map(shortToken).join(" ") : "—"));
    const hj = comboProgress(buffer, specialMoveById("high_jump"));
    const bd = comboProgress(buffer, specialMoveById("blade_dash"));
    const hjNext = hj.total ? (hj.ready ? buttonShort(specialMoveById("high_jump")) : shortToken(hj.next)) : "—";
    const bdNext = bd.total ? (bd.ready ? buttonShort(specialMoveById("blade_dash")) : shortToken(bd.next)) : "—";
    lines.push(`progress: hj ${hj.matched}/${hj.total}>${hjNext}  bd ${bd.matched}/${bd.total}>${bdNext}`);
  }
  const live = liveComboLine(player);
  if (live) lines.push(live);
  return lines;
}

// ---------------------------------------------------------------- render
function initBrowser() {
  const canvas = document.getElementById("game");
  if (!canvas) return;
  const ctx = canvas.getContext("2d");
  ctx.imageSmoothingEnabled = false;
  const world = createWorld();
  // Read-only hook for the headed capture harness (no writes). Present by
  // default with the hazard; removed when F2 hides it.
  if (hurtboxEnabled) installHurtboxDebug(world);
  const sfxSingleton = (typeof SFXFACTORY === "function") ? SFXFACTORY() : null;
  world.sfx = sfxSingleton;
  if (sfxSingleton && typeof sfxSingleton.loadSamples === "function") {
    try { sfxSingleton.loadSamples("./assets/sfx_samples/"); } catch (e) { void e; }
  }
  let showBoxes = false;
  let paused = false;
  let cameraX = 0, cameraY = 0;

  // Sprite preloading with onload/onerror status (display only). draw()
  // still renders each frame from img.complete/naturalWidth, so frames
  // appear as soon as their image decodes. The counters feed the HUD serve
  // status so a server-root mismatch (404s) is unmistakable instead of a
  // silent white box.
  const poseTotal = neededPoses().length;
  const poseFailed = new Set();
  let poseLoaded = 0;
  const imgs = new Map();
  if (__RICHTER_PACK_ENABLED) __richterPackAudit("pose-loads-skipped", { poseCount: neededPoses().length });
  for (const pose of (__RICHTER_PACK_ENABLED ? [] : neededPoses())) {
    const img = new Image();
    const url = poseUrl(pose);
    img.onload = () => { poseLoaded++; };
    img.onerror = () => {
      poseFailed.add(pose);
      try { console.warn("[prototype] pose load failed (404?):", pose, url, "— serve from the package root or open index.html via file://"); } catch (e) { void e; }
    };
    img.src = loadImg(url);
    imgs.set(pose, img);
  }
  let whipFailed = false;
  function trackWhip(img, url) {
    img.onload = () => {};
    img.onerror = () => {
      whipFailed = true;
      try { console.warn("[prototype] whip tile load failed (404?):", url); } catch (e) { void e; }
    };
  }
  const whipImg30 = new Image();
  trackWhip(whipImg30, WHIP_URL_30);
  whipImg30.src = loadImg(WHIP_URL_30);
  const whipImg31 = new Image();
  trackWhip(whipImg31, WHIP_URL_31);
  whipImg31.src = loadImg(WHIP_URL_31);
  // Brandish arm frames: bank2 pose01..27 (ANIMSET_OVL(18)). The arm entity
  // is a separate z=PLAYER+2 sprite; its frame is selected by aim/stance in
  // updateBrandishArm() and drawn by drawBrandishArm(). Track loads the same
  // way as the whip tiles so a 404 is loud instead of a silent white box.
  const armImgs = {};
  let armFailed = false;
  function trackArm(img, url, frame) {
    img.onload = () => {};
    img.onerror = () => {
      armFailed = true;
      try { console.warn("[prototype] arm tile load failed (404?):", frame, url); } catch (e) { void e; }
    };
  }
  for (let frame = 1; frame <= 27; frame++) {
    const url = __ASSET.file("assets/arm/bank2_pose" + String(frame).padStart(2, "0") + "_p0_arm.png");
    const img = new Image();
    trackArm(img, url, frame);
    img.src = loadImg(url);
    armImgs[frame] = img;
  }
  // Glass cloche tiles extracted from NZ0.BIN (extract_sprites.py);
  // 4 ups from this folder reaches session4/ root.
  const CLOCHE_INTACT_URL = __ASSET.file("assets/subweapon_sprites/cloche_pose01.png");
  const CLOCHE_BROKEN_URL = __ASSET.file("assets/subweapon_sprites/cloche_pose02.png");
  const clocheImg = new Image();
  clocheImg.src = loadImg(CLOCHE_INTACT_URL);
  const clocheBrokenImg = new Image();
  clocheBrokenImg.src = loadImg(CLOCHE_BROKEN_URL);
  const shardImgs = {};
  for (const n of [3, 4, 5, 6, 7]) {
    const im = new Image();
    im.src = loadImg(__ASSET.sprite("cloche_pose" + String(n).padStart(2, "0") + ".png"));
    shardImgs[n] = im;
  }
  // Prize-drop icons extracted from DRA.BIN ANIMSET_DRA(3) bank
  // D_800D0F68 via extract_prize.py (first frame per group, alpha-trimmed).
  const prizeImgs = {};
  for (const itemId of [14, 15, 16, 17, 18, 19, 20, 21, 22]) {
    const im = new Image();
    im.src = loadImg(__ASSET.sprite("prize_item" + itemId + ".png"));
    prizeImgs[itemId] = im;
  }
  const liquidImgs = {};
  for (const n of ["01", "03", "05", "07"]) {
    const im = new Image();
    im.src = loadImg(__ASSET.sprite("falling_liquid_frame" + n + ".png"));
    liquidImgs[n] = im;
  }
  // Sub-weapon projectile tiles extracted from F_GAME2/F_GAME GT4 +
  // spritebank rects (extract_projectiles.py). 4 ups from this folder
  // reaches session5/ root, same as cloche/prize above.
  let projFailed = false;
  function trackProj(img, url) {
    img.onerror = () => {
      projFailed = true;
      try { console.warn("[prototype] projectile tile load failed (404?):", url); } catch (e) { void e; }
    };
  }
  const projImgs = {};
  const livePack = __RICHTER_PACK;
  function loadProj(name) {
    if (projImgs[name] && projImgs[name].complete) return projImgs[name];
    if (projImgs[name]) return projImgs[name];
    const __packProjImg = livePack?.projectileImages?.get(name);
    if (__packProjImg) {
      projImgs[name] = __packProjImg;
      __richterPackAudit("pack-projectile-image", { name: name });
      return __packProjImg;
    }
    const im = new Image();
    trackProj(im, loadImg("./assets/subweapon_sprites/" + name));
    im.src = loadImg("./assets/subweapon_sprites/" + name);
    projImgs[name] = im;
    return im;
  }
  for (const id of Object.keys(PROJECTILE_SPRITES)) {
    const s = PROJECTILE_SPRITES[id];
    if (!s) continue;
    loadProj(s.file);
    if (s.file19F) loadProj(s.file19F); // S16 bible step4 0x19F gray-ramp bake
    if (s.filePurple) loadProj(s.filePurple);
    if (s.files) for (const f of s.files) loadProj(f);
  }
  // C1: preload dual-CLUT pre-rotated dagger bakes (generic loop only loads spec.file).
  loadProj(DAGGER_ROT_FILES.tipLeftAb);
  loadProj(DAGGER_ROT_FILES.tipLeftAc);
  loadProj(DAGGER_ROT_FILES.tipRightAb);
  loadProj(DAGGER_ROT_FILES.tipRightAc);
  // C4 SOLVED overlays (not in PROJECTILE_SPRITES as single sprites):
  //   E013 48x1 column tile (proj_crash_cross_column.png == extraction proj_crash_cross_column_48x1.png, byte-identical; crash_cross_img_data white core 0xE318, tpage 0x11C)
  //   E012 64x104 page-16 bbox atlases per CLUT (extraction proj_crash_cross_beam_64x104_{1ad,1ae,1af}.png; _1ad == existing proj_crash_cross_beam.png)
  //   E032 page-8 uv_anim rows b0..b5 at 0x1B0 (extraction proj_crash_cross_particle_b{0..5}_1b0.png)
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_crash_cross_column.png").split("/").pop());
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_crash_cross_beam_64x104_1ad.png").split("/").pop());
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_crash_cross_beam_64x104_1ae.png").split("/").pop());
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_crash_cross_beam_64x104_1af.png").split("/").pop());
  for (const f of CRASH_CROSS_PARTICLE_FILES) loadProj(f);
  // N4-cross: preload root dim bake (spec.fileDim) not covered by the loop above. E06 reuses existing proj_cross_trail.png (== trail 0x1B0 bake), no new file.
  for (const id of Object.keys(PROJECTILE_SPRITES)) {
    const s = PROJECTILE_SPRITES[id];
    if (s && s.fileDim) loadProj(s.fileDim);
  }
  // Copy from extraction/N4-cross/ into assets/subweapon_sprites/:
  //   proj_cross_1b1.png (root dim, bank 177)
  //   proj_cross_spark_b0_1b0.png ... proj_cross_spark_b5_1b0.png (E04 GT4, page 8 rows, bank 176)
  // proj_cross.png (bright) and proj_cross_trail.png (dim) already exist there and are byte-identical to the 0x1B0 bakes.
  // Overlays referenced by draw() for crashes (not in PROJECTILE_SPRITES).
  // S15: dead proj_stopwatch_circle.png load removed — never drawn (E56
  // sectors are UV-sampled wedges, not an opaque disc); file kept on disk.
  // N1 H2/H4: dual-CLUT pre-rotated opaque bakes (pl_subweapons.c:557 flicker
  // pair 0x1AB/0x1AC, EXTRACTION.txt SSS3). Copy from extraction/N1-dagger
  // into assets/subweapon_sprites/ alongside proj_dagger.png.
  loadProj(DAGGER_ROT_FILES.tipLeftAb);
  loadProj(DAGGER_ROT_FILES.tipLeftAc);
  loadProj(DAGGER_ROT_FILES.tipRightAb);
  loadProj(DAGGER_ROT_FILES.tipRightAc);
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_stopwatch_digits.png").split("/").pop()); // N6 digit sheet 104x9 (clut 0x186); body tile comes via PROJECTILE_SPRITES
  let aguneaVram = null;
  // Offline file:// path first: bundled F_GAME2 effect pages, no fetch.
  if (__PACK && __PACK.effectPages && __PACK.effectPages.byteLength === 270336) { aguneaVram = __PACK.effectPages; }
  // Session6 pack path: Agunea VRAM from pack.effectPages (complete F_GAME2, 270336 bytes) for the existing aguneaTexel Uint8Array decode.
  if (__RICHTER_PACK_ENABLED) {
    if (__RICHTER_PACK.effectPages instanceof ArrayBuffer && __RICHTER_PACK.effectPages.byteLength === 270336) {
      aguneaVram = new Uint8Array(__RICHTER_PACK.effectPages);
      __richterPackAudit("agunea-vram-from-pack", { byteLength: 270336, source: "pack.effectPages" });
    } else {
      __richterPackAudit("agunea-vram-pack-invalid", { expectedByteLength: 270336, byteLength: (__RICHTER_PACK.effectPages && typeof __RICHTER_PACK.effectPages.byteLength === "number") ? __RICHTER_PACK.effectPages.byteLength : null });
    }
  }
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_sparkle.png").split("/").pop());
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_bible_page.png").split("/").pop());
  // N5 Bible solved: 7 pre-darkened constant-alpha bakes (RGB*=unk7E/128, a=127).
  // Kept proj_bible_page.png preload for fallback/audit; draw() now selects by trailAlpha.
  for (const f of BIBLE_PAGE_BAKE_FILES) loadProj(f);
  loadProj(__ASSET.file("assets/subweapon_sprites/proj_crash_bible_page.png").split("/").pop());
  // C2/N2 Axe GT4 (PATCH P4): texture 24x40 (tpage 0x1C, u 0/0x18, v 0/0x28)
  // is mapped onto pr.quads[i].xy (world coords) by one affine per quad.
  // The quad is a centrally-symmetric rectangle (radius 21, base angles
  // pairwise opposite), so a single affine is exact up to integer rounding.
  // Trail quads use the same texture multiplied by q.rgb (D_80155E70).
  // Crash trail is step-3-only (pl_subweapons.c:335-346); normal axe
  // captures every step. Draw respects hidden/DRAW_HIDE so pre-step-3
  // crash trails stay off.
  // S14 AXE-THROW: shared ghost-tint rasterizer for BOTH the Richter
  // afterimage (DrawRicAfterImage) and the normal/crash axe D_80155E70 trail.
  // Native PSX color-blend modulates RGB by vertexColor/128 while preserving
  // the texture alpha (axe TRANSP bake = 127). Canvas blend factors are 0..255,
  // so the 0..128 native colour is doubled. The per-pixel branch preserves
  // luminance + alpha exactly; the file://-safe fallback multiplies then
  // restores the source alpha mask with destination-in (a plain multiply fill
  // would make the transparent background opaque - the old grey-rectangle bug).
  const GHOST_TINT_CACHE = new Map();
  let ghostTintSeq = 0;
  function ghostTintCanvas(im, r, g, b, w, h, keyPrefix) {
    if (!im) return null;
    if (typeof document === "undefined" || !document.createElement) return null;
    const W = w || im.naturalWidth || im.width || 24;
    const H = h || im.naturalHeight || im.height || 40;
    if (!im.__ghostTintId) im.__ghostTintId = ++ghostTintSeq;
    const rr = Math.max(0, Math.min(255, r | 0));
    const gg = Math.max(0, Math.min(255, g | 0));
    const bb = Math.max(0, Math.min(255, b | 0));
    const key = (keyPrefix || "ghost") + ":" + im.__ghostTintId + ":" + W + "x" + H + ":r" + rr + "g" + gg + "b" + bb;
    if (GHOST_TINT_CACHE.has(key)) return GHOST_TINT_CACHE.get(key);
    const c = document.createElement("canvas");
    c.width = W; c.height = H;
    const o = c.getContext("2d");
    if (!o) return null;
    o.drawImage(im, 0, 0, W, H);
    const rMul = rr / 128, gMul = gg / 128, bMul = bb / 128;
    let tinted = false;
    try {
      const id = o.getImageData(0, 0, W, H);
      const dd = id.data;
      for (let k = 0; k < dd.length; k += 4) {
        if (dd[k + 3] === 0) continue;
        dd[k] = Math.min(255, Math.round(dd[k] * rMul));
        dd[k + 1] = Math.min(255, Math.round(dd[k + 1] * gMul));
        dd[k + 2] = Math.min(255, Math.round(dd[k + 2] * bMul));
      }
      o.putImageData(id, 0, 0);
      tinted = true;
    } catch (e) { void e; }
    if (!tinted) {
      o.globalCompositeOperation = "multiply";
      o.fillStyle = "rgb(" + Math.min(255, rr * 2) + "," + Math.min(255, gg * 2) + "," + Math.min(255, bb * 2) + ")";
      o.fillRect(0, 0, W, H);
      o.globalCompositeOperation = "destination-in";
      o.drawImage(im, 0, 0, W, H);
      o.globalCompositeOperation = "source-over";
    }
    GHOST_TINT_CACHE.set(key, c);
    if (GHOST_TINT_CACHE.size > 96) GHOST_TINT_CACHE.delete(GHOST_TINT_CACHE.keys().next().value);
    return c;
  }
  function axeTintedQuadImage(im, rgb) {
    if (!im || !rgb) return im;
    const w = im.naturalWidth || 24, h = im.naturalHeight || 40;
    return ghostTintCanvas(im, rgb[0] | 0, rgb[1] | 0, rgb[2] | 0, w, h, "axeTrail");
  }
  // Native axe prim 0 has drawMode DRAW_UNK_100|DRAW_HIDE (NO DRAW_TRANSP,
  // pl_subweapons.c:79), while trail prims 1-4 add DRAW_TRANSP (alpha 127).
  // The extracted proj_axe*.png bake encodes the trail's 127 alpha, so the
  // head was drawn at half brightness. Build an opaque head raster without
  // getImageData (file:// safe) by source-over stacking the bake: alpha
  // 1-(1-0.5)^8 ~= 0.996, RGB converges to the native opaque texel.
  const AXE_OPAQUE_HEAD_CACHE = new Map();
  function axeOpaqueHeadImage(im) {
    if (!im || typeof document === "undefined" || !document.createElement) return im;
    if (!im.__ghostTintId) im.__ghostTintId = ++ghostTintSeq;
    const w = im.naturalWidth || 24, h = im.naturalHeight || 40;
    const key = "axeHeadOpaque:" + im.__ghostTintId + ":" + w + "x" + h;
    if (AXE_OPAQUE_HEAD_CACHE.has(key)) return AXE_OPAQUE_HEAD_CACHE.get(key);
    const c = document.createElement("canvas");
    c.width = w; c.height = h;
    const o = c.getContext("2d");
    if (!o) return im;
    for (let i = 0; i < 8; i++) o.drawImage(im, 0, 0, w, h);
    AXE_OPAQUE_HEAD_CACHE.set(key, c);
    return c;
  }
  function drawAxeQuadImage(ctx, img, q, camX, camY) {
    if (!img || !q || !q.xy || q.xy.length < 8) return false;
    if (img.complete === false) return false;
    if (img.naturalWidth !== undefined && !img.naturalWidth) return false;
    const xy = q.xy;
    const x0 = xy[0] - camX, y0 = xy[1], x1 = xy[2] - camX, y1 = xy[3], x2 = xy[4] - camX, y2 = xy[5];
    const aw = (x1 - x0) / 24, ah = (y1 - y0) / 24, bw = (x2 - x0) / 40, bh = (y2 - y0) / 40;
    if (!isFinite(aw + ah + bw + bh)) return false;
    if ((aw === 0 && ah === 0) || (bw === 0 && bh === 0)) return false;
    ctx.save();
    ctx.setTransform(CAMERA_ZOOM * aw, CAMERA_ZOOM * ah, CAMERA_ZOOM * bw, CAMERA_ZOOM * bh, CAMERA_ZOOM * x0, CAMERA_ZOOM * y0 - CAMERA_ZOOM * camY);
    ctx.drawImage(img, 0, 0);
    ctx.restore();
    return true;
  }

  const keys = {};
  // Pending tap edges: queued on the frame edge is seen and delivered on the
  // next simulation tick, so high-refresh frames without a tick cannot drop them.
  let pending = { left: false, right: false, up: false, down: false, jump: false, attack: false, crash: false, highJump: false, bladeDash: false };
  const prev = {};
  const padPrev = { pause: false, reset: false };
  let padStatus = "none";
  let padIndex = -1;
  // --- input diagnostics (display only) ---
  let canvasFocused = false;
  let lastKeyEvent = "—";
  let diagPad = { connected: false, id: "", buttons: [], axes: [] };
  // Combo buffer for special-move progress (display only). Fed each
  // frame from the merged keyboard+pad directions + facing; never read
  // by stepPlayer.
  const comboBuffer = createComboBuffer();
  const diagEl = document.getElementById("diag");
  function updateFocusStatus() {
    canvasFocused = document.activeElement === canvas;
  }
  // Click-to-focus: clicking the canvas sends keyboard focus to it so
  // arrows/space act on the game instead of scrolling the page.
  // preventDefault on those keys (kept below) is what blocks scrolling;
  // focus just makes it reliable in the browser. The key listeners
  // themselves live on window, so input survives the on-canvas HUD
  // coordinate overlay and any element holding focus (canvas, HUD text,
  // diagnostics panel) — only window blur drops held keys (see below).
  canvas.addEventListener("click", () => { canvas.focus(); if (sfxSingleton) sfxSingleton.unlock(); });
  canvas.addEventListener("mousedown", () => { canvas.focus(); if (sfxSingleton) sfxSingleton.unlock(); });
  canvas.addEventListener("pointerdown", () => { canvas.focus(); if (sfxSingleton) sfxSingleton.unlock(); });
  canvas.addEventListener("focus", () => { canvasFocused = true; });
  canvas.addEventListener("blur", () => { canvasFocused = false; });
  try { if (typeof canvas.focus === "function") canvas.focus({ preventScroll: true }); } catch (e) { try { canvas.focus(); } catch (e2) { void e2; } }
  function updateDiagDom() {
    if (!diagEl) return;
    const lines = diagLines({ focused: canvasFocused, keys, gamepad: diagPad, lastKeyEvent, buffer: comboBuffer, player: world.player });
    const next = lines.join("\n");
    if (diagEl.textContent !== next) diagEl.textContent = next;
  }
  function code(e) { return e.code; }
  function resetWorld() {
    if (sfxSingleton) sfxSingleton.sfxSilenceAll();
    world.player = createPlayer(120, 436);
    world.player.grounded = true;
    world.enemy.hp = world.enemy.maxHp; world.enemy.dead = false;
    world.enemy.flash = 0; world.enemy.respawn = 0;
    world.whip = null;
    world.arm = null; // brandish arm entity (slot 31 stand-in) dies on reset
    world.whipFire = []; world.whipEmbers = []; world.g_GameTimer = 0;
    world.player.poisonTimer = 0; world.player.flameCircleDone = false;
    world.containers = createContainers();
    world.prizes = []; world.projectiles = []; world.particles = []; world.lightnings = [];
    world.factories = []; world.daggerCrashCounter = 0; world.swSlots = [null, null, null]; world.swLastIndex = 0; world.biblePagesPos = null;
    world.aguneaRng.seed(1);
    world.freezeTimer = 0;
    // R is a full player reset; keep the damage-test hazard but clear its
    // counters so a fresh contact is available immediately.
    if (world.hurtbox) { world.hurtbox.cooldown = 0; world.hurtbox.hits = 0; world.hurtbox.lastType = null; world.hurtbox.lastHitTick = -1; }
    pending = { left: false, right: false, up: false, down: false, jump: false, attack: false, crash: false, highJump: false, bladeDash: false };
    prev.left = prev.right = prev.up = prev.down = prev.jump = prev.attack = prev.highJump = prev.bladeDash = false;
    padPrev.pause = padPrev.reset = false;
    comboBuffer.clear();
  }
  // --- keyboard input (robust path) ---
  // Previous path used only e.code, fired H/P/R on every key repeat, and
  // derived tap edges by polling held state once per frame. Polling loses
  // any press+release between two frames (quick taps for jump/whip/
  // double-tap run never become visible), repeats flickered toggles, a
  // missed keyup left movement stuck on, and preventDefault matched only
  // e.code. This path keeps the same window listeners but matches each
  // event by e.code, normalized e.key, and legacy keyCode, queues tap
  // edges on the keydown event itself, ignores repeat for toggles/edges,
  // and clears held state on window blur/visibility-hidden.
  function normKey(k) {
    if (k === " ") return " ";
    if (!k) return "";
    return String(k).toLowerCase();
  }
  function eventIds(e) {
    const ids = [];
    if (e && e.code) ids.push(e.code);
    const k = normKey(e && e.key);
    if (k) ids.push(k);
    const kc = (e && (e.keyCode || e.which)) || 0;
    if (kc) ids.push("code:" + kc);
    return ids;
  }
  const TOGGLE_CODES = {
    boxes: ["KeyH", "h", "code:72"],
    pause: ["KeyP", "p", "code:80"],
    reset: ["KeyR", "r", "code:82"],
    mute: ["KeyM", "m", "code:77"],
    // Session18 damage-test hazard hide/show (default is visible + active).
    hurtbox: ["F2", "code:113"],
  };
  function codesFor(a) {
    if (a === "jump") return INPUT_CODES.jumpHeld;
    if (a === "attack") return INPUT_CODES.attackHeld;
    if (a === "crash") return INPUT_CODES.crashHeld;
    if (a === "highJump") return INPUT_CODES.highJumpHeld;
    if (a === "bladeDash") return INPUT_CODES.bladeDashHeld;
    return INPUT_CODES[a];
  }
  function heldAction(a) {
    const list = codesFor(a);
    if (!list) return false;
    return list.some((c) => !!keys[c]);
  }
  function held(...codes) { return codes.some((c) => !!keys[c]); }
  function actionsForEvent(e) {
    const ids = new Set(eventIds(e));
    const acts = new Set();
    for (const a of ["left", "right", "down", "up", "jump", "attack", "crash", "highJump", "bladeDash"]) {
      const list = codesFor(a);
      if (list && list.some((c) => ids.has(c))) acts.add(a);
    }
    if (TOGGLE_CODES.boxes.some((c) => ids.has(c))) acts.add("boxes");
    if (TOGGLE_CODES.pause.some((c) => ids.has(c))) acts.add("pause");
    if (TOGGLE_CODES.reset.some((c) => ids.has(c))) acts.add("reset");
    if (TOGGLE_CODES.mute.some((c) => ids.has(c))) acts.add("mute");
    if (TOGGLE_CODES.hurtbox.some((c) => ids.has(c))) acts.add("hurtbox");
    return acts;
  }
  function clearInput() {
    for (const k of Object.keys(keys)) delete keys[k];
    pending = { left: false, right: false, up: false, down: false, jump: false, attack: false, crash: false, highJump: false, bladeDash: false };
    prev.left = prev.right = prev.up = prev.down = prev.jump = prev.attack = prev.highJump = prev.bladeDash = false;
  }
  window.addEventListener("keydown", (e) => {
    if (!e) return;
    // Browser/OS shortcuts (Ctrl+A, Cmd+K, etc.) are not game input.
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    const acts = actionsForEvent(e);
    // Block page scroll / focus activation for arrows + jump keys,
    // matched via either e.code or e.key (not e.code alone).
    if (acts.has("left") || acts.has("right") || acts.has("down") || acts.has("up") || acts.has("jump")) {
      if (typeof e.preventDefault === "function") e.preventDefault();
    }
    const was = {};
    for (const a of ["left", "right", "down", "up", "jump", "attack", "crash", "highJump", "bladeDash"]) was[a] = heldAction(a);
    for (const id of eventIds(e)) keys[id] = true;
    lastKeyEvent = (e.code || "?") + "/" + (e.key || "?") + (e.repeat ? " (repeat)" : "");
    if (!e.repeat) {
      // Queue logical edges on the event itself so a press+release that
      // happens entirely between two rAF polls is still delivered on the
      // next tick. Repeated keydown does not re-queue (hold stays held).
      if (!was.left && acts.has("left")) pending.left = true;
      if (!was.right && acts.has("right")) pending.right = true;
      if (!was.up && acts.has("up")) pending.up = true;
      if (!was.down && acts.has("down")) pending.down = true;
      if (!was.jump && acts.has("jump")) pending.jump = true;
      if (!was.attack && acts.has("attack")) pending.attack = true;
      if (!was.crash && acts.has("crash")) pending.crash = true;
      if (!was.highJump && acts.has("highJump")) pending.highJump = true;
      if (!was.bladeDash && acts.has("bladeDash")) pending.bladeDash = true;
      if (acts.has("boxes")) showBoxes = !showBoxes;
      if (acts.has("pause")) {
        paused = !paused;
        // Drop taps queued while paused so they do not fire stale on resume.
        pending = { left: false, right: false, up: false, down: false, jump: false, attack: false, crash: false, highJump: false, bladeDash: false };
        prev.left = heldAction("left"); prev.right = heldAction("right");
        prev.up = heldAction("up"); prev.down = heldAction("down");
        prev.jump = heldAction("jump"); prev.attack = heldAction("attack"); prev.crash = heldAction("crash");
        prev.highJump = heldAction("highJump"); prev.bladeDash = heldAction("bladeDash");
      }
      if (acts.has("reset")) resetWorld();
      if (acts.has("mute") && sfxSingleton) sfxSingleton.setMuted(!sfxSingleton.isMuted());
      // F2: optional hide/show of the always-on damage-test hazard. Default is
      // visible; hiding removes the entity/state so the pre-patch demo path is
      // restored for a clean capture.
      if (acts.has("hurtbox")) setHurtboxEnabled(world, !hurtboxEnabled);
      if (sfxSingleton) sfxSingleton.unlock();
    }
  });
  window.addEventListener("keyup", (e) => {
    if (!e) return;
    for (const id of eventIds(e)) delete keys[id];
  });
  window.addEventListener("blur", () => { updateFocusStatus(); clearInput(); });
  document.addEventListener("visibilitychange", () => { if (document.hidden) clearInput(); });

  // --- gamepad fallback polling (keyboard remains primary) ---
  // Polled once per frame in frame(); never queried per tick, so tap-edge
  // semantics match the keyboard path exactly. Detection is a single
  // console.log plus the HUD pad line (no per-frame spam).
  function gamepadSupported() {
    return typeof navigator !== "undefined" && typeof navigator.getGamepads === "function";
  }
  function pollGamepad() {
    if (!gamepadSupported()) return null;
    let pads = null;
    try { pads = navigator.getGamepads(); } catch (e) { return null; }
    if (!pads) return null;
    for (let i = 0; i < pads.length; i++) {
      if (pads[i]) {
        padIndex = i;
        padStatus = String(pads[i].id || ("pad " + i)).slice(0, 48);
        return pads[i];
      }
    }
    padIndex = -1;
    padStatus = "none";
    return null;
  }
  function handlePadSystem(st) {
    if (!st) return;
    if (st.pauseHeld && !padPrev.pause) paused = !paused;
    if (st.resetHeld && !padPrev.reset) resetWorld();
    padPrev.pause = !!st.pauseHeld;
    padPrev.reset = !!st.resetHeld;
  }
  if (gamepadSupported()) {
    try { console.log("[gamepad] API available; polling (press a button to activate). Keyboard remains active."); } catch (e) { void e; }
    try {
      window.addEventListener("gamepadconnected", function (e) {
        const id = (e && e.gamepad && e.gamepad.id) ? e.gamepad.id : "pad";
        padStatus = String(id).slice(0, 48);
        try { console.log("[gamepad] connected: " + id); } catch (err) { void err; }
      });
      window.addEventListener("gamepaddisconnected", function (e) {
        const id = (e && e.gamepad && e.gamepad.id) ? e.gamepad.id : "pad";
        padStatus = "none";
        padIndex = -1;
        try { console.log("[gamepad] disconnected: " + id); } catch (err) { void err; }
      });
    } catch (e) { void e; }
  } else {
    try { console.log("[gamepad] API not available in this browser; keyboard only."); } catch (e) { void e; }
  }

  let last = performance.now();
  let acc = 0;

  function frame(now) {
    requestAnimationFrame(frame);
    let dt = (now - last) / 1000;
    last = now;
    if (dt > 0.25) dt = 0.25;
    // Live diagnostics refresh (display only; see diagLines). Runs every
    // rAF frame so the canvas panel + DOM panel update in the browser even
    // when no sim tick runs (e.g. paused or high-refresh display).
    updateFocusStatus();
    if (typeof navigator !== "undefined" && typeof navigator.getGamepads === "function") {
      diagPad = pollGamepadDiag(() => navigator.getGamepads());
    } else {
      diagPad = { connected: false, id: "", buttons: [], axes: [] };
    }
    updateDiagDom();
    const pad = pollGamepad();
    const padSt = pad ? mapGamepadState(pad) : null;
    const keyLeft = heldAction("left");
    const keyRight = heldAction("right");
    const keyDown = heldAction("down");
    const keyUp = heldAction("up");
    const keyJump = heldAction("jump");
    const keyAttack = heldAction("attack");
    // Direct shortcuts are keyboard-only; gamepad specials are the source
    // combos on existing pad buttons (jump/attack + directions), unchanged.
    const keyHighJump = heldAction("highJump");
    const keyBladeDash = heldAction("bladeDash");
    const keyCrash = heldAction("crash") || (padSt ? padSt.crashHeld : false);
    handlePadSystem(padSt);
    const left = keyLeft || (padSt ? padSt.left : false);
    const right = keyRight || (padSt ? padSt.right : false);
    const down = keyDown || (padSt ? padSt.down : false);
    const up = keyUp || (padSt ? padSt.up : false);
    const jumpHeld = keyJump || (padSt ? padSt.jumpHeld : false);
    const attackHeld = keyAttack || (padSt ? padSt.attackHeld : false);
    // Feed the display-only combo buffer from the merged directions +
    // facing so the HUD/diag panel shows live Up/Down/Forward progress.
    // Runs even while paused (diag stays live); stepPlayer never reads
    // the buffer, so gameplay is unchanged.
    comboBuffer.update({ left, right, down, up }, world.player.facing);
    const leftTapped = left && !prev.left;
    const rightTapped = right && !prev.right;
    const upTapped = up && !prev.up;
    const downTapped = down && !prev.down;
    const jumpTapped = jumpHeld && !prev.jump;
    const attackTapped = attackHeld && !prev.attack;
    const highJumpTapped = keyHighJump && !prev.highJump;
    const bladeDashTapped = keyBladeDash && !prev.bladeDash;
    const crashTapped = keyCrash && !prev.crash;
    prev.left = left; prev.right = right; prev.up = up; prev.down = down;
    prev.jump = jumpHeld; prev.attack = attackHeld; prev.crash = keyCrash;
    prev.highJump = keyHighJump; prev.bladeDash = keyBladeDash;
    // Queue edges until a tick actually consumes them (see frame loop below).
    if (!paused) {
      pending.left = pending.left || leftTapped;
      pending.right = pending.right || rightTapped;
      pending.up = pending.up || upTapped;
      pending.down = pending.down || downTapped;
      pending.jump = pending.jump || jumpTapped;
      pending.attack = pending.attack || attackTapped;
      pending.highJump = pending.highJump || highJumpTapped;
      pending.bladeDash = pending.bladeDash || bladeDashTapped;
      pending.crash = pending.crash || crashTapped;
    }

    if (!paused) {
      // dt is in seconds, so the step interval is also in seconds.
      // (Previously acc (seconds) was compared against 1000/TICK_HZ (~16.667
      // milliseconds), so the accumulator essentially never reached a tick
      // and the world/animation stayed frozen while input diagnostics updated.)
      acc += dt;
      const stepSec = 1 / TICK_HZ;
      let guard = 0;
      while (acc >= stepSec && guard < 5) {
        const ticksWithTap = pending.jump || pending.attack || pending.left || pending.right || pending.up || pending.down || pending.highJump || pending.bladeDash || pending.crash;
        stepPlayer(world, {
          left, right, down, up, jumpHeld, upHeld: up,
          jumpTapped: pending.jump, attackTapped: pending.attack, crashTapped: pending.crash,
          leftTapped: pending.left, rightTapped: pending.right,
          upTapped: pending.up, downTapped: pending.down,
          highJumpTapped: pending.highJump, bladeDashTapped: pending.bladeDash,
          // Held Square is the source Agunea gate (PAD_UP+PAD_SQUARE held,
          // 2F8E8.c:536) and the slide-kick bounce gate. This line was
          // missing, so browser aguneaHeld was always false (Node tests
          // passed attackHeld directly and could not catch it).
          attackHeld,
        });
        acc -= stepSec;
        guard++;
        // Tap edges apply to the first sub-step only.
        if (ticksWithTap) {
          pending.jump = false; pending.attack = false; pending.crash = false;
          pending.left = false; pending.right = false;
          pending.up = false; pending.down = false;
          pending.highJump = false; pending.bladeDash = false;
          break;
        }
      }
      if (acc > stepSec * 5) acc = 0;
    }
    // Camera follows the player (original session9 behavior). protoScreen
    // stays pinned [666.5625,240] for logic/delta (N9 P1) but draw origin
    // must not pin camera — else map stays centered and Richter walks off.
    const viewW = canvas.width / CAMERA_ZOOM, viewH = canvas.height / CAMERA_ZOOM;
    cameraX = Math.round(Math.max(0, Math.min(Math.max(0, LEVEL.width - viewW), world.player.x - viewW / 2)));
    cameraY = Math.round(Math.max(0, Math.min(Math.max(0, LEVEL.height - viewH), (world.player.y - 24) - viewH / 2)));
    draw();
  }

  function draw() {
    const W = canvas.width, H = canvas.height;
    // Sky + level.
    ctx.fillStyle = "#0b0e1a";
    ctx.fillRect(0, 0, W, H);
    // Zoomed world (256x240 world units on 768x720 bitmap = PS1 viewport
    // at 3x). World draws below already use (x - cameraX, y) with the
    // zoomed camera; applyCameraTransform carries the same mapping as
    // worldToScreen() so Agunea (below) can never disagree with sprites.
    ctx.save();
    applyCameraTransform(ctx, cameraY);
    ctx.fillStyle = "#5a4a6b";
    for (const s of LEVEL.solids) {
      const x = s.x - cameraX;
      if (x < -s.w || x > W) continue;
      ctx.fillStyle = s.y === 460 ? "#3a2d4a" : "#4a3a5a";
      ctx.fillRect(x, s.y, s.w, s.h);
      ctx.fillStyle = "#c9a86a";
      ctx.fillRect(x, s.y, s.w, 4);
    }
    // Default-on damage-test hazard (no-op after F2 hides it).
    drawHurtboxWorld(ctx, world, cameraX);
    // Enemy dummy.
    const e = world.enemy;
    if (!e.dead) {
      const ex = e.cx - cameraX;
      const ew = e.halfW * 2, eh = e.halfH * 2;
      ctx.fillStyle = e.flash > 0 ? "#ffe08a" : "#e05a5a";
      ctx.fillRect(ex - ew / 2, e.bottom - eh, ew, eh);
      ctx.fillStyle = "#fff";
      ctx.font = "9px monospace";
      ctx.fillText(`HP ${e.hp}`, ex - 12, e.bottom - eh - 6);
    }
    // Glass containers on the platform (RNO0 row): cloche + bobbing icon.
    for (const c of world.containers || []) {
      const cx = c.x - cameraX;
      if (cx < -60 || cx > W + 60) continue;
      if (!c.broken) {
        if (clocheImg && clocheImg.complete && clocheImg.naturalWidth) {
          ctx.drawImage(clocheImg, cx - 24, c.y - 104, 48, 104);
        } else {
          ctx.strokeStyle = "#8be9fd";
          ctx.lineWidth = 2;
          ctx.strokeRect(cx - 24, c.y - 104, 48, 104);
        }
        const bob = Math.sin(((world.tick + c.phase) % 128) * Math.PI * 2 / 128) * 6;
        const prize = prizeImgs[c.itemId];
        if (prize && prize.complete && prize.naturalWidth) {
          ctx.drawImage(prize, cx - prize.naturalWidth / 2, c.y - 72 + bob - prize.naturalHeight / 2);
        } else {
          ctx.fillStyle = "#ffe08a";
          ctx.fillRect(cx - 6, c.y - 72 + bob - 6, 12, 12);
        }
      } else {
        if (clocheBrokenImg && clocheBrokenImg.complete && clocheBrokenImg.naturalWidth) {
          ctx.drawImage(clocheBrokenImg, cx - 24, c.y - 32, 48, 32);
        } else {
          ctx.strokeStyle = "#5a6a7a";
          ctx.lineWidth = 2;
          ctx.strokeRect(cx - 24, c.y - 32, 48, 32);
          ctx.fillStyle = "#5a6a7a";
          ctx.fillText("broken", cx - 18, c.y - 38);
        }
      }
    }
    // Prizes (falling/collectible icons) — extracted DRA prize PNGs @1x.
    for (const z of world.prizes || []) {
      const zx = z.x - cameraX;
      const im = prizeImgs[z.itemId];
      if (im && im.complete && im.naturalWidth) {
        ctx.drawImage(im, zx - im.naturalWidth / 2, z.y - im.naturalHeight / 2);
      } else {
        ctx.fillStyle = "#4dff6a";
        ctx.fillRect(zx - 5, z.y - 5, 10, 10);
      }
    }
    // Particles (shards/liquid). Shards use extracted cloche poses 3-7,
    // liquid cycles the extracted falling-liquid frames 01/03/05/07.
    const liquidCycle = [liquidImgs["01"], liquidImgs["03"], liquidImgs["05"], liquidImgs["07"]];
    for (const q of world.particles || []) {
      let im = null, imW = 16;
      if (q.kind === "shard") { im = shardImgs[q.frame || 3]; imW = 16; }
      else if (q.kind === "liquid") { im = liquidCycle[((world.tick + ((q.x | 0) % 20)) >> 2) % 4]; imW = 12; }
      if (im && im.complete && im.naturalWidth) {
        ctx.drawImage(im, q.x - cameraX - imW / 2, q.y - imW / 2, im.naturalWidth, im.naturalHeight);
      } else {
        ctx.fillStyle = q.kind === "shard" ? "#bfefff" : "#ff9a9a";
        ctx.fillRect(q.x - cameraX - 2, q.y - 2, 4, 4);
      }
    }
    // Projectiles: source-extracted sprites (session5 wiring of session4
    // proj_*.png). The colored rect below is only the fallback
    // when the texture is missing (404/not yet decoded) or the source
    // prim has no texture (UNKNOWN_NO_TEXTURE line/solid prims). The
    // hitbox is drawn only under H (see H block); normal view shows
    // the active sprite, not the hitbox.
    for (const pr of world.projectiles || []) {
      const px = pr.x - cameraX, py = pr.y;
      if (pr.entityId === ENT_BIBLE && pr.bibleZFront) continue;
      if (pr.entityId === ENT_DAGGER && pr.quads?.[0]?.hidden) continue;
      // N4-cross CV5: step7 root is DRAWN frozen (animSet 0, no rotate, flicker :348-352 still applied, pos+=vx, timer 0x20, :312-320), occluded behind Richter (zPriority=PLAYER :229). Removed the `ENT_CROSS && step===7 && hitboxState===0 -> continue` hard-hide that deleted raster from f92 while json x=757 step7 alive (fx-091 root vs -092/094 none). Projectile loop runs before player draw, so player overdraws = smudge (every-N4-100), not delete. Jump/return pass-behind preserved.
      // Source prim records that have no sprite tile: shards, rain lines,
      // column/blink/ring/circle placeholders (see per-weapon handlers).
      // These are visual placeholders; the records themselves are the
      // source-backed part.
      if (pr.weaponId === PL_W_VIBHUTI && pr.rv && pr.rv.prims) {
        // Module TILE_ALT shard prims (FIX screen pos, w/h 2->3 on stick).
        // Solid tiles: drawn as white squares (primitive records live on
        // pr.prims; raster is PLACEHOLDER, as for all non-Agunea prims).
        const [osX, osY] = [pr.rv.origX ?? 0, pr.rv.origY ?? 0];
        ctx.fillStyle = "rgba(255,255,255,0.95)";
        for (const sh of pr.rv.prims) {
          if (!sh.next && sh.w === 0) continue; // sentinel prim
          if (sh.drawMode & 0x08) continue;
          const wx = (sh.posX || 0) / 65536 + osX, wy = (sh.posY || 0) / 65536 + osY;
          ctx.fillRect(wx - cameraX - (sh.w || 2) / 2, wy - (sh.h || 2) / 2, sh.w || 2, sh.h || 2);
        }
        continue;
      }
      if ((pr.entityId === ENT_HYDRO || pr.entityId === ENT_REBOUND || pr.entityId === 49) && pr.prims) {
        // Native screen-space LINE_G2 records. Canvas gradients expose the
        // emitted endpoints and colors; PSX coverage/blending remains a
        // PLACEHOLDER (primitive.h:49–90, drawMode / DRAW_HIDE).
        // N7 §4.2 corrected: prim x0/x1 are SCREEN after the D_B4 shift
        // (rvUpdate), so world = screen + CURRENT protoScreen origin.
        // Spawn origin origX/origY is the delta baseline (current == orig +
        // sum D_B4); adding orig ALONE would offset the line by
        // (orig - current) (~+38 f90->f120). Keep orig fields for anchoring;
        // use current for the world->canvas projection (N3 precedent).
        const _os = protoScreen(world); const osX = _os[0]; const osY = _os[1];
        ctx.save();
        ctx.lineWidth = 1;
        for (const ln of pr.prims) {
          if (ln.drawMode & 0x08) continue;
          const x0 = ln.x0 + osX - cameraX, y0 = ln.y0 + osY;
          const x1 = ln.x1 + osX - cameraX, y1 = ln.y1 + osY;
          if (Math.abs(x1 - x0) + Math.abs(y1 - y0) < 2) continue;
          const ramp = ctx.createLinearGradient(x0, y0, x1, y1);
          ramp.addColorStop(0, `rgb(${ln.r0},${ln.g0},${ln.b0})`);
          ramp.addColorStop(1, `rgb(${ln.r1},${ln.g1},${ln.b1})`);
          ctx.strokeStyle = ramp;
          ctx.beginPath(); ctx.moveTo(x0, y0); ctx.lineTo(x1, y1); ctx.stroke();
        }
        ctx.restore();
        continue;
      }
      if (pr.entityId === 50 && pr.prims) {
        // E50 explosion: 16 x PRIM_G4 fan, pivot (0x80, 0) screen-space
        // (319C4.c:188-202, :258-283). G4 coverage/blending is PLACEHOLDER
        // until a real GT4/LINE/G4 rasteriser lands; fill the two triangles
        // per prim with vertex greys rgb()/rgb() so the grey fade matches
        // 319C4.c:260-265 (r=g=b=unk7C -> unk7E). Do NOT let the generic
        // 16px spec-null fallback (pack-engine.js:5163) stand in for it.
        const _os2 = protoScreen(world); const osX2 = _os2[0], osY2 = _os2[1];
        ctx.save();
        ctx.lineWidth = 1;
        for (const q of pr.prims) {
          if (q.drawMode & 0x08) continue;
          const gx0 = q.x0 + osX2 - cameraX, gy0 = q.y0 + osY2;
          const gx1 = q.x1 + osX2 - cameraX, gy1 = q.y1 + osY2;
          const gx2 = q.x2 + osX2 - cameraX, gy2 = q.y2 + osY2;
          const gx3 = q.x3 + osX2 - cameraX, gy3 = q.y3 + osY2;
          const grad = ctx.createLinearGradient(gx0, gy0, gx2, gy2);
          grad.addColorStop(0, `rgb(${q.r0},${q.g0},${q.b0})`);
          grad.addColorStop(1, `rgb(${q.r2},${q.g2},${q.b2})`);
          ctx.fillStyle = grad; // PLACEHOLDER coverage; blend per §5 deferred note
          ctx.beginPath();
          ctx.moveTo(gx0, gy0); ctx.lineTo(gx1, gy1); ctx.lineTo(gx2, gy2);
          ctx.closePath(); ctx.fill();
          ctx.beginPath();
          ctx.moveTo(gx1, gy1); ctx.lineTo(gx2, gy2); ctx.lineTo(gx3, gy3);
          ctx.closePath(); ctx.fill();
        }
        ctx.restore();
        continue;
      }
      // C4 SOLVED (PATCH items 1-4): E013 column / E012 beams / E032 particles
      // are drawn ONLY from their recorded GT4 prims. All three branches
      // `continue` before the generic sprite path, so PROJECTILE_SPRITES[12]
      // (96x160 beam stamp) and the magenta/line fallbacks are unreachable
      // for prim-bearing Grand Cross entities (E013/E012 sprite split).
      // Prim coords are native screen coords; world = screen + protoScreen
      // origin, and the camera transform/px/py conventions of this loop apply.
      if (pr.entityId === ENT_CRASH_CROSS && pr.primW) {
        // E013 root column (pl_subweapon_cross.c:107-122): 48x1 LoadImage tile
        // (crash_cross_img_data, white core 0xE318, tpage 0x11C, DRAW_TPAGE2|
        // TPAGE|TRANSP, priority 0xC2) stretched to primW x primH at
        // (primLeft, primTop) (hcSync forwards ent.prims[0]: unk80/unk82,
        // step-4 left/right). NOT proj_crash_cross_beam.png, NOT clamped to
        // 96. primLeft (not px-centred) honours step-4 clamped left/right.
        const [osX, osY] = protoScreen(world);
        const leftScreen = (typeof pr.primLeft === "number" ? pr.primLeft : (pr.x - osX - pr.primW / 2));
        const colX = leftScreen + osX - cameraX, colY = (pr.primTop || 0) + osY;
        const im = projImgs[__ASSET.file("assets/subweapon_sprites/proj_crash_cross_column.png").split("/").pop()];
        ctx.save();
        ctx.globalCompositeOperation = "lighter"; // DRAW_TRANSP additive-ish column
        if (pr.primW > 120) {
          // Wash (f228-240): step-4 overdraw regime (right-left -> 248px).
          // Draw a 48x1 white tile stretched to primW x primH: the native
          // wash is this overdraw, not a fade overlay, and must track
          // unk7C growth / stop at E013 death (f245). White tile, not the
          // grey gradient (which with TRANSP still reads as grey wash).
          ctx.fillStyle = "#ffffff";
          ctx.fillRect(colX, colY, pr.primW, pr.primH);
        } else if (im && im.complete && im.naturalWidth) {
          ctx.drawImage(im, colX, colY, pr.primW, pr.primH);
        } else {
          // Procedural 48x1 fallback (PNG missing / not yet decoded): decode
          // HOLY_CROSS_CRASH_IMG RGB555 (bundle order: low5=R, mid5=G, high5=B)
          // as a horizontal gradient. Never the beam sprite / magenta.
          const grad = ctx.createLinearGradient(colX, 0, colX + pr.primW, 0);
          if (typeof HOLY_CROSS_CRASH_IMG !== "undefined" && HOLY_CROSS_CRASH_IMG) {
            for (let gi = 0; gi < HOLY_CROSS_CRASH_IMG.length; gi++) {
              const gv = HOLY_CROSS_CRASH_IMG[gi];
              const gr = (((gv >> 0) & 0x1F) * 255 / 31) | 0, gg = (((gv >> 5) & 0x1F) * 255 / 31) | 0, gb = (((gv >> 10) & 0x1F) * 255 / 31) | 0;
              grad.addColorStop(gi / (HOLY_CROSS_CRASH_IMG.length - 1), `rgb(${gr},${gg},${gb})`);
            }
          } else { grad.addColorStop(0, "#ffffff"); grad.addColorStop(1, "#ffffff"); }
          ctx.fillStyle = grad;
          ctx.fillRect(colX, colY, pr.primW, pr.primH);
        }
        ctx.restore();
        continue;
      }
      if (pr.entityId === ENT_CRASH_CROSS_BEAM && pr.prims && pr.prims.length) {
        // E012 beams: 46 GT4 quads/entity (pl_crash_cross.c:132-155, tpage
        // 0x1C, clut (flags&0xF)+0x1A0, priority 0x1F6/0x10/0xD0-(z-0x50) as
        // stored). Draw each non-HIDE prim at its recorded x0..x3/y0..y3 with
        // its baked u/v (flip rows already baked in the update), sampling
        // the 64x104 page-16 bbox atlas for that prim's CLUT. Affine per
        // quad from corners 0,1,2 (exact for a projected parallelogram).
        // No fixed 96x160 upright sprite, no launch-posY centring.
        const [osX, osY] = protoScreen(world);
        const sorted = pr.prims.slice().sort((a, b) => ((a.priority || 0) - (b.priority || 0)));
        for (const pt of sorted) {
          if (pt.drawMode & 0x08) continue; // DRAW_HIDE (nclip / spawn)
          const aff = crashCrossAffineForQuad(pt);
          const im = projImgs[crashCrossBeamAtlasFile(pt.clut)];
          let drawnQuad = false;
          if (im && im.complete && im.naturalWidth && aff) {
            const sw = aff.uMax - aff.uMin, sh = aff.vMax - aff.vMin;
            if (sw > 0 && sh > 0) {
              ctx.save();
              ctx.setTransform(CAMERA_ZOOM * aff.a, CAMERA_ZOOM * aff.c, CAMERA_ZOOM * aff.b, CAMERA_ZOOM * aff.d, CAMERA_ZOOM * (aff.e + osX - cameraX), CAMERA_ZOOM * (aff.f + osY - cameraY));
              ctx.drawImage(im, aff.uMin - CRASH_CROSS_BEAM_BBOX.x, aff.vMin - CRASH_CROSS_BEAM_BBOX.y, sw, sh, aff.uMin, aff.vMin, sw, sh);
              ctx.restore();
              drawnQuad = true;
            }
          }
          if (!drawnQuad) {
            // Atlas not loaded / degenerate UV: solid quad at the recorded
            // corners (tumbling shape preserved; never the upright sprite).
            ctx.save();
            ctx.fillStyle = "rgba(220,210,180,0.85)";
            ctx.beginPath();
            ctx.moveTo(pt.x0 + osX - cameraX, pt.y0 + osY);
            ctx.lineTo(pt.x1 + osX - cameraX, pt.y1 + osY);
            ctx.lineTo(pt.x2 + osX - cameraX, pt.y2 + osY);
            ctx.lineTo(pt.x3 + osX - cameraX, pt.y3 + osY);
            ctx.closePath(); ctx.fill();
            ctx.restore();
          }
        }
        continue;
      }
      if (pr.entityId === 32 && pr.prims && pr.prims.length) {
        // E032 particles: 32 GT4 (pl_subweapon_cross.c:458-555, tpage 0x1A,
        // clut 0x1B0, half 8/4, uv_anim rows b0..b5). Draw each active,
        // non-HIDE prim at its recorded (x0,y0)-(x1,y1) box (random screen
        // (g0,g1), not a ring), additive. Magenta/line fallback unreachable.
        const [osX, osY] = protoScreen(world);
        const sorted = pr.prims.slice().sort((a, b) => ((a.priority || 0) - (b.priority || 0)));
        ctx.save();
        ctx.globalCompositeOperation = "lighter";
        for (const pt of sorted) {
          if (!pt.r0) continue; // inactive spawn slot (r0 = active flag overlay)
          if (pt.drawMode & 0x08) continue; // DRAW_HIDE kill (b0>=6 / g1<0x18)
          const dw = pt.x1 - pt.x0, dh = pt.y1 - pt.y0;
          if (!(dw > 0) || !(dh > 0)) continue;
          const dx = pt.x0 + osX - cameraX, dy = pt.y0 + osY;
          const info = crashCrossParticleForPrim(pt);
          const im = projImgs[info.file];
          if (im && im.complete && im.naturalWidth) {
            ctx.drawImage(im, dx, dy, dw, dh);
          } else {
            ctx.fillStyle = "rgba(120,220,255,0.9)";
            ctx.fillRect(dx + dw / 2 - 2, dy + dh / 2 - 2, 4, 4);
          }
        }
        ctx.restore();
        continue;
      }
      if (pr.entityId === 31) continue; // Y: flash drawn once after body (below); superseded 20x44 rect was halo
      if (pr.entityId === 34) {
        // E_SHRINKING_POWERUP_RING (pl_blueprints.c:2182-2336), Flame Whip
        // BP36 variant 1. Ellipse (approx of the 32-prim ring; PIXEL_GAP)
        // from TSV counters: outer unk80/unk82/8, inner unk84/unk86/8;
        // brightness unk88/0xC0 — constant 0xC0 f1-91 (no fade-in; w34
        // never changes in that window), decay -12/tick f92-107.
        // Hue from rsin(unk7E [+0/0x500/0xA00]) * unk88/0x100 (rgbEst);
        // early dimness is sin-phase color under DRAW_TRANSP (0.5).
        // C0_SPEC §2/§5.1.
        const u88 = Math.max(0, typeof pr.ring88 === "number" ? pr.ring88 : 0xC0);
        const u7E = typeof pr.ring7E === "number" ? pr.ring7E : 0;
        const mix = (a) => Math.floor((rsinF(a) + 0x1000) / 128 * u88 / 0x100);
        const oRx = Math.max(0, (pr.ring80 || 0) / 8), oRy = Math.max(0, (pr.ring82 || 0) / 8);
        const iRx = Math.max(0, (pr.ring84 || 0) / 8), iRy = Math.max(0, (pr.ring86 || 0) / 8);
        ctx.save();
        ctx.globalAlpha = 0.5 * Math.min(1, u88 / 0xC0);
        ctx.strokeStyle = `rgb(${mix(u7E)},${mix(u7E + 0x500)},${mix(u7E + 0xA00)})`;
        ctx.lineWidth = 2;
        ctx.beginPath(); ctx.ellipse(px, py, Math.max(0.1, oRx), Math.max(0.1, oRy), 0, 0, Math.PI * 2); ctx.stroke();
        if (iRx > 0 && iRy > 0 && (iRx < oRx - 0.5 || iRy < oRy - 0.5)) {
          ctx.beginPath(); ctx.ellipse(px, py, Math.max(0.1, iRx), Math.max(0.1, iRy), 0, 0, Math.PI * 2); ctx.stroke();
        }
        ctx.restore();
        continue;
      }
      if (pr.entityId === 33) {
        // E_801641A0 (pl_blueprints.c:2109-2163). Ellipse radii are the TSV
        // w31 half-extents (circleW/circleH, 16/12 at f109, +2/tick);
        // brightness follows the prim grey decay 128-12*(f-109) floored at
        // 8 (circleShade) as orange-red (PAL_CC_FIRE_EFFECT) under
        // DRAW_TRANSP (0.5). No linear (129-f)/20 ghost. C0_SPEC §3/§5.2.
        const g = typeof pr.circleShade === "number" ? pr.circleShade : 128;
        const t = Math.min(1, g / 128);
        ctx.save();
        ctx.globalAlpha = 0.5 * t;
        ctx.strokeStyle = `rgb(${Math.min(255, g * 2)},${Math.round(g * 0.8)},${Math.round(g * 0.4)})`;
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.ellipse(px, py, Math.max(0.1, pr.circleW || 16), Math.max(0.1, pr.circleH || 12), 0, 0, Math.PI * 2);
        if (g >= 100) { ctx.fillStyle = ctx.strokeStyle; ctx.fill(); } // C0 f109-111 solid fill under stroke (native solid 248,0,0); f112+ stroke-only
        ctx.stroke();
        ctx.restore();
        continue;
      }
      if (pr.entityId === 56) {
        // E56 fan (319C4.c:1508-1579): 16 GT4 sectors, tpage 0x1A / clut 0x15F /
        // priority 0xC2, TRANSP+DITHERING with 0x40->0 / 0x20 vertex ramp.
        // Canvas: radial-gradient wedges with globalAlpha 0.25; do NOT
        // drawImage the 64x64 texture as an opaque disc.
        if (pr.swCircle && pr.swCircle.sectors) {
          const c = pr.swCircle, ccx = c.cx - cameraX, ccy = c.cy;
          ctx.save();
          ctx.globalAlpha = 0.25;
          let grad = null;
          try { grad = ctx.createRadialGradient(ccx, ccy, Math.max(0, c.inner), ccx, ccy, Math.max(1, c.size)); } catch (e) { grad = null; }
          if (grad) { grad.addColorStop(0, "rgba(0,0,32,1)"); grad.addColorStop(1, "rgba(64,64,64,1)"); ctx.fillStyle = grad; }
          else { ctx.fillStyle = "rgba(64,64,64,1)"; }
          for (const sec of c.sectors) {
            const xy = sec.xy;
            ctx.beginPath();
            ctx.moveTo(xy[0] - cameraX, xy[1]); ctx.lineTo(xy[2] - cameraX, xy[3]);
            ctx.lineTo(xy[6] - cameraX, xy[7]); ctx.lineTo(xy[4] - cameraX, xy[5]);
            ctx.closePath(); ctx.fill();
          }
          ctx.restore();
        }
        continue;
      }
      // C6 Stopwatch Crash: E57 controller, E58 iris, E65 hitbox. Each branch
      // `continue`s before the generic fallback. E64 sparkle is intentionally
      // ABSENT (S15 user rule): crash watches use the normal strip, so no
      // second/placeholder despawn is drawn. Fills only, never stroke.
      if (pr.weaponId === 27) continue; // E57 controller: no graphics (319C4.c:1140-1176)
      if (pr.entityId === 58) {
        // E58 timer fan (func_8016F198, 319C4.c:645-765): 16 screen-mapped iris
        // wedges (geometry record: stopwatchIrisWedges, timer == unk7C 1..24).
        // S15: flat rgba(64,64,128,0.25) fill deleted (placeholder). Native is
        // a live-framebuffer copy (tpage 0x100/0x104) needing a PRIM port, so
        // draw nothing here; do not invent a new iris texture.
        continue;
      }
      if (pr.entityId === 65) continue; // E65 lightning hitbox-only, primCount 0: "does not do any graphics" (319C4.c:1118-1119)
      if (pr.entityId === ENT_STOPWATCH) {
        if (pr.step === 7) continue; // C6 1-tick guard: native DestroyEntity precedes render; step 7 draws nothing.
        // E55 composite (319C4.c:1613-1992). Body centre is pos+-6 /
        // posY-(sw84>>16), NOT the entity centre; digits sit at posY-14;
        // step>=5 replaces the body with the centred strip (normal + crash).
        if (pr.step >= 5 && pr.swStrip) {
          const fw = pr.swStrip.fw, fh = pr.swStrip.fh;
          ctx.save();
          ctx.globalAlpha = pr.swStrip.flash ? 0.85 : 0.55;
          ctx.fillStyle = pr.swStrip.flash ? "#404060" : "rgba(200,210,255,1)";
          ctx.fillRect(px - fw, py - fh, Math.max(1, fw * 2), Math.max(1, fh * 2));
          ctx.restore();
          continue;
        }
        const body = pr.swBody;
        const bcx = body ? body.cx - cameraX : px;
        const bcy = body ? body.cy : py;
        const bhw = body ? body.hw : 8, bhh = body ? body.hh : 12;
        const im = projImgs[__ASSET.file("assets/subweapon_sprites/proj_stopwatch.png").split("/").pop()];
        if (im && im.complete && im.naturalWidth) {
          ctx.save();
          try { ctx.imageSmoothingEnabled = false; } catch (e) { void e; }
          ctx.translate(bcx, bcy);
          ctx.rotate((body ? body.angle : (pr.sw80 || 0)) * Math.PI * 2 / 0x1000);
          if (pr.swFacing >= 0) ctx.scale(-1, 1); // mirror-if-right (UV 0x98/0xA8 flip)
          ctx.drawImage(im, -bhw, -bhh, Math.max(1, bhw * 2), Math.max(1, bhh * 2));
          ctx.restore();
        } else {
          // S15: grey #c0c0c0 fallback deleted (flat-fill placeholder). Missing
          // body PNG fails loudly instead of painting a placeholder box.
          console.error("S15 stopwatch: missing proj_stopwatch.png");
        }
        // Digits 0x186 (tpage 0x1A): 6x9 tile stretched into the pop box.
        if (pr.swDigits && pr.swDigits.length && !pr.swDigitHidden) {
          const dim = projImgs[__ASSET.file("assets/subweapon_sprites/proj_stopwatch_digits.png").split("/").pop()];
          if (dim && dim.complete && dim.naturalWidth) {
            ctx.save();
            try { ctx.imageSmoothingEnabled = false; } catch (e) { void e; }
            for (const dg of pr.swDigits) {
              if (dg.hidden) continue;
              const w = dg.box[2] - dg.box[0], h = dg.box[3] - dg.box[1];
              if (w <= 0 || h <= 0) continue;
              ctx.drawImage(dim, dg.sheetX, 0, 6, 9, dg.box[0] - cameraX, dg.box[1], w, h);
            }
            ctx.restore();
          }
        }
        continue;
      }
      if (pr.entityId === ENT_BIBLE_CRASH && pr.pages && pr.step >= 4) {
        const pim = projImgs[__ASSET.file("assets/subweapon_sprites/proj_crash_bible_page.png").split("/").pop()];
        if (pim && pim.complete && pim.naturalWidth) {
          for (const pg of pr.pages) {
            const half = pg.half || 8;
            ctx.drawImage(pim, pg.x - cameraX - half, pg.y - half, half * 2, half * 2);
          }
        }
      }
      // C5 SOLVED (PATCH S5.1, draw-side ENT51 only): book GT4 is DRAW_HIDE on
      // step1 (cleared on the step-2 tick :508-511) and from step5 (:545-548,
      // recorded as quads[0].hidden/drawMode in updateBibleCrash). The generic
      // sprite path below never consulted `hidden`, drawing the same solid
      // 16x24 book f1-192. Gate ONLY the book sprite: pages above already drew
      // (they live on to f192 and must not be skipped). Step-4 fade is the native
      // 0x19F average path at the drawImage below (vertex rgb :610-612).
      if (pr.entityId === ENT_BIBLE_CRASH) {
        const bq = pr.quads && pr.quads[0];
        if (pr.step < 2 || pr.step >= 5 || (bq && bq.hidden)) continue;
      }
      // C5 SOLVED (PATCH S5.2): ENT52 beam is 6 solid PRIM_G4 (319C4.c:342,
      // :399-430, priority 0xC2, drawMode 0x435 TRANSP|COLORS|TPAGE|TPAGE2|
      // DITHERING) forming the thin inter-bible marks (f74-133, |unk7E|=2) and
      // the stretch fan to the horizontal strip (f134-193). Solid-colour quads
      // with NO texture/UV: never the 8x8 proj_crash_bible_beam.png. `continue`
      // makes the generic sprite/null-fallback (weaponId 17, vx=vy=0
      // 0-length line) unreachable for the beam. Prims are world coords; the
      // camera transform of this loop applies (x - cameraX, y direct).
      // 319C4.c:367-368 drawMode 0x435: renderer passes drawMode & (0x40|0x20)
      // = 0x20 as GP0(E1) tpage (4DA70.c:417-421); E1 bits 5-6 = ABR=1 -> B+F
      // additive, ABE=1, alpha 1.0 (psx-spx). Canvas: "lighter" = min(255,B+F).
      if (pr.entityId === ENT_BIBLE_BEAM && pr.quads && pr.quads.length) {
        ctx.save();
        // 319C4.c:367-368 drawMode 0x435. For PRIM_G4 the renderer passes
        // drawMode & (0x40|0x20) = 0x20 as GP0(E1) tpage (4DA70.c:417-421);
        // E1 bits 5-6 = ABR = 1 -> B+F additive, ABE=1, alpha 1.0 (psx-spx).
        ctx.globalCompositeOperation = "lighter";
        ctx.globalAlpha = 1;
        for (const bq of pr.quads) {
          if (bq.hidden || (bq.drawMode & 0x08)) continue;
          const xy = bq.xy;
          // 319C4.c:407-425: v0=page_i+unk7E, v1=page_i, v2=page_j+unk7E,
          // v3=page_j; r0=r1=C_i, r2=r3=C_j. Iso-colour edges are v0-v1 and
          // v2-v3, so the gradient runs mid(v0,v1) -> mid(v2,v3).
          const q5 = (c) => (c >> 3) << 3; // GPU 5-bit source component
          const nearMidX = (xy[0] + xy[2]) / 2 - cameraX, nearMidY = (xy[1] + xy[3]) / 2;
          const farMidX = (xy[4] + xy[6]) / 2 - cameraX, farMidY = (xy[5] + xy[7]) / 2;
          const far = (bq.rgbFar || bq.rgb || [0, 0, 0]).map(q5);
          const near = (bq.rgb || [0, 0, 0]).map(q5);
          let grad = null;
          try { grad = ctx.createLinearGradient(farMidX, farMidY, nearMidX, nearMidY); } catch (e) { grad = null; }
          if (grad) {
            grad.addColorStop(0, `rgb(${far[0]},${far[1]},${far[2]})`);
            grad.addColorStop(1, `rgb(${near[0]},${near[1]},${near[2]})`);
            ctx.fillStyle = grad;
          } else {
            ctx.fillStyle = `rgb(${near[0]},${near[1]},${near[2]})`;
          }
          ctx.beginPath();
          ctx.moveTo(xy[0] - cameraX, xy[1]); ctx.lineTo(xy[2] - cameraX, xy[3]);
          ctx.lineTo(xy[6] - cameraX, xy[7]); ctx.lineTo(xy[4] - cameraX, xy[5]);
          ctx.closePath(); ctx.fill();
        }
        ctx.restore();
        continue;
      }
      // C2 Spiral Axe step gate + spawn lattice (PATCH P3): AXE_INIT /
      // crash step-0 leaves all 5 prims DRAW_HIDE (pl_subweapons.c:42-88,
      // :275); native f32 is a tiny origin flash, not 8 full squares.
      // Hide step 0 (post-init) or the factory tick (and +1, first-blade
      // f10 / coincident-lattice f33): step 1 at spawn draws nothing on
      // those ticks, so the f32 lattice over Richter is gone.
      if (pr.entityId === ENT_AXE || pr.entityId === ENT_CRASH_AXE) {
        if (!pr.step || pr.step === 0) continue;
        if (pr.factoryTick >= 0 && (world.tick === pr.factoryTick || world.tick === pr.factoryTick + 1)) continue;
      }
      // N3 E008/E035: GT4/G4 prim raster (drawHolyWaterPrims below). No sprite
      // billboard for wid 11, no white-bar fallback for wid 135 — both paint
      // zero sprite pixels here; prims are the only pixels (SPEC §1.1/§1.2).
      // S16 H2: H-rect for live E008/E035 (sprite-skip bypass).
      if (showBoxes && (pr.entityId === ENT_HOLY_FLAME || pr.entityId === 35 || pr.weaponId === 11 || pr.weaponId === 135)) {
        if (pr.box.halfW > 0 && pr.box.halfH > 0 && pr.hitboxState !== 0) {
          ctx.strokeStyle = "#00ffff"; ctx.lineWidth = 1;
          ctx.strokeRect(pr.box.cx - cameraX - pr.box.halfW, pr.box.cy - pr.box.halfH, pr.box.halfW * 2, pr.box.halfH * 2);
        }
      }
      if (pr.entityId === ENT_HOLY_FLAME || pr.entityId === 35 || pr.weaponId === 11 || pr.weaponId === 135) continue;
      if (pr.entityId === 46 && pr.rv && pr.rv.prims) {
        // C8 E46 TILE sparks: 9x 1x1 white PRIM_TILE. No cloud stamp.
        const [osX46, osY46] = protoScreen(world);
        ctx.fillStyle = "#ffffff";
        for (const prim of pr.rv.prims) {
          if (prim.drawMode & 0x08) continue;
          ctx.fillRect(prim.x0 + osX46 - cameraX, prim.y0 + osY46, prim.w || 1, prim.h || 1);
        }
        continue;
      }
      if (pr.entityId === 47) {
        // C8 E47 cloud cycle: files[k] = pose k+1, natural sizes, additive lighter.
        const spec47 = projectileSpriteFor(pr) || PROJECTILE_SPRITES[24];
        const idx47 = Math.max(0, Math.min(12, ((pr.pose || 1) - 1) | 0));
        const im47 = projImgs[spec47.files[idx47]];
        const SIZES47 = [[24,24],[40,32],[40,32],[40,32],[40,40],[40,40],[40,40],[40,32],[32,32],[32,32],[16,16],[16,24],[16,24]];
        const dw47 = SIZES47[idx47][0], dh47 = SIZES47[idx47][1];
        if (im47 && im47.complete && im47.naturalWidth) {
          ctx.save();
          ctx.globalCompositeOperation = "lighter";
          ctx.translate(px, py);
          ctx.drawImage(im47, -dw47 / 2, -dh47 / 2, dw47, dh47);
          ctx.restore();
        }
        continue;
      }
      // S16 H1: impacted E007 is invisible (animSet0/step>=3 :347).
      if (pr.entityId === ENT_HOLY && pr.step >= 3) continue;
      const spec = projectileSpriteFor(pr);
      let drawn = false;
      // C1: dual-CLUT pre-rotated 24x8 draw. Selected by BOTH travel sign
      // and recorded CLUT ((tick>>1)&1 == clut-0x1AB, pl_subweapons.c:557).
      // tip-left bake = CCW = -PI/2. Explicit world 24x8 (quad
      // pl_subweapons.c:541-555), NO runtime rotate, NO naturalWidth/Height.
      // PSX pixels are hard-edge: imageSmoothingEnabled=false.
      const isDagger = (pr.weaponId === PL_W_DAGGER || pr.weaponId === 21 || pr.entityId === ENT_DAGGER);
      if (isDagger) {
        const rotFile = daggerSpriteFile(pr, world.tick);
        const rotIm = projImgs[rotFile];
        // Bounce (step 2): affine from recorded quads[0].xy (rotating GT4),
        // CLUT bake, grey/fade as globalAlpha. Flight (step 1) stays below.
        if (pr.step === 2) {
          const q = pr.quads && pr.quads[0];
          const imB = (rotIm && rotIm.complete && rotIm.naturalWidth) ? rotIm : null;
          if (imB && q && q.xy && q.xy.length >= 8) {
            const x0 = q.xy[0] - cameraX, y0 = q.xy[1], x1 = q.xy[2] - cameraX, y1 = q.xy[3], x2 = q.xy[4] - cameraX, y2 = q.xy[5];
            const aw = (x1 - x0) / 24, ah = (y1 - y0) / 24, bw = (x2 - x0) / 8, bh = (y2 - y0) / 8;
            if (isFinite(aw + ah + bw + bh) && !((aw === 0 && ah === 0) || (bw === 0 && bh === 0))) {
              const rr = q.rgb || [0, 0, 0];
              const isZero = !rr[0] && !rr[1] && !rr[2];
              ctx.save();
              ctx.imageSmoothingEnabled = false;
              ctx.globalAlpha = isZero ? 1 : Math.max(0, Math.min(1, Math.max(rr[0], rr[1], rr[2]) / 0xFF));
              ctx.setTransform(CAMERA_ZOOM * aw, CAMERA_ZOOM * ah, CAMERA_ZOOM * bw, CAMERA_ZOOM * bh, CAMERA_ZOOM * x0, CAMERA_ZOOM * y0 - CAMERA_ZOOM * cameraY);
              ctx.drawImage(imB, 0, 0);
              ctx.restore();
              drawn = true;
            }
          }
          if (!drawn) {
            // Affine miss: never fall to the axis-aligned flight stamp.
            // Try the fallback texture affinely, else hide (no generic path).
            const spec0 = spec || PROJECTILE_SPRITES[PL_W_DAGGER];
            const im0 = spec0 && projImgs[spec0.file];
            if (im0 && im0.complete && im0.naturalWidth && q && q.xy && q.xy.length >= 8) {
              const x0 = q.xy[0] - cameraX, y0 = q.xy[1], x1 = q.xy[2] - cameraX, y1 = q.xy[3], x2 = q.xy[4] - cameraX, y2 = q.xy[5];
              const aw = (x1 - x0) / 24, ah = (y1 - y0) / 24, bw = (x2 - x0) / 8, bh = (y2 - y0) / 8;
              if (isFinite(aw + ah + bw + bh) && !((aw === 0 && ah === 0) || (bw === 0 && bh === 0))) {
                const rr = q.rgb || [0, 0, 0];
                const isZero = !rr[0] && !rr[1] && !rr[2];
                ctx.save();
                ctx.imageSmoothingEnabled = false;
                ctx.globalAlpha = isZero ? 1 : Math.max(0, Math.min(1, Math.max(rr[0], rr[1], rr[2]) / 0xFF));
                ctx.setTransform(CAMERA_ZOOM * aw, CAMERA_ZOOM * ah, CAMERA_ZOOM * bw, CAMERA_ZOOM * bh, CAMERA_ZOOM * x0, CAMERA_ZOOM * y0 - CAMERA_ZOOM * cameraY);
                ctx.drawImage(im0, 0, 0);
                ctx.restore();
                drawn = true;
              } else {
                drawn = true; // degenerate bounce quad: draw nothing (hide)
              }
            } else {
              drawn = true; // no bake: hide bounce (tip bake never applies)
            }
          }
        } else if (rotIm && rotIm.complete && rotIm.naturalWidth) {
          ctx.save();
          ctx.imageSmoothingEnabled = false;
          ctx.drawImage(rotIm, px - 12, py - 4, 24, 8);
          ctx.restore();
          drawn = true;
        } else {
          const spec0 = spec || PROJECTILE_SPRITES[PL_W_DAGGER];
          const im0 = projImgs[spec0.file];
          if (im0 && im0.complete && im0.naturalWidth) {
            ctx.save();
            ctx.imageSmoothingEnabled = false;
            ctx.translate(px, py);
            // Fallback only (vertical 8x24 texture, no rotated bake loaded):
            // tip-left for vx<0 is -PI/2 (old code used +PI/2 = mirrored tip-right).
            ctx.rotate((pr.vx < 0 ? -Math.PI / 2 : Math.PI / 2));
            ctx.drawImage(im0, -12, -4, 24, 8);
            ctx.restore();
            drawn = true;
          }
        }
      }
      // S15 DG-1 (A8 R1): LINE trail AFTER sprite (was BEFORE). Native
      // submission order is GT4 first then LINE at equal priority z+2
      // (pl_subweapons.c:481,491-493), GPU draws LINE over the quad. The
      // LINE at y-1 crosses quad row 3 (opaque); drawing it before the
      // sprite left a 4px notch (x-12..x-8) + thru-blade gap. Now the
      // record (pr.linePrim, byte-identical per A8 §1.2) is drawn over.
      // S15 DG-2 (A8 R3 + A8c tip-bake symmetry): draw X from float pr.x
      // (sprite draws at px=pr.x-cameraX), not floor(pr.x), so line and
      // blade agree up to 1px (3 device px). Draw-only: add the fractional
      // part pr.x-floor(pr.x) to the recorded endpoints; daggerPrims/
      // updateDagger/sim untouched. Facing-flip symmetric.
      if ((pr.weaponId === PL_W_DAGGER || pr.weaponId === 21 || pr.entityId === ENT_DAGGER) && pr.linePrim && !pr.linePrim.hidden && pr.step === 1) {
        const lp = pr.linePrim;
        const fracX = pr.x - Math.floor(pr.x);
        ctx.save();
        ctx.strokeStyle = `rgb(${lp.rgb[0]},${lp.rgb[1]},${lp.rgb[2]})`; // 127,63,0
        ctx.lineWidth = 1; // 1 world px; draw() already scales by CAMERA_ZOOM
        ctx.beginPath();
        ctx.moveTo(lp.x0 + fracX - cameraX, lp.y0);
        ctx.lineTo(lp.x1 + fracX - cameraX, lp.y1);
        ctx.stroke();
        ctx.restore();
      }
      if (!drawn && spec) {
        // N2 SOLVED (V11 PATCH P1): wire the GT4 raster over pr.quads[0..4]
        // instead of the rigid 22x42 angleBase billboard. Main quad uses
        // the red/purple bake by q.clut; trail quads 1-4 use the same
        // texture multiply-tinted by q.rgb (D_80155E70 via axeTrail).
        // Behind the existing spawn gate (:5053-5055); honour q.hidden
        // per quad; hard-edge at 3x. Billboard below is fallback-only
        // (absent quads) and untouched for non-axe weapons.
        if ((pr.entityId === ENT_AXE || pr.entityId === ENT_CRASH_AXE)
            && pr.quads && pr.quads.length) {
          ctx.save();
          try { ctx.imageSmoothingEnabled = false; } catch (e) { void e; }
          let axeOk = false;
          // S14 AXE-THROW: publish the four D_80155E70 ghosts BEFORE the head
          // (native trail sits behind the axe; same order as the fallback
          // raster below). Each trail quad keeps its frozen head-pose corners
          // and is tinted by the shared ghost rasterizer.
          for (let qi = 1; qi < pr.quads.length && qi < 5; qi++) {
            const q = pr.quads[qi];
            if (!q || q.hidden) continue;
            const qclut = q.clut || ((((world.tick || 0) >> 1) & 1) + 0x1AB);
            const qfile = (qclut === 0x1AC && spec.filePurple) ? spec.filePurple : spec.file;
            const baseIm = projImgs[qfile];
            const tinted = axeTintedQuadImage(baseIm, q.rgb);
            if (tinted && drawAxeQuadImage(ctx, tinted, q, cameraX, cameraY)) axeOk = true;
          }
          const q0 = pr.quads[0];
          if (q0 && !q0.hidden) {
            const qclut = q0.clut || ((((world.tick || 0) >> 1) & 1) + 0x1AB);
            const qfile = (qclut === 0x1AC && spec.filePurple) ? spec.filePurple : spec.file;
            const headIm = axeOpaqueHeadImage(projImgs[qfile]);
            if (drawAxeQuadImage(ctx, headIm, q0, cameraX, cameraY)) axeOk = true;
          }
          ctx.restore();
          if (axeOk) drawn = true;
        }
        if (!drawn) {
        let file = spec.file;
        if (spec.filePurple) {
          const clut = (pr.quads && pr.quads[0] && pr.quads[0].clut) || (((world.tick >> 1) & 1) + 0x1AB);
          file = (clut === 0x1AC && spec.filePurple) ? spec.filePurple : spec.file;
        }
        if (spec.files && spec.files.length) {
          const step = spec.cycle || 3;
          const idx = Math.floor(((pr.life || pr.timer || 0) / step)) % spec.files.length;
          file = spec.files[(idx + spec.files.length) % spec.files.length];
        }
        // N4-cross CV2 (root flicker): ((tick>>1)&1) ? 0x1B0 bright (spec.file) : 0x1B1 dim (spec.fileDim). Root only; E06/E04/E05 stay solid 0x1B0. Applies in step7 too (:348-352). Dim is dim-blue, never a white tint.
        if (spec.fileDim) file = crossRootFile(spec, world.tick);
        // N4-cross CV3 (E04 GT4): uv_anim row by factory age, size 12 (b0<3) / 8 (b0>=3). Overrides generic files cycle above (life/timer counts down, wrong phase/order).
        let dwOverride = 0, dhOverride = 0;
        if (pr.placeholderKind === 4 || pr.weaponId === 104) {
          const spark = crossSparkFile(pr, world.tick);
          file = spark.file;
          dwOverride = spark.size; dhOverride = spark.size;
        }
        // C2 SOLVED P1: axe GT4 trail raster (PATCH quads[1..4]). Helpers
        // axeTintedQuadImage/drawAxeQuadImage were definition-only; draw
        // ghosts BEFORE the head so they sit behind. Step-3-only for crash
        // is encoded in hidden (axeTrail :2941); explicit step guard kept.
        // Check hidden only, never drawMode&0x08 (0x13D always has HIDE).
        // file:// safe: canvas tint + existing projImgs, no fetch.
        if ((pr.entityId === ENT_AXE || pr.entityId === ENT_CRASH_AXE) && pr.quads && pr.quads.length > 1) {
          const axeTrailBase = projImgs[file];
          if (axeTrailBase && axeTrailBase.complete && axeTrailBase.naturalWidth) {
            for (let qi = 1; qi <= 4; qi++) {
              const q = pr.quads[qi];
              if (!q || q.hidden) continue;
              if (pr.entityId === ENT_CRASH_AXE && pr.step !== 3) continue;
              const tinted = axeTintedQuadImage(axeTrailBase, q.rgb);
              drawAxeQuadImage(ctx, tinted || axeTrailBase, q, cameraX, cameraY);
            }
          }
        }
        // N4-cross SOLVED: E05 (wid 105) gets NO override on purpose — TILE_ALT 1x1 ember (D_80154D60 variant 6) stays zero-pixel (gate below); follow-up needs shared BP_EMBERS tile, not the 12/8 spark size.
        // N5 Bible solved: constant-alpha darkening, 7-step bake by trailAlpha (unk7E).
        if (pr.placeholderKind === 54 || pr.entityId === ENT_BIBLE_TRAIL) file = biblePageFileForTrail(pr);
        let im = projImgs[file];
        // N5 fallback (bake 404/not loaded): draw base bake at globalAlpha=1 (still constant-alpha, no double-fade).
        if ((pr.placeholderKind === 54 || pr.entityId === ENT_BIBLE_TRAIL) && (!im || !im.complete || !im.naturalWidth)) {
          file = spec.file;
          im = projImgs[file];
        }
        if (im && im.complete && im.naturalWidth) {
          ctx.save();
          ctx.translate(px, py);
          if (spec.rotate === "angleBase") {
            const spin = (pr.weaponId === 20 && pr.spin !== undefined) ? pr.spin : (pr.angle || 0);
            const base = pr.axeFacingLeft ? 0x560 : 0x2A0;
            const rad = (((spin || 0) + base) % 0x1000) * Math.PI * 2 / 0x1000;
            ctx.rotate(rad);
          } else if (spec.rotate === "angle") {
            const rad = ((pr.angle || 0) % 0x1000) * Math.PI * 2 / 0x1000;
            ctx.rotate(rad);
          }
          const dw = (dwOverride || spec.w || im.naturalWidth);
          const dh = (dhOverride || spec.h || im.naturalHeight);
          if (pr.placeholderKind === 54 || pr.entityId === ENT_BIBLE_TRAIL) {
            // N5: constant-alpha (baked a=127, RGB darkened by bake); DO NOT multiply globalAlpha by trailAlpha/0x80 (double-fade).
            ctx.globalAlpha = 1;
          }
          if (pr.entityId === ENT_BIBLE_CRASH) {
            // S15 BB-1 (A7 F1, 319C4.c:523-544): step 4 CLUT 0x19F + TRANSP.
            // Native: drawMode 0x35, GT4 tpage 0x1E+0x20=0x3E (4DA70.c:477-479);
            // E1 bits 5-6 = ABR=1 -> B+F additive, ABE=1; COLORS modulates
            // texel by unk84/128 (319C4.c:610-612), alpha 1.0. Steps 2-3 are
            // opaque (no COLORS/TRANSP, hidden gate above for step>=5).
            // Canvas emulation: pre-darken the 0x19F bake via the shared tint
            // cache (rr/128 factor via ghostTintCanvas), additive at alpha 1.0.
            // step>=4 selects spec.file19F (0x19F grayscale ramp, 16x24);
            // steps 2-3 stay on spec.file (0x17F book art) opaque, source-over.
            if (pr.step >= 4) {
              const unk84 = (pr.bcUnk84 !== undefined ? pr.bcUnk84 : 0x40);
              const im19 = (spec.file19F && projImgs[spec.file19F]) || im;
              const wb = ghostTintCanvas(im19, unk84, unk84, unk84, dw, dh, "bibleBook19f");
              ctx.globalCompositeOperation = "lighter";
              if (wb) {
                // tint bake already carries texel*(unk84/128); ABR=1 B+F, alpha 1.0
                ctx.globalAlpha = 1;
                ctx.drawImage(wb, -dw / 2, -dh / 2, dw, dh);
              } else {
                // exact modulation fallback: alpha multiplies the texel under lighter
                ctx.globalAlpha = Math.max(0, Math.min(1, unk84 / 128));
                ctx.drawImage(im19, -dw / 2, -dh / 2, dw, dh);
              }
            } else {
              ctx.globalAlpha = 1;
              ctx.drawImage(im, -dw / 2, -dh / 2, dw, dh);
            }
            ctx.restore();
            drawn = true;
          } else {
            ctx.drawImage(im, -dw / 2, -dh / 2, dw, dh);
            ctx.restore();
            drawn = true;
          }
        }
        }
      } else if (!drawn && spec === null) {
        // UNKNOWN_NO_TEXTURE: source prim is solid/line, no UV.
        // Rebound/Agunea/hydro/bible-beam are line prims; vibhuti tiles
        // are solid 2x2/3x3 tiles. Draw that shape instead of a texture.
        ctx.save();
        ctx.translate(px, py);
        if (pr.weaponId === PL_W_VIBHUTI || pr.weaponId === 27) {
          ctx.fillStyle = "rgba(255,255,255,0.95)";
          ctx.fillRect(-2, -2, 4, 4);
        } else if (pr.weaponId === 16) {
          ctx.strokeStyle = "#bfefff";
          ctx.lineWidth = 1;
          ctx.beginPath(); ctx.moveTo(0, -10); ctx.lineTo(0, 10); ctx.stroke();
        } else if (pr.weaponId === PL_W_AGUNEA || pr.weaponId === 28) {
          // Agunea primitives are composited in drawAgunea().
        } else if (
          // N7 §4.3: gate the #c0c0c0 width-2 bar off rebound. The stone
          // (wid 7) is prim-only (PROJECTILE_SPRITES[7]=null); its bounce
          // particles (BP42 eid5 / wid105, placeholderKind 5) also have no
          // native prim texture, so the generic stroke duplicates the LINE
          // with a detached grey bar (fx-every-N7 bar192 145px f21 -> 300px
          // at f37). Skip the stroke; LINE_G2 remains the single record.
          pr.entityId === ENT_REBOUND || pr.weaponId === PL_W_REBNDSTONE ||
          pr.entityId === 5 || pr.placeholderKind === 5 || pr.weaponId === 105
        ) {
          // single stone record only; no #c0c0c0 placeholder stroke.
        } else {
          const vx = pr.vx || 0, vy = pr.vy || 0;
          const len = 16;
          const m = Math.hypot(vx, vy) || 1;
          ctx.strokeStyle = "#c0c0c0";
          ctx.lineWidth = 2;
          ctx.beginPath();
          ctx.moveTo(-vx / m * len / 2, -vy / m * len / 2);
          ctx.lineTo(vx / m * len / 2, vy / m * len / 2);
          ctx.stroke();
        }
        ctx.restore();
        drawn = true;
      }
      if (!drawn) {
        ctx.fillStyle = pr.weaponId >= 12 ? "#ff4dff" : "#ffb347";
        ctx.fillRect(px - pr.box.halfW, py - pr.box.halfH, pr.box.halfW * 2 || 2, pr.box.halfH * 2 || 2);
      }
      if (showBoxes && pr.hitboxState !== 0) {
        if (pr.hitboxState & 0x80) {
          // Full-screen attack class: native screen gate rect (collision.h:266).
          const hr = hydroScreenRect(world);
          ctx.strokeStyle = "#ff00ff";
          ctx.lineWidth = 1;
          ctx.strokeRect(hr.x0 - cameraX, hr.y0, hr.x1 - hr.x0, hr.y1 - hr.y0);
        } else if (pr.box.halfW > 0 && pr.box.halfH > 0) {
          ctx.strokeStyle = "#00ffff";
          ctx.lineWidth = 1;
          ctx.strokeRect(pr.box.cx - cameraX - pr.box.halfW, pr.box.cy - pr.box.halfH, pr.box.halfW * 2, pr.box.halfH * 2);
        }
      }
    }
    // N3 E008/E035 prims are BEHIND the player. Native PLAYER zPriority is
    // 0x94 while every live E008 entity/prim is 0x96 (TSV walk-left-every.tsv
    // slot 33..47); the native f084 body pixels stay exact PAL_RICHTER entries
    // under the E008 quads, so the player composites last. Raster the holy
    // prims into the world BEFORE drawPlayerLayer, and apply the native ABR
    // profile inside drawHolyWaterPrims (E008 ABR 3, E035 TRANSP ABR 1).
    ctx.save(); ctx.setTransform(1, 0, 0, 1, 0, 0);
    try { drawHolyWaterPrims(ctx, world, cameraX, aguneaVram, W, H, cameraY); } catch (e) { try { console.warn("[prototype] drawHolyWaterPrims failed:", e); } catch (e2) { void e2; } }
    ctx.restore();
    // Player body (native zPriority PLAYER). Rope = PLAYER+4 and arm =
    // PLAYER+2 (pl_whip.c:209 / :508), so both draw over the body.
    // Track4 native player layer: field sceneC at 1x (no player) -> fb5 ->
    // drawPlayerLayer (afterimage 146 -> body -> E31 150) -> presentScene5.
    // Background + projectiles above already drawn into main canvas without the player.
    const p = world.player;
    const pose = poseOf(p);
    const img = imgs.get(pose);
    const px = p.x - cameraX;
    const py = p.y;
    var __nativePlayerDrawn = false;
    if (typeof document !== "undefined" && document.createElement && typeof globalThis !== "undefined" && globalThis.PSXData && globalThis.PSXRaster && globalThis.PlayerDraw && globalThis.Scene5 && typeof __PACK !== "undefined" && __PACK && __PACK.playerSprites && __PACK.effectPages) {
      try {
        if (!draw._playerPages) {
          draw._playerPages = globalThis.PSXData.decodePlayerSprites(__PACK.playerSprites);
          try { globalThis.PSXData.assertPalettes(__PACK.effectPages); } catch (__e2) { void __e2; }
        }
        if (!draw._scene5) draw._scene5 = globalThis.Scene5.beginScene5(256, 240);
        var __scene = draw._scene5;
        if (__scene.ctx) {
          __scene.canvas.width = 256; __scene.canvas.height = 240;
          __scene.ctx.drawImage(canvas, 0, 0, W, H, 0, 0, 256, 240);
          var __pix = globalThis.Scene5.readScene5(__scene.ctx, 256, 240);
          var __fb = globalThis.Scene5.fbFromScene5(__pix, 256, 240);
          globalThis.PlayerDraw.drawPlayerLayer(__fb, world, draw._playerPages, cameraX, cameraY, __PACK.effectPages);
          // Native z order: body < embers (PLAYER+4) < rope (PLAYER+4) <
          // BP_20 flames (PLAYER+4, later entity slots -> drawn after rope).
          drawWhipEmbersFB(__fb, world, cameraX, cameraY);
          draw._whipRopeInFB = drawWhipFB(__fb, world, cameraX, cameraY, __PACK.effectPages, whipImg30, whipImg31);
          drawWhipFireFB(__fb, world, cameraX, cameraY);
          ctx.save();
          try { ctx.setTransform(1, 0, 0, 1, 0, 0); } catch (__e3) { void __e3; }
          globalThis.Scene5.presentScene5(__fb, ctx, CAMERA_ZOOM);
          ctx.restore();
          __nativePlayerDrawn = true;
        }
      } catch (__e4) { void __e4; }
    }
    if (!__nativePlayerDrawn) {
      // Headless fallback (Node VM frame() ticks without PSX scripts): body PNG only, no E31 flash.
      // Browser always takes the native fb5 path above; subtractive E31 is removed.
      if (img && img.complete && img.naturalWidth) {
        ctx.save();
        ctx.translate(px, py);
        ctx.scale(p.facing < 0 ? -1 : 1, 1);
        ctx.drawImage(img, -POSE_ORIGIN.x * SPRITE_SCALE, -POSE_ORIGIN.y * SPRITE_SCALE, 80 * SPRITE_SCALE, 80 * SPRITE_SCALE);
        ctx.restore();
      }
    }
    // Brandish arm (z = PLAYER+2) over the body.
    drawBrandishArm();
    // E31 flash is drawn inside drawPlayerLayer via the 5-bit fb5 (4bpp + CLUT 0x15F + ABR-1);
    // the old PNG-tint subtractive path and its getImageData fallbacks are removed.
    // Whip rope (z = PLAYER+4) front of the arm (pl_whip.c:209).
    drawWhip();
    for (const pr of world.projectiles || []) {
      if (pr.entityId !== ENT_BIBLE || !pr.bibleZFront) continue;
      const bpx = pr.x - cameraX, bpy = pr.y;
      const bim = projImgs[__ASSET.file("assets/subweapon_sprites/proj_bible.png").split("/").pop()];
      if (bim && bim.complete && bim.naturalWidth) ctx.drawImage(bim, bpx - 8, bpy - 12, 16, 24);
      else { ctx.fillStyle = "#ffb347"; ctx.fillRect(bpx - pr.box.halfW, bpy - pr.box.halfH, pr.box.halfW * 2 || 2, pr.box.halfH * 2 || 2); }
      if (showBoxes && pr.box.halfW > 0 && pr.box.halfH > 0) {
        ctx.strokeStyle = "#00ffff"; ctx.lineWidth = 1;
        ctx.strokeRect(pr.box.cx - cameraX - pr.box.halfW, pr.box.cy - pr.box.halfH, pr.box.halfW * 2, pr.box.halfH * 2);
      }
    }
    // Never let Agunea details hide the HUD below: a readback failure
    // (file:// taint) is already handled inside drawAgunea, and this
    // guard covers any residual throw so state/pad text always draws.
    // Agunea raster reads/writes raw bitmap pixels (putImageData ignores
    // the transform; the offscreen blit is drawn in identity space), so it
    // stays in its own save/identity block. All mapping inside the raster
    // goes through worldToScreen() — the same function the world transform
    // applies — so the crash can never re-drift from the fingertip.
    ctx.save(); ctx.setTransform(1, 0, 0, 1, 0, 0);
    try { drawAgunea(ctx, world, cameraX, aguneaVram, W, H, cameraY); } catch (e) { try { console.warn("[prototype] drawAgunea failed:", e); } catch (e2) { void e2; } }
    ctx.restore();
    applyCameraTransform(ctx, cameraY);
    // C3 Hydro BLUE_TINT overlay (solved): multiply full world canvas by
    // HYDRO_BLUE_TINT_RGB at hydroFadeStrength (latched by params==1 setFade).
    // In screen space so the whole bitmap is covered despite the 3x camera
    // transform; tints world+Agunea only (H boxes/HUD below stay untinted).
    // At full: R/G crushed ~15/18, B held — native center (16.5,21.4,22.2) ->
    // (1.1,3.2,24.6) f80, (1.7,3.8,25.8) f100; f20 strength 0 = unchanged.
    var hydroLvl = hydroFadeLevelForWorld(world, world.tick);
    if (hydroLvl > 0) {
      var hydroScratch = draw._hydroTint || (draw._hydroTint = document.createElement("canvas"));
      ctx.save(); ctx.setTransform(1, 0, 0, 1, 0, 0);
      drawHydroBlueTint(ctx, W, H, hydroLvl, hydroScratch);
      ctx.restore(); applyCameraTransform(ctx, cameraY);
    }
    // C4 Grand Cross unlock fade hold (solved): one source-over white
    // overlay after hydro, keyed to E013 death (grandFadeStart), stepwise
    // 248->150 per fade_hold_f246-280.csv. No overlay before death.
    var grandA = grandCrossFadeAlpha(world, world.tick);
    if (grandA > 0) {
      ctx.save(); ctx.setTransform(1, 0, 0, 1, 0, 0);
      ctx.globalCompositeOperation = "source-over";
      ctx.globalAlpha = grandA;
      ctx.fillStyle = "#ffffff";
      ctx.fillRect(0, 0, W, H);
      ctx.restore(); applyCameraTransform(ctx, cameraY);
    }
    if (showBoxes) {
      // H debug: all live boxes (Session 4 fix).
      // Green = per-pose hurtbox (hurtboxOf). Magenta = source special
      // attack entity (attackBoxOf: slide-ground / slide-kick /
      // blade-dash / high-jump uppercut — the box applySpecialHit
      // tests vs the dummy). Pale yellow = physics bodyBoxOf fallback
      // when the source hurtbox is empty (hitbox 0 e.g. blade-dash) so H
      // never draws a void; it is NOT an attack box. Orange = whip
      // segment attack boxes (half-extent 3, seg 7 is 4, mirroring
      // whipSegmentHitbox). Red = dummy target.
      function strokeAabb(a, style) {
        ctx.strokeStyle = style;
        ctx.lineWidth = 2;
        ctx.strokeRect(a.x0 - cameraX, a.y0, a.x1 - a.x0, a.y1 - a.y0);
      }
      const hb = hurtboxOf(p);
      const ha = aabbOf(hb);
      const isEmptyHurt = (hb.halfW === 0 || hb.halfH === 0);
      // Body hurtbox (green); empty source boxes (e.g. blade-dash
      // hitbox 0) get the pale physics fallback so H never draws a void.
      if (isEmptyHurt) {
        strokeAabb(aabbOf(bodyBoxOf(p)), "#e6d5a8");
      } else {
        strokeAabb(ha, "#4dff6a");
      }
      // Special attack box (the box applySpecialHit tests vs the dummy).
      // Magenta, with its source offset/scale (e.g. +20/-26), distinct
      // from both the hurtbox and the physics fallback.
      const atk = attackBoxOf(p);
      if (atk) {
        strokeAabb(aabbOf(atk), "#ff4dff");
      }
      // Whip segment attack boxes (segs 0-7 only; 8-14 are midpoint
      // overlays, not separate hits). Half-extent hh => full size 2*hh.
      if (world.whip && world.whip.active) {
        ctx.strokeStyle = "#ffb347";
        ctx.lineWidth = 1;
        for (let i = 0; i < 8 && i < world.whip.segs.length; i++) {
          const s = world.whip.segs[i];
          const hh = whipSegmentHitbox(i);
          ctx.strokeRect(s.x - cameraX - hh, s.y - hh, hh * 2, hh * 2);
        }
      }
      // Dummy reference box (matches updateWhip/applySpecialHit box).
      if (!e.dead) {
        strokeAabb({ x0: e.cx - e.halfW, y0: e.bottom - e.halfH * 2, x1: e.cx + e.halfW, y1: e.bottom }, "#ff6b6b");
      }
      ctx.fillStyle = "#4dff6a";
      ctx.font = "9px monospace";
      const hbLabel = isEmptyHurt ? `hb ${hitboxOf(p)} (empty->physics)` : `hb ${hitboxOf(p)}`;
      const atkLabel = atk ? ` atk:${atk.kind} ${atk.halfW}x${atk.halfH} cx=${Math.round(atk.cx - p.x)} cy=${Math.round(atk.cy - p.y)}` : "";
      ctx.fillText(`${ANIMS[p.animKey].symbol} pose ${pose} ${hbLabel}${atkLabel}`, 8, 16);
      ctx.fillText("H: green=hurtbox magenta=attack pale=physics orange=whip-seg red=dummy", 8, 28);
    }
    ctx.restore(); // end camera zoom; HUD stays 1x screen space
    // SotN Richter HUD overlay (hud-demo only; art is the byte-identical
    // extraction). Drawn in 256x240 units, then scaled by the bitmap zoom.
    if (typeof globalThis.__RICHTER_HUD__ === "function") {
      ctx.save();
      ctx.setTransform(1, 0, 0, 1, 0, 0);
      ctx.globalAlpha = 1;
      ctx.globalCompositeOperation = "source-over";
      ctx.scale(CAMERA_ZOOM, CAMERA_ZOOM);
      try { ctx.imageSmoothingEnabled = false; } catch (e) { void e; }
      globalThis.__RICHTER_HUD__(ctx, p, world);
      ctx.restore();
    }
    // HUD. When the H legend is on (y=16/28), the state/pad/serve block
    // starts below it so the lines do not overlap.
    const hudTop = typeof globalThis.__RICHTER_HUD__ === "function" ? 365 : (showBoxes ? 48 : 32);
    ctx.fillStyle = "#fff";
    ctx.font = "9px monospace";
    ctx.fillText(`state=${p.state} anim=${ANIMS[p.animKey].symbol} pose=${pose} vx=${p.vx.toFixed(2)} vy=${p.vy.toFixed(2)} facing=${p.facing}`, 8, hudTop);
    ctx.fillText(`←/→ walk (double-tap = run)  ↓ crouch  ↓+X slide  X jump  Z whip  ↑+Z sub  T crash  V high-jump  B dash  ↑ press-up  H boxes  R reset  P pause`, 8, H - 10);
    ctx.fillText(`specials: hj D>U+X (V), bd U>D>F+Z (B), sk X@slide, bf X2@jump (buffer: diag panel)`, 8, H - 24);
    ctx.fillText(`hearts=${p.hearts} sub=${SUBWEAPON_NAMES[p.subWeapon] || "none"} unk46=${p.unk46} freeze=${world.freezeTimer}`, 8, hudTop + 80);
    ctx.fillText(`pad:${padStatus}`, 8, hudTop + 16);
    ctx.fillText(`sfx:${sfxSingleton ? (sfxSingleton.isMuted() ? "MUTED" : "ON") : "off"} (M mute)`, 8, hudTop + 96);
    // Build identity (S14 AXE-THROW): stale-engine proof in every screenshot.
    ctx.fillText(`build=${(typeof globalThis !== "undefined" && globalThis.__SOTN_ENGINE_BUILD) || "?"}`, 8, hudTop + 112);
    // Damage-test status: one line, current type + row/palette. Hidden when
    // F2 removes the hazard, so the normal HUD has no extra line.
    const dmgLine = hurtboxStatusLine(world);
    if (dmgLine) {
      ctx.fillStyle = "#ffd27a";
      ctx.fillText(dmgLine, 8, hudTop + 128);
      ctx.fillStyle = "#fff";
    }
    // Serve/loading status (display only): distinguishes "poses 404'd"
    // from a logic failure. Green when all loaded, red with a hint else.
    const failedCount = poseFailed.size;
    let serveMsg;
    if (__RICHTER_PACK_ENABLED) {
      serveMsg = `US pack: ${__RICHTER_PACK.stats.bodyPoseCount} poses verified`;
    } else if (failedCount > 0) {
      serveMsg = `poses: ${poseLoaded}/${poseTotal} loaded, ${failedCount} FAILED - serve from package root or open file directly`;
    } else if (poseLoaded < poseTotal) {
      serveMsg = `poses: ${poseLoaded}/${poseTotal} loading...`;
    } else {
      serveMsg = `poses: ${poseTotal}/${poseTotal} loaded`;
    }
    ctx.fillStyle = __RICHTER_PACK_ENABLED ? "#4dff6a" : (failedCount > 0 ? "#ff6b6b" : (poseLoaded < poseTotal ? "#c9a86a" : "#4dff6a"));
    ctx.fillText(serveMsg, 8, hudTop + 32);
    if (whipFailed) {
      ctx.fillStyle = "#c9a86a";
      ctx.fillText("whip tiles missing (serve from package root)", 8, hudTop + 48);
    }
    ctx.fillStyle = "#fff";
    if (world.whip) {
      ctx.fillText(`whip segs=${world.whip.segs.length} life=${world.whip.life}`, 8, hudTop + 64);
    }
    // Live input diagnostics panel (top-right, redrawn every frame so it
    // stays current in the browser). Same text as the #diag DOM panel.
    const diag = diagLines({ focused: canvasFocused, keys, gamepad: diagPad, lastKeyEvent, buffer: comboBuffer, player: world.player });
    const panelW = 300, panelX = W - panelW - 8, panelY = 8;
    ctx.font = "9px monospace";
    ctx.fillStyle = "rgba(11,14,26,0.85)";
    ctx.fillRect(panelX, panelY, panelW, 13 * diag.length + 8);
    ctx.strokeStyle = canvasFocused ? "#8be9fd" : "#4a3a5a";
    ctx.lineWidth = 1;
    ctx.strokeRect(panelX, panelY, panelW, 13 * diag.length + 8);
    for (let i = 0; i < diag.length; i++) {
      ctx.fillStyle = i === 0 ? (canvasFocused ? "#4dff6a" : "#c9a86a") : "#fff";
      ctx.fillText(diag[i].slice(0, 48), panelX + 6, panelY + 13 * (i + 1));
    }
  }

  const _whipFireTileCache = new Map();
  function whipFireTile(img, phase) {
    // Native whip tiles are 4bpp page-6 texels read through CLUT 0x160.
    // The shipped bake is the palette-0x138 gray ramp (indices 10..15 ->
    // 0x21/4A/73/9C/C6/EF). Map gray -> 4bpp index -> the exact RGB5 colour
    // of the current 4-frame palette-rotation phase (5 phases).
    if (!img || !img.complete || !img.naturalWidth) return null;
    const key = (img.src || "") + "|" + phase;
    if (_whipFireTileCache.has(key)) return _whipFireTileCache.get(key);
    try {
      const c = document.createElement("canvas");
      c.width = img.naturalWidth; c.height = img.naturalHeight;
      const g = c.getContext("2d");
      g.imageSmoothingEnabled = false;
      g.drawImage(img, 0, 0);
      const id = g.getImageData(0, 0, c.width, c.height);
      const d = id.data;
      const pal = WHIP_FIRE_PHASES[phase % WHIP_FIRE_PHASES.length];
      for (let i = 0; i < d.length; i += 4) {
        if (!d[i + 3]) continue;
        const idx = WHIP_GRAY_TO_INDEX[d[i]];
        if (idx === undefined) continue;
        const rgb = pal[idx];
        d[i] = rgb[0]; d[i + 1] = rgb[1]; d[i + 2] = rgb[2]; d[i + 3] = 255;
      }
      g.putImageData(id, 0, 0);
      _whipFireTileCache.set(key, c);
      return c;
    } catch (e) {
      _whipFireTileCache.set(key, null);
      return null;
    }
  }
  function drawWhip() {
    const w = world.whip;
    if (!w || !w.active) return;
    // Native PRIM_LINE_G2 connector: r0/g0/b0=0x7F -> r1/g1/b1=0x1F,
    // DRAW_TPAGE2|TPAGE|COLORS|TRANSP (pl_whip.c:219-231). It is not part of
    // the flame CLUT swap; keep it neutral.
    ctx.strokeStyle = "rgba(216,216,216,0.55)";
    ctx.lineWidth = 2;
    ctx.beginPath();
    w.segs.slice(0, 8).forEach((s, i) => {
      const sx = (s.x - cameraX) * 1;
      const sy = s.y * 1;
      if (i === 0) ctx.moveTo(sx, sy);
      else ctx.lineTo(sx, sy);
    });
    ctx.stroke();
    // Native BP_WHIP spawns all 15 segments and every one renders its tile
    // (step0 :188-190 / :204-208: 0x1F for psp_s4 == 7, else 0x1E),
    // including the midpoint overlays 8-14 (pl_whip.c:415-421).
    const phase = (w.flame && typeof world.g_GameTimer === "number") ? whipFirePhase(world.g_GameTimer) : 0;
    if (!draw._whipRopeInFB) w.segs.forEach((s, i) => {
      const base = i === 7 ? whipImg31 : whipImg30;
      const img = w.flame ? (whipFireTile(base, phase) || base) : base;
      const sx = (s.x - cameraX) * 1, sy = s.y * 1;
      // Native 8x8 tile with source pivot (-3,-3) at 1x, matching the body scale.
      const sz = 8 * SPRITE_SCALE;
      if (img && img.complete && img.naturalWidth) {
        if (w.flame) {
          ctx.save();
          if (i !== 7) {
            // ENTITY_OPACITY vertex colour = opacity (texel*opacity/128) plus
            // ABR=1 additive (BLEND_TRANSP|BLEND_ADD). Canvas filter
            // brightness(o/128) + lighter is the same saturating per-channel
            // modulation/add.
            const o = (typeof s.opacity === "number") ? s.opacity : 0x80;
            ctx.filter = "brightness(" + (o / 128).toFixed(4) + ")";
            ctx.globalCompositeOperation = "lighter";
          }
          ctx.drawImage(img, sx - 3 * SPRITE_SCALE, sy - 3 * SPRITE_SCALE, sz, sz);
          ctx.restore();
        } else {
          ctx.drawImage(img, sx - 3 * SPRITE_SCALE, sy - 3 * SPRITE_SCALE, sz, sz);
        }
      } else {
        ctx.fillStyle = w.flame ? "#ff8a00" : "#ff00ff";
        ctx.fillRect(sx - 3, sy - 3, 6, 6);
      }
    });
  }

  // Brandish arm entity (slot 31 stand-in). Native z-order is body < arm
  // (PLAYER+2) < whip (PLAYER+4), so this is drawn after the player body.
  // pl_whip.c:501,527-528 copies PLAYER pos/facing every frame; each bank2
  // arm tile is drawn at its OWN pivot/size (ARM_DRAW_PIVOT, verified from
  // whip_frames.json) rather than one shared [0,-14]. No per-tick rotation:
  // the frame is only re-selected from the aim index.
  function drawBrandishArm() {
    const arm = world.arm;
    if (!arm || !arm.active || arm.animCurFrame == null) return;
    const p = world.player;
    const frame = arm.animCurFrame;
    const img = armImgs[frame];
    // [pivotDrawX, pivotDrawY, sizeDrawW, sizeDrawH]; fall back to pose 1.
    const geom = ARM_DRAW_PIVOT[frame] || ARM_DRAW_PIVOT[1];
    const pivotX = geom[0], pivotY = geom[1];
    const sizeW = geom[2], sizeH = geom[3];
    const px = arm.x - cameraX, py = arm.y;
    const facing = p && p.facing < 0 ? -1 : 1;
    ctx.save();
    // Native 4B758.c:377-401: right-facing draws at polyX = x + pivotX; left
    // (facingLeft) draws flipped over span [polyX-w+1, polyX+1] where
    // polyX = x - pivotX. The +1 matches canvas scale(-1,1) + translate(px+1).
    ctx.translate(px, py);
    ctx.scale(facing, 1);
    if (img && img.complete && img.naturalWidth) {
      if (ARM_TRIM_TOP_ROW[frame]) {
        // Draw rows 1..15 of the 16x16 bake (uvTop++ trim), 1:1 into
        // pivot_draw/size_draw rather than squashing all 16 rows.
        ctx.drawImage(img, 0, 1, sizeW, sizeH,
          pivotX * SPRITE_SCALE, pivotY * SPRITE_SCALE,
          sizeW * SPRITE_SCALE, sizeH * SPRITE_SCALE);
      } else {
        ctx.drawImage(img,
          pivotX * SPRITE_SCALE, pivotY * SPRITE_SCALE,
          sizeW * SPRITE_SCALE, sizeH * SPRITE_SCALE);
      }
    } else {
      // Loud magenta fallback (never white) when the arm bake is missing.
      ctx.fillStyle = "#ff00ff";
      ctx.fillRect(pivotX * SPRITE_SCALE, pivotY * SPRITE_SCALE,
        sizeW * SPRITE_SCALE, sizeH * SPRITE_SCALE);
    }
    ctx.restore();
  }

  requestAnimationFrame(frame);
}


// ---- Rebound/Vibhuti module (subweapon_ports/rebound-vibhuti/rebound_vibhuti.js, verbatim copy) ----
// Host adapter below routes it through the single live factory/RNG/
// collision/SFX path. Duplicate RNG/trig helpers are intentionally
// identical (see module INTEGRATION.md); the module copies are the
// effective ones and Agunea tests guard them.
"use strict";
/* ============================================================================
 * Richter Rebound Stone + Vibhuti (normal + Item Crash) — Session 5 ports
 *
 * Source-backed, self-contained state/primitive ports transcribed from
 * sotn-decomp (US PSX). No runtime dependencies: every host interaction is
 * injected through the `host` object so the file can be required in Node
 * (`const rv = require("./rebound_vibhuti.js")`) or copied function-by-
 * function into the prototype classic script (game.js). When copying,
 * the helpers that duplicate prototype definitions (createPsxRng, rcosF,
 * rsinF, ratan2F, s16) are intentionally identical in behaviour; keep one
 * copy. All other names carry the RV_ / rv prefix to avoid collisions.
 *
 * Conventions (see INTEGRATION.md):
 * - All positions/velocities are signed 16.16 FIX integers (C `s32` val).
 *   `hi(v)` is the signed high half (floor for negatives), `FIX(x)` is
 *   `(x * 65536) | 0`.
 * - Entities are plain objects; `ent.dead === true` replaces DestroyEntity
 *   (the host removes the entity after the update, in slot order).
 * - Primitives are plain objects in ALLOCATED LINK ORDER (prims[i] is the
 *   i-th node of the C linked list). Fields use the C struct names.
 * - Every `rand()` in the C goes through `host.rng.next()` (one shared
 *   PSX BIOS stream, in entity order). The module never draws from any
 *   private stream.
 *
 * Source anchors:
 * - Rebound Stone E42:    src/ric/2F8E8.c:9-298 (RicEntitySubwpnReboundStone)
 * - Bounce helpers:       src/rebound_stone.h:7-23
 * - Vibhuti E43:          src/ric/2F8E8.c:301-439 (RicEntitySubwpnThrownVibhuti)
 * - Crash Rebound E48:    src/ric/319C4.c:286-323 (RicEntityCrashReboundStone)
 * - Crash shots E49:      src/ric/319C4.c:11-179 (func_8016D9C4, BP57)
 * - Crash explosion E50:  src/ric/319C4.c:182-284
 * - Crash particles E61:  src/ric/2F8E8.c:943-960
 * - Crash Vibhuti E46:    src/ric/2F8E8.c:845-941 (RicEntityCrashVibhuti)
 * - Crash cloud E47:      src/ric/2F8E8.c:796-838 (RicEntityVibhutiCrashCloud)
 * - Factory/params:       src/ric/pl_blueprints.c:92-107, 540-717
 * - Activation/gates:     src/ric/pl_setstep.c:192-246, 322-429
 * - Disc tables:          session5/subweapons.json, blueprints.json
 * - ratan table:          src/main/psxsdk/libgte/ratan.c:4-139
 *
 * Remaining approximations are marked PLACEHOLDER in INTEGRATION.md.
 * This file intentionally contains no PLACEHOLDER behaviour except the
 * documented host defaults (subweapon-param scaling, prim allocation).
 * ========================================================================== */

// ---------------------------------------------------------------- constants
var RV_FIX_HALF = 32768;            // FIX(0.5)
var RV_FIX_12_128 = 6144;           // FIX(12.0/128), vibhuti shard gravity
var RV_FIX_4 = 262144;              // FIX(4), vibhuti shard vy cap
var RV_FIX_QUARTER = 16384;         // FIX(0.25), crash-vibhuti prim gravity
var RV_FIX_128 = 8388608;           // FIX(128.0), E49 steer target X / explosion pos

// Entity IDs (ric_shared.h via pl_blueprints.c entity_functions order).
var RV_E_REBOUND_STONE = 42;        // BP50, subweapon 7
var RV_E_VIBHUTI = 43;              // BP49, subweapon 8
var RV_E_CRASH_VIBHUTI = 46;        // BP54, crash 24
var RV_E_CRASH_VIBHUTI_CLOUD = 47;  // BP55
var RV_E_CRASH_REBOUND = 48;        // BP56, crash 25
var RV_E_CRASH_REBOUND_SHOT = 49;   // BP57
var RV_E_CRASH_REBOUND_EXPLOSION = 50; // BP58
var RV_E_CRASH_REBOUND_PARTICLES = 61; // BP69

// Blueprint IDs (blueprints.json, disc 0x18A6C).
var RV_BP_REBOUND_STONE = 50;
var RV_BP_VIBHUTI = 49;
var RV_BP_CRASH_VIBHUTI = 54;
var RV_BP_VIBHUTI_CRASH_CLOUD = 55;
var RV_BP_CRASH_REBOUND = 56;
var RV_BP_CRASH_REBOUND_SHOT = 57;
var RV_BP_CRASH_REBOUND_EXPLOSION = 58;
var RV_BP_CRASH_REBOUND_PARTICLES = 69;
var RV_BP_BLOOD_BP42 = 42;          // rebound-bounce particles (FACTORY(...,2))
var RV_BP_EMBERS = 4;               // crash-rebound controller (FACTORY(...,1))

// Subweapon IDs (subweapons.json, disc 0x18688).
var RV_PLW_REBNDSTONE = 7;
var RV_PLW_VIBHUTI = 8;
var RV_PLW_CRASH_VIBHUTI = 24;
var RV_PLW_CRASH_REBOUND = 25;
var RV_PLW_CRASH_REBOUND_EXPLOSION = 29;

// SFX IDs (include/sfx.h).
var RV_SFX_WEAPON_SWISH_C = 0x60C;      // 1548: normal rebound + vibhuti step0
var RV_SFX_UI_SUBWEAPON_TINK = 0x6A4;   // 1700: rebound bounce (block_93)
var RV_SFX_RIC_RSTONE_TINK = 0x623;     // 1571: crash shots E49 step0
var RV_SFX_TELEPORT_BANG_B = 0x636;     // 1590: crash explosion E50 step0
var RV_SFX_NOISE_SWEEP_DOWN_A = 0x672;  // 1650: crash vibhuti every 8 frames

// Collider effect bits (include/game.h:1430-1457).
var RV_EFFECT_SOLID = 1 << 0;
var RV_EFFECT_SIDE = 1 << 1;
var RV_EFFECT_BLOCK = RV_EFFECT_SOLID | RV_EFFECT_SIDE;
var RV_EFFECT_UNK_0800 = 1 << 11;
var RV_EFFECT_UNK_1000 = 1 << 12;
var RV_EFFECT_UNK_2000 = 1 << 13;
var RV_EFFECT_UNK_4000 = 1 << 14;
var RV_EFFECT_UNK_8000 = 1 << 15;

// Draw-mode bits (include/game.h:77-93).
var RV_DRAW_TRANSP = 0x01;
var RV_DRAW_UNK02 = 0x02;
var RV_DRAW_COLORS = 0x04;
var RV_DRAW_HIDE = 0x08;
var RV_DRAW_TPAGE = 0x10;
var RV_DRAW_TPAGE2 = 0x20;
var RV_DRAW_DITHERING = 0x400;

// Primitive types (include/primitive.h:35-47).
var RV_PRIM_TILE = 1;
var RV_PRIM_LINE_G2 = 2;
var RV_PRIM_G4 = 3;
var RV_PRIM_GT4 = 4;
var RV_PRIM_TILE_ALT = RV_PRIM_TILE | 0x10; // 17

// Entity flags (include/game.h:355-381).
var RV_FLAG_UNK_100000 = 0x100000;      // run UpdateAnim after update
var RV_FLAG_UNK_20000 = 0x20000;
var RV_FLAG_HAS_PRIMS = 0x800000;
var RV_FLAG_KEEP_ALIVE_OFFCAMERA = 0x04000000;
var RV_FLAG_POS_CAMERA_LOCKED = 0x08000000;

// Subweapon params (session5/subweapons.json; crash link = crashId field).
// [attack, attackElement, hitboxState, nFramesInvincibility, stunFrames,
//  hitEffect, entityRoomIndex]
var RV_SUBWEAPON_PARAMS = {
  7:  [40, 4128, 2, 32, 4, 1, 0], // PL_W_REBNDSTONE
  8:  [20, 4096, 2, 10, 4, 1, 0], // PL_W_VIBHUTI
  24: [20, 4128, 2, 32, 4, 1, 0], // PL_W_CRASH_VIBHUTI
  25: [20, 32,   2, 32, 4, 1, 0], // PL_W_CRASH_REBOUND_STONE
  29: [10, 32,   2, 32, 4, 1, 0], // PL_W_CRASH_REBOUND_EXPLOSION
};

// ---------------------------------------------------------------- fixed point
function rvS16(x) { return (x << 16) >> 16; }
function rvU8(x) { return x & 0xFF; }
function rvHi(v) { return v >> 16; } // FIX_TO_I: arithmetic shift (floor)
function rvFix(x) { return (x * 65536) | 0; }
// C `pos.i.hi = newHi` preserves the low (fraction) half.
function rvSetHi(v, newHi) { return ((newHi << 16) | (v & 0xFFFF)) | 0; }

// ------------------------------------------------------------- PSX helpers
// US BIOS rand: state = 0x41C64E6D*state + 0x3039 (mod 2^32),
// output = (state >>> 16) & 0x7FFF. Seed 1 -> 16838, 5758, 10113, ...
// (SUBWEAPONS_METHODOLOGY.md section 3; identical to prototype createPsxRng.)
function createPsxRng(seed) {
  return {
    state: (seed === undefined ? 1 : seed) >>> 0,
    seed: function (value) { this.state = value >>> 0; },
    next: function () {
      this.state = (Math.imul(this.state, 0x41C64E6D) + 0x3039) >>> 0;
      return (this.state >>> 16) & 0x7FFF;
    },
  };
}
function rcosF(a) { a &= 0xFFF; return Math.round(Math.cos(a * Math.PI * 2 / 0x1000) * 0x1000); }
function rsinF(a) { a &= 0xFFF; return Math.round(Math.sin(a * Math.PI * 2 / 0x1000) * 0x1000); }

// libgte ratan_tbl (ratan.c:4-98), stored as 0/1 diff bits (1024 diffs,
// 128 bytes, low bit first per byte) and expanded once at load.
var RV_RATAN_DIFF_HEX =
  "6b5bdbdad6b6b6b6b5adad6d6d6d6b6b6b6b6b6b6b6d6dadadb5b6d65a6b6badb55a6badd55aabb55aad56abd56ad56ad5aa55ad6a55ab6a55d5aaaa56555555d5aaaaaa2a55555555a5aa2a5595aa5255aa54a54a954aa54aa5522a95522aa5944a2925a5949252524a4a4a4a52929294242549529224499224499224499244";
var RV_RATAN_TBL = (function () {
  var t = [0];
  for (var i = 0; i < 1024; i++) {
    var byte = parseInt(RV_RATAN_DIFF_HEX.substr((i >> 3) * 2, 2), 16);
    t.push(t[i] + ((byte >> (i & 7)) & 1));
  }
  return t;
})();
// libgte ratan2(y, x) in 0x1000 units (ratan.c:100-139). Inputs here are
// FIX integers; only their ratio/sign matter, so the index uses double
// math (the C `<< 10` would overflow for FIX-scale inputs).
// NOTE: the decomp signature names the params (dx, dy) and computes
// atan2(first, second); the E49 call ratan2(preciseY, 128-preciseX)
// therefore aims at (128, 0) as verified against the native trajectory.
function ratan2F(y, x) {
  var flag0 = x < 0, flag1 = y < 0; // decomp: flag0 = (dy<0), flag1 = (dx<0)
  var dx = flag1 ? -y : y, dy = flag0 ? -x : x;
  if (dx === 0 && dy === 0) return 0;
  var ret, lookup;
  if (dx < dy) {
    lookup = Math.trunc(dx * 1024 / dy);
    ret = RV_RATAN_TBL[lookup];
  } else {
    lookup = Math.trunc(dy * 1024 / dx);
    ret = 0x400 - RV_RATAN_TBL[lookup];
  }
  if (flag0) ret = 0x800 - ret;
  if (flag1) ret = -ret;
  return ret;
}

// --------------------------------------------------------------- host utils
// pl_blueprints.c:92-107 RicSetSubweaponParams. Default table values come
// from subweapons.json; func_800FD664 attack scaling and func_8015F9F0
// enemyId assignment are host responsibilities (see INTEGRATION.md).
function rvSetSubweaponParams(self, subweaponId, host) {
  if (host && host.applySubweaponParams) { host.applySubweaponParams(self, subweaponId); return; }
  var row = RV_SUBWEAPON_PARAMS[subweaponId];
  if (!row) return;
  self.attack = row[0];
  self.attackElement = row[1];
  self.hitboxState = row[2];
  self.nFramesInvincibility = row[3];
  self.stunFrames = row[4];
  self.hitEffect = row[5];
  self.entityRoomIndex = row[6];
}

// AllocPrimitives(type, n): host may inject a pool; null means -1 (the C
// destroys the entity on allocation failure).
function rvAllocPrims(self, host, type, count) {
  if (host && host.allocPrims) {
    var got = host.allocPrims(type, count);
    if (!got) return null;
    return got;
  }
  var out = [];
  for (var i = 0; i < count; i++) out.push(rvMakePrim(type));
  return out;
}
function rvMakePrim(type) {
  return {
    type: type,
    r0: 0, g0: 0, b0: 0, r1: 0, g1: 0, b1: 0, r2: 0, g2: 0, b2: 0, r3: 0, g3: 0, b3: 0,
    x0: 0, y0: 0, x1: 0, y1: 0, x2: 0, y2: 0, x3: 0, y3: 0,
    u0: 0, v0: 0, u1: 0, v1: 0, u2: 0, v2: 0, u3: 0, v3: 0,
    tpage: 0, clut: 0, drawMode: 0, priority: 0,
    timer: 0, delay: 0, angle: 0,
    posX: 0, posY: 0, velocityX: 0, velocityY: 0, preciseX: 0, preciseY: 0,
    w: 0, h: 0,
  };
}
function rvNoCollision() { return { effects: 0, unk18: 0 }; }
function rvCheck(self, host, x, y) {
  if (host && host.checkCollision) return host.checkCollision(x, y) || rvNoCollision();
  return rvNoCollision();
}
function rvSfx(self, host, sfxId) { if (host && host.playSfx) host.playSfx(sfxId); }
function rvSpawnFactory(self, host, blueprintId, param) {
  if (host && host.spawnFactory) host.spawnFactory(self, blueprintId, param || 0);
}
function rvSetUnk4E(host) { if (host && host.setPlayerUnk4E) host.setPlayerUnk4E(); }

// RicUpdatePlayerEntities off-camera kill (pl_blueprints.c:490-493).
// Native entity positions are screen coordinates; the prototype must pass
// screen-space hi values (see INTEGRATION.md). Returns true if killed.
function rvOffCameraKill(self) {
  if (self.flags & RV_FLAG_KEEP_ALIVE_OFFCAMERA) return false;
  var x = rvHi(self.posX), y = rvHi(self.posY);
  if (x > 288 || x < -32 || y > 256 || y < -16) { self.dead = true; return true; }
  return false;
}

// Spawn helpers: create a zeroed entity at the factory position (player
// position for FOLLOW_PLAYER origins). The first update runs step 0.
// The C leaves some ext fields uninitialised at step 0, but the native
// pool slot is zero in every capture, so the port zeroes ext here.
function rvNewEntity(entityId, playerX, playerY, facingLeft, zPriority) {
  var ext = {}, i, keys = ["stoneAngle", "lifeTimer", "unk80", "unk82", "unk84",
    "timer", "t", "unk7C", "unk7E", "unk86", "unk8C", "unk8E", "unk90",
    "x", "y", "facing", "subweaponId"];
  for (i = 0; i < keys.length; i++) ext[keys[i]] = 0;
  ext.lines = null;
  ext.parent = null;
  return {
    entityId: entityId, step: 0, step_s: 0, params: 0,
    dead: false, prims: null, primIndex: -1,
    posX: playerX, posY: playerY, velocityX: 0, velocityY: 0,
    facingLeft: !!facingLeft, flags: 0, zPriority: zPriority || 0,
    hitboxWidth: 0, hitboxHeight: 0, hitboxOffX: 0, hitboxOffY: 0,
    hitboxState: 0, hitFlags: 0, hitEffect: 0, attack: 0, attackElement: 0,
    nFramesInvincibility: 0, stunFrames: 0, entityRoomIndex: 0,
    pose: 0, poseTimer: 0, animCurFrame: 0, animSet: 0, palette: 0,
    unk5A: 0, opacity: 0, blendMode: 0, ext: ext,
  };
}

// ===========================================================================
// Rebound Stone (E42, BP50) — 2F8E8.c:9-298
// ===========================================================================
// rebound_stone.h: bounce helpers operate on the current entity's angle.
function rvBounce1(self, bounceAngle) {
  self.ext.stoneAngle = rvS16(bounceAngle * 2 - self.ext.stoneAngle);
  if (self.ext.unk82 === 0) { self.ext.unk80++; self.ext.unk82++; }
}
function rvBounce2(self, bounceAngle) {
  if (self.ext.unk82 === 0) {
    self.ext.stoneAngle = rvS16(bounceAngle * 2 - self.ext.stoneAngle);
    self.ext.unk80++; self.ext.unk82++;
  }
}

function updateReboundStone(self, host) {
  var speed = 0x400;
  var playerX, playerY, collider, colliderFlags;
  var deltaX, deltaY, currX, currY, collX, collY, i, prim;
  // NOTE: unk82 is reset at the top of EVERY frame (2F8E8.c:25), so the
  // "bounced this frame" flag never persists across frames.
  self.ext.unk82 = 0;
  playerX = rvHi(self.posX);
  playerY = rvHi(self.posY);

  switch (self.step) {
  case 0: {
    self.prims = rvAllocPrims(self, host, RV_PRIM_LINE_G2, 16);
    if (!self.prims) { self.dead = true; return; }
    self.primIndex = 0;
    self.posY -= (0x10 << 16); // posY.i.hi -= 0x10
    playerY = rvHi(self.posY);
    for (i = 0; i < 16; i++) {
      prim = self.prims[i];
      prim.r0 = prim.g0 = prim.b0 = 0xFF;
      prim.r1 = prim.g1 = prim.b1 = 0xFF; // PGREY(prim,1) = 0xFF
      prim.priority = host.player.zPriority + 2;
      prim.drawMode = RV_DRAW_TPAGE2 | RV_DRAW_TPAGE | RV_DRAW_UNK02 | RV_DRAW_TRANSP;
      if (i !== 0) prim.drawMode |= RV_DRAW_HIDE;
      prim.x0 = prim.x1 = playerX;
      prim.y0 = prim.y1 = playerY;
      prim.timer = 20;
    }
    self.flags = RV_FLAG_POS_CAMERA_LOCKED | RV_FLAG_KEEP_ALIVE_OFFCAMERA | RV_FLAG_HAS_PRIMS;
    self.zPriority = host.player.zPriority + 2;
    self.ext.stoneAngle = host.player.facingLeft ? 0x980 : 0xE80;
    self.ext.stoneAngle = rvS16(self.ext.stoneAngle + (host.rng.next() & 0x7F) - 0x40);
    self.ext.lifeTimer = 0x40;
    self.ext.subweaponId = RV_PLW_REBNDSTONE;
    rvSetSubweaponParams(self, RV_PLW_REBNDSTONE, host);
    self.hitboxWidth = 4;
    self.hitboxHeight = 4;
    collider = rvCheck(self, host, rvHi(self.posX), rvHi(self.posY));
    if (collider.effects & RV_EFFECT_SOLID) self.ext.unk84 = 4;
    self.step++;
    rvSfx(self, host, RV_SFX_WEAPON_SWISH_C);
    break;
  }
  case 1: {
    deltaX = rcosF(self.ext.stoneAngle) * 0x10;
    deltaY = -rsinF(self.ext.stoneAngle) * 0x10;
    currX = self.posX;
    currY = self.posY;
    if (!self.ext.unk84) {
      for (i = 0; i < 6; i++) {
        // Y probe (floor/ceiling + slopes), 2F8E8.c:81-148.
        collX = rvHi(currX);
        collY = rvHi(currY + deltaY);
        collider = rvCheck(self, host, collX, collY);
        colliderFlags = collider.effects &
          (RV_EFFECT_UNK_8000 | RV_EFFECT_UNK_4000 | RV_EFFECT_UNK_2000 |
           RV_EFFECT_UNK_1000 | RV_EFFECT_UNK_0800 | RV_EFFECT_BLOCK);
        if (colliderFlags & RV_EFFECT_SOLID) {
          colliderFlags &= 0xFF00;
          if (deltaY > 0) {
            if ((colliderFlags === 0) || (colliderFlags & RV_EFFECT_UNK_0800)) rvBounce1(self, 0x800);
            if (colliderFlags === RV_EFFECT_UNK_8000) rvBounce2(self, 0x200);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_1000) rvBounce2(self, 0x12E);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_2000) rvBounce2(self, 0xA0);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000) rvBounce2(self, 0x600);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_1000) rvBounce2(self, 0x6D2);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_2000) rvBounce2(self, 0x760);
          }
          if (deltaY < 0) {
            if ((colliderFlags === 0) || (colliderFlags & RV_EFFECT_UNK_8000)) rvBounce1(self, 0x800);
            if (colliderFlags === RV_EFFECT_UNK_0800) rvBounce2(self, 0xE00);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_1000) rvBounce2(self, 0xED2);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_2000) rvBounce2(self, 0xF60);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_4000) rvBounce2(self, 0xA00);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_1000) rvBounce2(self, 0x92E);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_2000) rvBounce2(self, 0x8A0);
          }
        }
        // X probe (walls + slopes), 2F8E8.c:149-220.
        collY = rvHi(currY);
        collX = rvHi(currX + deltaX);
        collider = rvCheck(self, host, collX, collY);
        colliderFlags = collider.effects &
          (RV_EFFECT_UNK_8000 | RV_EFFECT_UNK_4000 | RV_EFFECT_UNK_2000 |
           RV_EFFECT_UNK_1000 | RV_EFFECT_UNK_0800 | RV_EFFECT_BLOCK);
        if (colliderFlags & RV_EFFECT_SOLID) {
          colliderFlags &= 0xFF00;
          if (deltaX > 0) {
            if ((colliderFlags === 0) ||
                (colliderFlags & (RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_2000)) ||
                (colliderFlags & (RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000))) rvBounce1(self, 0x400);
            if (colliderFlags === RV_EFFECT_UNK_0800) rvBounce2(self, 0xE00);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_1000) rvBounce2(self, 0xED2);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_2000) rvBounce2(self, 0xF60);
            if (colliderFlags === RV_EFFECT_UNK_8000) rvBounce2(self, 0x200);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_1000) rvBounce2(self, 0x12E);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_2000) rvBounce2(self, 0xA0);
          }
          if (deltaX < 0) {
            if ((colliderFlags === 0) ||
                ((colliderFlags & (RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_2000)) === RV_EFFECT_UNK_8000) ||
                ((colliderFlags & (RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000)) === RV_EFFECT_UNK_8000)) rvBounce1(self, 0x400);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_4000) rvBounce2(self, 0xA00);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_1000) rvBounce2(self, 0x92E);
            if (colliderFlags === RV_EFFECT_UNK_0800 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_2000) rvBounce2(self, 0x8A0);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000) rvBounce2(self, 0x600);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_1000) rvBounce2(self, 0x6D2);
            if (colliderFlags === RV_EFFECT_UNK_8000 + RV_EFFECT_UNK_4000 + RV_EFFECT_UNK_2000) rvBounce2(self, 0x760);
          }
        }
        if (self.ext.unk82) {
          // `goto block_93`: skip the remaining substeps (and the
          // currX/currY advance) for this frame.
          i = 6; // exit loop; block_93 code follows below
          break;
        }
        currX += deltaX;
        currY += deltaY;
      }
    } else {
      self.ext.unk84--;
    }
  block93:
    if (self.ext.unk82) {
      rvSpawnFactory(self, host, RV_BP_BLOOD_BP42, 2); // FACTORY(BP_42, 2)
      rvSfx(self, host, RV_SFX_UI_SUBWEAPON_TINK);
    }
    if (rvHi(self.posX) < -0x40 || rvHi(self.posX) > 0x140 ||
        rvHi(self.posY) < -0x40 || rvHi(self.posY) > 0x140 ||
        self.ext.unk80 === 15) {
      self.step = 2;
    } else {
      deltaX = ((rcosF(self.ext.stoneAngle) << 4) * speed) >> 8;
      self.posX += deltaX;
      deltaY = -((rsinF(self.ext.stoneAngle) << 4) * speed) >> 8;
      self.posY += deltaY;
    }
    break;
  }
  case 2: {
    if (--self.ext.lifeTimer === 0) { self.dead = true; return; }
    if (self.ext.lifeTimer === 0x20) self.hitboxState = 0;
    for (i = 0; i < self.prims.length; i++) self.prims[i].timer = 0;
    break;
  }
  }

  // On-frame primitive update (2F8E8.c:266-297), runs on every step.
  colliderFlags = (self.step === 2) ? 4 : 2;
  for (i = 0; i < self.prims.length; i++) {
    prim = self.prims[i];
    if (self.ext.unk82) {
      if (i === self.ext.unk80) {
        prim.x0 = playerX;
        prim.y0 = playerY;
        prim.drawMode &= ~RV_DRAW_HIDE;
      }
    }
    if (i === self.ext.unk80) {
      prim.x1 = rvHi(self.posX);
      prim.y1 = rvHi(self.posY);
    }
    if (!(prim.drawMode & RV_DRAW_HIDE)) {
      if (prim.timer) {
        prim.timer--;
      } else {
        // N7 §4.3 PGREY re-equalise (native PGREY sets r=g=b, primitive.h:26;
        // 2F8E8.c:291-294 decays b1 then copies grey to end 0). Without the
        // r1/g1 re-equalise the demo leaves r1/g1 at 255 while b1 decays,
        // producing the yellow V (fx-every-N7-060/105). Keep grey so r==g==b.
        if (colliderFlags < prim.b1) {
          prim.b1 -= colliderFlags;
          prim.r1 = prim.g1 = prim.b1;
        }
        prim.r0 = prim.r1; // PGREY(prim, 0) = PGREY(prim, 1)
        prim.g0 = prim.g1;
        prim.b0 = prim.b1;
      }
    }
  }
}

// ===========================================================================
// Vibhuti (E43, BP49) — 2F8E8.c:301-439
// ===========================================================================
function updateVibhuti(self, host) {
  var col, prim, randomAngle, x, y, temp, i;

  switch (self.step) {
  case 0: {
    self.prims = rvAllocPrims(self, host, RV_PRIM_TILE_ALT, 13);
    if (!self.prims) { self.dead = true; return; }
    self.primIndex = 0;
    self.flags = RV_FLAG_POS_CAMERA_LOCKED | RV_FLAG_HAS_PRIMS;
    self.ext.subweaponId = RV_PLW_VIBHUTI;
    rvSetSubweaponParams(self, RV_PLW_VIBHUTI, host);
    self.hitboxWidth = self.hitboxHeight = 4;
    self.ext.timer = 0x80;
    self.posY -= (15 << 16); // posY.i.hi -= 15
    if (host.player.facingLeft) self.posX -= (13 << 16);
    else self.posX += (13 << 16);
    x = rvHi(self.posX);
    y = rvHi(self.posY);
    // 12 shards + 1 terminator (C walks the linked list to next == NULL).
    for (i = 0; i < 13; i++) {
      prim = self.prims[i];
      prim.drawMode = RV_DRAW_UNK02;
      prim.priority = host.player.zPriority - 1;
      if (i === 12) {
        prim.drawMode &= ~RV_DRAW_HIDE;
        prim.y0 = prim.x0 = prim.w = 0;
        break;
      }
      prim.posX = x << 16;
      prim.posY = y << 16;
      randomAngle = (host.rng.next() & 0xFF) + 0x100;
      temp = (host.rng.next() & 0xFF) + 0x80;
      prim.velocityX = ((rcosF(randomAngle) << 4) * temp) >> 9;
      prim.velocityX += RV_FIX_HALF;
      // C: -(((rsin << 4) * temp) >> 9). The negation applies AFTER the
      // shift; JS `-x >> 9` would floor instead and lose 1 LSB.
      prim.velocityY = -(((rsinF(randomAngle) << 4) * temp) >> 9);
      prim.velocityX = (prim.velocityX * 3) >> 1;
      if (self.facingLeft) prim.velocityX = -prim.velocityX;
      prim.posY -= (4 << 16); // posY.i.hi -= 4
      prim.delay = 1;
      prim.x0 = rvHi(prim.posX);
      prim.y0 = rvHi(prim.posY);
      prim.r0 = prim.g0 = prim.b0 = 0xFF;
      prim.w = 2;
      prim.h = 2;
    }
    rvSfx(self, host, RV_SFX_WEAPON_SWISH_C);
    self.step++;
    break;
  }
  case 1: {
    temp = 2;
    if (self.facingLeft) temp = -temp;
    if (--self.ext.timer === 0) { self.dead = true; return; }
    for (i = 0; i < 13; i++) {
      prim = self.prims[i];
      if (i === 12) {
        prim.drawMode &= ~RV_DRAW_HIDE;
        prim.y0 = prim.x0 = prim.w = 0;
        break;
      }
      prim.posX = rvSetHi(prim.posX, prim.x0);
      prim.posY = rvSetHi(prim.posY, prim.y0);
      if (prim.delay) {
        if (prim.velocityX !== 0) {
          prim.posX += prim.velocityX;
          col = rvCheck(self, host, rvHi(prim.posX) + temp, rvHi(prim.posY));
          if (col.effects & RV_EFFECT_SIDE) prim.velocityX = 0;
        }
        prim.posY += prim.velocityY;
        prim.velocityY += RV_FIX_12_128;
        if (prim.velocityY > RV_FIX_4) prim.velocityY = RV_FIX_4;
        if (prim.velocityY > 0) {
          col = rvCheck(self, host, rvHi(prim.posX), rvHi(prim.posY));
          if (col.effects & RV_EFFECT_SOLID) {
            prim.delay = 0;
            prim.posY += (col.unk18 - (i % 3 + 1)) << 16;
            prim.w = prim.h = 3;
          }
        }
      }
      if ((self.ext.timer & 7) === i) {
        self.posX = rvSetHi(self.posX, rvHi(prim.posX));
        self.posY = rvSetHi(self.posY, rvHi(prim.posY));
        if (prim.drawMode & RV_DRAW_HIDE) self.hitboxWidth = self.hitboxHeight = 0;
        else self.hitboxWidth = self.hitboxHeight = 4;
        self.hitboxOffY = prim.delay ? 0 : -6;
      }
      if (self.hitFlags && ((self.ext.timer + 1) & 7) === i) prim.drawMode |= RV_DRAW_HIDE;
      if (self.ext.timer - 1 === i) prim.drawMode |= RV_DRAW_HIDE;
      prim.x0 = rvHi(prim.posX);
      prim.y0 = rvHi(prim.posY);
    }
    self.hitFlags = 0;
    break;
  }
  }
}

// ===========================================================================
// Crash Rebound controller (E48, BP56) — 319C4.c:286-323
// ===========================================================================
function updateCrashRebound(self, host) {
  switch (self.step) {
  case 0:
    self.flags = RV_FLAG_UNK_20000 | RV_FLAG_KEEP_ALIVE_OFFCAMERA;
    self.step++;
    self.ext.t = 0x14;
    // fallthrough
  case 1:
    if (--self.ext.t) break;
    // fallthrough (step 1 with t == 0)
  case 3:
  case 5:
    rvSpawnFactory(self, host, RV_BP_CRASH_REBOUND_SHOT, 0); // BP_57
    self.step++;
    // fallthrough
  case 2:
  case 4:
  case 6:
    self.ext.t++;
    if (self.ext.t > 10) {
      self.ext.t = 0;
      self.posX = RV_FIX_128; // FIX(128.0)
      self.posY = 0;
      rvSpawnFactory(self, host, RV_BP_EMBERS, 1); // FACTORY(BP_EMBERS, 1)
      self.step++;
    }
    break;
  case 7:
    self.ext.t++;
    if (self.ext.t > 15) {
      self.dead = true;
      rvSetUnk4E(host);
      rvSpawnFactory(self, host, RV_BP_CRASH_REBOUND_EXPLOSION, 0);
    }
    break;
  }
}

// ===========================================================================
// Crash Rebound shots (E49, BP57) — 319C4.c:11-179 (func_8016D9C4)
// ===========================================================================
var RV_CRASH_SHOT_ANGLES = [0xF80, 0x100, 0x700, 0x880];
function updateCrashReboundShot(self, host) {
  var prim, prim2, i, brightness, timer;
  switch (self.step) {
  case 0: {
    self.prims = rvAllocPrims(self, host, RV_PRIM_LINE_G2, 20);
    if (!self.prims) { self.dead = true; return; }
    self.primIndex = 0;
    self.flags = RV_FLAG_KEEP_ALIVE_OFFCAMERA | RV_FLAG_HAS_PRIMS;
    var px = rvHi(host.player.posX), py = rvHi(host.player.posY);
    for (i = 0; i < 4; i++) {
      prim = self.prims[i];
      prim.preciseX = host.player.posX;
      prim.preciseY = host.player.posY - rvFix(40);
      prim.priority = 194;
      prim.drawMode = RV_DRAW_HIDE;
      prim.x0 = prim.x1 = px;
      prim.y0 = prim.y1 = py - 0x1C;
      prim.r0 = prim.g0 = prim.b0 = 0x80;
      prim.r1 = prim.g1 = prim.b1 = 0x70;
      prim.angle = RV_CRASH_SHOT_ANGLES[i];
      prim.delay = 1;
    }
    self.ext.lines = [4, 8, 12, 16]; // trail group starts (indices)
    brightness = 0x80;
    for (i = 4; i < 20; i++) {
      if (!(i % 4)) brightness -= 0x10;
      prim = self.prims[i];
      prim.priority = 0xC2;
      prim.drawMode = RV_DRAW_HIDE;
      prim.x0 = prim.x1 = px;
      prim.y0 = prim.y1 = py - 0x1C;
      prim.r0 = prim.g0 = prim.b0 = brightness;
      prim.r1 = prim.g1 = prim.b1 = brightness - 0x10;
    }
    self.ext.unk90 = 4;
    self.ext.unk8C = self.ext.unk8E = 0;
    rvSfx(self, host, RV_SFX_RIC_RSTONE_TINK);
    self.step++;
    break;
  }
  case 1: {
    self.ext.unk8E = 1;
    var startIdx;
    switch (self.ext.unk8C) {
    case 0: startIdx = 0; break;
    case 1: startIdx = self.ext.lines[0]; break;
    case 2: startIdx = self.ext.lines[1]; break;
    case 3: startIdx = self.ext.lines[2]; break;
    default: startIdx = self.ext.lines[3]; break;
    }
    for (i = 0; i < 4; i++) self.prims[startIdx + i].drawMode &= ~RV_DRAW_HIDE;
    self.ext.unk8C++;
    if (self.ext.unk8C > 4) self.step++;
    break;
  }
  case 2:
    if (!self.ext.unk90) self.step++;
    break;
  case 3:
    self.ext.unk90++;
    if (self.ext.unk90 > 4) { self.dead = true; return; }
    break;
  }

  if (!self.ext.unk8E) return;
  // Steer the 4 head prims toward (128, 0) and spawn a particle factory
  // per head per frame (319C4.c:120-168).
  for (i = 0; i < 4; i++) {
    prim = self.prims[i];
    if (prim.delay) {
      prim.x1 = prim.x0;
      prim.y1 = prim.y0;
      prim.x0 = rvHi(prim.preciseX);
      prim.y0 = rvHi(prim.preciseY);
      // C: ratan2(preciseY.val, FIX(128) - preciseX.val) & 0xFFF.
      // libgte ratan2(dx, dy) == atan2(dy, dx); the C call therefore aims
      // at (128, 0). See INTEGRATION.md for the argument-order note.
      var target = ratan2F(prim.preciseY, RV_FIX_128 - prim.preciseX) & 0xFFF;
      var angle = prim.angle - target;
      if (Math.abs(angle) > 0x800) angle += (angle < 0 ? 0x1000 : -0x1000);
      if (angle >= 0) angle = angle > 0x80 ? 0x80 : angle;
      else angle = angle < -0x80 ? -0x80 : angle;
      prim.angle = (prim.angle - angle) & 0xFFF;
      prim.velocityX = rcosF(prim.angle) << 8;
      prim.velocityY = -rsinF(prim.angle) << 8;
      prim.preciseX += prim.velocityX;
      prim.preciseY += prim.velocityY;
      self.posX = rvSetHi(self.posX, rvHi(prim.preciseX));
      self.posY = rvSetHi(self.posY, rvHi(prim.preciseY));
      rvSpawnFactory(self, host, RV_BP_CRASH_REBOUND_PARTICLES, 0);
      if (prim.preciseY < 0) {
        prim.delay = 0;
        prim.drawMode |= RV_DRAW_HIDE;
        self.ext.unk90--;
      }
    }
  }
  // Trail shift (319C4.c:169-178): trail prims copy the chain behind them.
  for (i = 0; i < 16; i++) {
    prim = self.prims[self.ext.lines[0] + i];
    prim2 = self.prims[i];
    prim.x1 = prim.x0;
    prim.y1 = prim.y0;
    prim.x0 = prim2.x1;
    prim.y0 = prim2.y1;
  }
}

// ===========================================================================
// Crash Rebound explosion (E50, BP58) — 319C4.c:182-284
// ===========================================================================
function updateCrashReboundExplosion(self, host) {
  var prim, i;
  switch (self.step) {
  case 0: {
    self.prims = rvAllocPrims(self, host, RV_PRIM_G4, 0x10);
    if (!self.prims) { self.dead = true; return; }
    self.primIndex = 0;
    self.flags = RV_FLAG_KEEP_ALIVE_OFFCAMERA | RV_FLAG_HAS_PRIMS;
    for (i = 0; i < 0x10; i++) {
      prim = self.prims[i];
      prim.priority = 0xC2;
      prim.drawMode = RV_DRAW_DITHERING | RV_DRAW_TPAGE2 | RV_DRAW_TPAGE |
                      RV_DRAW_COLORS | RV_DRAW_TRANSP;
      prim.x0 = prim.x1 = 0x80;
      prim.y0 = prim.y1 = 0;
      // C leaves x2/y2/x3/y3 uninitialised here (PLACEHOLDER zeros).
    }
    self.ext.unk7C = 0x40;
    self.ext.unk7E = 0;
    self.ext.unk84 = 0;
    self.ext.unk80 = 0x10;
    self.ext.unk82 = 8;
    rvSfx(self, host, RV_SFX_TELEPORT_BANG_B);
    self.step++;
    break;
  }
  case 1:
    self.ext.unk84 += 0x20;
    if (self.ext.unk84 > 0x120) {
      self.ext.subweaponId = RV_PLW_CRASH_REBOUND_EXPLOSION;
      rvSetSubweaponParams(self, RV_PLW_CRASH_REBOUND_EXPLOSION, host);
      self.posX = RV_FIX_128;
      self.posY = RV_FIX_128;
      self.hitboxWidth = 0x80;
      self.hitboxHeight = 0x80;
      self.step++;
    }
    break;
  case 2:
    self.ext.unk86++;
    if (self.ext.unk86 === 5) self.ext.unk80 = -0x18;
    else if (self.ext.unk86 >= 0xF) {
      self.ext.unk82 = -0x18;
      self.step++;
    }
    break;
  case 3:
    break;
  case 4:
    self.dead = true;
    return;
  }

  self.ext.unk7C += self.ext.unk80;
  if (self.ext.unk7C > 0xFF) { self.ext.unk7C = 0xFF; self.ext.unk80 = 0; }
  else if (self.ext.unk7C < 0) { self.ext.unk7C = self.ext.unk80 = 0; }
  self.ext.unk7E += self.ext.unk82;
  if (self.ext.unk7E > 0xFF) { self.ext.unk7E = 0xFF; self.ext.unk82 = 0; }
  else if (self.ext.unk7E < 0) {
    self.ext.unk7E = self.ext.unk82 = 0;
    self.step += 1;
  }
  for (i = 0; i < 16; i++) {
    prim = self.prims[i];
    prim.b0 = prim.b1 = self.ext.unk7C;
    prim.b2 = prim.b3 = self.ext.unk7E;
    prim.r0 = prim.r1 = prim.g0 = prim.g1 = self.ext.unk7C;
    prim.r2 = prim.r3 = prim.g2 = prim.g3 = self.ext.unk7E;
    if (self.step < 2) {
      prim.x2 = ((rcosF(i << 7) * self.ext.unk84) >> 0xC) + 0x80;
      prim.x3 = ((rcosF((i + 1) << 7) * self.ext.unk84) >> 0xC) + 0x80;
      prim.y2 = ((rsinF(i << 7) * self.ext.unk84) >> 0xC);
      prim.y3 = ((rsinF((i + 1) << 7) * self.ext.unk84) >> 0xC);
    }
  }
}

// ===========================================================================
// Crash Rebound particles (E61, BP69) — 2F8E8.c:943-960
// ===========================================================================
function updateCrashReboundParticles(self, host) {
  switch (self.step) {
  case 0:
    self.flags = RV_FLAG_KEEP_ALIVE_OFFCAMERA;
    self.ext.subweaponId = RV_PLW_CRASH_REBOUND;
    rvSetSubweaponParams(self, RV_PLW_CRASH_REBOUND, host);
    self.hitboxWidth = 4;
    self.hitboxHeight = 4;
    self.step++;
    break;
  case 1:
    self.ext.timer++;
    if (self.ext.timer > 3) self.dead = true;
    break;
  }
}

// ===========================================================================
// Crash Vibhuti (E46, BP54) — 2F8E8.c:845-941
// ===========================================================================
// Static in the C (2F8E8.c:843); shared by every crash-vibhuti instance.
var crashVibhutiTimer = 0;
function rvGetCrashVibhutiTimer() { return crashVibhutiTimer; }
function rvSetCrashVibhutiTimer(v) { crashVibhutiTimer = v | 0; }

function updateCrashVibhuti(self, host) {
  var prim, angle, magnitude, i, facing;
  switch (self.step) {
  case 0: {
    self.prims = rvAllocPrims(self, host, RV_PRIM_TILE, 9);
    if (!self.prims) { self.dead = true; rvSetUnk4E(host); return; }
    self.primIndex = 0;
    self.flags = RV_FLAG_KEEP_ALIVE_OFFCAMERA | RV_FLAG_HAS_PRIMS | RV_FLAG_UNK_20000;
    for (i = 0; i < 9; i++) {
      prim = self.prims[i];
      prim.r0 = prim.g0 = prim.b0 = 0xFF;
      prim.w = prim.h = 1;
      prim.priority = host.player.zPriority + 8;
      prim.drawMode = RV_DRAW_HIDE | RV_DRAW_UNK02;
    }
    crashVibhutiTimer = 0;
    self.step++;
    break;
  }
  case 1: {
    // Weird fake stuff to load unk7E a second time (2F8E8.c:874).
    self.ext.unk7E++;
    if (!(self.ext.unk7E % 2) && self.ext.timer < 8) {
      self.ext.timer++;
      self.ext.unk80++;
      if (self.ext.unk80 >= 0x30) self.step++;
      prim = null;
      for (i = 0; i < 9; i++) {
        if (self.prims[i].drawMode & RV_DRAW_HIDE) { prim = self.prims[i]; break; }
      }
      // C dereferences the result unconditionally; timer < 8 guarantees a
      // hidden prim exists. Guarded here against pool corruption.
      if (prim) {
        prim.posX = host.player.posX;
        prim.posY = host.player.posY - rvFix(24);
        angle = host.rng.next() % 0x200 + 0x300;
        magnitude = host.rng.next() % 24 + 0x20;
        prim.velocityX = rcosF(angle) * magnitude;
        prim.velocityY = -rsinF(angle) * magnitude;
        prim.drawMode &= ~RV_DRAW_HIDE;
        prim.delay = 0x10;
      }
    }
    // fallthrough to case 2 body
    crashVibhutiTimer++;
    if (!(crashVibhutiTimer % 8)) rvSfx(self, host, RV_SFX_NOISE_SWEEP_DOWN_A);
    for (i = 0; i < 9; i++) {
      prim = self.prims[i];
      if (!(prim.drawMode & RV_DRAW_HIDE)) {
        if (!--prim.delay) {
          prim.drawMode |= RV_DRAW_HIDE;
          self.ext.timer--;
          self.ext.x = prim.posX;
          self.ext.y = prim.posY;
          facing = prim.velocityX > 0 ? false : true;
          self.ext.facing = facing;
          rvSpawnFactory(self, host, RV_BP_VIBHUTI_CRASH_CLOUD, 0);
        } else {
          prim.posX += prim.velocityX;
          prim.posY += prim.velocityY;
          prim.velocityY += RV_FIX_QUARTER;
          prim.x0 = rvHi(prim.posX);
          prim.y0 = rvHi(prim.posY);
        }
      }
    }
    if (self.step === 2 && !self.ext.timer) self.step++;
    break;
  }
  case 2: {
    crashVibhutiTimer++;
    if (!(crashVibhutiTimer % 8)) rvSfx(self, host, RV_SFX_NOISE_SWEEP_DOWN_A);
    for (i = 0; i < 9; i++) {
      prim = self.prims[i];
      if (!(prim.drawMode & RV_DRAW_HIDE)) {
        if (!--prim.delay) {
          prim.drawMode |= RV_DRAW_HIDE;
          self.ext.timer--;
          self.ext.x = prim.posX;
          self.ext.y = prim.posY;
          facing = prim.velocityX > 0 ? false : true;
          self.ext.facing = facing;
          rvSpawnFactory(self, host, RV_BP_VIBHUTI_CRASH_CLOUD, 0);
        } else {
          prim.posX += prim.velocityX;
          prim.posY += prim.velocityY;
          prim.velocityY += RV_FIX_QUARTER;
          prim.x0 = rvHi(prim.posX);
          prim.y0 = rvHi(prim.posY);
        }
      }
    }
    if (self.step === 2 && !self.ext.timer) self.step++;
    break;
  }
  case 3:
    rvSetUnk4E(host); // C writes it twice (2F8E8.c:936-937).
    self.dead = true;
    break;
  }
}

// ===========================================================================
// Crash Vibhuti cloud (E47, BP55) — 2F8E8.c:796-838
// Anim: D_80155EA8 = POSE(3,1..13) looping, ANIMSET_DRA(14).
// ===========================================================================
function updateVibhutiCrashCloud(self, host) {
  var angle;
  switch (self.step) {
  case 0: {
    self.prims = rvAllocPrims(self, host, RV_PRIM_GT4, 1);
    if (!self.prims) { self.dead = true; return; }
    self.primIndex = 0;
    self.flags = RV_FLAG_POS_CAMERA_LOCKED | RV_FLAG_HAS_PRIMS;
    // Parent is the crash entity (factory parent pointer).
    var parent = self.ext.parent;
    self.posX = parent.ext.x;
    self.posY = parent.ext.y;
    self.facingLeft = !!parent.ext.facing;
    self.ext.subweaponId = RV_PLW_CRASH_VIBHUTI;
    rvSetSubweaponParams(self, RV_PLW_CRASH_VIBHUTI, host);
    self.flags |= RV_FLAG_UNK_100000;
    self.unk5A = 0x79;
    self.animSet = 14; // ANIMSET_DRA(14)
    self.palette = 0x819E; // PAL_FLAG(PAL_UNK_19E); native palette field 0x819E
    self.blendMode = 0x10 | 0x20; // BLEND_TRANSP | BLEND_ADD
    self.opacity = 0x60; // ENTITY_OPACITY
    self.hitboxWidth = 8;
    self.hitboxHeight = 8;
    self.pose = 1;
    self.animCurFrame = 0;
    self.poseTimer = 3;
    angle = (host.rng.next() % 512) + 0x300;
    self.velocityX = rcosF(angle) * 32;
    self.velocityY = -rsinF(angle) * 32;
    self.step++;
    break;
  }
  case 1:
    self.ext.unk7C++;
    if (self.ext.unk7C >= 39) { self.dead = true; return; }
    self.posX += self.velocityX;
    self.posY += self.velocityY;
    // Engine UpdateAnim (FLAG_UNK_100000): 3 frames per pose, loop 1..13.
    // Runs after the entity update; step-0 frame does not tick (poseTimer
    // is still 3 in the native step-0 snapshot).
    if (--self.poseTimer === 0) {
      self.animCurFrame++;
      if (self.animCurFrame > 12) self.animCurFrame = 0;
      self.pose = self.animCurFrame + 1;
      self.poseTimer = 3;
    }
    break;
  }
}

// ------------------------------------------------------------ dispatch table
var RV_ENTITY_UPDATES = {
  42: updateReboundStone,
  43: updateVibhuti,
  46: updateCrashVibhuti,
  47: updateVibhutiCrashCloud,
  48: updateCrashRebound,
  49: updateCrashReboundShot,
  50: updateCrashReboundExplosion,
  61: updateCrashReboundParticles,
};
function rvStepEntity(self, host) {
  var fn = RV_ENTITY_UPDATES[self.entityId];
  if (fn) fn(self, host);
}

// ------------------------------------------------------------- CommonJS /
// classic-script export (functions above are top-level so they can be
// copied into game.js verbatim).
if (typeof module !== "undefined" && module.exports) {
  module.exports = { WHIP_FIRE_WORDS, WHIP_FIRE_PHASES, whipFireOpacity, whipFirePhase, drawWhipFB,
    WHIP_FIRE_SPRITES, whipSegStep2, drawWhipFireFB, drawWhipEmbersFB, whipEmberClut, whipFire170Phase,
    createPsxRng: createPsxRng, rcosF: rcosF, rsinF: rsinF, ratan2F: ratan2F,
    rvS16: rvS16, rvU8: rvU8, rvHi: rvHi, rvFix: rvFix, rvSetHi: rvSetHi,
    rvSetSubweaponParams: rvSetSubweaponParams, rvAllocPrims: rvAllocPrims,
    rvMakePrim: rvMakePrim, rvNewEntity: rvNewEntity, rvOffCameraKill: rvOffCameraKill,
    rvBounce1: rvBounce1, rvBounce2: rvBounce2,
    updateReboundStone: updateReboundStone, updateVibhuti: updateVibhuti,
    updateCrashRebound: updateCrashRebound, updateCrashReboundShot: updateCrashReboundShot,
    updateCrashReboundExplosion: updateCrashReboundExplosion,
    updateCrashReboundParticles: updateCrashReboundParticles,
    updateCrashVibhuti: updateCrashVibhuti, updateVibhutiCrashCloud: updateVibhutiCrashCloud,
    rvStepEntity: rvStepEntity, RV_ENTITY_UPDATES: RV_ENTITY_UPDATES,
    rvGetCrashVibhutiTimer: rvGetCrashVibhutiTimer,
    rvSetCrashVibhutiTimer: rvSetCrashVibhutiTimer,
    RV_FIX_HALF: RV_FIX_HALF, RV_FIX_12_128: RV_FIX_12_128, RV_FIX_4: RV_FIX_4,
    RV_FIX_QUARTER: RV_FIX_QUARTER, RV_FIX_128: RV_FIX_128,
    RV_E_REBOUND_STONE: RV_E_REBOUND_STONE, RV_E_VIBHUTI: RV_E_VIBHUTI,
    RV_E_CRASH_VIBHUTI: RV_E_CRASH_VIBHUTI, RV_E_CRASH_VIBHUTI_CLOUD: RV_E_CRASH_VIBHUTI_CLOUD,
    RV_E_CRASH_REBOUND: RV_E_CRASH_REBOUND, RV_E_CRASH_REBOUND_SHOT: RV_E_CRASH_REBOUND_SHOT,
    RV_E_CRASH_REBOUND_EXPLOSION: RV_E_CRASH_REBOUND_EXPLOSION,
    RV_E_CRASH_REBOUND_PARTICLES: RV_E_CRASH_REBOUND_PARTICLES,
    RV_BP_REBOUND_STONE: RV_BP_REBOUND_STONE, RV_BP_VIBHUTI: RV_BP_VIBHUTI,
    RV_BP_CRASH_VIBHUTI: RV_BP_CRASH_VIBHUTI, RV_BP_VIBHUTI_CRASH_CLOUD: RV_BP_VIBHUTI_CRASH_CLOUD,
    RV_BP_CRASH_REBOUND: RV_BP_CRASH_REBOUND, RV_BP_CRASH_REBOUND_SHOT: RV_BP_CRASH_REBOUND_SHOT,
    RV_BP_CRASH_REBOUND_EXPLOSION: RV_BP_CRASH_REBOUND_EXPLOSION,
    RV_BP_CRASH_REBOUND_PARTICLES: RV_BP_CRASH_REBOUND_PARTICLES,
    RV_BP_BLOOD_BP42: RV_BP_BLOOD_BP42, RV_BP_EMBERS: RV_BP_EMBERS,
    RV_PLW_REBNDSTONE: RV_PLW_REBNDSTONE, RV_PLW_VIBHUTI: RV_PLW_VIBHUTI,
    RV_PLW_CRASH_VIBHUTI: RV_PLW_CRASH_VIBHUTI, RV_PLW_CRASH_REBOUND: RV_PLW_CRASH_REBOUND,
    RV_PLW_CRASH_REBOUND_EXPLOSION: RV_PLW_CRASH_REBOUND_EXPLOSION,
    RV_SFX_WEAPON_SWISH_C: RV_SFX_WEAPON_SWISH_C, RV_SFX_UI_SUBWEAPON_TINK: RV_SFX_UI_SUBWEAPON_TINK,
    RV_SFX_RIC_RSTONE_TINK: RV_SFX_RIC_RSTONE_TINK, RV_SFX_TELEPORT_BANG_B: RV_SFX_TELEPORT_BANG_B,
    RV_SFX_NOISE_SWEEP_DOWN_A: RV_SFX_NOISE_SWEEP_DOWN_A,
    RV_EFFECT_SOLID: RV_EFFECT_SOLID, RV_EFFECT_SIDE: RV_EFFECT_SIDE,
    RV_EFFECT_BLOCK: RV_EFFECT_BLOCK, RV_EFFECT_UNK_0800: RV_EFFECT_UNK_0800,
    RV_EFFECT_UNK_1000: RV_EFFECT_UNK_1000, RV_EFFECT_UNK_2000: RV_EFFECT_UNK_2000,
    RV_EFFECT_UNK_4000: RV_EFFECT_UNK_4000, RV_EFFECT_UNK_8000: RV_EFFECT_UNK_8000,
    RV_DRAW_TRANSP: RV_DRAW_TRANSP, RV_DRAW_UNK02: RV_DRAW_UNK02, RV_DRAW_HIDE: RV_DRAW_HIDE,
    RV_PRIM_TILE: RV_PRIM_TILE, RV_PRIM_LINE_G2: RV_PRIM_LINE_G2, RV_PRIM_G4: RV_PRIM_G4,
    RV_PRIM_GT4: RV_PRIM_GT4, RV_PRIM_TILE_ALT: RV_PRIM_TILE_ALT,
    RV_FLAG_UNK_100000: RV_FLAG_UNK_100000, RV_FLAG_UNK_20000: RV_FLAG_UNK_20000,
    RV_FLAG_HAS_PRIMS: RV_FLAG_HAS_PRIMS, RV_FLAG_KEEP_ALIVE_OFFCAMERA: RV_FLAG_KEEP_ALIVE_OFFCAMERA,
    RV_FLAG_POS_CAMERA_LOCKED: RV_FLAG_POS_CAMERA_LOCKED,
    RV_SUBWEAPON_PARAMS: RV_SUBWEAPON_PARAMS,
  };
}

// ---- end Rebound/Vibhuti module ----
// Host adapter for rvStepEntity: routes the module through the single live
// factory / shared RNG / collision / SFX path. Module positions are native
// screen-space FIX; the prototype world is screen + protoScreen origin
// (player is static during these locks, so the origin is stable in
// practice — camera-follow projection limits remain PLACEHOLDER, see
// module INTEGRATION.md §9). Slope effect bits are not produced by the
// trainer collision (flat solids only); do not claim slope equivalence.
function rvHostFor(world, pr) {
  const [sx, sy] = protoScreen(world);
  return {
    rng: world.aguneaRng,
    player: {
      // E49 (319C4.c:11+) and E46 (2F8E8.c:845+) initialize their
      // primitives from PLAYER in the same native space as the entity.
      posX: Math.round((world.player.x - sx) * 65536) | 0,
      posY: Math.round((world.player.y - sy) * 65536) | 0,
      facingLeft: world.player.facing < 0,
      zPriority: world.player.zPriority || 148,
    },
    originX: sx, originY: sy, currentPr: pr,
    checkCollision(x, y) {
      const wx = x + sx, wy = y + sy;
      let effects = 0;
      if (pointInSolid(wx, wy)) {
        effects = 1; // SOLID
        for (const s of LEVEL.solids) {
          if (wx > s.x && wx < s.x + s.w && wy > s.y && wy < s.y + s.h && s.w < s.h) { effects |= 2; break; } // SIDE on wall solids
        }
      }
      return { effects, unk18: surfaceTopAt(wx, wy) - wy };
    },
    spawnFactory(parentEnt, blueprintId, param) {
      createFactory(world, blueprintId, { createdBy: "entity", parent: pr, x: pr.x, y: pr.y, facing: pr.facing, paramsBase: (param || 0) << 8, tag: "rv" });
    },
    playSfx(id) { S(world, id); },
    setPlayerUnk4E() { world.player.unk4E = 1; },
    allocPrims(type, count) { return Array.from({ length: count }, () => rvMakePrim(type)); },
    applySubweaponParams(ent, subId) {
      const d = defOf(subId);
      ent.attack = d.attack; ent.attackElement = d.attackElement; ent.hitboxState = d.hitboxState;
      ent.nFramesInvincibility = d.nfi; ent.stunFrames = d.stun; ent.hitEffect = d.hitEffect;
      if (ent.ext) ent.ext.subweaponId = subId;
    },
  };
}
function rvSync(world, pr) {
  const ent = pr.rv;
  const [sx, sy] = protoScreen(world);
  // N7 delta-corrected world: ent.pos is native SCREEN hi after the 5087C
  // D_B4 shift (rvUpdate). World = screen + CURRENT scroll sx
  // (manifest world = scr + scroll-hi; N3 hcSync precedent). Spawn origin
  // origX/origY is the delta baseline (sx_current = orig + sum D_B4);
  // adding orig ALONE would double-count the shift (measured +38 f90->f120
  // vs native 0). Keep orig fields for spawn anchoring; report current.
  pr.x = ent.posX / 65536 + sx; pr.y = ent.posY / 65536 + sy;
  pr.vx = ent.velocityX / 65536; pr.vy = ent.velocityY / 65536;
  pr.step = ent.step;
  pr.pose = ent.pose;
  pr.box.cx = pr.x + (ent.hitboxOffX || 0); pr.box.cy = pr.y + (ent.hitboxOffY || 0);
  pr.box.halfW = ent.hitboxWidth || 0; pr.box.halfH = ent.hitboxHeight || 0;
  pr.hitboxState = ent.hitboxState || 0;
  pr.prims = ent.prims;
  if (ent.dead) pr.dead = true;
}
function rvSpawn(world, f, params, eid) {
  const [sx, sy] = protoScreen(world);
  const ent = rvNewEntity(eid, Math.round((f.x - sx) * 65536) | 0, Math.round((f.y - sy) * 65536) | 0, f.facing < 0, 148);
  // N7 §4.1: spawn-origin anchor before the first step. ent.pos already encodes
  // (f.x - sx0); origX/origY freeze that sx0/sy0 for sync/draw, lastOx/lastOy
  // feed the 5087C D_B4/B8 delta on the next tick.
  ent.origX = sx; ent.origY = sy;
  ent.lastOx = sx; ent.lastOy = sy;
  ent.prevOx = sx; ent.prevOy = sy;
  ent.origX = sx; ent.origY = sy;            // spawn origin (world-anchor base)
  ent.prevOriginX = sx; ent.prevOriginY = sy; // last tick origin for 5087C delta
  ent.params = params;
  if (f.parent && f.parent.rv) ent.ext.parent = f.parent.rv;
  const wid = { 42: PL_W_REBNDSTONE, 43: PL_W_VIBHUTI, 46: 24, 47: 24, 48: 25, 49: 149, 50: 29, 61: 25 }[eid] || (100 + eid);
  const keep = { 42: true, 48: true, 49: true, 50: true, 61: true, 46: true, 43: false, 47: false }[eid];
  const pr = mkProjectile(wid, f.x, f.y, 0, 0, [0, 0], false, { entityId: eid, params, facing: f.facing, dir: f.facing, keepAlive: keep !== undefined ? keep : false });
  pr.rv = ent;
  rvStepEntity(ent, rvHostFor(world, pr));
  rvOffCameraKill(ent);
  rvSync(world, pr);
  return pr;
}
function rvUpdate(world, pr) {
  const ent = pr.rv;
  // N7 §4.1: 5087C camera-delta carry BEFORE rvStepEntity (native order:
  // after draw of bar t, before updates of bar t+1, 5087C.c:1527-1589).
  // dB4/dB8 are the integer hi-part origin deltas; entity hi-shift is
  // posX.i.hi += D_B4 (<<16 FIX), prims with DRAW_UNK02 shift x0/x1/y0/y1
  // (LINE_G2 fallthrough :1557-1563). playerX snapshot in step then reads
  // the post-shift screen pos. If (dB4/dB8)!=0 but no flag, only prims move.
  const [sx, sy] = protoScreen(world);
  const dB4 = ((ent.lastOx !== undefined && ent.lastOx !== null) ? ent.lastOx : sx) - sx;
  const dB8 = ((ent.lastOy !== undefined && ent.lastOy !== null) ? ent.lastOy : sy) - sy;
  if (dB4 !== 0 || dB8 !== 0) {
    if ((ent.flags & RV_FLAG_POS_CAMERA_LOCKED) !== 0) { // 5087C.c:1533-1536
      ent.posX += (dB4 << 16); // posX.i.hi += D_B4 (hi-shift only)
      ent.posY += (dB8 << 16);
    }
    for (const prim of (ent.prims || [])) {
      if (prim.type === RV_PRIM_TILE_ALT) continue; // N8: TILE_ALT x0 is hi snapshot (posX source), not LINE endpoint — exempt from carry
      if ((prim.drawMode & RV_DRAW_UNK02) !== 0) { // 5087C.c:1548 DRAW_UNK02
        prim.x0 += dB4; prim.y0 += dB8; // LINE fallthrough :1557-1563
        prim.x1 += dB4; prim.y1 += dB8;
        // No x2/x3 for LINE_G2; G4/GT4/GT3 out of scope for N7.
      }
    }
    ent.lastOx = sx; ent.lastOy = sy;
    ent.prevOx = sx; ent.prevOy = sy;
  }
  rvStepEntity(ent, rvHostFor(world, pr));
  if (!ent.dead) rvOffCameraKill(ent);
  rvSync(world, pr);
}

// ---- Holy/Cross module (subweapon_ports/holy-cross/holy_cross.js, verbatim copy) ----
// Host adapter below routes it through the single live factory/RNG/
// collision/SFX path in screen coordinates. Beam GTE projection,
// vial spritebank and stage collision remain PLACEHOLDER (see module
// INTEGRATION.md). Its export block is harmless: game.js exports win.
/***************************************************************************
 * Richter normal Holy Water, Hydrostorm crash and Grand Cross (Item Crash)
 * Source-backed self-contained JS port for Session 5.
 *
 * Scope (Item Crash ONLY for Cross; normal Cross (E003) is owned by another
 * worker and is NOT implemented here):
 *   - E007 RicEntitySubwpnHolyWater          (normal Holy Water vial)
 *   - E008 RicEntitySubwpnHolyWaterFlame     (Holy Water ground flame)
 *   - E035 RicEntitySubwpnHolyWaterBreakGlass (vial glass shards)
 *   - E011 RicEntityCrashHydroStorm          (Hydrostorm rain entity)
 *   - E013 RicEntitySubwpnCrashCross         (Grand Cross root / column)
 *   - E012 RicEntityCrashCrossBeam           (Grand Cross beams, x6)
 *   - E032 RicEntitySubwpnCrashCrossParticles (Grand Cross sparkles)
 *
 * Provenance (exact US decomp, sourcemaps only; no screenshots):
 *   Context/sotn-decomp-master/src/ric/pl_subweapon_holywater.c
 *     :14  (E035), :111 (E011), :220/:264/:291 (E007), :441 (E008)
 *   Context/sotn-decomp-master/src/ric/pl_subweapon_cross.c
 *     :14 (E013), :208 (E003 normal cross — NOT ported), :458 (E032)
 *   Context/sotn-decomp-master/src/ric/pl_crash_cross.c :114 (E012)
 *   Context/sotn-decomp-master/src/ric/pl_blueprints.c :92 (RicSetSubweaponParams),
 *     :577 (RicEntityFactory), :540 (RicCreateEntFactoryFromEntity)
 *   Context/sotn-decomp-master/src/ric/pl_setstep.c :160/:192/:322
 *   Context/sotn-decomp-master/src/ric/pl_main.c :609/:615 (player steps),
 *     :281 (RicUpdatePlayerEntities cull), :228 pl_utils.c (RicSetSpeedX)
 *   include/game.h (Collider/ColliderEffectFlags), include/common.h
 *     (FIX/FLT/ROT/FACTORY), include/entity.h (ET_HolyWater/ET_CrashCross),
 *     include/primitive.h, include/sfx.h, src/ric/ric_shared.h (PL_W_*, BP_*),
 *     src/ric/ric.h (E_*, BlueprintKind/Origin), src/main_psp/28A90.c
 *     (rcos/rsin tables: cos(i*PI/2048)*4096, rcos_tbl[0x1000]).
 *   Disc tables: subweapons.json + blueprints.json (Session 5 extraction,
 *     RIC.BIN @0x18688 31x0x14, @0x18A6C 78x6; subweapons.xlsx verified in
 *     subweapon_verification/compare.py, RIC SHA-256 cited in RESULTS.md).
 *   Measurement context: subweapon_verification/RESULTS.md +
 *     comparison.json cases N3 / C3 / C4.
 *
 * Status: PLACEHOLDER for exact gameplay parity. See INTEGRATION.md §7.
 * Integer semantics are literal C (truncate-toward-zero division, arithmetic
 * >> on negatives); the GTE 3-D projection for E012 is an approximation and
 * is marked PLACEHOLDER in code and docs. Everything else mirrors the C
 * control flow statement-for-statement.
 *
 * Usage: CommonJS (require) or paste into a classic script (top-level
 * function declarations). No dependency on the prototype game.js.
 ****************************************************************************/

// ---------------------------------------------------------------------------
// 0. Fixed point and C integer semantics
// ---------------------------------------------------------------------------
// include/common.h: #define FIX(x) ((s32)((x) * 65536.0))
function HolyCrossFIX(x) { return Math.trunc(x * 65536); }
// #define FLT(x) ((s32)((x) * 4096.0))
function HolyCrossFLT(x) { return Math.trunc(x * 4096); }
// #define ROT(x) ((s32)(FLT(x) / 360))  — integer division, truncates zero
function HolyCrossROT(x) { return Math.trunc(HolyCrossFLT(x) / 360); }
// C signed division truncates toward zero (Bannai/BC semantics).
function HolyCrossDdiv(a, b) { return Math.trunc(a / b); }
// C right shift on negative counts is arithmetic (MIPS). JS >> matches.
function HolyCrossF16Val(hi, lo) { return (((hi & 0xFF) << 8) | (lo & 0xFF)) << 16 | 0; }

// f32 partner: Entity posX/posY are R16.16 fixed with independent hi/lo halves.
// The C touches .hi alone in several places (posY.i.hi += -16, posX.i.lo = 0,
// g_Tilemap scroll windows, ...). Model position as {hi: s16, lo: u16} and
// never normalize except where the C does.
function HolyCrossF32(hi, lo) { return { hi: (hi | 0) | 0, lo: (lo == null ? 0 : (lo & 0xFFFF)) }; }
function HolyCrossF32Val(p) { return ((p.hi << 16) | (p.lo & 0xFFFF)) | 0; }
function HolyCrossF32Add(p, v) {
  var t = (HolyCrossF32Val(p) + v) | 0;
  p.hi = t >> 16; p.lo = t & 0xFFFF;
  return p;
}
function HolyCrossF32AddHi(p, dh) { p.hi = (p.hi + dh) | 0; return p; }
function HolyCrossF32SetHi(p, h) { p.hi = h | 0; return p; }
function HolyCrossF32SetLo(p, l) { p.lo = l & 0xFFFF; return p; }
function HolyCrossToS16(v) { v &= 0xFFFF; return v >= 0x8000 ? v - 0x10000 : v; }
function HolyCrossToU8(v) { return v & 0xFF; }

// ---------------------------------------------------------------------------
// 1. PSX BIOS rand: MOD-2^32 0x41C64E6D*s + 0x3039, (s>>>16)&0x7FFF.
//    Seed 1 -> 16838,5758,10113,17515,31051,5627 (AGUNEA_METHODOLOGY.md §2).
// ---------------------------------------------------------------------------
function HolyCrossMakeBiosRng(seed) {
  var rng = { state: (seed >>> 0) };
  rng.rand = function () {
    rng.state = (Math.imul(rng.state, 0x41C64E6D) + 0x3039) >>> 0;
    return (rng.state >>> 16) & 0x7FFF;
  };
  rng.srand = function (s) { rng.state = (s >>> 0); };
  return rng;
}

// ---------------------------------------------------------------------------
// 2. rcos / rsin angle tables — byte-identical US PSX libgte rsin/rcos
//    (SESSION15_GTE_TRIG.md, data/gte_trig.json from decomp rsin_tbl +
//    geo_00/geo_01; round-to-nearest, 4096 = 1.0, mask 0xFFF). Angles are
//    in ROT units: ROT(360) = 4096 = full turn. The PSP generator
//    (src/main_psp/28A90.c:215/238) shares the same wrap semantics; only
//    the US literal is used. No Math.cos/sin build remains in the beam path.
//    Safe fallback (pack without gte_trig): Math.round build, which the
//    verifier proves equals the JSON for all 4096 angles (maxErr 0).
// ---------------------------------------------------------------------------
var HOLY_CROSS_TRIG = null;
function HolyCrossGetTrig() {
  if (HOLY_CROSS_TRIG) { return HOLY_CROSS_TRIG; }
  var gt = (typeof __PACK !== "undefined" && __PACK && __PACK.gte_trig) ? __PACK.gte_trig : null;
  if (gt && Array.isArray(gt.cos) && Array.isArray(gt.sin) && gt.cos.length === 0x1000 && gt.sin.length === 0x1000) {
    HOLY_CROSS_TRIG = { 'cos': gt.cos.slice(), 'sin': gt.sin.slice() };
    return HOLY_CROSS_TRIG;
  }
  var cosT = new Array(0x1000), sinT = new Array(0x1000), i;
  for (i = 0; i < 0x1000; i++) {
    cosT[i] = Math.round(Math.cos(i * Math.PI / 2048) * 4096);
    sinT[i] = Math.round(Math.sin(i * Math.PI / 2048) * 4096);
  }
  HOLY_CROSS_TRIG = { 'cos': cosT, 'sin': sinT };
  return HOLY_CROSS_TRIG;
}
function HolyCrossWrapAngle(a) {
  var rot360 = HolyCrossROT(360); // 4096
  if (a <= -rot360 || a >= rot360) { a = a % rot360; }
  if (a < 0) { a += rot360; }
  if (a === rot360) { a = 0; }
  return a;
}
function HolyCrossRcos(a) { return HolyCrossGetTrig()['cos'][HolyCrossWrapAngle(a)]; }
function HolyCrossRsin(a) { return HolyCrossGetTrig()['sin'][HolyCrossWrapAngle(a)]; }

// ---------------------------------------------------------------------------
// 3. Constants: enums, subweapon rows, blueprints, flags, SFX, draw modes.
//    Sources: ric_shared.h, ric.h, game.h, sfx.h, primitive.h,
//             subweapons.json, blueprints.json.
// ---------------------------------------------------------------------------
var HOLY_CROSS_E = { NONE: 0, FACTORY: 1, HOLY_WATER: 7, HOLY_WATER_FLAME: 8,
  HYDROSTORM: 11, CRASH_CROSS_BEAM: 12, CRASH_CROSS_ROTATING: 13,
  CRASH_CROSS_PARTICLES: 32, BREAK_GLASS: 35, EMBERS: 5 };
var HOLY_CROSS_BP = { EMBERS: 4, HOLY_WATER: 6, HOLY_WATER_FIRE: 7,
  BREAK_GLASS: 40, HYDROSTORM: 12, CRASH_CROSS: 13, CRASH_CROSSES_ONLY: 14,
  CRASH_CROSS_PARTICLES: 34 };
var HOLY_CROSS_PLW = { HOLY_WATER: 3, HOLY_WATER_FLAMES: 11, CRASH_CROSS: 12,
  CRASH_CROSS_BEAM: 13, HYDROSTORM: 16 };
// subweapons.json rows: attack, heartCost, attackElement, chainLimit,
// nFramesInvincibility, stunFrames, blueprint, hitboxState, hitEffect.
var HOLY_CROSS_SUBWEAPON_ROWS = {
  3:  { attack: 5,  heartCost: 1,  attackElement: 32,    chainLimit: 1, invFrames: 32, stunFrames: 4,  hitboxState: 2,   hitEffect: 1 },
  11: { attack: 8,  heartCost: 1,  attackElement: 36864, chainLimit: 2, invFrames: 16, stunFrames: 4,  hitboxState: 2,   hitEffect: 1 },
  12: { attack: 40, heartCost: 20, attackElement: 4128,  chainLimit: 1, invFrames: 32, stunFrames: 4,  hitboxState: 2,   hitEffect: 1 },
  13: { attack: 60, heartCost: 0,  attackElement: 4128,  chainLimit: 1, invFrames: 24, stunFrames: 4,  hitboxState: 2,   hitEffect: 1 },
  16: { attack: 80, heartCost: 15, attackElement: 4128,  chainLimit: 1, invFrames: 32, stunFrames: 24, hitboxState: 130, hitEffect: 1 }
};
// blueprints.json rows used by this port (B_MAKE bit packing in comment).
var HOLY_CROSS_BLUEPRINT_ROWS = {
  6:  { entityId: 7,  amount: 1,  nPerCycle: 1, incParamsKind: 1, isNonCritical: 1, timerCycle: 0,  kind: 1, origin: 3, timerDelay: 8 },  // BP_SUBWPN_HOLYWATER
  7:  { entityId: 8,  amount: 1,  nPerCycle: 1, incParamsKind: 1, isNonCritical: 1, timerCycle: 0,  kind: 1, origin: 0, timerDelay: 0 },  // BP_HOLYWATER_FIRE
  40: { entityId: 35, amount: 1,  nPerCycle: 1, incParamsKind: 1, isNonCritical: 1, timerCycle: 0,  kind: 0, origin: 0, timerDelay: 0 },  // BP_HOLYWATER_GLASS
  4:  { entityId: 5,  amount: 1,  nPerCycle: 1, incParamsKind: 1, isNonCritical: 1, timerCycle: 0,  kind: 0, origin: 0, timerDelay: 0 },  // BP_EMBERS
  12: { entityId: 11, amount: 48, nPerCycle: 1, incParamsKind: 1, isNonCritical: 0, timerCycle: 6,  kind: 1, origin: 2, timerDelay: 48 }, // BP_HYDROSTORM
  13: { entityId: 13, amount: 1,  nPerCycle: 1, incParamsKind: 1, isNonCritical: 0, timerCycle: 0,  kind: 1, origin: 1, timerDelay: 0 },  // BP_CRASH_CROSS
  14: { entityId: 12, amount: 6,  nPerCycle: 1, incParamsKind: 1, isNonCritical: 1, timerCycle: 24, kind: 1, origin: 1, timerDelay: 0 },  // BP_CRASH_CROSSES_ONLY
  34: { entityId: 32, amount: 1,  nPerCycle: 1, incParamsKind: 1, isNonCritical: 1, timerCycle: 0,  kind: 0, origin: 0, timerDelay: 0 }   // BP_CRASH_CROSS_PARTICLES
};
var HOLY_CROSS_FACTORY = function (id, param) { return (id + (param << 16)) | 0; }; // common.h FACTORY
var HOLY_CROSS_FLAG = { POS_CAMERA_LOCKED: 0x08000000, HAS_PRIMS: 0x800000,
  KEEP_ALIVE_OFFCAMERA: 0x04000000, UNK_20000: 0x20000, POS_PLAYER_LOCKED: 0x40000 };
var HOLY_CROSS_DRAW = { DEFAULT: 0x00, TRANSP: 0x01, UNK02: 0x02, COLORS: 0x04,
  HIDE: 0x08, TPAGE: 0x10, TPAGE2: 0x20, UNK_40: 0x40, UNK_100: 0x100, UNK_200: 0x200 };
var HOLY_CROSS_PRIM = { NONE: 0, TILE: 1, LINE_G2: 2, G4: 3, GT4: 4 };
var HOLY_CROSS_SFX = { RIC_HOLY_WATER_ATTACK: 0x68A, CRASH_CROSS: 0x6DF,
  TELEPORT_BANG_B: 0x636, WEAPON_APPEAR: 0x62F, FIREBALL_SHOT_B: 0x661,
  RIC_HYDRO_STORM_ATTACK: 0x708, VO_RIC_HYDRO_STORM: 0x700, VO_RIC_PAIN_A: 0x701 };
var HOLY_CROSS_FADE = { NONE: 0, BLUE_TINT: 3 };
var HOLY_CROSS_PLT = { POISON: 0, CURSE: 1, T_2: 2, T_3: 3, T_4: 4, T_5: 5,
  T_6: 6, T_7: 7, T_8: 8, ATTACK: 9, T_10: 10, RUN: 11, T_12: 12,
  INVINCIBLE_SCENE: 13, INVINCIBLE: 14, AFTERIMAGE_DISABLE: 15 };
var HOLY_CROSS_PAL = { UNK_12F: 0x12F, UNK_1B0: 0x1B0, UNK_1B1: 0x1B1, UNK_FLAG: 0x8000 };
var HOLY_CROSS_PLAYER_STEP = { STAND: 0, WALK: 1, CROUCH: 2, FALL: 3, JUMP: 4,
  HIT: 10, STAND_IN_AIR: 18, HYDROSTORM: 20, SUBWPN_CRASH: 27, RUN: 25 };
// ColliderEffectFlags (game.h): polarity preserved verbatim for the adapter.
var HOLY_CROSS_EFFECT = { SOLID: 1 << 0, SIDE: 1 << 1, UNK_0800: 1 << 11,
  UNK_1000: 1 << 12, UNK_2000: 1 << 13, UNK_4000: 1 << 14, UNK_8000: 1 << 15 };

// ---------------------------------------------------------------------------
// 4. Animation / texture tables transcribed from the C files.
// ---------------------------------------------------------------------------
// --- Generated tables (gen_tables.js; do not hand-edit) ---
var HOLY_CROSS_CRASH_IMG = [0x94A5, 0x98C6, 0x9CE7, 0xA108, 0xA529, 0xA94A, 0xAD6B, 0xB18C, 0xB5AD, 0xB9CE, 0xBDEF, 0xC210, 0xC631, 0xCA52, 0xCE73, 0xD294, 0xD6B5, 0xDAD6, 0xDEF7, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xE318, 0xDEF7, 0xDAD6, 0xD6B5, 0xD294, 0xCE73, 0xCA52, 0xC631, 0xC210, 0xBDEF, 0xB9CE, 0xB5AD, 0xB18C, 0xAD6B, 0xA94A, 0xA529, 0xA108, 0x9CE7, 0x98C6, 0x94A5];
var HOLY_CROSS_UV_ANIM = [[0,80,16,80,0,96,16,96],[16,80,32,80,16,96,32,96],[112,64,128,64,112,80,128,80],[112,48,120,48,112,56,120,56],[120,48,128,48,120,56,128,56],[112,56,120,56,119,64,120,64]];
var HOLY_CROSS_GLASS_OFFSETS = [[2,-2,0,-4,0,0],[-3,-3,-1,1,2,0],[-4,-3,2,-2,-2,2],[-1,0,0,-4,3,3]];
var HOLY_CROSS_FLAME_UV = [28, 0, 28, 16, 28, 32, 28, 48, 60, 0, 60, 16, 60, 32, 60, 48];
var HOLY_CROSS_BEAM_VECS = [[-8,-32,-4,0],[8,-32,-4,0],[8,-16,-4,0],[-8,-16,-4,0],[-24,-48,4,0],[-8,-48,4,0],[-8,-32,4,0],[-24,-32,4,0],[8,-48,4,0],[24,-48,4,0],[24,-32,4,0],[8,-32,4,0],[-24,-16,4,0],[-8,-16,4,0],[-8,0,4,0],[-24,0,4,0],[8,-16,4,0],[24,-16,4,0],[24,0,4,0],[8,0,4,0],[8,-72,-4,0],[8,-72,4,0],[8,-48,-4,0],[8,0,-4,0],[8,72,4,0],[8,72,-4,0],[-24,-32,-4,0],[24,-32,-4,0],[-8,-72,4,0],[-48,-32,4,0],[-48,-16,4,0],[48,-16,4,0],[48,-32,4,0],[-8,72,4,0],[-8,-72,-4,0],[-8,-48,-4,0],[-8,0,-4,0],[-8,72,-4,0],[-24,-16,-4,0],[24,-16,-4,0],[48,-32,-4,0],[48,-16,-4,0],[-48,-32,-4,0],[-48,-16,-4,0]];
var HOLY_CROSS_BEAM_QUADS = [[0,1,2,3],[4,5,6,7],[8,9,10,11],[12,13,14,15],[16,17,18,19],[6,5,4,7],[10,9,8,11],[14,13,12,15],[18,17,16,19],[11,8,5,6],[13,6,7,12],[17,10,11,16],[19,16,13,14],[16,11,6,13],[20,21,8,22],[22,8,11,1],[2,16,19,23],[23,19,24,25],[7,6,0,26],[11,10,27,1],[8,21,28,5],[12,7,29,30],[31,32,10,17],[24,19,14,33],[5,28,34,35],[6,5,35,0],[14,13,3,36],[33,14,36,37],[3,13,12,38],[39,17,16,2],[3,2,23,36],[36,23,25,37],[34,20,22,35],[35,22,1,0],[40,32,31,41],[28,21,20,34],[30,29,42,43],[25,24,33,37],[29,7,26,42],[38,12,30,43],[10,32,40,27],[41,31,17,39],[26,0,3,38],[1,27,39,2],[42,26,38,43],[27,40,41,39],[],[]];
var HOLY_CROSS_BEAM_UV = [[56,8,16,16,13],[88,8,16,16,14],[88,8,16,16,30],[88,8,16,16,46],[88,8,16,16,62],[88,8,16,16,78],[88,8,16,16,94],[88,8,16,16,110],[88,8,16,16,126],[104,8,16,16,78],[104,8,16,16,46],[104,8,16,16,14],[104,8,16,16,110],[104,24,16,16,78],[104,48,16,16,14],[104,48,16,16,14],[104,48,16,16,14],[104,48,16,16,14],[104,48,16,16,14],[104,48,16,16,14],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[104,48,16,16,78],[56,24,16,16,15],[56,40,16,72,15],[80,32,16,24,15],[80,56,16,16,15],[112,72,8,8,15],[112,72,8,8,15],[112,72,8,8,79],[112,72,8,8,79],[80,80,24,8,15],[80,80,24,8,79],[80,80,24,8,31],[80,80,24,8,95],[104,88,16,16,15],[104,88,16,16,31],[80,88,24,16,15],[80,88,24,16,31]];
var HOLY_CROSS_CRASH_IMG_VRAM = { x: 0x0301, y: 0x01F8, w: 0x0030, h: 0x0001 };

// ---------------------------------------------------------------------------
// 5. Context (the adapter surface between this module and the host game).
//    The host supplies every callback; the module never reads globals.
//    Coordinates are screen/entity space (native entity space), y down.
// ---------------------------------------------------------------------------
function HolyCrossCreateContext(opts) {
  opts = opts || {};
  var ctx = {
    rng: opts.rng || HolyCrossMakeBiosRng(1),
    tick: opts.tick != null ? opts.tick : 0,
    playerScreenX: opts.playerScreenX != null ? opts.playerScreenX : 0,
    playerScreenY: opts.playerScreenY != null ? opts.playerScreenY : 0,
    playerFacingLeft: !!opts.playerFacingLeft,
    playerZPriority: opts.playerZPriority != null ? opts.playerZPriority : 0xA0,
    playerStep: opts.playerStep != null ? opts.playerStep : HOLY_CROSS_PLAYER_STEP.STAND,
    invincibleScene: !!opts.invincibleScene,
    useFixedBeamGTE: !!opts.useFixedBeamGTE, // S15 XS-1: opt-in retired (fixed is default); kept for backward compat, ignored by the beam.
    checkCollision: opts.checkCollision || function (x, y) {
      return { effects: 0, unk14: 0, unk18: 0, unk1C: 0 };
    },
    allocPrims: opts.allocPrims || function (kind, count, self) {
      var out = [], i;
      if (kind === 'LINE_G2' && count > 512) { return null; }
      for (i = 0; i < count; i++) {
        out.push({ x0: 0, y0: 0, x1: 0, y1: 0, x2: 0, y2: 0, x3: 0, y3: 0,
          u0: 0, v0: 0, u1: 0, v1: 0, u2: 0, v2: 0, u3: 0, v3: 0,
          r0: 0, g0: 0, b0: 0, r1: 0, g1: 0, b1: 0, r2: 0, g2: 0, b2: 0,
          r3: 0, g3: 0, b3: 0, clut: 0, tpage: 0, priority: 0, drawMode: 0, type: kind });
      }
      return out;
    },
    playSfx: opts.playSfx || function (id) {},
    setFade: opts.setFade || function (mode) {},
    setCrashLock: opts.setCrashLock || function (n) {},
    endCrash: opts.endCrash || function () {},     // g_Player.unk4E = 1
    loadImage: opts.loadImage || function (rect, data) { return true; },
    modifyAttack: opts.modifyAttack || function (atk) { return atk; }, // func_800FD664
    factoryQueue: []
  };
  ctx.spawnFactory = opts.spawnFactory || function (bpId, pack, parent) {
    ctx.factoryQueue.push({ bpId: bpId, pack: pack | 0, parent: parent });
  };
  return ctx;
}

// RicSetSubweaponParams (pl_blueprints.c:92): copy row into entity, double
// attack while PL_T_INVINCIBLE_SCENE is active, route through modifyAttack.
function HolyCrossApplySubweaponParams(self, subweaponId, invincibleScene, ctx) {
  var row = HOLY_CROSS_SUBWEAPON_ROWS[subweaponId];
  if (!row) { throw new Error('HolyCross: unknown subweapon id ' + subweaponId); }
  self.subweaponId = subweaponId;
  self.attack = invincibleScene ? row.attack * 2 : row.attack;
  if (ctx && ctx.modifyAttack) { self.attack = ctx.modifyAttack(self.attack); }
  self.attackElement = row.attackElement;
  self.hitboxState = row.hitboxState;
  self.invFrames = row.invFrames;
  self.stunFrames = row.stunFrames;
  self.hitEffect = row.hitEffect;
  return self;
}

// RicSetSpeedX (pl_utils.c:180): sign by facing.
function HolyCrossSetSpeedX(self, speedFix) {
  self.velX = self.facingLeft === 1 ? -speedFix : speedFix;
}

// ---------------------------------------------------------------------------
// 6. Entity state constructors. Every field starts zeroed (DestroyEntity
//    memsets the whole Entity; see destroy_entity.h).
// ---------------------------------------------------------------------------
function HolyCrossMakeEntity(kind) {
  var e = {
    kind: kind, entityId: 0, step: 0, params: 0, slot: -1, enemyId: -1,
    posX: HolyCrossF32(0, 0), posY: HolyCrossF32(0, 0),
    velX: 0, velY: 0, hitFlags: 0,
    hitboxWidth: 0, hitboxHeight: 0, hitboxOffX: 0, hitboxOffY: 0,
    hitboxState: 0, attack: 0, attackElement: 0, invFrames: 0, stunFrames: 0,
    hitEffect: 0, subweaponId: 0, flags: 0, facingLeft: 0, zPriority: 0,
    animSet: 0, animCurFrame: 0, unk5A: 0, palette: 0, rotate: 0,
    prims: null, primIndex: 0, dead: false,
    ext: { timer: 0, angle: 0, unk80: 0, unk82: 0, hitboxStateSaved: 0,
      subTimer: 0, unk7C: 0, unk7E: 0, unk84: 0 }
  };
  return e;
}

// ---------------------------------------------------------------------------
// 7. Holy Water vial (E007) — pl_subweapon_holywater.c:291-436.
// ---------------------------------------------------------------------------
// RicCheckHolyWaterCollision (pl_subweapon_holywater.c:220).
function HolyCrossCheckHolyWaterCollision(ctx, self, baseY, baseX) {
  var colFullSet = 0x8000 | 0x4000 | 0x2000 | 0x1000 | 0x0800 | 1;
  var colSetNo800 = 0x8000 | 0x4000 | 0x2000 | 0x1000 | 1;
  var colSet1 = 0x8000 | 0x0800 | 1;
  var colSet2 = 0x8000 | 1;
  var x = self.posX.hi + baseX, y = self.posY.hi + baseY;
  var res1 = ctx.checkCollision(x, y);
  var collEffs = res1.effects & colFullSet;
  y = y - 1 + res1.unk18;
  var res2 = ctx.checkCollision(x, y);
  var newY = baseY + (self.posY.hi + res1.unk18);
  if ((collEffs & colSet1) === 1 || (collEffs & colSet1) === (0x0800 | 1)) {
    collEffs = res2.effects & colSetNo800;
    if (!(collEffs & 1)) { HolyCrossF32SetHi(self.posY, newY); return 1; }
    if ((res2.effects & colSet2) === colSet2) {
      HolyCrossF32SetHi(self.posY, newY - 1 + res2.unk18);
      return collEffs;
    }
    return 0;
  } else if ((collEffs & colSet2) === colSet2) {
    HolyCrossF32SetHi(self.posY, newY);
    return collEffs & colSetNo800;
  }
  return 0;
}
// func_8016840C (pl_subweapon_holywater.c:264): side collision probe.
function HolyCrossHolyWaterWallCheck(ctx, self, y, x) {
  if (self.velX === 0) { return 0; }
  var c = ctx.checkCollision(self.posX.hi + x, self.posY.hi + y);
  var shift = self.velX > 0 ? HolyCrossToS16(c.unk14) : HolyCrossToS16(c.unk1C);
  if (c.effects & HOLY_CROSS_EFFECT.SIDE) {
    HolyCrossF32SetHi(self.posX, HolyCrossToS16(self.posX.hi + shift));
    HolyCrossF32SetLo(self.posX, 0);
    return 2;
  }
  return 0;
}

// Holy Water step 0 spawn params ( RicEntitySubwpnHolyWater case 0 ) is
// executed by the first HolyCrossUpdateHolyWaterVial call after creation.
function HolyCrossUpdateHolyWaterVial(ctx, self) {
  var colRes = 0, velocity, xMod;
  if (self.dead) { return false; }
  if (self.step > 2) { HolyCrossF32AddHi(self.posY, 5); }
  switch (self.step) {
    case 0: {
      self.flags = HOLY_CROSS_FLAG.POS_CAMERA_LOCKED;
      self.animSet = 0x12;
      self.animCurFrame = 0x23;
      self.zPriority = ctx.playerZPriority + 2;
      self.unk5A = 0x46;
      self.palette = HOLY_CROSS_PAL.UNK_12F | HOLY_CROSS_PAL.UNK_FLAG;
      xMod = 0; // `if (facingLeft) xMod = -xMod;` is a literal no-op
      HolyCrossF32AddHi(self.posX, xMod);
      HolyCrossF32AddHi(self.posY, -16);
      self.ext.angle = (ctx.rng.rand() & 0x7F) + 0xDC0;
      if (ctx.playerFacingLeft) { self.ext.angle = (ctx.rng.rand() & 0x7F) + 0x9C0; }
      self.velX = ((HolyCrossRcos(self.ext.angle) << 4) * 0x600) >> 8;
      self.velY = -(((HolyCrossRsin(self.ext.angle) << 4) * 0x600) >> 8);
      HolyCrossApplySubweaponParams(self, HOLY_CROSS_PLW.HOLY_WATER, ctx.invincibleScene, ctx);
      self.hitboxWidth = 4;
      self.hitboxHeight = 4;
      self.ext.unk80 = 0x200;
      self.step += 1;
      break;
    }
    case 1: {
      HolyCrossF32Add(self.posY, self.velY);
      colRes = HolyCrossCheckHolyWaterCollision(ctx, self, 0, 0);
      HolyCrossF32Add(self.posX, self.velX);
      xMod = 4;
      if (self.velX < 0) { xMod = -xMod; }
      colRes |= HolyCrossHolyWaterWallCheck(ctx, self, -7, xMod);
      if (colRes & 2) { self.velX = -self.velX; colRes = 1; }
      if ((colRes & 1) || self.hitFlags) {
        ctx.spawnFactory(HOLY_CROSS_BP.BREAK_GLASS, HOLY_CROSS_FACTORY(HOLY_CROSS_BP.BREAK_GLASS, 0), self);
        ctx.playSfx(HOLY_CROSS_SFX.RIC_HOLY_WATER_ATTACK);
        self.animSet = 0;
        self.hitboxState = 0;
        self.velX = self.velX >> 2;
        self.ext.timer = 0x50;
        self.step = 3;
      }
      break;
    }
    case 2: { // unreachable in the current C (no transition enters step 2);
      if (--self.ext.timer === 0) {
        self.velX = self.velX >> 2;
        self.ext.timer = 0x50;
        self.step++;
      }
      break;
    }
    case 3: {
      if (!(self.ext.timer & 3)) {
        ctx.spawnFactory(HOLY_CROSS_BP.HOLY_WATER_FIRE,
          HOLY_CROSS_FACTORY(HOLY_CROSS_BP.HOLY_WATER_FIRE, self.ext.unk82), self);
        self.ext.unk82 += 1;
        self.velX -= HolyCrossDdiv(self.velX, 32);
      }
      colRes = HolyCrossCheckHolyWaterCollision(ctx, self, 6, 0);
      velocity = self.velX;
      if (self.velX < 0) {
        if ((colRes & 0xF000) === 0xC000) { velocity = HolyCrossDdiv(velocity * 10, 16); }
        if ((colRes & 0xF000) === 0xD000) { velocity = HolyCrossDdiv(velocity * 13, 16); }
      }
      if (self.velX > 0) {
        if ((colRes & 0xF000) === 0x8000) { velocity = HolyCrossDdiv(velocity * 10, 16); }
        if ((colRes & 0xF000) === 0x9000) { velocity = HolyCrossDdiv(velocity * 13, 16); }
      }
      HolyCrossF32Add(self.posX, velocity);
      xMod = 4;
      if (self.velX < 0) { xMod = -xMod; }
      colRes |= HolyCrossHolyWaterWallCheck(ctx, self, -7, xMod);
      if (!(colRes & 1)) { self.velX = self.velX >> 1; self.step++; }
      break;
    }
    case 4: {
      if (!(self.ext.timer & 3)) {
        ctx.spawnFactory(HOLY_CROSS_BP.HOLY_WATER_FIRE,
          HOLY_CROSS_FACTORY(HOLY_CROSS_BP.HOLY_WATER_FIRE, self.ext.unk82), self);
        self.ext.unk82 += 1;
      }
      self.velY += HolyCrossFIX(12.0 / 128);
      if (self.velY > HolyCrossFIX(4)) { self.velY = HolyCrossFIX(4); }
      HolyCrossF32Add(self.posY, self.velY);
      colRes = HolyCrossCheckHolyWaterCollision(ctx, self, 0, 0);
      HolyCrossF32Add(self.posX, self.velX);
      xMod = 4;
      if (self.velX < 0) { xMod = -xMod; }
      colRes |= HolyCrossHolyWaterWallCheck(ctx, self, -7, xMod);
      if (colRes & 1) { self.velX = self.velX << 1; self.step--; }
      break;
    }
    case 5: { break; } // tombstone; timer still ticks below
  }
  if (self.step > 2) {
    if (--self.ext.timer < 0) { self.dead = true; return false; }
    if (self.ext.timer === 2) { self.step = 5; }
    HolyCrossF32AddHi(self.posY, -5);
    self.animCurFrame = 0;
    self.hitboxState = 0;
  }
  ctx.setCrashLock(2); // g_Player.timers[PL_T_3] = 2 (every call)
  return true;
}

// ---------------------------------------------------------------------------
// 8. Holy Water flame (E008) — pl_subweapon_holywater.c:441-584.
// ---------------------------------------------------------------------------
function HolyCrossUpdateHolyWaterFlame(ctx, self) {
  if (self.dead) { return false; }
  var variant = self.params >> 8;
  var texX = HOLY_CROSS_FLAME_UV[(ctx.tick & 7) * 2];
  var texY = HOLY_CROSS_FLAME_UV[(ctx.tick & 7) * 2 + 1];
  var sp10 = [0, 0, 0, 0, 0], sp20 = [0, 0, 0, 0, 0], xMod, angle, flameHeight, i;
  var prim;
  switch (self.step) {
    case 0: {
      var randR = (ctx.rng.rand() & 0x3F) + 0x2F;
      var randG = (ctx.rng.rand() & 0x3F) + 0x6F;
      var randB = (ctx.rng.rand() & 0x7F) + 0x6F;
      self.prims = ctx.allocPrims('GT4', 4, self);
      if (!self.prims) { self.dead = true; return false; }
      self.primIndex = 1;
      i = 0;
      while (i < self.prims.length) {
        prim = self.prims[i];
        prim.r0 = prim.r1 = prim.r2 = prim.r3 = randR;
        prim.g0 = prim.g1 = prim.g2 = prim.g3 = randG;
        prim.b0 = prim.b1 = prim.b2 = prim.b3 = randB;
        if (i === 0) {
          prim.r0 = prim.r1 = 0; prim.g0 = prim.g1 = 0; prim.b0 = prim.b1 = 0;
        }
        prim.clut = HOLY_CROSS_PAL.UNK_1B0;
        prim.tpage = 0x1A;
        prim.priority = ctx.playerZPriority + 2;
        prim.drawMode = 0x40 | 0x20 | 0x10 | 0x08 | 0x04 | 0x02 | 0x01; // 0x7F
        i++;
      }
      self.flags = self.flags | HOLY_CROSS_FLAG.POS_CAMERA_LOCKED | HOLY_CROSS_FLAG.HAS_PRIMS;
      self.ext.timer = 1;
      self.step++;
      break;
    }
    case 1: {
      if (--self.ext.timer === 0) {
        HolyCrossApplySubweaponParams(self, HOLY_CROSS_PLW.HOLY_WATER_FLAMES, ctx.invincibleScene, ctx);
        self.ext.hitboxStateSaved = self.hitboxState;
        self.hitboxWidth = 4;
        HolyCrossF32AddHi(self.posY, -10);
        ctx.spawnFactory(HOLY_CROSS_BP.EMBERS, HOLY_CROSS_FACTORY(HOLY_CROSS_BP.EMBERS, 3), self);
        HolyCrossF32AddHi(self.posY, 10);
        self.ext.timer = 0x50;
        self.ext.unk80 = (ctx.rng.rand() & 0xF) + 0x12;
        self.ext.angle = ctx.rng.rand() & 0xFFF;
        self.step++;
      }
      break;
    }
    case 2: {
      xMod = -1;
      if (self.facingLeft) { xMod = -xMod; }
      angle = self.ext.angle;
      self.ext.angle += 0xC0;
      for (i = 0; i < 4; i++) {
        sp10[i] = self.posX.hi + ((HolyCrossRsin(angle + (i * 1024)) >> 10));
      }
      sp10[4] = self.posX.hi;
      sp10[0] = self.posX.hi + xMod;
      angle = (self.ext.timer - 16) * 64 + 0xC00;
      flameHeight = (HolyCrossRsin(angle) >> 8) + self.ext.unk80;
      flameHeight = (flameHeight * 3) >> 1;
      sp20[0] = self.posY.hi - flameHeight;
      sp20[4] = self.posY.hi;
      sp20[2] = HolyCrossDdiv((sp20[0] + sp20[4]), 2);
      sp20[1] = HolyCrossDdiv((sp20[0] + sp20[2]), 2);
      sp20[3] = HolyCrossDdiv((sp20[2] + sp20[4]), 2);
      if (--self.ext.timer < 0) { self.dead = true; return false; }
      if (self.ext.timer & 3) { self.hitboxState = 0; }
      else { self.hitboxState = self.ext.hitboxStateSaved; }
      if (self.ext.timer < 0x15) { self.hitboxState = 0; }
      i = 0;
      while (i < self.prims.length) {
        prim = self.prims[i];
        if (self.ext.timer <= variant * 2 + 0x18) {
          if (prim.g0 >= 10) { prim.g0 -= 5; }
          if (prim.b0 >= 10) { prim.b0 -= 5; }
          if (prim.r0 >= 16) { prim.r0 -= 8; }
          prim.g1 = prim.g2 = prim.g3 = prim.g0;
          prim.r1 = prim.r2 = prim.r3 = prim.r0;
          prim.b1 = prim.b2 = prim.b3 = prim.b0;
        }
        prim.x0 = sp10[i] - 8; prim.x1 = sp10[i] + 8;
        prim.y0 = sp20[i]; prim.y1 = sp20[i];
        prim.x2 = sp10[i + 1] - 8; prim.x3 = sp10[i + 1] + 8;
        prim.y2 = sp20[i + 1]; prim.y3 = sp20[i + 1];
        prim.drawMode &= ~HOLY_CROSS_DRAW.HIDE;
        prim.u0 = prim.u1 = texX + 0x80 - i * 7;
        prim.u2 = prim.u3 = texX + 0x80 - ((i + 1) * 7);
        prim.v0 = prim.v2 = texY + 0x80;
        prim.v1 = prim.v3 = texY + 0x90;
        if ((sp20[4] - sp20[0]) < 7) {
          prim.drawMode |= HOLY_CROSS_DRAW.HIDE;
          self.dead = true;
          return false;
        }
        i++;
      }
      self.hitboxHeight = flameHeight >> 1;
      self.hitboxOffY = (-flameHeight) >> 1;
      break;
    }
  }
  ctx.setCrashLock(2);
  return true;
}

// ---------------------------------------------------------------------------
// 9. Holy Water glass shards (E035) — pl_subweapon_holywater.c:14-106.
// ---------------------------------------------------------------------------
function HolyCrossUpdateHolyWaterBreakGlass(ctx, self) {
  if (self.dead) { return false; }
  var sp10 = [], posX, posY, arrIndex, i;
  var prim, fake;
  switch (self.step) {
    case 0: {
      self.prims = ctx.allocPrims('GT4', 16, self);
      if (!self.prims) { self.dead = true; return false; }
      self.primIndex = 1;
      posX = self.posX.hi; posY = self.posY.hi;
      for (i = 0; i < self.prims.length; i++) {
        prim = self.prims[i];
        if (i < 8) {
          prim.fakeX = HolyCrossF32(posX, 0); prim.fakeY = HolyCrossF32(posY, 0);
          sp10[i] = { x: posX, y: posY };
          prim.velX = (ctx.rng.rand() & 0x3FFF) + HolyCrossFIX(0.25);
          if (i & 1) { prim.velX = -prim.velX; }
          // US build: PSP_RANDMASK == 0xFFFFFFFF (game.h:30-33), so the
          // mask is a NO-OP on PSX. Only the PSP/PC build masks 0x7FFF.
          prim.velY = -(((ctx.rng.rand()) * 2) + HolyCrossFIX(2.5));
          prim.drawMode = 0x08 | 0x02; // DRAW_HIDE | DRAW_UNK02
          prim.type = 1; // PRIM_TILE (alt FakePrim role)
        } else {
          prim.r0 = prim.r1 = prim.r2 = prim.r3 = (ctx.rng.rand() & 0xF) + 0x30;
          prim.b0 = prim.b1 = prim.b2 = prim.b3 = (ctx.rng.rand() & 0x7F) + 0x80;
          prim.g0 = prim.g1 = prim.g2 = prim.g3 = (ctx.rng.rand() & 0x1F) + 0x30;
          if (ctx.rng.rand() & 1) { prim.drawMode = 0x20 | 0x10 | 0x04 | 0x02 | 0x01; }
          else { prim.drawMode = 0x04 | 0x02; }
          posX = sp10[i - 8].x; posY = sp10[i - 8].y;
          prim.u0 = arrIndex = i & 3;
          var off = HOLY_CROSS_GLASS_OFFSETS[arrIndex];
          prim.x0 = posX + off[0]; prim.y0 = posY + off[1];
          prim.x1 = posX + off[2]; prim.y1 = posY + off[3];
          prim.x3 = prim.x2 = posX + off[4]; prim.y3 = prim.y2 = posY + off[5];
          prim.type = 3; // PRIM_G4
          prim.priority = ctx.playerZPriority + 2;
        }
      }
      self.flags = HOLY_CROSS_FLAG.POS_CAMERA_LOCKED | HOLY_CROSS_FLAG.HAS_PRIMS;
      self.ext.timer = 20;
      self.step++;
      break;
    }
    case 1: {
      if (--self.ext.timer === 0) { self.dead = true; return false; }
      for (i = 0; i < self.prims.length; i++) {
        prim = self.prims[i];
        if (i < 8) {
          HolyCrossF32SetHi(prim.fakeX, prim.x0);
          HolyCrossF32SetHi(prim.fakeY, prim.y0);
          HolyCrossF32Add(prim.fakeX, prim.velX);
          HolyCrossF32Add(prim.fakeY, prim.velY);
          prim.velY += HolyCrossFIX(36.0 / 128);
          sp10[i] = { x: prim.fakeX.hi, y: prim.fakeY.hi };
          prim.x0 = prim.fakeX.hi; prim.y0 = prim.fakeY.hi;
        } else {
          posX = sp10[i - 8].x; posY = sp10[i - 8].y;
          arrIndex = prim.u0;
          var off2 = HOLY_CROSS_GLASS_OFFSETS[arrIndex];
          prim.x0 = posX + off2[0]; prim.y0 = posY + off2[1];
          prim.x1 = posX + off2[2]; prim.y1 = posY + off2[3];
          prim.x3 = prim.x2 = posX + off2[4]; prim.y3 = prim.y2 = posY + off2[5];
        }
      }
      break;
    }
  }
  return true; // NOTE: E035 never sets PL_T_3 (unlike E007/E008).
}

// ---------------------------------------------------------------------------
// 10. Hydrostorm rain (E011) — pl_subweapon_holywater.c:111-217.
// ---------------------------------------------------------------------------
function HolyCrossUpdateCrashHydroStorm(ctx, self) {
  if (self.dead) { return false; }
  var primcount, line, i;
  if (self.params < 40) { primcount = 32; }
  else { primcount = 33 - (self.params - 32) * 2; }
  switch (self.step) {
    case 0: {
      self.prims = ctx.allocPrims('LINE_G2', primcount, self);
      if (!self.prims) { self.dead = true; return false; }
      self.primIndex = 1;
      HolyCrossApplySubweaponParams(self, HOLY_CROSS_PLW.HYDROSTORM, ctx.invincibleScene, ctx);
      self.flags = self.flags | HOLY_CROSS_FLAG.POS_CAMERA_LOCKED |
        HOLY_CROSS_FLAG.KEEP_ALIVE_OFFCAMERA | HOLY_CROSS_FLAG.HAS_PRIMS | HOLY_CROSS_FLAG.UNK_20000;
      self.facingLeft = 0;
      var rvx = -(HolyCrossRcos(HolyCrossROT(258.75)) * -16) * 12; // PSX branch
      var rvy = -(HolyCrossRsin(HolyCrossROT(258.75)) * 16) * 12;
      for (i = 0; i < self.prims.length; i++) {
        line = self.prims[i];
        line.r0 = 0x1F; line.g0 = 0x1F; line.b0 = 0x30;
        line.r1 = 0x3F; line.g1 = 0x50; line.b1 = 0x7F;
        line.x0 = ctx.rng.rand() & 0x1FF;
        line.x1 = line.x0;
        line.y0 = -(ctx.rng.rand() & 0xF);
        line.y1 = line.y0;
        line.px = HolyCrossF32(line.x1, 0);
        line.py = HolyCrossF32(line.y1, 0);
        line.velX = rvx;
        line.velY = rvy;
        line.timer = 0;
        line.delay = (ctx.rng.rand() & 0xF) + 12;
        if (ctx.rng.rand() & 1) { line.priority = ctx.playerZPriority + 2; }
        else { line.priority = ctx.playerZPriority - 2; }
        line.drawMode = 0x20 | 0x10 | 0x01; // DRAW_TPAGE2 | DRAW_TPAGE | DRAW_TRANSP (0x31)
        line.type = 2; // PRIM_LINE_G2
      }
      if (self.params === 1) { ctx.setFade(HOLY_CROSS_FADE.BLUE_TINT); }
      self.ext.subTimer = 0x160;
      if ((self.params < 32) && !(self.params & 3)) {
        ctx.playSfx(HOLY_CROSS_SFX.RIC_HYDRO_STORM_ATTACK);
      }
      self.step++;
      break;
    }
    case 1: {
      for (i = 0; i < self.prims.length; i++) {
        line = self.prims[i];
        if (line.timer === 0) {
          HolyCrossF32SetHi(line.px, line.x1);
          HolyCrossF32SetHi(line.py, line.y1);
          HolyCrossF32Add(line.px, line.velX);
          HolyCrossF32Add(line.py, line.velY);
          line.x1 = line.px.hi;
          line.y1 = line.py.hi;
          if (line.y1 > line.delay) {
            line.timer++;
            line.xLength = line.x0 - line.x1;
            line.yLength = line.y0 - line.y1;
          }
        } else {
          HolyCrossF32SetHi(line.px, line.x1);
          HolyCrossF32SetHi(line.py, line.y1);
          HolyCrossF32Add(line.px, line.velX);
          HolyCrossF32Add(line.py, line.velY);
          line.x1 = line.px.hi;
          line.y1 = line.py.hi;
          line.y0 = line.y1 + line.yLength;
          line.x0 = line.x1 + line.xLength;
          if (line.y0 >= 0xD8) { self.step = 2; }
        }
      }
      self.ext.subTimer++;
      break;
    }
    case 2: {
      // US build: no additional effect (unk4E=1 is HD/PSP-only, params==0x28).
      self.dead = true;
      ctx.setCrashLock(16); // C still runs the post-switch PL_T_3 line.
      return false;
    }
  }
  ctx.setCrashLock(16); // g_Player.timers[PL_T_3] = 16 (every call, incl. destroy tick)
  return true;
}

// ---------------------------------------------------------------------------
// 11. Grand Cross root (E013) — pl_subweapon_cross.c:14-123.
// ---------------------------------------------------------------------------
function HolyCrossUpdateGrandCrossRoot(ctx, self) {
  if (self.dead) { return false; }
  var psp_s4 = 3, psp_s3 = 1, left, right, prim;
  HolyCrossF32SetHi(self.posY, 0x78);            // 120, every tick
  HolyCrossF32SetHi(self.posX, ctx.playerScreenX); // every tick (line 23-24)
  switch (self.step) {
    case 0: {
      self.prims = ctx.allocPrims('GT4', 1, self);
      if (!self.prims) { self.dead = true; return false; }
      self.primIndex = 1;
      self.flags = HOLY_CROSS_FLAG.KEEP_ALIVE_OFFCAMERA | HOLY_CROSS_FLAG.HAS_PRIMS | HOLY_CROSS_FLAG.UNK_20000;
      self.ext.unk80 = 1;
      self.zPriority = 0xC2;
      HolyCrossApplySubweaponParams(self, HOLY_CROSS_PLW.CRASH_CROSS, ctx.invincibleScene, ctx);
      ctx.loadImage(HOLY_CROSS_CRASH_IMG_VRAM, HOLY_CROSS_CRASH_IMG);
      ctx.playSfx(HOLY_CROSS_SFX.CRASH_CROSS);
      ctx.playSfx(HOLY_CROSS_SFX.TELEPORT_BANG_B);
      self.step++;
      break;
    }
    case 1: {
      self.ext.unk7E = (self.ext.unk7E + psp_s4) & 0xFFFF; // f16 .val += 3
      self.ext.unk82 = (self.ext.unk82 + psp_s4 * 2) & 0xFF; // u8
      if ((self.ext.unk7E & 0xFF) >= 0x70) { // .i.lo
        ctx.spawnFactory(HOLY_CROSS_BP.CRASH_CROSSES_ONLY, HOLY_CROSS_FACTORY(HOLY_CROSS_BP.CRASH_CROSSES_ONLY, 0), self);
        ctx.spawnFactory(HOLY_CROSS_BP.CRASH_CROSS_PARTICLES, HOLY_CROSS_FACTORY(HOLY_CROSS_BP.CRASH_CROSS_PARTICLES, 0), self);
        self.step++;
      }
      break;
    }
    case 2: {
      if (ctx.tick & 1) {
        self.ext.unk7C += psp_s3;
        self.ext.unk80 = (self.ext.unk80 + psp_s3 * 2) & 0xFF;
        if (self.ext.unk80 >= 0x2C) {
          self.step++;
          self.ext.unk84 = 0x80;
        }
      }
      break;
    }
    case 3: {
      if (--self.ext.unk84 === 0) {
        ctx.setFade(HOLY_CROSS_FADE.NONE);
        left = self.posX.hi - self.ext.unk7C;
        if (left < 0) { left = 0; }
        right = self.posX.hi + self.ext.unk7C;
        if (right > 0xFF) { right = 0xFF; }
        ctx.playSfx(HOLY_CROSS_SFX.WEAPON_APPEAR);
        self.step++;
      }
      break;
    }
    case 4: {
      psp_s3 *= 3;
      left = Math.abs(self.posX.hi - 0x80);
      psp_s3 = HolyCrossDdiv(psp_s3 * (left + 0x80), 112);
      self.ext.unk7C += psp_s3;
      left = self.posX.hi - self.ext.unk7C;
      if (left < 0) { left = 0; }
      right = self.posX.hi + self.ext.unk7C;
      if (right > 0xFF) { right = 0xFF; }
      if (right - left > 0xF8) {
        ctx.endCrash(); // g_Player.unk4E = 1
        self.dead = true;
        return false;
      }
      break;
    }
  }
  self.hitboxOffY = 0;
  self.hitboxHeight = HolyCrossToS16(self.ext.unk7E);
  if (self.step === 4) {
    left = self.posX.hi - self.ext.unk7C;
    if (left < 0) { left = 0; }
    right = self.posX.hi + self.ext.unk7C;
    if (right > 0xFF) { right = 0xFF; }
    self.hitboxWidth = (right - left) >> 1;
    self.hitboxOffX = ((left + right) >> 1) - self.posX.hi;
  } else {
    self.hitboxWidth = self.ext.unk7C;
    self.hitboxOffX = 0;
  }
  prim = self.prims[0];
  prim.x0 = prim.x2 = self.posX.hi - self.ext.unk7C;
  prim.y1 = prim.y0 = self.posY.hi - HolyCrossToS16(self.ext.unk7E);
  prim.x1 = prim.x3 = prim.x0 + self.ext.unk80;
  prim.y2 = prim.y3 = prim.y0 + self.ext.unk82;
  prim.u0 = prim.u2 = 1;
  prim.u1 = prim.u3 = 0x30;
  prim.v0 = prim.v1 = prim.v2 = prim.v3 = 0xF8;
  prim.tpage = 0x11C;
  if (self.step === 4) {
    prim.x0 = prim.x2 = left;
    prim.x1 = prim.x3 = right;
  }
  prim.drawMode = 0x20 | 0x10 | 0x01;
  prim.priority = self.zPriority;
  ctx.setCrashLock(2);
  return true;
}

// ---------------------------------------------------------------------------
// 12. Crash cross particles (E032) — pl_subweapon_cross.c:458-555.
// ---------------------------------------------------------------------------
function HolyCrossUpdateCrashCrossParticles(ctx, self) {
  if (self.dead) { return false; }
  var prim, i, active, temp_s0, uvRow;
  if (self.step === 0) {
    self.prims = ctx.allocPrims('GT4', 0x20, self);
    if (!self.prims) { self.dead = true; return false; }
    self.primIndex = 1;
    self.flags = self.flags | HOLY_CROSS_FLAG.KEEP_ALIVE_OFFCAMERA | HOLY_CROSS_FLAG.HAS_PRIMS | HOLY_CROSS_FLAG.UNK_20000;
    self.ext.timer = 0xC0;
    self.step++;
    return true;
  }
  if (--self.ext.timer === 0) { self.dead = true; return false; }
  if (self.ext.timer > 8 && !(self.ext.timer & 3)) {
    for (i = 0; i < self.prims.length; i++) {
      if (self.prims[i].r0 === 0) { self.prims[i].r0 = 1; self.prims[i].r1 = 0; break; }
    }
  }
  for (i = 0; i < self.prims.length; i++) {
    prim = self.prims[i];
    if (!prim.r0) { continue; }
    if (prim.r1 === 0) {
      temp_s0 = ctx.rng.rand() & 0x3F;
      prim.g0 = (ctx.rng.rand() % 237) + 9;
      prim.g1 = 0xF0 - (ctx.rng.rand() & 0x20);
      prim.clut = HOLY_CROSS_PAL.UNK_1B0;
      prim.tpage = 0x1A;
      prim.b0 = 0;
      prim.priority = ctx.playerZPriority + temp_s0 - 0x20;
      prim.drawMode = 0x20 | 0x10 | 0x01;
      prim.g3 = ((temp_s0 & 0xFF) >> 2) + 4;
      prim.r1++;
    } else {
      prim.g1 -= prim.g3;
      if (prim.b0 >= 6 || prim.g1 < 0x18) {
        prim.drawMode = 0x08; // DRAW_HIDE (overwrite, per C)
        prim.r0 = 0;
      }
    }
    if (!prim.r0) { continue; }
    active = prim.b0 >= 3 ? 4 : 8;
    prim.x0 = prim.g0 - active;
    prim.y0 = prim.g1 - active;
    prim.x1 = prim.g0 + active;
    prim.y1 = prim.g1 - active;
    prim.x2 = prim.g0 - active;
    prim.y2 = prim.g1 + active;
    prim.x3 = prim.g0 + active;
    prim.y3 = prim.g1 + active;
    uvRow = HOLY_CROSS_UV_ANIM[prim.b0];
    prim.u0 = uvRow[0]; prim.v0 = uvRow[1];
    prim.u1 = uvRow[2]; prim.v1 = uvRow[3];
    prim.u2 = uvRow[4]; prim.v2 = uvRow[5];
    prim.u3 = uvRow[6]; prim.v3 = uvRow[7];
    if (!(ctx.tick & 1)) { prim.b0++; }
  }
  return true; // E032 never sets PL_T_3.
}

// ---------------------------------------------------------------------------
// 13. Crash cross beam (E012) — pl_crash_cross.c:114-305.
//     The 3-D projection uses an equivalent double-precision formulation of
//     the PSX GTE pipeline (RotMatrix + TransMatrix + RTPS). This is the
//     ONE approximate area in the port: see INTEGRATION.md §7.
// ---------------------------------------------------------------------------
function HolyCrossBeamProject(ctx, self, trans1, rot) {
  // Returns {prims: [{x,y,z,visible}...], origin: {x,y,z}} via doubles.
  // GTE order (libgte RotMatrix): apply RotY*RotZ*RotX to the euler angles.
  var cy = HolyCrossRcos(rot.vy) / 4096, sy = HolyCrossRsin(rot.vy) / 4096;
  var cz = HolyCrossRcos(rot.vz) / 4096, sz = HolyCrossRsin(rot.vz) / 4096;
  var cx = HolyCrossRcos(rot.vx) / 4096, sx = HolyCrossRsin(rot.vx) / 4096;
  var m = [
    [cy * cz, sx * sy * cz - cx * sz, sx * cz + cx * sy * sz],
    [cy * sz, sx * sy * sz + cx * cz, sx * sz - cx * sy * cz],
    [-sy, sx * cy, cx * cy]];
  var h = self.posX.hi, k = 120, D = 320;
  function project(v) {
    var x = m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2] + trans1.vx;
    var y = m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2] + trans1.vy;
    var z = m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] + trans1.vz;
    // RTPS approximation (PLACEHOLDER — unverified vs hardware):
    var den = z + D;
    return { x: h + D * x / den, y: k + D * y / den, z: z, rawZ: z + D };
  }
  return { project: project };
}
// C4 SOLVED fixed-point GTE (pl_crash_cross.c:257-303): integer
// RotMatrix/TransMatrix/RTPS in the spirit of libgte. S15 XS-1: this is
// now the default beam projector (useFixedBeamGTE gate retired); trig via
// data/gte_trig.json (byte-identical US rsin/rcos, HolyCrossGetTrig).
// rcos/rsin return a 12-bit fraction (4096 = 1.0, angle 0x1000 = 360deg),
// so matrix terms are kept at 12-bit scale and rotated sums are >>12.
// RTPS divide is C integer division (trunc toward zero) with
// GeomOffset(posX,120), GeomScreen 320. nclip is the GTE signed volume of
// the rotated (pre-perspective) triangle (determinant), not the 2D screen
// area. Also returns `rotated` for that. Integer arithmetic unchanged by
// XS-1; only the trig inputs became exact.
function HolyCrossBeamProjectFixed(ctx, self, trans1, rot) {
  var cy = HolyCrossRcos(rot.vy), sy = HolyCrossRsin(rot.vy);
  var cz = HolyCrossRcos(rot.vz), sz = HolyCrossRsin(rot.vz);
  var cx = HolyCrossRcos(rot.vx), sx = HolyCrossRsin(rot.vx);
  // Matrix entries at 12-bit scale (4096 = 1.0), same order as the double version
  // (RotY*RotZ*RotX). Products of three 12-bit terms divide by 4096^2; products
  // of two divide by 4096. Use Math.trunc division (JS bitwise >> would wrap
  // the three-term products to 32 bits).
  var m = [
    [Math.trunc(cy * cz / 4096), Math.trunc(sx * sy * cz / 16777216) - Math.trunc(cx * sz / 4096), Math.trunc(sx * cz / 4096) + Math.trunc(cx * sy * sz / 16777216)],
    [Math.trunc(cy * sz / 4096), Math.trunc(sx * sy * sz / 16777216) + Math.trunc(cx * cz / 4096), Math.trunc(sx * sz / 4096) - Math.trunc(cx * sy * cz / 16777216)],
    [-sy, Math.trunc(sx * cy / 4096), Math.trunc(cx * cy / 4096)]];
  var h = self.posX.hi, k = 120, D = 320;
  function rotate(v) {
    return {
      x: Math.trunc((m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2]) / 4096) + trans1.vx,
      y: Math.trunc((m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2]) / 4096) + trans1.vy,
      z: Math.trunc((m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]) / 4096) + trans1.vz,
    };
  }
  function project(v) {
    var r = rotate(v);
    var den = r.z + D;
    if (!den) { return { x: h, y: k, z: r.z, rawZ: den, rotated: r }; }
    return { x: h + Math.trunc((D * r.x) / den), y: k + Math.trunc((D * r.y) / den), z: r.z, rawZ: den, rotated: r };
  }
  function nclipVolume(a, b, c) {
    // GTE NCLIP signed volume (det of rotated triangle), sign kept; caller hides when < 0.
    var A = rotate(a), B = rotate(b), C = rotate(c);
    return A.x * (B.y * C.z - B.z * C.y) - A.y * (B.x * C.z - B.z * C.x) + A.z * (B.x * C.y - B.y * C.x);
  }
  return { project: project, rotate: rotate, nclipVolume: nclipVolume, fixed: true };
}
function HolyCrossUpdateCrashCrossBeam(ctx, self) {
  if (self.dead) { return false; }
  var prim, i, row, v0, v1, v2, v3, p0, p1, p2, p3, rot, trans1, z, nclip;
  if (self.step === 0) {
    self.prims = ctx.allocPrims('GT4', HOLY_CROSS_BEAM_UV.length, self);
    if (!self.prims) { self.dead = true; return false; }
    self.primIndex = 1;
    for (i = 0; i < self.prims.length; i++) {
      prim = self.prims[i];
      prim.tpage = 0x1C;
      prim.drawMode = HOLY_CROSS_DRAW.UNK_100 | HOLY_CROSS_DRAW.HIDE; // 0x108
    }
    HolyCrossApplySubweaponParams(self, HOLY_CROSS_PLW.CRASH_CROSS_BEAM, ctx.invincibleScene, ctx);
    self.hitboxHeight = 0x50;
    self.hitboxWidth = 0x0C;
    self.facingLeft = 0;
    HolyCrossF32SetHi(self.posY, 0x160);
    self.velY = HolyCrossFIX(-6.0);
    self.flags = HOLY_CROSS_FLAG.KEEP_ALIVE_OFFCAMERA | HOLY_CROSS_FLAG.HAS_PRIMS | HOLY_CROSS_FLAG.UNK_20000;
    self.ext.unk7C = 0;
    self.ext.unk7E = 0x400;
    ctx.playSfx(HOLY_CROSS_SFX.FIREBALL_SHOT_B);
    self.step++;
    // UV init loop (pl_crash_cross.c:157-244).
    for (i = 0; i < self.prims.length; i++) {
      prim = self.prims[i];
      row = HOLY_CROSS_BEAM_UV[i];
      prim.clut = (row[4] & 0xF) + 0x1A0;
      switch (row[4] & 0xF0) {
        case 0x10:
          prim.u0 = row[0] + row[2]; prim.v0 = row[1];
          prim.u1 = row[0]; prim.v1 = row[1];
          prim.u2 = row[0] + row[2]; prim.v2 = row[1] + row[3];
          prim.u3 = row[0]; prim.v3 = row[1] + row[3];
          break;
        case 0x20:
          prim.u0 = row[0]; prim.v0 = row[1] + row[3];
          prim.u1 = row[0] + row[2]; prim.v1 = row[1] + row[3];
          prim.u2 = row[0]; prim.v2 = row[1];
          prim.u3 = row[0] + row[2]; prim.v3 = row[1];
          break;
        case 0x30:
          prim.u0 = row[0] + row[2]; prim.v0 = row[1] + row[3];
          prim.u1 = row[0]; prim.v1 = row[1] + row[3];
          prim.u2 = row[0] + row[2]; prim.v2 = row[1];
          prim.u3 = row[0]; prim.v3 = row[1];
          break;
        case 0x40:
          prim.u3 = row[0]; prim.v3 = row[1];
          prim.u1 = row[0] + row[2]; prim.v1 = row[1];
          prim.u2 = row[0]; prim.v2 = row[1] + row[3];
          prim.u0 = row[0] + row[2]; prim.v0 = row[1] + row[3];
          break;
        case 0x50:
          prim.u3 = row[0] + row[2]; prim.v3 = row[1];
          prim.u1 = row[0]; prim.v1 = row[1];
          prim.u2 = row[0] + row[2]; prim.v2 = row[1] + row[3];
          prim.u0 = row[0]; prim.v0 = row[1] + row[3];
          break;
        case 0x60:
          prim.u3 = row[0]; prim.v3 = row[1] + row[3];
          prim.u1 = row[0] + row[2]; prim.v1 = row[1] + row[3];
          prim.u2 = row[0]; prim.v2 = row[1];
          prim.u0 = row[0] + row[2]; prim.v0 = row[1];
          break;
        case 0x70:
          prim.u3 = row[0] + row[2]; prim.v3 = row[1] + row[3];
          prim.u1 = row[0]; prim.v1 = row[1] + row[3];
          prim.u2 = row[0] + row[2]; prim.v2 = row[1];
          prim.u0 = row[0]; prim.v0 = row[1];
          break;
        default:
          prim.u0 = row[0]; prim.v0 = row[1];
          prim.u1 = row[0] + row[2]; prim.v1 = row[1];
          prim.u2 = row[0]; prim.v2 = row[1] + row[3];
          prim.u3 = row[0] + row[2]; prim.v3 = row[1] + row[3];
          break;
      }
    }
    return true; // early return: no tail on spawn tick (C `return;`)
  }
  if (self.posY.hi < -0x40) { self.dead = true; return false; }
  if (self.posY.hi < 0) { self.velY -= HolyCrossFIX(0.5); }
  HolyCrossF32Add(self.posY, self.velY);
  self.ext.unk7C += 0x60;
  self.ext.unk7E += 0x60;
  trans1 = {
    vx: -((HolyCrossRcos(self.ext.unk7C) * 0x60) >> 0xC),
    vy: self.posY.hi - 0x80,
    vz: ((HolyCrossRsin(self.ext.unk7C) * 0x60) >> 0xC) + 0x180
  };
  rot = { vx: 0, vy: self.ext.unk7E, vz: 0x40 };
  // S15 XS-1 (A8 §3.3): fixed-point GTE is now the default (useFixedBeamGTE
  // opt-in retired). Double HolyCrossBeamProject remains only as the
  // PLACEHOLDER reference for the delta probe; motion/spawn (unk7C/unk7E
  // += 0x60, rot) untouched, only recorded prim vertices use fixed integers.
  // hitboxOffX derives from prim.x0, so this can move the beam hitbox <=1.3px.
  var gte = HolyCrossBeamProjectFixed(ctx, self, trans1, rot);
  var origin = gte.project([0, 0, 0]);
  prim = self.prims[0];
  prim.x0 = Math.trunc(origin.x); prim.y0 = Math.trunc(origin.y);
  z = Math.trunc(origin.z);
  self.hitboxOffX = prim.x0 - self.posX.hi;
  self.hitboxOffY = prim.y0 - self.posY.hi;
  var quads = HOLY_CROSS_BEAM_QUADS;
  for (i = 0; i < self.prims.length; i++) {
    prim = self.prims[i];
    var q = quads[i];
    v0 = HOLY_CROSS_BEAM_VECS[q[0]];
    v1 = HOLY_CROSS_BEAM_VECS[q[1]];
    v2 = HOLY_CROSS_BEAM_VECS[q[3]]; // prim.x2 = vec[3]
    v3 = HOLY_CROSS_BEAM_VECS[q[2]]; // prim.x3 = vec[2]
    p0 = gte.project(v0); p1 = gte.project(v1); p2 = gte.project(v2); p3 = gte.project(v3);
    // nclip: fixed-point path uses the GTE signed volume of the rotated triangle
    // (pl_crash_cross.c gte_nclip/stopz); the double PLACEHOLDER keeps its 2D screen-area approximation. Both hide on < 0 (DRAW_HIDE).
    nclip = gte.fixed ? gte.nclipVolume(v0, v1, v2) : (p1.x - p0.x) * (p2.y - p0.y) - (p1.y - p0.y) * (p2.x - p0.x);
    prim.type = 4; // PRIM_GT4 (C writes prim->type = PRIM_GT4 here)
    prim.drawMode = HOLY_CROSS_DRAW.HIDE;
    if (nclip < 0) { continue; }
    prim.x0 = Math.trunc(p0.x); prim.y0 = Math.trunc(p0.y);
    prim.x1 = Math.trunc(p1.x); prim.y1 = Math.trunc(p1.y);
    prim.x2 = Math.trunc(p2.x); prim.y2 = Math.trunc(p2.y);
    prim.x3 = Math.trunc(p3.x); prim.y3 = Math.trunc(p3.y);
    prim.drawMode = HOLY_CROSS_DRAW.DEFAULT;
    if (z < 16) { prim.priority = 0x1F6; }
    else if (z > 998) { prim.priority = 0x10; }
    else { prim.priority = (0xD0 - (z - 0x50)) & 0xFFFF; }
  }
  return true; // E012 never sets PL_T_3.
}

// ---------------------------------------------------------------------------
// 14. RicEntityFactory shell (pl_blueprints.c:577-717). The factory spawns
//     blueprint children with delay/timerCycle cadence and origin rules.
//     Pool allocation is delegated to ctx.spawnEntity (integrator-owned);
//     this module supplies the reference implementation used by the test.
//     kind ranges (entity_ranges in pl_blueprints.c:568-576):
//       B_DECORATION 0x30-0x3F (reverse), B_WEAPON 0x20-0x2F,
//       B_WEAPON_UNIQUE 0x10-0x1E, B_EFFECTS 0x10-0x3F,
//       B_WEAPON_CHILDREN 0x10-0x2F.
// ---------------------------------------------------------------------------
var HOLY_CROSS_BP_RANGES = {
  0: [0x30, 0x3F], 1: [0x20, 0x2F], 2: [0x10, 0x1E], 3: [0x10, 0x3F],
  6: [0x10, 0x2F]
};
var HOLY_CROSS_ORIGIN = { DEFAULT: 0, FOLLOW_CAMERA: 1, FOLLOW_PLAYER: 2,
  WHILE_HIT: 3, WHILE_RUNNING: 4, NOT_HIT: 7, PARENT: 8, CRASH_PARTICLE: 9 };
function HolyCrossMakeFactory(bpId, pack, parent) {
  var bp = HOLY_CROSS_BLUEPRINT_ROWS[bpId];
  if (!bp) { throw new Error('HolyCross: unknown blueprint ' + bpId); }
  var fac = {
    bpId: bpId, parent: parent, step: 0, spawnIndex: 0, dead: false,
    params: pack & 0xFFF, paramsBase: ((pack & 0xFF0000) >> 8) & 0xFFFF,
    newEntityId: bp.entityId, amount: bp.amount, nPerCycle: bp.nPerCycle,
    incParamsKind: bp.incParamsKind, isNonCritical: bp.isNonCritical,
    tCycle: bp.timerCycle, kind: bp.kind, origin: bp.origin,
    delay: bp.timerDelay, posX: HolyCrossF32(0, 0), posY: HolyCrossF32(0, 0),
    facingLeft: 0, zPriority: 0
  };
  // RicCreateEntFactoryFromEntity copies the source's position/facing/z.
  if (parent) {
    fac.posX = HolyCrossF32(parent.posX.hi, parent.posX.lo);
    fac.posY = HolyCrossF32(parent.posY.hi, parent.posY.lo);
    fac.facingLeft = parent.facingLeft;
    fac.zPriority = parent.zPriority;
  }
  return fac;
}
// Advances one factory by one frame. ctx.spawnEntity(spec) must return true
// when a pool slot was claimed. Returns true while the factory is alive.
function HolyCrossTickFactory(ctx, fac, spawnEntity) {
  var bp = HOLY_CROSS_BLUEPRINT_ROWS[fac.bpId];
  var i, spec, ok;
  if (fac.dead) { return false; }
  if (fac.step === 0) {
    fac.step++;
    // The factory entity itself copies the source's position/facing/z.
    if (fac.parent) {
      fac.facingLeft = fac.parent.facingLeft;
      fac.zPriority = fac.parent.zPriority;
    }
    switch (fac.origin) {
      case HOLY_CROSS_ORIGIN.DEFAULT: break;
      case 4: case HOLY_CROSS_ORIGIN.FOLLOW_PLAYER:
      case HOLY_CROSS_ORIGIN.CRASH_PARTICLE:
      case HOLY_CROSS_ORIGIN.WHILE_HIT:
      case HOLY_CROSS_ORIGIN.NOT_HIT: {
        fac.posX = HolyCrossF32(ctx.playerScreenX, 0);
        fac.posY = HolyCrossF32(ctx.playerScreenY, 0);
        break;
      }
      case HOLY_CROSS_ORIGIN.PARENT: {
        fac.posX = HolyCrossF32(fac.parent.posX.hi, fac.parent.posX.lo);
        fac.posY = HolyCrossF32(fac.parent.posY.hi, fac.parent.posY.lo);
        break;
      }
    }
  } else {
    switch (fac.origin) {
      case HOLY_CROSS_ORIGIN.DEFAULT: break;
      case HOLY_CROSS_ORIGIN.FOLLOW_CAMERA: break;
      case HOLY_CROSS_ORIGIN.CRASH_PARTICLE:
        if (ctx.crashDone) { fac.dead = true; return false; }
        // falls through to FOLLOW_PLAYER in C
      case HOLY_CROSS_ORIGIN.FOLLOW_PLAYER: {
        fac.posX = HolyCrossF32(ctx.playerScreenX, 0);
        fac.posY = HolyCrossF32(ctx.playerScreenY, 0);
        break;
      }
      case 4: { // WHILE_RUNNING
        fac.posX = HolyCrossF32(ctx.playerScreenX, 0);
        fac.posY = HolyCrossF32(ctx.playerScreenY, 0);
        if (ctx.playerStep !== HOLY_CROSS_PLAYER_STEP.RUN) { fac.dead = true; return false; }
        break;
      }
      case HOLY_CROSS_ORIGIN.WHILE_HIT: {
        fac.posX = HolyCrossF32(ctx.playerScreenX, 0);
        fac.posY = HolyCrossF32(ctx.playerScreenY, 0);
        if (ctx.playerStep === HOLY_CROSS_PLAYER_STEP.HIT) { fac.dead = true; return false; }
        break;
      }
      case HOLY_CROSS_ORIGIN.NOT_HIT: {
        fac.posX = HolyCrossF32(ctx.playerScreenX, 0);
        fac.posY = HolyCrossF32(ctx.playerScreenY, 0);
        if (ctx.playerStep !== HOLY_CROSS_PLAYER_STEP.HIT) { fac.dead = true; return false; }
        break;
      }
      case HOLY_CROSS_ORIGIN.PARENT: {
        fac.posX = HolyCrossF32(fac.parent.posX.hi, fac.parent.posX.lo);
        fac.posY = HolyCrossF32(fac.parent.posY.hi, fac.parent.posY.lo);
        break;
      }
    }
  }
  if (fac.delay) {
    if (--fac.delay) { return true; }
    fac.delay = fac.tCycle;
  }
  for (i = 0; i < fac.nPerCycle; i++) {
    spec = {
      bpId: fac.bpId, entityId: fac.newEntityId,
      params: HolyCrossToS16(fac.paramsBase + (fac.incParamsKind ? fac.spawnIndex : i)),
      posX: HolyCrossF32(fac.posX.hi, fac.posX.lo),
      posY: HolyCrossF32(fac.posY.hi, fac.posY.lo),
      facingLeft: fac.facingLeft, zPriority: fac.zPriority, parent: fac.parent,
      kind: fac.kind
    };
    ok = spawnEntity(spec);
    if (!ok) {
      if (fac.isNonCritical === 1) { fac.dead = true; }
      else { fac.delay = fac.tCycle; }
      return true;
    }
    fac.spawnIndex++;
    if (fac.spawnIndex === fac.amount) { fac.dead = true; return false; }
  }
  fac.delay = fac.tCycle;
  return true;
}

// Factory-to-entity mapping used by the reference pool below.
function HolyCrossEntityKindForEntityId(entityId) {
  switch (entityId) {
    case 7: return 'holywater';
    case 8: return 'holyflame';
    case 35: return 'glass';
    case 11: return 'hydro';
    case 13: return 'grandroot';
    case 12: return 'beam';
    case 32: return 'particles';
    default: return null; // e.g. E005 BP_EMBERS (integrator-owned)
  }
}

// Reference minimal pool: slots, per-kind ranges, forward/reverse search,
// capacity = 16 (weapons) — mirrors RicGetFreeEntity(start,end).
function HolyCrossMakeReferencePool() {
  var occupied = {}; // slot -> true
  function rangeFor(kind) {
    var r = HOLY_CROSS_BP_RANGES[kind];
    return r ? [r[0], r[1]] : null;
  }
  return {
    occupied: occupied,
    claim: function (kind) {
      var r = rangeFor(kind);
      if (!r) { return -1; }
      var slot, i;
      if (kind === 0) { // B_DECORATION: reverse search
        for (i = r[1]; i >= r[0]; i--) { if (!occupied[i]) { occupied[i] = true; return i; } }
        return -1;
      }
      for (slot = r[0]; slot <= r[1]; slot++) {
        if (!occupied[slot]) { occupied[slot] = true; return slot; }
      }
      return -1;
    },
    free: function (slot) { occupied[slot] = false; }
  };
}

// ---------------------------------------------------------------------------
// 15. Update dispatch. The host calls the matching update once per frame in
//     entity-slot order (see INTEGRATION.md §4).
// ---------------------------------------------------------------------------
function HolyCrossUpdateEntity(ctx, self) {
  var alive;
  switch (self.kind) {
    case 'holywater': alive = HolyCrossUpdateHolyWaterVial(ctx, self); break;
    case 'holyflame': alive = HolyCrossUpdateHolyWaterFlame(ctx, self); break;
    case 'glass': alive = HolyCrossUpdateHolyWaterBreakGlass(ctx, self); break;
    case 'hydro': alive = HolyCrossUpdateCrashHydroStorm(ctx, self); break;
    case 'grandroot': alive = HolyCrossUpdateGrandCrossRoot(ctx, self); break;
    case 'beam': alive = HolyCrossUpdateCrashCrossBeam(ctx, self); break;
    case 'particles': alive = HolyCrossUpdateCrashCrossParticles(ctx, self); break;
    default: alive = true; // unimplemented kinds are integrator-owned
  }
  // C runs the update first, then the offscreen cull (RicUpdatePlayerEntities),
  // for every entity class (S15 BOUNDS-2). HolyOffscreenOobCulled itself
  // returns true when KEEP_ALIVE_OFFCAMERA is set, so the generic rule only
  // ever fires for no-KEEP kinds (E007/E008/E035); KEEP kinds
  // (E011/E013/E012/E032) survive past the box via their own bounds.
  if (alive) {
    HolyOffscreenOobCulled(ctx, self);
  }
  return alive && !self.dead;
}
// RicUpdatePlayerEntities cull (pl_blueprints.c:488-493): entities without
// FLAG_KEEP_ALIVE_OFFCAMERA die when off-screen. E007/E008/E035 lack the flag.
var HOLY_CROSS_CULL = { xMax: 288, xMin: -32, yMax: 256, yMin: -16 };
function HolyOffscreenOobCulled(ctx, self) {
  if (self.flags & HOLY_CROSS_FLAG.KEEP_ALIVE_OFFCAMERA) { return true; }
  var x = self.posX.hi, y = self.posY.hi;
  if (x > HOLY_CROSS_CULL.xMax || x < HOLY_CROSS_CULL.xMin ||
      y > HOLY_CROSS_CULL.yMax || y < HOLY_CROSS_CULL.yMin) {
    self.dead = true;
    return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// 16. Crash activation records (pl_setstep.c:322-429). The player step FSM is
//     the host's job; these helpers expose the literal part: cost, timing
//     guards, factory packs, voice SFX and player-step targets.
// ---------------------------------------------------------------------------
function HolyCrossCrashInfo(equippedSubweaponId) {
  switch (equippedSubweaponId) {
    case HOLY_CROSS_PLW.HOLY_WATER:
      return { crashId: 16, playerStep: 'PL_S_HYDROSTORM', voice: HOLY_CROSS_SFX.VO_RIC_HYDRO_STORM,
        blinkPacks: [0x40, 0x47], guardPlt3: true, freezeAfterimage: false };
    case HOLY_CROSS_PLW.CRASH_CROSS: // reached via equipped CROSS (id 4), crashId 12
      return { crashId: 12, playerStep: 'PL_S_STAND_IN_AIR', voice: HOLY_CROSS_SFX.VO_RIC_PAIN_A,
        blinkPacks: [2], guardPlt3: false, freezeAfterimage: true,
        velY: HolyCrossFIX(-4.6875) };
    default: return null;
  }
}

// ---------------------------------------------------------------------------
// 17. Exports (CommonJS when present; harmless in a classic script).
// ---------------------------------------------------------------------------
var HolyCrossPort = {
  FIX: HolyCrossFIX, FLT: HolyCrossFLT, ROT: HolyCrossROT, ddiv: HolyCrossDdiv,
  F32: HolyCrossF32, F32Val: HolyCrossF32Val, F32Add: HolyCrossF32Add,
  F32AddHi: HolyCrossF32AddHi, F32SetHi: HolyCrossF32SetHi, F32SetLo: HolyCrossF32SetLo,
  ToS16: HolyCrossToS16, ToU8: HolyCrossToU8,
  MakeBiosRng: HolyCrossMakeBiosRng, getTrig: HolyCrossGetTrig,
  Rcos: HolyCrossRcos, Rsin: HolyCrossRsin,
  E: HOLY_CROSS_E, BP: HOLY_CROSS_BP, PLW: HOLY_CROSS_PLW,
  SUBWEAPON_ROWS: HOLY_CROSS_SUBWEAPON_ROWS, BLUEPRINT_ROWS: HOLY_CROSS_BLUEPRINT_ROWS,
  FACTORY: HOLY_CROSS_FACTORY, FLAG: HOLY_CROSS_FLAG, DRAW: HOLY_CROSS_DRAW,
  PRIM: HOLY_CROSS_PRIM, SFX: HOLY_CROSS_SFX, FADE: HOLY_CROSS_FADE,
  PLT: HOLY_CROSS_PLT, PAL: HOLY_CROSS_PAL, EFFECT: HOLY_CROSS_EFFECT,
  PLAYER_STEP: HOLY_CROSS_PLAYER_STEP,
  CreateContext: HolyCrossCreateContext, ApplySubweaponParams: HolyCrossApplySubweaponParams,
  SetSpeedX: HolyCrossSetSpeedX, MakeEntity: HolyCrossMakeEntity,
  CheckHolyWaterCollision: HolyCrossCheckHolyWaterCollision,
  HolyWaterWallCheck: HolyCrossHolyWaterWallCheck,
  UpdateHolyWaterVial: HolyCrossUpdateHolyWaterVial,
  UpdateHolyWaterFlame: HolyCrossUpdateHolyWaterFlame,
  UpdateHolyWaterBreakGlass: HolyCrossUpdateHolyWaterBreakGlass,
  UpdateCrashHydroStorm: HolyCrossUpdateCrashHydroStorm,
  UpdateGrandCrossRoot: HolyCrossUpdateGrandCrossRoot,
  UpdateCrashCrossParticles: HolyCrossUpdateCrashCrossParticles,
  UpdateCrashCrossBeam: HolyCrossUpdateCrashCrossBeam,
  BeamProject: HolyCrossBeamProject, BeamProjectFixed: HolyCrossBeamProjectFixed, BeamQuads: HOLY_CROSS_BEAM_QUADS,
  MakeFactory: HolyCrossMakeFactory, TickFactory: HolyCrossTickFactory,
  MakeReferencePool: HolyCrossMakeReferencePool,
  EntityKindForEntityId: HolyCrossEntityKindForEntityId,
  UpdateEntity: HolyCrossUpdateEntity, CrashInfo: HolyCrossCrashInfo
};
if (typeof module !== 'undefined' && module.exports) { module.exports = HolyCrossPort; }

// ---- end Holy/Cross module ----
// Host adapter for HolyCrossUpdateEntity: one live scheduler (the shared
// factory above schedules spawns; this module only steps state), shared
// RNG, screen<->world collision/coordinate adapters, SFX/fade/latch
// adapters. Slope bits, GTE beam projection and vial spritebank remain
// PLACEHOLDER (module INTEGRATION.md §7); trainer solids give SOLID only.
// ---------------------------------------------------------------------------
// C3 Hydro solved helpers (extraction/C3-hydro; session9 original untouched).
// Faithful geometry (32 LINE_G2 prims/entity, 48 factory total, ROT(258.75),
// gradient r0/g0/b0 0x1F/0x1F/0x30 -> r1/g1/b1 0x3F/0x50/0x7F, delay stagger,
// step-1 two-phase, kill y0>=0xD8) is NOT changed here. Only the two FAIL
// raster items are carried: (a) BLUE_TINT fade (setFade no-op :6896) and
// (b) palette-flash white veil (:4170-4175). See HYDRO_STORM_EXTRACTION.md §5-§6
// and aesthetics/C3-hydro/PATCH.md §6-§7.
// ---------------------------------------------------------------------------
// BLUE_TINT multiply source: R*16/255=0.063, G*38/255=0.149, B*255/255=1.0.
// At full strength baseline (16.5,21.4,22.2) -> ~(1.0,3.2,22.2), matching
// native f80 (1.1,3.2,24.6) R/G crush within +-3 (B held; +3.6 mean lift is
// rain-pixel coverage, not fade). Held f80-240, recovery f270-280.
// Native PSX fade source F (src/dra/624DC.c:250-251): b0 = 0, r0 = g0 = x1
// with x1 ramping 0..0x1F. drawMode DRAW_ABSPOS|DRAW_UNK_40|DRAW_TPAGE|
// DRAW_TRANSP -> tpage bit 6 = ABR=2 subtractive (game.h:85, 4DA70.c:309-311,
// sys.c:485-492: tpage & 0x1FF). Blend: out = max(0, B - F).
const HYDRO_BLUE_TINT_F = [31, 31, 0];
const HYDRO_BLUE_TINT_RGB = HYDRO_BLUE_TINT_F; // legacy export alias
const HYDRO_BLINK_BLUE = "rgb(139,180,238)"; // legacy fallback retained for export compat; BlinkWhite draw does NOT use toggle (table-driven D_80154FBC)
const HYDRO_BLINK_PINK = "rgb(255,77,170)"; // legacy fallback retained for export compat; see hydroBlinkTint legacy note
// Fade curve as age since params==1 trigger. Capture crash at f1 triggers
// params==1 at ~f54 (factory delay-48 + one cycle-6), so absolute anchors
// onset f60 / full f80 / held f80-240 / recovery f270-280 map to ages
// 6 / 26 / 26-186 / 216-226. Piecewise-linear through those anchors.
// Exact FADE_BLUE_TINT level (src/dra/624DC.c:249-272), 0..0x1F.
// Trace (prim[2]: clut=0,x1=0,y1=0 on SetFadeMode :109-111):
//   age 0..31   : emit x1 then ++x1            -> 0,1,...,31   (32 frames)
//   age 32..193 : clut=1, y1=0xA0 counting down -> 31          (162 frames;
//                 the 0xA0 hold emits 31 on both transition frames)
//   age 194..224: clut=2, --x1 per frame        -> 30,...,0    (31 frames)
//   age >=225   : --x1 < 0 -> DRAW_HIDE                         (0)
function hydroFadeLevel(age) {
  if (!(age >= 0)) return 0;
  if (age < 32) return age;
  if (age < 194) return 31;
  if (age < 225) return 224 - age;
  return 0;
}
function hydroFadeLevelForWorld(world, tick) {
  if (!world || !world.hydroFade) return 0;
  var t = (tick === undefined ? world.tick : tick);
  return hydroFadeLevel(t - world.hydroFade.startTick);
}
function hydroFadeStrength(age) { return hydroFadeLevel(age) / 31; }
function hydroFadeStrengthForWorld(world, tick) {
  return hydroFadeLevelForWorld(world, tick) / 31;
}
// Canvas2D ABR=2 emulation. Canvas has no "B - F": "difference" is |B-F|
// (black would become (31,31,0) yellow). Use the complement identity
//   max(0, B-F) = 255 - min(255, (255-B) + F)
// as difference(white) -> lighter(F) -> difference(white). Pure composites,
// no getImageData: file:// safe, no taint. F = (level,level,0).
function hydroSubtractPixel(rgb, level) {
  return [Math.max(0, rgb[0] - level), Math.max(0, rgb[1] - level), Math.max(0, rgb[2])];
}
function drawHydroBlueTint(ctx, W, H, level, scratch) {
  if (!(level > 0)) return;
  if (level > 31) level = 31;
  if (!scratch) return;
  if (scratch.width !== W) scratch.width = W;
  if (scratch.height !== H) scratch.height = H;
  const t = scratch.getContext("2d");
  t.save();
  t.globalAlpha = 1;
  t.globalCompositeOperation = "copy";
  t.drawImage(ctx.canvas, 0, 0);              // B
  t.globalCompositeOperation = "difference";
  t.fillStyle = "#ffffff";
  t.fillRect(0, 0, W, H);                     // 255 - B
  t.globalCompositeOperation = "lighter";
  t.fillStyle = "rgb(" + level + "," + level + ",0)";
  t.fillRect(0, 0, W, H);                     // min(255, 255-B + F)
  t.globalCompositeOperation = "difference";
  t.fillStyle = "#ffffff";
  t.fillRect(0, 0, W, H);                     // max(0, B - F)
  t.restore();
  ctx.save();
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  ctx.globalAlpha = 1;
  ctx.globalCompositeOperation = "source-over";
  ctx.drawImage(scratch, 0, 0);
  ctx.restore();
}
// C4 Grand Cross unlock fade hold (V11 walk-evidence/extraction): native
// holds centre 248.0 for 9 ticks after E013 death (f246-254) then dims
// stepwise -8/channel per 2 ticks to 150.27 at f280. Keyed to
// world.grandFadeStart (E013 death tick from endCrash/hcSync), not to
// column width. Alpha is centre/255 (source-over white); 2-tick cadence
// matches the g_Timer&1 widen cadence. No overlay during f228-245
// (step-4 overdraw already PASSes whiteout); stop after delta 34.
var GRAND_CROSS_FADE_CENTRE = [248.00, 248.00, 248.00, 248.00, 248.00, 248.00, 248.00, 248.00, 248.00, 243.70, 243.70, 237.23, 237.23, 230.13, 230.13, 222.27, 222.27, 214.27, 214.27, 206.27, 206.27, 198.27, 198.27, 190.27, 190.27, 182.27, 182.27, 174.27, 174.27, 166.27, 166.27, 158.27, 158.27, 150.27, 150.27];
function grandCrossFadeAlpha(world, tick) {
  if (!world || world.grandFadeStart == null) return 0;
  var t = (tick === undefined ? world.tick : tick);
  var d = t - world.grandFadeStart;
  if (d < 0 || d >= GRAND_CROSS_FADE_CENTRE.length) return 0;
  return GRAND_CROSS_FADE_CENTRE[d] / 255;
}
// C0-blink form: alpha is blinkAlpha/0x100 (not *0.6). Silhouette is the live
// pose PNG tinted pink/blue, never a white fillRect.
// Session14: hydro 2f/4f toggle special-case REMOVED from BlinkWhite draw
// (table-driven D_80154FBC colors replace it). hydroBlinkAlpha/tint kept only
// as legacy exports; draw() no longer calls them.
function hydroBlinkAlpha(pr) {
  var k = ((pr && pr.blinkAlpha) || 0) / 0x100;
  if (!(k > 0)) return 0;
  if (k > 1) return 1;
  return k;
}
// Legacy 2-frame parity toggle (retained for API compat; NOT called by 8-quad draw).
function hydroBlinkTint(tick) {
  return (((tick >>> 1) & 1) ? HYDRO_BLINK_PINK : HYDRO_BLINK_BLUE);
}
function hcHostFor(world, pr) {
  const [sx, sy] = protoScreen(world);
  const p = world.player;
  // Holy module expects {rand(), srand(), state}; share the live stream.
  const sharedRng = {
    get state() { return world.aguneaRng.state; },
    set state(v) { world.aguneaRng.state = v >>> 0; },
    rand() { return world.aguneaRng.next(); },
    srand(s) { world.aguneaRng.seed(s); },
  };
  return HolyCrossCreateContext({
    rng: sharedRng,
    tick: world.tick,
    playerScreenX: Math.floor(p.x - sx),
    playerScreenY: Math.floor(p.y - sy),
    playerFacingLeft: p.facing < 0,
    playerZPriority: p.zPriority || 148,
    playerStep: p.state === "stun" ? HolyCrossPort.PLAYER_STEP.HIT : (p.state === "run" ? HolyCrossPort.PLAYER_STEP.RUN : HolyCrossPort.PLAYER_STEP.STAND),
    useFixedBeamGTE: !!(world && world.useFixedBeamGTE), // S15 XS-1: retired (fixed is default); kept, ignored by the beam.
    checkCollision(x, y) {
      const wx = x + sx, wy = y + sy;
      let effects = 0, unk14 = 0, unk18 = 0, unk1C = 0;
      for (const s of LEVEL.solids) {
        if (wx > s.x && wx < s.x + s.w && wy > s.y && wy < s.y + s.h) {
          effects = 1; unk14 = s.x - wx; unk18 = s.y - wy; unk1C = (s.x + s.w) - wx; break;
        }
      }
      if (!effects) unk18 = surfaceTopAt(wx, wy) - wy;
      return { effects, unk14, unk18, unk1C };
    },
    spawnFactory(bpId, pack, parent) {
      const param = ((pack >> 16) & 0xFF) || 0;
      // S15 HW-1 (A6 S3): native CreateEntFactoryFromEntity copies the live
      // parent screen pos at creation (vial step>2 includes +5, glass snap,
      // ember -10). pr.x/pr.y are last-tick synced (resting posY = surface-5)
      // and lose +5. Use the live hi (native screen coord, posY.i.hi): the
      // flame base sp20[4] = posY.hi and the native groundTop is integer 460.
      // The stale lo frac (vial 455.02) must not leak into the spawned child,
      // whose posY.lo stays dead (prims/box use hi + integer offsets).
      const gx = pr.hc.posX.hi + sx;
      const gy = pr.hc.posY.hi + sy;
      createFactory(world, bpId, { createdBy: "entity", parent: pr, x: gx, y: gy, facing: pr.facing, paramsBase: param << 8, tag: "hc" });
    },
    playSfx(id) { S(world, id); },
    setFade(mode) {
      // C3 Hydro solved: record BLUE_TINT latched by params==1 E011 step-0
      // (pl_subweapon_holywater.c:167-169 / pack :6226). Gate is faithful;
      // do not clear on NONE — recovery is curve-driven (hydroFadeStrength).
      // Original adapter ignored the scene tint entirely.
      if (mode === HOLY_CROSS_FADE.BLUE_TINT) {
        world.hydroFade = { mode: HOLY_CROSS_FADE.BLUE_TINT, startTick: world.tick };
      }
    },
    setCrashLock(n) { world.player.plT3 = n; },
    endCrash() { world.player.unk4E = 1; if (world.grandFadeStart == null) world.grandFadeStart = world.tick; },
    loadImage() {},
    modifyAttack(a) { return a; },
  });
}
function hcSpawn(world, f, params, eid) {
  const kind = { 7: "holywater", 8: "holyflame", 35: "glass", 11: "hydro", 13: "grandroot", 12: "beam", 32: "particles" }[eid];
  if (!kind) return null;
  const [sx, sy] = protoScreen(world);
  const ent = HolyCrossMakeEntity(kind);
  ent.entityId = eid; ent.params = params;
  // The factory copies the whole FIX position; later writes to .hi must
  // not erase the original fractional half (pl_blueprints.c:692–695).
  const fx = Math.round((f.x - sx) * 65536) | 0;
  const fy = Math.round((f.y - sy) * 65536) | 0;
  ent.posX = HolyCrossF32(fx >> 16, fx & 0xFFFF);
  ent.posY = HolyCrossF32(fy >> 16, fy & 0xFFFF);
  ent.facingLeft = f.facing < 0 ? 1 : 0; ent.zPriority = world.player.zPriority || 148;
  const wid = { 7: PL_W_HOLYWATER, 8: 11, 35: 135, 11: 16, 13: 12, 12: 12, 32: 132 }[eid];
  const keep = { 11: true, 13: true, 12: true, 32: true, 7: false, 8: false, 35: false }[eid];
  const pr = mkProjectile(wid, f.x, f.y, 0, 0, [0, 0], false, { entityId: eid, params, facing: f.facing, dir: f.facing, hc: ent, hcKind: kind, keepAlive: keep !== undefined ? keep : false });
  // 5087C delta (walk-evidence/N3-holy-water/PATCH.md): stash the spawn-tick
  // screen origin. Step 0 below runs at the spawn origin (no compensation
  // before spawn tick); hcUpdate compensates from this snapshot each tick.
  pr.hcLastSx = sx; pr.hcLastSy = sy;
  hcSync(world, pr);
  // Step 0 runs on the spawn frame (slot above the factory).
  HolyCrossUpdateEntity(hcHostFor(world, pr), ent);
  hcSync(world, pr);
  if (ent.dead) pr.dead = true;
  return pr;
}
function hcSync(world, pr) {
  const ent = pr.hc;
  const [sx, sy] = protoScreen(world);
  pr.x = HolyCrossF32Val(ent.posX) / 65536 + sx;
  pr.y = HolyCrossF32Val(ent.posY) / 65536 + sy;
  pr.vx = ent.velX / 65536; pr.vy = ent.velY / 65536;
  pr.step = ent.step;
  pr.box.cx = pr.x + (ent.hitboxOffX || 0); pr.box.cy = pr.y + (ent.hitboxOffY || 0);
  pr.box.halfW = ent.hitboxWidth || 0; pr.box.halfH = ent.hitboxHeight || 0;
  pr.hitboxState = ent.hitboxState || 0;
  pr.prims = ent.prims;
  // C4 SOLVED primW sync (PATCH item 1, dead primW branch): for the E013 root
  // (grandroot), forward the live GT4 extents from ent.prims[0] so the draw
  // column branch (ENT_CRASH_CROSS && pr.primW) fires. primW = x1-x0 (unk80
  // normally, right-left in step 4), primTop = y0 (120-unk7E), primH = y2-y0
  // (unk82; note y0==y1 top edge, y2==y3 bottom edge, so height is y2-y0,
  // not y1-y0 which is 0), primLeft = x0 (posX-unk7C, or clamped `left` in
  // step 4). Do NOT clamp to 96: step-4 wash needs the full 248px. Prim
  // coords are native screen coords; draw() adds protoScreen origin there.
  if (pr.hcKind === "grandroot" && ent.prims && ent.prims[0]) {
    const p0 = ent.prims[0];
    pr.primW = p0.x1 - p0.x0;
    pr.primTop = p0.y0;
    pr.primH = p0.y2 - p0.y0;
    pr.primLeft = p0.x0;
  } else if (pr.hcKind === "grandroot") {
    pr.primW = 0; pr.primTop = 0; pr.primH = 0; pr.primLeft = 0;
  }
  if (ent.dead) pr.dead = true;
  if (ent.dead && pr.hcKind === "grandroot" && world.grandFadeStart == null) world.grandFadeStart = world.tick;
}
function hcUpdate(world, pr) {
  // 5087C camera-lock compensation, BEFORE the step (src/dra/5087C.c:1519-1535,
  // 1547-1568; walk-evidence/N3-holy-water/PATCH.md rule 2). Deltas are integer
  // viewport pixels from clamped protoScreen, never player deltas; hi-only
  // (lo untouched); guarded on POS_CAMERA_LOCKED (E007/E008/E035 all set it).
  const ent = pr.hc;
  if (ent && (ent.flags & HOLY_CROSS_FLAG.POS_CAMERA_LOCKED)) {
    const [sx, sy] = protoScreen(world);
    const dSx = sx - (pr.hcLastSx ?? sx), dSy = sy - (pr.hcLastSy ?? sy);
    if (dSx !== 0) HolyCrossF32AddHi(ent.posX, -dSx);
    if (dSy !== 0) HolyCrossF32AddHi(ent.posY, -dSy);
    // DRAW_UNK02 prim-vertex shift: REQUIRED for E035 carriers (step 1 copies
    // x0/y0 into fakeX/fakeY); no-op-but-faithful for E008 (step 2 recomputes).
    if (dSx || dSy) for (const p of (ent.prims || [])) {
      if (p.drawMode & 0x02) {
        p.x0 -= dSx; p.y0 -= dSy; p.x1 -= dSx; p.y1 -= dSy;
        if (p.x2 !== undefined) { p.x2 -= dSx; p.y2 -= dSy; p.x3 -= dSx; p.y3 -= dSy; }
      }
    }
    pr.hcLastSx = sx; pr.hcLastSy = sy;
  }
  HolyCrossUpdateEntity(hcHostFor(world, pr), pr.hc);
  hcSync(world, pr);
}
// ---------------------------------------------------------------- exports
// Special moves (slide-kick D_8015577C + air D_80155788, backflip D_8015555C,
// high jump ric_anim_high_jump, blade dash ric_anim_blade_dash) are
// implemented in stepPlayer with source combos preserved and V/B direct
// shortcuts on top. Anim poses/durations/hitboxes and the velocities /
// combo timers below are catalog- and pl_main/pl_setstep/pl_steps-backed;
// remaining approximations are documented in the development notes.
if (typeof module !== "undefined" && module.exports) {
  module.exports = {
    ANIMS, HITBOX_RAW, HAND_STAND, HAND_CROUCH, WHIP_VEL,
    LEVEL, WHIP_SEGMENTS, WHIP_HITBOX, WHIP_HITBOX_BIG,
    WALK_SPEED, RUN_SPEED, SLIDE_SPEED, JUMP_VY, HIGH_JUMP_VY, GRAVITY_NORMAL, GRAVITY_JUMP_HOLD,
    SLIDE_KICK_VY, SLIDE_KICK_GRAVITY, SLIDE_KICK_TURN_SPEED,
    BACKFLIP_VY, BACKFLIP_VX, SLIDE_KICK_BOUNCE_VY,
    BLADE_DASH_SPEED, BLADE_DASH_DECEL, BLADE_DASH_AIR_POSE,
    BACKFLIP_WINDOW, HIGH_JUMP_WINDOW, BLADE_COMBO_WINDOW,
    animTotalTicks, createPlayer, createWorld, createContainers, createWhip,
    setAnim, poseOf, hitboxOf, hurtboxOf, hurtboxFor, bodyBoxOf, aabbOf, aabbOverlap,
    attackBoxOf, ATTACK_SLIDE_GROUND, ATTACK_SLIDE_KICK, ATTACK_BLADE_DASH, ATTACK_HIGH_JUMP,
    SLIDE_GROUND_POSE_MIN, SLIDE_GROUND_POSE_MAX, BLADE_DASH_ATTACK_POSE_MAX,
    SUBWEAPON_DEFS, BLUEPRINT_DEFS, SUBWEAPON_NAMES, ITEM_TO_PLW, PLW_TO_ITEM, CONTAINER_SUBWEAPON_PARAMS, CONTAINER_HITBOX,
    HITBOX_CLASS_MASK, HITBOX_NO_POSITION_TEST, HITBOX_STATE_PLAYER_CONTACT, HITBOX_STATE_NORMAL_ATTACK, HITBOX_STATE_NON_DAMAGING, HITBOX_STATE_ARMORED, HITBOX_STATE_BLEEDS, HITBOX_STATE_SOUL_STEAL, WHIP_HITBOX_STATE, SPECIAL_ATTACK_HITBOX_STATE, hitClassMatches, containerHitbox, breakContainersInBox,
    PROJECTILE_SPRITES, projectileSpriteFor, DAGGER_ROT_FILES, daggerSpriteFile,
    CRASH_CROSS_BEAM_BBOX, CRASH_CROSS_BEAM_ATLAS_FILES, crashCrossBeamAtlasFile, CRASH_CROSS_PARTICLE_FILES, crashCrossParticleForPrim, crashCrossAffineForQuad, HolyCrossBeamProjectFixed,
    crossRootFile, crossSparkFile, CROSS_SPARK_FILES, CROSS_SPARK_HALF,
    BIBLE_PAGE_BAKE_FILES, BIBLE_PAGE_BAKE_ALPHA, biblePageFileForTrail,
    createPsxRng, updateAgunea, updateLightnings, makeHitBolt, makeCrashBolt, getAguneaAngle, rcosF, rsinF, ratan2F, aguneaOrigin, aguneaScreen, aguneaTexel, drawAgunea,
    holyWaterFlameQuads, holyWaterGlassTris, drawHolyWaterPrims, hcSpawn, hcUpdate, hcSync,
    defOf, breakContainer, updatePrizes, updateProjectiles, countProjectiles, trySubweapon, tryCrash, spawnSubweapon,
    createFactory, updateFactories, spawnFactoryChild, protoScreen, screenPos, pointInSolid, offscreenKill, stopwatchPost,
    hydroFadeStrength, hydroFadeStrengthForWorld, hydroFadeLevel, hydroFadeLevelForWorld, hydroSubtractPixel, drawHydroBlueTint, hydroOnScreen, hydroScreenRect, hydroBlinkAlpha, hydroBlinkTint, HYDRO_BLUE_TINT_RGB, HYDRO_BLINK_BLUE, HYDRO_BLINK_PINK,
    D_80154FBC, D_80154F7C, D_801545B0, D_801545C4, D_801545D4, MaxAfterImages, MaxAfterImageIndex, NO_AFTERIMAGE, PAL_RICHTER,
    ricDamageReaction, ICE_PALETTE_PHASES, animatedEffectClut, ELEMENT_ICE, ELEMENT_FIRE, ELEMENT_CUT, ELEMENT_THUNDER, ELEMENT_DARK, ELEMENT_HOLY,
    PAL_FLAG, PAL_CC_BLUE_EFFECT_A,
    blinkParamsForHit, blinkParamsForDeath, spawnBlinkForParams,
    RicStepHit, RicStepDead, RicStepDeadPrologue,
    HURTBOX_CYCLE_TICKS, HURTBOX_COOLDOWN_TICKS, HURTBOX_TYPES, HURTBOX_X, HURTBOX_Y,
    HURTBOX_HALF_W, HURTBOX_H, hurtboxTypeAtTick, hurtboxAabb, createHurtboxState,
    hurtboxStatusLine, hurtboxApplyDamage, updateHurtbox, drawHurtboxWorld,
    isHurtboxEnabled, setHurtboxEnabled,
    RicSetInvincibilityFrames, func_80162E9C, func_8015CC28, enableAfterImage, DisableAfterImage, InitRicAfterImage, DrawRicAfterImage, isNoAfterimageState,
    RicEntityPlayerBlinkWhite, updateBlink, createAfterimageState, ensureAfterimage,
    blinkSpriteRect, blinkQuadsFor, blinkSilhouettePixel, blinkSubtractChannel, blinkVertexTo5,
    GRAND_CROSS_FADE_CENTRE, grandCrossFadeAlpha,
    stopwatchVisuals, stopwatchCircleSectors, stopwatchDigitSheetX, stopwatchIrisWedges,
    updateDagger, updateAxe, updateCrashAxe, updateCross, ENT_DAGGER, ENT_AXE, ENT_CRASH_AXE, ENT_CROSS, DAGGER_CRASH_OFFSETS,
    DAGGER_FIXTURE_VIEWPORT, pinDaggerWalkLeftFixture, DAGGER_ROT_FILES, daggerSpriteFile,
    AGUNEA_FIXTURE_VIEWPORT, pinAguneaWalkLeftFixture,
    ENT_BIBLE, ENT_BIBLE_TRAIL, ENT_BIBLE_CRASH, ENT_BIBLE_BEAM, updateBible, updateBibleCrash, updateBibleBeam, updateDecoration,
    handAnchor, advanceAnim, physicsStep, updateWhip, stepPlayer, doJump,
    doHighJump, doBackflip, doSlideKick, doBladeDash, applySpecialHit,
    poseUrl, neededPoses, s8,
    GAMEPAD_AXIS_DEADZONE, padButtonPressed, mapGamepadState, getFirstGamepad,
    INPUT_CODES, mapKeysToInput, pollGamepadDiag, diagLines,
    COMBO_BUFFER_WINDOW, SPECIAL_MOVES, specialMoveById, dirTokenFor,
    createComboBuffer, comboProgress, specialLegendLines, shortToken, liveComboLine,
  };
}
if (typeof document !== "undefined") {
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", initBrowser);
  else initBrowser();
}
