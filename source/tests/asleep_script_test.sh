#!/bin/sh
# asleep_script_test.sh -- ExtendRR asleep: host tests for the stick's script (src/loader/autoexec_asleep.in.sh), and for how it gets along with a
# normal ExtendRR stick (src/loader/autoexec.in.sh).
#
# Runs the real scripts with their fixed paths moved into a temp folder and small stand-ins for the player, the injector and the program that waits
# (that one has its own test: host_asleep_test.c). No player, ARM tools, keys or root needed. It runs in the player's own busybox (1.20.2) too.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d); [ -d "$T" ] || exit 1
T=$(cd "$T" && pwd -P); : "${T:?}"
SH=$(command -v sh); LS=$(command -v ls)
nap() { sleep 0.1 2>/dev/null || usleep 100000; }                                  # an old busybox knows whole seconds only
wipe() { for w_ in "$@"; do rm -rf "${T:?}/${w_:?}"; done; }                        # names inside our temp folder only; an empty one stops the test
trap 'n=0; until rm -rf "${T:?}" 2>/dev/null || [ $n -ge 50 ]; do n=$((n + 1)); nap; done' EXIT
mkdir -p "$T/bin" "$T/iso" "$T/proc/100"
u=media/usb1/sda1; r=shm/extendrr; U="$T/$u"; R="$T/$r"; L="$U/ExtendRR_LOG/attempt-1/log.txt"
TOOLPATH=$(dirname "$(command -v sha1sum)")
sum() { sha1sum "$1" | cut -d' ' -f1; }
stat_line() { echo "$1 (r b) p) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 $2 20 21"; }
printf 'player' > "$T/rbp"; printf 'libdl' > "$T/libdl"; printf 'library' > "$T/extendrr_test.so"; gzip -9 -n -c "$T/extendrr_test.so" > "$T/iso/extendrr_test.so.gz"; printf 'watcher' > "$T/iso/extendrr_asleep.so"
{ echo '#!/bin/sh'; echo 'exit 0'; } > "$T/bin/sleep"
{ echo '#!/bin/sh'; echo "echo x >> '$T/synced'"; } > "$T/bin/sync"
{ echo '#!/bin/sh'; echo "T='$T'"; echo 'echo $(cat "$T/pids")'; } > "$T/bin/pidof"
{ echo '#!/bin/sh'; echo "echo '$T/rbp'"; } > "$T/bin/readlink"
# the program that waits: notes what it was given and in which folder it is, and is process 200 of this player
{ echo '#!/bin/sh'; echo "T='$T'"; cat <<'EOS'
printf '%s\n' "$@" > "$T/asleep.args"; pwd > "$T/asleep.pwd"
[ ! -f "$T/asleep_rc" ] || exit "$(cat "$T/asleep_rc")"
: > "$T/shm/extendrr/asleep.log"; mkdir -p "$T/proc/200"; cp "$T/stat200" "$T/proc/200/stat"
EOS
} > "$T/iso/asleep"
# the injector: notes what it is given; the watcher says "here", and the program beside it writes that it waits
{ echo '#!/bin/sh'; echo "T='$T'"; cat <<'EOS'
printf '%s\n' "$@" > "$T/injector.args"; echo "${2##*/}" >> "$T/injected"
[ ! -f "$T/inject_fail" ] || { echo 'RESULT=CALL_TIMEOUT'; exit 5; }
echo RESULT=INJECT_OK
case $2 in
    *extendrr_asleep.so) echo '41000000-41001000 r-xp extendrr_asleep.so' >> "$T/proc/100/maps"; [ -f "$T/watcher_mute" ] || echo '5000 ASLEEP=WAITING 200 777' >> "$T/shm/extendrr/asleep.log" ;;
    *) printf '1 tid=8 extendrr v0.0 (test) loaded pid=100 is_msg_thread=1\n2 tid=9 CORE_READY\n' >> "$T/shm/extendrr/extendrr.log" ;;
