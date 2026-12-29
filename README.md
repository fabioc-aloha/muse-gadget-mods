![Muse Gadget Mods banner: Freddy, the Muse named after Fabio's dog, beside the project title](assets/banner-freddy-gadget-scene.png)

# Muse Gadget Mods

**Read in other languages:** English (this file) · [Español](README.es.md) · [Português](README.pt.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [العربية](README.ar.md) · [हिन्दी](README.hi.md) · [繁體中文](README.zh-TW.md)

Custom firmware work for Fabio's DIY Muse gadget: a Waveshare
ESP32-S3-Touch-AMOLED-1.75C board running Meta's open-source
[Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
(Apache-2.0). The stock web-flasher firmware is text-only; this repo
holds our builds and, going forward, real feature work on top of the SDK.

Inside: ESP-IDF v6 firmware for a round 466x466 AMOLED smart
display with capacitive touch, a QMI8658 motion sensor, a speaker
and an AXP2101 PMU. A voice-assistant gadget with a pocket-watch
idle face and avatar sync; a WebAssembly (Wasm) app platform with
installable game cartridges; and Freddy's Arcade, a dedicated
retro-arcade games firmware with a physics snow globe, a
Gyruss-style circular shooter (GYRE), a Simon-style memory game
(Genius), and a three-reel slot machine (Freddy Slots), all
native LVGL on ESP32-S3, flashed from the browser with ESP Web
Tools.

> **A note on anthropomorphizing AI:** People worry, reasonably, about
> AI assistants pretending to be people. So we didn't make this one
> more human. We doggified it. The assistant on this gadget is Freddy,
> a dog: he wags, he grins, he fetches answers. Good boy, not a person.

## Board

- Waveshare ESP32-S3-Touch-AMOLED-1.75C
- Toolchain: ESP-IDF v6.0.3, target esp32s3
- App images flash at `0x20000` (ota_0, 4 MB). App-only flashes preserve
  the SDK token, Wi-Fi, and pairing stored in NVS.

## Builds

Current releases: Standard **2026.12.2.10**, Freddy
clips edition **2026.12.2.11** (both add the settings-only reset,
below), the Arcade edition **2026.12.23.1** (2026-12-23: adds the
accelerometer capability for apps, feature 004, so the Snow Globe
cartridge can feel shakes and tilts. See
`docs/BUILD-REPORT-ARCADE.md`), and the Games edition
**1.5.1** (2026-12-26: a dedicated games firmware with no
Muse stack at all: four native games, a Settings page, an
on-device voice that calls the action, and the pocket watch
screen saver. Fabio declared 1.5.1 the golden release the
same day; see `games-fw/`). The November rows are the earlier config-only builds,
kept for reference.

| File | Features | Size | SHA-256 |
| --- | --- | --- | --- |
| `firmware/muse-gadget-voice-watch-175c.bin` | **Standard edition:** voice + pocket watch idle face (caseless dial, its own SNTP clock, dimmed while up, controls in Settings → Display → Pocket watch) + settings-only reset, the regular stock Muse pixel avatar, no avatar sync | 2,428,928 | `f9b6c6408b4533675481626eb01508d42758d8fdcaa76c81383ac01c20def85d` |
| `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin` | **Freddy clips edition:** everything in Standard, plus avatar sync (Freddy's portrait for the voice states) and his real animation clips embedded (all six states, slim 348 KB pack) with the built-in-pack patches (self-bind, memory reserve, failure-latch retry), so the clips play without waiting for avatar sync | 3,018,752 | `f11c411f86e94a583111dd9d0cde61498529f22443f7c22deb64c0564a917402` |
| `firmware/muse-gadget-voice-watch-apps-175c-2026.12.23.1.bin` | **Arcade edition (2026.12.23.1):** everything in Standard, plus the WebAssembly apps system (`CONFIG_MUSE_WASM_APPS`, WAMR interpreter) so Muse can install games and apps that open from the gadget's launcher, plus the speaker (003) and accelerometer (004) app capabilities; stock pixel avatar, no avatar sync | 2,822,144 | `1544bfd23fd093a690d4f869e5a218f398db5e95834aa97a9129a42bd55af517` |
| `firmware/muse-gadget-games-175c-1.5.1.bin` | **Games edition (1.5.1, golden):** dedicated games firmware, no Muse stack, with an on-device voice: since 1.1.0 a sanoTTS voice synthesized on the chip calls the action in every game (Settings tiers Nano, Clear, Small; numbers composed live). It boots into the Freddy's Arcade launcher, now a paged 2x2 tile grid (swipe for more pages, page dots, each tile shows the game's best score or bank) with a Settings page (sound on/off, screen sleep 30 sec to 5 min or off, brightness, voice quality, volume, pocket watch delay, clock time, score reset), over four native games: the Snow Globe (scene rendering ported faithfully from the Wasm cartridge: flat sky, hard-edged shapes, cartridge palette; QMI8658 at 125 Hz; snow falls along real gravity and accumulates like a real globe: on the painted dome where gravity presses it in, and on the glass all the way around the circumference everywhere else; only a quick shake stirs it, counted by direction reversals of the dynamic acceleration, so turning the globe over no longer stirs; ES8311 tone synth, on-screen fps counter), GYRE (the circular shooter: drag to steer, tap or top button to fire) and Genius (the watch-and-repeat memory game in the Brazilian toy's two-tone panel), both ported faithfully from their Wasm cartridges with best scores kept in NVS, and Freddy Slots (a three-reel slot machine written for this firmware: tap or top button to spin, reels ease out and stop left to right, three bones pay the 100 jackpot, any pair pays 2, the bank is kept in NVS and refills free when empty); hold the top button 1.5 s in any game to return to the launcher; since 1.5.0 the Muse editions' pocket watch covers the launcher and the Snow Globe when idle (dimmed to 30 percent, sleep vetoed while up, its clock seeded at build time and corrected in Settings); AXP2101 power management: screen sleeps after 2 idle minutes or on a short press of the bottom button, wakes on a tap or button, 1.5 s hold of the bottom button powers off; same partition table, app image only, no token or pairing needed | 1,325,840 | `829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e` |
| `firmware/muse-gadget-voice-175c.bin` | Stock + live voice calls (`CONFIG_MUSE_REALTIME_VOICE=y`) (2026-11-21) | 2,232,320 | `5d1f5e053e5a5ee472d03284206ee6e0bcad68dacc62deb31649079a8c9c864a` |
| `firmware/muse-gadget-voice-avatar-175c.bin` | Voice + avatar sync (`CONFIG_MUSE_AVATAR_SYNC=y`) (2026-11-21) | 2,428,928 | `ec758a80f8dc75d1545d22293178e5d2eafcf2e8e4b7e827d07213c9aef3993b` |

No SDK token is baked into either image. Full build commands, config
verification, and flash instructions are in `docs/`.

Flash (Windows, app only):

```bat
python -m esptool --chip esp32s3 -p COMx -b 460800 --before default-reset --after hard-reset write-flash 0x20000 muse-gadget-voice-watch-175c.bin
```

## Flashing with the web flasher

Both current editions install from the browser, no command line:

**https://fabioc-aloha.github.io/muse-gadget-mods/flasher/**

1. Open the page in Chrome or Edge on a computer. Web Serial does not
   work in Safari, Firefox on desktop, or on iOS.
2. Connect the gadget by USB.
3. Click the **Install** button for the edition you want (Standard,
   or the Freddy clips edition) and pick the gadget's serial port.
   The install dialog shows the build version; it should match the
   current release above.
4. When the installer asks about erasing the device, choose
   **do not erase**. The flasher writes only the app image at
   0x20000; the SDK token, Wi-Fi, and Muse pairing live in NVS and
   survive an app-only flash. Erasing wipes them.
5. When it finishes, unplug and let the gadget boot. The pocket
   watch takes the face after the idle delay (30 seconds by
   default); its on/off, delay, and dim level are the gadget's own
   Settings → Display → Pocket watch controls.
6. The same page has a **Reset settings to defaults** button: it
   talks to the gadget over USB and returns every setting to its
   default while keeping the Muse pairing, SDK token, Wi-Fi, and
   passcode (feature 002, needs the current builds).

**First time, or fully erased gadget?** This flasher is an updater:
it preserves the SDK token already on the gadget, but it cannot put
one there. Do the full setup once, first:

1. Get an SDK token at [gadgets.muse.ai](https://gadgets.muse.ai)
   (Account, then SDK tokens).
2. Run the [official Muse flasher](https://facebookincubator.github.io/muse-gadget-sdk/):
   it flashes the stock firmware and provisions your token.
3. Pair the gadget in the Muse app.
4. Come back to this flasher for the custom build and future updates.

How it works: `flasher/index.html` loads ESP Web Tools and the
manifests (`flasher/manifest.json`, `flasher/manifest-clips.json`)
point it at the app binaries in `firmware/` with offset 131072
(0x20000), `new_install_prompt_erase` set so the erase is a choice,
never a default. The manifest and firmware URLs carry the release
version as a query string (`?v=2026.12.2.11`): the firmware files
keep the same names every release, and without the version tag a
browser happily flashes the previous release from its cache.
GitHub Pages serves the folder (`.nojekyll` at the repo root keeps
Pages from processing the site).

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

- **001, pocket watch idle face** (built 2026-12-02, confirmed on
  the board the same day): an analog pocket watch takes the face
  when the gadget sits idle, drawn edge to edge (the device itself
  is the case), Roman numerals with IIII at the 4, a red second
  hand. It feeds its own clock by SNTP (the Wi-Fi build never
  receives the phone's time), stays lit while it is up (auto-sleep
  is vetoed), and runs dimmed like a screen saver. On/off, the idle
  delay, and the dim level are Settings → Display → Pocket watch
  on the gadget itself. Sources and apply notes in
  `features/pocket-watch-face/`, design and the full fix history in
  `docs/pocket-watch-face.md`, enabled by
  `config/sdkconfig.pocket-watch-fragment`.
- **002, settings-only reset** (built 2026-12-02): every gadget
  setting back to its default while the Muse pairing, SDK token,
  Wi-Fi network, and passcode survive, triggered by the flasher
  page's Reset button (Web Serial) or `>settings.reset` on the USB
  console. Design and the keep-list reasoning in
  `features/settings-reset/`.

  ![Pocket watch idle face in the SDK simulator](assets/screenshot-pocket-watch.png)

- **Freddy, animated pixel avatar** (experiment, 2026-12-02): the
  procedural renderer redrawn as Fabio's dog: tan fur, black cap,
  cream muzzle, red bandana, white earbuds, wagging tail. The
  owner's verdict: it reads as a Muse avatar in dog colors, not
  as a dog, so it is **not** the face of any current build; the
  clips edition keeps it only as the deep fallback renderer for
  states with no clip and no synced portrait. Kept here as the
  record of the attempt: `avatar/muse_pixel_freddy.c`, previews in
  `avatar/previews/`.

  ![Freddy idle animation](avatar/previews/idle.gif)

  ![Freddy in all nine states](avatar/previews/all-states.png)

  ![Freddy on the face page in the SDK simulator](assets/screenshot-freddy-face.png)

  (Simulator shot: the digital clock above Freddy is drawn by the
  simulator's always-on home UI; the 1.75C Wi-Fi build has no such
  clock, which is what the pocket watch face is for.)

## Roadmap

- **Freddy's Arcade is a development project** (since
  2026-12-23): milestones, backlog, and working agreements live
  in `docs/ROADMAP.md`. Current release 1.5.1, the golden
  release (2026-12-26).
- Confirm the Freddy clips edition's clip playback on the 1.75C
  (under test by the owner now; the Standard edition and the
  pocket watch settings are confirmed on the board).
- More features beyond config flags: this repo is the home for them.

## Layout

- `firmware/` built app images
- `config/` sdkconfig fragments (the actual deltas vs upstream)
- `docs/` build reports and feature designs, including
  `docs/GAMES-FIRMWARE.md`, the games firmware reference, and
  `docs/ROADMAP.md`, the Freddy's Arcade project roadmap
- `features/` feature modules and their SDK changes
- `avatar/` the Freddy pixel renderer and its previews
- `games/` the Wasm game cartridges (GYRE, Genius, Snow Globe)
- `games-fw/` the dedicated native games firmware (Freddy's Arcade)

Upstream SDK: https://github.com/facebookincubator/muse-gadget-sdk

## Credits

- Built on Meta's open-source
  [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk)
  (Apache-2.0). The Muse editions here are feature patches
  against its sources; see the NOTICE file for the full
  attribution.
- The games firmware's on-device voice uses
  [sanoTTS](https://github.com/ampixa/sano) by Ampixa, and its
  display runs on the LVGL component (MIT).

**Contributors are credited, always.** If you contribute a
feature, a fix, a translation, or a field report, your name or
GitHub handle goes in this section and in the release notes
for the version that ships your work. Credit is not a favor
here; it is part of the deal.

## Related projects

From the same house:

- [The Muse Directory](https://fabioc-aloha.github.io/muse-directory/):
  a website directory of Muse projects, this one included.
- [Muse Toolbox](https://github.com/fabioc-aloha/muse-toolbox):
  maintenance rituals, connectors, and skills for Muse owners.
- [Freddy Method DJ](https://github.com/fabioc-aloha/freddy-method-dj):
  journey playlists on Spotify, YouTube, and Apple Music.
- [Alex ACT ONE for Muse](https://github.com/fabioc-aloha/Alex_ACT_ONE_Muse):
  61 critical thinking skills.
- [YouTube MCP Tools](https://github.com/fabioc-aloha/youtube-mcp-tools):
  an MCP server for evidence-first YouTube research.

*Keywords: ESP32-S3 firmware, ESP-IDF, Waveshare Touch AMOLED,
Muse Gadget, Muse Gadget SDK, Meta Muse, Muse Gadget mods,
round smart display, DIY voice assistant, AI gadget, pocket watch
face, LVGL games, retro arcade, handheld game console, WebAssembly
Wasm apps, snow globe, circular shooter, Gyruss, Simon game,
Genius game, slot machine, homebrew games, open-source firmware.*
