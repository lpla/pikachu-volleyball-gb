// Build the tables consumed by _fast_shot in src/predict.s. See tests/lookup.c for the
// same reader in portable C. Keep all coordinates and velocities in physics.js units.
import { writeFileSync } from 'node:fs';
import { BANK_BYTES, regionBuffer } from './layout.mjs';

const FLOOR = 252,
  NET_TOP = 176,
  NET_LEFT = 192,
  NET_RIGHT = 240;
const LEFT_WALL = 20,
  RIGHT_WALL = 432,
  NET_X = 216;
const vertical = regionBuffer('flight');
const shots = regionBuffer('shots');

// First height at which the ball descends within reach of the net. The axes evolve
// independently until that point. A height of 255 marks the floor. Smash velocities are
// even. Reserving 256 heights per velocity lets the page index occupy the high byte of
// HL.
function writeVerticalPaths() {
  for (let vy = -80; vy <= 78; vy += 2) {
    const row = (vy + 80) / 2;
    const bank = Math.floor(row / 20);
    const page = row % 20;
    for (let startY = 0; startY <= FLOOR; startY++) {
      let time = 0,
        y = startY,
        dy = vy;
      while (y <= NET_TOP || dy <= 0) {
        if (y + dy < 0) dy = 1;
        y += dy++;
        time++;
        if (y > FLOOR) {
          y = 255;
          break;
        }
      }
      if (time >= 64 || dy > 255) throw Error('Vertical path exceeds table bounds');
      vertical.set([time, y, dy], bank * BANK_BYTES + (page * 256 + startY) * 3);
    }
  }
}

function reflect(x, dx) {
  return x + dx < LEFT_WALL || x + dx > RIGHT_WALL ? -dx : dx;
}

// expectedLandingPointXWhenPowerHit (FUN_00402870). A hypothetical smash treats the
// entire post as a top hit. It deliberately differs from the real ball.
function distanceAfterNet(x, y, dx, dy) {
  const origin = x;
  for (let step = 0; step < 1000; step++) {
    dx = reflect(x, dx);
    if (y + dy < 0) dy = 1;
    if (x >= NET_LEFT && x <= NET_RIGHT && y > NET_TOP && dy > 0) dy = -dy;
    y += dy;
    if (y > FLOOR) return (x - origin) / 10;
    x += dx;
    dy++;
  }
  throw Error('Net bounce exceeds the prediction limit');
}

function writeNetBounces() {
  // One bank per vertical speed. Each of four 4 KiB quadrants contains 49 columns at an
  // 80-byte stride, with 76 useful entries.
  for (let dy = 1; dy <= 24; dy++) {
    for (const [group, dx] of [10, -10, 20, -20].entries()) {
      const start = (dy - 1) * BANK_BYTES + group * 4096;
      for (let x = NET_LEFT; x <= NET_RIGHT; x++) {
        for (let y = NET_TOP + 1; y <= FLOOR; y++) {
          const distance = distanceAfterNet(x, y, dx, dy);
          if (!Number.isInteger(distance)) throw Error('Unrepresentable landing offset');
          shots.writeInt8(distance, start + (x - NET_LEFT) * 80 + y - (NET_TOP + 1));
        }
      }
    }
  }
}

function writeHorizontalPaths() {
  for (const speed of [10, 20]) {
    const bank = speed === 10 ? 24 : 28;
    for (let origin = LEFT_WALL; origin <= RIGHT_WALL; origin++) {
      let x = origin,
        dx = x < NET_X ? speed : -speed;
      // Save X before moving and the direction after testing the wall. Bit 9 ($200) is
      // clear in every valid position from 20 to 432.
      for (let step = 0; step < 64; step++) {
        dx = reflect(x, dx);
        shots.writeUInt16LE(x | (dx < 0 ? 0x200 : 0), bank * BANK_BYTES + origin * 128 + 2 * step);
        x += dx;
      }
    }
  }
}

writeVerticalPaths();
writeNetBounces();
writeHorizontalPaths();
writeFileSync('build/flight.bin', vertical);
writeFileSync('build/shots.bin', shots);
