#!/bin/sh
# look_test.sh -- the Original look draws the first release's pixels (see look_test.c).
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
#
#   sh tests/look_test.sh <XZ headers> [source folder]     prints a line per group; CC, CFLAGS and RUN
#                                                          (an emulator) come from the environment
# Compare with tests/look_original.txt. That file was written by this script from the source of the
# first release (v1.1.0, commit 88678d5), its browser lines and the splash again for v1.2.0 (see look_test.c); write
# it again only if a change of that drawing is wanted.
set -e
here=$(cd "$(dirname "$0")" && pwd)
xz=$(cd "$1" && pwd)
src=$(cd "${2:-$here/..}" && pwd)/src
w=$(mktemp -d "${TMPDIR:-/tmp}/look.XXXXXX")
trap 'rm -rf "$w"' EXIT
printf '#include "%s/core/xrr.h"\n#undef XRR_VERSION\n#undef XRR_BUILD\n#define XRR_VERSION "9.9.9"\n#define XRR_BUILD "d99"\n' "$src" > "$w/version.h"
menu=; browser=                                  # the files that draw, once there were two looks
if [ -f "$src/ask/look.h" ] || [ -f "$src/mods/menu/look.h" ]; then
    menu="$here/look_none.c $src/mods/menu/settings.c $src/mods/menu/buttons.c $src/mods/menu/keyrule.c $src/mods/menu/filled.c $src/mods/menu/live.c $src/mods/menu/playerset.c $src/mods/menu/savelog.c $src/mods/menu/look_original.c $src/mods/menu/look_professional.c $src/mods/browse/browser_original.c $src/mods/browse/browser_professional.c $src/ui/ui.c $src/ui/ui_font.c"
    for f in $(ls "$src"/mods/*/*_live.c 2>/dev/null); do if grep -q '^const live_row xrr_live_' "$f"; then menu="$menu $f"; fi; done      # what the features say in the menu: a tree from before has it in live.c
    menu=$(echo "$menu" | tr ' ' '\n' | grep -v '/clip_live.c$' | tr '\n' ' ')      # no films here
    browser="$src/mods/browse/browser_original.c"
    [ -f "$src/mods/browse/mixes.c" ] && browser="$browser $src/mods/browse/browser_mixes.c $src/mods/browse/mixes.c"
    [ -f "$src/mods/browse/best.c" ] && browser="$browser $src/mods/browse/best.c $src/mods/radio/radio_pick.c $src/mods/radio/radio_lib.c"
    if [ -f "$src/mods/browse/songinfo.c" ]; then menu="$menu $src/mods/browse/songinfo.c"; browser="$browser $src/mods/browse/browser_history.c $src/mods/browse/browser_info.c $(ls $src/mods/browse/browser_sort.c $src/mods/browse/browser_counts.c 2> /dev/null) $src/mods/browse/upnext.c $src/mods/browse/songinfo.c $here/cover_none.c $src/ui/ui.c $src/ui/ui_font.c"; fi
    if [ -f "$src/mods/browse/browser_panel.c" ]; then for f in letters places find browser_find browser_here browser_chips browser_home $([ -f "$src/mods/browse/browser_sky.c" ] && echo browser_sky) $([ -f "$src/mods/browse/kept.c" ] && echo kept) favs mine mine_page browser_more browser_keys browser_panel $([ -f "$src/mods/browse/browser_peek.c" ] && echo browser_peek) taglist taglist_text taglist_page; do browser="$browser $src/mods/browse/$f.c"; done; browser="$browser $here/songlist_none.c"; menu="$menu $src/mods/browse/browser_panel.c $(ls $src/ui/ui_write.c 2> /dev/null) $src/mods/browse/letters.c $src/mods/browse/find.c"; fi
    # names of parts that nothing here calls stay open; a call would end the test at once
    case $(uname -s) in Darwin) CFLAGS="${CFLAGS:--O1} -Wl,-undefined,dynamic_lookup" ;; *) CFLAGS="${CFLAGS:--O1} -Wl,--unresolved-symbols=ignore-all" ;; esac
fi
for part in MENU BROWSER; do
    more=$menu; [ $part = MENU ] || more=$browser
    # shellcheck disable=SC2086
    ${CC:-cc} ${CFLAGS:--O1} -w -DPART_$part -DBRW_NO_MIXES -DLOOK_VERSION_H="\"$w/version.h\"" -include "$w/version.h" -I"$src" -I"$xz" \
        -o "$w/$part" "$here/look_test.c" $more -lpthread
    ${RUN:-} "$w/$part"
done
