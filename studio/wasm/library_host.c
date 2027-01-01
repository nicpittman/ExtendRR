/* library_host.c -- ExtendRR Studio: the sticks. ExtendRR' browse.c, browser.c,
 * probe.c and wave.c run unchanged; this file answers what they ask of a
 * stick: which exports are there (platform/media.h), what export.pdb holds
 * (XZ Mods' pdb.h), each track's analysis and which tracks have stems.
 *
 * JavaScript describes each stick once, before boot (sim/library.js):
 *   studio_lib_begin(kind)                              2 = USB1, 3 = USB2
 *   studio_lib_track(id, bpm_x100, secs, rating, color), then for its texts:
 *     write UTF-8 to studio_lib_str(), studio_lib_track_text(field)
 *     (0 title, 1 artist, 2 album, 3 genre, 4 key, 5 path, 6 label, 7 comment, 8 the day it was added, "2026-03-14")
 *   studio_lib_track_more(year, plays)                  of the same track
 *   studio_lib_playlist(id, parent, order, folder)      named by studio_lib_str()
 *   studio_lib_entry(playlist, track, order), studio_lib_stem(track)
 * All of it is Studio's own sample data: no rekordbox file is read.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#include "../../source/src/platform/media.h"
#include "deck3_host.h"
#include "ui/layered_wave.h"
#include "ui/layered_wave_source.h"
/* XZ Mods' pdb reader (MIT) is used for its sort order only (index_compare):
 * its public functions, which parse a file, are answered below instead. */
#define pdb_open xz_pdb_open
#define pdb_each_track xz_pdb_each_track
#define pdb_each_playlist xz_pdb_each_playlist
#define pdb_each_history xz_pdb_each_history
#define pdb_playlist_entries xz_pdb_playlist_entries
#define pdb_each_entry xz_pdb_each_entry
#define pdb_build_index xz_pdb_build_index
#define pdb_search xz_pdb_search
#define pdb_mark xz_pdb_mark
#define pdb_reset xz_pdb_reset
#define pdb_memory_used xz_pdb_memory_used
#define pdb_get_stats xz_pdb_get_stats
#include "pdb/pdb.c"
#undef pdb_open
#undef pdb_each_track
#undef pdb_each_playlist
#undef pdb_each_history
#undef pdb_playlist_entries
#undef pdb_each_entry
#undef pdb_build_index
#undef pdb_search
#undef pdb_mark
#undef pdb_reset
#undef pdb_memory_used
#undef pdb_get_stats

#define N_TRACKS 1200
#define N_LISTS 64
#define N_ENTRIES 4096
enum { TITLE, ARTIST, ALBUM, GENRE, KEY, PATH, LABEL, COMMENT, ADDED, N_TEXT };
typedef struct { uint32_t id, bpm_x100; int secs, rating, color, stems, year, plays; uint32_t artist; uint8_t wave, bright, drive; const char *text[N_TEXT]; } track;      /* artist: its number, once pdb_open has counted; wave: there is a small waveform, made up from the next two */
typedef struct { uint32_t id, parent, order; int folder; const char *name; } list;
typedef struct { uint32_t list, track, order; } entry;
static struct stick { int there; track t[N_TRACKS]; list l[N_LISTS]; entry e[N_ENTRIES]; uint32_t nt, nl, ne; } g_stick[2];
static struct stick *g_to;                         /* being described */
static char g_text[1024], g_pool[262144];
static size_t g_pooled;

