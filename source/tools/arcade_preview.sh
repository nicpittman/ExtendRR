#!/bin/sh
# Pictures of one game of RR Arcade on this computer. From source/:
#   tools/arcade_preview.sh <game> <folder> <players> <level 0..2> '<script or its file>'
#   tools/arcade_preview.sh pong /tmp/p 2 1 '0 1 PLAY tap; 0 1 JOG 200; 1500 shot serve; 3000 film rally 6 100'
# game: the name of its file, e.g. fishing for src/mods/arcade/fishing*.c with arc_fishing in it; kit: every shape of the
# drawing kit. The script's words are at the head of tools/arcade_preview.c. SAN=1: with the address and UB checkers.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
G=${1:?game}; O=${2:?folder}; mkdir -p "$O"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
SRC="tools/arcade_preview.c src/ui/ui_font.c src/mods/arcade/arc_*.c"
if [ "$G" = kit ]; then SRC="$SRC tools/arcade_kit.c"; else SRC="$SRC src/mods/arcade/$G*.c $(ls src/mods/arcade/fishkart*.c 2>/dev/null || true)"; fi
# shellcheck disable=SC2086
${CC:-cc} -std=gnu17 -O2 -g -Wall -Wextra -Werror ${SAN:+-fsanitize=address,undefined -fno-sanitize-recover=all} -DGAME="arc_$G" -o "$T/p" $SRC
"$T/p" "$O" "${3:-1}" "${4:-1}" "${5:-1000 shot start}"
