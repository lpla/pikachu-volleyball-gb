import wide from './font/glyphs.json' with { type: 'json' };
// Drawing primitives independent of the atlas, cartridge and FFmpeg. Each image is an
// array of rows of color indices. Composition can use 4 for transparency. The final tile
// accepts only 0..3.
const board = (w, h, color = 0) => Array.from({ length: h }, () => Array(w).fill(color));
const put = (a, x, y, v) => {
  if (y >= 0 && y < a.length && x >= 0 && x < a[0].length) a[y][x] = v;
};
const rect = (a, x, y, w, h, c) => {
  for (let j = y; j < y + h; j++) for (let i = x; i < x + w; i++) put(a, i, j, c);
};
function copy(dst, src, x, y, transparent = -1) {
  src.forEach((r, j) =>
    r.forEach((c, i) => {
      if (c !== transparent) put(dst, x + i, y + j, c);
    }),
  );
}
// 5 × 7 font. Bit 4 is the leftmost pixel of a row.
const font = {
  ' ': [0, 0, 0, 0, 0, 0, 0],
  A: [14, 17, 17, 31, 17, 17, 17],
  B: [30, 17, 17, 30, 17, 17, 30],
  C: [15, 16, 16, 16, 16, 16, 15],
  D: [30, 17, 17, 17, 17, 17, 30],
  E: [31, 16, 16, 30, 16, 16, 31],
  F: [31, 16, 16, 30, 16, 16, 16],
  G: [14, 17, 16, 23, 17, 17, 15],
  H: [17, 17, 17, 31, 17, 17, 17],
  I: [14, 4, 4, 4, 4, 4, 14],
  J: [7, 2, 2, 2, 18, 18, 12],
  K: [17, 18, 20, 24, 20, 18, 17],
  L: [16, 16, 16, 16, 16, 16, 31],
  M: [17, 27, 21, 21, 17, 17, 17],
  N: [17, 25, 25, 21, 19, 19, 17],
  O: [14, 17, 17, 17, 17, 17, 14],
  P: [30, 17, 17, 30, 16, 16, 16],
  Q: [14, 17, 17, 17, 21, 18, 13],
  R: [30, 17, 17, 30, 20, 18, 17],
  S: [15, 16, 16, 14, 1, 1, 30],
  T: [31, 4, 4, 4, 4, 4, 4],
  U: [17, 17, 17, 17, 17, 17, 14],
  V: [17, 17, 17, 17, 17, 10, 4],
  W: [17, 17, 17, 21, 21, 21, 10],
  X: [17, 17, 10, 4, 10, 17, 17],
  Y: [17, 17, 10, 4, 4, 4, 4],
  Z: [31, 1, 2, 4, 8, 16, 31],
  0: [14, 17, 19, 21, 25, 17, 14],
  1: [4, 12, 4, 4, 4, 4, 14],
  2: [14, 17, 1, 2, 4, 8, 31],
  3: [30, 1, 1, 14, 1, 1, 30],
  4: [2, 6, 10, 18, 31, 2, 2],
  5: [31, 16, 16, 30, 1, 1, 30],
  6: [14, 16, 16, 30, 17, 17, 14],
  7: [31, 1, 2, 4, 8, 8, 8],
  8: [14, 17, 17, 14, 17, 17, 14],
  9: [14, 17, 17, 15, 1, 1, 14],
  '<': [0, 2, 4, 8, 4, 2, 0],
  ',': [0, 0, 0, 0, 0, 6, 6, 4],
  '>': [0, 8, 12, 14, 12, 8, 0],
  '-': [0, 0, 0, 31, 0, 0, 0],
  '+': [0, 4, 4, 31, 4, 4, 0],
  '.': [0, 0, 0, 0, 0, 6, 6],
  '?': [14, 17, 1, 2, 4, 0, 4],
  '!': [4, 4, 4, 4, 4, 0, 4],
  '/': [1, 1, 2, 4, 8, 16, 16],
};
Object.assign(font, {
  '@': [14, 17, 23, 21, 23, 16, 14],
  É: [2, 4, 31, 16, 30, 16, 16, 31],
  Á: [2, 4, 14, 17, 31, 17, 17, 17],
  e: [0, 0, 14, 17, 31, 16, 15],
  o: [0, 0, 14, 17, 17, 17, 14],
  p: [0, 30, 17, 17, 30, 16, 16],
  l: [12, 4, 4, 4, 4, 4, 14],
  d: [1, 1, 15, 17, 17, 17, 15],
  a: [0, 0, 14, 1, 15, 17, 15],
  Ñ: [13, 18, 17, 25, 21, 19, 17, 17],
  Í: [2, 4, 14, 4, 4, 4, 4, 14],
  Ú: [2, 4, 17, 17, 17, 17, 17, 14],
  Ó: [2, 4, 14, 17, 17, 17, 17, 14],
  '¡': [4, 0, 4, 4, 4, 4, 4],
  '¿': [4, 0, 4, 8, 16, 17, 14],
});
export function textWidth(text, step = 6) {
  return [...text].reduce((n, c) => n + (wide[c] ? 8 : step), 0);
}
// An eight-row cell can also hold accents. Align to its last scanline
// when adjacent fields mix seven- and eight-row capitals.
function label(a, x, y, text, c = 0, step = 8, bottom = false) {
  for (const ch of text) {
    const rows = wide[ch] ? Buffer.from(wide[ch], 'hex') : font[ch];
    if (!rows) throw Error('Missing glyph ' + ch);
    const width = wide[ch] ? 8 : 5;
    const top = bottom ? y + 8 - rows.length : y;
    rows.forEach((bits, j) => {
      for (let i = 0; i < width; ++i) if (bits & (1 << (width - 1 - i))) put(a, x + i, top + j, c);
    });
    x += width === 8 ? 8 : step;
  }
}
export function lineOfText(text, color = 0, bg = 3) {
  const shape = board(textWidth(text), 8, bg);
  label(shape, 0, 0, text, color, 6);
  return shape;
}

