// Build-time Latin lettering for the four title buttons and menu headings.
// Each number is a five-pixel row. The advance may change
// to fit a longer caption, but the columns are fixed across all rows.
// Do not use this face on the court or on the single-line pause strip.
import { board } from './tiles.mjs';

const rows = {
  A: [14, 19, 19, 31, 19, 19, 19],
  B: [30, 19, 19, 30, 19, 19, 30],
  C: [15, 24, 24, 24, 24, 24, 15],
  D: [30, 25, 25, 25, 25, 25, 30],
  E: [31, 24, 24, 30, 24, 24, 31],
  F: [31, 24, 24, 30, 24, 24, 24],
  G: [15, 24, 24, 27, 25, 25, 15],
  H: [25, 25, 25, 31, 25, 25, 25],
  I: [15, 6, 6, 6, 6, 6, 15],
  J: [7, 3, 3, 3, 3, 19, 14],
  K: [25, 26, 28, 24, 28, 26, 25],
  L: [24, 24, 24, 24, 24, 24, 31],
  M: [17, 27, 31, 21, 17, 17, 17],
  N: [17, 25, 29, 21, 23, 19, 17],
  O: [14, 25, 25, 25, 25, 25, 14],
  P: [30, 25, 25, 30, 24, 24, 24],
  Q: [14, 25, 25, 25, 29, 26, 13],
  R: [30, 25, 25, 30, 28, 26, 25],
  S: [15, 24, 24, 14, 3, 3, 30],
  T: [31, 6, 6, 6, 6, 6, 6],
  U: [25, 25, 25, 25, 25, 25, 14],
  V: [17, 17, 25, 25, 11, 14, 4],
  W: [17, 17, 17, 21, 21, 31, 10],
  X: [17, 27, 14, 4, 14, 27, 17],
  Y: [17, 17, 27, 14, 6, 6, 6],
  Z: [31, 3, 6, 12, 24, 24, 31],
  Á: [2, 4, 14, 19, 31, 19, 19, 19],
  É: [2, 4, 31, 24, 30, 24, 24, 31],
  Í: [2, 4, 15, 6, 6, 6, 6, 15],
  Ó: [2, 4, 14, 25, 25, 25, 25, 14],
  Ú: [2, 4, 25, 25, 25, 25, 25, 14],
  Ñ: [13, 18, 17, 25, 21, 21, 19, 17],
  '1': [4, 12, 28, 12, 12, 12, 31],
  '2': [14, 19, 3, 6, 12, 24, 31],
  ' ': [0, 0, 0, 0, 0, 0, 0],
};

export function latin(lang) {
  return lang.code === 'en' || lang.code === 'es';
}

// One matrix feeds both the initial page and its side-selection variants.
// The quiet and selected versions must share their exact letter positions.
// For the longer buttons reserve one pixel per letter for the shadow.
// All eight letters including the shadow then fit six tiles.
export function button(text) {
  return headline(text, 4, text.length > 6 ? 6 : 7);
}

export function headline(text, background, pitch = 7) {
  if (pitch < 6) throw Error('Too little space between letters');
  const panel = board(pitch * text.length, 8, background);
  for (const [index, letter] of [...text].entries()) {
    const glyph = rows[letter];
    if (!glyph || glyph.length > 8) throw Error('Invalid headline glyph ' + letter);
    const x = pitch * index + Math.floor((pitch - 5) / 2);
    glyph.forEach((bits, y) => {
      if (bits < 0 || bits > 31) throw Error('Row exceeds five pixels');
      for (let i = 0; i < 5; i++) if (bits & (16 >> i)) panel[y][x + i] = 0;
    });
  }
  return panel;
}
