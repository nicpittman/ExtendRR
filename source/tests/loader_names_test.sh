#!/bin/sh
# loader_names_test.sh -- ExtendRR: host test of the names the loader looks for on a stick. ExtendRR.txt counts, RRMODS.txt when there is
# no ExtendRR.txt (a stick from before the new name), neither: nothing happens and nothing is written. The logs go to ExtendRR_LOG.
# Runs the real src/loader/autoexec.in.sh as loader_sync_test.sh does: its fixed paths in a temp folder, small stand-ins for the rest.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d); [ -d "$T" ] || exit 1
trap 'n=0; until rm -rf "$T" 2>/dev/null || [ $n -ge 50 ]; do n=$((n + 1)); nap; done' EXIT      # a re-insert writes its log in the background: it may still be at it
nap() { sleep 0.1 2>/dev/null || usleep 100000; }      # the player's own busybox knows whole seconds only
mkdir -p "$T/bin" "$T/iso" "$T/proc/100"
U="$T/media/usb1/sda1"
printf 'player' > "$T/rbp"; printf 'libdl' > "$T/libdl"; printf 'library' > "$T/extendrr_test.so"; gzip -9 -n -c "$T/extendrr_test.so" > "$T/iso/extendrr_test.so.gz"
echo "12.34 5.6" > "$T/proc/uptime"; echo "100 (rbp) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 12345 20" > "$T/proc/100/stat"
sum() { sha1sum "$1" | cut -d' ' -f1; }
{ echo '#!/bin/sh'; echo 'exit 0'; } > "$T/bin/sync"; cp "$T/bin/sync" "$T/bin/sleep"
{ echo '#!/bin/sh'; echo 'echo 100'; } > "$T/bin/pidof"
{ echo '#!/bin/sh'; echo "echo '$T/rbp'"; } > "$T/bin/readlink"
{ echo '#!/bin/sh'; echo "T='$T'"; echo 'echo RESULT=INJECT_OK; echo x >> "$T/injected"; echo "12344 tid=1 extendrr v0.0 (test) loaded pid=100 is_msg_thread=1" > "$T/shm/extendrr/extendrr.log"; echo "12345 tid=2 CORE_READY" >> "$T/shm/extendrr/extendrr.log"'; } > "$T/iso/rbp_inject"
for f in sync pidof readlink sleep; do chmod +x "$T/bin/$f"; done; chmod +x "$T/iso/rbp_inject"
sed -e "s/@INJECTOR_SHA1@/$(sum "$T/iso/rbp_inject")/" -e "s/@UILIB_SHA1@/$(sum "$T/extendrr_test.so")/" -e "s/@VER@/0.0/g" -e "s/@BUILD@/test/" \
    -e "s|^RBP_SHA1=.*|RBP_SHA1=$(sum "$T/rbp")|" -e "s|^LIBDL_SHA1=.*|LIBDL_SHA1=$(sum "$T/libdl")|" \
    -e "s|/root/pdj/rbp|$T/rbp|" -e "s|/lib/libdl.so.2|$T/libdl|" -e "s|/mnt/iso|$T/iso|g" -e "s|/dev/shm|$T/shm|g" \
    -e "s|/proc/|$T/proc/|g" -e "s|/media/usb\[0-9\]|$T/media/usb[0-9]|" -e "s|^PATH=.*|PATH='$T/bin:$PATH'|" -e "s|^ROOT_UID=0|ROOT_UID=$(id -u)|" \
    src/loader/autoexec.in.sh > "$T/autoexec.sh"
# boot: a player that was just switched on, with an empty stick
boot() { k=0; until rm -rf "$T/shm" "$T/media" 2>/dev/null; do k=$((k + 1)); [ $k -lt 50 ] || { echo "FAIL the folders of the run before cannot be removed"; exit 1; }; nap; done; mkdir -p "$T/shm" "$U"; : > "$T/proc/100/maps"; : > "$T/injected"; }
run() { usb="$U" PATH="$T/bin:$PATH" sh "$T/autoexec.sh" "$U" < /dev/null; n=$(wc -l < "$T/injected" | tr -d ' '); }
new() { printf 'name = new\nmenu = on\n' > "$U/ExtendRR.txt"; }
old() { printf 'name = old\nmenu = on\n' > "$U/RRMODS.txt"; }
fails=0
ok() { if eval "$1"; then echo "PASS $2"; else echo "FAIL $2"; fails=$((fails + 1)); fi; }
L="$U/ExtendRR_LOG/attempt-1/log.txt"
later() { i=0; while [ $i -lt 100 ] && [ ! -s "$L" ]; do i=$((i + 1)); nap; done; }      # the note that is written to the stick in the background

