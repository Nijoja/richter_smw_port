#!/usr/bin/env node
"use strict";
// Extracts assets/player_sprites.bin (RSP1) from RIC.BIN.
// Usage: node tools/extract-player-sprites.cjs [--ric <RIC.BIN>] [--out <file>]
// env: SOTN_RIC, SOTN_PLAYER_SPRITES_OUT
// Format:
//   0  4  "RSP1"
//   4  2  u16 version = 1
//   6  2  u16 spriteCount = 197
//   8  2  u16 frameCount = 213
//   10 2  u16 reserved = 0
//   12 12*197 SpriteTable: u32 offset, u8 w, u8 h, i8 dx, i8 dy, u32 byteLen
//   ... 8*213 FrameTable: u16 spriteIndex, i16 pivotX, i16 pivotY, i16 clut
//   ... PixelData: concatenated packed 4bpp planes (low nibble first, w/2 bytes/row)
// xPivot = record.px + sprite.dx, yPivot = record.py + sprite.dy (pl_blueprints.c:1801-1802).
const fs = require("fs");
const path = require("path");
const crypto = require("crypto");

const ROOT = path.resolve(__dirname, "..");
const OUT_DEFAULT = path.join(ROOT, "assets", "player_sprites.bin");
const args = process.argv.slice(2);
function arg(name, def) {
  const i = args.indexOf(name);
  return i >= 0 && args[i + 1] ? args[i + 1] : def;
}
const OUT = path.resolve(arg("--out", process.env.SOTN_PLAYER_SPRITES_OUT || OUT_DEFAULT));

function firstExisting(cands) {
  for (const c of cands) if (c && fs.existsSync(c)) return c;
  return cands[0];
}
const RIC_CANDIDATES = [
  arg("--ric", null),
  process.env.SOTN_RIC,
  path.join(ROOT, "..", "..", "session_backup", "session1", "RIC.BIN"),
];
const RIC_PATH = firstExisting(RIC_CANDIDATES);
const RAM_BASE = 0x8013C000;
const SPRITE_TABLE_OFF = 0x20;
const SPRITE_COUNT = 197;
const BANK0_TABLE_OFF = 0x170AC;
const BANK0_COUNT = 213;
const BANK0_DATA_OFF = 0x17400;
const EXPECTED_LEN = 236120;
const EXPECTED_SHA = "0d7d237e3bf8af55ce978d3a434e61ee26243ad9e8b839b3bf2e2d932f23e8ab";

function sha256(buf) { return crypto.createHash("sha256").update(buf).digest("hex"); }

