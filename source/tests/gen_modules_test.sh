#!/bin/sh
# gen_modules_test.sh -- deterministic manifests, not registry/source drift.
# The generator must not silently change order, lose a module or accept a duplicate.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
w=$(mktemp -d "${TMPDIR:-/tmp}/gen-modules.XXXXXX"); trap 'rm -rf "$w"' EXIT
mkdir -p "$w/source/tools" "$w/source/src/core" "$w/source/src/platform" "$w/source/src/mods/example"
cp "$root/source/tools/gen_modules.py" "$w/source/tools/"
for path in build.sh src/core/modules.c src/core/modules.json src/generated_sources.sh src/core/module.json src/platform/module.json; do
    cp "$root/source/$path" "$w/source/$path"
done
cp "$root/source/src/mods/guard/guard.c" "$w/source/src/mods/example/"
cp "$root/source/src/platform/stockrest.c" "$root/source/src/platform/screenrest.c" "$root/source/src/platform/chip.c" "$w/source/src/platform/"
cat > "$w/source/src/mods/example/module.json" <<'JSON'
{"version":1,"modules":[{"id":"tempo_guard","key":"tempo_guard","default":0,"description":"guard","order":10,"note":""}],"sources":["src/mods/example/guard.c"],"source_positions":{"src/mods/example/guard.c":0}}
JSON
cat > "$w/source/src/core/module.json" <<'JSON'
{"version":1,"modules":[],"sources":[],"source_positions":{}}
JSON
python3 -I "$w/source/tools/gen_modules.py" || exit 1
grep -q 'src/mods/example/guard.c' "$w/source/src/generated_sources.sh"
grep -q 'xrr_mod_tempo_guard' "$w/source/src/core/modules.c"
grep -q '^# tools/gen_modules.py derives src/generated_sources.sh and src/core/modules.json from ' "$w/source/build.sh"
cp "$w/source/src/core/modules.json" "$w/first-index"
cp "$w/source/src/generated_sources.sh" "$w/first-sources"
python3 -I "$w/source/tools/gen_modules.py" --check > "$w/check" 2>&1 || exit 1
python3 -I "$w/source/tools/gen_modules.py" --check > "$w/check2" 2>&1 || exit 1
cmp "$w/check" "$w/check2"
cmp "$w/source/src/core/modules.json" "$w/first-index"
cmp "$w/source/src/generated_sources.sh" "$w/first-sources"
python3 - "$w" <<'PY'
import json, pathlib, sys
w=pathlib.Path(sys.argv[1]); p=w/'source/src/mods/example/module.json'
data=json.loads(p.read_text()); data['modules'][0]['key']='wrong'; p.write_text(json.dumps(data))
PY
if GEN_MODULES_TEST_WORK=1 python3 -I "$w/source/tools/gen_modules.py" > "$w/refused" 2>&1; then echo 'FAIL a descriptor/manifest mismatch was accepted'; exit 1; fi
grep -q 'manifest wrong/0' "$w/refused"
echo 'RESULT ALL_PASS (generated registry/source are stable; a descriptor mismatch is refused)'