boot; echo song > "$U/song.mp3"; run
ok '[ "$n" = 0 ] && [ "$(ls "$U")" = song.mp3 ] && [ -z "$(ls "$T/shm")" ]' "N1 neither file: nothing is loaded, nothing is written, on the stick or in memory"
boot; new; run
ok '[ "$n" = 1 ] && grep -q "^RESULT=LOADED" "$L" && grep -q "^CORE=READY" "$L" && grep -q "^SETTING name = new" "$L"' "N2 ExtendRR.txt: loaded, with its settings, the log in ExtendRR_LOG"
ok '[ -f "$U/ExtendRR_LOG/attempt-1/extendrr_log.txt" ] && [ ! -e "$U/RRMODS_LOG" ] && [ ! -e "$U/RRMODS.txt" ]' "N3 the mods own log beside it, nothing under an old name"
boot; old; cp "$U/RRMODS.txt" "$T/before"; run
ok '[ "$n" = 1 ] && grep -q "^RESULT=LOADED" "$L" && grep -q "^SETTING name = old" "$L"' "N4 only RRMODS.txt, an older stick: loaded, with its settings"
ok 'cmp -s "$U/RRMODS.txt" "$T/before" && [ ! -e "$U/ExtendRR.txt" ]' "N5 and that file is not touched, moved or copied"
boot; old; new; run
ok '[ "$n" = 1 ] && grep -q "^SETTING name = new" "$L" && ! grep -q "name = old" "$L"' "N6 both: ExtendRR.txt counts"
boot; old; mkdir -p "$U/RRMODS_LOG/attempt-1"; echo mine > "$U/RRMODS_LOG/attempt-1/log.txt"; echo 9 > "$U/RRMODS_LOG/scores.txt"; run
ok '[ -f "$L" ] && [ "$(cat "$U/RRMODS_LOG/attempt-1/log.txt")" = mine ] && [ "$(ls "$U/RRMODS_LOG" | wc -l | tr -d " ")" = 2 ]' "N7 the older logs folder stays as it is, new logs go to ExtendRR_LOG"
boot; new; : > "$U/ExtendRR_LOG"; run
ok '[ "$n" = 1 ] && grep -q "name = new" "$T/shm/extendrr/config"' "N8 the logs folder cannot be made: the mods load all the same"
# a re-insert: the library is loaded, one copy of the log is made in the background
for name in new old; do
    boot; $name; echo "40000000-40010000 r-xp extendrr_test.so" > "$T/proc/100/maps"; run
    i=0; while [ $i -lt 100 ] && [ ! -s "$L" ]; do i=$((i + 1)); nap; done
    ok '[ "$n" = 0 ] && grep -q "UILIB=ALREADY_LOADED" "$L"' "N9 a re-insert, the stick has the $name name: not loaded twice, the log is written"
done
# another version of the mods in this power-on: before the new name, and with it
for mark in rrfx-v3-applied rrmods-v1.1.0-applied; do
    boot; new; : > "$T/shm/$mark"; run; later
    ok '[ "$n" = 0 ] && grep -q "^RESULT=OTHER_BUILD_ACTIVE" "$L"' "N10 $mark is there: nothing is loaded on top"
done
for lib in rrmods_v1.1.0.so rrmodx_v8.so extendrr_v9.so; do      # OLD_NAME
    boot; new; echo "40000000-40010000 r-xp $lib" > "$T/proc/100/maps"; run; later
    ok '[ "$n" = 0 ] && grep -q "^RESULT=OTHER_BUILD_LOADED" "$L"' "N11 $lib is in the player: nothing is loaded on top"
done
# one version runs, with its settings in memory, and a stick with another one goes in
running() { mkdir -p "$T/shm/extendrr"; chmod 700 "$T/shm/extendrr"; printf '#for v9\nname = running\n' > "$T/shm/extendrr/config"; echo "its log" > "$T/shm/extendrr/extendrr.log"; echo picture > "$T/shm/extendrr/shot-1.raw"; : > "$T/shm/rrmods-v9-applied"
    echo "40000000-40010000 r-xp extendrr_v9.so" > "$T/proc/100/maps"; (cd "$T/shm" && find . -type f -exec cksum {} + | sort) > "$T/before"; }
