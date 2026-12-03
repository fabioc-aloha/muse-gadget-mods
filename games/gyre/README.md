# GYRE

A circular shooter for the gadget's round screen, in the spirit of
Gyruss (Konami, 1983). Status: signed off by Fabio on 2026-12-03 as
a solid version (sound effects, jagged tumbling-rock asteroids). The ship rides a ring near the rim; aliens
spawn at the center and spiral outward. Shoot them before they cross
your ring — a crossing costs one of three hull pips.

- **Steer:** drag a finger around the circle; the ship follows the
  finger's angle.
- **Fire:** a quick tap, or the top (talk) button while you drag.
- **Exit:** the power key, or hold the top button for 2 seconds.
- Score in sage at the top, wave at the bottom, hull as green arc
  segments on the rim. Best score is saved on the gadget's Muse side
  and survives reinstalls of the game.
- Sound effects (fire, kill, breach, wave-up, game over) through the
  speaker capability — needs the Arcade firmware 2026.12.3.3 or
  newer; on older firmware the game finds no speaker and plays
  silent.

## Build and install

Source: `gyre.c`, written against the gadget apps API 1.2
(`gadget.h` in the SDK). Build with the SDK's builder (Zig via the
`ziglang` Python package):

```sh
python ~/gadget-sdk/build.py ~/workspace/gadgets/apps/gyre
# -> app.wasm, 18,655 bytes, sha256 786cac4b791d39f50...
```

The working copy Muse builds and installs from lives in
`~/workspace/gadgets/apps/gyre/` on the VM; this folder is the repo
copy. Install needs the Arcade edition firmware (2026.12.3.1) and
**Settings → Run apps** on; then Muse runs `app.install` with the
app's path and GYRE appears in the gadget's launcher.

Verified before first release: the SDK builder's API check, and a
host smoke test (the game compiled natively against stubs, driven
through the title screen, 10 simulated seconds of steering and
firing, and a clean best-score save on stop).
