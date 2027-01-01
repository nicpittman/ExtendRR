#!/bin/sh
# ExtendRR @VER@ for Pioneer XDJ-RR firmware 1.08.
# Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR). GPL-3.0-or-later.
#
# The XDJ-RR runs this script from an inserted USB stick (autoexec.bin). It
# loads the ExtendRR library into the RUNNING player process (rbp) with
# rbp_inject, once per boot. Which modules run is set in ExtendRR.txt on the
# stick, or in RRMODS.txt, its name before; with neither nothing happens at all.
#
# Safety: RAM-only. Nothing is written to flash. rbp is never killed or
# restarted. Every input is identity-checked (rbp, libdl, injector, library
# SHA1) before anything is touched; each module patches rbp's in-RAM tables
# only after checking its stock values (all-or-nothing per module).
# Anything unexpected => nothing is changed. A power-off returns to stock.
#
# On any player that is not an XDJ-RR with firmware 1.08 this stick does NOTHING: not a file, not a name, not a line in a
# log, nothing in its memory. So the checksums of the player's program and of the library we call come first, and until
# both are right this script only reads. (Owner's rule, 26 December 2026.)
# While this script runs, the player does not know yet that the stick is there (udev starts it before it reports the
# stick), so nothing in here may wait without an end.
#
# Every insert (including the first) also:
#   - copies ExtendRR.txt (cleaned up) to RAM, so changed settings take effect
#     (colorfx and debug at once; rrfx on/off only at the next power-on);
#   - passes rrfx_select (1-8 or a Beat FX name), if set, as a selection;
#   - copies the library's log back to the stick (ExtendRR_LOG/attempt-N/); on a re-insert
#     8 s later, in one write (d30 step 13).

# Whoever starts us: our own tools, no settings of the dynamic linker, our files closed to others.
PATH=/usr/sbin:/usr/bin:/sbin:/bin
export PATH
unset IFS CDPATH ENV BASH_ENV LD_PRELOAD LD_LIBRARY_PATH LD_AUDIT LD_DEBUG RBP_INJECT_DRYRUN 2>/dev/null
LC_ALL=C; export LC_ALL
umask 077

# How long the way to the first picture takes, step by step: the kernel's clock, read without starting a program. TIMES in the log. Only reads.
TIMES=; T_BEGIN=
stamp() { read -r t_now t_rest < /proc/uptime && TIMES="$TIMES $1=$t_now" && T_BEGIN=${T_BEGIN:-$t_now}; } 2>/dev/null
stamp begin

usb="$1"
VER=@VER@
BUILD=@BUILD@
SHM=/dev/shm
RAM=/dev/shm/extendrr
ROOT_UID=0                                      # the player runs this as root; the tests put their own number here
RBP=/root/pdj/rbp
RBP_SHA1=5501b31257262756ce8c64bf3b08e0ea6d61ccce
LIBDL=/lib/libdl.so.2
LIBDL_SHA1=700c14efe86238f6cd1dcb1fa969e9f78b32e824
INJECTOR_SRC=/mnt/iso/rbp_inject
INJECTOR=$RAM/rbp_inject
INJECTOR_SHA1=@INJECTOR_SHA1@
LIBNAME=extendrr_$BUILD.so
UILIB_SRC=/mnt/iso/$LIBNAME.gz
UILIB=$RAM/$LIBNAME
UILIB_SHA1=@UILIB_SHA1@
STORAGE_SRC=/mnt/iso/storage_look
STORAGE_SHA1=@STORAGE_SHA1@                     # stays as it is here in every public package: the program is not in them (storage_look.c or the private kernel_chip)
UILOG=$RAM/extendrr.log
CFG=$RAM/config
REQ=$RAM/rrfx_req
SETTINGS_MAX_BYTES=131072                       # the shipped ExtendRR.txt has about 46,000. More is no settings file: refused, not cut in the middle of a line
MARK=/dev/shm/rrmods-$BUILD-applied             # keeps the old name: a stick with an older version looks for rrmods-*-applied and then stops
AMARK=/dev/shm/rrmods-asleep-applied            # ExtendRR waits for both SHIFT keys on this player (autoexec_asleep.in.sh): first come, first served

