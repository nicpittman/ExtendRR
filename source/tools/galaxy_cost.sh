#!/bin/sh
# What GALAXY costs in instructions of the player's processor, counted under qemu: sh tools/galaxy_cost.sh <pchist.c> [part of a name]   (in the container
# extendrr-host, from source/). RUN <name> <runs> <mean> <dearest>. An instruction count, not a time: qemu has no caches.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
T=$(mktemp -d); gcc -O2 -w -o "$T/pch" "${1:?path of pchist.c}"
arm-linux-gnueabi-gcc -marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -O2 -static -no-pie -std=gnu17 -w -Isrc -Wl,--unresolved-symbols=ignore-all -o "$T/cost" tools/galaxy_cost.c src/mods/galaxy/gal_*.c \
    src/mods/browse/best.c src/mods/browse/mixes.c src/mods/radio/radio_pick.c src/ui/ui.c src/ui/ui_font.c
mkfifo "$T/log"; "$T/pch" @"$T/names" "$T/cost" < "$T/log" & qemu-arm-static -one-insn-per-tb -d nochain,exec -D "$T/log" "$T/cost" "$T/names" $2; wait; rm -rf "$T"
