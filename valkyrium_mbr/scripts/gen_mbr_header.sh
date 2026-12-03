#!/bin/bash
set -e
DISK_IMG="$1"
STAGE2_BIN="$2"
OUT_HEADER="$3"

BOOT_BIN="$(dirname "$STAGE2_BIN")/boot.bin"
S2_SIZE=$(wc -c < "$STAGE2_BIN")
S2_ALIGNED=$(( ((S2_SIZE + 511) / 512) * 512 ))

mkdir -p "$(dirname "$OUT_HEADER")"

{
    echo "#pragma once"
    echo "#include <stdint.h>"
    echo ""
    echo "// Stage 1: Exact 512-byte MBR (Sector 0)"
    echo "constexpr uint32_t STAGE1_MBR_SIZE = 512;"
    echo "alignas(16) static const uint8_t STAGE1_MBR[512] = {"
    head -c 512 "$BOOT_BIN" | hexdump -v -e '16/1 "0x%02X, " "\n"' | sed 's/^/    /'
    echo "};"
    echo ""
    echo "// Stage 2: Kernel + Graphics Binary (Sector 1+, 512-byte aligned)"
    echo "constexpr uint32_t STAGE2_BIN_SIZE = $S2_ALIGNED;"
    echo "alignas(16) static const uint8_t STAGE2_BIN[$S2_ALIGNED] = {"
    dd if="$STAGE2_BIN" bs=512 conv=sync status=none | hexdump -v -e '16/1 "0x%02X, " "\n"' | sed 's/^/    /'
    echo "};"
} > "$OUT_HEADER"

if [ -d "/mnt/c/Users/acer/Desktop" ]; then
    cp "$OUT_HEADER" /mnt/c/Users/acer/Desktop/mbr.h
    echo "Copied separate-array mbr.h (512B Stage 1 + ${S2_ALIGNED}B Stage 2) to Windows Desktop!"
else
    echo "Exported $OUT_HEADER (512B Stage 1 + ${S2_ALIGNED}B Stage 2)"
fi
