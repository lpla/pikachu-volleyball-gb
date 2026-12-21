// Lettering is rasterized at build time. Keep the 5 × 7 counters open
// while the wordmark squashes. There is no font renderer in the cartridge.
import { board, put, label } from './tiles.mjs';

export const originalLettering = process.env.TITLE_ART === 'ja';

function line(image, text, x, y, width, height, ink, lean = 0, tilt = 0) {
  const shape = board(6 * text.length - 1, 7);
  for (const [i, letter] of [...text].entries()) label(shape, i * 6, 0, letter, 1);
  for (let row = 0; row < height; ++row) {
    const shift = Math.round(lean * (1 - row / height));
    for (let col = 0; col < width; ++col) {
      const sx = Math.floor(((col + 0.5) * shape[0].length) / width);
      const sy = Math.floor(((row + 0.5) * 7) / height);
      if (shape[sy][sx])
        put(image, x + col + shift, y + row - Math.round((tilt * col) / width), ink);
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

export function wordmark(width, height) {
  const full = board(102, 30, 4);
  for (const [text, x0, y0, step] of [
    ['PIKACHU', 11, 1, 11],
    ['VOLLEYBALL', 0, 17, 10],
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

export function badge(reduce, w, h) {
  const art = reduce('messages/ja/fight', w, h, 'emblem').map((row) =>
    row.map((c) => (c === 0 ? 1 : c)),
  );
  // Clear the old lettering inside the star while keeping its irregular outline.
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      if (Math.hypot((x - w / 2) / w, (y - h / 2) / h) < 0.31) art[y][x] = 1;
    }
  if (w > 12) {
    const text = board(w, h, 4);
    const width = Math.min(35, w - 4);
    line(text, 'FIGHT!', (w - width) >> 1, (h >> 1) - 3, width, 7, 0, 0, 0);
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

export function subtitle() {
  const image = board(88, 16, 3);
  line(image, 'POKEMON', 2, 3, 82, 11, 0, 2);
  // Accent above the E.
  put(image, 44, 1, 0);
  put(image, 45, 1, 0);
  put(image, 46, 0, 0);
  return image;
}

export function gameStart(width, height) {
  const image = board(width, height, 1);
  line(image, 'GAME START', 0, 0, width - 2, height, 2, 2);
  return image;
}
