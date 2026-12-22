// Read the actual register writes from a running game. Use the sheet music
// as the oracle, independently of the compiler and the cartridge's row layout.
import { strict as assert } from 'node:assert';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { effect } from './samples.mjs';
import { bars, drumParts } from '../tools/song.mjs';

const clock = 8388608; // GB_run returns units of half a normal T-cycle.
const loop = 41.6;
const pitches = 'C C# D Eb E F F# G Ab A Bb B'.split(' ');
const [sameboy] = process.argv.slice(2);

function capture(model, profile, frames) {
  const name = 'build/arrangement-' + model + '-gb-' + profile;
  const log = execFileSync(
    'build/sameboy',
    [
      'build/PikaVolley.gb',
      'build/base.noi',
      sameboy + '/build/bin/BootROMs/' + model + '_boot.bin',
      model,
      profile,
      frames,
      name,
      ...(profile === 7 ? [1, 129] : [0]),
      '--gb',
    ],
    { encoding: 'utf8' },
  );
  assert.match(log, /misses=0 /);
  assert.match(log, / late=0 /);
  return readFileSync(name + '.apu', 'utf8')
    .trim()
    .split('\n')
    .map((line) => {
      const [time, frame, reg, value, paused, playing] = line.split(',').map(Number);
      return { time: time / clock, frame, reg, value, paused, playing };
    });
}

// Setting bit 7 triggers a note. Exclude the zero-volume gates at the
// end of a long tie. Check the oscillator period at each actual attack.
function triggers(writes, register) {
  const io = new Uint8Array(256);
  const hits = [];
  for (const { time, reg, value } of writes) {
    io[reg] = value;
    if (reg !== register || !(value & 128) || !(io[reg - 2] >> 4)) continue;
    const period = ((value & 7) << 8) | io[reg - 1];
    hits.push({ time, hz: 131072 / (2048 - period) });
  }
  return hits;
}

function checkSong(model, writes) {
  const start = triggers(writes, 0x14)[0].time;
  const totals = [];
  let worst = 0;
  for (const [channel, register] of [0x14, 0x19].entries()) {
    const notes = bars.flatMap((bar) => bar[channel].split(/\s+/));
    const hits = triggers(writes, register);
    let next = 0;
    for (const [step, name] of notes.entries()) {
      if (name === '.' || name === '-') continue;
      const hit = hits[next++];
      const offset = hit.time - start - step / 10;
      // The ornaments in the intro are intentionally up to 24 ms late.
      assert(Math.abs(offset) < 0.028, model + ' onset ' + step + ' ' + name);
      const semitone = (Number(name.at(-1)) - 4) * 12 + pitches.indexOf(name.slice(0, -1)) - 9;
      const cents = 1200 * Math.log2(hit.hz / 440) - 100 * semitone;
      worst = Math.max(worst, Math.abs(cents));
      assert(Math.abs(cents) < 8, model + ' tuning ' + name + ' at step ' + step);
    }
    assert(Math.abs(hits[next].time - hits[0].time - loop) < 1 / 256, 'Loop boundary');
    totals.push(next);
  }
  console.log(
    model,
    'CH1/2 attacks',
    totals.join('/'),
    'worst tuning error',
    worst.toFixed(2),
    'cents',
  );
}

// Map wave RAM writes to 256 Hz timer ticks relative to the first
// pulse. This also accounts for intervals with the wave channel idle.
// Only compare times before a pause, which freezes the music cursor.
function packets(writes) {
  const start = triggers(writes, 0x14)[0].time;
  const bytes = writes.filter((w) => w.reg >= 0x30).map((w) => w.value);
  const wave = writes.filter((w) => w.reg === 0x1e && w.value & 128);
  assert.equal(bytes.length, wave.length * 16);
  return new Map(
    wave.map(({ time }, i) => [Math.round((time - start) * 256), bytes.slice(i * 16, i * 16 + 16)]),
  );
}

