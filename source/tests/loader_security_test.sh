#!/bin/sh
# loader_security_test.sh -- ExtendRR: host tests for what the loader refuses, what it must not refuse, and that it never waits without an end.
#
# Runs the real src/loader/autoexec.in.sh with its fixed paths moved into a temp folder and small stand-ins for the player, the injector and the few
# commands the loader uses. No player, ARM tools, keys or root needed. It runs in the player's own busybox (1.20.2) too: only what that one knows.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d); [ -d "$T" ] || exit 1
T=$(cd "$T" && pwd -P); : "${T:?}"
SH=$(command -v sh); LS=$(command -v ls)
nap() { sleep 0.1 2>/dev/null || usleep 100000; }                                  # an old busybox knows whole seconds only
trap 'n=0; until rm -rf "${T:?}" 2>/dev/null || [ $n -ge 50 ]; do n=$((n + 1)); nap; done' EXIT
mkdir -p "$T/bin" "$T/iso" "$T/proc/100" "$T/hostile"
U="$T/media/usb1/sda1"; R="$T/shm/extendrr"
TOOLPATH=$(dirname "$(command -v sha1sum)")
sum() { sha1sum "$1" | cut -d' ' -f1; }
printf 'player' > "$T/rbp"; printf 'libdl' > "$T/libdl"; printf 'library' > "$T/extendrr_test.so"; gzip -9 -n -c "$T/extendrr_test.so" > "$T/iso/extendrr_test.so.gz"
stat_line() { echo "$1 (r b) p) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 $2 20 21"; }      # a name with a space and brackets, start time $2
READY='12344 tid=811 extendrr v0.0 (test) loaded pid=100 is_msg_thread=1
12345 tid=812 CORE_READY'

{ echo '#!/bin/sh'; echo 'exit 0'; } > "$T/bin/sleep"; cp "$T/bin/sleep" "$T/sleep.short"
{ echo '#!/bin/sh'; echo "echo x >> '$T/synced'"; } > "$T/bin/sync"
# pidof: normal, malformed, two players, or another number / the same number with another start time from the second question on
{ echo '#!/bin/sh'; echo "T='$T'"; cat <<'EOS'
n=$(cat "$T/pidof.count" 2>/dev/null || echo 0); n=$((n + 1)); echo "$n" > "$T/pidof.count"
case $(cat "$T/pid_mode" 2>/dev/null) in
    bad) echo '12x' ;;
    none) exit 1 ;;
    multi) echo '100 200' ;;
    swap) if [ "$n" -ge 2 ]; then echo 200; else echo 100; fi ;;
    start) [ "$n" -lt 2 ] || cp "$T/other_stat" "$T/proc/100/stat"; echo 100 ;;
    *) echo 100 ;;
