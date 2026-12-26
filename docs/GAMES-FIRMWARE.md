# Games firmware: Freddy's Arcade

The complete reference for the dedicated games firmware
(`games-fw/` in this repo, published as the **Games edition** on
the flasher page). Current release: **1.4.2** (semantic
versioning since the project era; the spike era used date
versions, see the history table).

## What it is

A standalone ESP-IDF firmware for the Waveshare
ESP32-S3-Touch-AMOLED-1.75C that hosts games natively: no Muse
stack, no pairing, no token, no Wi-Fi. It boots into
the **Freddy's Arcade** launcher with four games (Snow Globe,
GYRE, Genius, Freddy Slots) and a Settings page. Since 1.1.0
the games talk: an on-device sanoTTS voice synthesizes baked
phoneme-ID phrases on the chip (numbers composed live), with
three quality tiers in Settings (Nano, Clear, Small).

It exists because the Muse firmware's WebAssembly apps platform
caps a full-screen game at roughly 9 fps and samples the motion
sensor at 21 Hz. Native code removes both ceilings: games draw
straight into a framebuffer, the IMU runs at 125 Hz, and the
speaker plays through a real codec path instead of a sandboxed
tone action.

Trade-offs, stated plainly:

- While this firmware is on the board, the gadget is **not** a
  Muse device: no app presence, no Muse voice assistant.
  Flashing any Muse
  edition back is the same one step (app image only).
- There are no cartridges. Games are compiled in, so a new game
  is a new firmware release and one USB flash (under a minute,
  do not erase; nothing to re-pair).
- Power management is ours: panel-off sleep, not deep sleep, so
  it sips more battery asleep than the Muse firmware does.

## Hardware and flash layout

Board: ESP32-S3, 466x466 round AMOLED (CO5300, QSPI), CST9217
touch, ES8311 speaker codec, AXP2101 PMU, QMI8658 IMU.

The partition table is a verbatim copy of the Muse one
(`games-fw/partitions.csv`), so the firmware is an app-only
flash at `0x20000` (ota_0, 4 MB) over the existing Muse
bootloader. Current image: 1,308,176 bytes of the 4 MB slot.

## Architecture

All game code lives in `games-fw/main/`:

| File | Role |
| --- | --- |
| `main.c` | Boot (BSP panel + touch, LVGL), the launcher, the Settings screen, screen switching, the power task |
| `gamecv.c/.h` | Shared canvas rasterizer: filled rects, thick lines, triangles, arc bands, alpha blending, over a PSRAM 466x466 RGB565 buffer |
| `snowglobe.c` | Snow Globe |
| `gyre.c` | GYRE |
| `genius.c` | Genius |
| `slots.c` | Freddy Slots |
| `qmi8658.c` | IMU driver: the Muse register sequence at 125 Hz instead of 21 Hz |
| `imu_events.c` | Shared gesture detector copied from the SDK boards folder (Apache header intact); kept as a secondary shake path |
| `tone.c` | ES8311 playback through the BSP codec: tone synth (queue + worker task, sine bursts with raised-cosine fades), the 24 kHz PCM path the voice plays through, codec volume |
| `voice.cpp` | The on-device voice (1.1.0+): sanoTTS synthesis from baked phoneme-ID phrases, three tiers, producer/consumer player task; stacks and arenas in PSRAM |
| `snt_tiny.c`, `SanoTTSTiny.cpp` | Upstream sanoTTS tiny runtime: the Clear (26k) and Small (9k) tiers |
| `snt_nano.c`, `snt_kernels_ref.c`, `snt_port_default.c` | Upstream sanoTTS nano runtime: the Nano tier (1.4.0+) |
| `pmu.c` | AXP2101 key arming and software power-off |

Display pipeline (two hard-won rules):

- LVGL renders through **two 466x60-line draw buffers in
  internal DMA RAM** with partial rendering. A full-frame buffer
  in PSRAM cannot be DMA'd to the panel and every flush fails;
  that was the .1 dark-screen bug.
- The display color format is **RGB565_SWAPPED**. The CO5300
  QSPI AMOLED wants byte-swapped pixels; plain RGB565 renders
  with channels scrambled (fixed in .4).

Task map: an LVGL task (priority 5) runs the UI and every game
tick; an IMU task inside the globe polls at 125 Hz; a power
task (priority 4) polls the buttons every 20 ms; and, since
1.1.0, a voice task and a player task (both pinned to core 1
at priority 6, stacks in PSRAM) synthesize and play the voice
phrases. The CPU runs at 240 MHz since 1.3.0.

