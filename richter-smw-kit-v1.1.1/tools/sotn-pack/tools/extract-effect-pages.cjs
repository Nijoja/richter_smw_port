#!/usr/bin/env node
"use strict";
/*
 * tools/extract-effect-pages.cjs
 * ---------------------------------------------------------------------------
 * Read-only ISO9660 helper for the owned US disc. It can:
 *   1. extract /BIN/F_GAME2.BIN (the effect-pages asset) and verify its SHA-256;
 *   2. extract the RIC/DRA/F_GAME/F_GAME2 overlay chain so tools that normally
 *      consume session_backup/session1 can run from the disc alone.
 *
 * Nothing is written unless an explicit output flag is supplied. In particular
 * assets/ is never overwritten by default; --write is required for that.
 *
 * Usage:
 *   node tools/extract-effect-pages.cjs --disc <track1.bin> --out <effect_pages.bin>
 *   node tools/extract-effect-pages.cjs --disc <track1.bin> --write
 *   node tools/extract-effect-pages.cjs --disc <track1.bin> --overlay-dir <dir>
 *   node tools/extract-effect-pages.cjs --disc <track1.bin> --ric <RIC.BIN> --dra <DRA.BIN> --fgame <F_GAME.BIN>
 *
 * Flags:
 *   --disc <path>        owned Track 1 image (or SOTN_DISC env)
 *   --out <path>         effect-pages output file (F_GAME2.BIN bytes)
 *   --write              write the canonical assets/effect_pages.bin
 *   --overlay-dir <dir>  write RIC.BIN, DRA.BIN, F_GAME.BIN, F_GAME2.BIN there
 *   --ric/--dra/--fgame/--fgame2 <path>  individual overlay outputs
 *
 * Sector layout is auto-detected: raw 2352-byte (data at +24) or cooked 2048.
 * The disc and BIOS are never copied by this tool.
 */

const fs = require("fs");
const path = require("path");
const crypto = require("crypto");

const ROOT = path.resolve(__dirname, "..");
const ASSETS = path.join(ROOT, "assets");

const DISC_SHA256 = "ce01203a9df93e001b88ef4c350889c19f11ffba89d20f214bdd8dec0b2d8d7c";
const PINNED = {
  "RIC.BIN": { size: 236120, sha256: "0d7d237e3bf8af55ce978d3a434e61ee26243ad9e8b839b3bf2e2d932f23e8ab" },
  "DRA.BIN": { size: 1153136, sha256: "6cb1383b5b94e0bcad041af9856853907226091c184071917a739b91734af66b" },
  "F_GAME.BIN": { size: 270336, sha256: "0984439a9e480017eb5e3bbad421aaa86e976d65dfb31b68c201cc80ed6fc0ce" },
  "F_GAME2.BIN": { size: 270336, sha256: "597754d4f0a83d3ff9b135919c0d90d3c17aa6e11b5ef5c98f7b5b1adbc0e883" }
};

function sha256(buf) { return crypto.createHash("sha256").update(buf).digest("hex"); }

// ---------------------------------------------------------------- ISO9660
const DATA_LEN = 2048;

function openIso(discPath) {
  const fd = fs.openSync(discPath, "r");
  const probe = Buffer.alloc(5);
  for (const sectorSize of [2352, 2048]) {
    const dataOff = sectorSize === 2352 ? 24 : 0;
    fs.readSync(fd, probe, 0, 5, 16 * sectorSize + dataOff + 1);
    if (probe.toString("ascii") === "CD001") {
      return { fd, sectorSize, dataOff, pvd: readSectorRaw(fd, sectorSize, dataOff, 16) };
    }
  }
  fs.closeSync(fd);
  throw new Error("not an ISO9660 image (no CD001 at sector 16, 2352 or 2048)");
}

function readSectorRaw(fd, sectorSize, dataOff, lba) {
  const buf = Buffer.alloc(sectorSize);
  const n = fs.readSync(fd, buf, 0, sectorSize, lba * sectorSize);
  if (n !== sectorSize) throw new Error("short read at LBA " + lba);
  return buf.subarray(dataOff, dataOff + DATA_LEN);
}

