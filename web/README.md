# Browser player

This optional build runs the regular `PikaVolley.gb` in a single emulated
Game Boy Color. Press **H** or click **?** to see the controls or restart
as an original Game Boy. Switching model resets the cartridge. **M** toggles
sound. A click, touch or game key enables audio. Leaving the window pauses
the emulator. The downloadable ROM supports two connected systems for Link.

## Build and test

Start with the [cartridge build](../README.md#build). Use Python 3, Node 24,
[WASI SDK 35](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-35)
and the [SameBoy 1.0.5 sources](https://github.com/LIJI32/SameBoy/releases/tag/v1.0.5).
Build SameBoy’s replacement boot ROMs with RGBDS and its native tools.
No console firmware dump is required. From the project root, run

```sh
export SAMEBOY=/path/to/SameBoy
export WASI_SDK=/path/to/unpacked/wasi-sdk
make -C "$SAMEBOY" bootroms
make web-check
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/web
```

Open [the local player](http://127.0.0.1:8000/). The page fetches the ROM,
two boot images and WebAssembly module from its own directory. Loading it via
`file://` can block those requests. The test boots both models, checks the
palette, animation, audio and clock, then switches back to color.

## How it works

- [core.c](core.c) loads SameBoy’s replacement boot ROM and runs it up to
  the cartridge entry point at `0x0100`. It presents one LCD refresh at a
  time, delivering RGBA pixels and the exact number of stereo samples produced.
- [sameboy.js](sameboy.js) binds the module to memory shared with JavaScript.
  It supplies a clock and randomness to the WASI runtime. It exposes no files.
- [player.js](player.js) feeds keys and pointer input into the joypad.
  Sound and video advance together, even when the monitor refresh rate
  differs from the handheld’s. No hardware speed or game timing is changed.

## Publishing

Upload `build/PikaVolley-web.zip` as the browser file of an HTML project.
The desktop embed is 640 × 640, leaving 64 pixels for controls under the
4× LCD. Use a 640 × 640 image for the embed background. A 640 × 576
screenshot on its own tiles above and below the game. Enable fullscreen
and mobile support. Keep the separate
`PikaVolley.gb` upload marked as a download. The archive includes the
SameBoy and font license notices.
