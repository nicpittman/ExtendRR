#!/bin/sh
# The test of Deck 3 and 4 (tests/host_dcrun_test.c) takes ten minutes, for it waits as a player does. This runs its sections side by side: a quick look
# while working on src/mods/deckc. It is no replacement: `make check` runs the whole test, and again with the race checker.
#   sh tools/dcrun_parts.sh                 every section
#   sh tools/dcrun_parts.sh new_keys four   only these
#   JOBS=4 ...                              so many at once (default 5: they mostly wait)
# Copyright (C) 2026 Nic Pittman.
# License: GPL-3.0-or-later (see LICENSE).
set -eu
cd "$(dirname "$0")/.."
test_dir=$(mktemp -d "${TMPDIR:-/tmp}/rrmods-parts.XXXXXX"); trap 'rm -rf "$test_dir"' EXIT
mkdir -p "$test_dir/xz"; sh tools/xz_sync.sh prepare "$test_dir/xz" > "$test_dir/xz.txt" || { cat "$test_dir/xz.txt"; exit 1; }
weak=-Wl,--unresolved-symbols=ignore-in-object-files; mac=
if [ "$(uname -s)" = Darwin ]; then weak=-Wl,-undefined,dynamic_lookup; mac='-Wno-int-conversion -D_DARWIN_C_SOURCE'; fi
files=$(sed -n 's/^    dcrun) echo "\(.*\)" ;;$/\1/p' tools/test_host.sh | sed "s|\$test_dir|$test_dir|g")
[ -n "$files" ] || { echo "tools/test_host.sh has no line for dcrun"; exit 1; }
# shellcheck disable=SC2086
"${HOST_CC:-cc}" -g -O1 -w $mac -o "$test_dir/dcrun" tests/host_dcrun_test.c $files $weak -lm -lpthread
[ $# -gt 0 ] || set -- $(sed -n '/^static int only/,/^}/s/.*P\[\] = {\(.*\)};.*/\1/p' tests/host_dcrun_test.c | grep -o '"[a-z_]*"' | tr -d '"')
export test_dir
printf '%s\n' "$@" | xargs -P "${JOBS:-5}" -I{} sh -c 'DCRUN_ONLY={} "$test_dir/dcrun" > "$test_dir/{}.txt" 2>&1 || echo {} >> "$test_dir/red"'
for part in "$@"; do grep -E '^FAIL|^    ' "$test_dir/$part.txt" || true; grep '^RESULT' "$test_dir/$part.txt" || { tail -3 "$test_dir/$part.txt"; echo "$part: ended without a result"; echo "$part" >> "$test_dir/red"; }; done
for part in "$@"; do ! grep -q '^RESULT ONLY .*(0 checks' "$test_dir/$part.txt" || { echo "$part: there is no such section"; echo "$part" >> "$test_dir/red"; }; done
[ ! -e "$test_dir/red" ] || { echo "RED: $(sort -u "$test_dir/red" | tr '\n' ' ')"; exit 1; }
echo "RESULT ALL_PASS ($# sections)"
