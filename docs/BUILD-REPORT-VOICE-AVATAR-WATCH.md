# Build report: voice + avatar sync + Freddy avatar + pocket watch (2026-12-02)

> Superseded the same day: this build mixed the two editions (sync on,
> Freddy pixel in). The lineup is now Standard
> (`muse-gadget-voice-watch-175c.bin`, stock pixel, no sync) and the
> Freddy clips edition; see the README builds table. Kept as the
> record of the pocket watch's first combined build.

Board: Waveshare ESP32-S3-Touch-AMOLED-1.75C. Toolchain: ESP-IDF
v6.0.3, target esp32s3, upstream SDK main as of 2026-12-02.

## Output

- `firmware/muse-gadget-voice-avatar-watch-175c.bin`, 2,560,000 bytes
  (app partition is 0x400000), SHA-256
  `f40b81bcb5014531b57ff10c611c69899939f94772f6c4bb23639c43b87d5516`

## Features in this build

- Live voice calls: `CONFIG_MUSE_REALTIME_VOICE=y`
  (`config/sdkconfig.voice-fragment`)
- Avatar sync: `CONFIG_MUSE_AVATAR_SYNC=y`
  (`config/sdkconfig.avatar-fragment`)
- Freddy, the animated pixel avatar: the custom renderer at
  `components/muse/avatar/muse_pixel.c` (repo copy:
  `avatar/muse_pixel_freddy.c`). The build log confirms it:
  "Custom avatar: components/muse/avatar/muse_pixel.c".
- Pocket watch idle face, feature 001: `CONFIG_MUSE_POCKET_WATCH=y`,
  idle threshold 30 s (`config/sdkconfig.pocket-watch-fragment`,
  sources in `features/pocket-watch-face/`).

## Verified in the generated sdkconfig before delivery

- `CONFIG_MUSE_REALTIME_VOICE=y`
- `CONFIG_MUSE_AVATAR_SYNC=y`
- `CONFIG_MUSE_POCKET_WATCH=y`, `CONFIG_MUSE_POCKET_WATCH_IDLE_S=30`
- `CONFIG_GADGET_SDK_TOKEN` is empty (length 0). No token is baked
  into the image; the gadget keeps the token in its NVS.

Note: the first compile of this combination (same day) silently had
realtime voice OFF, because the voice fragment was missing from the
defaults chain. The generated sdkconfig is the ground truth; check it
on every build.

## Build command

```sh
. ~/esp/esp-idf-v6/export.sh
idf.py -B build-watch-175c -DIDF_TARGET=esp32s3 \
  -DSDKCONFIG=build-watch-175c/sdkconfig \
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;devices/sdkconfig.muse;devices/sdkconfig.muse-waveshare-s3-175c;config/sdkconfig.voice-fragment;config/sdkconfig.avatar-fragment;config/sdkconfig.pocket-watch-fragment" \
  build
```

(Paths to the three fragments are absolute in the real invocation.
Run with `TMPDIR` pointed at a real disk directory on this VM: /tmp
is a 512 MB tmpfs and fills mid-build.)

## Flash

Preferred: the web flasher,
https://fabioc-aloha.github.io/muse-gadget-mods/flasher/
(app-only, and choose "do not erase" so the SDK token, Wi-Fi, and
pairing in NVS survive).

Or esptool (Windows, app only):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-avatar-watch-175c.bin
```
