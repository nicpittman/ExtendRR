#!/bin/sh
# Prints the stick's script for ExtendRR asleep: src/loader/autoexec_asleep.in.sh with the parts of autoexec.in.sh it names, word for word.
#   sh tools/asleep_script.sh [autoexec.in.sh] > autoexec_asleep.sh       (the @...@ are still to be filled in)
# A part that cannot be found, or not whole, stops it: then autoexec.in.sh was changed, and this list needs a look.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")/.."
FROM=${1:-src/loader/autoexec.in.sh}
awk -v from="$FROM" '
    function part(name, first, last, must,   l, on, n, out, i, m, w) {
        while ((getline l < from) > 0) {
            if (!on && index(l, first) == 1) on = 1
            if (on) { out = out l "\n"; n++ }
            if (on && (substr(last, 1, 1) == "=" ? l == substr(last, 2) : index(l, last) == 1)) { on = 2; break }      # "=" in front: the whole line
        }
        close(from)
        if (on != 2) { print "the part \"" name "\" is not whole in " from > "/dev/stderr"; bad = 1; exit 1 }
        m = split(must, w, "|")
        for (i = 1; i <= m; i++) if (!index(out, w[i])) { print "the part \"" name "\" of " from " has no " w[i] > "/dev/stderr"; bad = 1; exit 1 }
        printf "# --- from autoexec.in.sh: %s ---\n%s# --- end of %s ---\n", name, out, name
    }
    /^#@ front$/    { part("front", "# Whoever starts us", "=rm -f \"$LOCK.$$\"", "umask 077|exit 0|RBP_SHA1\" ] && [|early_refuse()|proc_of()|owner_ok|until ln|trap unlock 0|stamp()|ahead_done()"); next }
    /^#@ defer$/    { part("defer", "DEFER_S=8", "[ -z \"$(other_build)\" ]", "DEFER=0|DEFER=1|OTHER_BUILD_ACTIVE|OTHER_BUILD_LOADED"); next }
    /^#@ log$/      { part("log", "# What we saved on this stick", "=}", "newdir|copy_out()|finish()|DEFER_EOF|exec sh"); next }
    /^#@ head$/     { part("head", "log \"EXTENDRR=$VER", "stamp log_open", "copy_out|USB="); next }
    /^#@ settings$/ { part("settings", "# Settings. First a copy", "sed \"s/^ */SETTING /", "SETTINGS_MAX_BYTES|mv -f \"$CFG.tmp\" \"$CFG\""); next }
    /^#@ other$/    { part("other", "# Never mix with another build", "=fi", "other_build|$AMARK"); next }
    /^#@ stage$/    { part("stage", "    rm -f \"$INJECTOR.next\"", "    log \"STAGED=OK\"", "INJECTOR_IDENTITY_REFUSED|UILIB_IDENTITY_REFUSED"); next }
    /^#@ still$/    { part("still", "    # still the program", "    [ \"$(readlink", "RBP_PID_CHANGED_REFUSED|RBP_EXE_REFUSED"); next }
    /^#@/           { print "no such part: " $0 > "/dev/stderr"; bad = 1; exit 1 }
    { print }
    END { exit bad }' src/loader/autoexec_asleep.in.sh
