// Compile a musician-readable score to the register writes in src/score.c.
// All times use the same 256 Hz clock as the PCM packet interrupt.
import { readFileSync, writeFileSync } from 'node:fs';
import { strict as assert } from 'node:assert';
import { bars, drumParts } from './song.mjs';

const clock = 256;
const step = 60 / 150 / 4;
const steps = 16 * bars.length;
const keys = 'C C# D Eb E F F# G Ab A Bb B'.split(' ');
function period(name) {
  assert(/^[A-G][b#]?[1-7]$/.test(name), 'Invalid note ' + name);
  const pitch = keys.indexOf(name.slice(0, -1));
  assert(pitch >= 0, 'Unknown pitch ' + name);
  const midi = 12 * (Number(name.at(-1)) + 1) + pitch;
  const hz = 440 * 2 ** ((midi - 69) / 12);
  const divider = Math.round(131072 / hz);
  assert(divider > 0 && divider <= 2048, 'Outside the pulse range ' + name);
  return 2048 - divider;
}

function time(i) {
  // Round absolute onsets, never the duration of a sixteenth. The first
  // two turns lag the beat by ~24 ms. Subsequent stabs start ~12 ms late.
  let offset = 0;
  if (i < 16 && i % 8 >= 1 && i % 8 <= 4) offset = 0.024;
  if (i >= 16 && i < steps) offset = 0.012;
  return Math.round(clock * (i * step + offset));
}

// NR11/21 select the pulse width and the 256 Hz length counter. NR12/22
// set the attack volume and the number of 64 Hz steps between decrements.
function pulse(name, length, duty, volume, decay, gate) {
  const p = period(name);
  const limit = length <= 2;
  const counter = limit ? 64 - Math.round(gate * clock) : 0;
  assert(counter >= 0 && counter < 64);
  return [duty * 64 + counter, volume * 16 + decay, p & 255, 0x80 | (limit ? 0x40 : 0) | (p >> 8)];
}

// A square pulse cancels even harmonics. That softens the upper fills
// on CH2, but loses the audible octave in the CH1 riff. Choose duty and
// gain per phrase here. The interrupt still does one write per register.
const narrow = 0,
  quarter = 1,
  square = 2;

function lead(name, length, i) {
  const bar = Math.floor(i / 16);
  const gate = length === 2 ? 0.19 : i === 0 || i === 8 ? 0.13 : 0.1;
  const decay = length === 1 ? 5 : 0;
  if (bar < 2) return pulse(name, length, quarter, 5, decay, gate);
  if (bar < 10) return pulse(name, length, narrow, 6, decay, gate);
  // A quiet pickup leads into the higher response. Widen the sustained
  // brass notes as well, at a lower level than the short opening turns.
  if (bar < 16 && period(name) <= period('F5')) return pulse(name, length, narrow, 3, decay, gate);
  return pulse(name, length, quarter, 4, decay, gate);
}

function bass(name, length, i) {
  const bar = Math.floor(i / 16);
  // The arpeggio and high interjections share CH2 with the bass. Use
  // the rounder square for these while the lead supplies the octave.
  if (bar === 1 && i % 16 >= 10) return pulse(name, length, square, 2, 3, 0.1);
  if (period(name) >= period('F4'))
    return pulse(name, length, bar < 10 ? square : quarter, 2, 3, 0.094);
  return pulse(
    name,
    length,
    bar < 10 ? quarter : square,
    bar < 10 ? 4 : 3,
    bar < 2 || length === 1 ? 3 : 5,
    length === 1 ? 0.1 : 0.18,
  );
}

function part(channel, instrument) {
  const notes = bars.flatMap((bar) => {
    const row = bar[channel].split(/\s+/);
    assert.equal(row.length, 16, bar[channel]);
    assert.notEqual(row[0], '-');
    return row;
  });
  return notes.map((name, i) => {
    if (name === '-') {
      assert.notEqual(notes[i - 1], '.');
      return [0, 0, 0, 0];
    }
    if (name === '.') {
      // Short notes expire on the length counter. A tie longer than
      // 250 ms cannot, so trigger a zero-volume envelope at the rest
      // without switching off the DAC. The next attack replaces it.
      if (notes[i - 1] === '-' && notes[i - 2] === '-') return [0x80, 0x08, 0, 0x80];
      return [0, 0, 0, 0];
    }
    let length = 1;
    while (notes[i + length] === '-') ++length;
    return instrument(name, length, i);
  });
}

const melody = part(0, lead);
const accompaniment = part(1, bass);
const basic = { '.': 'rest', C: 'crash', K: 'kickHat', S: 'backbeat', h: 'hat', r: 'snare' };
const drums = bars.flatMap(([, , pattern]) => {
  const part = [...pattern.replaceAll(' ', '')];
  assert.equal(part.length, 16, pattern);
  for (const name of part) assert(Object.hasOwn(basic, name), 'Unknown drum ' + name);
  return part.map((symbol) => basic[symbol]);
});

// tools/drums.py stores eight three-page hits, then a four-page roll.
// Trimming trailing silence here avoids both copying and playing it.
const bank = readFileSync('build/drums.bin');
const samples = { rest: [0, 0] };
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
for (const [i, name] of slots.entries()) {
  const page = i * 3;
  const size = name === 'roll' ? 1024 : 768;
  const bytes = bank.subarray(page * 256, page * 256 + size);
  const end = bytes.findLastIndex((x) => x !== 0x88) + 1;
  assert(end > 0 && end < bytes.length, 'Invalid tail on ' + name);
  samples[name] = [0x40 + page, Math.ceil(end / 16)];
}
for (const [name, positions] of Object.entries(drumParts)) {
  for (const i of positions) {
    assert(Object.hasOwn(samples, name) && i < steps);
    drums[i] = name;
  }
}

// The G rises from 784 to about 804 Hz. Change only NR13, without
// a new attack. The low byte stays in the same 256-period window.
for (const [j, hz] of [791, 798, 804].entries()) {
  const value = 2048 - Math.round(131072 / hz);
  assert.equal(value >> 8, period('G5') >> 8);
  melody[29 + j][2] = value & 255;
}

// CH4 adds only the bright attack missing above CH3's 4096 Hz limit.
// NR42 starts a closed hat at 3/15 and drops one step every 1/64 s.
// Crash accents last longer. Bare kicks, rolls and snares stay dry.
const hat = 0x31,
  crash = 0x43;
const cymbals = { hat, kickHat: hat, backbeat: hat, crash, flam: crash, snareCrash: crash };

assert.equal(time(steps), 10650, 'Revisit the loop correction in score.c');
// Skip empty rows without losing the elapsed time. The hardware handles
// gate lengths and envelopes by itself. A pitch bend is still a write.
const events = [];
for (let i = 0; i < steps; i++) {
  const pulse = melody[i],
    bass = accompaniment[i];
  const percussion = [...samples[drums[i]], cymbals[drums[i]] ?? 0];
  if ([...pulse, ...bass, ...percussion].some(Boolean)) events.push({ i, pulse, bass, percussion });
}
assert.equal(events[0].i, 0);
const rows = events.map(({ i, pulse, bass, percussion }, index) => {
  const delay = time(events[index + 1]?.i ?? steps) - time(i);
  assert(delay > 0 && delay < 256);
  return `    {${delay}, {${pulse.join(', ')}}, {${bass.join(', ')}}, ${percussion.join(', ')}},`;
});
writeFileSync('build/score.inc', rows.join('\n') + '\n');
