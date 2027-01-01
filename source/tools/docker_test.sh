#!/bin/sh
# docker_test.sh -- ExtendRR's Linux tests in a container, the same on every computer. From source/:
#
#   sh tools/docker_test.sh host [TEST ...]     module tests with the memory and race checkers     (heavy)
#   sh tools/docker_test.sh modes MODE [...]    emulator tests, side by side                       (heavy)
#   sh tools/docker_test.sh player MODE [...]   the same tests within the limits of a real XDJ-RR   (realistic)
#   sh tools/docker_test.sh full                everything build.sh tests; an hour or more on a laptop
#
# heavy      takes what Docker has, less 1 GB, and runs as many tests side by side as fit. For finding faults quickly.
# realistic  every test alone in a container with 512 MB, no swap, a Cortex-A9 that refuses newer instructions, and Linux 3.0.101 as the
#            system's name. With RR_RUNTIME set to the libraries of your own player (see README.md) its loader checks the library as well.
# Neither shows speed, gaps in the sound, touch or a real USB stick. Only a run on a player proves those.
#
# TEST: the name between host_ and _test.c in tests/. MODE: a word from MODES in build.sh. Results: build/docker/.
# DOCKER_TEST_MB=<megabytes> sets the memory by hand. Part of ExtendRR, GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."; src=$(pwd); out=$src/build/docker; image=${DOCKER_TEST_IMAGE:-extendrr-test}
[ $# -gt 0 ] || { sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
what=$1; shift
command -v docker > /dev/null || { echo "Docker is not installed. Without it: sh tools/test_host.sh runs most tests on this computer."; exit 1; }
all=$(docker info --format '{{.MemTotal}}' 2> /dev/null | awk '{ printf "%d", $1 / 1048576 }'); cpus=$(docker info --format '{{.NCPU}}' 2> /dev/null || echo 1)
[ "${all:-0}" -gt 0 ] || { echo "Docker does not answer. Start Docker and try again."; exit 1; }
mb=${DOCKER_TEST_MB:-$((all - 1024))}
[ "$mb" -ge 1200 ] || { echo "Docker has $all MB. These tests need 1200 and leave 1024 for the system: give Docker 2300 MB or more."; exit 1; }
side=$((mb / 400)); [ "$side" -le "$cpus" ] || side=$cpus
docker image inspect "$image" > /dev/null 2>&1 || docker build -t "$image" tests/docker
like="-e QEMU_CPU=cortex-a9 -e QEMU_UNAME=3.0.101"; safe="--rm --network none --cap-add SYS_ADMIN --security-opt apparmor=unconfined --security-opt seccomp=unconfined"
# what was compiled before is taken from the cache; the list of headers belongs to its key, because __has_include does not tell ccache about a new one
input=$src
copy='mkdir /w && cd /in && tar cf - --exclude=./build --exclude=./work . | tar xf - -C /w && cd /w'
# The host checks resolve the repository root relative to source/tests.
# Keep that layout, including the Studio files used by the module generator.
if [ "$what" = host ] && [ -d "$src/../studio" ]; then
    input=$(cd "$src/.." && pwd -P)
    copy='mkdir /w && cd /in && tar cf - --exclude=./.git --exclude=./source/build --exclude=./source/work --exclude=./work --exclude=./join --exclude=./rig --exclude=node_modules . | tar xf - -C /w && cd /w/source'
fi
copy="$copy"' && find . -name "*.h" | sort > /headers.txt && export PATH=/usr/lib/ccache:$PATH CCACHE_EXTRAFILES=/headers.txt'
libs='if [ -f /unit/libc.so.6 ]; then L=/unit; else L=/libs; mkdir /libs; for f in libc.so.6 libpthread.so.0 libm.so.6 ld-linux.so.3; do cp -L /usr/arm-linux-gnueabi/lib/$f /libs/; done; fi'
# DOCKER_TEST_RESUME=/some/folder: goes on after a run that failed. What passed there with the same bytes is kept, and said so. Never for a public release
keep=; again=; if [ -n "${DOCKER_TEST_RESUME:-}" ]; then
    mkdir -p "$DOCKER_TEST_RESUME"; find "$DOCKER_TEST_RESUME" -type f -mtime +2 -exec rm -f {} +
    keep="-v $(cd "$DOCKER_TEST_RESUME" && pwd -P):/resume"; again='export HOST_RESUME=/resume BENCH_RESUME=/resume;'
fi
unit=; [ -z "${RR_RUNTIME:-}" ] || unit="-v $(cd "$RR_RUNTIME" && pwd):/unit:ro"
mkdir -p "$out"

# box MEGABYTES COMMAND: one container; it can never take more than that, and what needs more is stopped and named
# shellcheck disable=SC2086
box() { room=$1; shift; docker run $safe $like $unit $keep --memory "${room}m" --memory-swap "${room}m" --pids-limit 4096 --shm-size "$((room / 2))m" -v "$input":/in:ro -v "$out":/out -v extendrr-ccache:/root/.cache/ccache "$image" sh -c "$again $*"; }

case $what in
host)   rm -rf "$out/host"; mkdir -p "$out/host"          # what each race run said stays in build/docker/host
        box "$mb" "$copy; HOST_KEEP=/out/host HOST_TESTS='$*' sh tools/test_host.sh" ;;
