/* host_sort_test.c -- ExtendRR: the orders and filters of the MODS browser (src/mods/browse/browser_sort.c)
 * against a plain sort that asks what the DJ would ask: title before title, letter by letter.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Run: tools/test_host.sh sort. Made-up libraries: many songs with the same title, artist, key and BPM, and in each
 * column some that have none. With TIMES set in the environment it also says how long 7,400 and 20,000 songs take.
 */
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <time.h>
#include "../src/mods/browse/browser_sort.c"

static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)
static uint32_t t_x = 1;
static uint32_t rnd(uint32_t n) { t_x ^= t_x << 13; t_x ^= t_x >> 17; t_x ^= t_x << 5; return t_x % n; }
static long now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000L + t.tv_nsec / 1000; }

static const char *const WORD[] = { "", "Night", "night", "NIGHT", "Over", "Delta", "delta plain", "Sun", "Moon", "Ferry", "  ", "Zz", "0800", "caf\xc3\xa9", "CAF\xc3\x89", "Glass", "Line", "Eve", "a", "B" };
static const char *const STYLE[] = { "Techno", "techno", "House", "", "Drum & Bass", "Breaks", "Ambient", "HOUSE" };
static struct lib *g; static char *g_text;
static uint32_t put(const char *t) { size_t n = strlen(t) + 1; uint32_t at = (uint32_t)g->used; memcpy(g->pool + at, t, n); g->used += n; return at; }
#define S(what) (g->pool + g->t[ti].what)

/* a list nobody put in order: by_hand must say so for every value but BPM */
static void by_hand(void)
{
    uint32_t t[60]; int wrong = 0, chance = 0, few = 0, end = 0;
    for (int run = 0; run < 400; run++) {
        const uint32_t n = 12 + rnd(48);
        for (uint32_t i = 0; i < n; i++) t[i] = rnd(g->n);
        chance += !brw_by_hand(g, t, n);
        for (int k = 1; k < BRW_STEPS; k++) {
            const struct brw_only no = { 0 }; uint32_t m, cut, steps = 0, in[60]; struct brw_pick *p = brw_pick(g, t, n, brw_step[k], &no, &m, &cut);
            for (uint32_t i = 0; i < m; i++) { in[i] = p[i].ti; steps += i && brw_value(g, in[i], brw_step[k].by) != brw_value(g, in[i - 1], brw_step[k].by) && brw_value(g, in[i], brw_step[k].by); }
            free(p);
            if (steps < 3 || brw_step[k].by == BY_BPM) continue;
            wrong += brw_by_hand(g, in, m);
        }
        for (uint32_t i = 0; i < 5; i++) t[i] = g->by_title[i * 7];
        few += !brw_by_hand(g, t, 4);
        for (uint32_t i = 0; i < 20; i++) t[i] = rnd(g->n);
        for (uint32_t i = 1; i < 20; i++) for (uint32_t k = i; k && g->t[t[k]].bpm_x100 < g->t[t[k - 1]].bpm_x100; k--) { uint32_t x = t[k]; t[k] = t[k - 1]; t[k - 1] = x; }
        end += !brw_by_hand(g, t, 20);
    }
    CHECK(!wrong, "S6 a list by title, artist, key, time, stars, genre or date, up or down: not put in order by hand");
    CHECK(chance <= 4 && end <= 12, "S6 songs in any order are (all but %d of 400), and so is a set that climbs (all but %d of 400)", chance, end);
    CHECK(!few, "S6 four songs are too few to tell");
}

