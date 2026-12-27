// The title already swaps two background pages while the burst uses 25
// objects. Keep the side selector on the shared background page. A change
// of side then costs two rows of tile IDs and no additional sprites.
import { strict as assert } from 'node:assert';
import { BANK_BYTES, REGIONS } from './layout.mjs';
import { offsets } from './pages.mjs';
import { languages } from './languages.mjs';
import { button } from './sport.mjs';
import { board, copy, put, tile } from './tiles.mjs';

const glyphs = {
  1: [2, 6, 2, 2, 7],
  P: [6, 5, 6, 4, 4],
  C: [7, 4, 4, 4, 7],
  U: [5, 5, 5, 5, 7],
};

function badge(text, paper, ink) {
  const panel = board(16, 16, 3);
  for (let y = 2; y < 14; y++) {
    const inset = y === 2 || y === 13 ? 2 : 1;
    for (let x = inset; x < 16 - inset; x++) put(panel, x, y, paper);
  }
  for (const [i, letter] of [...text].entries()) {
    const x = 8 - text.length * 2 + i * 4;
    glyphs[letter].forEach((bits, y) => {
      for (let b = 0; b < 3; b++) if (bits & (4 >> b)) put(panel, x + b, y + 5, ink);
    });
  }
  return [0, 8].flatMap((y) => [0, 8].map((x) => tile(panel, x, y)));
}

// The imported data keeps the quiet rows in four rectangular blocks.
// Intern identical patterns at pack time. Remap only these four rows,
// leaving the studio mark, animation, arrows and selected slot untouched.
function storePatterns(bank, menu, extra) {
  const first = 192;
  const patterns = bank.subarray(offsets.common + (first - 128) * 16, offsets.menu);
  const old = Buffer.from(patterns);
  const unique = new Map();
  for (let i = 0; i < menu.length; ++i) {
    if (menu[i] < first) continue;
    const pos = (menu[i] - first) * 16;
    const pattern = old.subarray(pos, pos + 16);
    const key = pattern.toString('hex');
    if (!unique.has(key)) {
      patterns.set(pattern, unique.size * 16);
      unique.set(key, first + unique.size);
    }
    menu[i] = unique.get(key);
  }
  const base = first + unique.size;
  assert(base + extra.length <= 256, 'No room for Classic side markers');
  extra.forEach((v, i) => patterns.set(v, (unique.size + i) * 16));
  return base;
}

// Reversing whole tiles would move the text four pixels off center.
// Reuse the seven-pixel pitch and one-pixel shadow from opening.mjs.
// Check the normal order against the imported glyphs before packing.
function words(text) {
  const panel = board(48, 16, 1);
  panel[0].fill(0);
  panel[15].fill(2);
  const type = button(text);
  const x = (48 - type[0].length) >> 1;
  if (x < 1) throw Error('Classic label overflow ' + text);
  const shadow = type.map((r) => r.map((ink) => (ink === 0 ? 3 : 4)));
  copy(panel, shadow, x + 1, 5, 4);
  copy(panel, type, x, 4, 4);
  return [0, 8].flatMap((y) => Array.from({ length: 6 }, (_, i) => tile(panel, i * 8, y)));
}

function latinPatterns(bank, text) {
  words(text).forEach((pattern, i) => {
    const pos = offsets.selected + (1 + i + 2 * Math.floor(i / 6)) * 16;
    assert(bank.subarray(pos, pos + 16).equals(Buffer.from(pattern)));
  });
  return words(text.split(' ').reverse().join(' '));
}

export function packSides(cart) {
  for (const [index, lang] of languages.entries()) {
    const start = (REGIONS.opening.first + index) * BANK_BYTES;
    const bank = cart.subarray(start, start + BANK_BYTES);
    const menu = bank.subarray(offsets.menu, offsets.selected);
    const latin = lang.code === 'en' || lang.code === 'es';
    const variants = latin
      ? latinPatterns(bank, lang.players[0])
      : [...badge('1P', 0, 3), ...badge('CPU', 2, 0)];
    const base = storePatterns(bank, menu, variants);
    const maps = [];
    for (const right of [false, true]) {
      for (const row of [0, 1]) {
        const pos = offsets.activeMap + row * 10;
        const center = Array.from(bank.subarray(pos, pos + 10));
        if (latin) {
          if (right) {
            for (let i = 0; i < 6; i++) center[2 + i] = base + row * 6 + i;
          }
          const y = (8 + row) * 20;
          maps.push(menu[y + 3], menu[y + 4], ...center, menu[y + 15], menu[y + 16]);
        } else {
          // Keep the full-width localized title between the two badges.
          const leftId = base + row * 2 + (right ? 4 : 0);
          const rightId = base + row * 2 + (right ? 0 : 4);
          maps.push(leftId, leftId + 1, ...center, rightId, rightId + 1);
        }
      }
    }
    const extra = offsets.activeMap + 20;
    assert.equal(maps.length, 2 * 2 * 14);
    assert(bank.subarray(extra, extra + maps.length).every((v) => v === 255));
    bank.set(maps, extra);
  }
}
