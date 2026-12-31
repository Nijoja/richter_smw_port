(function (root, factory) {
  "use strict";
  var api = factory();
  if (typeof module === "object" && module && module.exports) { module.exports = api; }
  if (root) { root.PlayerDraw = api; }
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  // 4bpp page UV origin (VRAM page upload origin).
  var PAGE_U0 = 4, PAGE_V0 = 1;

  function rsinF(a) {
    a &= 0xFFF;
    return Math.round(Math.cos(a * Math.PI * 2 / 0x1000) * 0x1000); // placeholder, not used for rsin (rcos)
  }
  function rcosF(a) {
    a &= 0xFFF;
    return Math.round(Math.cos(a * Math.PI * 2 / 0x1000) * 0x1000);
  }
  function rsin_(a) {
    a &= 0xFFF;
    return Math.round(Math.sin(a * Math.PI * 2 / 0x1000) * 0x1000);
  }

  function camXY(cameraX, cameraY) {
    if (typeof cameraX === "object" && cameraX !== null) {
      return { x: cameraX.x || 0, y: cameraX.y || 0 };
    }
    return { x: cameraX || 0, y: cameraY || 0 };
  }

  function getPSX() {
    if (typeof globalThis !== "undefined" && globalThis.PSXData && globalThis.PSXRaster) return { D: globalThis.PSXData, R: globalThis.PSXRaster };
    if (typeof module !== "undefined" && module.exports) {
      // Node: lazy require (bundled for verify script).
      try {
        return { D: require("./psx-data.js"), R: require("./psx-raster.js") };
      } catch (e) { void e; }
    }
    throw new Error("PlayerDraw: PSXData/PSXRaster not loaded");
  }

  function pageForFrame(pages, animCurFrame) {
    if (!pages || !pages.frames || !pages.sprites) throw new TypeError("PlayerDraw: bad pages");
    var idx = (animCurFrame | 0) & 0x7FFF;
    if (idx <= 0 || idx >= pages.frames.length) return null;
    var fr = pages.frames[idx];
    if (!fr || fr.spriteIndex === -1 || fr.spriteIndex === 0xFFFF) return null;
    var sp = pages.sprites[fr.spriteIndex];
    if (!sp) return null;
    return { frame: fr, sprite: sp, w: sp.w, h: sp.h, plane: sp.plane, u0: PAGE_U0, v0: PAGE_V0 };
  }

  function bodyRect(world, pages, cameraX, cameraY, posX, posY, facingLeft, animCurFrame) {
    var cam = camXY(cameraX, cameraY);
    var pg = pageForFrame(pages, animCurFrame);
    if (!pg) return null;
    var sx = Math.floor((posX - cam.x));
    var sy = Math.floor((posY - cam.y));
    var fr = pg.frame;
    var left, top;
    if (facingLeft) left = sx - fr.pivotX - pg.w + 1;
    else left = sx + fr.pivotX;
    top = sy + fr.pivotY;
    return { page: pg, left: left, top: top, w: pg.w, h: pg.h, facingLeft: !!facingLeft };
  }

  function bodyVerts(rect) {
    var left = rect.left, top = rect.top, w = rect.w, h = rect.h;
    var u0, u1;
    if (rect.facingLeft) { u0 = w + 3; u1 = 3; }
    else { u0 = 4; u1 = 4 + w; }
    var v0 = 1, v1 = 1 + h;
    return [
      { x: left, y: top, u: u0, v: v0 },
      { x: left + w, y: top, u: u1, v: v0 },
      { x: left, y: top + h, u: u0, v: v1 },
      { x: left + w, y: top + h, u: u1, v: v1 },
    ];
  }

  function drawBody(fb, world, pages, cameraX, cameraY, effectPages) {
    if (!fb || !world || !world.player) return;
    var psx = getPSX();
    var p = world.player;
    var cam = camXY(cameraX, cameraY);
    var pg = pageForFrame(pages, p.animCurFrame);
    if (!pg) return;
    var facingLeft = (typeof p.facingLeft === "number") ? (p.facingLeft === 1) : (p.facing < 0);
    var rect = bodyRect(world, pages, cam.x, cam.y, p.x, p.y, facingLeft, p.animCurFrame);
    if (!rect) return;
    var paletteId = (typeof p.palette === "number") ? (p.palette & 0x7FFF) : 0x120;
    var ep = effectPages || (typeof __PACK !== "undefined" && __PACK ? __PACK.effectPages : null);
    if (!ep) throw new Error("PlayerDraw.drawBody: effectPages missing");
    var clut = psx.D.psxPalette(ep, paletteId);
    // Session 18 P5: the stage PAL_UNK_OP3 overwrites palettes 0x160..0x16F
    // every 4 frames (d_37d8.c:161-166), so the static F_GAME2 words in
    // effectPages are not what the GPU samples. The engine supplies the live
    // 16-word CLUT for ids whose runtime content differs (ice 0x169).
    if (p.clutWords && p.clutWords.length === 16) clut = p.clutWords;
    var tex = { w: pg.w, h: pg.h, plane: pg.plane, u0: PAGE_U0, v0: PAGE_V0 };
    var verts = bodyVerts(rect);
    var colors = null;
    var useColors = !!p.enableColorBlend;
    if (useColors) {
      var cb = p.cbCorners || [{r:128,g:128,b:128},{r:128,g:128,b:128},{r:128,g:128,b:128},{r:128,g:128,b:128}];
      colors = [
        { r: cb[0].r | 0, g: cb[0].g | 0, b: cb[0].b | 0 },
        { r: cb[1].r | 0, g: cb[1].g | 0, b: cb[1].b | 0 },
        { r: cb[2].r | 0, g: cb[2].g | 0, b: cb[2].b | 0 },
        { r: cb[3].r | 0, g: cb[3].g | 0, b: cb[3].b | 0 },
      ];
    }
    var blendMode = p.blendMode || 0;
    var opts = { colors: useColors, abe: blendMode !== 0, abr: (blendMode !== 0) ? 1 : 0, clutStp: true, maskUV: true };
    psx.R.drawGT4(fb, tex, clut, verts, colors, opts);
  }

  function drawAfterImage(fb, world, pages, cameraX, cameraY, effectPages) {
    if (!fb || !world || !world.afterimage || !world.afterimage.ghosts) return;
    var psx = getPSX();
    var cam = camXY(cameraX, cameraY);
    var ep = effectPages || (typeof __PACK !== "undefined" && __PACK ? __PACK.effectPages : null);
    if (!ep) throw new Error("PlayerDraw.drawAfterImage: effectPages missing");
    for (var gi = 0; gi < world.afterimage.ghosts.length; gi++) {
      var g = world.afterimage.ghosts[gi];
      if (!g || !g.animCurFrame) continue;
      var pg = pageForFrame(pages, g.animCurFrame);
      if (!pg) continue;
      var facingLeft = !!g.facingLeft;
      var rect = bodyRect(world, pages, cam.x, cam.y, g.x, g.y, facingLeft, g.animCurFrame);
      if (!rect) continue;
      var paletteId = (typeof g.palette === "number") ? (g.palette & 0x7FFF) : 0x120;
      var clut = psx.D.psxPalette(ep, paletteId);
      var tex = { w: pg.w, h: pg.h, plane: pg.plane, u0: PAGE_U0, v0: PAGE_V0 };
      var verts = bodyVerts(rect);
      var r0 = g.r0 | 0, b0 = g.b0 | 0;
      var colors = [
        { r: r0, g: r0, b: b0 },
        { r: r0, g: r0, b: b0 },
        { r: r0, g: r0, b: b0 },
        { r: r0, g: r0, b: b0 },
      ];
      var blendMode = g.blendMode || 0;
      var opts = { colors: true, abe: blendMode !== 0, abr: (blendMode !== 0) ? 1 : 0, clutStp: true, maskUV: true };
      psx.R.drawGT4(fb, tex, clut, verts, colors, opts);
    }
  }

  function blinkWobble(unk82) {
    var wobX = Math.floor(((rcosF(unk82) >> 4) * 3) / 4096);
    var wobY = Math.floor(((rsin_(unk82) >> 4) * 3 * 2) / 256);
    return { wobX: wobX, wobY: wobY };
  }

  function drawBlink(fb, world, pages, cameraX, cameraY, effectPages) {
    if (!fb || !world) return;
    var psx = getPSX();
    var cam = camXY(cameraX, cameraY);
    var ep = effectPages || (typeof __PACK !== "undefined" && __PACK ? __PACK.effectPages : null);
    if (!ep) throw new Error("PlayerDraw.drawBlink: effectPages missing");
    var p = world.player;
    if (!p) return;
    var list = (world.projectiles || []).filter(function (pr) {
      return pr && pr.entityId === 31 && !pr.dead && typeof pr.blinkAlpha === "number" && pr.blinkAlpha > 0 && pr.blinkVerts && pr.blinkVerts.length === 8;
    });
    // Native OT: equal priority 150, higher primindex draws first (addPrim prepends).
    list.sort(function (a, b) {
      var pa = (typeof a.blinkPrimIndex === "number") ? a.blinkPrimIndex : ((a.params || 0) >>> 8);
      var pb = (typeof b.blinkPrimIndex === "number") ? b.blinkPrimIndex : ((b.params || 0) >>> 8);
      return pb - pa;
    });
    if (list.length === 0) return;
    // Current frame (blink uses player animCurFrame sprite).
    var pg = pageForFrame(pages, p.animCurFrame);
    if (!pg) return;
    var facingLeft = (typeof p.facingLeft === "number") ? (p.facingLeft === 1) : (p.facing < 0);
    var rect = bodyRect(world, pages, cam.x, cam.y, p.x, p.y, facingLeft, p.animCurFrame);
    if (!rect) return;
    var tex = { w: pg.w, h: pg.h, plane: pg.plane, u0: PAGE_U0, v0: PAGE_V0 };
    var w = pg.w, h = pg.h;
    var hw = Math.floor(w / 2), hh = Math.floor(h / 2);
    var left = rect.left, top = rect.top;
    for (var li = 0; li < list.length; li++) {
      var pr = list[li];
      var row = pr.blinkRowData;
      var clutId = (row && typeof row[3] === "number") ? row[3] : (typeof pr.blinkClut === "number" ? pr.blinkClut : 0x15F);
      var drawMode = (typeof pr.blinkDrawMode === "number") ? pr.blinkDrawMode : ((row ? row[8] : 0x31) + 0x304);
      var gpuTpage = (0x18 + (drawMode & 0x60)) & 0xFFFF;
      var abr = (gpuTpage >> 5) & 3;
      var clut = psx.D.psxPalette(ep, clutId);
      var opts = { colors: true, abe: true, abr: abr, clutStp: true, maskUV: true };
      var pinwheel = !!pr.blinkPinwheel;
      var unk82 = (typeof pr.blinkUnk82 === "number") ? pr.blinkUnk82 : 0;
      var wob = blinkWobble(unk82);
      // Centre in fb coords (see module header mapping via pose-canvas rectX).
      var cx, cy;
      if (facingLeft) { cx = (Math.floor(p.x - cam.x) - pg.frame.pivotX - hw + wob.wobX); cy = (Math.floor(p.y - cam.y) + pg.frame.pivotY + hh - wob.wobY); }
      else { cx = (Math.floor(p.x - cam.x) + pg.frame.pivotX + hw + wob.wobX); cy = (Math.floor(p.y - cam.y) + pg.frame.pivotY + hh - wob.wobY); }
      if (!pinwheel) {
        // Slices: [x0,x1) x [yTop,yBot)
        var x0 = left, x1 = left + w;
        var u0, u1;
        if (facingLeft) { u0 = w + 3; u1 = 3; }
        else { u0 = 4; u1 = 4 + w; }
        for (var i = 0; i < 8; i++) {
          var v = pr.blinkVerts[i];
          var yTop = top + Math.floor(h * i / 8);
          var yBot = top + Math.floor(h * (i + 1) / 8);
          var vTop = 1 + Math.floor(h * i / 8);
          var vBot = 1 + Math.floor(h * (i + 1) / 8);
          var verts = [
            { x: x0, y: yTop, u: u0, v: vTop },
            { x: x1, y: yTop, u: u1, v: vTop },
            { x: x0, y: yBot, u: u0, v: vBot },
            { x: x1, y: yBot, u: u1, v: vBot },
          ];
          var colors = [
            { r: v.r0 | 0, g: v.g0 | 0, b: v.b0 | 0 },
            { r: v.r1 | 0, g: v.g1 | 0, b: v.b1 | 0 },
            { r: v.r2 | 0, g: v.g2 | 0, b: v.b2 | 0 },
            { r: v.r3 | 0, g: v.g3 | 0, b: v.b3 | 0 },
          ];
          psx.R.drawGT4(fb, tex, clut, verts, colors, opts);
        }
      } else {
        // Pinwheel: 8 perimeter tiles, centre colour 0.
        var cu = 4 + hw, cv = 1 + hh;
        for (var j = 0; j < 8; j++) {
          var ax, ay, bx, by;
          if (!facingLeft) {
            if (j === 0) { ax = left; ay = top; bx = left + hw; by = top; }
            else if (j === 1) { ax = left + hw; ay = top; bx = left + w; by = top; }
            else if (j === 2) { ax = left + w; ay = top; bx = left + w; by = top + hh; }
            else if (j === 3) { ax = left + w; ay = top + hh; bx = left + w; by = top + h; }
            else if (j === 4) { ax = left + w; ay = top + h; bx = left + hw; by = top + h; }
            else if (j === 5) { ax = left + hw; ay = top + h; bx = left; by = top + h; }
            else if (j === 6) { ax = left; ay = top + h; bx = left; by = top + hh; }
            else { ax = left; ay = top + hh; bx = left; by = top; }
          } else {
            // left-facing: right edge is at rectX, left edge at rectX-w.
            // left = sx - xPivot - w + 1; rectX_fb = left + w - 1 (= sx - xPivot).
            var rx = left + w - 1; // rectX in fb (right edge)
            if (j === 0) { ax = rx; ay = top; bx = rx - hw; by = top; }
            else if (j === 1) { ax = rx - hw; ay = top; bx = rx - w; by = top; }
            else if (j === 2) { ax = rx - w; ay = top; bx = rx - w; by = top + hh; }
            else if (j === 3) { ax = rx - w; ay = top + hh; bx = rx - w; by = top + h; }
            else if (j === 4) { ax = rx - w; ay = top + h; bx = rx - hw; by = top + h; }
            else if (j === 5) { ax = rx - hw; ay = top + h; bx = rx; by = top + h; }
            else if (j === 6) { ax = rx; ay = top + h; bx = rx; by = top + hh; }
            else { ax = rx; ay = top + hh; bx = rx; by = top; }
          }
          var au, av, bu, bv;
          if (j === 0) { au = 4; av = 1; bu = 4 + hw; bv = 1; }
          else if (j === 1) { au = 4 + hw; av = 1; bu = 4 + w; bv = 1; }
          else if (j === 2) { au = 4 + w; av = 1; bu = 4 + w; bv = 1 + hh; }
          else if (j === 3) { au = 4 + w; av = 1 + hh; bu = 4 + w; bv = 1 + h; }
          else if (j === 4) { au = 4 + w; av = 1 + h; bu = 4 + hw; bv = 1 + h; }
          else if (j === 5) { au = 4 + hw; av = 1 + h; bu = 4; bv = 1 + h; }
          else if (j === 6) { au = 4; av = 1 + h; bu = 4; bv = 1 + hh; }
          else { au = 4; av = 1 + hh; bu = 4; bv = 1; }
          var bv_ = pr.blinkVerts[j];
          var verts2 = [
            { x: ax, y: ay, u: au, v: av },
            { x: bx, y: by, u: bu, v: bv },
            { x: cx, y: cy, u: cu, v: cv },
            { x: cx, y: cy, u: cu, v: cv },
          ];
          var colors2 = [
            { r: bv_.r0 | 0, g: bv_.g0 | 0, b: bv_.b0 | 0 },
            { r: bv_.r1 | 0, g: bv_.g1 | 0, b: bv_.b1 | 0 },
            { r: 0, g: 0, b: 0 },
            { r: 0, g: 0, b: 0 },
          ];
          psx.R.drawGT4(fb, tex, clut, verts2, colors2, opts);
        }
      }
    }
  }

  function drawPlayerLayer(fb, world, pages, cameraX, cameraY, effectPages) {
    // Native priority order: afterimage 146 -> body -> E31 150 -> whip 152.
    drawAfterImage(fb, world, pages, cameraX, cameraY, effectPages);
    drawBody(fb, world, pages, cameraX, cameraY, effectPages);
    // Arm (PLAYER+2) is staged separately by the engine via PNG quantization;
    // see engine draw top. Whip rope is PLAYER+4, drawn after present.
    drawBlink(fb, world, pages, cameraX, cameraY, effectPages);
    // Whip (152): staged by engine after presentScene5 (order preserved).
  }

  return {
    drawBody: drawBody,
    drawAfterImage: drawAfterImage,
    drawBlink: drawBlink,
    drawPlayerLayer: drawPlayerLayer,
    pageForFrame: pageForFrame,
  };
});
