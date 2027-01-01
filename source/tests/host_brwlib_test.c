/* host_brwlib_test.c -- ExtendRR: host test of the library reader in src/mods/browse/browse.c (limits, and where
 * an analysis path may lead).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Whole export.pdb files are written here (same layout as tests/harness_pdb.c, any number of pages) and read by the
 * real reader (third_party/xz/pdb with our patches). See tests/host.h; uint32_t keeps its 32 bits in this one, as
 * nothing here keeps a pointer in it.
 */
#include "pdb/pdb.h"
#include "host.h"
#undef uint32_t
/* how often the library asks the reader for entries (one pass over the table each, or two for one playlist) */
static int t_asked;
static int t_each(pdb *d, int h, pdb_entry_fn f, void *u) { t_asked++; return pdb_each_entry(d, h, f, u); }
static int t_one(pdb *d, uint32_t id, int h, const pdb_entry **e, size_t *n) { t_asked += 2; return pdb_playlist_entries(d, id, h, e, n); }
#define pdb_each_entry t_each
#define pdb_playlist_entries t_one
static const char *t_mem;                        /* what /proc/meminfo says, NULL = this machine's */
static int t_open(const char *p, int f)
{
    if (strcmp(p, "/proc/meminfo") || !t_mem) return (open)(p, f);
    int e[2]; if (pipe(e)) return -1;
    if (write(e[1], t_mem, strlen(t_mem)) < 0) return -1;
    close(e[1]); return e[0];
}
#define open t_open
#include "../src/mods/browse/browse.c"
#undef open
#undef pdb_each_entry
#undef pdb_playlist_entries

int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
void xrr_thread_background(const char *w) { (void)w; }
int xrr_keys_index(const char *in) { (void)in; return -1; }
void brw_mix_watch(void) {}
void brw_mix_work(long now) { (void)now; }
void brw_up_watch(void) {}
void brw_tag_deck(void) {}
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
int stm_index_ids(const char *m, uint32_t **ids, uint32_t *n) { (void)m; *ids = NULL; *n = 0; return 0; }
void probe_decks_tick(void) {}
void probe_ui_tick(void) {}
void probe_shot_tick(void) {}
static int t_loads, t_waits;                     /* so many more looks at deck 2 find it loading */
static int t_ticks, t_comes;             /* t_comes: at that look a deck begins to load, for two more */
void rrp_load_tick(void) { if (++t_ticks == t_comes) t_loads = 2; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *kind = 2; *id = 1; *st = 18; if (d && t_loads > 0) { t_loads--; t_waits++; *st = 7; } return 0; }
const char *rrp_media_root(void) { return "/media"; }
void rrp_media_set_root(const char *r) { (void)r; }
void rrp_media_set_settle(long ms) { (void)ms; }
void rrp_media_scan(const rrp_media_client *c) { (void)c; }
int rrp_media_kind(const char *d) { (void)d; return 2; }
int rrp_fst_same(const struct rrp_fst *a, const struct rrp_fst *b) { return a->size == b->size && a->mtime == b->mtime && a->ino == b->ino; }
int rrp_file_stat(const char *p, struct rrp_fst *o)
{
    struct stat s; if (stat(p, &s)) return -1;
    o->dev = s.st_dev; o->ino = s.st_ino; o->size = s.st_size; o->mtime = (uint32_t)s.st_mtime; return 0;
}

/* AddressSanitizer keeps freed stack frames for a while; with it a title sort takes minutes here instead of a second */
const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }

