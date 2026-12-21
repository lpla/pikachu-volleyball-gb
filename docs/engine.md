# Inside a rally

Run `make rally` with a C11 compiler. [The example](../examples/rally.c) plays
one point with two computer players and a fixed seed. It uses the same
[physics engine](../src/physics.c) as the cartridge. No display, sound or
Game Boy headers are needed.

## Follow the ball

On tick 13 the left player hits the ball at (56, 91). The ball is now moving
20 units to the right per tick. The computer predicts a landing at x = 416.
On tick 30 the opponent intercepts it at (396, 227). The new prediction is
x = 360. Each prediction assumes nobody else touches the ball.

To take over the left player, replace the body of `main` in the example with
the code below. Jump on tick 3 and swing on tick 12. The ball leaves at
half the horizontal speed on tick 13. Try holding right during contact by
changing the first input field to `tick == 13`.

```c
new_match(CPU_RIGHT, 42);
for (unsigned tick = 1; !on_floor; ++tick) {
    in1 = (Input){0, tick == 3 ? -1 : 0, tick == 12};
    step();
    if (left.touch) {
        printf("Tick %u, horizontal speed %d\n", tick, ball.vx);
    }
    advance_flash();
}
return 0;
```

The [input fields](../src/physics.h) are horizontal direction, vertical
direction and a single press of the hit button. Positive Y points down.
The engine keeps one match in static memory. Read `on_floor`, `voice_sound`
and `sound` after the step. Draw the impact before calling `advance_flash()`.

## Why order matters

[The reference game loop][round] keeps scoring separate from [one physics tick][tick].
The port follows that split in [match.c](../src/match.c) and `step()`.

1. [Move the ball][world] and compute its expected landing.
2. [Choose an input][ai] for P1 if needed, then [move P1][move]. Repeat
   for P2, who can already see P1's new position.
3. [Resolve contacts][contact] in player order. The `touch` flag prevents
   repeated hits while the ball overlaps a player. [player.inc](../src/player.inc)
   implements the rules once. The compiler expands them for each side so the
   Game Boy can address both players directly.
4. Draw the result. If the ball hit the ground, use the saved impact X to
   award the point. Keep stepping during slow motion without
   awarding the same point twice.

Try `make unit` and read `net_boundary` in [rules.c](../tests/rules.c).
At (200, 192) with velocity (10, 4), the real ball bounces upward to
(210, 188). The [ordinary forecast][landing] treats that same spot as the
side of the net and predicts x = 120. The [smash forecast][smash] predicts
x = 360. Keeping all three rules preserves the opponent's mistakes.

To [choose a smash][choice], the computer can try six trajectories in one
tick. [flight.mjs](../tools/flight.mjs) precomputes the parts of those paths
that repeat. Compare [the C lookup](../tests/lookup.c) with the register
assignments in [predict.s](../src/predict.s).

- The horizontal path depends only on the starting X and speed. A smash
  can bounce off the net several times without changing that path.
- The vertical table skips to the first descent within reach of the net.
  For a net bounce at speed 1–24, a second table gives the remaining
  horizontal displacement.
- At speed 25 or more, the rise would cover at least 25 + 24 + … + 1 = 325
  units. The entire court is only 252 units tall. Follow Y until the
  next step would cross the ceiling. The original sets vertical speed
  to +1 **before** moving. After gravity the ball is at `y + 1` with
  speed +2. Look up that page again and keep counting time along the
  original X path. Restarting X here would give a different landing.
- The computer doubles the incoming speed. Above a launch magnitude of
  176 the ceiling and the net can both apply on one step. Keep the
  step-by-step predictor for these shots.

The computer also uses remainders to make decisions. Both 256 and 16
leave remainder 1 when divided by 3 or 5. [remainders.h](../src/remainders.h)
uses this to reduce a 16-bit number to a table index from 0 to 45. A
multiple of 20 must also pass the low-two-bits test for divisibility by 4.
Each decision consumes exactly the same random draws as the reference.

## From the court to the LCD

