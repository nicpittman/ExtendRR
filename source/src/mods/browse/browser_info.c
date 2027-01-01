/* browser_info.c -- ExtendRR: INFO in the MODS browser: the row under the cursor in full, beside the list.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A tap on INFO puts the panel on or off; it stays that way until power off, also while the browser is
 * closed. A song: title, artist, BPM, key, length, album, genre, stars, colour, comment and cover (cover.c), as rekordbox wrote them
 * to the stick, on BEST MATCHES why it fits, on HISTORY when it was first heard. Anything else: what it is and how much is in it. What is not
 * known is left out.
 *
 * What the list knows already comes from the list, so both always say the same (the key's notation, "~8A").
 * The rest is copied out of the library in one short hold of g_lib_mx whenever the cursor or the list
 * changes, and only from the library the list was made of: when that one was replaced since, its numbers may
 * mean other songs. Then the rest stays empty until the list is made again, at the browser's next tick.
 *
 * A view may show the song on a deck the same way: xrr_browser_deck_info.
 *
 * Its drawing: songinfo.c. Menu thread, but for xrr_browser_info_tap.
 */
#include <stddef.h>
#include "../../platform/bpm.h"
#include "browse_more.h"
#include "brw_look.h"
#include "places.h"

static volatile unsigned g_taps;                 /* INFO presses not looked at yet (any thread) */
static int g_on;                                 /* the panel is on */
static song_info I;
static struct { unsigned list, gen; int cur, src, asked, art; uint32_t id, ctx; long since; } g_of;     /* what I is about; ctx: the playlist in view */

static void art_now(void)                        /* song_art. A song shown now is made anew with the next look */
{
    char v[8]; songinfo_art = !xrr_cfg("song_art", v, sizeof v) ? 2 : !strcmp(v, "off") ? 0 : !strcmp(v, "small") ? 1 : 2;
}

int xrr_browser_info_tap(void) { __atomic_add_fetch(&g_taps, 1, __ATOMIC_RELEASE); return 1; }
int brw_info_shown(void) { return g_on; }
int brw_info_taken(void) { return (int)(__atomic_exchange_n(&g_taps, 0, __ATOMIC_ACQ_REL) % 2); }
void brw_info_switch(void) { g_on = !g_on; if (!g_on) { cover_drop(COVER_BROWSER); preview_drop(PREVIEW_BROWSER); } xrr_log("BRW_INFO %s", g_on ? "on" : "off"); }
/* On the song map there is no room beside the rows: there the panel is as wide as the screen, under the head */
int brw_info_full(uint16_t *px, const brw_now *b)
{
    if (!g_on || !b->info || b->load || b->pan) return 0;
    const ui_surface s = { px, BRW_W, BRW_H };
    songinfo_wide(&s, 0, 32, BRW_W, BRW_H - 32, b->info);
    ui_text_right(&s, BRW_W - UI_PAD, 36, &UI_S, "INFO: close", UI_GREY, UI_BLACK);
    return 1;
}

/* empty, but for its number; what it was about has no cover any more */
static void anew(song_info *i, int who)
{
    unsigned seq = i->seq + 1;
    cover_drop(who); if (who == COVER_BROWSER) preview_drop(PREVIEW_BROWSER);
    memset(i, 0, offsetof(song_info, px));
    i->seq = seq ? seq : 1;
}
/* its cover came in since */
static int cover_came(song_info *i, int who)
{
    if (!i->art || i->pic || !cover_get(who, i->art, i->px)) return 0;
    i->pic = 1; if (!++i->seq) i->seq = 1;
    return 1;
}
/* its small waveform; a deck has the big one, so only the list asks for it */
static int wave_came(song_info *i)
{
    if (i->strip != 1 || !preview_get(PREVIEW_BROWSER, i->wave, i->col)) return 0;
    i->strip = 2; if (!++i->seq) i->seq = 1;
    return 1;
}
int brw_info_cover(void) { return g_on && (cover_came(&I, COVER_BROWSER) | wave_came(&I)); }

static void put(char *o, size_t cap, const char *t) { snprintf(o, cap, "%s", t); }
static void line(song_info *i, const char *what, const char *u8)
{
    char *t = i->line[i->n].text;
    if (brw_font_text(t, sizeof i->line[0].text, u8, strlen(u8)) && t[strspn(t, " ")]) i->line[i->n++].what = what;
    else t[0] = 0;
}

static void number(song_info *i, uint32_t n, const char *one, const char *more)
{
    snprintf(i->num, sizeof i->num, "%u", (unsigned)n); i->unit = n == 1 ? one : more;
}