static const char *keep(void)
{
    size_t n = strlen(g_text) + 1;
    if (g_pooled + n > sizeof g_pool) return "";
    char *at = g_pool + g_pooled;
    memcpy(at, g_text, n);
    g_pooled += n;
    return at;
}
EXPORT(studio_lib_str) char *studio_lib_str(void) { g_text[sizeof g_text - 1] = 0; return g_text; }
EXPORT(studio_lib_str_cap) unsigned studio_lib_str_cap(void) { return sizeof g_text; }
EXPORT(studio_lib_begin) int studio_lib_begin(int kind)
{
    if (kind != 2 && kind != 3) return -1;
    g_to = &g_stick[kind - 2];
    memset(g_to, 0, sizeof *g_to);
    g_to->there = 1;
    return 0;
}
EXPORT(studio_lib_track) int studio_lib_track(uint32_t id, uint32_t bpm_x100, int secs, int rating, int color)
{
    if (!g_to || g_to->nt == N_TRACKS) return -1;
    g_to->t[g_to->nt] = (track){ id, bpm_x100, secs, rating, color, 0, 0, 0, 0, 0, 0, 0, { "", "", "", "", "", "", "", "", "" } };
    return (int)g_to->nt++;
}
EXPORT(studio_lib_track_text) int studio_lib_track_text(int field)
{
    if (!g_to || !g_to->nt || field < 0 || field >= N_TEXT) return -1;
    g_to->t[g_to->nt - 1].text[field] = keep();
    return 0;
}
EXPORT(studio_lib_track_more) int studio_lib_track_more(int year, int plays)
{
    if (!g_to || !g_to->nt) return -1;
    g_to->t[g_to->nt - 1].year = year; g_to->t[g_to->nt - 1].plays = plays;
    return 0;
}
/* a small waveform (PWAV) for this track, also on no deck: how bright and how driving, 0 .. 255. Without it a track has one only on a deck */
EXPORT(studio_lib_track_wave) int studio_lib_track_wave(int bright, int drive)
{
    if (!g_to || !g_to->nt) return -1;
    track *t = &g_to->t[g_to->nt - 1]; t->wave = 1; t->bright = (uint8_t)bright; t->drive = (uint8_t)drive;
    return 0;
}
EXPORT(studio_lib_playlist) int studio_lib_playlist(uint32_t id, uint32_t parent, uint32_t order, int folder)
{
    if (!g_to || g_to->nl == N_LISTS) return -1;
    g_to->l[g_to->nl++] = (list){ id, parent, order, !!folder, keep() };
    return 0;
}
EXPORT(studio_lib_entry) int studio_lib_entry(uint32_t playlist, uint32_t id, uint32_t order)
{
    if (!g_to || g_to->ne == N_ENTRIES) return -1;
    g_to->e[g_to->ne++] = (entry){ playlist, id, order };
    return 0;
}
EXPORT(studio_lib_stem) int studio_lib_stem(uint32_t id)
{
    for (uint32_t i = 0; g_to && i < g_to->nt; i++) if (g_to->t[i].id == id) g_to->t[i].stems = 1;
    return 0;
}
/* The stick goes out or in (browse.c notices at its next scan, within a second). */
EXPORT(studio_lib_present) void studio_lib_present(int kind, int there) { if (kind == 2 || kind == 3) g_stick[kind - 2].there = there && g_stick[kind - 2].nt; }

static const track *find(int kind, uint32_t id)
{
    if (kind != 2 && kind != 3) return NULL;
    for (uint32_t i = 0; i < g_stick[kind - 2].nt; i++) if (g_stick[kind - 2].t[i].id == id) return &g_stick[kind - 2].t[i];
    return NULL;
}

/* The stock song list, as upnext_stock.c reads it: UTF-16 rows on the screen and the browse server's rows with ids.
 * All titles and ids come from the made-up stick above. Nothing of ExtendRR's picker is implemented here. */
