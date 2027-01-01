#!/bin/sh
# What the start animation takes: ARM instructions a picture, counted under qemu, and KB a picture on their way to the plane, for each part of
# the film. The first picture of a part is drawn whole here and is left out. On the player 1 M instructions of drawing are 1 to 1.5 ms, and
# 100 KB to the plane about 0.56 ms (fitted on its logs, good to a quarter): so this is no measurement of the player.
# Usage, in the bench's image: tools/splash_cost.sh <from> <next> [kind] [pictures a second, 30]      (800 x 480 pixels of 16 bits each). Some minutes.
# 25 December 2026, M instructions and KB a picture: page turn 0.55 and 106, explode 1.45 and 194, load 2.00 and 167, transform 2.78 and 262
# kind: 0 transform, 1 2 All mods on and off, 3 explode, 4 load, 5 page turn, 6 the small card
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
FROM=${1:?what the screen showed}; NEXT=${2:?what comes}; KIND=${3:-0}; FPS=${4:-30}
T=$(mktemp -d); mkfifo "$T/log"; here=$(cd "$(dirname "$0")/.." && pwd); M=$here/src/mods/splash
${ARM_CC:-arm-linux-gnueabi-gcc} -O2 -Wall -marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -static -o "$T/p" "$here/tools/splash_cost.c" \
    "$M/splash_draw.c" "$M/splash_rows.c" "$M/splash_take.c" "$M/splash_points.c" "$M/splash_marks.c" "$M/splash_wave.c" "$M/splash_page.c" "$M/splash_mark.c" "$M/splash_card.c" "$here/src/ui/ui.c" "$here/src/ui/ui_font.c"
count() { wc -l < "$T/log" > "$T/n" & qemu-arm-static -one-insn-per-tb -d nochain,exec -D "$T/log" "$T/p" "$FROM" "$NEXT" "$KIND" "$1" "$2" "$FPS" 2> "$T/e" || true; wait; echo "$(tr -d ' ' < "$T/n") $(tail -1 "$T/e")"; }
none=$(count 0 -1)
if [ "$KIND" = 6 ]; then echo "$none $(count 0 0)" | awk '{ printf "the small card, once: %.2f M instructions, %d KB\n", ($4 - $1) / 1e6, $6 }'; rm -rf "$T"; exit; fi
last=""; [ "$KIND" = 5 ] && last="3400 3690"      # it is the longest
for part in "0 460" "500 960" "1000 1460" "1500 1960" "2000 2460" "2500 2960" "3000 3380" "$last"; do
    [ "$part" ] || continue
    set -- $part; all=$(count "$1" "$2"); first=$(count "$1" "$(($1 + 1000 / FPS - 1))")
    echo "$1 $2 $all $first" | awk '{ n = $4 - $7; printf "%5d to %4d ms %6.2f M instructions, %4d KB a picture\n", $1, $2, ($3 - $6) / n / 1e6, ($4 * $5 - $7 * $8) / n }' | tee -a "$T/all"
done
awk -v f="$FPS" '{ s += $5; k += $8; n++; if ($5 > m) m = $5 } END { printf "a picture: %.2f M instructions (the dearest part %.2f M), %d KB: %.1f to %.1f ms, at %d a second %.0f to %.0f %% of a core\n", s / n, m, k / n, s / n + k / n * .0056, s / n * 1.5 + k / n * .0056, f, f / 10 * (s / n + k / n * .0056), f / 10 * (s / n * 1.5 + k / n * .0056) }' "$T/all"
rm -rf "$T"
