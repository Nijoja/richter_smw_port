#!/usr/bin/env node
"use strict";
/*
 * tools/extract-whip-fire-sprites.cjs
 * ---------------------------------------------------------------------------
 * Wave 3: byte-identical extraction of the native PSX flame-whip particles
 * from the OWNED US disc image. No placeholders, no hand-authored pixels.
 *
 * Proof chain (all offsets pinned to the US PSX release):
 *   pl_blueprints.c:1306-1332   anim_80154E38 = POSE(2,1..8,0), ANIMSET_DRA(2)
 *   dra.h / d_37d8.c:360-364    D_800A3B70[2] = D_800CFF10
 *   DRA.BIN 0x2FF10             frame pointer table, poses 1..8
 *   DRA.BIN 0x30020..0x300F4    frame records: count=1, pivot -8/-10, clut 0x170,
 *                               tpage record 0x68, u=64/80/96/112, v=32..48
 *   4B758.c:311-478             tpage>>2 = GPU page 0x1A => x=640,y=256, 4bpp
 *   47BB8.c:330-349             LoadStageTileset: 32 x 0x2000 blocks,
 *                               D_800AC958[8]=0x280 and i&2==0 => y=0x100
 *                               => F_GAME.BIN block 8 (0x10000) is that page
 *   F_GAME.BIN 0x10000+..       4 unique 16x16 tiles, stride 64 bytes/row
 *   d_37d8.c:155                PAL_UNK_OP3 0x1700 = D_800D68D4
 *   DRA.BIN 0x368D4             16-word CLUT 0x170 (BGR555 + STP)
 *   d_37d8.c:161-166            PAL_UNK_OP3 0x1600 = five 256-word phase tables;
 *                               first 16 words of each are the rope CLUTs.
 *
 * Outputs (under --out, default ./assets/whip_fire):
 *   whipFire0..7.png   16x16 4bpp-indexed PNGs, 16-colour CLUT 0x170
 *   whip-fire.bin      WFW1 planes + pivots/flip + source record + CLUTs
 *   whip-fire.json     provenance / hashes / source offsets
 *   whip_ember_tile4x4.png  solid TILE_ALT 4x4 reference (C0/60/00)
 *
 * Usage:
 *   node tools/extract-whip-fire-sprites.cjs [--disc <path>] [--out <dir>]
 *
 * --disc  owned Track 1 image (or SOTN_DISC env). Relative fallback:
 *         ../../../../Game Files/Castlevania - Symphony of the Night (USA) (Track 1).bin
 * --out   output directory (or SOTN_WHIPFIRE_OUT env). Default: ../assets/whip_fire
 * The disc and BIOS are read-only inputs; nothing under assets/ is touched unless
 * --out resolves there.
 */

const fs = require("fs");
const path = require("path");
const crypto = require("crypto");
const zlib = require("zlib");

const DISC_SHA256 = "ce01203a9df93e001b88ef4c350889c19f11ffba89d20f214bdd8dec0b2d8d7c";
const DRA_SHA1 = "2eac5f7162e77416166c2511c787995488f01c37";
const F_GAME_SHA1 = "a88e8f88078fd42f7198bd6f3becbd0c798d5541";
const F_GAME2_SHA1 = "6ac1c0eb109803028e1c4f259fc539feeb6d079b";

const DRA_TABLE_OFF = 0x2ff10;
const DRA_CLUT_170_OFF = 0x368d4;
const DRA_CLUT_170B_OFF = 0x368f4;
const DRA_ROPE_PHASES_OFF = [0x36ad4, 0x36cd4, 0x36ed4, 0x370d4, 0x372d4];
const F_GAME_BLOCK8_OFF = 0x10000;
const TILE_STRIDE = 64;
const TILE_U = [64, 80, 96, 112];
const TILE_V = 32;
const EXPECTED_FRAMES = [
  { pose: 1, tile: 0, flip: 0, u: 64, flags: 0, fileOff: 0x30020 },
  { pose: 2, tile: 0, flip: 1, u: 64, flags: 2, fileOff: 0x3003c },
  { pose: 3, tile: 1, flip: 0, u: 80, flags: 0, fileOff: 0x30058 },
  { pose: 4, tile: 1, flip: 1, u: 80, flags: 2, fileOff: 0x30074 },
  { pose: 5, tile: 2, flip: 0, u: 96, flags: 0, fileOff: 0x30090 },
  { pose: 6, tile: 2, flip: 1, u: 96, flags: 2, fileOff: 0x300ac },
  { pose: 7, tile: 3, flip: 0, u: 112, flags: 0, fileOff: 0x300c8 },
  { pose: 8, tile: 3, flip: 1, u: 112, flags: 2, fileOff: 0x300e4 }
];

