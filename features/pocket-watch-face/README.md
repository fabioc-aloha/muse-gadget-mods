# Feature 001: Pocket watch idle face

An old-fashioned analog pocket watch that takes over the gadget's face
when it sits idle, and disappears at the next touch or press. The dial
fills the round panel edge to edge (the device itself is the case, so
there is no drawn case, crown, or bow), cream dial, Roman numerals
(IIII at the 4, as watchmakers keep it), a letter-spaced MUSE under
the XII, a weekday/date line, and a red second hand that ticks once a
second.

Design notes and the full fix history:
[docs/pocket-watch-face.md](../../docs/pocket-watch-face.md).
Confirmed on the real board 2026-12-02, after three stacked faults
were found and fixed on hardware (below).

## Behavior

- Shows only on the face page, in IDLE mode, once the gadget has
  been idle for the **Show after** delay (Settings → Display →
  Pocket watch: 30 s / 1 min / 2 min / 5 min; default 30 s). Idle is
  the state module's own counter (seconds since the last poke;
  touch pokes it), the same one auto-sleep trusts. LVGL's
  inactivity timer did not track real input on the 1.75C panel and
  is not used.
- Never during a call or turn, never over the passcode lock face,
  and never over a pushed image.
- The Wi-Fi build never receives the phone's `set_unix_time`, so
  the watch feeds `muse_clock` itself: once Wi-Fi is up it starts
  SNTP (pool.ntp.org) and sets the clock (RAM only) with the US
  Eastern offset, DST included. Until the clock is set, no watch.
- While the watch is up, auto-sleep is vetoed (the screen stays
  lit; manual sleep still works) and the panel runs at the
  **Dim to** level (Settings, 10–90% in 10% steps; default 30%).
  The owner's brightness setting is not touched and returns the
  frame after the watch dismisses.
- A **Watch face** switch in the same Settings section turns the
  feature off without reflashing.
- Any touch or press dismisses it. Drawn entirely in code onto an
  LVGL canvas, once per second; no image assets. The canvas buffer
  lives in PSRAM on device.

## Files

- `muse_watchface.c` / `muse_watchface.h`: the feature module
  (canvas, draw, tick, the SNTP clock feed). New files; they go in
  `esp32/components/muse/`.
- `input-sleep-veto.patch`: the `muse_input.c` change (auto-sleep
  returns early while the watch is shown), as a patch against the
  pristine upstream file.
- `sdk-changes/`: the upstream files this feature edits, stored at
  their SDK-relative paths, complete as modified:
  - `esp32/components/muse/muse_ui.c`: calls
    `muse_watchface_tick(...)` from `update_chrome`, and dims the
    panel to the Dim to level in `update_sleep`'s brightness
    composition while the watch is shown.
  - `esp32/components/muse/muse_settings.c` /
    `muse_settings.h`: the three settings (NVS keys `watch_on`,
    `watch_idle`, `watch_dim`) with getters, setters, and the
    `MUSE_SETTING_WATCH` change notice. These two files are shared
    with feature 002 (settings-only reset), whose additions they
    also carry; the same files live in that feature's
    `sdk-changes/` too.
  - `esp32/components/muse/muse_settings_ui.c`: the Display →
    Pocket watch section (switch, Show after choices, Dim to
    slider).
  - `esp32/components/muse/CMakeLists.txt`: adds
    `muse_watchface.c` to the component sources.
  - `esp32/components/muse/Kconfig`: adds `MUSE_POCKET_WATCH`
    (default n).
  - `esp32/simulator/CMakeLists.txt`: builds the module into the
    desktop simulator.
  - `esp32/simulator/src/sim_services.c` and
    `esp32/simulator/tests/settings_text_harness.c`: host fakes
    for the three settings, so the simulator and its settings
    sweep link.

## Build

Against a fresh upstream SDK checkout, copy the module in, apply
the edited files over their upstream counterparts plus the
`muse_input.c` patch, and add
`config/sdkconfig.pocket-watch-fragment` to the build's
SDKCONFIG_DEFAULTS (after the board overlays). On host/simulator
builds the feature defaults on; on ESP builds it follows the
Kconfig flag.
