#!/bin/sh
# ARM instructions one picture of a scene takes, as tools/arcade_cost.sh counts them, for the scenes that tests/<game>_pics.c
# sets up by hand: tests/fishkart_cost.sh fishing|kart <scene> ...     (in the bench image). WHERE=1: what takes the most.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
G=${1:?game}; shift; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkfifo "$T/log"
# shellcheck disable=SC2046
${ARM_CC:-arm-linux-gnueabi-gcc} -std=gnu17 -O2 -marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -static -no-pie -DFI_WITH_PICTURE -o "$T/p" "tests/${G}_pics.c" src/ui/ui_font.c src/mods/arcade/arc_gfx.c src/mods/arcade/arc_shape.c src/mods/arcade/arc_sprite.c src/mods/arcade/arc_text.c src/mods/arcade/"$G"*.c -lm
Q=qemu-arm-static
count() { wc -l < "$T/log" > "$T/n" & $Q -one-insn-per-tb -d nochain,exec -D "$T/log" "$T/p" count "$1" "$2" > /dev/null; wait; tr -d ' ' < "$T/n"; }
for s in "$@"; do
    a=$(count "$s" 1); b=$(count "$s" 2)
    awk -v g="$G" -v s="$s" -v a="$a" -v b="$b" 'BEGIN { printf "%-8s %-14s %7.2f M instructions\n", g, s, (b - a) / 1e6 }'
    [ -z "${WHERE:-}" ] && continue
    awk '{ n[$NF]++ } END { for (k in n) if (n[k] > 40000) printf "    %8.2f M  %s\n", n[k] / 1e6, k }' < "$T/log" | sort -rn & $Q -one-insn-per-tb -d nochain,exec -D "$T/log" "$T/p" count "$s" 1 > /dev/null; wait
done
