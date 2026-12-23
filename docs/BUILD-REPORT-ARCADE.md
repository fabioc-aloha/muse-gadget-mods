# Build report — Arcade edition 2026.12.3.1 (2026-12-03)

> **Superseded the same day by 2026.12.3.2** (addendum at the bottom):
> on the board, 2026.12.3.1's app runner refused every app on memory.
> The firmware section below is the.1 build; GYRE is unchanged.

Standard edition plus the WebAssembly apps system, so Muse can
install games on the gadget (plan: `docs/game-device-plan.md`).

## Firmware

- File: `firmware/muse-gadget-voice-watch-apps-175c.bin`
- Size: 2,822,144 bytes
- SHA-256: `27d183678714ba9c1cd4c1aef330ef34a8b396cc8e5ee166b56cb39bce80951b`
- Build dir: `sdk/esp32/build-arcade-175c` (fresh configure)
- Config chain: `sdkconfig.defaults; devices/sdkconfig.muse;
  devices/sdkconfig.muse-waveshare-s3-175c;
  config/sdkconfig.voice-fragment; config/sdkconfig.pocket-watch-fragment;
  devices/sdkconfig.muse-apps`
- Renderer: stock pixel avatar (the Freddy pixel file was moved aside
  for this build and restored after; the configure log carries no
  "Custom avatar" line).

Verified in the generated sdkconfig: `CONFIG_MUSE_REALTIME_VOICE=y`,
`CONFIG_MUSE_POCKET_WATCH=y`, `CONFIG_MUSE_WASM_APPS=y`,
`CONFIG_WAMR_ENABLE_INTERP=y`. The recommended apps memory settings
(`CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY`,
`CONFIG_MUSE_STATIC_BUFFERS_IN_PSRAM`) were already on from the
board overlay.

Preflight string checks on the shipped binary: `settings.reset`
present (the reset command is linked in, not discarded),
`app.install` and `app.run` present, "Run apps" present.

## First game: GYRE

- `games/gyre/gyre.c` → `app.wasm`, 18,655 bytes,
  SHA-256 `d66cb19001b8a9888bdbbe19aa9533e2055e06853631fc273bdccee655bb2085`
- Toolchain check first: the SDK's hello example built to 1,315
  bytes, matching the authoring guide's expectation.
- The SDK builder's own API validation passed with no warnings.
- Host smoke test: GYRE compiled natively against stubs and driven
  through the title screen plus 10 simulated seconds of steering and
  firing — 54,638 draw calls, no crash, best score saved on stop.

## What remains (on the device)

1. Fabio flashes the Arcade edition from the web flasher
   (do-not-erase, as always).
2. Fabio turns on Settings → Run apps (the gadget restarts).
3. Muse fetches the gadget's own API capabilities via
   `device.guide` / `app.api`, re-checks the game against them if
   they differ from `gadget.h`, then installs GYRE with
   `app.install` and confirms it in `app.list`.
4. Fabio opens GYRE from the launcher and plays; Muse checks
   `app.status` / `app.logs` afterward for traps.

On-board play is unverified until step 4 reports back.

## Addendum — 2026.12.3.2, the memory reserve fix

Fabio flashed.1 and enabled Run apps; `device.guide` confirmed the
apps system live (API 1.2, `wasm.enabled: true`). But `app.run`
refused GYRE three times: "not enough memory: 1962 / 1930 / 1993 KB
free, an app needs at least 1024 KB plus 1024 KB to spare". The
runner's budget is free PSRAM minus a 1 MB reserve, refusing below a
1 MB budget; this board's baseline leaves ~1,990 KB free, so the
budget lands ~55 KB short and no app can ever start. The pocket
watch canvas (434 KB, freed on dismiss) was checked and cleared;
a wake-image poke freed only ~64 KB. The shortfall is structural.

Fix (`features/apps-memory-reserve/`): `RESERVE_BYTES` 1024 KB →
768 KB in `muse_apps.c`, minimum budget untouched. New build:

