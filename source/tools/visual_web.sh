#!/bin/sh
# Builds one self-contained page that runs the visualiser's own C in the browser (WebAssembly), with
# made-up tracks, their sound, scene buttons and a two-deck mix. Open the result as a file; no server.
# Needs Clang with a wasm32 target, wasm-ld or Rust's rust-lld, and base64. Nothing is downloaded.
#   tools/visual_web.sh <output.html>      STUDIO_CLANG and STUDIO_WASM_LD as for studio/wasm
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
out=${1:?output page}; cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cc=${STUDIO_CLANG:-}; ld=${STUDIO_WASM_LD:-}
for c in clang /opt/homebrew/opt/llvm/bin/clang /usr/local/opt/llvm/bin/clang; do
    [ -n "$cc" ] || { command -v "$c" > /dev/null 2>&1 && "$c" --print-targets 2>/dev/null | grep -q wasm32 && cc=$c; } || true
done
[ -n "$cc" ] || { echo "no Clang with a wasm32 target (set STUDIO_CLANG)" >&2; exit 1; }
if [ -z "$ld" ]; then
    if command -v wasm-ld > /dev/null 2>&1; then ld=wasm-ld
    elif command -v rustup > /dev/null 2>&1; then ld=$(find "$(rustup run stable rustc --print sysroot)/lib/rustlib" -name rust-lld | head -1); fi
fi
[ -n "$ld" ] || { echo "no wasm-ld or rust-lld (set STUDIO_WASM_LD)" >&2; exit 1; }
printf '#include <stddef.h>\nvoid *memset(void *, int, size_t);\nvoid *memcpy(void *, const void *, size_t);\n' > "$T/string.h"
objs=
for s in tools/visual_web.c src/mods/visual/visual_*.c; do
    o="$T/$(basename "$s" .c).o"; objs="$objs $o"
    "$cc" --target=wasm32-unknown-unknown -std=gnu17 -O3 -ffreestanding -mbulk-memory -fvisibility=hidden -Wall -Wextra -I"$T" -Ithird_party/xz/upstream -c "$s" -o "$o"
done
case "$ld" in *rust-lld) set -- -flavor wasm ;; *) set -- ;; esac
# shellcheck disable=SC2086
"$ld" "$@" --no-entry --gc-sections --strip-all --export-memory -z stack-size=524288 -o "$T/visual.wasm" $objs
base64 < "$T/visual.wasm" | tr -d '\n' > "$T/b64"
awk -v f="$T/b64" '/@WASM@/ { i = index($0, "@WASM@"); printf "%s", substr($0, 1, i - 1); while ((getline line < f) > 0) printf "%s", line; print substr($0, i + 6); next } { print }' tools/visual_web.html > "$out"
echo "$out: $(wc -c < "$T/visual.wasm" | tr -d ' ') bytes of WebAssembly, page $(wc -c < "$out" | tr -d ' ') bytes"
