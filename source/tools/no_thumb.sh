#!/bin/sh
# No Thumb function in these files: tools/no_thumb.sh <nm of the ARM tools> <library or objects, not stripped>...
# ExtendRR is ARM code from end to end, like the player's own files; nobody has shown on a unit that switching works.
# The assembler marks where Thumb code begins with $t (ARM: $a), so one look at the marks is enough.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
NM=${1:?nm}; shift; bad=0
for f in "$@"; do
    m=$("$NM" -a --special-syms "$f" | awk '$NF ~ /^\$a/ { a++ } $NF ~ /^\$t/ { t++ } END { print a + 0, t + 0 }')
    case $m in
    "0 0") [ "$#" -gt 1 ] || { echo "NO MARKS in $f: stripped, so nothing can be said"; bad=1; } ;;      # among objects: a file of tables only
    *" 0") ;;
    *) echo "THUMB CODE in $f: ${m#* } places"; bad=1 ;;
    esac
done
exit $bad
