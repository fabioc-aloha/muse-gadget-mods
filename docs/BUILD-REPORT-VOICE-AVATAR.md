# Muse Gadget voice + avatar-sync firmware build report

Date: 2026-11-21
Board: Waveshare ESP32-S3-Touch-AMOLED-1.75C
Purpose: previous live-voice build plus the SDK's experimental avatar sync
(`CONFIG_MUSE_AVATAR_SYNC=y`), app image only, for flashing at 0x20000 so
the SDK token and Wi-Fi in NVS survive.

## Deliverable

- File: `~/workspace/muse-gadget-build/muse-gadget-voice-avatar-175c.bin`
- Exact size: 2,428,928 bytes (0x251000)
- SHA-256: ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b
- Partition fit (ESP-IDF's own check during the build):
  "muse-gadget.bin binary size 0x251000 bytes. Smallest app partition is
  0x400000 bytes. 0x1af000 bytes (42%) free." ota_0 stays at 0x20000, 4M,
  in the unchanged partitions_muse.csv.
- Signed with the SDK's committed dev signing key, same as before.
  Secure Boot is not enabled.

## Configuration

Per esp32/docs/avatar-sources.md, a separate build directory with the
avatar fragment loaded after the board overlay (the board overlay still
carries the voice flag appended by the previous build):

```sh
printf 'CONFIG_MUSE_AVATAR_SYNC=y\n' > ~/workspace/muse-gadget-build/sdkconfig.avatar-fragment
idf.py -B build-voice-avatar-175c -DIDF_TARGET=esp32s3 \
  -DSDKCONFIG=build-voice-avatar-175c/sdkconfig \
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;devices/sdkconfig.muse;devices/sdkconfig.muse-waveshare-s3-175c;/home/hatch/workspace/muse-gadget-build/sdkconfig.avatar-fragment" build
```

Verified in the generated `build-voice-avatar-175c/sdkconfig` before
compiling:

```text
4268:CONFIG_MUSE_BOARD_WAVESHARE_S3_175C=y
4341:CONFIG_MUSE_REALTIME_VOICE=y
4343:CONFIG_MUSE_REALTIME_VOICE_APP_ID="hatch-web"
4260:CONFIG_MUSE_AVATAR_SYNC=y
990:CONFIG_PARTITION_TABLE_FILENAME="partitions_muse.csv"
```

libwebp v1.6.0 was fetched by CMake FetchContent at configure time from
the pinned archive in esp32/cmake/avatar_webp.cmake (SHA-256 checked by
FetchContent; configure failed would have stopped the build). Its decoder
objects compiled into the image (29 webp source references in the build
log), and the `/voice/realtime` route string is present in the binary.

No SDK token baked in: `CONFIG_GADGET_SDK_TOKEN=""` verified, and the
build printed the expected "No SDK token" warning. The token and Wi-Fi
already in the board's NVS (0x11000) are untouched by an app-only flash.

Toolchain: ESP-IDF v6.0.3, same install as the voice build.

## Flash command (Windows, app only)

Run from the folder containing muse-gadget-voice-avatar-175c.bin, with
COMx replaced by the board's port:

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-avatar-175c.bin
```

After flashing: Settings → Avatar on the board gains a Source choice;
pick "My Muse" to follow the paired Muse's current avatar image
(Built-in remains the default until selected). Live voice behavior is
unchanged: tap the top talk button to start a call, press again to hang
up, hold for a voice note.

## Incidents

None. Configure and build both completed on the first run.
