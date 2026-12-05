// Prints a region of a PNG as ink indices (? = not an ink). Usage: node probe.js file x y w h
'use strict';
const P = require('./pl.js');
const [f, x, y, w, h] = process.argv.slice(2);
const im = P.decode(f);
const inks = P.INK.map(c => c.toLowerCase());
const hx = n => n.toString(16).padStart(2, '0');
for (let j = +y; j < +y + +h; j++) {
  let s = String(j).padStart(4) + ' ';
  for (let i = +x; i < +x + +w; i++) {
    const o = (j * im.w + i) * 4, c = '#' + hx(im.d[o]) + hx(im.d[o + 1]) + hx(im.d[o + 2]);
    const k = inks.lastIndexOf(c); s += k < 0 ? '?' : k.toString(16);
  }
  console.log(s);
}
