// Build the Story horizons and the menu illustration from the cartridge's existing tile atlas.
// Every change to the court fits the 49 patterns previously used by the
// mountains. The animated clouds, foam, actors and net keep their addresses.
import { readFileSync as read, writeFileSync as write } from 'node:fs';
import { strict as assert } from 'node:assert';
import { board, put, rect, bank, index, tile, pal, fade } from './tiles.mjs';
import { fieldColors, spriteColors } from './palettes.mjs';

const atlas = read('native/art.inc', 'utf8');
function table(name) {
  const values = atlas
    .split(' ' + name + '[')[1]
    .split('{')[1]
    .split('}')[0];
  return values.match(/\d+/g).map(Number);
}
const obj = table('obj_tiles'),
  poses = table('poses'),
  balls = table('balls');
const scenery = table('bg_tiles'),
  map = table('scene');
function decode(bytes, id) {
  const a = board(8, 8);
  for (let y = 0; y < 8; y++)
    for (let x = 0; x < 8; x++) {
      const p = id * 16 + y * 2;
      a[y][x] = ((bytes[p] >> (7 - x)) & 1) | (((bytes[p + 1] >> (7 - x)) & 1) << 1);
    }
  return a;
}
const beaches = [
  ['HIGH NOON', '669def', 'fff671', '58b0df', '2765a7', '286536'],
  ['FIRST LIGHT', 'efa9a1', 'fff7b2', 'df9ac2', '836ca9', '523570'],
  ['LAST RAYS', 'ff875b', 'ffef74', 'f56753', 'ac406e', '47234f'],
  ['DUSK', '9c79bc', 'ffbd7b', 'bc85ac', '664787', '33224e'],
  ['MOON TIDE', '37467e', 'fff5cc', '487dc5', '23497a', '111736'],
];

function disc(a, cx, cy, r, c) {
  for (let y = -r; y <= r; y++)
    for (let x = -r; x <= r; x++) if (x * x + y * y <= r * r) put(a, cx + x, cy + y, c);
}
function palm(a, x, y, size, c) {
  for (let i = 0; i < size; i++)
    rect(a, x + Math.floor((i * i) / (size * 4)), y - i, Math.max(1, Math.floor(size / 10)), 1, c);
  x += Math.floor(size / 4);
  y -= size;
  for (let f = -2; f <= 2; f++) {
    const reach = f * size * 0.34;
    for (let i = 0; i < 20; i++) {
      const k = i / 19;
      const h = Math.round(
        size * (Math.abs(f) * 0.1 - 0.4) * Math.sin(Math.PI * k) + k * size * 0.15,
      );
      rect(a, Math.round(x + reach * k), y + h, 2, 1 + (i % 3 ? 1 : 0), c);
    }
  }
}
function light(a, x, y, size, stage) {
  if (stage === 3) y += size - 2; // The last rim of sun sinks behind the hills.
  disc(a, x, y, size, 0);
  if (stage === 4) {
    disc(a, x + Math.round(size * 0.45), y - Math.round(size * 0.35), size - 1, 1);
  }
  if (stage === 2 || stage === 1) {
    for (let j = 1; j < size; j += 3) rect(a, x - size, y + j, 2 * size + 1, 1, 1);
  }
}

const levels = [],
  shapes = [],
  maps = [];
