#!/usr/bin/env node
"use strict";
// Verify every data/assets.json entry (path + byte size + sha256).
//
// Usage:
//   node tools/verify-assets.cjs [--root DIR] [--assets-json FILE] [--json]
//                                [--expect N]
//
// --root       tree that contains data/assets.json and the assets/ paths
//              (default: the session root above tools/)
// --assets-json  explicit manifest path (default <root>/data/assets.json)
// --expect     expected entry count (default 482; the pinned pack size)
//
// Checks:
//   1. manifest shape, duplicate paths
//   2. every entry exists, byte count matches, sha256 matches
//   3. every pattern value expands to an existing file
//   4. no unlisted files in the asset directories named by the manifest
//
// Exits 0 only when every check passes.

const fs = require("fs");
const path = require("path");
const crypto = require("crypto");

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

  let ok = 0;
  for (const [rel, entry] of byPath) {
    const full = path.join(root, rel.split("/").join(path.sep));
    let st;
    try { st = fs.statSync(full); } catch { fail("missing file: " + rel); continue; }
    if (!st.isFile()) { fail("not a file: " + rel); continue; }
    const bytes = fs.readFileSync(full);
    if (Number(entry.bytes) !== bytes.length) {
      fail(`size mismatch: ${rel} (recorded ${entry.bytes}, actual ${bytes.length})`);
      continue;
    }
    const hash = sha256(bytes);
    if (hash !== String(entry.sha256 || "").toLowerCase()) {
      fail(`sha256 mismatch: ${rel} (recorded ${entry.sha256}, actual ${hash})`);
      continue;
    }
    ok++;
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
    files: files.length,
    verified: ok,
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
  console.log(`PASS assets ${ok}/${files.length} byte-identical (${patternRefs} pattern refs)`);
  return 0;
}

try {
  process.exit(main());
} catch (e) {
  console.log("FAIL " + e.message);
  process.exit(2);
}
