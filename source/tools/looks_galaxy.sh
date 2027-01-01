#!/bin/sh
# Stills of GALAXY (looks_galaxy.c) with made-up songs: sh tools/looks_galaxy.sh <folder> [part of a name]. From source/.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
o=${1:?folder}; mkdir -p "$o"; bin=$(mktemp -d)
case $(uname) in Darwin) L=-Wl,-undefined,dynamic_lookup ;; *) L= ;; esac
cc -std=gnu17 -g -O2 -Wall -Wno-deprecated-declarations -Isrc $L -o "$bin/looks" tools/looks_galaxy.c src/mods/galaxy/gal_*.c src/mods/browse/best.c src/mods/browse/mixes.c src/mods/radio/radio_pick.c src/ui/ui.c src/ui/ui_font.c
"$bin/looks" "$o" $2; rm -r "$bin"
