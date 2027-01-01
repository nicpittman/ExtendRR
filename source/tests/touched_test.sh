#!/bin/sh
# touched_test.sh -- make quick: a change is found, its tests are found, and in doubt there are more of them (tools/touched.py). Made-up files only.
# Copyright (C) 2026 Nic Pittman and contributors. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."; T=$(mktemp -d "${TMPDIR:-/tmp}/touched.XXXXXX"); trap 'rm -rf "$T"' EXIT; bad=0; n=0
check() { n=$((n + 1)); if [ "$2" = "$3" ]; then echo "PASS $1"; else echo "FAIL $1: \"$2\", expected \"$3\""; bad=$((bad + 1)); fi; }
changed() { python3 -I tools/touched.py changed "$@" | sed 1d | tr '\n' '|'; }
tests() { { echo 'compared with a test'; printf '%s\n' "$@"; } > "$T/changed"; python3 -I tools/touched.py tests "$T/changed" "$T/deps" | cut -d' ' -f1,2 | sort | tr '\n' '|'; }

mkdir -p "$T/was/source/src" "$T/was/source/build" "$T/was/work"; for f in a.c b.c "two words.h"; do echo "$f" > "$T/was/source/src/$f"; done; cp -R "$T/was" "$T/now"
check "Q1 nothing changed" "$(changed "$T/now" "$T/was")" ""
echo x >> "$T/now/source/src/a.c"; rm "$T/now/source/src/b.c"; echo new > "$T/now/source/src/two more words.c"; echo x > "$T/now/source/build/x.o"; echo x > "$T/now/work/x"
check "Q2 changed, gone and new, not what a build leaves" "$(changed "$T/now" "$T/was")" "* source/src/a.c|- source/src/b.c|+ source/src/two more words.c|"
touch -r "$T/was/source/src/two words.h" "$T/now/source/src/two words.h"; echo "TWO WORDS.H" | cut -c1-11 > "$T/now/source/src/two words.h"; touch -r "$T/was/source/src/two words.h" "$T/now/source/src/two words.h"
check "Q3 the same size and the same time, but other bytes" "$(changed "$T/now" "$T/was" | grep -c 'two words.h')" 1
rc=0; python3 -I tools/touched.py changed "$T/now" > "$T/out" || rc=$?; check "Q4 no Git and no folder: it says that it does not know" "$rc" 3
if command -v git > /dev/null; then
    g() { git -C "$T/was" -c user.name=test -c user.email=test@example.com "$@" > /dev/null 2>&1; }
    g init -b main; rc=0; python3 -I tools/touched.py changed "$T/was" > "$T/out" || rc=$?; check "Q5 a repository without a commit: the same" "$rc" 3
    printf 'build/\n/work/\n' > "$T/was/.gitignore"; g add -A; g commit -m one; echo x >> "$T/was/source/src/a.c"; rm "$T/was/source/src/b.c"; echo n > "$T/was/source/src/new one.c"
    check "Q6 with Git: changed, gone, and new without git add" "$(changed "$T/was")" "* source/src/a.c|- source/src/b.c|+ source/src/new one.c|"
    g checkout -b mine; g add -A; g commit -m two
    check "Q7 on a branch: all of the branch, also what is committed" "$(changed "$T/was")" "* source/src/a.c|- source/src/b.c|+ source/src/new one.c|"
else echo "NOT RUN Q5 to Q7: there is no git"; fi

cat > "$T/deps" <<'END'
module flac: src/a.c src/core/xrr.h tests/host_flac_test.c
module reader: ? src/b.c tests/host_reader_test.c
race flac: src/a.c src/core/xrr.h tests/host_flac_test.c
arcade pong: src/pong.c tests/arcade_test.sh
pre loader_sync: src/loader/ tests/loader_sync_test.sh tools/
END
check "Q8 its own test, and the one that reads the tree" "$(tests '* source/src/a.c')" "run flac|run reader|"
check "Q9 a game" "$(tests '* source/src/pong.c')" "run arcade_pong|run reader|"
check "Q10 a new file in a folder that a test names" "$(tests '+ source/src/loader/new.sh')" "run loader_sync|run reader|"
check "Q11 only the emulator runs it: said, and the reader runs" "$(tests '* source/src/menu.c')" "note src/menu.c:|run reader|"
check "Q12 a file that is gone: all" "$(tests '- source/src/a.c' | grep -c '^all ')" 1
check "Q13 a file nobody knows: all" "$(tests '* source/tests/data/x.bin' | grep -c '^all ')" 1
check "Q14 the script that runs them: all" "$(tests '* source/tools/test_host.sh' | grep -c '^all ')" 1
check "Q15 outside of source/: the map of the repository" "$(tests '* README.md')" "run repo_guide|"
: > "$T/deps"; check "Q16 the compiler said nothing: all" "$(tests '* source/src/a.c' | grep -c '^all ')" 1
[ "$bad" = 0 ] && echo "RESULT ALL_PASS ($n checks)" || { echo "RESULT FAIL ($n checks, $bad failures)"; exit 1; }
