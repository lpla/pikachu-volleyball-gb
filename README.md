# Pikachu Volleyball GB

An unofficial port of the 1997 Windows game [Pikachu Volleyball](https://gorisanson.github.io/pikachu-volleyball/en/)
for **Game Boy** and **Game Boy Color**.

**[Download PikaVolley.gb](https://github.com/lpla/pikachu-volleyball-gb/releases/latest/download/PikaVolley.gb)** · [Play in your browser](https://pacofonix.itch.io/pikachu-volleyball-gb) · [Controls](#play) · [Languages](#choose-a-language) · [Build](#build) · [Changes](CHANGELOG.md) · [Releases](https://github.com/lpla/pikachu-volleyball-gb/releases)

<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="docs/images/rally.png">
  <img src="docs/images/rally.gif" alt="The same rally on the original beach in four shades of gray on Game Boy and in color on Game Boy Color">
</picture>

- **1P CPU** brings back the original dives, smashes and sampled voices in a race to 15.
- **[Story](#story)** takes you from sunrise to the moonlit final. Win five rounds in a row to lift the cup.
- **[2P Link](#two-players)** lets two players face off over a link cable. Each player can choose a different language.

**In the browser**, press **Enter** for Start, use the arrows to move and aim,
**Z** to jump and **X** to smash. **Shift** is Select. Click **?** for the
controls or to restart in monochrome. On touchscreens, use the on-screen buttons.
For 2P Link, download the ROM and connect two systems.

Open the same **2 MiB ROM** in a Game Boy or Game Boy Color emulator, or
copy it to a compatible MBC5 flash cartridge. Both systems run at normal CPU
speed. The game needs no save RAM or battery.

## Play

Press **Start** to skip the intro. On the first title entry, press **←** or
**→** to choose your side in Classic, then **A** or **Start** to play. You
start on the left by default. The left side always serves first, so the
computer opens if you choose the right. The first player to 15 points wins.
In Two Legs you switch sides for the return match.

Leave the title idle for a demo. It returns to the studio logo after 900
game updates, including serve preparation and the pauses between points.
Classic and the demo remember where each computer player prefers to wait
until power-off. Story, Link and Two Legs start from neutral positions.

**Try a spike from the left.** Jump with **A**, release it, then press **B**
in the air. Hold **↓** and **→** together as you meet the ball.

| Button | Action |
| --- | --- |
| ← / → | Move |
| A or ↑ | Jump |
| B in the air | Prepare a smash. Contact with the ball is automatic. |
| ↑ / neutral / ↓ on contact | Aim high, straight ahead or down. Release A to aim straight or down. |
| ← or → on contact | Double the horizontal speed of a smash |
| ← or → and B on the ground | Dive |
| Start | Pause or resume. Skip the celebration after a match. |
| Select | Leave a paused game, demo or link session |

In a paused single-player match, **A** shows how to aim low. The arrow
points toward the net, including after switching sides. Press **A** or
**B** to close the tip, **Start** to play or **Select** to leave.
In Link the pause strip shows only **Start** and **Select**.

### Options

Use **↑ / ↓** on the title screen to highlight a game or **Options**.
Press **A** or **Start** to open the highlighted entry. In Options, use
**↑ / ↓** to pick a row and **← / →** or **A** to change the value.
Changes apply immediately. **Start** has no effect here. Press **B** to
return to the title and choose a game.

| Option | Choices |
| --- | --- |
| Format | One match or two legs with a change of sides |
| Speed | 20, 25 (default) or 30 game ticks per second |
| Music | PCM (default), GB or off |
| Effects | Voices and impacts on (default) or off |
| Language | English, Japanese, Korean, Traditional Chinese or Spanish |

Classic and Link play to **15 points**. Story plays to **3 points**
per game. All three use the same settings. In Link, P1 supplies the
first four and each player keeps their own language.

### Choose a language

![Title screens in English, Japanese, Korean, Traditional Chinese and Spanish](docs/images/titles.png)

On the title screen, choose **Options** below **Story**. From **1P CPU**,
press **↑** and **A**, then **↑** again to reach **Language**.
Press **→** once for Japanese or **←** once for Spanish. The order is
English → 日本語 → 한국어 → 繁體中文 → Español.
Press **B** to return to the title. Your choice lasts until reset or power off.

### Choose the soundtrack

**PCM** plays a sampled version of the original recording. For the
[Game Boy arrangement](tools/song.mjs), select **Music** and press
**→** once to choose **GB**. The two pulse channels play the tune and
the bass. The wave channel plays [drum samples](tools/drums.py) taken
from the recording. The noise channel adds the cymbal attacks.

**Effects** controls the sampled voices and impacts independently.
Turn off Music to hear just the effects, or turn off both for silence.

### Story

![The five rounds of Story at dawn, noon, sunset, dusk and night](docs/images/stages.png)

Choose **STORY** on the title screen. Win five rounds from dawn to the
moonlit final. The cup above the net shows your progress. Each game is
first to three points at your chosen speed.

The computer serves first. Service changes after every point. From round
two, opponents wait closer to the net and try to block faster shots.
After a win, press **A** to advance. After a loss, **A** starts a new
run at round one. **B** leaves Story. After winning the cup, press **A**
to see the credits, then **A** again to return to the title.

### Play both sides

In **Options**, change **Format** from **ONE MATCH** to **TWO LEGS**.
Play once on each side and add the two scores. Look for **YOU** beside
your score. The opening serve changes hands when you swap sides. In
Story, you serve first in the second game.

The higher total wins. Classic and Link allow a draw. In Story, you need
a higher total to advance. A tied total ends the run just like a loss.

### Two players

Connect two systems running the same ROM. Each player can use a different
language. Choose the second option (`2P LINK`) on both title screens, then
choose **P1** on one and **P2** on the other. P1 sets the format, speed,
music and effects in **Options** before entering Link. Press **A** or
**Start** on both systems to connect. Either player can
pause or resume. For two legs, confirm the side change on both systems.
Keep the same link roles. P2's own settings return when you leave.
If `LINK LOST` appears, press **Select** on both systems and reconnect.

## Build

The port uses C and SM83 assembly. The [engine guide](docs/engine.md)
shows how the game fits a 432 × 304 court on a 160 × 144 screen while
keeping the original coordinates for collisions and shot prediction.

Install [GBDK-2020 4.5.0](https://github.com/gbdk-2020/gbdk-2020/releases/tag/4.5.0),
GNU Make and Node.js 24. The converted graphics and audio are in [native/](native/).
The build runs offline with no npm dependencies.

```sh
export GBDK_HOME="/path/to/gbdk"
make
```

The finished ROM is `build/PikaVolley.gb`. The build also writes debugger
symbols to `build/PikaVolley.sym`. To package the ROM for itch.io, see the
[optional browser build](web/README.md).

With just a C11 compiler and Make, run `make rally` to follow a point in the
terminal or `make unit` to try the [rules](tests/rules.c).

Run `make input-check` with a built SameBoy tree to test quick taps,
held buttons and repeated pauses on DMG, Pocket and Color. The longer
`make input-sweep` checks the smash button at 64 positions within a refresh
with and without contact bounce. It also checks that a long press triggers
only once. Run `make classic-check` for the side selector, CPU memory and
demo timing, and `make modes-check` for both formats across all languages.
Run `make check` for the main regression suite.

## Credits

Game Boy and Game Boy Color port by **Leopoldo Pla ([@lpla](https://github.com/lpla))**.

The 1997 Windows game was created by SACHI SOFT / SAWAYAKAN Programmers
and Satoshi Takenouchi. This port adapts the physics, computer opponents,
graphics, music and sound effects from
[Kyutae Lee’s reconstruction](https://github.com/gorisanson/pikachu-volleyball).

Some menu and in-game characters come from [Fusion Pixel](https://github.com/TakWolf/fusion-pixel-font).
The [font license and credits](tools/font/OFL.txt) apply to that subset.

This is an independent fan project. The upstream [package manifest](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/package.json)
lists `UNLICENSED`. This port grants no rights to the original game or its assets.
