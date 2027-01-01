/* browser_fake.h -- ExtendRR: what the host tests of the MODS browser share: a player that remembers what it
 * was told to load, and made-up libraries that come and go. Include after browser.c (or browser_sort.h) and mixlist_tracks.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every library is a real allocation and freed when it is replaced, so AddressSanitizer sees a text that was
 * kept too long. Comments, covers and history lists only where the library has them (BRW_LIB_MORE). PICS names the environment variable with the folder for the pictures (raw RGB565, 800 x 310).
 */
static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* --------------------------------- the player ------------------------------ */
static _Atomic long T = 100000;                  /* the covers' thread looks at it too */
static struct { uint32_t st, id; int kind, plays; } D[2] = { { 1 }, { 1 } };
static int t_deck, t_kind; static uint32_t t_id;
long xrr_now_ms(void) { return T; }
static volatile int t_logs;
void xrr_log(const char *f, ...) { (void)f; __atomic_add_fetch(&t_logs, 1, __ATOMIC_RELAXED); }
void xrr_thread_tag(const char *t, const char *n) { (void)t; (void)n; }
int  xrr_thread_io_low(void) { return 0; }
void xrr_thread_background(const char *who) { (void)who; }
static int t_tags;                               /* tag_list = ours; without it TAG TRACK is for UP NEXT */
static const char *t_mid, *t_last;               /* list_middle, list_last; NULL: no such line */
int  xrr_cfg(const char *k, char *o, size_t n) { const char *c = !strcmp(k, "list_middle") ? t_mid : !strcmp(k, "list_last") ? t_last : NULL; if (c) { snprintf(o, n, "%s", c); return 1; } if (strcmp(k, "tag_list")) return 0; snprintf(o, n, "%s", t_tags ? "ours" : "stock"); return 1; }
static int t_inside;                             /* list_inside */
#ifndef BRW_OWN_CFG_ON
int  xrr_cfg_on(const char *k, int def) { return !strcmp(k, "list_inside") ? t_inside : def; }
#endif
int  xrr_inline_hook(uint32_t a, uint32_t b, uint32_t c, void *f, void **o) { (void)a; (void)b; (void)c; *o = f; return 0; }
int  xrr_call_hook_plain(uint32_t a, uint32_t b, void *f) { (void)a; (void)b; (void)f; return -1; }
int  rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = D[d].st; *kind = D[d].kind; *id = D[d].id; return 0; }
static int t_decks = 2; static struct xdeck t_xdk[2];              /* the extra decks: ../src/ask/dc_line.h */
int  xrr_decks(void) { return t_decks; }
int  xrr_xdeck(int d, struct xdeck *o) { if (d < 2 || d >= t_decks) return 0; *o = t_xdk[d - 2]; return 1; }
int  rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *s) { *s = 0; o->elapsed_ms = 1; o->playing = D[d].plays; return D[d].id ? 0 : RRP_TR_RANGE; }
int  rrp_deck_tempo(int d, struct rrp_tempo *o) { (void)d; o->range = 6; o->master_tempo = 1; o->bpm = o->own = D[d].id ? 12400 : 0; return 0; }
int  xrr_tempo_range(int name) { return name; }      /* only asked where the tempo module is built in */
static char t_path[2][512];
int  rrp_deck_path(int d, char *p, size_t n) { snprintf(p, n, "%s", t_path[d]); return *p ? 0 : -1; }
int  rrp_load_id(int d, int k, uint32_t id, const char *t) { (void)t; t_deck = d; t_kind = k; t_id = id; return 1; }
static int t_kept, t_result[2];                  /* the deck is loading: it keeps the press (its bit); what rrp_load_result says next */
int  rrp_load_hand(int d, int k, uint32_t id, const char *t) { rrp_load_id(d, k, id, t); if (D[d].st == 7) { t_kept |= 1 << d; return 2; } return 1; }
int  rrp_load_waits(void) { return t_kept != 0; }
int  rrp_load_drop(void) { const int d = t_kept >> 1 ? 2 : t_kept; t_kept = 0; return d; }
void rrp_load_go(void) { }
int  rrp_load_result(int d, uint32_t *id) { const int r = t_result[d]; (void)id; t_result[d] = 0; if (r) t_kept &= ~(1 << d); return r; }
int  xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t cap) { (void)kind; (void)id; (void)title; (void)artist; (void)cap; return -1; }      /* RR Radio's */

