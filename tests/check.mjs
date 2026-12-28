/* Boot the cartridge and drive the controls. In two-player tests, connect the serial lines
 * one bit at a time. */
import { readFileSync as read, writeFileSync as write, existsSync } from 'node:fs';
import { execFileSync as exec } from 'node:child_process';
import { languages } from '../tools/languages.mjs';
import { createHash } from 'node:crypto';
import { strict as assert } from 'node:assert';
const [ref, same, ...flags] = process.argv.slice(2);
const rom = 'build/PikaVolley.gb',
  noi = 'build/base.noi';
const boot = (model) => same + '/build/bin/BootROMs/' + model + '_boot.bin';
// The header must support both models without battery-backed storage.
const cart = read(rom);
assert.equal(cart.length, 2097152);
assert.equal(cart[0x143], 128);
assert.equal(cart[0x147], 25);
assert.equal(cart[0x148], 6);
assert.equal(
  cart[0x14d],
  cart.subarray(0x134, 0x14d).reduce((a, n) => (a - n - 1) & 255, 0),
);
assert.equal(
  cart.readUInt16BE(0x14e),
  (cart.reduce((a, n) => a + n, 0) - cart[334] - cart[335]) & 65535,
);
const hash = (data) => createHash('sha256').update(data).digest('hex');
const result = {
  rom_sha256: hash(cart),
  clock: 4194304,
  cycles_per_frame: 70224,
  profiles: [],
  links: [],
};
const runner = (cmd, args) =>
  exec(cmd, args, { encoding: 'utf8', timeout: 450000, maxBuffer: 1600000 });
const compare = (file) => JSON.parse(runner(process.execPath, ['tests/oracle.mjs', ref, file]));
// Each CSV records every refresh, even those with no physics tick. Timing only simulation
// ticks would miss deferred VRAM transfers.
function readTiming(path) {
  const [header, ...lines] = read(path + '.csv', 'utf8')
    .trim()
    .split('\n');
  const fields = header.split(',');
  return lines.map((l) => Object.fromEntries(l.split(',').map((x, i) => [fields[i], Number(x)])));
}

// Capture only the default language for the optional gameplay video.
// All the other scenarios share the same ROM, boot ROM and input runner.
function play(path, model, sequence, frames, capture = 0, argument = 0, offset = 0) {
  const file = path + '.log';
  if (!flags.includes('--summarize')) {
    const log = runner('build/sameboy', [
      rom,
      noi,
      boot(model),
      model,
      sequence,
      frames,
      path,
      capture,
      argument,
      ...(offset ? [offset] : []),
      ...flags.filter((option) => option === '--gb'),
    ]);
    console.log(log.trim());
    write(file, log);
  }
  return read(file, 'utf8');
}

// A 70,224-cycle refresh advances a 16,384-cycle timer by 4,688
// cycles modulo its period. Seven starts span nearly two full periods.
// Compare the whole rally so a change of seed cannot look like a win.
if (flags.includes('--phase')) {
  let reference;
  for (const model of ['dmg', 'cgb']) {
    for (let delay = 0; delay < 7; delay++) {
      const path = 'build/' + model + '-phase-' + delay;
      const log = play(path, model, 7, 1740, 0, 129, delay);
      assert(log.includes('misses=0') && log.includes('late=0'));
      const trace = read(path + '.trace');
      reference ??= trace;
      assert(trace.equals(reference), 'Rally changed at ' + path);
      const rows = readTiming(path);
      assert(
        rows.every(
          (r, i) => r.audio === 0 && r.frame === i + 1 && r.elapsed < result.cycles_per_frame,
        ),
      );
      const worst = rows.reduce((a, b) => (a.elapsed > b.elapsed ? a : b));
      console.log(model, 'delay', delay, 'peak', worst.elapsed, 'frame', worst.frame);
    }
  }
  process.exit(0);
}

// A missed refresh shifts subsequent frame numbers. Identify the play
// by its physics tick, which the JS oracle can reproduce independently.
// Wait times are counted from the final move to Classic on the title.
if (flags.includes('--stress')) {
  const track = flags.includes('--gb') ? 1 : 0;
  const suffix = ['-stress-', '-gb-stress-'][track];
  for (const [mode, wait, seed, frames, ticks] of [
    [7, 345, 17147, 3148, [1304]],
    [7, 417, 29603, 4556, [1975]],
    [7, 232, 63133, 14186, [4611, 6905]],
    [8, 115, 42893, 6014, [2859]],
    [7, 245, 65383, 5361, [2466]],
    // Two players choosing at once, long ordinary flights and a late net bounce.
    [7, 129, 45315, 1740, [713]],
    [7, 102, 40643, 4210, [1955]],
    [7, 7, 24209, 5970, [2857, 2891]],
  ]) {
    let previous;
    for (const model of ['dmg', 'cgb']) {
      const path = 'build/' + model + suffix + wait;
      const log = play(path, model, mode, frames, 0, wait);
      assert(log.includes('misses=0') && log.includes('late=0'));
      const trace = read(path + '.trace');
      const mask = mode === 7 ? 3 : 2;
      assert.equal(trace.toString('ascii', 0, trace.indexOf(10)), 'N ' + mask + ' ' + seed);
      if (previous) assert(previous.equals(trace), 'Different rally on Color');
      previous = trace;
      const rows = readTiming(path);
      assert(rows.every((r) => r.hz === 30 && !r.goal && r.audio === track && r.cpu === mask));
      assert(rows.every((r, i) => r.frame === i + 1 && r.elapsed < result.cycles_per_frame));
      const plays = rows.filter((r) => r.tick);
      assert.equal(compare(path + '.trace').steps, plays.length);
      for (const tick of ticks) {
        const sample = plays[tick - 1];
        console.log(
          model,
          'menu wait',
          wait,
          'tick',
          tick,
          'elapsed',
          sample.elapsed,
          'physics',
          sample.physics,
        );
      }
    }
  }
  process.exit(0);
}

