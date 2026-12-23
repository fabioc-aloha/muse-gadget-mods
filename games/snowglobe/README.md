# Snow Globe

A snow globe for the gadget's round screen: a lit tree and a moon
over a field of 240 snowflakes that fall, drift, and settle on the
ground. Shake the board and the snow storms back up; tap and swipe
stir it too, and tilting leans the fall sideways. A soft three-note
chime plays when the snow is stirred.

- **Play:** it just snows. Shake, tap, or swipe to stir the snow;
  hold the top button about two seconds to leave.
- **Sound** needs the speaker capability (firmware feature 003,
  Arcade edition 2026.12.3.3 or newer); without it the globe is
  silent.
- Shake and tilt use the accelerometer when the board exposes it;
  tap and swipe always work.

## Build

`snowglobe.c` compiles with the SDK app builder (zig cc, Wasm)
into `app.wasm` (14,130 bytes, sha256 d91791811967908e...).
Install and run from Muse with the gadget's app commands; no
firmware change is needed beyond an apps-enabled build with the
speaker.
