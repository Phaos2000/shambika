// Mockup toolkit for the panel-layout review: PNG read/write, the panel's 5x7 font
// (parsed from plugin\source\CharLcd.cpp), the real knob/key/LED sprites, and a
// layout drawer. Design mockups only; not plug-in code. No dependencies.
'use strict';
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const REPO = path.resolve(__dirname, '..', '..', '..', '..');
const SRC = path.join(REPO, 'plugin', 'source');
const RES = path.join(REPO, 'plugin', 'resources', 'hardware');

// ---------- PNG
function decode(file) {
  const b = fs.readFileSync(file);
  let p = 8, w, h, bd, ct, plte = null, trns = null; const idat = [];
  while (p < b.length) {
    const len = b.readUInt32BE(p), type = b.toString('ascii', p + 4, p + 8), d = b.subarray(p + 8, p + 8 + len);
    if (type === 'IHDR') { w = d.readUInt32BE(0); h = d.readUInt32BE(4); bd = d[8]; ct = d[9]; if (d[12]) throw new Error('interlaced'); }
    else if (type === 'PLTE') plte = d; else if (type === 'tRNS') trns = d; else if (type === 'IDAT') idat.push(d);
    p += 12 + len;
  }
  const raw = zlib.inflateSync(Buffer.concat(idat));
  const chans = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 }[ct];
  const bpp = Math.max(1, (chans * bd) >> 3), stride = (w * chans * bd + 7) >> 3;
  const out = Buffer.alloc(w * h * 4); let prev = Buffer.alloc(stride), q = 0;
  for (let y = 0; y < h; y++) {
    const f = raw[q++], line = Buffer.from(raw.subarray(q, q + stride)); q += stride;
    for (let i = 0; i < stride; i++) {
      const a = i >= bpp ? line[i - bpp] : 0, up = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
      let v = line[i];
      if (f === 1) v += a; else if (f === 2) v += up; else if (f === 3) v += (a + up) >> 1;
      else if (f === 4) { const pp = a + up - c, pa = Math.abs(pp - a), pb = Math.abs(pp - up), pc = Math.abs(pp - c); v += pa <= pb && pa <= pc ? a : pb <= pc ? up : c; }
      line[i] = v & 255;
    }
    for (let x = 0; x < w; x++) {
      let r, g, bl, al = 255;
      if (ct === 3) {
        const bits = bd, idx = bits === 8 ? line[x] : (line[(x * bits) >> 3] >> (8 - bits - ((x * bits) & 7))) & ((1 << bits) - 1);
        r = plte[idx * 3]; g = plte[idx * 3 + 1]; bl = plte[idx * 3 + 2]; al = trns && idx < trns.length ? trns[idx] : 255;
      } else if (ct === 2) { r = line[x * 3]; g = line[x * 3 + 1]; bl = line[x * 3 + 2]; }
      else if (ct === 6) { r = line[x * 4]; g = line[x * 4 + 1]; bl = line[x * 4 + 2]; al = line[x * 4 + 3]; }
      else if (ct === 0) { r = g = bl = line[x]; } else { r = g = bl = line[x * 2]; al = line[x * 2 + 1]; }
      out.set([r, g, bl, al], (y * w + x) * 4);
    }
    prev = line;
  }
  return { w, h, d: out };
}
const CRC = (() => { const t = new Int32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c; } return t; })();
function crc(buf) { let c = -1; for (const x of buf) c = CRC[(c ^ x) & 255] ^ (c >>> 8); return (c ^ -1) >>> 0; }
function chunk(type, data) { const l = Buffer.alloc(4); l.writeUInt32BE(data.length); const td = Buffer.concat([Buffer.from(type), data]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); }
function encode(im, file) {
  const raw = Buffer.alloc((im.w * 3 + 1) * im.h);
  for (let y = 0; y < im.h; y++) for (let x = 0; x < im.w; x++) { const s = (y * im.w + x) * 4, o = y * (im.w * 3 + 1) + 1 + x * 3; raw[o] = im.d[s]; raw[o + 1] = im.d[s + 1]; raw[o + 2] = im.d[s + 2]; }
  const ih = Buffer.alloc(13); ih.writeUInt32BE(im.w, 0); ih.writeUInt32BE(im.h, 4); ih[8] = 8; ih[9] = 2;
  fs.mkdirSync(path.dirname(file), { recursive: true });
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]));
}