let stats = [];
for (const [profile, mode, count, hz, mask, goal] of [
  // The buttons repeat by LCD frame. Leave time to reach 15 after the shorter fade.
  ['left', 0, 5750, 25, 2, 15],
  ['slow', 2, 4599, 20, 2, 15],
  ['demo', 1, 9399, 30, 3, 15],
]) {
  let paired;
  for (const model of ['dmg', 'cgb']) {
    const path = 'build/' + model + '-' + profile;
    const capture = flags.includes('--capture') && mode === 1 ? 1490 : 0;
    // The long exhibition enters through the real idle timeout. Its
    // counter is disabled by the test only after reaching the court.
    const logdata = play(path, model, mode, count + (mode === 1 ? 538 : 0), capture);
    const file = path + '.trace';
    const records = read(file);
    if (paired) assert(paired.equals(records), 'DMG/CGB trace mismatch, ' + profile);
    paired = records;
    const comp = compare(file);
    const rows = readTiming(path);
    const ticks = rows.filter((r) => r.tick);
    const elapsed = rows.map((r) => r.elapsed).sort((a, b) => a - b);
    const t = ticks.map((r) => r.elapsed).sort((a, b) => a - b);
    const physics = ticks.map((r) => r.physics).sort((a, b) => a - b);
    const quant = (a, p) => a[Math.ceil(p * a.length) - 1];
    const max = elapsed.at(-1),
      misses = elapsed.filter((x) => x >= 70224).length;
    assert(
      rows.length > count * 0.96 &&
        rows.every((r) => r.audio === 0 && r.hz === hz && r.goal === goal && r.cpu === mask),
    );
    assert.equal(comp.steps, ticks.length);
    assert.equal(misses, 0);
    assert.equal(rows[0].frame, 1);
    assert(
      rows.every((r, i) => i === 0 || rows[i - 1].frame === r.frame - 1),
      'Skipped VBlank',
    );
    assert(rows.some((r) => r.left + r.right > 0) && comp.ground > 0);
    if (mode === 0) assert(rows.some((r) => r.ended === 1 && Math.max(r.left, r.right) === goal));
    const paused = rows.filter((r) => r.paused);
    if (mask !== 3) assert(paused.length === 53 && paused.every((r) => !r.tick));
    const first = ticks[0].frame;
    assert.equal(first, Math.ceil((72 * 262144) / (4389 * hz)));
    // round() performs the final slow-motion step itself. Count only
    // afterEndOfRound() before the 30-tick READY phase.
    const breaks = rows.filter((r, i) => r.intermission && !rows[i - 1]?.intermission);
    assert(breaks.length && breaks.every((r) => r.tick && r.intermission === 5));
    const last = rows.at(-1);
    const summary = {
      model,
      profile,
      hz,
      goal,
      frames: rows.length,
      ...comp,
      first_tick: first,
      pause: paused.length,
      score: [last.left, last.right],
      p99_ticks: quant(t, 0.99),
      peak_physics: physics.at(-1),
      peak_total: max,
      peak_percent: +((max * 100) / 70224).toFixed(2),
      spare: 70224 - max,
      misses,
      trace_sha256: hash(records),
    };
    assert(logdata.includes('cgb=' + (model === 'cgb' ? 1 : 0) + ' double=0'));
    const obj = logdata.match(/OAM=(\d+) line=(\d+)/),
      audio = logdata.match(/Events voice=(\d+) impact=(\d+) simultaneous=(\d+)/);
    summary.objects = +obj[1];
    summary.max_scanline = +obj[2];
    summary.voices = +audio[1];
    summary.impacts = +audio[2];
    summary.simultaneous_events = +audio[3];
    assert(
      summary.voices && summary.impacts && summary.objects <= 40 && summary.max_scanline <= 10,
    );
    const scroll = logdata.match(/Scroll writes=(\d+) late=(\d+) max_lines=(\d+)/);
    summary.scroll_writes = +scroll[1];
    summary.late_scroll = +scroll[2];
    summary.max_line_delay = +scroll[3];
    assert(summary.scroll_writes >= 4 * rows.length && summary.late_scroll === 0);
    summary.cycles = elapsed.reduce((sum, n) => sum + n, 0);
    summary.mean_cycles = +(summary.cycles / rows.length).toFixed(2);
    summary.beach_pending_max = Number(logdata.match(/Beach pending=(\d+)/)[1]);
    assert(summary.beach_pending_max <= 6, 'Scenery upload stalled');
    result.profiles.push(summary);
    stats.push(...elapsed);
    console.log(model, profile, summary.frames, 'frames,', comp.steps, 'steps, peak', max);
  }
}
// Show the studio mark, animate the title, select 2P then 1P and fade out. Distinct
// captures ensure a permanently blank display cannot pass.
result.opening = [];
let openingTrace;
for (const [id, lang] of languages.entries()) {
  for (const model of ['dmg', 'cgb']) {
    const path = 'build/' + model + '-opening' + (id ? '-' + lang.code : '');
    // Count all VBlanks, including the black frames for copying each
    // scene. Color also streams the map attributes. Keep 271 complete
    // court refreshes and the final VBlank on both.
    const entrance = model === 'dmg' ? [398, 575, 700, 757] : [399, 577, 702, 761];
    const arrival = entrance[3];
    const capture = !id && flags.includes('--capture') ? 1000 : 0;
    const log = play(path, model, 4, arrival + 272, capture, id);
    const trace = read(path + '.trace');
    if (!openingTrace) openingTrace = trace;
    assert(trace.equals(openingTrace), 'Opening changed the rally in ' + path);
    const events = log
      .match(/Opening VBlanks (\d+) (\d+) (\d+) (\d+)/)
      .slice(1)
      .map(Number);
    const tasks = log
      .match(/Front tasks=(\d+) peak=(\d+) gaps=(\d+)/)
      .slice(1)
      .map(Number);
    assert.deepEqual(events, entrance);
    assert(tasks[0] === 733 && tasks[1] < 70224 && tasks[2] === 0);
    const comp = compare(path + '.trace');
    const images = ['studio', 'slide', 'main', 'link'].map((t) =>
      hash(read(path + '-' + t + '.ppm')),
    );
    assert.equal(new Set(images).size, 4);
    result.opening.push({
      model,
      language: lang.code,
      events,
      front_frames: tasks[0],
      peak: tasks[1],
      gaps: tasks[2],
      image_hashes: images,
      ...comp,
    });
  }
}

