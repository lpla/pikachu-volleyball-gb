// Build the two cartridge atlases from a local reference tree. A normal ROM build only
// needs the converted tables in native/.
import { writeFileSync as write } from 'node:fs';
import { originalLettering, wordmark, subtitle, gameStart } from './lettering.mjs';
import { loadAtlas } from './atlas.mjs';
import { opening } from './opening.mjs';
import { createTables } from './tables.mjs';
import { fieldColors, menuColors, spriteColors } from './palettes.mjs';
import { board, put, rect, copy, label, tile, bank, index, fade } from './tiles.mjs';

function makeObjects(reduce, { data, define }) {
  const obj = bank(),
    poses = [],
    balls = [];
  // Keep this order in sync with IDLE..LOSE in physics.h and frames in sprites.c.
  const poseCounts = [5, 5, 5, 2, 1, 5, 5];
  for (let s = 0; s < poseCounts.length; s++)
    for (let f = 0; f < poseCounts[s]; f++) {
      const a = reduce('pikachu/pikachu_' + s + '_' + f, 24, 24, 'pika');
      // The area filter sometimes merges the eye and the outline. Keep a one-pixel
      // highlight and restore the red cheek.
      if (s <= 2) {
        const y = s === 0 ? 6 : 8;
        if (s === 0 || s === 1 || f === 0 || f === 4) {
          for (let j = y - 1; j <= y + 1; j++) {
            let edge = a[j].lastIndexOf(3);
            if (edge >= 20) {
              for (let x = 17; x < edge; x++) a[j][x] = 1;
              if (j >= y) a[j][18] = 3;
            }
          }
        }
        let cheek = s === 0 ? 9 : 10;
        for (let j = 0; j < 2; j++) for (let i = 0; i < 2; i++) a[j + cheek][18 + i] = 2;
      }
      poses.push(index(a, obj));
    }
  // Reverse the order of columns for the second orientation. S_FLIPX mirrors pixels
  // within each tile without storing another image.
  data('poses', [
    ...poses,
    ...poses.map((p) => [p[2], p[1], p[0], p[5], p[4], p[3], p[8], p[7], p[6]]),
  ]);
  for (const s of ['0', '1', '2', '3', '4', 'hyper', 'trail', 'punch']) {
    const a = reduce(
      'ball/ball_' + s,
      16,
      16,
      s === 'trail' ? 'trail' : s === 'punch' ? 'flash' : 'ball',
    );
    if (s === 'hyper' || s === 'trail')
      for (let j = 0; j < 16; j++) for (let i = 0; i < 16; i++) if ((i + j) % 2) a[j][i] = 0;
    // The source's alternating transparency is smaller than one output pixel. Dither
    // frame zero at the final size to retain contrast on DMG.
    if (s === 'hyper') {
      const source = reduce('ball/ball_0', 16, 16, 'ball');
      for (let y = 0; y < 16; y++)
        for (let x = 0; x < 16; x++) a[y][x] = (x + y) % 2 ? 0 : source[y][x];
    }
    balls.push(index(a, obj));
  }
  data('balls', balls);
  const glint = [];
  for (const w of [8, 5, 3]) {
    const a = board(8, 8);
    copy(a, reduce('ball/ball_punch', w, w, 'flash'), (8 - w) >> 1, (8 - w) >> 1);
    glint.push(index(a, obj));
  }
  data('glint', glint);
  const shadow = board(16, 8);
  for (let x = 1; x < 15; x++)
    for (let y = 0; y < 3; y++)
      if ((x + y) % 2 && (x - 7.5) ** 2 + 15 * (y - 1) ** 2 < 45) shadow[y][x] = 3;
  data('shade', index(shadow, obj));
  define('OBJ_COUNT', obj.tiles.length);
  data('obj_tiles', obj.tiles);

  return obj;
}

