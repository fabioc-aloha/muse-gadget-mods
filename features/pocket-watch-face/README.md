# Feature 001: Pocket watch idle face

An old-fashioned analog pocket watch that takes over the gadget's face
after 30 seconds with no touch or press, and disappears at the next
one. Brass case with a crown and bow, cream dial, Roman numerals (IIII
at the 4, as watchmakers keep it), a letter-spaced MUSE under the XII,
a weekday/date line, and a red second hand that ticks once a second.

Design notes: [docs/pocket-watch-face.md](../../docs/pocket-watch-face.md).
Verified rendering in the SDK desktop simulator before any hardware
flash (simulator scenario: face idle, clock set, advance 35 s).

## Behavior

- Shows only on the face page, in IDLE mode, after
  `CONFIG_MUSE_POCKET_WATCH_IDLE_S` seconds (default 30) of LVGL
  inactivity.
- Never during a call or turn, never over the passcode lock face, never
  over a pushed image, and never before the phone has synced the time
  (it draws from `muse_clock_local`, so there is no wrong-time watch).
- Any touch or press dismisses it (inactivity resets). Auto-sleep is
  untouched and still applies over it.
- Drawn entirely in code onto an LVGL canvas, once per second; no
  image assets. The canvas buffer lives in PSRAM on device.

## Files

- `muse_watchface.c` / `muse_watchface.h`: the feature module. New
  files; they go in `esp32/components/muse/`.
- `sdk-changes/`: the four upstream files this feature edits, stored
  at their SDK-relative paths, complete as modified:
  - `esp32/components/muse/muse_ui.c`: includes the header and calls
    `muse_watchface_tick(...)` from `update_chrome`, right after the
    options tick.
  - `esp32/components/muse/CMakeLists.txt`: adds `muse_watchface.c`
    to the component sources.
  - `esp32/components/muse/Kconfig`: adds `MUSE_POCKET_WATCH`
    (default n) and `MUSE_POCKET_WATCH_IDLE_S` (default 30).
  - `esp32/simulator/CMakeLists.txt`: builds the module into the
    desktop simulator.

## Build

Against a fresh upstream SDK checkout, copy the module in, apply the
four edited files over their upstream counterparts, and add
`config/sdkconfig.pocket-watch-fragment` to the build's
SDKCONFIG_DEFAULTS (after the board overlays). On host/simulator
builds the feature defaults on; on ESP builds it follows the Kconfig
flag.
