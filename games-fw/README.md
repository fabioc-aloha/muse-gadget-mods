# Games firmware (dedicated arcade, no Muse)

A standalone ESP-IDF firmware for the Waveshare
ESP32-S3-Touch-AMOLED-1.75C that hosts games natively: no Muse
stack, no pairing, no token. Since 1.1.0 it has an on-device
voice (sanoTTS, synthesized on the chip) that calls the action
in every game. It boots into the Freddy's Arcade launcher: a paged 2x2 tile grid with four games (Snow
Globe, GYRE, Genius, Freddy Slots) and a Settings page. Fabio
approved the spike on 2026-12-23 ("Can we use a firmware just to
host the games and not muse? Simplify the firmware and use all
hardware capabilities"). It shipped 16 releases that day and is
now a standing development project; the plan is
`docs/ROADMAP.md`.

The full reference (architecture, buttons and power, game rules,
NVS map, how to add a game, version history) is
`docs/GAMES-FIRMWARE.md` in this repo. This file keeps the build
notes and the per-release record.

## Layout

- `main/main.c`: boot (BSP panel + touch; LVGL partial rendering
  through two 60-line internal-DMA draw buffers), the launcher,
  the Settings screen, screen switching, and the power task
  (buttons, sleep, power off; it only sets flags, the LVGL task
  does the touching).
- `main/gamecv.c`: shared canvas rasterizer for the games
  (RGB565, byte-swapped like the display).
- `main/snowglobe.c`, `main/gyre.c`, `main/genius.c`,
  `main/slots.c`: the four games. Each owns a PSRAM canvas, a
  33 ms LVGL timer, and an NVS namespace for its scores.
- `main/qmi8658.c`: the Muse driver's register sequence with one
  change, CTRL2 = 0x06 (125 Hz) instead of 0x0d (21 Hz).
- `main/imu_events.c`: verbatim copy from the SDK boards folder
  (Apache license header intact).
- `main/pmu.c`: AXP2101 key arming and software power-off.
- `main/tone.c`: ES8311 playback through the BSP codec, queue +
  worker, sine bursts with raised-cosine fades; same clamps as
  the speaker capability (hz 100..8000, ms 1..2000, volume 0..100).
  Also the 24 kHz PCM path and the codec volume the voice uses.
- `main/voice.cpp`: the on-device voice (since 1.1.0): sanoTTS
  synthesis from baked phoneme-ID phrases in three tiers (Nano,
  Clear, Small), a producer/consumer player task, task stacks
  and arenas in PSRAM. The upstream runtimes are `snt_tiny.c` /
  `SanoTTSTiny.cpp` (tiny) and `snt_nano.c` with
  `snt_kernels_ref.c` (nano); the phrase tables are the
  generated `arcade_voice_phrases.h` and
  `arcade_voice_phrases_nano.h`.
- `partitions.csv`: verbatim copy of the Muse partition table,
  so this firmware is an app-only flash at 0x20000 (ota_0, 4 MB)
  over the existing Muse bootloader, and flashing any Muse
  edition back is the same one step.
- `main/idf_component.yml`: pins lvgl, the Waveshare BSP, and
  esp_codec_dev by `override_path` into the SDK's
  `managed_components/`, so the build is offline and
  version-matched to the Muse firmware.

## Build

```sh
. ~/esp/esp-idf-v6/export.sh
cd games-fw
idf.py -B build -DIDF_TARGET=esp32s3 build
```

Release 1.5.1: 1,325,840 bytes, SHA-256
`829d5fcd684fe9ee80aa9cf44f77902d123933ed75f6760aaadb507ee925447e`,
published as `firmware/muse-gadget-games-175c-1.5.1.bin`.

Release 1.5.1 (2026-12-26): **the GOLDEN release.** Fabio
flashed 1.5.1 on 2026-12-26 and declared it golden: the
voice ear check and the pocket watch are confirmed on the
board by him, and this is the version the project rests on.
The fix in it: the set-time screen's time was
not legible (Fabio's flash report). Two causes: show_timeset
updated the labels before the screen was built, so they were
blank on first open; and the time was montserrat 28. The
update order is fixed (build, fill, load), the time is now
montserrat 48 in a fixed-width centered label, and the date
line is full brightness instead of grey.

Release 1.5.0: 1,325,792 bytes, SHA-256
`d0c80bd35d9e7deee5f51b5bef5cc8e02d3db6f18d31bcde4c8aebd37e5b1f83`,
published as `firmware/muse-gadget-games-175c-1.5.0.bin`.

Release 1.5.0 (2026-12-26): the pocket watch screen saver,
Fabio's pick from the Muse editions. The dial is the exact
face from features/pocket-watch-face (drawing code ported
unchanged: caseless cream dial, Roman numerals with IIII,
letter-spaced MUSE, weekday + day line, red second hand
ticking once a second), in a new watchface.c. It covers the
launcher and Snow Globe after the Settings Watch delay
(Off / 30 sec / 1 min / 2 min / 5 min, default 30 sec), dims
the panel to 30% of the brightness setting while up, vetoes
screen sleep while up, and dismisses on any touch or press
(the dismiss tap is swallowed by the canvas, so it cannot
land on a game). Set the Watch delay longer than Screen
sleep and sleep wins first, same as the Muse editions.
The clock has no network or RTC to feed it in this edition:
CMake bakes the build moment in as BUILD_EPOCH, so a fresh
flash starts within minutes of the true time (US Eastern,
DST rules via POSIX TZ); the time is saved to NVS every
10 minutes and at power-off and resumes from the later of
save and seed, and Settings gains a Time row opening a
set-time screen (H/M/Day steppers) for corrections. New
voice_busy-style care taken with the internal-RAM budget:
the watch canvas buffer (434 KB) is PSRAM, allocated only
while the watch is up.

Release 1.4.5: 1,308,224 bytes, SHA-256
`975bfba0318a07c5ad65f23be7f68e4804e0c50a268ffd1b58e7115d17bb24c6`,
published as `firmware/muse-gadget-games-175c-1.4.5.bin`.

Release 1.4.5 (2026-12-26): Slots phrase split, at Fabio's
word. "Best of luck." moves to a new slots/enter phrase fired
once in slots_start; the spin phrase now says "Spinning." on
every spin. Phrase set back to 18 phrases + 33 fragments;
both tiers rebaked and Whisper-verified.

Release 1.4.4: 1,308,080 bytes, SHA-256
`d76ed7c2116dd901e89030442b46fc7378c53b262fe6278fb58252a2ad97ebcc`,
published as `firmware/muse-gadget-games-175c-1.4.4.bin`.

Release 1.4.4 (2026-12-26): two on-board fixes from Fabio's
1.4.3 flash. Genius start is sequenced: the start phrase now
plays to the end before the first pad flashes (new ST_INTRO
state polls the new voice_busy() API, 400 ms minimum wait,
4 s failsafe); the voice was overlapping the first flash.
Slots: "Best of luck." is now the spin wording on ALL tiers.
In 1.4.3 it was a Nano-only variant, and a board whose saved
Settings voice is Clear or Small kept saying "Good luck.";
the phrases.json text itself changed, both headers rebaked,
tiny render verified by Whisper round-trip.

Release 1.4.3: 1,308,144 bytes, SHA-256
`a1a127f2e6db655e148df7cd81b72cff6998995e27990afcd6c9b411241417f7`,
published as `firmware/muse-gadget-games-175c-1.4.3.bin`.

Release 1.4.3 (2026-12-26): three Fabio-directed trims. The
Genius "Your turn." call is removed entirely (call site and
baked phrase, both tiers; the phrase set is now 17 phrases +
33 fragments). The Genius round-clear blips (660 + 880 Hz on
completing a sequence) are removed: the voice and the pad
tones are enough. Slots spin: the Nano tier now says "Best of
luck." instead of "Good luck.", which Fabio heard as badly
pronounced through the speaker; the wording is a nano_text
variant in phrases.json, the Clear and Small tiers keep
"Good luck." (C-runtime renders of both wordings transcribe
clean with Whisper; the pick was Fabio's ear.)

Release 1.4.2: 1,308,176 bytes, SHA-256
`c11f37f497a377e981c9ed0ebf779001eb652ae9dc8b6f9674734c8adf0bc241`,
published as `firmware/muse-gadget-games-175c-1.4.2.bin`.

Release 1.4.2 (2026-12-26): no beeps where the voice speaks,
at Fabio's word ("remove the bips when voice is used, like in
the snow globe"). Removed, because a voice phrase fires on the
same event: the Snow Globe stir chime (the 3-note rise), the
GYRE game-over jingle and wave-advance beeps, the Genius
game-over buzz, the Slots spin beep, win jingles and refill
beep. Kept, because they are gameplay, not announcements:
GYRE's shot and explosion sounds, the Genius pad tones (the
game itself), and the Slots reel-stop click.

Release 1.4.1: 1,308,528 bytes, SHA-256
`588738def6c8090bf0a686c97510b3f66967d8fac368a108357347c4824c91dd`,
published as `firmware/muse-gadget-games-175c-1.4.1.bin`.

Release 1.4.1 (2026-12-26): boot-loop fix for 1.4.0. On the
board, 1.4.0 died at the same LVGL draw-buffer allocation as
1.3.2 (main.c buf1/buf2, ESP_ERR_NO_MEM), but for a new reason:
the nano runtime's scratch statics (mel ring, iSTFT tables,
decoder scratch, about 80 KB in snt_nano.c) landed in internal
BSS and shrank the boot heap block from 179 KiB to 99 KiB, so
the two 55,920-byte DMA buffers no longer fit. All 18 nano
scratch arrays now carry EXT_RAM_BSS_ATTR and live in PSRAM
(CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY was already on);
verified in the ELF: the statics sit at 0x3C14xxxx and
snt_nano.c keeps only 12 bytes of internal BSS. The 1.4.0
preflight missed this because it audited allocations, not
static BSS growth; the check is now: compare the ELF's
internal-RAM BSS per new object against the last working
build. No behavior change beyond placement.

Release 1.4.0: 1,308,528 bytes, SHA-256
`52200cf4ea2e34d265af39613e35d15a04bc40489f6515c0f36b7ad67e731227`,
published as `firmware/muse-gadget-games-175c-1.4.0.bin`.
Preflight record: `PREFLIGHT-1.4.0.md` in this directory.
Pushed and flashed 2026-12-26; it boot-looped on the board
(see 1.4.1).

Release 1.4.0 (2026-12-26): a third voice tier, Nano, becomes the
default. Fabio's verdict on the 26k Clear voice through the gadget
speaker was "I cannot understand" (2026-12-25), so the Nano tier
runs upstream's E12-nano runtime (snt_nano.c) with the
en_us_e12nano model (294,642 params: front_q8 175,456 B + decoder
164,224 B, byte-identical to upstream's golden fixtures). It is
NOT en-hfc-nano: that package ships a DSP decoder instead of the
model_q8.bin the C runtime consumes, and upstream ships no C
runtime for it; e12nano is the model the C runtime and ESP32-S3
port are gated against (host gate: 8/8 golden rows, min corr
0.984 vs the 0.98 threshold). Settings → Voice now cycles Nano →
Clear → Small. Saved choices keep their meaning (NVS voice_q
0 = Clear, 1 = Small from 1.2.0-1.3.x; 2 = Nano; a missing key
means fresh install and defaults to Nano). Phrases were re-baked
in the nano 62-symbol ID space (voice/bake_nano.py, same
phrases.json) and Whisper-verified; three phrases carry nano
wording variants (Snow Globe shake "Snow is falling.", Genius
turn "Your turn now.", Genius best "New best score."). Phrase
resolution moved into the voice task against the active tier, so
a queued quality switch can never feed one tier's IDs to the
other runtime. The nano arena is 256 KB in PSRAM (host peak for
our longest phrase: 92,464 B); task stacks stay in PSRAM and
internal DMA RAM is untouched from 1.3.3. Known pre-existing
gap, unchanged from 1.1.0: the baked phrases arcade/pick_game
and snowglobe/settled have no call sites and are never spoken.
On-board RTF and the ear check are still open: they need a
flash and Fabio's ears.

Release 1.3.3: 946,288 bytes, SHA-256
`55a8bd0755c19e17bc852365e8dade7ab6e8f1e1825adc94d0f1c7ff34a38255`,
published as `firmware/muse-gadget-games-175c-1.3.3.bin`.

Release 1.3.3 (2026-12-25): boot-loop fix. 1.3.2 crashed at
boot: the player task's 8 KB internal-RAM stack, taken before
app_main allocates the LVGL DMA draw buffers, pushed that
allocation over the edge (main.c:794, buf1/buf2,
ESP_ERR_NO_MEM, abort, repeat). Both voice task stacks now
live in PSRAM via xTaskCreatePinnedToCoreWithCaps
(CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY was already on),
returning 24 KB to internal RAM. No behavior change beyond
that. Built; not yet flashed.

Release 1.3.2: 946,176 bytes, SHA-256
`3f3e9a3907ae2887a977b6aacc5e0e7e0dcd48dc5324e56febb8b19aa90fa197`,
published as `firmware/muse-gadget-games-175c-1.3.2.bin`.

Release 1.3.2 (2026-12-25): playback breakup fix. The 1.3.1
in-callback chunk streaming starved the codec between chunks
(synthesis and playback took turns in one task), and the
voice glitched on the board. Playback is now a true
producer/consumer pair: the voice task synthesizes into the
PSRAM ring at full speed while a dedicated player task
(core 1, priority 6) drains it to the speaker at real-time
rate, starting with the first chunk. Low delay, no gaps by
construction. Built; not yet flashed.

Release 1.3.1: 945,632 bytes, SHA-256
`6f9769e4aaa50ffa906bf0728d84fe38e8fa3b8aa84efbcb7f85014936f5d66b`,
published as `firmware/muse-gadget-games-175c-1.3.1.bin`.

Release 1.3.1 (2026-12-25): event audit plus streaming
playback. The audit found every phrase hook on the right
event except one gap: the composed score announcement
("Your score is ...") was baked but never called. GYRE and
Genius game over now speak the score (GYRE: points; Genius:
sequence length), between the game-over line and the
new-best line; a score of zero stays silent (no zero
fragment is baked). Playback is now streaming: the synth
callback flushes 250 ms chunks to the speaker as they are
generated instead of waiting for the whole phrase, so the
first sound lands a fraction of a second after the event.
Built; not yet flashed.

Release 1.3.0: 945,328 bytes, SHA-256
`470cf1b6655324c09fec951061f65514707b2925f150f691ab7c1bab3d1db9c6`,
published as `firmware/muse-gadget-games-175c-1.3.0.bin`.

Release 1.3.0 (2026-12-25): voice performance fix plus a
Volume control. First on-board run of 1.2.0 showed synthesis
starved by the render loop: RTF 1.43 at boot degraded to
17.35 in game (15 ids took 20.9 s), so phrases arrived late
or dropped and only one was heard. Fixes: the voice task is
pinned to core 1 at priority 6 (LVGL owns core 0), and the
CPU clock rises 160 to 240 MHz. Settings gains a Volume
slider (0 to 100, live, persisted in NVS `launcher/volume`,
default 80, was a hardcoded 70); it drives the ES8311 codec
volume for both tones and voice. Built; not yet flashed.

Release 1.2.0: 945,040 bytes, SHA-256
`d81b21cd8e325f21418b6a3a89fc9a8d50558e4e26c966a6edea9a2a5ccbb37f`,
published as `firmware/muse-gadget-games-175c-1.2.0.bin`.

Release 1.2.0 (2026-12-25): Settings gains a Voice row,
Clear / Small. Clear is the 26k voice from 1.1.0; Small is
the 9k QR voice (18,342 B blob reconstructed from the
published QR payload, SNQ1 SHA-256 9159ef7b..., same Piper
phoneme ID space, verified on the host with the baked
phrases). The choice persists in NVS (`launcher/voice_q`),
switches between phrases, and plays the welcome line as an
audible sample in the new voice. +18,912 bytes over 1.1.0.
Built and host-verified; not yet flashed.

Release 1.1.0: 926,128 bytes, SHA-256
`1804288814296f8c6621cadc52c63b05de841f70f51f5fe3cd483c892a3412ed`,
published as `firmware/muse-gadget-games-175c-1.1.0.bin`.
Firmware files carry their
version in the filename (Fabio's rule, 2026-12-23, after a stale
browser cache flashed the previous build): a new version is
always a new URL, so no cache can serve old bytes.

Release 1.1.0 (2026-12-25): the Arcade talks. On-the-fly
sanoTTS synthesis (upstream Ampixa tiny runtime, GPL-3.0) with
the en-hfc-26k voice (53,254 B blob) renders baked phoneme-ID
phrases on the chip at 24 kHz through the existing ES8311
speaker path: a launcher welcome, Snow Globe shake phrases,
GYRE start/damage/wave/game-over calls, Genius prompts, and
Slots calls, with wave and score numbers composed at runtime
from word fragments. Fabio's call on the design: a large phrase
collection generated live beats storing audio in board memory.
Phrase set and wording evidence live in the spike folder
(`sanotts-gadget-spike/voice/PHRASES.md` in Fabio's workspace).
+78,832 bytes over 1.0.1. Built and host-verified; NOT yet
flashed or heard on the board (re-pairing still pending), and
on-board synthesis speed is the open measurement: the voice
task logs synth ms versus audio ms per phrase.

Release 1.0.1 (same day): launcher geometry fix. Fabio: the
tiles were not centered on the screen and the Freddy Slots
tile was being clipped. The 168x132 tiles put the bottom-right
corner at r ~229 of the panel's 233, inside on paper but close
enough to the rim to read as clipped, and the block sat 7 px
low. Tiles are now 156x124 with 14 px gaps, the 326x262 block
centered exactly on the circle's center, corners at r ~210.
First fix-only release under semver.

Release 1.0.0 (same day): the semver era opens. Identical code
to .16; the only change is FW_VERSION itself, so the Settings
page now reads "Games 1.0.0". The .16 feature set is the 1.0.0
baseline (Fabio's ruling when he promoted the spike to a
project): feature releases go 1.1.0, 1.2.0, and fix-only
releases 1.0.1, 1.0.2.

Release .16 (same day): freeze fix. Fabio: "Board froze instead
of turning screen off." The .13 fix moved game calls out of the
power task but left one direct call behind: screen_off/screen_on
ran esp_lcd_panel_disp_on_off in the power task, and that panel
command shares the QSPI bus with the LVGL task's flush path; a
collision wedges the bus, and the power task dying with it is
why the buttons and wake went dead too. The new Settings page
made it easy to hit (a 30-second sleep test). Now the power
task only sets s_sleep_pending / s_wake_pending; the LVGL task
consumes them at the top of its loop, wake first. The rule is
complete now: the power task touches no LVGL and no panel IO,
only flags and the PMU (I2C).

Release .15 (same day): launcher redesign plus Settings. The
button stack (full at four games) is now a paged 2x2 tile grid:
tiles are rebuilt per page from a GAMES table, swipes turn the
page (LV_EVENT_GESTURE on the launcher, tiles bubble), page
dots appear when there is more than one page, and each tile
shows a fresh NVS sublabel (GYRE and Genius best, Slots bank,
the globe's "shake the snow"). A Settings pill under the grid
opens a settings screen with: Sound (a master gate in tone.c),
Screen sleep (cycles 30 sec / 1 min / 2 min / 5 min / Off,
drives the power task's idle timeout, 0 = never), Brightness
(BSP brightness_set, 25..100, applied live and at boot), and
Scores reset (two-tap confirm, erases the gyre, genius and
slots NVS namespaces). Settings live in NVS namespace
"launcher" (sound, sleep_ms, bright), loaded at boot. Leaving
Settings is the Back pill or the top-button hold: the exit
condition in the power task now keys on s_exit_armed, set by
games and Settings alike. The old launcher hint moved into the
Settings screen.

Release .14 (same day): Freddy Slots, a fourth game, written
native for this firmware (slots.c; there is no cartridge
version). Three reels with drawn-shape symbols (bone, star,
heart, bell, cherry; weights 1/3/4/4/5 of 17). A spin costs 1
credit; the reels scroll with a cubic ease-out and stop left
to right at 0.9/1.3/1.7 s, each with a click, landing on an
outcome drawn at spin start. Three of a kind pays 100/50/30/
20/10 by symbol, any pair pays 2. The bank (credits and best)
lives in NVS namespace "slots"; at zero, a tap refills 100
free. Tap or the top button spins. The launcher grows to four
buttons (56 px tall, title raised).

Release .13 (same day): freeze fix. On .12, pressing the top
button in GYRE froze the device and the buttons went dead.
Cause: the power task called the game's primary handler and
show_launcher() directly, and GYRE's title-screen reset touches
LVGL labels; LVGL is single-threaded with the LVGL task, so the
cross-task call wedged both tasks, and the power task dying is
why the bottom button's power-off stopped answering too. The
power task now only sets flags (s_primary_pending,
s_exit_pending); the LVGL task consumes them in its own
context, exit first. No game logic changed.

Release .12 (same day): all three games baked in, plus two
fixes from Fabio's .11 testing. GYRE and Genius are ported
natively from their Wasm cartridges (new gamecv.c shared
rasterizer; gyre.c, genius.c; HUD and text as LVGL labels at the
cartridges' positions; best scores in NVS namespaces "gyre" and
"genius"; the top button fires/starts through a primary-button
callback the power task dispatches on the down edge). The
launcher lists all three games. Exit is the top button held
1.5 s in any game (Fabio's call: more intuitive, and a screen
hold would fight GYRE's steering and Genius's pads); the
globe's touch long-press exit is unregistered so all three
behave the same, and the launcher hint says so. Shake: the .11
magnitude trigger also fired on a plain turn (the gravity
estimate lags the rotation), so it now counts direction
reversals of the dynamic acceleration past 0.5 g: two reversals
inside 600 ms is a quick shake, and it keeps firing while the
shaking lasts; a turn rotates smoothly and never reverses.
One build note: the inserted block's peak variable is named
pkm because pm already exists in the gravity code below it.

Release .11 (same day): shake response. Fabio: shaking did not
work very well; it should respond more quickly and spread the
flakes. Two causes: the shared imu_events detector wants four
full swings at 1.5 g before it fires, and stir() was a single
gentle kick (vd -190..-60, vp +/-70). Now the IMU task also
watches the dynamic acceleration (reading minus a slow 3-axis
gravity estimate, 0.02/sample at 125 Hz): past 0.55 g the shake
flag sets within a sample or two and keeps firing while the
shaking lasts. The tick side re-kicks at most every 110 ms
(first kick of a burst is a full stir with chime and hint,
later kicks just re-spread), and kick_flakes throws much wider:
vd -340..-90, vp +/-170.

Release .10 (same day): power management. Fabio: the screen
never went off and the device could not be turned off, because
the spike never talked to the AXP2101 PMU at all. New pmu.c
mirrors the Muse SDK's muse_pmu for this board: it arms both
hardware key shutdowns (REG22 bit1, REG10 bit2), sets the PWR
hold-off to 10 s and clears the unused IRQs. A power task in
main.c polls the buttons (BOOT = GPIO0, low while held; PWR =
GPIO3, high while held through its inverter): bottom button
short press toggles the screen, 1.5 s hold writes the AXP2101
soft power-off; top button short press wakes; the screen also
sleeps after 2 idle minutes (the Muse firmware's default) and
wakes on a tap, which the power task polls directly from the
touch controller while LVGL is paused. Sleep here is panel-off
only; the SoC keeps running, so battery drain while asleep is
higher than the Muse firmware's deep sleep.

Release .9 (same day): the real-globe model, Fabio's call. The
.8 parking still read as a conveyor on the sides and lost
flakes when flipped. Now the glass is a floor on the whole
circumference: a falling flake that reaches the rim (radius
230 - rest depth) while gravity presses it outward (radial
press > 0.25) sticks to the glass, layered by its rest depth;
a glass flake stays while its radial press holds above 0.15
and falls again when it fades. The dome keeps its own settle
and support rules. Parking, release and respawn are all gone;
no flake ever leaves, so the snowfall never thins out.

Release .8 (same day): snow is conserved. Fabio on .7: snow
falling to the sky "ends up rotating and re-appearing from the
ground", same sideways. The .7 respawn recycled exiting flakes
to the opposite edge, a conveyor belt. Now a flake that passes
the border is parked off-screen and stays out; a release pass
lets parked snow back in from the up-gravity edge (the sky)
only while gravity points at the dome again (s_gy > 0.45), two
flakes per tick, so the snowfall rebuilds over a few seconds
after the board is righted.

Release .7 (same day): the border rule. Fabio: snow that is not
falling toward the ground should go past the screen border,
including flakes that never touch the ground. The gravity-frame
bowl is gone. The painted dome (fixed in screen space) is the
only ground: a flake settles only when gravity presses it into
the dome (dome_press < -0.30 against the dome's outward normal;
a settled flake loses support above -0.20 and falls again).
Everywhere else a flake falls until its distance from center
exceeds 252 (the panel shows 233), then respawns at the
up-gravity edge with a fresh sideways offset.

Release .6 (same day): the gravity axis fix. Fabio flashed .5,
called the look perfect, and reported the snow fell to the left
when the board was upright. That measurement pins the QMI8658
mounting on this board: +x points up-screen, +y points
left-screen, +z out of the screen. The fall direction in screen
coordinates is therefore (a.y, a.x); the .3/.5 code used the
guessed (-a.x, +a.y). One-line change in the IMU task of
snowglobe.c, comment updated with the measured mapping.

Release .5 (same day): the cartridge look, restored. Fabio: the
Wasm cartridge "looked great", the native .3/.4 scene "is not
great". The scene rendering is now a faithful port of the
cartridge's draw(): flat COL_SKY fill, hard-edged filled shapes,
the cartridge palette (COL_PINE back to 0x14532D), the same
stars, crescent moon, chord-line dome, single-color pines,
ornaments and star strokes, flakes as plain filled circles.
The .3 renderer extras (gradient sky, Bayer dithering, AA
circles, moon halo, star glow, ornament highlights, two-tone
pines with snow lines) are removed. Kept from .3/.4: the
gravity-frame physics and the RGB565_SWAPPED color fix.

Release .4 (same day): the color fix. Every build so far rendered
with scrambled colors (Fabio's .3 photos: navy button magenta,
sky a rainbow) because the CO5300 QSPI AMOLED wants byte-swapped
RGB565 and the firmware used plain RGB565. The display is now
LV_COLOR_FORMAT_RGB565_SWAPPED (the format the Muse firmware
sets for its QSPI AMOLED boards) and the rasterizer stores its
canvas pixels swapped to match.

Release .3 (same day, Fabio's feedback on .2: graphics looked
poor, and the snow should obey real gravity): the rasterizer
gained a dithered gradient sky, anti-aliased circles, a moon
halo, two-tone pines, and a sky backdrop on the launcher; and
the physics moved into the gravity frame. The IMU task keeps a
smoothed fall direction from the accelerometer (screen coords:
(-a.x, +a.y), trusted when the planar magnitude exceeds 0.25 g);
flake velocity and the ground bowl are computed along it, so
tilting slides the pile to the low rim and flipping the board
sends the snow to the top. The axis signs are derived from the
sensor conventions; Fabio's flip test on hardware is the check.

Build history: the first build failed on three ESP-IDF v6 API
shapes in `main.c` (the transfer-done callback lives on the panel
IO handle, not the panel; touch needs `bsp/touch.h`; plus a format
slip in the fps label). Fixed against the real headers; the
rebuild was clean. The .1 build then booted on the board but
showed nothing: full-frame LVGL draw buffers in PSRAM cannot be
DMA'd by the SPI master, and its fallback copy buffer (a whole
434 KB frame) exceeds internal RAM, so every flush failed with
"Failed to allocate priv TX buffer". Release .2 switches to
60-line partial draw buffers in internal DMA RAM (the canvas
keeps its full frame in PSRAM), which is the pattern the Muse
firmware's own display port uses.

## Known unverified risks (first flash)

- The spike does not port Muse's AXP2101 PMU init; it assumes the
  power rails default on. If the panel stays dark, port the
  minimal PMU enable sequence next.
- LVGL 9 API usage compiled clean; on-screen behavior (launcher,
  canvas, exit long-press) is verified only when Fabio flashes it.

## Phase 2 (planned, Fabio 2026-12-23: "plan the wifi later")

Wi-Fi, after the spike proves itself on the board:

- Join CorreaNET using the credentials already in the board's
  NVS from the Muse provisioning.
- OTA updates over the dual ota_0/ota_1 slots: new game builds
  arrive without USB. Note the packaging difference: native games
  are compiled in, so a new game is a new firmware image, not a
  cartridge.
- A small LAN control server at the gadget's reserved
  192.168.1.127 (start a game, status), drivable from Freddy's VM.
- While this firmware is on the board the gadget is not a Muse
  device: no app presence, no Muse voice. Flashing Arcade back
  restores all of that.
