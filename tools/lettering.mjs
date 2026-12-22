// Lettering is rasterized at build time. Keep the 5 × 7 counters open
// while the wordmark squashes. There is no font renderer in the cartridge.
import display from './font/display.json' with { type: 'json' };
import { restoreSubtitle } from './japanese.mjs';
import { board, put, copy, lineOfText } from './tiles.mjs';

// A menu glyph fits one 8 × 8 tile. Larger Traditional Chinese text
// needs the extra strokes of the 12 × 12 version of the same typeface.
function displayLine(text) {
  if (!display[text[0]]) return lineOfText(text, 1, 0);
  const shape = board(12 * text.length, 12);
  for (const [k, ch] of [...text].entries()) {
    const bytes = Buffer.from(display[ch], 'hex');
    for (let y = 0; y < 12; ++y) {
      const bits = bytes.readUInt16BE(2 * y);
      for (let x = 0; x < 12; ++x) if (bits & (0x8000 >> x)) shape[y][k * 12 + x] = 1;
    }
  }
  return shape;
}

function line(image, text, x, y, width, height, ink, lean = 0) {
  const shape = displayLine(text);
  const rows = shape.at(-1).some(Boolean) ? shape.length : shape.length - 1;
  for (let row = 0; row < height; ++row) {
    const shift = Math.round(lean * (1 - row / height));
    for (let col = 0; col < width; ++col) {
      const sx = Math.floor(((col + 0.5) * shape[0].length) / width);
      const sy = Math.floor(((row + 0.5) * rows) / height);
      if (shape[sy][sx]) put(image, x + col + shift, y + row, ink);
    }
  }
}

// Each byte describes a row of eight pixels, most significant bit first.
// A custom wide face keeps stems equally thick on the 160-pixel screen.
const letters = {
  P: [0xfc, 0xfe, 0xc7, 0xc3, 0xc3, 0xc7, 0xfe, 0xfc, 0xc0, 0xc0, 0xc0, 0xc0],
  I: [0x7e, 0x7e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7e, 0x7e],
  K: [0xc3, 0xc7, 0xce, 0xdc, 0xf8, 0xf0, 0xf8, 0xdc, 0xce, 0xc7, 0xc3, 0xc3],
  A: [0x3c, 0x7e, 0xe7, 0xc3, 0xc3, 0xc3, 0xff, 0xff, 0xc3, 0xc3, 0xc3, 0xc3],
  C: [0x3e, 0x7f, 0xe3, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xe3, 0x7f, 0x3e],
  H: [0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xff, 0xff, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3],
  U: [0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xe7, 0x7e, 0x3c],
  V: [0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0x66, 0x66, 0x66, 0x3c, 0x3c, 0x18],
  O: [0x3c, 0x7e, 0xe7, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xe7, 0x7e, 0x3c],
  L: [0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xff, 0xff],
  E: [0xff, 0xff, 0xc0, 0xc0, 0xc0, 0xfe, 0xfe, 0xc0, 0xc0, 0xc0, 0xff, 0xff],
  Y: [0xc3, 0xc3, 0xc3, 0x66, 0x66, 0x3c, 0x3c, 0x18, 0x18, 0x18, 0x18, 0x18],
  B: [0xfc, 0xfe, 0xc7, 0xc3, 0xc7, 0xfe, 0xfe, 0xc7, 0xc3, 0xc7, 0xfe, 0xfc],
};

export function wordmark(width, height, lang) {
  if (lang.title) {
    const logo = board(width, height, 4);
    line(logo, lang.title, 0, Math.floor(height / 6), width, Math.floor((height * 2) / 3), 0);
    return logo;
  }
  const full = board(102, 30, 4);
  for (const [text, x0, y0, step] of [
    ['PIKACHU', 11, 1, 11],
    [
      lang.code === 'es' ? 'VOLEIBOL' : 'VOLLEYBALL',
      lang.code === 'es' ? 4 : 0,
      17,
      lang.code === 'es' ? 12 : 10,
    ],
  ]) {
    for (const [k, ch] of [...text].entries()) {
      for (const [y, bits] of letters[ch].entries()) {
        const lean = Math.floor((11 - y) / 4);
        for (let x = 0; x < 8; x++) {
          if (bits & (128 >> x)) {
            const start = x0 + step * k + x + lean;
            put(full, start, y + y0, 0);
            if (y0 === 1) put(full, start + 1, y + y0, 0);
          }
        }
      }
    }
  }
  return board(width, height).map((row, y) =>
    row.map((_, x) => full[Math.floor((y * 30) / height)][Math.floor((x * 102) / width)]),
  );
}

