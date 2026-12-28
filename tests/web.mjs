// Exercise the actual shipped Wasm, with no DOM, emulator mocks or network.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { loadGame } from '../web/sameboy.js';

const read = (name) => readFile(new URL('../build/web/' + name, import.meta.url));
const game = await loadGame(read);
assert.ok((await read('PikaVolley.gb')).equals(await readFile('build/PikaVolley.gb')));

const start = 128;
function checkDisplay(frame) {
  // LCD off appears as a pure white frame, even with black palettes.
  assert.ok(game.pixels.some((v, i) => i % 4 !== 3 && v < 255), 'White frame ' + frame);
}
const frames = 1200;
let title;
for (const color of [true, false, true]) {
  game.start(color);
  let samples = 0;
  let peak = 0;
  let court;
  for (let frame = 0; frame < frames; frame++) {
    // Skip the intro, pick 1P CPU, then pause and resume once.
    const count = game.frame([40, 130, 600, 700].includes(frame) ? start : 0);
    assert.ok(count > 0 && count <= game.stereo[0].length);
    samples += count;
    for (const channel of game.stereo) {
      for (let i = 0; i < count; i++) peak = Math.max(peak, Math.abs(channel[i]));
    }
    if (frame >= 40 && frame < 300) checkDisplay(frame);
    if (frame === 100) {
      const colors = new Set(
        new Uint32Array(game.pixels.buffer, game.pixels.byteOffset, 160 * 144),
      );
      assert.ok(color ? colors.size > 4 : colors.size === 4);
      if (color && title) assert.deepEqual(game.pixels, title);
      if (color) title = game.pixels.slice();
    }
    if (frame === 300) court = game.pixels.slice();
    if (frame === 450) assert.notDeepEqual(game.pixels, court);
  }
  assert.ok(peak > 0 && peak <= 1);
  // A refresh spans 70,224 ticks at 4,194,304 Hz. LCD-off transitions
  // shorten a few refreshes, so allow up to six frames of difference.
  const expected = (samples / game.rate) * (4194304 / 70224);
  assert.ok(Math.abs(expected - frames) < 6);
  console.log(color ? 'GBC' : 'GB', frames, 'frames,', samples, 'stereo samples');
}

// Enter Options, change language in both directions and return. Include
// a quick change while the cursor sound is still playing.
for (const color of [false, true]) {
  const keys = { 40: start, 96: 4, 110: 16, 135: 4, 138: 1, 164: 2, 192: 32 };
  game.start(color);
  let options, language, translated;
  for (let frame = 0; frame < 225; frame++) {
    game.frame(keys[frame] || 0);
    if (frame >= 40) checkDisplay(frame);
    if (frame === 134) options = game.pixels.slice();
    if (frame === 137) language = game.pixels.slice();
    if (frame === 163) translated = game.pixels.slice();
    if (frame === 191) {
      assert.notDeepEqual(game.pixels, translated);
      assert.deepEqual(game.pixels, language);
      assert.notDeepEqual(game.pixels, options); // Cursor now points to Language.
    }
    if (frame === 224) {
      assert.notDeepEqual(game.pixels, options);
      assert.notDeepEqual(game.pixels, language);
    }
  }
}