/* ------------------------------- the writer ------------------------------- */
#define PG 4096u
static uint8_t *w_img; static uint32_t w_pages, w_room;
static struct { int kind; uint32_t first, last; } w_t[10]; static int w_nt;
static void p16(uint8_t *b, size_t o, unsigned v) { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *b, size_t o, uint32_t v) { p16(b, o, v & 0xffff); p16(b, o + 2, v >> 16); }
static unsigned g16(const uint8_t *b, size_t o) { return b[o] | (unsigned)b[o + 1] << 8; }
static uint8_t *w_page(int kind)
{
    if (w_pages == w_room) { w_room = w_room ? w_room * 2 : 64; w_img = realloc(w_img, (size_t)w_room * PG); }
    uint8_t *b = w_img + (size_t)w_pages * PG;
    memset(b, 0, PG); p32(b, 4, w_pages); p32(b, 8, (uint32_t)kind); b[27] = 0x24;
    w_pages++; return b;
}
static void w_start(void) { w_pages = 0; w_nt = 0; w_page(0); }
static void w_table(int kind) { w_t[w_nt].kind = kind; w_t[w_nt].first = w_t[w_nt].last = w_pages; w_page(kind); w_nt++; }
static void w_row(const uint8_t *r, unsigned len)       /* into the table begun last */
{
    uint8_t *b = w_img + (size_t)w_t[w_nt - 1].last * PG;
    unsigned n = g16(b, 24) & 0x1fff, used = g16(b, 30);
    if (40 + used + len + (n / 16 + 1) * 36 > PG) {
        uint32_t at = w_pages; b = w_page(w_t[w_nt - 1].kind);
        p32(w_img + (size_t)w_t[w_nt - 1].last * PG, 12, at); w_t[w_nt - 1].last = at; n = used = 0;
    }
    unsigned end = PG - n / 16 * 36;
    p16(b, end - 4, g16(b, end - 4) | 1u << (n % 16)); p16(b, end - 6 - n % 16 * 2, used);
    memcpy(b + 40 + used, r, len); p16(b, 24, n + 1); p16(b, 30, used + len);
}
static unsigned w_str(uint8_t *o, const char *s)        /* ASCII, short or long form */
{
    unsigned n = (unsigned)strlen(s);
    if (n < 120) { o[0] = (uint8_t)((n + 1) * 2 + 1); memcpy(o + 1, s, n); return n + 1; }
    o[0] = 0x40; p16(o, 1, n + 4); o[3] = 0; memcpy(o + 4, s, n); return n + 4;
}
static unsigned w_wide(uint8_t *o, unsigned c, unsigned n) { o[0] = 0x90; p16(o, 1, n * 2 + 4); o[3] = 0; for (unsigned i = 0; i < n; i++) p16(o, 4 + i * 2, c); return n * 2 + 4; }
static const char *t_comment = ""; static uint32_t t_art;             /* of the tracks written next: string 16 (NULL = 400 characters of 2 bytes each), and the id of a cover */
static void w_track(uint32_t id, uint32_t ref, const char *title, const char *path, const char *anlz)   /* title NULL = 1,200 characters of 3 bytes each */
{
    static uint8_t r[8192]; memset(r, 0, 0x88);
    p16(r, 0, 0x24); p32(r, 0x1c, t_art); p32(r, 0x20, ref); p32(r, 0x38, 12800); p32(r, 0x3c, ref); p32(r, 0x40, ref); p32(r, 0x44, ref); p32(r, 0x48, id); p16(r, 0x54, 240);
    unsigned n = 0x88;
    for (int i = 0; i < 21; i++) {
        p16(r, 0x5e + (size_t)i * 2, n);
        n += (i == 17 && !title) || (i == 16 && !t_comment) ? w_wide(r + n, i == 17 ? 0x6771 : 0xe9, i == 17 ? 1200 : 400) : w_str(r + n, i == 17 ? title : i == 20 ? path : i == 10 ? "2026-11-08" : i == 14 ? anlz : i == 16 ? t_comment : "");
    }
    w_row(r, n);
}
static void w_tracks(uint32_t n, uint32_t refs, int extra)     /* ordinary tracks; extra = that many more characters in the path */
{
    char title[80], path[1200], an[80], pad[1024]; memset(pad, 'x', sizeof pad); pad[extra] = 0;
    w_table(0);
    for (uint32_t i = 1; i <= n; i++) {
        snprintf(title, sizeof title, "Track Title %06u (Extended Club Mix)", i);
        snprintf(path, sizeof path, "/Contents/Some Artist %04u/Some Album/%s%06u Track Title %06u (Extended Club Mix).mp3", i % 5000, pad, i, i);
        snprintf(an, sizeof an, "/PIONEER/USBANLZ/P%03X/%08X/ANLZ0000.DAT", i % 4096, i);
        w_track(i, refs ? i % refs + 1 : 0, title, path, an);
    }
}
static void w_names(uint32_t n, unsigned len)           /* artists, albums, genres and keys 1..n; len = that many characters each (0 = ordinary) */
{
    static uint8_t r[8192]; char s[2048], pad[2048]; memset(pad, 'n', sizeof pad); pad[len] = 0;
    static const int kind[4] = { 2, 3, 1, 5 }; static const unsigned head[4] = { 10, 22, 4, 8 };
    for (int k = 0; k < 4; k++) {
        w_table(kind[k]);
        for (uint32_t i = 1; i <= n; i++) {
            memset(r, 0, 24); p32(r, k == 0 ? 4 : k == 1 ? 12 : 0, i);
            if (k == 0) r[9] = 10;
            if (k == 1) r[21] = 22;
            snprintf(s, sizeof s, "%s %05u%s", k == 0 ? "Some Artist" : k == 1 ? "Some Album" : k == 2 ? "Genre" : "Key", i, pad);
            w_row(r, head[k] + w_str(r + head[k], s));
        }
    }
}
static void w_list(uint32_t id, const char *name) { uint8_t r[200]; memset(r, 0, 20); p32(r, 8, id); p32(r, 12, id); w_row(r, 20 + w_str(r + 20, name)); }
static void w_entries(uint32_t list, uint32_t n) { uint8_t r[12]; w_table(8); for (uint32_t i = 0; i < n; i++) { p32(r, 0, i); p32(r, 4, i % 10 + 1); p32(r, 8, list); w_row(r, 12); } }
static char t_root[300], t_pdb[400];
static int t_load(void)                                 /* write the file and offer it as the stick scan does; 1 = taken */
{
    p32(w_img, 4, PG); p32(w_img, 8, (uint32_t)w_nt); p32(w_img, 12, w_pages);
    for (int i = 0; i < w_nt; i++) { p32(w_img, 28 + (size_t)i * 16, (uint32_t)w_t[i].kind); p32(w_img, 36 + (size_t)i * 16, w_t[i].first); p32(w_img, 40 + (size_t)i * 16, w_t[i].last); }
    FILE *f = fopen(t_pdb, "wb"); fwrite(w_img, PG, w_pages, f); fclose(f);
    struct rrp_fst st; int changed = 0;
    if (rrp_file_stat(t_pdb, &st)) return -1;
    h_nlog = 0;
    int rc = MEDIA.load(t_root, t_pdb, &st, &changed);
    const struct lib *l = g_lib[0];
    printf("     %u pages of file; %s; now %u tracks, %zu KB of texts\n", w_pages, rc ? "taken" : "refused", l ? l->n : 0, l ? l->used / 1024 : 0);
    return rc;
}