static uint8_t g_list_state[DBS_LEVELS * 0x14cc + 62300 + 64];
static void utf16(uint8_t *out, const char *text)
{
    unsigned n = 0;
    while (*text && n < DBS_TEXT_MAX) {
        unsigned c = (unsigned char)*text++; int k = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        if (k) c &= 0x3f >> k; while (k--) c = c << 6 | (*text++ & 63);
        if (c > 0xffff) { const unsigned hi = 0xd800 + ((c - 0x10000) >> 10), lo = 0xdc00 + ((c - 0x10000) & 0x3ff);
                          out[2 * n] = (uint8_t)hi; out[2 * n + 1] = (uint8_t)(hi >> 8); n++;
                          out[2 * n] = (uint8_t)lo; out[2 * n + 1] = (uint8_t)(lo >> 8); n++; continue; }
        out[2 * n] = (uint8_t)c; out[2 * n + 1] = (uint8_t)(c >> 8); n++;
    }
    out[2 * n] = out[2 * n + 1] = 0;
}
void sim_stock_list(int rows, int device, int cursor, int top)
{
    if (device != 2 && device != 3) return;
    const struct stick *s = &g_stick[device - 2];
    const int count = (int)s->nt - top < rows ? (int)s->nt - top : rows;
    if (count < 0 || top < 0 || top >= (int)s->nt || cursor < 0 || cursor >= count) return;
    uint8_t *screen = (uint8_t *)(uintptr_t)UI_BROWSE;
    memset(screen, 0, 0x1354);
    memset((void *)(uintptr_t)UIB_LINES, 0, UIB_LIST_STRIDE);
    POKE(UI_BROWSE, UIB_MODE_LIST); POKE(UI_BROWSE + UIB_DEVICE, device == 2 ? 3 : 2);
    POKE(UI_BROWSE + UIB_CURSOR, (uint32_t)cursor); POKE(UI_BROWSE + UIB_DEPTH_LIST, 3);
    for (int i = 0; i < count; i++) {
        uint8_t *line = (uint8_t *)(uintptr_t)UIB_LINES + (uint32_t)(i + 1) * UIB_LINE_STRIDE;
        line[UIB_LINE_FLAGS] = UIB_LINE_TRACK;
        const char *title = top + i ? s->t[top + i].text[TITLE] : "Copper Sky";    /* a non-stems first row, as the earlier empty stock model implied */
        line[UIB_LINE_LEN] = (uint8_t)(strlen(title) > 255 ? 255 : strlen(title));
        utf16(line + UIB_LINE_TEXT, title);
    }
    memset(g_list_state, 0, sizeof g_list_state);
    uint32_t *const state = (uint32_t *)(void *)g_list_state;
    state[0] = UIB_MODE_LIST; state[1] = 2;
    uint8_t *server = (uint8_t *)g_list_state + DBS_ROWS(2);
    POKE((uintptr_t)server, (uint32_t)count);
    for (int i = 0; i < count; i++) {
        uint8_t *row = server + 4 + (uint32_t)i * DBS_ROW_STRIDE;
        POKE((uintptr_t)row, s->t[top + i].id == 101 ? 102u : s->t[top + i].id);       /* the first validated row has no stems badge, as the stock fixture had none */
        row[4] = 4; row[5] = 0;
        utf16(row + DBS_ROW_TEXT, top + i ? s->t[top + i].text[TITLE] : "Copper Sky");
    }
    POKE(DBS_STATE, (uint32_t)(uintptr_t)g_list_state);
}
const char *sim_track_key(int kind, uint32_t id) { const track *t = find(kind, id); return t ? t->text[KEY] : ""; }
int sim_track_stems(int kind, uint32_t id) { const track *t = find(kind, id); return t && t->stems; }
static void mount(int kind, char *out, size_t n) { snprintf(out, n, "/media/usb%d/sample", kind - 1); }
int sim_track_path(int kind, uint32_t id, char *out, size_t n)
{
    const track *t = find(kind, id);
    char dir[64];
    if (!t) { out[0] = 0; return -1; }
    mount(kind, dir, sizeof dir);
    snprintf(out, n, "%s%s%s", dir, t->text[PATH][0] == '/' ? "" : "/", t->text[PATH]);
    return 0;
}

/* ------------------------- platform/media.c's scan -------------------------- */
int rrp_media_kind(const char *dir) { return !strncmp(dir, "/media/usb1", 11) ? 2 : !strncmp(dir, "/media/usb2", 11) ? 3 : 0; }
const char *rrp_media_root(void) { return "/media"; }
int rrp_media_state(int kind) { return (kind == 2 || kind == 3) && g_stick[kind - 2].there ? RRP_STICK_LIBRARY : RRP_STICK_NONE; }
int rrp_fst_same(const struct rrp_fst *a, const struct rrp_fst *b) { return a->size == b->size && a->ino == b->ino; }
/* export.pdb as the file the reader opens: one byte, its stick's number (the rows are above). */
static const char *const EXPORTS[2] = { "/media/usb1/sample/PIONEER/rekordbox/export.pdb", "/media/usb2/sample/PIONEER/rekordbox/export.pdb" };
static void third(int kind, uint32_t id);
int rrp_file_stat(const char *path, struct rrp_fst *o)
{
    for (int k = 0; k < 2; k++) if (g_stick[k].there && !strcmp(path, EXPORTS[k])) { *o = (struct rrp_fst){ 1, (uint64_t)k + 1, 1, 1 }; return 0; }
    const uint8_t *data; size_t n; uint32_t id = 0; int kind = rrp_media_kind(path); const char *at = strstr(path, "/STUDIO/");
    if (!kind || !at) return -1;                 /* a track's analysis: who asks for its size is about to read it, also of a track on no deck */
    for (at += 8; *at && *at != '/'; at++) id = id << 4 | (uint32_t)(*at <= '9' ? *at - '0' : *at - 'a' + 10);
    if (g_stick[kind - 2].there && find(kind, id)) third(kind, id);
    if (sim_stick_file(path, &data, &n)) return -1;
    *o = (struct rrp_fst){ 1, id, 1, 1 }; o->size = n;
    return 0;
}
void rrp_media_scan(const rrp_media_client *c)
{
    static struct rrp_export found[2];
    int n = 0;
    for (int k = 0; k < 2; k++) {
        if (!g_stick[k].there) continue;
        mount(k + 2, found[n].dir, sizeof found[n].dir);
        snprintf(found[n].file, sizeof found[n].file, "%s", EXPORTS[k]);
        rrp_file_stat(found[n].file, &found[n].st);
        n++;
    }
    c->found(found, n);
    for (int i = 0; i < n; i++) {
        int changed = 0;
        if (!c->current(found[i].file, &found[i].st)) c->load(found[i].dir, found[i].file, &found[i].st, &changed);
    }
}
int stm_index_ids(const char *dir, uint32_t **ids, uint32_t *n);
int stm_index_ids(const char *dir, uint32_t **ids, uint32_t *n)         /* the songs with stems of that stick, sorted ids */
{
    int kind = rrp_media_kind(dir);
    *ids = NULL; *n = 0;
    if (!kind) return 0;
    const struct stick *s = &g_stick[kind - 2];
    uint32_t *out = malloc(s->nt * sizeof *out + 4), count = 0;
    if (!out) return -1;
    for (uint32_t i = 0; i < s->nt; i++) {
        if (!s->t[i].stems) continue;
        uint32_t at = count++;
        for (; at && out[at - 1] > s->t[i].id; at--) out[at] = out[at - 1];
        out[at] = s->t[i].id;
    }
    *ids = out; *n = count;
    return 1;
}

