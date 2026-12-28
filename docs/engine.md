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

The iterative loop checks height first. Above the net (`y < 177`) it
can fall through to the vertical step without checking X. It also checks
the high byte of the step budget only when the low byte runs out. These
shorter paths preserve every predicted step, including the final one.

The computer also uses remainders to make decisions. Both 256 and 16
leave remainder 1 when divided by 3 or 5. [remainders.h](../src/remainders.h)
uses this to reduce a 16-bit number to a table index from 0 to 45. A
multiple of 20 must also pass the low-two-bits test for divisibility by 4.
In Classic each decision consumes the same random draws as the reference.
The web version normally uses `Math.random()`. The cartridge uses a
16-bit generator seeded from menu timing. For a meaningful comparison
[the test](../tests/oracle.mjs) supplies the same stream to both.
The original Windows executable's random sequence remains unknown.

The comparison also reads the sound flags after each step. The reference
can request several sounds at once. The cartridge mixes one voice with
one impact. [The test](../tests/oracle.mjs) checks the selected pair in
both builds of the C engine and in traces from the cartridge. For example,
jumping and smashing together selects the smash voice. A ball impact
can still sound on the same tick.

## Story and match format

[The title](../src/front.c) keeps its cursor separate from the last
confirmed game. **B** restores the highlighted entry. Only the title
can start a demo. [Options](../src/options.c) edits the five global
settings. Its language row is the only place that calls
`change_language()`. Link shares the font and cursor code, with a
separate screen for selecting the clock owner and peer.

The first row shares its current side with the match through `human_right`.
Left and Right set an absolute side. Leaving the row or showing the title
again resets it. [The packer](../tools/sides.mjs) finds duplicate patterns
in the four unselected labels and uses the freed space for the reverse
label or two badges. At runtime a direction change writes two rows of
14 background tile IDs. The 25 objects in the rotating burst stay untouched.

The PC game retains a waiting position in each player object. A new
match resets both players, including the two new boldness draws.
`reset_players` saves each seat's last `stand` before that reset and
restores it only in single-leg Classic and the demo. This keeps both
legs, Story opponents and cable peers independent of previous matches.

The PC decrements its 900-update demo counter before dispatching the
court phase. Serve preparation and the fade between points count too.
The six slow-motion steps last 200 ms each. At 30 Hz, five intervening
rate ticks for each step consume no demo time. Update 900 returns to
the studio before the next physics step. The 538-refresh wait on the
title uses the LCD clock and is independent of the selected speed.

[The results screen](../src/modes.c) tracks two independent counters.
`round_index` identifies the opponent and beach. `leg` distinguishes the
first game from the return game. A side change preserves both scores.
Only a win advances the round. After a loss or a tied total, starting
again resets both counters, clears the scores and loads Dawn. Each game
ends at three points in Story and fifteen in Classic and Link.

The right side serves first in Story, then service alternates with the
total number of points. During the celebration `server` still names the
scorer. [The match loop](../src/match.c) updates it just before calling
`serve()`. Moving the first ball after `new_match()` avoids drawing two
more random numbers for the players' opening styles. Classic keeps its
left opening serve and winner-serves rule.

Only Story calls `story_opponent()` after `new_match()`. When the human
hits the ball, one draw determines whether the opponent follows the
predicted landing immediately. The threshold rises from 1 to 9, 12, 14
and 16 out of 16. On a late read the CPU follows the ball's current X
for 15 ticks. A power serve travels 20 court units per tick and can
cross the net from the service position in eight ticks. Since the
receiver can get ready before service, limit that delay to 0–7 ticks
on the opening shot. The server uses the same skill threshold to decide
when to attempt a jump serve. Both sides use the original movement,
collision and shot rules.

When the ball is safely on the other side, the first opponent returns
to the middle of its own half. From round two that target moves four
walking steps (24 court units) toward the net. Mirror the position when
the human switches sides. Later opponents also consider a jump against
shots travelling three units per tick faster. This changes when they
attempt a block. Their jump height, foot speed and hitbox stay the same.

