# Freddy's Arcade: roadmap

Status: **development project** as of 2026-12-23. The games
firmware started as a one-day spike and shipped 16 releases
(.1 to .16, all on 2026-12-23): four games, a paged tile
launcher, a Settings page, and its own power management. Fabio
promoted it to a standing project the same day. This file is
the plan; `docs/GAMES-FIRMWARE.md` is the reference for what
exists, and `games-fw/README.md` keeps the per-release record.

## Where things live

- Code: `games-fw/` in this repo (public).
- Releases: the flasher page, one current binary per edition,
  versioned filenames.
- Testing: Fabio flashes and plays; Freddy builds, verifies,
  and publishes. Nothing reaches the board without his flash.

## Working agreements

- **The power task only sets flags.** No LVGL calls, no game
  code, no panel commands outside the LVGL task. Two freezes
  (.12, .15) taught this; it is the project's first law.
- **Versioned filenames.** A new version is always a new URL;
  the manifest and the flasher page bump together.
- **Release checklist** (in `docs/GAMES-FIRMWARE.md`): bump the
  version everywhere, build, string-check the binary, push,
  verify the Pages download by hash.
- **Games are modules.** One game = one .c/.h pair on the
  shared contract (screen/start/stop, gamecv canvas, LVGL
  labels for text, own NVS namespace), plus one row in the
  launcher's GAMES table.
- **Fun beats useful.** This is a toy. Features earn their
  place by being delightful, not productive.

## Milestones

- **M1, spike proven (done, 2026-12-23).** Native games at
  native speed, real gravity, working power management,
  launcher and settings, public repo with full docs.
- **M2, stability and polish (in progress).** Clear the
  verification debt, add the battery gauge, make the flasher
  able to recover an erased board. (1.0.1 shipped 2026-12-23:
  launcher tiles centered, confirmed golden on the board. The
  voice era followed: 1.1.0 to 1.4.2 shipped 2026-12-25/26,
  an on-device sanoTTS voice with three tiers, a volume
  control, and two boot-loop fixes. The ear-driven fixes ran
  through 1.4.5, the pocket watch screen saver landed in
  1.5.0, and Fabio declared **1.5.1 the golden release** on
  2026-12-26 after flashing it: the voice and the watch are
  confirmed on his board.)
- **M3, Wi-Fi phase 2.** OTA updates and a LAN control page, so
  new games arrive without a cable.
- **M4, growth.** More games from the queue below; the tile
  grid already scales.

## Backlog, in order

1. **Verification debt.** The voice ear check is closed:
   Fabio's flash-and-iterate cycle through the 1.4.x releases
   settled the phrasing and timing, and his golden
   declaration on 1.5.1 (2026-12-26) confirms the voice and
   the pocket watch on the board. Still open: the .16
   sleep/wake retest (30-second sleep, wake by tap and
   buttons, three clean cycles), Genius frame rate, Freddy
   Slots reel-stop feel, and the Nano synthesis speed
   measurement in game.
2. **Battery indicator.** The AXP2101 knows the charge level;
   the Muse firmware shows it and we don't yet. Surface it in
   Settings first, then the launcher.
3. **Flasher recovery manifest.** Bootloader + partition table
   + app in one manifest on our flasher page, so a full erase
   (it happened once, 2026-12-23) recovers without the official
   flasher round-trip.
4. **Deep sleep option.** Panel-off sleep keeps the SoC
   running. A real deep-sleep mode (wake on button) would stretch
   the battery when the arcade sits in a drawer.
5. **Wi-Fi phase 2 (M3).** Join the home network with the
   credentials already in the board's NVS; OTA over the dual
   OTA slots (a new game is still a whole new image); a small
   LAN control page at the gadget's reserved address. While the
   games firmware is on the board it is not a Muse device;
   that stays true.
6. **Game queue.** Fireworks (tap to launch, shake for a
   finale), Ring Breaker (circular Breakout, paddle on the
   rim), Orbit Dash (one-touch reflex). Fabio picks; Freddy
   builds.
7. **Sound design pass.** Apart from the voice, every sound
   is a sine tone today. The
   ES8311 path can play richer synthesized sounds; a small
   shared effects kit (clicks, sweeps, noise bursts) would lift
   every game at once.

## Versioning

The spike era used date versions (2026.12.23.1 to .16). The
project era uses semantic versions (Fabio's pick, 2026-12-23):
the .16 feature set is **1.0.0**; feature releases step the
minor version and fix-only releases step the patch. Current
release: **1.5.1** (2026-12-26), declared golden by Fabio.
New binaries are named
`muse-gadget-games-175c-<semver>.bin` from 1.0.0 on; the
versioned-filename rule is unchanged.

## Open questions

- Should the backlog also live as GitHub Issues on the public
  repo, so outside contributors can pick items up? Fabio's
  call.
- Battery gauge in the launcher header, or Settings only?
  Decide when item 2 starts.
