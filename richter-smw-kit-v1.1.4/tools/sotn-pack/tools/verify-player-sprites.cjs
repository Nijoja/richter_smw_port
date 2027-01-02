#!/usr/bin/env node
"use strict";
// Verifies assets/player_sprites.bin (RSP1) against RIC.BIN + data/spriteframes.json.
// Requires 197/197 planes byte-identical and 212/212 frame records equal.
const fs = require("fs");
const path = require("path");
const crypto = require("crypto");

const ROOT = path.resolve(__dirname, "..");
const BIN = path.join(ROOT, "assets", "player_sprites.bin");

const args = process.argv.slice(2);
function arg(name, def) {
  const i = args.indexOf(name);
  return i >= 0 && args[i + 1] ? args[i + 1] : def;
}
if (args.includes("--help") || args.includes("-h")) {
  console.log("usage: node tools/verify-player-sprites.cjs [--ric <RIC.BIN>] [--bin <player_sprites.bin>]");
  console.log("env: SOTN_RIC, SOTN_PLAYER_SPRITES");
  return;
}
const BIN_PATH = path.resolve(arg("--bin", process.env.SOTN_PLAYER_SPRITES || BIN));

function firstExisting(cands) { for (const c of cands) if (c && fs.existsSync(c)) return c; return cands[0]; }
const RIC_CANDIDATES = [
  arg("--ric", null),
  process.env.SOTN_RIC,
  path.join(ROOT, "..", "..", "session_backup", "session1", "RIC.BIN"),
];
const RIC_PATH = firstExisting(RIC_CANDIDATES);
const SF_CANDIDATES = [
  process.env.SOTN_SPRITEFRAMES,
  path.join(ROOT, "data", "spriteframes.json"),
];
const SF_PATH = firstExisting(SF_CANDIDATES);
const RAM_BASE = 0x8013C000;
const SPRITE_TABLE_OFF = 0x20;
const SPRITE_COUNT = 197;
const BANK0_TABLE_OFF = 0x170AC;
const BANK0_COUNT = 213;
const BANK0_DATA_OFF = 0x17400;
const EXPECTED_SHA = "0d7d237e3bf8af55ce978d3a434e61ee26243ad9e8b839b3bf2e2d932f23e8ab";

let failures = 0;
function fail(msg) { failures++; console.log("FAIL " + msg); }
function pass(msg) { console.log("PASS " + msg); }

function sha(buf) { return crypto.createHash("sha256").update(buf).digest("hex"); }

if (!fs.existsSync(RIC_PATH)) { console.error("FATAL missing RIC.BIN at " + RIC_PATH); process.exit(2); }
if (!fs.existsSync(BIN_PATH)) { console.error("FATAL missing " + BIN_PATH); process.exit(2); }
const ric = fs.readFileSync(RIC_PATH);
if (ric.length !== 236120) fail("RIC len " + ric.length);
if (sha(ric) !== EXPECTED_SHA) fail("RIC sha " + sha(ric));
const bin = fs.readFileSync(BIN_PATH);
const sf = JSON.parse(fs.readFileSync(SF_PATH, "utf8"));
const sfFrames = sf.frames || sf;

if (bin.length < 12) { console.error("FATAL bin too small"); process.exit(2); }
if (bin.readUInt32LE(0) !== 0x31505352) fail("magic"); // "RSP1" LE
else pass("magic RSP1");
const ver = bin.readUInt16LE(4), sc = bin.readUInt16LE(6), fc = bin.readUInt16LE(8), res = bin.readUInt16LE(10);
if (ver !== 1) fail("version " + ver); else pass("version=1");
if (sc !== 197) fail("spriteCount " + sc); else pass("spriteCount=197");
if (fc !== 213) fail("frameCount " + fc); else pass("frameCount=213");
if (res !== 0) fail("reserved " + res);