/* ---------------------------------- limits ---------------------------------- */
static void limits(void)
{
    w_start(); w_tracks(20000, 3000, 0); w_names(3000, 0); CHECK(t_load() == 1 && g_lib[0]->n == 20000, "S06 a library of 20,000 tracks is read");
    w_start(); w_tracks(50000, 8000, 350); w_names(8000, 0); CHECK(t_load() == 1 && g_lib[0]->n == 50000, "S06 50,000 tracks with paths 350 characters longer than usual: read");
    w_start(); w_tracks(50000, 8000, 0); w_names(8000, 0);
    w_table(7); for (uint32_t i = 1; i <= 40; i++) w_list(i, "Set list"); w_entries(7, 20000);
    CHECK(t_load() == 1 && g_lib[0]->n == 50000 && g_lib[0]->np == 40 && g_lib[0]->pl[6].cnt == 20000, "S06 a library of 50,000 tracks and 40 playlists is read");
    int t = brw_lib_find(g_lib[0], 49999); const struct lib *l = g_lib[0];
    CHECK(t >= 0 && !strcmp(l->pool + l->t[t].title, "Track Title 049999 (Extended Club Mix)") && !strcmp(l->pool + l->t[t].artist, "Some Artist 02000"), "S06 and its last tracks have their own texts");
    CHECK(l->used < 16u << 20, "S06 its texts take less than half of the 32 MB");
    int right = 1; uint32_t of = 0; for (uint32_t i = 1; i < l->n; i++) right &= strcmp(l->pool + l->t[l->by_title[i - 1]].title, l->pool + l->t[l->by_title[i]].title) < 0;
    for (uint32_t i = 0; i < l->na; i++) of += l->art[i].cnt;
    printf("     %u artists with %u songs, first title %s\n", l->na, of, l->pool + l->t[l->by_title[0]].title);
    CHECK(right && l->na == 8000 && of == 50000 && !log_has("not sorted") && !log_has("no artists"), "S06 all of its artists are there, and its titles are in order");
    CHECK(arena_for(12000 * 370) == ARENA && arena_for(64 << 20) == ARENA_MOST, "S06 a usual library, up to 6 MB of file, is read in as little memory as before; there is a limit for a large one");
    unsigned gen = g_lib_gen;
#define KEPT() (g_lib[0] == l && g_lib_gen == gen && l->n == 50000 && brw_lib_find(l, 49999) == t)
    w_start(); w_tracks(100001, 0, 0); CHECK(t_load() == 0 && log_has("refused: more than 100000 tracks"), "S06 100,001 tracks: refused, with the reason in the log");
    CHECK(KEPT(), "S06 and the library read before is still there");
    w_start(); w_tracks(60000, 1, 0); w_names(1, 1000);
    CHECK(t_load() == 0 && log_has("refused: more than 32 MB"), "S06 60,000 tracks that share four names of 1,000 characters (240 MB of text): refused");
    CHECK(KEPT(), "S06 and the library read before is still there");
    w_start(); w_tracks(10, 0, 0); w_table(7); for (uint32_t i = 1; i <= 10001; i++) w_list(i, "L");
    CHECK(t_load() == 0 && log_has("refused: more than 10000 playlists") && KEPT(), "S06 10,001 playlists: refused, the library read before is still there");
    w_start(); w_tracks(10, 0, 0); w_table(7); for (uint32_t i = 1; i <= 2100; i++) w_list(1, "L"); w_entries(1, 1000);
    CHECK(t_load() == 0 && log_has("refused: more than 2000000 playlist entries") && KEPT(), "S06 one playlist of 1,000 tracks listed 2,100 times: refused, the library read before is still there");

    char lng[1200]; memset(lng, 'p', sizeof lng); memcpy(lng, "/Contents/", 10); lng[1100] = 0;
    w_start(); w_table(0); w_track(1, 0, NULL, lng, ""); w_track(2, 0, "Fine", "/Contents/fine.mp3", lng);
    CHECK(t_load() == 1 && g_lib[0]->n == 2, "S06 a library with over-long texts is read");
    l = g_lib[0];
    const char *a = l->pool + l->t[0].title; size_t n = strlen(a); int whole = n % 3 == 0;
    for (size_t i = 0; i < n; i += 3) if (memcmp(a + i, "\xe6\x9d\xb1", 3)) whole = 0;
    CHECK(n == 1023 && whole, "S06 a title of 3,600 bytes is cut at 1,023, between two characters");
    CHECK(!l->pool[l->t[0].path] && !l->pool[l->t[1].anlz], "S06 a path of 1,100 bytes is left empty, not cut");
    CHECK(!strcmp(l->pool + l->t[1].path, "/Contents/fine.mp3") && !strcmp(l->pool + l->t[1].title, "Fine"), "S06 the ordinary texts next to them are as they were");

    static struct lib x; uint32_t at, cap = 0; void *p = NULL;
    CHECK(pool_add(&x, "ab", 2, &at) == 0 && pool_add(&x, "cd", 2, &at) == 0 && at == 3 && !strcmp(x.pool + 3, "cd"), "S06 texts are kept one after the other");
    CHECK(pool_add(&x, "ab", SIZE_MAX, &at) == -1 && x.used == 6, "S06 a length that would wrap the sum is refused");
    CHECK(grow(&p, &cap, 0xc0000000u, 4) == -1 && !p && !cap, "S06 a count that would wrap the doubling is refused, and ends");
    free(x.pool);
}

