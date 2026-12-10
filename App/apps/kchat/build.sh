#!/usr/bin/env bash
# Copyright 2026 Georgi Dobrishinov. Licensed under the Apache License, Version 2.0 (see LICENSE).
# Builds KChat.app: arm-none-eabi-gcc (13.2 tested) and Python 3.
set -euo pipefail
cd "$(dirname "$0")"
APP_VMA=${APP_VMA:-0x20000280}
SDK=sdk
[ -f "$SDK/app_api.h" ] || SDK=..
PYTHON=${PYTHON:-python3}
CC=/opt/toolchain/bin/arm-none-eabi-gcc
OBJCOPY=/opt/toolchain/bin/arm-none-eabi-objcopy
command -v arm-none-eabi-gcc >/dev/null 2>&1 && { CC=arm-none-eabi-gcc; OBJCOPY=arm-none-eabi-objcopy; }

APP=kchat
APP_NAME="KChat"
APP_VER="3.4"
APP_API_MIN=3
export APP_VER                           # gen_assets.py puts it in the status line

CFLAGS="-DAPP_K10 -mcpu=cortex-m0plus -mthumb -Oz -fno-jump-tables -fno-tree-loop-im -fno-tree-forwprop -fno-tree-sink -fno-move-loop-invariants -fno-split-wide-types \
  -fno-tree-dominator-opts -fno-expensive-optimizations -fno-tree-tail-merge -fno-cse-follow-jumps -fno-thread-jumps \
  -fno-reorder-blocks -fno-ipa-cp -fno-ssa-phiopt -fno-tree-ter -std=gnu11 -ffreestanding -fno-builtin -fno-common \
  -fomit-frame-pointer -ffunction-sections -fdata-sections -Wall -Wextra -I$SDK"
LDFLAGS="-nostdlib -nostartfiles -T app.ld -Wl,--defsym,APP_VMA=${APP_VMA} \
  -Wl,--gc-sections -Wl,-Map=${APP}.map -Wl,--build-id=none -Wl,--no-warn-rwx-segments"

rm -f ./*.app ./*.elf ./*.bin
# 1. the assets without the blobs (texts, tables), for the blobs' offsets
rm -f chat_blob.bin view_blob.bin set_blob.bin blob_lib.bin
NMB="${OBJCOPY%objcopy}nm"
"$PYTHON" ./gen_assets.py "${APP}_assets.bin" "${APP}_assets.h"
# 2. the screens as code blobs behind a helper library, each linked at two addresses: the words
#    that move with the base are their absolute addresses; the app adds the load address
BFLAGS="-mcpu=cortex-m0plus -mthumb -Os -fno-tree-forwprop -fno-cse-follow-jumps -fno-expensive-optimizations \
  -fno-move-loop-invariants -fno-tree-vrp -fno-tree-loop-im -fno-tree-tail-merge \
  -fno-jump-tables -ffreestanding -fno-builtin -fno-common -ffunction-sections -fdata-sections -Wall -I$SDK"
"$CC" $BFLAGS -c blob_lib.c -o blob_lib.o
rm -f blob_lib.bin
for b in chat_blob view_blob set_blob; do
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
# 3. the assets with the blob
"$PYTHON" ./gen_assets.py "${APP}_assets.bin" "${APP}_assets.h"
"$CC" $CFLAGS $LDFLAGS "${APP}_app.c" -lgcc -o "${APP}.elf"
# the code padded with zeros to the full 4 KiB overlay: KChat 1.4 with 4008 bytes of code was
# refused on the radio ("REINSTALL APP") while the same code padded to 4096 started
"$OBJCOPY" -O binary --pad-to=$((APP_VMA + 4096)) "${APP}.elf" "${APP}.bin"
"$PYTHON" "$SDK/pack_app.py" "${APP}.bin" "${APP_NAME}.app" --name "$APP_NAME" --ver "$APP_VER" \
  --api-min "$APP_API_MIN" --vma "$APP_VMA" --assets "${APP}_assets.bin" >/dev/null
NM="${OBJCOPY%objcopy}nm"
END=$("$NM" "${APP}.elf" | awk '/ __app_end$/ {print $1}')
echo "${APP_NAME}.app ${APP_VER}: $(( 0x$END - APP_VMA )) of 4096 B used ($(( APP_VMA + 4096 - 0x$END )) free), $(wc -c < ${APP}_assets.bin) B of assets"
