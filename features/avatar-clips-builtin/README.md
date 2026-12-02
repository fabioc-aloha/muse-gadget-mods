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