// Use physical button sequences to select each language, edit settings
// and start a match. Only the presentation should differ.
let firstRally;
for (const model of ['dmg', 'cgb']) {
  const titles = new Set(),
    settings = new Set();
  for (const [id, lang] of languages.entries()) {
    const path = 'build/' + model + '-' + lang.code;
    const log = play(path, model, 6, 395, 0, id);
    assert(log.includes('misses=0'));
    const trace = read(path + '.trace');
    if (!firstRally) firstRally = trace;
    assert(trace.equals(firstRally), 'Language changed the rally in ' + path);
    titles.add(hash(read(path + '-front.ppm')));
    settings.add(hash(read(path + '-options.ppm')));
  }
  assert.equal(titles.size, languages.length);
  assert.equal(settings.size, languages.length);
  console.log(model, languages.length, 'languages, identical rally');
}
// Count each pair once. Link tests and single-system timing cover different workloads.
function linked(a, b, finish = false) {
  const path = finish ? 'build/finish' : 'build/' + a + '-' + b;
  if (!flags.includes('--summarize')) {
    const args = [rom, noi, boot(a), boot(b), a, b, finish ? 8000 : 2200, path];
    if (finish) args.push('--finish');
    const log = runner('build/cable', args);
    console.log(log.trim());
    write(path + '.log', log);
  }
  const first = path + '1.trace',
    second = path + '2.trace';
  assert(read(first).equals(read(second)), 'Link out of sync');
  const comp = compare(first);
  assert(comp.steps > 300);
  const link = { p1: a, p2: b, ...comp, trace_sha256: hash(read(first)) };
  if (finish) {
    const log = read(path + '.log', 'utf8');
    const returns = [...log.matchAll(/returned_after=(\d+)/g)].map((m) => Number(m[1]));
    assert(
      returns.length === 2 && returns[0] === returns[1] && returns[0] >= 75 && returns[0] <= 80,
    );
    link.returned_after = returns[0];
  }
  return link;
}
for (const [a, b] of [
  ['dmg', 'cgb'],
  ['cgb', 'dmg'],
])
  result.links.push(linked(a, b));
result.finish_by_p2 = linked('dmg', 'cgb', true);
result.total = {
  frames: stats.length,
  peak: Math.max(...stats),
  steps: result.profiles.reduce((s, p) => s + p.steps, 0),
  link_steps: result.links.reduce((s, p) => s + p.steps, 0) + result.finish_by_p2.steps,
};
if (existsSync('build/host') && existsSync('build/host-fast'))
  result.host = JSON.parse(runner(process.execPath, ['tests/oracle.mjs', ref]));
console.log(result.total);
write('build/checks.json', JSON.stringify(result, null, 2) + '\n');
