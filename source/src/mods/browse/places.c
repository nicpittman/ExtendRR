/* places.c -- ExtendRR: GENRE, KEY, BPM, ALBUM, LABEL, YEAR, RATING, COLOR and DATE ADDED as places of the song list.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing of it is made before somebody goes there. Every song already has one number for each of these (browser_sort.c), so
 * a place is one pass over the numbers and one sort by counting: a few milliseconds for 7,400 songs, no text is compared. The
 * groups of one category are kept, those of the one before are given back.
 */
#include <stdlib.h>
#include <string.h>
#include "browser_sort.h"
#include "brw_look.h"
#include "places.h"

static const uint8_t BY[C_N] = { [C_GENRE] = BY_GENRE, [C_KEY] = BY_KEY, [C_BPM] = BY_BPM, [C_ALBUM] = BY_ALBUM, [C_LABEL] = BY_LABEL,
    [C_YEAR] = BY_YEAR, [C_RATING] = BY_RATING, [C_COLOR] = BY_COLOR, [C_DATE] = BY_DATE };
int brw_place_by(int cat) { return cat >= 0 && cat < C_N ? BY[cat] : 0; }
static int falls(int cat) { return cat == C_YEAR || cat == C_RATING || cat == C_DATE; }      /* the newest, the best first */

uint32_t brw_place_value(const struct lib *l, uint32_t ti, int cat)
{
    const int by = brw_place_by(cat);
    const uint32_t v = by ? brw_value(l, ti, by) : 0;
    return by == BY_BPM ? (v + 50) / 100 : by == BY_DATE ? v / 32 : v;           /* whole BPM; months */
}

static struct { const struct lib *l; unsigned gen; uint32_t n[C_N]; } g_cnt[2];
uint32_t brw_place_count(const struct lib *l, int cat)
{
    if (!brw_place_by(cat)) return 0;
    const int k = l->kind == 3;
    if (g_cnt[k].l != l || g_cnt[k].gen != g_lib_gen) {
        enum { BITS = 4096 };                    /* BPM, years and months are below it; the ranks count up without a gap */
        static uint32_t seen[BITS / 32];
        g_cnt[k].l = l; g_cnt[k].gen = g_lib_gen;
        for (int c = 0; c < C_N; c++) {
            uint32_t n = 0, top = 0;
            if (BY[c] == BY_GENRE || BY[c] == BY_ALBUM || BY[c] == BY_LABEL) {
                uint32_t low = 0xffffffffu;      /* the blank ones used up the first number */
                for (uint32_t i = 0; i < l->n; i++) { uint32_t v = brw_value(l, i, BY[c]); if (v > top) top = v; if (v && v < low) low = v; }
                n = top ? top - low + 1 : 0;
            } else if (BY[c]) {
                memset(seen, 0, sizeof seen);
                for (uint32_t i = 0; i < l->n; i++) {
                    uint32_t v = brw_place_value(l, i, c);
                    if (v && v < BITS && !(seen[v / 32] >> v % 32 & 1)) { seen[v / 32] |= 1u << v % 32; n++; }
                }
            }
            g_cnt[k].n[c] = n;
        }
    }
    return g_cnt[k].n[cat];
}

