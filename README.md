# Pikachu Volleyball GB

An unofficial port of [Pikachu Volleyball](https://gorisanson.github.io/pikachu-volleyball/en/)
for Game Boy and Game Boy Color. Play against the computer, practice without
keeping score, or connect two systems for a match.

**[Download PikaVolley.gb](https://github.com/lpla/pikachu-volleyball-gb/releases/latest/download/PikaVolley.gb)** · [Releases](https://github.com/lpla/pikachu-volleyball-gb/releases)

The same 2 MiB ROM runs at normal CPU speed on both systems. It uses four
shades on Game Boy and color palettes on Game Boy Color. The cartridge uses
MBC5 and needs no save RAM or battery.

## Choose a language

Press **←** or **→** on the title screen, or change **Language** in Options.
The order is English → 日本語 → 한국어 → 中文 (Traditional Chinese) → Español.
From English, press **→** once for Japanese or **←** once for Spanish.

To see the entire Japanese opening, press **→** while the studio logo is
on screen. The game remembers your choice until you reset or power off.

## Play

Press **Start** to skip the intro, then **Start** again to play on the left
against the computer. The first player to 15 points wins. Leave the title
screen idle to watch a demo.

| Button | Action |
| --- | --- |
| ← / → | Move |
| A or ↑ | Jump |
| B in the air | Prepare a smash. Contact with the ball is automatic. |
| ↑ / neutral / ↓ on contact | Aim high, straight ahead or down. Release A to aim straight or down. |
| ← or → on contact | Double the horizontal speed of a smash |
| ← or → and B on the ground | Dive |
| Start | Pause or resume. Return to the title after a match. |
| Select | Leave a paused game, demo or link session |

Press **Select** during the intro or at the title to open **Options**.
Use ↑ / ↓ to choose a row and ← / → to change its value. Press **B** to
return to the title, or **A** or **Start** to play.
You can switch sides, set the speed to 20, 25 or 30 ticks per second, play
to 5, 10 or 15 points, or choose `FREE` for practice. Sound options are
`ALL`, `SFX`, `BGM` and `OFF`.

### Two players

Connect two systems running the same ROM. Each player can use a different
language. Choose the second option (`2P LINK`) on both title screens, then
set one system to `LINK P1` and the other to `LINK P2`. Choose the speed and
winning score on P1 and press **Start** on both. Either player can pause or resume.
If `LINK LOST` appears, press **Select** on both systems and reconnect.

## Build

Install [GBDK-2020 4.5.0](https://github.com/gbdk-2020/gbdk-2020/releases/tag/4.5.0),
GNU Make and Node.js 24. The converted graphics and audio are in [native/](native/).
The build runs offline with no npm dependencies.

```sh
export GBDK_HOME="/path/to/gbdk"
make
```

The finished ROM is `build/PikaVolley.gb`. The build also writes debugger
symbols to `build/PikaVolley.sym`.

With just a C11 compiler and Make, run `make rally` to follow a point in the
terminal or `make unit` to try the [rules](tests/rules.c). See the
[engine guide](docs/engine.md) for a tour of the code, asset conversion and tests.

## Credits

The 1997 Windows game was created by SACHI SOFT / SAWAYAKAN Programmers
and Satoshi Takenouchi. This port adapts the physics, computer opponents,
graphics, music and sound effects from
[Kyutae Lee’s reconstruction](https://github.com/gorisanson/pikachu-volleyball).

Some menu and in-game characters come from [Fusion Pixel](https://github.com/TakWolf/fusion-pixel-font).
The [font license and credits](tools/font/OFL.txt) apply to that subset.

This is an independent fan project. The upstream [package manifest](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/package.json)
lists `UNLICENSED`. This port grants no rights to the original game or its assets.
