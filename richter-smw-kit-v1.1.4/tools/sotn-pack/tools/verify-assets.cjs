#!/usr/bin/env node
"use strict";
// Verify every data/assets.json entry (path + byte size + sha256, or for
// PNGs: identical decoded RGBA8 pixels).
//
// Usage:
//   node tools/verify-assets.cjs [--root DIR] [--assets-json FILE] [--json]
//                                [--expect N] [--rgba-json FILE]
//
// --root       tree that contains data/assets.json and the assets/ paths
//              (default: the session root above tools/)
// --assets-json  explicit manifest path (default <root>/data/assets.json)
// --rgba-json  PNG pixel-digest manifest (default <root>/data/png_rgba.json)
// --expect     expected entry count (default 482; the pinned pack size)
//
// Checks:
//   1. manifest shape, duplicate paths
//   2. every entry exists: WAVs/binaries must match recorded bytes + sha256;
//      PNGs pass on an exact byte match OR (2026-01-01, v1.1.3) on an exact
//      match of the decoded 8-bit RGBA pixels against data/png_rgba.json.
//      PNG compression bytes depend on the zlib implementation (zlib vs
//      zlib-ng on Fedora, Pillow build, ...) while the decoded pixels are
//      identical; the pixel digest is what the generators consume.
//   3. every pattern value expands to an existing file
//   4. no unlisted files in the asset directories named by the manifest
//
// Exits 0 only when every check passes.

const fs = require("fs");
const path = require("path");
const crypto = require("crypto");
const zlib = require("zlib");

function parseArgs(argv) {
  const out = {};
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (!a.startsWith("--")) throw new Error("unexpected argument: " + a);
    const key = a.slice(2);
    if (key === "json") { out.json = true; continue; }
    if (i + 1 >= argv.length) throw new Error("missing value for --" + key);
    out[key] = argv[++i];
  }
  return out;
}

function sha256(buf) {
  return crypto.createHash("sha256").update(buf).digest("hex");
}

function expand(template, value) {
  return String(template).replace(/\{([^}]+)\}/g, (_m, spec) => {
    const fmt = String(spec).split(":")[1];
    const m = fmt && /^0(\d+)d$/.exec(fmt);
    return m ? String(value).padStart(Number(m[1]), "0") : String(value);
  });
}

