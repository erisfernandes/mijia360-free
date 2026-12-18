#!/bin/bash
# sink (takes the place of miio_client for the stock video app while the cloud is off) static; output in /tmp/sink
set -e
TC=/opt/xtool/armv5-eabi--uclibc--stable-2024.05-1/bin
SRC=$(cd "$(dirname "$0")/../../src" && pwd)
$TC/arm-linux-gcc -Os -Wall -static -o /tmp/sink $SRC/sink.c && $TC/arm-linux-strip /tmp/sink
ls -l /tmp/sink | awk '{print $5" bytes"}'