case "$usb" in
    */../*|*/..) exit 0 ;;
    /media/usb[0-9]/*) ;;
    *) exit 0 ;;
esac
[ -d "$usb" ] || exit 0
TXT=ExtendRR.txt; [ -f "$usb/$TXT" ] || TXT=RRMODX.txt; [ -f "$usb/$TXT" ] || TXT=RRMODS.txt      # OLD_NAME: a stick from before the new name
[ -f "$usb/$TXT" ] && [ ! -L "$usb/$TXT" ] || exit 0                    # not armed: leave no trace
sha1_of() { s=$(sha1sum "$1" 2>/dev/null) || return 1; echo "${s%% *}"; }
# Another player, another firmware, or no way to tell: leave no trace. Nothing above this line may write anything, anywhere.
[ "$(sha1_of "$RBP")" = "$RBP_SHA1" ] && [ "$(sha1_of "$LIBDL")" = "$LIBDL_SHA1" ] || exit 0
stamp player_known

out="$usb/ExtendRR_LOG"
# d35: with attempt-1 ... attempt-100 all there, mkdir failed and
# nothing loaded. Now the full set moves into ExtendRR_LOG/old-K/ (nothing deleted, all inside our own
# folder) and the count starts again at 1. If no folder can be made at all, the log goes to RAM and
# the mods still load. --- logdir begin (tests/loader_logdir_test.sh) ---
newdir() {
    [ -d "$out" ] || mkdir "$out" 2>/dev/null || return 1      # never with -p: with the stick just pulled that makes its folder anew, in the RAM of the player
    n=1
    while [ -e "$out/attempt-$n" ] && [ "$n" -lt 100 ]; do n=$((n + 1)); done
    if [ -e "$out/attempt-$n" ]; then
        k=1
        while [ -e "$out/old-$k" ]; do k=$((k + 1)); done
        mkdir "$out/old-$k" 2>/dev/null && mv "$out"/attempt-* "$out/old-$k/" 2>/dev/null
        n=1
    fi
    dir="$out/attempt-$n"
    mkdir "$dir" 2>/dev/null
}
# --- logdir end ---
# This is the right player. Before our own log is open: why nothing happens goes to the stick and nowhere else. Not when something of ours was
# loaded since power-on: then the player is just mounting the stick, and nothing writes to it (d30 step 13, below).
early_refuse() {
    for f in "$SHM"/rrmods-*-applied; do [ -e "$f" ] && exit 0; done
    [ -e "$out" ] || [ ! -d "$usb/RRMODX_LOG" ] || out="$usb/RRMODX_LOG"      # OLD_NAME: not a new folder beside the old one, or the old one never gets the new name
    newdir && { echo "EXTENDRR=$VER BUILD=$BUILD"; echo "USB=$usb"; echo "UPTIME=$(cut -d' ' -f1 /proc/uptime 2>/dev/null)"; echo "RESULT=$1"; } > "$dir/log.txt" && sync
    exit 0
}
# state and start time (clock ticks since power-on) of a process: its number alone can be another program's later
proc_of() {
    P_STATE=; P_START=
    p_all=$(cat "/proc/$1/stat" 2>/dev/null) || return 1
    set -- ${p_all##*') '}                      # after the name, which may have spaces and brackets in it
    [ $# -ge 20 ] || return 1
    P_STATE=$1; shift 19; P_START=$1
}

old=$(pidof rbp 2>/dev/null)
count=0
for p in $old; do count=$((count + 1)); done
[ "$count" -eq 1 ] || early_refuse "RBP_PID_COUNT_REFUSED_$count"
case "$old" in *[!0-9]*|0|1) early_refuse RBP_PID_REFUSED ;; esac
[ "$(readlink "/proc/$old/exe" 2>/dev/null)" = "$RBP" ] || early_refuse RBP_EXE_REFUSED
proc_of "$old" || early_refuse RBP_PROC_REFUSED
RBP_START=$P_START; RBP_STATE=$P_STATE

# Our folder in RAM is a real one, root's, closed to others: a link or somebody else's folder is refused.
owner_ok() { set -- $(ls -ldn "$1" 2>/dev/null); [ "$3" = "$ROOT_UID" ]; }
[ -d "$RAM" ] || mkdir "$RAM" 2>/dev/null
[ -d "$RAM" ] && [ ! -L "$RAM" ] && owner_ok "$RAM" && chmod 700 "$RAM" 2>/dev/null || early_refuse RAM_DIR_REFUSED

# One loader at a time: two sticks can come together, and udev starts us for each. The lock is one file, made in one step
# (ln), with the owner's pid AND start time in it. So a loader that died leaves nothing behind that blocks: its number is
# gone, or belongs to a program with another start time. Whoever finds a living loader leaves at once and never waits.
LOCK=$RAM/loader.lock
proc_of $$; ME="$$ ${P_START:-0}"
unlock() { [ "$(cat "$LOCK" 2>/dev/null)" = "$ME" ] && rm -f "$LOCK"; }
AHEAD=; ahead_done() { [ -z "$AHEAD" ] || wait "$AHEAD" 2>/dev/null; AHEAD=; }      # the program that reads ahead, further down
trap unlock 0
trap 'exit 1' 1 2 3 15                          # a trap without exit would let us go on without the lock
rm -f "$LOCK.$$"; echo "$ME" > "$LOCK.$$" 2>/dev/null
try=0
until ln "$LOCK.$$" "$LOCK" 2>/dev/null; do
    try=$((try + 1)); who=$(cat "$LOCK" 2>/dev/null)
    if [ $try -gt 3 ] || { proc_of "${who%% *}" && [ "$P_START" = "${who##* }" ]; }; then rm -f "$LOCK.$$"; early_refuse OTHER_LOADER_AT_WORK; fi
    mv -f "$LOCK" "$LOCK.old.$$" 2>/dev/null && { [ "$(cat "$LOCK.old.$$")" = "$who" ] || ln "$LOCK.old.$$" "$LOCK" 2>/dev/null; }      # a new owner's in that moment: back
    rm -f "$LOCK.old.$$"
done
rm -f "$LOCK.$$"
rm -f "$REQ" "$REQ.tmp"                         # a request that a dead loader left is not this stick's

# d30 step 13 (runs 8 and 9: E-8307 "no response" at re-inserts of the mod stick, never of the
# music stick): when the library is already loaded (a re-insert), nothing is written to the stick
# while the player mounts it. The lines go to RAM, and one copy with one sync runs DEFER_S seconds
# later in the background (the stick pulled by then: skipped; extendrr_log.txt is cumulative, the
# next insert carries it). The first insert (the injection) writes to the stick at once, and syncs at
# the points that matter after a crash (keep): right before the injector touches the
# player, right after it, when the player is seen alive, and at the end. Before, every line had its
# own sync (about 60 with the default settings, each waiting for the stick while rbp reads it too).
# Since test17 there is none at the start: until the injector runs nothing is done to the player, so only our own notes could be lost.
DEFER_S=8
DEFER=0
# Is another version of ours in the player since power-on? -> the reason to stop, or nothing. By its mark, by its library, or by our own mark with the
# checksum of another library in it: a private build made again under the same name. (An empty mark of ours says nothing: ExtendRR asleep makes that.)
other_build() {
    for f in /dev/shm/rrfx-v*-applied /dev/shm/rrmods-*-applied; do
        [ "$f" = "$AMARK" ] || [ "$f" = "$MARK" ] && continue
        { [ -e "$f" ] || [ -L "$f" ]; } && { echo OTHER_BUILD_ACTIVE_THIS_BOOT_REBOOT_FIRST; return; }
    done
    if grep -E 'rrfx_ui[0-9]*\.so|(rrmod[sx]|extendrr)_[A-Za-z0-9._-]+\.so' "/proc/$old/maps" 2>/dev/null | grep -vF extendrr_asleep.so | grep -qvF "$LIBNAME"; then
        echo OTHER_BUILD_LOADED_THIS_BOOT_REBOOT_FIRST; return
    fi
    [ -f "$MARK" ] && [ ! -L "$MARK" ] && [ -s "$MARK" ] && [ "$(head -c 40 "$MARK")" != "$UILIB_SHA1" ] && echo OTHER_BUILD_ACTIVE_THIS_BOOT_REBOOT_FIRST
}
grep -qF "extendrr_$BUILD.so" "/proc/$old/maps" 2>/dev/null && DEFER=1
[ -z "$(other_build)" ] || DEFER=1               # that one runs: this stick is only being mounted, so nothing is written to it now either
# The library takes longest to come from the stick (3 MB, decrypted on the way). So it is read once ahead, on the other processor, while this one writes
# the log and the settings; the copy further down then finds it in the kernel's memory. Nothing is taken from here: what counts is copied and summed there.
# It has ended before this script does: nobody of ours may still have a file open there, or it could not be taken down.
[ "$DEFER" = 1 ] || { trap 'ahead_done; unlock' 0; cat "$UILIB_SRC" > /dev/null 2>&1 & AHEAD=$!; }
# What we saved on this stick under the name before (RRMODX, December 2026: log, playlists, tag list, profiles, notes) gets the new one,      OLD_NAME
# once, with the first insert only. One step for each, nothing is copied or deleted, and what already has the new name is left alone.
if [ "$DEFER" = 0 ]; then for prev in RRMODX_LOG RRMODX_PROFILES RRMODX_NOTES.txt RRMODX_NOTES.old; do      # OLD_NAME
    now=ExtendRR${prev#RRMODX}; [ -e "$usb/$prev" ] && [ ! -e "$usb/$now" ] && mv "$usb/$prev" "$usb/$now" 2>/dev/null      # OLD_NAME
done; fi
# Which mount this stick is, for the copy that comes later: another stick may be in the same place by then.
mount_of() { awk -v m="$1" '$5 == m { id = $1 } END { print id }' /proc/self/mountinfo 2>/dev/null; }
MOUNT=; [ "$DEFER" = 1 ] && MOUNT=$(mount_of "$usb")

if [ "$DEFER" = 1 ]; then
    LOG="$RAM/attempt-$$.txt"; rm -f "$LOG"; : > "$LOG"
elif newdir; then
    LOG="$dir/log.txt"
else
    # d35: no log folder on the stick: log in RAM, still load
    LOG="$RAM/attempt-$$.txt"; rm -f "$LOG"; : > "$LOG"; dir="$RAM/nolog"
fi

log() { echo "$*" >> "$LOG"; }
say_times() { [ -z "$TIMES" ] || log "TIMES$TIMES"; TIMES=; }
keep() { [ "$DEFER" = 1 ] || sync; }         # everything logged so far survives a hang or a power cut
# d35: a screenshot or stem dump in RAM is copied once, then removed from RAM (only after the copy
# worked), so later attempt folders don't repeat it. Screenshots only here, where the library is not loaded: loaded, it writes
# them itself, as pictures (src/mods/browse/shot_file.c), and the copy later in the background leaves them to it.
copy_out() { [ -e "$UILOG" ] && cp "$UILOG" "$dir/extendrr_log.txt" 2>/dev/null; for s in "$RAM"/shot-*.raw "$RAM"/stem-*.s16le; do [ -e "$s" ] && cp "$s" "$dir/" 2>/dev/null && rm -f "$s"; done; }
fetch_uilog() { [ "$DEFER" = 1 ] && return 0; copy_out; sync; }
finish() {
    say_times; log "RESULT=$1"
    if [ "$DEFER" = 1 ]; then
        # d30 step 14 (run 10): the background job must hold nothing of the stick or of /mnt/iso
        # (a forked copy of this script kept its file and working folder open: the mount stayed
        # busy, the stick came back as a new sdX at every insert and ejecting blinked long). So it
        # is a separate script in RAM, started from / with exec (busybox sh marks its script file
        # close-on-exec).
        # It is started only when it was written whole, and it writes only to the stick it was made for.
        D="$RAM/xrr_defer.sh"
        rm -f "$D" "$D.tmp" 2>/dev/null
        cat > "$D.tmp" <<'DEFER_EOF' && [ ! -d "$D" ] && mv -f "$D.tmp" "$D" || { log "DEFER_WRITE=FAILED"; rm -f "$D.tmp"; exit 0; }
usb="$1"; LOG="$2"; RAM="$3"; UILOG="$4"; mid="$6"; out="$usb/ExtendRR_LOG"
same_stick() { [ -z "$mid" ] || [ "$(awk -v m="$usb" '$5 == m { id = $1 } END { print id }' /proc/self/mountinfo 2>/dev/null)" = "$mid" ]; }
sleep "$5"
same_stick || { rm -f "$LOG"; exit 0; }
old=""; for f in RRMODX.txt RRMODS.txt; do [ -f "$usb/$f" ] && old=1; done      # OLD_NAME
if { [ -f "$usb/ExtendRR.txt" ] || [ "$old" ]; } && { [ -d "$out" ] || mkdir "$out" 2>/dev/null; }; then
    n=1
    while [ -e "$out/attempt-$n" ] && [ "$n" -lt 100 ]; do n=$((n + 1)); done
    if [ -e "$out/attempt-$n" ]; then           # d35: all 100 used: move them to old-K, start at 1
        k=1
        while [ -e "$out/old-$k" ]; do k=$((k + 1)); done
        mkdir "$out/old-$k" 2>/dev/null && mv "$out"/attempt-* "$out/old-$k/" 2>/dev/null
        n=1
    fi
    dir="$out/attempt-$n"
    if mkdir "$dir" 2>/dev/null; then
        cp "$LOG" "$dir/log.txt" 2>/dev/null
        [ -e "$UILOG" ] && cp "$UILOG" "$dir/extendrr_log.txt" 2>/dev/null
        for s in "$RAM"/stem-*.s16le; do [ -e "$s" ] && cp "$s" "$dir/" 2>/dev/null && rm -f "$s"; done
        sync
    fi
fi
rm -f "$LOG"
DEFER_EOF
        ( cd / && exec sh "$D" "$usb" "$LOG" "$RAM" "$UILOG" "$DEFER_S" "$MOUNT" ) </dev/null >/dev/null 2>&1 &
        exit 0
    fi
    fetch_uilog; exit 0
}

# --- probe begin (tests/loader_probe_test.sh) ---
# Could ExtendRR ever be installed on the player? The facts that question needs, once per power-on, after the mods are in. It only reads: names,
# sizes, checksums, /proc and /sys. It opens nothing under /dev (so no fw_printenv either: that does), makes no file, changes nothing, and reads
# the contents of no file in the two folders that can be written but four fonts the player itself loads at every start. (Reading leaves no trace
# there: the player's kernel keeps no access times on UBIFS.) At most 40 lines, given back in one piece. Each part first looks at the clock: after
# PROBE_CS hundredths of a second no new one is begun. Left out: what belongs to this one player or to a person, so its network number, what is
# in the settings, and names of files that are not Pioneer's.
PROBE_CS=50
PROOT=                                          # the test puts its own folders here
pr_cs() { read -r t rest < "$PROOT/proc/uptime" && echo "${t%.*}${t#*.}"; }
pr_go() { now=$(pr_cs) && [ $((now - t0)) -lt "$PROBE_CS" ] && return 0; echo "STOPPED before $1: the time was up"; return 1; }
pr_val() { v=; read -r v < "$1"; [ -n "$v" ] || v=-; }         # the first line of a small file, without starting a program
pr_sums() { nice -n 19 sha1sum "$@" | awk '{ f = $2; sub(/^.*\/(root\/pdj|root\/gui|etc)\//, "", f); l = l " " f "=" substr($1, 1, 10); if (++n == 4) { print "sum" l; l = ""; n = 0 } } END { if (n) print "sum" l }'; }
probe() {
    t0=$(pr_cs); [ -n "$t0" ] || { echo "STOPPED: no clock"; return 0; }
    mac='s/\([0-9A-Fa-f][0-9A-Fa-f]:\)\{5\}[0-9A-Fa-f][0-9A-Fa-f]/-/g'
    # which kernel runs, what the boot program gave it, and which update was put in last
    pr_val "$PROOT/proc/version"; echo "kernel ${v%% (*} #${v##*#}"
    pr_val "$PROOT/proc/cmdline"; echo "start line $v" | sed -e 's/fec_mac=[^ ]*/fec_mac=-/' -e "$mac" | cut -c1-420
    # how much memory there is in all, and which processor (never its serial number): the emulator is set up after these two
    echo "machine $(grep -hE '^(MemTotal|Hardware|processor|CPU part|CPU variant|CPU revision|Features)' "$PROOT/proc/meminfo" "$PROOT/proc/cpuinfo" | tr -s ' \t' ' ' | tr '\n' ';' | cut -c1-300)"
    pr_val "$PROOT/tmp/smdj.rev"; r=$v; pr_val "$PROOT/tmp/smdj2.rev"; echo "release $r, parts $v"
    # where the player's program looks for programs and libraries, and whether anything that runs came out of the two folders that can be written
    pr_go "the running program" || return 0
    echo "looks in $(tr '\000' '\n' < "$PROOT/proc/$1/environ" | grep -E '^(PATH|HOME|LD_[A-Z_]+|DFBARGS|EDB_BIN)=' | sort | tr '\n' ' ')folder $(readlink "$PROOT/proc/$1/cwd")"
    echo "in memory from settings or gui: $(grep -hE '/root/(settings|gui)/' "$PROOT"/proc/[0-9]*/maps | awk '{ n++; if ($2 ~ /x/) x++ } END { print n + 0 " pieces, " x + 0 " of them program code" }')"
    # the two parts in use, as the kernel sees them: worn or bad places, room, a write that was cut off
    pr_go UBI || return 0
    echo "UBI there: $(ls "$PROOT/sys/class/ubi" | tr '\n' ' ')"
    for u in 6 10; do
        d=$PROOT/sys/class/ubi/ubi$u; l="UBI ubi$u"
        for f in mtd_num total_eraseblocks avail_eraseblocks bad_peb_count reserved_for_bad max_ec eraseblock_size min_io_size; do pr_val "$d/$f"; l="$l $f=$v"; done
        for f in name type reserved_ebs data_bytes upd_marker corrupted; do pr_val "${d}_0/$f"; l="$l $f=$v"; done
        echo "$l"
    done
    # the parts below them: may the kernel write to them at all (0x400 in the flags), and the sizes a write would have to keep to
    l=MTD; for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do pr_val "$PROOT/sys/class/mtd/mtd$i/flags"; l="$l $i:$v"; done; echo "$l flags"
    l="MTD mtd7"; for f in name type size erasesize writesize subpagesize oobsize bad_blocks; do pr_val "$PROOT/sys/class/mtd/mtd7/$f"; l="$l $f=$v"; done; echo "$l"
    # what the kernel said about bad places while it started
    pr_go "the kernel's words" || return 0
    { cat "$PROOT/var/log/messages" || dmesg; } | grep -iE 'nand|ubi|mtd|eraseblock' | grep -iE 'bad|corrupt|error|recover|device:' | sed -e 's/^.*kernel: //' -e "$mac" | cut -c1-110 | head -n 8 | sed 's/^/said: /'
    # the two folders: Pioneer's names with their sizes, everything else only as a number
    pr_go "the folders" || return 0
    ls -ld "$PROOT"/root/settings/* "$PROOT"/root/settings/.[!.]* | awk '/^d/ { next } { f = $0; sub(/^.*\/root\/settings\//, "", f); if (f == "XdjSettings.dat") print "settings " f "=" $5; else o++ } END { print "settings others " o + 0 }'
    ls -ld "$PROOT"/root/gui/* "$PROOT"/root/gui/*/* "$PROOT"/root/gui/*/*/* "$PROOT"/root/gui/*/*/*/* "$PROOT"/root/gui/*/*/*/*/* | awk '/^d/ { next }
        { f = $0; sub(/^.*\/root\/gui\//, "", f)
          if (f ~ /^(pset\/fontdata\/(NS_FONT_ID|modifiedfont)_[A-Za-z0-9_]+\.bin|pset\/imagedata\/imagedata\.dat|system\/fontdata\/(decker|sazanami-gothic)\.ttf|system\/imagedata\/bin\/D00[0-9]\/(Chinese|English)\.bin)$/) { l = l " " f "=" $5; if (++n == 3) { print "gui" l; l = ""; n = 0 } } else o++ }
        END { if (n) print "gui" l; print "gui others " o + 0 }'
    echo "files in the program folder: $(ls "$PROOT/root/pdj" | wc -l | tr -d ' ')"
    # are the start scripts, and what the player loads from gui, those of 1.08?
    pr_go "the checksums" || return 0
    d=$PROOT/root/pdj; e=$PROOT/etc
    pr_sums "$d/apl_start" "$d/app.rev" "$d/auto_play.sh" "$d/decrypt_autoexec.sh" "$d/irq_smp_affinity" "$d/sd_update.sh" "$d/setup_revision.sh" "$d/setup_usbhub.sh" "$d/setup_usbhub_a_retry" \
        "$d/str2hex" "$d/ubifs_funcs.sh" "$d/with_core_app" "$d/write_serialnum.sh" "$e/inittab" "$e/fw_env.config" "$e/rc.d/rcS" "$e/rc.d/rc.conf" "$e/rc.d/rc.local" "$e/udev/rules.d/12-usb-memory-auto-mount.rules"
    pr_go "the fonts" || return 0
    d=$PROOT/root/gui/pset/fontdata; pr_sums "$d/NS_FONT_ID_ISO8859_w.bin" "$d/NS_FONT_ID_JISX0201_w.bin" "$d/NS_FONT_ID_GB18030_2022.bin" "$d/modifiedfont_18030.bin"
    now=$(pr_cs); echo "end after $(( (now - t0) * 10 )) ms"
}
# --- probe end ---

