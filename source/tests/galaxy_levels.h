/* galaxy_levels.h -- ExtendRR: part of host_galaxy_test.c: what GALAXY copies out of the library (src/mods/galaxy/galaxy_lib.c) at each level:
 * both sticks, one, a folder, a folder in it, a playlist, some playlists, a list that was written down. Against a slow count that asks for every
 * song on its own. And the line that says what is shown.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <pthread.h>
#include "../src/mods/galaxy/galaxy_lib.c"

struct lib *g_lib[MAX_LIBS]; pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; volatile unsigned g_lib_gen = 1;
const struct lib *brw_lib_of(int kind) { return g_lib[kind - 2]; }
int brw_lib_find(const struct lib *l, uint32_t id) { for (uint32_t i = 0; i < l->n; i++) if (l->t[i].id == id) return (int)i; return -1; }

static uint32_t words(struct lib *l, const char *t) { const uint32_t at = (uint32_t)l->used; const size_t n = strlen(t) + 1; memcpy(l->pool + at, t, n); l->used += n; return at; }
/* songs 1 .. n (both sticks have the same numbers); from song `same` on they are also those of any other stick made like this. room for np lists of `per` songs */
static struct lib *stick_of(int kind, uint32_t n, uint32_t same, uint32_t np, uint32_t per)
{
    struct lib *l = calloc(1, sizeof *l); char t[80]; static const char *const G[] = { "House", "Techno", "Drum & Bass", "Trance" };
    l->kind = kind; l->n = n; l->cap = n * 90 + np * 40 + 100; l->pool = calloc(l->cap, 1); l->used = 1; l->t = calloc(n + 1, sizeof *l->t); l->pl = calloc(np + 1, sizeof *l->pl); l->pl_trk = calloc((size_t)np * per + 1, 4);
    l->hist = calloc(3, sizeof *l->hist); l->hist_trk = calloc(200, 4);
    for (uint32_t i = 0; i < n; i++) {
        struct trk *q = &l->t[i]; q->id = i + 1; q->path = words(l, ""); q->bpm_x100 = 12000 + i % 40 * 50; q->secs = (uint16_t)(200 + i % 90); q->keyn = (uint8_t)(1 + i % 24);
        if (i >= same) snprintf(t, sizeof t, "Shared %u", i - same); else snprintf(t, sizeof t, "Stick %d song %u", kind - 1, i);
        q->title = words(l, t); q->artist = words(l, "Somebody"); q->genre = words(l, G[i % 4]);
    }
    return l;
}
static uint32_t g_ent;
static void list_of(struct lib *l, uint32_t id, uint32_t parent, const char *name, int folder, uint32_t from, uint32_t n, uint32_t step)     /* songs from, from + step .. */
{
    struct pls *p = &l->pl[l->np++]; *p = (struct pls){ .id = id, .parent = parent, .order = l->np, .name = words(l, name), .first = g_ent, .cnt = folder ? 0 : n, .folder = (uint8_t)folder };
    for (uint32_t i = 0; !folder && i < n; i++) l->pl_trk[g_ent++] = (from + i * step) % l->n;
}
static void lose(struct lib *l) { if (l) { free(l->pool); free(l->t); free(l->pl); free(l->pl_trk); free(l->hist); free(l->hist_trk); free(l); } }
/* folder 1 "Techno" (2 "Warm Up", 3 "Peak", folder 4 "Late" (5 "Low", 6 "Closing")); 7 "Everything" in no folder; folder 8, empty; 9 in it, without songs */
static struct lib *tree_of(int kind, uint32_t n, uint32_t same)
{
    struct lib *l = stick_of(kind, n, same, 9, n + 3); g_ent = 0; const uint32_t k = n / 6 + 1;
    list_of(l, 1, 0, "Techno", 1, 0, 0, 0); list_of(l, 7, 0, "Everything", 0, 0, n * 9 / 10 + 1, 1); list_of(l, 8, 0, "Nothing", 1, 0, 0, 0); list_of(l, 2, 1, "Warm Up", 0, 0, k, 1); list_of(l, 3, 1, "Peak", 0, k / 2, k, 1); list_of(l, 4, 1, "Late", 1, 0, 0, 0);
    list_of(l, 5, 4, "Low", 0, k, k / 2 + 1, 2); list_of(l, 6, 4, "Closing", 0, 0, 2, 3); list_of(l, 9, 8, "Empty", 0, 0, 0, 0);
    l->nh = 1; l->hist[0] = (struct grp){ 1, 0, 0, n < 60 ? n : 60 }; for (uint32_t i = 0; i < l->hist[0].cnt; i++) l->hist_trk[i] = i;
    return l;
}
static int below_slow(const struct lib *l, uint32_t id, uint32_t up)
{
    for (int hop = 0; hop < 20; hop++) { const struct pls *p = NULL; for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].id == id) p = &l->pl[i]; if (!p) return 0; if (p->parent == up) return 1; id = p->parent; }
    return 0;
}
static int list_has(const struct lib *l, const struct pls *p, uint32_t ti) { for (uint32_t k = 0; k < p->cnt; k++) if (l->pl_trk[p->first + k] == ti) return 1; return 0; }
static int in_slow(const struct lib *l, const struct gal_scope *s, uint32_t ti)      /* the song is part of what is shown */
{
    if (s->src && s->src != l->kind) return 0;
    if (s->what == GS_SONGS) { for (uint32_t i = 0; i < s->set->n; i++) if (s->set->of[i].src == l->kind && s->set->of[i].id == l->t[ti].id) return 1; return 0; }
    if (s->what == GS_STICK && !s->set) return 1;
    for (uint32_t i = 0; i < l->np; i++) {
        const struct pls *p = &l->pl[i]; int is = 0; if (p->folder || !list_has(l, p, ti)) continue;
        if (s->what == GS_LIST) is = p->id == s->id;
        else if (!s->set) is = below_slow(l, p->id, s->what == GS_FOLDER ? s->id : 0);
        else for (uint32_t k = 0; k < s->set->n; k++) is |= p->id == s->set->of[k].id || below_slow(l, p->id, s->set->of[k].id);
        if (is) return 1;
    }
    return 0;
}
static struct gal_set *set_of(const struct gal_who *w, uint32_t n) { static unsigned nr; struct gal_set *s = malloc(sizeof *s + n * sizeof *w); s->refs = 1; s->nr = ++nr; s->n = n; if (n) memcpy(s->of, w, n * sizeof *w); return s; }