for (let stage = 1; stage <= 4; stage++) {
  const [, sky, sun, spray, sea, rock] = beaches[stage];
  const colors = pal(
    [
      'f9f8fd ' + sky + ' ' + spray + ' ' + rock,
      sun + ' ' + sky + ' ' + sea + ' ' + rock,
      sun + ' ' + sea + ' ' + spray + ' ' + rock,
      'ffc39b ' + spray + ' df536c ' + rock,
      'fff3d4 ffd071 e98663 412645',
      'fffbd4 ' + sky + ' fb6d4a 201534',
      'ffff72 ' + sky + ' ff3b38 1e1636',
      'ffffff ffd679 ' + spray + ' ' + sea,
    ].join(' '),
  );
  assert.equal(colors.length, fieldColors.length);
  levels.push(Array.from({ length: 17 }, (_, i) => fade([...colors, ...spriteColors], i)));
  const a = board(160, 32, 1);
  // The SCX reset can be delayed by a few scanlines. Keep y=72..79
  // uniform, including the twelve off-screen columns.
  light(a, stage === 1 ? 32 : stage === 2 ? 120 : stage === 3 ? 48 : 112, 16, 8, stage);
  for (let x = 0; x < 160; ++x) {
    const k = x % 32;
    const h = 21 + Math.floor(3 * Math.sin((x + stage * 5) / 8) + 1.2 * Math.cos(k / 2));
    for (let y = h; y < 32; y++) a[y][x] = y === h && stage !== 4 ? 2 : 3;
    // Calm water below the ridge. The game's own waves move in front.
    for (let y = 26; y < 32; y++) a[y][x] = y === 26 ? 2 : 1;
  }
  palm(a, stage === 1 ? 132 : 9, 25, 11, 3);
  // Copy the physical post last, including the red cap and white edge.
  for (let y = 1; y < 4; y++)
    for (let x = 9; x < 11; x++) {
      let id = map[(9 + y) * 20 + x];
      const source = decode(scenery, id >= 240 ? id - 112 : id);
      for (let j = 0; j < 8; j++)
        for (let i = 0; i < 8; i++) {
          const px = 8 * x + i,
            py = 8 * y + j;
          const cap = py >= 9 && py <= 14 && Math.abs(px - 79.5) < 3;
          if (cap || (py >= 14 && px >= 78 && px <= 81)) put(a, px, py, source[j][i]);
        }
    }
  const set = bank();
  const ids = index(a, set);
  assert(set.tiles.length <= 49, 'Backdrop exceeds the mountain slots ' + set.tiles.length);
  const remap = (id) => (id < 128 ? id : id + 112);
  maps.push(ids.map((t) => remap(86 + t)));
  shapes.push([...set.tiles.flat(), ...Array(16 * (49 - set.tiles.length)).fill(0)]);
}
const data = (name, rows, type = 'uint8_t') =>
  'static const ' +
  type +
  ' ' +
  name +
  '[][' +
  rows[0].flat(Infinity).length +
  ']={\n' +
  rows.map((row) => '{' + row + '}').join(',\n') +
  '};\n';
write('build/stage-light.inc', data('evening', levels, 'uint16_t'));

const banners = [],
  colors = [];
for (const [stage, [, sky, sun, , sea]] of beaches.entries()) {
  const banner = board(160, 32, 1);
  light(banner, 136, 13, 10, stage);
  for (let i = 0; i < 160; i++) {
    const top = 21 - Math.floor(2 * Math.sin(i / 8));
    rect(banner, i, top, 1, 32 - top, 2);
    if (i % 11 < 5) put(banner, i, top + 2, 0);
    if (i % 21 < 11) put(banner, i, 28 + (i % 3), 1);
  }
  palm(banner, 10, 29, 18, 3);
  // The net divides the vignette just as it does on court.
  rect(banner, 78, 19, 4, 13, 3);
  rect(banner, 79, 19, 2, 13, 0);

  const strip = Array.from({ length: 80 }, (_, i) =>
    tile(banner, 8 * (i % 20), 8 * Math.floor(i / 20)),
  );
  banners.push(strip);
  colors.push(pal(sun + ' ' + sky + ' ' + sea + ' 131732'));
}

// Keep the original poses and five ball rotations. Reversed columns plus
// S_FLIPX make the second player face left, as in sprites.c.
const actors = [2, 28 + 2, 22].flatMap((pose) => poses.slice(pose * 9, pose * 9 + 9));
const sprites = actors.concat(balls.slice(0, 20)).flatMap((i) => obj.slice(i * 16, i * 16 + 16));
// The last result replaces the spinning ball with the cup shown next
// to the round counter. Sprite palette zero supplies gold, red and ink.
const cup = [
  '...##########...',
  '..#yyyyyyyyyy#..',
  '.##yyyyyyyyyy##.',
  '#y#yyyyyyyyyy#y#',
  '#y#yyyyyryyyy#y#',
  '#y#yyyrrryyyy#y#',
  '.#y#yyyyryyy#y#.',
  '..##yyyrrryy##..',
  '....#yyyyyy#....',
  '.....#yyyy#.....',
  '......#yy#......',
  '......#yy#......',
  '....##yyyy##....',
  '...#yyyyyyyy#...',
  '...#rrryyrrr#...',
  '...##########...',
].map((row) => {
  assert.equal(row.length, 16);
  return [...row].map((c) => '.yr#'.indexOf(c));
});
for (const y of [0, 8]) {
  for (const x of [0, 8]) sprites.push(...tile(cup, x, y));
}
write(
  'build/stages.inc',
  data('island', shapes) +
    data('horizon', maps) +
    data('banners', banners) +
    data('seaside', colors, 'uint16_t') +
    'static const uint8_t menu_sprites[] = {' +
    sprites +
    '};\n' +
    'static const uint16_t menu_colors[] = {' +
    spriteColors.slice(0, 8) +
    '};\n',
);
