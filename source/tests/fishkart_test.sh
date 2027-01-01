#!/bin/sh
# FISHRR and RACERR, their rules: tests/fishkart_test.sh host|san|arm [fishing|kart|draw] [part ...]
#   host   here, plain C          san   with the address and undefined-behaviour checkers (Linux)
#   arm    for the player's processor under qemu, with its sizes and imports; the whole numbers must give the same games
# draw: not the rules but the pictures of both, by random hands.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
how=${1:-host}; what=${2:-"fishing kart"}; [ $# -gt 2 ] && shift 2 || shift $#
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
W="-std=gnu17 -Wall -Wextra -Werror"; A="-marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -fPIC -fvisibility=hidden -fno-stack-protector"
X=${ARM_CC:-arm-linux-gnueabi-gcc}; Q="qemu-arm-static -L ${ARM_SYSROOT:-/usr/arm-linux-gnueabi}"
for g in $what; do
    if [ "$g" = draw ]; then
        src="src/ui/ui_font.c $(ls src/mods/arcade/fishing*.c src/mods/arcade/kart*.c src/mods/arcade/arc_gfx.c src/mods/arcade/arc_shape.c src/mods/arcade/arc_sprite.c src/mods/arcade/arc_text.c)"; t=fishkart_draw
    else src=$(ls src/mods/arcade/"$g"*.c | grep -v '_draw\|_look\|_car'); t=$g; fi
    # shellcheck disable=SC2086
    case $how in
    host) ${CC:-cc} $W -O2 -o "$T/$g" "tests/${t}_test.c" $src -lm; "$T/$g" "$@" ;;
    san)  ${CC:-cc} $W -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -o "$T/$g" "tests/${t}_test.c" $src -lm; "$T/$g" "$@" ;;
    arm)
        $X $W $A -O2 -o "$T/$g" "tests/${t}_test.c" $src -lm
        rm -f "$T"/*.o; for s in $src; do $X $W $A -O2 -c "$s" -o "$T/$(basename "$s" .c).o"; done
        ${X%gcc}size "$T"/*.o | sed "s,$T/,,"
        miss=$(${X%gcc}nm -u "$T"/*.o | awk '$1 == "U" { print $2 }' | sort -u | grep -v "^__aeabi_\|^_GLOBAL_OFFSET_TABLE_\$\|^memcpy\$\|^memset\$\|^fi_\|^ka_\|^arc_\|^ui_\|^UI_\|^ARC_\|_draw\$\|_summary\$\|_cover\$" | tr '\n' ' ') || true
        [ -z "$miss" ] && echo "PASS $g calls nothing outside itself but memcpy and memset" || { echo "FAIL $g calls $miss"; exit 1; }
        $Q "$T/$g" "$@" ;;
    *) echo "usage: fishkart_test.sh host|san|arm [fishing|kart] [part ...]" >&2; exit 2 ;;
    esac
done
