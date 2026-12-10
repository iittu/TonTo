#!/usr/bin/env bash
# Copyright 2026 Georgi Dobrishinov. Licensed under the Apache License, Version 2.0 (see LICENSE).
# Builds KLink.app: arm-none-eabi-gcc (13.2 tested) and Python 3.
set -euo pipefail
cd "$(dirname "$0")"
APP_VMA=${APP_VMA:-0x20000280}
SDK=sdk
[ -f "$SDK/app_api.h" ] || SDK=..
PYTHON=${PYTHON:-python3}
CC=/opt/toolchain/bin/arm-none-eabi-gcc
OBJCOPY=/opt/toolchain/bin/arm-none-eabi-objcopy
command -v arm-none-eabi-gcc >/dev/null 2>&1 && { CC=arm-none-eabi-gcc; OBJCOPY=arm-none-eabi-objcopy; }

APP=klink
APP_NAME="KLink"
APP_VER="2.3"
APP_API_MIN=3
export APP_VER                           # gen_assets.py puts it in the status line

CFLAGS="-DAPP_K10 -mcpu=cortex-m0plus -mthumb -Oz -fno-jump-tables -fno-tree-loop-im -fno-tree-forwprop -fno-tree-sink \
  -fno-tree-dominator-opts -fno-ipa-pure-const -fno-ipa-modref -std=gnu11 -ffreestanding -fno-builtin -fno-common \
  -fomit-frame-pointer -ffunction-sections -fdata-sections -Wall -Wextra -I$SDK"
LDFLAGS="-nostdlib -nostartfiles -T app.ld -Wl,--defsym,APP_VMA=${APP_VMA} \
  -Wl,--gc-sections -Wl,-Map=${APP}.map -Wl,--build-id=none -Wl,--no-warn-rwx-segments"

rm -f ./*.app ./*.elf ./*.bin
# the screens: code blobs behind a helper library (blob_lib.c), in two parts (scr_a.c, scr_b.c), so that
# the stack holds the library and ONE part at a time. Each is linked at two addresses: the words that
# move with the base are its absolute addresses; the app adds the load address to each
rm -f scr_a.bin scr_b.bin blob_lib.bin
"$PYTHON" ./gen_assets.py "${APP}_assets.bin" "${APP}_assets.h"          # (without the blobs: its header for them)
BFLAGS="-mcpu=cortex-m0plus -mthumb -Os -fno-tree-forwprop -fno-tree-vrp -fno-tree-loop-im -fno-tree-coalesce-vars \
  -fno-move-loop-invariants -fno-ipa-cp -fno-code-hoisting -fno-tree-pre -fno-if-conversion -fno-tree-sink \
  -fno-expensive-optimizations -fno-tree-ch -fno-tree-ccp -fno-jump-tables -ffreestanding -fno-builtin -fno-common -ffunction-sections -fdata-sections -Wall -I$SDK"
NMB="${OBJCOPY%objcopy}nm"
"$CC" $BFLAGS -c blob_lib.c -o blob_lib.o
for b in scr_a scr_b; do
  "$CC" $BFLAGS -c $b.c -o $b.o
  for base in 0x0 0x1000; do
    "$CC" -nostdlib -nostartfiles -T blob_lib.ld -Wl,--gc-sections -Wl,--defsym,BASE=$base -Wl,--no-warn-rwx-segments \
      blob_lib.o $b.o -o ${b}_$base.elf
    "$OBJCOPY" -O binary ${b}_$base.elf ${b}_$base.bin
  done
  if "$NMB" ${b}_0x0.elf | grep -q -E "__aeabi|__gnu_thumb1"; then echo "$b calls libgcc" >&2; exit 1; fi
  LIBLEN=0x$("$NMB" ${b}_0x0.elf | awk '/ __lib_end$/ {print $1}')
  "$PYTHON" ./blob_split.py ${b}_0x0.bin ${b}_0x1000.bin $LIBLEN blob_lib.bin $b.bin >/dev/null
  rm -f ${b}_0x0.bin ${b}_0x1000.bin ${b}_*.elf $b.o
done
rm -f blob_lib.o
"$PYTHON" ./gen_assets.py "${APP}_assets.bin" "${APP}_assets.h"
"$CC" $CFLAGS $LDFLAGS "${APP}_app.c" -lgcc -o "${APP}.elf"
"$OBJCOPY" -O binary --pad-to=$((APP_VMA + 4096)) "${APP}.elf" "${APP}.bin"   # padded to 4 KiB (see KChat 1.4)
"$PYTHON" "$SDK/pack_app.py" "${APP}.bin" "${APP_NAME}.app" --name "$APP_NAME" --ver "$APP_VER" \
  --api-min "$APP_API_MIN" --vma "$APP_VMA" --assets "${APP}_assets.bin" >/dev/null
NM="${OBJCOPY%objcopy}nm"
END=$("$NM" "${APP}.elf" | awk '/ __app_end$/ {print $1}')
echo "${APP_NAME}.app ${APP_VER}: $(( 0x$END - APP_VMA )) of 4096 B used ($(( APP_VMA + 4096 - 0x$END )) free), $(wc -c < ${APP}_assets.bin) B of assets"