/* ------------------------------ the pdb reader ------------------------------- */
static struct stick *g_db;                         /* the open export; browse.c reads one at a time */
static pdb_index_entry g_index[N_TRACKS];
static pdb_entry g_rows[N_ENTRIES];
static pdb_text text(const char *s) { return (pdb_text){ s, strlen(s) }; }
static const char *analysis(const track *t)
{
    static char path[64];
    snprintf(path, sizeof path, "/PIONEER/USBANLZ/STUDIO/%08x/ANLZ0000.DAT", t->id);
    return path;
}
static void artists(struct stick *s);
int pdb_open(pdb **out, pdb_read_fn read, void *user, uint64_t size, void *arena, size_t arena_size)
{
    (void)size; (void)arena_size;
    char which = 0;
    if (read(user, 0, &which, 1) || which < '1' || which > '2') return PDB_EFORMAT;
    g_db = &g_stick[which - '1']; artists(g_db);
    *out = arena;
    return PDB_OK;
}
/* Artist ids: each new artist text gets the next one, an empty artist gets 0. */
static void artists(struct stick *s)
{
    uint32_t next = 0;
    for (uint32_t j = 0; j < s->nt; j++) {
        const char *name = s->t[j].text[ARTIST]; uint32_t k = 0;
        while (k < j && strcmp(s->t[k].text[ARTIST], name)) k++;
        s->t[j].artist = !name[0] ? 0 : k < j ? s->t[k].artist : ++next;
    }
}
static uint32_t artist_id(uint32_t i) { return g_db->t[i].artist; }
int pdb_each_track(pdb *db, pdb_track_fn fn, void *user)
{
    (void)db;
    for (uint32_t i = 0; i < g_db->nt; i++) {
        const track *t = &g_db->t[i];
        pdb_track row;
        memset(&row, 0, sizeof row);
        row.id = t->id; row.artist_id = artist_id(i); row.bpm_x100 = t->bpm_x100; row.duration_seconds = (uint16_t)t->secs;
        row.rating = (uint8_t)t->rating; row.color_id = (uint8_t)t->color; row.sample_rate = 44100;
        row.title = text(t->text[TITLE]); row.artist = text(t->text[ARTIST]); row.album = text(t->text[ALBUM]);
        row.genre = text(t->text[GENRE]); row.key = text(t->text[KEY]); row.file_path = text(t->text[PATH]);
        row.label = text(t->text[LABEL]); row.comment = text(t->text[COMMENT]); row.date_added = text(t->text[ADDED]); row.color = row.artwork_path = text("");
        row.year = (uint16_t)t->year; row.play_count = (uint16_t)t->plays;
        row.analyze_path = text(analysis(t));
        if (fn(user, &row)) return PDB_STOP;
    }
    return PDB_OK;
}
int pdb_each_playlist(pdb *db, pdb_playlist_fn fn, void *user)
{
    (void)db;
    for (uint32_t i = 0; i < g_db->nl; i++) {
        const list *l = &g_db->l[i];
        pdb_playlist row = { l->id, l->parent, l->order, l->folder, text(l->name) };
        if (fn(user, &row)) return PDB_STOP;
    }
    return PDB_OK;
}
/* Made up, so that the browser has HISTORY to show: two lists on a stick of four or more tracks, 1 = its first
 * half in order, 2 = every other track, from the last one back. */