- Size: 2,822,144 bytes
- SHA-256: `6cbc143700ccd056b46dd2ea967980401921335dfc340dd50b1840661357552e`
- Same string checks pass (`settings.reset`, `app.install`).

Expected budget on the board: ~1,225 KB. Fabio re-flashes the
Arcade edition (the flasher now serves.2), then the install/run
steps above proceed.

## On-device confirmation — 2026-12-03 12:52 ET

Fabio flashed.2. GYRE (installed earlier, kept through the flash)
launched via `app.run`: loaded in 118 ms, budget 1,216 KB, memory
steady at 552 KB (peak 552 KB), state "running", frames advancing
(24 → 121 over 10 s, about 10 fps — full-screen canvas redraws are
the cost; playable, optimize only if it feels sluggish in hand).
The game device works end to end: Muse writes a game, the gadget
runs it.

## Addendum — 2026.12.3.3, sound (same day)

Fabio asked for audio effects. The apps API defines a well-known
speaker device (a `tone` action), but no board registers it, so
apps could not make sound. Feature 003
(`features/speaker-capability/`) registers it in
`board_capabilities.c`: descriptor matching api.json exactly, a
queue-and-worker tone player over `muse_audio_write`, dropped
during voice calls, gated on boards that have a speaker.

- Size: 2,822,144 bytes
- SHA-256: `e9f19070485e1cbe24234bb701d77f65a9595d95dca3c9df3252af1d0404803c`
- String checks: `settings.reset`, `app.install`, and the speaker
  descriptor's "Beeps on the gadget" / "Plays a tone" all present.

GYRE gained sound the same day (19,370 bytes, SHA-256
`0b090dff13577815db79abd822f10f067e6cd50c354f93a0139f0062ed3aaa63`):
fire 990 Hz blip, kill 520 Hz pop, breach 140 Hz buzz, wave-up
660→990 Hz, game-over 392→262→196 Hz. It finds the speaker with
`dev_find` at start and plays silent on firmware without it.
On-device sound is verified when Fabio flashes .3 and plays.

On-device confirmation, 2026-12-03 13:10 ET: Fabio flashed .3;
`device.guide` now lists the speaker capability with the tone
action and its exact params, and the sound build of GYRE is
installed and running (553 KB). Whether the tones sound right is
Fabio's ear-check on the first shots.

## Addendum — 2026.12.23.1, accelerometer for apps (2026-12-23)

Fabio, playing the Snow Globe cartridge: "Need to increase frame
rate. Also, shaking is not working." The frame rate is the Wasm
platform ceiling (~9 fps measured on GYRE the same day; the globe
went 5.4 → 7.0 fps after trimming draw calls). The shaking had a
root cause: no `accel` capability is registered on this board, so
the app's `dev_find("accel")` returned -1. Feature 004
(`features/accel-capability/`) registers it in
`board_capabilities.c` off the board's QMI8658 `motion_read` hook,
feeding the shared `imu_events` detector; the muse component's
CMakeLists now compiles `boards/imu_events.c` for the Waveshare
1.75 boards. The Muse driver samples at 21 Hz, so the detector
wants a firm shake.

- Size: 2,822,144 bytes
- SHA-256: `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517`
- String check: the descriptor "Accelerometer (QMI8658)" is
  present in the binary.

Same day, the dedicated Games edition firmware (no Muse stack,
native Snow Globe, IMU at 125 Hz) shipped as 2026.12.23.1; see
`games-fw/`.

On-device state, 2026-12-23: Fabio's board was fully erased during
a flash that morning (the ROM log showed `invalid header:
0xffffffff` in a loop), restored with the official flasher's stock
firmware, and reflashed with Arcade 2026.12.3.3. The token and
pairing were wiped by the erase and still need redoing, so
on-device confirmation of this build (device.guide lists accel;
Snow Globe shake test) waits on that.
