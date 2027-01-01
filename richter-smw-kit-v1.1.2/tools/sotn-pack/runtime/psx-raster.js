(function (root, factory) {
  "use strict";
  var api = factory();
  if (typeof module === "object" && module && module.exports) { module.exports = api; }
  if (root) { root.PSXRaster = api; }
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  function createFB(w, h) {
    if (!Number.isInteger(w) || !Number.isInteger(h) || w <= 0 || h <= 0) throw new TypeError("psx-raster: bad FB size");
    return { w: w, h: h, pix: new Uint8Array(w * h * 3) };
  }

  function edge(ax, ay, bx, by, px, py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
  }

  // Top-left for area>0 (interior clockwise). Horizontal right and vertical up
  // are top/left; diagonal up (by<ay) breaks the quad diagonal to one triangle.
  function isTopLeft(ax, ay, bx, by) {
    if (ay === by) return bx > ax;
    if (ax === bx) return by < ay;
    return by < ay;
  }

  function blendChannel(B, F, abr) {
    switch (abr & 3) {
      case 0: return Math.min(31, (B + F) >> 1);
      case 1: return Math.min(31, B + F);
      case 2: return Math.max(0, B - F);
      case 3: return Math.min(31, B + (F >> 2));
      default: return F;
    }
  }

  function getTexel(clut, idx) {
    // clut: Uint16Array(16) raw BGR555+STP, or Uint8Array(48) rgb5 (STP ignored).
    if (clut.length === 16) {
      var e = clut[idx] & 0xFFFF;
      return { r: e & 31, g: (e >> 5) & 31, b: (e >> 10) & 31, stp: (e & 0x8000) !== 0 };
    }
    if (clut.length === 48) {
      return { r: clut[idx*3] & 31, g: clut[idx*3+1] & 31, b: clut[idx*3+2] & 31, stp: false };
    }
    throw new TypeError("psx-raster: bad clut length");
  }

  function floorDiv(n, d) {
    // n,d >= 0 integers; exact integer floor division (avoids 19.999999 -> 19 errors).
    var r = n % d;
    return (n - r) / d;
  }

  function rasterTri(fb, tex, clut, p0, p1, p2, useTopLeft, opts) {
    var area = edge(p0.x, p0.y, p1.x, p1.y, p2.x, p2.y);
    var q0 = p0, q1 = p1, q2 = p2;
    if (area === 0) return;
    if (area < 0) { var t = q1; q1 = q2; q2 = t; area = -area; }
    var minX = Math.floor(Math.min(q0.x, q1.x, q2.x));
    var maxX = Math.ceil(Math.max(q0.x, q1.x, q2.x));
    var minY = Math.floor(Math.min(q0.y, q1.y, q2.y));
    var maxY = Math.ceil(Math.max(q0.y, q1.y, q2.y));
    if (minX < 0) minX = 0; if (minY < 0) minY = 0;
    if (maxX >= fb.w) maxX = fb.w - 1;
    if (maxY >= fb.h) maxY = fb.h - 1;
    var ab = opts.abr || 0;
    var doBlend = !!opts.abe;
    var doColor = !!opts.colors;
    var useStp = opts.clutStp !== false;
    var tw = tex.w, th = tex.h, plane = tex.plane;
    var u0off = tex.u0 || 0, v0off = tex.v0 || 0;
    var denV = area * 2;
    for (var y = minY; y <= maxY; y++) {
      for (var x = minX; x <= maxX; x++) {
        var e0 = edge(q1.x, q1.y, q2.x, q2.y, x, y);
        var e1 = edge(q2.x, q2.y, q0.x, q0.y, x, y);
        var e2 = edge(q0.x, q0.y, q1.x, q1.y, x, y);
        if (useTopLeft) {
          if (!(e0 > 0 || (e0 === 0 && isTopLeft(q1.x, q1.y, q2.x, q2.y)))) continue;
          if (!(e1 > 0 || (e1 === 0 && isTopLeft(q2.x, q2.y, q0.x, q0.y)))) continue;
          if (!(e2 > 0 || (e2 === 0 && isTopLeft(q0.x, q0.y, q1.x, q1.y)))) continue;
        } else {
          if (e0 < 0 || e1 < 0 || e2 < 0) continue;
        }
        var numU = e0 * q0.u + e1 * q1.u + e2 * q2.u;
        var numV = e0 * q0.v + e1 * q1.v + e2 * q2.v;
        var tx = floorDiv(numU, area) - u0off;
        var ty = floorDiv(numV, area) - v0off;
        if (tx < 0 || tx >= tw || ty < 0 || ty >= th) continue;
        var idx = plane[ty * tw + tx];
        if (idx === 0) continue;
        var t = getTexel(clut, idx);
        // opts.stp forces semi-transparency for untextured solid prims
        // (TILE_ALT/TILE); textured prims keep the native per-texel STP bit.
        var stp = (opts.stp != null) ? !!opts.stp : (useStp ? t.stp : false);
        var pi = (y * fb.w + x) * 3;
        // per channel
        for (var ch = 0; ch < 3; ch++) {
          var tex5 = (ch === 0) ? t.r : (ch === 1 ? t.g : t.b);
          var F5;
          if (doColor) {
            var c0 = (ch === 0) ? q0.cr : (ch === 1 ? q0.cg : q0.cb);
            var c1 = (ch === 0) ? q1.cr : (ch === 1 ? q1.cg : q1.cb);
            var c2 = (ch === 0) ? q2.cr : (ch === 1 ? q2.cg : q2.cb);
            var numC = e0 * c0 + e1 * c1 + e2 * c2;
            var V = floorDiv(numC * 2 + area, denV);
            if (V < 0) V = 0; if (V > 255) V = 255;
            F5 = Math.floor(tex5 * V / 128);
            if (F5 > 31) F5 = 31;
            if (F5 < 0) F5 = 0;
          } else {
            F5 = tex5;
          }
          var out5;
          if (doBlend && stp) {
            var B = fb.pix[pi + ch];
            out5 = blendChannel(B, F5, ab);
          } else {
            out5 = F5;
          }
          fb.pix[pi + ch] = out5 > 31 ? 31 : (out5 < 0 ? 0 : out5);
        }
      }
    }
  }

  function drawGT4(fb, tex, clut, verts, colors, opts) {
    if (!fb || !fb.pix || !tex || !tex.plane || !verts || verts.length !== 4) throw new TypeError("psx-raster: drawGT4 args");
    var o = opts || {};
    // build point records with colours attached
    var pts = [];
    for (var i = 0; i < 4; i++) {
      var v = verts[i];
      var c = colors && colors[i] ? colors[i] : { r: 128, g: 128, b: 128 };
      pts.push({ x: v.x, y: v.y, u: v.u, v: v.v, cr: c.r | 0, cg: c.g | 0, cb: c.b | 0 });
    }
    var t0 = { x: pts[0].x, y: pts[0].y, u: pts[0].u, v: pts[0].v, cr: pts[0].cr, cg: pts[0].cg, cb: pts[0].cb };
    var t1 = { x: pts[1].x, y: pts[1].y, u: pts[1].u, v: pts[1].v, cr: pts[1].cr, cg: pts[1].cg, cb: pts[1].cb };
    var t2 = { x: pts[2].x, y: pts[2].y, u: pts[2].u, v: pts[2].v, cr: pts[2].cr, cg: pts[2].cg, cb: pts[2].cb };
    var t3 = { x: pts[3].x, y: pts[3].y, u: pts[3].u, v: pts[3].v, cr: pts[3].cr, cg: pts[3].cg, cb: pts[3].cb };
    var area1 = edge(t1.x, t1.y, t3.x, t3.y, t2.x, t2.y);
    if (area1 === 0) {
      // Degenerate quad (pinwheel single triangle): inclusive like prove.
      rasterTri(fb, tex, clut, t0, t1, t2, false, o);
      return;
    }
    rasterTri(fb, tex, clut, t0, t1, t2, true, o);
    rasterTri(fb, tex, clut, t1, t3, t2, true, o);
  }

  return { createFB: createFB, drawGT4: drawGT4, blendChannel: blendChannel };
});
