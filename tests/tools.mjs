// Small contracts between the asset compiler and the hardware. No source artwork
// required.
import assert from 'node:assert/strict';
import { bank, board, pattern, tile, pal, fade } from '../tools/tiles.mjs';
import { encodeWave } from '../tools/pcm.mjs';
import { BANK_BYTES, PAGE_BYTES, TITLE_PAGES, REGIONS, PACKET_BYTES } from '../tools/layout.mjs';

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
assert.equal(PAGE_BYTES * TITLE_PAGES, REGIONS.opening.count * BANK_BYTES);

// One packet holds 32 samples. Padding represents silence.
const test = Int16Array.from({ length: 33 }, (_, i) => (i % 2 ? 32767 : -32768));
for (const effect of [true, false]) {
  const pcm = encodeWave(test, effect);
  assert.equal(pcm.length, 2 * PACKET_BYTES);
  assert.equal(pcm[0], effect ? 0x80 : 0xf0);
  assert.equal(pcm.at(-1), effect ? 0x44 : 0x88);
}

// Check that the packed assembly operation matches independent nibble arithmetic with one
// or two effects.
const half = (byte) => (byte & 0xee) >> 1;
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
