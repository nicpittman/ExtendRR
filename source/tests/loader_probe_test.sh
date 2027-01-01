#!/bin/sh
# loader_probe_test.sh -- ExtendRR: host test of the loader's facts about the player's own storage (the lines PROBE in log.txt).
# Takes probe() from src/loader/autoexec.in.sh (between the probe markers) and runs it on a folder tree that looks like the player's: every
# fact is there, nothing personal is, the tree is the same afterwards, a tree with nothing in it is no trouble, and it stops when its time is up.
# Then the text itself: nothing in it can write, and no line of the loader touches the player's storage but to read. That check is tried on
# lines that do write, so that it is known to see them.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
set -u
cd "$(dirname "$0")/.."
S=$PWD/src/loader/autoexec.in.sh
T=$(mktemp -d); [ -d "$T" ] || exit 1
trap 'chmod -R u+w "$T"; rm -rf "$T"' EXIT
fails=0
ok() { if eval "$1"; then echo "PASS $2"; else echo "FAIL $2"; fails=$((fails + 1)); fi; }
part() { sed -n '/--- probe begin/,/--- probe end ---/p' "$1"; }
part "$S" > "$T/f.sh"
grep -q '^probe()' "$T/f.sh" || { echo "FAIL probe: probe() not found between the markers"; exit 1; }
. "$T/f.sh"

# the stand-in for the player: names as on the player, contents made up
R=$T/player
mkdir -p "$R/proc/2659" "$R/proc/1" "$R/proc/77" "$R/tmp" "$R/var/log" "$R/etc/rc.d" "$R/etc/udev/rules.d" "$R/root/pdj" "$R/root/settings" "$R/root/gui/pset/fontdata" \
    "$R/root/gui/pset/imagedata" "$R/root/gui/system/fontdata" "$R/root/gui/system/imagedata/bin/D001"
echo "38.31 60.10" > "$R/proc/uptime"
echo "Linux version 3.0.101-test (someone@somewhere) (gcc version 4.6.2 (x) ) #9 SMP PREEMPT Mon Mar 10 12:43:05 JST 2025" > "$R/proc/version"
printf 'MemTotal:         504312 kB\nMemFree:            6000 kB\n' > "$R/proc/meminfo"      # made-up numbers
printf 'Processor\t: ARMv7 Processor rev 10 (v7l)\nprocessor\t: 0\nprocessor\t: 1\nFeatures\t: swp half neon vfpv3\nCPU part\t: 0xc09\nHardware\t: Some Board\nSerial\t\t: 0123456789abcdef\n' > "$R/proc/cpuinfo"
echo "console=ttymxc0,115200 fec_mac=00-E0-36-12-34-5f mtdparts=gpmi-nand:3M(boot),8M(pdj) ti_bld=1 ip=none video=mxcfb0" > "$R/proc/cmdline"
printf 'USER=root\0HOME=/\0PATH=/sbin:/usr/sbin:/bin:/usr/bin\0SECRET=hush\0' > "$R/proc/2659/environ"; ln -s /root/pdj "$R/proc/2659/cwd"
{ echo "00008000-004b0000 r-xp 00000000 00:0d 1 /root/pdj/rbp"; echo "40000000-40f52000 r--p 00000000 00:10 70 /root/gui/pset/imagedata/imagedata.dat"; } > "$R/proc/2659/maps"; : > "$R/proc/1/maps"
echo "1.08" > "$R/tmp/smdj.rev"; echo "1.08 [482:485]" > "$R/tmp/smdj2.rev"
for u in 6 10; do
    mkdir -p "$R/sys/class/ubi/ubi$u" "$R/sys/class/ubi/ubi${u}_0"
    echo $u > "$R/sys/class/ubi/ubi$u/mtd_num"; echo 1 > "$R/sys/class/ubi/ubi$u/bad_peb_count"; echo 41 > "$R/sys/class/ubi/ubi$u/max_ec"; echo 0 > "$R/sys/class/ubi/ubi${u}_0/corrupted"
