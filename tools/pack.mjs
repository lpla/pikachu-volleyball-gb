// Fix layout failures in the memory map or converter. The linker produces base.noi
// alongside base.gb. tests/cartridge.h uses those same symbols to inspect WRAM.
import { readFileSync as read, writeFileSync as write } from 'node:fs';
import { strict as assert } from 'node:assert';
import { BANK_BYTES, BANKS, REGIONS } from './layout.mjs';

import { packSides } from './sides.mjs';

const cart = read('build/base.gb');
const definitions = read('build/base.noi', 'utf8').matchAll(/^DEF (\S+) 0x([\da-f]+)/gim);
const symbols = new Map([...definitions].map((match) => [match[1], parseInt(match[2], 16)]));
function address(name) {
  assert(symbols.has(name), 'Missing symbol ' + name);
  return symbols.get(name);
}

// The mode screens and the score use free banks before the font notice.
// Reject a future title that needs one of these banks, even if its data
// happened to land in the padding after the linked section.
const linkedBanks = Array.from({ length: 8 }, (_, i) => 119 + i).filter((bank) =>
  symbols.has('l__CODE_' + bank),
);
function checkLayout() {
  assert.equal(cart.length, BANKS * BANK_BYTES);
  assert.equal(cart[0x143], 0x80, 'Expected a dual-mode DMG/CGB cartridge');
  assert.equal(cart[0x147], 0x19, 'MBC5 without battery');
  assert.equal(address('_game_frame') >>> 16, 1, 'main calls the match loop with bank 1 mapped');
  assert.equal(address('_shadow_OAM'), 0xc000, 'objects.s requires shadow OAM at $c000');
  assert(
    address('s__INITIALIZED') + address('l__INITIALIZED') <= address('_probe'),
    'WRAM overlaps probe',
  );
  const top = address('s__HRAM') + address('l__HRAM');
  assert(top <= 0xffff, 'HRAM overlaps IE');
  assert(address('_mix') >= 0xff80 && address('_mix') + 17 <= top, 'LDH packet outside HRAM');
  assert(address('_play_row') >>> 16 === address('___bank_score'), 'Wrong score bank');
  assert(address('s__GSFINAL') + address('l__GSFINAL') <= BANK_BYTES, 'Fixed bank overflow');
  for (const bank of [1, 2, 3, ...linkedBanks]) {
    const section = '__CODE_' + bank;
    assert.equal(address('s' + section), (bank << 16) + 0x4000);
    assert(address('l' + section) <= BANK_BYTES, 'Bank overflow ' + bank);
  }
  // All three vectors must remain absolute jumps ($c3) after relinking.
  for (const [vector, name] of [
    [0x48, '_sky_isr'],
    [0x50, '_wave_isr'],
    [0x58, '_serial_isr'],
  ]) {
    assert(
      address(name) < 0x4000 &&
        cart[vector] === 0xc3 &&
        cart.readUInt16LE(vector + 1) === address(name),
      'Incorrect interrupt vector for ' + name,
    );
  }
}

function addRegions() {
  let end = 4 * BANK_BYTES;
  for (const [name, { first, count }] of Object.entries(REGIONS)) {
    const data = read('build/' + name + '.bin');
    const start = first * BANK_BYTES;
    assert.equal(data.length, count * BANK_BYTES, 'Unexpected size in ' + name);
    assert(start >= end && start + data.length <= cart.length, 'Overlapping regions in ' + name);
    end = start + data.length;
    for (let bank = first; bank < first + count; ++bank) {
      const offset = bank * BANK_BYTES;
      const slice = data.subarray(offset - start, offset - start + BANK_BYTES);
      if (linkedBanks.includes(bank)) {
        assert(name === 'opening' && slice.every((x) => x === 255), 'Occupied bank ' + bank);
        continue;
      }
      assert(
        cart.subarray(offset, offset + BANK_BYTES).every((x) => x === 255 || x === 0),
        'Bank collision in ' + name,
      );
      cart.set(slice, offset);
    }
  }
}

function saveDebugSymbols() {
  const hex = (number, digits = 4) => number.toString(16).padStart(digits, '0');
  let sym = '; PikaVolley debug symbols\n';
  for (const [name, n] of symbols) {
    // Omit mapper registers from the symbol table. Writing $2000 selects a ROM bank, but
    // reading $2000 fetches bytes from fixed ROM.
    if (!/^_[a-z][A-Za-z0-9_]*$/.test(name) || /^_r(?:MBC|ROMB|RAMB)/.test(name)) continue;
    const bank = n >>> 16,
      offset = n & 65535;
    if (
      bank === 0 &&
      !((offset >= 0x200 && offset < 0x4000) || (offset >= 0xc000 && offset < 0xe000))
    )
      continue;
    if (
      bank !== 0 &&
      !((bank <= 3 || linkedBanks.includes(bank)) && offset >= 0x4000 && offset < 0x8000)
    )
      continue;
    sym += hex(bank, 2) + ':' + hex(offset) + ' ' + name.slice(1) + '\n';
  }
  write('build/PikaVolley.sym', sym);
}

checkLayout();
addRegions();
packSides(cart);
// Bank 125 is reserved for the sampled kit. Reject any growth of the
// title or linked code into that bank, including partially filled pages.
const kit = read('build/drums.bin');
const start = 125 * BANK_BYTES;
assert.equal(kit.length, BANK_BYTES);
assert(!linkedBanks.includes(125));
assert(cart.subarray(start, start + BANK_BYTES).every((v) => v === 255));
cart.set(kit, start);
// The global checksum excludes its two bytes and stores the high byte first.
cart[0x14e] = cart[0x14f] = 0;
cart.writeUInt16BE(cart.reduce((sum, n) => sum + n, 0) & 65535, 0x14e);
write('build/PikaVolley.gb', cart);
saveDebugSymbols();
