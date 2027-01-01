#!/bin/sh
# RR Arcade but for FISHRR and RACERR (tests/fishkart_test.sh): tests/arcade_test.sh host|san|arm [part] [arguments of the part]
#   host   here, plain C          san   with the address and undefined-behaviour checkers (Linux)
#   arm    for the player's processor under qemu
# parts: keys, shell, pong ...: tests/arcade_<part>_test.c. Without a part: all, each with its own number of rounds
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
how=${1:-host}; part=${2:-}; [ $# -gt 1 ] && shift 2 || shift $#
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
D=src/mods/arcade; KIT="$D/arc_gfx.c $D/arc_shape.c $D/arc_sprite.c $D/arc_text.c src/ui/ui_font.c"
W="-std=gnu17 -Wall -Wextra -Werror"
A="-marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp"; X=${ARM_CC:-arm-linux-gnueabi-gcc}; Q="qemu-arm-static -L ${ARM_SYSROOT:-/usr/arm-linux-gnueabi}"
rc=0
for t in ${part:-$(ls tests/arcade_*_test.c | sed 's,tests/arcade_,,;s,_test.c,,')}; do
    case $t in
    module) continue ;;                   # tests/arcade_module_test.sh
    keys)  src="$D/arc_keys.c" ;;
    gfx)   src="$KIT" ;;
    shell) src="$D/arc_shell.c $D/arc_shell_draw.c $D/arc_home.c $D/arc_score.c $D/arc_music.c $D/pong.c $D/pong_draw.c $KIT" ;;
    doom)  src="$D/doom.c $D/arc_shell.c $D/arc_shell_draw.c $D/arc_home.c $D/arc_score.c $D/arc_music.c $KIT" ;;      # not doom_port.c, which starts the program: tests/doom_test.sh
    session|song) src="$(ls $D/*.c | grep -Ev '(arcade|arcade_live|arcade_file|arc_keys|doom_port)[.]c$') src/ui/ui_font.c" ;;      # all real games in the real shell
    offset) src="$(ls $D/*.c | grep -Ev '(arcade|arcade_live|arcade_file|arc_keys|doom_port|taptap_draw)[.]c$') src/ui/ui_font.c" ;;      # it takes that one in itself
    *)     src="$(ls $D/"$t"*.c) $D/arc_music.c $KIT" ;;
    esac
    # shellcheck disable=SC2086
    case $how in
    host) ${CC:-cc} $W -O2 -o "$T/$t" "tests/arcade_${t}_test.c" $src; "$T/$t" "$@" || rc=1 ;;
    san)  ${CC:-cc} $W -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -o "$T/$t" "tests/arcade_${t}_test.c" $src; "$T/$t" "$@" || rc=1 ;;
    arm)  $X $W $A -O2 -o "$T/$t" "tests/arcade_${t}_test.c" $src -lm; $Q "$T/$t" "$@" > "$T/$t.txt" || rc=1; grep -E "PASS|FAIL|BAD|%|checks" "$T/$t.txt"
        [ "$t" = gfx ] || continue
        $X $W $A -O2 -DARC_PLAIN -o "$T/plain" "tests/arcade_${t}_test.c" $src -lm; $Q "$T/plain" "$@" > "$T/plain.txt" || rc=1
        cmp "$T/$t.txt" "$T/plain.txt" && echo "PASS G2 NEON and plain C draw the same" || { echo "FAIL G2 NEON and plain C differ"; rc=1; }
        for s in $D/arc_[!k]*.c $D/pong*.c $D/invaders*.c $D/blocks*.c $D/doom.c; do $X $W $A -O2 -fPIC -fvisibility=hidden -fno-stack-protector -c "$s" -o "$T/$(basename "$s" .c).o"; done
        ${X%gcc}size "$T"/*.o | awk '{ t += $1; b += $2 + $3; print "  " $1, $2 + $3, $6 } END { print "  " t, b, "all" }' | sed "s,$T/,,"
        sh tools/no_thumb.sh "${X%gcc}nm" "$T"/*.o && echo "PASS G4 no Thumb function" || rc=1
        miss=$(${X%gcc}nm -u "$T"/*.o | awk '$1 == "U" { print $2 }' | sort -u | grep -v "^__aeabi_\|^_GLOBAL_OFFSET_TABLE_\$\|^memcpy\$\|^memcmp\$\|^memmove\$\|^memset\$\|^strlen\$\|^arc_\|^po_\|^pong_\|^iv_\|^bk_\|^blocks_\|^UI_[SML]\$" | tr '\n' ' ') || true
        [ -z "$miss" ] && echo "PASS G3 the kit, the pages and the games call nothing but memcpy, memcmp, memmove, memset and strlen" || { echo "FAIL G3 calls $miss"; rc=1; } ;;
    *) echo "usage: arcade_test.sh host|san|arm [part]" >&2; exit 2 ;;
    esac
done
exit $rc
