/* Import physics.js into an isolated folder. Two extra exports expose the internal
 * predictors without reimplementing the original rules.
 *
 * Without a trace, generate full matches and isolated net cases. With a trace, replay
 * cartridge commands. N starts a match, S serves, W records a winner, T advances one tick
 * with two controllers. The output fields follow tests/record.h. */
import { readFileSync as read, writeFileSync as write, mkdirSync } from 'node:fs';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
import { spawnSync } from 'node:child_process';
const base = process.argv[2] + '/src/resources/js/';
const dir = resolve('build/ref');
mkdirSync(dir, { recursive: true });
write(dir + '/package.json', '{"type":"module"}');
write(dir + '/rand.js', read(base + 'rand.js'));
write(
  dir + '/physics.js',
  read(base + 'physics.js', 'utf8') +
    '\nexport {calculateExpectedLandingPointXFor as landing,expectedLandingPointXWhenPowerHit as smash};\n',
);
const { setCustomRng } = await import(pathToFileURL(dir + '/rand.js'));
const { PikaPhysics, PikaUserInput, landing, smash } = await import(
  pathToFileURL(dir + '/physics.js')
);
let seed, game;
// The 16-bit xorshift matches random15 in src/physics.c. rand.js multiplies by 32768 and
// truncates.
setCustomRng(() => {
  seed ^= seed << 7;
  seed &= 65535;
  seed ^= seed >> 9;
  seed ^= seed << 8;
  seed &= 65535;
  return (seed >> 1) / 32768;
});
const user = () => new PikaUserInput();
const player = (p, i) => [
  p.x,
  p.y,
  p.yVelocity,
  p.divingDirection,
  p.lyingDownDurationLeft,
  p.normalStatusArmSwingDirection,
  +p.isCollisionWithBallHappened,
  p.state,
  p.frameNumber,
  p.delayBeforeNextFrame,
  p.computerBoldness,
  p.computerWhereToStandBy,
  +p.gameEnded,
  +p.isWinner,
  i.xDirection,
  i.yDirection,
  i.powerHit,
];
const names = 'floor x vy land prev older fx vx y py oy spin rot power radius fy'.split(' ');
for (let side of ['P1', 'P2'])
  for (let k of 'x y vy dive rest swing touch state frame delay bold stand ended won inX inY hit'.split(
    ' ',
  ))
    names.push(side + '.' + k);
names.push('rng', 'voice', 'impact');

// playSoundEffect() consumes independent JS flags. The cartridge can start
// one voice and one impact per tick. Resolve simultaneous requests in
// physics order, then clear every flag, including the ones that lost.
const sounds = { cheer: 1, hit: 2, jump: 3, smash: 6, floor: 7 }; // physics.h
function soundEvents() {
  let voice = 0;
  for (const { sound } of [game.player1, game.player2]) {
    if (sound.chu) voice = sounds.jump;
    if (sound.pika) voice = sounds.hit;
    if (sound.pipikachu) voice = sounds.cheer;
    sound.chu = sound.pika = sound.pipikachu = false;
  }
  const { sound } = game.ball;
  const impact = sound.powerHit ? sounds.smash : sound.ballTouchesGround ? sounds.floor : 0;
  sound.powerHit = sound.ballTouchesGround = false;
  return [voice, impact];
}

let steps = 0,
  landings = 0,
  smashes = 0,
  ground = 0;
