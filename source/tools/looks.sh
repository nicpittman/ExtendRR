#!/bin/sh
# Stills for a choice (looks_double.c, looks_radio.c, looks_cues.c, looks_tempo.c), drawn with the player's own painters: sh tools/looks.sh double|radio|cues|tempo <folder>. From source/.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
w=${1:?double, radio, cues or tempo}; o=${2:?folder}; mkdir -p "$o"; bin=$(mktemp -d)
case $(uname) in Darwin) L=-Wl,-undefined,dynamic_lookup ;; *) L= ;; esac
cc -O2 -w -Isrc -Ithird_party/xz/upstream $L -o "$bin/looks" "tools/looks_$w.c" $([ $w = radio ] && echo tools/looks_window.c tools/looks_line.c) src/platform/stocktext.c src/mods/deckc/dc_face.c src/mods/deckc/dc_three.c \
  $(ls src/mods/cdjview/cdjview_*.c | grep -v 'info\|which\|quick\|top\|hide') src/mods/decks/deck_words.c src/ui/ui.c src/ui/ui_font.c third_party/xz/upstream/ui/layered_wave.c -lm
"$bin/looks" "$o"; rm -r "$bin"