// Compare every sample of the first loop with the kit before cartridge
// packing. No register write during a rest means silence. A new hit cuts
// the previous one short, including any tail left by the snare roll.
function checkKit(model, kit, writes) {
  const start = triggers(writes, 0x14)[0].time;
  const noise = writes.filter((w) => w.reg >= 0x21 && w.reg <= 0x23 && w.time < start + loop);
  const expectedNoise = [];
  const bank = readFileSync('native/drums.bin');
  const slots = [
    'kick',
    'kickHat',
    'backbeat',
    'hat',
    'snare',
    'crash',
    'snareCrash',
    'flam',
    'roll',
  ];
  const basic = { C: 'crash', K: 'kickHat', S: 'backbeat', h: 'hat', r: 'snare' };
  const names = bars.flatMap((bar) => [...bar[2].replaceAll(' ', '')].map((c) => basic[c]));
  for (const [name, positions] of Object.entries(drumParts)) {
    for (const i of positions) names[i] = name;
  }
  const expected = Buffer.alloc(Math.round(loop * 256) * 16, 0x88);
  let hits = 0;
  for (const [i, name] of names.entries()) {
    if (!name || name === 'rest') continue;
    const slot = slots.indexOf(name);
    assert(slot >= 0);
    // The opening crash lands on the beat. From bar two, hits lag
    // by 12 ms. Wave RAM receives each packet one interrupt later.
    const t = Math.round((i / 10 + (i >= 16 ? 0.012 : 0)) * 256) + 1;
    // CH4 starts on the score tick, just before the wave packet.
    const short = ['hat', 'kickHat', 'backbeat'].includes(name);
    if (short || ['crash', 'flam', 'snareCrash'].includes(name)) {
      expectedNoise.push([t - 1, 0x21, short ? 0x31 : 0x43], [t - 1, 0x22, 2], [t - 1, 0x23, 128]);
    }
    const begin = slot * 768;
    expected.fill(0x88, t * 16);
    bank.copy(expected, t * 16, begin, begin + (name === 'roll' ? 1024 : 768));
    hits++;
  }
  assert.deepEqual(
    noise.map((w) => [Math.round((w.time - start) * 256), w.reg, w.value]),
    expectedNoise,
    model + ' cymbals',
  );
  console.log(model, expectedNoise.length / 3, 'cymbal attacks');
  const actual = Buffer.alloc(expected.length, 0x88);
  for (const [t, packet] of kit) if (t * 16 < actual.length) actual.set(packet, t * 16);
  const mismatch = actual.findIndex((v, i) => v !== expected[i]);
  assert.equal(mismatch, -1, model + ' drum byte ' + mismatch);
  console.log(model, hits, 'sampled hits across', expected.length / 16, 'packets');
}

// The first jump and the second CPU smash occur before the next effect
// can interrupt them. Reconstruct the mixer one four-bit sample at a
// time. A separate music-only run supplies the actual percussion.
function checkOverlap(model, kit, writes, seconds, ids) {
  const played = packets(writes);
  const effects = ids.map((id) => effect(id).mixed);
  const count = Math.min(...effects.map((bytes) => bytes.length)) / 16;
  const first = Math.round(seconds * 256);
  const silence = Array(16).fill(0x88);
  for (let start = first - 4; start <= first + 4; ++start) {
    let hits = 0;
    for (let j = 0; j < count; ++j) {
      const t = start + j;
      const drum = kit.get(t) ?? silence;
      if (drum.some((value) => value !== 0x88)) ++hits;
      const expected = drum.map((byte, i) => {
        let hi = byte >> 4,
          lo = byte & 15;
        for (const data of effects) {
          const value = data[16 * j + i];
          hi = (hi >> 1) + (value >> 4);
          lo = (lo >> 1) + (value & 15);
        }
        return hi * 16 + lo;
      });
      const packet = played.get(t);
      if (!packet || expected.some((x, i) => x !== packet[i])) break;
      if (j === count - 1) {
        assert(hits > 0 && hits < count, 'Need both hits and rests');
        console.log(model, ids, count, 'matching packets including', hits, 'with drums');
        return;
      }
    }
  }
  assert.fail('PCM overlap at ' + seconds + 's on ' + model);
}

function checkMatch(model, writes, kit) {
  const wave = writes.filter((w) => w.reg === 0x1e && w.value & 128);
  assert(wave.length > 0 && wave.every((w) => w.playing && !w.paused));
  const bytes = Buffer.from(writes.filter((w) => w.reg >= 0x30).map((w) => w.value));
  assert.equal(bytes.length, 16 * wave.length);
  checkOverlap(model, kit, writes, 2.9, [3]); // S_JUMP
  assert(
    writes.every((w) => w.reg !== 0x24 || w.value === 0x77),
    'Effect changed stereo gain',
  );
  const routes = writes.filter((w) => w.reg === 0x25).map((w) => w.value);
  // Pause, resume, pause again and leave the court.
  assert.deepEqual(routes, [0x44, 0xff, 0x44, 0x44]);
  for (const w of writes) {
    if ([0x14, 0x19, 0x23].includes(w.reg)) assert(w.playing && !w.paused);
  }
  const resume = writes.find((w) => w.reg === 0x25 && w.value === 0xff);
  assert(triggers(writes, 0x14).some((hit) => hit.time > resume.time));
  console.log(model, wave.length, 'CH3 packets with effects, pause, resume and return to title OK');
}

for (const model of ['dmg', 'cgb']) {
  const song = capture(model, 5, 2700);
  checkSong(model, song);
  const kit = packets(song);
  checkKit(model, kit, song);
  checkMatch(model, capture(model, 0, 1160), kit);
  // S_HIT and S_SMASH arrive together during a kick and snare.
  checkOverlap(model, kit, capture(model, 7, 650), 4.245, [2, 6]);
}
