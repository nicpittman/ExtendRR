#!/bin/sh
# pack_test_stick.sh -- two private sticks for tests on one's own player. Never part of a release: build.sh does not call it.
#
# It does not work with this repository alone. It needs your own key, a device build (build.sh with RR_DEVICE_SYSROOT, the library files of your
# own player) and, for "asleep", mock_passed.txt. The runner of the mock player writes that file, and the runner is not in this repository.
#
#   RR_KEY=<your key> sh tools/pack_test_stick.sh look   BUILD OUT     the normal stick with the look at the flash in it (src/loader/storage_look.c), and storage_look = on
#   RR_KEY=<your key> sh tools/pack_test_stick.sh asleep BUILD OUT     the stick that waits for both SHIFT buttons (src/loader/autoexec_asleep.in.sh)
#
# BUILD: the folder of a device build (build/ after build.sh with RR_DEVICE_SYSROOT). OUT: a new folder. For the second kind it has to have "asleep" in its name, for
# the first it must not. The stick that waits is packed only if BUILD/asleep/mock_passed.txt has the checksums of its parts: the runner of the mock player writes
# them after all its cases have passed with exactly these. One byte of script, injector, watcher or waiting program changed: no stick.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
set -eu
: "${RR_KEY:?set RR_KEY to your own XDJ-RR key file}"
cd "$(dirname "$0")/.."
kind=${1:-}; B=${2:?where the build is}; OUT=${3:?a new folder}
BUILD=$(sed -n 's/^#define XRR_BUILD  *"\([^"]*\)".*/\1/p' src/core/xrr.h); VER=$(sed -n 's/^#define XRR_VERSION  *"\([^"]*\)"/\1/p' src/core/xrr.h); LIB=extendrr_$BUILD.so
s() { { sha1sum "$1" 2>/dev/null || shasum -a 1 "$1"; } | cut -d' ' -f1; }
fill() { sed -e "s/@INJECTOR_SHA1@/$(s "$B/rbp_inject")/" -e "s/@UILIB_SHA1@/$(s "$B/$LIB")/" -e "s/@VER@/$VER/g" -e "s/@BUILD@/$BUILD/" "$@"; }
for f in "$LIB" rbp_inject asleep/extendrr_asleep.so asleep/asleep asleep/storage_look; do [ -s "$B/$f" ] || { echo "missing: $B/$f"; exit 1; }; done
[ ! -e "$OUT" ] || { echo "$OUT is there already"; exit 1; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
case $kind in
asleep)
    sh tools/asleep_script.sh > "$W/in"
    for f in "$W/in" src/loader/rbp_inject.c src/loader/inject_call.h src/loader/sha1.h src/loader/bare/bare.c src/loader/asleep.c "$B/asleep/extendrr_asleep.so"; do
        grep -qs "^$(s "$f") " "$B/asleep/mock_passed.txt" || { echo "NOT PACKED: the mock player has not passed with this $(basename "$f")"; exit 1; }; done
    fill -e "s/@WATCHER_SHA1@/$(s "$B/asleep/extendrr_asleep.so")/" -e "s/@ASLEEP_SHA1@/$(s "$B/asleep/asleep")/" < "$W/in" > "$W/autoexec.sh"
    set -- --watcher "$B/asleep/extendrr_asleep.so" --asleep "$B/asleep/asleep" ;;
look) fill -e "s/@STORAGE_SHA1@/$(s "$B/asleep/storage_look")/" < src/loader/autoexec.in.sh > "$W/autoexec.sh"; set -- --storage-look "$B/asleep/storage_look" ;;
*) echo "look or asleep?"; exit 2 ;;
esac
sh -n "$W/autoexec.sh"; grep -n '@[A-Z0-9_]*@' "$W/autoexec.sh" | grep -v '^[0-9]*:STORAGE_SHA1=@STORAGE_SHA1@' && { echo "not filled in"; exit 1; }
mkdir -p "$OUT"
python3 -I tools/pack_autoexec.py --key "$RR_KEY" ${RR_UPD:+--check-updater "$RR_UPD"} --script "$W/autoexec.sh" --injector "$B/rbp_inject" --library "$B/$LIB" "$@" --out "$OUT/autoexec.bin" || { rm -rf "${OUT:?}"; exit 1; }
cp config/ExtendRR.txt "$OUT/"; [ $kind = asleep ] || printf '\n# Only on this private test stick: one look at the flash of the player, it only reads.\nstorage_look = on\n' >> "$OUT/ExtendRR.txt"
echo "packed: $OUT"
