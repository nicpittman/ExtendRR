/* keep_page.c -- ExtendRR: MODS menu > Safety > Song rescue: below its rows, what is in memory now.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rows are ordinary ones (menu/settings.c). Below them one entry for each deck with a song: its disk (../../ui/disk.h), its title, how much of it
 * is safe and for how long, a bar that fills, and why something did not fit. At the foot what all of it uses and what is free. Drawn
 * again only when one of these numbers changed. Menu thread.
 */
#include "../../core/xrr.h"
#include "../../ask/page.h"
#include "keep.h"
#include "keep_sign.h"

enum { DECKS = 4 };
static struct xrr_kept g_k[DECKS];
static int g_there[DECKS], g_mb, g_free, g_on;

static int tick(long now)
{
    static long looked; static struct xrr_kept k; int moved = 0;
    if (looked && now - looked < 250) return 0;
    looked = now;
    for (int d = 0; d < DECKS; d++) {
        int there = xrr_kept(d, &k);
        if (there == g_there[d] && (!there || !memcmp(&k, &g_k[d], sizeof k))) continue;
        g_there[d] = there; g_k[d] = k; moved = 1;
    }
    int mb = xrr_keep_mb(), left = xrr_keep_free(), on = xrr_keep_runs();
    if (mb != g_mb || on != g_on || left > g_free + 2 || left < g_free - 2) { g_mb = mb; g_free = left; g_on = on; moved = 1; }      /* what is free is never still */
    return moved;
}
static const page_pen *P;
static void fill(void *none, int x, int y, int w, int h, uint16_t c) { (void)none; P->fill(x, y, w, h, c); }
static int fitted(const page_pen *p, int x, int y, int size, const char *t, int w, uint16_t c)      /* cut off where it has to end, never in the middle of a letter */
{
    char s[120]; size_t n;
    if (w <= 0) return x;
    snprintf(s, sizeof s, "%s", t); n = strlen(s);
    while (n && p->text_w(size, s) > w) { do n--; while (n && ((uint8_t)s[n] & 0xc0) == 0x80); s[n] = 0; }
    return p->text(x, y, size, s, c, p->c[PC_BG]);
}
void ks_words(const struct xrr_kept *k, char *o, size_t n, int small)      /* how much of it is safe */
{
    char mb[32] = "", at[24] = "";
    if (k->of) { if (k->mb >= k->of) snprintf(mb, sizeof mb, ", %d MB", k->of); else snprintf(mb, sizeof mb, ", %d of %d MB", k->mb, k->of); }
    if (k->secs >= 0) snprintf(at, sizeof at, "%d:%02d", k->secs / 60, k->secs % 60);
    if (k->sign == KEEP_SIGN_ALL) snprintf(o, n, small ? "all safe%s" : "all of it is safe%s", mb);
    else if (k->sign == KEEP_SIGN_OUT) snprintf(o, n, small ? "plays from memory" : "stick out, plays from memory to its end");
    else if (k->sign == KEEP_SIGN_LEFT) snprintf(o, n, at[0] ? "stick out, %s left" : "stick out, only a part is here", at);
    else if (k->sign == KEEP_SIGN_BACK) snprintf(o, n, small ? "stick is back" : "stick is back, plays from memory");
    else if (k->sign == KEEP_SIGN_BARE) snprintf(o, n, small ? "NOT SAFE" : "NOT SAFE, leave the stick in");
    else if (k->sign > 0) snprintf(o, n, at[0] && !small ? "%d%%, safe for %s%s" : "%d%%%.0s%s", k->percent, at, mb);
    else snprintf(o, n, "%s", "not in memory");
}
static void draw(const page_pen *p, int offer)
{
    (void)offer; P = p;
    char t[96]; int n = 0, cap = p->cap(PEN_SMALL), line = cap + 7, y = p->y + 2, foot = p->y + p->h - cap - 1;
    for (int d = 0; d < DECKS; d++) n += g_there[d];
    if (!g_on) { p->text(p->x, y + 4, PEN_SMALL, "Song rescue is off. No song is in memory.", p->c[PC_DIM], p->c[PC_BG]); return; }
    if (!n) p->text(p->x, y + 4, PEN_SMALL, "No song is loaded.", p->c[PC_DIM], p->c[PC_BG]);
    int two = n && (foot - 4 - y) / n >= 2 * line + 5;       /* room for a second line for each */
    for (int d = 0; d < DECKS; d++) {
        if (!g_there[d]) continue;
        const struct xrr_kept *k = &g_k[d]; int x = p->x, right = p->x + p->w, amber = k->sign >= KEEP_SIGN_OUT; char nr[2] = { (char)('1' + d), 0 };
        p->text(x, y, PEN_SMALL, nr, p->c[d & 1 ? PC_DECK2 : PC_DECK1], p->c[PC_BG]);
        ks_disk(NULL, fill, x + 14, y + (cap - UI_DISK) / 2, k->sign ? k->sign : 1, p->c[PC_TEXT], p->c[PC_LINE], p->c[PC_OFFER], p->c[PC_WARN]);
        x += 14 + UI_DISK + 7;
        ks_words(k, t, sizeof t, !two);
        uint16_t c = k->sign == KEEP_SIGN_BARE || k->sign == KEEP_SIGN_LEFT ? p->c[PC_WARN] : amber ? p->c[PC_OFFER] : p->c[PC_TEXT];
        int w = p->text_w(PEN_SMALL, t);
        fitted(p, x, y, PEN_SMALL, k->title[0] ? k->title : "Song without a title", (two ? right : right - w - 10) - x, p->c[PC_TEXT]);
        if (!two) p->text(right - w, y, PEN_SMALL, t, c, p->c[PC_BG]);
        else {
            y += line; int end = p->text(x, y, PEN_SMALL, t, c, p->c[PC_BG]);
            if (k->why[0]) { char more[96]; snprintf(more, sizeof more, "(%s)", k->why); fitted(p, end + 8, y, PEN_SMALL, more, right - end - 8, p->c[PC_DIM]); }
        }
        y += line - 2;
        int part = k->percent > 100 ? 100 : k->percent, full = (right - x) * part / 100;
        p->fill(x, y, full, 2, amber ? p->c[PC_OFFER] : p->c[PC_TEXT]); p->fill(x + full, y, right - x - full, 2, p->c[PC_LINE]);
        y += 7;
    }
    snprintf(t, sizeof t, "%d of at most %d MB used, %d MB free", g_mb, xrr_keep_most(), g_free);
    p->text(p->x, foot, PEN_SMALL, t, p->c[PC_DIM], p->c[PC_BG]);
}
const menu_under xrr_keep_under = { tick, draw };
