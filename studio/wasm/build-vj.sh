#!/bin/sh
# Build studio/wasm/vj.wasm: the pictures of VJ View (source/src/mods/visual, unchanged) for Video > Set video (js/setvideo).
# Needs Clang with the wasm32 target and wasm-ld or rust-lld, found as in build-menu.sh. STUDIO_VJ_OUTPUT writes elsewhere (the tests do).
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")"
work=$(mktemp -d "${TMPDIR:-/tmp}/rrmods-vj.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

compiler=${STUDIO_CLANG:-}
for candidate in clang /opt/homebrew/opt/llvm/bin/clang /usr/local/opt/llvm/bin/clang; do
    [ -z "$compiler" ] && command -v "$candidate" >/dev/null 2>&1 && "$candidate" --print-targets | grep -q wasm32 && compiler=$candidate
done
[ -n "$compiler" ] || { echo 'Studio needs Clang with a wasm32 target. Set STUDIO_CLANG to its path.' >&2; exit 1; }
linker=${STUDIO_WASM_LD:-wasm-ld}
if ! command -v "$linker" >/dev/null 2>&1 && command -v rustup >/dev/null 2>&1; then
    linker="$(rustup run stable rustc --print sysroot)/lib/rustlib/$(rustup run stable rustc -vV | sed -n 's/^host: //p')/bin/rust-lld"
fi
command -v "$linker" >/dev/null 2>&1 || { echo 'Studio needs wasm-ld or rust-lld. Set STUDIO_WASM_LD to its path.' >&2; exit 1; }

printf '#include <stddef.h>\nvoid *memset(void *, int, size_t);\nvoid *memcpy(void *, const void *, size_t);\n' > "$work/string.h"
for source in vj/vj_web.c ../../source/src/mods/visual/visual_*.c; do
    "$compiler" --target=wasm32-unknown-unknown -std=gnu17 -O3 -msimd128 -mbulk-memory -ffreestanding -fvisibility=hidden -Wall -Wextra -DVIS_WEB=1 \
        -I"$work" -I../../source/third_party/xz/upstream -c "$source" -o "$work/$(basename "${source%.c}").o"
done
case "$linker" in *rust-lld) set -- -flavor wasm ;; *) set -- ;; esac
"$linker" "$@" --no-entry --gc-sections --strip-all --export-memory -z stack-size=524288 -o "$work/vj.wasm" "$work"/*.o
output=${STUDIO_VJ_OUTPUT:-vj.wasm}
cp "$work/vj.wasm" "$output"
echo "Built $output ($(wc -c < "$output" | tr -d ' ') bytes)."
