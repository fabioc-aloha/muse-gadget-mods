# Muse Gadget voice firmware build report

Date: 2026-11-21
Board: Waveshare ESP32-S3-Touch-AMOLED-1.75C
Purpose: stock Muse Gadget firmware plus live voice calls
(`CONFIG_MUSE_REALTIME_VOICE=y`), app image only, for flashing at 0x20000
over the existing stock install so the SDK token and Wi-Fi in NVS survive.

## Deliverable

- File: `~/workspace/muse-gadget-build/muse-gadget-voice-175c.bin`
- Exact size: 2,232,320 bytes (0x221000)
- SHA-256: 5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a
- Partition fit: ota_0 is 4M (4,194,304 bytes) at offset 0x20000 in
  partitions_muse.csv. The image uses 53% of the slot; ESP-IDF's own
  app_check_size reported 0x1DF000 bytes (47%) free.
- Signed with the SDK's committed dev signing key, same as the stock
  web-flasher builds. Secure Boot is not enabled.

Note on size: a third-party build guide suggested roughly 3.9 MB for this
board. This build is 2.23 MB because it is the upstream board configuration
plus the one voice flag, without that guide's extra overlays (wake word
model, custom features). The voice code is verifiably in the image: the
binary contains the `/voice/realtime` route string and the
`/voice/end-call` call-lifecycle log strings from
components/muse/muse_voice_call_core.c.

## Toolchain and sources

- ESP-IDF v6.0.3 exactly (official release zip from espressif/esp-idf
  GitHub releases; `idf.py --version` printed "ESP-IDF v6.0.3").
  Installed under `~/workspace/muse-gadget-build/esp-idf`, tools under
  `~/workspace/muse-gadget-build/idf-tools`, target esp32s3 only.
- SDK: facebookincubator/muse-gadget-sdk, main branch tarball fetched
  2026-11-21, in `~/workspace/muse-gadget-build/muse-gadget-sdk`.

## Configuration

Built by hand per esp32/AGENTS.md (the 1.75C has no board.sh helper):

```sh
idf.py -B build-voice-175c -DIDF_TARGET=esp32s3 \
  -DSDKCONFIG=build-voice-175c/sdkconfig \
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;devices/sdkconfig.muse;devices/sdkconfig.muse-waveshare-s3-175c" build
```

One change to the SDK tree: `CONFIG_MUSE_REALTIME_VOICE=y` appended to
`esp32/devices/sdkconfig.muse-waveshare-s3-175c`.

Verified in the generated `build-voice-175c/sdkconfig` before compiling:

```text
4340:CONFIG_MUSE_REALTIME_VOICE=y
4342:CONFIG_MUSE_REALTIME_VOICE_APP_ID="hatch-web"
4267:CONFIG_MUSE_BOARD_WAVESHARE_S3_175C=y
650:CONFIG_IDF_TARGET="esp32s3"
990:CONFIG_PARTITION_TABLE_FILENAME="partitions_muse.csv"
```

No SDK token was baked in: `CONFIG_GADGET_SDK_TOKEN` is empty, the build
printed the expected "No SDK token" warning, and per the SDK README a
token stored in NVS takes precedence over a build-time one. Fabio's board
already holds its token and Wi-Fi in NVS from the web-flasher setup, and
an app-only flash does not touch NVS (0x11000, 48K).

## Flash command (Windows, app only)

Run from the folder containing muse-gadget-voice-175c.bin, with the
board plugged in and COMx replaced by the board's port:

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-175c.bin
```

If esptool is not installed: `python -m pip install esptool` first.
If the board will not enter the bootloader: hold BOOT, tap PWR/reset,
release BOOT, run the command again.
To go back to stock at any time, reflash with the Muse Gadget Web
Flasher as before.

After flashing: on this board a tap of the talk button (top button)
starts a live voice call, a second press hangs up, and holding still
sends a voice note (per esp32/AGENTS.md, "Other boards retain
tap-to-call and hold-for-note"). Muse's greeting is off by default.
Calls end after 45 s of quiet or 15 minutes maximum.

## Build incidents

- The first build run was killed by a runtime restart mid-compile,
  leaving one zero-byte object file (esp_netif wlanif.c.obj), which
  failed the link-stage ldgen step with "file format not recognized".
  The file was deleted and the rebuild completed cleanly; a full scan
  confirmed it was the only truncated object in the tree.
- Nothing else failed. No board, config, or deliverable substitutions
  were made.
