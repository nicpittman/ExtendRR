/* dc_song.c -- ExtendRR, deck C: the picked song from our library, and its beats and waveform from rekordbox's files. See dc_song.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Both files name the track they belong to; another name and nothing of them is used. They are read in small pieces and only
 * while neither deck of the player needs the stick.
 */
#include "../browse/library.h"
#include "dc_song.h"
#include "../decks/decks.h"
#include "../phrases/gridlog.h"
#include "ui/layered_wave_source.h"            /* XZ Mods, build/xz */

pthread_mutex_t dc_about_m = PTHREAD_MUTEX_INITIALIZER;
struct dc_about dc_about[DC_SONGS];
#pragma weak xrr_gridlog_beats                 /* a build without the check of the beat grids */
#pragma weak xrr_gridlog_bands
static struct { struct dc_song s; int (*wait)(void); int wanted; } J[DC_SONGS]; static int g_runs, g_reads;          /* under dc_about_m. One reader for both */
static struct { struct bm_beat *b; uint32_t n; unsigned gen; } G[DC_SONGS];         /* the one who keeps it in time has his own */

static void put(char *o, size_t cap, const char *a, const char *b)       /* both, or nothing */
{
    size_t x = strlen(a), y = strlen(b);
    o[0] = 0;
    if (x + y < cap) { memcpy(o, a, x); memcpy(o + x, b, y + 1); }
}
static void text(char *o, size_t cap, const char *t)                     /* cut at a letter */
{
    size_t n = strlen(t);
    if (n >= cap) { n = cap - 1; while (n && ((uint8_t)t[n] & 0xc0) == 0x80) n--; }
    memcpy(o, t, n); o[n] = 0;
}
int dc_song_find(int kind, uint32_t id, struct dc_song *o)
{
    int rc = -1;
    memset(o, 0, sizeof *o);
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    int i = l ? brw_lib_find(l, id) : -1;
    if (i >= 0) {
        const struct trk *t = &l->t[i];
        o->kind = kind; o->id = id; o->bpm_x100 = t->bpm_x100; o->secs = t->secs;
        text(o->title, sizeof o->title, l->pool + t->title); text(o->artist, sizeof o->artist, l->pool + t->artist); text(o->key, sizeof o->key, l->pool + t->key);
        put(o->path, sizeof o->path, l->dir, l->pool + t->path);
        if (l->pool[t->anlz]) put(o->anlz, sizeof o->anlz, l->dir, l->pool + t->anlz);
        if (o->path[0] && l->pool[t->path]) rc = 0;
    }
    pthread_mutex_unlock(&g_lib_mx);
    return rc;
}

int dc_song_gone(int kind, uint32_t id)
{
    if (pthread_mutex_trylock(&g_lib_mx)) return 0;
    const struct lib *l = brw_lib_of(kind); int gone = !l || brw_lib_find(l, id) < 0;
    pthread_mutex_unlock(&g_lib_mx);
    return gone;
}