unchanged() { (cd "$T/shm" && find . -type f ! -name 'attempt-*' ! -name xrr_defer.sh -exec cksum {} + | sort) | cmp -s - "$T/before"; }
{ echo '#!/bin/sh'; echo "while [ ! -e '$T/go' ]; do /bin/sleep 0.05; done"; } > "$T/bin/sleep"; rm -f "$T/go"
boot; new; mkdir -p "$U/RRMODX_LOG"; echo mine > "$U/RRMODX_LOG/playlists.txt"; running; run      # OLD_NAME
ok '[ "$n" = 0 ] && unchanged' "V1 another version runs: nothing is loaded, and its settings, its log and its files in memory are as they were"
ok '[ ! -e "$U/ExtendRR_LOG" ] && [ -f "$U/RRMODX_LOG/playlists.txt" ]' "V2 and nothing is written to the stick while the player mounts it"      # OLD_NAME
: > "$T/go"; later
ok 'grep -q "^RESULT=OTHER_BUILD_ACTIVE" "$L" && ! grep -q "^SETTING " "$L" && unchanged' "V3 a while later the stick has the reason, and still nothing else has changed"
printf '#!/bin/sh\nexit 0\n' > "$T/bin/sleep"
boot; new; run; : > "$T/injected"; rm -rf "$U/ExtendRR_LOG"
echo "40000000-40010000 r-xp extendrr_test.so" > "$T/proc/100/maps"; printf 'name = again\n' > "$U/ExtendRR.txt"; run; later
ok '[ "$n" = 0 ] && grep -q "^RESULT=ALREADY_LOADED" "$L" && [ "$(cat "$T/shm/extendrr/config")" = "$(printf "#for test\nname = again")" ]' "V4 the same version again: its settings count, as before, and say whose they are"
rm -rf "$U/ExtendRR_LOG"; echo 0123456789012345678901234567890123456789 > "$T/shm/rrmods-test-applied"; printf 'name = rebuilt\n' > "$U/ExtendRR.txt"; run; later
ok '[ "$n" = 0 ] && grep -q "^RESULT=OTHER_BUILD_ACTIVE" "$L" && grep -q "name = again" "$T/shm/extendrr/config"' "V5 the same name, but another build of it: treated as another version"
rm -rf "$U/ExtendRR_LOG"; : > "$T/shm/rrmods-test-applied"; run; later
ok 'grep -q "^RESULT=ALREADY_LOADED" "$L"' "V6 a mark of ours without a checksum: as before"
boot; new; run
ok '[ -e "$T/shm/rrmods-test-applied" ]' "N12 our own mark has the name that a stick with an older version looks for"
# the name in between, RRMODX (December 2026): OLD_NAME
mid() { printf 'name = mid\\nmenu = on\\n' > "$U/RRMODX.txt"; }      # OLD_NAME
boot; old; mid; run
ok '[ "$n" = 1 ] && grep -q "^SETTING name = mid" "$L" && [ -f "$U/RRMODX.txt" ]' "N13 RRMODX.txt and RRMODS.txt: the later of the two counts, and stays"      # OLD_NAME
boot; mid; new; run
ok '[ "$n" = 1 ] && grep -q "^SETTING name = new" "$L"' "N14 ExtendRR.txt beside it: that one"
boot; mid; mkdir -p "$U/RRMODX_LOG/attempt-1" "$U/RRMODX_PROFILES"; echo mine > "$U/RRMODX_LOG/playlists.txt"; echo p > "$U/RRMODX_PROFILES/MY OWN.txt"; echo n > "$U/RRMODX_NOTES.txt"; run      # OLD_NAME
ok '[ "$(cat "$U/ExtendRR_LOG/playlists.txt")" = mine ] && [ -f "$U/ExtendRR_LOG/attempt-2/log.txt" ] && [ -f "$U/ExtendRR_PROFILES/MY OWN.txt" ] && [ "$(cat "$U/ExtendRR_NOTES.txt")" = n ] && [ ! -e "$U/RRMODX_LOG" ]' "N15 what was saved under that name has the new one, and the logs count on"      # OLD_NAME
boot; mid; mkdir -p "$U/RRMODX_LOG" "$U/ExtendRR_LOG"; echo mine > "$U/RRMODX_LOG/playlists.txt"; echo now > "$U/ExtendRR_LOG/playlists.txt"; run      # OLD_NAME
ok '[ "$(cat "$U/RRMODX_LOG/playlists.txt")" = mine ] && [ "$(cat "$U/ExtendRR_LOG/playlists.txt")" = now ]' "N16 both are there: neither is touched"      # OLD_NAME
boot; mid; mkdir -p "$U/RRMODX_LOG"; echo "40000000-40010000 r-xp extendrr_test.so" > "$T/proc/100/maps"; run      # OLD_NAME
ok '[ "$n" = 0 ] && [ -d "$U/RRMODX_LOG" ]' "N17 a re-insert, while the player reads the stick: nothing gets a new name"      # OLD_NAME
[ $fails -eq 0 ] && echo "RESULT ALL_PASS" || { echo "RESULT FAIL ($fails)"; exit 1; }
