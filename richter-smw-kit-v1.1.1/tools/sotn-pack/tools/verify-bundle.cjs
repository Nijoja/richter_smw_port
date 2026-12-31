#!/usr/bin/env node
"use strict";
// Verifies runtime/pack-bundle.js matches pack.json/data + binaries + PNG dataUris.
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const crypto = require("crypto");
const ROOT = path.resolve(__dirname, "..");
function readJson(rel) { return JSON.parse(fs.readFileSync(path.join(ROOT, rel), "utf8")); }
function sha256(buf) { return crypto.createHash("sha256").update(buf).digest("hex"); }
function deepEqual(a, b) {
  if (a === b) return true;
  if (typeof a !== typeof b) return false;
  if (a === null || b === null) return false;
  if (Array.isArray(a) || Array.isArray(b)) {
    if (!Array.isArray(a) || !Array.isArray(b) || a.length !== b.length) return false;
    for (let i = 0; i < a.length; i++) if (!deepEqual(a[i], b[i])) return false;
    return true;
  }
  if (typeof a === "object") {
    const ka = Object.keys(a), kb = Object.keys(b);
    if (ka.length !== kb.length) return false;
    for (const k of ka) if (!deepEqual(a[k], b[k])) return false;
    return true;
  }
  return false;
}
const manifest = readJson("pack.json");
const expected = {
  anims: readJson(manifest.data.anims),
  hitboxes: readJson(manifest.data.hitboxes),
  subweapons: readJson(manifest.data.subweapons),
  blueprints: readJson(manifest.data.blueprints),
  whip: readJson(manifest.data.whip),
  assets: readJson(manifest.data.assets),
  spriteframes: readJson(manifest.data.spriteframes),
  gte_trig: readJson(manifest.data.gte_trig),
};
const pages = fs.readFileSync(path.join(ROOT, manifest.binary.effectPages));
const ps = fs.readFileSync(path.join(ROOT, manifest.binary.playerSprites));
const ctx = vm.createContext({ atob, Uint8Array });
const bundleSrc = fs.readFileSync(path.join(ROOT, "runtime", "pack-bundle.js"), "utf8");
vm.runInContext(bundleSrc, ctx);
const pack = ctx.__PACK;
let fail = 0;
function check(name, ok, detail) { if (ok) console.log("PASS " + name); else { fail++; console.log("FAIL " + name + (detail ? " " + detail : "")); } }
check("bundle-anims", deepEqual(pack.anims, expected.anims));
check("bundle-hitboxes", deepEqual(pack.hitboxes, expected.hitboxes));
check("bundle-subweapons", deepEqual(pack.subweapons, expected.subweapons));
check("bundle-blueprints", deepEqual(pack.blueprints, expected.blueprints));
check("bundle-whip", deepEqual(pack.whip, expected.whip));
check("bundle-assets", deepEqual(pack.assets, expected.assets));
check("bundle-spriteframes", deepEqual(pack.spriteframes, expected.spriteframes));
check("bundle-gte-trig", deepEqual(pack.gte_trig, expected.gte_trig));
check("bundle-manifest", deepEqual(pack.manifest, manifest));
const got = Buffer.from(pack.effectPages.buffer, pack.effectPages.byteOffset, pack.effectPages.byteLength);
check("bundle-effect-pages", got.length === pages.length && sha256(got) === sha256(pages), "bytes=" + got.length + "/" + pages.length);
const gotPs = Buffer.from(pack.playerSprites.buffer, pack.playerSprites.byteOffset, pack.playerSprites.byteLength);
check("bundle-playerSprites", gotPs.length === ps.length && sha256(gotPs) === sha256(ps), "bytes=" + gotPs.length + "/" + ps.length);
const WF_SHA256 = "b38e7af4168959b25f94af4c621e67494b776dd230ff766e0d357bd25acb0d5b";
const wfPath = path.join(ROOT, manifest.binary.whipFireSprites);
const wf = fs.readFileSync(wfPath);
const wfPack = pack.whipFireSprites;
check("bundle-whipFireSprites", !!wfPack && typeof wfPack.length === "number",
  "missing __PACK.whipFireSprites");
const gotWf = wfPack ? Buffer.from(wfPack.buffer, wfPack.byteOffset, wfPack.byteLength) : Buffer.alloc(0);
check("bundle-whipFireSprites-length",
  gotWf.length === 1432 && wf.length === 1432 && wf.length === manifest.binary.whipFireSpritesBytes,
  "bytes=" + gotWf.length + "/1432 file=" + wf.length);
check("bundle-whipFireSprites-sha256", sha256(gotWf) === WF_SHA256 && sha256(wf) === WF_SHA256,
  "sha256=" + sha256(gotWf));
const wfB64 = wf.toString("base64");
check("bundle-whipFireSprites-embedded",
  bundleSrc.includes(wfB64) && Buffer.from(wfB64, "base64").equals(wf),
  "base64 literal=" + wfB64.length + " chars");
let uriOk = true;
for (const f of expected.assets.files) {
  const rel = typeof f === "string" ? f : f.path;
  if (!/\.png$/i.test(rel)) continue;
  const uri = pack.dataUris && pack.dataUris[rel];
  if (!uri || !uri.startsWith("data:image/png;base64,")) { uriOk = false; console.log("  missing dataUri " + rel); break; }
  const decoded = Buffer.from(uri.slice(22), "base64");
  const fileBuf = fs.readFileSync(path.join(ROOT, rel.split("/").join(path.sep)));
  if (!decoded.equals(fileBuf)) { uriOk = false; console.log("  sha mismatch " + rel); break; }
}
check("bundle-dataUris-all-png", uriOk, "count=" + Object.keys(pack.dataUris || {}).length);
console.log(fail === 0 ? "ALL BUNDLE CHECKS PASS" : "FAILURES=" + fail);
process.exit(fail === 0 ? 0 : 1);