esac
EOS
} > "$T/bin/pidof"
{ echo '#!/bin/sh'; echo "T='$T'"; cat <<'EOS'
n=$(cat "$T/readlink.count" 2>/dev/null || echo 0); n=$((n + 1)); echo "$n" > "$T/readlink.count"
if [ -f "$T/exe_swap" ] && [ "$n" -ge 2 ]; then echo "$T/evil"; else echo "$T/rbp"; fi
EOS
} > "$T/bin/readlink"
# the injector notes what it is given; the library says it is ready, or not, or nothing
{ echo '#!/bin/sh'; echo "T='$T'"; echo "READY='$READY'"; cat <<'EOS'
printf '%s\n' "$@" > "$T/injector.args"
echo x >> "$T/injected"
while [ -f "$T/inject_waits" ]; do usleep 50000 2>/dev/null || /bin/sleep 0.05; done
[ ! -f "$T/inject_fail" ] || { echo 'RESULT=CALL_TIMEOUT'; exit 5; }
echo RESULT=INJECT_OK
[ -f "$T/core_unknown" ] && exit 0
if [ -f "$T/core_not_ready" ]; then echo "$READY" | head -n 1; else echo "$READY"; fi >> "$T/shm/extendrr/extendrr.log"
EOS
} > "$T/iso/rbp_inject"
chmod +x "$T"/bin/* "$T/iso/rbp_inject"
LOADER=${LOADER:-src/loader/autoexec.in.sh}
sed -e "s/@INJECTOR_SHA1@/$(sum "$T/iso/rbp_inject")/" -e "s/@UILIB_SHA1@/$(sum "$T/extendrr_test.so")/" \
    -e "s|^RBP_SHA1=.*|RBP_SHA1=$(sum "$T/rbp")|" -e "s|^LIBDL_SHA1=.*|LIBDL_SHA1=$(sum "$T/libdl")|" -e "s/@VER@/0.0/g" -e "s/@BUILD@/test/g" \
    -e "s|/root/pdj/rbp|$T/rbp|" -e "s|/lib/libdl.so.2|$T/libdl|" -e "s|/mnt/iso|$T/iso|g" -e "s|/dev/shm|$T/shm|g" -e "s|/proc/|$T/proc/|g" \
    -e "s|/media/usb\[0-9\]|$T/media/usb[0-9]|" -e "s|^PATH=.*|PATH='$T/bin:$TOOLPATH:/usr/bin:/bin:/usr/sbin:/sbin'|" -e "s|^ROOT_UID=0|ROOT_UID=$(id -u)|" \
    "$LOADER" > "$T/autoexec.sh"

fails=0
ok() { if eval "$1"; then echo "PASS $2"; else echo "FAIL $2"; fails=$((fails + 1)); fi; }
boot() {      # the player was just switched on, with a stick that has two settings
    # a stick put in again writes its log once in the background: that may still be going on here
    k=0; until rm -rf "${T:?}/shm" "${T:?}/media" "${T:?}/outside" 2>/dev/null; do k=$((k + 1)); [ $k -lt 50 ] || { echo "FAIL the folders of the run before cannot be removed"; exit 1; }; nap; done
    mkdir -p "$T/shm" "$U" "$T/proc/100" "$T/proc/self"; chmod 1777 "$T/shm"
    echo "23 1 8:1 / $U rw - vfat /dev/sda1 rw" > "$T/proc/self/mountinfo"
    printf 'player' > "$T/rbp"; printf 'libdl' > "$T/libdl"; stat_line 100 12345 > "$T/proc/100/stat"; stat_line 100 99999 > "$T/other_stat"; : > "$T/proc/100/maps"; : > "$T/injected"
    for f in injector.args pidof.count readlink.count pid_mode exe_swap core_unknown core_not_ready inject_fail inject_waits nowhere hostile_ran synced; do rm -f "$T/$f"; done
    printf 'name = test\nmenu = on\n' > "$U/ExtendRR.txt"
}
loaded() { mkdir -p "$R"; chmod 700 "$R"; echo '40000000-40010000 r-xp extendrr_test.so' > "$T/proc/100/maps"; echo "${1:-$READY}" > "$R/extendrr.log"; }      # ours is in the player already
run() { RC=0; PATH="$T/bin:$PATH" "$SH" "$T/autoexec.sh" "${1:-$U}" > "$T/run.out" 2>&1 || RC=$?; n=$(wc -l < "$T/injected" | tr -d ' '); }
wait_for() { i=0; while [ $i -lt 100 ] && [ ! -s "$1" ]; do i=$((i + 1)); nap; done; }
L="$U/ExtendRR_LOG/attempt-1/log.txt"
res() { grep -q "^RESULT=$1\$" "$L" 2>/dev/null; }

# (1) Settings: a file without one setting never lets the built-in defaults run. A slip of the pen in a good file never stops the mod before a set.
boot; : > "$U/ExtendRR.txt"; run; ok '[ "$n" = 0 ] && res SETTINGS_EMPTY_REFUSED && [ ! -e "$T/shm/rrmods-test-applied" ]' "S1 an empty file: refused before anything is staged"
boot; printf '# only a comment\n   # another\nno equals sign\n= on\n' > "$U/ExtendRR.txt"; run; ok '[ "$n" = 0 ] && res SETTINGS_EMPTY_REFUSED' "S2 nothing in it that is a setting: refused"
boot; printf 'menu = on\nhello, this line is no setting\n = on\nwave = off\n' > "$U/ExtendRR.txt"; run; ok '[ "$n" = 1 ] && res LOADED && grep -q "^wave = off" "$R/config" && ! grep -q hello "$R/config"' "S3 one line that is no setting: that line is left out, the rest counts"
boot; { echo 'menu = on'; i=0; while [ $i -lt 140 ]; do echo "# $(printf '%01000d' 0)"; i=$((i + 1)); done; } > "$U/ExtendRR.txt"; run; ok '[ "$n" = 0 ] && res SETTINGS_TOO_LARGE_REFUSED && [ ! -e "$R/config" ]' "S4 a file over the limit: refused, not cut off in the middle"
boot; { echo 'menu = on'; printf 'note = %02000d\n' 0; echo 'wave = off'; } > "$U/ExtendRR.txt"; run; ok '[ "$n" = 1 ] && res LOADED && grep -q "^wave = off" "$R/config"' "S5 one very long line does not stop the mod"
boot; printf 'm\000e\000n\000u\000 \000=\000 \000o\000n\000\r\000\n\000' > "$U/ExtendRR.txt"; run; ok '[ "$n" = 1 ] && res LOADED && grep -q "^menu = on" "$R/config"' "S6 saved as Unicode by an old Windows editor (a zero after every letter): read as it was meant"
for page in ExtendRR.txt defaults.txt; do        # the page we ship, and one with every setting there is
boot; cp config/$page "$U/ExtendRR.txt"; run; want=$(sed 's/#.*//' config/$page | grep -c '=')
ok '[ "$n" = 1 ] && res LOADED && [ "$(grep -c "^SETTING " "$L")" = "$want" ] && [ "$want" -le 250 ]' "S7 $page is taken whole: $want settings"
max=$(sed -n 's/^SETTINGS_MAX_BYTES=\([0-9]*\).*/\1/p' "$LOADER"); size=$(wc -c < config/$page | tr -d ' ')
ok '[ $((size * 2)) -lt "${max:-0}" ]' "S8 and there is room for twice its $size bytes"
done
boot; printf 'wave = on\n#bare\n' > "$U/ExtendRR.txt"; run; ok '[ "$n" = 1 ] && ! grep -q bare "$R/config"' "S8a the mark of our own tests (#bare: no built-in defaults) does not come through"
boot; mv "$U/ExtendRR.txt" "$T/elsewhere"; ln -s "$T/elsewhere" "$U/ExtendRR.txt"; run; ok '[ "$n" = 0 ] && [ ! -e "$U/ExtendRR_LOG" ] && [ ! -e "$R" ]' "S9 a link instead of the file: no trace"
boot; loaded; echo 'menu = off' > "$R/config"; : > "$U/ExtendRR.txt"; run; ok 'grep -q "^menu = off" "$R/config"' "S10 a bad file later leaves the settings in use as they are"
ok '[ -z "$("$LS" "$R" | grep -E "raw|tmp|loader.lock|clean|checked")" ]' "S11 nothing is left lying in the player's memory"
# the library reads the file while it runs: it may never be missing, or everything is as built for one look
boot; loaded; run; : > "$T/look"; ( while [ -e "$T/look" ]; do [ -s "$R/config" ] || echo gap; done > "$T/gaps" ) & w=$!
i=0; while [ $i -lt 25 ]; do run; i=$((i + 1)); done; rm "$T/look"; wait $w; ok '[ ! -s "$T/gaps" ]' "S12 25 times the stick again: the settings in use were never missing for a moment"
k=0; while [ -n "$("$LS" "$R" | grep '^attempt-.*txt$')" ] && [ $k -lt 100 ]; do k=$((k + 1)); nap; done      # until the last of their logs is on the stick: it is not to land in the next test

