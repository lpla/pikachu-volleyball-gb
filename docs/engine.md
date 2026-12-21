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
assignments in [predict.s](../src/predict.s). A shot outside the table's
range falls back to simulation.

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
image. [objects.s](../src/objects.s) fills the entries before VBlank.

The title uses two [tile addressing modes][tiles]. [front.c](../src/front.c)
displays one set of patterns while [pages.c](../src/pages.c) fills the next
during horizontal blanking. The menu text is common to both sets.
[layout.mjs](../tools/layout.mjs) maps the data to 16 KiB ROM banks.

### Sound and link play

[sound.c](../src/sound.c) sends 32 four-bit samples at a time to the
[wave channel][audio]. While one packet plays, the timer interrupt mixes
the next packet from music, a voice and an impact.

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

With FFmpeg installed, `make assets-check` compares a fresh conversion with
[native/](../native/). Use `make assets` to replace those files, then `make`
to rebuild. For the original Japanese title lettering, use
`make assets TITLE_ART=ja`. Run `make assets` again to restore English.

To exercise the ROM and two linked systems, build the test library from
a local [SameBoy checkout][emulator] with its build dependencies installed.
The helper extracts the pinned revision into `build/emulator`.

```sh
sh tools/local-sameboy.sh /path/to/SameBoy
export SAMEBOY=build/emulator
make check
```

`make music-check` also needs FFmpeg, Python 3, NumPy and SciPy.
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
[audio]: https://github.com/gbdev/pandocs/blob/master/src/Audio_Registers.md
[serial]: https://github.com/gbdev/pandocs/blob/master/src/Serial_Data_Transfer_(Link_Cable).md
[emulator]: https://github.com/LIJI32/SameBoy/tree/ea667ad79aa28409f034b1fd6da7304e1844750d