int pdb_each_history(pdb *db, pdb_playlist_fn fn, void *user)
{
    (void)db;
    for (uint32_t i = 1; i <= 2 && g_db->nt >= 4; i++) {
        pdb_playlist row; memset(&row, 0, sizeof row);
        row.id = i; row.name = text(i == 1 ? "HISTORY 001" : "HISTORY 002");
        if (fn(user, &row)) return PDB_STOP;
    }
    return PDB_OK;
}
int pdb_playlist_entries(pdb *db, uint32_t id, int history, const pdb_entry **entries, size_t *count)
{
    (void)db;
    *count = 0; *entries = g_rows;
    for (uint32_t i = 0; !history && i < g_db->ne; i++) if (g_db->e[i].list == id) g_rows[(*count)++] = (pdb_entry){ g_db->e[i].track, g_db->e[i].order };
    return PDB_OK;
}
int pdb_each_entry(pdb *db, int history, pdb_entry_fn fn, void *user)
{
    (void)db;
    for (uint32_t i = 0; !history && i < g_db->ne; i++) {
        pdb_entry row = { g_db->e[i].track, g_db->e[i].order };
        if (fn(user, g_db->e[i].list, &row)) return PDB_STOP;
    }
    for (uint32_t i = 0; history && g_db->nt >= 4 && i < g_db->nt / 2; i++) {
        pdb_entry one = { g_db->t[i].id, i + 1 }, two = { g_db->t[g_db->nt - 1 - 2 * i].id, i + 1 };
        if (fn(user, 1, &one) || fn(user, 2, &two)) return PDB_STOP;
    }
    return PDB_OK;
}
int pdb_build_index(pdb *db, pdb_category category, pdb_index *out)
{
    (void)db;
    for (uint32_t i = 0; i < g_db->nt; i++) {
        const track *t = &g_db->t[i];
        g_index[i] = (pdb_index_entry){ t->id, category == PDB_ARTIST ? artist_id(i) : t->id, text(t->text[category == PDB_ARTIST ? ARTIST : TITLE]), text(t->text[TITLE]) };
    }
    qsort(g_index, g_db->nt, sizeof *g_index, index_compare);
    *out = (pdb_index){ g_index, g_db->nt };
    return PDB_OK;
}
size_t pdb_mark(const pdb *db) { (void)db; return 0; }
int pdb_reset(pdb *db, size_t mark) { (void)db; (void)mark; return PDB_OK; }
size_t pdb_memory_used(const pdb *db) { (void)db; return 0; }
pdb_stats pdb_get_stats(const pdb *db) { (void)db; return (pdb_stats){ 0, 0, 0, 0 }; }

/* ------------------------ analysis files (3-band data) ------------------------ */
/* JavaScript gives each loaded deck's analysis: count entries of 3 bytes (low,
 * mid, high), like PWV7. The third place is for a track on neither deck whose files
 * somebody asks for (Deck 3): third() fetches them. */
enum { THIRD = 2, PLACES = 3 };
static struct { uint8_t *bands; uint32_t count, capacity, id; int kind; } g_wave[PLACES];
static struct { int kind; uint32_t id; struct xd_cue c[XD_CUES]; } g_third;
IMPORT(track_analysis) void js_track_analysis(int kind, uint32_t id);
EXPORT(studio_wave_bands) uint8_t *studio_wave_bands(int d, uint32_t count)
{
    if (d < 0 || d >= PLACES) return NULL;
    g_wave[d].count = 0;
    if (count > g_wave[d].capacity) {
        free(g_wave[d].bands);
        g_wave[d].bands = malloc((size_t)count * 3);
        g_wave[d].capacity = g_wave[d].bands ? count : 0;
    }
    return g_wave[d].bands;
}
EXPORT(studio_wave_ready) void studio_wave_ready(int d, uint32_t count)      /* for the track now on deck d */
{
    if (d < 0 || d >= PLACES || count > g_wave[d].capacity) return;
    g_wave[d].count = count; g_wave[d].kind = d == THIRD ? g_third.kind : sim_decks[d].kind; g_wave[d].id = d == THIRD ? g_third.id : sim_decks[d].id;
}
const uint8_t *sim_wave(int d, uint32_t *count) { *count = g_wave[d].count; return g_wave[d].bands; }
static int wave_of(int kind, uint32_t id) { for (int d = 0; d < PLACES; d++) if (g_wave[d].count && g_wave[d].kind == kind && g_wave[d].id == id) return d; return -1; }