done
i=0; while [ $i -le 16 ]; do mkdir -p "$R/sys/class/mtd/mtd$i"; echo 0x400 > "$R/sys/class/mtd/mtd$i/flags"; i=$((i + 1)); done
echo pdj > "$R/sys/class/mtd/mtd7/name"; echo 2048 > "$R/sys/class/mtd/mtd7/writesize"
{ echo "Jan  1 00:00:02 freescale kern.warn kernel: Bad eraseblock 2000 at 0x00000fa00000"; echo "Jan  1 00:00:02 freescale kern.info kernel: UBI: number of bad PEBs:         1"
  echo "Jan  1 00:00:03 freescale kern.info kernel: usb 2-1.1: SerialNumber: 0123456789"; echo "Jan  1 00:00:03 freescale kern.err kernel: eth0: error, mtd 00:e0:36:12:34:5f"; } > "$R/var/log/messages"
printf 'my network password' > "$R/root/settings/XdjSettings.dat"; echo x > "$R/root/settings/Anna and Ben.txt"; echo x > "$R/root/settings/.hidden"
G=$R/root/gui
for f in NS_FONT_ID_ISO8859_w NS_FONT_ID_JISX0201_w NS_FONT_ID_GB18030_2022 modifiedfont_18030; do echo $f > "$G/pset/fontdata/$f.bin"; done
echo pictures > "$G/pset/imagedata/imagedata.dat"; echo d > "$G/system/fontdata/decker.ttf"; echo e > "$G/system/imagedata/bin/D001/English.bin"; echo mine > "$G/system/Anna and Ben.mp3"
for f in apl_start app.rev auto_play.sh decrypt_autoexec.sh irq_smp_affinity rbp sd_update.sh setup_revision.sh setup_usbhub.sh setup_usbhub_a_retry str2hex ubifs_funcs.sh with_core_app write_serialnum.sh; do echo "$f" > "$R/root/pdj/$f"; done
for f in inittab fw_env.config rc.d/rcS rc.d/rc.conf rc.d/rc.local udev/rules.d/12-usb-memory-auto-mount.rules; do echo "$f" > "$R/etc/$f"; done

