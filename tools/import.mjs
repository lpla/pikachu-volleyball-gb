// Regenerate in isolation. Checking the assets leaves native/ and existing build products
// untouched.
import { mkdirSync, mkdtempSync, readFileSync, copyFileSync, rmSync } from 'node:fs';
import { resolve } from 'node:path';
import { execFileSync } from 'node:child_process';
const [reference, mode] = process.argv.slice(2);
if (!reference || !['--check', '--update'].includes(mode))
  throw Error('Run make assets-check or make assets');

const files = [
  'fades.inc',
  'opening.h',
  'opening.inc',
  'opening.bin',
  'art.h',
  'art.inc',
  'audio.h',
  'audio.bin',
  'drums.bin',
];
const temporary = mkdtempSync('build/import-');
try {
  mkdirSync(temporary + '/build');
  for (const generator of ['art', 'audio']) {
    execFileSync(process.execPath, [resolve('tools/' + generator + '.mjs'), resolve(reference)], {
      cwd: temporary,
      stdio: 'inherit',
    });
  }
  execFileSync('python3', [resolve('tools/drums.py'), resolve(reference)], {
    cwd: temporary,
    stdio: 'inherit',
  });
  const source = (name) => temporary + '/build/' + name;
  if (mode === '--check') {
    const changed = files.filter(
      (name) => !readFileSync(source(name)).equals(readFileSync('native/' + name)),
    );
    if (changed.length) throw Error('Asset mismatch in native/ ' + changed.join(', '));
    console.log('OK | ' + files.length + ' matching assets');
  } else {
    mkdirSync('native', { recursive: true });
    for (const name of files) copyFileSync(source(name), 'native/' + name);
  }
} finally {
  rmSync(temporary, { recursive: true, force: true });
}