function sha256(b) { return crypto.createHash("sha256").update(b).digest("hex"); }
function sha1(b) { return crypto.createHash("sha1").update(b).digest("hex"); }

// ---------------------------------------------------------------- ISO9660
const SECTOR = 2352;
const DATA_OFF = 24;
const DATA_LEN = 2048;

function sector(fd, lba) {
  const buf = Buffer.alloc(SECTOR);
  fs.readSync(fd, buf, 0, SECTOR, lba * SECTOR);
  return buf.subarray(DATA_OFF, DATA_OFF + DATA_LEN);
}

function isoName(raw) {
  let out = "";
  for (const c of raw) out += c === 0 ? "_" : c === 1 ? "." : String.fromCharCode(c);
  return out;
}

function readDir(fd, lba, size) {
  const out = [];
  let off = 0;
  while (off < size) {
    const data = sector(fd, lba + Math.floor(off / DATA_LEN));
    let p = off % DATA_LEN;
    while (p < DATA_LEN) {
      const len = data[p];
      if (len === 0) { off = (Math.floor(off / DATA_LEN) + 1) * DATA_LEN; break; }
      const rec = data.subarray(p, p + len);
      const flags = rec[25];
      const name = isoName(rec.subarray(33, 33 + rec[32]));
      const elba = rec.readUInt32LE(2);
      const elen = rec.readUInt32LE(10);
      out.push({ name, lba: elba, size: elen, dir: !!(flags & 2) });
      off += len;
      p += len;
    }
  }
  return out;
}

function readIsoFile(fd, entry) {
  const out = Buffer.alloc(entry.size);
  let rem = entry.size, pos = entry.lba, dst = 0;
  while (rem > 0) {
    const blk = sector(fd, pos);
    const n = Math.min(DATA_LEN, rem);
    blk.copy(out, dst, 0, n);
    dst += n; rem -= n; pos++;
  }
  return out;
}

function findIsoFile(fd, baseName) {
  const pvd = sector(fd, 16);
  if (pvd[0] !== 1 || pvd.subarray(1, 6).toString("ascii") !== "CD001") {
    throw new Error("not a PSX ISO9660 image");
  }
  const rootLba = pvd.readUInt32LE(156 + 2);
  const rootSize = pvd.readUInt32LE(156 + 10);
  const want = baseName.toUpperCase();
  const root = readDir(fd, rootLba, rootSize);
  const direct = root.find((e) => !e.dir && e.name.replace(/;\d+$/, "").toUpperCase() === want);
  if (direct) return direct;
  // One level deep (BIN/, ST/<stage>/ ...).
  for (const d of root) {
    if (!d.dir || d.name === "." || d.name === "..") continue;
    let entries;
    try { entries = readDir(fd, d.lba, d.size); } catch (e) { continue; }
    const hit = entries.find((e) => !e.dir && e.name.replace(/;\d+$/, "").toUpperCase() === want);
    if (hit) return hit;
    for (const sd of entries) {
      if (!sd.dir || sd.name === "." || sd.name === "..") continue;
      let sub;
      try { sub = readDir(fd, sd.lba, sd.size); } catch (e) { continue; }
      const hit2 = sub.find((e) => !e.dir && e.name.replace(/;\d+$/, "").toUpperCase() === want);
      if (hit2) return hit2;
    }
  }
  throw new Error("disc: missing " + baseName);
}

