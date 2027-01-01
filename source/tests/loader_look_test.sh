#!/bin/sh
# loader_look_test.sh -- ExtendRR: two small parts of the loader (src/loader/autoexec.in.sh): the line START, which says in which socket the stick
# is and whether it was in from the start, and the start of the look at the flash, which only a private test stick has (src/loader/storage_look.c).
# Both parts are cut out of the real script and run on a folder tree that looks like the player's.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
set -u
cd "$(dirname "$0")/.."
S=$PWD/src/loader/autoexec.in.sh
T=$(mktemp -d); [ -d "$T" ] || exit 1; T=$(cd "$T" && pwd -P)
trap 'rm -rf "$T"' EXIT
fails=0; checks=0
ok() { checks=$((checks + 1)); if eval "$1"; then echo "PASS $2"; else echo "FAIL $2"; fails=$((fails + 1)); fi; }
sed -n -e '/^stamp() {/p' -e '/^start_said() {/,/^}/p' "$S" | sed "s|/proc/uptime|$T/uptime|" > "$T/start.sh"
sed -n '/--- storage look begin/,/--- storage look end/p' "$S" > "$T/look.sh"
[ -s "$T/start.sh" ] && [ -s "$T/look.sh" ] || { echo "FAIL the two parts are not in $S"; exit 1; }
. "$T/start.sh"

# ---- START ----
SYSBLOCK=$T/sys/block; mkdir -p "$SYSBLOCK"; echo "19.23 30.00" > "$T/uptime"; RBP_START=1155; TIMES=; T_BEGIN=; stamp begin
in_() {       # $1 disk, $2 port path below devices/, $3 ms the stick is seen, $4 ms its hub
    d=$T/sys/devices/$2; mkdir -p "$d/power" "${d%/*}/power" "$d/${2##*/}:1.0/host0/target0:0:0/0:0:0:0/block/$1"
    echo "$3" > "$d/power/connected_duration"; echo "$4" > "${d%/*}/power/connected_duration"; echo SECRET9876 > "$d/serial"; echo "Somebody's stick" > "$d/product"
    rm -f "$SYSBLOCK/$1"; ln -s "../devices/$2/${2##*/}:1.0/host0/target0:0:0/0:0:0:0/block/$1" "$SYSBLOCK/$1"
}
in_ sda platform/fsl-ehci.1/usb2/2-1/2-1.2 11900 12300; usb=/media/usb1/sda1
ok '[ "$(start_said)" = "USB 1, 19.2 s after power-on, 7.7 s after the player began. The stick was in from the start: yes (seen 0.4 s after its socket)" ]' "S1 the stick was in at power-on: the socket, the times, and yes"
in_ sdb platform/fsl-ehci.1/usb2/2-1/2-1.1 2100 48300; usb=/media/usb2/sdb1; echo "55.31 90.00" > "$T/uptime"; stamp later; was=$T_BEGIN; T_BEGIN=; stamp again
ok '[ "$(start_said)" = "USB 2, 55.3 s after power-on, 43.8 s after the player began. The stick was in from the start: no (seen 46.2 s after its socket)" ]' "S2 put in later: no"
in_ sdc platform/fsl-ehci.0/usb1/1-1 4000 20000; usb=/media/usb1/sdc; ok 'start_said | grep -q "^USB 1, .* no (seen 16.0 s after its socket)$"' "S3 a stick without partitions, on the other bus"
rm "$T/sys/devices/platform/fsl-ehci.0/usb1/1-1/power/connected_duration"; ok 'start_said | grep -q "in from the start: not known$"' "S4 the kernel does not say for how long: not known"
usb=/media/usb3/sdz9; ok '[ "$(start_said | grep -c "^USB 3, .*not known$")" = 1 ]' "S5 a disk that is not there: not known, no error text"
ok '! { usb=/media/usb1/sda1 start_said; usb=/media/usb2/sdb1 start_said; } | grep -qiE "SECRET|Somebody"' "S6 neither the stick's number nor its name"
ok '[ "$was" = 19.23 ] && [ "$TIMES" = " begin=19.23 later=55.31 again=55.31" ]' "S8 the time stamps: every step with the clock of that moment, and the first one stays the beginning"
rm "$T/uptime"; T_BEGIN=; ok '[ -z "$(start_said 2>&1 | grep -v "uptime")" ]' "S7 no clock: an empty line, and the loader goes on"