log "EXTENDRR=$VER BUILD=$BUILD"
log "USB=$usb"
log "UPTIME=$T_BEGIN"
# Which socket, how long after power-on, and was the stick in from the start? The kernel knows for how long it has seen the stick and the hub it
# is on; a stick that was in is seen some 3 s after its hub at the latest (a guess: five starts in each socket will tell). No name, no number of the stick.
SYSBLOCK=/sys/block
start_said() {
    s=${usb#/media/usb}; s=${s%%/*}; d=${usb##*/}; d=$(readlink "$SYSBLOCK/${d%%[0-9]*}" 2>/dev/null); d=$SYSBLOCK/${d%%:1.*}; d=${d%/*}
    [ -z "$T_BEGIN" ] || awk -v now="$T_BEGIN" -v slot="$s" -v rbp="$RBP_START" -v stick="$(cat "$d/power/connected_duration" 2>/dev/null)" -v hub="$(cat "${d%/*}/power/connected_duration" 2>/dev/null)" 'BEGIN {
        l = sprintf("USB %s, %.1f s after power-on, %.1f s after the player began. The stick was in from the start: ", slot, now, now - rbp / 100)
        if (stick == "" || hub == "") print l "not known"; else printf "%s%s (seen %.1f s after its socket)\n", l, (hub - stick < 3000 ? "yes" : "no"), (hub - stick) / 1000 }' 2>/dev/null
}
[ "$DEFER" = 1 ] && log "START $(start_said)"      # else further down, when the mods are in
[ "$DEFER" = 1 ] || copy_out
stamp log_open

# Never mix with another build (RRFX or RRMODS) in the same boot. This comes before the settings: the one that runs reads the same file in RAM, and
# until 30 December 2026 it went on with the settings of a stick it does not belong to.
[ "$DEFER" = 1 ] || { [ ! -e "$AMARK" ] && [ ! -L "$AMARK" ]; } || finish "ASLEEP_PRESS_BOTH_SHIFT_OR_REBOOT_FIRST"      # it waits; or it is what loaded this very version: then this is a re-insert
other=$(other_build)
if [ -n "$other" ]; then
    finish "$other"
fi

# Settings. First a copy in RAM, with a limit, so that a stick that is pulled now or a file that is no settings file
# leaves the settings in use as they are. Then: drop comments and CR (and the zero bytes of a UTF-16 file), keep only harmless
# characters, 250 lines max. The minus has to come last. A line that is no setting is left out, not a reason to stop.
# A file without one single setting is refused: with it, everything would run as it is built, whatever the DJ had set.
head -c $((SETTINGS_MAX_BYTES + 1)) "$usb/$TXT" > "$CFG.raw" 2>/dev/null || { rm -f "$CFG.raw"; finish SETTINGS_READ_FAILED; }
[ "$(wc -c < "$CFG.raw")" -le "$SETTINGS_MAX_BYTES" ] || { rm -f "$CFG.raw"; finish SETTINGS_TOO_LARGE_REFUSED; }
tr -d '\000\r' < "$CFG.raw" | sed 's/#.*//' | tr -cd 'A-Za-z0-9_=,;. \n-' \
    | grep '=' | head -n 250 > "$CFG.tmp" || { rm -f "$CFG.raw" "$CFG.tmp"; finish SETTINGS_COPY_FAILED; }
rm -f "$CFG.raw"
grep -q '^ *[A-Za-z0-9_][A-Za-z0-9_]* *=' "$CFG.tmp" || { rm -f "$CFG.tmp"; finish SETTINGS_EMPTY_REFUSED; }
# The first line says for which version they are: the library takes no others (xrr_core.c). A stick with test17 or 18b still writes its own over these.
{ echo "#for $BUILD"; cat "$CFG.tmp"; } > "$CFG.raw" && mv -f "$CFG.raw" "$CFG.tmp" || { rm -f "$CFG.raw" "$CFG.tmp"; finish SETTINGS_COPY_FAILED; }
mv -f "$CFG.tmp" "$CFG" || finish SETTINGS_COPY_FAILED      # in one step, over the old one: the library reads this file while it runs
sed "s/^ */SETTING /; 1d" "$CFG" >> "$LOG"      # in one go: line by line the stick's file was opened 200 times
stamp settings

# Optional Beat FX selection (rrfx_select = 1-8 or a name).
type=""
sel_raw=$(sed -n 's/^ *rrfx_select *= *//p' "$CFG" | tail -n 1 | tr -d ' ')
if [ -n "$sel_raw" ]; then
    sel_upper=$(echo "$sel_raw" | tr 'a-z' 'A-Z')
    case "$sel_upper" in
        1|REVERB)  type=1; name=Reverb ;;
        2|TRANS)   type=2; name=Trans ;;
        3|ROLL)    type=3; name=Roll ;;
        4|FLANGER) type=4; name=Flanger ;;
        5|ECHO)    type=5; name=Echo ;;
        6|DELAY)   type=6; name=Delay ;;
        7|SPIRAL)  type=7; name=Spiral ;;
        8|PITCH)   type=8; name=Pitch ;;
        *) finish RRFX_SELECT_INVALID_USE_1_TO_8_OR_A_NAME ;;
    esac
    log "REQUESTED_TYPE=$type($name)"
