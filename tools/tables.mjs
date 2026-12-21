// Generate declarations for all readers and one definition per array in its owner's bank.
// Output order sets the layout in ROM.
import { writeFileSync as write } from 'node:fs';
export function createTables(comment = '/* generated */') {
  let src = comment + '\n',
    hdr = '#pragma once\n#include <stdint.h>\n';
  function data(name, values, type = 'uint8_t') {
    values = values.flat(Infinity);
    const max = type === 'uint8_t' ? 255 : 65535;
    if (values.some((x) => !Number.isInteger(x) || x < 0 || x > max))
      throw Error('Invalid value in ' + name);
    hdr += 'extern const ' + type + ' ' + name + '[' + values.length + '];\n';
    src += 'const ' + type + ' ' + name + '[' + values.length + ']={\n';
    for (let j = 0; j < values.length; j += 32)
      src += '  ' + values.slice(j, j + 32).join(',') + ',\n';
    src += '};\n';
  }
  function define(k, v) {
    hdr += '#define ' + k + ' ' + v + '\n';
  }

  function save(name) {
    write('build/' + name + '.h', hdr);
    write('build/' + name + '.inc', src);
  }
  return { data, define, save };
}
