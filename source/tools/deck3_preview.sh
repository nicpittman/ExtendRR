#!/bin/sh
# The screens of deck 3 as pictures: sh tools/deck3_preview.sh <folder> [stock.ppm]. From source/. More in deck3_preview.c
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
o=${1:?folder}; mkdir -p "$o"
# what the other mods answer here: nothing is on
for f in xrr_automix_mark xrr_cfg xrr_deckc_sign xrr_fxpage_decks xrr_groove_docks xrr_samples_docks xrr_samples_pads xrr_stems_docks xrr_cfg_on xrr_keys_index xrr_keys_text xrr_keep_sign xrr_log; do echo "int $f() { return 0; }"; done > "$o/none.c"
cc -O2 -w -Isrc -Ithird_party/xz/upstream ${DECK3_PREVIEW_CFLAGS:-} -o "$o/preview" tools/deck3_preview.c "$o/none.c" src/mods/deckc/dc_board.c src/mods/deckc/dc_core.c src/mods/deckc/dc_pads.c src/platform/stocktext.c src/mods/deckc/dc_face.c src/mods/deckc/dc_knob.c src/mods/deckc/dc_three.c src/mods/deckc/dc_mixer.c src/mods/deckc/dc_strip.c src/mods/deckc/dc_stock.c \
  src/mods/deckc/dc_unit.c src/mods/deckc/dc_teach_page.c $(ls src/mods/cdjview/cdjview_*.c | grep -v 'info\|which\|quick') src/mods/decks/deck_words.c src/ui/ui.c src/ui/ui_font.c third_party/xz/upstream/ui/layered_wave.c -lm
"$o/preview" "$@"
