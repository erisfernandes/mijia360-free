#!/bin/bash
# video (RTSP server on the camera's own libgm.so): dynamic, linked against the camera's libraries; output in /tmp/video
# /opt/m360root is the root file system of the stock firmware: unsquashfs -d /opt/m360root <squashfs at 0x2a0000 of the official image>
set -e
TC=/opt/xtool/armv5-eabi--uclibc--stable-2024.05-1/bin
SRC=$(cd "$(dirname "$0")/../../src" && pwd)
L=/opt/m360root/lib
C=$($TC/arm-linux-gcc -print-sysroot)/usr/lib
# -nostdlib: the toolchain's libc is newer than the camera's, so only its start files and libgcc go in
$TC/arm-linux-gcc -Os -Wall -nostdlib -no-pie -Wl,--hash-style=sysv -Wl,--dynamic-linker=/lib/ld-uClibc.so.0 -Wl,-rpath-link,$L -Wl,--allow-shlib-undefined \
  -o /tmp/video $C/crt1.o $C/crti.o $SRC/video.c -L$L -l:libgm.so -l:libpthread.so.0 -l:libc.so.0 -lgcc $C/crtn.o
$TC/arm-linux-strip /tmp/video
$TC/arm-linux-readelf -d /tmp/video | grep -q "NEEDED.*/" && { echo "library with a path of this computer"; exit 1; }
ls -l /tmp/video | awk '{print $5" bytes"}'