**The power task never calls game code, LVGL, or the panel.**
It only sets flags (`s_primary_pending`, `s_exit_pending`,
`s_sleep_pending`, `s_wake_pending`) that the LVGL task consumes
in its own context. On .12 it called game code directly and
pressing the top button in GYRE wedged both tasks; .13 fixed
that. On .15 the screen on/off command still ran in the power
task and could collide with a flush on the shared QSPI bus,
freezing the board instead of sleeping; .16 moved it behind
flags too. The rule is now written into the code.

## The launcher

A paged 2x2 tile grid, built from a `GAMES` table in `main.c`:

- Four tiles per page; swipe left or right for more pages;
  page dots appear when there is more than one page.
- Tiles are 156x124 with 14 px gaps; the 326x262 block is
  centered on the circle's center and the corners stay inside
  r ~210 of 233. (At 168x132 the bottom-right corner sat at
  r ~229 and the Slots tile read as clipped; fixed in 1.0.1
  and confirmed on the board.)
- Each tile shows the game's name and a live sublabel read from
  NVS on every visit: GYRE and Genius show their best score,
  Freddy Slots shows its bank, the globe says "shake the snow".
- A **Settings** pill sits under the grid.
- Adding a game is one table row plus the game's module (see
  "Adding a game" below); the grid, pages, and dots follow.

## Settings

Stored in NVS namespace `launcher` (`sound`, `sleep_ms`,
`bright`, `voice_q`, `volume`), loaded at boot, saved on
change:

- **Sound**: master on/off, a gate inside `tone_play`.
- **Screen sleep**: 30 sec, 1 min, 2 min, 5 min, or Off; drives
  the power task's idle timeout (0 = never sleep).
- **Brightness**: 25 to 100, through the BSP's
  `bsp_display_brightness_set`, applied live and at boot.
- **Voice**: cycles Nano -> Clear -> Small, the sanoTTS
  tiers (see "The voice" below). The switch applies between
  phrases and plays the welcome line as an audible sample.
- **Volume**: a slider, 0 to 100 (default 80), driving the
  ES8311 codec volume for tones and voice alike, live.
- **Scores**: a two-tap reset that erases the `gyre`, `genius`,
  and `slots` NVS namespaces (bests and the Slots bank).

Leaving Settings: the Back pill, or the same top-button hold as
the games.

## The voice

Since 1.1.0 the arcade talks, entirely on the chip: sanoTTS
synthesizes baked phoneme-ID phrases at 24 kHz through the
PCM path in `tone.c`. There is no text-to-phoneme on the
board; phrases are baked from text at build time (18 phrases
plus 33 number fragments per tier), and numbers are composed
at runtime from the fragments, so waves and scores are
spoken, not just shown. Coverage: a launcher welcome, Snow
Globe stir and storm lines, GYRE start / damage / wave /
game-over calls, Genius prompts, and Slots calls.

Three tiers, cycled by Settings -> Voice (NVS `voice_q`):

- **Nano** (the default since 1.4.0): upstream's
  en_us_e12nano model, about 295k parameters, on the
  `snt_nano` runtime, with a 256 KB arena in PSRAM. It is a
  different speaker from the other two tiers.
- **Clear**: the en-hfc-26k voice (53,254-byte blob) on the
  tiny runtime, with a 48 KB static arena.
- **Small**: the 9k QR voice (18,342-byte blob) on the same
  tiny runtime and the same phrase IDs.

The `voice_q` values keep their 1.2.0 meaning (0 = Clear,
1 = Small, 2 = Nano); a missing key defaults to Nano.

Beeps that shared an event with a voice phrase were removed
in 1.4.2; gameplay sounds stay (GYRE's shots and explosions,
the Genius pad tones, the Slots reel-stop click).

Known gap: two baked phrases, the launcher's "Pick your
game." and the globe's "All is calm.", have no call sites
and are never spoken; wiring them waits on an
event-placement decision.

## Buttons and power

| Action | Effect |
| --- | --- |
| Top button, tap (in a game) | The game's primary action: GYRE fires/starts, Genius starts, Slots spins |
| Top button, hold 1.5 s (in a game or Settings) | Back to the launcher |
| Top button, tap (screen asleep) | Wake |
| Bottom button, tap | Screen on/off (outside games) |
| Bottom button, hold 1.5 s | Power off (software, via the PMU) |
| Top button, hold 10 s | Hardware power cut, works even if the firmware is wedged |
| Touch tap | Wake while asleep |

