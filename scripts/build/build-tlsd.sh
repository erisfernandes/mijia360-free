#!/bin/bash
# tlsd (HTTPS on 443 in front of the page, and port 80 sending to it): static, with mbedTLS 3.6.2 (Apache-2.0)
# source in /opt/mbedtls-src (official release from github.com/Mbed-TLS/mbedtls); output in /tmp/tlsd
set -e
TC=/opt/xtool/armv5-eabi--uclibc--stable-2024.05-1/bin
M=/opt/mbedtls-src/mbedtls-3.6.2
SRC=$(cd "$(dirname "$0")/../../src" && pwd)
[ -f $M/library/libmbedtls.a ] || make -C $M/library -j4 CC=$TC/arm-linux-gcc AR=$TC/arm-linux-ar CFLAGS="-Os" static >/dev/null
$TC/arm-linux-gcc -Os -static -Wall -I$M/include -o /tmp/tlsd $SRC/tlsd.c -L$M/library -lmbedtls -lmbedx509 -lmbedcrypto
$TC/arm-linux-strip /tmp/tlsd
ls -l /tmp/tlsd | awk '{print $5" bytes"}'