[main.c](../src/main.c) samples the buttons every refresh.
[timing.h](../src/timing.h) converts the LCD clock to 20, 25 or 30 ticks
per second. Between ticks the game can upload a score digit or a new wave
pattern. [beach.h](../src/beach.h) advances the [scenery][waves] on the
game clock and keeps its random numbers separate from the players'.

### Graphics

[sprites.c](../src/sprites.c) scales both axes of the [432 × 304 court][draw]
by 10/27. The court fits the 160-pixel width exactly. A 16-pixel offset
leaves room for the score. Only the renderer rounds coordinates.

The LCD can draw ten sprites on one scanline. A player spans three sprites
and the ball spans two. If both players jump to meet the ball at the net,
that leaves room for just two more sprites on that line. The renderer
reserves the first four [OAM][oam] entries for the ball and can drop a trail
image. [objects.s](../src/objects.s) fills the shadow table in work RAM.
Only a new drawing needs a DMA transfer at the next VBlank. Skipping
redundant transfers gives the audio timer a better chance to run on time.

[video.c](../src/video.c) handles two different ways to lose pixels.

- An interrupt between a status check and a write can push the write into
  [pixel transfer][vram]. The LCD then ignores it. On Color even a failed
  [palette write][colors] can advance the destination index. Keep the check
  and both bytes of a color together. Let interrupts run between attempts.
- A successful write can arrive too late for this refresh. If a banner is
  already visible, wait until the LCD has scanned line 55 before replacing
  its 256 bytes. The next refresh sees the complete new size. After the wait
  there is time for 88 lines. Each aligned eight-byte block is copied in
  groups of three, three and two. The longest group finishes 72 clock cycles
  after the status check, inside the 80 cycles of sprite search.

The clouds share their patterns across two scrolling bands. Update them
before the first band needs them. [art.mjs](../tools/art.mjs) verifies that
the skipped rows stay the color of the sky at every cloud size.

### Fitting five languages in one ROM

The title animates 126 tiles per frame. Each tile takes 16 bytes, so storing
432 frames for each of five languages would take 4,354,560 bytes. The entire
cartridge holds 2 MiB. To see which pixels can be reused, look at the mosaic
behind the lettering. It scrolls the same way in every language.

[The converter](../tools/pages.mjs) splits each frame into the mosaic, the
star and the logo. Identical layers share a list of tile addresses. Tiles
within a ROM bank can also be reused across lists. Each list and its tiles
fit in one 16 KiB bank, so the CPU can read a layer without switching banks
between tiles. The converter rebuilds every frame and compares it byte for
byte with the artwork before compression.

At 25 ticks per second the title has two or three LCD refreshes per tick.
On the first refresh, [pages.c](../src/pages.c) assembles the three layers
in a 2,016-byte buffer in work RAM. On the next, it copies one tile per
horizontal blank into the hidden half of video RAM. [front.c](../src/front.c)
switches [tile addressing modes][tiles] to show the completed frame. The
menu text stays in the area shared by both modes.

[Each language](../tools/languages.mjs) has a [bank](../tools/layout.mjs)
with the same layout. Changing language selects a different bank. For
example, `UI_MESSAGES` always points to five rows of 20 tile IDs. The court
loads up to 25 distinct text tiles once, so displaying a pause message
costs the same in Japanese and English. The language stays on the local
console and never enters the link protocol.

### Sound and link play

[sound.c](../src/sound.c) sends 32 four-bit samples at a time to the
[wave channel][audio]. While one packet plays, the timer interrupt mixes
the next packet from music, a voice and an impact. At 256 packets per
second this gives 8,192 samples per second.

Why does [the converter](../tools/pcm.mjs) put silence at 8? The midpoint
of 0 and 15 is 7.5. Feeding rounding error back into the next sample
would turn a string of zeros into alternating 7s and 8s, a 4,096 Hz tone.
An integer midpoint gives a constant table. During a run of silent packets
the timer still advances the music, but leaves the first constant table
playing. Restarting the channel would interrupt it 256 times per second.

Effects have two encodings in [the same bank](../tools/audio.mjs). The
lower half uses levels 0–8. Adding a halved sample (0–7) then fits in four
bits, so a carry can never corrupt the other sample in the byte. When
only one effect plays, setting address bit 13 selects the 0–15 copy in the
upper half. Halving the output gain keeps its level close to the mix.

