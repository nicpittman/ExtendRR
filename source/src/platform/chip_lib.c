/* chip_lib.c -- ExtendRR platform: the player's library for its graphics chip (see chip_lib.h; the words: G2D_CODE in abi/rr108.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player has it loaded, for its covers. We look up where, and call it there: nothing is loaded and nothing is opened by us. Every function
 * must begin with the two words we have read; one that does not, and none is used.
 */
#include "../core/xrr.h"
#include "../abi/rr108.h"
#include "peek.h"
#include "chip_lib.h"

static uint32_t hex(const char **p)
{
    uint32_t v = 0;
    for (; ; (*p)++) {
        const char c = **p;
        if (c >= '0' && c <= '9') v = v * 16 + (uint32_t)(c - '0'); else if (c >= 'a' && c <= 'f') v = v * 16 + (uint32_t)(c - 'a' + 10); else return v;
    }
}
uint32_t rrp_chip_mapped(const char *name, int end, uint32_t *to)
{
    char row[320]; uint32_t at = 0;
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    while (fgets(row, sizeof row, f)) {          /* "2ab43000-2ab48000 r-xp 00000000 00:0d 3528   /usr/lib/libg2d.so.0.8" */
        const char *p = row, *n = strstr(row, name);
        if (!n || (end && n[strlen(name)] != '\n')) continue;
        const uint32_t a = hex(&p); if (*p++ != '-') continue;
        const uint32_t b = hex(&p);
        if (!at) at = a;
        if (to) *to = b;
    }
    fclose(f);
    return at;
}
int rrp_chip_lib(struct rrp_chip_lib *o, char *why, size_t n)
{
    static const uint32_t CODE[][3] = G2D_CODE;
    void *at[sizeof CODE / sizeof *CODE];
    _Static_assert(sizeof at == sizeof *o, "one word for each function");
    uint32_t to = 0; const uint32_t base = rrp_chip_mapped(G2D_LIB_NAME, 1, &to);
    memset(o, 0, sizeof *o);
    if (!base) { snprintf(why, n, "The library of the graphics chip is not loaded"); return -1; }
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) {
        uint32_t w[2] = { 0, 0 };
        if (base + CODE[i][0] + 8 > to || rrp_peek(base + CODE[i][0], w, 8) || w[0] != CODE[i][1] || w[1] != CODE[i][2]) {
            xrr_log("CHIP_REFUSED the library at 0x%x: function %u holds %08x %08x, expected %08x %08x", (unsigned)base, i,
                    (unsigned)w[0], (unsigned)w[1], (unsigned)CODE[i][1], (unsigned)CODE[i][2]);
            snprintf(why, n, "The library of the graphics chip is another one"); return -1;
        }
        at[i] = (void *)(uintptr_t)(base + CODE[i][0]);
    }
    memcpy(o, at, sizeof at);
    return 0;
}