fi

log "RBP_IDENTITY=OK"
log "RBP_PID=$old"
log "RBP_START=$RBP_START"

seen=0
if [ "$DEFER" = 1 ]; then
    STATE=ALREADY_LOADED
    log "UILIB=ALREADY_LOADED"
    log "LOADER_STATE=ALREADY_LOADED"
else
    STATE=FIRST_INJECTION
    { [ -e "$MARK" ] || [ -L "$MARK" ]; } && finish "MARKER_SET_BUT_LIBRARY_NOT_MAPPED_REFUSED"
    log "LIBDL_IDENTITY=OK"                     # looked at above, with the program
    log "RBP_STATE_BEFORE=$RBP_STATE"

    rm -f "$INJECTOR.next"
    cp "$INJECTOR_SRC" "$INJECTOR.next" 2>/dev/null || finish INJECTOR_COPY_FAILED
    [ "$(sha1_of "$INJECTOR.next")" = "$INJECTOR_SHA1" ] || finish INJECTOR_IDENTITY_REFUSED
    chmod 755 "$INJECTOR.next" && mv -f "$INJECTOR.next" "$INJECTOR" || finish INJECTOR_INSTALL_FAILED

    stamp injector_ok
    ahead_done; stamp read_ahead
    rm -f "$UILIB.next"
    gunzip -c "$UILIB_SRC" > "$UILIB.next" 2>/dev/null || finish UILIB_COPY_FAILED      # packed on the stick; what is checked and loaded is the unpacked one
    stamp library_copied
    [ "$(sha1_of "$UILIB.next")" = "$UILIB_SHA1" ] || finish UILIB_IDENTITY_REFUSED
    chmod 644 "$UILIB.next" && mv -f "$UILIB.next" "$UILIB" || finish UILIB_INSTALL_FAILED
    log "STAGED=OK"
    stamp library_ok

    # still the program that was looked at above? The injector asks the same once more, when it has stopped it
    [ "$(pidof rbp 2>/dev/null)" = "$old" ] && proc_of "$old" && [ "$P_START" = "$RBP_START" ] || finish RBP_PID_CHANGED_REFUSED
    [ "$(readlink "/proc/$old/exe" 2>/dev/null)" = "$RBP" ] || finish RBP_EXE_REFUSED

    ( set -C; echo "$UILIB_SHA1" > "$MARK" ) 2>/dev/null || finish MARKER_CREATE_FAILED      # a new file, never through a link
    [ ! -e "$UILOG" ] || seen=$(wc -c < "$UILOG")      # what the library logged before this is no proof for this start
    say_times
    log "INJECTING=$LIBNAME"                  # the last line on the stick if the player dies in here
    keep
    stamp log_kept
    inj_out=$("$INJECTOR" "$old" "$UILIB" "$RBP_START" "$RBP" 2>&1)
    inj_rc=$?
    stamp injected; say_times
    echo "$inj_out" >> "$LOG"
    log "INJECTOR_RC=$inj_rc"
    keep
    still=$(pidof rbp 2>/dev/null)
    log "RBP_PID_AFTER=$still"
    [ "$still" = "$old" ] || finish RBP_PID_CHANGED_CHECK_LOG
    log "RBP_STATE_AFTER=$(awk '{print $3}' "/proc/$old/stat" 2>/dev/null)"
    [ "$inj_rc" -eq 0 ] || finish INJECT_FAILED_CHECK_LOG
    log "LOADER_STATE=FIRST_INJECTION"
    keep
    log "START $(start_said)"
    log "SHM=$(ls -ldn "$SHM" 2>/dev/null)"     # only told, never a reason to stop
    # What the player's memory is made of: read only, into the log, once per power-on. Nothing is written but the log.
    { grep '^mtd' /proc/mtd; grep -vE ' /(proc|sys|dev)[/ ]' /proc/mounts; df -k /root/pdj /root/settings /root/gui; ls -ld /root/pdj /root/settings; sha1sum /root/pdj/apl_start; } 2>/dev/null \
        | head -n 40 | while read -r m; do log "STORAGE $m"; done
    facts=$(probe "$old" 2>/dev/null | head -n 40 | sed 's/^/PROBE /'); [ -z "$facts" ] || log "$facts"
    # --- storage look begin (tests/loader_look_test.sh) ---
    # Only a private test stick has the program, and only with storage_look = on. A normal one is storage_look.c: the player's flash, read page by
    # page while no deck plays. A kernel_chip has no flash access: it tests only its own registers, then waits for the manual Chip arithmetic menu.
    # Either is a copy in RAM, beside the player and behind everything else (nice), holds nothing of the stick, and ends by itself.
    if [ "${STORAGE_SHA1#@}" = "$STORAGE_SHA1" ] && [ "$(sed -n 's/^ *storage_look *= *//p' "$CFG" | tail -n 1 | tr -d ' ')" = on ]; then
        L=$RAM/storage_look; rm -f "$L" "$L.next"
        if cp "$STORAGE_SRC" "$L.next" 2>/dev/null && [ "$(sha1_of "$L.next")" = "$STORAGE_SHA1" ] && chmod 700 "$L.next" && mv -f "$L.next" "$L"; then
            ( cd / && exec nice -n 19 "$L" ) </dev/null >/dev/null 2>&1 &
            log "STORAGE_LOOK=STARTED"
        else rm -f "$L.next"; log "STORAGE_LOOK=REFUSED"; fi
    fi
    # --- storage look end ---