function makeCourt(reduce, { data }) {
  const scene = board(160, 144, 1),
    attr = board(20, 18, 0);
  for (const [x, y, w] of [
    [8, 22, 19],
    [56, 22, 21],
    [112, 22, 19],
    [136, 22, 19],
    [0, 42, 19],
    [136, 46, 19],
    [32, 62, 21],
    [96, 62, 19],
    [120, 62, 19],
    [144, 61, 19],
  ]) {
    copy(scene, reduce('objects/cloud', w, Math.round(w * 0.46), 'cloud'), x, y);
  }
  copy(scene, reduce('objects/mountain', 160, 23, 'mountain'), 0, 85);
  rect(attr, 0, 10, 20, 2, 1);
  rect(attr, 0, 12, 20, 1, 2);
  for (let j = 104; j < 108; j++)
    for (let i = 0; i < 160; i++) scene[j][i] = j === 107 || ((2 * j + i) & 7) === 1 ? 3 : 1;
  const soil = reduce('objects/ground_red', 8, 6, 'red');
  for (let i = 0; i < 20; i++) copy(scene, soil, i * 8, 108);
  rect(attr, 0, 13, 20, 1, 3);
  rect(scene, 0, 114, 160, 14, 1);
  rect(scene, 0, 114, 160, 1, 0);
  for (let x = 0; x < 160; x++)
    for (let y = 116; y < 128; y++) {
      if ((x + 3 * y) % 8 === 0) scene[y][x] = 2;
      if ((3 * x + y) % 8 === 0) scene[y][x] = 0;
    }
  rect(scene, 5, 115, 150, 1, 3);
  rect(scene, 0, 120, 160, 1, 3);
  for (let j = 0; j < 5; j++) scene[115 + j][5 - j] = scene[115 + j][154 + j] = 3;
  rect(attr, 0, 14, 20, 4, 4);
  for (let y = 83; y < 120; y++) {
    rect(scene, 78, y, 4, 1, 3);
    rect(scene, 79, y, 2, 1, 2);
    scene[y][79] = 0;
  }
  rect(scene, 77, 82, 6, 4, 3);
  rect(scene, 78, 81, 4, 6, 3);
  rect(scene, 78, 83, 4, 2, 0);
  rect(scene, 79, 82, 2, 4, 0);
  scene[83][80] = scene[84][80] = 2;
  rect(attr, 9, 10, 2, 4, 5);
  rect(attr, 9, 14, 2, 1, 4);
  rect(attr, 9, 12, 2, 1, 2);
  rect(attr, 9, 13, 2, 1, 3);
  // Shift the court down 16 lines and extend sky and sand into the remaining space.
  // Collision positions stay in physics.c.
  rect(attr, 0, 0, 20, 2, 6);
  rect(attr, 0, 15, 20, 3, 7);
  rect(attr, 6, 5, 8, 2, 6);
  rect(scene, 0, 128, 160, 16, 1);
  // Nine tide levels. A six-tile strip repeats ten times. Replacing just 96 bytes
  // animates the whole shoreline without changing the map.
  const surf = [],
    foam = reduce('objects/wave', 16, 16, 'foam');
  for (let h = 0; h <= 8; h++) {
    let a = board(16, 24, 1);
    for (let y = 0; y < 24; y++)
      for (let x = 0; x < 16; x++) {
        if ((x + 3 * y) % 8 === 0) a[y][x] = 0;
        if ((3 * x + y) % 8 === 0) a[y][x] = 0;
        const top = 14 - Math.round(1.47 * h) + Math.round(Math.cos((Math.PI * x) / 8));
        if (y >= top) a[y][x] = y === top ? 0 : y < top + 2 ? 2 : (x + y * 3) % 8 === 0 ? 2 : 3;
        const q = foam[y - top]?.[x];
        if (q !== undefined && q !== 4 && y - top < 6) a[y][x] = q === 0 ? 0 : q === 3 ? 3 : 2;
      }
    for (let x = 0; x < 16; x++) a[0][x] = 3;
    surf.push([
      tile(a, 0, 0),
      tile(a, 8, 0),
      tile(a, 0, 8),
      tile(a, 8, 8),
      tile(a, 0, 16),
      tile(a, 8, 16),
    ]);
  }
  data('surf', surf);

  return { scene, attr, surf };
}

