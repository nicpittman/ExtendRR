/* pre_text.c -- ExtendRR: Set Preflight, the result as a text to keep.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/xrr.h"
#include "preflight.h"
#include "../../core/features.h"

XRR_MAY_LACK(xrr_test_head);           /* core/features.h */

#ifndef XRR_PRODUCT
#define XRR_PRODUCT "ExtendRR"
#endif

static struct { char *t; size_t n, cap; int bad; } T;
static void __attribute__((format(printf, 1, 2))) say(const char *f, ...)
{
    char b[640]; va_list a;
    va_start(a, f); int n = vsnprintf(b, sizeof b, f, a); va_end(a);
    if (n < 0 || T.bad) return;
    if (n >= (int)sizeof b) n = (int)sizeof b - 1;
    if (T.n + (size_t)n + 1 > T.cap) {
        size_t cap = T.cap ? T.cap * 2 : 8192; char *p = realloc(T.t, cap);
        if (!p) { T.bad = 1; return; }
        T.t = p; T.cap = cap;
    }
    memcpy(T.t + T.n, b, (size_t)n + 1); T.n += (size_t)n;
}
char *pre_text(void)
{
    struct pre_state s; struct pre_hit h; int last = -1;
    memset(&T, 0, sizeof T);
    if (!pre_look(&s) || (s.st != PS_DONE && s.st != PS_GONE)) return NULL;
    say("%s %s, Set Preflight\n", XRR_PRODUCT, XRR_BUILD);
    if (xrr_test_head) say("Test mode %s\n", xrr_test_head());
    say("\n");
    say("USB %d, %s\n", s.kind - 1, s.name[0] ? s.name : "the whole stick");
    if (s.st == PS_GONE) say("The stick was removed before the end, so there is no result.\n"); else say("%s\n", pre_word[s.word]);
    say("%u of %u songs checked, in %ld seconds.\n", s.looked, s.n, s.ms / 1000);
    if (s.mb10) say("The stick reads %d.%d MB a second, the slowest 64 KB took %d ms.\n", s.mb10 / 10, s.mb10 % 10, s.worst_ms);
    say("The check reads headers, sizes and a few places in each song. It is read-only.\n");
    for (int i = 0; pre_hit(i, &h); i++) {
        const pre_rule *r = &pre_rules[h.rule];
        if (h.rule != last) { say("\n%s: %u\n  %s\n", r->what, s.by[h.rule], r->help); last = h.rule; }
        char line[520]; pre_line(&h, line, sizeof line);
        if (!h.nr) { say("  %s\n", line); continue; }
        say("  %u. %s\n", h.nr, line);
        if (r->level == PL_SONG) say("     %s\n", h.file);
    }
    if (s.hits == PRE_HITS) say("\nOnly the %d most important ones are listed here.\n", PRE_HITS);
    if (T.bad) { free(T.t); T.t = NULL; }
    return T.t;
}
