# Changelog

## 0.7.2

### Playing

- Choose a side with Left or Right on **1P CPU**. The label shows where
  you will play. The left side serves first. In a single match the result
  still calls you P1 when you choose the right. Two Legs swaps ends.
- Two quick taps can skip the intro and confirm a choice. Holding the skip
  button through loading counts once.
- A short B press late in a solo frame can now reach the next simulation
  step. Holding B still gives one hit. The sampling change leaves Link alone.
- Press Start to pause a solo match. A toggles a low-smash tip that points
  towards the net, B closes the tip, Start resumes and Select leaves.
  Link shows only the controls shared by both players. Unplugging while
  paused restores the alphabet before drawing the connection message.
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
demo duration, repeated title returns and disconnects during a Link pause.