Power facts: `pmu_init` arms the AXP2101's hardware key
shutdown at boot (10 s hold-off, both shutdown paths), which is
what makes the 10 s recovery hold work regardless of firmware
state. Idle sleep only turns the panel off; the SoC keeps
running. A freeze recovery is therefore always: hold the top
button a full 10 seconds, then press it once to boot.

## The games

### Snow Globe

The cartridge scene, ported pixel-faithfully in .5: flat night
sky, hard-edged shapes, the cartridge palette, 180 flakes.
Physics is a real globe, not a floor:

- Snow falls along measured gravity. The IMU mounting was
  measured on the device: the chip's +x points up-screen, +y
  points left-screen, so the fall direction is `(a.y, a.x)`.
- A flake settles on the painted dome where gravity presses it
  into the dome, and **sticks to the glass all the way around
  the circumference** everywhere else, in a layered band. Tilt
  the globe and the pile slides and re-settles.
- Only a **quick shake** stirs it: the detector counts
  direction reversals of the dynamic acceleration (two
  reversals inside 600 ms past 0.5 g). Turning the globe over
  rotates smoothly and never reverses, so it no longer stirs.
  Tap or swipe also stirs. The voice announces a stir; the
  three-note chime that used to mark it was removed in 1.4.2.

### GYRE

A Gyruss-style circular shooter, ported faithfully from the
Wasm cartridge (which Fabio signed off on 2026-12-03). The ship
rides a ring near the rim; drag to steer, quick tap or the top
button fires inward. Aliens spiral out from the vortex; one
crossing the ring costs one of three hull pips. +10 per kill, a
wave every 10 kills, best score in NVS.

### Genius

The watch-and-repeat memory game, named for the Brazilian
Estrela toy and styled after it: four rim pads (green 330 Hz,
red 415 Hz, blue 554 Hz, gold 494 Hz) around a two-tone center
disc (dark top two fifths with the brand, silver bottom three
fifths with the toy's switches; the final score replaces the
switches at game over). Playback speeds up as the sequence
grows (430 ms down to a 230 ms floor, max 48 steps). A wrong
pad ends the run with all pads flashing red and the voice
calling it (the long low buzz was removed in 1.4.2). Best
score in NVS.

### Freddy Slots

Written native for this firmware (no cartridge version). Three
reels with drawn-shape symbols: bone, star, heart, bell,
cherry, weighted 1/3/4/4/5 of 17. A spin costs 1 credit; the
reels scroll with a cubic ease-out and stop left to right at
0.9 / 1.3 / 1.7 s, each with a click, landing on an outcome
drawn at spin start. Three of a kind pays 100 / 50 / 30 / 20 /
10 by symbol; any pair pays 2; a win flashes the reel ring
gold and the voice calls the result (the jackpot's four-note
fanfare was removed in 1.4.2). The bank lives in NVS
(`slots`: credits and best); at zero, one tap refills 100 free.
Tap or the top button spins.

## NVS map

| Namespace | Keys | Owner |
| --- | --- | --- |
| `gyre` | `best` (u32) | GYRE best score |
| `genius` | `best` (u32) | Genius best score |
| `slots` | `credits`, `best` (u32) | Slots bank and its peak |
| `launcher` | `sound`, `sleep_ms`, `bright`, `voice_q`, `volume` | Settings |

The Muse firmware's `muse` namespace (token, Wi-Fi, pairing)
is in the same NVS partition and is never touched by this
firmware; that is why swapping editions needs no re-pairing.

## Build and release

```sh
. ~/esp/esp-idf-v6/export.sh
cd games-fw
idf.py -B build -DIDF_TARGET=esp32s3 build
```

Dependencies are pinned by `override_path` into the Muse SDK's
`managed_components/` (`main/idf_component.yml`), so the build
is offline and version-matched to the Muse firmware.

Release checklist (the same every time):

1. Bump `FW_VERSION` in `main.c` and the version everywhere it
   appears (manifest, flasher page, both READMEs, this doc).
2. Build; string-check the binary for the new content.
3. Publish the binary under a **versioned filename**
   (`firmware/muse-gadget-games-175c-<version>.bin`). A new
   version is always a new URL; a stale browser tab once
   flashed the previous build, and the rule has held since.