fi

# "The injector came back" and "the library is ready" are two things. The library says CORE_READY in its own log, about
# 0.1 s after "(build) loaded pid=N". Only the start of the log is read, for it can be 8 MB and the stick waits for us.
core_ready() {      # 0 = ready, 1 = started but not ready, 2 = nothing there of this build and this player
    tail -c +$((seen + 1)) "$UILOG" 2>/dev/null | head -c 131072 | awk -v pid="$old" -v build="$BUILD" '
        index($0, "(" build ") loaded pid=" pid " ") { up = 1; ready = 0 }
        up && / CORE_READY$/ { ready = 1 }
        END { exit ready ? 0 : up ? 1 : 2 }'
}
i=0
while :; do
    [ "$STATE" = FIRST_INJECTION ] && sleep 1
    core_ready; rc=$?; i=$((i + 1))
    [ $rc = 0 ] || [ "$STATE" = ALREADY_LOADED ] || [ $i -ge 3 ] && break
done
case $rc in
    0) CORE=READY; log "CORE=READY" ;;
    1) CORE=NOT_CONFIRMED; log "CORE=NOT_CONFIRMED_SEE_extendrr_log" ;;
    *) CORE=UNKNOWN; log "CORE=UNKNOWN" ;;
esac
log "CORE_STATE=$CORE"
[ "$STATE" = ALREADY_LOADED ] || grep -o 'MODULE .*' "$UILOG" 2>/dev/null | while read -r m; do log "$m"; done
if [ "$CORE" != READY ]; then [ "$STATE" = ALREADY_LOADED ] && finish "ALREADY_LOADED_CORE_$CORE"; finish "INJECTED_CORE_$CORE"; fi
pre=""; [ "$STATE" = ALREADY_LOADED ] && pre=ALREADY_LOADED_

[ -n "$type" ] || { [ "$pre" ] && finish ALREADY_LOADED; finish LOADED; }

before=$(grep -c "SELECT_APPLIED type=$type" "$UILOG" 2>/dev/null)
[ -n "$before" ] || before=0
echo "$type" > "$REQ.tmp" && mv -f "$REQ.tmp" "$REQ" || finish REQUEST_WRITE_FAILED
i=0
while [ -e "$REQ" ] && [ "$i" -lt 20 ]; do sleep 1; i=$((i + 1)); done
[ -e "$REQ" ] && { rm -f "$REQ"; finish REQUEST_NOT_PICKED_UP; }
sleep 1
fetch_uilog
after=$(grep -c "SELECT_APPLIED type=$type" "$UILOG" 2>/dev/null)
[ -n "$after" ] || after=0
[ "$after" -gt "$before" ] && finish "${pre}SELECT_OK_$name"
finish "${pre}SELECT_SENT_CHECK_extendrr_log"
