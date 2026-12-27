// Small contracts between the asset compiler and the hardware. No source artwork
// required.
import assert from 'node:assert/strict';
import { bank, board, pattern, tile, pal, fade } from '../tools/tiles.mjs';
import { encodeWave } from '../tools/pcm.mjs';
import { readFileSync } from 'node:fs';
import { readPage, offsets } from '../tools/pages.mjs';
import { effect } from './samples.mjs';
import { button, headline, latin } from '../tools/sport.mjs';
import { pauseStrips } from '../tools/pause.mjs';
import { languages } from '../tools/languages.mjs';
import { BANK_BYTES, TITLE_PAGES, REGIONS, PACKET_BYTES } from '../tools/layout.mjs';

const image = board(8, 8);
image[0] = [0, 1, 2, 3, 0, 1, 2, 3];
const bytes = tile(image, 0, 0);
assert.deepEqual(bytes, [0x55, 0x33, ...Array(14).fill(0)]);
const set = bank();
assert.equal(pattern(set, bytes), 0);
assert.equal(pattern(set, bytes.slice()), 0);
assert.equal(pattern(set, tile(board(8, 8, 1), 0, 0)), 1);
assert.throws(() => tile(board(8, 8, 4), 0, 0));

const colors = pal('ff0000 00ff00 0000ff ffffff');
assert.deepEqual(colors, [31, 31 << 5, 31 << 10, 32767]);
assert.deepEqual(fade(colors, 0), [0, 0, 0, 0]);
assert.deepEqual(fade(colors, 16), colors);
// Decode the checked-in assets even for an offline build. Testing only
// the converter would miss stale files copied into native/.
const title = readFileSync('native/opening.bin');
assert.equal(title.length, REGIONS.opening.count * BANK_BYTES);
assert(title.includes(readFileSync('tools/font/OFL.txt')));
function pixel(tiles, stride, x, y) {
  const addr = ((y >> 3) * stride + (x >> 3)) * 16 + 2 * (y & 7);
  const shift = 7 - (x & 7);
  return ((tiles[addr] >> shift) & 1) | (((tiles[addr + 1] >> shift) & 1) << 1);
}

// Check all 172 pixels of the visible perimeter and both 4px margins.
// All edge tiles use palette zero and color two on both models.
function checkStamp(base) {
  const art = title.subarray(base + offsets.stamp);
  for (let y = 0; y < 48; y++)
    for (let x = 0; x < 48; x++) {
      if (x < 4 || x >= 44) assert.equal(pixel(art, 6, x, y), 3);
      else if (x === 4 || x === 43 || !y || y === 47) {
        assert.equal(pixel(art, 6, x, y), 2);
        assert.equal(title[base + offsets.stampColors + 6 * (y >> 3) + (x >> 3)], 0);
      }
    }
}

// Rebuild the pulse from the 25 actual 8×16 objects. Check fetches
// even on transparent rows, since they still shorten HBlank.
const opening = readFileSync('native/opening.inc', 'utf8');
function table(name) {
  const block = opening.match(new RegExp(name + '\\[\\d+\\]=\\{([^}]*)\\}'))[1];
  return block.match(/\d+/g).map(Number);
}
const objects = table('burst_oam');
assert.equal(objects.length, 25 * 4);
const fetches = new Uint8Array(144);
const positions = [];
for (let i = 0; i < objects.length; i += 4) {
  const [y, x, id, flags] = objects.slice(i, i + 4);
  assert.equal(id, 78 + i / 2);
  assert.equal(flags, 0);
  assert(x >= 8 && x <= 56 && y <= 56);
  for (let row = Math.max(0, y - 16); row < y; row++) assert(++fetches[row] <= 7);
  positions.push([x - 8, y - 16]);
}
function burst(page) {
  const tiles = page.subarray(77 * 16);
  const image = board(56, 56);
  for (const [i, [x, y]] of positions.entries()) {
    for (let j = 0; j < 16; ++j)
      for (let k = 0; k < 8; ++k) {
        const c = pixel(tiles, 1, k, i * 16 + j);
        if (y + j < 0) assert.equal(c, 0);
        else image[y + j][x + k] = c;
      }
  }
  return image;
}

// The logo and bare background must use exactly the same three inks
// at every brightness. Only ink zero belongs to the logo.
for (const [name, stride] of [
  ['front_ramp', 32],
  ['intro_ramp', 16],
]) {
  const ramp = table(name);
  for (let i = 0; i < ramp.length; i += stride)
    assert.deepEqual(ramp.slice(i + 1, i + 4), ramp.slice(i + 9, i + 12));
}
const inks = pal('a9ae1c 289432 123c1a');
assert.deepEqual(table('front_ramp').slice(16 * 32 + 1, 16 * 32 + 4), inks);

