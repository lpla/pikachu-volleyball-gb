// Resample at build time so the cartridge never decodes MP3 or WAV. Effect order follows
// assets_path.js and physics.h.
import { writeFileSync as write } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { BANK_BYTES, PACKET_BYTES, REGIONS, SAMPLE_RATE, regionBuffer } from './layout.mjs';
import { encodeWave } from './pcm.mjs';

const base = process.argv[2] + '/src/resources/assets/sounds/';
function wave(file) {
  const raw = execFileSync(
    'ffmpeg',
    ['-v', 'error', '-i', base + file, '-ac', '1', '-ar', String(SAMPLE_RATE), '-f', 's16le', '-'],
    { maxBuffer: 2 << 20 },
  );
  const samples = new Int16Array(raw.length / 2);
  for (let i = 0; i < samples.length; i++) samples[i] = raw.readInt16LE(2 * i);
  return samples;
}

const pcm = regionBuffer('audio');
const music = encodeWave(wave('bgm.mp3'), 'music');
const musicSpace = 21 * BANK_BYTES;
if (music.length > musicSpace) throw Error('Music exceeds the allocated banks');
pcm.set(music);

// Entry zero means silence. Each effect has a length in packets, a local address in the
// ROM window and an MBC5 bank number.
const pointers = [0x4000],
  banks = [REGIONS.audio.first],
  lengths = [0];
// Each effect bank has matching 8 KiB halves. Selecting address bit 13
// gives the same packet at full resolution when the effect plays alone.
const halfBank = BANK_BYTES / 2;
let offset = musicSpace;
for (let id = 140; id <= 146; id++) {
  const samples = wave('WAVE' + id + '_1.wav');
  const bytes = encodeWave(samples, 'mixed');
  if (bytes.length > halfBank) throw Error('Effect exceeds half a bank ' + id);
  if ((offset % BANK_BYTES) + bytes.length > halfBank)
    offset = Math.ceil(offset / BANK_BYTES) * BANK_BYTES;
  if (offset + halfBank + bytes.length > pcm.length) throw Error('Effect banks exhausted');
  pcm.set(encodeWave(samples, 'solo'), offset + halfBank);
  pointers.push(0x4000 + (offset % BANK_BYTES));
  banks.push(REGIONS.audio.first + Math.floor(offset / BANK_BYTES));
  lengths.push(bytes.length / PACKET_BYTES);
  pcm.set(bytes, offset);
  offset += bytes.length;
}

write('build/audio.bin', pcm);
write(
  'build/audio.h',
  [
    '#define MUSIC_PACKETS_ASM ' + music.length / PACKET_BYTES,
    'static const uint16_t fx_ptr[]={' + pointers + '};',
    'static const uint8_t fx_bank[]={' + banks + '};',
    'static const uint16_t fx_length[]={' + lengths + '};',
    '',
  ].join('\n'),
);
console.log(
  'Audio ' +
    SAMPLE_RATE +
    ' Hz, music packets ' +
    music.length / PACKET_BYTES +
    ', sfx ' +
    lengths.slice(1).join('/'),
);
