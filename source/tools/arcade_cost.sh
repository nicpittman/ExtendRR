#!/bin/sh
# ARM instructions one picture of a game of RR Arcade takes, counted under qemu as tools/visual_cost.sh does: a run
# of 3 pictures less a run of 1, halved. A stand-in for the time on the unit: qemu has no caches and no pipeline.
#   tools/arcade_cost.sh <game> <players> <level> '<script>'     (in the bench image)
# Every "shot" of the script is measured, with what was on the screen at that moment.
# WHERE=1: also the functions that take the most, of one picture.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
G=${1:?game}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkfifo "$T/log"
SRC="tools/arcade_preview.c src/ui/ui_font.c src/mods/arcade/arc_*.c"
if [ "$G" = kit ]; then SRC="$SRC tools/arcade_kit.c"; else SRC="$SRC src/mods/arcade/$G*.c $(ls src/mods/arcade/fishkart*.c 2>/dev/null || true)"; fi
# not position independent, so that what "save" wrote fits the next run
# shellcheck disable=SC2086
${ARM_CC:-arm-linux-gnueabi-gcc} -std=gnu17 -O2 -marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -static -no-pie -DGAME="arc_$G" -o "$T/p" $SRC
Q=qemu-arm-static
$Q "$T/p" "$T" "$2" "$3" "$4" save
count() { wc -l < "$T/log" > "$T/n" & $Q -one-insn-per-tb -d nochain,exec -D "$T/log" "$T/p" "$T" count "$1" "$2" > /dev/null; wait; tr -d ' ' < "$T/n"; }
for f in "$T"/*.state; do
    s=$(basename "$f" .state); a=$(count "$s" 1); b=$(count "$s" 3)
    awk -v g="$G" -v s="$s" -v p="$2" -v a="$a" -v b="$b" 'BEGIN { i = (b - a) / 2; printf "%-10s %d player(s) %-12s %7.2f M instructions   %5.1f ms at 2 cycles each and 1 GHz\n", g, p, s, i / 1e6, i * 2 / 1e6 }'
    [ -z "${WHERE:-}" ] && continue
    awk '{ n[$NF]++ } END { for (k in n) if (n[k] > 40000) printf "    %8.2f M  %s\n", n[k] / 1e6, k }' < "$T/log" | sort -rn & $Q -one-insn-per-tb -d nochain,exec -D "$T/log" "$T/p" "$T" count "$s" 1 > /dev/null; wait
done