[link.c](../src/link.c) exchanges one byte per player per tick over the
[serial port][serial]. Both machines simulate the same input pair and
queue the next one. This adds one tick of input delay.

## Testing changes

`make verify` builds the ROM, checks the cartridge layout and runs the C
rules and conversion tests. For comparisons with the original JavaScript,
point `REF` at a local checkout of [this revision][ref]. No npm install is
needed.

```sh
export REF="/path/to/pikachu-volleyball"
make reference
```

[oracle.mjs](../tests/oracle.mjs) feeds the same controls and random numbers
to the JavaScript engine and both desktop C implementations. A mismatch
identifies the first differing tick and fields.

To edit translations, change [languages.mjs](../tools/languages.mjs).
[opening.mjs](../tools/opening.mjs) uses the Japanese and Korean title art
from the reference atlas. [ui.mjs](../tools/ui.mjs) draws the options,
banners and court messages. If a translation needs new Japanese, Korean or
Chinese characters, unpack the 8 px and 12 px monospaced BDF archives from
[Fusion Pixel 2026.11.10](https://github.com/TakWolf/fusion-pixel-font/releases/tag/2026.11.10)
into the same directory and run `node tools/font/subset.mjs /path/to/unpacked/fonts`.

With `REF` set and FFmpeg installed, run `make assets` to regenerate
[native/](../native/), then `make` to rebuild the cartridge. All languages
ship together. Use `make assets-check` to compare a fresh conversion with
the committed files.

To exercise the ROM and two linked systems, build the test library from
a local [SameBoy checkout][emulator] with its build dependencies installed.
The helper extracts the pinned revision into `build/emulator`.

```sh
sh tools/local-sameboy.sh /path/to/SameBoy
export SAMEBOY=build/emulator
make check
```

`make stress` checks all 36,989,106 inputs to the C smash lookup against
the scalar predictor. [shot_rom.c](../tests/shot_rom.c) calls the linked
assembly directly on boundary cases and a deterministic sample. It checks
the result, stack and ROM bank with interrupts off. Use the full game to
measure frame times.

The same target plays eight 30 Hz practice sessions on each
model with music and effects enabled. Button timing selects the seed.
[check.mjs](../tests/check.mjs) verifies each rally against JavaScript and
prints the cost of the same plays by tick number. In `build/*-stress-*.csv`,
`elapsed` counts T-cycles from VBlank to `FRAME_END`, including interrupts
and LCD waits. A refresh lasts 70,224 T-cycles. The `physics` column measures
a part of that interval, so do not add the two columns.

`make music-check` records a full loop and the start of the next one on
both models. [music.py](../tests/music.py) aligns the introduction once,
checks the quiet passage at 0.60–0.80 seconds and compares the full track
in the 80–3,700 Hz band. This test needs FFmpeg, Python 3, NumPy and SciPy.

`make clean` removes the entire `build/` directory, including the test library.

[ref]: https://github.com/gorisanson/pikachu-volleyball/tree/6bc096ad9e25137ae27eb536a6eac1d056be7506
[round]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/pikavolley.js#L330
[tick]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L303
[world]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L398
[ai]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L803
[move]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L496
[contact]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L678
[landing]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L738
[choice]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L908
[smash]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js#L965
[waves]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/cloud_and_wave.js
[draw]: https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/view.js#L462
[oam]: https://github.com/gbdev/pandocs/blob/master/src/OAM.md
[tiles]: https://github.com/gbdev/pandocs/blob/master/src/Tile_Data.md
[vram]: https://github.com/gbdev/pandocs/blob/master/src/Accessing_VRAM_and_OAM.md
[colors]: https://github.com/gbdev/pandocs/blob/master/src/Palettes.md
[audio]: https://github.com/gbdev/pandocs/blob/master/src/Audio_Registers.md
[serial]: https://github.com/gbdev/pandocs/blob/master/src/Serial_Data_Transfer_(Link_Cable).md
[emulator]: https://github.com/LIJI32/SameBoy/tree/ea667ad79aa28409f034b1fd6da7304e1844750d