function isoName(raw) {
  let out = "";
  for (const c of raw) out += c === 0 ? "_" : c === 1 ? "." : String.fromCharCode(c);
  return out.replace(/;\d+$/, "");
}

function readDir(iso, lba, size) {
  if (!size) return [];
  const bytes = Buffer.alloc(size);
  const sectors = Math.ceil(size / DATA_LEN);
  for (let i = 0; i < sectors; i++) {
    readSectorRaw(iso.fd, iso.sectorSize, iso.dataOff, lba + i)
      .copy(bytes, i * DATA_LEN, 0, Math.min(DATA_LEN, size - i * DATA_LEN));
  }
  const out = [];
  let p = 0;
  while (p < bytes.length) {
    const len = bytes[p];
    if (len === 0) {
      p = (Math.floor(p / DATA_LEN) + 1) * DATA_LEN;
      continue;
    }
    if (len < 34 || p + len > bytes.length) break;
    const rec = bytes.subarray(p, p + len);
    const name = isoName(rec.subarray(33, 33 + rec[32]));
    if (name !== "." && name !== ".." && name !== "" && name !== "_") {
      out.push({
        name,
        lba: rec.readUInt32LE(2),
        size: rec.readUInt32LE(10),
        dir: !!(rec[25] & 2)
      });
    }
    p += len;
  }
  return out;
}

function findIsoEntry(iso, baseName) {
  const rootLba = iso.pvd.readUInt32LE(158);
  const rootSize = iso.pvd.readUInt32LE(166);
  const want = baseName.toUpperCase();
  const queue = [{ entries: readDir(iso, rootLba, rootSize), path: "", depth: 0 }];
  while (queue.length) {
    const { entries, path: prefix, depth } = queue.shift();
    for (const e of entries) {
      const p = prefix + "/" + e.name;
      if (!e.dir && e.name.toUpperCase() === want) return { ...e, path: p };
      if (e.dir && depth < 4) {
        queue.push({ entries: readDir(iso, e.lba, e.size), path: p, depth: depth + 1 });
      }
    }
  }
  return null;
}

function readIsoFile(iso, entry) {
  const out = Buffer.alloc(entry.size);
  let rem = entry.size, pos = entry.lba, dst = 0;
  while (rem > 0) {
    const blk = readSectorRaw(iso.fd, iso.sectorSize, iso.dataOff, pos);
    const n = Math.min(DATA_LEN, rem);
    blk.copy(out, dst, 0, n);
    dst += n; rem -= n; pos++;
  }
  return out;
}

// ------------------------------------------------------------------- CLI
function parseArgs(argv) {
  const out = { _: [] };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a.startsWith("--")) {
      const key = a.slice(2);
      if (["write", "help", "h"].includes(key)) { out[key] = true; continue; }
      if (i + 1 >= argv.length || argv[i + 1].startsWith("--")) {
        throw new Error("missing value for --" + key);
      }
      out[key] = argv[++i];
    } else {
      out._.push(a);
    }
  }
  return out;
}

function insideAssets(p) {
  const rel = path.relative(ASSETS, path.resolve(p));
  return rel !== "" && !rel.startsWith("..") && !path.isAbsolute(rel);
}

function ensureParent(p) { fs.mkdirSync(path.dirname(path.resolve(p)), { recursive: true }); }

function writeVerified(target, bytes, allowAssets) {
  const abs = path.resolve(target);
  if (insideAssets(abs) && !allowAssets) {
    throw new Error("refusing to write under assets/ without --write: " + abs);
  }
  ensureParent(abs);
  fs.writeFileSync(abs, bytes);
  console.log("PASS wrote " + abs + " " + bytes.length + " bytes sha256 " + sha256(bytes));
}