[The CPU](../src/player.inc) rejects a block outside the contact radius
and a dive against a high ball before doing any of the more expensive
tests. The jump threshold depends on the boldness drawn at service,
so it can be cached for the whole rally. Reading the low bits of
`rng` during a serve leaves the generator untouched. Moving the distance
test ahead of that read preserves the order of every random draw.

A centered contact can send the ball back to the same player indefinitely.
After four successive touches by the CPU, aim 20 units behind the next
landing, toward the back line. This leaves room for the largest movement
dead zone of 12 inside the 32-unit half-width. A normal off-center bump
then sends the ball toward the net. A human touch or a new serve resets
the count. This adjustment is confined to Story.

For a pair of games, the second game starts with the first seed. The
opening side stays fixed while the people swap, giving each the first
serve once. The court always shows the left score first. Only the result
screen uses `human_right` to add up the scores from each player's point
of view. A 5–4 win for the right side twice is a 9–9 draw.

Bank 1 holds the atlas and `game_frame()`. The main loop keeps it selected
between refreshes, so the call costs the same as a call within one bank.
[The packer](../tools/pack.mjs) checks the address and rejects overlaps
between the mode screens and the compressed title.

## From the court to the LCD

[main.c](../src/main.c) samples the buttons every refresh.
[timing.h](../src/timing.h) converts the LCD clock to 20, 25 or 30 ticks
per second. Between ticks the game can upload a score digit or a new wave
pattern. [beach.h](../src/beach.h) advances the [scenery][waves] on the
game clock and keeps its random numbers separate from the players'.

After a point, the sixth slow-motion step ends the rally. The reference
then spends five ticks fading out and 30 ticks showing READY. Counting
the last slow step again adds 40 ms per point at 25 Hz. Link keeps the
six-tick gap used by v0.7.0 because the two consoles exchange inputs
without a separate signal to start the next serve.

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

Story ends at three points, so [the scoreboard](../src/fonts.c) can use
the four patterns for the tens digit to show the round. A two-leg game
can go to fifteen. Its side marker uses four footer patterns reserved
for cable messages. The renderer restores those patterns on disconnect.
[The horizon](../tools/coastline.mjs) fits the original 49 mountain
patterns. Rallies keep the same sprite budget and moving clouds.

[video.c](../src/video.c) handles two different ways to lose pixels.

- An interrupt between a status check and a write can push the write into
  [pixel transfer][vram]. The LCD then ignores it. On Color even a failed
  [palette write][colors] can advance the destination index. During a
  visible scanline, keep the status check and the write together. The
  [fade handler](../src/lighting.c) normally writes colors in VBlank.
- A successful write can arrive too late for this refresh. If a banner is
  already visible, wait until the LCD has scanned line 55 before replacing
  its patterns. The next refresh sees the complete new size. After the wait
  there is time for 88 lines. Each aligned eight-byte block is copied in
  groups of three, three and two. The longest group finishes 72 clock cycles
  after the status check, inside the 80 cycles of sprite search.

At 25 Hz several refreshes can request the same banner size.
`visible_banner` remembers the last one. For each language,
[ui.mjs](../tools/ui.mjs) compares adjacent sizes in eight-byte blocks.
The renderer copies from the first changed block through the last. A first
frame or a skipped size needs all 256 bytes. [The asset tests](../tests/tools.mjs)
rebuild each size from these partial copies and compare it with the full image.

[The sky interrupt](../src/sky.c) gives the upper and lower cloud bands
different speeds. The two middle clouds share lines 32–55 with READY.
The LCD has one horizontal scroll offset per line, so the middle pair
changes size in place. Switching that offset each time READY blinks
would also move both clouds. All three bands share six animated patterns.
Update them before the top band needs them. [art.mjs](../tools/art.mjs)
checks the upload bounds and keeps the sky clear of the 49 patterns
that Story replaces at the horizon.

