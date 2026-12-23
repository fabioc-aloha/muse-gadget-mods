# Feature 004: accelerometer capability for apps

Shipped in Arcade edition 2026.12.23.1 (2026-12-23).

## Why

The Snow Globe cartridge asks the apps API for the `accel` device so
shaking and tilting can stir the snow. The API defines the device,
but on the Waveshare 1.75C board nothing registered it: the board's
QMI8658 motion sensor was wired only into the firmware's own
lift-wake / face-down logic. `dev_find("accel")` returned -1 and
shake silently never worked.

## What

In `board_capabilities.c` (device builds, `#ifdef ESP_PLATFORM`,
registered from `board_capabilities_init()` when the board provides
`motion_read`):

- Capability `accel` with fields x/y/z in g (-8..8) and events
  tap, double_tap, shake, face_up, face_down, matching the
  well-known definition in the apps API.
- A worker task polls the board's `motion_read` hook, converts
  milli-g to g, caches the latest sample for reads, feeds the shared
  `imu_events` detector, and pushes samples and events through the
  capabilities registry while an app has the device open.
- `.start` powers the sensor via `motion_enable(true)`; `.stop`
  powers it down only when the firmware's own motion gestures are
  not using it.

The Muse driver samples the QMI8658 at its low-power 21 Hz rate,
so the shared detector (tuned for ~100 Hz feeds) wants a firm
shake, not a gentle wiggle. That is a firmware sampling limit, not
an app bug; the dedicated Games edition firmware samples at 125 Hz
instead.

`CMakeLists.txt` gains `boards/imu_events.c` in the Waveshare
1.75/1.75C branch so the detector links into this board's build.

## Files

- `board-capabilities.patch`: the capability, against the pristine
  upstream `esp32/components/muse/board_capabilities.c`.
- `cmake-lists.patch`: the one-line CMake change, same base.

## Verification

Binary check on the 2026.12.23.1 Arcade build: the descriptor
string "Accelerometer (QMI8658)" is present; size 2,822,144 bytes,
SHA-256 `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517`.
On-device verification (device.guide lists accel, Snow Globe shake
test) is Fabio's, after he flashes and re-pairs.