function main() {
  let args;
  try { args = parseArgs(process.argv.slice(2)); } catch (e) { console.error("FATAL " + e.message); process.exit(2); }
  if (args.help || args.h) {
    console.log("usage: node tools/extract-effect-pages.cjs --disc <track1.bin> [--out <file> | --write]");
    console.log("       node tools/extract-effect-pages.cjs --disc <track1.bin> --overlay-dir <dir>");
    console.log("       node tools/extract-effect-pages.cjs --disc <track1.bin> --ric <p> --dra <p> --fgame <p>");
    console.log("env: SOTN_DISC");
    return;
  }

  const disc = path.resolve(args.disc || process.env.SOTN_DISC ||
    path.join(ROOT, "..", "..", "..", "Game Files",
      "Castlevania - Symphony of the Night (USA) (Track 1).bin"));
  if (!fs.existsSync(disc)) {
    console.error("FATAL disc not found: " + disc + " (pass --disc or SOTN_DISC)");
    process.exit(2);
  }

  const discBytes = fs.readFileSync(disc);
  const discSha = sha256(discBytes);
  if (discSha === DISC_SHA256) {
    console.log("PASS disc sha256 " + discSha + " (" + discBytes.length + " bytes)");
  } else {
    console.log("INFO disc sha256 " + discSha + " (" + discBytes.length + " bytes); expected lab Track 1 " + DISC_SHA256);
  }

  let iso;
  try { iso = openIso(disc); } catch (e) { console.error("FATAL " + e.message); process.exit(2); }

  const found = {};
  for (const base of Object.keys(PINNED)) {
    const entry = findIsoEntry(iso, base);
    if (!entry) { console.error("FATAL disc: missing " + base); process.exit(2); }
    const bytes = readIsoFile(iso, entry);
    const pin = PINNED[base];
    if (bytes.length !== pin.size) {
      console.error("FATAL " + base + " size " + bytes.length + " != " + pin.size);
      process.exit(2);
    }
    const got = sha256(bytes);
    if (got !== pin.sha256) {
      console.error("FATAL " + base + " sha256 " + got + " != " + pin.sha256);
      process.exit(2);
    }
    found[base] = { entry, bytes, sha256: got };
    console.log("PASS " + base + " " + entry.path + " lba " + entry.lba + " size " + bytes.length + " sha256 " + got);
  }
  fs.closeSync(iso.fd);

  const jobs = [];
  if (args["overlay-dir"]) {
    const dir = path.resolve(args["overlay-dir"]);
    for (const base of Object.keys(PINNED)) jobs.push({ target: path.join(dir, base), base });
  }
  for (const [flag, base] of [["ric", "RIC.BIN"], ["dra", "DRA.BIN"], ["fgame", "F_GAME.BIN"], ["fgame2", "F_GAME2.BIN"]]) {
    if (args[flag]) jobs.push({ target: path.resolve(args[flag]), base });
  }
  if (args.out) jobs.push({ target: path.resolve(args.out), base: "F_GAME2.BIN" });
  if (args.write) jobs.push({ target: path.join(ASSETS, "effect_pages.bin"), base: "F_GAME2.BIN", allowAssets: true });

  const seen = new Map();
  for (const job of jobs) {
    const key = path.resolve(job.target).toLowerCase();
    const prev = seen.get(key);
    if (prev) { if (job.allowAssets) prev.allowAssets = true; continue; }
    seen.set(key, job);
  }
  for (const job of seen.values()) {
    try {
      writeVerified(job.target, found[job.base].bytes, !!job.allowAssets);
    } catch (e) {
      console.error("FATAL " + e.message);
      process.exit(2);
    }
  }

  if (!jobs.length) {
    console.log("INFO effect pages verified in memory; no file written (pass --out, --write, --overlay-dir or --ric/--dra/--fgame/--fgame2)");
  }
  console.log("ALL EFFECT PAGE / OVERLAY CHECKS PASS");
}

if (require.main === module) main();
module.exports = { sha256, openIso, findIsoEntry, readIsoFile, PINNED };