### Fitting five languages in one ROM

A scrolling figure needs three inks for its yellow fill, green backdrop
and dark outline. The logo adds one ink, which fits in the fourth slot of
a background palette. The red burst adds two. If the burst and the mosaic
share a tile, using slot 1 for red makes the yellow disappear whenever a
figure crosses the edge of that tile.

[The converter](../tools/opening.mjs) gives the burst its own sprite
palette. Twenty-five 8×16 objects form seven columns. They stay in place
while their patterns change. The transparent pixels expose the same
mosaic as the rest of the screen. On DMG, OBP0 maps the lettering and
red fill to the two lightest shades. On CGB, the logo and mosaic share
three identical inks through every step of the fade.

Each of the 432 frames uses 25 mosaic tiles, 52 logo tiles and 50 sprite
tiles. At 16 bytes per tile, five translations would take 4,389,120
bytes in a 2 MiB cartridge. [The packer](../tools/pages.mjs) stores each
distinct layer once. The burst repeats every nine steps independently of
the mosaic, so most frames need only three bank/address pairs. Each
layer fits in one 16 KiB ROM bank in the order the LCD transfer needs.
This lets [pages.c](../src/pages.c) stream directly from ROM without a
frame buffer in work RAM.

The 25 Hz animation has two or three LCD refreshes per step. Sprite
fetches shorten HBlank on lines 0 through 55. The CPU sleeps until line
56, then copies one tile per HBlank. On the first refresh it writes
the logo and 12 mosaic tiles to the hidden background page. On the second
it writes the remaining 13 and replaces the 50 sprite patterns. The LCD
has already scanned the burst, so the new pixels first appear after
[front.c](../src/front.c) switches [tile addressing modes][tiles] at
VBlank. Sprite addresses always start at $8000. IDs 78 through 127
keep the burst clear of both background pages.

The 128 shared patterns at $8800 hold 44 static tiles, 16 for the active
label, four arrows and four quiet labels of 16 tiles each. The first menu
row starts on line 64. A cursor move cannot wait for the burst to finish.
It updates the upper row first and copies only eight bytes per HBlank
while sprites are visible. The quiet labels stay in VRAM, so changing
the selection only requires one 256-byte pattern transfer.

All languages use the same nine-step pulse and the Japanese outline.
[The lettering code](../tools/lettering.mjs) fills holes left by the
original glyphs before drawing a translation. The angle belongs to the
Japanese lettering itself. The other scripts rise one pixel every two
columns while the outline expands around the same anchor. [The asset tests](../tests/tools.mjs)
decode the packed pixels and compare the edges of every row and column
to the Japanese version, including the initial zoom.

### Screen changes and fades

Turning off the LCD gives the CPU unrestricted video memory access,
but the screen goes white even with a black palette. When opening a
menu, [`blank_menu()`](../src/front.c) waits for the start of VBlank,
hides the sprites and sets every color to black. The LCD keeps scanning
while the game replaces the patterns and map. The next scene becomes
visible only after its data is ready.

Why clear the sprites if the screen is black? A leftover court sprite
below line 55 can shorten the horizontal blanking interval (HBlank)
needed by the tile copier. Clearing the shadow table in work RAM has
no effect on hardware OAM until a DMA transfer runs. On Color, even a
hidden sprite can cost time, so the game transfers the cleared table
before loading the new screen. [The title test](../tests/title.c)
checks for blocked writes during loading as well as late cursor changes
and early sprite uploads once the title is visible.

[`menu_screen()`](../src/pages.c) picks a copier for each batch of up to
64 tiles. The fast path uses the stack to move one tile per HBlank and
keeps interrupts masked. If a cursor sample is still playing, smaller
writes leave gaps for the audio timer. Switching languages quickly is
a useful way to exercise both paths in a single visit to Options.