// --------------------------------------------------------- DRA frame table
function parseFrames(dra) {
  const frames = [];
  for (const exp of EXPECTED_FRAMES) {
    const ptr = dra.readUInt32LE(DRA_TABLE_OFF + exp.pose * 4);
    const off = ptr - 0x800a0000;
    if (off !== exp.fileOff) {
      throw new Error(`DRA pose ${exp.pose}: record off 0x${off.toString(16)} != 0x${exp.fileOff.toString(16)}`);
    }
    const count = dra.readUInt16LE(off);
    if (count !== 1) throw new Error("DRA pose " + exp.pose + ": part count " + count);
    const base = off + 2;
    const flags = dra.readInt16LE(base);
    const xp = dra.readInt16LE(base + 2);
    const yp = dra.readInt16LE(base + 4);
    const w = dra.readInt16LE(base + 6);
    const h = dra.readInt16LE(base + 8);
    const clut = dra.readInt16LE(base + 10);
    const tpage = dra.readInt16LE(base + 12);
    const u0 = dra.readInt16LE(base + 14);
    const v0 = dra.readInt16LE(base + 16);
    const u1 = dra.readInt16LE(base + 18);
    const v1 = dra.readInt16LE(base + 20);
    if (flags !== exp.flags) throw new Error(`pose ${exp.pose}: flags ${flags}`);
    if (xp !== -8 || yp !== -10) throw new Error(`pose ${exp.pose}: pivot ${xp},${yp}`);
    if (w !== 16 || h !== 16) throw new Error(`pose ${exp.pose}: size ${w}x${h}`);
    if (clut !== 0x170) throw new Error(`pose ${exp.pose}: clut 0x${clut.toString(16)}`);
    if (tpage !== 0x68) throw new Error(`pose ${exp.pose}: tpage 0x${tpage.toString(16)}`);
    if (u0 !== exp.u || v0 !== TILE_V || u1 - u0 !== 16 || v1 - v0 !== 16) {
      throw new Error(`pose ${exp.pose}: uv ${u0},${v0}..${u1},${v1}`);
    }
    frames.push({ ...exp, xp, yp, w, h, clut, tpage, u0, v0, u1, v1 });
  }
  return frames;
}

// --------------------------------------------------------- tile extraction
function extractTile(fg, frame) {
  const plane = new Uint8Array(16 * 16);
  for (let y = 0; y < 16; y++) {
    const row = F_GAME_BLOCK8_OFF + (TILE_V + y) * TILE_STRIDE + (frame.u >> 1);
    for (let x = 0; x < 16; x++) {
      const byte = fg[row + (x >> 1)];
      let idx = (x & 1) ? (byte >> 4) : (byte & 0x0f);
      if (frame.flip) {
        // Native GT4 with frameFlags bit 1 mirrors the quad (4B758.c:437-467).
        plane[y * 16 + (15 - x)] = idx;
      } else {
        plane[y * 16 + x] = idx;
      }
    }
  }
  return plane;
}

// ------------------------------------------------------------------ PNG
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
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length, 0);
  const td = Buffer.concat([Buffer.from(type, "ascii"), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td), 0);
  return Buffer.concat([len, td, crc]);
}
function writeIndexedPng(file, plane, w, h, clutWords) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8; ihdr[9] = 3; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  const plte = Buffer.alloc(16 * 3);
  for (let i = 0; i < 16; i++) {
    const word = clutWords[i];
    const r5 = word & 31, g5 = (word >> 5) & 31, b5 = (word >> 10) & 31;
    plte[i * 3] = Math.floor(r5 * 255 / 31);
    plte[i * 3 + 1] = Math.floor(g5 * 255 / 31);
    plte[i * 3 + 2] = Math.floor(b5 * 255 / 31);
  }
  const trns = Buffer.from([0]); // palette index 0 transparent, rest opaque
  const raw = Buffer.alloc(h * (w + 1));
  for (let y = 0; y < h; y++) {
    raw[y * (w + 1)] = 0;
    raw.set(plane.subarray(y * w, y * w + w), y * (w + 1) + 1);
  }
  const idat = zlib.deflateSync(raw, { level: 9 });
  const png = Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr), chunk("PLTE", plte), chunk("tRNS", trns),
    chunk("IDAT", idat), chunk("IEND", Buffer.alloc(0))
  ]);
  fs.writeFileSync(file, png);
  return png;
}
function writeSolidPng(file, w, h, rgb) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  const raw = Buffer.alloc(h * (w * 3 + 1));
  for (let y = 0; y < h; y++) {
    raw[y * (w * 3 + 1)] = 0;
    for (let x = 0; x < w; x++) {
      const o = y * (w * 3 + 1) + 1 + x * 3;
      raw[o] = rgb[0]; raw[o + 1] = rgb[1]; raw[o + 2] = rgb[2];
    }
  }
  const png = Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr), chunk("IDAT", zlib.deflateSync(raw, { level: 9 })),
    chunk("IEND", Buffer.alloc(0))
  ]);
  fs.writeFileSync(file, png);
  return png;
}

