#!/usr/bin/env node
"use strict";
/*
 * tools/verify-whip-fire-sprites.cjs
 * ---------------------------------------------------------------------------
 * Independent verifier for assets/whip_fire/.
 *
 * Re-reads the OWNED disc, re-derives every expected byte, and asserts:
 *   - disc SHA-256, DRA/F_GAME/F_GAME2 SHA-1
 *   - DRA animset 2 has exactly 8 frames with pivot -8/-10, clut 0x170,
 *     tpage 0x68, u=64/80/96/112, v=32..48 and flag 2 on poses 2/4/6/8
 *   - F_GAME block 8 tile bytes equal the 4 unique planes in whip-fire.bin
 *   - all 8 PNG index planes equal the frames (including the native flip)
 *   - PNG palette equals the 16-word CLUT 0x170 (floor 5->8 LUT)
 *   - WFW1 binary magic/version/counts/pivots/CLUTs/rope phases
 *   - pinned SHA-256 of every emitted file matches whip-fire.json
 *
 * Usage: node tools/verify-whip-fire-sprites.cjs [--disc <path>] [--dir <assets/whip_fire>]
 *        node tools/verify-whip-fire-sprites.cjs [--disc <path>] [--bin <whip-fire.bin>]
 *
 * --disc  owned Track 1 image (or SOTN_DISC env). Relative fallback:
 *         ../../../../Game Files/Castlevania - Symphony of the Night (USA) (Track 1).bin
 * --dir   directory produced by extract-whip-fire-sprites.cjs (or SOTN_WHIPFIRE_DIR)
 * --bin   path to whip-fire.bin; its directory supplies the PNGs and JSON
 */

const fs = require("fs");
const path = require("path");
const crypto = require("crypto");
const zlib = require("zlib");

const DISC_SHA256 = "ce01203a9df93e001b88ef4c350889c19f11ffba89d20f214bdd8dec0b2d8d7c";
const DRA_SHA1 = "2eac5f7162e77416166c2511c787995488f01c37";
const F_GAME_SHA1 = "a88e8f88078fd42f7198bd6f3becbd0c798d5541";
const F_GAME2_SHA1 = "6ac1c0eb109803028e1c4f259fc539feeb6d079b";
const BIN_SHA256 = "b38e7af4168959b25f94af4c621e67494b776dd230ff766e0d357bd25acb0d5b";

function sha256(b) { return crypto.createHash("sha256").update(b).digest("hex"); }
function sha1(b) { return crypto.createHash("sha1").update(b).digest("hex"); }
let failures = 0;
function check(cond, msg) {
  if (cond) { console.log("PASS " + msg); }
  else { console.log("FAIL " + msg); failures++; }
}

// --- minimal ISO9660 (same as extractor; kept separate on purpose) ---------
const SECTOR = 2352, DATA_OFF = 24, DATA_LEN = 2048;
function sector(fd, lba) {
  const b = Buffer.alloc(SECTOR);
  fs.readSync(fd, b, 0, SECTOR, lba * SECTOR);
  return b.subarray(DATA_OFF, DATA_OFF + DATA_LEN);
}
function isoName(raw) {
  let o = "";
  for (const c of raw) o += c === 0 ? "_" : c === 1 ? "." : String.fromCharCode(c);
  return o;
}
function readDir(fd, lba, size) {
  const out = [];
  let off = 0;
  while (off < size) {
    const data = sector(fd, lba + Math.floor(off / DATA_LEN));
    let p = off % DATA_LEN;
    if (data[p] === 0) { off = (Math.floor(off / DATA_LEN) + 1) * DATA_LEN; continue; }
    const len = data[p];
    const rec = data.subarray(p, p + len);
    out.push({
      name: isoName(rec.subarray(33, 33 + rec[32])),
      lba: rec.readUInt32LE(2), size: rec.readUInt32LE(10), dir: !!(rec[25] & 2)
    });
    off += len;
  }
  return out;
}
function findFile(fd, baseName) {
  const pvd = sector(fd, 16);
  if (pvd[0] !== 1 || pvd.subarray(1, 6).toString("ascii") !== "CD001") throw new Error("not ISO9660");
  const root = readDir(fd, pvd.readUInt32LE(158), pvd.readUInt32LE(166));
  const want = baseName.toUpperCase();
  const visit = (entries, depth) => {
    for (const e of entries) {
      const nm = e.name.replace(/;\d+$/, "").toUpperCase();
      if (!e.dir && nm === want) return e;
      if (e.dir && e.name !== "." && e.name !== ".." && depth < 3) {
        const hit = visit(readDir(fd, e.lba, e.size), depth + 1);
        if (hit) return hit;
      }
    }
    return null;
  };
  const hit = visit(root, 0);
  if (!hit) throw new Error("disc: missing " + baseName);
  return hit;
}
function readFile(fd, e) {
  const out = Buffer.alloc(e.size);
  let rem = e.size, pos = e.lba, dst = 0;
  while (rem > 0) {
    const blk = sector(fd, pos);
    const n = Math.min(DATA_LEN, rem);
    blk.copy(out, dst, 0, n);
    dst += n; rem -= n; pos++;
  }
  return out;
}

