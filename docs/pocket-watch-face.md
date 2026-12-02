# Pocket watch idle face — design

Feature 001 for muse-gadget-mods. An old-fashioned analog pocket watch
face that takes over the gadget's round display when it sits idle, the
way a pocket watch rests open on a desk.

Researched 2026-12-02: no published mod does this (upstream SDK, its
issues and PRs, top forks, the awesome-muse-gadgets index, web search).
The plumbing exists upstream: `muse_clock` keeps phone-synced local
time "for a clock on the face", and the BLE-gadget home UI
(`muse_home.c`) already shows a digital time. The Wi-Fi face
(`muse_ui.c`), which our builds use, shows no clock. This feature
builds the analog face there.

## Behavior

- After 30 s with no touch or button activity while the face page is
  up, the watch face fades in over the avatar. (30 s matches the UI's
  own menu idle-close, `MENU_IDLE_CLOSE_MS`.)
- Any touch or press dismisses it instantly; the normal face returns.
- It never appears during a call, while listening / thinking /
  speaking, while a pushed image is on screen, on the passcode lock
  face, or before the phone has synced the time.
- Auto-sleep is untouched: the gadget's own sleep setting still
  applies. Set sleep to "never" on the device and the watch stays up
  as a desk clock.
- The second hand steps once a second, like a real pocket watch.

## Look

- Brass case: concentric gold rings at the rim of the 466 px round
  panel, a crown and bow (the winding ring) breaking the top edge.
- Cream dial, minute track, Roman numerals (XII, I, II, ... with the
  traditional IIII at 4), "MUSE" letter-spaced under XII.
- Black hour and minute hands, a thin red second hand with a
  counterweight tail, center cap. Small weekday + day-of-month line
  under the center.

## Implementation

- New `esp32/components/muse/muse_watchface.c/.h`: an LVGL canvas
  overlay on `lv_layer_top`, drawn with LVGL draw primitives (no image
  assets), redrawn only when the displayed second changes. Buffer in
  PSRAM on device.
- Driven from `muse_ui.c`'s `update_chrome`, next to the existing
  menu idle-close logic, using the same predicates it already computes
  (`face_shown()`, `muse_voice_in_call()`, mode, lock, inactivity via
  `lv_display_get_inactive_time`).
- Gated by `CONFIG_MUSE_POCKET_WATCH` (Kconfig, default off), with
  `CONFIG_MUSE_POCKET_WATCH_IDLE_S` for the idle delay. Our build
  fragment `config/sdkconfig.pocket-watch-fragment` turns it on.
- The desktop simulator compiles `muse_ui.c`, so the face is verified
  there (screenshot) before any flash.

## Settings page controls, 2026-12-02 (builds 2026.12.2.9)

The watch's controls are now on the gadget itself, Settings →
Display → **Pocket watch**: a **Watch face** on/off switch,
**Show after** (30 s / 1 min / 2 min / 5 min), and a **Dim to**
slider (10–90% in 10% steps). Values live in the settings store
(NVS keys `watch_on`, `watch_idle`, `watch_dim`; defaults on /
30 s / 30%), so they survive reboots and app-only flashes, and
the watch and the brightness composition read them live. The
Kconfig idle option is retired as the control (the fragment no
longer sets it; the settings default rules). The simulator's
settings sweep (53 tests) passes with the new section.
**Confirmed on the board the same day** (the owner: "The settings
work").

## Dimmed while up, 2026-12-02 (builds 2026.12.2.7, level set in .8)

At full brightness the idle face is too bright for a desk. In
`muse_ui.c`'s brightness composition (`update_sleep`), while
`muse_watchface_shown()` the panel target is overridden (50% in
.7, lowered to 30% in 2026.12.2.8 at the owner's word: it is a
screen saver) for as long as the watch is up; the frame after it
dismisses, the normal brightness is back. No setting is written.

## Caseless dial, 2026-12-02 (builds 2026.12.2.6)

At the owner's word the drawn brass case, crown and bow are gone:
the device's own bezel is the case. The cream dial now fills the
whole panel (radius 196 → 233 of the 466 reference) and every
element scaled with it (minute track, numerals, hands, MUSE and
date lines); the center cap is red like the second hand instead of
gold. Verified in the simulator before flashing
(`assets/screenshot-pocket-watch.png`).

## Clock source fix, 2026-12-02 (builds 2026.12.2.5)

The root cause, found by tracing every `muse_clock_set` caller in
the tree: upstream sets the wall clock only from a phone's
`set_unix_time` device action, and the Wi-Fi build dispatches no
handler for that action (the only handlers are the BLE gadget's
protocol and a USB console bench command). On the Wi-Fi 1.75C the
clock is therefore never set, `muse_clock_local()` stays false
forever, and no clock face can ever show, however the idle gating
is fixed. The simulator masked this: its clock stub always returns
a time.

Fix, self-contained in `muse_watchface.c`: the watch feeds the
clock itself. Once Wi-Fi is up it starts SNTP (pool.ntp.org) via
`esp_netif_sntp`; when the system time lands it computes the local
UTC offset through libc under a POSIX TZ string (US Eastern,
`EST5EDT,M3.2.0/2,M11.1.0/2`, so DST is handled; one-line change
for another zone) and calls `muse_clock_set` with store=false.
The offset is re-checked from the tick and re-applied when it
changes (DST transitions). Nothing else in the firmware reads the
wall clock for behavior the owner can see, so feeding it is safe.

## Hardware fix, 2026-12-02 (builds 2026.12.2.4)

The simulator-verified face never appeared on the real 1.75C: two
hardware-only faults, both fixed.

- **Idle signal.** The tick keyed on LVGL's inactivity timer, which
  does not track real input on this panel. The gate now uses the
  state module's own idle counter (`muse_state_idle_secs()`, seconds
  since the last poke; touch pokes it), the same counter upstream
  auto-sleep trusts. Touch therefore dismisses the watch.
- **Sleep veto.** Auto-sleep (Settings sleep timeout, default 120 s)
  darkened the panel, so an idle face that yields to sleep is never
  seen. `muse_input.c`'s `check_sleep` now returns early while
  `muse_watchface_shown()` (patch:
  `features/pocket-watch-face/input-sleep-veto.patch`). While the
  watch is up the panel stays lit; manual sleep still works, and a
  touch dismisses the watch and re-arms the normal timeout.

## Build base

Current upstream SDK + our November feature set
(`CONFIG_MUSE_REALTIME_VOICE=y`, `CONFIG_MUSE_AVATAR_SYNC=y`) for the
Waveshare 1.75C, flashed app-only at `0x20000` so the SDK token,
Wi-Fi and pairing in NVS survive.
