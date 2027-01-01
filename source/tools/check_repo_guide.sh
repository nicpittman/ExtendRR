#!/bin/sh
# check_repo_guide.sh -- the root ARCHITECTURE.md is up to date: every module directory has its line, and every file, folder and function
# it names is there. No player, key or build needed. Runs with test_host.sh.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/../.."
guide=ARCHITECTURE.md
[ -f "$guide" ] || { echo "FAIL $guide is missing"; exit 1; }
list=$(mktemp); trap 'rm -f "$list"' EXIT
find . \( -name node_modules -o -name .git -o -path ./source/build \) -prune -o -print | sed 's|^\./||' > "$list"
bad=0; dirs=0; names=0
fail() { echo "FAIL $1"; bad=$((bad + 1)); }
for dir in source/src/mods/*/; do
    name=${dir#source/src/mods/}; name=${name%/}; dirs=$((dirs + 1))
    grep -Fq "\`$name/\`" "$guide" || fail "source/src/mods/$name is not in $guide"
done
# the words in backticks: paths, then functions
for word in $(grep -o '`[^`]*`' "$guide" | tr -d '`' | tr ' ,;' '\n\n\n' | sort -u); do
    case $word in
    *[!A-Za-z0-9_./-]*) continue ;;
    */) name=${word%/}; what=folder ;;
    *.c|*.h|*.sh|*.js|*.mjs|*.md|*.txt|*.json) name=$word; what=file ;;
    *) continue ;;
    esac
    case $name in ExtendRR_LOG|ExtendRR_PROFILES|join|rig|work) continue ;; esac      # on the stick; local folders, which the guide says are not release source
    names=$((names + 1))
    awk -v n="$name" '{ i = length($0) - length(n); if ($0 == n || (i > 0 && substr($0, i) == "/" n)) { found = 1; exit } } END { exit !found }' "$list" || fail "$guide names the $what $word: there is none"
done
for fn in $(grep -o '`[a-z_0-9]*()`' "$guide" | tr -d '`()' | sort -u); do
    names=$((names + 1))
    grep -rqw "$fn" source/src --include='*.[ch]' || fail "$guide names $fn(): there is none"
done
keys=0          # the map of the keys in HARDWARE.md has each number of the code
for id in $(sed -n 's/^#define RRP_KEY_[A-Z0-9_]* *0x\([0-9a-f]*\)u.*/\1/p' source/src/platform/input.h | sort -u); do
    keys=$((keys + 1)); grep -q "^| .0x$id. |" HARDWARE.md || fail "HARDWARE.md has no key 0x$id"
done
[ "$keys" -gt 50 ] || fail "only $keys keys found in input.h"
[ "$bad" -eq 0 ] || exit 1
echo "PASS repository guide: $dirs module directories, $names names, $keys keys"