// --- PNG decoder (palette, bit depth 8, filter 0/1/2/3/4) -----------------
const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = (c & 1) ? (0xedb88320 ^ (c >>> 1)) : (c >>> 1);
    t[n] = c >>> 0;
  }
  return t;
})();
function crc32(buf) {
  let c = 0xffffffff;
  for (const b of buf) c = CRC_TABLE[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}
function decodePng(buf, label) {
  if (buf.readUInt32BE(0) !== 0x89504e47) throw new Error(label + ": bad signature");
  let off = 8, w = 0, h = 0, bit = 0, color = 0, plte = null, trns = null, idat = [];
  while (off < buf.length) {
    const len = buf.readUInt32BE(off);
    const type = buf.subarray(off + 4, off + 8).toString("ascii");
    const data = buf.subarray(off + 8, off + 8 + len);
    const crc = buf.readUInt32BE(off + 8 + len);
    if (crc32(buf.subarray(off + 4, off + 8 + len)) !== crc) throw new Error(label + ": bad crc " + type);
    if (type === "IHDR") {
      w = data.readUInt32BE(0); h = data.readUInt32BE(4);
      bit = data[8]; color = data[9];
    } else if (type === "PLTE") plte = Buffer.from(data);
    else if (type === "tRNS") trns = Buffer.from(data);
    else if (type === "IDAT") idat.push(data);
    else if (type === "IEND") break;
    off += 12 + len;
  }
  if (bit !== 8 || color !== 3) throw new Error(label + ": expected 8-bit palette PNG");
  if (!plte || plte.length !== 48) throw new Error(label + ": PLTE length " + (plte && plte.length));
  const raw = zlib.inflateSync(Buffer.concat(idat));
  const stride = w;
  if (raw.length !== h * (stride + 1)) throw new Error(label + ": raw length " + raw.length);
  const px = new Uint8Array(w * h);
  let prev = new Uint8Array(stride);
  for (let y = 0; y < h; y++) {
    const ft = raw[y * (stride + 1)];
    const row = Uint8Array.from(raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1)));
    for (let x = 0; x < stride; x++) {
      const a = x > 0 ? row[x - 1] : 0;
      const b = prev[x];
      const c = x > 0 ? prev[x - 1] : 0;
      if (ft === 1) row[x] = (row[x] + a) & 0xff;
      else if (ft === 2) row[x] = (row[x] + b) & 0xff;
      else if (ft === 3) row[x] = (row[x] + ((a + b) >> 1)) & 0xff;
      else if (ft === 4) {
        const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
        const pr = (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
        row[x] = (row[x] + pr) & 0xff;
      } else if (ft !== 0) throw new Error(label + ": filter " + ft);
    }
    px.set(row, y * stride);
    prev = row;
  }
  return { w, h, px, plte, trns };
}

