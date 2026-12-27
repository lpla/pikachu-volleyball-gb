// Build fixed-width menu alphabets for both modes.
// No font shaper or general-purpose text renderer runs during a rally.
import { writeFileSync as write } from 'node:fs';
import { pauseStrips } from './pause.mjs';
import { words } from './mode-text.mjs';
import { languages } from './languages.mjs';
import { board, label, tile, textWidth } from './tiles.mjs';

const entries = Object.entries(words);
const names = entries.map(([key]) => 'TXT_' + key.toUpperCase());
const labels = [
  'enum { ' + names + ', TXT_COUNT };',
  'static const unsigned char * const messages[][TXT_COUNT] = {',
];
const fonts = [];
for (const [i, lang] of languages.entries()) {
  const values = entries.map(([, text]) => text[i]);
  const alphabet = [...new Set(' 0123456789>-/' + values.join(''))];
  if (alphabet.length > 176) throw Error(lang.code + ' overflows the menu font');
  const bytes = alphabet.flatMap((c) => {
    const a = board(8, 8, 3);
    label(a, textWidth(c) === 8 ? 0 : 1, 0, c, 0);
    return tile(a, 0, 0);
  });
  fonts.push('static const uint8_t font' + i + '[] = {' + bytes + '};');
  labels.push('{');
  for (const s of values) {
    if ([...s].length > 20) throw Error('Too long: ' + s);
    labels.push(
      '  "' + [...s].map((c) => '\\x' + (80 + alphabet.indexOf(c)).toString(16)).join('') + '",',
    );
  }
  labels.push('},');
}
labels.push('};');
fonts.push(
  'static const uint8_t * const fonts[] = {' + languages.map((_, i) => 'font' + i) + '};',
  'static const uint8_t sizes[] = {' + languages.map((_, i) => 'sizeof(font' + i + ')/16') + '};',
);

// Short games never show tens. Reuse those four patterns for a cup
// and round count, or label the human's score after the side swap.
function badge(text, cup) {
  const b = board(32, 8, 1);
  if (cup) {
    const trophy = [
      '.444444.',
      '44000044',
      '44000044',
      '.440044.',
      '..4004..',
      '...44...',
      '..4004..',
      '.444444.',
    ];
    trophy.forEach((row, y) =>
      [...row].forEach((ch, x) => {
        if (ch !== '.') b[y][x] = ch === '4' ? 3 : 0;
      }),
    );
  }
  const x = cup ? 12 : (32 - textWidth(text)) >> 1;
  label(b, x + 1, 1, text, 3, 6);
  label(b, x, 0, text, 0, 6);
  return '{' + [0, 8, 16, 24].map((x) => tile(b, x, 0)) + '}';
}
const progress = [1, 2, 3, 4, 5].map((i) => badge(i + '/5', true));
const sides = words.you.map((text) => badge(text, false));
fonts.push(
  'static const uint8_t progress[][64] = {' + progress + '};',
  'static const uint8_t you[][64] = {' + sides + '};',
);

fonts.push(
  'static const uint8_t pause_rows[][4][320] = {' +
    languages.map((lang) => '{' + pauseStrips(lang) + '}') +
    '};',
);

write('build/labels.inc', labels.join('\n') + '\n');
write('build/font.inc', fonts.join('\n') + '\n');
