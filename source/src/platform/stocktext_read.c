/* stocktext_read.c -- ExtendRR platform: reads the player's words and blues, once (see stocktext.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the thread that loads the library, before any module runs: neither the sound nor a screen waits for it, and no thread of ours is
 * there yet that could see half of it. A text counts only if it is exactly the one we know: its end is where it should be, and the
 * checksum is right. Every read goes through rrp_peek, so a page that is not there is only a text that was not read.
 */
#include <string.h>
#include "../abi/rr108.h"
#include "../core/xrr.h"
#include "../core/xrr_span.h"
#include "peek.h"
#include "stocktext.h"

static uint32_t sum(const void *p, unsigned n) { const uint8_t *b = p; uint32_t h = 0x811c9dc5u; while (n--) h = (h ^ *b++) * 0x01000193u; return h; }
/* As it stands on our strip: one line, one space between words. 0 = there is something in it we have no letter for */
static unsigned flat(char *o, const uint16_t *t, unsigned n, int how)
{
    unsigned k = 0; int gap = 0, colon = how & 4;
    for (unsigned i = 0; i < n; i++) {
        if (t[i] == '\n' && how & 2) break;
        if (t[i] == ' ' || t[i] == '\n') { gap = 1; continue; }
        if (t[i] < ' ' || t[i] > '~') return 0;
        if (t[i] == '*' && how & 1) continue;
        if (t[i] == ':' && colon) { colon = 0; continue; }
        if (gap && k) o[k++] = ' ';
        gap = 0; o[k++] = (char)(how & 8 && t[i] >= 'a' && t[i] <= 'z' ? t[i] - 32 : t[i]);
    }
    if (how & 8 && k && o[k - 1] == '.') k--;
    o[k] = 0;
    return k;
}
void rrp_stocktext_read(void)
{
    static const uint32_t BLUE[3][2] = WV_BLUE_TABLES; uint16_t t[STX_CHARS + 1], c[8]; unsigned at = 1; int words = 0, blues = 0; long from = xrr_span_clock();
    for (int i = 0; i < stx_n; i++) {
        const struct stx *s = &stx_list[i]; unsigned n = s->chars, k;
        if (n > STX_CHARS || at + n + 1 > stx_room || rrp_peek(s->at, t, (n + 1) * 2) || t[n] || sum(t, n * 2) != s->sum || !(k = flat(stx_pool + at, t, n, s->how))) continue;
        stx_where[i] = (uint16_t)at; at += k + 1; words++;
    }
    for (int i = 0; i < 3; i++) if (!rrp_peek(BLUE[i][0], c, sizeof c) && sum(c, sizeof c) == BLUE[i][1]) { memcpy(rrp_stock_blue[i], c, sizeof c); blues++; }
    xrr_log("STOCKTEXT %d of %d messages and %d of 3 blues are the player's own, read in %ld us", words, stx_n, blues, xrr_span_clock() - from);
}
