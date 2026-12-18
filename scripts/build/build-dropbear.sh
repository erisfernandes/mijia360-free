#!/bin/bash
# dropbear (SSH server, MIT): static build for the camera, output in /tmp/dropbearmulti
set -e
V=2025.88; SUM=783f50ea27b17c16da89578fafdb6decfa44bb8f6590e5698a4e4d3672dc53d4
SRC=$(cd "$(dirname "$0")/../../src" && pwd)
export PATH=/opt/xtool/armv5-eabi--uclibc--stable-2024.05-1/bin:/usr/sbin:/usr/bin:/sbin:/bin
mkdir -p /opt/db && cd /opt/db
[ -f dropbear-$V.tar.bz2 ] || wget -q https://matt.ucc.asn.au/dropbear/releases/dropbear-$V.tar.bz2
echo "$SUM  dropbear-$V.tar.bz2" | sha256sum -c -
rm -rf dropbear-$V && bzip2 -dc dropbear-$V.tar.bz2 | tar x && cd dropbear-$V
cp "$SRC/dropbear/localoptions.h" .
# its raw clock_gettime syscall fills a 64-bit timespec with 32-bit fields; use the wrapped libc call instead
sed -i "s/defined(__linux__) && defined(SYS_clock_gettime)/0/" src/dbutil.c
# time32.c replaces the libc calls that use syscalls kernel 3.3 lacks (time64 and statx). Without stat, every key
# was refused and interactive logins dropped (17/12/2026)
W="-Wl,--wrap=select,--wrap=clock_gettime,--wrap=gettimeofday,--wrap=time,--wrap=nanosleep,--wrap=ttyname,--wrap=stat,--wrap=stat64"
./configure --host=arm-linux --enable-static --disable-zlib --disable-syslog --disable-lastlog --disable-utmp \
  --disable-utmpx --disable-wtmp --disable-wtmpx --disable-pututline --disable-pututxline CC=arm-linux-gcc LDFLAGS="$W" >/dev/null
arm-linux-gcc -Os -c -o time32.o "$SRC/dropbear/time32.c"
make -j8 PROGRAMS="dropbear dropbearkey" MULTI=1 LIBS="time32.o" >/tmp/db-make.log 2>&1 || { tail -20 /tmp/db-make.log; exit 1; }
arm-linux-strip -o /tmp/dropbearmulti dropbearmulti
ls -l /tmp/dropbearmulti | awk '{print $5" bytes"}'
