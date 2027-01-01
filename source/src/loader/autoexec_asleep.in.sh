#!/bin/sh
# ExtendRR @VER@, asleep: for Pioneer XDJ-RR firmware 1.08.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
#
# The player runs this script from an inserted USB stick (autoexec.bin), like autoexec.in.sh. But it does not load ExtendRR. It leaves two
# small things in the player's RAM: a watcher (asleep_watch.c) in the running player, and a program that sleeps beside it (asleep.c). Both
# SHIFT keys held together for half a second, then let go: ExtendRR starts, once. Until then, and after a power-off, the player is stock.
#
# RAM only. Nothing is written to flash, the player's program is never ended or restarted, and nothing of the stick or of /mnt/iso stays open:
# it can be pulled at any time. On any player that is not an XDJ-RR with firmware 1.08: not a file, not a line, nothing in its memory.
# A second insert while it waits does nothing at all. After the one try the stick is an ExtendRR stick like any other: new settings are
# taken over, and the logs come to the stick.
#
# First come, first served: one power-on, one ExtendRR. The mark below stops every other version since RRMODS 1.1.1, as those stop each other.
#
# A line "#@ name" stands for a part of autoexec.in.sh, word for word (tools/asleep_script.sh): one kind of check, of lock and of log for both.

#@ front
WATCHER_SRC=/mnt/iso/extendrr_asleep.so
WATCHER=$RAM/extendrr_asleep.so
WATCHER_SHA1=@WATCHER_SHA1@
ASLEEP_SRC=/mnt/iso/asleep
ASLEEP=$RAM/asleep
ASLEEP_SHA1=@ASLEEP_SHA1@
ALOG=$RAM/asleep.log

# Is it there already? As long as it waits, or loads just now, this insert does nothing. Its one try is over when its log has a result, or
# when the program is gone (its line says which one it is, by number and start time).
TRIED=
if [ -e "$AMARK" ] || [ -L "$AMARK" ]; then
    w=$(sed -n 's/^[0-9]* ASLEEP=WAITING //p' "$ALOG" 2>/dev/null | head -n 1)
    [ -n "$w" ] && proc_of "${w%% *}" && [ "$P_START" = "${w##* }" ] && exit 0
    TRIED=1
fi

#@ defer
[ -z "$TRIED" ] || DEFER=1                      # nothing is written to the stick while the player mounts it
#@ log
#@ head
#@ other
#@ settings
log "RBP_IDENTITY=OK"
log "RBP_PID=$old"
log "RBP_START=$RBP_START"

asleep_said() { [ ! -f "$ALOG" ] || while read -r m; do log "ASLEEP_LOG $m"; done < "$ALOG"; }
# The one line for the DJ, before the RESULT. The screen cannot say it: until ExtendRR is loaded nothing of ours can draw there.
plain() { log "IN PLAIN WORDS: $1"; }
OFF_ON="The player is stock. Switch it off and on, then try again."
if [ "$DEFER" = 1 ]; then
    asleep_said
    grep -qF "$LIBNAME" "/proc/$old/maps" 2>/dev/null && { plain "ExtendRR was started with both SHIFT buttons and is on."; finish ALREADY_LOADED; }
    plain "ExtendRR did not start. $OFF_ON"
    finish ASLEEP_TRY_IS_OVER_REBOOT_FIRST
fi
{ [ -e "$MARK" ] || [ -L "$MARK" ]; } && finish "MARKER_SET_BUT_LIBRARY_NOT_MAPPED_REFUSED"

#@ stage
stage() {      # source, where to, checksum, rights, its name in the log
    rm -f "$2.next"
    cp "$1" "$2.next" 2>/dev/null || finish "$5_COPY_FAILED"
    [ "$(sha1_of "$2.next")" = "$3" ] || finish "$5_IDENTITY_REFUSED"
    chmod "$4" "$2.next" && mv -f "$2.next" "$2" || finish "$5_INSTALL_FAILED"
}
stage "$WATCHER_SRC" "$WATCHER" "$WATCHER_SHA1" 644 WATCHER
stage "$ASLEEP_SRC" "$ASLEEP" "$ASLEEP_SHA1" 700 ASLEEP
log "STAGED_ASLEEP=OK"

#@ still
( set -C; : > "$AMARK" ) 2>/dev/null || finish MARKER_CREATE_FAILED      # a new file, never through a link

# First the program that waits: without it the watcher does not take its place. It is back at once and leaves the sleeping one behind, which
# has nothing open but its log and the pipe, and whose folder is /.
( cd / && exec "$ASLEEP" "$old" "$RBP_START" "$UILIB" "$UILIB_SHA1" "$INJECTOR" "$INJECTOR_SHA1" "$MARK" ) </dev/null >/dev/null 2>&1
rc=$?
log "ASLEEP_RC=$rc"
[ "$rc" -eq 0 ] || { rm -f "$AMARK"; plain "ExtendRR is not ready to be started. The player is stock. Take the stick out and put it in again."; finish ASLEEP_NOT_STARTED; }        # the player was not touched: the next insert may try again
log "INJECTING=extendrr_asleep.so"              # the last line on the stick if the player dies in here
keep
inj_out=$("$INJECTOR" "$old" "$WATCHER" "$RBP_START" "$RBP" 2>&1)
inj_rc=$?
echo "$inj_out" >> "$LOG"
log "INJECTOR_RC=$inj_rc"
keep
log "RBP_PID_AFTER=$(pidof rbp 2>/dev/null)"
[ "$inj_rc" -eq 0 ] || { asleep_said; plain "ExtendRR is not ready to be started. $OFF_ON"; finish WATCHER_INJECT_FAILED_CHECK_LOG; }      # the sleeping one waits 45 s for it, then goes by itself
i=0
until grep -q '^[0-9]* ASLEEP=WAITING ' "$ALOG" 2>/dev/null; do
    [ "$i" -lt 3 ] || { asleep_said; plain "ExtendRR is not ready to be started. $OFF_ON"; finish WATCHER_NOT_CONFIRMED_CHECK_LOG; }
    sleep 1; i=$((i + 1))
done
asleep_said
plain "ExtendRR waits. Hold both SHIFT buttons for half a second, then let go: it starts."
finish ASLEEP_BOTH_SHIFT_START_EXTENDRR