function play(a, b) {
  const floor = game.runEngineForNextFrame([a, b]);
  const q = game.ball;
  const out = [
    +floor,
    q.x,
    q.yVelocity,
    q.expectedLandingPointX,
    q.previousX,
    q.previousPreviousX,
    q.punchEffectX,
    q.xVelocity,
    q.y,
    q.previousY,
    q.previousPreviousY,
    q.fineRotation,
    q.rotation,
    +q.isPowerHit,
    q.punchEffectRadius,
    q.punchEffectY,
    ...player(game.player1, a),
    ...player(game.player2, b),
    seed,
    ...soundEvents(),
  ].join(' ');
  steps++;
  if (floor) ground++;
  if (q.isPowerHit && q.punchEffectRadius === 20 && !floor) smashes++;
  if (q.punchEffectRadius > 0) q.punchEffectRadius -= 2;
  return [out, floor];
}
const start = (m, s) => {
  seed = s;
  game = new PikaPhysics(!!(m & 1), !!(m & 2));
};
function serve(r) {
  game.player1.initializeForNewRound();
  game.player2.initializeForNewRound();
  game.ball.initializeForNewRound(!!r);
}
function end(r) {
  game.player1.gameEnded = game.player2.gameEnded = true;
  game.player1.isWinner = !r;
  game.player2.isWinner = !!r;
}
const input = (x, y, h) => Object.assign(user(), { xDirection: x, yDirection: y, powerHit: h });
function compare(i, a, b) {
  if (a === b) return;
  const v = a.split(' '),
    w = (b ?? '').split(' ');
  throw Error(
    'Mismatch at ' +
      i +
      ' ' +
      names
        .map((n, k) => (v[k] === w[k] ? '' : n + ' JS=' + v[k] + ' GB=' + w[k]))
        .filter(Boolean)
        .join(', ') +
      '\n' +
      a +
      '\n' +
      b,
  );
}
if (process.argv[3]) {
  // Recompute the CPU inputs independently and compare them to the trace.
  const lines = read(process.argv[3], 'utf8').trim().split('\n');
  for (let i = 0; i < lines.length; i++) {
    const [op, ...vals] = lines[i].split(' ');
    const v = vals.map(Number);
    if (op === 'N') start(...v);
    else if (op === 'S') serve(v[0]);
    else if (op === 'W') end(v[0]);
    else if (op === 'T') {
      const [a] = play(input(...v.slice(0, 3)), input(...v.slice(3, 6)));
      compare(i, a, vals.slice(6).join(' '));
    } else throw Error(lines[i]);
  }
  if (!steps) throw Error('No steps captured');
} else {
  // A separate generator drives the test inputs. Its state never enters the sequence of
  // decisions within the match.
  let source = 21509;
  const rand = (n) => {
    source = (Math.imul(1664525, source) + 1013904223) >>> 0;
    return (source >>> 8) % n;
  };
  let cmd = '',
    expected = [],
    paths = [];
  function check() {
    for (const exe of ['host', 'host-fast']) {
      const job = spawnSync('./build/' + exe, [], {
        input: cmd,
        encoding: 'utf8',
        maxBuffer: 24e6,
      });
      if (job.status !== 0) throw Error(job.stderr);
      const output = job.stdout.trim().split('\n');
      if (output.length !== expected.length) throw Error('Unexpected trace length for ' + exe);
      expected.forEach((s, i) => compare(exe + ' ' + i + ' ' + (paths[i] || ''), s, output[i]));
    }
    cmd = '';
    expected = [];
    paths = [];
  }
  for (let m of [3, 0, 1, 2]) {
    for (let test = 0; test < 4; test++) {
      const init = 1 + rand(65535);
      start(m, init);
      cmd += '0 ' + m + ' ' + init + ' 0 0 0 0\n';
      let a, b;
      for (let i = 0; i < 12500; i++) {
        if (i % 7 === 0) {
          a = rand(3) - 1;
          b = rand(3) - 1;
        }
        const inputs = [
          a,
          rand(9) === 0 ? -1 : rand(3) === 0 ? 1 : 0,
          +(rand(7) === 0),
          b,
          rand(4) - 1,
          +(rand(6) === 0),
        ];
        if (inputs[4] > 1) inputs[4] = 0;
        cmd += '2 ' + inputs.join(' ') + '\n';
        const [trace, floor] = play(input(...inputs.slice(0, 3)), input(...inputs.slice(3)));
        expected.push(trace);
        if (i === 12400) {
          end(1);
          cmd += '3 1 0 0 0 0 0\n';
        }
        if (floor && i < 12400 && rand(3)) {
          const r = +(game.ball.x < 216);
          serve(r);
          cmd += '1 ' + r + ' 0 0 0 0 0\n';
        }
      }
      check();
    }
  }
  // Put one sample in four on a net or floor boundary. Alternate the ordinary and
  // hypothetical smash predictors.
  for (let i = 0; i < 50000; i++) {
    const x = 20 + rand(413),
      y = i % 4 ? rand(253) : [176, 177, 191, 192, 193, 252][rand(6)];
    let vx = rand(41) - 20,
      vy = rand(119) - 59,
      p = i % 2,
      result;
    const q = { x, y, xVelocity: vx, yVelocity: vy };
    if (p) {
      const h = rand(2),
        k = rand(3) - 1;
      vx = (x < 216 ? 1 : -1) * 10 * (h + 1);
      vy = 2 * Math.abs(vy) * k;
      result = smash(h, k, q);
    } else {
      landing(q);
      result = q.expectedLandingPointX;
    }
    const row = [4, x, y, vx, vy, p, 0].join(' ');
    cmd += row + '\n';
    paths.push(row);
    expected.push(String(result));
    landings++;
    if (expected.length >= 10000) check();
  }
}
console.log(JSON.stringify({ steps, ground, smashes, landings, errors: 0 }));