/* ------------------------------ the plain way ------------------------------ */
/* the letters as a person reads them: no difference between small and capital. "" = nothing there */
static int plain_text(const char *a, const char *b)
{
    char x[2][100]; snprintf(x[0], 100, "%s", a); snprintf(x[1], 100, "%s", b);
    for (int k = 0; k < 2; k++) for (char *p = x[k]; (p = strstr(p, "\xc3\xa9")); ) p[1] = '\x89';       /* the only accent there is */
    return strcasecmp(x[0], x[1]);
}
static const char *text_of(uint32_t ti, int by) { return by == BY_TITLE ? S(title) : by == BY_ARTIST ? S(artist) : by == BY_ALBUM ? S(album) : by == BY_LABEL ? S(label) : S(genre); }
static long num_of(uint32_t ti, int by)
{
    const struct trk *t = &g->t[ti];
    return by == BY_BPM ? (long)t->bpm_x100 : by == BY_KEY ? t->keyn : by == BY_TIME ? t->secs : by == BY_RATING ? (t->rating > 5 ? 0 : t->rating) : by == BY_YEAR ? t->year : by == BY_COLOR ? (t->color > 8 ? 0 : t->color) : by == BY_PLAYS ? t->plays : t->added;
}
static int is_text(int by) { return by == BY_TITLE || by == BY_ARTIST || by == BY_GENRE || by == BY_ALBUM || by == BY_LABEL; }
static int has_none(uint32_t ti, int by) { if (!is_text(by)) return !num_of(ti, by); const char *t = text_of(ti, by); while (*t == ' ') t++; return !*t; }
static int before(uint32_t a, uint32_t b, int by, int down)      /* < 0: a stands before b */
{
    int na = has_none(a, by), nb = has_none(b, by);
    if (by == BY_LIST) return 0;
    if (na || nb) return na - nb;
    int c = is_text(by) ? plain_text(text_of(a, by), text_of(b, by)) : num_of(a, by) < num_of(b, by) ? -1 : num_of(a, by) > num_of(b, by);
    return down ? -c : c;
}
static int plain_only(uint32_t ti, uint32_t like, int by)
{
    if (!by) return 1;
    if (has_none(ti, by)) return 0;
    if (is_text(by)) return !plain_text(text_of(ti, by), text_of(like, by));
    if (by != BY_BPM) return num_of(ti, by) == num_of(like, by);
    double whole = (double)((num_of(like, by) + 50) / 100), v = (double)num_of(ti, by) / 100;
    return v >= whole - 3 && v <= whole + 3;
}
/* one song after the other to its place, behind all that do not come after it */
static void plain_sort(struct brw_pick *p, uint32_t n, int by, int down, int fine)
{
    for (uint32_t i = 1; i < n; i++) {
        struct brw_pick me = p[i]; uint32_t k = i;
        for (; k; k--) {
            int c = before(p[k - 1].ti, me.ti, by, down);
            if (fine && !c) c = before(p[k - 1].ti, me.ti, BY_KEY, 0);
            if (fine && !c) c = before(p[k - 1].ti, me.ti, BY_BPM, 0);
            if (c <= 0) break;
            p[k] = p[k - 1];
        }
        p[k] = me;
    }
}

/* ------------------------------- a library --------------------------------- */
static int cmp_title(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; int c = cmp_text(g->pool + g->t[x].title, g->pool + g->t[y].title);
    return c ? c : x < y ? -1 : 1;
}
static int cmp_artist(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; int c = cmp_text(g->pool + g->t[x].artist, g->pool + g->t[y].artist); return c ? c : x < y ? -1 : 1; }
static void lib_new(uint32_t n, int bare)        /* bare: nothing but titles */
{
    char s[80];
    g = calloc(1, sizeof *g); g->n = n; g->t = calloc(n + 1, sizeof *g->t); g->pool = g_text = malloc((size_t)n * 100 + 100); put("");
    for (uint32_t i = 0; i < n; i++) {
        struct trk *t = &g->t[i]; t->id = i + 1;
        if (n < 3000) snprintf(s, sizeof s, "%s", WORD[rnd(20)]); else snprintf(s, sizeof s, "%s %s %u", WORD[rnd(20)], WORD[rnd(20)], rnd(n));
        t->title = put(s); snprintf(s, sizeof s, n < 3000 ? "%s" : "%s %u", WORD[rnd(20)], rnd(n / 3 + 1)); t->artist = put(bare ? "" : s);
        t->genre = put(bare ? "" : STYLE[rnd(8)]);
        snprintf(s, sizeof s, "%s", WORD[rnd(20)]); t->album = put(bare ? "" : s); t->label = put(bare ? "" : STYLE[rnd(8)]);
        if (bare) continue;
        t->bpm_x100 = rnd(12) ? 8000 + rnd(n < 3000 ? 12 : 9000) * (n < 3000 ? 137 : 1) : 0; t->keyn = (uint8_t)rnd(25); t->secs = (uint16_t)(rnd(9) ? rnd(65536) : 0);
        t->year = (uint16_t)(rnd(4) ? 1990 + rnd(37) : 0); t->color = (uint8_t)rnd(10); t->plays = (uint16_t)(rnd(3) ? rnd(40) : 0);
        t->rating = (uint8_t)rnd(7); t->added = rnd(5) ? (uint16_t)(46 * 512 + (1 + rnd(12)) * 32 + 1 + rnd(28)) : 0;
    }
    g->by_title = malloc(((size_t)n + 1) * 4); g->art_trk = malloc(((size_t)n + 1) * 4); g->art = calloc(n + 1, sizeof *g->art);
    for (uint32_t i = 0; i < n; i++) g->by_title[i] = g->art_trk[i] = i;
    qsort(g->by_title, n, 4, cmp_title); qsort(g->art_trk, n, 4, cmp_artist);
    for (uint32_t i = 0; i < n; i++) {           /* a group for each spelling, as the export has them */
        if (!i || strcmp(g->pool + g->t[g->art_trk[i]].artist, g->pool + g->art[g->na - 1].name)) g->art[g->na++] = (struct grp){ i + 1, g->t[g->art_trk[i]].artist, i, 0 };
        g->art[g->na - 1].cnt++;
    }
    brw_ranks(g);
}
static void lib_end(void) { free(g->t); free(g->pool); free(g->by_title); free(g->art); free(g->art_trk); free(g); g = NULL; }

