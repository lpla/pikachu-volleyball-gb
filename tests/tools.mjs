// Small contracts between the asset compiler and the hardware. No source artwork
// required.
import assert from 'node:assert/strict';
import { bank, board, pattern, tile, pal, fade } from '../tools/tiles.mjs';
import { encodeWave } from '../tools/pcm.mjs';
import { readFileSync } from 'node:fs';
import { readPage, offsets } from '../tools/pages.mjs';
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
const logos = new Set();
for (const [id, lang] of languages.entries()) {
  const base = id * BANK_BYTES;
  const n = title[base + offsets.settingsCount];
  for (const [field, len, max] of [
    ['settingsMap', 360, n],
    ['choices', 19 * 8, n],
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

// The mixer selects the solo copy with SET 5,D, which changes bit
// 13 of the source address. Check the actual data and the pointer table.
const header = readFileSync('native/audio.h', 'utf8');
const table = (name) =>
  header
    .match(new RegExp(name + '\\[\\]=\\{([^}]+)'))[1]
    .split(',')
    .map(Number);
const pointers = table('fx_ptr'),
  lengths = table('fx_length'),
  banks = table('fx_bank');
const audio = readFileSync('native/audio.bin');
assert.equal(audio.length, REGIONS.audio.count * BANK_BYTES);
for (let id = 1; id <= 7; id++) {
  const offset = pointers[id] - 0x4000;
  const size = lengths[id] * PACKET_BYTES;
  assert(offset >= 0 && offset % PACKET_BYTES === 0);
  assert(size > 0 && offset + size <= BANK_BYTES / 2);
  const pos = (banks[id] - REGIONS.audio.first) * BANK_BYTES + offset;
  const solo = pos + BANK_BYTES / 2;
  assert(pos >= 0 && solo + size <= audio.length);
  assert(audio.subarray(pos, pos + size).every((b) => b >> 4 <= 8 && (b & 15) <= 8));
  assert(audio.subarray(solo, solo + size).some((b) => b >> 4 > 8 || (b & 15) > 8));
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
