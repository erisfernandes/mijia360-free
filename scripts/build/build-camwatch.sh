#!/bin/bash
# camwatch (recording and motion): static build for the camera, output in /tmp/camwatch
set -e
TC=/opt/xtool/armv5-eabi--uclibc--stable-2024.05-1/bin
SRC=$(cd "$(dirname "$0")/../../src" && pwd)
$TC/arm-linux-gcc -Os -static -Wall -o /tmp/camwatch $SRC/camwatch.c && $TC/arm-linux-strip /tmp/camwatch
ls -l /tmp/camwatch | awk '{print $5" bytes"}'