// Decode a non-interlaced 8-bit PNG to RGBA8 and return the canonical pixel
// digest: sha256("RGBA8\0" || width_be32 || height_be32 || row-major RGBA8).
// Pure Node (built-in zlib.inflateSync is deterministic regardless of the
// host zlib implementation); supports colour types 0/2/3/4/6, 8-bit.
function pngRgbaDigest(buf) {
  if (buf.length < 8 || buf.readUInt32BE(0) !== 0x89504e47 || buf.readUInt32BE(4) !== 0x0d0a1a0a) {
    throw new Error("not a PNG (bad signature)");
  }
  let off = 8, ihdr = null, plte = null, trns = null;
  const idat = [];
  while (off + 8 <= buf.length) {
    const len = buf.readUInt32BE(off);
    const typ = buf.toString("latin1", off + 4, off + 8);
    if (off + 12 + len > buf.length) throw new Error("truncated chunk " + typ);
    const data = buf.subarray(off + 8, off + 8 + len);
    if (typ === "IHDR") ihdr = data;
    else if (typ === "PLTE") plte = data;
    else if (typ === "tRNS") trns = data;
    else if (typ === "IDAT") idat.push(data);
    else if (typ === "IEND") break;
    off += 12 + len;
  }
  if (!ihdr || ihdr.length !== 13) throw new Error("missing IHDR");
  const width = ihdr.readUInt32BE(0), height = ihdr.readUInt32BE(4);
  const depth = ihdr[8], ctype = ihdr[9], comp = ihdr[10], filt = ihdr[11], interlace = ihdr[12];
  if (comp !== 0 || filt !== 0) throw new Error("unsupported PNG compression/filter method");
  if (interlace !== 0) throw new Error("interlaced PNG is not supported");
  if (depth !== 8) throw new Error("unsupported PNG bit depth " + depth + " (8-bit expected)");
  const CH = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 };
  const ch = CH[ctype];
  if (!ch) throw new Error("unsupported PNG colour type " + ctype);
  if (ctype === 3 && (!plte || plte.length < 3)) throw new Error("indexed PNG without PLTE");
  if (!idat.length) throw new Error("PNG has no IDAT");
  const raw = zlib.inflateSync(Buffer.concat(idat));
  const stride = width * ch;
  if (raw.length !== (stride + 1) * height) {
    throw new Error(`unexpected inflated size ${raw.length}, expected ${(stride + 1) * height}`);
  }
  const out = Buffer.alloc(width * height * 4);
  let prev = Buffer.alloc(stride);
  let cur = Buffer.alloc(stride);
  let pos = 0;
  for (let y = 0; y < height; y++) {
    const ft = raw[pos++];
    if (ft > 4) throw new Error("bad PNG filter type " + ft + " on row " + y);
    for (let x = 0; x < stride; x++) {
      const v = raw[pos++];
      const a = x >= ch ? cur[x - ch] : 0;
      const b = prev[x];
      const c = x >= ch ? prev[x - ch] : 0;
      let pred;
      if (ft === 0) pred = 0;
      else if (ft === 1) pred = a;
      else if (ft === 2) pred = b;
      else if (ft === 3) pred = (a + b) >> 1;
      else {
        const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
        pred = (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
      }
      cur[x] = (v + pred) & 0xff;
    }
    for (let x = 0; x < width; x++) {
      const o = (y * width + x) * 4;
      let r, g, b, a = 255;
      if (ctype === 6) { r = cur[x * 4]; g = cur[x * 4 + 1]; b = cur[x * 4 + 2]; a = cur[x * 4 + 3]; }
      else if (ctype === 2) { r = cur[x * 3]; g = cur[x * 3 + 1]; b = cur[x * 3 + 2]; }
      else if (ctype === 0) { r = cur[x]; g = cur[x]; b = cur[x]; }
      else if (ctype === 4) { r = cur[x * 2]; g = cur[x * 2]; b = cur[x * 2]; a = cur[x * 2 + 1]; }
      else {
        const idx = cur[x];
        if (idx * 3 + 2 >= plte.length) throw new Error("PNG palette index out of range on row " + y);
        r = plte[idx * 3]; g = plte[idx * 3 + 1]; b = plte[idx * 3 + 2];
        if (trns && idx < trns.length) a = trns[idx];
      }
      out[o] = r; out[o + 1] = g; out[o + 2] = b; out[o + 3] = a;
    }
    const t = prev; prev = cur; cur = t;
  }
  const h = crypto.createHash("sha256");
  h.update(Buffer.from("RGBA8\0", "latin1"));
  const dim = Buffer.alloc(8);
  dim.writeUInt32BE(width, 0);
  dim.writeUInt32BE(height, 4);
  h.update(dim);
  h.update(out);
  return h.digest("hex");
}