function makeOptions(reduce) {
  const title = board(160, 144, 3),
    tattr = board(20, 18, 6);
  rect(tattr, 0, 0, 13, 5, 0);
  rect(tattr, 0, 5, 13, 2, 1);
  rect(tattr, 13, 0, 7, 7, 2);
  if (originalLettering) {
    const logo = reduce('messages/ja/pikachu_volleyball', 99, 32, 'logo').map((r) =>
      r.map((x) => [3, 0, 2][x]),
    );
    copy(title, logo, 3, 7, 3);
    copy(
      title,
      reduce('messages/ja/pokemon', 88, 14, 'letter').map((r) => r.map((x) => (x ? 0 : 3))),
      8,
      40,
      3,
    );
  } else {
    const logo = wordmark(99, 30);
    copy(
      title,
      logo.map((row) => row.map((c) => (c === 0 ? 2 : 4))),
      4,
      9,
      4,
    );
    copy(title, logo, 2, 7, 4);
    copy(title, subtitle(), 8, 40, 3);
  }
  copy(
    title,
    reduce('sitting_pikachu', 53, 53, 'sit').map((r) => r.map((x) => [3, 0, 2, 3][x])),
    104,
    1,
    3,
  );
  for (let [x, y] of [
    [8, 3],
    [64, 3],
    [90, 4],
    [4, 44],
    [141, 6],
    [151, 54],
  ]) {
    rect(title, x - 2, y, 5, 1, 1);
    rect(title, x, y - 2, 1, 5, 1);
    put(title, x, y, 0);
  }
  label(title, 53, 57, 'OPTIONS');
  rect(title, 8, 67, 144, 1, 2);
  rect(tattr, 0, 7, 20, 2, 3);
  rect(tattr, 0, 9, 2, 7, 4);
  rect(tattr, 10, 9, 10, 7, 5);
  rect(title, 0, 128, 160, 16, 2);
  rect(tattr, 0, 16, 20, 2, 3);
  label(title, 25, 133, 'START  >  PLAY', 0);

  return { title, tattr };
}