/* rekordbox's colours, by number; the names are its own */
static const struct { const char *name; uint16_t c; } COLOR[] = {
    { NULL, 0 }, { "PINK", UI_RGB(248, 112, 188) }, { "RED", UI_RGB(240, 40, 40) }, { "ORANGE", UI_RGB(255, 150, 20) }, { "YELLOW", UI_RGB(240, 220, 40) },
    { "GREEN", UI_RGB(50, 210, 60) }, { "AQUA", UI_RGB(60, 210, 230) }, { "BLUE", UI_RGB(50, 100, 255) }, { "PURPLE", UI_RGB(160, 80, 240) },
};

const char *brw_color_name(int c) { return c > 0 && c < (int)(sizeof COLOR / sizeof *COLOR) ? COLOR[c].name : "?"; }
uint16_t brw_color_rgb(int c) { return c > 0 && c < (int)(sizeof COLOR / sizeof *COLOR) ? COLOR[c].c : 0; }

/* what only the library knows; under g_lib_mx */
static void from_library(song_info *i, const struct lib *l, const struct trk *t, int who)
{
    i->art = songinfo_art ? cover_ask(who, l->dir, brw_cover(l, t), l->pool + t->path) : 0;
    i->pic = i->art && cover_get(who, i->art, i->px);
    if (who == COVER_BROWSER && (i->wave = preview_ask(PREVIEW_BROWSER, l->dir, l->pool + t->anlz))) i->strip = 1 + preview_get(PREVIEW_BROWSER, i->wave, i->col);
    if (who == COVER_BROWSER) songinfo_type(i, l->pool + t->path);
    line(i, "ALBUM", l->pool + t->album);
    line(i, "GENRE", l->pool + t->genre);
    const char *c = brw_comment(l, t);
    c += strspn(c, " "); brw_font_text(i->comment, sizeof i->comment, c, strlen(c));
    if (t->rating <= 5) i->rating = t->rating;
    if (t->color < sizeof COLOR / sizeof *COLOR) { i->color = COLOR[t->color].name; i->rgb = COLOR[t->color].c; }
}
static void numbers(song_info *i, const struct item *it)
{
    if (it->bpm_x100) snprintf(i->bpm, sizeof i->bpm, BPM1_F, BPM1(it->bpm_x100));
    put(i->keyt, sizeof i->keyt, it->keyt);
    if (it->secs) snprintf(i->time, sizeof i->time, "%u:%02u", it->secs / 60, it->secs % 60);
}
static void song(song_info *i, const struct item *it, const char *text, const mix_fit *f)
{
    i->track = 1;
    put(i->name, sizeof i->name, text + it->name);
    put(i->sub, sizeof i->sub, text + it->artist);
    numbers(i, it);
    if (!f) return;
    put(i->line[0].text, sizeof i->line[0].text, brw_mix_why(f)); i->line[0].what = "WHY"; i->n = 1;
}

static void played(song_info *i, const brw_play *p, int heard)
{
    if (heard) {
        i->line[0].what = "HEARD"; i->n = 1;
        brw_hist_time(p->at, i->line[0].text, sizeof i->line[0].text - 12);
        strcat(i->line[0].text, " SET TIME");
    }
    if (p->gone) { i->line[i->n].what = "LOAD"; put(i->line[i->n].text, sizeof i->line[0].text, p->gone == 1 ? "STICK IS OUT" : "NOT IN LIBRARY"); i->n++; }
}