esac
EOS
} > "$T/iso/rbp_inject"
chmod +x "$T"/bin/* "$T/iso/rbp_inject" "$T/iso/asleep"; cp -R "$T/iso" "$T/iso.good"
moved() {     # a script with its paths in our folder
    sed -e "s/@INJECTOR_SHA1@/$(sum "$T/iso/rbp_inject")/" -e "s/@UILIB_SHA1@/$(sum "$T/extendrr_test.so")/" -e "s/@WATCHER_SHA1@/$(sum "$T/iso/extendrr_asleep.so")/" -e "s/@ASLEEP_SHA1@/$(sum "$T/iso/asleep")/" \
        -e "s|^RBP_SHA1=.*|RBP_SHA1=$(sum "$T/rbp")|" -e "s|^LIBDL_SHA1=.*|LIBDL_SHA1=$(sum "$T/libdl")|" -e "s/@VER@/0.0/g" -e "s/@BUILD@/test/g" \
        -e "s|/root/pdj/rbp|$T/rbp|" -e "s|/lib/libdl.so.2|$T/libdl|" -e "s|/mnt/iso|$T/iso|g" -e "s|/dev/shm|$T/shm|g" -e "s|/proc/|$T/proc/|g" \
        -e "s|/media/usb\[0-9\]|$T/media/usb[0-9]|" -e "s|^PATH=.*|PATH='$T/bin:$TOOLPATH:/usr/bin:/bin:/usr/sbin:/sbin'|" -e "s|^ROOT_UID=0|ROOT_UID=$(id -u)|"
}
sh tools/asleep_script.sh > "$T/whole"; moved < "$T/whole" > "$T/asleep.sh"; moved < src/loader/autoexec.in.sh > "$T/normal.sh"

fails=0; checks=0
ok() { checks=$((checks + 1)); if eval "$1"; then echo "PASS $2"; else echo "FAIL $2"; fails=$((fails + 1)); fi; }
boot() {      # the player was just switched on, with a stick that has two settings
    wipe shm media proc iso injector.args asleep.args asleep_rc inject_fail watcher_mute synced
    mkdir -p "$T/shm" "$U" "$T/proc/100" "$T/proc/self"; cp -R "$T/iso.good" "$T/iso"; chmod 1777 "$T/shm"
    echo "23 1 8:1 / $U rw - vfat /dev/sda1 rw" > "$T/proc/self/mountinfo"; echo 100 > "$T/pids"; stat_line 200 777 > "$T/stat200"
    printf 'player' > "$T/rbp"; printf 'libdl' > "$T/libdl"; stat_line 100 12345 > "$T/proc/100/stat"; echo '08000000-09000000 r-xp rbp' > "$T/proc/100/maps"; : > "$T/injected"
    printf 'name = test\nmenu = on\n' > "$U/ExtendRR.txt"
}
run() { RC=0; PATH="$T/bin:$PATH" "$SH" "$T/${1:-asleep}.sh" "$U" > "$T/run.out" 2>&1 || RC=$?; n=$(wc -l < "$T/injected" | tr -d ' '); }
again() { wipe "$u/ExtendRR_LOG"; run "${1:-asleep}"; i=0; while [ $i -lt 30 ] && [ ! -s "$L" ]; do i=$((i + 1)); nap; done; nap; }      # the stick once more; its log comes later
res() { grep -q "^RESULT=$1\$" "$L" 2>/dev/null; }
woken() { echo '6000 ASLEEP=WOKEN' >> "$R/asleep.log"; echo "7000 ASLEEP_RESULT=$1" >> "$R/asleep.log"; wipe proc/200; }      # both SHIFT were held; how it ended
loaded() { woken 'LOADED ExtendRR runs until power off'; : > "$T/shm/rrmods-test-applied"; echo '40000000-40010000 r-xp extendrr_test.so' >> "$T/proc/100/maps"; printf '8 tid=1 extendrr v0.0 (test) loaded pid=100 is_msg_thread=1\n9 tid=1 CORE_READY\n' > "$R/extendrr.log"; }
# Names, sizes, times and contents of everything. Of our own folder in RAM the time is left out: while it waits, a second insert takes the lock and
# gives it back, which nothing but that time shows. On another deck this folder must not even be there.
state() { ( cd "$T" && for d in media shm; do find "$d" | sort | while read -r f; do if [ "$f" = "$r" ]; then echo "our folder"; else "$LS" -ld "$f"; fi; [ ! -f "$f" ] || sha1sum "$f"; done; done ); }
still() {     # $1 = its name, $2 = script: whatever is there now, the script leaves no trace, times included
    find "$T/media" "$T/shm" -exec touch -t 202001010000 {} \; ; state > "$T/before"; : > "$T/injected"; wipe synced asleep.args
    RC=0; PATH="$T/bin:$PATH" "$SH" "$T/${2:-asleep}.sh" "$U" > "$T/run.out" 2>&1 || RC=$?
    nap; nap; state > "$T/after"
    ok '[ -s "$T/before" ] && cmp -s "$T/before" "$T/after" && [ $RC = 0 ] && [ ! -s "$T/injected" ] && [ ! -e "$T/asleep.args" ] && [ ! -e "$T/synced" ] && [ ! -s "$T/run.out" ]' "$1: not a trace on the stick or in its memory, nothing started, not a word"
}

# (1) The first insert
boot; run
ok 'res ASLEEP_BOTH_SHIFT_START_EXTENDRR && [ "$(cat "$T/injected")" = extendrr_asleep.so ]' "Y1 only the watcher goes into the player, and the log says what to do next"
ok '[ "$(cat "$T/injector.args")" = "$(printf "%s\n" 100 "$R/extendrr_asleep.so" 12345 "$T/rbp")" ]' "Y1b the injector is told pid, start time and program"
ok '[ "$(cat "$T/asleep.args")" = "$(printf "%s\n" 100 12345 "$R/extendrr_test.so" "$(sum "$T/extendrr_test.so")" "$R/rbp_inject" "$(sum "$T/iso/rbp_inject")" "$T/shm/rrmods-test-applied")" ] && [ "$(cat "$T/asleep.pwd")" = / ]' "Y1c the program that waits is told the same, with both checksums, and its folder is not the stick"
ok 'cmp -s "$R/extendrr_test.so" "$T/extendrr_test.so" && [ -e "$T/shm/rrmods-asleep-applied" ] && [ ! -e "$T/shm/rrmods-test-applied" ] && grep -q "^menu = on" "$R/config"' "Y1d library and settings lie ready in RAM; the mark says asleep, not loaded"
ok '[ -z "$("$LS" "$R" | grep -E "next|tmp|loader.lock")" ]' "Y1e nothing half done is left there"

# (2) Once more while it waits: nothing at all. Also with other settings on the stick
still "Y2 the stick again while it waits"
echo 'menu = off' > "$U/ExtendRR.txt"; still "Y2b with other settings"

# (3) After the one try
boot; run; loaded; echo 'menu = off' > "$U/ExtendRR.txt"; : > "$T/injected"; again
ok 'res ALREADY_LOADED && [ ! -s "$T/injected" ] && grep -q "^menu = off" "$R/config"' "Y3 it was woken: the stick is a normal one now, new settings are taken over, nothing is loaded again"
ok 'grep -q "^ASLEEP_LOG 7000 ASLEEP_RESULT=LOADED" "$L" && [ -s "$U/ExtendRR_LOG/attempt-1/extendrr_log.txt" ]' "Y3b and both logs come to the stick"
boot; run; woken 'LIBRARY_REFUSED nothing was loaded'; : > "$T/injected"; again; ok 'res ASLEEP_TRY_IS_OVER_REBOOT_FIRST && [ ! -s "$T/injected" ] && grep -q "LIBRARY_REFUSED" "$L"' "Y4 the try failed: told why, no second one"
boot; run; wipe proc/200; : > "$T/injected"; again; ok 'res ASLEEP_TRY_IS_OVER_REBOOT_FIRST && [ ! -s "$T/injected" ]' "Y5 the program that waits is gone: told, no second one"
boot; run; stat_line 200 778 > "$T/proc/200/stat"; : > "$T/injected"; again; ok 'res ASLEEP_TRY_IS_OVER_REBOOT_FIRST && [ ! -s "$T/injected" ]' "Y5b another program has its number: the same"

# (4) What goes wrong on the way: never a second try into a player that was touched, and never a mark on one that was not
boot; echo 4 > "$T/asleep_rc"; run; ok 'res ASLEEP_NOT_STARTED && [ "$n" = 0 ] && [ ! -e "$T/shm/rrmods-asleep-applied" ]' "Y6 the program that waits does not start: the player is not touched"
wipe asleep_rc "$u/ExtendRR_LOG"; run; ok '[ "$n" = 1 ] && res ASLEEP_BOTH_SHIFT_START_EXTENDRR' "Y6b and the next insert may try again"
boot; : > "$T/inject_fail"; run; ok 'res WATCHER_INJECT_FAILED_CHECK_LOG && [ -e "$T/shm/rrmods-asleep-applied" ]' "Y7 the injector fails: told"; wipe inject_fail; : > "$T/injected"; again; ok '[ ! -s "$T/injected" ] && res ASLEEP_TRY_IS_OVER_REBOOT_FIRST' "Y7b no second try"
boot; : > "$T/watcher_mute"; run; ok 'res WATCHER_NOT_CONFIRMED_CHECK_LOG && [ "$n" = 1 ]' "Y8 the watcher does not say it is here: told, and it does not wait for ever"
bad=; for f in rbp_inject extendrr_test.so.gz extendrr_asleep.so asleep; do
    boot; case $f in *.gz) echo x | gzip -c > "$T/iso/$f" ;; *) echo x >> "$T/iso/$f" ;; esac; run; { [ "$n" = 0 ] && [ ! -e "$T/shm/rrmods-asleep-applied" ] && [ ! -e "$T/asleep.args" ] && grep -q '^RESULT=.*IDENTITY_REFUSED$' "$L"; } || bad="$bad $f-changed"
    boot; wipe "iso/$f"; run; { [ "$n" = 0 ] && [ ! -e "$T/shm/rrmods-asleep-applied" ] && [ ! -e "$T/asleep.args" ] && grep -q '^RESULT=' "$L"; } || bad="$bad $f-missing"
done; ok '[ -z "$bad" ]' "Y9 each of the four files changed or missing: refused before anything is started$bad"
boot; ln -s "$T/nowhere" "$T/shm/rrmods-asleep-applied"; run; ok '[ "$n" = 0 ] && [ ! -e "$T/nowhere" ]' "Y10 a link in the place of the mark: nothing is started, nothing is written through it"
boot; printf 'no setting at all\n' > "$U/ExtendRR.txt"; run; ok '[ "$n" = 0 ] && res SETTINGS_EMPTY_REFUSED && [ ! -e "$T/asleep.args" ]' "Y11 settings that are none: refused, as with a normal stick"

# (5) Two sticks in the same moment
# Each is a living process of this player, as on a real one: without that the lock of the other would count as a dead loader's
{ echo "T='$T'; mkdir -p \"\$T/proc/\$\$\"; echo \"\$\$ (sh) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 \$2 20 21\" > \"\$T/proc/\$\$/stat\""; echo "PATH=\"\$T/bin:\$PATH\"; exec '$SH' \"\$T/asleep.sh\" \"\$1\""; } > "$T/living.sh"
none=0; two=0; k=0; while [ $k -lt "${PAIRS:-12}" ]; do k=$((k + 1)); boot; "$SH" "$T/living.sh" "$U" 4001 > /dev/null 2>&1 & a=$!; "$SH" "$T/living.sh" "$U" 4002 > /dev/null 2>&1 & b=$!; wait $a || :; wait $b || :
    case $(wc -l < "$T/injected" | tr -d ' ') in 1) ;; 0) none=$((none + 1)) ;; *) two=$((two + 1)) ;; esac; done; ok '[ $none$two = 00 ]' "Y12 two of them at once, $k times: one watcher each time (none: $none, two: $two)"

# (6) First come, first served: one power-on, one ExtendRR
boot; run; : > "$T/injected"; wipe "$u/ExtendRR_LOG"; run normal; ok 'res ASLEEP_PRESS_BOTH_SHIFT_OR_REBOOT_FIRST && [ "$n" = 0 ] && [ ! -e "$T/shm/rrmods-test-applied" ]' "Z1 a normal stick while it waits: nothing is loaded, the log says what to do"
still "Z2 and the waiting one is as it was"
boot; run; loaded; echo 'menu = off' > "$U/ExtendRR.txt"; : > "$T/injected"; again normal; ok 'res ALREADY_LOADED && [ ! -s "$T/injected" ] && grep -q "^menu = off" "$R/config"' "Z3 a normal stick of the same version after it was woken: a second insert like any other"
boot; run; woken 'LOAD_FAILED x'; : > "$T/injected"; wipe "$u/ExtendRR_LOG"; run normal; ok '[ "$n" = 0 ] && res ASLEEP_PRESS_BOTH_SHIFT_OR_REBOOT_FIRST' "Z4 a normal stick after a try that failed: not into this player any more"
boot; run normal; ok 'res LOADED && [ "$(cat "$T/injected")" = extendrr_test.so ]' "Z5 a normal stick alone: loads at once, as always"
echo '40000000-40010000 r-xp extendrr_test.so' >> "$T/proc/100/maps"; : > "$T/injected"; again; ok 'res ALREADY_LOADED && [ ! -s "$T/injected" ] && [ ! -e "$T/shm/rrmods-asleep-applied" ] && [ ! -e "$T/asleep.args" ]' "Z6 this stick after a normal one: ExtendRR runs already, no watcher"
later() { i=0; while [ $i -lt 100 ] && [ ! -s "$L" ]; do i=$((i + 1)); sleep 0.1; done; }      # its note comes in the background
bad=; for m in rrfx-v1.0.16-applied rrmods-v1.1.1-applied rrmods-v1.2.0-test14-applied; do boot; : > "$T/shm/$m"; run; later; { [ "$n" = 0 ] && grep -q '^RESULT=OTHER_BUILD_ACTIVE' "$L" && [ ! -e "$T/asleep.args" ]; } || bad="$bad $m"; done
for m in rrfx_ui3.so rrmods_v110.so rrmodx_v1.2.0.so extendrr_other.so; do boot; echo "42000000-42010000 r-xp $m" >> "$T/proc/100/maps"; run; later; { [ "$n" = 0 ] && grep -q '^RESULT=OTHER_BUILD_LOADED' "$L" && [ ! -e "$T/asleep.args" ]; } || bad="$bad $m"; done
ok '[ -z "$bad" ]' "Z7 any other version of ours since power-on, by its mark or in the player's memory: no watcher$bad"

# (7) The owner's rule: on any player that is not an XDJ-RR with 1.08 the stick does NOTHING
other() { boot; mkdir -p "$U/RRMODX_LOG/attempt-1" "$U/Contents"; mv "$U/ExtendRR.txt" "$U/RRMODX.txt"; echo old > "$U/RRMODX_LOG/attempt-1/log.txt"; echo song > "$U/Contents/a.mp3"; echo its > "$T/shm/its_own"; eval "$2"; still "$1"; }
other "O1 another deck, without our player's program" 'wipe rbp'
other "O2 another firmware: another program" 'printf "another player" > "$T/rbp"'
other "O3 the right program with another libdl" 'printf "another libdl" > "$T/libdl"'
other "O4 the right program without a libdl" 'wipe libdl'

# (8) Each tool of the player missing. On another deck: still no trace. On the right one: it ends, and there is a watcher in the player only together
# with everything that belongs to it.
TOOLS='awk cat chmod cp cut date grep gunzip head ln ls mkdir mv pidof readlink rm rmdir sed sha1sum sleep sync tail touch tr wc id sort find cmp usleep'
few() {       # $1 = the tool that is not there
    wipe few; mkdir "$T/few"
    for c in sh gzip $TOOLS; do [ "$c" != "$1" ] || continue; if [ -e "$T/bin/$c" ]; then cp "$T/bin/$c" "$T/few/$c"; else f=$(command -v $c) || continue; case $f in /*) ln -s "$f" "$T/few/$c" ;; *) printf '#!%s\n%s "$@"\n' "$SH" "$c" > "$T/few/$c"; chmod +x "$T/few/$c" ;; esac; fi; done
    sed "s|^PATH=.*|PATH='$T/few'|" "$T/asleep.sh" > "$T/few.sh"
}
bad=; trace=; went=0
for t in $TOOLS; do
    few "$t"
    boot; RC=0; "$SH" "$T/few.sh" "$U" > "$T/run.out" 2>&1 || RC=$?; n=$(wc -l < "$T/injected" | tr -d ' ')
    if [ "$n" = 0 ]; then [ ! -e "$T/asleep.args" ] || bad="$bad $t"; else went=$((went + 1)); { [ "$n" = 1 ] && [ -e "$T/asleep.args" ] && [ -e "$T/shm/rrmods-asleep-applied" ] && cmp -s "$R/extendrr_test.so" "$T/extendrr_test.so" && cmp -s "$R/rbp_inject" "$T/iso.good/rbp_inject" && [ -s "$R/config" ]; } || bad="$bad $t"; fi
    boot; printf "another player" > "$T/rbp"; find "$T/media" "$T/shm" -exec touch -t 202001010000 {} \; ; state > "$T/before"; "$SH" "$T/few.sh" "$U" > "$T/run.out" 2>&1 || :; state > "$T/after"; cmp -s "$T/before" "$T/after" || trace="$trace $t"
done
ok '[ -z "$bad" ] && [ $went -ge 3 ]' "X1 each tool missing on the right player: all of it or nothing ($went times all of it)$bad"
ok '[ -z "$trace" ]' "X2 each tool missing on another player: no trace$trace"

# (9) The parts of the normal loader are taken word for word: a part that is not there any more stops the build
sed 's/^# Never mix with another build.*/# gone/' src/loader/autoexec.in.sh > "$T/changed"; ok '! sh tools/asleep_script.sh "$T/changed" > /dev/null 2>&1' "P1 a part cannot be found: no script"
grep -v '^until ln' src/loader/autoexec.in.sh > "$T/changed"; ok '! sh tools/asleep_script.sh "$T/changed" > /dev/null 2>&1' "P2 a part without its lock: no script"
[ $fails = 0 ] && echo "RESULT ALL_PASS ($checks checks)" || { echo "RESULT FAIL ($fails of $checks)"; exit 1; }
