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

export function badge(reduce, w, h, lang) {
  const original = reduce(
    'messages/' + (lang.code === 'ko' ? 'ko' : 'ja') + '/fight',
    w,
    h,
    'emblem',
  );
  if (lang.code === 'ja' || (lang.code === 'ko' && w < 34)) return original;
  const art = original.map((row) => row.map((c) => (c === 0 ? 1 : c)));
  // Clear the old lettering inside the star while keeping its irregular outline.
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      if (Math.hypot((x - w / 2) / w, (y - h / 2) / h) < 0.35) art[y][x] = 1;
    }
  if (lang.code === 'ko') {
    const x0 = (w - 20) >> 1,
      y = (h - 8) >> 1;
    for (const [i, c] of [...lang.fight].entries()) {
      const glyph = lineOfText(c, 0, 4);
      const x = x0 + i * 8;
      copy(
        art,
        glyph.map((r) => r.map((v) => (v === 0 ? 3 : 4))),
        x + 1,
        y + 1,
        4,
      );
      copy(art, glyph, x, y, 4);
    }
    return art;
  }
  if (w > 12) {
    const text = board(w, h, 4);
    const height = lang.code === 'zh' ? Math.min(h - 4, 16) : lang.code === 'es' ? 8 : 7;
    const width = Math.min(lang.code === 'en' ? 36 : 42, w - 4);
    line(text, lang.fight, (w - width) >> 1, (h - height) >> 1, width, height, 0);
    for (let y = 0; y < h; y++)
      for (let x = 0; x < w; x++) {
        if (text[y][x] === 0) {
          put(art, x + 1, y + 1, 3);
          put(art, x, y, 0);
        }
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
