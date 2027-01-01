#!/bin/sh
# bench_mode.sh -- run one harness mode for build.sh's parallel bench (step 11 of d30).
# Usage: tools/bench_mode.sh TESTDIR SYSROOT MODE
# Each mode gets its own copy of TESTDIR's files (some modes write files there) and, through a
# private mount namespace, its own /dev/shm (every mode uses /dev/shm/extendrr). The library and
# the harness are the same files build.sh made; nothing about them changes.
# BENCH_PAIRS="0,1 2,3" (build.sh): the mode runs on one of these pairs of processors, the one of its lane (BENCH_LANE, from xargs), and what the library pins
# to the player's processor 1 goes to the second of the pair. Modes that calculate a lot have their pair for themselves among each other: they wait for it.
# Output: TESTDIR/harness_MODE.txt and TESTDIR/harness_MODE.rc (the exit code); harness_MODE.took: how long, and how much of a processor.
# Part of ExtendRR, GPL-3.0-or-later.
T=$(cd "$1" && pwd) || exit 1; SR=$2; M=$3
W="$T/par/$M"
rm -rf "$W"; mkdir -p "$W"
find "$T" -maxdepth 1 -type f ! -name 'harness_*.txt' ! -name 'harness_*.rc' ! -name 'harness_*.t*' -exec cp -p {} "$W/" \;
cd "$W" || exit 1
on=
if [ -n "${BENCH_PAIRS:-}" ]; then
    # shellcheck disable=SC2086
    set -- $BENCH_PAIRS; n=$((${BENCH_LANE:-0} % $#)); shift "$n"; on="taskset -c $1"; export BENCH_CPU0="${1%,*}" BENCH_CPU1="${1#*,}"
    case $M in deckc*) exec 9> "$T/par/pair$n.lock"; flock 9 ;; esac
fi
s=$(date +%s)
unshare -m sh -c 'mount -t tmpfs -o size=1g tmpfs /dev/shm && exec '"$on"' qemu-arm-static -L "$0" ./harness "$1"' "$SR" "$M" > "$T/harness_$M.txt" 2>&1
echo $? > "$T/harness_$M.rc"
times > "$T/harness_$M.took"; awk -v s="$(($(date +%s) - s))" 'NR == 2 { split($1 "m" $2, t, /[ms]+/); c = t[1] * 60 + t[2] + t[3] * 60 + t[4]; printf "%d s, %d %% of a processor\n", s, 100 * c / (s > 0 ? s : 1) }' "$T/harness_$M.took" > "$T/harness_$M.t" && mv "$T/harness_$M.t" "$T/harness_$M.took"
cd "$T" && rm -rf "$W"