// ------------------------------------------------------------ WFW1 binary
function buildBinary(frames, tilePlanes, flameCluts, normalClut, ropePhases) {
  const header = Buffer.alloc(24);
  header.write("WFW1", 0, "ascii");
  header.writeUInt16LE(1, 4);
  header.writeUInt16LE(frames.length, 6);
  header.writeUInt16LE(4, 8);
  header.writeUInt16LE(16, 10);
  header.writeUInt16LE(16, 12);
  header.writeUInt16LE(16, 14);
  header.writeUInt16LE(ropePhases.length, 16);
  header.writeUInt16LE(flameCluts.length, 18);
  header.writeUInt32LE(0, 20);
  const fc = Buffer.alloc(flameCluts.length * 16 * 2);
  flameCluts.forEach((cl, pi) => {
    for (let i = 0; i < 16; i++) fc.writeUInt16LE(cl[i], (pi * 16 + i) * 2);
  });
  const nc = Buffer.alloc(16 * 2);
  for (let i = 0; i < 16; i++) nc.writeUInt16LE(normalClut[i], i * 2);
  const rp = Buffer.alloc(16 * 2 * ropePhases.length);
  ropePhases.forEach((ph, pi) => {
    for (let i = 0; i < 16; i++) rp.writeUInt16LE(ph[i], (pi * 16 + i) * 2);
  });
  const fr = Buffer.alloc(16 * frames.length);
  frames.forEach((f, i) => {
    const o = i * 16;
    fr[o] = f.tile;
    fr[o + 1] = f.flip;
    fr.writeInt8(-8, o + 2);
    fr.writeInt8(-10, o + 3);
    fr.writeUInt16LE(f.clut, o + 4);
    fr.writeUInt16LE(f.tpage, o + 6);
    fr[o + 8] = f.u0;
    fr[o + 9] = f.v0;
    fr.writeUInt16LE(f.flags, o + 10);
    fr.writeUInt32LE(f.fileOff, o + 12);
  });
  const tiles = Buffer.concat(tilePlanes.map((p) => Buffer.from(p)));
  return Buffer.concat([header, fc, nc, rp, fr, tiles]);
}

