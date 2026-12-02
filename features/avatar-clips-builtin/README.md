# Built-in clip packs play without a sync binding

Upstream's clip player only starts after the avatar sync sets a
"binding", which happens when the Muse service returns an avatar
identity for the account. When the service returns no avatar (the
gadget's Avatar status shows "Unavailable"), nothing binds, and even
a clip pack embedded in the firmware never plays: the face falls
back to the built-in pixel avatar.

A pack linked into the app image is the owner's own avatar, embedded
on purpose. `builtin-pack-binding.patch` (against
`components/muse/muse_avatar_motion.c` in the SDK) adds one helper,
`bound_ok()`, used at the four places that consulted the binding:

- the player task's admission check (`keys()`),
- the frame-currency check (`current()`),
- the frame acquire gate (`muse_avatar_motion_acquire()`),
- the player start condition in `muse_avatar_motion_tick()`.

With `MUSE_AVATAR_BUILTIN_PACK` defined (the build does this when
`CONFIG_MUSE_AVATAR_ANIMATIONS_PACK` is set), `bound_ok()` is true
and the embedded pack plays as soon as the avatar source is set to
"My Muse" on the gadget. Without the define, upstream behavior is
unchanged: synced packs still require their binding.

The player still requires the personal source, and the still image
still comes only from sync; during listening and speaking the face
falls back to the pixel renderer until a still has synced.