// tables
let planesOk = 0;
const sprites = [];
for (let i = 0; i < 197; i++) {
  const b = 12 + i * 12;
  const off = bin.readUInt32LE(b);
  const w = bin.readUInt8(b + 4), h = bin.readUInt8(b + 5);
  const dx = bin.readInt8(b + 6), dy = bin.readInt8(b + 7);
  const byteLen = bin.readUInt32LE(b + 8);
  sprites.push({ off, w, h, dx, dy, byteLen });
}
for (let i = 0; i < 197; i++) {
  const ptr = ric.readUInt32LE(SPRITE_TABLE_OFF + i * 4);
  const roff = (ptr >>> 0) - RAM_BASE;
  const rw = ric[roff], rh = ric[roff + 1];
  const rdx = ric.readInt8(roff + 2), rdy = ric.readInt8(roff + 3);
  const rlen = (rh * rw) >> 1;
  const s = sprites[i];
  if (s.w !== rw || s.h !== rh || s.dx !== rdx || s.dy !== rdy || s.byteLen !== rlen) {
    fail("sprite " + i + " meta bin " + JSON.stringify(s) + " vs ric " + [rw, rh, rdx, rdy, rlen]);
    continue;
  }
  const src = ric.subarray(roff + 4, roff + 4 + rlen);
  const got = bin.subarray(s.off, s.off + s.byteLen);
  if (got.length !== src.length || !Buffer.compare(Buffer.from(got), Buffer.from(src)) === 0 ? Buffer.from(got).compare(Buffer.from(src)) !== 0 : false) {
    // simple compare
  }
  if (Buffer.compare(Buffer.from(got), Buffer.from(src)) !== 0) { fail("sprite " + i + " plane bytes differ"); continue; }
  planesOk++;
}
if (planesOk === 197) pass("planes 197/197 byte-identical");
else fail("planes " + planesOk + "/197");

let framesOk = 0;
const frameBase = 12 + 197 * 12;
for (let f = 1; f < 213; f++) {
  const b = frameBase + f * 8;
  const sidx = bin.readUInt16LE(b);
  const px = bin.readInt16LE(b + 2), py = bin.readInt16LE(b + 4), clut = bin.readInt16LE(b + 6);
  const ptr = ric.readUInt32LE(BANK0_TABLE_OFF + f * 4);
  const roff = (ptr >>> 0) - RAM_BASE;
  const raw = ric.readUInt16LE(roff);
  const rpx = ric.readInt16LE(roff + 2), rpy = ric.readInt16LE(roff + 4), rclut = ric.readInt16LE(roff + 6);
  const rsidx = raw & 0x7FFF;
  // sprite meta from RIC
  const sptr = ric.readUInt32LE(SPRITE_TABLE_OFF + rsidx * 4);
  const soff = (sptr >>> 0) - RAM_BASE;
  const sw = ric[soff], sh = ric[soff + 1], sdx = ric.readInt8(soff + 2), sdy = ric.readInt8(soff + 3);
  const expectPx = rpx + sdx, expectPy = rpy + sdy;
  if (sidx !== rsidx || px !== expectPx || py !== expectPy || clut !== rclut) {
    fail("frame " + f + " bin " + [sidx, px, py, clut] + " vs ric " + [rsidx, expectPx, expectPy, rclut]);
    continue;
  }
  const jf = sfFrames[String(f)];
  if (!jf) { fail("frame " + f + " missing in spriteframes.json"); continue; }
  if (jf.spriteIndex !== rsidx || jf.w !== sw || jf.h !== sh || jf.xPivot !== expectPx || jf.yPivot !== expectPy) {
    fail("frame " + f + " vs spriteframes.json bin " + [rsidx, sw, sh, expectPx, expectPy] + " vs json " + JSON.stringify(jf));
    continue;
  }
  framesOk++;
}
if (framesOk === 212) pass("frames 212/212 equal spriteframes.json");
else fail("frames " + framesOk + "/212");

console.log("bin " + bin.length + " bytes sha256 " + sha(bin));
console.log(failures === 0 ? "ALL PLAYER SPRITE CHECKS PASS" : "FAILURES=" + failures);
process.exit(failures === 0 ? 0 : 1);
