#!/bin/sh
# Runs the visualiser's tests. Not part of build.sh yet: the renderer has no module around it.
#   tests/visual_test.sh host   here, plain C: all of them
#   tests/visual_test.sh san    here, with the address and undefined-behaviour checkers (Linux)
#   tests/visual_test.sh arm    for ARM under qemu: the same without the flash runs; that the NEON loops
#                               draw exactly what the plain ones draw; that nothing but memcpy, memset
#                               and gcc's own helpers is imported; no warnings
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-std=gnu17 -Wall -Wextra -Werror -DVIS_GUARD -Ithird_party/xz/upstream"
SRC="tests/visual_test.c src/mods/visual/visual_*.c"
# shellcheck disable=SC2086
case ${1:-host} in
host) ${CC:-cc} $F -O2 -o "$T/t" $SRC -lm; "$T/t" ;;
san)  ${CC:-cc} $F -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -o "$T/t" $SRC -lm; "$T/t" safe "${2:-2000}" ;;
arm)
    A="-marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -fPIC -fvisibility=hidden -fno-stack-protector"; X=${ARM_CC:-arm-linux-gnueabi-gcc}; Q="qemu-arm-static -L ${ARM_SYSROOT:-/usr/arm-linux-gnueabi}"
    $X $F $A -O2 -o "$T/neon" $SRC -lm; $X $F $A -O2 -DVIS_PLAIN -o "$T/plain" $SRC -lm
    $Q "$T/neon" hash > "$T/a"; $Q "$T/plain" hash > "$T/b"
    if cmp -s "$T/a" "$T/b"; then echo "PASS N1 NEON and plain C draw the same pictures, 90 of each scene: $(tr '\n' ' ' < "$T/a")"; else echo "FAIL N1 NEON and plain C differ"; paste "$T/a" "$T/b"; exit 1; fi
    mkdir "$T/o"; for s in src/mods/visual/visual_*.c; do $X -std=gnu17 -Wall -Wextra -Werror $A -O2 -Ithird_party/xz/upstream -c "$s" -o "$T/o/$(basename "$s" .c).o"; done
    ${X%gcc}ld -r -o "$T/all.o" "$T"/o/*.o; miss=$(${X%gcc}nm -u "$T/all.o" | awk '{ print $2 }' | grep -v '^__aeabi_\|^_GLOBAL_OFFSET_TABLE_$\|^memcpy$\|^memset$' | tr '\n' ' ') || true
    [ -z "$miss" ] && echo "PASS N2 imports: $(${X%gcc}nm -u "$T/all.o" | awk '{ print $2 }' | tr '\n' ' ')" || { echo "FAIL N2 imports: $miss"; exit 1; }
    $Q "$T/neon" safe "${2:-1500}" ;;
*) echo "usage: visual_test.sh host|san|arm [pictures of garbage]" >&2; exit 2 ;;
esac
