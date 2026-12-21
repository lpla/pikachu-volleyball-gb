// Keep this order in sync with the palette indices in the maps and objects. Convert each
// group of four colors from RGB888 to BGR555. The options and court fade tables also use
// these values.
import { pal } from './tiles.mjs';
export const fieldColors = pal(
  [
    'eae9e8 609fed a3a7be 32385e',
    'fffcf6 609fed 7490d0 398646',
    'e3fadd 7789d0 5b993d 1e5b29',
    'ffd9ac 51a145 ee676a 942337',
    'fffae4 ffcf60 f3916c 48263b',
    'fffad5 609fed f45b45 291735',
    'ffff42 609fed ff2022 240f29',
    'fffefe ffde76 83dcff 2367ae',
  ].join(' '),
);
export const menuColors = pal(
  [
    'ffe329 fffde3 f68b27 111738',
    '6cf5ed fffeff 58bfe2 111738',
    'ffe62c ffffff f74745 111738',
    'fffbe1 ffef83 3e59ab 111738',
    'ffd935 6cceef 85bee3 111738',
    'ffdb49 ffeeaa 327cdf 111738',
    'e4f7ff 62cfe7 3676c9 111738',
  ].join(' '),
);
export const spriteColors = pal(
  [
    '000000 ffea1c f03827 21152c',
    '000000 fff9e4 fe2c2d 15122c',
    '000000 ffe445 376bde 24244c',
    '000000 ffffff 6488cd 75475b',
    '000000 fff987 ff8d42 9b2940',
  ].join(' '),
);
