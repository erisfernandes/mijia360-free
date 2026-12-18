#!/bin/bash
set -e
GCC=/opt/xtool/armv5-eabi--uclibc--stable-2024.05-1/bin/arm-linux-gcc
SRC=$(cd "$(dirname "$0")/../../src" && pwd)/motor.c
OUT=/tmp/motor
echo "=== versao do compilador ==="
"$GCC" --version | head -1
echo "=== compila estatico ==="
"$GCC" -Os -static -o "$OUT" "$SRC" && echo COMPILOU
file "$OUT"
echo "=== roda sob qemu (erro esperado: /dev/motor, NAO de arquitetura) ==="
qemu-arm "$OUT" 2>&1 | head -2 || true
echo "=== tamanho ==="
ls -l "$OUT" | awk '{print $5" bytes"}'