/* every order, and every filter with every order, of the list t[0..n) */
static int all_right(const uint32_t *t, uint32_t n, int filters)
{
    struct brw_pick *w = malloc((g->n + n + 1) * sizeof *w); int bad = 0;
    for (int s = 0; s < BRW_STEPS; s++) for (int by = 0; by < BY_N; by++) for (int all = 0; all < 2; all++) {
        struct brw_only o = { 0, 0, 0, 0 }; uint32_t like = n ? t[rnd(n)] : 0, m = 0, cut = 0, k = 0, kc;
        if ((by && !filters) || (!by && all) || (by && !n)) continue;
        if (by) {
            int can = by != BY_TITLE && by != BY_TIME && by != BY_PLAYS && !has_none(like, by);
            if (brw_only_like(g, like, by, &o) != can) bad++;
            if (!can) continue;
            o.all = (uint8_t)all;
        }
        struct brw_pick *r = brw_pick(g, t, n, brw_step[s], &o, &m, &cut);
        for (uint32_t i = 0; i < n; i++) if (plain_only(t[i], like, by)) w[k++] = (struct brw_pick){ t[i], i };
        kc = k;
        for (uint32_t i = 0; all && i < g->n; i++) {
            uint32_t ti = g->by_title[i]; int in = 0;
            for (uint32_t q = 0; q < n && !in; q++) in = t[q] == ti;
            if (!in && plain_only(ti, like, by)) w[k++] = (struct brw_pick){ ti, BRW_ELSEWHERE };
        }
        plain_sort(w, kc, brw_step[s].by, brw_step[s].down, by); plain_sort(w + kc, k - kc, brw_step[s].by, brw_step[s].down, by);
        if (!r || m != k || cut != kc) bad++;
        else for (uint32_t i = 0; i < k; i++) if (r[i].ti != w[i].ti || r[i].at != w[i].at) { bad++; break; }
        free(r);
    }
    unsigned has = 1;
    for (int by = 1; by < BY_N; by++) for (uint32_t i = 0; i < n; i++) if (!has_none(t[i], by)) has |= 1u << by;
    if (brw_has(g, t, n) != has) bad++;
    free(w);
    return !bad;
}

static void times(uint32_t n)
{
    lib_new(n, 0);
    long best[4] = { 1 << 30, 1 << 30, 1 << 30, 1 << 30 }, slow = 0, u; int which = 0; struct brw_only no = { 0, 0, 0, 0 }, o = { 0, 1, 0, 0 }; uint32_t m, cut;
    for (int k = 0; k < 5; k++) {
        u = now_us(); brw_ranks(g); u = now_us() - u; if (u < best[0]) best[0] = u;
        long worst = 0;
        for (int s = 1; s < BRW_STEPS; s++) { u = now_us(); free(brw_pick(g, g->by_title, n, brw_step[s], &no, &m, &cut)); u = now_us() - u; if (u > worst) worst = u, which = s; }
        if (worst < best[1]) best[1] = worst;
        u = now_us(); (void)brw_has(g, g->by_title, n); u = now_us() - u; if (u < best[2]) best[2] = u;
        brw_only_like(g, g->by_title[n - 1], BY_BPM, &o); o.all = 1;
        u = now_us(); free(brw_pick(g, g->by_title, 40, brw_step[3], &o, &m, &cut)); u = now_us() - u; if (u < best[3]) best[3] = u;
    }
    (void)slow;
    printf("TIME %u songs: numbers for the reader %ld us; the slowest order (%d) %ld us, what there is to sort by %ld us, a filter over the whole stick %ld us\n", n, best[0], which, best[1], best[2], best[3]);
    lib_end();
}