function main() {
  if (args.includes("--help") || args.includes("-h")) {
    console.log("usage: node tools/extract-player-sprites.cjs [--ric <RIC.BIN>] [--out <file>]");
    console.log("env: SOTN_RIC, SOTN_PLAYER_SPRITES_OUT");
    return;
  }
  if (!fs.existsSync(RIC_PATH)) { console.error("FATAL missing RIC.BIN at " + RIC_PATH); process.exit(2); }
  const ric = fs.readFileSync(RIC_PATH);
  if (ric.length !== EXPECTED_LEN) { console.error("FATAL RIC.BIN is " + ric.length + ", expected " + EXPECTED_LEN); process.exit(2); }
  const sha = sha256(ric);
  if (sha !== EXPECTED_SHA) { console.error("FATAL RIC.BIN sha256 " + sha + " != " + EXPECTED_SHA); process.exit(2); }
  console.log("RIC.BIN " + ric.length + " sha256 " + sha);

  const sprites = [];
  for (let i = 0; i < SPRITE_COUNT; i++) {
    const ptr = ric.readUInt32LE(SPRITE_TABLE_OFF + i * 4);
    const off = (ptr >>> 0) - RAM_BASE;
    if (off < 0 || off + 4 > ric.length) { console.error("FATAL sprite " + i + " ptr off " + off); process.exit(2); }
    const w = ric[off], h = ric[off + 1];
    const dx = ric.readInt8(off + 2), dy = ric.readInt8(off + 3);
    if (w <= 0 || h <= 0) { console.error("FATAL sprite " + i + " w/h " + w + "/" + h); process.exit(2); }
    if (w % 2 !== 0) { console.error("FATAL sprite " + i + " odd width " + w); process.exit(2); }
    const byteLen = (h * w) >> 1;
    if (off + 4 + byteLen > ric.length) { console.error("FATAL sprite " + i + " truncated"); process.exit(2); }
    const packed = ric.subarray(off + 4, off + 4 + byteLen);
    sprites.push({ index: i, fileOff: off, w, h, dx, dy, byteLen, packed: Buffer.from(packed) });
  }
  // monotonic + first data
  if (sprites[0].fileOff !== 0x334) { console.error("FATAL first sprite off " + sprites[0].fileOff.toString(16) + " != 0x334"); process.exit(2); }
  for (let i = 1; i < sprites.length; i++) {
    if (sprites[i].fileOff < sprites[i-1].fileOff) { console.error("FATAL sprite table non-monotonic at " + i); process.exit(2); }
  }
  console.log("sprites 197 monotonic, first data 0x334");

  const frames = [null]; // index 0 NULL dummy
  const referenced = new Set();
  for (let f = 1; f < BANK0_COUNT; f++) {
    const ptr = ric.readUInt32LE(BANK0_TABLE_OFF + f * 4);
    const off = (ptr >>> 0) - RAM_BASE;
    const expected = BANK0_DATA_OFF + (f - 1) * 8;
    if (off !== expected) { console.error("FATAL frame " + f + " record at " + off.toString(16) + ", expected " + expected.toString(16)); process.exit(2); }
    const raw = ric.readUInt16LE(off);
    const px = ric.readInt16LE(off + 2);
    const py = ric.readInt16LE(off + 4);
    const clut = ric.readInt16LE(off + 6);
    if (!(raw & 0x8000)) { console.error("FATAL frame " + f + " missing 0x8000 flag"); process.exit(2); }
    const sidx = raw & 0x7FFF;
    if (sidx >= SPRITE_COUNT) { console.error("FATAL frame " + f + " spriteIndex " + sidx); process.exit(2); }
    const sm = sprites[sidx];
    frames[f] = { spriteIndex: sidx, pivotX: px + sm.dx, pivotY: py + sm.dy, clut, recordPx: px, recordPy: py };
    referenced.add(sidx);
  }
  if (referenced.size !== SPRITE_COUNT) {
    const missing = [];
    for (let i = 0; i < SPRITE_COUNT; i++) if (!referenced.has(i)) missing.push(i);
    console.error("FATAL unreferenced sprites: " + missing.join(","));
    process.exit(2);
  }
  console.log("frames 212 valid, all 197 sprites referenced");

  // Build RSP1
  const header = Buffer.alloc(12);
  header.write("RSP1", 0, "ascii");
  header.writeUInt16LE(1, 4);
  header.writeUInt16LE(SPRITE_COUNT, 6);
  header.writeUInt16LE(BANK0_COUNT, 8);
  header.writeUInt16LE(0, 10);
  const spriteTableBytes = SPRITE_COUNT * 12;
  const frameTableBytes = BANK0_COUNT * 8;
  const pixelBase = 12 + spriteTableBytes + frameTableBytes;
  const spriteTable = Buffer.alloc(spriteTableBytes);
  let off = pixelBase;
  for (let i = 0; i < SPRITE_COUNT; i++) {
    const s = sprites[i];
    const b = i * 12;
    spriteTable.writeUInt32LE(off, b);
    spriteTable.writeUInt8(s.w, b + 4);
    spriteTable.writeUInt8(s.h, b + 5);
    spriteTable.writeInt8(s.dx, b + 6);
    spriteTable.writeInt8(s.dy, b + 7);
    spriteTable.writeUInt32LE(s.byteLen, b + 8);
    off += s.byteLen;
  }
  const frameTable = Buffer.alloc(frameTableBytes);
  for (let f = 0; f < BANK0_COUNT; f++) {
    const b = f * 8;
    if (f === 0) {
      frameTable.writeUInt16LE(0xFFFF, b);
      frameTable.writeInt16LE(0, b + 2);
      frameTable.writeInt16LE(0, b + 4);
      frameTable.writeInt16LE(0, b + 6);
    } else {
      const fr = frames[f];
      frameTable.writeUInt16LE(fr.spriteIndex, b);
      frameTable.writeInt16LE(fr.pivotX, b + 2);
      frameTable.writeInt16LE(fr.pivotY, b + 4);
      frameTable.writeInt16LE(fr.clut, b + 6);
    }
  }
  const pixelData = Buffer.concat(sprites.map((s) => s.packed));
  const out = Buffer.concat([header, spriteTable, frameTable, pixelData]);
  fs.mkdirSync(path.dirname(OUT), { recursive: true });
  fs.writeFileSync(OUT, out);
  console.log("PASS wrote " + path.relative(ROOT, OUT) + " " + out.length + " bytes (pixels " + pixelData.length + ")");
  console.log("INFO sha256 " + sha256(out));
}

main();
