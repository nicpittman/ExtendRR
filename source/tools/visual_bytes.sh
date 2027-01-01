#!/bin/sh
# Bytes a picture of each visualiser scene moves (tools/visual_bytes.c). Needs clang; runs on any computer.
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
set -e
cd "$(dirname "$0")/.."; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; C=${CC:-clang}
printf '#include <string.h>\nvoid *count_memcpy(void *, const void *, size_t); void *count_memset(void *, int, size_t);\n#undef memcpy\n#undef memset\n#define memcpy count_memcpy\n#define memset count_memset\n' > "$T/count.h"
for f in src/mods/visual/visual_*.c; do $C -std=gnu17 -O2 -DVIS_PLAIN -Ithird_party/xz/upstream -include "$T/count.h" -fsanitize-coverage=trace-pc-guard,trace-loads,trace-stores -c "$f" -o "$T/$(basename "$f" .c).o"; done
$C -std=gnu17 -O2 -Ithird_party/xz/upstream tools/visual_bytes.c "$T"/*.o -lm -o "$T/bytes"; "$T/bytes"
