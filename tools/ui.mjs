// The menu and the court can use different alphabets. Pack only the glyphs
// visible on each screen. All strings turn into tile IDs at build time.
import { headline, latin } from './sport.mjs';
import { gameStart } from './japanese.mjs';
import { bannerText } from './lettering.mjs';
import { board, put, rect, copy, label, textWidth, tile, bank, index } from './tiles.mjs';

function row(text, width, set, centered = false, bottom = false) {
  const b = board(width * 8, 8, 3);
  if (width === 10 && text.length > width && textWidth(text) <= width * 8) {
    label(b, 0, 0, text, 0, 6, bottom);
    return index(b, set);
  }
  if ([...text].length > width) throw Error('Text too long: ' + text);
  const x = centered ? 4 * (width - text.length) : 0;
  // Keep the text aligned to the tile grid so adjacent strings share glyphs.
  label(b, x & ~7, 0, text, 0, 8, bottom);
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

// The VRAM copier works in eight-byte blocks. Trim identical leading
// and trailing blocks at build time. Keep every full frame in ROM too,
// so a skipped animation step can always be displayed independently.
function changedSpan(frame, i, frames) {
  if (!i) return [0, 32];
  const before = frames[i - 1].flat();
  const after = frame.flat();
  const changed = (v, j) => v !== before[j];
  const first = after.findIndex(changed);
  if (first === -1) return [0, 32];
  const start = Math.floor(first / 8);
  const end = Math.floor(after.findLastIndex(changed) / 8);
  return [8 * start, end - start + 1];
}

export function buildInterface(reduce, lang, shared) {
  const title = board(160, 144, 3),
    attr = board(20, 18, 6);
  // Settings and cable setup share artwork but have separate maps,
  // headings and button hints. Both fit in the same tile alphabet.
  const link = board(160, 144, 3);
  // Reserve the first scanline for accents in Spanish, even when a
  // setting toggles to a value without one. The cursor stays level.
  const accents = lang.code === 'es';
  function centered(canvas, y, text, color = 0, step = 6) {
    const x = (160 - textWidth(text, step)) >> 1;
    if (x < 0) throw Error('Line too wide ' + text);
    label(canvas, x, y, text, color, step);
  }
  rect(attr, 0, 0, 20, 2, 1);
  const ball = reduce('ball/ball_0', 16, 16, 'ball');
  copy(title, ball, 8, 0, 0);
  rect(attr, 1, 0, 2, 2, 2);
  const sitter = reduce('sitting_pikachu', 23, 23, 'sit');
  copy(
    title,
    sitter.map((r) => r.map((x) => [3, 0, 2, 3][x])),
    130,
    0,
    3,
  );
  rect(attr, 16, 0, 4, 3, 0);
  copy(link, title, 0, 0);
  for (const [page, heading, action] of [
    [title, lang.options, lang.change],
    [link, lang.link, lang.play],
  ]) {
    if (latin(lang)) {
      // An eight-pixel advance keeps both headings upright and lets
      // repeated letters reuse patterns in the two settings pages.
      const strip = headline(heading, 4, 8);
      if (strip[0].length > 96) throw Error('Heading touches artwork ' + heading);
      copy(page, strip, (160 - strip[0].length) >> 1, 4, 4);
    } else centered(page, 4, heading, 0, 8);
    rect(page, 28, 15, 98, 1, 2);
    // Latin labels share a baseline at 142. Leave one scanline of
    // background below it and one for the acute accent above the I.
    const inset = latin(lang) ? 8 : 6;
    const top = latin(lang) ? 135 : 136;
    rect(page, 0, top, 160, 144 - top, 2);
    label(page, inset, top, 'B ' + lang.back, 0, 6, latin(lang));
    // The advance includes one trailing spacer on Latin text.
    const hint = 'A ' + action;
    const end = 160 - inset + Number(latin(lang));
    label(page, end - textWidth(hint), top, hint, 0, 6, latin(lang));
  }
  rect(attr, 0, 4, 2, 9, 4);
  rect(attr, 10, 4, 10, 9, 5);
  lang.rows.forEach((text, i) => {
    if (textWidth(text) > 60) throw Error('Row too wide ' + text);
    label(title, 18, 32 + 16 * i, text, 0, 6, accents);
  });
  // Two lines fit between the last setting (96..103) and the button hints (136..143).
  centered(title, 111, 'GB PORT 2026', 1);
  centered(title, 121, 'Leopoldo Pla @lpla', 1);
  // The only choice here is which console supplies the clock.
  lang.roles.forEach((text, i) => centered(link, 32 + Number(accents) + 24 * i, text, 0, 8));
  lang.peer.forEach((text, i) => centered(link, 88 + 16 * i, text, 1));
  rect(attr, 0, 17, 20, 1, 3);
  shared.data('settings_attr', attr);

  const set = bank(),
    settingsMap = index(title, set);
  const choices = [
    ...lang.matches,
    '20 FPS',
    '25 FPS',
    '30 FPS',
    'PCM',
    'GB',
    lang.effects[1],
    ...lang.effects,
    lang.name,
    '>',
    ' ',
  ].map((text) => row(text, 10, set, false, accents));
  const linkMap = index(link, set);
  if (latin(lang) && set.tiles.length !== (lang.code === 'en' ? 162 : 181))
    throw Error('Review settings copy time for ' + lang.code + ' ' + set.tiles.length);
  if (set.tiles.length > 255)
    throw Error('Options tile overflow ' + lang.code + ' ' + set.tiles.length);
  const hud = bank(),
    messages = lang.footer.map((text) => row(text, 20, hud, true, accents));
  if (
    messages
      .slice(0, 3)
      .flat(Infinity)
      .some((id) => id >= 21)
  )
    throw Error('In-game footer overlaps the side marker in ' + lang.code);
  if (hud.tiles.length > 25) throw Error('HUD tile overflow ' + lang.code);
  const frames = banners(reduce, lang);
  return {
    settings: set.tiles,
    settingsCount: [set.tiles.length],
    settingsMap,
    choices,
    linkMap,
    messages,
    alphabet: hud.tiles,
    banners: frames,
    bannerSpans: frames.map(changedSpan),
  };
}
