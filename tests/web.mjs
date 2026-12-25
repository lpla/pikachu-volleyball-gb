// Exercise the actual shipped Wasm, with no DOM, emulator mocks or network.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { loadGame } from '../web/sameboy.js';

const read = (name) => readFile(new URL('../build/web/' + name, import.meta.url));
const game = await loadGame(read);
assert.ok((await read('PikaVolley.gb')).equals(await readFile('build/PikaVolley.gb')));

const start = 128;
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
