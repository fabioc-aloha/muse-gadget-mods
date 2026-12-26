# Preflight: Games 1.4.0 (Nano voice tier)

Build: `firmware/muse-gadget-games-175c-1.4.0.bin`, 1,308,528 bytes,
SHA-256 `52200cf4ea2e34d265af39613e35d15a04bc40489f6515c0f36b7ad67e731227`.
Built 2026-12-26 with ESP-IDF v6 (`idf.py build`, exit 0). App
partition 69% free (0x13f770 of 0x400000). Not pushed, not
flashed at writing time; it was pushed and flashed later the
same day (see the addendum at the end).

## Passed (on disk)

- Version identity: FW_VERSION "1.4.0" in main.c; filename
  muse-gadget-games-175c-1.4.0.bin; manifest-games.json version
  1.4.0 pointing at that filename; flasher page shows 1.4.0 with
  manifest link ?v=1.4.0; the string "1.4.0" is present in the
  binary. Published bin is byte-identical to build/games-fw.bin
  (same SHA-256).
- Nano blobs in the binary: front_q8 and model_q8 head and tail
  32-byte sequences found verbatim in the .bin; ELF symbols
  sanotts_nano_front_q8 = 175,456 B and sanotts_nano_model_q8 =
  164,224 B, matching upstream's golden fixtures byte for byte
  (SHA-256 ec5538b3... / 5d7fef54..., the values upstream's
  ESPHome component publishes). Tiny blobs unchanged (18,342 B
  and 53,254 B symbols present).
- Settings: labels "Nano", "Clear", "Small" all present in the
  binary; the row cycles Nano → Clear → Small; NVS voice_q stores
  the VOICE_QUALITY_* value (0 Clear / 1 Small keep their
  1.2.0-1.3.x meaning, 2 Nano, missing key = Nano default).
- Host gate for the C nano runtime (upstream's own): `make -C
  mcu test-nano` PASS, 8 golden rows, min corr 0.984251 against
  the 0.98 gate, arena peak 171,008 B. Log:
  ~/workspace/sanotts-gadget-spike/nano140/host-gate.log.
- Baked nano phrases verified in Python (nano.synthesize_ids)
  and in the C runtime on the host: 18 phrases + 4 composed
  examples rendered and transcribed with faster-whisper small;
  all carry their content words (remaining diffs are recognizer
  artifacts: digits for spoken numbers, too/two, "Freddie S.",
  clip-initial "We've"). C renders of welcome / damage /
  game_over transcribe word-exact. Logs in
  ~/workspace/sanotts-gadget-spike/nano140/.
- Phrase hooks audit: 16 of 18 baked phrase keys have call sites
  (launcher welcome; GYRE start/damage/game_over/new_best; Genius
  start/your_turn/wrong_pad/new_best; Slots spin/pair/three_kind/
  jackpot/refill; Snow Globe shake/storm), and the composed
  helpers are called (voice_say_wave in gyre.c, voice_say_score
  in gyre.c and genius.c). Same audit passes identically for the
  nano table (same keys).
- Memory budget: nano arena 256 KB allocated in PSRAM
  (heap_caps_aligned_alloc, MALLOC_CAP_SPIRAM); host-measured
  peak for our longest phrase 92,464 B, upstream golden worst
  row 171,008 B. Voice task stacks remain PSRAM (unchanged from
  1.3.3); no new internal-RAM allocations, so the 1.3.2 LVGL
  draw-buffer boot trap is not re-armed. Nano adds no internal
  DMA pressure: PCM still flows through the existing PSRAM ring.
- Producer/consumer design unchanged: nano synthesis feeds the
  same ring via the same callback shape; phrases stay strictly
  sequential; queue depth 4, drop-when-full unchanged. CPU clock
  240 MHz and core-1 pinning unchanged from 1.3.x.

## Failed / gaps found

- Pre-existing (since 1.1.0, both tiers): baked phrases
  arcade/pick_game and snowglobe/settled have no call sites in
  game code, so they are never spoken. Not a 1.4.0 regression;
  wiring them needs an event-placement decision, left for Fabio.

## Still needs the device

- Flash 1.4.0 (flasher page, do not erase) and confirm the boot
  log: "voice quality nano: front 175456 B + dec 164224 B,
  arena 262144 B" and "voice ready" with no abort past the LVGL
  buffer allocation (the 1.3.2 trap point).
- Ear check at Settings → Voice = Nano, Volume high: welcome at
  boot, a GYRE run (wave call + spoken score), one Genius round.
  Intelligibility on the real speaker is the whole point of this
  release and cannot be verified on disk.
- Per-phrase log lines "phrase (nano): ... RTF ..." from a game
  in progress: nano synthesis speed under load on this board is
  unmeasured (upstream's ESP32-S3 numbers are for its own dev
  app, not this firmware). If RTF > 1 in game, phrases will lag
  but stay sequential and drop-safe.
- Confirm a saved Clear or Small choice survives the update:
  set Voice to Clear on 1.3.3, flash 1.4.0 without erase, check
  Settings still shows Clear and the boot applies it.

## Addendum (2026-12-26, after the flash)

Fabio flashed 1.4.0 and it boot-looped at the LVGL
draw-buffer allocation (ESP_ERR_NO_MEM, the 1.3.2 trap
point). The memory-budget check above audited allocations
and missed static BSS growth: the nano runtime's scratch
statics (about 80 KB in snt_nano.c) landed in internal BSS
and shrank the boot heap block from 179 KiB to 99 KiB, so
the two DMA draw buffers no longer fit. Fixed in 1.4.1:
all 18 scratch arrays carry EXT_RAM_BSS_ATTR and live in
PSRAM, verified in the ELF. The preflight check is now an
ELF internal-RAM BSS comparison against the last working
build. The device checks above carried over to 1.4.1 and
1.4.2.
