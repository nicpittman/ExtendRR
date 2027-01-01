#!/bin/sh
# Builds the Doom program (src/doom, third_party/doomgeneric) for the player: tools/doom_build.sh <folder for the results> [more flags]
#   doom        the program: ARM, everything in it, needs no library of the player's
#   doom_blob.o the same as a piece of the library: build.sh links it in, src/mods/arcade/doom_port.c starts it from there
# Before that it looks whether the Doom sources are still the pinned ones (third_party/doomgeneric/UPSTREAM.lock).
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
O=${1:?where to}; shift; mkdir -p "$O/doom_o"
CC=${CC:-arm-linux-gnueabi-gcc}; TOOL=${TOOL:-arm-linux-gnueabi-}; UP=third_party/doomgeneric
(cd $UP/upstream && ls | LC_ALL=C sort > /tmp/doom_is.$$ && sed -n 's/^[0-9a-f]\{64\}  //p' ../UPSTREAM.lock | LC_ALL=C sort | cmp -s - /tmp/doom_is.$$ && grep '^[0-9a-f]\{64\}  ' ../UPSTREAM.lock | sha256sum -c --quiet -) || { rm -f /tmp/doom_is.$$; echo "$UP/upstream is not what UPSTREAM.lock says"; exit 1; }
rm -f /tmp/doom_is.$$
ARCH=${DOOM_ARCH--marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp}
F="$ARCH -std=gnu17 -O2 -ffunction-sections -fdata-sections -fno-stack-protector -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -Isrc/doom -I$UP/upstream"
objs=
for f in $UP/upstream/*.c src/doom/*.c; do
    o="$O/doom_o/$(basename "$f" .c).o"; objs="$objs $o"
    case $f in      # Doom is from 1993: it counts past the end of a number and looks at memory in several ways, so the compiler may assume neither
    $UP/*) X="-w -fwrapv -fno-strict-aliasing -fcommon -fsigned-char -DNORMALUNIX -DLINUX -include src/doom/doom_files.h" ;;
    *)     X="-Wall -Wextra -Werror -D_GNU_SOURCE" ;;
    esac
    # shellcheck disable=SC2086
    $CC $F $X "$@" -c "$f" -o "$o" &
    n=$((${n:-0} + 1)); [ $((n % 4)) != 0 ] || wait
done
wait
for o in $objs; do [ -s "$o" ] || { echo "did not compile: $o"; exit 1; }; done
# shellcheck disable=SC2086
$CC $ARCH -static -Wl,--gc-sections -Wl,-z,noexecstack -Wl,--build-id=none -o "$O/doom.full" $objs -lm
${TOOL}strip -o "$O/doom" "$O/doom.full"
[ -z "${DOOM_ARCH-x}" ] || {
    printf '.section .rodata.doom,"a",%%progbits\n.balign 4\n.globl xrr_doom_blob\n.hidden xrr_doom_blob\n.globl xrr_doom_blob_end\n.hidden xrr_doom_blob_end\nxrr_doom_blob:\n.incbin "%s"\nxrr_doom_blob_end:\n.section .note.GNU-stack,"",%%progbits\n' "$O/doom" > "$O/doom_blob.s"
    $CC -c "$O/doom_blob.s" -o "$O/doom_blob.o"; }
rm -rf "$O/doom_o"
echo "doom: $(wc -c < "$O/doom" | tr -d ' ') bytes"
