// The menu loops after 360 ticks. A single tick used to cost 2 KiB in ROM.
// Keep the original three layers, but share both identical layers and the
// individual tiles within them. Each list and every tile it names live in
// one bank so the SM83 only needs three bank switches to assemble a page.
import { readFileSync } from 'node:fs';
import { BANK_BYTES, REGIONS, TITLE_PAGES, regionBuffer } from './layout.mjs';

export const layers = [25, 49, 52]; // mosaic, star, logo
const windowBase = 0x4000;
const first = REGIONS.opening.first;

// Offsets within one language bank. Fixed-size slots let the game change
// language by selecting a different bank with exactly the same addresses.
const fields = {
  frames: TITLE_PAGES * layers.length * 3,
  stamp: 36 * 16,
  stampColors: 36,
  common: 128 * 16,
  menu: 360,
  selected: 4 * 16 * 16,
  settings: 255 * 16,
  settingsCount: 1,
  settingsMap: 360,
  choices: 13 * 10,
  messages: 5 * 20,
  alphabet: 25 * 16,
  banners: 11 * 256,
  bannerSpans: 11 * 2,
  linkMap: 360,
};
export const offsets = {};
let bytes = 0;
for (const [name, size] of Object.entries(fields)) {
  offsets[name] = bytes;
  bytes += size;
}
if (bytes > BANK_BYTES) throw Error('Language bank overflow');

export function pageStore(count, define) {
  const rom = regionBuffer('opening');
  // Keep the font credits with the ROM, including when distributed on its own.
  const notice = readFileSync(new URL('./font/OFL.txt', import.meta.url));
  rom.set(notice, rom.length - notice.length);
  define('LANGUAGE_BANK', first);
  define('LANGUAGE_COUNT', count);
  for (const [name, offset] of Object.entries(offsets))
    define(
      'UI_' + name.replace(/[A-Z]/g, (c) => '_' + c).toUpperCase(),
      '((const uint8_t *)0x' + (windowBase + offset).toString(16) + 'u)',
    );

  // Reserve the first banks for text and directories. Use the rest for
  // tile dictionaries. Never split a list at the $7fff/$8000 boundary.
  let bank = count - 1,
    next = BANK_BYTES;
  const tiles = new Map(),
    lists = new Map();
  function store(data) {
    const key = data.toString('base64');
    if (lists.has(key)) return lists.get(key);
    const patterns = [];
    for (let i = 0; i < data.length; i += 16)
      patterns.push(data.subarray(i, i + 16).toString('hex'));
    const missing = new Set(patterns.filter((k) => !tiles.has(k)));
    if (next + 16 * missing.size + 2 * patterns.length > BANK_BYTES) {
      if (++bank >= REGIONS.opening.count) throw Error('Animation exceeds available banks');
      next = 0;
      tiles.clear();
    }
    // A tile starts at a multiple of 16. The decoder only increments
    // the low byte of its source pointer within those 16 bytes.
    for (const pattern of patterns) {
      if (tiles.has(pattern)) continue;
      tiles.set(pattern, windowBase + next);
      rom.write(pattern, bank * BANK_BYTES + next, 'hex');
      next += 16;
    }
    if (bank * BANK_BYTES + next + patterns.length * 2 > rom.length - notice.length)
      throw Error('Title data overlaps font notice');
    const result = [first + bank, next & 255, (windowBase + next) >> 8];
    for (const pattern of patterns) {
      rom.writeUInt16LE(tiles.get(pattern), bank * BANK_BYTES + next);
      next += 2;
    }
    next = (next + 15) & ~15;
    lists.set(key, result);
    return result;
  }

  function add(id, assets, pages) {
    if (pages.length !== TITLE_PAGES) throw Error('Unexpected animation length');
    const frames = [];
    // Place like layers together to keep the dictionary small. The table
    // in the language bank restores their original playback order.
    for (const [index, length] of layers.entries()) {
      for (let i = 0; i < pages.length; ++i) {
        const part = pages[i][index];
        if (part.length !== length * 16) throw Error('Invalid layer size');
        frames[i * layers.length + index] = store(part);
      }
    }
    const contents = { ...assets, frames };
    for (const [name, size] of Object.entries(fields)) {
      const data = contents[name].flat(Infinity);
      if (
        data.length > size ||
        (data.length !== size && !['common', 'settings', 'alphabet'].includes(name))
      )
        throw Error(name + ' requires ' + data.length + ' bytes, slot size ' + size);
      if (data.some((x) => !Number.isInteger(x) || x < 0 || x > 255))
        throw Error('Invalid byte in ' + name);
      rom.set(data, id * BANK_BYTES + offsets[name]);
    }
    // Reconstruct every tile as the Game Boy will, including the final wrap.
    for (const [i, parts] of pages.entries()) {
      const decoded = readPage(rom, id, i);
      if (!decoded.equals(Buffer.concat(parts))) throw Error('Title mismatch on page ' + i);
    }
    console.log(
      'Language',
      id,
      'last ROM bank',
      first + bank,
      'of',
      first + REGIONS.opening.count - 1,
    );
  }
  return { add, rom };
}

export function readPage(rom, id, i) {
  let dir = id * BANK_BYTES + offsets.frames + i * layers.length * 3;
  const result = [];
  for (const count of layers) {
    const bank = rom[dir++] - first;
    const address = rom.readUInt16LE(dir);
    if (
      bank < 0 ||
      bank >= REGIONS.opening.count ||
      address < windowBase ||
      address + 2 * count > windowBase + BANK_BYTES
    )
      throw Error('Title list crosses a bank boundary');
    const base = bank * BANK_BYTES - windowBase;
    const list = base + address;
    dir += 2;
    for (let t = 0; t < count; ++t) {
      const addr = rom.readUInt16LE(list + t * 2);
      if (addr < windowBase || addr >= 2 * windowBase || addr % 16)
        throw Error('Unaligned or unmapped title pattern');
      result.push(rom.subarray(base + addr, base + addr + 16));
    }
  }
  return Buffer.concat(result);
}
