#!/usr/bin/env python3
"""Talk to the Muse gadget's USB console and ask the avatar clip
player how it is doing.

Usage:
    python gadget_console.py COM5          avatar diagnostics (below)
    python gadget_console.py COM5 reset    reset settings to defaults

(Replace COM5 with the gadget's serial port, the same one the web
flasher used. Needs pyserial:  python -m pip install pyserial)

The reset sends "settings.reset": every gadget setting returns to
its default while the Muse pairing, SDK token, Wi-Fi network, and
passcode are kept. The gadget prints an @settings_reset line and
reboots itself. The flasher page has the same reset as a button;
this is the no-browser fallback. Needs firmware 2026.12.2.10
(Standard) or 2026.12.2.11 (Freddy clips edition) or newer.

It sends five commands, waiting a few seconds between them:
    avatar                      sync status: source, identity reads
    avatar.motion               player status as JSON
    avatar.motion=1             re-enable the player (clears a
                                latched failure) and print status
    avatar.motion.preview=0     force the idle clip to play
    avatar.motion               status again (frames should move)

IMPORTANT: leave the gadget on its face page, awake and untouched,
while this runs. The clip player is driven from the face page's
own redraw; in Settings or a menu it never ticks and every
counter reads zero.

Commands on this console start with a ">" prefix (the SDK's own
tools do the same); a bare line is ignored as log noise. The
script adds the prefix for you.

Everything the gadget prints is shown. Copy the @avatar_motion
lines back to Freddy.
"""

import sys
import time

import serial  # pyserial


def drain(port, seconds, out):
    end = time.time() + seconds
    while time.time() < end:
        data = port.read(4096)
        if data:
            text = data.decode("utf-8", errors="replace")
            out.append(text)
            sys.stdout.write(text)
            sys.stdout.flush()


def main():
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != "reset"):
        print(__doc__)
        return 2
    port = serial.Serial(sys.argv[1], 115200, timeout=0.2)
    time.sleep(1.0)
    drain(port, 2.0, [])  # boot/banner noise, if any
    if len(sys.argv) == 3:
        print("\n>>> settings.reset")
        port.write(b">settings.reset\n")
        port.flush()
        drain(port, 4.0, [])
        port.close()
        print("\nDone. Look for an @settings_reset line above; the")
        print("gadget reboots itself with default settings.")
        return 0
    for command, wait in (("avatar", 4.0),
                          ("avatar.motion", 3.0),
                          ("avatar.motion=1", 5.0),
                          ("avatar.motion.preview=0", 6.0),
                          ("avatar.motion", 3.0)):
        print(f"\n>>> {command}")
        port.write((">" + command + "\n").encode())
        port.flush()
        drain(port, wait, [])
    port.close()
    print("\nDone. If Freddy started moving during the preview,")
    print("the player works and the problem is upstream of it.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