// ---------- canvas
function canvas(w, h, rgb) { const im = { w, h, d: Buffer.alloc(w * h * 4) }; if (rgb) fill(im, 0, 0, w, h, rgb); return im; }
function hex(c) { return typeof c === 'string' ? [parseInt(c.slice(1, 3), 16), parseInt(c.slice(3, 5), 16), parseInt(c.slice(5, 7), 16)] : c; }
function fill(im, x, y, w, h, c) { c = hex(c); for (let j = Math.max(0, y); j < Math.min(im.h, y + h); j++) for (let i = Math.max(0, x); i < Math.min(im.w, x + w); i++) { const o = (j * im.w + i) * 4; im.d[o] = c[0]; im.d[o + 1] = c[1]; im.d[o + 2] = c[2]; im.d[o + 3] = 255; } }
function frame(im, x, y, w, h, c, t = 1) { fill(im, x, y, w, t, c); fill(im, x, y + h - t, w, t, c); fill(im, x, y, t, h, c); fill(im, x + w - t, y, t, h, c); }
function blit(dst, src, dx, dy, sx = 0, sy = 0, w = src.w, h = src.h) {
  for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) {
    const s = ((sy + j) * src.w + sx + i) * 4, X = dx + i, Y = dy + j; if (X < 0 || Y < 0 || X >= dst.w || Y >= dst.h) continue;
    const a = src.d[s + 3]; if (!a) continue; const o = (Y * dst.w + X) * 4;
    for (let k = 0; k < 3; k++) dst.d[o + k] = Math.round((src.d[s + k] * a + dst.d[o + k] * (255 - a)) / 255); dst.d[o + 3] = 255;
  }
}
function crop(src, x, y, w, h) { const im = canvas(w, h); blit(im, { ...src, d: src.d }, 0, 0, x, y, w, h); return im; }
// Area-average resample (what a smooth fit-to-screen scaler roughly does).
function scale(src, f) {
  const w = Math.round(src.w * f), h = Math.round(src.h * f), im = canvas(w, h);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const x0 = x / f, x1 = (x + 1) / f, y0 = y / f, y1 = (y + 1) / f; const acc = [0, 0, 0]; let tot = 0;
    for (let j = Math.floor(y0); j < Math.ceil(y1); j++) for (let i = Math.floor(x0); i < Math.ceil(x1); i++) {
      const wy = Math.min(y1, j + 1) - Math.max(y0, j), wx = Math.min(x1, i + 1) - Math.max(x0, i), wgt = wx * wy; if (wgt <= 0 || i >= src.w || j >= src.h) continue;
      const o = (j * src.w + i) * 4; acc[0] += src.d[o] * wgt; acc[1] += src.d[o + 1] * wgt; acc[2] += src.d[o + 2] * wgt; tot += wgt;
    }
    fill(im, x, y, 1, 1, acc.map(v => Math.round(v / tot)));
  }
  return im;
}

// ---------- font (ROM A00 from CharLcd.cpp; bit n = column n from the left)
const FONT = (() => {
  const t = fs.readFileSync(path.join(SRC, 'CharLcd.cpp'), 'utf8');
  const body = t.slice(t.indexOf('kA00'), t.indexOf('};', t.indexOf('kA00')));
  const rows = [...body.matchAll(/\{([^{}]*)\}/g)].map(m => m[1].split(',').map(s => parseInt(s.trim(), 16)));
  return rows;
})();
function text(im, s, x, y, c, opt = {}) {
  const sc = opt.scale || 1, adv = (opt.adv || 6) * sc, sx = opt.wide || 1;
  if (opt.centre) x -= Math.floor(textW(s, opt) / 2);
  for (let k = 0; k < s.length; k++) {
    const code = s.charCodeAt(k), g = code >= 32 && code < 128 ? FONT[code - 32] : FONT[0];
    for (let r = 0; r < 7; r++) for (let n = 0; n < 5; n++) if ((g[r] >> n) & 1) {
      fill(im, x + k * adv * sx + n * sc * sx, y + r * sc, sc * sx, sc, c);
      if (opt.bold) fill(im, x + k * adv * sx + n * sc * sx + 1, y + r * sc, sc * sx, sc, c);
    }
  }
}
function textW(s, opt = {}) { const sc = opt.scale || 1, sx = opt.wide || 1; return s.length * (opt.adv || 6) * sc * sx - sc * sx + (opt.bold ? 1 : 0); }

// ---------- sprites and palette
const INK = ['#000000', '#000000', '#0a0b0d', '#131518', '#1c1f23', '#272a2e', '#474a50', '#7a7e85', '#f6f6f2', '#ffffff', '#0b0f04', '#1b2607', '#b4e61e', '#3cdc3c', '#f09a1e', '#d83a2a'];
const S = {}; for (const n of ['knob', 'knobdata', 'key', 'keydown', 'ledoff', 'ledgreen', 'ledorange', 'ledred', 'screw', 'logo']) S[n] = decode(path.join(RES, n + '_1x.png'));
const FRAMES = 31, KN = 48;
function knob(im, cx, cy, v) { const f = Math.max(0, Math.min(FRAMES - 1, Math.round(v * (FRAMES - 1)))); blit(im, S.knob, cx - 24, cy - 24, 0, f * KN, KN, KN); }

module.exports = { REPO, decode, encode, canvas, fill, frame, blit, crop, scale, text, textW, INK, S, knob, FONT };
