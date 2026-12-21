// Run cloudAndWaveEngine without PixiJS or the match RNG. Compare height, velocity and
// the mapping to three cloud sizes and nine wave patterns.
import { readFileSync as read, writeFileSync as write, mkdirSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import assert from 'node:assert/strict';

const source = process.argv[2] + '/src/resources/js/';
const dir = 'build/coast-ref/';
mkdirSync(dir, { recursive: true });
write(dir + 'package.json', '{"type":"module"}');
for (const file of ['cloud_and_wave.js', 'rand.js']) write(dir + file, read(source + file));

const { setCustomRng } = await import('../' + dir + 'rand.js');
const { Wave, Cloud, cloudAndWaveEngine } = await import('../' + dir + 'cloud_and_wave.js');
let seed = 17;
// Extra calls for clouds and foam must leave the controlled seed alone. Keep clouds on
// screen and use the first one's size as the phase reference.
setCustomRng(() => seed / 32768);
const clouds = Array.from({ length: 10 }, () => new Cloud());
const wave = new Wave();
clouds[0].sizeDiffTurnNumber = 0;
const rows = execFileSync('build/coast', { encoding: 'utf8' }).trim().split('\n');
assert.equal(rows.length, 8192);
let resets = 0;
for (const [step, row] of rows.entries()) {
  if (wave.verticalCoord === 0 && wave.verticalCoordVelocity < 0) {
    seed = (seed * 5 + 1) & 255;
    ++resets;
  }
  for (const cloud of clouds) cloud.topLeftPointX = 0;
  cloudAndWaveEngine(clouds, wave);
  // JavaScript preserves negative zero in -(rand()%40). C integers have a single zero.
  const height = wave.verticalCoord + 0;
  const size = clouds[0].sizeDiff;
  assert.deepEqual(
    row.split(' ').map(Number),
    [
      height,
      wave.verticalCoordVelocity,
      Math.floor(size / 2),
      Math.round(Math.max(0, height) / 4),
      seed,
    ],
    'Scenery tick ' + (step + 1),
  );
}
console.log('OK | cloudAndWaveEngine, ' + rows.length + ' ticks and ' + resets + ' wave resets');
