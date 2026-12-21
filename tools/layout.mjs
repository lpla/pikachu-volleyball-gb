// Physical MBC5 map. Each region occupies whole banks. The SM83 readers document the same
// addresses in pages.c, predict.s and sound.c. Review those readers whenever a region
// moves.
export const BANK_BYTES = 16 * 1024;
export const BANKS = 128;
export const REGIONS = {
  flight: { first: 4, count: 4 },
  audio: { first: 8, count: 24 },
  shots: { first: 32, count: 32 },
  opening: { first: 64, count: 54 },
};

export const PAGE_BYTES = 2048;
export const TITLE_PAGES = 432;
export const PACKET_BYTES = 16;
export const SAMPLE_RATE = 8192;

export function regionBuffer(name) {
  const region = REGIONS[name];
  if (!region) throw Error('Unknown ROM region ' + name);
  return Buffer.alloc(region.count * BANK_BYTES, 255);
}
