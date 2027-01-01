#!/bin/sh
# xz_sync_test.sh -- CRLF sources and LF patches work on macOS too, without
# accepting whitespace-corrupt patches or changing the vendored input bytes.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd); w=$(mktemp -d "${TMPDIR:-/tmp}/xz-sync.XXXXXX"); trap 'rm -rf "$w"' EXIT
# Capture the exact bytes of this checkout before any preparation. The
# branch's index can legitimately have different line endings from the worktree.
cp -R "$root/source/third_party/xz" "$w/original"
sh "$root/source/tools/xz_sync.sh" verify || exit 1
sh "$root/source/tools/xz_sync.sh" prepare "$w/prepared" || exit 1
[ ! -e "$w/prepared/ui/layered_wave_source.c.rej" ] || { cat "$w/prepared/ui/layered_wave_source.c.rej"; exit 1; }
grep -q 'xz_wave_load_stems() (OverCue bundles) is left out' "$w/prepared/ui/layered_wave_source.c"
# A corrupt patch must still be refused. Its context has one extra space that
# the real source does not contain. Do not alter the pristine input itself.
mkdir -p "$w/source/third_party/xz/patches" "$w/source/tools"
cp -R "$root/source/third_party/xz/upstream" "$w/source/third_party/xz/"
cp "$root/source/tools/xz_sync.sh" "$w/source/tools/"
cp "$root/source/third_party/xz/UPSTREAM.lock" "$w/source/third_party/xz/"
python3 - "$w" <<'PY'
from pathlib import Path
import sys
w=Path(sys.argv[1]); patch=w/'source/third_party/xz/patches/0001-corrupt.patch'
patch.write_text('''--- a/ui/layered_wave_source.c
+++ b/ui/layered_wave_source.c
@@ -2,7 +2,6 @@
 #define _POSIX_C_SOURCE 200809L
 #include "layered_wave_source.h"
 #include "layered_wave.h"
-#include  "../audio/overcue.h"
 #include <dirent.h>
 #include <stdio.h>
 #include <stdlib.h>
''')
PY
if sh "$w/source/tools/xz_sync.sh" prepare "$w/refused" > "$w/refused.log" 2>&1; then
    echo 'FAIL a whitespace-corrupt patch was accepted'; exit 1
fi
grep -q 'patch failed' "$w/refused.log"
diff -r "$w/original" "$root/source/third_party/xz"
# An explicitly supplied reference is also checked byte for byte.
if [ -n "${XZ_BASELINE:-}" ]; then
    diff -r "$XZ_BASELINE/third_party/xz/upstream" "$root/source/third_party/xz/upstream"
    diff -r "$XZ_BASELINE/third_party/xz/patches" "$root/source/third_party/xz/patches"
fi
printf '%s\n' 'RESULT ALL_PASS (CRLF/LF preparation works; whitespace corruption is refused; vendor input is unchanged)'
