#!/bin/sh
# ARM instructions a picture of each visualiser scene takes, counted under qemu as tools/cfx_cpu.sh does
# (one instruction per translation block, no chaining): a run of 3 pictures less a run of 1, halved.
# A stand-in for the time on the unit, not a measurement of it: qemu has no caches and no pipeline.
# Usage: tools/visual_cost.sh <visual_cost for ARM> <folder from "visual_cost save"> <scene ...>   (those that were saved)
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
BIN=${1:?path to the ARM visual_cost binary}; DIR=${2:?folder from visual_cost save}; shift 2
Q="qemu-arm-static -L ${ARM_SYSROOT:-/usr/arm-linux-gnueabi}"
T=$(mktemp -d); mkfifo "$T/log"
count() {   # what scene pictures
    wc -l < "$T/log" > "$T/n" & $Q -one-insn-per-tb -d nochain,exec -D "$T/log" "$BIN" "$1" "$DIR" "$2" "$3" > /dev/null || true
    wait; tr -d ' ' < "$T/n"
}
row() {     # name what scene
    a=$(count "$2" "$3" 1); b=$(count "$2" "$3" 3); ms=$($Q "$BIN" "$([ "$2" = run ] && echo time || echo "$2")" "$DIR" "$3" 20)
    awk -v n="$1" -v a="$a" -v b="$b" -v q="$ms" 'BEGIN { i = (b - a) / 2; printf "%-22s %8.2f M instructions   %6.1f ms at 2 cycles each and 1 GHz   (qemu here: %s ms)\n", n, i / 1e6, i * 2 / 1e6, q }'
}
row "3-band, 1072 columns" columns 0
for s in "$@"; do row "$($Q "$BIN" name "$s")" run "$s"; done      # scene 1 has to be there: `load` and `columns` start from it
row "a new track, once" load 0
rm -rf "$T"
