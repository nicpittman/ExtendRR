#!/bin/sh
# ARM instructions of the FX page's effects, counted under qemu: per stereo frame, and in the dearest block of 64 frames.
# A proxy for processor time; the real number comes from the player's own timing.
# Usage: tools/fx_cpu.sh <fx_cpu binary built for ARM> [case ...]     A case is an effect's name or: off, pattern, change, way, both
# Build it in source/: arm-linux-gnueabi-gcc -marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp -O2 -std=gnu11 -fPIC -o fx_cpu \
#     tests/fx_cpu.c src/mods/beatx/fx_rack.c src/mods/beatx/fx_unit.c src/mods/beatx/fx_list.c
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
BIN=${1:?path to the ARM fx_cpu binary}; shift
[ $# -gt 0 ] || set -- off SPACE "NOISE UP" SWEEP PHONE "TRANS GATE" TREMOLO JET CRUSH VOWEL pattern change way both
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
printf '%-10s %12s %12s %16s %18s\n' case insn/frame dearest "dearest block" "% of 1 GHz core*"
for c in "$@"; do
    mkfifo "$T/log"
    awk -v c="$c" '/block_mark$/ { if (last !~ /block_mark$/) { m++; if (m % 2 == 0 && m > 200) { sum += n; k++; if (n > top) top = n } n = 0 } }
        /^Trace/ { n++ } { last = $0 }
        # *assumes ~2 cycles per instruction (scalar VFP code on Cortex-A9) at 44.1 kHz
        END { f = sum / k / 64; printf "%-10s %12.0f %12.0f %16d %17.2f%%\n", c, f, top / 64, top, f * 2 * 44100 / 1e9 * 100 }' < "$T/log" &
    qemu-arm-static -L "${ARM_SYSROOT:-/usr/arm-linux-gnueabi}" -one-insn-per-tb -d nochain,exec -D "$T/log" "$BIN" "$c" || true
    wait; rm -f "$T/log"
done
