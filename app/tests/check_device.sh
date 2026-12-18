#!/bin/sh
# Copyright (c) 2026 Conte Audio Lab
# Compile the engine and the panel's units with the FM-1 build's constraints, in a freestanding environment without
# libc's headers, then check that every symbol they leave undefined is one of theirs or one of the three routines
# felucca-bsp's chip/libc.c gives (memset, memcpy, memcmp): no libm, no 64-bit division helpers, no doubles.
set -e
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
OUT=build/devcheck
mkdir -p "$OUT"
rm -f "$OUT"/*.o
if $CC -nostdlibinc -E -x c /dev/null >/dev/null 2>&1; then
    NOLIBC="-nostdlibinc"
else
    NOLIBC="-nostdinc -isystem $($CC -print-file-name=include)"
fi
FLAGS="-O2 -std=c99 -Wall -Wextra -Wdouble-promotion -Werror=implicit-function-declaration -Werror=double-promotion
       -ffreestanding $NOLIBC -fno-stack-protector -fno-builtin -Iengine -Iui"
for f in engine/mx_synth.c engine/mx_cem.c engine/mx_board.c engine/os.c engine/os_voice.c engine/os_tables.c \
         ui/beam.c ui/arp.c ui/seq.c ui/chord.c ui/gfx.c ui/panel.c ui/splash.c \
         ui/pages.c ui/patch.c ui/romload.c ui/perform.c ui/extras.c ui/presets.c ui/presets_data.c ui/link_clock.c; do
    $CC $FLAGS -c "$f" -o "$OUT/$(basename "$f" .c).o"
done
nm -g "$OUT"/*.o | awk '$2 ~ /^[TDBSCR]$/ { print $3 }' | sort -u > "$OUT/defined"
nm -u "$OUT"/*.o | awk 'NF == 1 || $1 == "U" { print $NF }' | grep -v ':$' | sort -u > "$OUT/undefined"
missing=$(comm -23 "$OUT/undefined" "$OUT/defined" | sed 's/^_//' | grep -v -x -E 'memset|memcpy|memcmp' || true)
if [ -n "$missing" ]; then
    echo "check_device: undefined on the FM-1:" $missing
    exit 1
fi
echo "check_device: the engine and the panel's units link against felucca-bsp's libc"
