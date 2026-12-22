// Inspect the sample data using the same address tables as the cartridge.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { BANK_BYTES, REGIONS, PACKET_BYTES } from '../tools/layout.mjs';

const header = readFileSync('native/audio.h', 'utf8');
const table = (name) =>
  header
    .match(new RegExp(name + '\\[\\]=\\{([^}]+)'))[1]
    .split(',')
    .map(Number);
const pointers = table('fx_ptr'),
  ends = table('fx_end_page'),
  banks = table('fx_bank');
const audio = readFileSync('native/audio.bin');
assert.equal(audio.length, REGIONS.audio.count * BANK_BYTES);
export function effect(id) {
  const offset = pointers[id] - 0x4000;
  const size = ends[id] * 256 - pointers[id];
  assert(offset >= 0 && offset % PACKET_BYTES === 0);
  assert(size > 0 && offset + size <= BANK_BYTES / 2);
  const pos = (banks[id] - REGIONS.audio.first) * BANK_BYTES + offset;
  const solo = pos + BANK_BYTES / 2;
  assert(pos >= 0 && solo + size <= audio.length);
  return { mixed: audio.subarray(pos, pos + size), solo: audio.subarray(solo, solo + size) };
}