function makeMaps(reduce, tables) {
  const { data, define } = tables;
  const obj = makeObjects(reduce, tables);
  const { scene, attr, surf } = makeCourt(reduce, tables);
  const { title, tattr } = makeOptions(reduce);
  const background = bank(),
    options = bank();
  const letters = ' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789>-';
  const fontMap = Array(91).fill(0),
    hudMap = fontMap.slice();
  for (const ch of letters) {
    const a = board(8, 8, 3);
    label(a, 1, 0, ch);
    fontMap[ch.charCodeAt(0)] = index(a, options)[0];
    if (' -12ACDEFGIKLMNOPRSTUW'.includes(ch)) hudMap[ch.charCodeAt(0)] = index(a, background)[0];
  }
  data('hud', hudMap);
  // Reserve slots the ROM overwrites during play. Empty patterns in this group need
  // distinct IDs even when they are byte-for-byte identical.
  function reserve(n) {
    const k = background.tiles.length;
    for (let i = 0; i < n; i++) background.tiles.push(Array(16).fill(0));
    return k;
  }
  define('BANNER', reserve(16));
  const ocean = reserve(6);
  define('OCEAN', ocean);
  background.tiles.splice(ocean, 6, ...surf[0]);
  const puff = reserve(6);
  define('PUFF', puff);
  const puffs = [];
  for (let w of [18, 20, 22]) {
    const a = board(24, 16, 1),
      h = Math.round(w * 0.49);
    copy(a, reduce('objects/cloud', w, h, 'cloud'), (24 - w) >> 1, 10 - (h >> 1));
    puffs.push(Array.from({ length: 6 }, (_, i) => tile(a, (i % 3) * 8, i < 3 ? 0 : 8)));
  }
  background.tiles.splice(puff, 6, ...puffs[0]);
  data('clouds', puffs);
  const counter = reserve(12);
  define('COUNTER', counter);
  const digits = [];
  for (let i = 0; i < 10; i++) {
    let q = reduce('number/number_' + i, 15, 15, 'numeric'),
      a = board(16, 16, 1);
    for (let y = 0; y < 15; y++)
      for (let x = 0; x < 15; x++) {
        if (q[y][x] === 2) a[y + 1][x + 1] = 3;
      }
    copy(a, q, 0, 0, 1);
    digits.push([tile(a, 0, 0), tile(a, 8, 0), tile(a, 0, 8), tile(a, 8, 8)]);
  }
  background.tiles.splice(counter, 12, ...digits[1], ...digits[0], ...digits[0]);
  data('digits', digits);
  const map = index(scene, background),
    menu = index(title, options);
  for (let [x, y] of [
    [1, 2],
    [14, 2],
    [12, 7],
  ]) {
    for (let i = 0; i < 6; i++) map[x + (i % 3) + (y + (i >= 3)) * 20] = puff + i;
  }
  for (let i = 0; i < 60; i++) map[300 + i] = ocean + (i & 1) + 2 * Math.floor(i / 20);
  const strip = board(96, 16, 1);
  copy(strip, reduce('objects/cloud', 19, 9, 'cloud'), 16, 6);
  copy(strip, reduce('objects/cloud', 21, 10, 'cloud'), 64, 6);
  const ext = index(strip, background);

  // START grows in six stages. READY uses one and GAME SET shrinks in four. Keep this
  // order in sync with the enum in src/video.h.
  const banners = [];
  for (const [id, w] of [
    ['ja/game_start', 18],
    ['ja/game_start', 28],
    ['ja/game_start', 39],
    ['ja/game_start', 49],
    ['ja/game_start', 57],
    ['ja/game_start', 62],
    ['common/ready', 38],
    ['common/game_end', 60],
    ['common/game_end', 51],
    ['common/game_end', 44],
    ['common/game_end', 38],
  ]) {
    const bg = board(64, 16, 1),
      h = Math.min(15, Math.round(w / (id.includes('ready') ? 3.3 : 4)));
    const fg =
      !originalLettering && id === 'ja/game_start'
        ? gameStart(w, h)
        : reduce('messages/' + id, w, h, 'start');
    const x0 = (64 - w) >> 1,
      y0 = (16 - h) >> 1;
    for (let j = 0; j < h; j++)
      for (let i = 0; i < w; i++) if (fg[j][i] === 2) put(bg, i + x0 + 1, j + y0 + 1, 3);
    copy(
      bg,
      id.endsWith('game_end') ? fg.map((r) => r.map((c) => (c === 2 ? 0 : c))) : fg,
      x0,
      y0,
      1,
    );
    banners.push(bg);
  }
  console.log(
    'OBJ',
    obj.tiles.length,
    'BG',
    background.tiles.length,
    'SUM',
    obj.tiles.length + background.tiles.length,
    'TITLE',
    options.tiles.length,
  );
  if (
    background.tiles.length + obj.tiles.length > 384 ||
    options.tiles.length > 255 ||
    background.tiles.length > 255 ||
    obj.tiles.length > 255
  )
    throw Error('tile budget');
  // Signed background addressing starts IDs 0..127 at $9000. IDs 128..255 share
  // $8800..$8fff with sprites. Skip past the last object. field_screen uses the same
  // split when uploading data to VRAM.
  const remap = (x) => (x < 128 ? x : x + Math.max(0, obj.tiles.length - 128));
  data('letters', fontMap);

  data(
    'banners',
    banners.map((a) => Array.from({ length: 16 }, (_, i) => tile(a, 8 * (i % 8), 8 * (i >= 8)))),
  );

  data('sky_ext', ext.map(remap));
  data('scene', map.map(remap));
  data('scene_attr', attr);
  data('bg_tiles', background.tiles);
  define('BG_COUNT', background.tiles.length);
  define('BG_CONT', remap(128));
  data('title', menu);
  data('title_attr', tattr);
  define('TITLE_COUNT', options.tiles.length);
  data('title_tiles', options.tiles);
}

function makePalettes({ data }) {
  data('field_pal', fieldColors, 'uint16_t');
  data('menu_pal', menuColors, 'uint16_t');
  data('sprite_pal', spriteColors, 'uint16_t');
  data(
    'scale',
    Array.from({ length: 433 }, (_, i) => Math.round((i * 10) / 27)),
  );
  const fades = Array.from({ length: 17 }, (_, i) => fade([...fieldColors, ...spriteColors], i));
  write(
    'build/fades.inc',
    'static const uint16_t court_light[17][52]={\n' +
      fades.map((a) => '{' + a + '}').join(',\n') +
      '};\n',
  );
}

const reduce = loadAtlas(process.argv[2]);
const court = createTables();
makeMaps(reduce, court);
makePalettes(court);
court.save('art');

const title = createTables(
  '/* Opening frames, UI and palettes. Generated by tools/opening.mjs. */',
);
opening(reduce, title);
title.save('opening');