function main() {
  const args = process.argv.slice(2);
  function arg(name, def) {
    const i = args.indexOf(name);
    return i >= 0 && args[i + 1] ? args[i + 1] : def;
  }
  if (args.includes("--help") || args.includes("-h")) {
    console.log("usage: node tools/extract-whip-fire-sprites.cjs [--disc <track1.bin>] [--out <dir>]");
    console.log("env: SOTN_DISC, SOTN_WHIPFIRE_OUT");
    return;
  }
  const disc = arg("--disc", process.env.SOTN_DISC ||
    path.resolve(__dirname, "..", "..", "..", "..", "Game Files",
      "Castlevania - Symphony of the Night (USA) (Track 1).bin"));
  const outDir = arg("--out", process.env.SOTN_WHIPFIRE_OUT ||
    path.join(__dirname, "..", "assets", "whip_fire"));
  fs.mkdirSync(outDir, { recursive: true });

  if (!fs.existsSync(disc)) { console.error("FATAL disc not found: " + disc); process.exit(2); }
  const discBuf = fs.readFileSync(disc);
  const discSha = sha256(discBuf);
  if (discSha !== DISC_SHA256) {
    console.error("FATAL disc sha256 " + discSha + " != " + DISC_SHA256); process.exit(2);
  }
  console.log("PASS disc sha256 " + discSha + " (" + discBuf.length + " bytes)");

  const fd = fs.openSync(disc, "r");
  let dra, fg, fg2;
  try {
    dra = readIsoFile(fd, findIsoFile(fd, "DRA.BIN"));
    fg = readIsoFile(fd, findIsoFile(fd, "F_GAME.BIN"));
    fg2 = readIsoFile(fd, findIsoFile(fd, "F_GAME2.BIN"));
  } finally { fs.closeSync(fd); }
  if (sha1(dra) !== DRA_SHA1) { console.error("FATAL DRA.BIN sha1 " + sha1(dra)); process.exit(2); }
  if (sha1(fg) !== F_GAME_SHA1) { console.error("FATAL F_GAME.BIN sha1 " + sha1(fg)); process.exit(2); }
  if (sha1(fg2) !== F_GAME2_SHA1) { console.error("FATAL F_GAME2.BIN sha1 " + sha1(fg2)); process.exit(2); }
  console.log("PASS DRA.BIN sha1 " + DRA_SHA1 + " (" + dra.length + " bytes)");
  console.log("PASS F_GAME.BIN sha1 " + F_GAME_SHA1 + " (" + fg.length + " bytes)");
  console.log("PASS F_GAME2.BIN sha1 " + F_GAME2_SHA1 + " (" + fg2.length + " bytes)");

  const frames = parseFrames(dra);
  console.log("PASS DRA animset 2 frames 1..8: pivot -8/-10, clut 0x170, tpage 0x68, u=64/80/96/112 v=32");

  const block8 = fg.subarray(F_GAME_BLOCK8_OFF, F_GAME_BLOCK8_OFF + 0x2000);
  const block8b = fg2.subarray(F_GAME_BLOCK8_OFF, F_GAME_BLOCK8_OFF + 0x2000);
  if (!block8.equals(block8b)) { console.error("FATAL F_GAME/F_GAME2 block 8 differ"); process.exit(2); }
  console.log("PASS F_GAME.BIN/F_GAME2.BIN block 8 identical sha256 " + sha256(block8));

  // Unique tiles (unflipped); frames 2/4/6/8 use the same tile mirrored.
  const unique = [];
  for (let i = 0; i < 4; i++) unique.push(extractTile(fg, { u: TILE_U[i], flip: 0 }));
  const planes = frames.map((f) => extractTile(fg, f));

  const flameClut = [];
  for (let i = 0; i < 16; i++) flameClut.push(dra.readUInt16LE(DRA_CLUT_170_OFF + i * 2));
  const flameClutB = [];
  for (let i = 0; i < 16; i++) flameClutB.push(dra.readUInt16LE(DRA_CLUT_170B_OFF + i * 2));
  const flameCluts = [flameClut, flameClutB];
  const normalClut = [];
  for (let i = 0; i < 16; i++) normalClut.push(fg2.readUInt16LE(0x40700 + i * 2));
  // Proves the normal rope CLUT 0x138 is the F_GAME2 palette block (indices
  // 10..15 = WHIP_GRAY_TO_INDEX ramp 0x21/4A/73/9C/C6/EF -> 1084/2529/39CE/4E73/6318/77BD).
  const expectedRamp = [0x1084, 0x2529, 0x39ce, 0x4e73, 0x6318, 0x77bd];
  for (let i = 0; i < 6; i++) {
    if (normalClut[10 + i] !== expectedRamp[i]) {
      console.error("FATAL normal CLUT 0x138 ramp index " + (10 + i) + " = 0x" + normalClut[10 + i].toString(16));
      process.exit(2);
    }
  }
  console.log("PASS normal rope CLUT 0x138 F_GAME2 0x40700 (gray ramp 1084/2529/39CE/4E73/6318/77BD at 10..15)");
  const ropePhases = DRA_ROPE_PHASES_OFF.map((off) => {
    const ph = [];
    for (let i = 0; i < 16; i++) ph.push(dra.readUInt16LE(off + i * 2));
    return ph;
  });
  // Wave 2 engine constants must match the disc bytes.
  const EXPECT_WORDS = [
    [0x0000,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df],
    [0x0000,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f],
    [0x0000,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e],
    [0x0000,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d],
    [0x0000,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d,0x921d,0x969e,0xaf5f,0xd7df,0x819d]
  ];
  for (let p = 0; p < 5; p++) {
    for (let i = 0; i < 16; i++) {
      if (ropePhases[p][i] !== EXPECT_WORDS[p][i]) {
        console.error(`FATAL rope phase ${p} word ${i} 0x${ropePhases[p][i].toString(16)} != 0x${EXPECT_WORDS[p][i].toString(16)}`);
        process.exit(2);
      }
    }
  }
  console.log("PASS CLUT 0x170 A/B DRA 0x368D4/0x368F4 + five 0x160 rope phase CLUTs match disc bytes");

  const bin = buildBinary(frames, unique, flameCluts, normalClut, ropePhases);
  const binPath = path.join(outDir, "whip-fire.bin");
  fs.writeFileSync(binPath, bin);
  const pngs = [];
  for (let i = 0; i < 8; i++) {
    const p = path.join(outDir, `whipFire${i}.png`);
    const png = writeIndexedPng(p, planes[i], 16, 16, flameClut);
    pngs.push({ file: path.basename(p), bytes: png.length, sha256: sha256(png), planeSha256: sha256(Buffer.from(planes[i])) });
  }
  const emberPng = writeSolidPng(path.join(outDir, "whip_ember_tile4x4.png"), 4, 4, [0xc0, 0x60, 0x00]);
  console.log("PASS ember TILE_ALT reference 4x4 #C06000 (solid, additive) sha256 " + sha256(emberPng));

  const manifest = {
    schemaVersion: 1,
    source: {
      disc: path.basename(disc),
      discSha256: DISC_SHA256,
      draBinSha1: DRA_SHA1,
      fGameBinSha1: F_GAME_SHA1,
      fGame2BinSha1: F_GAME2_SHA1,
      draTableOff: "0x2FF10",
      draClutOff: "0x368D4",
      fGameBlock8Off: "0x10000",
      fGameBlock8Sha256: sha256(block8)
    },
    native: {
      blueprint: "BP_20 (RicEntityFlame, entity 19), pl_blueprints.c:1306-1332",
      anim: "anim_80154E38 POSE(2,1..8,0) = 8 frames x 2 ticks, life 16",
      animSet: "ANIMSET_DRA(2) -> D_800A3B70[2] = D_800CFF10",
      sprite: "16x16, pivot -8,-10, CLUT 0x170, tpage 0x68 -> GPU page 0x1A (640,256)",
      draw: "RenderEntities 4B758.c:311-478, no blendMode, opaque GT4, z PLAYER+4",
      embers: "BP_EMBERS (entity 5) variant 0: 8x TILE_ALT 4x4 RGB C0/60/00, drawMode 0x0033 (TRANSP|TPAGE|TPAGE2 = additive), priority PLAYER+3, -6/channel/tick, despawn r<8"
    },
    frames: frames.map((f, i) => ({
      index: i, pose: f.pose, tile: f.tile, flip: f.flip,
      pivotX: -8, pivotY: -10, clut: "0x170", tpage: "0x68",
      u0: f.u0, v0: f.v0, u1: f.u1, v1: f.v1,
      frameFlags: f.flags, draFileOff: "0x" + f.fileOff.toString(16).toUpperCase(),
      planeSha256: sha256(Buffer.from(planes[i]))
    })),
    tiles: unique.map((p, i) => ({ index: i, u: TILE_U[i], v: TILE_V, planeSha256: sha256(Buffer.from(p)) })),
    flameCluts: flameCluts.map((cl) => cl.map((w) => "0x" + w.toString(16).padStart(4, "0"))),
    flameClutPhaseRule: "phase = ((g_GameTimer >> 2) + 1) & 1; A=DRA 0x368D4, B=DRA 0x368F4 (runtime probe f183 = B)",
    normalClut: normalClut.map((w) => "0x" + w.toString(16).padStart(4, "0")),
    normalClutSource: "F_GAME2.BIN 0x40700 (palette 0x138)",
    ropePhaseCluts: ropePhases,
    binary: { file: "whip-fire.bin", bytes: bin.length, sha256: sha256(bin) },
    pngs
  };
  fs.writeFileSync(path.join(outDir, "whip-fire.json"), JSON.stringify(manifest, null, 2) + "\n");
  console.log("PASS wrote " + binPath + " " + bin.length + " bytes sha256 " + sha256(bin));
  console.log("PASS wrote 8 PNGs + whip-fire.json + whip_ember_tile4x4.png in " + outDir);
}

if (require.main === module) main();
module.exports = { sha256, sha1, writeIndexedPng, parseFrames, extractTile, buildBinary };
