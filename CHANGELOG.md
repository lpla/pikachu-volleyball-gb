# Changelog

## 0.7.3

### Screen transitions

- Opening Options or the Link menu, changing language and returning to
  the title now use a short black transition. The screen used to flash
  white while the game loaded the next set of tiles.
- The court, players and score now fade together. On Game Boy Color the
  top of a digit could pick up a different shade from the bottom. On
  Game Boy the background and sprite shades now change in one refresh.
- Classic and Story start loading the court sooner. The selection voice
  finishes during loading. Link keeps its original countdown.

### Sound

- Changing language while the cursor sound plays now gives the audio
  timer time to finish the sample. Color fades can also play a waiting
  wave packet between palette transfers. The samples, music and sound
  settings are unchanged.

### Verification

- The title test now catches blocked video writes between visits to the
  menu. The browser test checks for white frames when skipping the intro,
  launching a match and switching languages in both directions.
- The cartridge tests check the order of the 16 wave RAM writes, the
  interval between channel triggers and the timing of palette changes.
  See [the engine guide](docs/engine.md#screen-changes-and-fades) for the
  transfer rules and how the audio timer shares this time.

## 0.7.2

### Playing

- Choose a side with Left or Right on **1P CPU**. The label shows where
  you will play. The left side serves first. In a single match the result
  still calls you P1 when you choose the right. Two Legs swaps ends.
- Tap Start to skip the intro, then tap it again to play. Holding Start
  counts once. A very short second tap can still be missed if you release
  it before the title finishes loading.
- A short B press late in a solo frame can now reach the next simulation
  step. Holding B still gives one hit. The sampling change leaves Link alone.
- Press Start to pause a solo match. A toggles a low-smash tip that points
  towards the net, B closes the tip, Start resumes and Select leaves.
  Link shows only the controls shared by both players.
- Pause controls and the Link disconnect message stay visible even if
  the screen has faded to black between points. Resuming a match picks
  up the fade where you left off. Unplugging during a pause now restores
  the correct letters for the disconnect message.
- The title demo returns to the studio after 900 game updates at each
  speed. Serve preparation and fades count. A slow-motion step counts
  once even when it spans several refreshes.
- A Classic opponent remembers its waiting position between single
  matches, as in the Windows version. Story, Two Legs and Link start
  independently of that history.
- English and Spanish menus use upright capitals. Selected and resting
  letters line up, with matching action baselines on the settings and
  cable screens. Japanese, Korean and Traditional Chinese retain their
  existing lettering.

### Verification

The 2 MiB cartridge runs in both handheld models. The browser package
embeds the same file. See [the test commands](README.md#build) and
[the engine notes](docs/engine.md) for reproduction. Test coverage
includes short and held inputs on DMG, Pocket and Color, opposite sides,
demo duration, repeated title returns and disconnects during a pause or
at the next serve.