# everything about the tree that a write would change: names, kinds, sizes, times, contents
# (three kinds of ls: Linux; the Mac, which lists it twice; the player's old one, where -T takes the first word)
state() { (cd "$T" && ls -lRA --full-time player 2>/dev/null || ls -lRAT player player; find player -type f -exec sha1sum {} +); }
mkdir "$T/empty" "$T/tmp"
facts() { (cd "$T/empty" && TMPDIR=$T/tmp && export TMPDIR && probe 2659 2>/dev/null) > "$1"; }
state > "$T/before"
PROOT=$R; O=$T/out; facts "$O"
has() { grep -qF -- "$1" "$O"; }
ok 'has "kernel Linux version 3.0.101-test #9 SMP PREEMPT Mon Mar 10 12:43:05 JST 2025" && has "release 1.08, parts 1.08 [482:485]"' "P1 which kernel runs and which update was put in last"
ok 'has "machine MemTotal: 504312 kB;processor : 0;processor : 1;Features : swp half neon vfpv3;CPU part : 0xc09;Hardware : Some Board;" && ! grep -qi "0123456789abcdef" "$O"' "P1b how much memory and which processor, without its serial number"
ok 'has "start line console=ttymxc0,115200 fec_mac=- mtdparts="' "P2 what the boot program gave the kernel"
ok 'has "looks in HOME=/ PATH=/sbin:/usr/sbin:/bin:/usr/bin folder /root/pdj" && has "in memory from settings or gui: 1 pieces, 0 of them program code"' "P3 where the player's program looks for programs, and what it has from the two folders"
ok 'has "UBI there: ubi10 ubi10_0 ubi6 ubi6_0" && has "UBI ubi6 mtd_num=6 total_eraseblocks=- avail_eraseblocks=- bad_peb_count=1" && has "UBI ubi10 mtd_num=10" && has "corrupted=0"' "P4 the two parts as the kernel sees them, a fact that is not there is a dash"
ok 'has "MTD 0:0x400 1:0x400" && has " 16:0x400 flags" && has "MTD mtd7 name=pdj type=- size=- erasesize=- writesize=2048"' "P5 the parts below them"
ok 'has "said: Bad eraseblock 2000 at 0x00000fa00000" && has "said: UBI: number of bad PEBs:         1"' "P6 what the kernel said about bad places"
ok 'has "settings XdjSettings.dat=19" && has "settings others 2" && has "pset/imagedata/imagedata.dat=9" && has "system/imagedata/bin/D001/English.bin=2" && has "gui others 1" && has "files in the program folder: 14"' "P7 Pioneer's files with their sizes, the others only as a number"
s=$(sha1sum "$R/root/pdj/apl_start" | cut -c1-10); f=$(sha1sum "$G/pset/fontdata/NS_FONT_ID_ISO8859_w.bin" | cut -c1-10)
ok 'has "sum apl_start=$s app.rev=" && has "rc.d/rc.local=" && has "sum pset/fontdata/NS_FONT_ID_ISO8859_w.bin=$f" && [ "$(grep -o "=[0-9a-f]\{10\}\( \|$\)" "$O" | wc -l | tr -d " ")" = 23 ]' "P8 checksums of 19 start scripts and 4 fonts"
ok 'tail -n 1 "$O" | grep -q "^end after 0 ms$" && [ "$(wc -l < "$O")" -le 40 ] && [ "$(awk "length(\$0) > 450" "$O" | wc -l)" -eq 0 ]' "P9 the last line is the end, $(wc -l < "$O" | tr -d ' ') lines, none longer than 450"
ok '! grep -qiE "00.e0.36|anna|hidden|password|hush|SerialNumber|someone" "$O"' "P10 no network number, no name of somebody's file, nothing of what is in the settings"
state > "$T/after"
ok 'cmp -s "$T/before" "$T/after" && [ -z "$(ls -A "$T/empty")" ] && [ -z "$(ls -A "$T/tmp")" ]' "P11 the tree, the working folder and the folder for temporary files are as before"
chmod -R a-w "$R"; facts "$T/out2"; chmod -R u+w "$R"
ok 'cmp -s "$O" "$T/out2"' "P12 the same facts where nothing can be written"

# too much to say: the log takes 40 lines, and says so by the missing end
i=0; while [ $i -lt 300 ]; do echo "Jan  1 00:00:02 freescale kern.warn kernel: Bad eraseblock $i at 0x0" >> "$R/var/log/messages"; i=$((i + 1)); done
facts "$T/out3"; ok '[ "$(grep -c "^said: " "$T/out3")" = 8 ] && [ "$(wc -l < "$T/out3")" -le 40 ]' "P13 300 bad places: 8 lines about them"
# the time is up
PROBE_CS=0; facts "$T/out4"; ok '[ "$(wc -l < "$T/out4" | tr -d " ")" = 5 ] && tail -n 1 "$T/out4" | grep -q "^STOPPED before the running program"' "P14 no time left: nothing new is begun, and the log says where it stopped"
PROBE_CS=50
# hardly anything there, and nothing at all
PROOT=$T/bare; mkdir -p "$T/bare/proc"; echo "38.31 60.10" > "$T/bare/proc/uptime"; facts "$T/out5"
ok 'tail -n 1 "$T/out5" | grep -q "^end after 0 ms$" && grep -q "^settings others 0$" "$T/out5" && [ "$(find "$T/bare" | wc -l | tr -d " ")" = 3 ]' "P15 every file missing: it goes on to the end and makes none"
PROOT=$T/nowhere; facts "$T/out6"; ok '[ "$(cat "$T/out6")" = "STOPPED: no clock" ] && [ ! -e "$T/nowhere" ]' "P16 not even a clock: it leaves it"