/* ------------------------------ playlist entries ------------------------------ */
static uint32_t t_seed = 7;
static uint32_t rnd(uint32_t n) { t_seed ^= t_seed << 13; t_seed ^= t_seed >> 17; t_seed ^= t_seed << 5; return t_seed % n; }
static void w_node(uint32_t id, uint32_t parent, uint32_t order, int folder)
{ uint8_t r[60]; memset(r, 0, 20); p32(r, 0, parent); p32(r, 8, order); p32(r, 12, id); p32(r, 16, (uint32_t)folder); w_row(r, 20 + w_str(r + 20, "Node")); }
static void w_entry(uint32_t sort, uint32_t track, uint32_t list) { uint8_t r[12]; p32(r, 0, sort); p32(r, 4, track); p32(r, 8, list); w_row(r, 12); }
/* what the views must hold, asked the slow way: the reader's own list of each playlist, on its own */
static int slow_way(const struct lib *l, uint32_t *entries, uint32_t *missing)
{
    void *arena = malloc(ARENA); struct mem m = { w_img, (size_t)w_pages * PG }; pdb *db = NULL; int same = 1;
    *entries = *missing = 0;
    if (pdb_open(&db, mem_fn, &m, m.n, arena, ARENA)) same = 0;
    for (uint32_t i = 0; same && i < l->np; i++) {
        const struct pls *p = &l->pl[i]; const pdb_entry *e; size_t n = 0, k = 0, mk = pdb_mark(db);
        if (p->first != *entries) same = 0;
        if (!p->folder && pdb_playlist_entries(db, p->id, 0, &e, &n)) same = 0;
        for (size_t q = 0; same && q < n; q++) {
            int t = brw_lib_find(l, e[q].track_id);
            if (t < 0) { ++*missing; continue; }
            if (k >= p->cnt || l->pl_trk[p->first + k++] != (uint32_t)t) same = 0;
        }
        if (k != p->cnt) same = 0;
        *entries += (uint32_t)k; pdb_reset(db, mk);
    }
    free(arena); return same;
}
/* what a folder says, against a look at every list and song there is (tests/host_counts_test.c has the trees that are none) */
static int counts_ok(const struct lib *l)
{
    int same = 1; static uint8_t in[100000];
    for (uint32_t f = 0; same && f < l->np; f++) if (l->pl[f].folder && l->pl[f].counted) {
        uint32_t lists = 0, songs = 0; memset(in, 0, sizeof in);
        for (uint32_t i = 0; i < l->np; i++) if (!l->pl[i].folder) {
            uint32_t up = l->pl[i].parent, hop = 0, k = 0;
            while (up != l->pl[f].id && hop++ < 40) { for (k = 0; k < l->np && !(l->pl[k].folder && l->pl[k].id == up); k++) { } if (k == l->np) break; up = l->pl[k].parent; }
            if (up != l->pl[f].id) continue;
            lists++; for (uint32_t q = 0; q < l->pl[i].cnt; q++) in[l->pl_trk[l->pl[i].first + q]] = 1;
        }
        for (uint32_t t = 0; t < l->n; t++) songs += in[t];
        if (lists != l->pl[f].lists || songs != l->pl[f].songs) same = 0;
    }
    return same;
}
static void entries(void)
{
    int same = 1, files = 0, counted = 1, folds = 1, nfold = 0; uint32_t ne, nm, all = 0, gone = 0;
    for (int f = 0; f < 60; f++) {
        uint32_t nt = 1 + rnd(200), nl = 1 + rnd(30), n = rnd(2500);
        w_start(); w_tracks(nt, 5, 0); w_names(5, 0); w_table(7);
        for (uint32_t i = 1; i <= nl; i++) w_node(rnd(10) ? i : 1 + rnd(nl), rnd(4), rnd(6), !rnd(6));       /* folders among them, and now and then an id twice */
        w_table(8);
        for (uint32_t i = 0; i < n; i++) w_entry(f % 3 ? i : rnd(9), 1 + rnd(nt + (f % 2 ? 0 : 9)), 1 + rnd(nl + (f % 4 ? 0 : 5)));   /* also missing tracks and lists */
        for (int k = f % 5 ? 0 : 6; k; k--) w_img[(1 + rnd(w_pages - 1)) * PG + rnd(PG)] = (uint8_t)rnd(256);   /* damage */
        if (t_load() != 1) continue;
        char want[80]; files++;
        if (!slow_way(g_lib[0], &ne, &nm)) same = 0;
        snprintf(want, sizeof want, "%u playlist entries (%u not in the track table)", ne, nm); if (!log_has(want)) counted = 0;
        all += ne; gone += nm;
        int twice = 0; for (uint32_t i = 0; i < g_lib[0]->np; i++) { nfold += g_lib[0]->pl[i].counted; for (uint32_t k = 0; k < i; k++) twice |= g_lib[0]->pl[i].id == g_lib[0]->pl[k].id; }
        if (!twice && !counts_ok(g_lib[0])) folds = 0;
    }
    printf("     %d libraries, %u entries, %u of tracks that are not there\n", files, all, gone);
    CHECK(files > 50 && all > 10000 && gone > 100 && same, "B7 every playlist holds what the reader lists for it on its own, in the same order");
    printf("     %d folders\n", nfold);
    CHECK(folds && nfold > 20, "B7 and what each folder says is right");
    CHECK(counted, "B7 and the entries without a track are counted the same");

    w_start(); w_tracks(7393, 4389, 0); w_names(4389, 0); w_table(7); for (uint32_t i = 1; i <= 226; i++) w_node(i, 0, i, 0);
    w_table(8); for (uint32_t i = 0; i < 13183; i++) w_entry(i, 1 + rnd(7393), 1 + i * 226 / 13183);
    CHECK(t_load() == 1 && slow_way(g_lib[0], &ne, &nm) && ne == 13183, "B7 a library like the one that took 104 s on the player: the same entries");
    int few = 0;
    for (uint32_t lists = 4; lists <= 400; lists += 396) {
        w_start(); w_tracks(10, 0, 0); w_table(7); for (uint32_t i = 1; i <= lists; i++) w_node(i, 0, i, 0);
        w_table(8); for (uint32_t i = 0; i < 9000; i++) w_entry(i, 1 + i % 10, 1 + i % lists);
        t_asked = 0; t_load(); if (lists == 4) few = t_asked;
    }
    printf("     passes over the entries: %d with 4 playlists, %d with 400\n", few, t_asked);
    CHECK(few > 0 && t_asked == few, "B7 the entries are not read again for every playlist");
}

