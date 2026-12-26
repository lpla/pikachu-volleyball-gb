// The mosaic, logo and burst repeat at different rates. Store each unique
// layer once, contiguously, so the LCD transfer can read it straight from
// the cartridge without a tile dictionary or a frame buffer in work RAM.
import { readFileSync } from 'node:fs';
import { BANK_BYTES, REGIONS, TITLE_PAGES, regionBuffer } from './layout.mjs';

export const layers = [25, 52, 50]; // mosaic, logo, 25 double-height sprites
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
  activeMap: 20,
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

  // The GBDK copier advances a 16-bit source pointer. A layer cannot
  // cross $7fff because the next address belongs to video RAM.
  let bank = count,
    next = 0;
  const stored = new Map();
  function store(data) {
    const key = data.toString('base64');
    if (stored.has(key)) return stored.get(key);
    if (next + data.length > BANK_BYTES) {
      ++bank;
      next = 0;
    }
    const offset = bank * BANK_BYTES + next;
    if (offset + data.length > rom.length - notice.length)
      throw Error('Title data overlaps font notice');
    const result = [first + bank, next & 255, (windowBase + next) >> 8];
    rom.set(data, offset);
    next += data.length;
    stored.set(key, result);
    return result;
  }

  function add(id, assets, pages) {
    if (pages.length !== TITLE_PAGES) throw Error('Unexpected animation length');
    const frames = [];
    // Pack equal-size blocks together to leave fewer gaps at bank ends.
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
      address + 16 * count > windowBase + BANK_BYTES
    )
      throw Error('Title layer crosses a bank boundary');
    const start = bank * BANK_BYTES + address - windowBase;
    result.push(rom.subarray(start, start + count * 16));
    dir += 2;
  }
  return Buffer.concat(result);
}
