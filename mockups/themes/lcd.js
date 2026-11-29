// Mockup drawing code for the eureka-vst hardware theme (design only, not plug-in source).
// Everything is drawn as SVG in millimetres, using the board measurements in
// docs/themes/THEMES_DESIGN.md section 2.1, so proportions are the real ones at any size.
(function () {
  'use strict';

  // ---- 5x7 character font, codes 0x20..0x7F, five column bytes each, bit 0 = top row.
  // Standard HD44780-style shapes; 0x5C is the yen sign, 0x7E right arrow, 0x7F left arrow (ROM A00).
  // Written from memory: individual glyphs still need checking against the KS0066U datasheet table.
  const FONT = `
0000000000 00005F0000 0007000700 147F147F14 242A7F2A12 2313086462 3649552250 0005030000
001C224100 0041221C00 14083E0814 08083E0808 0050300000 0808080808 0060600000 2010080402
3E5149453E 00427F4000 4261514946 2141454B31 1814127F10 2745454539 3C4A494930 0171090503
3649494936 064949291E 0036360000 0056360000 0814224100 1414141414 0041221408 0201510906
324979413E 7E1111117E 7F49494936 3E41414122 7F4141221C 7F49494941 7F09090901 3E4149497A
7F0808087F 00417F4100 2040413F01 7F08142241 7F40404040 7F020C027F 7F0408107F 3E4141413E
7F09090906 3E4151215E 7F09192946 4649494931 01017F0101 3F4040403F 1F2040201F 3F4038403F
6314081463 0708700807 6151494543 007F414100 15167C1615 0041417F00 0402010204 4040404040
0001020400 2054545478 7F48444438 3844444420 384444487F 3854545418 087E090102 0C5252523E
7F08040478 00447D4000 2040443D00 7F10284400 00417F4000 7C04180478 7C08040478 3844444438
7C14141408 081414187C 7C08040408 4854545420 043F444020 3C4040207C 1C2040201C 3C4030403C
4428102844 0C5050503C 4464544C44 0008364100 00007F0000 0041360800 08082A1C08 081C2A0808
`.trim().split(/\s+/);

  // ---- Firmware custom characters, codes 1..7 (controller/resources/characters.py), verbatim.
  const CUSTOM = [
    ['...X.', '...XX', '...XX', '...X.', '...X.', '.XXX.', 'XXXX.', '.XX..'],  // 1 note
    ['.....', '.....', '..X..', '..X..', '.XXX.', 'XXXXX', 'XXXXX', '.....'],  // 2 small hill
    ['.....', '.....', '.X...', 'X.X.X', '...X.', '.....', '.....', '.....'],  // 3 wave
    ['....X', '....X', '....X', '...XX', '...XX', '.....', 'X..X.', '.XX..'],  // 4 tied note
    ['.....', 'XX..X', 'XX.XX', '..XX.', '...X.', '..X..', '..X..', '.X...'],  // 5 rest
    ['.....', 'X....', '.X...', '..X..', '...X.', '....X', '.....', '.....'],  // 6 backslash
    ['..X..', '.....', '..X..', '.....', '..X..', '.....', '..X..', '.....'],  // 7 dotted bar
  ];

  // Returns 8 rows, each an array of 5 booleans.
  function glyph(code) {
    const rows = [];
    if (code >= 1 && code <= 7) {
      for (const r of CUSTOM[code - 1]) rows.push([...r].map(ch => ch === 'X'));
      return rows;
    }
    if (code === 0xFF) {
      for (let y = 0; y < 8; y++) rows.push([true, true, true, true, true]);
      return rows;
    }
    const hex = FONT[code - 0x20] || FONT[0];
    const cols = [];
    for (let i = 0; i < 5; i++) cols.push(parseInt(hex.substr(i * 2, 2), 16));
    for (let y = 0; y < 8; y++) rows.push(cols.map(c => y < 7 && ((c >> y) & 1) === 1));
    return rows;
  }

  // ---- LCD geometry, millimetres (GDM4002A datasheet).
  const DOT_W = 0.60, DOT_H = 0.65, DOT_PX = 0.65, DOT_PY = 0.70;   // dot size and dot pitch
  const CELL_PX = 3.70, CELL_PY = 5.95;                              // character pitch
  const TEXT_W = 39 * CELL_PX + 5 * DOT_PX - 0.05;                   // 147.5
  const TEXT_H = CELL_PY + 8 * DOT_PY - 0.05;                        // 11.5

  // ---- Board geometry, millimetres, origin board top-left (THEMES_DESIGN.md 2.1).
  const G = {
    board: { w: 259.7, h: 156.2 },
    module: { x: 37.1, y: 63.2, w: 181.8, h: 33.4 },
    view: { w: 152.5, h: 16.5 },                 // datasheet viewing area
    lcdCentre: { x: 128.0, y: 79.9 },
    potX: [74.3, 111.7, 149.2, 186.6], potY: [46.4, 109.3],
    swX: [67.9, 85.7, 103.5, 121.2, 139.0, 156.8, 174.6, 192.4], swY: 140.9,
    ledY: 130.4,                                  // raster estimate
    enc: { x: 235.8, y: 80.5 },                   // raster estimate
    // Part LEDs: 2 columns x 3 rows left of S1, snapped to the 4.445 mm unit (estimate).
    partX: [50.1, 54.6], partY: [130.4, 135.65, 140.9],
    status: { x: 41.2, y: 140.9 },                // estimate
  };

  // ---- LCD colour variants (palette data only).
  const PALETTES = {
    stock:  { name: 'Yellow-green on black', note: 'Stock kit LCD (GDM4002A, negative). Default (decision Q47).',
              glass: '#0b0f07', off: '#151b0c', on: '#cfe642', glow: '#b8d820', glowAmt: 0.55, bezel: '#17181a', light: '#2a3410' },
    optrex: { name: 'Optrex green on black', note: 'Optrex alternative: green characters, dark frame like the other LCDs (user, Q57).',
              glass: '#06100a', off: '#0d1c12', on: '#46e874', glow: '#22d458', glowAmt: 0.55, bezel: '#17181a', light: '#0e3018' },
    blue:   { name: 'Blue (white on blue)', note: 'TubeOhm TuBika style blue negative LCD (builder claim).',
              glass: '#1634cf', off: '#1b3bd8', on: '#f2f5ff', glow: '#bfd0ff', glowAmt: 0.35, bezel: '#17181a', light: '#3a5cff' },
    bw:     { name: 'Black / white', note: 'Custom-build look: white characters on black (builder claim; polarity is an open question).',
              glass: '#08090a', off: '#121315', on: '#f1f1ec', glow: '#ffffff', glowAmt: 0.30, bezel: '#17181a', light: '#26282c' },
    oled:   { name: 'OLED yellow (extra)', note: 'Raystar OLED: unlit dots invisible, no backlight glow (builder claim). Not one of the four LCD colours.',
              glass: '#000000', off: null, on: '#ffd21e', glow: '#ffd21e', glowAmt: 0.12, bezel: '#17181a', light: null },
  };

  // ---- Plug-in pages written in LCD style (decision Q50: the plug-in's own pages, not firmware copies).
  const BAR = '\x07';
  const col = (n, v) => (n + '    ').slice(0, 4) + ('     ' + v).slice(-5);
  const line = (...c) => c.join(BAR).padEnd(40).slice(0, 40);
  const PAGES = {
    osc: { sw: 0, title: 'Oscillators', knobs: [0.10, 0.00, 0.50, 0.50, 0.30, 0.25, 0.25, 0.60],
      lines: [line(col('Wave', 'saw'), col('para', '0'), col('rang', '0'), col('tune', '0')),
              line(col('wave', 'squa'), col('para', '32'), col('rang', '-12'), col('tune', '12'))] },
    filter: { sw: 1, title: 'Filter', knobs: [0.75, 0.10, 0.00, 0.33, 0.62, 0.50, 0.00, 0.00],
      lines: [line(col('Freq', '96'), col('reso', '12'), col('mode', 'lp'), col('modl', '4p')),
              line(col('env2', '32'), col('lfo2', '0'), col('vari', '--'), '         ')] },
    env: { sw: 2, title: 'Envelope and LFO', knobs: [0.00, 0.31, 0.16, 0.47, 0.00, 0.38, 0.00, 0.00],
      lines: [line(col('Attk', '0'), col('deca', '40'), col('sust', '20'), col('rele', '60')),
              line(col('lfo1', 'tri'), col('rate', '48'), col('sync', 'free'), col('e/l', '1'))] },
    mod: { sw: 3, title: 'Modulation', knobs: [0.00, 0.20, 0.10, 0.62, 0.00, 0.20, 0.25, 0.00],
      lines: [line(col('Mod.', '1'), col('srce', 'lfo1'), col('dest', 'prm1'), col('amnt', '32')),
              line(col('modf', '1'), col('in1', 'lfo1'), col('in2', 'lfo2'), col('op', 'add'))] },
    add: { sw: 6, title: 'Plug-in additions (not on the hardware)', knobs: [1, 1, 1, 1, 1, 1, 0, 0],
      lines: [line(col('Addn', 'all'), col('pan', 'on'), col('yam', 'on'), col('unis', 'on')),
              line(col('vmod', 'on'), col('rout', 'on'), col('outs', 'off'), col('4pm', 'off'))] },
    lib: { sw: 7, title: 'Library', knobs: [0, 0, 0, 0, 0, 0, 0, 0], cursor: { row: 0, col: 7, mode: 'underline' },
      lines: [('\x01 A001 init          part 1  ' + '\x02\x03\x04\x05\x06').padEnd(40).slice(0, 40),
              line('load     ', 'save     ', 'init     ', col('part', '1'))] },
  };
  const PAGE_FOR_SWITCH = ['osc', 'filter', 'env', 'mod', null, null, 'add', 'lib'];
  // Printed legends are NOT verified (case drawing text is outlined). These follow the manual's page map.
  const LEGENDS = ['OSC MIX', 'FILTER', 'ENV LFO', 'MOD', 'KEYB SEQ', 'MULTI', 'PERF', 'LIBRARY'];

  let uid = 0;
  const f = n => (Math.round(n * 1000) / 1000).toString();

  // Dot paths for a 40x2 screen. Origin = top-left of the first character.
  function dotPaths(lines, cursor) {
    let on = '', off = '';
    const s = 0.03;  // inset; the path is stroked 0.06 with round joins, which rounds the dot corners
    for (let r = 0; r < 2; r++) {
      const text = lines[r] || '';
      for (let c = 0; c < 40; c++) {
        let g = glyph(c < text.length ? text.charCodeAt(c) : 32);
        if (cursor && cursor.row === r && cursor.col === c) {
          if (cursor.mode === 'block') g = glyph(0xFF);
          else g = g.map((row, y) => (y === 7 ? [true, true, true, true, true] : row));
        }
        for (let y = 0; y < 8; y++) for (let x = 0; x < 5; x++) {
          const d = 'M' + f(c * CELL_PX + x * DOT_PX + s) + ' ' + f(r * CELL_PY + y * DOT_PY + s) +
                    'h' + f(DOT_W - 2 * s) + 'v' + f(DOT_H - 2 * s) + 'h-' + f(DOT_W - 2 * s) + 'z';
          if (g[y][x]) on += d; else off += d;
        }
      }
    }
    return { on, off };
  }

  // The LCD module in board coordinates: module board, bezel, glass, dots.
  function lcdGroup(lines, pal, cursor, id) {
    const m = G.module, cx = G.lcdCentre.x, cy = G.lcdCentre.y;
    const vx = cx - G.view.w / 2, vy = cy - G.view.h / 2;
    const bz = { x: vx - 6.2, y: vy - 5.0, w: G.view.w + 12.4, h: G.view.h + 10.0 };  // bezel size: estimate
    const tx = cx - TEXT_W / 2, ty = cy - TEXT_H / 2;
    const p = dotPaths(lines, cursor);
    const dot = (d, fill, extra) => `<path d="${d}" fill="${fill}" stroke="${fill}" stroke-width="0.06" stroke-linejoin="round" ${extra || ''}/>`;
    let s = `<defs>
      <filter id="glow${id}" x="-5%" y="-40%" width="110%" height="180%"><feGaussianBlur stdDeviation="0.55"/></filter>
      <linearGradient id="sheen${id}" x1="0" y1="0" x2="0" y2="1">
        <stop offset="0" stop-color="#fff" stop-opacity="0.07"/><stop offset="0.45" stop-color="#fff" stop-opacity="0"/>
        <stop offset="1" stop-color="#000" stop-opacity="0.18"/></linearGradient>
      <radialGradient id="back${id}" cx="0.5" cy="0.5" r="0.75">
        <stop offset="0" stop-color="${pal.light || pal.glass}" stop-opacity="${pal.light ? 0.55 : 0}"/>
        <stop offset="1" stop-color="${pal.light || pal.glass}" stop-opacity="0"/></radialGradient>
    </defs>`;
    s += `<rect x="${m.x}" y="${m.y}" width="${m.w}" height="${m.h}" rx="0.8" fill="#0d0e0f" stroke="#232527" stroke-width="0.25"/>`;
    s += `<rect x="${f(bz.x)}" y="${f(bz.y)}" width="${f(bz.w)}" height="${f(bz.h)}" rx="0.9" fill="${pal.bezel}" stroke="#000" stroke-opacity="0.5" stroke-width="0.2"/>`;
    s += `<rect x="${f(vx)}" y="${f(vy)}" width="${G.view.w}" height="${G.view.h}" rx="0.5" fill="${pal.glass}"/>`;
    s += `<rect x="${f(vx)}" y="${f(vy)}" width="${G.view.w}" height="${G.view.h}" rx="0.5" fill="url(#back${id})"/>`;
    s += `<g transform="translate(${f(tx)} ${f(ty)})">`;
    if (pal.off) s += dot(p.off, pal.off);
    s += `<path d="${p.on}" fill="${pal.glow}" stroke="${pal.glow}" stroke-width="0.3" opacity="${pal.glowAmt}" filter="url(#glow${id})"/>`;
    s += dot(p.on, pal.on);
    s += `</g>`;
    s += `<rect x="${f(vx)}" y="${f(vy)}" width="${G.view.w}" height="${G.view.h}" rx="0.5" fill="url(#sheen${id})"/>`;
    return s;
  }

  // The acrylic is a black mirror, drawn with the limits of 1990s screen graphics, not with physical dirt:
  // a short palette ramp in flat bands, ordered dither (75 / 50 / 25 per cent) where two bands meet,
  // hard-edged mirror images of knobs, keys and LEDs, and hard highlights. No soft glows, no blur.
  // Dither cell: 0.5 mm. Drawn under the LCD and the controls.
  function gloss(w, h, id, rx) {
    const c = 0.5, sq = (x, y) => `<rect x="${x}" y="${y}" width="${c}" height="${c}" fill="#fff"/>`;
    const pat = (n, body) => `<pattern id="d${n}${id}" width="${2 * c}" height="${2 * c}" patternUnits="userSpaceOnUse">${body}</pattern>`;
    let d = `<defs><clipPath id="pc${id}"><rect width="${f(w)}" height="${f(h)}" rx="${rx}"/></clipPath>` +
      pat(75, sq(0, 0) + sq(c, c) + sq(c, 0)) + pat(50, sq(0, 0) + sq(c, c)) + pat(25, sq(0, 0)) + `</defs>`;
    d += `<g pointer-events="none" clip-path="url(#pc${id})" shape-rendering="crispEdges">`;
    const step = 0.028, t = 3;                                     // each band adds one palette step; 3 mm per dither strip
    for (const k of [0.60, 0.42, 0.26, 0.12]) {
      const y = Math.round(h * k);
      d += `<g opacity="${step}"><rect width="${f(w)}" height="${y}" fill="#fff"/>` +
        [75, 50, 25].map((n, i) => `<rect x="0" y="${y + i * t}" width="${f(w)}" height="${t}" fill="url(#d${n}${id})"/>`).join("") + `</g>`;
    }
    d += `<rect x="0" y="0" width="${f(w)}" height="0.5" fill="#fff" opacity="0.22"/><rect x="0" y="${f(h - 0.5)}" width="${f(w)}" height="0.5" fill="#000" opacity="0.6"/></g>`;
    return d;
  }

  function knob(x, y, v, r, id, pointer) {
    const a = (-135 + 270 * v) * Math.PI / 180;
    const px = Math.sin(a), py = -Math.cos(a);
    // Concentric, flat tones only: shadow, skirt, top face, one hard highlight arc on the face.
    const rt = r * 0.72, rh = r * 0.4;
    let s = `<circle cx="${x}" cy="${f(y + 0.6)}" r="${f(r + 0.3)}" fill="#000"/>`;
    s += `<circle cx="${x}" cy="${y}" r="${r}" fill="#2a2c2f" stroke="#000" stroke-width="0.3"/>`;
    s += `<circle cx="${x}" cy="${y}" r="${f(rt)}" fill="#17181a" stroke="#3d4044" stroke-width="0.3"/>`;
    s += `<path d="M${f(x - rh * 0.966)} ${f(y - rh * 0.259)}A${f(rh)} ${f(rh)} 0 0 1 ${f(x - rh * 0.259)} ${f(y - rh * 0.966)}" fill="none" stroke="#fff" stroke-opacity="0.5" stroke-width="0.5"/>`;
    if (pointer) s += `<line x1="${f(x + px * r * 0.56)}" y1="${f(y + py * r * 0.56)}" x2="${f(x + px * r * 0.96)}" y2="${f(y + py * r * 0.96)}" stroke="#ecece6" stroke-width="0.7" stroke-linecap="round"/>`;
    return s;
  }

  function led(x, y, state, guess) {
    const c = { off: '#2b2d2f', green: '#4dff6a', orange: '#ff9a2e', dim: '#2f7a3c' }[state];
    let s = '';
    if (state === 'green' || state === 'orange') s += `<circle cx="${x}" cy="${y}" r="3.1" fill="${c}" opacity="0.22"/>`;
    s += `<circle class="${guess ? 'guess' : ''}" cx="${x}" cy="${y}" r="1.5" fill="${c}" stroke="#000" stroke-width="0.25"/>`;
    s += `<circle cx="${f(x - 0.4)}" cy="${f(y - 0.45)}" r="0.45" fill="#fff" opacity="${state === 'off' ? 0.12 : 0.55}"/>`;
    return s;
  }

  // opts: page (key of PAGES), palette (key of PALETTES), crop: 'full' | 'compact' | 'lcd' | 'closeup',
  //       guesses (bool: outline the parts whose position or text is not verified), lines/cursor override.
  function panelSvg(opts) {
    const id = ++uid;
    const page = PAGES[opts.page || 'osc'];
    const pal = PALETTES[opts.palette || 'stock'];
    const lines = opts.lines || page.lines;
    const cursor = opts.cursor !== undefined ? opts.cursor : page.cursor;
    const crop = opts.crop || 'full';
    const B = G.board;
    const boxes = {
      full: [0, 0, B.w, B.h],
      compact: [28.9, 30.85, 200.0, 124.5],          // LCD, 8 knobs, S1-S8 only (design 4.4), 45 x 28 units
      lcd: [G.module.x - 1, G.module.y - 1, G.module.w + 2, G.module.h + 2],
      closeup: [G.lcdCentre.x - TEXT_W / 2 - 1.5, G.lcdCentre.y - TEXT_H / 2 - 2.5, 41, 16.5],
    };
    const vb = boxes[crop];
    let s = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="${vb.map(f).join(' ')}" class="panel crop-${crop}${opts.guesses ? ' show-guesses' : ''}" role="img" aria-label="Ambika hardware theme mockup">`;
    s += `<defs>
      <linearGradient id="plate${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#060607"/><stop offset="1" stop-color="#060607"/></linearGradient>
      <radialGradient id="cap${id}" cx="0.4" cy="0.3" r="0.9"><stop offset="0" stop-color="#45484c"/><stop offset="0.32" stop-color="#45484c"/><stop offset="0.32" stop-color="#2b2d30"/><stop offset="0.62" stop-color="#2b2d30"/><stop offset="0.62" stop-color="#191a1c"/><stop offset="0.86" stop-color="#191a1c"/><stop offset="0.86" stop-color="#0c0d0e"/><stop offset="1" stop-color="#0c0d0e"/></radialGradient>
      <linearGradient id="top${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#303235"/><stop offset="0.5" stop-color="#303235"/><stop offset="0.5" stop-color="#1b1c1e"/><stop offset="1" stop-color="#1b1c1e"/></linearGradient>
      <linearGradient id="key${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#36383c"/><stop offset="0.34" stop-color="#36383c"/><stop offset="0.34" stop-color="#232528"/><stop offset="0.67" stop-color="#232528"/><stop offset="0.67" stop-color="#121315"/><stop offset="1" stop-color="#121315"/></linearGradient>
    </defs>`;
    if (crop === 'full' || crop === 'compact') {
      s += `<rect x="0" y="0" width="${B.w}" height="${B.h}" rx="${crop === 'full' ? 4 : 0}" fill="url(#plate${id})" stroke="#000" stroke-width="0.4"/>`;
      if (crop === 'full') for (const [x, y] of [[6.5, 6.5], [B.w - 6.5, 6.5], [6.5, B.h - 6.5], [B.w - 6.5, B.h - 6.5]]) {
        s += `<g class="guess-g"><circle class="guess" cx="${x}" cy="${y}" r="2.3" fill="#2a2c2f" stroke="#000" stroke-width="0.3"/><path d="M${x - 1.3} ${y}h2.6M${x} ${y - 1.3}v2.6" stroke="#0a0a0a" stroke-width="0.45"/></g>`;
      }
    } else {
      s += `<rect x="${f(vb[0])}" y="${f(vb[1])}" width="${f(vb[2])}" height="${f(vb[3])}" fill="#101112"/>`;
    }
    if (crop === 'full' || crop === 'compact') s += gloss(B.w, B.h, id, crop === 'full' ? 4 : 0);
    s += lcdGroup(lines, pal, cursor, id);
    if (crop === 'full' || crop === 'compact') {
      let k = 0;
      for (const y of G.potY) for (const x of G.potX) s += knob(x, y, page.knobs[k++], 6.6, id, true);
      const activeSw = opts.activeSwitch !== undefined ? opts.activeSwitch : page.sw;
      G.swX.forEach((x, i) => {
        s += led(x, G.ledY, i === activeSw ? 'green' : 'off', true);
        s += `<g class="sw" data-sw="${i}"><rect x="${f(x - 3.9)}" y="${f(G.swY - 3.9 + 0.5)}" width="7.8" height="7.8" rx="0.9" fill="#000" opacity="0.5"/>` +
             `<rect x="${f(x - 3.9)}" y="${f(G.swY - 3.9)}" width="7.8" height="7.8" rx="0.9" fill="url(#key${id})" stroke="#050505" stroke-width="0.3"/>` +
             `<rect x="${f(x - 3.0)}" y="${f(G.swY - 3.0)}" width="6.0" height="6.0" rx="0.6" fill="#1c1d20" opacity="0.8"/></g>`;
        s += `<text class="legend guess-t" x="${x}" y="${f(G.swY + 9.1)}">${LEGENDS[i]}</text>`;
      });
      if (crop === 'full') {
        s += `<g class="enc">${knob(G.enc.x, G.enc.y, 0, 8.2, id, false)}<circle class="guess" cx="${G.enc.x}" cy="${G.enc.y}" r="8.2" fill="none"/></g>`;
        const parts = ['green', 'orange', 'orange', 'off', 'off', 'off'];
        let n = 0;
        for (const y of G.partY) for (const x of G.partX) s += led(x, y, parts[n++], true);
        s += led(G.status.x, G.status.y, 'dim', true);
        s += `<text class="legend guess-t" x="${f((G.partX[0] + G.partX[1]) / 2)}" y="${f(G.swY + 9.1)}">PART</text>`;
        s += `<text class="legend guess-t" x="${G.enc.x}" y="${f(G.enc.y + 14.2)}">DATA</text>`;
      }
    }
    s += `</svg>`;
    return s;
  }

  // ---- All-controls panel: every plug-in control at once, built from the hardware's parts.
  // Grid: unit u = 4.445 mm (hardware switch pitch / 4). Control pitch 4u = 17.78 mm (the hardware
  // switch pitch) in 16 columns; row pitch 8u; panel 68u x 42u = 302.26 x 186.69 mm (1.62 : 1).
  const U = 4.445, P = 4 * U;
  const FULL = { w: 68 * U, h: 42 * U, colX: i => P + i * P, rowY: r => (14 + 8 * r) * U, lcdCy: 2 * U + 16.7 };
  const SECTIONS = [
    { row: 0, col: 0, title: 'OSC 1', k: ['SHAPE', 'PARAM', 'RANGE', 'TUNE'] },
    { row: 0, col: 4, title: 'OSC 2', k: ['SHAPE', 'PARAM', 'RANGE', 'TUNE'] },
    { row: 0, col: 8, title: 'MIXER', k: ['BALANCE', 'XMOD', 'AMOUNT', 'SUB', 'SUB LVL', 'NOISE', 'FUZZ', 'CRUSH'] },
    { row: 1, col: 0, title: 'FILTER', k: ['CUTOFF', 'RESO', 'MODE', 'MODEL', 'VARIANT', 'ENV 2', 'LFO 2'] },
    { row: 1, col: 7, title: 'VOICE LFO', k: ['SHAPE', 'RATE'] },
    { row: 1, col: 9, title: 'ENVELOPE 1 + LFO 1', k: ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE', 'SHAPE', 'RATE', 'SYNC'] },
    { row: 2, col: 0, title: 'ENVELOPE 2 + LFO 2', k: ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE', 'SHAPE', 'RATE', 'SYNC'] },
    { row: 2, col: 7, title: 'ENVELOPE 3 + LFO 3', k: ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE', 'SHAPE', 'RATE', 'SYNC'] },
    { row: 2, col: 15, title: 'OUT', k: ['VOLUME'] },
    { row: 3, col: 0, title: 'PART', k: ['VOICING', 'LEGATO', 'VOLUME', 'PAN', 'GLIDE', 'OCTAVE', 'TUNE', 'SPREAD'] },
  ];
  const FULL_SWITCHES = ['SYNTH', 'MOD', 'MULTI', 'PRESETS', 'PREV', 'NEXT', 'SAVE', 'OPTIONS'];

  function key(x, y, id, i) {
    return `<g class="sw" data-sw="${i}"><rect x="${f(x - 3.9)}" y="${f(y - 3.4)}" width="7.8" height="7.8" rx="0.9" fill="#000" opacity="0.5"/>` +
      `<rect x="${f(x - 3.9)}" y="${f(y - 3.9)}" width="7.8" height="7.8" rx="0.9" fill="url(#key${id})" stroke="#050505" stroke-width="0.3"/>` +
      `<rect x="${f(x - 3.0)}" y="${f(y - 3.0)}" width="6.0" height="6.0" rx="0.6" fill="#1c1d20" opacity="0.8"/></g>`;
  }

  // opts: palette, page (LCD text), part (0..5), activeSwitch (0..7)
  function fullPanelSvg(opts) {
    opts = opts || {};
    const id = ++uid, pal = PALETTES[opts.palette || 'stock'], page = PAGES[opts.page || 'osc'];
    const part = opts.part || 0, act = opts.activeSwitch || 0;
    let s = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${f(FULL.w)} ${f(FULL.h)}" class="panel crop-full" role="img" aria-label="Hardware-style panel with all controls">`;
    s += `<defs>
      <linearGradient id="plate${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#060607"/><stop offset="1" stop-color="#060607"/></linearGradient>
      <radialGradient id="cap${id}" cx="0.4" cy="0.3" r="0.9"><stop offset="0" stop-color="#45484c"/><stop offset="0.32" stop-color="#45484c"/><stop offset="0.32" stop-color="#2b2d30"/><stop offset="0.62" stop-color="#2b2d30"/><stop offset="0.62" stop-color="#191a1c"/><stop offset="0.86" stop-color="#191a1c"/><stop offset="0.86" stop-color="#0c0d0e"/><stop offset="1" stop-color="#0c0d0e"/></radialGradient>
      <linearGradient id="top${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#303235"/><stop offset="0.5" stop-color="#303235"/><stop offset="0.5" stop-color="#1b1c1e"/><stop offset="1" stop-color="#1b1c1e"/></linearGradient>
      <linearGradient id="key${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#36383c"/><stop offset="0.34" stop-color="#36383c"/><stop offset="0.34" stop-color="#232528"/><stop offset="0.67" stop-color="#232528"/><stop offset="0.67" stop-color="#121315"/><stop offset="1" stop-color="#121315"/></linearGradient>
    </defs>`;
    s += `<rect width="${f(FULL.w)}" height="${f(FULL.h)}" rx="4" fill="url(#plate${id})" stroke="#000" stroke-width="0.4"/>`;
    for (const [x, y] of [[6.5, 6.5], [FULL.w - 6.5, 6.5], [6.5, FULL.h - 6.5], [FULL.w - 6.5, FULL.h - 6.5]])
      s += `<circle cx="${f(x)}" cy="${f(y)}" r="2.3" fill="#2a2c2f" stroke="#000" stroke-width="0.3"/><path d="M${f(x - 1.3)} ${f(y)}h2.6M${f(x)} ${f(y - 1.3)}v2.6" stroke="#0a0a0a" stroke-width="0.45"/>`;
    s += gloss(FULL.w, FULL.h, id, 4);
    // LCD, centred on the panel, same module and dot geometry as the hardware.
    s += `<g transform="translate(${f(FULL.w / 2 - G.lcdCentre.x)} ${f(FULL.lcdCy - G.lcdCentre.y)})">${lcdGroup(opts.lines || page.lines, pal, null, id)}</g>`;
    // Part select: six keys with LEDs, 2 columns x 3 rows on columns 0 and 1, left of the LCD.
    for (let n = 0; n < 6; n++) {
      const x = FULL.colX(n % 2), y = FULL.lcdCy + (Math.floor(n / 2) - 1) * 2 * U;
      s += led(x - 1.5 * U, y, n === part ? 'green' : (n === 1 || n === 2 ? 'orange' : 'off'));
      s += key(x, y, id, 100 + n);
      s += `<text class="legend" x="${f(x + 1.5 * U)}" y="${f(y + 0.8)}">${n + 1}</text>`;
    }
    s += `<text class="sect" x="${f(FULL.colX(0) - 8)}" y="${f(FULL.lcdCy - 3.25 * U)}">PART</text>`;
    // Data encoder on column 14, level with the LCD.
    s += knob(FULL.colX(14), FULL.lcdCy, 0, 8.2, id, false);
    s += `<text class="legend" x="${f(FULL.colX(14))}" y="${f(FULL.lcdCy + 12.6)}">DATA</text>`;
    // Knob sections.
    let seed = 7;
    for (const sec of SECTIONS) {
      const y = FULL.rowY(sec.row), x0 = FULL.colX(sec.col), x1 = FULL.colX(sec.col + sec.k.length - 1);
      s += `<path d="M${f(x0 - 6.6)} ${f(y - 2 * U)}H${f(x1 + 6.6)}" stroke="#c9c9c2" stroke-width="0.3"/>`;
      s += `<text class="sect" x="${f(x0 - 6.6)}" y="${f(y - 2.5 * U)}">${sec.title}</text>`;
      sec.k.forEach((name, i) => {
        seed = (seed * 73 + 41) % 101;
        s += knob(FULL.colX(sec.col + i), y, seed / 100, 6.6, id, true);
        s += `<text class="legend" x="${f(FULL.colX(sec.col + i))}" y="${f(y + 2.5 * U)}">${name}</text>`;
      });
    }
    // Page and program keys with LEDs, columns 8 to 15 of the bottom row.
    const y3 = FULL.rowY(3), xa = FULL.colX(8), xb = FULL.colX(15);
    s += `<path d="M${f(xa - 6.6)} ${f(y3 - 2 * U)}H${f(xb + 6.6)}" stroke="#c9c9c2" stroke-width="0.3"/>`;
    s += `<text class="sect" x="${f(xa - 6.6)}" y="${f(y3 - 2.5 * U)}">PAGE</text><text class="sect" x="${f(FULL.colX(12) - 6.6)}" y="${f(y3 - 2.5 * U)}">PROGRAM</text>`;
    FULL_SWITCHES.forEach((name, i) => {
      const x = FULL.colX(8 + i);
      s += led(x, y3 - 1.5 * U, i === act ? 'green' : 'off') + key(x, y3, id, i);
      s += `<text class="legend" x="${f(x)}" y="${f(y3 + 2.5 * U)}">${name}</text>`;
    });
    return s + `</svg>`;
  }

  window.AmbikaMock = { fullPanelSvg, panelSvg, PALETTES, PAGES, PAGE_FOR_SWITCH, G, glyph };
})();
