#!/bin/sh
# Build ExtendRR for the Pioneer XDJ-RR (firmware 1.08).
# Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR). GPL-3.0-or-later.
#
# Needs:
#   RR_RUNTIME  directory with the unit's libc.so.6, libpthread.so.0, libm.so.6 and ld-linux.so.3
#   RR_KEY      your own key file for the unit's autoexec.bin encryption
#   RR_UPD      optional: official XDJRR.UPD 1.08, used only to verify RR_KEY
#   BENCH_MODES  optional: only these harness modes ("start home"), without the unit tests
#   BENCH_RESUME optional: a folder. A harness mode that passed there with the same library, harness and files is not run again (tools/docker_test.sh)
#   BENCH_JOBS   optional: so many harness modes side by side (default: by processors and memory)
#   BENCH_ONLY=1  optional: stop after the bench and the injector (steps 1-3); RR_KEY is
#               not needed. With a stand-in RR_RUNTIME this is a logic check only.
# None of these are part of the repository, and none may ever be committed.
#
# Output: build/ (extendrr_<build>.so, rbp_inject, autoexec.sh, autoexec.bin, test logs)
set -e
cd "$(dirname "$0")"
: "${RR_RUNTIME:?set RR_RUNTIME to the directory with libc.so.6, libpthread.so.0, libm.so.6 and ld-linux.so.3}"
[ "${BENCH_ONLY:-0}" = 1 ] || : "${RR_KEY:?set RR_KEY to your own XDJ-RR key file (never commit it)}"
RR_LIBS="libc.so.6 libpthread.so.0 libm.so.6 ld-linux.so.3"
for f in $RR_LIBS; do
    [ -f "$RR_RUNTIME/$f" ] || { echo "missing $RR_RUNTIME/$f"; exit 1; }
done

