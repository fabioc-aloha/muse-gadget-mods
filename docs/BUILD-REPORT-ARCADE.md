# Build report — Arcade edition 2026.12.3.1 (2026-12-03)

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