// Compare row and column extents to Japanese even during the initial zoom.
// Text and interior gaps are free to differ between languages.
function outline(image) {
  const edges = new Uint8Array(4 * 56);
  for (let y = 0; y < 56; y++)
    for (let x = 0; x < 56; x++) {
      if (image[y][x] !== 1 && image[y][x] !== 2) continue;
      if (!edges[y]) edges[y] = x + 1;
      edges[56 + y] = x + 1;
      if (!edges[112 + x]) edges[112 + x] = y + 1;
      edges[168 + x] = y + 1;
    }
  return edges;
}
// The slogan is ink 1 on the red star. Fit the vertical centre of
// the ink against x. Horizontal translations would pass the outline
// test but have a slope close to zero. Screen y increases downwards.
function sloganSlope(image) {
  let n = 0,
    sx = 0,
    sy = 0,
    sxx = 0,
    sxy = 0;
  for (let x = 0; x < 56; ++x) {
    for (let y = 0; y < 56; ++y) {
      if (image[y][x] !== 1) continue;
      n++;
      sx += x;
      sy += y;
      sxx += x * x;
      sxy += x * y;
    }
  }
  return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}
const jp = languages.findIndex((lang) => lang.code === 'ja');
const expected = Array.from({ length: TITLE_PAGES }, (_, f) =>
  outline(burst(readPage(title, jp, f))),
);
// Compare the packed button states, not just the two generator inputs.
// The selected field is in VRAM as 8x2 tiles. The resting field shares
// its patterns with the rest of the 20-column title screen.
function checkLatinMenu(base, lang) {
  const packed = title.subarray(base);
  function mapped(map, patterns, x, y, first = 0) {
    const id = packed[map + (y >> 3) * 20 + (x >> 3)] - first;
    assert(id >= 0);
    return pixel(packed.subarray(patterns), 1, x & 7, id * 8 + (y & 7));
  }

  for (const [i, text] of [...lang.players, lang.story, lang.options].entries()) {
    const active = packed.subarray(offsets.selected + 256 * i);
    const ink = button(text);
    const left = (64 - ink[0].length) >> 1;
    for (let y = 0; y < 8; ++y) {
      for (let x = 0; x < 64; ++x) {
        const expected = ink[y][x - left] === 0;
        const quiet = mapped(offsets.menu, offsets.common, 48 + x, 68 + 16 * i + y, 128);
        assert.equal(quiet === 0, expected, 'resting ' + text);
        assert.equal(pixel(active, 8, x, 4 + y) === 0, expected, 'active ' + text);
      }
    }
  }

  // At both advances the middle rows of a straight stem must
  // occupy fixed columns. A shear can otherwise affect both states.
  for (const pitch of [6, 7, 8]) {
    const stem = headline('I', 4, pitch);
    for (const row of stem.slice(2, 6)) assert.deepEqual(row, stem[1]);
  }

  for (const map of [offsets.settingsMap, offsets.linkMap]) {
    const ink = (x, y) => mapped(map, offsets.settings, x, y) === 0;
    const columns = [];
    for (let x = 0; x < 160; ++x) {
      assert(!ink(x, 143));
      if ([135, 136, 137, 138, 139, 140, 141, 142].some((y) => ink(x, y))) columns.push(x);
    }
    assert.equal(columns[0], 8);
    assert.equal(columns.at(-1), 151);
  }
  for (const strip of pauseStrips(lang)) {
    const bytes = JSON.parse('[' + strip.slice(1, -1) + ']');
    assert.equal(bytes.length, 20 * 16);
    const ink = [];
    for (let x = 0; x < 160; ++x) {
      assert.equal(pixel(bytes, 20, x, 7), 3);
      if ([0, 1, 2, 3, 4, 5, 6].some((y) => pixel(bytes, 20, x, y) === 0)) ink.push(x);
    }
    assert(Math.abs(ink[0] - (159 - ink.at(-1))) <= 1, 'pause strip alignment');
  }
}

