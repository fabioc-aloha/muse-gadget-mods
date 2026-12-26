# Game device plan — Muse Gadget as a game board

Status: plan, 2026-12-03. Fabio's concept: games created in Muse, sent to
the board, played from a menu; native code preferred where it earns its
keep. Grounded in the SDK's WebAssembly apps system
(`sdk/esp32/components/muse_apps/`).

Progress 2026-12-03: Phase 0 and the Phase 1 build are done — the
Arcade edition firmware (2026.12.3.1, Standard + apps) is published
on the web flasher, and GYRE is authored, compiled, and host-tested
(`docs/BUILD-REPORT-ARCADE.md`). What remains is on the device: flash,
turn on Run apps, install, play.

Progress 2026-12-23: the plan outgrew the cartridge platform. GYRE
was signed off on the board, Genius and a Snow Globe cartridge
followed, and the Wasm ceiling (~9 fps full-screen, 21 Hz motion)
led Fabio to approve a dedicated native games firmware instead:
Freddy's Arcade, with the three cartridges ported natively plus
Freddy Slots, a paged tile launcher, a Settings page, and its own
power management. Later the same day Fabio promoted it from a
spike to a development project with semantic versioning; the
current release is 1.0.1, confirmed on the board ("WE ARE
GOLDEN"). The full record is `docs/GAMES-FIRMWARE.md`, the plan
is `docs/ROADMAP.md`; the cartridges remain in `games/` and
still run on the Arcade edition.

Progress 2026-12-26: the Games firmware gained an on-device
voice (1.1.0, sanoTTS synthesized on the chip from baked
phoneme-ID phrases), a Settings voice-quality choice (1.2.0)
and volume slider (1.3.0), a third Nano tier as the default
(1.4.0), two boot-loop fixes (1.4.1, 1.4.2), and a pass that
removed the beeps wherever the voice speaks (1.4.2). Current
Games release: 1.4.2; the living record is
`games-fw/README.md`.

## The hardware we are designing for

- Waveshare ESP32-S3-Touch-AMOLED-1.75C: 466×466 round AMOLED,
  capacitive touch (down / move / up, plus swipe gestures).
- Two physical buttons. In an app, the primary (top) button is reported
  as a game input; the power key always closes the app and is never
  reported. A 2-second hold on the primary button also exits to the
  launcher.
- Speaker (the voice path proves it), no knob on this board.
- The board carries a QMI8658 IMU in hardware. Whether the Muse
  firmware exposes it to apps as a device is unverified; tilt games
  stay in the "verify first" bucket until checked.
- App sandbox budgets: up to 2 MB RAM per app, about 0.7 s of
  instructions per callback, apps partition 2 MB. Casual 2D territory.

## UI concept

### The shelf

- The firmware's own launcher is the menu: games install into it
  (Apps, in Settings and the menu) with a name and glyph. No custom
  launcher to build or maintain.
- House name for the collection: Freddy's Arcade (working title,
  Fabio's call).

### Round-screen design rules

- The corners do not exist. All play, text, and touch targets live
  inside the inscribed safe circle; the rim is decoration and meters.
- Arc widgets are the native shape here: health rings, timers, and
  score dials ride the rim instead of fighting it.
- Touch targets at least ~56 px, one-thumb reachable, high contrast,
  minimal text. If it needs reading, it is a menu, not gameplay.
- Every game follows the same shell: title card (name, best score,
  tap to start) → play → primary button pauses → game over card
  (score, best, tap to retry). Scores persist on the device
  (`state_save`) and mirror to a scoreboard file on the VM, so Freddy
  can read the standings in chat and a game can ship new levels as VM
  files without a reinstall.

### Freddy in the games

- The face is the host: title cards and game-over cards can carry the
  Freddy art, and apps can read Muse's mode and the chat, so a game
  can react to what is happening in the conversation.
- Asynchronous versus is genuinely possible: Freddy makes his move
  from chat (the app reads it), Fabio answers on the board, pass by
  pass. No real-time networking required.

## How a game gets created

1. Freddy writes the game in C against the app API (`gadget.h`):
   widgets and canvas for the screen, events for touch, buttons,
   timers and frames, a manifest naming the game and its permissions.
2. The SDK's `build.py` compiles it (wasi-sdk or Zig clang) into a
   small WebAssembly package, typically tens of KB.
3. Freddy installs it onto the board with the device command
   `app.install` (or runs it once with `app.run` for a quick test).
   It appears in the launcher immediately. New versions install over
   old ones; saved scores survive.
4. Prerequisite, once: a firmware build with the apps overlay
   (`devices/sdkconfig.muse-apps`) and "Run apps" turned on in the
   gadget's Settings. That is the only reflash in the whole pipeline.
5. Native escape hatch: a game that outgrows the sandbox (raw audio,
   Bluetooth, heavier rendering) ports into the mods firmware as a
   native feature instead. Cost: a reflash per game, and space in the
   4 MB app slot (Standard build uses 2.4 MB today). Native is the
   reserve, not the default.

## Game types the inputs can support

### Touch-first (the main surface)

- Tap targets: whack-a-mole and reaction games (Freddy Pop).
- Swipe and drag: fruit slicing, path drawing, slingshot and
  drag-to-aim games, virtual joystick by drag.
- Puzzles: sliding tiles, match and merge games, jigsaw-lite.
- Timing by touch: stack-the-blocks, stop-the-dial, rhythm taps.

### Button-augmented

- Primary button as the one verb: jump, flap, brake, fire. One-button
  runners and timing games play well standing at a desk.
- Primary + touch together: hold to charge, release by touch; button
  pauses anywhere.

### Round-native

- Orbit defense: targets come at the center from the rim; tap to
  intercept. The circle is the game board.
- Rotary games: spin around the rim, dial and safe-cracker games,
  circular-track racers steered by drag.

### Slow and turn-based (no reflexes)

- Card games: a gadget edition of the retro arcade card game, or a
  Dear Valued Customer mini-game.
- Board and dice games, trivia fed from the chat (Freddy writes the
  questions), word games, Simon-style memory (Freddy Says).
- Freddy-versus-you turn games over chat, played across the day.

### Poor fits, honestly

- Fast twin-stick shooters and precise multi-touch chords (one touch
  stream, no sticks).
- Text-entry-heavy games (no keyboard).
- Long-session games (battery and desk attention), real-time online
  multiplayer (relay latency; turn-based over chat works instead).
- Tilt games until the IMU question is verified.

## Roadmap

- Phase 0: apps-enabled build of the current Standard edition;
  Fabio turns on Run apps; verify the launcher is empty and ready.
- Phase 1: one spike game end to end (author → install → play →
  score saved → score visible in chat). Pick below.
- Phase 2: the shared shell (title / pause / game-over / scoreboard)
  as a template every later game reuses.
- Phase 3: a first shelf of three to five games across the input
  families (touch, button, round-native, turn-based).
- Phase 4, only if a design demands it: the native evaluation.

## First game: GYRE (Fabio's pick, 2026-12-03)

A Gyruss-style circular shooter, designed for this screen rather than
ported to it. (Gyruss itself: Konami, 1983 arcade.)

- The ship rides a fixed ring near the rim. **Drag your finger around
  the circle and the ship follows the finger's angle** — the control
  is the shape of the screen.
- **Fire two ways:** a quick tap fires, and the top button fires
  while you drag, so steering and shooting never fight over one
  finger. Shots travel inward.
- Aliens spawn at the center and spiral outward. Shoot them before
  they cross your ring; a crossing costs hull, shown as an arc meter
  on the rim. Waves escalate; denser formation every few waves.
- Canvas-drawn sprites (ship, aliens, starfield fixed at radii so the
  spiral reads as motion), frame-loop rendering, best score saved.
- Sound is unverified in the app API; v1 assumes silent play with
  visual hit flashes until an audio call is confirmed.
- What it proves as the spike: canvas at frame rate, angular drag
  input, the physical button inside an app, sprite collision, saved
  score — the whole toolkit in one game.

Bench (later shelf candidates): Freddy Pop (touch tap), Breaker
Sprint (one-button runner).

## Open questions for Fabio

- Collection name: Freddy's Arcade, or something else.
- Which edition carries games: add apps to Standard, or a third
  "Arcade" edition alongside Standard and the clips edition.

## Resolutions (2026-12-23)

- The name is **Freddy's Arcade**, settled by use.
- Both routes happened: the Arcade edition carries the Wasm
  cartridges, and the dedicated Games edition carries the
  native ports. This plan is complete; the project's living
  plan is `docs/ROADMAP.md`.
