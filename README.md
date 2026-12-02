![Muse Gadget Mods banner — Freddy the dog peeking over a brass pocket watch face](assets/banner-muse-gadget-mods.svg)

# Muse Gadget Mods

Custom firmware work for Fabio's DIY Muse gadget: a Waveshare
ESP32-S3-Touch-AMOLED-1.75C board running Meta's open-source
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
(Apache-2.0). The stock web-flasher firmware is text-only; this repo
holds our builds and, going forward, real feature work on top of the SDK.

> **A note on anthropomorphizing AI:** People worry, reasonably, about
> AI assistants pretending to be people. So we didn't make this one
> more human. We doggified it. The assistant on this gadget is Freddy,
> a dog: he wags, he grins, he fetches answers. Good boy, not a person.

## Board

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, target esp32s3
- App images flash at `0x20000` (ota_0, 4 MB). App-only flashes preserve
  the SDK token, Wi-Fi, and pairing stored in NVS.

## Current builds (2026-11-21)

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-175c.bin` | Stock + live voice calls (`CONFIG_MUSE_REALTIME_VOICE=y`) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voice + avatar sync (`CONFIG_MUSE_AVATAR_SYNC=y`) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Standard edition:** voice + pocket watch idle face, the regular stock Muse pixel avatar, no avatar sync (2026-12-02) | 2,363,392 | `3bcce0ad042690ee53d4fcddcb9452b0f3df5948b75db83298d4b2b5e9d517e1` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Freddy clips edition:** everything in Standard, plus avatar sync (Freddy's portrait) and his real animation clips embedded (all six states) with the built-in-pack binding patch, so the clips play without waiting for avatar sync (2026-12-02) | 3,543,040 | `e516800e1d676cdce5181f6c5c2d3c9a08a653c9cab29d2c8964104866c188df` |

No SDK token is baked into either image. Full build commands, config
verification, and flash instructions are in `docs/`.

Flash (Windows, app only):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-avatar-175c.bin
```

## Flashing with the web flasher

The current build (voice + avatar sync + Freddy avatar + pocket watch
face) installs from the browser, no command line:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. Open the page in Chrome or Edge on a computer. Web Serial does not
   work in Safari, Firefox on desktop, or on iOS.
2. Connect the gadget by USB.
3. Click **Install** and pick the gadget's serial port.
4. When the installer asks about erasing the device, choose
   **do not erase**. The flasher writes only the app image at
   0x20000; the SDK token, Wi-Fi, and Muse pairing live in NVS and
   survive an app-only flash. Erasing wipes them.
5. When it finishes, unplug and let the gadget boot. The pocket
   watch appears after 30 seconds idle on the face page.

**First time, or fully erased gadget?** This flasher is an updater:
it preserves the SDK token already on the gadget, but it cannot put
one there. Do the full setup once, first:

1. Get an SDK token at [gadgets.muse.ai](https://gadgets.muse.ai)
   (Account, then SDK tokens).
2. Run the [official Muse flasher](https://facebookincubator.github.io/muse-gadget-sdk/):
   it flashes the stock firmware and provisions your token.
3. Pair the gadget in the Muse app.
4. Come back to this flasher for the custom build and future updates.

How it works: `flasher/index.html` loads ESP Web Tools and
`flasher/manifest.json` points it at the app binary in `firmware/`
with offset 131072 (0x20000), `new_install_prompt_erase` set so the
erase is a choice, never a default. GitHub Pages serves the folder
(`.nojekyll` at the repo root keeps Pages from processing the site).

## What we know about the avatar (researched 2026-12-02)

- Avatar **sync** ("My Muse" source) is stills-only by design: the
  firmware's WebP loader rejects animated files and caps images at
  512 KiB (upstream issue #514).
- **Avatar animations** are a separate upstream feature
  (`CONFIG_MUSE_AVATAR_ANIMATIONS=y`, loaded after avatar sync): the
  board plays converted clips of the phone avatar (idle, waking,
  working, making something, waiting, level-up) via
  `esp32/tools/muse/avatar_clips.py`. Clips do not cover talking,
  listening, petting, error, or off states.
- The **built-in avatar** is a procedural pixel-art renderer
  (`muse_pixel.c`) with an animation for every state. Upstream's
  `tools/muse/avatar.py` + `AVATAR_RECIPE.md` let a Muse redraw that
  renderer as a custom character, with GIF previews per animation.

## Features

- **001, pocket watch idle face** (built 2026-12-02, simulator
  verified): an analog pocket watch takes the face after 30 idle
  seconds. Sources and apply notes in `features/pocket-watch-face/`,
  design in `docs/pocket-watch-face.md`, enabled by
  `config/sdkconfig.pocket-watch-fragment`.

  ![Pocket watch idle face in the SDK simulator](assets/screenshot-pocket-watch.png)

- **Freddy, animated pixel avatar** (built 2026-12-02, GIF verified):
  the procedural renderer redrawn as Fabio's dog — tan fur, black cap,
  cream muzzle, red bandana, white earbuds, wagging tail.
  `avatar/muse_pixel_freddy.c`, previews in `avatar/previews/`.

  ![Freddy idle animation](avatar/previews/idle.gif)

  ![Freddy in all nine states](avatar/previews/all-states.png)

  ![Freddy on the face page in the SDK simulator](assets/screenshot-freddy-face.png)

  (Simulator shot: the digital clock above Freddy is drawn by the
  simulator's always-on home UI; the 1.75C Wi-Fi build has no such
  clock, which is what the pocket watch face is for.)

## Roadmap

- Rebuild on current upstream SDK with voice + avatar sync + avatar
  animations, and test clip playback on the 1.75C.
- More features beyond config flags: this repo is the home for them.

## Layout

- `firmware/` built app images
- `config/` sdkconfig fragments (the actual deltas vs upstream)
- `docs/` build reports and feature designs
- `features/` feature modules and their SDK changes
- `avatar/` the Freddy pixel renderer and its previews

Upstream SDK: https://github.com/facebookincubator/muse-gadget-sdk