/* ---- the files ---- */
static uint32_t be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
static int still(int x, unsigned gen) { pthread_mutex_lock(&dc_about_m); int y = gen == dc_about[x].gen; pthread_mutex_unlock(&dc_about_m); return y; }
static uint8_t *slurp(const char *path, size_t most, size_t *n, int x, unsigned gen, int (*wait)(void))
{
    struct rrp_fst st;
    if (rrp_file_stat(path, &st) || st.size < 12 || (uint64_t)st.size > most) return NULL;
    size_t size = (size_t)st.size, got = 0; uint8_t *b = malloc(size);
    int fd = b ? open(path, O_RDONLY) : -1;
    while (fd >= 0 && got < size) {
        if (!still(x, gen)) break;
        if (wait && wait()) {                /* closed meanwhile: USB STOP may come, and the player could not let go of the stick */
            close(fd); fd = -1;
            while (still(x, gen) && wait()) usleep(50000);
            if (still(x, gen)) fd = open(path, O_RDONLY);
            if (fd >= 0 && (lseek(fd, 0, SEEK_END) != (off_t)size || lseek(fd, (off_t)got, SEEK_SET) != (off_t)got)) break;
            continue;
        }
        ssize_t k = read(fd, b + got, size - got < 65536 ? size - got : 65536);
        if (k <= 0) break;
        got += (size_t)k;
    }
    if (fd >= 0) close(fd);
    if (got < size) { free(b); return NULL; }
    *n = size;
    return b;
}
static int names(const uint8_t *f, size_t n, const char *path)           /* it is the analysis of this song */
{
    char p[512]; size_t a = strlen(path), k;
    return !xz_anlz_track_path(f, n, p, sizeof p) && p[0] == '/' && (k = strlen(p)) <= a && !strcmp(path + a - k, p);
}
/* The .2EX lies beside a .DAT that is this song's. That one decides, as for decks 1 and 2 (../wave/wave.c); only one that names another song is not taken */
static int names_other(const uint8_t *f, size_t n, const char *path) { char p[512]; return !xz_anlz_track_path(f, n, p, sizeof p) && !names(f, n, path); }
/* PQTZ: from byte 24 on, 8 bytes a beat: its place in the bar, BPM x 100, ms. Byte 18: what GRID ADJUST moved them by, as on decks 1 and 2 */
static struct bm_beat *beats_of(const uint8_t *f, size_t n, uint32_t *count, int *by)
{
    for (size_t at = be(f + 4, 4), k = 0; at >= 12 && at <= n && n - at >= 24 && k < 64; k++) {
        uint32_t head = be(f + at + 4, 4), all = be(f + at + 8, 4);
        if (head < 12 || all < head || all > n - at) return NULL;
        if (memcmp(f + at, "PQTZ", 4)) { at += all; continue; }
        uint32_t c = head >= 24 ? be(f + at + 20, 4) : 0;
        struct bm_beat *b = c >= 2 && c <= (all - head) / 8 ? malloc(c * sizeof *b) : NULL;
        for (uint32_t i = 0; b && i < c; i++) {
            const uint8_t *e = f + at + head + 8 * i;
            b[i] = (struct bm_beat){ (uint16_t)be(e, 2), (uint16_t)be(e + 2, 2), be(e + 4, 4) };
            if (i && b[i].ms <= b[i - 1].ms) { free(b); return NULL; }           /* time does not go back: damaged */
        }
        if (b && (c = bm_beats_move(b, c, *by = (int16_t)be(f + at + 18, 2))) < 2) { free(b); return NULL; }
        if (b) *count = c;
        return b;
    }
    return NULL;
}
static int give(int x, unsigned gen, struct bm_beat *b, uint32_t nb, uint8_t *w, uint32_t nw, uint32_t norm)       /* 0 = the song is another one by now */
{
    pthread_mutex_lock(&dc_about_m);
    int ok = gen == dc_about[x].gen;
    if (ok && b) {
        dc_about[x].marks = calloc(nb, sizeof *dc_about[x].marks);
        for (uint32_t i = 0; dc_about[x].marks && i < nb; i++) { dc_about[x].marks[i].ms = b[i].ms; dc_about[x].marks[i].in_bar = b[i].bar <= 4 ? (uint8_t)b[i].bar : 0; }
        dc_about[x].beats = b; dc_about[x].nbeats = nb;
    }
    if (ok && w) { dc_about[x].bands = w; dc_about[x].nbands = nw; dc_about[x].norm = norm; }
    pthread_mutex_unlock(&dc_about_m);
    if (!ok) { free(b); free(w); }
    return ok;
}
static void cue_list(int x)               /* for the painter, and for the engine: they are other ones now. The lock is held */
{
    uint32_t n = 0;
    for (int i = 0; i < XD_CUES; i++) {
        const struct xd_cue *c = &dc_about[x].cues[i];
        if (c->set) dc_about[x].hot[n++] = (struct cdjv_cue){ .smp = (uint32_t)c->at, .kind = CDJV_CUE_HOT, .index = (uint8_t)i, .rgb = { c->rgb[0], c->rgb[1], c->rgb[2] } };
    }
    dc_about[x].ncues = n; dc_about[x].cue_turn++;
    for (int i = 0; i < dc_about[x].nmem; i++) dc_about[x].hot[n++] = (struct cdjv_cue){ .smp = (uint32_t)dc_about[x].mem[i], .kind = CDJV_CUE_MEMORY, .index = (uint8_t)i };
    dc_about[x].hot[n++] = (struct cdjv_cue){ .smp = (uint32_t)dc_about[x].cue_at, .kind = CDJV_CUE_POINT }; dc_about[x].nmarks = n;
}
void dc_song_point(int x, int32_t at)
{
    if (pthread_mutex_trylock(&dc_about_m)) return;                          /* in the next round, then */
    if (at != dc_about[x].cue_at || !dc_about[x].nmarks) { dc_about[x].cue_at = at; cue_list(x); dc_about[x].cue_turn--; }            /* the engine's cues are the same */
    pthread_mutex_unlock(&dc_about_m);
}
void dc_song_cue(int x, int i, int32_t at)
{
    pthread_mutex_lock(&dc_about_m);
    dc_about[x].cues[i] = (struct xd_cue){ .at = at < 0 ? 0 : at, .set = at >= 0 }; cue_list(x);
    pthread_mutex_unlock(&dc_about_m);
}
void dc_song_cues(int x, const struct xd_cue c[XD_CUES], int all)
{
    pthread_mutex_lock(&dc_about_m);
    memcpy(dc_about[x].cues, c, sizeof dc_about[x].cues); dc_about[x].gone = 0;
    for (int i = 0; all && i < XD_CUES; i++) if (!c[i].set) dc_about[x].gone |= (uint8_t)(1 << i);
    cue_list(x);
    pthread_mutex_unlock(&dc_about_m);
}
#pragma weak xd_cues_read
#pragma weak dc_tint_read
/* That file has the colours of its waveform too. 0 = the song is another one by now */
static int read_tint(const uint8_t *f, size_t n, int x, unsigned gen)
{
    uint32_t c = 0; int small = 0, ok; uint8_t *t = dc_tint_read ? dc_tint_read(f, n, &c, &small) : NULL;
    if (!t) return 1;
    pthread_mutex_lock(&dc_about_m);
    if ((ok = gen == dc_about[x].gen && !dc_about[x].tint)) { dc_about[x].tint = t; dc_about[x].ntint = c; dc_about[x].small = small; }
    pthread_mutex_unlock(&dc_about_m);
    if (!ok) free(t);
    return ok;
}
/* The hot cues with their colours are in the .EXT, those of an older rekordbox only in the .DAT. 0 = the song is another one by now */
static int read_cues(const struct dc_song *s, int x, unsigned gen, int (*wait)(void), uint32_t *count)
{
    static const char *const FROM[] = { "EXT", "DAT" }; struct xd_cue c[XD_CUES]; char p[sizeof s->anlz]; size_t n, l = strlen(s->anlz); int got = 0, ok = 1, nmem = 0; int32_t mem[DC_MEMS];
    *count = 0;
    for (int i = 0; i < 2 && (got <= 0 || !nmem); i++) {
        memcpy(p, s->anlz, l + 1); memcpy(p + l - 3, FROM[i], 4);
        uint8_t *f = slurp(p, 8u << 20, &n, x, gen, wait);
        if (f && !names_other(f, n, s->path)) { if (got <= 0 && xd_cues_read) got = xd_cues_read(f, (uint32_t)n, c); if (!nmem) nmem = dc_mem_read(f, (uint32_t)n, mem, DC_MEMS); if (!i) ok = read_tint(f, n, x, gen); }
        free(f);
    }
    if (!ok || (got <= 0 && !nmem)) return still(x, gen);
    pthread_mutex_lock(&dc_about_m);
    if ((ok = gen == dc_about[x].gen)) { memcpy(dc_about[x].mem, mem, (size_t)nmem * sizeof *mem); dc_about[x].nmem = nmem; for (int i = 0; got > 0 && i < XD_CUES; i++) if (!dc_about[x].cues[i].set && !(dc_about[x].gone >> i & 1)) dc_about[x].cues[i] = c[i]; cue_list(x); *count = dc_about[x].ncues; }          /* one the DJ has set meanwhile stays */
    pthread_mutex_unlock(&dc_about_m);
    return ok;
}
static void read_one(const struct dc_song *s, int x, unsigned gen, int (*wait)(void))
{
    char ext[sizeof s->anlz]; size_t n = 0, l = strlen(s->anlz), at; uint32_t nb = 0, nw = 0, norm = 0, nc = 0; int by = 0;
    uint8_t *f = l > 4 ? slurp(s->anlz, 2u << 20, &n, x, gen, wait) : NULL, *w = NULL; struct bm_beat *b = NULL;
    int ours = f && !memcmp(f, "PMAI", 4) && names(f, n, s->path);
    if (ours) b = beats_of(f, n, &nb, &by);
    if (b && xrr_gridlog_beats) xrr_gridlog_beats(2 + x, b, nb, by);
    free(f);
    if (b && !give(x, gen, b, nb, NULL, 0, 0)) return;
    if (ours && !read_cues(s, x, gen, wait, &nc)) return;
    if (ours) {
        memcpy(ext, s->anlz, l + 1); memcpy(ext + l - 3, "2EX", 4);              /* ANLZ0000.DAT: its .2EX has the coloured waveform */
        f = slurp(ext, 8u << 20, &n, x, gen, wait);
        if (f && !names_other(f, n, s->path) && !xz_anlz_section(f, n, "PWV7", 3, &at, &nw) && nw && (w = malloc((size_t)nw * 3))) {
            memcpy(w, f + at, (size_t)nw * 3); norm = xz_wave_normalization(w, nw, 0);
        }
        free(f);
        if (w && xrr_gridlog_bands) xrr_gridlog_bands(2 + x, w, nw);
        if (w && !give(x, gen, NULL, 0, w, nw, norm)) return;
    }
    xrr_log("DECKC song: %u beats, %u hot cues, %u waveform columns%s", (unsigned)nb, (unsigned)nc, w ? (unsigned)nw : 0u, ours ? "" : l > 4 ? "; its analysis could not be read, or is another song's" : "; the library names no analysis");
}
static void *reader(void *arg)
{
    static struct dc_song s;             /* one reader at a time */
    (void)arg;
    xrr_thread_tag("deckc_rd", "xrr-deckc-rd"); xrr_thread_set_affinity(1ul << XD_CORE);
    xrr_thread_io_low();
    for (;;) {
        pthread_mutex_lock(&dc_about_m);
        int x = 0; while (x < DC_SONGS - 1 && !J[x].wanted) x++;
        int go = J[x].wanted; unsigned gen = dc_about[x].gen; int (*wait)(void) = J[x].wait;
        if (go) { s = J[x].s; J[x].wanted = 0; g_reads = x; } else g_runs = 0;
        pthread_mutex_unlock(&dc_about_m);
        if (!go) return NULL;
        read_one(&s, x, gen, wait);
    }
}
void dc_waveform(int x, struct cdjv_deck *k, unsigned gen);     /* dc_show.c */
enum { HELD = 4 };                               /* beats, marks, bands, tint */
static struct { int on; void *old[HELD]; struct cdjv_cue hot[XD_CUES + DC_MEMS + 1]; } P[DC_SONGS];               /* the painter's; under dc_about_m */
static void unpin(int x) { for (int i = 0; i < HELD; i++) { free(P[x].old[i]); P[x].old[i] = NULL; } P[x].on = 0; }
void dc_song_pin(int x, struct cdjv_deck *k)
{
    pthread_mutex_lock(&dc_about_m);
    unpin(x); dc_waveform(x, k, dc_about[x].gen);
    if (k->cues) { memcpy(P[x].hot, dc_about[x].hot, k->ncues * sizeof *P[x].hot); k->cues = P[x].hot; }
    P[x].on = 1;
    pthread_mutex_unlock(&dc_about_m);
}
void dc_song_unpin(void) { pthread_mutex_lock(&dc_about_m); for (int x = 0; x < DC_SONGS; x++) unpin(x); pthread_mutex_unlock(&dc_about_m); }
static void forget(int x)                 /* dc_about_m is held */
{
    void *p[HELD] = { dc_about[x].beats, dc_about[x].marks, dc_about[x].bands, dc_about[x].tint };
    if (P[x].on) { memcpy(P[x].old, p, sizeof p); P[x].on = 0; }                      /* this song is being drawn: unpin lets go of it. The next one is not */
    else for (int i = 0; i < HELD; i++) free(p[i]);
    unsigned gen = dc_about[x].gen + 1, turn = dc_about[x].cue_turn;
    memset(&dc_about[x], 0, sizeof dc_about[x]); dc_about[x].gen = gen; dc_about[x].cue_turn = turn;
}
int dc_song_reading(int x) { pthread_mutex_lock(&dc_about_m); int y = J[x].wanted || (g_runs && g_reads == x); pthread_mutex_unlock(&dc_about_m); return y; }
void dc_song_drop(int x) { pthread_mutex_lock(&dc_about_m); forget(x); J[x].wanted = 0; pthread_mutex_unlock(&dc_about_m); }
void dc_song_read(int x, const struct dc_song *s, int (*wait)(void))
{
    pthread_mutex_lock(&dc_about_m);
    forget(x); J[x].s = *s; J[x].wait = wait; J[x].wanted = 1;
    int start = !g_runs;
    if (start) { g_runs = 1; g_reads = x; }
    pthread_mutex_unlock(&dc_about_m);
    if (!start) return;
    pthread_t t; pthread_attr_t a;
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    if (pthread_create(&t, &a, reader, NULL)) { pthread_mutex_lock(&dc_about_m); g_runs = J[x].wanted = 0; pthread_mutex_unlock(&dc_about_m); xrr_log("DECKC no thread to read beats and waveform"); }
    pthread_attr_destroy(&a);
}
static int beat(void *c, uint32_t i, struct bm_beat *o) { const int x = c != NULL; if (i >= G[x].n) return -1; *o = G[x].b[i]; return 0; }
/* Not to be waited for: somebody who has little time of the processor may have it. The number of the song is only changed by the one who asks */
int dc_song_grid(int x, struct bm_grid *g)
{
    for (int n = 0; pthread_mutex_trylock(&dc_about_m); n++) { if (n == 3) return dc_about[x].gen == G[x].gen ? (int)G[x].n : 0; usleep(500); }
    if (dc_about[x].gen != G[x].gen || dc_about[x].nbeats != G[x].n) {
        free(G[x].b); G[x].n = 0; G[x].gen = dc_about[x].gen;
        G[x].b = dc_about[x].nbeats ? malloc(dc_about[x].nbeats * sizeof *G[x].b) : NULL;
        if (G[x].b) { G[x].n = dc_about[x].nbeats; memcpy(G[x].b, dc_about[x].beats, G[x].n * sizeof *G[x].b); }
        *g = (struct bm_grid){ .read = beat, .ctx = x ? (void *)G : NULL, .n = G[x].n };
    }
    pthread_mutex_unlock(&dc_about_m);
    return (int)G[x].n;
}
