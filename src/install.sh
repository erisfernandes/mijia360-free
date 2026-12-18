#!/bin/sh
# mijia360-free: install. Run ONCE, from the telnet the hack opens:
#   cd /mnt/media/mmcblk0/mijia360 && sh install.sh
# Writes a hook to the flash (/mnt/data/imi/imi_init/S99mijia360) that starts this card's start.sh at every boot.
# Undo: sh uninstall.sh
HERE=$(cd "$(dirname "$0")" && pwd)
DEST=/mnt/data/imi/imi_init
HOOK=S99mijia360

[ -d "$DEST" ] || { echo "$DEST not found. The camera needs the hack (telnet) first."; exit 1; }
[ -f "$HERE/$HOOK" ] || { echo "$HERE/$HOOK not found next to this script."; exit 1; }

cp "$HERE/$HOOK" "$DEST/$HOOK" && chmod +x "$DEST/$HOOK" || { echo "Could not write to the flash."; exit 1; }
echo "Hook installed: $DEST/$HOOK"

echo "Starting the services now (no restart)..."
sh "$HERE/$HOOK" start
ip=$(ifconfig wlan0 2>/dev/null | sed -n 's/.*inet addr:\([0-9.]*\).*/\1/p')
echo "Done. Open https://${ip:-<camera-ip>}/ (accept the certificate once)  (video: rtsp://user:password@${ip:-<camera-ip>}/full)"