const logos = new Set();
for (const [id, lang] of languages.entries()) {
  const base = id * BANK_BYTES;
  checkStamp(base);
  if (latin(lang)) checkLatinMenu(base, lang);
  // Rebuild every size using only the blocks that the live renderer
  // uploads, then compare the result with the full packed frame.
  const banner = Buffer.alloc(256);
  for (let frame = 0; frame < 11; ++frame) {
    const start = base + offsets.banners + frame * 256;
    const span = base + offsets.bannerSpans + frame * 2;
    const offset = title[span],
      bytes = 8 * title[span + 1];
    assert(offset % 8 === 0 && bytes && offset + bytes <= banner.length);
    title.copy(banner, offset, start + offset, start + offset + bytes);
    assert.deepEqual(banner, title.subarray(start, start + 256), lang.code + ' banner ' + frame);
  }
  assert.equal(lang.rows.length, 5);
  assert.equal(lang.roles.length, 2);
  assert.equal(lang.effects.length, 2);
  const n = title[base + offsets.settingsCount];
  for (const [field, len, max] of [
    ['settingsMap', 360, n],
    ['choices', 13 * 10, n],
    ['linkMap', 360, n],
    ['messages', 3 * 20, 21],
    ['messages', 5 * 20, 25],
  ]) {
    const from = base + offsets[field];
    assert(
      title.subarray(from, from + len).every((x) => x < max),
      lang.code + ' ' + field,
    );
  }
  for (let f = 0; f < TITLE_PAGES; f++) {
    const page = readPage(title, id, f);
    assert.equal(page.length, 127 * 16);
    const logo = page.subarray(25 * 16, 77 * 16);
    if (f > 30) {
      // The 40×40 mosaic may scroll but cannot lose its light pixels.
      const counts = [0, 0, 0, 0];
      for (let y = 0; y < 40; ++y) for (let x = 0; x < 40; ++x) ++counts[pixel(page, 5, x, y)];
      assert.deepEqual(counts, [0, 383, 942, 275]);
      // Only lettering (0) or shadow (3) can obscure a scrolling pixel.
      for (let y = 0; y < 32; y++)
        for (let x = 0; x < 104; x++) {
          const ink = pixel(logo, 13, x, y);
          if (ink === 1 || ink === 2)
            assert.equal(ink, pixel(page, 5, (x + 56) % 40, (y + 32) % 40));
        }
    }
    const image = burst(page);
    assert.deepEqual(outline(image), expected[f], lang.code + ' star at frame ' + f);
    if (f >= 72 && f < 81) {
      const slope = sloganSlope(image);
      assert(slope < -0.3 && slope > -0.7, lang.code + ' slogan slope ' + slope);
    }
    if (f === 72) logos.add(logo.toString('base64'));
  }
}
assert.equal(logos.size, languages.length);

// One packet holds 32 samples. Padding represents silence.
const test = Int16Array.from({ length: 33 }, (_, i) => (i % 2 ? 32767 : -32768));
for (const mode of ['music', 'mixed', 'solo']) {
  const mixed = mode === 'mixed';
  const pcm = encodeWave(test, mode);
  assert.equal(pcm.length, 2 * PACKET_BYTES);
  // With the integer midpoint at 8 the positive reference peak is
  // 8 - 7.5, rounded to 1. Samples beyond that peak can still reach 0.
  assert.equal(pcm[0], mixed ? 0x80 : 0xf1);
  const silence = mixed ? 0x44 : 0x88;
  assert(encodeWave(new Int16Array(97), mode).every((b) => b === silence));
  if (mode !== 'music') {
    // A microphone offset should consume no headroom in either copy.
    assert(encodeWave(new Int16Array(97).fill(700), mode).every((b) => b === silence));
  }
  assert.equal(pcm.at(-1), silence);
}

// The mixer selects the solo copy by changing bit
// 13 of the source address. Check the actual data and the pointer table.
for (let id = 1; id <= 7; id++) {
  const { mixed, solo } = effect(id);
  assert(mixed.every((b) => b >> 4 <= 8 && (b & 15) <= 8));
  assert(solo.some((b) => b >> 4 > 8 || (b & 15) > 8));
}

// Check that the packed assembly operation matches independent nibble arithmetic with one
// or two effects.
const half = (byte) => (byte & 0xee) >> 1;
const kit = readFileSync('native/drums.bin');
assert.equal(kit.length, 16384);
assert.deepEqual(kit.subarray(8192), kit.subarray(0, 8192).map(half));
for (let music = 0; music <= 255; music++) {
  for (let upper = 0; upper <= 8; upper++)
    for (let lower = 0; lower <= 8; lower++) {
      const fx = upper * 16 + lower;
      const mixed = half(music) + fx;
      assert.equal(mixed >> 4, (music >> 5) + upper);
      assert.equal(mixed & 15, ((music & 15) >> 1) + lower);
      assert(half(mixed) + 0x88 <= 255);
    }
}
console.log('OK | 2 bpp graphics, tile indices, palettes, pages and audio');
