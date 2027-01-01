(function (root, factory) {
  "use strict";
  var api = factory();
  if (typeof module === "object" && module && module.exports) { module.exports = api; }
  if (root) { root.Scene5 = api; }
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  function beginScene5(width, height) {
    if (typeof document === "undefined" || !document.createElement) {
      // Node fallback: plain object with no-op context (tests never need real canvas here).
      return { canvas: { width: width, height: height }, ctx: null, width: width, height: height };
    }
    var canvas = document.createElement("canvas");
    canvas.width = width; canvas.height = height;
    var ctx = canvas.getContext("2d");
    if (ctx) { try { ctx.imageSmoothingEnabled = false; } catch (e) { void e; } }
    return { canvas: canvas, ctx: ctx, width: width, height: height };
  }

  function readScene5(ctx, w, h) {
    if (!ctx || typeof ctx.getImageData !== "function") throw new TypeError("scene5: readScene5 needs a 2d ctx");
    var img = ctx.getImageData(0, 0, w, h);
    var d = img.data;
    var out = new Uint8Array(w * h * 3);
    for (var i = 0, n = w * h; i < n; i++) {
      out[i*3] = d[i*4] >> 3;
      out[i*3+1] = d[i*4+1] >> 3;
      out[i*3+2] = d[i*4+2] >> 3;
    }
    return out;
  }

  function fbFromScene5(pix, w, h) {
    return { w: w, h: h, pix: pix };
  }

  var _presentCanvas = null;
  function presentScene5(fb, dstCtx, scale) {
    if (!fb || !fb.pix) throw new TypeError("scene5: presentScene5 needs fb {w,h,pix}");
    if (!dstCtx || typeof dstCtx.drawImage !== "function") throw new TypeError("scene5: presentScene5 needs dst ctx");
    var w = fb.w, h = fb.h;
    var s = (typeof scale === "number" && scale > 0) ? scale : 3;
    if (typeof document === "undefined" || !document.createElement) return;
    if (!_presentCanvas) {
      _presentCanvas = document.createElement("canvas");
    }
    _presentCanvas.width = w; _presentCanvas.height = h;
    var pctx = _presentCanvas.getContext("2d");
    if (!pctx) return;
    var img = pctx.createImageData(w, h);
    var d = img.data;
    var pix = fb.pix;
    for (var i = 0, n = w * h; i < n; i++) {
      d[i*4] = pix[i*3] * 8;
      d[i*4+1] = pix[i*3+1] * 8;
      d[i*4+2] = pix[i*3+2] * 8;
      d[i*4+3] = 255;
    }
    pctx.putImageData(img, 0, 0);
    dstCtx.save ? dstCtx.save() : void 0;
    // Caller uses camera transform for world; present must be in identity (bitmap) space.
    // Engine calls with identity transform already set for this blit.
    try { dstCtx.imageSmoothingEnabled = false; } catch (e) { void e; }
    dstCtx.drawImage(_presentCanvas, 0, 0, _presentCanvas.width, _presentCanvas.height, 0, 0, w * s, h * s);
    dstCtx.restore ? dstCtx.restore() : void 0;
  }

  return {
    beginScene5: beginScene5,
    readScene5: readScene5,
    presentScene5: presentScene5,
    fbFromScene5: fbFromScene5,
  };
});