# (2) Our folder in the player's memory, and the marker
boot; mkdir "$T/outside"; ln -s "$T/outside" "$R"; run; ok '[ "$n" = 0 ] && res RAM_DIR_REFUSED && [ -z "$("$LS" -A "$T/outside")" ]' "S13 a link in its place: refused, what it points to is not touched, and the log says so"
boot; mkdir "$R"; chmod 755 "$R"; run; ok '[ "$n" = 1 ] && res LOADED && [ "$("$LS" -ld "$R" | cut -c1-10)" = drwx------ ]' "S14 our own folder, open to others: closed, not a reason to stop"
boot; mkdir "$R"; { echo '#!/bin/sh'; echo "[ \"\$2\" != '$R' ] || { echo 'drwx------ 2 12345 0 64 Jan 1 00:00 x'; exit 0; }"; echo "exec $LS \"\$@\""; } > "$T/bin/ls"; chmod +x "$T/bin/ls"; run; rm "$T/bin/ls"
ok '[ "$n" = 0 ] && res RAM_DIR_REFUSED' "S15 somebody else's folder: refused"
boot; ln -s "$T/nowhere" "$T/shm/rrmods-test-applied"; run; ok '[ "$n" = 0 ] && [ ! -e "$T/nowhere" ]' "S16 a link as the marker: nothing is loaded, nothing is written through it"