/* ---------------------------- comments and covers ---------------------------- */
static void w_covers(uint32_t n, const char *fmt) { uint8_t r[400]; char s[300]; w_table(13); for (uint32_t i = 1; i <= n; i++) { p32(r, 0, i); snprintf(s, sizeof s, fmt, i); w_row(r, 4 + w_str(r + 4, s)); } }
static const char *says(uint32_t id) { const struct lib *l = g_lib[0]; int t = brw_lib_find(l, id); return t < 0 ? "?" : brw_comment(l, &l->t[t]); }
static const char *shows(uint32_t id) { const struct lib *l = g_lib[0]; int t = brw_lib_find(l, id); return t < 0 ? "?" : brw_cover(l, &l->t[t]); }
static void put(const char *fmt, const char *dir);
static void ln(const char *to, const char *fmt);
static void more(const char *tmp)
{
    static char many[300]; char b[60]; const char *p = "/Contents/t.mp3";
    w_start(); w_table(0);
    t_comment = "8A - Energy 6"; t_art = 1; w_track(1, 0, "One", p, ""); w_track(2, 0, "Two", p, ""); t_comment = "line 1\r\nline 2\tend"; t_art = 2; w_track(3, 0, "Three", p, "");
    t_comment = ""; t_art = 0; w_track(4, 0, "Four", p, ""); t_comment = NULL; t_art = 99; w_track(5, 0, "Five", p, "");
    t_comment = "gone"; w_track(6, 0, "Six", p, ""); t_comment = ""; t_art = 0;
    uint8_t *b6 = NULL; for (size_t i = PG; i + 5 < (size_t)w_pages * PG; i++) if (!memcmp(w_img + i, "\x0bgone", 5)) b6 = w_img + i;
    if (b6) b6[0] = 0x02;                               /* no text at all */
    w_covers(2, "/PIONEER/Artwork/00001/a%u.jpg");
    CHECK(b6 && t_load() == 1 && g_lib[0]->n == 6, "B8 (six tracks with all kinds of comments are read)");
    CHECK(!strcmp(says(1), "8A - Energy 6") && !strcmp(shows(1), "/PIONEER/Artwork/00001/a1.jpg") && !strcmp(shows(3), "/PIONEER/Artwork/00001/a2.jpg"), "B8 each track has its comment and its cover");
    CHECK(says(1) == says(2) && shows(1) == shows(2), "B8 the same text is kept once");
    CHECK(!strcmp(says(3), "line 1  line 2 end"), "B8 line breaks and tabs become spaces");
    CHECK(!says(4)[0] && !shows(4)[0] && !shows(5)[0], "B8 no comment, no cover, a cover that is not in the export: empty");
    CHECK(strlen(says(5)) == 254 && !strcmp(says(5) + 252, "\xc3\xa9"), "B8 a comment of 800 bytes is cut at 255, after a whole character");
    CHECK(!says(6)[0] && !strcmp(g_lib[0]->pool + g_lib[0]->t[brw_lib_find(g_lib[0], 6)].title, "Six"), "B8 a comment that cannot be read is empty, and its track is as it was");

    /* where a cover may lead */
    char out[600], away[400], dir[512]; snprintf(dir, sizeof dir, "%s", t_root); snprintf(away, sizeof away, "%s/away2", tmp); put("%s/away2/a.jpg", tmp);
    put("%s/PIONEER/Artwork/00001/a1.jpg", t_root); ln(away, "%s/PIONEER/Artwork/00002");
    CHECK(xrr_browse_cover(dir, "/PIONEER/Artwork/00001/a1.jpg", out, sizeof out) == 0 && out[0] == '/' && !access(out, R_OK), "B8 a cover's file is found");
    CHECK(xrr_browse_cover(dir, "/PIONEER/Artwork/00001/a9.jpg", out, sizeof out) == -1 && xrr_browse_cover(dir, "", out, sizeof out) == -1, "B8 no such file, or no cover: not found");
    CHECK(xrr_browse_cover(dir, "/PIONEER/Artwork/../../../away2/a.jpg", out, sizeof out) == -1 && xrr_browse_cover(dir, "/PIONEER/rekordbox/export.pdb", out, sizeof out) == -1, "B8 a cover outside the stick's covers: refused");
    CHECK(xrr_browse_cover(dir, "/PIONEER/Artwork/00002/a.jpg", out, sizeof out) == -1, "B8 a folder of covers that is a link out of the stick: refused");
    CHECK(xrr_browse_cover(dir, "/PIONEER/Artwork/00001/a1.jpg", out, 20) == -1, "B8 no room for the name: refused");
    w_start(); w_table(0); t_art = 1; w_track(1, 0, "One", p, ""); t_art = 0; w_covers(1, "/PIONEER/Artwork/../../x%u.jpg"); t_load(); CHECK(!shows(1)[0], "B8 and an export that names one is not believed");

    /* a full pool: 30,000 tracks with 250 bytes of their own each */
    w_start(); w_table(0);
    for (uint32_t i = 1; i <= 30000; i++) { snprintf(b, sizeof b, "%06u", i); memset(many, 'c', 250); memcpy(many, b, 6); many[250] = 0; t_comment = many; w_track(i, 0, "T", p, ""); }
    t_comment = ""; int took = t_load(), first = !strncmp(says(1), "000001c", 7), last = !says(30000)[0];
    CHECK(took == 1 && g_lib[0]->n == 30000 && first && last && g_lib[0]->more_used <= MORE_POOL && g_lib[0]->more_used > MORE_POOL - 300, "B8 7.5 MB of comments: 4 MB of them are kept, and the library is not refused");
}

