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
// Put the unused bytes before the song. The final packet now ends at
// $7fff, so the timer only checks for a loop when it changes banks.
const start = musicSpace - music.length;
pcm.set(music, start);

// Entry zero means silence. Each live effect has a local address in the
// ROM window, an MBC5 bank and the first page after the last packet.
const pointers = [0],
  banks = [REGIONS.audio.first],
  ends = [0];
// Each effect bank has matching 8 KiB halves. Selecting address bit 13
// gives the same packet at full resolution when the effect plays alone.
const halfBank = BANK_BYTES / 2;
let offset = musicSpace;
for (let id = 140; id <= 146; id++) {
  const samples = wave('WAVE' + id + '_1.wav');
  const bytes = encodeWave(samples, 'mixed');
  if (bytes.length > halfBank) throw Error('Effect exceeds half a bank ' + id);
  // Align the *end*, not the start. In the timer only the packet
  // crossing a 256-byte boundary can be the last one. At most 240
  // bytes of padding precede any effect and both copies stay aligned.
  const space = Math.ceil(bytes.length / 256) * 256;
  if ((offset % BANK_BYTES) + space > halfBank)
    offset = Math.ceil(offset / BANK_BYTES) * BANK_BYTES;
  offset += space - bytes.length;
  if (offset + halfBank + bytes.length > pcm.length) throw Error('Effect banks exhausted');
  pcm.set(encodeWave(samples, 'solo'), offset + halfBank);
  pointers.push(0x4000 + (offset % BANK_BYTES));
  banks.push(REGIONS.audio.first + Math.floor(offset / BANK_BYTES));
  ends.push((0x4000 + (offset % BANK_BYTES) + bytes.length) / 256);
  pcm.set(bytes, offset);
  offset += bytes.length;
}

write('build/audio.bin', pcm);
write(
  'build/audio.h',
  [
    '#define MUSIC_FIRST_BANK ' + (REGIONS.audio.first + Math.floor(start / BANK_BYTES)),
    '#define MUSIC_END_BANK ' + (REGIONS.audio.first + musicSpace / BANK_BYTES),
    '#define MUSIC_START ' + (0x4000 + (start % BANK_BYTES)),
    'static const uint16_t fx_ptr[]={' + pointers + '};',
    'static const uint8_t fx_bank[]={' + banks + '};',
    'static const uint8_t fx_end_page[]={' + ends + '};',
    '',
  ].join('\n'),
);
console.log(
  'Audio ' +
    SAMPLE_RATE +
    ' Hz, music packets ' +
    music.length / PACKET_BYTES +
    ', sfx ' +
    ends
      .slice(1)
      .map((page, i) => (page * 256 - pointers[i + 1]) / PACKET_BYTES)
      .join('/'),
);
