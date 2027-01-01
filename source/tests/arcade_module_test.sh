#!/bin/sh
# RR Arcade inside CDJ View: tests/arcade_module_test.sh san|race [seconds]      (Linux, gcc)
#   san    the address and undefined-behaviour checkers       race   the race checker
# Needs src/mods/cdjview with xrr_cdjview_lend.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
grep -q xrr_cdjview_lend src/mods/cdjview/cdjview.h 2>/dev/null || { echo "NOT RUN: no CDJ View with xrr_cdjview_lend here"; exit 3; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
D=src/mods/arcade
case ${1:-san} in
san)  F="-fsanitize=address,undefined -fno-sanitize-recover=all" ;;
race) F="-fsanitize=thread --param tsan-distinguish-volatile=1 -DTSAN -DSLOW=6" ;;
esac
# shellcheck disable=SC2086
for f in $D/arcade.c $D/arcade_file.c src/mods/cdjview/cdjview.c; do two=; [ $f = $D/arcade.c ] && two="2 -DARC_LIST=&arc_pong,&arc_toy,&arc_toy_song"; gcc -std=gnu17 -g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Dusleep=t_usleep -Dfree=t_free${two%% *} -Dcalloc=t_calloc$two -include tests/arcade_module_test.h $F -c "$f" -o "$T/$(basename "$f" .c).o"; done
# shellcheck disable=SC2086
gcc -std=gnu17 -g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers $F -o "$T/t" tests/arcade_module_test.c "$T"/*.o src/ui/ui_font.c $(ls $D/arc_*.c) $D/pong.c $D/pong_draw.c src/mods/cdjview/cdjview_smooth.c -lpthread -lm
TSAN_OPTIONS=halt_on_error=0:exitcode=66 "$T/t" "${2:-20}"
