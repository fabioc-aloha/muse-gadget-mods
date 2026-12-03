# Feature 003: the speaker capability for apps

Registers the well-known `speaker` device so apps can beep.
(`board-capabilities.patch`, against upstream
`esp32/components/muse/board_capabilities.c`.)

## Why

The apps API defines a well-known speaker — one action, `tone`
(hz 100–8000, ms 1–2000, volume 0–100%) — and `gadget.h` documents
it, but upstream registers no such capability on any board, so
`dev_find("speaker")` always failed and apps had no way to make
sound. This board has a speaker; it was simply never exposed.

## The change

In `board_capabilities.c`, device builds only (`#ifdef ESP_PLATFORM`,
so the host simulator is untouched):

- A `capability_t` named `speaker` whose descriptor matches
  `api.json`'s well-known definition exactly (description, the tone
  action, its three params and ranges).
- Registration in `board_capabilities_init()` gated on
  `!muse_board->mic_init` — upstream's own marker for "a board with
  mic_init has no speaker" (`muse_board.h`).
- The action's `call` never blocks (the registry contract): it
  validates, drops the request if a voice call is live, and queues
  the tone. A small worker task synthesizes a sine burst with 5 ms
  fades (click-free ends) and writes it with `muse_audio_write`.
  The worker powers the codec on and leaves the power-off
  transitions to the voice layer, which owns them.

Shipped in the Arcade edition 2026.12.3.3. First user: GYRE
(fire/kill/breach/wave/game-over tones; silent on firmware without
the capability, by `dev_find` failing cleanly).
