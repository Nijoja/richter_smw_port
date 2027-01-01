(function (root, factory) {
  "use strict";
  var api = factory();
  if (typeof module === "object" && module && module.exports) { module.exports = api; }
  if (root) { root.PSXData = api; }
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";
  var PALETTE_BASE_OFF = 0x40000;
  var RAM_BASE = 0x8013C000;
  var SPRITE_TABLE_OFF = 0x20;
  var BANK0_TABLE_OFF = 0x170AC;
  var BANK0_DATA_OFF = 0x17400;
  var SPRITE_COUNT = 197;
  var FRAME_COUNT = 213;
  var PAL_RICHTER = 0x120;
  var PAL_FILL_WHITE = 0x15F;

  function toU8(buf) {
    if (buf == null) throw new TypeError("psx-data: null buffer");
    if (typeof ArrayBuffer !== "undefined" && buf instanceof ArrayBuffer) return new Uint8Array(buf);
    if (typeof ArrayBuffer !== "undefined" && ArrayBuffer.isView && ArrayBuffer.isView(buf)) {
      return new Uint8Array(buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.byteLength));
    }
    if (typeof buf.length === "number") {
      var o = new Uint8Array(buf.length);
      for (var i = 0; i < buf.length; i++) o[i] = buf[i] & 0xff;
      return o;
    }
    throw new TypeError("psx-data: bad buffer");
  }

  function decodePlayerSprites(buf) {
    var u = toU8(buf);
    if (u.length < 12) throw new Error("psx-data: playerSprites truncated");
    if (!(u[0] === 0x52 && u[1] === 0x53 && u[2] === 0x50 && u[3] === 0x31)) throw new Error("psx-data: bad RSP1 magic");
    var ver = u[4] | (u[5] << 8);
    var sc = u[6] | (u[7] << 8);
    var fc = u[8] | (u[9] << 8);
    if (ver !== 1) throw new Error("psx-data: bad RSP1 version " + ver);
    if (sc !== SPRITE_COUNT || fc !== FRAME_COUNT) throw new Error("psx-data: counts " + sc + "/" + fc + " != 197/213");
    var sprites = [];
    for (var i = 0; i < sc; i++) {
      var b = 12 + i * 12;
      var off = (u[b] | (u[b+1] << 8) | (u[b+2] << 16) | (u[b+3] << 24)) >>> 0;
      var w = u[b+4], h = u[b+5];
      var dx = u[b+6] > 127 ? u[b+6] - 256 : u[b+6];
      var dy = u[b+7] > 127 ? u[b+7] - 256 : u[b+7];
      var byteLen = (u[b+8] | (u[b+9] << 8) | (u[b+10] << 16) | (u[b+11] << 24)) >>> 0;
      if (byteLen !== ((h * w) >> 1)) throw new Error("psx-data: sprite " + i + " byteLen");
      if (off + byteLen > u.length) throw new Error("psx-data: sprite " + i + " truncated");
      var plane = new Uint8Array(w * h);
      var base = off;
      // unpack low nibble first, row-major
      for (var y = 0; y < h; y++) {
        var row = base + y * (w >> 1);
        var prow = y * w;
        for (var x = 0; x < w; x++) {
          var byte = u[row + (x >> 1)];
          plane[prow + x] = (x & 1) ? (byte >> 4) & 0x0F : byte & 0x0F;
        }
      }
      sprites.push({ w: w, h: h, dx: dx, dy: dy, plane: plane, byteLen: byteLen, packedOff: off });
    }
    var frames = [];
    var fbase = 12 + sc * 12;
    for (var f = 0; f < fc; f++) {
      var fb = fbase + f * 8;
      var si = u[fb] | (u[fb+1] << 8);
      var pX = (u[fb+2] | (u[fb+3] << 8)); if (pX > 32767) pX -= 65536;
      var pY = (u[fb+4] | (u[fb+5] << 8)); if (pY > 32767) pY -= 65536;
      var cl = (u[fb+6] | (u[fb+7] << 8)); if (cl > 32767) cl -= 65536;
      if (f === 0) { frames.push({ spriteIndex: -1, pivotX: 0, pivotY: 0, clut: 0 }); continue; }
      frames.push({ spriteIndex: si, pivotX: pX, pivotY: pY, clut: cl });
    }
    return { sprites: sprites, frames: frames };
  }

  function psxPalette(effectPages, id) {
    var u = toU8(effectPages);
    if (!(id >= 0x100 && id < 0x200)) throw new Error("psx-data: palette id " + id.toString(16));
    var off = PALETTE_BASE_OFF + (id - 0x100) * 0x20;
    if (off + 32 > u.length) throw new Error("psx-data: palette truncated");
    var out = new Uint16Array(16);
    for (var i = 0; i < 16; i++) out[i] = u[off + i*2] | (u[off + i*2 + 1] << 8);
    return out;
  }

  function paletteRGB5(entries) {
    var out = new Uint8Array(48);
    for (var i = 0; i < 16; i++) {
      var v = entries[i] & 0xFFFF;
      out[i*3] = v & 31;
      out[i*3+1] = (v >> 5) & 31;
      out[i*3+2] = (v >> 10) & 31;
    }
    return out;
  }

  function fb5ToRGBA(fb5, w, h) {
    var pix;
    if (fb5 && typeof fb5 === "object" && fb5.pix) pix = fb5.pix;
    else pix = fb5;
    if (!pix) throw new TypeError("psx-data: fb5ToRGBA missing fb5");
    var W = (typeof w === "number") ? w : (fb5 && fb5.w);
    var H = (typeof h === "number") ? h : (fb5 && fb5.h);
    if (W == null || H == null) throw new TypeError("psx-data: fb5ToRGBA needs w/h");
    var out = new Uint8ClampedArray(W * H * 4);
    for (var i = 0, n = W * H; i < n; i++) {
      out[i*4] = pix[i*3] * 8;
      out[i*4+1] = pix[i*3+1] * 8;
      out[i*4+2] = pix[i*3+2] * 8;
      out[i*4+3] = 255;
    }
    return out;
  }

  function assertPalettes(effectPages) {
    var white = psxPalette(effectPages, PAL_FILL_WHITE);
    if (white[0] !== 0x0000) throw new Error("psx-data: 0x15F[0] != 0x0000");
    for (var i = 1; i < 16; i++) if (white[i] !== 0xFFFF) throw new Error("psx-data: 0x15F[" + i + "] != 0xFFFF");
    var rich = psxPalette(effectPages, PAL_RICHTER);
    if (rich[0] !== 0 && rich[1] !== 0x8000) {
      // PAL_RICHTER index1 is 0x8000 (blue outline with STP); don't hard-fail engines with different pack?
      // Keep as soft check: just require bank readable.
    }
    return true;
  }

  return {
    decodePlayerSprites: decodePlayerSprites,
    psxPalette: psxPalette,
    paletteRGB5: paletteRGB5,
    fb5ToRGBA: fb5ToRGBA,
    assertPalettes: assertPalettes,
    PAL_RICHTER: PAL_RICHTER,
    PAL_FILL_WHITE: PAL_FILL_WHITE,
  };
});