/* --------------------------------- a library ------------------------------- */
struct lib *g_lib[MAX_LIBS]; pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; volatile unsigned g_lib_gen;
static char t_art[300];                          /* covers: the folder they are in, "" = no song has one (the default) */
int xrr_browse_cover(const char *dir, const char *cover, char *out, size_t cap) { return strncmp(dir, "/media/usb", 10) || snprintf(out, cap, "%s%s", t_art, cover) >= (int)cap ? -1 : 0; }
int xrr_browse_preview(const char *dir, const char *path, char *out, size_t cap) { return xrr_browse_cover(dir, path, out, cap); }
int xrr_browse_loads(void) { return 0; }
int brw_lib_has_stems(const struct lib *l, uint32_t id) { (void)l; return id % 7 == 3; }
int brw_lib_find(const struct lib *l, uint32_t id) { return l && id >= 100 && id - 100 < l->n ? (int)((id - 100 + l->nstems) % l->n) : -1; }      /* nstems: lib_turn */
static uint32_t put_(struct lib *l, const char *t)
{
    size_t n = strlen(t) + 1; uint32_t at = (uint32_t)l->used;
    if (l->used + n > l->cap) l->pool = realloc(l->pool, l->cap = (l->used + n) * 2);
    memcpy(l->pool + at, t, n); l->used += n;
    return at;
}
static const char *const GENRE[] = { "Deep House", "Techno (Peak Time / Driving)", "", "Drum & Bass", "Breaks" };
static char *longer(char *o, const char *part, int n) { o[0] = 0; for (int i = 0; i < n; i++) strcat(o, part); return o; }
#ifdef BRW_LIB_MORE
static const char *const SAY[4] = { "", "Big room, long intro", "Vocal in at 1:04, drop at 2:10. Play it after midnight, never before", "/* 8A - Energy 6 */" };
static uint32_t more_(struct lib *l, const char *t)              /* cut like the reader does */
{
    size_t n = strlen(t); uint32_t at;
    if (n > 255) n = 255;
    if (!l->more_used) l->more_used = 1;
    if (l->more_used + n + 1 > l->more_cap) { l->more = realloc(l->more, l->more_cap = (l->more_used + n + 1) * 2); l->more[0] = 0; }
    at = (uint32_t)l->more_used; memcpy(l->more + at, t, n); l->more[at + n] = 0; l->more_used += n + 1;
    return at;
}
#endif
/* names that make trouble: where = which text of the song */
static const char *odd(uint32_t i, char *o)
{
    switch (i) {
    case 1: return longer(o, "Remix of a remix ", 40);
    case 2: return longer(o, "Loooong", 90);
    case 3: return "\xe6\x9d\xb1\xe4\xba\xac\xe3\x81\xae\xe5\xa4\x9c \xf0\x9f\x8e\xa7 Caf\xc3\xa9 \xd0\x9d\xd0\xbe\xd1\x87\xd1\x8c";
    case 4: return "";
    case 5: return "broken \xe6\x9d and \xff\xfe \xc3";
    case 6: return "line\nbreak\ttab\x01 %s%n%d";
    case 7: return "   ";
    case 8: return longer(o, "\xe6\x9d\xb1\xe4\xba\xac ", 60);
    }
    return NULL;
}
static struct lib *lib_make(int kind, uint32_t n, unsigned shift, int odds)       /* shift: song 100 + i is TRACKS[i + shift] */
{
    struct lib *l = calloc(1, sizeof *l); char p[80], o[1200];
    l->kind = kind; l->n = n; l->t = calloc(n, sizeof *l->t); l->by_title = calloc(n, 4); l->art_trk = calloc(n, 4);
    snprintf(l->dir, sizeof l->dir, "/media/usb%d/sda1", kind - 1);
    put_(l, "");
    for (uint32_t i = 0; i < n; i++) {
        const struct track *s = &TRACKS[(i + shift) % NTRACKS]; const char *bad = odds ? odd(i, o) : NULL;
        snprintf(p, sizeof p, "/Contents/x/%u.mp3", (unsigned)(i + shift));      /* a song keeps its file, whatever its number */
        l->t[i] = (struct trk){ .id = 100 + i, .path = put_(l, p), .bpm_x100 = s->bpm, .secs = (uint16_t)(200 + i % 200), .rating = (uint8_t)((i + shift) % 6), .added = (uint16_t)((i + shift) % 7 ? 46 * 512 + (1 + (i + shift) % 12) * 32 + 1 + (i + shift) % 28 : 0), .color = (uint8_t)((i + shift) % 9) };
        l->t[i].title = put_(l, bad ? bad : s->title); l->t[i].artist = put_(l, bad ? bad : s->artist); l->t[i].key = put_(l, s->key);
        snprintf(p, sizeof p, "LP %s", s->title); l->t[i].album = put_(l, bad ? bad : p); l->t[i].genre = put_(l, bad ? bad : GENRE[(i + shift) % 5]);
#ifdef BRW_LIB_MORE
        l->t[i].comment = more_(l, bad ? bad : SAY[(i + shift) % 4]);
        static const char *const ART[4] = { "", "/sun.jpg", "/tiles.jpg", "/bad.jpg" };
        l->t[i].cover = more_(l, t_art[0] ? ART[(i + shift) % 4] : "");
#endif
        l->t[i].keyn = (uint8_t)(xrr_keys_index(s->key) + 1);
        l->by_title[i] = l->art_trk[i] = i;
    }
    l->na = 1; l->art = calloc(1, sizeof *l->art); l->art[0] = (struct grp){ 1, put_(l, "Various"), 0, n };
    static const struct { uint32_t id, parent; int folder; const char *name; } PL[] = {
        { 1, 0, 1, "Sets" }, { 2, 0, 0, "Loose" }, { 3, 1, 0, "Opening" }, { 4, 1, 0, "Closing" }, { 5, 1, 1, "Old" }, { 6, 0, 1, "Nothing in here" } };
    l->np = 6; l->pl = calloc(6, sizeof *l->pl); l->pl_trk = calloc(n, 4);
    for (uint32_t i = 0; i < n; i++) l->pl_trk[i] = n - 1 - i;
    for (int i = 0; i < 6; i++) l->pl[i] = (struct pls){ .id = PL[i].id, .parent = PL[i].parent, .folder = (uint8_t)PL[i].folder, .name = put_(l, PL[i].name), .cnt = PL[i].folder ? 0 : i == 1 ? 1 : n };
    brw_ranks(l); brw_counts(l);
    return l;
}
/* read again, and every song has another place in the table; its number stays */
static struct lib *lib_turn(struct lib *l, uint32_t by)
{
    struct trk *t = calloc(l->n, sizeof *t);
    for (uint32_t i = 0; i < l->n; i++) { t[(i + by) % l->n] = l->t[i]; l->by_title[i] = (l->by_title[i] + by) % l->n; l->art_trk[i] = (l->art_trk[i] + by) % l->n; l->pl_trk[i] = (l->pl_trk[i] + by) % l->n; }
    free(l->t); l->t = t; l->nstems = by;
    brw_ranks(l); brw_counts(l);
    return l;
}
#ifdef BRW_LIB_MORE
/* the player's own lists, numbers n..1: the newest has `last` songs, number 1 none, number 2 no name, number 4 a song twice; at least 40 songs */
static struct lib *lib_hist(struct lib *l, uint32_t n, uint32_t last)
{
    char name[40]; uint32_t k = 0;
    l->nh = n; l->hist = calloc(n, sizeof *l->hist); l->hist_trk = calloc(n * 9 + last, 4);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t g = n - i, c = !i ? last : g == 1 ? 0 : 3 + g % 6;
        snprintf(name, sizeof name, "HISTORY %03u", (unsigned)g);
        l->hist[i] = (struct grp){ g, more_(l, g == 2 ? "" : name), k, c };
        for (uint32_t q = 0; q < c; q++) l->hist_trk[k++] = ((g == 4 && q == 3 ? 1 : g + q) + l->nstems) % l->n;
        if (g == 4 && c > 1) l->hist_trk[k - c] = (1 + l->nstems) % l->n;
    }
    return l;
}
#endif
static void lib_drop(struct lib *l)
{
    if (!l) return;
#ifdef BRW_LIB_MORE
    if (l->more) memset(l->more, '#', l->more_used);
    free(l->more); free(l->hist); free(l->hist_trk);
#endif
    { free(l->t); free(l->by_title); free(l->art); free(l->art_trk); free(l->pl); free(l->pl_trk); memset(l->pool, '#', l->used); free(l->pool); free(l); }
}
static void lib_swap(int at, struct lib *l)      /* as browse.c lib_put */
{
    pthread_mutex_lock(&g_lib_mx);
    struct lib *old = g_lib[at]; g_lib[at] = l; __atomic_add_fetch(&g_lib_gen, 1, __ATOMIC_RELEASE);
    lib_drop(old);
    pthread_mutex_unlock(&g_lib_mx);
}

