#!/bin/sh
# Build studio/wasm/clip.wasm: ExtendRR' film encoder and reader for Video > Clip or film (js/clip-*.js).
# build-menu.sh runs it at its end; alone it needs Clang with the wasm32 target and wasm-ld or rust-lld, found as there.
# STUDIO_CLIP_OUTPUT writes elsewhere (the tests do).
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -eu
cd "$(dirname "$0")"
work=$(mktemp -d "${TMPDIR:-/tmp}/rrmods-clip.XXXXXX")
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

# SIMD: every browser since 2023 has it, and a clip is ready in half the time.
for source in clip/clip_web.c clip/movie_web.c libc.c ../../source/tools/clip/clip_enc.c ../../source/tools/clip/movie_enc.c \
    ../../source/src/mods/clip/clip_dec.c ../../source/src/mods/movies/movie_file.c; do
    "$compiler" --target=wasm32-unknown-unknown -O3 -msimd128 -ffreestanding -fno-builtin -nostdlib -ffunction-sections -fdata-sections \
        -Wall -Iinclude -c "$source" -o "$work/$(basename "${source%.c}").o"
done
case "$linker" in *rust-lld) set -- -flavor wasm ;; *) set -- ;; esac
"$linker" "$@" --no-entry --gc-sections --strip-all --export-memory -z stack-size=262144 -o "$work/clip.wasm" "$work"/*.o
output=${STUDIO_CLIP_OUTPUT:-clip.wasm}
cp "$work/clip.wasm" "$output"
echo "Built $output ($(wc -c < "$output" | tr -d ' ') bytes)."