CC=arm-linux-gnueabi-gcc
ARM_SYSROOT=${ARM_SYSROOT:-/usr/arm-linux-gnueabi}
B=build
VER=$(sed -n 's/^#define XRR_VERSION  *"\([^"]*\)"/\1/p' src/core/xrr.h)
BUILD=$(sed -n 's/^#define XRR_BUILD  *"\([^"]*\)".*/\1/p' src/core/xrr.h)
# Both go into the loader's shell code and into file names: a short harmless word, or no build.
for w in "$VER" "$BUILD"; do case $w in ''|*[!A-Za-z0-9._-]*) echo "XRR_VERSION or XRR_BUILD in src/core/xrr.h: '$w' is not a plain word"; exit 1 ;; esac; [ ${#w} -le 64 ] || { echo "too long: $w"; exit 1; }; done
LIB=extendrr_$BUILD.so
SRCS=""
. "$(dirname "$0")/src/generated_sources.sh"
# tools/gen_modules.py derives src/generated_sources.sh and src/core/modules.json from src/**/module.json.
# XZ Mods files: pristine copies + our patches, prepared into build/xz (tools/xz_sync.sh)
XZSRCS="$B/xz/pdb/pdb.c $B/xz/ui/layered_wave.c $B/xz/ui/layered_wave_source.c"
# The XZ browser shell is not part of this build.
echo "ExtendRR $VER, build $BUILD -> $LIB"
rm -rf "$B"; mkdir -p "$B/linklibs" "$B/test"
# From which commit: make_release_zip.sh wants it to be the one it names in SOURCE.txt. In a container without Git, give it: SOURCE_COMMIT=$(git rev-parse HEAD)
[ -n "${SOURCE_COMMIT:-}" ] || { SOURCE_COMMIT=$(git rev-parse --verify -q HEAD 2>/dev/null || echo unknown); [ -z "$(git status --porcelain -- . 2>/dev/null)" ] || SOURCE_COMMIT="$SOURCE_COMMIT with changes"; }
echo "$SOURCE_COMMIT" > "$B/source-commit.txt"
# parts of these two packages end up in what is handed out: make_release_zip.sh compares them with THIRD_PARTY_NOTICES.md
for p in libc6-dev-armel-cross libgcc-13-dev-armel-cross; do dpkg-query -W -f '${Package} ${Version}\n' "$p" 2>/dev/null || echo "$p unknown"; done > "$B/packages.txt"
tools/xz_sync.sh prepare "$B/xz"
tools/xz_sync.sh spdx "$B/xz" $XZSRCS
for f in $RR_LIBS; do ln -s "$(cd "$RR_RUNTIME" && pwd)/$f" "$B/linklibs/$f"; done
ln -s libc.so.6 "$B/linklibs/libc.so"; ln -s libpthread.so.0 "$B/linklibs/libpthread.so"; ln -s libm.so.6 "$B/linklibs/libm.so"

# 1. The library, linked against the DEVICE's glibc 2.13 (not the host's).
#    -mfpu=neon: rbp itself is VFPv3/NEON with the softfp ABI. Without it the
#    Color FX DSP would run on software floating point (~10x slower).
FPU="-marm -march=armv7-a -mfpu=neon -mfloat-abi=softfp"
CB=$($CC -print-file-name=crtbeginS.o)
CE=$($CC -print-file-name=crtendS.o)
OBJS=""
# Small instead of fast (-Os, about a sixth less code): what only works on a page that is open, in a test, or once a second. The sound, the waveforms, decoding,
# the lists while they scroll, the games and everything drawn many times a second stay -O2; profile/pf_cal.c, gfxtest and prof too: they measure times.
speed_of() {
    case "$1" in
        src/mods/profile/pf_cal.c) echo -O2;;
        src/mods/menu/*|src/mods/guide/*|src/mods/setups/*|src/mods/tips/*|src/mods/lookinside/*|src/mods/terminal/*|src/mods/monitor/*) echo -Os;;
        src/mods/tests/*|src/mods/decktest/*|src/mods/fullcheck/*|src/mods/preflight/*|src/mods/injaudit/*|src/mods/ledtest/*|src/mods/profile/*) echo -Os;;
        src/mods/*/*_live.c) echo -Os;;            # rows of the menu, in the folder of their feature
        src/mods/radio/*|src/mods/setlist/*|src/mods/practice/*|src/mods/telemetry/*|src/mods/trackmem/*|src/mods/observe/*) echo -Os;;
        *) echo -O2;;
    esac
}
SMALL="-ffunction-sections"; DROP="-Wl,--gc-sections"      # a function that nobody calls is left out
for s in $SRCS $XZSRCS; do
    o="$B/$(basename "$s" .c).o"
    # third_party: time() -> our 32-bit version (the host headers map time() to
    # __time64, which the unit's glibc 2.13 does not have)
    X=""; case "$s" in third_party/*|"$B"/xz/*) X="-include src/core/compat_time.h -Wno-misleading-indentation -Wno-format-truncation";; esac
    $CC $FPU $(speed_of "$s") $SMALL -fPIC -fvisibility=hidden -I"$B/xz" $X \
        -fno-stack-protector -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
        -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -c "$s" -o "$o"
    OBJS="$OBJS $o"
done
# DoomRR (src/mods/arcade/doom_port.c) carries its program inside the library, so both are always of one build. It is a whole program, started beside the player
sh tools/doom_build.sh "$B/doom"; OBJS="$OBJS $B/doom/doom_blob.o"
$CC -shared -nostdlib -o "$B/$LIB" "$CB" $OBJS "$CE" \
    -L"$B/linklibs" -Wl,-rpath-link,"$B/linklibs" -lc -lpthread -lm -lgcc \
    -Wl,--hash-style=sysv -Wl,-soname,"$LIB" $DROP
# Everything runs as ARM code: the player is built so, and hooks jump into it so
sh tools/no_thumb.sh arm-linux-gnueabi-nm "$B/$LIB" || exit 1
# The table of names is for us alone, an eleventh of the file: it stays here, beside the library (addr2line for a crash in a log), and everything from
# here on, the tests too, has the library as it goes to the player.
cp "$B/$LIB" "$B/$LIB.names"; arm-linux-gnueabi-strip "$B/$LIB"
# Nothing of ours may be exported into rbp's symbol namespace.
EXP=$(arm-linux-gnueabi-objdump -T "$B/$LIB" | awk '$2 ~ /g/ && !/UND/ {print $NF}' | grep -v -E '^(_init|_fini|__bss_start|_edata|_end)$' || true)
[ -z "$EXP" ] || { echo "EXPORTED SYMBOLS (must be none): $EXP"; exit 1; }
# The test-only timing hooks (-DXRR_JUMP_BENCH, tests' extendrr_jump_bench.so) must never reach the device library.
if grep -q -a 'xrr_jump_bench\|xrr_fault_\|xrr_stand_' "$B/$LIB"; then echo "TEST HOOKS IN THE DEVICE LIBRARY"; exit 1; fi

# Check required imports and versions against the device runtime. The dynamic
# linker provides __tls_get_addr for the XZ sources' thread-local state.
arm-linux-gnueabi-objdump -T "$B/$LIB" > "$B/imports.txt"
# Known without the player's own libraries too: the headers of today turn stat(), clock_gettime(), ioctl() ... into names that end so
if grep 'time64' "$B/imports.txt"; then echo "TIME64: the player's glibc 2.13 has none of these. See xrr_now_ms() and size_of() in fingerprint.c"; exit 1; fi
for f in $RR_LIBS; do
    arm-linux-gnueabi-objdump -T "$B/linklibs/$f" > "$B/$f.symbols"
done
awk '
    FILENAME != ARGV[ARGC - 1] && $2 ~ /^[gw]$/ && $0 !~ /\*UND\*/ {
        any[$NF] = 1
        version[$NF, $(NF - 1)] = 1
    }
    FILENAME == ARGV[ARGC - 1] && /\*UND\*/ && $2 != "w" {
        required = $(NF - 1)
        gsub(/[()]/, "", required)
        if (!(required == "Base" ? $NF in any : ($NF, required) in version)) {
            print "IMPORT NOT ON DEVICE: " $NF " (" required ")"
            failed = 1
        }
    }
    END { exit failed }
' "$B/"*.symbols "$B/imports.txt"
echo "imports: all present in device glibc and dynamic linker"

# 2a. Color FX DSP tests under qemu (same CPU flags as the library).
# These tests need no player beside them, so they run BESIDE the harness modes, on a processor of their own, and not before them (cfx_test alone takes over
# 6 minutes). Each is a function here; what it says and its exit code are read after the modes. None is left out: a failure stops the build as before.
units=''
U=$B/units; mkdir -p "$U"
unit_cfx() {
$CC $FPU -O2 -Wall -Wextra -o "$U/cfx_test" tests/cfx_test.c -lm
(cd "$U" && qemu-arm-static -L "$ARM_SYSROOT" ./cfx_test > cfx_result.txt 2>&1) \
    || { cat "$U/cfx_result.txt"; exit 1; }
grep -q 'RESULT ALL_PASS' "$U/cfx_result.txt"
echo "cfx_test: ALL_PASS ($(grep -c '^PASS' "$U/cfx_result.txt") checks)"
}
# 2a1. noise riser DSP (src/mods/riser) under qemu.
unit_riser() {
$CC $FPU -O2 -Wall -Wextra -o "$U/riser_test" tests/riser_test.c -lm
(cd "$U" && qemu-arm-static -L "$ARM_SYSROOT" ./riser_test > riser_result.txt 2>&1) \
    || { cat "$U/riser_result.txt"; exit 1; }
grep -q 'RESULT ALL_PASS' "$U/riser_result.txt"
echo "riser_test: ALL_PASS ($(grep -c '^PASS' "$U/riser_result.txt") checks)"
}
unit_loader() {
sh tests/loader_logdir_test.sh > "$U/loader_logdir.txt" 2>&1 || { cat "$U/loader_logdir.txt"; echo "loader_logdir_test FAILED"; exit 1; }
echo "loader_logdir_test: ALL_PASS ($(grep -c '^PASS' "$U/loader_logdir.txt") checks)"
sh tests/loader_sync_test.sh > "$U/loader_sync.txt" 2>&1 || { cat "$U/loader_sync.txt"; echo "loader_sync_test FAILED"; exit 1; }
echo "loader_sync_test: ALL_PASS ($(grep -c '^PASS' "$U/loader_sync.txt") checks)"
sh tests/asleep_script_test.sh > "$U/asleep_script.txt" 2>&1 || { cat "$U/asleep_script.txt"; echo "asleep_script_test FAILED"; exit 1; }
echo "asleep_script_test: ALL_PASS ($(grep -c '^PASS' "$U/asleep_script.txt") checks)"
sh tests/loader_names_test.sh > "$U/loader_names.txt" 2>&1 || { cat "$U/loader_names.txt"; echo "loader_names_test FAILED"; exit 1; }
echo "loader_names_test: ALL_PASS ($(grep -c '^PASS' "$U/loader_names.txt") checks)"
sh tests/loader_probe_test.sh > "$U/loader_probe.txt" 2>&1 || { cat "$U/loader_probe.txt"; echo "loader_probe_test FAILED"; exit 1; }
echo "loader_probe_test: ALL_PASS ($(grep -c '^PASS' "$U/loader_probe.txt") checks)"
sh tests/loader_security_test.sh > "$U/loader_security.txt" 2>&1 || { cat "$U/loader_security.txt"; echo "loader_security_test FAILED"; exit 1; }
echo "loader_security_test: ALL_PASS ($(grep -c '^PASS' "$U/loader_security.txt") checks)"

}
# 2a1. CDJ View's renderer (src/mods/cdjview), tested on its own under qemu.
unit_cdjview() {
$CC $FPU -O2 -Wall -Wextra -DCDJV_GUARD -I"$B/xz" -o "$U/cdjview_test" tests/cdjview_test.c src/platform/stocktext.c src/mods/cdjview/cdjview_gfx.c src/mods/cdjview/cdjview_inter.c \
    src/mods/cdjview/cdjview_lane.c src/mods/cdjview/cdjview_zoom.c src/mods/cdjview/cdjview_upright.c src/mods/cdjview/cdjview_plan.c src/mods/cdjview/cdjview_over.c src/mods/cdjview/cdjview_ahead.c src/mods/cdjview/cdjview_phrases.c src/mods/cdjview/cdjview_phase.c src/mods/cdjview/cdjview_classic.c src/mods/cdjview/cdjview_foot.c src/mods/cdjview/cdjview_draw.c "$B/xz/ui/layered_wave.c" -lm
(cd "$U" && qemu-arm-static -L "$ARM_SYSROOT" ./cdjview_test 200 > cdjview_result.txt 2>&1) \
    || { cat "$U/cdjview_result.txt"; exit 1; }
grep -q 'RESULT ALL_PASS' "$U/cdjview_result.txt"
echo "cdjview_test: ALL_PASS ($(grep -c '^PASS' "$U/cdjview_result.txt") checks)"

}
# 2a2. d30 stems page cache (bank lookup + cache, real FLAC pages from ffmpeg) under qemu.
unit_stemcache() {
$CC $FPU -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-result -include src/core/compat_time.h -DSTC_BEHIND=4 -DSTC_AHEAD=7 -o "$U/stemcache_test" \
    tests/stemcache_test.c src/mods/stems/stembank.c src/mods/stems/stemcache.c src/platform/media.c third_party/dr_libs/dr_flac_impl.c -lm -lpthread 2> "$U/stemcache_cc.txt" || { cat "$U/stemcache_cc.txt"; exit 1; }
(cd "$U" && qemu-arm-static -L "$ARM_SYSROOT" ./stemcache_test > stemcache_result.txt 2>&1) \
    || { cat "$U/stemcache_result.txt"; exit 1; }
grep -q 'RESULT ALL_PASS' "$U/stemcache_result.txt"
echo "stemcache_test: ALL_PASS ($(grep -c '^PASS' "$U/stemcache_result.txt") checks)"

}
# 2a3. d30 stems mix (manifest headroom, the mix in getStreamAt, source kinds; host lame + ffmpeg) under qemu.
unit_stemmix() {
$CC $FPU -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-result -include src/core/compat_time.h -o "$U/stemmix_test" \
    tests/stemmix_test.c src/mods/stems/stembank.c src/mods/stems/stemcache.c src/mods/stems/stemmix.c src/mods/stems/stemsrc.c src/platform/media.c third_party/dr_libs/dr_flac_impl.c -lm -lpthread 2> "$U/stemmix_cc.txt" || { cat "$U/stemmix_cc.txt"; exit 1; }
(cd "$U" && qemu-arm-static -L "$ARM_SYSROOT" ./stemmix_test > stemmix_result.txt 2>&1) \
    || { cat "$U/stemmix_result.txt"; exit 1; }
grep -q 'RESULT ALL_PASS' "$U/stemmix_result.txt"
echo "stemmix_test: ALL_PASS ($(grep -c '^PASS' "$U/stemmix_result.txt") checks)"

}
# 2a4. d30 stems timing check (capture on the audio side, correlation with the full mix) under qemu.
unit_stemsync() {
$CC $FPU -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-result -include src/core/compat_time.h -DSTC_BEHIND=4 -DSTC_AHEAD=7 -o "$U/stemsync_test" \
    tests/stemsync_test.c src/mods/stems/stembank.c src/mods/stems/stemcache.c src/mods/stems/stemmix.c src/mods/stems/stemsync.c src/platform/media.c third_party/dr_libs/dr_flac_impl.c -lm -lpthread 2> "$U/stemsync_cc.txt" || { cat "$U/stemsync_cc.txt"; exit 1; }
(cd "$U" && qemu-arm-static -L "$ARM_SYSROOT" ./stemsync_test > stemsync_result.txt 2>&1) \
    || { cat "$U/stemsync_result.txt"; exit 1; }
grep -q 'RESULT ALL_PASS' "$U/stemsync_result.txt"
echo "stemsync_test: ALL_PASS ($(grep -c '^PASS' "$U/stemsync_result.txt") checks)"

}
# 2a5. The Original look of the MODS menu draws the first release's pixels (tests/look_test.c).
unit_look() {
CC="$CC $FPU" CFLAGS=-O2 RUN="qemu-arm-static -L $ARM_SYSROOT" sh tests/look_test.sh "$B/xz" > "$U/look_original.txt" 2>&1 \
    && cmp tests/look_original.txt "$U/look_original.txt" \
    || { diff tests/look_original.txt "$U/look_original.txt"; echo "look_test FAILED"; exit 1; }
echo "look_test: ALL_PASS ($(grep -c pictures "$U/look_original.txt") groups of pictures)"
}
[ -n "${BENCH_MODES:-}" ] || units="cfx riser loader cdjview stemcache stemmix stemsync look"      # BENCH_MODES="start home": only these harness modes, without the unit tests (tools/docker_test.sh)
unit() { set +e; (set -e; "unit_$1") > "$U/$1.log" 2>&1; echo $? > "$U/$1.rc"; set -e; }      # never behind "||" or in an "if": the shell would then forget its set -e

# FLAC fixtures for the bench (ffmpeg on the build host)
ffmpeg -loglevel error -y -f lavfi -i "aevalsrc=0.5*sin(2*PI*440*t)|0.25*sin(2*PI*1000*t):s=44100:d=3" -sample_fmt s16 -metadata title="Test Title ä" -metadata artist="Some Artist" -metadata album="An Album" -metadata genre="Techno" -c:a flac "$B/test/t44.flac"
ffmpeg -loglevel error -y -f lavfi -i "aevalsrc=0.5*sin(2*PI*440*t)+0.3*sin(2*PI*30000*t)|0.5*sin(2*PI*440*t):s=96000:d=3" -sample_fmt s32 -c:a flac -bits_per_raw_sample 24 "$B/test/t96.flac"
ffmpeg -loglevel error -y -f lavfi -i "aevalsrc=0.6*sin(2*PI*700*t):s=48000:d=3" -sample_fmt s16 -c:a flac "$B/test/t48m.flac"
ffmpeg -loglevel error -y -f lavfi -i "aevalsrc=0.1*sin(2*PI*440*t):s=44100:d=1" "$B/test/t44.wav"
printf 'fLaC but not really' > "$B/test/notreally.flac"

# 2b. Test bench under qemu (fixed rbp addresses emulated; no device needed).
$CC $FPU -O1 -w -DXRR_LIB=\"$LIB\" -DXRR_VER=\"$VER\" -o "$B/test/harness" tests/harness.c -ldl -lm -Wl,-Ttext-segment=0x40000000 -Wl,--export-dynamic-symbol=ioctl -Wl,--export-dynamic-symbol=read -Wl,--export-dynamic-symbol=syscall
# A stand-in with the name of the player's library for the graphics chip, each function where that has it (tests/fake_g2d_arm.S). Never packaged
$CC $FPU -O2 -s -shared -fPIC -nostartfiles -Wl,-Ttext=0x1800 -Wl,-z,noseparate-code -Wl,-soname,libg2d.so.0.8 -o "$B/test/libg2d.so.0.8" tests/fake_g2d_arm.S tests/fake_g2d.c -lpthread
cp "$B/$LIB" "$B/$LIB.names" "$B/test/"
# 2c. ExtendRR asleep: the watcher and the program that waits (docs in src/loader/asleep.c). Built and tested; not on any stick yet.
sh tools/asleep_build.sh "$B/asleep" > "$B/asleep.txt" 2>&1 || { cat "$B/asleep.txt"; exit 1; }
cp "$B/asleep/extendrr_asleep.so" "$B/test/"
if [ -n "${BENCH_MODES:-}" ]; then
    echo "NOT RUN: default harness and unit tests (selected BENCH_MODES)" | tee "$B/test/harness_result.txt"
else
    (cd "$B/test" && qemu-arm-static -L "$ARM_SYSROOT" ./harness > harness_result.txt 2>&1) \
        || { cat "$B/test/harness_result.txt"; exit 1; }
    grep -q 'RESULT ALL_PASS' "$B/test/harness_result.txt"
    echo "harness: ALL_PASS ($(grep -c '^PASS' "$B/test/harness_result.txt") checks)"
fi
# Timing checks use the same ARM module code with a harness-driven clock and sampler.
# This separate library is never packaged, and the device library above still has no exports.
for s in src/core/xrr_core.c src/mods/jump/*.c; do
    $CC $FPU -O2 $SMALL -fPIC -fvisibility=hidden -DXRR_JUMP_BENCH -I"$B/xz" \
        -fno-stack-protector -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
        -Wall -Wextra -Wno-unused-parameter -c "$s" -o "$B/$(basename "$s" .c)_bench.o"
done
BENCH_OBJS=""
for o in $OBJS; do
    case "$o" in "$B/xrr_core.o"|"$B"/jump*.o) o="${o%.o}_bench.o";; esac
    BENCH_OBJS="$BENCH_OBJS $o"
done
$CC -shared -nostdlib -o "$B/test/extendrr_jump_bench.so" "$CB" $BENCH_OBJS "$CE" \
    -L"$B/linklibs" -Wl,-rpath-link,"$B/linklibs" -lc -lpthread -lm -lgcc -Wl,--hash-style=sysv $DROP
# Faults to order in our own screens (tests/harness_safety.c), never in the device library either. Nothing is dropped here: only the test calls xrr_fault_set
$CC $FPU -O2 $SMALL -fPIC -fvisibility=hidden -DXRR_FAULTS -fno-stack-protector -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -Wall -Wextra -c src/core/xrr_guard.c -o "$B/xrr_guard_faults.o"
$CC -shared -nostdlib -o "$B/test/extendrr_faults.so" "$CB" $(for o in $OBJS; do [ "$o" = "$B/xrr_guard.o" ] && o="$B/xrr_guard_faults.o"; echo "$o"; done) "$CE" \
    -L"$B/linklibs" -Wl,-rpath-link,"$B/linklibs" -lc -lpthread -lm -lgcc -Wl,--hash-style=sysv
# Run the long replays beside the other modes. They use a simulated clock by default.
MODES="fast_load fast_load_refused mtlight_refused pagelights pagelights_refused asleep asleep_held trim trim_show pairs pairs_deck3 pairs_random soundguard tips tips_refused catch catch_refused onepress onepress_fx sections warn warn_refused fx fx_spin fx_spin_rrfxoff fx_decks fx_refused fx_nomem fxchain fxchain_refused fxchain_nomem riser riser_refused reverbrest reverbrest_refused sleep sleep_refused sleep_power lizard lizard_nofile lizard_badfile lizard_words lizard_together lizard_fx samples samples_nofolder samples_words samples_fx movies movies_nofile movies_refused movies_keep clip clip_nofile clip_words rickroll rickroll_refused riser_eqlow knobs joglog joglog_refused jogadjust jogadjust_refused jogadjust_menu pmwatch pmwatch_refused injaudit gfxtest gfxtest_all gfxtest_refused vjchip vjchip_refused vjchip_hang gfxtest_slow gfxtest_hang jump_replay2 jump_replay3 mixer mixer_refused mixer_badtab mixer_badword mixer_badiso mixer_profile param param_refused rrfx_off rrfx_refused ledtest ledtest_refused banks observe menu menu_refused wave wave_refused wave3 fxeq keys keys_camelot keys_openkey beatx beatx_refused flac browse fb1 cpu menu_pm_refused slipprobe slipprobe_refused slip slip_refused deck fxtime fxtime_refused splash splash_film splash_film_t splash_blocks splash_blocks_t splash_stock splash_stock_t splash_film_l splash_stock_l splash_key_l splash_film_p splash_plug splash_plug_box splash_plug_stay splash_plug_both splash_plug_menu splash_plug_busy splash_plug_spoke splash_plug_empty splash_plug_stands splash_plug_warn splash_hands_menu splash_hands_browse splash_hands_load splash_hands_play splash_key splash_switch splash_noplane splash_nomem splash_late splash_hang stems stems_refused stemsbank stemsctl stemspage stemsbank_probe screen screen_refused wave3x wave3i prof jump jump_timing jump_refused jump_far_refused jump_far_direct jump_replay keys_deck keys_live_off stems_led_refused cdjview cdjview_refused cdjview_blind cdjview_hands cdjview_nomix views views_refused tempo tempo_live tempo_off tempo_bad tempo_table tempo_refused tempo_late mixes mixes_refused songlist songlist_refused songlist_early galaxy galaxy_rows galaxy_off taglist taglist_again practice practice_off practice_refused practice_panel observe_release visual visual_refused visual_hands visual_old visual_line arcade arcade_doom safety_net safety_falls safety_ends demo shift home home_refused both rest rest_refused screenrest screenrest_waves screenrest_refused screenrest_falls headroom headroom_refused headroom_tour setlist setlist_refused bars bars_off bars_refused launch launch_off launch_refused radio radio_refused glide glide_ends glide_refused padlights padlights_alone padlights_stems padlights_refused autoplay autoplay_refused browse_ap decktest decktest_faults deckdemo decktest_refused acue acue_refused songstart songstart_refused gate gate_refused protect protect_refused fade fade_refused automix automix_byhand automix_sync automix_sync_refused automix_refused automix_stacked automix_double automix_vj tguard tguard_refused listen listen_refused keep keep_refused playerset playerset_refused playerset_refused2 leaveout_1of4 leaveout_2of4 leaveout_3of4 leaveout_4of4 leaveout_mix testmode start start_refused keyrule buttons setups start_rest telemetry telemetry_keys telemetry_refused fullcheck fullcheck_ends fullcheck_refused fullcheck_noplane preflight preflight_refused trackmem trackmem_refused look_inside look_inside_refused terminal terminal_refused monitor monitor_refused testpage testpage_profile testpage_savings testpage_ends testpage_all testpage_nosound testpage_refused testsongs testsongs_more testleft testends deckc deckc_refused groove groove_refused groovefader groovecv deckc_wrap deckc_pads deckc_left deckc_four deckc_sides deckc_row deckc_view deckc_vj deckc_wheel deckgive deckgive_refused"   # modules stay independent
[ -z "${BENCH_MODES:-}" ] || MODES=$BENCH_MODES
# d30 step 11: the modes run side by side (BENCH_JOBS at a time), each with its own /dev/shm and its own copy of the test folder (tools/bench_mode.sh);
# results print in list order. BENCH_JOBS=1, or a host without unshare / mount rights, runs them one after another as before.
# The library pins its work to processor 1 of the player's two. Side by side all of them would mean the same one and starve each other, so every mode gets a
# pair of processors, and "processor 1" is the second of its pair (tests/harness_deckwrap.c). BENCH_PAIRS=0: no pairs, as before.
cpus=$(awk '/^Cpus_allowed_list/ { n = split($2, a, ","); for (i = 1; i <= n; i++) { m = split(a[i], r, "-"); for (c = r[1]; c <= r[m]; c++) printf "%d ", c } }' /proc/self/status 2>/dev/null || true)
set -- $cpus; own=                                # own: the processor for the unit tests, the last one when there is one to spare
if [ "${BENCH_PAIRS:-}" = 0 ] || [ $# -lt 4 ] || ! command -v taskset >/dev/null || ! echo x | xargs --process-slot-var=BENCH_LANE -n 1 true 2>/dev/null; then BENCH_PAIRS=
else BENCH_PAIRS=; while [ $# -ge 2 ]; do BENCH_PAIRS="$BENCH_PAIRS $1,$2"; shift 2; done; own=${1:-}
    if [ -z "$own" ] && [ -n "$units" ]; then own=${BENCH_PAIRS##* }; BENCH_PAIRS=${BENCH_PAIRS% *}; fi; fi
export BENCH_PAIRS
mb=$(awk '/^MemTotal/ { print int($2 / 1024) }' /proc/meminfo 2>/dev/null || echo 2000); box=$(cat /sys/fs/cgroup/memory.max 2>/dev/null || echo max)
case $box in ''|*[!0-9]*) ;; *) [ "$((box / 1048576))" -ge "$mb" ] || mb=$((box / 1048576)) ;; esac
J=$((mb / 400)); n=$(($(echo $BENCH_PAIRS | wc -w) * 3)); [ "$n" -gt 0 ] || n=4      # 400 MB for each, and at most three on a pair: most of them wait for a song to play
[ "$J" -le "$n" ] || J=$n; [ "$J" -ge 1 ] || J=1
J=${BENCH_JOBS:-$J}
all=$MODES; kept=                                 # a mode is kept only when nothing it runs with has changed by a byte
if [ -n "${BENCH_RESUME:-}" ]; then
    with=$({ qemu-arm-static --version; (cd "$B/test" && find . -maxdepth 1 -type f ! -name 'harness_*' | LC_ALL=C sort | xargs sha256sum); (cd "$ARM_SYSROOT" && find . -name '*.so*' -type f | LC_ALL=C sort | xargs sha256sum); cat tools/bench_mode.sh; } | sha256sum | cut -c1-64)
    MODES=; for m in $all; do if [ "$m" != arcade_doom_play ] && [ -s "$BENCH_RESUME/$with.$m" ]; then kept="$kept $m"; echo "harness $m: kept, it passed with the same bytes at $(cat "$BENCH_RESUME/$with.$m")"; else MODES="$MODES $m"; fi; done
fi
red=                                              # what failed. It goes on to the end, so one run names all of them
# shellcheck disable=SC2086
(read -r me rest < /proc/self/stat; [ -z "$own" ] || taskset -pc "$own" "$me" >/dev/null; for u in $units; do unit "$u"; done) & units_pid=$!
if [ "$J" -gt 1 ] && unshare -m sh -c 'mount -t tmpfs tmpfs /dev/shm' 2>/dev/null; then
    rm -f "$B"/test/harness_*.rc
    echo "harness: $(echo $MODES | wc -w) modes, $J side by side$([ -z "$BENCH_PAIRS" ] || echo ", pairs of processors:$BENCH_PAIRS")"
    # the long ones start first, or one of them would still run alone at the end
    long=; rest=; for m in $MODES; do case $m in pairs_deck3|deckc*|groove|groovecv) long="$long $m" ;; *) rest="$rest $m" ;; esac; done
    printf '%s\n' $long $rest | xargs -r -P "$J" $([ -z "$BENCH_PAIRS" ] || echo --process-slot-var=BENCH_LANE) -n 1 sh tools/bench_mode.sh "$B/test" "$ARM_SYSROOT"
    wait "$units_pid" || true; units_pid=         # what runs again now runs alone. Waiting twice for one process is an error in sh, and would end this script here
    for m in $MODES; do
        alone=
        if [ "$(cat "$B/test/harness_$m.rc" 2>/dev/null)" != 0 ]; then
            echo "harness $m: failed beside the others (exit $(cat "$B/test/harness_$m.rc" 2>/dev/null || echo none)), once more alone: $(grep -m 1 '^FAIL' "$B/test/harness_$m.txt" | cut -c1-150)"
            cp "$B/test/harness_$m.txt" "$B/test/harness_$m.first.txt" 2>/dev/null || true
            sh tools/bench_mode.sh "$B/test" "$ARM_SYSROOT" "$m"; alone=", alone"
        fi
        [ "$(cat "$B/test/harness_$m.rc" 2>/dev/null)" = 0 ] || { cat "$B/test/harness_$m.txt" 2>/dev/null || true; echo "harness $m: FAILED"; red="$red $m"; continue; }
        echo "harness $m: ALL_PASS ($(grep -c '^PASS' "$B/test/harness_$m.txt") checks)$alone, $(cat "$B/test/harness_$m.took" 2>/dev/null)"
        [ -z "${BENCH_RESUME:-}" ] || date '+%Y-%m-%d %H:%M' > "$BENCH_RESUME/$with.$m"
    done
else
    for m in $MODES; do
        (cd "$B/test" && qemu-arm-static -L "$ARM_SYSROOT" ./harness $m > harness_$m.txt 2>&1) \
            || { cat "$B/test/harness_$m.txt"; echo "harness $m: FAILED"; red="$red $m"; continue; }
        echo "harness $m: ALL_PASS ($(grep -c '^PASS' "$B/test/harness_$m.txt") checks)"
    done
fi
[ -z "$units_pid" ] || wait "$units_pid" || true      # the .rc files say how they ended
for u in $units; do
    [ "$(cat "$U/$u.rc" 2>/dev/null)" = 0 ] || { echo "unit test $u: failed beside the others, once more alone"; unit "$u"; }
    cat "$U/$u.log"
    # a library whose unit tests failed is not left under its name: nothing after this may take it
    [ "$(cat "$U/$u.rc")" = 0 ] || { [ ! -f "$B/$LIB" ] || mv "$B/$LIB" "$B/$LIB.failed"; rm -f "$B"/test/harness_*.rc; echo "unit test $u: FAILED"; red="$red unit:$u"; }
done
[ -z "$red" ] || { echo "RED:$red"; exit 1; }

# 3. The injector (fully static).
for w in RBP_SHA1 LIBDL_SHA1; do      # the loader and the injector have to mean the same player
    [ -n "$(sed -n "s/^$w=//p" src/loader/autoexec.in.sh)" ] && grep -q "^#define $w \"$(sed -n "s/^$w=//p" src/loader/autoexec.in.sh)\"" src/loader/rbp_inject.c || { echo "$w differs between autoexec.in.sh and rbp_inject.c"; exit 1; }
done
grep -q "^#define IA_LIBDL_SHA1 \"$(sed -n 's/^LIBDL_SHA1=//p' src/loader/autoexec.in.sh)\"" src/mods/injaudit/injaudit.h || { echo "the audit means another libdl than the loader"; exit 1; }
$CC -static -O2 -Wall -o "$B/rbp_inject" src/loader/rbp_inject.c
INJ=$(sha1sum "$B/rbp_inject" | cut -d' ' -f1)
echo "rbp_inject $INJ"

if [ "${BENCH_ONLY:-0}" = 1 ]; then
    echo "BENCH_ONLY: stopped before autoexec.bin; the library is not a device build unless RR_RUNTIME is the unit's"
    exit 0
fi

# 4. Install script with the real SHA1s, then the encrypted autoexec.bin.
UIL=$(sha1sum "$B/$LIB" | cut -d' ' -f1)
sed -e "s/@INJECTOR_SHA1@/$INJ/" -e "s/@UILIB_SHA1@/$UIL/" -e "s/@VER@/$VER/g" -e "s/@BUILD@/$BUILD/" \
    src/loader/autoexec.in.sh > "$B/autoexec.sh"
sh -n "$B/autoexec.sh"
python3 -I tools/pack_autoexec.py --key "$RR_KEY" ${RR_UPD:+--check-updater "$RR_UPD"} \
    --script "$B/autoexec.sh" --injector "$B/rbp_inject" --library "$B/$LIB" \
    --out "$B/autoexec.bin"
cp config/ExtendRR.txt "$B/"
(cd "$B" && sha1sum "$LIB" rbp_inject autoexec.sh autoexec.bin)