// Short words need one pixel between letters even at the 37 px pulse
// minimum. The small face uses three columns per capital (five for M).
// Each digit encodes a row, most significant pixel first.
const small = {
  F: '74744',
  I: '72227',
  G: '74557',
  H: '55755',
  T: '72222',
  V: '55552',
  A: '25755',
  O: '75557',
  S: '74317',
  '!': '11101',
  '¡': '10111',
};
function compactText(text) {
  const shape = board(0, 5);
  for (const ch of text) {
    const width = ch === 'M' ? 5 : '¡!'.includes(ch) ? 1 : 3;
    for (let i = 0; i < 5; i++) {
      const row = shape[i];
      if (row.length) row.push(0);
      const bits = ch === 'M' ? [17, 27, 21, 17, 17][i] : Number(small[ch][i]);
      for (let j = width - 1; j >= 0; j--) row.push((bits >> j) & 1);
    }
  }
  return shape;
}

// The original lettering has tiny holes where the atlas uses black.
// Keep only transparency connected to the outside of the star. Otherwise
// those holes would cut through the translated letters as the star grows.
function blankBadge(art) {
  const size = art.length;
  const image = board(size, size, 1);
  const stack = [];
  function visit(x, y) {
    if (art[y]?.[x] !== 4 || image[y][x] === 4) return;
    image[y][x] = 4;
    stack.push([x, y]);
  }
  for (let i = 0; i < size; i++) {
    visit(i, 0);
    visit(i, size - 1);
    visit(0, i);
    visit(size - 1, i);
  }
  while (stack.length) {
    const [x, y] = stack.pop();
    visit(x - 1, y);
    visit(x + 1, y);
    visit(x, y - 1);
    visit(x, y + 1);
  }
  return image;
}

export function badge(reduce, w, h, lang) {
  // The atlas supplies the exact same star, motion and anchor for all
  // five versions. Pick a pixel grid for the lettering, then scale it
  // with the star. Never let a translated glyph change the silhouette.
  const original = reduce('messages/ja/fight', w, h, 'emblem');
  if (lang.code === 'ja') return original;
  const art = blankBadge(original);
  const latin = lang.code === 'en' || lang.code === 'es';
  const shape = latin ? compactText(lang.fight) : lineOfText(lang.fight, 1, 0);
  const width = Math.max(1, Math.round(w * (lang.code === 'es' ? 0.67 : 0.6)));
  const height = Math.max(1, Math.round(h * (latin ? 0.16 : 0.22)));
  // The Japanese glyphs rise one pixel every two columns. The atlas
  // already contains that tilt. Shear the translated letters only, in
  // local coordinates, so even the narrow stems survive the 37 px pulse.
  const left = (w - width) >> 1;
  for (let x = left; x < left + width; ++x) {
    const top = Math.round((h - height) / 2 - (x + 0.5 - w / 2) / 2);
    const u = Math.floor(((x - left + 0.5) * shape[0].length) / width);
    for (let j = 0; j < height; ++j) {
      const v = Math.floor(((j + 0.5) * shape.length) / height);
      if (shape[v][u] && art[top + j][x] !== 4) art[top + j][x] = 0;
    }
  }
  return art;
}

export function subtitle(reduce, lang) {
  const image = board(88, 16, 3);
  if (lang.code === 'ja' || lang.code === 'ko') {
    const sub = reduce('messages/' + lang.code + '/pokemon', 82, 13, 'subtitle');
    if (lang.code === 'ja') restoreSubtitle(sub);
    copy(image, sub, 3, 1);
    return image;
  }
  if (lang.subtitle) {
    line(image, lang.subtitle, 20, 0, 48, 16, 0);
    return image;
  }
  line(image, 'POKEMON', 2, 3, 82, 11, 0, 2);
  // Accent above the E.
  put(image, 44, 1, 0);
  put(image, 45, 1, 0);
  put(image, 46, 0, 0);
  return image;
}

export function bannerText(width, height, text) {
  const image = board(width, height, 1);
  line(image, text, 0, 0, width - 2, height, 2, 2);
  return image;
}
