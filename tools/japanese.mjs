// Small optical corrections for the Japanese bitmap lettering. At the
// native LCD resolution several of the source strokes collapse into one
// column. Leave a pixel of negative space inside the densest characters.
import { put, rect } from './tiles.mjs';

function paint(dst, x, y, rows, color, slope = 0) {
  rows.forEach((row, j) => {
    for (let i = 0; i < row.length; ++i)
      if (row[i] === '#') put(dst, x + i + Math.round(slope * j), y + j, color);
  });
}

// Keep the slant of the cyan subtitle (ビーチバレー編).
export function restoreSubtitle(image) {
  rect(image, 67, 0, 15, 13, 3);
  paint(
    image,
    69,
    1,
    [
      '..#..#######',
      '.#.#........',
      '#.#..#######',
      '.#...#.....#',
      '#..#.#######',
      '####.#......',
      '..#..#######',
      '#.##.#.#.#.#',
      '#.##.#######',
      '#.#..#.#.#.#',
      '..#.#..#.#.#',
    ],
    0,
    -0.17,
  );
}

// Restore the numeral in 1人 and 2人. Use the same dimensions for both
// to keep the number stationary as the selection changes size.
export function playerNumber(image, second) {
  rect(image, 0, 0, 10, 14, 4);
  paint(
    image,
    5,
    3,
    second
      ? ['.###.', '##.##', '...##', '..##.', '.##..', '##...', '#####', '#####']
      : ['..##.', '.###.', '####.', '..##.', '..##.', '..##.', '..##.', '.####'],
    0,
    -0.18,
  );
}

// The two largest frames of 試合開始！ are held long enough to read.
// The first four use the resampled original while it grows into place.
export function gameStart(image) {
  const size = image[0].length;
  if (size < 57) return;
  const stride = size === 62 ? 14 : 13;
  rect(image, 0, 0, 4 * stride, image.length, 1);
  const characters = [
    [
      '.###....#.#.',
      '........#..#',
      '#####...#...',
      '.....#######',
      '.###....#...',
      '........#...',
      '.###.####...',
      '......#..#..',
      '####..#..#..',
      '#..#..##.#.#',
      '#..###....##',
      '####.......#',
    ],
    [
      '.....##.....',
      '....####....',
      '...##..##...',
      '..##....##..',
      '##........##',
      '...######...',
      '............',
      '..########..',
      '..##....##..',
      '..##....##..',
      '..########..',
      '..##....##..',
    ],
    [
      '#####..#####',
      '#...#..#...#',
      '#####..#####',
      '#...#..#...#',
      '#####..#####',
      '#..........#',
      '#..######..#',
      '#...#..#...#',
      '#.########.#',
      '#...#..#...#',
      '#..#...#...#',
      '#.........##',
    ],
    [
      '..#.....#...',
      '..#....##...',
      '..#....#..#.',
      '#####.#....#',
      '.#..########',
      '.#..#.......',
      '#..#..#####.',
      '.#.#..#...#.',
      '..#...#...#.',
      '..##..#...#.',
      '.#..#.#####.',
      '#.....#...#.',
    ],
  ];
  characters.forEach((rows, i) => paint(image, 1 + i * stride, 1, rows, 2));
}
