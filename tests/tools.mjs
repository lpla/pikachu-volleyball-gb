// Small contracts between the asset compiler and the hardware. No source artwork
// required.
import assert from 'node:assert/strict';
import { bank, board, pattern, tile, pal, fade } from '../tools/tiles.mjs';
import { encodeWave } from '../tools/pcm.mjs';
import { readFileSync } from 'node:fs';
import { readPage, offsets } from '../tools/pages.mjs';
import { effect } from './samples.mjs';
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

// The star uses indices 0 and 1, the scrolling backdrop uses 2 and 3.
// Compare row and column extents to Japanese even during the initial zoom.
// Text and interior gaps are free to differ between languages.
function outline(page) {
  const layer = page.subarray(25 * 16);
  const edges = new Uint8Array(4 * 56);
  for (let y = 0; y < 56; y++)
    for (let x = 0; x < 56; x++) {
      if (pixel(layer, 7, x, y) > 1) continue;
      if (!edges[y]) edges[y] = x + 1;
      edges[56 + y] = x + 1;
      if (!edges[112 + x]) edges[112 + x] = y + 1;
      edges[168 + x] = y + 1;
    }
  return edges;
}
// The slogan is ink 0 on the red star. Fit the vertical centre of
// the ink against x. Horizontal translations would pass the outline
// test but have a slope close to zero. Screen y increases downwards.
function sloganSlope(page) {
  const layer = page.subarray(25 * 16);
  let n = 0,
    sx = 0,
    sy = 0,
    sxx = 0,
    sxy = 0;
  for (let x = 0; x < 56; ++x) {
    for (let y = 0; y < 56; ++y) {
      if (pixel(layer, 7, x, y) !== 0) continue;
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
const expected = Array.from({ length: TITLE_PAGES }, (_, f) => outline(readPage(title, jp, f)));
const logos = new Set();
for (const [id, lang] of languages.entries()) {
  const base = id * BANK_BYTES;
  checkStamp(base);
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
    assert.equal(page.length, 126 * 16);
    // Each high bit must be set in the 5×5 mosaic. A low bit on its own
    // uses ink 1, which changes color or disappears under the red star.
    for (let i = 1; i < 25 * 16; i += 2) assert.equal(page[i], 0xff);
    assert.deepEqual(outline(page), expected[f], lang.code + ' star at frame ' + f);
    if (f >= 72 && f < 81) {
      const slope = sloganSlope(page);
      assert(slope < -0.3 && slope > -0.7, lang.code + ' slogan slope ' + slope);
    }
    if (f === 72) logos.add(page.subarray(74 * 16).toString('base64'));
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