static struct { const struct lib *l; unsigned gen; int cat; struct brw_group *g; uint32_t n, *trk; } G;
uint32_t brw_groups(const struct lib *l, int cat, const struct brw_group **g)
{
    if (G.l == l && G.gen == g_lib_gen && G.cat == cat) { *g = G.g; return G.n; }
    free(G.g); free(G.trk); memset(&G, 0, sizeof G);
    *g = NULL;
    if (!brw_place_by(cat) || !l->n) return 0;
    struct brw_one *a = malloc((size_t)l->n * sizeof *a), *b = malloc((size_t)l->n * sizeof *b);
    uint32_t n = 0;
    G.trk = malloc((size_t)l->n * 4);
    if (a && b && G.trk) {
        for (uint32_t i = 0; i < l->n; i++) {
            const uint32_t ti = l->by_title[i], v = brw_place_value(l, ti, cat);
            a[i] = (struct brw_one){ !v ? 0xffffffffu : falls(cat) ? 0x7fffffffu - v : v, { ti, 0 } };
        }
        brw_radix(a, b, l->n);
        for (uint32_t i = 0; i < l->n; i++) n += !i || a[i].v != a[i - 1].v;
        G.g = malloc((size_t)n * sizeof *G.g);
    }
    if (G.g) {
        for (uint32_t i = 0; i < l->n; i++) {
            if (!i || a[i].v != a[i - 1].v) G.g[G.n++] = (struct brw_group){ brw_place_value(l, a[i].p.ti, cat), i, 0 };
            G.trk[i] = a[i].p.ti; G.g[G.n - 1].cnt++;
        }
        G.l = l; G.gen = g_lib_gen; G.cat = cat;
    } else { free(G.trk); G.trk = NULL; }
    free(a); free(b);
    *g = G.g;
    return G.n;
}
const uint32_t *brw_group_songs(const struct lib *l, const struct brw_group *g) { (void)l; return G.trk ? G.trk + g->first : NULL; }

const char *brw_month_text(uint32_t month, char o[12])
{
    static const char M[] = "JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";
    const unsigned m = month % 16;
    if (m >= 1 && m <= 12) snprintf(o, 12, "%.3s %u", M + 3 * (m - 1), 1980u + (month / 16 & 127)); else snprintf(o, 12, "?");
    return o;
}
void brw_group_name(const struct lib *l, int cat, const struct brw_group *g, char *o, size_t cap)
{
    static const char *const NONE[C_N] = { [C_GENRE] = "(no genre)", [C_KEY] = "(no key)", [C_BPM] = "(no BPM)", [C_ALBUM] = "(no album)", [C_LABEL] = "(no label)",
        [C_YEAR] = "(no year)", [C_RATING] = "(no stars)", [C_COLOR] = "(no color)", [C_DATE] = "(no date)" };
    char d[12];
    const struct trk *t = &l->t[*brw_group_songs(l, g)];
    if (!g->v) snprintf(o, cap, "%s", NONE[cat] ? NONE[cat] : "?");
    else if (cat == C_KEY) xrr_keys_text(l->pool + t->key, o, cap);
    else if (cat == C_BPM) snprintf(o, cap, "%u BPM", (unsigned)g->v);
    else if (cat == C_YEAR) snprintf(o, cap, "%u", (unsigned)g->v);
    else if (cat == C_RATING) snprintf(o, cap, "%u star%s", (unsigned)g->v, g->v == 1 ? "" : "s");
    else if (cat == C_COLOR) snprintf(o, cap, "%s", brw_color_name((int)g->v));
    else if (cat == C_DATE) snprintf(o, cap, "%s", brw_month_text(g->v, d));
    else { const char *u = l->pool + (cat == C_GENRE ? t->genre : cat == C_ALBUM ? t->album : t->label); brw_font_text(o, cap, u, strlen(u)); }
}
const struct brw_group *brw_group_find(const struct lib *l, int cat, uint32_t v, const char *name)
{
    const struct brw_group *g; const uint32_t n = brw_groups(l, cat, &g);
    char t[64];
    if (cat != C_GENRE && cat != C_ALBUM && cat != C_LABEL) name = NULL;         /* a number says it all */
    for (uint32_t i = 0; i < n; i++) if (g[i].v == v) {
        if (!name || !v) return &g[i];
        brw_group_name(l, cat, &g[i], t, sizeof t);
        if (!strcmp(t, name)) return &g[i];
        break;
    }
    for (uint32_t i = 0; name && i < n; i++) { brw_group_name(l, cat, &g[i], t, sizeof t); if (g[i].v && !strcmp(t, name)) return &g[i]; }
    return NULL;
}
