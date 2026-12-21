// The menu and the court can use different alphabets. Pack only the glyphs
// visible on each screen. All strings turn into tile IDs at build time.
import { gameStart } from './japanese.mjs';
import { wordmark, subtitle, bannerText } from './lettering.mjs';
import { board, put, rect, copy, label, textWidth, tile, bank, index } from './tiles.mjs';

function row(text, width, set, centered = false) {
  const b = board(width * 8, 8, 3);
  if ([...text].length > width) throw Error('Text too long: ' + text);
  const x = centered ? 4 * (width - text.length) : 0;
  // Keep the text aligned to the tile grid so adjacent strings share glyphs.
  label(b, x & ~7, 0, text);
  return index(b, set);
}

// Each banner replaces a block of sixteen patterns. Preserve the reference
// "Ready?" and "Game Set!" lettering in the original sprite sets.
function banners(reduce, lang) {
  const output = [];
  for (const [kind, w] of [
    ...[18, 28, 39, 49, 57, 62].map((w) => ['start', w]),
    ['ready', 38],
    ...[60, 51, 44, 38].map((w) => ['end', w]),
  ]) {
    const bg = board(64, 16, 1);
    const h = Math.min(15, Math.round(w / (kind === 'ready' ? 3.3 : 4)));
    const sprite =
      kind === 'start'
        ? lang.code + '/game_start'
        : kind === 'ready'
          ? 'common/ready'
          : 'common/game_end';
    const fg = lang[kind]
      ? bannerText(w, h, lang[kind])
      : reduce('messages/' + sprite, w, h, 'start');
    if (lang.code === 'ja' && kind === 'start') gameStart(fg);
    const x = (64 - w) >> 1,
      y = (16 - h) >> 1;
    for (let j = 0; j < h; ++j)
      for (let i = 0; i < w; ++i) if (fg[j][i] === 2) put(bg, i + x + 1, j + y + 1, 3);
    copy(bg, kind === 'end' ? fg.map((r) => r.map((c) => (c === 2 ? 0 : c))) : fg, x, y, 1);
    output.push(Array.from({ length: 16 }, (_, i) => tile(bg, 8 * (i % 8), 8 * (i >= 8))));
  }
  return output;
}

export function buildInterface(reduce, lang, shared) {
  const title = board(160, 144, 3),
    attr = board(20, 18, 6);
  rect(attr, 0, 0, 13, 4, 0);
  rect(attr, 0, 4, 13, 2, 1);
  rect(attr, 13, 0, 7, 7, 2);
  if (lang.code === 'ja' || lang.code === 'ko') {
    const base = 'messages/' + lang.code + '/';
    const logo = reduce(base + 'pikachu_volleyball', 99, 29, 'logo').map((r) =>
      r.map((x) => [3, 0, 2][x]),
    );
    copy(title, logo, 3, 2, 3);
  } else {
    const logo = wordmark(99, 28, lang);
    copy(
      title,
      logo.map((row) => row.map((c) => (c === 0 ? 2 : 4))),
      4,
      4,
      4,
    );
    copy(title, logo, 2, 2, 4);
  }
  copy(title, subtitle(reduce, lang), 8, 32, 3);
  copy(
    title,
    reduce('sitting_pikachu', 50, 50, 'sit').map((r) => r.map((x) => [3, 0, 2, 3][x])),
    106,
    0,
    3,
  );
  for (const [x, y] of [
    [3, 36],
    [142, 5],
    [153, 48],
  ]) {
    rect(title, x - 2, y, 5, 1, 1);
    rect(title, x, y - 2, 1, 5, 1);
    put(title, x, y, 0);
  }
  rect(title, 8, 52, 144, 1, 2);
  rect(attr, 0, 7, 2, 9, 4);
  rect(attr, 10, 7, 10, 9, 5);
  lang.rows.forEach((text, i) => {
    if (textWidth(text) > 56) throw Error('Row too wide ' + text);
    label(title, 20, 56 + 16 * i, text, 0, 6);
  });
  rect(title, 0, 128, 160, 16, 2);
  rect(attr, 0, 16, 20, 2, 3);
  label(title, 6, 132, 'B ' + lang.back, 0, 6);
  const start = 'START ' + lang.play;
  label(title, 154 - textWidth(start), 132, start, 0, 6);
  shared.data('settings_attr', attr);

  const set = bank(),
    settingsMap = index(title, set);
  const choices = [
    ...lang.modes,
    '20 FPS',
    '25 FPS',
    '30 FPS',
    lang.free,
    '5',
    '10',
    '15',
    ...lang.sound,
    lang.name,
    '>',
    ' ',
  ].map((text) => row(text, 8, set));
  if (set.tiles.length > 255) throw Error('Options tile overflow ' + lang.code);
  const hud = bank(),
    messages = lang.footer.map((text) => row(text, 20, hud, true));
  if (hud.tiles.length > 25) throw Error('HUD tile overflow ' + lang.code);
  return {
    settings: set.tiles,
    settingsCount: [set.tiles.length],
    settingsMap,
    choices,
    messages,
    alphabet: hud.tiles,
    banners: banners(reduce, lang),
  };
}
