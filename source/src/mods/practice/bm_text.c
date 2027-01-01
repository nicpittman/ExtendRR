/* bm_text.c -- ExtendRR: beatmatch practice, what the small readout says. See bm_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The readout holds 8 characters, so a result is shown a page at a time, 1.5 s each.
 */
#include <stdarg.h>
#include <stdio.h>
#include "bm_core.h"

#define PAGE_MS 1500u

__attribute__((format(printf, 2, 3))) static void put(char o[9], const char *f, ...)
{
    va_list a;
    va_start(a, f); vsnprintf(o, 9, f, a); va_end(a);       /* never more than 8 characters */
}

static const char *waiting(const struct bm_game *g, char o[9])
{
    int d = g->who & 1 ? 1 : 2;
    switch (g->why) {
    case BM_W_LOAD: put(o, "LOAD D%d", d); return o;
    case BM_W_NOGRID: put(o, "NOGRID %d", d); return o;
    case BM_W_SYNC: return "SYNC OFF";
    case BM_W_STOP_ONE: return "STOP ONE";
    case BM_W_PLAY_ONE: return "PLAY ONE";
    case BM_W_SHUFFLE: return "SHUFFLE";
    case BM_W_TOO_FAR: return "TOO FAR";
    default: return "";
    }
}
static const char *result(const struct bm_game *g, uint32_t page, char o[9])
{
    const struct bm_result *r = &g->res;
    int t = (r->tempo_ppm + (r->tempo_ppm < 0 ? -50 : 50)) / 100;           /* hundredths of a percent */
    unsigned a = (unsigned)(t < 0 ? -t : t);
    switch (page % 6) {
    case 0: put(o, "SCORE %u", g->score.total); break;
    case 1: put(o, "%u SEC", (unsigned)(r->lock_ms / 1000) % 1000); break;
    case 2: put(o, "%c%u.%02u%%", t < 0 ? '-' : '+', a / 100 % 100, a % 100); break;
    case 3: put(o, "OFF %uMS", (unsigned)(r->worst_us + 500) / 1000 % 1000); break;
    case 4:
        if (r->bar_off > 0) put(o, "BAR +%d", r->bar_off); else put(o, "FIXES %u", (unsigned)(r->corr + r->corr_hold) % 100);
        break;
    default:
        if (g->level != g->played_level) put(o, "LEVEL %d", g->level + 1); else return "STOP ONE";
    }
    return o;
}
const char *bm_text(const struct bm_game *g, uint32_t now_ms, char o[9])
{
    uint32_t page = (now_ms - g->t_end) / PAGE_MS;
    o[0] = 0;
    switch (g->state) {
    case BM_WAIT: return waiting(g, o);
    case BM_READY:
        if (now_ms / PAGE_MS % 2) put(o, "START D%d", g->ref ? 1 : 2); else put(o, "LEVEL %d", g->level + 1);
        return o;
    case BM_MATCH: case BM_HOLD:
        switch (g->hint) {
        case BM_H_FASTER: return "FASTER";
        case BM_H_SLOWER: return "SLOWER";
        case BM_H_PUSH: return "NUDGE >";
        case BM_H_BACK: return "NUDGE <";
        default: break;
        }
        if (g->state == BM_HOLD && bm_levels[g->level].says_locked) { put(o, "HOLD %u", (unsigned)(bm_levels[g->level].hold - g->hold_n) % 1000); return o; }
        return "LISTEN";
    case BM_DONE: return result(g, page, o);
    case BM_TIMEOUT: return page % 2 ? "STOP ONE" : "TIME UP";
    default:
        if (page % 2 == 0) return "NO SCORE";
        switch (g->why) {
        case BM_V_SYNC: return "SYNC ON";
        case BM_V_LOADED: return "NEW LOAD";
        case BM_V_REF_STOP: case BM_V_LEFT: return "STOPPED";
        default: return "NO DATA";
        }
    }
}