int main(void)
{
    if (getenv("TIMES")) { times(7400); times(20000); return 0; }
    int bad = 0, lists = 0;
    for (int k = 0; k < 60; k++) {
        t_x = 1000 + (uint32_t)k;
        lib_new(1 + rnd(k < 40 ? 60 : 400), k % 10 == 9);
        uint32_t n = rnd(g->n + 1), *t = malloc((n + 1) * 4);
        for (uint32_t i = 0; i < n; i++) t[i] = rnd(g->n);       /* a playlist: a song may be there twice */
        bad += !all_right(t, n, 1); bad += !all_right(g->by_title, g->n, 1); lists += 2;
        free(t); lib_end();
    }
    CHECK(!bad, "S1 %d lists, %d orders, with and without each filter, here and on the whole stick: as the plain sort has them", lists, BRW_STEPS);
    for (uint32_t n = 7400; n; n = n == 7400 ? 20000 : 0) {
        lib_new(n, 0);
        uint32_t t[300]; for (int i = 0; i < 300; i++) t[i] = rnd(n);
        int ok = 1; struct brw_only no = { 0, 0, 0, 0 };
        for (int s = 0; s < BRW_STEPS; s++) {    /* each neighbour: enough, and quick */
            uint32_t m, cut; struct brw_pick *r = brw_pick(g, g->by_title, n, brw_step[s], &no, &m, &cut);
            uint8_t *seen = calloc(n, 1); ok = ok && r && m == n;
            for (uint32_t i = 0; ok && i < n; i++) {
                if (seen[r[i].at]++ || g->by_title[r[i].at] != r[i].ti) ok = 0;
                if (i) { int c = before(r[i - 1].ti, r[i].ti, brw_step[s].by, brw_step[s].down); if (c > 0 || (!c && r[i - 1].at > r[i].at)) ok = 0; }
            }
            free(r); free(seen);
        }
        CHECK(ok, "S2 %u songs: every order, every song once", n);
        CHECK(all_right(t, 300, 1), "S2 %u songs, a playlist of 300: every filter", n);
        lib_end();
    }
    /* what a list goes without */
    lib_new(50, 1);
    CHECK(brw_has(g, g->by_title, 50) == (1u << BY_LIST | 1u << BY_TITLE), "S3 a library with nothing but titles: only TITLE to go by");
    struct brw_only o = { 0, 0, 0, 0 }; int any = 0;
    for (int by = 0; by < BY_N; by++) any |= brw_only_like(g, 3, by, &o);
    CHECK(!any && !o.by, "S3 and nothing to filter by");
    uint32_t *keep = g->rank; g->rank = NULL;
    CHECK(brw_has(g, g->by_title, 50) == 1u << BY_LIST, "S4 no memory for the numbers: the orders by letters are left out");
    g->rank = keep; lib_end();
    /* days */
    char d[12]; int days = 1;
    static const char *const NOT[] = { "", "2026", "2026-13-01", "2026-00-10", "2026-01-00", "2026-01-32", "20x6-01-01", "2026/01/01", "1979-12-31", "2100-01-01", "0000-00-00" };
    for (unsigned i = 0; i < sizeof NOT / sizeof *NOT; i++) if (brw_day(NOT[i], strlen(NOT[i]))) days = 0;
    brw_day_text(brw_day("2026-12-31", 10), d); if (strcmp(d, "2026-12-31")) days = 0;
    brw_day_text(brw_day("2099-01-02", 10), d); if (strcmp(d, "2099-01-02") || brw_day("2026-12-31", 10) <= brw_day("2026-12-30", 10) || brw_day("2027-01-01", 10) <= brw_day("2026-12-31", 10)) days = 0;
    CHECK(days, "S5 days sort, come back as they were, and nonsense is no day");
    lib_new(400, 0); by_hand(); lib_end();
    printf("RESULT %s (%d checks, %d failed)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
