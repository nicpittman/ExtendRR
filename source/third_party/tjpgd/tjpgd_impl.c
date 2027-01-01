/* tjpgd_impl.c -- XDJ-RR Mods: compiles TJpgDec, unmodified. A damaged picture can hold numbers whose products do
 * not fit in 32 bits: they wrap here, as the processor does it, instead of being undefined.
 *
 * Copyright (C) 2026 Johan Li and contributors.
 * License of this file: GPL-3.0-or-later (see LICENSE); of tjpgd.c and tjpgd.h: LICENSE in this folder.
 */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("wrapv", "no-strict-aliasing")
#endif
#include "tjpgd.c"
