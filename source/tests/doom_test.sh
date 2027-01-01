#!/bin/sh
# DoomRR with its real program, for the player's processor, in a Linux container with the ARM tools: tests/doom_test.sh <game file> [folder for pictures]
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
wad=${1:?which game file, for example freedoom1.wad}; pics=${2:-}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; chmod 755 "$T"
X=${ARM_CC:-arm-linux-gnueabi-gcc}; A="-marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp"; D=src/mods/arcade
sh tools/doom_build.sh "$T/doom"
mkdir -p "$T/media/usb1/sda1/DOOM"; cp "$wad" "$T/media/usb1/sda1/DOOM/"
# shellcheck disable=SC2086
$X -std=gnu17 $A -O2 -Wall -Wextra -Werror -DDOOM_MEMINFO="\"$T/meminfo\"" -o "$T/t" tests/doom_test.c $D/doom.c $D/doom_port.c $D/arc_gfx.c $D/arc_shape.c $D/arc_sprite.c $D/arc_text.c src/ui/ui_font.c "$T/doom/doom_blob.o" -static
# as on the player, and unlike a container's own, this /dev/shm lets a program start
unshare -m sh -c 'mount -t tmpfs -o size=300m tmpfs /dev/shm && exec "$@"' sh "$T/t" "$T/media" "$T/media/usb1/sda1/DOOM/$(basename "$wad")" "$T/meminfo" $pics