# the library is packed on the stick: cut short, another one, no gzip at all or not there: nothing of it may ever reach the player
cp "$T/iso/extendrr_test.so.gz" "$T/good.gz"; bad=
for way in short other plain gone; do
    boot; case $way in short) head -c 20 "$T/good.gz" > "$T/iso/extendrr_test.so.gz" ;; other) echo another | gzip -c > "$T/iso/extendrr_test.so.gz" ;; plain) cp "$T/extendrr_test.so" "$T/iso/extendrr_test.so.gz" ;; gone) rm "$T/iso/extendrr_test.so.gz" ;; esac
    want=UILIB_COPY_FAILED; [ $way != other ] || want=UILIB_IDENTITY_REFUSED
    run; [ "$n" = 0 ] && res $want && [ ! -e "$R/extendrr_test.so" ] && [ ! -e "$T/shm/rrmods-test-applied" ] || bad="$bad $way"; cp "$T/good.gz" "$T/iso/extendrr_test.so.gz"
done; way=
ok '[ -z "$bad" ]' "S16b a packed library that is cut short, another one, not packed or not there: refused, the player is not touched$bad"
boot; run; ok 'res LOADED && cmp -s "$R/extendrr_test.so" "$T/extendrr_test.so"' "S16c and the good one lies unpacked in RAM, byte for byte"

# (3) Whose tools: none of these may run
for c in sha1sum gunzip pidof readlink cat mkdir chmod tr sed awk grep head wc mv sync ln; do { echo '#!/bin/sh'; echo "echo ran >> '$T/hostile_ran'"; } > "$T/hostile/$c"; chmod +x "$T/hostile/$c"; done
boot; RC=0; PATH="$T/hostile" "$SH" "$T/autoexec.sh" "$U" > "$T/run.out" 2>&1 || RC=$?
ok 'res LOADED && [ ! -e "$T/hostile_ran" ]' "S17 another PATH from outside is not used"

# (4) Is it the player, and still the same one?
boot; echo bad > "$T/pid_mode"; run; ok '[ "$n" = 0 ] && res RBP_PID_REFUSED' "S18 a pid that is no number: refused"
boot; echo multi > "$T/pid_mode"; run; ok '[ "$n" = 0 ] && res RBP_PID_COUNT_REFUSED_2' "S19 two players: refused"
boot; echo none > "$T/pid_mode"; run; ok '[ "$n" = 0 ] && res RBP_PID_COUNT_REFUSED_0' "S20 the stick was in before the player ran: the log on the stick says so"
boot; echo swap > "$T/pid_mode"; run; ok '[ "$n" = 0 ] && res RBP_PID_CHANGED_REFUSED' "S21 another player program after staging: refused"
boot; echo start > "$T/pid_mode"; run; ok '[ "$n" = 0 ] && res RBP_PID_CHANGED_REFUSED && [ ! -e "$T/shm/rrmods-test-applied" ]' "S22 the same number, another start time: refused"
boot; : > "$T/exe_swap"; run; ok '[ "$n" = 0 ] && res RBP_EXE_REFUSED' "S23 the same number, another program: refused"
boot; run; ok '[ "$(sed -n 1p "$T/injector.args")" = 100 ] && [ "$(sed -n 3p "$T/injector.args")" = 12345 ] && [ "$(sed -n 4p "$T/injector.args")" = "$T/rbp" ]' "S24 the injector is told pid, start time and program"

