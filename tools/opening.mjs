// Two switchable tile regions for animation, a third shared by static text. See
// present_page in src/front.c and the copy in src/pages.c.
import {
  board,
  put,
  rect,
  copy,
  label,
  lineOfText,
  tile,
  bank,
  index,
  pal,
  fade,
} from './tiles.mjs';
import { button, latin } from './sport.mjs';
import { menuColors } from './palettes.mjs';
import { TITLE_PAGES } from './layout.mjs';

import { playerNumber } from './japanese.mjs';
import { wordmark, badge, subtitle } from './lettering.mjs';

export function opening(reduce, { data }, lang) {
  const localized = ['ja', 'ko'].includes(lang.code);
  const source = 'messages/' + (localized ? lang.code : 'ja') + '/';
  const assets = {};
  const tileset = bank();
  const green = reduce('sitting_pikachu', 40, 40, 'sit-bg');
  const order = board(20, 18),
    colors = board(20, 18);
  for (let y = 0; y < 18; y++)
    for (let x = 0; x < 20; x++) {
      order[y][x] = (x % 5) + (y % 5) * 5;
      if (x >= 7 && y >= 4 && y < 8) {
        order[y][x] = 25 + (y - 4) * 13 + x - 7;
        colors[y][x] = 2;
      }
    }
  // Pick the palette with the lowest squared RGB error for each tile. Sort the four slots
  // by brightness so DMG can use the same patterns.
  const mp = pal(
    'fff8eb f6a8cc bd24ad 000000  fff8ef ffc660 da4533 000000  ffffff 8def98 11b238 000000  fffaff 73dfea 217eeb 000000  fffaff a7a9ff 6a2ac5 000000  fffaff c7babe 706673 000000',
  );
  const original = reduce(source + 'mark', 40, 48, 'rgb');
  const stampColors = [],
    stampTiles = [];
  for (let n = 0; n < 36; n++) {
    const sx = 8 * (n % 6) - 4,
      sy = 8 * ((n / 6) | 0);
    let best = Infinity,
      choice = 0,
      grid;
    // The four outer edges share one ink on both models.
    const rim = sx <= 0 || sx + 8 >= 40 || !sy || sy + 8 >= 48;
    for (let p = 0; p < (rim ? 4 : mp.length); p += 4) {
      const im = board(8, 8, 3);
      let loss = 0;
      for (let y = 0; y < 8; y++)
        for (let x = 0; x < 8; x++) {
          const v = original[sy + y][sx + x];
          if (!v) continue;
          // Keep the studio stamp rectangular. A dark halftone along its
          // rim used to quantize to the same black as the surrounding LCD.
          const xPos = sx + x,
            yPos = sy + y;
          if (!xPos || xPos === 39 || !yPos || yPos === 47) {
            im[y][x] = 2;
            continue;
          }
          let least = Infinity;
          for (let k = 0; k < 4; k++) {
            const val = mp[p + k];
            const err = v.reduce((s, c, i) => s + (c - ((val >> (5 * i)) & 31) * 8) ** 2, 0);
            if (err < least) {
              least = err;
              im[y][x] = k;
            }
          }
          loss += least;
        }
      if (loss < best) {
        best = loss;
        choice = p / 4;
        grid = im;
      }
    }
    stampColors.push(choice);
    stampTiles.push(tile(grid, 0, 0));
  }
  assets.stamp = stampTiles;
  assets.stampColors = stampColors;
  const copyBlock = (x, y, b, p) => {
    const ids = index(b, tileset).map((t) => t + 128);
    for (let j = 0; j < b.length / 8; j++)
      for (let i = 0; i < b[0].length / 8; i++) {
        order[y + j][x + i] = ids[(j * b[0].length) / 8 + i];
        colors[y + j][x + i] = p;
      }
  };
  // The intro has room above the credit. Move the same strip down for
  // the fourth menu choice, keeping one row of visible background.
  const credit = board(160, 8, 3);
  label(credit, 5, 0, '1997 SACHI SOFT/SAWAYAKAN', 0, 6);
  copyBlock(0, 15, credit, 3);
  data('opening_map', order);
  data('opening_attr', colors);

  for (let x = 0; x < 20; x++) {
    order[15][x] = x % 5;
    colors[15][x] = 0;
  }
  copyBlock(8, 2, subtitle(reduce, lang), 4);
  copyBlock(0, 17, credit, 3);
  const choices = [...lang.players, lang.story, lang.options];
  const menuBtn = (which, big) => {
    const wide = big ? 80 : 64;
    const line = board(wide, 16, 3);
    for (let y = 0; y < 16; y++) {
      const l = y < 3 ? 3 - y : y > 12 ? y - 12 : 0;
      rect(line, l, y, wide - 2 * l, 1, big ? 1 : 3);
    }
    if (big) {
      for (let x = 4; x < wide - 4; x++) {
        line[0][x] = 0;
        line[15][x] = 2;
      }
      // Leave at least one pixel between the arrows and a full row of kana or Hangul.
      const inset = 2;
      for (let j = 0; j < 7; j++) {
        rect(line, inset, 5 + j, 1 + Math.min(j, 6 - j), 1, 0);
        rect(line, wide - inset - 1 - Math.min(j, 6 - j), 5 + j, 1 + Math.min(j, 6 - j), 1, 0);
      }
    }
    if (which < 2 && localized && !big) {
      const japanese = lang.code === 'ja';
      const w = japanese ? 60 : 50,
        h = japanese ? 14 : 11;
      const title = reduce(
        source + (which ? 'with_friend' : 'with_computer'),
        w,
        h,
        'player-label',
      );
      if (japanese) playerNumber(title, which);
      const x = (wide - w) >> 1,
        y = (16 - h) >> 1;
      copy(
        line,
        title.map((row) => row.map((c) => (c === 0 ? 2 : 4))),
        x + 1,
        y + 1,
        4,
      );
      copy(line, title, x, y, 4);
    } else {
      const text = choices[which];
      const type = latin(lang) ? button(text) : lineOfText(text, 0, 4);
      const tx = (wide - type[0].length) >> 1;
      if (tx < (big ? 6 : 0)) throw Error('Title button overflow ' + text);
      const shadow = type.map((row) => row.map((c) => (c === 0 ? (big ? 3 : 2) : 4)));
      copy(line, shadow, tx + 1, 5, 4);
      copy(line, type, tx, 4, 4);
    }
    return line;
  };
  // The 128 shared patterns occupy $8800..$8fff. Reserve the last
  // 64 for the quiet labels, four for the arrows and 16 for the single
  // active label. Moving the cursor never overwrites a quiet label.
  const fixed = 128 - 4 - 16 * choices.length;
  const active = fixed - 16;
  if (tileset.tiles.length > active)
    throw Error(lang.code + ' title text tiles ' + tileset.tiles.length);
  const common = tileset.tiles;
  while (common.length < fixed) common.push(Array(16).fill(0));
  assets.activeMap = [0, 1].map((row) => [
    128 + fixed + row * 2,
    ...Array.from({ length: 8 }, (_, col) => 128 + active + row * 8 + col),
    129 + fixed + row * 2,
  ]);
  const edges = menuBtn(0, true);
  for (const y of [0, 8]) {
    common.push(tile(edges, 0, y), tile(edges, 72, y));
  }
  assets.selected = [];
  for (let i = 0; i < choices.length; ++i) {
    const normal = menuBtn(i, false),
      selected = menuBtn(i, true);
    for (let y = 0; y < 2; ++y)
      for (let x = 0; x < 8; ++x) {
        order[8 + i * 2 + y][6 + x] = 128 + common.length;
        colors[8 + i * 2 + y][6 + x] = 7;
        common.push(tile(normal, 8 * x, 8 * y));
        assets.selected.push(tile(selected, 8 + 8 * x, 8 * y));
      }
  }
  assets.common = common;
  assets.menu = order;
  data('front_attr', colors);
  // The logo needs only one extra ink. The burst needs two, so put it
  // on sprites. Keep its palette in the unused second slot of both ramps.
  // Sprite ink zero is transparent, then come lettering, red and shadow.
  const mosaic = 'a9ae1c 289432 123c1a';
  const palettes = pal(
    `fafd71 ${mosaic}
     000000 fff738 f12615 123c1a
     ffed16 ${mosaic}
     fbf8e6 8dd6a3 2c6340 0b201f
     20eeed 79ffb1 023131 113c25
     fffee4 ffc755 3a6545 0d2f27
     fff7bd e92d19 9a150f 361622
     fff7c3 3ac851 922926 102f22`,
  );
  data(
    'logo_ramp',
    Array.from({ length: 17 }, (_, i) => fade(mp, i)),
    'uint16_t',
  );
  data(
    'settings_ramp',
    Array.from({ length: 17 }, (_, i) => fade(menuColors, i)),
    'uint16_t',
  );
  // The text and the red burst appear first. The three mosaic inks
  // fade in 30 steps later, including the matching shadow on the burst.
  const backgroundInks = new Set([1, 2, 3, 7, 9, 10, 11]);
  data(
    'intro_ramp',
    Array.from({ length: 56 }, (_, i) =>
      palettes.slice(0, 16).map((color, ink) => {
        const start = backgroundInks.has(ink) ? 30 : 0;
        const level = Math.min(16, (Math.max(0, i - start) * 16) / 25);
        return fade([color], level)[0];
      }),
    ),
    'uint16_t',
  );
  data(
    'front_ramp',
    Array.from({ length: 17 }, (_, i) => fade(palettes, i)),
    'uint16_t',
  );
  // The loop starts at page 72. Its 360 pages let the 40-pixel mosaic and nine-step pulse
  // wrap together without a jump.
  const pages = [];
  const pulse = [20, 22, 25, 27, 30, 27, 25, 22, 20];
  const variants = new Map();
  function stamp(a, id, w, h, x0, y0, style) {
    const k = id + '-' + w;
    let art = variants.get(k);
    if (!art) {
      if (style === 'emblem') art = badge(reduce, w, h, lang);
      else art = localized ? reduce(id, w, h, style) : wordmark(w, h, lang);
      variants.set(k, art);
    }
    for (let j = 0; j < h; j++)
      for (let i = 0; i < w; i++) {
        let c = art[j][i];
        if (c === 4) continue;
        const x = x0 + i,
          y = y0 + j;
        put(a, x + 1, y + 1, 3);
        if (style !== 'emblem') {
          if (!localized) {
            put(a, x + 1, y, 3);
            put(a, x, y + 1, 3);
            put(a, x - 1, y + 1, 3);
            put(a, x + 1, y - 1, 3);
            put(a, x - 1, y - 1, 3);
          }
          put(a, x - 1, y, 3);
          put(a, x, y - 1, 3);
        }
      }
    copy(a, style === 'emblem' ? art : art.map((r) => r.map((c) => (c === 1 ? 3 : c))), x0, y0, 4);
  }
  // The pulse changes pixels but never moves these 8×16 objects. Start
  // the four tall columns eight pixels above the LCD so all fetches end
  // before scanline 56. This leaves 88 full HBlanks to stream new tiles.
  const burst = [];
  for (let x = 0; x < 56; x += 8) {
    const top = x >= 16 && x < 48 ? -8 : 8;
    for (let y = top; y < 56; y += 16) burst.push([x, y]);
  }
  data(
    'burst_oam',
    burst.map(([x, y], i) => [y + 16, x + 8, 78 + 2 * i, 0]),
  );
  function burstTiles(image) {
    const bytes = [];
    // The converter uses 4 for transparency. Hardware uses 0.
    const ink = [1, 2, null, 3, 0];
    if (image.some((row) => row.includes(2))) throw Error('Unexpected burst ink');
    const remaining = image.map((row) => row.map((c) => ink[c]));
    for (const [x, y] of burst) {
      for (const top of [y, y + 8]) {
        if (top < 0) bytes.push(...Array(16).fill(0));
        else {
          bytes.push(...tile(remaining, x, top));
          rect(remaining, x, top, 8, 8, 0);
        }
      }
    }
    if (remaining.some((row) => row.some(Boolean))) throw Error('Clipped title burst');
    return Buffer.from(bytes);
  }
  function backgroundTiles(layer) {
    const bytes = [];
    for (let y = 0; y < layer.length; y += 8)
      for (let x = 0; x < layer[0].length; x += 8) bytes.push(...tile(layer, x, y));
    return Buffer.from(bytes);
  }
  for (let f = 0; f < TITLE_PAGES; f++) {
    const d = Math.round(((f + 1) * 7) / 9) % 40;
    const section = (x, y, w, h) =>
      board(w, h).map((r, j) =>
        r.map((_, i) => (f <= 30 ? 3 : green[(y + j + d) % 40][(x + i + d) % 40])),
      );
    const backdrop = section(0, 0, 40, 40);
    const star = board(56, 56, 4);
    const logo = section(56, 32, 104, 32);
    const w = Math.round(((f < 30 ? f : pulse[(f + 1) % 9]) * 56) / 30);
    if (w) stamp(star, source + 'fight', w, w, 28 - (w >> 1), 28 - (w >> 1), 'emblem');
    if (f > 30) {
      let t = f <= 44 ? Math.round(((195 - 15 * (f - 30)) * 10) / 27) : 0;
      let u =
        f <= 44 || f > 71
          ? 102
          : Math.round(((f <= 55 ? 200 - (f - 44) * 15 : 40 + (f - 55) * 15) * 10) / 27);
      stamp(logo, source + 'pikachu_volleyball', u, 30, t, 1, 'logotype');
    }
    pages.push([backgroundTiles(backdrop), backgroundTiles(logo), burstTiles(star)]);
  }
  return { assets, pages };
}
