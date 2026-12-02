# Built-in clip packs bind themselves

Upstream's clip player only starts after the avatar sync sets a
"binding", which happens when the Muse service returns an avatar
identity for the account. When the service returns no avatar (the
gadget's Avatar status shows "Unavailable"), nothing binds, and even
a clip pack embedded in the firmware never plays: the face falls
back to the built-in pixel avatar.

`builtin-pack-binding.patch` (against
`components/muse/muse_avatar_motion.c` in the SDK) adds one block
to `muse_avatar_motion_tick()`: when a pack is linked into the app
image (`MUSE_AVATAR_BUILTIN_PACK`), the first tick binds it with
zero keys, which `load_pack()` explicitly ignores for a built-in
pack. That single call drives the whole upstream machine: the bind
bumps the epoch, the epoch change is what makes the player task
load the pack, and the loaded pack's clips play whenever the avatar
source is "My Muse". Everything else is unmodified upstream code;
synced packs keep their normal binding flow.

First attempt, for the record: an earlier version of this patch
instead made the four binding *checks* return true for built-in
packs. It compiled and shipped (firmware SHA-256 `e370aa30…`) but
never loaded the pack on the device, because the player loads only
when the epoch *changes*, and with no bind call the epoch never
changed. The checks were reverted; the bind call is the fix.

The player still requires the personal source, and the still image
still comes only from sync; during listening and speaking the face
falls back to the pixel renderer until a still has synced.

## Two more patches in the same file (2026-12-02, builds 2026.12.2.10)

The bind fix was necessary but not sufficient on the 1.75C; the
console status (`>avatar.motion`) showed the player bound and the
pack loaded once, then dead. Two memory facts from the board's own
heartbeat and the player code:

- The gadget's steady free PSRAM is ~1.3 MB. Upstream's `RESERVE`
  is 1 MiB, and `load_pack()` requires pack size + reserve free;
  the decoder start has a second gate at reserve + 768 KiB. A
  941 KB pack (edge 240, CRF 24, near the format's 1 MiB cap)
  could pass neither gate in steady state. The patch sets
  `RESERVE` to 512 KiB, and the built-in pack is rebuilt slim
  (348 KB), so both gates pass with margin.
- A failed attempt latches `s_failed`, and the tick never starts
  the player again until an enable toggle or re-pair. For a
  built-in pack (known-good bytes; the failure is a moment of
  memory pressure, not a bad pack), the patch lets the existing
  retry window clear the latch so the player recovers on its own.