# (5) The owner's rule: on any player that is not an XDJ-RR with 1.08 the stick does NOTHING. Everything on the stick and in the player's memory is
# compared, before and after: names, sizes, times (all set back to 2020 first, so that a new one shows) and contents.
state() { ( cd "$T" && for d in media shm; do find "$d" | sort | while read -r f; do "$LS" -ld "$f"; [ ! -f "$f" ] || sha1sum "$f"; done; done ); }
other() {     # $1 = its name, $2 = what is different (run with eval)
    boot; mkdir -p "$U/RRMODX_LOG/attempt-1" "$U/RRMODX_PROFILES" "$U/Contents"; mv "$U/ExtendRR.txt" "$U/RRMODX.txt"; echo old > "$U/RRMODX_LOG/attempt-1/log.txt"; echo song > "$U/Contents/a.mp3"; echo its > "$T/shm/its_own"
    eval "$2"; find "$T/media" "$T/shm" -exec touch -t 202001010000 {} \; ; state > "$T/before"
    RC=0; PATH="${way:-$T/bin:$PATH}" "$SH" "${script:-$T/autoexec.sh}" "$U" > "$T/run.out" 2>&1 || RC=$?
    nap; nap; state > "$T/after"; way=; script=
    ok '[ -s "$T/before" ] && cmp -s "$T/before" "$T/after" && [ $RC = 0 ] && [ ! -s "$T/injected" ] && [ ! -e "$T/synced" ] && [ ! -s "$T/run.out" ]' "$1: not a trace on the stick or in its memory, nothing started, not a word"
}
other "O1 another deck, without our player's program" 'rm "$T/rbp"'
other "O2 another firmware: another program" 'printf "another player" > "$T/rbp"'
other "O3 the right program with another libdl" 'printf "another libdl" > "$T/libdl"'
other "O4 the right program without a libdl" 'rm "$T/libdl"'
# the tools of a deck that has no sha1sum: then nobody can tell, and that is a no
mkdir "$T/few"; for c in sh cat ls mkdir rmdir chmod tr sed awk grep head tail wc mv cp rm ln cut date cmp find sort touch usleep; do f=$(command -v $c) && case "$f" in /*) ln -s "$f" "$T/few/$c" ;; esac; done
for c in sync sleep pidof readlink; do cp "$T/bin/$c" "$T/few/$c"; done; sed "s|^PATH=.*|PATH='$T/few'|" "$T/autoexec.sh" > "$T/autoexec.few"
other "O5 a deck without sha1sum" 'way=$T/few; script=$T/autoexec.few'
other "O6 a second look, with a settings file of today and a mark of ours from an older version" 'printf "another player" > "$T/rbp"; cp "$U/RRMODX.txt" "$U/ExtendRR.txt"; : > "$T/shm/rrmods-old-applied"'
boot; way=$T/bin:$PATH; run; ok 'res LOADED && [ -e "$T/synced" ]' "O7 and the same bench on the right player: loaded, so the five above were not still for another reason"; way=
boot; run "$U/../sda1"; ok '[ "$n" = 0 ] && [ ! -e "$U/ExtendRR_LOG" ] && [ ! -e "$R" ]' "S25 a path with .. in it: no trace"

# (6) The injector came back, and the library is ready: two things
boot; run; ok 'res LOADED && grep -q "^LOADER_STATE=FIRST_INJECTION" "$L" && grep -q "^CORE_STATE=READY" "$L"' "S26 loaded and ready"
boot; : > "$T/core_not_ready"; run; ok 'res INJECTED_CORE_NOT_CONFIRMED && ! res LOADED' "S27 started but not ready: not called loaded"
boot; : > "$T/core_unknown"; run; ok 'res INJECTED_CORE_UNKNOWN' "S28 no word from it: not called loaded"
boot; mkdir "$R"; echo "$READY" > "$R/extendrr.log"; : > "$T/core_unknown"; run; ok 'res INJECTED_CORE_UNKNOWN' "S29 what an earlier start wrote is no proof"
boot; : > "$T/inject_fail"; run; ok 'res INJECT_FAILED_CHECK_LOG && grep -q "^RESULT=CALL_TIMEOUT" "$L"' "S30 the injector gave up: told, with its reason"
boot; loaded; run; wait_for "$L"; ok '[ "$n" = 0 ] && res ALREADY_LOADED && grep -q "^CORE_STATE=READY" "$L" && ! grep -q "^MODULE" "$L"' "S31 the stick again: already loaded, ready"
boot; loaded "$(echo "$READY" | head -n 1)"; run; wait_for "$L"; ok 'res ALREADY_LOADED_CORE_NOT_CONFIRMED' "S32 already there but never ready"
boot; loaded "$(echo "$READY" | sed 's/pid=100/pid=999/')"; run; wait_for "$L"; ok 'res ALREADY_LOADED_CORE_UNKNOWN' "S33 the word of another start is no proof"

# (7) The copy that comes later
boot; loaded; mkdir "$R/xrr_defer.sh"; run; ok 'grep -q "DEFER_WRITE=FAILED" "$R"/attempt-*.txt && [ ! -e "$U/ExtendRR_LOG" ]' "S34 its script cannot be written: told, not started"
boot; loaded; { echo '#!/bin/sh'; echo "while [ ! -e '$T/go' ]; do usleep 50000 2>/dev/null || /bin/sleep 0.05; done"; } > "$T/bin/sleep"; rm -f "$T/go"; run
echo "31 1 8:17 / $U rw - vfat /dev/sdb1 rw" > "$T/proc/self/mountinfo"; : > "$T/go"; i=0; while [ $i -lt 50 ] && "$LS" "$R" | grep -q '^attempt-'; do i=$((i + 1)); nap; done; cp "$T/sleep.short" "$T/bin/sleep"
ok '[ ! -e "$U/ExtendRR_LOG" ]' "S35 another stick in the same place by then: it gets nothing"
boot; loaded; : > "$T/proc/self/mountinfo"; run; wait_for "$L"; ok 'res ALREADY_LOADED' "S36 a player that does not list its mounts: the log comes all the same"

# (8) One loader at a time, and never a wait without an end
lock() { mkdir -p "$R"; chmod 700 "$R"; echo "$1" > "$R/loader.lock"; }
boot; lock '4999 77'; run; ok 'res LOADED && [ ! -e "$R/loader.lock" ]' "S37 the lock of a loader that died: taken over, and cleared at the end"
boot; mkdir -p "$T/proc/4999"; stat_line 4999 88 > "$T/proc/4999/stat"; lock '4999 77'; run; ok 'res LOADED' "S38 its number belongs to another program now: that does not block for ever"
boot; stat_line 4999 77 > "$T/proc/4999/stat"; lock '4999 77'; run; ok '[ "$n" = 0 ] && res OTHER_LOADER_AT_WORK && [ "$(cat "$R/loader.lock")" = "4999 77" ]' "S39 a living one: we leave at once, its lock stays"
boot; lock ''; run; ok 'res LOADED' "S40 an empty lock does not block either"
boot; : > "$T/inject_waits"; "$SH" "$T/autoexec.sh" "$U" > /dev/null 2>&1 & w=$!; wait_for "$T/injected"; kill -TERM $w; nap; rm "$T/inject_waits"; wait $w 2>/dev/null || :
ok '[ -s "$T/injected" ] && [ ! -e "$R/loader.lock" ] && ! res LOADED' "S41 ended from outside: the lock is gone, and it does not go on without one"

[ $fails -eq 0 ] && echo "RESULT ALL_PASS" || { echo "RESULT FAIL ($fails)"; exit 1; }