/* a stick, PLAYLISTS, a folder: its songs, and under them "12 PLAYLISTS" and, of a folder, "3 FOLDERS" right in it. In one line for where there is no more room */
static void in_all(song_info *i, const struct item *it, uint32_t folders)
{
    char t[48], *bar; const uint32_t n[2] = { it->lists, folders };
    for (int k = 0; k < 2; k++) if (n[k]) { i->line[i->n].what = ""; snprintf(i->line[i->n++].text, sizeof i->line[0].text, "%u %s%s", (unsigned)n[k], k ? "FOLDER" : "PLAYLIST", n[k] == 1 ? "" : "S"); }
    if (it->type == I_FOLDER && !it->cnt && !i->n) { put(i->note, sizeof i->note, "EMPTY"); return; }
    if (it->cnt != NO_CNT) number(i, it->cnt, "TRACK", "TRACKS");
    brw_count_words(it, 0, t, sizeof t);
    if ((bar = strstr(t, " | "))) snprintf(i->note, sizeof i->note, "%.*s, %s", (int)(bar - t), t, bar + 3); else put(i->note, sizeof i->note, t);
    for (char *c = i->note; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
}
static void other(song_info *i, const struct item *it, const char *text, const struct lib *l)
{
    static const char *const WHAT[] = { [I_SRC] = "USB STICK", [I_CAT] = "CATEGORY", [I_FOLDER] = "FOLDER", [I_PLAYLIST] = "PLAYLIST", [I_ARTIST] = "ARTIST", [I_HIST] = "HISTORY", [I_UP] = "THE SONGS TO PLAY NEXT", [I_GROUP] = "ALL SONGS IN THIS GROUP", [I_WORD] = "LAST SEARCH", [I_STOCK] = "USB STICK", [I_WIDE] = "THE SAME SEARCH", [I_HOME] = "SONGS", [I_FAV] = "FAVOURITE" };
    put(i->name, sizeof i->name, text + it->name);
    put(i->sub, sizeof i->sub, it->type == I_UP && it->key ? "YOUR TAGGED SONGS" : WHAT[it->type]);
    if (it->type == I_FOLDER) {
        uint32_t folders = 0;                    /* right in it; the row's numbers are of everything below it */
        for (uint32_t k = 0; l && k < l->np; k++) if (l->pl[k].parent == it->key && l->pl[k].folder) folders++;
        in_all(i, it, folders);
    } else if (it->type == I_CAT && it->key == C_MIX) put(i->note, sizeof i->note, "SONGS THAT FIT THE PLAYING SONG");
    else if (it->type == I_CAT && it->key == C_HIST) {
        const struct grp *h; const uint32_t *t;
        if (l && brw_hist_lists(l, &h, &t)) number(i, it->cnt, "LIST", "LISTS"); else number(i, it->cnt, "SONG PLAYED", "SONGS PLAYED");
    } else if (it->type == I_HIST && it->key == HIST_NOW) number(i, it->cnt, "SONG PLAYED", "SONGS PLAYED");
    else if (it->type == I_CAT && it->key == C_PLAYLIST) in_all(i, it, 0);
    else if (it->type == I_SRC) in_all(i, it, 0);
    else if (it->type == I_CAT && it->key == C_ARTIST) number(i, it->cnt, "ARTIST", "ARTISTS");
    else if (it->type == I_CAT && it->key == C_FIND) put(i->note, sizeof i->note, "TITLE, ARTIST, ALBUM, COMMENT");
    else if (it->type == I_STOCK) put(i->note, sizeof i->note, strstr(text + it->name, "loading songs") ? "ITS SONGS APPEAR AUTOMATICALLY" : "PUSH: THE STOCK LIST");
    else if (it->type == I_CAT && it->key > C_FIND) number(i, it->cnt, "ENTRY", "ENTRIES");
    else if (it->cnt == NO_CNT) return;
    else number(i, it->cnt, "TRACK", "TRACKS");
}

const song_info *brw_info_of(const brw_now *b, unsigned gen)
{
    int c = b->v->cur;
    if (!g_on || c < 0 || c >= b->n) return NULL;
    art_now();
    if (I.seq && g_of.list == b->list && g_of.cur == c && g_of.art == songinfo_art) return &I;
    g_of.art = songinfo_art;
    const struct item *it = &b->it[c];
    anew(&I, COVER_BROWSER);
    g_of.list = b->list; g_of.cur = c;
    if (it->type == I_TRACK) song(&I, it, b->text, b->mix ? &b->mix->fit[it->cnt] : NULL);
    const brw_play *p = brw_play_of(b, c);
    if (p) played(&I, p, b->hist != NULL);
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = g_lib_gen == gen && !(p && p->gone) ? brw_lib_of(brw_src(b, c)) : NULL;
    int ti = l && it->type == I_TRACK ? brw_lib_find(l, it->key) : -1;
    if (ti >= 0) { from_library(&I, l, &l->t[ti], COVER_BROWSER); I.lists = -1; }
    g_of.gen = gen; g_of.src = brw_src(b, c); g_of.id = it->key; g_of.ctx = b->v->cat == C_PLAYLIST ? b->v->ctx : 0; g_of.since = 0; g_of.asked = ti < 0;
    if (it->type != I_TRACK) other(&I, it, b->text, l);
    pthread_mutex_unlock(&g_lib_mx);
    return &I;
}

int brw_info_lists(long now)
{
    if (!g_on || !I.track || g_of.asked) return 0;
    if (!g_of.since) g_of.since = now;
    if (now - g_of.since < 250) return 0;
    int n = 0; const struct pls *mine = NULL;
    g_of.asked = 1;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = g_lib_gen == g_of.gen ? brw_lib_of(g_of.src) : NULL;
    int ti = l ? brw_lib_find(l, g_of.id) : -1;
    for (uint32_t k = 0; ti >= 0 && k <= l->np; k++) {           /* the one in view comes last: the others are the news */
        const struct pls *p = k < l->np ? &l->pl[k] : mine;
        if (!p || p->folder || !p->cnt) continue;
        const uint32_t *t = l->pl_trk + p->first, *e = t + p->cnt;
        while (t < e && *t != (uint32_t)ti) t++;
        if (t == e) continue;
        if (k < l->np && p->id == g_of.ctx) { mine = p; continue; }
        if (n < 3) brw_font_text(I.in[n], sizeof I.in[n], l->pool + p->name, strlen(l->pool + p->name));
        n++;
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (!n) return 0;
    I.lists = n; if (!++I.seq) I.seq = 1;
    return 1;
}

/* ---------------------------------- a deck --------------------------------- */
/* where the file is in its stick's folder, "" = on none that is read; under g_lib_mx */
static const char *in_stick(const char *path)
{
    for (int k = 0; k < MAX_LIBS; k++) {
        size_t n = g_lib[k] ? strlen(g_lib[k]->dir) : 0;
        if (n && !strncmp(path, g_lib[k]->dir, n) && path[n] == '/') return path + n;
    }
    return "";
}
int xrr_browser_deck_info(int d, song_info *i)
{
    uint32_t st = 0, id = 0; int kind = 0, keys;
    char path[512], name[128]; struct xdeck x = { 0 };
    if (d < 0 || d >= DECKS_MOST) return 0;
    if (d > 1) {                                                 /* an extra deck: it knows its song's number and title, not its file */
        const int there = xdeck_now(d, &x) && (x.loads || x.loaded);
        st = !there ? 1 : x.loads ? 7 : 18; kind = x.kind; id = x.id;
    } else if (rrp_deck_rec(d, &st, &kind, &id)) return i->track;       /* the record is just being changed: as before */
    if (st == 1 || st == 6) {                                    /* empty, unloaded */
        if (i->track) anew(i, COVER_DECK1 + d);
        return 0;
    }
    xrr_keys_info(&keys); art_now(); keys = (keys & 0xffff) | songinfo_art << 16;
    const uint32_t of[5] = { (uint32_t)kind, id, st, (uint32_t)keys, __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE) };
    if (i->track && !memcmp(of, i->of, sizeof of)) return cover_came(i, COVER_DECK1 + d) ? 2 : 1;
    anew(i, COVER_DECK1 + d);
    i->track = 1;
    memcpy(i->of, of, sizeof of);
    if (d > 1 || st == 7 || rrp_deck_path(d, path, sizeof path)) path[0] = 0;                          /* loading: still the last song's file */
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = kind == 2 || kind == 3 ? brw_lib_of(kind) : NULL;
    int ti = l && id ? brw_lib_find(l, id) : -1;
    if (ti >= 0 && x.title[0] && l->pool[l->t[ti].title] && strncmp(x.title, l->pool + l->t[ti].title, strlen(x.title))) ti = -1;       /* the same for an extra deck: another stick has come */
    if (ti >= 0 && path[0] && strcmp(in_stick(path), l->pool + l->t[ti].path)) ti = -1;      /* this number, but another file: not from the library */
    if (ti >= 0) {
        const struct trk *t = &l->t[ti];
        struct item it = { .bpm_x100 = t->bpm_x100, .secs = t->secs };
        xrr_keys_text(l->pool + t->key, it.keyt, sizeof it.keyt);
        numbers(i, &it);
        brw_font_text(i->name, sizeof i->name, l->pool + t->title, strlen(l->pool + t->title));
        brw_font_text(i->sub, sizeof i->sub, l->pool + t->artist, strlen(l->pool + t->artist));
        from_library(i, l, t, COVER_DECK1 + d);
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (ti < 0 && x.title[0]) brw_font_text(i->name, sizeof i->name, x.title, strlen(x.title));
    if (ti < 0 && path[0]) {
        const char *a = strrchr(path, '/'); a = a ? a + 1 : path;
        const char *z = strrchr(a, '.');
        snprintf(name, sizeof name, "%.*s", (int)(z && z > a ? z - a : (long)strlen(a)), a);
        brw_font_text(i->name, sizeof i->name, name, strlen(name));
    }
    return 2;
}
