#!/bin/sh
# release_zip_test.sh -- tools/make_release_zip.sh, release_guard.py and player_text.py: what may go out, and what is refused.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
#
#   sh tests/release_zip_test.sh          from source/; needs git and python3 with cryptography and pycdlib. All of it in a folder of its own, with made-up files.
# Exit 77 = could not run here
set -u
cd "$(dirname "$0")/.."
T=$(mktemp -d "${TMPDIR:-/tmp}/release-test.XXXXXX"); trap 'rm -rf "$T"' EXIT
fails=0 n=0
check() { n=$((n + 1)); if [ "$2" = 1 ]; then echo "PASS $1"; else echo "FAIL $1"; fails=$((fails + 1)); cat "$T/out.txt"; fi; }
case $(realpath -m "$T/none" 2>/dev/null) in "") echo "NOT RUN: realpath -m is missing here (coreutils)"; exit 77 ;; esac
python3 -I -c 'import site, sys; sys.path.append(site.getusersitepackages()); import cryptography, pycdlib' 2>/dev/null || { echo "NOT RUN: python3 with cryptography and pycdlib is missing"; exit 77; }

readme() { printf 'ExtendRR v9.8.7\n\n## Good to know\nThe end\n' > "$T/p/README.md"; printf '# Features\n\n## The features in detail\nEvery one of them\n' > "$T/p/FEATURES.md"; }
# a small project of a finished release
P=$T/p/source; mkdir -p "$P/src/core" "$P/tests" "$P/third_party" "$P/config" "$P/tools" "$P/build"
cp tools/make_release_zip.sh tools/release_guard.py tools/player_text.py tools/player_text.sums tools/pack_autoexec.py tools/verify_autoexec.py tools/join_manual.py "$P/tools/"
cp LICENSE THIRD_PARTY_NOTICES.md "$P/"; mkdir -p "$P/src/loader"; cp src/loader/LGPL-2.1.txt src/loader/GCC-RUNTIME-EXCEPTION-3.1.txt "$P/src/loader/"; echo 'echo' > "$P/build.sh"; echo '/* */' > "$P/tests/a.c"; echo x > "$P/third_party/x.txt"
printf '#define XRR_VERSION "9.8.7"\n#define XRR_BUILD "v9.8.7"\n' > "$P/src/core/xrr.h"
printf '# ExtendRR v9.8.7\ntest_profile = standard\n' > "$P/config/ExtendRR.txt"; echo "START" > "$P/config/START-HERE.txt"; readme
printf 'build/\n*.zip\n' > "$P/.gitignore"
(cd "$T/p" && git init -q . && git add -A && git -c user.name=test -c user.email=test@example.com commit -qm test)
sleep 1; KEY=$T/key; echo 'a made-up key, 31 bytes at the least' > "$KEY"; echo 'another made-up key, just as long as it' > "$T/key2"
python3 -I - "$P/tools/pack_autoexec.py" "$KEY" "$T/upd" <<'EOF'
import importlib.util, sys                     # a made-up updater: only the one encrypted sector that proves the key
spec = importlib.util.spec_from_file_location("p", sys.argv[1]); p = importlib.util.module_from_spec(spec); sys.dont_write_bytecode = True; spec.loader.exec_module(p)
head = (b"\x01CD001\x01".ljust(40, b"\0") + b"UsbAuto".ljust(32)).ljust(2048, b"\0")
open(sys.argv[3], "wb").write(bytes(16 * 2048) + p.crypt_sectors(head, p.load_key(sys.argv[2]), first_sector=64))
EOF
pack() { (cd "$P" && python3 -I tools/pack_autoexec.py --key "${1:-$KEY}" --script build/autoexec.sh --injector build/rbp_inject --library build/extendrr_v9.8.7.so --out build/autoexec.bin) > "$T/pack.txt" 2>&1 || cat "$T/pack.txt"; }
build() {                                      # what build.sh leaves behind
    echo "echo made up" > "$P/build/autoexec.sh"; echo "a made-up loader" > "$P/build/rbp_inject"; echo "a made-up library" > "$P/build/extendrr_v9.8.7.so"; pack; git -C "$P" rev-parse HEAD > "$P/build/source-commit.txt"
    grep -o 'package lib[^ ]*-cross [^ )]*)' THIRD_PARTY_NOTICES.md | sed 's/^package //; s/)$//' > "$P/build/packages.txt"; }      # the versions that the notices name
build
commit() { git -C "$P" add -A && git -C "$P" -c user.name=test -c user.email=test@example.com commit -qm more; }
go() { rm -rf "$T/o"; (cd "$P" && env RR_KEY="$KEY" RR_UPD="$T/upd" "$@" sh tools/make_release_zip.sh ../README.md "$T/o") > "$T/out.txt" 2>&1; }
made() { [ -f "$T/o/ExtendRR-v9.8.7.zip" ] && echo 1 || echo 0; }
refused() { [ ! -e "$T/o/ExtendRR-v9.8.7.zip" ] && grep -q "$1" "$T/out.txt" && echo 1 || echo 0; }
A=SOURCE_AT=https://example.com/somebody/ExtendRR