The title runs at 25 steps per second. After a local selection the
screen reaches black on step 16. Court loading starts on step 20 and
the voice can keep playing during the upload. Starting the music too
early would cut off the last packets. Link keeps its 30-step selection
delay. These counters are independent of the match speed.

A fade has a separate deadline. The score starts on line 0, so a change
during the first few lines can split one digit across two shades.
[Lighting](../src/lighting.c) prepares the next shade in work RAM, then
registers a one-shot VBlank handler. On Game Boy, it writes the background
and both sprite registers together and skips levels that map to the same
shades. On Color, a court uses eight background palettes and five sprite
palettes. The handler copies the background colors first, checking for a
[waiting audio packet](#streaming-pcm) between groups. It removes itself
after the update. A rally at constant brightness pays no handler cost.

[Each language](../tools/languages.mjs) has a [bank](../tools/layout.mjs)
with the same layout. Changing language selects a different bank. For
example, `UI_MESSAGES` always points to five rows of 20 tile IDs. The court
uses up to 25 different text tiles. The language stays on the local
console and never enters the link protocol.

[Pause controls](../tools/pause.mjs) use a complete 20-tile strip.
During pause the score cannot change, so the strip temporarily borrows
slots 0–19. The side marker at 21–24 stays available. Before clearing the
strip or reporting a disconnect, [video.c](../src/video.c) restores the
alphabet. A and B on the solo help page do not feed a future jump or hit.

A pause also stops the court fade. If the fade has reached black, the
tile map can contain the right message while every pixel on the LCD
has the same shade. [lighting.c](../src/lighting.c) keeps the last fade
level in one byte. Pausing or losing the link temporarily displays the
court at full brightness. Resuming restores the saved level before the
next game update. The pause and cable tests check the bottom eight lines
of the LCD as well as the tiles in video memory.

The audio interrupt can move the input poll relative to the LCD. In
solo rallies a second B sample after rendering closes the gap for a tap
near the end of a refresh. It only records a pending edge for the next
step if B was up at the main poll. Link uses the exchanged inputs alone.
[The timing sweep](../tests/input.c) offsets a short press across the
refresh and also holds B across multiple polls.

[The Latin title font](../tools/sport.mjs) stores five bits per row.
The advance changes with label length, while each stem stays in the same
columns from top to bottom. [The asset tests](../tests/tools.mjs) read
the packed active and resting glyphs separately. The settings and Link
pages use eight-pixel side margins. Row 135 holds the Spanish accent,
row 142 is the baseline and row 143 remains clear under the lettering.

### Streaming PCM

[sound.c](../src/sound.c) sends 32 four-bit samples at a time to the
[wave channel][audio]. While one packet plays, the timer interrupt mixes
the next packet from music, a voice and an impact. At 256 packets per
second this gives 8,192 samples per second.

A Color fade and the timer can both fall due during sprite DMA. Waiting
for the whole palette transfer would delay the sound. Running the full
mixer first could delay the score colors past line 0. Instead, when the
timer request is pending, `play_due_wave` can send the 16 prepared bytes
and their gain from high RAM. It sets bit 2 of `buffered` and leaves the
timer request pending. The timer then skips playback for that packet and
prepares the next one. Only the timer advances the sample pointers.

[The cartridge test](../tests/sameboy.c) checks each transfer through the
channel trigger. At normal speed, one sample lasts 512 T-cycles and a
packet lasts 16,384. Repeated silence can skip whole periods, so the test
measures the distance to the nearest multiple of a period. It also
rejects an early second trigger. The allowance of three sample times
is a regression threshold for the tested scenes.

Why does [the converter](../tools/pcm.mjs) put silence at 8? The midpoint
of 0 and 15 is 7.5. Feeding rounding error back into the next sample
would turn a string of zeros into alternating 7s and 8s, a 4,096 Hz tone.
An integer midpoint gives a constant table. During a run of silent packets
the timer still advances the music, but leaves the first constant table
playing. Restarting the channel would interrupt it 256 times per second.

[The converter](../tools/audio.mjs) pads the **start** of the first
music bank. The last packet then ends exactly at `$7fff`. Reading its
16 bytes advances HL to `$8000`, the same boundary as every other bank.
The mixer only needs to check for the end of the song at that boundary.
It saves the next address directly. The low byte wraps every 16 packets,
which is the only time the high byte can change.

[High RAM](../src/vectors.s) holds a 16-byte mix buffer and its output
gain. A direct `LDH` store here takes 12 T-cycles, saving four cycles on
each byte copied from ROM. The same addressing mode lets the iterative
[flight predictor](../src/predict.s) update its two-byte step budget
without spilling another register. The linker allocates both areas after
the runtime's DMA code. [pack.mjs](../tools/pack.mjs) checks the limit.

Effects have two encodings in [the same bank](../tools/audio.mjs). The
lower half uses levels 0–8. Adding a halved sample (0–7) then fits in four
bits, so a carry can never corrupt the other sample in the byte. With
music off and a single effect playing, address bit 13 selects the 0–15
copy in the upper half. Halving the output gain keeps its level close
to the mix.

### Following an effect through the mixer

The converter puts padding **before** each effect so it ends exactly
on a 256-byte boundary. For example, the jump lasts 123 packets of
16 bytes each. In its bank it starts at `$4050` and ends just before
`$4800`. Adding 16 to the low address byte usually leaves the high byte
alone. Only a carry can end the sound, so only then does the timer
compare the next page with `$48`. There is no separate length counter.

The timer keeps the high bytes in B and C for the voice and the
impact. Zero is safe as an idle marker because the switchable ROM window
starts at `$4000`. Bit 13 selects the wide copy for a solo effect.
When the pointer crosses a page, the timer clears that bit before
checking the end. Otherwise a solo effect could read into the next
sample. A register holds the nibble mask `$ee` during attenuation,
saving four T-cycles per byte after an eight-cycle setup.

### Playing the Game Boy arrangement

Start with [song.mjs](../tools/song.mjs). Each bar has 16 slots per
channel. A note starts an attack, a dash extends it and a dot means rest.
For example, the last six slots of the second bar play C4 D4 E4 G4 C5 E5
on pulse 2 while pulse 1 bends a held G5. The wave channel shares
sampled drums with effects. Noise supplies the cymbals.
To change a note, edit the bar and run
`make`. No asset conversion is needed.

[score.mjs](../tools/score.mjs) compiles the notes into [register
values](../src/score.h). For a pulse at frequency *f*, the timer period
is `2048 − round(131072 / f)`. The lowest pulse frequency is 64 Hz,
so the bass generally plays an octave higher than on the recording.
The arrangement uses the gaps in the bass line for short harmonies.
A 12.5% pulse reinforces the octave in the repeated riff. Widening
every pulse to 50% would remove that octave along with the other even
harmonics. Instead the opening and the sustained brass use a 25% pulse.
The upper notes on pulse 2 during the intro and riff use a 50% pulse.
Wider pulses also change the fundamental level, so the compiler sets the
attack volume for each phrase. None of these choices cost time in the
interrupt handler.

A sixteenth at 150 BPM takes 25.6 timer interrupts. Rounding each one to
26 would slow the tune down. The compiler rounds absolute onsets, then
stores the intervals between them. Skipping rows without register
writes or drum triggers saves 99 bank visits in a 416-slot loop.
[score.c](../src/score.c) carries
the remaining fraction across the 41.6-second loop. The interrupt starts
any pending wave packet **before** it checks the row countdown. Only a
new row needs the score bank. The player borrows the bank window, writes
the pulse registers and starts any noise or sampled percussion.
It restores the interrupted ROM bank before returning.

### Sharing the wave channel

In GB mode, CH3 plays both short drum samples and effects.
[drums.py](../tools/drums.py) reads the stereo mix as mono at
44,100 Hz. In the first pass through the tune, the same hits recur
against different chords. Aligning the transients before averaging
keeps the repeating waveform in phase. A hit can arrive 438 samples
late. Ignoring that difference almost cancels parts of the low kick.

The converter averages complex spectra in 1,024-sample windows. It
attenuates bins where the power of the average is small compared with
the average power. This suppresses unrelated notes. A melody that
repeats with the drum can still leak through. Frequencies above
4,096 Hz are lost when resampling to the wave channel rate.

The noise channel supplies a short burst at each cymbal attack.
[The compiler](../tools/score.mjs) distinguishes a kick with a closed
hat from a kick alone. Only the former needs noise. A backbeat also
carries a hat. The 15-bit noise sequence uses NR43 = `$02`. A closed
hat starts at volume 3 and decays one step every 1/64 s. A crash
starts at 4 and decays every 3/64 s. The hardware drives both envelopes.
This approximates the timing and brightness of the cymbals. The
original high-frequency waveform cannot be recovered from CH3.

Bank 125 holds nine sounds, including a snare roll that would fall
between the sixteenths of the [score](../tools/song.mjs). Each sound
starts on a 256-byte boundary. The row needs only the high byte of
its address and a packet count. The compiler strips silent tails.
The next hit replaces the previous one. A rest lets the sample finish.

When a voice begins, the timer selects a half-volume copy by setting
address bit 13 for that packet. The address stored for the next packet
still points to the original. Each four-bit sample of that copy is at
most 7. Adding a voice at 0–8 fits in four bits. If an impact also
arrives, halve the sum again before adding the impact. With no drum
playing, start from a silent base of four per nibble. A full song in
PCM mode spans 21 banks, so the timer halves those samples on demand.

NR50 sets the gain of the entire stereo output. GB mode keeps
it fixed so a sound effect cannot turn down the pulses. Pause freezes
the score and PCM cursors and disconnects the music channels through
NR51. Hardware length counters and envelopes can still expire.

### Link play

[link.c](../src/link.c) exchanges one byte per player per tick over the
[serial port][serial]. Both machines simulate the same input pair and
queue the next one. This adds one tick of input delay. P1 sends an
offer before either system starts the music. The top three bits identify
a single game, the first leg or the return leg. A fresh game cannot join
a return leg. The remaining five bits encode speed (two bits), music
(two bits) and effects (one bit). A fourth speed or music value is invalid.
Language never crosses the cable.

P2 stores its own settings at the start of the series. Only the active
format changes, leaving the local preference in `two_legs`. On exit
`leave_modes()` restores the speed and audio settings. P1 keeps the
clock even when both machines swap their controls for the second leg.

The LCD refreshes about 59.73 times per second. At 30 game ticks per
second, most commands arrive two refreshes apart, but roughly once in
219 refreshes there are two consecutive sends. If P2 checks the serial
register just before the last bit arrives, polling once per VBlank
would leave the receiver unarmed for the first bits of the next byte.

During play only P2 enables the [serial vector](../src/vectors.s) at
`$0058`. The interrupt saves both the byte it sent and the byte it
received, then arms the next transfer. Two slots let the main loop
finish the previous tick while another pair arrives. The interrupt
publishes a pair by advancing `produced` after both writes. The main
loop advances `consumed` after both reads. Both counters wrap at 256,
and their unsigned byte difference gives the queue depth. Overflow
ends the session so the two games cannot silently diverge. The clock
owner and all single-system games leave this interrupt disabled.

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

To regenerate audio and graphics, install FFmpeg, Python 3, NumPy and
SciPy. With `REF` set, run `make assets` to regenerate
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

The same target replays eight continuous rallies at 30 Hz on each
model with music and effects enabled. Button timing selects the seed.
To preserve these long sequences after removing the practice menu, the
[runner](../tests/sameboy.c) sets the score target to zero and assigns
the CPU players in emulator RAM once before the first tick. This only
applies to profiles 7 and 8. The localized intro fixture sets the language
before drawing the studio logo. The language tour reaches the same
translations through Options using buttons alone.
[check.mjs](../tests/check.mjs) verifies each rally against JavaScript and
prints the cost of the same plays by tick number. In `build/*-stress-*.csv`,
`elapsed` counts T-cycles from VBlank to `FRAME_END`, including interrupts
and LCD waits. A refresh lasts 70,224 T-cycles. The `physics` column measures
a part of that interval, so do not add the two columns.

An audio interrupt arrives every 16,384 T-cycles. A small change in
timing can move one whole interrupt into or out of a measured frame.
Use `make stress-phase` to replay the same difficult smash with seven
different delays **before** setting the options. Keep the final wait
at 129 refreshes so the seed stays fixed. The resulting CSVs let you
compare the same frame and the maximum over the entire rally separately.

Use `make title-check` to run the return-to-title test alone. It also
runs under `make check`. Use `make modes-check` to play all five rounds,
lose in round two, restart at Dawn and verify two-leg totals. The controller
in [modes.c](../tests/modes.c) only supplies button presses. The test
also checks the scanline budget, audio channels and return to Classic.
[The cable test](../tests/cable.c) connects a Game Boy and Game Boy Color,
checks that P2 is listening for every data bit, compares both traces
across the two games and checks the final draw. Frame timing on each
system starts at its own VBlank.

Run `make classic-check` to play both initial sides, check the return
leg and compare two histories using only buttons. The second match in
both histories starts with seed 24997 and boldness 3. Its two CSVs per
model show why the return at step 56 changes. The test also checks all
four manual exits from the demo and independently counts updates at
all three speeds. Only the longer exhibition in `tests/sameboy.c`
disables the countdown, before the first tick of that fixture.

For a longer test, `make endurance` runs 240 returns to the title per
model. It enters a match twice with each language and sound setting,
pauses, resumes and leaves through the pause menu. The remaining
returns exercise the language row, the Link selector and closing Options.
It also plays two legs with GB music on both systems. The test starts
P2 with PCM and checks the settings on every tick. The second run swaps
the console models.

`make difficulty` runs the [desktop comparison](../tests/difficulty.c)
alone. For each of five rounds, play 2,000 fixed seeds per side and
strategy. One controller chases the predicted landing and swings when
close. Two others serve hard with a flat or high shot and aim straight
on subsequent smashes. Count untouched serves, 3–0 wins, CPU wins and
unfinished matches separately. The test compares opponents against
these inputs. Human difficulty still needs playtesting.

`make music-check` records a full loop and the start of the next one on
both models. [music.py](../tests/music.py) aligns the introduction once,
checks the quiet passage at 0.60–0.80 seconds and compares the full track
in the 80–3,700 Hz band. This test needs FFmpeg, Python 3, NumPy and SciPy.

Use `make stress-gb` to repeat the eight rallies with GB music.
Extra button presses precede the same idle interval. Compare the
`*-gb-stress-*.trace` files to their PCM counterparts to check that
the plays match.

`make arrangement-check` compares the actual pulse attacks against the
[score](../tools/song.mjs) and checks loop timing on both models.
[The test](../tests/arrangement.mjs) checks the clock, envelope and trigger
time of every cymbal against the score. It reconstructs the
first loop from the sample bank and the written drum pattern, then
compares every packet against wave RAM. For effects it reconstructs the
jump and a three-way overlap from a music-only run and the original
effect bytes. The two sides of each packed byte are checked separately.
It also exercises pause, resume and return to the title. The pitch check
measures how closely the hardware plays the written notes. Deciding
which voices to keep from the recording is a separate musical judgment.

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
