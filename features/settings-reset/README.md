# Settings-only reset

A way to return every gadget setting to its default **without**
losing the setup that is painful to redo. ESP Web Tools can only
erase a whole chip, so this lives in the firmware and is triggered
from the flasher page's "Reset settings to defaults" button (Web
Serial), or by sending `>settings.reset` over the USB console.

## What it does

`muse_settings_reset_defaults()` (in
`components/muse/muse_settings.c`, see `settings-reset.patch`)
walks every key in the settings NVS namespace (`muse`) and erases
all of them except a keep-list:

- `host`, `vm`, `token`: the Muse server, VM id, and device token
  (the same keys `muse_settings_forget_server()` erases on unpair)
- `ssid`, `pass`: the Wi-Fi network's fallback credentials
  (`muse_settings_set_wifi` stores them here when the link layer
  does not)
- `passcode`: a settings reset must not silently unlock the gadget

Everything else (brightness, sleep, volume, text size, the pocket
watch options, the avatar source `avatar_src_v1`, and any future
setting) goes back to its compiled-in default. The console handler
prints `@settings_reset {"erased":N}` and restarts the gadget so
every module reloads the defaults. Wi-Fi credentials also live in
the Wi-Fi stack's own storage and BLE bonds in theirs; neither is
touched, so pairing and network survive.

Two honest consequences of "defaults": the avatar source returns
to Built-in, so the Freddy clips edition needs
Settings → Avatar → Source set back to My Muse afterwards; and
the synced portrait and clip files are service data, not settings,
so they are left alone.

`sdk-changes/` holds the full modified `muse_settings.c` and
`muse_settings.h` (shared with the pocket-watch-face feature,
whose copies are the same files). The `muse_glue.c` change is one
line in the console dispatcher and lives only in the patch.
