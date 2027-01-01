#!/bin/sh
# make_release_zip.sh -- the public release zip, made the same way every time (v1.1.0 on).
# Usage: tools/make_release_zip.sh README OUTDIR
#   README   the user manual (README.md at the top of this repository)
#   OUTDIR   new folder: ExtendRR-vX.Y.Z.zip + SHA256SUMS.txt go there
# The zip holds autoexec.bin (from build/, made by a full build.sh of a release build),
# ExtendRR.txt and START-HERE.txt (config/), README.md, LICENSE and THIRD_PARTY_NOTICES.md, like v1.0.0's, the two licence texts for what
# is in rbp_inject, and SOURCE.txt: where exactly this release's source is, which the licence asks for. See SOURCE_AT below.
# It needs RR_KEY (your key) and RR_UPD (the official XDJRR.UPD 1.08): the player opens autoexec.bin only with the right key, and without
# the key nobody can see what is in it.
# Checks: XRR_BUILD is "vX.Y.Z" = "v" XRR_VERSION; nothing uncommitted or left out by .gitignore in the sources, config, tools and licences;
# built from exactly this commit (build/source-commit.txt) and with the glibc and GCC packages that THIRD_PARTY_NOTICES.md names (build/packages.txt), and autoexec.bin newer than every source; it holds exactly the three files that
# were built (verify_autoexec.py); README and config/ExtendRR.txt name this version; the test mode is standard (a test package for one player has its own way); no file contains the key; no sound, film, clip, log or
# other private file, and no sentence of the player's (release_guard.py, player_text.py).
# Part of ExtendRR, GPL-3.0-or-later.
set -e
# The public address of the repository: SOURCE.txt in the ZIP says that the source is there.
SOURCE_AT=${SOURCE_AT:-https://github.com/nicpittman/ExtendRR}
[ $# -eq 2 ] || { echo "usage: tools/make_release_zip.sh README OUTDIR"; exit 2; }
README=$(realpath "$1"); OUT=$(realpath -m "$2")          # before the cd: relative paths stay the caller's
cd "$(dirname "$0")/.."
MADE=
fail() { echo "make_release_zip: $1"; [ -z "$MADE" ] || rm -rf "${OUT:?}"; exit 1; }
VER=$(sed -n 's/^#define XRR_VERSION  *"\([^"]*\)".*/\1/p' src/core/xrr.h)
BUILD=$(sed -n 's/^#define XRR_BUILD  *"\([^"]*\)".*/\1/p' src/core/xrr.h)
printf '%s\n' "$VER" | grep -qxE '[0-9]+\.[0-9]+\.[0-9]+' && [ "$BUILD" = "v$VER" ] || fail "XRR_BUILD $BUILD is not v$VER, or that is no X.Y.Z: not a release build"
IN="src tests build.sh third_party config tools LICENSE THIRD_PARTY_NOTICES.md"
[ -z "$(git status --porcelain -- $IN "$README")" ] || fail "uncommitted changes: commit first"
HIDDEN=$(git ls-files --others --ignored --exclude-standard -- $IN | grep -vE '__pycache__/|\.DS_Store$' || true)      # build.sh would take these, and nobody finds them in the source
[ -z "$HIDDEN" ] || fail "files that .gitignore leaves out of the source: $HIDDEN"
[ -f build/autoexec.bin ] && [ -f "build/extendrr_$BUILD.so" ] || fail "no build/autoexec.bin for $BUILD: run build.sh"
COMMIT=$(git rev-parse HEAD); BUILT=$(cat build/source-commit.txt 2>/dev/null || echo unknown)
[ "$BUILT" = "$COMMIT" ] || fail "built from $BUILT, not from this commit ($COMMIT): run build.sh"
[ "$(wc -l < build/packages.txt 2>/dev/null || echo 0)" -eq 2 ] || fail "build/packages.txt does not name two packages: run build.sh"
while read -r PACKAGE HAS; do      # their licences ask for the source of exactly these versions, and the notices say where that is
    grep -qF "package $PACKAGE $HAS)" THIRD_PARTY_NOTICES.md || fail "built with $PACKAGE $HAS, and THIRD_PARTY_NOTICES.md names another version: correct the notices, with where its source is"
done < build/packages.txt
NEWER=$(find $IN -newer build/autoexec.bin -type f ! -path '*/__pycache__/*' ! -name .DS_Store | head -1)
[ -z "$NEWER" ] || fail "$NEWER is newer than build/autoexec.bin: run build.sh"
named() {                                              # v1.2.30 and v1.2.3-test1 are other versions; "v1.2.3." at the end of a sentence is this one
    grep -qE "(^|[^0-9A-Za-z.-])v$(printf '%s' "$VER" | sed 's/\./\\./g')([^0-9A-Za-z.-]|[.]([^0-9]|\$)|\$)" "$1" || fail "$1 does not name v$VER"
}
named "$README"
case $SOURCE_AT in https://?*) ;; *) fail "SOURCE_AT is not filled in: a release has to say where its source is" ;; esac
named config/ExtendRR.txt
MODE=$(sed -e 's/#.*//' -e 's/[[:space:]]*$//' config/ExtendRR.txt | sed -n 's/^[[:space:]]*test_profile[[:space:]]*=[[:space:]]*//p')
[ "$MODE" = standard ] || fail "config/ExtendRR.txt has test_profile = ${MODE:-nothing}: a public package begins with standard, in one line"
[ -f "$RR_KEY" ] || fail "RR_KEY is needed: without the key nobody can see what is in autoexec.bin"
[ -f "$RR_UPD" ] || fail "RR_UPD (the official XDJRR.UPD 1.08) is needed: with a wrong key no player would open autoexec.bin"
[ ! -e "$OUT" ] || fail "$OUT exists"
mkdir -p "$OUT/stage"; MADE=1
cp build/autoexec.bin config/ExtendRR.txt config/START-HERE.txt LICENSE THIRD_PARTY_NOTICES.md "$OUT/stage/"
python3 -I tools/join_manual.py "$README" > "$OUT/stage/README.md"; cp src/loader/LGPL-2.1.txt src/loader/GCC-RUNTIME-EXCEPTION-3.1.txt "$OUT/stage/"      # for glibc and GCC's runtime in rbp_inject and the Doom program
cat > "$OUT/stage/SOURCE.txt" <<EOF
ExtendRR v$VER: where its source is
==================================
ExtendRR is free software (GPL-3.0-or-later, see LICENSE), by Nic Pittman, built on RRMODS by Johan Li and contributors.

The complete source of exactly this release, with the scripts that build it:
  $SOURCE_AT/tree/$COMMIT
How to build it: source/README.md there. A changed version runs on the player in the same way as this one.
Not in it, because it is not ours to give: the key for autoexec.bin and the player's own libraries.

autoexec.bin also holds two programs with parts of glibc and GCC in them: rbp_inject, and the Doom program inside the library. Which versions,
their licences, where their source is and how to build them anew with other versions of them: THIRD_PARTY_NOTICES.md. The texts: LGPL-2.1.txt and GCC-RUNTIME-EXCEPTION-3.1.txt.
EOF
# What is inside autoexec.bin cannot be seen from outside: it is opened, and the three files that went in are searched like the rest
INSIDE="build/autoexec.sh build/rbp_inject build/extendrr_$BUILD.so"
python3 -I tools/verify_autoexec.py --key "$RR_KEY" --check-updater "$RR_UPD" --image "$OUT/stage/autoexec.bin" \
    --script build/autoexec.sh --injector build/rbp_inject --library "build/extendrr_$BUILD.so" || fail "autoexec.bin is not what was built, see above"
python3 -I tools/release_guard.py "$OUT/stage" $INSIDE || fail "refused, see above"
python3 -I tools/player_text.py check "$OUT/stage" $INSIDE || fail "a sentence of the player's, see above"
needle=$(head -n 1 "$RR_KEY" | head -c 31)                    # the same key search as check_no_secrets.sh
for f in "$OUT"/stage/* $INSIDE; do ! grep -qaF -- "$needle" "$f" || fail "$f CONTAINS THE KEY"; done
echo "make_release_zip: key scan of the zip's files: clean"
ZIP="ExtendRR-v$VER.zip"
python3 -I - "$OUT/stage" "$OUT/$ZIP" <<'EOF' || fail "the ZIP could not be made"
import os, sys, zipfile
src, dst = sys.argv[1], sys.argv[2]
names = ("autoexec.bin", "ExtendRR.txt", "START-HERE.txt", "README.md", "LICENSE", "THIRD_PARTY_NOTICES.md", "LGPL-2.1.txt", "GCC-RUNTIME-EXCEPTION-3.1.txt", "SOURCE.txt")
files = {name: open(os.path.join(src, name), "rb").read() for name in names}
with zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED) as z:
    for name in names:
        info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))   # fixed time: same bytes each run
        info.compress_type = zipfile.ZIP_DEFLATED
        info.external_attr = 0o644 << 16
        z.writestr(info, files[name])
with zipfile.ZipFile(dst) as z:                                         # and read again, as whoever downloads it does
    if {name: z.read(name) for name in z.namelist()} != files or not all(files.values()):
        sys.exit("the ZIP does not hold what went in, or a file is empty")
EOF
(cd "$OUT/stage" && sha256sum autoexec.bin ExtendRR.txt && cd .. && sha256sum "$ZIP") > "$OUT/SHA256SUMS.txt"
rm -rf "$OUT/stage"
echo "make_release_zip: $OUT/$ZIP for $BUILD at $(git rev-parse --short HEAD)"
cat "$OUT/SHA256SUMS.txt"