# ---- the look ----
bin=$T/bin; mkdir -p "$bin" "$T/iso" "$T/ram"; { echo '#!/bin/sh'; echo "[ \"\$1 \$2\" = '-n 19' ] || exit 9; shift 2; pwd > '$T/ran'; echo \"\$0 \$*\" > /dev/null; exec \"\$@\""; } > "$bin/nice"; chmod +x "$bin/nice"
{ echo '#!/bin/sh'; echo "echo looked >> '$T/ran'; sleep 1; echo late >> '$T/ran'"; } > "$T/iso/storage_look"
sha1_of() { s=$(sha1sum "$1" 2>/dev/null) || return 1; echo "${s%% *}"; }
log() { echo "$*" >> "$T/log"; }
RAM=$T/ram; CFG=$T/ram/config; STORAGE_SRC=$T/iso/storage_look; GOOD=$(sha1_of "$STORAGE_SRC"); PATH=$bin:$PATH
go() { rm -rf "$T/ran" "$T/log" "$RAM/storage_look"; : > "$T/log"; echo "$1" > "$CFG"; . "$T/look.sh"; n=0; while [ $n -lt 10 ] && ! grep -q looked "$T/ran" 2>/dev/null; do n=$((n + 1)); sleep 0.1 2>/dev/null || sleep 1; done; }
STORAGE_SHA1=@STORAGE_SHA1@; go "storage_look = on"; ok '[ ! -e "$T/ran" ] && [ ! -s "$T/log" ] && [ ! -e "$RAM/storage_look" ]' "L1 as it is in every public package, no program in it: nothing, whatever the setting says"
STORAGE_SHA1=$GOOD; go "menu = on"; ok '[ ! -e "$T/ran" ] && [ ! -s "$T/log" ] && [ ! -e "$RAM/storage_look" ]' "L2 a test stick without the setting: nothing"
go "storage_look = off"; ok '[ ! -e "$T/ran" ] && [ ! -s "$T/log" ]' "L2b nor with off"
a=$(date +%s); go "storage_look = on"; b=$(date +%s); n=0; while [ $n -lt 15 ] && ! grep -q late "$T/ran" 2>/dev/null; do n=$((n + 1)); sleep 1; done; grep -q late "$T/ran" && l=1 || l=0; ok '[ "$(head -n 1 "$T/ran")" = / ] && grep -q looked "$T/ran" && [ $l = 1 ] && grep -q "STORAGE_LOOK=STARTED" "$T/log" && [ $((b - a)) -le 2 ]' "L3 on: started from the copy in RAM, in the folder /, behind everything else, and the loader does not wait for it"
echo x >> "$T/iso/storage_look"; go "storage_look = on"; ok '[ ! -e "$T/ran" ] && grep -q "STORAGE_LOOK=REFUSED" "$T/log" && [ ! -e "$RAM/storage_look" ] && [ ! -e "$RAM/storage_look.next" ]' "L4 another program: refused, nothing is left"
rm "$T/iso/storage_look"; go "storage_look = on"; ok '[ ! -e "$T/ran" ] && grep -q "STORAGE_LOOK=REFUSED" "$T/log"' "L5 no program: refused"

# ---- the program's own text: what it could do to the flash ----
P=src/loader/storage_look.c
ok '[ "$(grep -c "NR_ioctl, fd, " $P)" = 2 ] && grep -q "0x40084d0b" $P && grep -q "0x80104d12" $P' "T1 two questions to the kernel about a part, both only ask: is this block bad, how many bits were repaired"
ok '[ "$(grep -c "\"/dev/mtd\"" $P)" = 1 ] && grep -q "O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0, 0" $P && ! grep -vE "^ *[/*]|/\*.*(fw_setenv|flash_erase|nandwrite)" $P | grep -qE "O_RDWR|MEMERASE|MEMWRITE|MEMSETBADBLOCK|NR_execve|NR_mount"' "T2 the parts are opened for reading, there is no erase, no write, no mark, no other program and no mount in it"
[ $fails = 0 ] && echo "RESULT ALL_PASS ($checks checks)" || { echo "RESULT FAIL ($fails of $checks)"; exit 1; }
