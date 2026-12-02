# Build report: Freddy animation clips edition (2026-12-02)

Everything in BUILD-REPORT-VOICE-AVATAR-WATCH.md, plus Freddy's real
animation clips embedded in the firmware.

## Output

- `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin`,
  3,543,040 bytes (app partition is 0x400000), SHA-256
  `e44165c61d5e07b4e3870d1ed77d1218ba45542364730e0a0bcd3c94257d61a3`
- Verified in the binary: the clip pack's `MAVPK01` header is present,
  and the generated sdkconfig carries all four feature flags
  (REALTIME_VOICE, AVATAR_SYNC, POCKET_WATCH, AVATAR_ANIMATIONS) with
  an empty SDK token.

## The binding patch (why there are two builds of this edition)

The first clips build (SHA-256 `70269d59…`) embedded the pack but
never played it on Fabio's gadget: upstream's player waits for a
sync "binding" that only arrives when the Muse service returns an
avatar identity, and the service currently returns none for his
account (the gadget's Avatar status reads "Unavailable"). The
fix in `features/avatar-clips-builtin/`'s patch: on its first tick
the firmware binds the embedded pack itself (zero keys, which the
built-in pack path ignores), and that bind is what makes the player
load the pack. An intermediate build (`e370aa30…`) instead relaxed
the binding checks and never loaded the pack on the device; it was
replaced the same morning, and the feature README tells that story.
The still image is not embedded; it still arrives only by sync.

## The clips

Source: Fabio's live Muse avatar animation MP4s (480x480, 24 fps,
8 s), the same state clips the phone avatar plays. Mapped to the
gadget's six clip kinds:

| Gadget kind | Source clip |
| --- | --- |
| idle | idle |
| waking | idle |
| working | working |
| waiting_for_subagents | working |
| making_something | making_something |
| milestone_level_up | milestone_level_up |

Converted with the SDK's own tool:

```sh
python3 tools/muse/avatar_clips.py convert \
  --directory clips-src --output clips/freddy-clips.mavpack \
  --unbound --edge 240 --fps 16 --crf 24 \
  --clips idle waking working making_something waiting_for_subagents milestone_level_up
```

Pack: 940,940 bytes (firmware cap is 1 MiB), 240x240 at 16 fps.
The pack and its MP4 sources are build inputs kept out of git; the
sources regenerate from the avatar, and the pack rebuilds from them
with the command above. Talking, listening, petting, error, and off
have no clips by design; those states keep the personal image.

## Build

Same command as the watch build, with
`config/sdkconfig.animations-fragment` appended to
SDKCONFIG_DEFAULTS. The fragment sets
`CONFIG_MUSE_AVATAR_ANIMATIONS=y` and
`CONFIG_MUSE_AVATAR_ANIMATIONS_PACK` to the pack's absolute path.

Build note: the first attempt was interrupted mid-compile by a VM
restart, which left one corrupt object inside libfreetype.a
(`psaux.c.obj: file format not recognized` at ldgen). Deleting that
component's build output and rebuilding fixed it; the shipped binary
is from the clean run.

## Flash

The web flasher's "Freddy clips edition" button
(https://fabioc-aloha.github.io/muse-gadget-mods/flasher/), app-only,
choose "do not erase". Fabio's call (2026-12-02): Freddy can be a
gadget celebrity, so this build is published like the others.

## State at builds 2026.12.2.9 (superseded by the sections below)

The clips edition is now `firmware/muse-gadget-voice-avatar-watch-clips-175c.bin`
at release 2026.12.2.9 (SHA-256 `cb76faf26effaf0ca89c36fbdadf4d0c4c1481ee9f7c42dc7ca3915716d100b8`),
carrying everything the Standard edition gained since: the pocket
watch (caseless dial, SNTP clock feed, sleep veto) and its Settings
controls. The embedded pack is byte-identical to the one audited
above. The owner's portrait syncs (the service returns his avatar,
and the gadget caches the still), so the clip player has both its
paths: the sync binding and the built-in-pack self-bind. On-board
clip playback is under test by the owner now.

## Memory gates and the latch, 2026-12-02 (builds 2026.12.2.10)

Supersedes the pack statement above: the embedded pack is no
longer the 941 KB one. Console diagnosis on the board
(`>avatar.motion`) showed the player bound, `coverage` 63 (a load
had succeeded once), then `failed: true` latched with zero frames
decoded. The gadget's steady free PSRAM is ~1.3 MB (its own
heartbeat), while upstream's load gate wants pack + 1 MiB reserve
free and the decoder gate wants reserve + 768 KiB: the 941 KB
pack could pass neither in steady state. Fixes, all in
`muse_avatar_motion.c` (see the regenerated
`features/avatar-clips-builtin/builtin-pack-binding.patch`):
RESERVE 1 MiB → 512 KiB; a latched failure clears on the retry
window for a built-in pack; and the pack itself rebuilt slim
(edge 192, 348,150 bytes, SHA-256 `8bfdec50…`). Clips firmware
2026.12.2.10, SHA-256 `116dea13…`; the Standard edition is
unchanged at 2026.12.2.9.

## Settings reset added, 2026-12-02 (clips 2026.12.2.11)

Supersedes the last line above: both editions then gained the
settings-only reset (feature 002 in `features/settings-reset/`),
Standard as 2026.12.2.10 (SHA-256 `f9b6c640…`) and the clips
edition as 2026.12.2.11 (SHA-256 `f11c411f…`). The clips-specific
content is identical to 2026.12.2.10 (same slim pack, verified
embedded byte-for-byte). As of this writing, on-board confirmation
that the clips play end to end is still pending the owner's next
console run; the portrait remains unavailable on the service side
and unrelated to these builds.