/* ---------------------------- the player's HISTORY ---------------------------- */
static void w_hist(uint32_t id, const char *name) { uint8_t r[300]; p32(r, 0, id); w_row(r, 4 + w_str(r + 4, name)); }
static void w_played(uint32_t track, uint32_t list, uint32_t at) { uint8_t r[12]; p32(r, 0, track); p32(r, 4, list); p32(r, 8, at); w_row(r, 12); }
static const char *hist_says(void)                      /* "9 name: 3 1 3 | ..." with track ids */
{
    static char o[2000]; const struct lib *l = g_lib[0]; int k = 0; o[0] = 0;
    for (uint32_t i = 0; i < l->nh && k < 1900; i++) {
        k += snprintf(o + k, sizeof o - (size_t)k, "%s%u %s:", i ? " | " : "", l->hist[i].gid, brw_hist_name(l, &l->hist[i]));
        for (uint32_t q = 0; q < l->hist[i].cnt && k < 1900; q++) k += snprintf(o + k, sizeof o - (size_t)k, " %u", l->t[l->hist_trk[l->hist[i].first + q]].id);
    }
    return o;
}
static void hist_lib(void) { w_start(); w_table(0); for (uint32_t i = 1; i <= 5; i++) w_track(i, 0, "T", "/Contents/t.mp3", ""); w_table(7); w_list(1, "List"); w_table(8); w_entry(1, 2, 1); w_entry(2, 4, 1); }
static int rest_ok(void) { const struct lib *l = g_lib[0]; return l && l->n == 5 && l->np == 1 && l->pl[0].cnt == 2 && l->t[l->pl_trk[0]].id == 2 && l->t[l->pl_trk[1]].id == 4; }
static uint32_t g32(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static uint8_t *w_last(uint32_t type) { for (int i = w_pages - 1; i > 0; i--) if (g32(w_img + (size_t)i * PG + 8) == type) return w_img + (size_t)i * PG; return w_img; }
static void history(void)
{
    hist_lib(); CHECK(t_load() == 1 && !g_lib[0]->nh && rest_ok(), "B9 an export without HISTORY has none");
    hist_lib(); w_table(11); w_hist(1, "HISTORY 001"); w_hist(3, "HISTORY 003"); w_hist(2, "HISTORY 002");
    w_table(12); w_played(3, 3, 3); w_played(1, 1, 1); w_played(5, 3, 1); w_played(3, 3, 2); w_played(99, 3, 4); w_played(4, 77, 1);
    CHECK(t_load() == 1 && !strcmp(hist_says(), "3 HISTORY 003: 5 3 3 | 2 HISTORY 002: | 1 HISTORY 001: 1"), "B9 highest number first, songs as played, twice if played twice; unknown songs and lists are left out");
    CHECK(rest_ok(), "B9 and the playlists are not mixed up with it");

    hist_lib(); w_table(11); w_hist(1, "one"); w_hist(1, "again"); w_hist(2, ""); w_table(12); w_played(1, 1, 1); w_played(2, 2, 1);
    CHECK(t_load() == 1 && !strcmp(hist_says(), "2 : 2 | 1 one: 1"), "B9 a number listed twice is one list; a list without a name is kept");

    /* half-written: a list without songs yet, songs of a list that is not there yet, pages that are not finished */
    hist_lib(); w_table(11); w_hist(4, "HISTORY 004"); w_table(12); w_played(1, 5, 1);
    CHECK(t_load() == 1 && !strcmp(hist_says(), "4 HISTORY 004:") && rest_ok(), "B9 the list is there and its songs are not: an empty list");
    for (uint32_t t = 11; t <= 12; t++) for (int how = 0; how < 5; how++) {
        hist_lib(); w_table(11); w_hist(1, "HISTORY 001"); w_table(12); w_played(1, 1, 1);
        uint8_t *q = w_last(t);
        if (how == 0) memset(q, 0, PG); else if (how == 1) memset(q, 0xff, PG); else if (how == 2) memset(q + 40, 0xff, 12);
        else if (how == 3) p32(q, 12, g32(q + 4)); else p16(q, PG - 6, 0xfff0);
        int rc = t_load(), ok = rc == 1 && rest_ok();
        char what[90]; snprintf(what, sizeof what, "B9 table %u damaged (%s): the library is as it was", t, how == 0 ? "empty page" : how == 1 ? "page of ff" : how == 2 ? "row of ff" : how == 3 ? "page chain in a circle" : "row outside its page");
        CHECK(ok, what);
    }

    /* limits */
    hist_lib(); w_table(11); for (uint32_t i = 1; i <= 1200; i++) w_hist(i, "H"); w_table(12); for (uint32_t i = 1; i <= 1200; i++) w_played(i % 5 + 1, i, 1);
    int took = t_load(); const struct lib *l = g_lib[0];
    CHECK(took == 1 && l->nh == MAX_HIST && l->hist[0].gid == 1200 && l->hist[MAX_HIST - 1].gid == 201 && l->t[l->hist_trk[l->hist[0].first]].id == 1 && brw_hist_name(l, &l->hist[999])[0] == 'H', "B9 1,200 lists: the newest 1,000");
    hist_lib(); w_table(11); for (uint32_t i = 1; i <= 10001; i++) w_hist(i, "H"); CHECK(t_load() == 1 && !g_lib[0]->nh && rest_ok(), "B9 more than 10,000 lists: none, and the library is not refused");
    hist_lib(); w_table(11); w_hist(1, "H"); w_table(12); for (uint32_t i = 0; i <= MAX_PLAYED; i++) w_played(1, 1, i); CHECK(t_load() == 1 && !g_lib[0]->nh && rest_ok(), "B9 more than 200,000 songs on them: none, and the library is not refused");
    w_start(); w_table(0); w_track(1, 0, "T", "/Contents/t.mp3", ""); w_table(11); w_hist(1, "H"); w_table(12); w_played(1, 1, 1);
    CHECK(t_load() == 1 && !strcmp(hist_says(), "1 H: 1"), "B9 HISTORY also comes from a stick without playlists");
}

/* ------------------------------ analysis paths ------------------------------ */
static void put(const char *fmt, const char *dir)       /* an empty file, with its folders */
{
    char p[600], c[700]; snprintf(p, sizeof p, fmt, dir);
    snprintf(c, sizeof c, "mkdir -p \"$(dirname '%s')\" && echo x > '%s'", p, p); if (system(c)) abort();
}
static void ln(const char *to, const char *fmt) { char p[600]; snprintf(p, sizeof p, fmt, t_root); if (symlink(to, p)) abort(); }
static int ask(const char *anlz, char *out, size_t cap)  /* one track whose export names this analysis file */
{
    w_start(); w_table(0); w_track(1, 0, "T", "/Contents/t.mp3", anlz);
    if (t_load() != 1) return -99;
    char src[400]; snprintf(src, sizeof src, "%s/Contents/t.mp3", t_root);
    return xrr_browse_anlz(src, out, cap);
}
static void paths(const char *tmp)
{
    char out[600], away[400];
    snprintf(away, sizeof away, "%s/away", tmp); put("%s/away/ANLZ0000.DAT", tmp);
    put("%s/PIONEER/USBANLZ/P001/00000001/ANLZ0000.DAT", t_root); put("%s/PIONEER/USBANLZ/P001/a..b/ANLZ0000.DAT", t_root);
    put("%s/.PIONEER/USBANLZ/P001/00000001/ANLZ0000.DAT", t_root); put("%s/PIONEER/other/ANLZ0000.DAT", t_root); put("%s/PIONEER/USBANLZ/P004/1/x", t_root);
    ln(away, "%s/PIONEER/USBANLZ/P002"); ln("../../../other", "%s/PIONEER/USBANLZ/P004/2"); ln("../P001/00000001", "%s/PIONEER/USBANLZ/P004/3");
    char f[500]; snprintf(f, sizeof f, "%s/ANLZ0000.DAT", away); ln(f, "%s/PIONEER/USBANLZ/P004/1/ANLZ0000.DAT");

    CHECK(ask("/PIONEER/USBANLZ/P001/00000001/ANLZ0000.DAT", out, sizeof out) == 0 && strstr(out, "/PIONEER/USBANLZ/P001/00000001/ANLZ0000.DAT") && !access(out, R_OK), "S04 an ordinary analysis path is found (the stick's own folder is reached through a link here)");
    CHECK(ask("/PIONEER/USBANLZ/P001/a..b/ANLZ0000.DAT", out, sizeof out) == 0, "S04 two dots inside a name are nothing special");
    CHECK(ask("/.PIONEER/USBANLZ/P001/00000001/ANLZ0000.DAT", out, sizeof out) == 0, "S04 .PIONEER is accepted, like the export itself");
    CHECK(ask("/PIONEER/USBANLZ/P004/3/ANLZ0000.DAT", out, sizeof out) == 0, "S04 a link that stays in the analysis folder is followed");
    CHECK(ask("/PIONEER/USBANLZ/P001/99/ANLZ0000.DAT", out, sizeof out) == -1, "S04 no such file: not found");
    CHECK(ask("/PIONEER/USBANLZ/../../../away/ANLZ0000.DAT", out, sizeof out) == -1, "S04 .. out of the stick: refused");
    CHECK(ask("/PIONEER/USBANLZ/../other/ANLZ0000.DAT", out, sizeof out) == -1, "S04 .. to another folder of the stick: refused");
    CHECK(ask("/../away/ANLZ0000.DAT", out, sizeof out) == -1, "S04 .. at the start: refused");
    CHECK(ask("/PIONEER/other/ANLZ0000.DAT", out, sizeof out) == -1, "S04 a path outside PIONEER/USBANLZ: refused");
    CHECK(ask("/PIONEER/USBANLZ/P002/ANLZ0000.DAT", out, sizeof out) == -1 && log_has("BROWSE_ANLZ"), "S04 a folder that is a link out of the stick: refused, and logged");
    CHECK(ask("/PIONEER/USBANLZ/P004/1/ANLZ0000.DAT", out, sizeof out) == -1, "S04 a file that is a link out of the stick: refused");
    CHECK(ask("/PIONEER/USBANLZ/P004/2/ANLZ0000.DAT", out, sizeof out) == -1, "S04 a link to another folder of the stick: refused");
}

/* read again with the same songs: the orders by name are taken over, and are what sorting gives */
static uint32_t order_sum(void)
{
    const struct lib *l = g_lib[0]; uint32_t h = 2166136261u;
    if (!l) return 0;
    for (uint32_t i = 0; i < l->n; i++) h = (h ^ l->by_title[i]) * 16777619u, h = (h ^ l->art_trk[i]) * 16777619u;
    for (uint32_t a = 0; a < l->na; a++) { h = (h ^ l->art[a].gid ^ l->art[a].first << 8 ^ l->art[a].cnt << 20) * 16777619u; for (const char *p = l->pool + l->art[a].name; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u; }
    return h;
}
static void orders_lib(int other, uint32_t more, int played)
{
    char t[60]; w_start(); w_table(0);
    for (uint32_t i = 1; i <= 900 + more; i++) { snprintf(t, sizeof t, "%c%03u %s", 'A' + (int)(i * 7 % 26), i * 337 % 911, i % 9 ? "Song" : "song"); w_track(i, i * 31 % 57 + 1, other && i == 500 ? "Another title" : t, "/Contents/t.mp3", ""); }
    w_names(57, 0); w_table(7); w_list(1, "List"); w_table(8); w_entry(1, 2, 1); w_entry(2, 4, 1);
    if (played) { w_table(11); w_hist(1, "HISTORY 001"); w_table(12); for (int i = 1; i <= played; i++) w_played((uint32_t)i * 3, 1, (uint32_t)i); }
}
static void no_lib(void) { if (g_lib[0]) lib_free(g_lib[0]); g_lib[0] = NULL; }
static void orders(void)
{
    #define KEPT_() log_has("their orders were kept")
    no_lib(); orders_lib(0, 0, 0); CHECK(t_load() == 1 && !KEPT_() && g_lib[0]->na == 57, "B11 900 songs of 57 artists, read for the first time: sorted"); const uint32_t a = order_sum();
    orders_lib(0, 0, 4); CHECK(t_load() == 1 && KEPT_() && order_sum() == a && g_lib[0]->nh == 1 && g_lib[0]->hist[0].cnt == 4, "B11 the player has added what was played: the orders are taken over, the history is new");
    no_lib(); t_load(); CHECK(!KEPT_() && order_sum() == a, "B11 which is what sorting that file gives");
    orders_lib(1, 0, 4); CHECK(t_load() == 1 && !KEPT_() && order_sum() != a, "B11 one title is another one: sorted anew"); const uint32_t b = order_sum(); no_lib(); t_load(); CHECK(order_sum() == b, "B11 and right");
    orders_lib(1, 1, 4); CHECK(t_load() == 1 && !KEPT_() && g_lib[0]->n == 901, "B11 a song more: sorted anew"); no_lib();
}

/* a deck loads: the stick is the player's */
static void quiet_first(void)
{
    if (g_lib[0]) { lib_free(g_lib[0]); g_lib[0] = NULL; }
    hist_lib(); t_loads = 5; t_waits = 0;
    CHECK(t_load() == 1 && !t_waits, "B10 the first reading of a stick does not wait for a deck that loads: its waveform may wait for the library");
    t_loads = 3; CHECK(t_load() == 1 && t_waits == 3 && rest_ok(), "B10 read again: it waits until the deck has loaded, then reads");
    t_loads = 0; t_waits = 0; CHECK(t_load() == 1 && !t_waits, "B10 no deck loads: it does not wait");
    orders_lib(0, 0, 0); t_load(); t_ticks = 0; t_load(); const int looks = t_ticks; const uint32_t is = order_sum();
    CHECK(looks >= 900 / 256 + 1, "B10 while it goes through the songs it looks every 256 whether a load is done: nobody else says so");
    t_ticks = t_waits = 0; t_comes = 3; CHECK(t_load() == 1 && t_waits == 2 && g_lib[0]->n == 900 && order_sum() == is, "B10 a deck begins to load in the middle of the songs: it waits there, and the list is the same"); t_comes = 0;
    lib_free(g_lib[0]); g_lib[0] = NULL;
}

/* Memory was short when the stick came in: it is asked again (platform/media.c takes `changed` for that), and the log says it once */
static void short_of_memory(void)
{
    struct rrp_fst st; int changed = 0, twice = 0;
    w_start(); w_tracks(2000, 300, 0); w_names(300, 0); CHECK(t_load() == 1, "S12 2,000 songs are read"); if (rrp_file_stat(t_pdb, &st)) return;
    t_mem = "MemFree: 20000 kB\nBuffers: 0 kB\nCached: 0 kB\n"; h_nlog = 0; struct lib *l = lib_load(t_root, t_pdb, &st, &changed); int once = log_has("not read yet"); h_nlog = 0; if (lib_load(t_root, t_pdb, &st, &changed)) once = 0; twice = log_has("not read yet");
    CHECK(!l && changed == 1 && once && !twice, "S12 memory is short: not read, but asked again later, and one line in the log for it");
    t_mem = "MemFree: 200000 kB\nBuffers: 0 kB\nCached: 0 kB\n"; l = lib_load(t_root, t_pdb, &st, &changed); CHECK(l && !changed && l->n == 2000, "S12 memory is free again: read"); lib_free(l); t_mem = NULL;
}
int main(void)
{
    char tmp[200], c[500]; const char *t = getenv("TMPDIR"); snprintf(tmp, sizeof tmp, "%s/xrr-brwlib.XXXXXX", t && *t ? t : "/tmp");
    if (!mkdtemp(tmp)) return 1;
    snprintf(c, sizeof c, "mkdir -p '%s/disk/PIONEER/rekordbox' && ln -s disk '%s/stick'", tmp, tmp); if (system(c)) return 1;
    snprintf(t_root, sizeof t_root, "%s/stick", tmp); snprintf(t_pdb, sizeof t_pdb, "%s/PIONEER/rekordbox/export.pdb", t_root);
    paths(tmp); entries(); more(tmp); history(); quiet_first(); orders(); limits(); short_of_memory();
    snprintf(c, sizeof c, "rm -rf '%s'", tmp); if (system(c)) return 1;
    RESULT();
}