4. Push and verify the Pages download hashes to the built
   binary (Pages serves a stale hash for the first few tries;
   loop until it matches). Previous binaries stay in
   `firmware/` under their versioned names.

## Adding a game

1. Write `<game>.c/.h` mirroring the other games:
   `<game>_screen()`, `<game>_start()`, `<game>_stop()`,
   `<game>_set_exit_cb()`. Draw with `gamecv` on your own PSRAM
   canvas; put text in LVGL labels over it.
2. Drive the game from a 33 ms `lv_timer` created in start and
   paused in stop. Register the top button with
   `games_set_primary_cb()` in start, clear it in stop.
3. Keep scores in your own NVS namespace.
4. Add the source to `main/CMakeLists.txt`, a `show_<game>()`
   in `main.c`, and one row in the `GAMES` table with a tile
   color and a sublabel function.
5. Never call LVGL from another task. Buttons arrive as flags;
   the LVGL task does the touching.

## Version history

All on 2026-12-23 unless noted.

| Version | What changed |
| --- | --- |
| .1 | Spike: launcher + native Snow Globe. Booted, screen dark (PSRAM draw buffers) |
| .2 | Partial DMA draw buffers; the globe renders |
| .3 | Real-gravity snow, graphics polish |
| .4 | RGB565_SWAPPED color fix |
| .5 | Scene ported pixel-faithfully from the cartridge |
| .6 | Gravity axes measured and corrected (falls along (a.y, a.x)) |
| .7 | Border rule: snow leaves the screen unless the dome holds it |
| .8 | Conservation: off-screen snow parks instead of respawning |
| .9 | Real-globe model: snow sticks to the glass all around |
| .10 | Power management (AXP2101): sleep, wake, software off |
| .11 | Fast shake response with wide flake kicks |
| .12 | GYRE and Genius baked in; shake counts reversals; top-button hold exits |
| .13 | Freeze fix: the power task only sets flags |
| .14 | Freddy Slots |
| .15 | Paged tile-grid launcher with sublabels; Settings page |
| .16 | Freeze fix: screen on/off moved behind flags in the LVGL task |
| 1.0.0 | Semver era opens: the .16 feature set under its project version, no functional change |
| 1.0.1 | Launcher tiles shrunk and centered on the circle; Slots tile no longer clipped by the rim |
| 1.1.0 (2026-12-25) | The arcade talks: on-the-fly sanoTTS synthesis (en-hfc-26k) of baked phoneme-ID phrases, numbers composed live |
| 1.2.0 (2026-12-25) | Settings Voice toggle: Clear (26k) / Small (9k QR voice) |
| 1.3.0 (2026-12-25) | Voice task pinned to core 1 at priority 6, CPU at 240 MHz; Settings Volume slider |
| 1.3.1 (2026-12-25) | Streaming playback; spoken score wired at game over (GYRE, Genius) |
| 1.3.2 (2026-12-25) | Producer/consumer player task; boot-looped (the player stack ate the LVGL buffer RAM) |
| 1.3.3 (2026-12-25) | Voice and player task stacks moved to PSRAM; boot fixed |
| 1.4.0 (2026-12-26) | Third voice tier, Nano (en_us_e12nano, about 295k params, a different speaker), becomes the default |
| 1.4.1 (2026-12-26) | Boot-loop fix: the nano runtime's scratch statics (about 80 KB) moved to PSRAM |
| 1.4.2 (2026-12-26) | Beeps removed wherever a voice phrase fires on the same event; gameplay sounds kept |

## Known limits and open items

- **Genius frame rate on device is unmeasured.** Its wedge
  redraw is the heaviest of the four games; the cartridge
  platform ceiling does not apply, but nobody has timed the
  native build yet.
- **Power rails**: this firmware does not port the Muse
  firmware's rail management (turning off unused DCDC/LDO
  rails); it assumes the PMU defaults. The panel and codec
  have run fine on defaults since .2.
- **Wi-Fi phase 2 (planned, not built)**: join the home
  network with the credentials already in the board's NVS, OTA
  updates over the dual OTA slots (a new game is still a whole
  new image), and a small LAN control page at the gadget's
  reserved address. It is milestone M3 in `docs/ROADMAP.md`.
- The on-screen fps counter lives in the Snow Globe only; it
  was the spike's proof instrument.
