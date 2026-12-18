#!/bin/sh
# mijia360-free: uninstall. Removes the boot hook from the flash and stops the services.
#   cd /mnt/media/mmcblk0/mijia360 && sh uninstall.sh
# The camera is back to stock at the next boot. The card can stay.
HOOK=/mnt/data/imi/imi_init/S99mijia360
[ -f "$HOOK" ] && "$HOOK" stop 2>/dev/null
rm -f "$HOOK" && echo "Hook removed from the flash." || echo "Nothing to remove."
for p in $(pidof httpd tlsd video sink camwatch dropbearmulti 2>/dev/null); do kill "$p" 2>/dev/null; done
echo "Services stopped. Restart the camera to have it back to stock."
