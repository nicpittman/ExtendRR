#!/bin/sh
# Builds the two small parts of ExtendRR asleep: tools/asleep_build.sh <folder for the results> [more -D for the waiting program]
#   extendrr_asleep.so  the watcher that goes into the player      asleep  the program that waits outside
#   kernel_look   the test of the player's kernel, in that place on another private test stick (src/loader/kernel_look.c)
#   storage_look  the look at the flash, for a private test stick (src/loader/storage_look.c); it has nothing to do with the two, but is built the same way
# None of them takes anything from a C library, so no file of the player's is needed for this, and the results are checked for just that.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
O=${1:?where to}; shift; mkdir -p "$O"
CC=${CC:-arm-linux-gnueabi-gcc}; TOOL=${TOOL:-arm-linux-gnueabi-}
# the headers of a newer C library would ask for 64 bit times and file places, which this kernel does not have
F="-std=gnu17 -marm -march=armv7-a -mfloat-abi=soft -O2 -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables
   -fno-exceptions -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -U_TIME_BITS -U_FILE_OFFSET_BITS -D_GNU_SOURCE -Wall -Wextra"
L="-nostdlib -Wl,--build-id=none -Wl,-z,noexecstack -Wl,-z,norelro -Wl,-z,max-page-size=4096"
for w in RBP_SHA1 LIBDL_SHA1; do      # script, injector and waiting program have to mean the same player
    v=$(sed -n "s/^$w=//p" src/loader/autoexec.in.sh)
    [ -n "$v" ] && grep -q "^#define $w \"$v\"" src/loader/rbp_inject.c && grep -q "^#define $w \"$v\"" src/loader/asleep.c || { echo "$w differs between autoexec.in.sh, rbp_inject.c and asleep.c"; exit 1; }
done
# shellcheck disable=SC2086
$CC $F ${WATCH_D:-} -fPIC -fvisibility=hidden -shared $L -Wl,--hash-style=sysv -Wl,-soname,extendrr_asleep.so -o "$O/extendrr_asleep.so" src/loader/asleep_watch.c
# shellcheck disable=SC2086
$CC $F "$@" -ffunction-sections -fdata-sections -fno-pic -static $L -Wl,--gc-sections -o "$O/asleep" src/loader/asleep.c src/loader/bare/bare.c
# shellcheck disable=SC2086
$CC $F -ffunction-sections -fdata-sections -fno-pic -static $L -Wl,--gc-sections -o "$O/storage_look" src/loader/storage_look.c src/loader/bare/bare.c
# shellcheck disable=SC2086
$CC $F -ffunction-sections -fdata-sections -fno-pic -static $L -Wl,--gc-sections -o "$O/kernel_look" src/loader/kernel_look.c src/loader/bare/bare.c
# chip_sum: against nothing, for the player's C library is older than ours. Two empty libraries stand in for its two, only for their names.
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
for f in dlopen dlsym dlerror dladdr; do echo "void $f(void) {}"; done > "$W/dl.c"
for f in raise snprintf syscall open write memcpy memset strlen alarm nice _exit __libc_start_main; do echo "void $f(void) {}"; done > "$W/c.c"
$CC -w -marm -fno-builtin -shared -nostdlib -Wl,-soname,libdl.so.2 -o "$W/libdl.so" "$W/dl.c"; $CC -w -marm -fno-builtin -shared -nostdlib -Wl,-soname,libc.so.6 -o "$W/libc.so" "$W/c.c"
printf '.text\n.arm\n.globl _start\n_start: mov fp,#0\n mov lr,#0\n pop {r1}\n mov r2,sp\n push {r2}\n push {r0}\n mov ip,#0\n push {ip}\n ldr r0,=main\n mov r3,#0\n bl __libc_start_main\n.ltorg\n.section .note.GNU-stack,"",%%progbits\n' > "$W/start.s"
$CC -std=gnu17 -marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -O2 -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-pic -no-pie -Wall -Wextra -Werror -Wno-unused-result -nostdlib -Wl,--build-id=none -Wl,-z,noexecstack \
    -Wl,--dynamic-linker=/lib/ld-linux.so.3 -Wl,--hash-style=sysv -o "$O/chip_sum" "$W/start.s" src/loader/chip_sum.c -L"$W" -lc -ldl -lgcc
# shellcheck disable=SC2086
$CC $F "-DCHIP_SUM=\"$O/chip_sum\"" -ffunction-sections -fdata-sections -fno-pic -static $L -Wl,--gc-sections -o "$O/kernel_chip" src/loader/kernel_look.c src/loader/bare/bare.c
bad=0; no() { echo "$*"; bad=1; }
sh tools/no_thumb.sh "${TOOL}nm" "$O/extendrr_asleep.so" "$O/asleep" "$O/storage_look" "$O/kernel_look" "$O/chip_sum" "$O/kernel_chip" || bad=1
${TOOL}readelf -dW "$O/extendrr_asleep.so" | grep -qE 'NEEDED|TEXTREL|DT_INIT\)' && no "the watcher asks for a library, or has to be changed while it is loaded"
[ -z "$(${TOOL}nm -D "$O/extendrr_asleep.so" | grep -v ' [aA] ' || true)" ] || { ${TOOL}nm -D "$O/extendrr_asleep.so"; no "the watcher gives or takes a name"; }
${TOOL}readelf -dW "$O/asleep" 2>/dev/null | grep -q NEEDED && no "the waiting program asks for a library"
for f in extendrr_asleep.so asleep storage_look kernel_look chip_sum kernel_chip; do      # an executable stack in a library makes the loader change every stack of the player
    ${TOOL}readelf -lW "$O/$f" | awk '$1 == "GNU_STACK" { s = $7 } END { exit s == "RW" ? 0 : 1 }' || no "$f: no plain stack"
done
${TOOL}readelf -VW "$O/chip_sum" 2>/dev/null | grep -q GLIBC_ && no "chip_sum asks for a version of the C library: the player has an older one"
[ $bad = 0 ] || exit 1
${TOOL}size "$O/extendrr_asleep.so" "$O/asleep" "$O/storage_look"; wc -c "$O/extendrr_asleep.so" "$O/asleep" "$O/storage_look" | sed '$d'
