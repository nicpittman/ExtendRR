#!/bin/sh
# test.sh -- the three ways to test ExtendRR. From the root of the repository: make quick, make check, make player. CONTRIBUTING.md says when to use which.
#
#   sh source/tools/test.sh quick [BASE]     only what a change touches. BASE: a folder with the tree from before, or a commit; without it Git says
#   sh source/tools/test.sh check [--again]  all tests that need no Docker. A player-code test whose program is byte for byte one that passed is not run again
#   sh source/tools/test.sh player           the full run before a stick, over a frozen copy: every test, no memory of earlier results. Needs Docker.
#                                            DOCKER_TEST_RESUME=<folder> goes on after a run that failed (tools/docker_test.sh). Not for a release
#
# --again: no test is left out because it passed before. HOST_JOBS and STUDIO_TEST_JOBS set how many run side by side.
# quick and check only test. They make no package, and what they say is not enough for one.
# Copyright (C) 2026 Nic Pittman and contributors. GPL-3.0-or-later.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd); src=$root/source
how=${1:-}; [ $# -eq 0 ] || shift
base=${BASE:-}; [ -z "${AGAIN:-}" ] || [ "$AGAIN" = 0 ] || HOST_AGAIN=1
for w in "$@"; do case $w in --again) HOST_AGAIN=1 ;; -*) how= ;; *) base=$w ;; esac; done
case $base in ''|/*) ;; *) [ ! -d "$base" ] || base=$(cd "$base" && pwd) ;; esac
export HOST_AGAIN="${HOST_AGAIN:-}"
unset RR_KEY RR_UPD HOST_TESTS HOST_ONLY HOST_DEPS HOST_REMEMBER      # none of these commands packs, and none is steered by what is left in the shell
work=$(mktemp -d "${TMPDIR:-/tmp}/extendrr-test.XXXXXX"); studio_pid=
trap '[ -z "$studio_pid" ] || kill "$studio_pid" 2> /dev/null; rm -rf "$work"' EXIT; trap 'exit 130' INT TERM HUP
start=$(date +%s); bad=
took() { s=$(($(date +%s) - start)); echo "$((s / 60)) min $((s % 60)) s"; }
part() { echo; echo "== $*"; }                    # a heading
node_ok() { command -v node > /dev/null 2>&1 || { echo "NOT RUN: Studio's tests need Node 20 or newer"; bad="$bad Studio(no-Node)"; return 1; }; }
end() {                                          # WHAT WORDS
    echo; if [ -z "$bad" ]; then echo "$1: ALL PASS in $(took). $2"; exit 0; fi
    echo "$1: FAILED:$bad ($(took))"; exit 1
}

quick() {
    set +e; python3 -I "$src/tools/touched.py" changed "$root" "$base" > "$work/changed"; rc=$?; set -e
    if [ "$rc" != 0 ]; then
        [ "$rc" = 3 ] || { echo "make quick could not look for changes"; exit 1; }
        [ -z "$base" ] || { echo "BASE=$base is no folder. Taken as a branch or commit: $(head -1 "$work/changed")"; exit 2; }
        echo "Nothing to compare with ($(head -1 "$work/changed")), so everything counts as changed. make quick BASE=<folder with the tree from before> is quicker."; check QUICK; fi
    echo "Compared with $(head -1 "$work/changed"): $(($(wc -l < "$work/changed") - 1)) files changed"
    sed 1d "$work/changed" | head -20 | sed 's/^/  /'; [ "$(wc -l < "$work/changed")" -le 21 ] || echo "  ..."
    [ "$(wc -l < "$work/changed")" -gt 1 ] || end QUICK "Nothing changed, nothing was run."

    # What is touched, first for the player code, then for Studio
    if ! HOST_DEPS=$work/deps sh "$src/tools/test_host.sh" > "$work/deps.txt" 2>&1; then cat "$work/deps.txt"; : > "$work/deps"; fi
    python3 -I "$src/tools/touched.py" tests "$work/changed" "$work/deps" > "$work/host"
    sed -n 's/^all /NOT SURE, so all of them: /p; s/^note /NOTE: /p' "$work/host" | sort -u
    names=$(sed -n 's/^run \([^ ]*\) .*/\1/p' "$work/host" | tr '\n' ' ')
    touched_studio
    part "Player code, on this computer"
    if grep -q '^all ' "$work/host"; then HOST_REMEMBER=1 sh "$src/tools/test_host.sh" || bad="$bad player-code"
    elif [ -n "$names" ]; then
        echo "$(echo "$names" | wc -w | tr -d ' ') of $(wc -l < "$work/deps" | tr -d ' ') are touched:"; sed -n 's/^run \([^ ]*\) /  \1: /p' "$work/host" | head -12; [ "$(echo "$names" | wc -w)" -le 12 ] || echo "  ..."
        HOST_ONLY=1 HOST_REMEMBER=1 HOST_TESTS=$names sh "$src/tools/test_host.sh" || bad="$bad player-code"
    else echo "None is touched."; fi
    studio_end
    end QUICK "This is not enough for a player: before a stick, make player."
}
touched_studio() {
    if node_ok; then
        sed 1d "$work/changed" | cut -c3- | (cd "$root/studio" && node tools/touched.mjs) > "$work/studio" || { echo "NOT SURE, so all of them: tools/touched.mjs did not answer"; (cd "$root/studio/tests" && ls ./*.test.js) | sed 's|^\./||' > "$work/studio"; }
        sed -n 's/^[+*] \(studio\/.*\.m*js\)$/\1/p' "$work/changed" | while read -r f; do node --check "$root/$f" || echo "$f"; done > "$work/syntax" 2>&1
        [ ! -s "$work/syntax" ] || { cat "$work/syntax"; bad="$bad syntax"; }
        if grep -q '^[^ ] source/\(src\|third_party\)/.*\.[ch]$' "$work/changed" && ! grep -q '^. studio/wasm/menu.wasm$' "$work/changed"; then
            echo "NOTE: C code changed and studio/wasm/menu.wasm did not. Studio's emulator still runs the code from before: sh studio/wasm/build-menu.sh, then make quick again"; fi
        if [ -s "$work/studio" ]; then
            echo "$(wc -l < "$work/studio" | tr -d ' ') of $(ls "$root"/studio/tests/*.test.js | wc -l | tr -d ' ') test files are touched, $(grep -c 'not sure' "$work/studio" || true) of them in doubt:"; tr '\t' ' ' < "$work/studio" | sed 's/^/  /' | head -12; [ "$(wc -l < "$work/studio")" -le 12 ] || echo "  ..."
            studio_start $(cut -f1 "$work/studio")
        else echo "None of Studio's tests is touched."; fi
    fi
}
# Studio's tests run beside the player-code tests where there is room for both: those mostly wait. On a small computer they run after them
studio_start() {                                 # FILE ...: none = all of them
    cpu=$(getconf _NPROCESSORS_ONLN 2> /dev/null || echo 1); { printf 'exec node tools/run-tests.mjs'; [ $# -eq 0 ] || printf ' "%s"' "$@"; echo; } > "$work/studio.sh"
    if [ "$cpu" -ge 8 ]; then
        [ -n "${STUDIO_TEST_JOBS:-}" ] || export STUDIO_TEST_JOBS=$((cpu / 2 - 1))
        (cd "$root/studio" && exec sh "$work/studio.sh") > "$work/studio.txt" 2>&1 & studio_pid=$!; export HOST_ALONE_AFTER=$studio_pid
    fi
}
studio_end() {                                   # only what failed is shown in full
    [ -s "$work/studio.sh" ] || return 0
    part "Studio"
    rc=0; if [ -n "$studio_pid" ]; then wait "$studio_pid" || rc=$?; studio_pid=; unset HOST_ALONE_AFTER; else (cd "$root/studio" && sh "$work/studio.sh") > "$work/studio.txt" 2>&1 || rc=$?; fi
    if [ "$rc" = 0 ]; then grep -E '^. (tests|pass|fail|skipped) [0-9]|^# (tests|pass|fail|skipped) [0-9]|^NOT RUN' "$work/studio.txt" || tail -5 "$work/studio.txt"
    else # each failed test in full; when none has a name (a file that stopped), everything
        awk '/^ *not ok /{ p = 1 } p; /^ *\.\.\.$/{ p = 0 }' "$work/studio.txt" > "$work/failed.txt"; [ -s "$work/failed.txt" ] || cp "$work/studio.txt" "$work/failed.txt"
        cat "$work/failed.txt"; grep -E '^MEMORY|^. (tests|pass|fail) [0-9]' "$work/studio.txt" || true; bad="$bad Studio"; fi
}
check() {
    if node_ok; then (cd "$root/studio" && node tools/check-syntax.mjs) || bad="$bad syntax"; studio_start; fi
    part "What strangers will see"; python3 -I "$src/tools/check_public.py" "$root" || bad="$bad check_public"; python3 -I "$src/tests/public_zip_test.py" || bad="$bad public_zip"
    part "Player code, on this computer"
    HOST_REMEMBER=1 sh "$src/tools/test_host.sh" || bad="$bad player-code"
    studio_end
    end "${1:-CHECK}" "The emulator tests were not run: before a stick, make player."
}
player() {
    command -v docker > /dev/null || { echo "make player needs Docker: the emulator and the memory and race checkers run there"; exit 1; }
    node_ok || exit 1
    # The copy is what is tested, whatever happens to the tree meanwhile. Its checksum is over the names and the contents of all files
    copy=$work/tree; mkdir "$copy"; (cd "$root" && tar cf - --exclude ./.git --exclude ./source/build --exclude ./join --exclude ./rig --exclude ./work .) | tar xf - -C "$copy"
    git init -q "$copy"                           # Studio asks Git which files belong to the site. The copy gets an empty one of its own, with nothing committed
    sum() { (cd "$1" && find . -type f ! -path './source/build/*' ! -path './.git/*' | LC_ALL=C sort | while read -r f; do echo "$f"; cat "$f"; done | sha256sum | cut -c1-64); }
    frozen=$(sum "$copy"); echo "The frozen copy: $frozen"
    out=$src/build/player; rm -rf "$out"; mkdir -p "$out"
    part "Player code on Linux, with the memory and race checkers"; sh "$copy/source/tools/docker_test.sh" host || bad="$bad player-code"
    part "What may go out, on this computer"
    (cd "$copy/source" && sh tests/release_zip_test.sh && sh tests/pack_test.sh) || bad="$bad packing"
    part "Studio"; (cd "$copy/studio" && node tools/check-syntax.mjs) || bad="$bad syntax"; root=$copy; studio_start; studio_end
    part "The emulator tests"; sh "$copy/source/tools/docker_test.sh" full || bad="$bad emulator"
    [ ! -d "$copy/source/build/docker" ] || cp -R "$copy/source/build/docker" "$out/"
    [ "$(sum "$copy")" = "$frozen" ] || { echo "The copy was changed while it was tested"; bad="$bad copy"; }
    { echo "tree $frozen"; if [ -z "$bad" ]; then echo "result ALL PASS"; else echo "result FAILED:$bad"; fi; date '+ended %Y-%m-%d %H:%M'; } > "$out/result.txt"
    end PLAYER "Tested: the tree with the checksum $frozen. A package may be made from exactly that one."
}
case $how in quick) quick ;; check) check ;; player) player ;; *) sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;; esac
