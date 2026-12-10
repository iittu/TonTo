#!/usr/bin/env bash
# Build the Pickray overlay blob (.app), V7 layout. Run from this folder.
# The tutorial texts go in the asset blob (gen_assets.py); the code budget
# holds only the game and the tutorial steps.
set -euo pipefail

APP="pickray"
APP_NAME="PICKRAY"                  # name shown in the Apps menu
APP_VER="1.0"
APP_API_MIN=3                       # append_i32 / append_u32 (API level 3)
APP_VMA=${APP_VMA:-0x20000280}      # pinned overlay VMA (Core/py32f071xb.ld)
OUT="${APP_NAME// /}"               # PICKRAY.app
ASSET_MAX=3840                      # APP_ASSET_MAX (app_overlay.h)

CC=/opt/toolchain/bin/arm-none-eabi-gcc
OBJCOPY=/opt/toolchain/bin/arm-none-eabi-objcopy
command -v arm-none-eabi-gcc >/dev/null 2>&1 && { CC=arm-none-eabi-gcc; OBJCOPY=arm-none-eabi-objcopy; }
command -v "$CC" >/dev/null 2>&1 || { echo "❌ ARM compiler not found: $CC"; exit 1; }
command -v "$OBJCOPY" >/dev/null 2>&1 || { echo "❌ ARM objcopy not found: $OBJCOPY"; exit 1; }

CFLAGS="-mcpu=cortex-m0plus -mthumb -Os -std=gnu11 -ffreestanding -fno-builtin -fno-common \
  -fomit-frame-pointer -ffunction-sections -fdata-sections -Wall -Wextra"
LDFLAGS="-nostdlib -nostartfiles -T app.ld -Wl,--defsym,APP_VMA=${APP_VMA} \
  -Wl,--gc-sections -Wl,-Map=${APP}.map -Wl,--build-id=none -Wl,--no-warn-rwx-segments"

rm -f ./*.app ./*.elf "${APP}.bin" "${APP}.map" "${APP}_assets.bin"

step() { printf '\r  🔨 %-13s [%d/4] %-8s' "$APP_NAME" "$1" "$2"; }
trap 'printf "\r  ❌ %-13s build failed            \n" "$APP_NAME"' ERR

step 1 assets  ; python3 ./gen_assets.py "${APP}_assets.bin" pickray_text_ids.h >/dev/null
step 2 compile ; "$CC" $CFLAGS $LDFLAGS "${APP}_app.c" -lgcc -o "${APP}.elf"
step 3 objcopy ; "$OBJCOPY" -O binary "${APP}.elf" "${APP}.bin"
step 4 pack    ; python3 ../pack_app.py "${APP}.bin" "${OUT}.app" \
                   --name "$APP_NAME" --ver "$APP_VER" --api-min "$APP_API_MIN" \
                   --vma "${APP_VMA}" --assets "${APP}_assets.bin" >/dev/null
trap - ERR

ASSETS=$(wc -c < "${APP}_assets.bin")

# The linker's ASSERT counts code + data + BSS in the 4 KiB overlay; the .bin
# does not hold the BSS, so measure the ELF.
SIZE=arm-none-eabi-size
[ -x /opt/toolchain/bin/arm-none-eabi-size ] && SIZE=/opt/toolchain/bin/arm-none-eabi-size
read -r TEXT DATA BSS _ < <("$SIZE" "${APP}.elf" | tail -n 1)
TOTAL=$(( TEXT + DATA + BSS ))
# size puts the BSS in the data column; the RAM is the span of the BSS symbols.
NM=arm-none-eabi-nm
[ -x /opt/toolchain/bin/arm-none-eabi-nm ] && NM=/opt/toolchain/bin/arm-none-eabi-nm
read -r BSS_S BSS_E < <("$NM" "${APP}.elf" | awk '$3=="__app_bss_start"{s=$1} $3=="__app_bss_end"{e=$1} END{print s, e}')
RAM=$(( 0x${BSS_E:-0} - 0x${BSS_S:-0} ))
CODE=$(( TOTAL - RAM ))

if [ "$TOTAL" -gt 4096 ]; then
  printf '\r  🚨 %-13s OVERFLOWS 4 KiB: code+data %d B, RAM %d B, total %d B\n' \
         "$APP_NAME" "$CODE" "$RAM" "$TOTAL"; exit 1
fi
if [ "$ASSETS" -gt "$ASSET_MAX" ]; then
  printf '\r  🚨 %-13s ASSETS OVERFLOW (%d B > %d)     \n' "$APP_NAME" "$ASSETS" "$ASSET_MAX"; exit 1
fi
printf '\r  ✅ %-13s code %4d B, RAM %4d B, total %4d of 4096 B  assets %4d B  ->  %s.app\n' \
       "$APP_NAME" "$CODE" "$RAM" "$TOTAL" "$ASSETS" "$OUT"