/* ---------------------------------- helpers -------------------------------- */
static const menu_look LOOK[2] = { { .name = "original", .browser = brw_draw_original }, { .name = "professional", .browser = brw_draw_professional, .reset = brw_reset_professional } };
static uint16_t g_px[2][BRW_W * BRW_H], g_again[BRW_W * BRW_H];
static int g_bad, g_again_too = 1;               /* pictures that depend on what was drawn before */
static void draw(const char *file)
{
    for (int k = 0; k < 2; k++) {
        xrr_brw_draw(g_px[k], &LOOK[k]);
        if (!g_again_too) continue;
        memset(g_again, 0x5a, sizeof g_again);
        if (LOOK[k].reset) LOOK[k].reset();
        xrr_brw_draw(g_again, &LOOK[k]);
        if (memcmp(g_again, g_px[k], sizeof g_again)) { g_bad++; printf("     %s: drawn from nothing it differs (%s)\n", LOOK[k].name, file ? file : "?"); }
        const char *to = getenv(PICS); char n[600];
        if (!to || !file) continue;
        snprintf(n, sizeof n, "%s/%s-%s.raw", to, file, LOOK[k].name);
        FILE *o = fopen(n, "wb"); if (o) { fwrite(g_px[k], 2, BRW_W * BRW_H, o); fclose(o); }
    }
}
