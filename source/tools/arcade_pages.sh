#!/bin/sh
# RR Arcade's own pages as pictures: tools/arcade_pages.sh <folder>
# What they take as ARM code, counted as tools/arcade_cost.sh does: tools/arcade_pages.sh cost      (in the bench image)
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
if [ "${1:-}" = cost ]; then
    T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkfifo "$T/log"; Q=qemu-arm-static
    ${ARM_CC:-arm-linux-gnueabi-gcc} -std=gnu17 -O2 -marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -static -no-pie -o "$T/p" tools/arcade_pages.c src/ui/ui_font.c $(ls src/mods/arcade/arc_*.c | grep -v arc_keys) src/mods/arcade/pong*.c src/mods/arcade/taptap*.c src/mods/arcade/invaders*.c src/mods/arcade/kart*.c src/mods/arcade/fishing*.c src/mods/arcade/blocks*.c
    $Q "$T/p" "$T" save > /dev/null
    count() { wc -l < "$T/log" > "$T/n" & $Q -one-insn-per-tb -d nochain,exec -D "$T/log" "$T/p" "$T" "$1" "$2" > /dev/null; wait; tr -d ' ' < "$T/n"; }
    for f in "$T"/*.state; do a=$(count "$f" 1); b=$(count "$f" 3); echo "$(basename "$f" .state) $a $b" | awk '{ printf "%-14s %6.2f M instructions\n", $1, ($3 - $2) / 2e6 }'; done
    exit
fi
O=${1:?folder}; mkdir -p "$O"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
${CC:-cc} -std=gnu17 -O2 -g -Wall -Wextra -Werror ${SAN:+-fsanitize=address,undefined -fno-sanitize-recover=all} -o "$T/p" tools/arcade_pages.c src/ui/ui_font.c $(ls src/mods/arcade/arc_*.c | grep -v arc_keys) src/mods/arcade/pong*.c src/mods/arcade/taptap*.c src/mods/arcade/invaders*.c src/mods/arcade/kart*.c src/mods/arcade/fishing*.c src/mods/arcade/blocks*.c
"$T/p" "$O"
