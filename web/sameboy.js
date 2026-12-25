// The Wasm module is a WASI reactor. SameBoy reads the clock at power-on.
// There is no filesystem in this player, even for cartridge saves.
async function instantiate(bytes) {
  let memory;
  const badDescriptor = () => 8; // WASI EBADF, including the end of preopened directories.
  const wasi = {
    clock_time_get(id, precision, address) {
      const ms = id === 0 ? Date.now() : performance.now();
      new DataView(memory.buffer).setBigUint64(address, BigInt(Math.floor(ms * 1e6)), true);
      return 0;
    },
    random_get(address, size) {
      crypto.getRandomValues(new Uint8Array(memory.buffer, address, size));
      return 0;
    },
    fd_close: badDescriptor,
    fd_fdstat_get: badDescriptor,
    fd_prestat_get: badDescriptor,
    fd_prestat_dir_name: badDescriptor,
    fd_seek: badDescriptor,
    fd_write: badDescriptor,
    proc_exit(code) {
      throw new Error('Emulator stopped with code ' + code);
    },
  };
  const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi });
  const core = instance.exports;
  memory = core.memory;
  core._initialize();
  return core;
}

export async function loadGame(read) {
  const [wasm, cartridge, dmg, cgb] = await Promise.all(
    ['sameboy.wasm', 'PikaVolley.gb', 'dmg_boot.bin', 'cgb_boot.bin'].map(read),
  );
  const core = await instantiate(wasm);
  // Fixed Wasm memory keeps the typed views valid across frames and model switches.
  const ram = core.memory.buffer;
  function load(bytes, offset, length) {
    if (bytes.byteLength !== length) throw new Error('Incomplete cartridge or boot ROM');
    new Uint8Array(ram, offset, length).set(new Uint8Array(bytes));
  }
  load(cartridge, core.rom(), 2 * 1024 * 1024);
  load(dmg, core.boot(0), 256);
  load(cgb, core.boot(1), 2304);

  return {
    pixels: new Uint8ClampedArray(ram, core.screen(), 160 * 144 * 4),
    stereo: [0, 1].map((side) => new Float32Array(ram, core.channel(side), 2048)),
    start(color) {
      this.rate = core.start(Number(color));
      if (!this.rate) throw new Error('The boot ROM did not reach the cartridge');
    },
    frame(buttons) {
      const count = core.frame(buttons);
      if (count < 0) throw new Error('Audio frame too large');
      return count;
    },
  };
}
