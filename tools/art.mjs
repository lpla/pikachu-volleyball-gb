// Build the two cartridge atlases from a local reference tree. A normal ROM build only
// needs the converted tables in native/.
import { deepStrictEqual } from 'node:assert';
import { writeFileSync as write } from 'node:fs';
import { languages } from './languages.mjs';
import { pageStore } from './pages.mjs';
import { buildInterface } from './ui.mjs';
import { loadAtlas } from './atlas.mjs';
import { opening } from './opening.mjs';
import { createTables } from './tables.mjs';
import { fieldColors, menuColors, spriteColors } from './palettes.mjs';
import { board, put, rect, copy, tile, bank, index, fade } from './tiles.mjs';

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
    [32, 62, 21],
    [96, 62, 19],
    [120, 62, 19],
    [8, 61, 19],
  ]) {
    if (x + w > scene[0].length) throw Error('Cloud crosses the scroll map seam');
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

function makeMaps(reduce, tables) {
  const { data, define } = tables;
  const obj = makeObjects(reduce, tables);
  const { scene, attr, surf } = makeCourt(reduce, tables);
  const background = bank();
  // Reserve slots the ROM overwrites during play. Empty patterns in this group need
  // distinct IDs even when they are byte-for-byte identical.
  function reserve(n) {
    const k = background.tiles.length;
    for (let i = 0; i < n; i++) background.tiles.push(Array(16).fill(0));
    return k;
  }
  define('HUD', reserve(25));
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
    // beach_step skips the first five rows and stops two rows
    // short of the end of the last tile. Both areas must be sky.
    if ([...a.slice(0, 5), ...a.slice(14)].some((row) => row.some((c) => c !== 1)))
      throw Error('Cloud exceeds upload area');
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
  // Story replaces patterns 86..134. Keep the sky and terrain in separate
  // ranges even when two rows of clouds share the same patterns.
  const map = index(scene.slice(0, 80), background);
  if (background.tiles.length > 86) throw Error('Sky overlaps the Story horizon');
  reserve(86 - background.tiles.length);
  map.push(...index(scene.slice(80), background));
  for (let [x, y] of [
    [1, 2],
    [14, 2],
    // The sides of the banner can share the animated puff without scrolling.
    [0, 5],
    [17, 5],
    [12, 7],
  ]) {
    for (let i = 0; i < 6; i++) map[x + (i % 3) + (y + (i >= 3)) * 20] = puff + i;
  }
  for (let i = 0; i < 60; i++) map[300 + i] = ocean + (i & 1) + 2 * Math.floor(i / 20);
  const strip = board(96, 16, 1);
  copy(strip, reduce('objects/cloud', 19, 9, 'cloud'), 16, 6);
  copy(strip, reduce('objects/cloud', 21, 10, 'cloud'), 64, 6);
  const ext = index(strip, background);

  console.log(
    'OBJ',
    obj.tiles.length,
    'BG',
    background.tiles.length,
    'SUM',
    obj.tiles.length + background.tiles.length,
  );
  if (
    background.tiles.length + obj.tiles.length > 384 ||
    background.tiles.length > 255 ||
    obj.tiles.length > 255
  )
    throw Error('tile budget');
  // Signed background addressing starts IDs 0..127 at $9000. IDs 128..255 share
  // $8800..$8fff with sprites. Skip past the last object. field_screen uses the same
  // split when uploading data to VRAM.
  const remap = (x) => (x < 128 ? x : x + Math.max(0, obj.tiles.length - 128));
  data('sky_ext', ext.map(remap));
  data('scene', map.map(remap));
  data('scene_attr', attr);
  data('bg_tiles', background.tiles);
  define('BG_COUNT', background.tiles.length);
  define('BG_CONT', remap(128));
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
const pages = pageStore(languages.length, title.define);
// The cartridge stores a single copy of the palette ramps, attributes and
// opening map. Catch a translation that changes their layout at build time.
const common = new Map();
for (const [id, lang] of languages.entries()) {
  const shared = {
    data(name, values, type) {
      const bytes = values.flat(Infinity);
      if (id === 0) {
        common.set(name, bytes);
        title.data(name, bytes, type);
      } else {
        deepStrictEqual(bytes, common.get(name), lang.code + ' changes the shared ' + name);
      }
    },
  };
  const intro = opening(reduce, shared, lang);
  const ui = buildInterface(reduce, lang, shared);
  pages.add(id, { ...intro.assets, ...ui }, intro.pages);
}
write('build/opening.bin', pages.rom);
title.save('opening');
