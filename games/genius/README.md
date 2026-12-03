# Genius

A watch-and-repeat memory game for the gadget's round screen: four
colored pads on the rim, each with its own tone. The game plays a
growing sequence; tap the pads to repeat it. One wrong pad ends the
run. (The name is the one this game carries in Brazil.)

- **Play:** tap to start. Watch the sequence, then tap it back.
  Each round adds one step and plays a little faster. The top
  button also starts; hold it about two seconds to leave the game.
- **Pads:** green 330 Hz (top-left), red 415 Hz (top-right), blue
  554 Hz (bottom-right), gold 494 Hz (bottom-left). A wrong pad
  buzzes low and shows your score.
- **Sound** needs the speaker capability (firmware feature 003,
  Arcade edition 2026.12.3.3 or newer); without it the game finds
  no speaker and plays silent.
- Best score (longest sequence completed) is saved on the gadget's
  Muse side and survives reinstalls of the game.

## Build

`genius.c` compiles with the SDK app builder (zig cc, Wasm) into
`app.wasm` (6,161 bytes, sha256 c9bd0f0adbc93899...). Install and
run from Muse with the gadget's app commands; no firmware change
is needed beyond an apps-enabled build with the speaker.