/* one level: every song that belongs there is there once, with its stick, and no other; each stands with the smallest list it is in; and it is a map */
static uint32_t level(const char *what, struct gal_scope s, uint32_t want)       /* want: so many, 0xffffffff = whatever the slow count says */
{
    gal g; unsigned gen; uint32_t right = 0, twins = 0, wrong = 0, twice = 0, kid = 0, bad = 0; const int r = gal_copy(&g, &s, &gen);
    for (int k = 0; k < 2; k++) if (g_lib[k]) for (uint32_t ti = 0; ti < g_lib[k]->n; ti++) {
        const struct lib *l = g_lib[k]; const int at = r == GW_READY ? gal_find(&g, l->kind, l->t[ti].id) : -1, in = in_slow(l, &s, ti); right += (uint32_t)in; wrong += in != (at >= 0);
        if (at < 0) continue;
        wrong += strcmp(gal_text(&g, g.song[at].title), l->pool + l->t[ti].title) != 0; twins += g.song[at].src != l->kind;
        if (s.src && s.what <= GS_FOLDER) {      /* the smallest one below that has it, by hand: a folder counts each song once */
            const uint32_t up = s.what == GS_FOLDER ? s.id : 0; uint32_t best = 0xffffffffu, mine = 0xffffffffu;
            for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].parent == up && (!s.set || ({ int t = 0; for (uint32_t q = 0; q < s.set->n; q++) t |= s.set->of[q].id == l->pl[i].id; t; }))) {
                uint32_t n = 0; int has = 0;
                for (uint32_t t = 0; t < l->n; t++) { int is = 0; for (uint32_t j = 0; j < l->np && !is; j++) is = !l->pl[j].folder && (j == i || below_slow(l, l->pl[j].id, l->pl[i].id)) && list_has(l, &l->pl[j], t); n += (uint32_t)is; has |= is && t == ti; }
                if (has && n < best) best = n;
                if (has && g.song[at].kid && g.kid[g.song[at].kid - 1].id == l->pl[i].id) mine = n;
            }
            kid += best != mine; if (l->n > 100) ti += l->n / 40;            /* some of them: this is slow */
        }
    }
    if (r == GW_READY) for (uint32_t i = 0; i < g.n; i++) for (uint32_t j = 0; g.n < 1000 && j < i; j++) twice += g.song[i].id == g.song[j].id && g.song[i].src == g.song[j].src;
    if (r == GW_READY) for (int by = 0; by < GAL_BYS; by++) {
        gal_map(&g, by, GAL_STARS); play(&g, g.n / 2); bad += !gal_levels(&g) || g.isles < 1;
        for (uint32_t i = 0; i < g.n; i++) bad += g.song[i].x < 0 || g.song[i].x > GAL_W || g.song[i].y < 0 || g.song[i].y > GAL_H || g.song[i].isle >= g.isles;
    }
    const uint32_t n = g.n;
    CHECK(r == (right ? GW_READY : GW_EMPTY) && !wrong && !twice && !kid && !bad && (want == 0xffffffffu || n == want), "D1 %s: %u songs, each once (%u wrong, %u twice), %u with its number on both sticks, each with its smallest list (%u not), and it is a map (%u)", what, n, wrong, twice, twins, kid, bad);
    gal_free(&g);
    return n;
}
static volatile int g_going;
static void *pulled(void *arg)                   /* the stick is pulled and put in again, all the time */
{
    (void)arg;
    for (int k = 0; g_going; k++) {
        struct lib *l = k & 1 ? tree_of(3, 1500, 1400) : NULL; usleep(300 + k * 37 % 900);
        pthread_mutex_lock(&g_lib_mx); lose(g_lib[1]); g_lib[1] = l; g_lib_gen++; pthread_mutex_unlock(&g_lib_mx);
    }
    return NULL;
}
static void levels(void)
{
    static const uint32_t N[] = { 1, 3, 12, 600 }; char t[80]; const uint32_t any = 0xffffffffu;
    for (unsigned i = 0; i < sizeof N / sizeof *N; i++) {
        const uint32_t n = N[i]; g_lib[0] = tree_of(2, n, n); g_lib[1] = tree_of(3, n, n); g_lib_gen++;
#define AT(...) (snprintf(t, sizeof t, __VA_ARGS__), t)
        level(AT("both sticks of %u, the same numbers", n), (struct gal_scope){ .what = GS_STICK }, 2 * n);
        level(AT("USB1 of %u", n), (struct gal_scope){ .what = GS_STICK, .src = 2 }, n);
        level(AT("USB2 of %u", n), (struct gal_scope){ .what = GS_STICK, .src = 3 }, n);
        level("all playlists", (struct gal_scope){ .what = GS_FOLDER, .src = 2 }, any);
        const uint32_t f = level("a folder", (struct gal_scope){ .what = GS_FOLDER, .src = 2, .id = 1 }, any);
        level("a folder in it", (struct gal_scope){ .what = GS_FOLDER, .src = 2, .id = 4 }, any);
        level("a playlist", (struct gal_scope){ .what = GS_LIST, .src = 2, .id = 2 }, any);
        level("a playlist of USB2", (struct gal_scope){ .what = GS_LIST, .src = 3, .id = 3 }, any);
        level("an empty folder", (struct gal_scope){ .what = GS_FOLDER, .src = 2, .id = 8 }, 0);
        level("an empty playlist", (struct gal_scope){ .what = GS_LIST, .src = 2, .id = 9 }, 0);
        level("a playlist that is gone", (struct gal_scope){ .what = GS_LIST, .src = 2, .id = 77 }, 0);
        struct gal_set *a = set_of((struct gal_who[]){ { 2, 2 }, { 2, 4 } }, 2), *b = set_of((struct gal_who[]){ { 2, 7 } }, 1), *c = set_of((struct gal_who[]){ { 2, 1 }, { 3, 1 }, { 3, 2 }, { 2, 1 }, { 3, 99999 } }, 5), *d = set_of(NULL, 0);
        const uint32_t some = level("two of a folder's", (struct gal_scope){ .what = GS_FOLDER, .src = 2, .id = 1, .set = a, .nr = a->nr }, any);
        level("one of a stick's", (struct gal_scope){ .what = GS_STICK, .src = 2, .set = b, .nr = b->nr }, any);
        level("a list of both sticks' songs, one of them twice, one gone", (struct gal_scope){ .what = GS_SONGS, .set = c, .nr = c->nr }, n > 1 ? 3 : 2);
        level("a list without songs", (struct gal_scope){ .what = GS_SONGS, .set = d, .nr = d->nr }, 0);
        CHECK(some <= f, "D2 .. some of the lists are no more than all of them (%u of %u)", some, f);
        free(a); free(b); free(c); free(d); lose(g_lib[0]); lose(g_lib[1]); g_lib[0] = g_lib[1] = NULL;
    }
    gal g; unsigned gen; struct gal_scope both = { .what = GS_STICK }, one = { .what = GS_STICK, .src = 3 };
    CHECK(gal_copy(&g, &both, &gen) == GW_NONE, "D3 no stick: it says so"); gal_free(&g);
    g_lib[0] = tree_of(2, 300, 200); g_lib[1] = tree_of(3, 260, 200); g_lib_gen++;          /* 60 songs are on both */
    level("both sticks, 60 songs on both", both, 500);
    int r = gal_copy(&g, &both, &gen); int same = 0, kids[4] = { 0 }, sharing = 0, i2 = r == GW_READY ? gal_find(&g, 3, 203) : -1;
    for (uint32_t i = 0; r == GW_READY && i < g.n; i++) { same += g.twin[i] != 0; kids[g.song[i].kid & 3]++; }
    for (uint32_t l = 0; r == GW_READY && l < g.lib.lists; l++) for (uint32_t e = 0; e < g.lib.list[l].n; e++) sharing += (int)g.lib.entry[g.lib.list[l].first + e] == i2;
    CHECK(r == GW_READY && same == 60 && kids[1] == 240 && kids[2] == 200 && kids[3] == 60 && !kids[0], "D4 a song on both sticks is one star, in a group of its own (%d, %d, %d)", kids[1], kids[2], kids[3]);
    CHECK(i2 >= 0 && i2 == gal_find(&g, 2, 203) && g.song[i2].src == 2 && gal_find(&g, 2, 7) != gal_find(&g, 3, 7) && sharing >= 2, "D5 .. found by either number, in the playlists of both (%d); number 7 is another song on each", sharing);
    gal_free(&g);
    r = gal_copy(&g, &(struct gal_scope){ .what = GS_LIST, .src = 2, .id = 5 }, &gen); uint32_t steps = 0; for (uint32_t i = 0; i + 1 < g.hists; i++) steps += g.hist[i] != GAL_END && g.hist[i + 1] != GAL_END;
    CHECK(r == GW_READY && g.hists && !steps, "D6 HISTORY: two songs with one between them that is not shown were not played one after the other (%u)", steps); gal_free(&g);
    lose(g_lib[1]); g_lib[1] = NULL; g_lib_gen++;
    CHECK(gal_copy(&g, &both, &gen) == GW_READY && g.n == 300 && !g.twin && gal_find(&g, 3, 7) < 0, "D7 USB2 is out: the stars of USB1 stay, all 300"); gal_free(&g);
    CHECK(gal_copy(&g, &one, &gen) == GW_NONE, "D8 .. and a map of USB2 alone says that it is not there"); gal_free(&g);
    g_lib[0]->pl[0].parent = 4;                  /* folder 1 in folder 4, which is in folder 1 */
    CHECK(gal_copy(&g, &(struct gal_scope){ .what = GS_FOLDER, .src = 2, .id = 1 }, &gen) == GW_READY && g.n == level("a folder that is in itself", (struct gal_scope){ .what = GS_LIST, .src = 2, .id = 2 }, any) + ({ uint32_t more = 0; for (uint32_t i = 0; i < g_lib[0]->n; i++) more += !list_has(g_lib[0], &g_lib[0]->pl[3], i) && (list_has(g_lib[0], &g_lib[0]->pl[4], i) || list_has(g_lib[0], &g_lib[0]->pl[6], i) || list_has(g_lib[0], &g_lib[0]->pl[7], i)); more; }), "D9 .. has an end, and its songs"); gal_free(&g);
    g_lib_gen++; pthread_t th; g_going = 1; pthread_create(&th, NULL, pulled, NULL); int made = 0, again = 0, other = 0;
    for (int k = 0; k < 150; k++) { r = gal_copy(&g, k & 1 ? &one : &both, &gen); made += r == GW_READY; again += r == GW_WAIT; other += r == GW_NONE || r == GW_EMPTY; if (r == GW_READY) { gal_map(&g, GAL_FOLDERS, GAL_STARS); play(&g, 1); } gal_free(&g); }
    g_going = 0; pthread_join(th, NULL);
    CHECK(made + again + other == 150 && again, "D10 a stick that goes and comes while its songs are copied, 150 times: %d maps, %d begun again, %d without a stick", made, again, other);
    lose(g_lib[0]); lose(g_lib[1]); g_lib[0] = tree_of(2, 5000, 4000); g_lib[1] = tree_of(3, 5000, 4000); g_lib_gen++;
    double a = ms(); r = gal_copy(&g, &one, &gen); a = ms() - a; const uint32_t n1 = g.n; const size_t k1 = gal_size(&g); gal_free(&g);
    double b = ms(); r |= gal_copy(&g, &both, &gen); b = ms() - b; const uint32_t n2 = g.n; const size_t k2 = gal_size(&g); double m = ms(); gal_map(&g, GAL_FOLDERS, GAL_STARS); play(&g, 9); gal_levels(&g); m = ms() - m; gal_free(&g);
    CHECK(r == GW_READY && n1 == 5000 && n2 == 9000, "D11 5,000 songs copied in %.1f ms, %u KB; two sticks of them, 1,000 the same: %u songs in %.1f ms, %u KB, laid out in %.1f ms", a, (unsigned)(k1 >> 10), n2, b, (unsigned)(k2 >> 10), m);
    lose(g_lib[0]); lose(g_lib[1]); g_lib[0] = g_lib[1] = NULL;
}
static void the_line(void)
{
    static const char P[6][GAL_PART] = { "USB1", "Festivals", "Summer in the city", "The long night by the river", "Second floor", "Everything that worked at the last two parties" }; char t[160]; int wide = 0, cut = 0, ends = 0;
    gal_path(P, 1, 5000, &UI_R, 700, t, sizeof t); CHECK(!strcmp(t, "USB1, 5,000 songs"), "P1 \"%s\"", t);
    gal_path(P, 2, 1, &UI_R, 700, t, sizeof t); CHECK(!strcmp(t, "USB1 > Festivals, 1 song"), "P2 \"%s\"", t);
    for (int w = 200; w < 900; w += 7) for (int n = 1; n <= 6; n++) {
        gal_path(P, n, 38, &UI_R, w, t, sizeof t); const char *last = P[n - 1]; const size_t k = strlen(last);
        wide += ui_text_w(&UI_R, t) > w && w > 260; char end[24]; snprintf(end, sizeof end, "%s, 38 songs", last + k - 3); ends += !strstr(t, end); cut += strncmp(t, "USB1", 4) != 0;
    }
    CHECK(!wide && !cut && !ends, "P3 in any width: it fits (%d not), and it begins with the stick and ends with the end of the last name and the songs (%d, %d)", wide, cut, ends);
    gal_path(P, 6, 38, &UI_R, 420, t, sizeof t); printf("     \"%s\"\n", t);
}
