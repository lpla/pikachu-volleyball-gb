/* Join two matched SameBoy video streams at the native LCD rate, nearest
 * neighbour 4x. All audio comes from the CGB APU at 32768 Hz. The two
 * recordings are cut at the black transition after the menu selection. */
import { statSync, readFileSync as read, writeFileSync as write } from 'node:fs';
import { execFileSync as exec } from 'node:child_process';
const run = (args) =>
  exec('ffmpeg', ['-hide_banner', '-v', 'error', '-y', ...args], { stdio: 'inherit' });
const fps = '262144/4389',
  rate = 262144 / 4389,
  bytes = 160 * 144 * 4;
const input = (path, first = 0) => [
  '-f',
  'rawvideo',
  '-pix_fmt',
  'rgba',
  '-video_size',
  '160x144',
  '-framerate',
  fps,
  '-skip_initial_bytes',
  String(first * bytes),
  '-i',
  path + '.rgba',
];
const layout =
  '[0:v]scale=640:576:flags=neighbor,pad=656:576:0:0:color=0x141933[dm];[1:v]scale=640:576:flags=neighbor[co];[dm][co]hstack=inputs=2,setsar=1';
const still = (mode, t, name) =>
  run([
    ...input('build/dmg-' + mode, t),
    ...input('build/cgb-' + mode, t),
    '-filter_complex',
    layout,
    '-frames:v',
    '1',
    'build/' + name + '.png',
  ]);
still('opening', 583, 'title');
still('demo', 240, 'gameplay');
const checks = JSON.parse(read('build/checks.json', 'utf8'));
const cut = checks.opening[0].events[3];
const matchStart =
  9399 - checks.profiles.find((r) => r.model === 'dmg' && r.profile === 'demo').frames - 1;
const introEnd = cut - 8;
const samples = (n) => Math.round((32768 * n) / rate);
for (const model of ['dmg', 'cgb']) {
  const intro = read('build/' + model + '-opening.rgba');
  const play = read('build/' + model + '-demo.rgba');
  if (intro.length !== 1000 * bytes || play.length !== 1490 * bytes)
    throw Error('Use make capture to record both screens first');
  write(
    'build/' + model + '-both.rgba',
    Buffer.concat([intro.subarray(0, introEnd * bytes), play.subarray(matchStart * bytes)]),
  );
}
const start = read('build/cgb-opening.pcm'),
  match = read('build/cgb-demo.pcm');
// Work backwards from the last normal VBlank to exclude time spent with LCD off.
const nIntro = samples(introEnd),
  nMatch = samples(1490 - matchStart);
const first = start.length - 4 * samples(1000);
const pcm = Buffer.concat([start.subarray(first, first + 4 * nIntro), match.subarray(-4 * nMatch)]);
if (pcm.length !== (nIntro + nMatch) * 4) throw Error('Audio and video cut mismatch');
write('build/both.pcm', pcm);
const frames = statSync('build/dmg-both.rgba').size / bytes;
const length = frames / rate;
run([
  ...input('build/dmg-both'),
  ...input('build/cgb-both'),
  '-f',
  's16le',
  '-ar',
  '32768',
  '-ac',
  '2',
  '-i',
  'build/both.pcm',
  '-filter_complex',
  layout + '[v];[2:a]volume=9dB,afade=out:st=' + (length - 0.18) + ':d=0.18[a]',
  '-map',
  '[v]',
  '-map',
  '[a]',
  '-c:v',
  'libx264',
  '-threads',
  '3',
  '-preset',
  'veryfast',
  '-crf',
  '12',
  '-pix_fmt',
  'yuv420p',
  '-c:a',
  'aac',
  '-b:a',
  '128k',
  '-ar',
  '48000',
  '-movflags',
  '+faststart',
  '-metadata',
  'title=Pikachu Volleyball GB | Game Boy and Game Boy Color',
  'build/gameplay.mp4',
]);
console.log('gameplay.mp4', frames, 'LCD frames at', rate, 'Hz');