function main() {
  const args = process.argv.slice(2);
  function arg(name, def) {
    const i = args.indexOf(name);
    return i >= 0 && args[i + 1] ? args[i + 1] : def;
  }
  if (args.includes("--help") || args.includes("-h")) {
    console.log("usage: node tools/verify-whip-fire-sprites.cjs [--disc <track1.bin>] [--dir <dir> | --bin <whip-fire.bin>]");
    console.log("env: SOTN_DISC, SOTN_WHIPFIRE_DIR");
    return;
  }
  const disc = arg("--disc", process.env.SOTN_DISC ||
    path.resolve(__dirname, "..", "..", "..", "..", "Game Files",
      "Castlevania - Symphony of the Night (USA) (Track 1).bin"));
  const binArg = arg("--bin", null);
  const dir = binArg ? path.dirname(path.resolve(binArg)) :
    arg("--dir", process.env.SOTN_WHIPFIRE_DIR ||
      path.join(__dirname, "..", "assets", "whip_fire"));
  if (binArg && path.basename(binArg).toLowerCase() !== "whip-fire.bin") {
    console.error("FATAL --bin must point at whip-fire.bin (got " + binArg + ")");
    process.exit(2);
  }
  if (!fs.existsSync(disc)) { console.error("FATAL disc not found: " + disc + " (pass --disc or SOTN_DISC)"); process.exit(2); }

  const discBuf = fs.readFileSync(disc);
  check(sha256(discBuf) === DISC_SHA256, "disc SHA-256 " + DISC_SHA256);

  const fd = fs.openSync(disc, "r");
  let dra, fg, fg2;
  try {
    dra = readFile(fd, findFile(fd, "DRA.BIN"));
    fg = readFile(fd, findFile(fd, "F_GAME.BIN"));
    fg2 = readFile(fd, findFile(fd, "F_GAME2.BIN"));
  } finally { fs.closeSync(fd); }
  check(sha1(dra) === DRA_SHA1, "DRA.BIN SHA-1 " + DRA_SHA1);
  check(sha1(fg) === F_GAME_SHA1, "F_GAME.BIN SHA-1 " + F_GAME_SHA1);
  check(sha1(fg2) === F_GAME2_SHA1, "F_GAME2.BIN SHA-1 " + F_GAME2_SHA1);

  // Re-derive the 8 native frame records.
  const expected = [
    [0, 0, 64, 0], [0, 1, 64, 2], [1, 0, 80, 0], [1, 1, 80, 2],
    [2, 0, 96, 0], [2, 1, 96, 2], [3, 0, 112, 0], [3, 1, 112, 2]
  ];
  let frameOk = true;
  const framePlanes = [];
  for (let i = 0; i < 8; i++) {
    const pose = i + 1;
    const ptr = dra.readUInt32LE(0x2ff10 + pose * 4);
    const off = ptr - 0x800a0000;
    if (dra.readUInt16LE(off) !== 1) frameOk = false;
    const b = off + 2;
    const flags = dra.readInt16LE(b), xp = dra.readInt16LE(b + 2), yp = dra.readInt16LE(b + 4);
    const w = dra.readInt16LE(b + 6), h = dra.readInt16LE(b + 8);
    const clut = dra.readInt16LE(b + 10), tpage = dra.readInt16LE(b + 12);
    const u0 = dra.readInt16LE(b + 14), v0 = dra.readInt16LE(b + 16);
    const u1 = dra.readInt16LE(b + 18), v1 = dra.readInt16LE(b + 20);
    const [tile, flip, u, expFlags] = expected[i];
    if (flags !== expFlags || xp !== -8 || yp !== -10 || w !== 16 || h !== 16 ||
        clut !== 0x170 || tpage !== 0x68 || u0 !== u || v0 !== 32 || u1 !== u + 16 || v1 !== 48) frameOk = false;
    // re-derive pixels from F_GAME block 8
    const plane = new Uint8Array(256);
    for (let y = 0; y < 16; y++) {
      const row = 0x10000 + (32 + y) * 64 + (u >> 1);
      for (let x = 0; x < 16; x++) {
        const byte = fg[row + (x >> 1)];
        const idx = (x & 1) ? (byte >> 4) : (byte & 0x0f);
        plane[(flip ? y * 16 + 15 - x : y * 16 + x)] = idx;
      }
    }
    framePlanes.push({ pose, tile, flip, flags, plane, fileOff: off });
  }
  check(frameOk, "DRA animset 2 frames 1..8: pivot -8/-10, clut 0x170, tpage 0x68, u/v exact");

  // CLUT 0x170 from DRA 0x368D4 + rope phases.
  const flameClut = [];
  for (let i = 0; i < 16; i++) flameClut.push(dra.readUInt16LE(0x368d4 + i * 2));
  const flameClutB = [];
  for (let i = 0; i < 16; i++) flameClutB.push(dra.readUInt16LE(0x368f4 + i * 2));
  const phaseOffs = [0x36ad4, 0x36cd4, 0x36ed4, 0x370d4, 0x372d4];
  const ropePhases = phaseOffs.map((o) => {
    const a = [];
    for (let i = 0; i < 16; i++) a.push(dra.readUInt16LE(o + i * 2));
    return a;
  });

  // WFW1 binary.
  const binPath = path.join(dir, "whip-fire.bin");
  const bin = fs.readFileSync(binPath);
  check(sha256(bin) === BIN_SHA256, "whip-fire.bin SHA-256 " + BIN_SHA256);
  check(bin.subarray(0, 4).toString("ascii") === "WFW1", "WFW1 magic");
  check(bin.readUInt16LE(4) === 1, "WFW1 version 1");
  const frameCount = bin.readUInt16LE(6), tileCount = bin.readUInt16LE(8);
  check(frameCount === 8, "WFW1 frameCount 8");
  check(tileCount === 4, "WFW1 tileCount 4");
  check(bin.readUInt16LE(10) === 16 && bin.readUInt16LE(12) === 16, "WFW1 tile 16x16");
  check(bin.readUInt16LE(14) === 16, "WFW1 CLUT words 16");
  check(bin.readUInt16LE(16) === 5, "WFW1 rope phase count 5");
  check(bin.readUInt16LE(18) === 2, "WFW1 flame CLUT phase count 2");
  const flameOff = 24, flameBOff = 56, normalOff = 88, phaseOff = 120, frameOff = phaseOff + 5 * 32, tilesOff = frameOff + 8 * 16;
  check(bin.length === tilesOff + 4 * 256, "WFW1 length " + (tilesOff + 1024));
  let normalOk = true;
  for (let i = 0; i < 16; i++) {
    if (bin.readUInt16LE(normalOff + i * 2) !== fg2.readUInt16LE(0x40700 + i * 2)) normalOk = false;
  }
  check(normalOk, "WFW1 normal rope CLUT 0x138 equals F_GAME2 0x40700");
  let clutOk = true;
  for (let i = 0; i < 16; i++) {
    if (bin.readUInt16LE(flameOff + i * 2) !== flameClut[i]) clutOk = false;
    if (bin.readUInt16LE(flameBOff + i * 2) !== flameClutB[i]) clutOk = false;
  }
  check(clutOk, "WFW1 CLUT 0x170 phase A/B equals DRA 0x368D4/0x368F4");
  let phaseOk = true;
  for (let p = 0; p < 5; p++) for (let i = 0; i < 16; i++) {
    if (bin.readUInt16LE(phaseOff + (p * 16 + i) * 2) !== ropePhases[p][i]) phaseOk = false;
  }
  check(phaseOk, "WFW1 rope phases equal DRA 0x36AD4..0x372D4");
  let recOk = true;
  for (let i = 0; i < 8; i++) {
    const o = frameOff + i * 16;
    if (bin[o] !== expected[i][0] || bin[o + 1] !== expected[i][1]) recOk = false;
    if (bin.readInt8(o + 2) !== -8 || bin.readInt8(o + 3) !== -10) recOk = false;
    if (bin.readUInt16LE(o + 4) !== 0x170 || bin.readUInt16LE(o + 6) !== 0x68) recOk = false;
    if (bin[o + 8] !== expected[i][2] || bin[o + 9] !== 32) recOk = false;
    if (bin.readUInt16LE(o + 10) !== expected[i][3]) recOk = false;
    if (bin.readUInt32LE(o + 12) !== framePlanes[i].fileOff) recOk = false;
  }
  check(recOk, "WFW1 frame records (tile/flip/pivot/clut/tpage/u/v/flags/source off)");
  let tileOk = true;
  for (let i = 0; i < 4; i++) {
    const stored = bin.subarray(tilesOff + i * 256, tilesOff + (i + 1) * 256);
    // Expected unflipped tile from F_GAME.
    const row = 0x10000 + 32 * 64 + ([64, 80, 96, 112][i] >> 1);
    const exp = Buffer.alloc(256);
    for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {
      const byte = fg[row + y * 64 + (x >> 1)];
      exp[y * 16 + x] = (x & 1) ? (byte >> 4) : (byte & 0x0f);
    }
    if (!stored.equals(exp)) tileOk = false;
  }
  check(tileOk, "WFW1 4 x 256-byte index planes equal F_GAME block 8 tiles");

  // PNGs.
  const manifest = JSON.parse(fs.readFileSync(path.join(dir, "whip-fire.json"), "utf8"));
  let pngOk = true;
  for (let i = 0; i < 8; i++) {
    const file = path.join(dir, `whipFire${i}.png`);
    const png = decodePng(fs.readFileSync(file), `whipFire${i}.png`);
    if (png.w !== 16 || png.h !== 16) pngOk = false;
    // palette check (floor 5->8)
    for (let k = 0; k < 16; k++) {
      const w = flameClut[k];
      const rgb = [Math.floor((w & 31) * 255 / 31), Math.floor(((w >> 5) & 31) * 255 / 31), Math.floor(((w >> 10) & 31) * 255 / 31)];
      if (png.plte[k * 3] !== rgb[0] || png.plte[k * 3 + 1] !== rgb[1] || png.plte[k * 3 + 2] !== rgb[2]) pngOk = false;
    }
    if (png.trns && png.trns[0] !== 0) pngOk = false;
    for (let p = 0; p < 256; p++) if (png.px[p] !== framePlanes[i].plane[p]) pngOk = false;
    const rec = manifest.pngs[i];
    if (!rec || rec.sha256 !== sha256(fs.readFileSync(file))) pngOk = false;
  }
  check(pngOk, "whipFire0..7.png: 16x16 indexed, CLUT 0x170 palette, exact frame planes (native flip), pinned SHA");

  // Ember reference PNG is truecolour RGB (solid TILE_ALT has no CLUT).
  {
    const ebuf = fs.readFileSync(path.join(dir, "whip_ember_tile4x4.png"));
    let eoff = 8, ew = 0, eh = 0, ebit = 0, ecol = 0, eidat = [];
    while (eoff < ebuf.length) {
      const len = ebuf.readUInt32BE(eoff);
      const type = ebuf.subarray(eoff + 4, eoff + 8).toString("ascii");
      const data = ebuf.subarray(eoff + 8, eoff + 8 + len);
      if (type === "IHDR") { ew = data.readUInt32BE(0); eh = data.readUInt32BE(4); ebit = data[8]; ecol = data[9]; }
      else if (type === "IDAT") eidat.push(data);
      else if (type === "IEND") break;
      eoff += 12 + len;
    }
    const eraw = zlib.inflateSync(Buffer.concat(eidat));
    const e0 = eraw[1];
    check(ew === 4 && eh === 4 && ebit === 8 && ecol === 2 && eraw[0] === 0 &&
          e0 === 0xc0 && eraw[2] === 0x60 && eraw[3] === 0x00,
      "whip_ember_tile4x4.png 4x4 RGB (C0,60,00) TILE_ALT reference");
  }

  check(manifest.source.discSha256 === DISC_SHA256 && manifest.source.draBinSha1 === DRA_SHA1 &&
        manifest.source.fGameBinSha1 === F_GAME_SHA1, "whip-fire.json provenance pins disc + DRA/F_GAME");

  console.log(failures === 0 ? "RESULT PASS 0 failures" : `RESULT FAIL ${failures} failures`);
  process.exit(failures === 0 ? 0 : 1);
}

if (require.main === module) main();
module.exports = { decodePng };