// Two bytes per row, low plane then high plane. Bit 7 is the leftmost pixel. A row of
// 0,1,2,3,0,1,2,3 encodes as $55,$33. Try tests/tools.mjs.
function tile(a, x, y) {
  let v = [];
  for (let j = 0; j < 8; j++) {
    let hi = 0,
      lo = 0;
    for (let i = 0; i < 8; i++) {
      const c = a[y + j]?.[x + i] ?? 0;
      if (!Number.isInteger(c) || c < 0 || c > 3)
        throw Error('Pixel outside 2 bpp range at ' + [x + i, y + j]);
      hi = hi * 2 + (c >> 1);
      lo = lo * 2 + (c & 1);
    }
    v.push(lo, hi);
  }
  return v;
}
// The entire pattern is the key. Two tiles with the same 64 pixels share one index and
// occupy a single slot in VRAM.
const bank = () => ({ tiles: [], lookup: new Map() });
function pattern(set, bytes) {
  const key = bytes.join(',');
  if (!set.lookup.has(key)) {
    set.lookup.set(key, set.tiles.length);
    set.tiles.push(bytes);
  }
  return set.lookup.get(key);
}
function index(a, set) {
  let ids = [];
  for (let y = 0; y < a.length; y += 8)
    for (let x = 0; x < a[0].length; x += 8) ids.push(pattern(set, tile(a, x, y)));
  return ids;
}
// BGR555. CGB stores red in the low five bits.
const rgb = (h) => {
  const v = parseInt(h, 16);
  return ((v >> 19) & 31) | (((v >> 11) & 31) << 5) | (((v >> 3) & 31) << 10);
};
const pal = (s) => s.trim().split(/\s+/).map(rgb);

function fade(palette, level) {
  return palette.map((c) =>
    [0, 5, 10].reduce((v, b) => v | (Math.round((((c >> b) & 31) * level) / 16) << b), 0),
  );
}
export { board, put, rect, copy, label, tile, bank, pattern, index, pal, fade };