function main() {
  const args = parseArgs(process.argv.slice(2));
  const root = path.resolve(args.root || path.join(__dirname, ".."));
  const manifestPath = path.resolve(
    args["assets-json"] || path.join(root, "data", "assets.json")
  );
  const failures = [];
  const fail = (msg) => failures.push(msg);

  let manifest;
  try {
    manifest = JSON.parse(fs.readFileSync(manifestPath, "utf8"));
  } catch (e) {
    console.log("FAIL cannot read " + manifestPath + ": " + e.message);
    process.exit(1);
  }
  if (manifest.schemaVersion !== 1) fail("schemaVersion must be 1");
  if (!Array.isArray(manifest.files)) fail("files must be an array");
  if (!Array.isArray(manifest.patterns)) fail("patterns must be an array");
  const files = Array.isArray(manifest.files) ? manifest.files : [];
  const expect = args.expect == null ? 482 : Number(args.expect);
  if (!Number.isInteger(expect) || expect < 1) fail("--expect must be a positive integer");
  if (files.length !== expect) {
    fail(`manifest entry count ${files.length} != expected ${expect}`);
  }

  const byPath = new Map();
  const assetDirs = new Set();
  for (const entry of files) {
    const rel = String(entry && entry.path || "").split("\\").join("/");
    if (!rel) { fail("entry without path"); continue; }
    if (byPath.has(rel)) fail("duplicate manifest path: " + rel);
    byPath.set(rel, entry);
    if (rel.startsWith("assets/")) {
      const parts = rel.split("/");
      if (parts.length > 2) assetDirs.add(parts.slice(0, 2).join("/"));
    }
  }

  // PNG pixel digests (optional sidecar; required for pixel fallback)
  const rgbaPath = path.resolve(args["rgba-json"] || path.join(root, "data", "png_rgba.json"));
  let rgbaFiles = null;
  if (fs.existsSync(rgbaPath)) {
    try {
      const doc = JSON.parse(fs.readFileSync(rgbaPath, "utf8"));
      if (!doc || typeof doc.files !== "object" || doc.files === null) {
        fail("png_rgba.json has no files object");
      } else {
        rgbaFiles = doc.files;
      }
    } catch (e) {
      fail("cannot read " + rgbaPath + ": " + e.message);
    }
  }
  if (rgbaFiles) {
    for (const rel of Object.keys(rgbaFiles)) {
      if (!byPath.has(rel)) fail("png_rgba.json lists unknown path: " + rel);
    }
    for (const rel of byPath.keys()) {
      if (rel.toLowerCase().endsWith(".png") && !rgbaFiles[rel]) {
        fail("png_rgba.json has no digest for " + rel);
      }
    }
  }

  let ok = 0, byteExact = 0, pixelEquivalent = 0;
  for (const [rel, entry] of byPath) {
    const full = path.join(root, rel.split("/").join(path.sep));
    let st;
    try { st = fs.statSync(full); } catch { fail("missing file: " + rel); continue; }
    if (!st.isFile()) { fail("not a file: " + rel); continue; }
    const bytes = fs.readFileSync(full);
    const hash = sha256(bytes);
    if (Number(entry.bytes) === bytes.length && hash === String(entry.sha256 || "").toLowerCase()) {
      ok++;
      byteExact++;
      continue;
    }
    // PNGs: compression bytes vary by zlib implementation (zlib vs zlib-ng,
    // Pillow build, ...). Accept identical decoded RGBA8 pixels.
    if (rel.toLowerCase().endsWith(".png") && rgbaFiles && rgbaFiles[rel]) {
      let got;
      try {
        got = pngRgbaDigest(bytes);
      } catch (e) {
        fail(`PNG decode failed: ${rel} (${e.message})`);
        continue;
      }
      if (got === String(rgbaFiles[rel]).toLowerCase()) {
        ok++;
        pixelEquivalent++;
        continue;
      }
      fail(`pixel mismatch: ${rel} (rgba8 sha256 recorded ${rgbaFiles[rel]}, actual ${got}; ` +
           `file recorded ${entry.bytes} B / ${entry.sha256}, actual ${bytes.length} B / ${hash})`);
      continue;
    }
    if (Number(entry.bytes) !== bytes.length) {
      fail(`size mismatch: ${rel} (recorded ${entry.bytes}, actual ${bytes.length})`);
      continue;
    }
    fail(`sha256 mismatch: ${rel} (recorded ${entry.sha256}, actual ${hash})`);
  }

  let patternRefs = 0;
  for (const pattern of manifest.patterns) {
    if (!pattern || !pattern.id || !pattern.template || !Array.isArray(pattern.values)) {
      fail("malformed pattern: " + JSON.stringify(pattern));
      continue;
    }
    for (const value of pattern.values) {
      const rel = expand(pattern.template, value);
      patternRefs++;
      if (!byPath.has(rel)) fail(`pattern ${pattern.id} -> ${rel} is not in files[]`);
      if (!fs.existsSync(path.join(root, rel.split("/").join(path.sep)))) {
        fail(`pattern ${pattern.id} -> ${rel} does not exist`);
      }
    }
  }

  let extras = 0;
  for (const dirRel of assetDirs) {
    const dir = path.join(root, dirRel.split("/").join(path.sep));
    if (!fs.existsSync(dir)) continue;
    for (const name of fs.readdirSync(dir)) {
      const rel = dirRel + "/" + name;
      if (!byPath.has(rel)) { extras++; fail("unlisted file in asset dir: " + rel); }
    }
  }

  const summary = {
    root,
    manifest: manifestPath,
    rgba_manifest: rgbaFiles ? rgbaPath : null,
    files: files.length,
    verified: ok,
    byte_exact: byteExact,
    pixel_equivalent: pixelEquivalent,
    patterns: manifest.patterns.length,
    patternRefs,
    failures: failures.length,
  };
  if (args.json) console.log(JSON.stringify(summary, null, 2));

  if (failures.length) {
    if (!args.json) for (const f of failures) console.log("FAIL " + f);
    console.log(`FAIL assets ${ok}/${files.length} verified, ${failures.length} problem(s)`);
    process.exit(1);
  }
  if (pixelEquivalent) {
    console.log(`PASS assets ${ok}/${files.length} verified (${byteExact} byte-identical, ` +
                `${pixelEquivalent} pixel-identical PNGs whose DEFLATE bytes differ from the recorded encoder) ` +
                `(${patternRefs} pattern refs)`);
  } else {
    console.log(`PASS assets ${ok}/${files.length} byte-identical (${patternRefs} pattern refs)`);
  }
  return 0;
}

try {
  process.exit(main());
} catch (e) {
  console.log("FAIL " + e.message);
  process.exit(2);
}
