// Read the source atlas once and return a sampler. Tools that only pack tiles can then
// run without the reference or FFmpeg.
import { readFileSync as read } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { board } from './tiles.mjs';
export function loadAtlas(reference) {
  const base = reference + '/src/resources/assets/images/sprite_sheet';
  const { frames, meta } = JSON.parse(read(base + '.json'));
  const buf = execFileSync(
    'ffmpeg',
    ['-v', 'error', '-i', base + '.png', '-f', 'rawvideo', '-pix_fmt', 'rgba', '-'],
    { maxBuffer: 4 << 20 },
  );
  const W = meta.size.w;

  // Each output pixel covers a rectangle in the source. wt is the fraction covered by one
  // source pixel. Accumulate coverage by color to keep eyes and numerals legible at the
  // smaller scale.
  return function reduce(id, w, h, kind) {
    let src = frames[id + '.png'].frame;
    // The Korean atlas keeps the original canvas even for shorter words.
    // Trim that padding before resampling or thin Hangul strokes vanish.
    if (id.startsWith('messages/ko/') && !['emblem', 'rgb'].includes(kind)) {
      let left = src.w,
        top = src.h,
        right = 0,
        bottom = 0;
      for (let y = 0; y < src.h; y++)
        for (let x = 0; x < src.w; x++) {
          const at = 4 * ((src.y + y) * W + src.x + x);
          if (buf[at + 3] < 128 || Math.max(buf[at], buf[at + 1], buf[at + 2]) < 180) continue;
          left = Math.min(left, x);
          right = Math.max(right, x);
          top = Math.min(top, y);
          bottom = Math.max(bottom, y);
        }
      src = { x: src.x + left, y: src.y + top, w: right - left + 1, h: bottom - top + 1 };
    }
    const out = board(w, h);
    for (let j = 0; j < h; j++)
      for (let i = 0; i < w; i++) {
        let yellow = 0,
          cyan = 0,
          cr = 0,
          cg = 0,
          cb = 0;
        let coverage = 0,
          red = 0,
          black = 0,
          white = 0,
          green = 0,
          blue = 0,
          sum = 0;
        const x0 = (i * src.w) / w,
          x1 = ((i + 1) * src.w) / w,
          y0 = (j * src.h) / h,
          y1 = ((j + 1) * src.h) / h;
        for (let y = Math.floor(y0); y < Math.ceil(y1); y++)
          for (let x = Math.floor(x0); x < Math.ceil(x1); x++) {
            const t = ((y + src.y) * W + src.x + x) * 4,
              r = buf[t],
              g = buf[t + 1],
              b = buf[t + 2];
            const wt =
              ((Math.min(x + 1, x1) - Math.max(x, x0)) * (Math.min(y + 1, y1) - Math.max(y, y0))) /
              ((x1 - x0) * (y1 - y0));
            if (buf[t + 3] < 128 || (kind === 'sit' && g > r + 40)) continue;
            coverage += wt;
            if (kind === 'rgb') {
              cr += r * wt;
              cg += g * wt;
              cb += b * wt;
            }
            if (r > 160 && g > 130 && b < 90) yellow += wt;
            if (g > 160 && b > 165 && r < 140) cyan += wt;
            if (r > 120 && g < 85 && b < 85) red += wt;
            if (r < 65 && g < 65 && b < 65) black += wt;
            if (r > 195 && g > 195 && b > 195) white += wt;
            if (g > r * 1.35 && g > b * 1.1) green += wt;
            if (b > r + 45) blue += wt;
            sum += ((r + g + b) * wt) / 3;
          }
        let c = 0;
        // These thresholds are specific to the source colors. Sprites reserve 0 for
        // transparency. Background lettering uses 4 as a temporary mask during
        // composition.
        switch (kind) {
          case 'pika':
          case 'sit':
            if (coverage > 0.24) c = black > 0.2 || coverage < 0.61 ? 3 : red > 0.23 ? 2 : 1;
            if (red > 0.42) c = 2;
            break;
          case 'ball':
            if (coverage > 0.3) c = black > 0.22 || coverage < 0.7 ? 3 : red > 0.33 ? 2 : 1;
            if (white > 0.12) c = 1;
            break;
          case 'player-label':
            // Japanese lettering has a white outline. Korean lettering is blue.
            c = yellow > 0.34 || blue > 0.36 ? 0 : 4;
            break;
          case 'emblem':
            c = yellow > 0.37 ? 0 : red + yellow > 0.31 ? 1 : 4;
            break;
          case 'logotype':
            c = yellow > 0.21 ? 0 : black > 0.19 ? 1 : 4;
            break;
          case 'sit-bg':
            c = black > 0.25 || red > 0.16 ? 3 : yellow > 0.5 ? 1 : 2;
            break;
          case 'subtitle':
            c = cyan > 0.3 ? 0 : 3;
            break;
          case 'rgb':
            c = [cr, cg, cb];
            break;
          case 'numeric':
            c = red > 0.24 ? 2 : black > 0.3 ? 3 : 1;
            break;
          case 'start':
            c = yellow + red > 0.4 ? 2 : 1;
            break;
          case 'foam':
            c = coverage < 0.35 ? 4 : blue > 0.24 ? 3 : sum < 130 ? 2 : sum < 190 ? 1 : 0;
            break;
          case 'logo':
            c = coverage > 0.3 ? (black > 0.27 ? 2 : 1) : 0;
            break;
          case 'mountain':
            c = green > 0.28 ? 3 : blue > 0.55 ? 1 : sum > 167 ? 0 : sum > 114 ? 1 : 2;
            break;
          case 'cloud':
            c =
              coverage < 0.33
                ? 1
                : black > 0.18 || sum < 94
                  ? 3
                  : sum < 154 || ((i * 3 + j) % 7 === 0 && sum < 182)
                    ? 2
                    : 0;
            break;
          case 'red':
            c = red > 0.24 ? 3 : sum < 125 ? 2 : sum > 175 ? 0 : 1;
            break;
          case 'trail':
            c = coverage > 0.19 ? (black > 0.2 ? 3 : 2) : 0;
            break;
          case 'flash':
            c = coverage > 0.36 ? 1 : 0;
            break;
          default:
            c = coverage - black > 0.29 ? 1 : 0;
        }
        out[j][i] = c;
      }
    // Restore the outline so a light figure remains visible over a white DMG cloud.
    if (kind === 'pika' || kind === 'sit' || kind === 'ball') {
      const mask = out.map((r) => r.slice());
      for (let y = 0; y < h; y++)
        for (let x = 0; x < w; x++) {
          if (
            !out[y][x] &&
            [
              [0, -1],
              [0, 1],
              [1, 0],
              [-1, 0],
            ].some(([u, v]) => [1, 2].includes(mask[y + v]?.[x + u]))
          )
            out[y][x] = 3;
        }
    }
    return out;
  };
}
