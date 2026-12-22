// Run node tools/font/subset.mjs <unpacked BDF directory> when adding
// characters. Use the 8px and 12px monospaced BDF files from Fusion Pixel
// 2026.11.10. A normal asset build reads only the resulting subsets.
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { languages } from '../languages.mjs';
import { words } from '../mode-text.mjs';

function subset(size, locale, text) {
  const wanted = new Set([...text]);
  if (!wanted.size) return {};
  const name = 'fusion-pixel-' + size + 'px-monospaced-' + locale + '.bdf';
  const bdf = readFileSync(join(process.argv[2], name), 'utf8').replaceAll('\r', '');
  const ascent = Number(bdf.match(/^FONT_ASCENT (\d+)/m)[1]);
  const glyphs = {};
  for (const item of bdf.split('STARTCHAR ').slice(1)) {
    const ch = String.fromCodePoint(Number(item.match(/ENCODING (\d+)/)[1]));
    if (!wanted.has(ch)) continue;
    const [, height, x, y] = item.match(/BBX \d+ (\d+) (-?\d+) (-?\d+)/).map(Number);
    const rows = item.split('BITMAP\n')[1].split('\n');
    // BDF rows are left-aligned in whole bytes. BBX offsets the lower
    // left corner from the baseline. Pack one or two bytes per row.
    const stride = Math.ceil(size / 8);
    const bytes = Buffer.alloc(size * stride);
    for (let i = 0; i < height; ++i) {
      const row = ascent - height - y + i;
      const bits = parseInt(rows[i].padEnd(stride * 2, '0'), 16) >> x;
      bytes.writeUIntBE(bits, row * stride, stride);
    }
    glyphs[ch] = bytes.toString('hex');
    wanted.delete(ch);
  }
  if (wanted.size) throw Error('Missing characters ' + [...wanted].join(''));
  return glyphs;
}

function save(name, glyphs) {
  writeFileSync(new URL(name, import.meta.url), JSON.stringify(glyphs, null, 2) + '\n');
}

const tiles = {};
for (const language of languages) {
  const { code, title, subtitle, fight, start, ready, end, ...menu } = language;
  const locale = code === 'zh' ? 'zh_tw' : code;
  const characters =
    JSON.stringify(code === 'zh' ? { ...menu, fight } : language).match(
      /[\u3000-\ud7af\uff5e]/gu,
    ) ?? [];
  const modes = Object.values(words)
    .map((text) => text[languages.indexOf(language)])
    .join('');
  const extra = modes.match(/[\u3000-\ud7af\uff5e]/gu) ?? [];
  Object.assign(tiles, subset(8, locale, [...characters, ...extra]));
  if (code === 'zh') {
    // Traditional Chinese has separate display lettering for the logo
    // and banners. These characters never need to fit in a single tile.
    save('display.json', subset(12, locale, [title, subtitle, start, ready, end].join('')));
  }
}
save('glyphs.json', tiles);
