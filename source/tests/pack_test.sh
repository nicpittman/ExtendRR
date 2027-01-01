#!/bin/sh
# pack_test.sh -- tools/pack_autoexec.py: packs three made-up files with a made-up key. The tool itself opens what it made and compares each file.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
#
#   sh tests/pack_test.sh          from source/; needs python3 with cryptography and pycdlib
set -u
cd "$(dirname "$0")/.."
python3 -c 'import cryptography, pycdlib' 2>/dev/null || { echo "NOT RUN: python3 with cryptography and pycdlib is missing"; exit 77; }
T=$(mktemp -d "${TMPDIR:-/tmp}/pack-test.XXXXXX"); trap 'rm -rf "$T"' EXIT
B=$(sed -n 's/^#define XRR_BUILD  *"\([^"]*\)".*/\1/p' src/core/xrr.h)
echo "a made-up key, 31 bytes at the least" > "$T/key"; echo "echo made up" > "$T/a.sh"; echo "made-up loader" > "$T/rbp_inject"; echo "made-up library" > "$T/extendrr_$B.so"
fails=0 n=0
check() { n=$((n + 1)); if [ "$2" = 1 ]; then echo "PASS $1"; else echo "FAIL $1"; fails=$((fails + 1)); tail -3 "$T/out.txt"; fi; }
pack() { python3 -I tools/pack_autoexec.py --key "$T/key" --script "$T/a.sh" --injector "$T/rbp_inject" --library "$T/extendrr_$B.so" --out "$1" > "$T/out.txt" 2>&1; }
open_() { python3 -I tools/verify_autoexec.py --key "${1:-$T/key}" --image "$T/autoexec.bin" --script "$T/a.sh" --injector "$T/rbp_inject" --library "$T/extendrr_$B.so" > "$T/out.txt" 2>&1; }
pack "$T/autoexec.bin"; check "PK1 packed, opened again, each file as it went in" "$([ $? = 0 ] && grep -q 'round trip verified' "$T/out.txt" && echo 1 || echo 0)"
open_; check "PK2 the check of a release opens it and finds exactly these three" "$([ $? = 0 ] && echo 1 || echo 0)"
python3 -I - tools/pack_autoexec.py "$T" "$B" <<'EOF'
import importlib.util, os, sys
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("p", sys.argv[1]); p = importlib.util.module_from_spec(spec); spec.loader.exec_module(p)
t, b = sys.argv[2:]; name = "extendrr_%s.so.gz" % b; lib = b"made-up library " * 5000
a, c = p.packed(name, lib), p.packed(name, lib)
names = [n for _, n, _, _ in p.contents(t + "/a.sh", t + "/rbp_inject", t + "/extendrr_%s.so" % b)]
sys.exit(0 if a == c and len(a) < len(lib) // 10 and a[4:8] == bytes(4) and p.unpacked(name, a) == lib and p.packed("rbp_inject", lib) == lib and names == ["autoexec.sh", "rbp_inject", name] else 1)
EOF
check "PK2b the library is packed, always to the same bytes and without a time; the two others are as they are" "$([ $? = 0 ] && echo 1 || echo 0)"
echo "another key of somebody's, 31 bytes and more" > "$T/key2"; open_ "$T/key2"; check "PK3 not with another key" "$([ $? = 1 ] && ! grep -q 'somebody' "$T/out.txt" && echo 1 || echo 0)"
# somebody mixes up two words of the command: the key and what goes in stay as they are
ln -s "$T/key" "$T/link"; ln "$T/a.sh" "$T/hard"; cat "$T/key" "$T/a.sh" "$T/rbp_inject" > "$T/before"
for out in key a.sh rbp_inject link hard; do pack "$T/$out"; check "PK4 --out $out: refused, nothing is written" "$([ $? = 1 ] && grep -q 'one of the files that go in' "$T/out.txt" && cat "$T/key" "$T/a.sh" "$T/rbp_inject" | cmp -s - "$T/before" && echo 1 || echo 0)"; done
python3 -I - tools/pack_autoexec.py "$T" "$B" <<'EOF'
import importlib.util, io, sys                 # an image with the three files and one more
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("p", sys.argv[1]); p = importlib.util.module_from_spec(spec); spec.loader.exec_module(p)
import pycdlib
t, b = sys.argv[2:]; iso = pycdlib.PyCdlib(); iso.new(interchange_level=1, vol_ident="UsbAuto", rock_ridge="1.09", sys_ident="LINUX")
for disc, name, mode, path in p.contents(t + "/a.sh", t + "/rbp_inject", t + "/extendrr_%s.so" % b) + [("/MORE.TXT;1", "more.txt", 0o100644, t + "/a.sh")]:
    data = p.packed(name, open(path, "rb").read()); iso.add_fp(io.BytesIO(data), len(data), iso_path=disc, rr_name=name, file_mode=mode)
out = io.BytesIO(); iso.write_fp(out); open(t + "/autoexec.bin", "wb").write(p.crypt_sectors(out.getvalue(), p.load_key(t + "/key")))
EOF
open_; check "PK5 a fourth file in the image: found" "$([ $? = 1 ] && grep -q 'more.txt' "$T/out.txt" && echo 1 || echo 0)"
# the second kind of stick, and the private one with the look at the flash: never mixed up with the normal one
M=$T/asleep-stick; mkdir -p "$M" "$T/plain"; for f in extendrr_asleep.so asleep storage_look; do echo "made-up $f" > "$T/$f"; done
s1() { { sha1sum "$1" 2>/dev/null || shasum -a 1 "$1"; } | cut -d' ' -f1; }
{ echo "#!/bin/sh"; echo "WATCHER_SRC=/mnt/iso/extendrr_asleep.so"; for f in rbp_inject "extendrr_$B.so" extendrr_asleep.so asleep; do s1 "$T/$f"; done; } > "$T/wait.sh"; { for f in rbp_inject "extendrr_$B.so" storage_look; do s1 "$T/$f"; done; } > "$T/look.sh"
p2() { o=$1 sc=$2; shift 2; rm -f "$o"; python3 -I tools/pack_autoexec.py --key "$T/key" --script "$T/$sc" --injector "$T/rbp_inject" --library "$T/extendrr_$B.so" "$@" --out "$o" > "$T/out.txt" 2>&1; }
no() { [ $? = 1 ] && [ ! -e "$o" ] && grep -q "$1" "$T/out.txt" && echo 1 || echo 0; }
W="--watcher $T/extendrr_asleep.so --asleep $T/asleep"
p2 "$M/autoexec.bin" wait.sh $W; check "PK6 the stick that waits: five files, opened again" "$([ $? = 0 ] && grep -q 'round trip verified' "$T/out.txt" && echo 1 || echo 0)"
cp "$M/autoexec.bin" "$T/autoexec.bin"; open_; check "PK6b the check of a release does not take it for a normal one" "$([ $? = 1 ] && echo 1 || echo 0)"
p2 "$T/plain/autoexec.bin" wait.sh $W; check "PK7 not into a folder of the normal stick" "$(no 'asleep in its name')"
p2 "$M/autoexec.bin" a.sh; check "PK7b and the normal one not into its folder" "$(no 'asleep in its name')"
p2 "$M/autoexec.bin" wait.sh; check "PK8 its script without the two files: refused" "$(no 'needs --watcher')"; p2 "$T/plain/autoexec.bin" a.sh $W; check "PK8b the normal script with them: refused" "$(no 'does not wait')"
p2 "$M/autoexec.bin" wait.sh --watcher "$T/extendrr_asleep.so"; check "PK8c one of the two: refused" "$(no 'belong together')"
echo x >> "$T/asleep"; p2 "$M/autoexec.bin" wait.sh $W; check "PK9 a file whose checksum is not in the script: refused" "$(no 'checksum of asleep')"
p2 "$T/plain/autoexec.bin" look.sh --storage-look "$T/storage_look"; check "PK10 the private stick with the look: four files" "$([ $? = 0 ] && echo 1 || echo 0)"
cp "$T/plain/autoexec.bin" "$T/autoexec.bin"; open_; check "PK10b the check of a release finds it" "$([ $? = 1 ] && grep -q 'storage_look' "$T/out.txt" && echo 1 || echo 0)"
if [ $fails = 0 ]; then echo "RESULT ALL_PASS ($n checks)"; else echo "RESULT FAIL ($n checks, $fails failures)"; exit 1; fi