# The text. bad FILE: lines that could write to the player, or that open its storage below the files. Notes after a "#" are left out.
bare() { sed -e '/^ *#/d' -e 's/  *# .*$//'; }
tools='fw_[a-z]*env|flash_?[a-z]*|nand[a-z]*|ubi(attach|detach|format|update[a-z]*|mkvol|rmvol|rsvol|rename|nize)|format_ubifs|mkfs[.a-z0-9]*|kobs-ng|mtd_debug|umount|mount|remount'
bad() {
    part "$1" | bare | grep -nE "[^2]>|2>[^&/]|/dev/|(^|[^A-Za-z0-9_.-])($tools|rm|mv|cp|dd|tee|touch|mkdir|rmdir|mknod|mkfifo|ln|chmod|chown|truncate|install|sync|sysctl|kill|killall|eval|exec|tar|patch|vi|split|insmod|modprobe|sh)( |\$)|sed [^|]*-[a-z]*i|system\(|printf[^|]*>"
    bare < "$1" | grep -nE "/dev/(mtd|ubi)|/dev/mem|(^|[^A-Za-z0-9_./-])($tools)( |\$)"
    sed '/--- probe begin/,/--- probe end ---/d' "$1" | bare | grep -E '/root/(settings|gui)|/sys/' | grep -vxF 'SYSBLOCK=/sys/block' | grep -vF '{ grep '\''^mtd'\'' /proc/mtd; grep -vE '\'' /(proc|sys|dev)[/ ]'\'' /proc/mounts; df -k /root/pdj /root/settings /root/gui; ls -ld /root/pdj /root/settings; sha1sum /root/pdj/apl_start; } 2>/dev/null \'
}
bad "$S" > "$T/bad"
ok '[ ! -s "$T/bad" ]' "W1 nothing in the loader writes to the player's storage or opens it below the files"; cat "$T/bad"
n=0; missed=0
while IFS= read -r line; do
    n=$((n + 1)); awk -v l="$line" '{ print } /^probe\(\)/ { print l }' "$S" > "$T/changed.sh"
    [ -n "$(bad "$T/changed.sh")" ] || { missed=$((missed + 1)); echo "     not seen in probe(): $line"; }
done <<'LINES'
    echo x > "$PROOT/root/settings/a"
    echo x >> /root/gui/a
    touch "$PROOT/root/settings/a"
    cp a "$PROOT/root/gui/"
    rm -f "$PROOT/root/settings/a"
    mkdir -p "$PROOT/root/settings/a"
    cat a | tee "$PROOT/root/gui/a"
    sed -i s/a/b/ "$PROOT/root/settings/a"
    fw_printenv -n kernel_bank
    fw_setenv boot_type update
    dd if=a of=b
    cat /dev/mtd7
    ubiattach /dev/ubi_ctrl -m 7
    mount -o remount,rw "$PROOT/root/gui"
    awk '{ print > "a" }' b
    ls 2>a
LINES
m=0
while IFS= read -r line; do
    m=$((m + 1)); { cat "$S"; echo "$line"; } > "$T/changed.sh"
    [ -n "$(bad "$T/changed.sh")" ] || { missed=$((missed + 1)); echo "     not seen elsewhere in the loader: $line"; }
done <<'LINES'
cp "$UILIB" /root/settings/
echo x > /root/gui/a
flash_erase /dev/mtd7 0 0
nandwrite -p /dev/mtd7 a
fw_setenv boot_type update
mount -o remount,rw /
LINES
ok '[ $n = 16 ] && [ $m = 6 ] && [ $missed = 0 ]' "W2 and this check sees each of $((n + m)) lines that would"
# it comes after the mods are in, never at a re-insert, and once
at() { grep -nF -- "$1" "$S" | head -n 1 | cut -d: -f1; }
ok '[ "$(grep -c "(probe \"" "$S")" = 1 ] && [ "$(at "finish INJECT_FAILED_CHECK_LOG")" -lt "$(at "(probe \"")" ] && [ "$(at "log \"UILIB=ALREADY_LOADED\"")" -lt "$(at "(probe \"")" ] && [ "$(at "(probe \"")" -lt "$(at "core_ready; rc=")" ]' "W3 one place, after the library is loaded"
[ $fails -eq 0 ] && echo "RESULT ALL_PASS" || { echo "RESULT FAIL ($fails)"; exit 1; }
