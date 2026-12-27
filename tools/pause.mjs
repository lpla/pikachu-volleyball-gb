// The LCD has one free 160 x 8 strip below the court. Make each strip
// here, where the full font is available. START and SELECT are printed
// on the console. Use the same labels (in reverse video) in every locale.
import { board, label, put, rect, textWidth, tile } from './tiles.mjs';

const caps = {
  S: [7, 4, 7, 1, 7],
  T: [7, 2, 2, 2, 2],
  A: [2, 5, 7, 5, 5],
  B: [6, 5, 6, 5, 6],
  R: [6, 5, 6, 5, 5],
  E: [7, 4, 6, 4, 7],
  L: [4, 4, 4, 4, 7],
  C: [7, 4, 4, 4, 7],
};
function key(name, height) {
  const width = name.length * 4 + 5;
  const pattern = board(width, 8, 3);
  rect(pattern, 0, 0, width, height, 0);
  for (const x of [0, width - 1]) for (const y of [0, height - 1]) put(pattern, x, y, 3);
  [...name].forEach((letter, i) => {
    caps[letter].forEach((bits, y) => {
      for (let x = 0; x < 3; x++) {
        if (bits & (4 >> x)) put(pattern, 3 + 4 * i + x, y + 1, 3);
      }
    });
  });
  return pattern;
}
function text(value) {
  const pattern = board(textWidth(value), 8, 3);
  label(pattern, 0, 0, value, 0, 6);
  return pattern;
}
function arrow(left) {
  // Down and towards the net. Mirror only the horizontal component.
  const a = board(16, 8, 3);
  rect(a, 3, 0, 1, 7, 0);
  rect(a, 9, 3, 7, 1, 0);
  for (let i = 1; i <= 3; i++) {
    for (const sign of [-1, 1]) {
      put(a, 3 + sign * i, 6 - i, 0);
      put(a, left ? 9 + i : 15 - i, 3 + sign * i, 0);
    }
  }
  return a;
}
function strip(trailing, ...groups) {
  const b = board(160, 8, 3);
  const sum = (parts) => parts.reduce((w, p) => w + p[0].length, 0) + 2 * (parts.length - 1);
  const room = 160 - groups.reduce((w, g) => w + sum(g), 0);
  const space = Math.floor(room / groups.length);
  if (space < 4) throw Error('Pause prompts need more space');
  // Text advances by six columns for five ink pixels. The spacer
  // after the final word counts toward the right margin.
  let x = Math.floor((room + trailing - space * (groups.length - 1)) / 2);
  for (const group of groups) {
    for (const pattern of group) {
      pattern.forEach((row, y) => row.forEach((v, i) => put(b, x + i, y, v)));
      x += pattern[0].length + 2;
    }
    x += space - 2;
  }
  return '{' + Array.from({ length: 20 }, (_, i) => tile(b, 8 * i, 0)) + '}';
}
export function pauseStrips({ pause, code }) {
  // The key outline spans the same scanlines as the adjacent letters.
  // Keep the eighth line clear under Latin text, as under the arrows.
  const latin = code === 'es' || code === 'en';
  const cap = (name) => key(name, latin ? 7 : 8);
  const trailing = latin ? 1 : 0;
  const [resume, exit, smash, release] = pause;
  const actions = [
    [cap('START'), text(resume)],
    [cap('SELECT'), text(exit)],
  ];
  const tip = (left) =>
    strip(0, [text(smash)], [text(release), cap('A')], [cap('B'), text('+'), arrow(left)]);
  // See show_pause in fonts.c. In Link, keep exchanging the regular
  // inputs, so there is no help key to accidentally send to the peer.
  return [
    strip(trailing, ...actions, [cap('A'), text('?')]),
    strip(trailing, ...actions),
    tip(false),
    tip(true),
  ];
}