go SOURCE_AT=nowhere; check "RZ1 without an address of the source: no ZIP" "$(refused 'SOURCE_AT is not filled in')"
go $A; check "RZ2 with it: made, and autoexec.bin was opened" "$([ "$(made)" = 1 ] && grep -q 'exactly the 3 files' "$T/out.txt" && echo 1 || echo 0)"
python3 -I - "$T/o/ExtendRR-v9.8.7.zip" "$(git -C "$P" rev-parse HEAD)" > "$T/out.txt" 2>&1 <<'EOF'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1]); t = z.read("SOURCE.txt").decode(); r = z.read("README.md").decode()
assert r.index("v9.8.7") < r.index("Every one of them") < r.index("The end"), r      # one manual, FEATURES.md in its place
assert sorted(z.namelist()) == ["ExtendRR.txt", "GCC-RUNTIME-EXCEPTION-3.1.txt", "LGPL-2.1.txt", "LICENSE", "README.md", "SOURCE.txt", "START-HERE.txt", "THIRD_PARTY_NOTICES.md", "autoexec.bin"], z.namelist()
assert "https://example.com/somebody/ExtendRR/tree/" + sys.argv[2] in t and "@" not in t and "made-up key" not in t, t
EOF
check "RZ3 its nine files, and SOURCE.txt names this very state of the source" "$([ $? = 0 ] && echo 1 || echo 0)"
printf 'a made-up library /Us%s/somebody/x.c' ers > "$P/build/extendrr_v9.8.7.so"; pack; go $A; check "RZ5 a path of somebody's computer in the library: refused, and nothing is left behind" "$([ "$(refused 'somebody.s computer')" = 1 ] && [ ! -e "$T/o" ] && echo 1 || echo 0)"
for what in 'RIFF....WAVE:a sound' 'ID3x:a sound' 'RRCLIP1:a clip' 'RRMOVIE1:a movie' 'fLaC:a sound'; do
    printf '%s' "${what%%:*}" > "$P/build/rbp_inject"; pack; go $A; check "RZ6 a file in autoexec.bin that begins with ${what%%:*}: refused" "$(refused "${what#*:}")"; done
build

# what is in autoexec.bin, the key, and which commit it was built from
go $A RR_KEY=; check "RZ17 without the key: no ZIP" "$(refused 'RR_KEY is needed')"
go $A RR_UPD=; check "RZ18 without the official updater: no ZIP" "$(refused 'RR_UPD (the official')"
pack "$T/key2"; go $A RR_KEY="$T/key2"; check "RZ19 a key that is not the player's: no ZIP" "$(refused 'key check FAILED')"
pack; go $A; check "RZ20 and with the right one again" "$(made)"
for f in autoexec.sh rbp_inject extendrr_v9.8.7.so; do cp "$P/build/$f" "$T/was"; echo later >> "$P/build/$f"; touch -r "$P/build/autoexec.bin" "$P/build/$f"; go $A
    check "RZ21 $f was built again, autoexec.bin was not: refused, nothing left behind" "$([ "$(refused "$f[.gz]* in autoexec.bin is not the one")" = 1 ] && [ ! -e "$T/o" ] && echo 1 || echo 0)"; cp "$T/was" "$P/build/$f"; done
echo a >> "$P/build/autoexec.bin"; go $A; check "RZ22 a damaged autoexec.bin: refused" "$(refused 'does not open with this key')"; build
printf 'x%s\n' "$(cat "$KEY")" > "$P/build/rbp_inject"; pack; go $A; check "RZ23 the key inside the loader: refused" "$(refused 'CONTAINS THE KEY')"; build
rm "$P/build/source-commit.txt"; go $A; check "RZ24 nobody knows from which commit it was built: refused" "$(refused 'built from unknown')"; build
sed 's/ubuntu8cross1/ubuntu8.9cross1/' "$P/build/packages.txt" > "$T/was"; cp "$T/was" "$P/build/packages.txt"; go $A; check "RZ24b built with a newer glibc than the notices name: refused" "$(refused 'ubuntu8.9cross1, and THIRD_PARTY_NOTICES.md names another version')"
rm "$P/build/packages.txt"; go $A; check "RZ24c nobody knows with which: refused" "$(refused 'does not name two packages')"; build
was=$(git -C "$P" rev-parse HEAD); echo '/* more */' >> "$P/tests/a.c"; touch -r "$P/build/autoexec.bin" "$P/tests/a.c"; commit; go $A
check "RZ25 a commit after the build, with an old date: refused" "$(refused "built from $was, not from this commit")"; build
echo x > "$P/src/notes.zip"; go $A; check "RZ26 a file in src that .gitignore hides: refused" "$(refused 'gitignore leaves out of the source: .*notes.zip')"; rm "$P/src/notes.zip"
for v in 'v9.8.70:0' 'v9.8.7-test3:0' 'v19.8.7:0' 'the new v9.8.7.:1' '(v9.8.7):1'; do printf 'ExtendRR %s\n\n## Good to know\n' "${v%:*}" > "$T/p/README.md"; commit; build; go $A
    if [ "${v##*:}" = 1 ]; then ok=$(made); else ok=$(refused 'README.md does not name v9.8.7'); fi; check "RZ27 a README that says '${v%:*}'" "$ok"; done
readme; commit; build
printf '#define XRR_VERSION "9.8.7-test1"\n#define XRR_BUILD "v9.8.7-test1"\n' > "$P/src/core/xrr.h"; go $A; check "RZ28 a test build: no release" "$(refused 'not a release build')"; git -C "$P" checkout -q -- src

for m in 'test_profile = developer' 'test_profile=support' '# test_profile = standard' 'test_profile = standard\ntest_profile = developer'; do printf "# ExtendRR v9.8.7\\n$m\\n" > "$P/config/ExtendRR.txt"; commit; build; go $A
    check "RZ31 settings that say '$m': no public package" "$(refused 'a public package begins with standard')"; done
printf '# ExtendRR v9.8.7\ntest_profile = standard   # the quick tests\n' > "$P/config/ExtendRR.txt"; commit; build; go $A; check "RZ32 standard: made" "$(made)"

g() { python3 -I tools/release_guard.py "$T/g" > "$T/out.txt" 2>&1; echo $?; }
mkdir "$T/g"; echo ok > "$T/g/a.txt"; check "RZ7 the guard lets an ordinary file through" "$([ "$(g)" = 0 ] && echo 1 || echo 0)"
for f in sample1.wav Sample1.MP3 sample.wav rickroll.rrclip film.rrmovie film.mp4 night.rrt aes256.key XDJRR.UPD rbp libc.so.6 export.pdb ANLZ0000.EXT; do
    echo x > "$T/g/$f"; check "RZ8 $f: refused" "$([ "$(g)" = 1 ] && grep -q "REFUSED .*$f" "$T/out.txt" && echo 1 || echo 0)"; rm "$T/g/$f"; done
printf 'RIFF1234WAVE' > "$T/g/readme.txt"; check "RZ9 a sound with another name: refused" "$([ "$(g)" = 1 ] && echo 1 || echo 0)"; rm "$T/g/readme.txt"
ln -s /etc/hosts "$T/g/l"; check "RZ10 a link: refused" "$([ "$(g)" = 1 ] && echo 1 || echo 0)"; rm "$T/g/l"
mkdir "$T/g/tests"; for f in README.md AGENTS.md tests/a.c; do
    printf 'see /Us%s/somebody/x\n' ers > "$T/g/$f"; check "RZ29 $f with a path of somebody's computer: refused" "$([ "$(g)" = 1 ] && grep -q "REFUSED .*$f" "$T/out.txt" && echo 1 || echo 0)"
    printf 'see C:\\Us%s\\somebody\\x\n' ers > "$T/g/$f"; check "RZ30 and one of Windows" "$([ "$(g)" = 1 ] && echo 1 || echo 0)"; rm "$T/g/$f"; done

# player_text.py, with a made-up player
mkdir "$T/pt"; cp tools/player_text.py "$T/pt/"; python3 -I - "$T/pt/prog" <<'EOF'
import sys
open(sys.argv[1], "wb").write(b"\0\0" + "Pull the red\nlever, please!".encode("utf-16le") + b"\0\0\0\0" + b"open the big blue door\0" + "SYNC ON".encode("utf-16le") + b"\0\0")
EOF
python3 -I "$T/pt/player_text.py" make "$T/pt/prog" > "$T/out.txt" 2>&1; check "RZ11 two sentences of a made-up player, and only checksums in the list" "$(grep -q '^2 sentences' "$T/out.txt" && ! grep -qi 'lever\|door' "$T/pt/player_text.sums" && echo 1 || echo 0)"
p() { python3 -I "$T/pt/player_text.py" check "$T/f" > "$T/out.txt" 2>&1; echo $?; }
printf 'puts("PULL THE"\n     " red lever, please");' > "$T/f"; check "RZ12 found in capitals and across two lines of C" "$([ "$(p)" = 1 ] && echo 1 || echo 0)"
printf 'P\0u\0l\0l\0 \0t\0h\0e\0 \0r\0e\0d\0 \0l\0e\0v\0e\0r\0 \0p\0l\0e\0a\0s\0e\0\0\0' > "$T/f"; check "RZ13 and in a built file, two bytes a letter" "$([ "$(p)" = 1 ] && echo 1 || echo 0)"
printf 'SYNC ON. Open the big door. Pull the red lever now.' > "$T/f"; check "RZ14 names and other sentences are not" "$([ "$(p)" = 0 ] && echo 1 || echo 0)"
python3 -I tools/player_text.py check src config tests tools README.md > "$T/out.txt" 2>&1; check "RZ15 this project has none of the player's" "$([ $? = 0 ] && echo 1 || echo 0)"
python3 -I tools/release_guard.py src config tests tools third_party > "$T/out.txt" 2>&1; check "RZ16 and nothing private" "$([ $? = 0 ] && echo 1 || echo 0)"
if [ $fails = 0 ]; then echo "RESULT ALL_PASS ($n checks)"; else echo "RESULT FAIL ($n checks, $fails failures)"; exit 1; fi