full)   rm -rf "$out/full"; mkdir -p "$out/full"          # and what each emulator test said in build/docker/full
        box "$mb" "$copy; $libs; rc=0; BENCH_ONLY=1 BENCH_JOBS=$side RR_RUNTIME=\$L sh build.sh || rc=\$?; cp build/test/*.txt /out/full/ 2> /dev/null; exit \$rc" ;;
modes)  [ $# -gt 0 ] || { echo "Which modes? For example: start home menu"; exit 2; }
        rm -rf "$out/modes"; mkdir -p "$out/modes"        # what each of them said, also the first try of one that ran again alone
        echo "$# tests, up to $side side by side, $mb MB"
        box "$mb" "$copy; $libs; rc=0; BENCH_ONLY=1 BENCH_JOBS=$side BENCH_MODES='$*' RR_RUNTIME=\$L sh build.sh || rc=\$?; cp build/test/harness_*.txt /out/modes/ 2> /dev/null; exit \$rc" ;;
player) [ $# -gt 0 ] || { echo "Which modes? For example: start home menu"; exit 2; }
        rm -rf "$out/test"; mkdir -p "$out/test"
        box "$mb" "$copy; $libs; BENCH_ONLY=1 BENCH_MODES=start RR_RUNTIME=\$L sh build.sh > /out/build.log 2>&1 || { tail -30 /out/build.log; exit 1; }
            cp -r build/test/. /out/test/
            [ -f /unit/ld-linux.so.3 ] || { echo 'NOT RUN  the check with the loader of a real player: RR_RUNTIME is not set'; exit 0; }
            cp build/extendrr_v*.so /tmp/lib.so; qemu-arm-static -E LD_TRACE_LOADED_OBJECTS=1 -E LD_WARN=yes -E LD_BIND_NOW=yes /unit/ld-linux.so.3 --library-path /unit /tmp/lib.so > /out/loader.txt 2>&1 || true
            if grep -q 'libc.so.6' /out/loader.txt && ! grep -qiE 'undefined symbol|not found|not defined|error' /out/loader.txt; then echo 'ok       the loader of the player finds everything the library asks for'; else echo 'FAILED   the loader of the player:'; head -12 /out/loader.txt; exit 1; fi"
        bad=0
        for m in "$@"; do
            box 512 "mkdir /r; cp -p \$(find /out/test -maxdepth 1 -type f ! -name 'harness_*.txt' ! -name 'harness_*.rc') /r/; sh /in/tools/bench_mode.sh /r /usr/arm-linux-gnueabi $m; cp /r/harness_$m.txt /out/
                echo \"\$(cat /r/harness_$m.rc) \$(awk '{ printf \"%d\", \$1 / 1048576 }' /sys/fs/cgroup/memory.peak 2> /dev/null)\" > /out/$m.rc" || echo "137 512" > "$out/$m.rc"
            rc=137; peak=; read -r rc peak < "$out/$m.rc" || true
            echo "$([ "$rc" = 0 ] && echo 'ok      ' || echo 'FAILED  ') $m: $(grep -c '^PASS' "$out/harness_$m.txt" || true) passed, $(grep -c '^FAIL' "$out/harness_$m.txt" || true) failed, at most ${peak:-?} of 512 MB"
            [ "$rc" = 0 ] || { bad=1; grep '^FAIL' "$out/harness_$m.txt" | head -5; }
        done
        rm -rf "$out/test"; exit $bad ;;
*)      echo "Unknown: $what. Use host, modes, player or full."; exit 2 ;;
esac