/* A track's .DAT (path, beat grid) and .EXT (path, phrases), laid out as rekordbox does it. The grid and the phrases are those
 * of the track on a deck, from JavaScript with its waveform; a track on no deck has only its path. */
enum { MAX_BEATS = 4000, MAX_PHRASES = 64 };
static struct { uint32_t beats, n, end; double first_ms, beat_ms; struct { uint32_t beat, kind; } p[MAX_PHRASES]; } g_grid[PLACES];
EXPORT(studio_wave_grid) void studio_wave_grid(int d, uint32_t beats, double first_ms, double beat_ms)
{
    if (d < 0 || d >= PLACES) return;
    memset(&g_grid[d], 0, sizeof g_grid[d]);
    g_grid[d].beats = beats < MAX_BEATS ? beats : MAX_BEATS; g_grid[d].first_ms = first_ms; g_grid[d].beat_ms = beat_ms;
}
EXPORT(studio_wave_phrase) void studio_wave_phrase(int d, uint32_t beat, uint32_t kind)      /* in order, from beat 0; kind 0 = where the last one ends */
{
    if (d < 0 || d >= PLACES) return;
    if (!kind) { g_grid[d].end = beat; return; }
    if (g_grid[d].n == MAX_PHRASES) return;
    g_grid[d].p[g_grid[d].n].beat = beat; g_grid[d].p[g_grid[d].n++].kind = kind;
}
/* A hot cue of the track in the third place, with its colour */
EXPORT(studio_wave_cue) void studio_wave_cue(int n, double ms, int rgb)
{
    if (n >= 0 && n < XD_CUES) g_third.c[n] = (struct xd_cue){ .at = (int32_t)(ms * (XD_RATE / 1000.) + 0.5), .set = 1, .rgb = { (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb } };
}
static void third(int kind, uint32_t id)
{
    if (g_wave[THIRD].count && g_third.kind == kind && g_third.id == id) return;
    memset(&g_third, 0, sizeof g_third); g_third.kind = kind; g_third.id = id; g_wave[THIRD].count = 0;
    js_track_analysis(kind, id);
}
int sim_third_cues(struct xd_cue c[XD_CUES]) { int n = 0; memcpy(c, g_third.c, sizeof g_third.c); for (int i = 0; i < XD_CUES; i++) n += c[i].set; return n; }
const uint8_t *sim_third_wave(int kind, uint32_t id, uint32_t *count, uint32_t *most)
{
    static uint32_t all, all_of; static int all_kind;
    *count = 0; *most = 1;
    if (!id || !find(kind, id)) return NULL;
    third(kind, id);
    if (!(*count = g_wave[THIRD].count)) return NULL;
    if (all_kind != kind || all_of != id) { all_kind = kind; all_of = id; all = xz_wave_normalization(g_wave[THIRD].bands, *count, 0); }
    *most = all;
    return g_wave[THIRD].bands;
}
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void w32(uint8_t *p, uint32_t v) { w16(p, v >> 16); w16(p + 2, v); }
static uint8_t *tag(uint8_t *p, const char *name, uint32_t head, uint32_t total) { memset(p, 0, total); memcpy(p, name, 4); w32(p + 4, head); w32(p + 8, total); return p; }
/* The small waveform (PWAV: 400 columns, height and brightness) and its colours (PWV4: 1,200 of 6 bytes, the last three red, green, blue), from the
 * bands (mid, high, low) of the big one. As mods/browse/preview.c reads them */
#define SMALL_MOST (20 + 400 + 24 + 7200)
static uint32_t small_wave(uint8_t *f, int d, int ext)
{
    const uint32_t cols = ext ? 1200 : 400, n = d < 0 ? 0 : g_wave[d].count;
    if (n < 2) return 0;
    uint8_t *p = ext ? tag(f, "PWV4", 24, 24 + 6 * cols) : tag(f, "PWAV", 20, 20 + cols);
    w32(p + 12, ext ? 6 : cols); w32(p + 16, ext ? cols : 0x00100000);
    for (uint32_t c = 0; c < cols; c++) {
        uint32_t at = (uint32_t)((uint64_t)c * n / cols), end = (uint32_t)((uint64_t)(c + 1) * n / cols), v[3] = { 0, 0, 0 };
        do for (int k = 0; k < 3; k++) if (g_wave[d].bands[at * 3 + (uint32_t)k] > v[k]) v[k] = g_wave[d].bands[at * 3 + (uint32_t)k]; while (++at < end);
        const uint32_t top = v[2] > v[0] ? v[2] > v[1] ? v[2] : v[1] : v[0] > v[1] ? v[0] : v[1];
        if (ext) { uint8_t *e = p + 24 + 6 * c; e[0] = e[1] = e[2] = (uint8_t)(top / 2); e[3] = (uint8_t)(v[2] / 2); e[4] = (uint8_t)(v[0] / 2); e[5] = (uint8_t)(v[1] / 2); }
        else p[20 + c] = (uint8_t)((v[1] >> 5) << 5 | (top >> 3 > 31 ? 31 : top >> 3));
    }
    return ext ? 24 + 6 * cols : 20 + cols;
}
static size_t anlz_file(uint8_t *f, const track *t, int d, int ext)
{
    static const uint8_t MASK[19] = { 0xcb, 0xe1, 0xee, 0xfa, 0xe5, 0xee, 0xad, 0xee, 0xe9, 0xd2, 0xe9, 0xeb, 0xe1, 0xe9, 0xf3, 0xe8, 0xe9, 0xf4, 0xe1 };
    const char *s = t->text[PATH]; uint32_t l = (uint32_t)strlen(s) + 1, at = 28, n;
    uint8_t *p = tag(f + at, "PPTH", 16, 16 + 2 * l);
    w32(p + 12, 2 * l); for (uint32_t i = 0; i < l; i++) p[17 + 2 * i] = (uint8_t)s[i];      /* a byte each, also of UTF-8: read back below */
    at += 16 + 2 * l;
    if (!ext && t->wave) {                       /* 400 columns: height, and three bits of white */
        p = tag(f + at, "PWAV", 20, 420); w32(p + 12, 400); w32(p + 16, 0x00010000);
        for (uint32_t i = 0; i < 400; i++) { const int full = (int)((i / 3 * 97u + t->id * 31) % 255) < t->drive + 20; p[20 + i] = (uint8_t)((full ? 22 + i * 7 % 6 : 4 + i * 5 % 5) | (t->bright * 7 + 127) / 255 << 5); }
        at += 420;
    }
    if (!ext && d >= 0 && (n = g_grid[d].beats)) {
        p = tag(f + at, "PQTZ", 24, 24 + 8 * n); w32(p + 20, n);
        for (uint32_t i = 0; i < n; i++) { w16(p + 24 + 8 * i, i % 4 + 1); w16(p + 26 + 8 * i, t->bpm_x100); w32(p + 28 + 8 * i, (uint32_t)(g_grid[d].first_ms + g_grid[d].beat_ms * i + 0.5)); }
        at += 24 + 8 * n;
    }
    if (ext && d >= 0 && (n = g_grid[d].n)) {
        p = tag(f + at, "PSSI", 32, 32 + 24 * n); w32(p + 12, 24); w16(p + 16, n); w16(p + 18, 1); w16(p + 26, g_grid[d].end + 1);
        for (uint32_t i = 0; i < n; i++) { uint8_t *e = p + 32 + 24 * i; w16(e, i + 1); w16(e + 2, g_grid[d].p[i].beat + 1); w16(e + 4, g_grid[d].p[i].kind); }
        for (uint32_t i = 18; i < 32 + 24 * n; i++) p[i] ^= (uint8_t)(MASK[(i - 18) % 19] + n);
        at += 32 + 24 * n;
    }
    if (ext && d == THIRD) {                     /* PCO2 with a PCP2 for each hot cue, as mods/decks/xd_cues.c reads them */
        n = 0;
        for (int i = 0; i < XD_CUES; i++) {
            if (!g_third.c[i].set) continue;
            p = tag(f + at + 20 + 48 * n++, "PCP2", 16, 48);
            w32(p + 12, (uint32_t)i + 1); p[16] = 1; w32(p + 20, (uint32_t)(g_third.c[i].at / (XD_RATE / 1000.) + 0.5)); memcpy(p + 45, g_third.c[i].rgb, 3);
        }
        uint32_t all = 20 + 48 * n; memset(f + at, 0, 20); memcpy(f + at, "PCO2", 4); w32(f + at + 4, 20); w32(f + at + 8, all); w32(f + at + 12, 1); w16(f + at + 16, n);
        at += all;
    }
    at += small_wave(f + at, d, ext);
    memset(f, 0, 28); memcpy(f, "PMAI", 4); w32(f + 4, 28); w32(f + 8, at);
    return at;
}

/* Files on a stick, for host.c's open(): export.pdb, ANLZ0000.DAT and .EXT (above) and ANLZ0000.2EX (only the 3-band
 * entries). */
int sim_stick_file(const char *path, const uint8_t **data, size_t *n)
{
    int kind = rrp_media_kind(path);
    const char *at = strstr(path, "/STUDIO/");
    if (!kind || !g_stick[kind - 2].there) return -1;
    if (!strcmp(path, EXPORTS[kind - 2])) { *data = (const uint8_t *)(kind == 2 ? "1" : "2"); *n = 1; return 0; }
    if (!at) return -1;
    uint32_t id = 0;
    for (at += 8; *at && *at != '/'; at++) id = id << 4 | (uint32_t)(*at <= '9' ? *at - '0' : *at - 'a' + 10);
    const track *t = find(kind, id);
    if (!t) return -1;
    int d = wave_of(kind, id), ext = !strcmp(at, "/ANLZ0000.EXT");
    if (g_wave[THIRD].count && g_third.kind == kind && g_third.id == id) d = THIRD;      /* the same song, and this place knows its hot cues */
    if (ext || !strcmp(at, "/ANLZ0000.DAT")) {
        static uint8_t f[2][28 + 16 + 2 * sizeof g_text + 24 + 8 * MAX_BEATS + SMALL_MOST + 420];
        *data = f[ext]; *n = anlz_file(f[ext], t, d, ext);
        return 0;
    }
    if (d < 0 || strcmp(at, "/ANLZ0000.2EX")) return -1;
    *data = g_wave[d].bands; *n = (size_t)g_wave[d].count * 3;
    return 0;
}
void (*xz_wave_index_step)(void);                  /* no index is built here, so it is never called */
int xz_anlz_track_path(const uint8_t *file, size_t n, char *out, size_t capacity)
{
    for (size_t at = n >= 12 && !memcmp(file, "PMAI", 4) ? be32(file + 4) : n; n > 16 && at < n - 16; at += be32(file + at + 8)) {
        if (memcmp(file + at, "PPTH", 4)) { if (be32(file + at + 8) < 12) return -1; continue; }
        size_t l = be32(file + at + 12) / 2;
        if (l > capacity || at + 16 + 2 * l > n) return -1;
        for (size_t i = 0; i < l; i++) out[i] = (char)file[at + 17 + 2 * i];
        return 0;
    }
    return -1;
}
int xz_anlz_section(const uint8_t *file, size_t n, const char tag[4], uint32_t size, size_t *entries, uint32_t *count)
{
    (void)file; (void)tag;
    *entries = 0; *count = (uint32_t)(n / size);
    return 0;
}
uint32_t xz_wave_normalization(const uint8_t *b, uint32_t count, unsigned kind)
{
    uint32_t most = 1;
    (void)kind;
    for (uint32_t i = 0; i < count; i++) { uint32_t sum = (uint32_t)b[3 * i] + b[3 * i + 1] + b[3 * i + 2]; if (sum > most) most = sum; }
    return most;
}
int xz_wave_load_three_band(const char *path, struct xz_wave_load *out)     /* browse off: found by the track's path */
{
    char at[600];
    for (int d = 0; d < 2; d++) {
        if (!g_wave[d].count || sim_track_path(g_wave[d].kind, g_wave[d].id, at, sizeof at) || strcmp(at, path)) continue;
        out->bands = malloc((size_t)g_wave[d].count * 3);
        if (!out->bands) return -1;
        memcpy(out->bands, g_wave[d].bands, (size_t)g_wave[d].count * 3);
        out->count = g_wave[d].count; out->kind = XZ_LAYERED_THREE_BAND;
        out->normalization = xz_wave_normalization(out->bands, out->count, out->kind);
        return 0;
    }
    return -1;
}
void xz_wave_load_free(struct xz_wave_load *l) { free(l->bands); memset(l, 0, sizeof *l); }
int xz_wave_index_prepare(const char *root, size_t *entries) { (void)root; *entries = 0; return 1; }
void xz_wave_index_drop(const char *root) { (void)root; }
