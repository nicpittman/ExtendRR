#!/bin/sh
# demo_test.sh -- the whole demo, drawn on a computer (see demo_test.c).
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
#
#   sh tests/demo_test.sh <XZ headers>      CC and CFLAGS come from the environment, e.g. CFLAGS="-g -O1 -fsanitize=address,undefined"
set -e
cd "$(dirname "$0")/.."
xz=$1; w=$(mktemp -d "${TMPDIR:-/tmp}/demo.XXXXXX"); trap 'rm -rf "$w"' EXIT
case $(uname) in Darwin) weak="-Wl,-undefined,dynamic_lookup" ;; *) weak="-Wl,--unresolved-symbols=ignore-in-object-files" ;; esac      # weak names nobody has
m=src/mods
# shellcheck disable=SC2086
${CC:-cc} -std=gnu11 ${CFLAGS:--O1} -w -Isrc -I"$xz" $weak -o "$w/demo_test" tests/demo_test.c src/platform/stocktext.c $m/demo/demo_*.c src/ui/*.c \
    $m/arcade/arc_*.c $m/arcade/pong*.c $m/arcade/taptap*.c $m/arcade/invaders*.c $m/arcade/kart*.c $m/arcade/fishing*.c $m/arcade/blocks*.c \
    $m/visual/visual_*.c $(ls $m/cdjview/cdjview_*.c | grep -v "_quick\|_info\|_top") $(ls $m/beatx/fx_*.c | grep -v 'fx_play\|fx_loop\|fx_full\|fx_sign\|fx_pads') $m/menu/settings.c $m/menu/full_draw.c $m/practice/bm_grid.c $m/phrases/keysec.c "$xz"/ui/layered_wave.c -lm
if [ -n "${GUARD:-}" ]; then MALLOC_FILL_SPACE=1 DYLD_INSERT_LIBRARIES=$GUARD "$w/demo_test"; else "$w/demo_test"; fi      # GUARD: Guard Malloc, where the address checker does not run
