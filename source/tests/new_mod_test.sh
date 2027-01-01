#!/bin/sh
# new_mod_test.sh -- tools/new_mod.py: in a copy, a new mod builds, passes its own test and is in every list that the other tests check.
# Three in a row work, with names that no real mod has. Needs three free places in features.c and before log_usb. A name that is taken or no name changes nothing, and neither does a generator that refuses. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd); w=$(mktemp -d "${TMPDIR:-/tmp}/new_mod.XXXXXX"); trap 'rm -rf "$w" "$w.out" "$w.gen"' EXIT
(cd "$root" && tar cf - --exclude=source/build --exclude=node_modules --exclude=.build source studio/js studio/tests/sim-menu-rule.test.js ./*.md) | (cd "$w" && tar xf -)
sum() { (cd "$w" && find . -type f -exec cksum {} + | sort | cksum); }
new() { python3 "$w/source/tools/new_mod.py" "$@" > "$w.out" 2>&1; }
before=$(sum)
for bad in "wave" "No Name" "x" "tests" "jog" "look"; do      # jog: a folder without a jog.c; look: another test of test_host.sh
    if new "$bad" "Zq test a" "Says the BPM of a deck when it starts"; then echo "FAIL the name '$bad' was taken as a new one"; exit 1; fi
done
if new nm_test_a "Zq test a" "Says the BPM of a deck when it starts" --page Nowhere; then echo "FAIL a page that is not there"; exit 1; fi
if new nm_test_a "Radio" "Says the BPM of a deck when it starts"; then echo "FAIL the name of another feature"; exit 1; fi
if new nm_test_a "Zq test a" "Says the BPM */ of a deck"; then echo "FAIL the end of a comment in what it does"; exit 1; fi
[ "$before" = "$(sum)" ] || { echo "FAIL a refusal has changed something"; exit 1; }
# the last generator refuses, but only when it writes: everything is put back
cp "$w/source/tools/gen_shipped.py" "$w.gen"; printf 'import sys\nif "--check" not in sys.argv: sys.exit("no room")\n' > "$w/source/tools/gen_shipped.py"; broken=$(sum)
if new nm_test_a "Zq test a" "Says the BPM of a deck when it starts"; then echo "FAIL a generator refused and new_mod did not say so"; exit 1; fi
grep -q 'no room. Every file is as it was before' "$w.out" && [ "$broken" = "$(sum)" ] || { echo "FAIL not everything was put back"; cat "$w.out"; exit 1; }
cp "$w.gen" "$w/source/tools/gen_shipped.py"; rm -f "$w.gen"; [ "$before" = "$(sum)" ] || { echo "FAIL the test did not clean up"; exit 1; }
new nm_test_a "Zq test a" "Says the BPM of a deck when it starts" || { cat "$w.out"; exit 1; }
one=$(sum); if new nm_test_a "Zq test c" "Says the BPM of a deck when it starts"; then echo "FAIL the same name twice"; exit 1; fi
[ "$one" = "$(sum)" ] || { echo "FAIL the second refusal has changed something"; exit 1; }
new nm_test_b "Zq test b" "Says the BPM of a deck when it starts" --page Effects || { cat "$w.out"; exit 1; }
new int "Zq test d" "Says the BPM of a deck when it starts" --page Display || { cat "$w.out"; exit 1; }
[ "$(sed -nE 's/^    &xrr_mod_(nm_test_a|nm_test_b|int|log_usb),.*/\1/p' "$w/source/src/core/modules.c" | tr '\n' ' ')" = "nm_test_a nm_test_b int log_usb " ] || { echo "FAIL the three do not stand in the order they were made"; exit 1; }
rm -f "$w.out"
(cd "$w/source" && HOST_ONLY=1 HOST_JOBS=2 HOST_TESTS="nm_test_a nm_test_b int features settings tree guide look setups" sh tools/test_host.sh > "$w/log" 2>&1) || { cat "$w/log"; exit 1; }
# The extra test uses only the public profile API. Run it in the real host test
# after the scaffolded public row has joined the ordinary menu table.
python3 - "$w/source/tests/host_setups_test.c" <<'PY'
from pathlib import Path
import sys
p = Path(sys.argv[1])
s = p.read_text()
s = s.replace('#include "host_setups_eq.h"', '#include "host_setups_eq.h"\n#include "profile_boundary.c"', 1)
s = s.replace('    RESULT();\n}', '    profile_boundary();\n    RESULT();\n}', 1)
p.write_text(s)
b = p.with_name("profile_boundary.c"); b.write_text(b.read_text().replace("say_hello", "nm_test_a"))
PY
(cd "$w/source" && HOST_ONLY=1 HOST_JOBS=1 HOST_TESTS=setups sh tools/test_host.sh > "$w/boundary-log" 2>&1) || { cat "$w/boundary-log"; exit 1; }
python3 - "$w/boundary-log" <<'PY' || { cat "$w/boundary-log"; exit 1; }
from pathlib import Path
import sys
if 'HOST TESTS: ALL PASS' not in Path(sys.argv[1]).read_text():
    raise SystemExit(1)
PY
for m in nm_test_a nm_test_b int; do grep -q "^| .$m/. |" "$w/ARCHITECTURE.md" || { echo "FAIL $m is not in ARCHITECTURE.md"; exit 1; }; done
echo "RESULT ALL_PASS (three new mods in a row are in every list, build and pass their tests; profile IDs around the boundary round-trip; refusals and a failed generator change nothing)"
