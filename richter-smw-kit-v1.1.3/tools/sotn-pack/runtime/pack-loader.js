/*
 * pack-loader.js -- dependency-free loader for the session12 Richter pack.
 *
 * Reads pack.json (the only entry point), resolves the six data files it
 * references plus the raw effect-pages binary, validates them, and returns a
 * plain pack object:
 *
 *   { manifest, anims, hitboxes, subweapons, blueprints, whip,
 *     effectPages: Uint8Array, assets }
 *
 * UMD-style, no ES modules and no external packages. Node exposes both
 * loadPackSync(baseDir) and loadPack(baseDir, io); the browser global exposes
 * only PackLoader.loadPack(baseUrl, io). No DOM access anywhere in the Node
 * path.
 */
(function (root, factory) {
  "use strict";
  var api = factory();
  if (typeof module === "object" && module && module.exports) {
    module.exports = { loadPackSync: api.loadPackSync, loadPack: api.loadPack };
  }
  if (root) {
    root.PackLoader = { loadPack: api.loadPack };
  }
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  // The six data files named by manifest.data. "assets" is data (the asset
  // map), not the binary blob.
  var DATA_KEYS = ["anims", "hitboxes", "subweapons", "blueprints", "whip", "assets", "spriteframes", "gte_trig"];

  var IS_NODE =
    typeof process !== "undefined" &&
    process != null &&
    process.versions != null &&
    process.versions.node != null;

  function parseJson(text, label) {
    if (typeof text !== "string") {
      throw new TypeError("pack-loader: expected text for " + label);
    }
    try {
      return JSON.parse(text);
    } catch (e) {
      throw new Error("pack-loader: invalid JSON in " + label + ": " + e.message);
    }
  }

  function join(base, rel) {
    var b = base == null || base === "" ? "./" : String(base);
    return b.charAt(b.length - 1) === "/" ? b + rel : b + "/" + rel;
  }

  /** Return a standalone Uint8Array (byteOffset 0, exact length) for any
   *  ArrayBuffer / typed-array / Buffer / array-like binary source. */
  function toUint8Array(src) {
    if (src == null) throw new TypeError("pack-loader: no binary data");
    if (typeof ArrayBuffer !== "undefined" && src instanceof ArrayBuffer) {
      return new Uint8Array(src);
    }
    if (typeof ArrayBuffer !== "undefined" && ArrayBuffer.isView && ArrayBuffer.isView(src)) {
      return new Uint8Array(
        src.buffer.slice(src.byteOffset, src.byteOffset + src.byteLength)
      );
    }
    if (typeof src.length === "number") {
      var out = new Uint8Array(src.length);
      for (var i = 0; i < src.length; i++) out[i] = src[i] & 0xff;
      return out;
    }
    throw new TypeError("pack-loader: unsupported binary input");
  }

  function binaryPlayerRel(manifest) {
    var rel = manifest.binary && manifest.binary.playerSprites;
    if (typeof rel !== "string" || rel.length === 0) {
      var e = manifest.binary && manifest.binary.playerSpritesBytes;
      if (e == null) return null; // pre-Track4 packs: no playerSprites
      throw new Error("pack-loader: manifest.binary.playerSprites missing");
    }
    return rel;
  }

  /** Build the final pack object and validate the binary + all data files. */
  function assemble(manifest, data, binary, playerBinary, whipFireBinary) {
    if (!manifest || typeof manifest !== "object") {
      throw new Error("pack-loader: missing manifest");
    }
    for (var i = 0; i < DATA_KEYS.length; i++) {
      var key = DATA_KEYS[i];
      if (data[key] === undefined || data[key] === null) {
        throw new Error("pack-loader: data file failed to parse: " + key);
      }
    }
    var expected = manifest.binary && manifest.binary.effectPagesBytes;
    if (typeof expected !== "number") {
      throw new Error("pack-loader: manifest.binary.effectPagesBytes missing");
    }
    var effectPages = toUint8Array(binary);
    if (effectPages.byteLength !== expected) {
      throw new Error(
        "pack-loader: effectPages byteLength " + effectPages.byteLength +
          " != manifest " + expected
      );
    }
    var playerSprites;
    var psExpected = manifest.binary && manifest.binary.playerSpritesBytes;
    var psRel = binaryPlayerRel(manifest);
    if (psRel != null) {
      if (playerBinary == null) throw new Error("pack-loader: playerSprites binary missing");
      playerSprites = toUint8Array(playerBinary);
      if (typeof psExpected === "number" && playerSprites.byteLength !== psExpected) {
        throw new Error(
          "pack-loader: playerSprites byteLength " + playerSprites.byteLength +
            " != manifest " + psExpected
        );
      }
    }
    var whipFireSprites;
    var wfRel = manifest.binary && manifest.binary.whipFireSprites;
    var wfExpected = manifest.binary && manifest.binary.whipFireSpritesBytes;
    if (wfRel != null) {
      if (whipFireBinary == null) throw new Error("pack-loader: whipFireSprites binary missing");
      whipFireSprites = toUint8Array(whipFireBinary);
      if (typeof wfExpected === "number" && whipFireSprites.byteLength !== wfExpected) {
        throw new Error(
          "pack-loader: whipFireSprites byteLength " + whipFireSprites.byteLength +
            " != manifest " + wfExpected
        );
      }
    }
    return {
      manifest: manifest,
      anims: data.anims,
      hitboxes: data.hitboxes,
      subweapons: data.subweapons,
      blueprints: data.blueprints,
      whip: data.whip,
      effectPages: effectPages,
      playerSprites: playerSprites,
      whipFireSprites: whipFireSprites,
      dataUris: undefined,
      assets: data.assets,
      spriteframes: data.spriteframes,
      gte_trig: data.gte_trig,
    };
  }

  function dataRel(manifest, key) {
    var rel = manifest.data && manifest.data[key];
    if (typeof rel !== "string" || rel.length === 0) {
      throw new Error("pack-loader: manifest.data." + key + " missing");
    }
    return rel;
  }

  function binaryRel(manifest) {
    var rel = manifest.binary && manifest.binary.effectPages;
    if (typeof rel !== "string" || rel.length === 0) {
      throw new Error("pack-loader: manifest.binary.effectPages missing");
    }
    return rel;
  }

  // ---- synchronous Node path ---------------------------------------------
  function loadPackSync(baseDir) {
    if (!IS_NODE) {
      throw new Error("pack-loader: loadPackSync is available only in Node");
    }
    var fs = require("fs");
    var path = require("path");
    var base = baseDir || ".";
    var manifest = parseJson(fs.readFileSync(path.join(base, "pack.json"), "utf8"), "pack.json");

    var data = {};
    for (var i = 0; i < DATA_KEYS.length; i++) {
      var key = DATA_KEYS[i];
      var rel = dataRel(manifest, key);
      data[key] = parseJson(fs.readFileSync(path.join(base, rel), "utf8"), rel);
    }
    var binary = fs.readFileSync(path.join(base, binaryRel(manifest)));
    var playerBinary = null;
    var psRel = binaryPlayerRel(manifest);
    if (psRel != null) playerBinary = fs.readFileSync(path.join(base, psRel));
    var whipFireBinary = null;
    var wfRel = manifest.binary && manifest.binary.whipFireSprites;
    if (wfRel != null) whipFireBinary = fs.readFileSync(path.join(base, wfRel));
    return assemble(manifest, data, binary, playerBinary, whipFireBinary);
  }

  // ---- async io implementations ------------------------------------------
  function defaultFetchIo(baseUrl) {
    var base = baseUrl || "./";
    function get(rel) {
      var url = join(base, rel);
      return fetch(url).then(function (response) {
        if (!response.ok) {
          throw new Error("pack-loader: fetch " + url + " -> " + response.status);
        }
        return response;
      });
    }
    return {
      readText: function (rel) {
        return get(rel).then(function (response) { return response.text(); });
      },
      readBinary: function (rel) {
        return get(rel).then(function (response) { return response.arrayBuffer(); });
      },
    };
  }

  function defaultNodeIo(baseDir) {
    var fs = require("fs");
    var path = require("path");
    var base = baseDir || ".";
    return {
      readText: function (rel) {
        return new Promise(function (resolve, reject) {
          fs.readFile(path.join(base, rel), "utf8", function (err, text) {
            if (err) reject(err); else resolve(text);
          });
        });
      },
      readBinary: function (rel) {
        return new Promise(function (resolve, reject) {
          fs.readFile(path.join(base, rel), function (err, buf) {
            if (err) reject(err); else resolve(buf);
          });
        });
      },
    };
  }

  // ---- async public path -------------------------------------------------
  function loadPack(baseUrl, io) {
    var reader = io || (IS_NODE ? defaultNodeIo(baseUrl) : defaultFetchIo(baseUrl));
    if (
      !reader ||
      typeof reader.readText !== "function" ||
      typeof reader.readBinary !== "function"
    ) {
      return Promise.reject(new TypeError("pack-loader: io must provide readText/readBinary"));
    }

    return Promise.resolve()
      .then(function () { return reader.readText("pack.json"); })
      .then(function (text) { return parseJson(text, "pack.json"); })
      .then(function (manifest) {
        var reads = DATA_KEYS.map(function (key) {
          var rel = dataRel(manifest, key);
          return Promise.resolve(reader.readText(rel)).then(function (text) {
            return { key: key, value: parseJson(text, rel) };
          });
        });
        var binRel = binaryRel(manifest);
        reads.push(
          Promise.resolve(reader.readBinary(binRel)).then(function (buf) {
            return { key: "__binary", value: buf };
          })
        );
        var psRel = binaryPlayerRel(manifest);
        if (psRel != null) {
          reads.push(
            Promise.resolve(reader.readBinary(psRel)).then(function (buf) {
              return { key: "__playerBinary", value: buf };
            })
          );
        }
        var wfRel = manifest.binary && manifest.binary.whipFireSprites;
        if (wfRel != null) {
          reads.push(
            Promise.resolve(reader.readBinary(wfRel)).then(function (buf) {
              return { key: "__whipFireBinary", value: buf };
            })
          );
        }

        return Promise.all(reads).then(function (entries) {
          var data = {};
          var binary, playerBinary, whipFireBinary;
          for (var i = 0; i < entries.length; i++) {
            if (entries[i].key === "__binary") binary = entries[i].value;
            else if (entries[i].key === "__playerBinary") playerBinary = entries[i].value;
            else if (entries[i].key === "__whipFireBinary") whipFireBinary = entries[i].value;
            else data[entries[i].key] = entries[i].value;
          }
          return assemble(manifest, data, binary, playerBinary, whipFireBinary);
        });
      });
  }

  return {
    loadPackSync: loadPackSync,
    loadPack: loadPack,
  };
});
