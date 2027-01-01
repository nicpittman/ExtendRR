/* mine_page.c -- ExtendRR: playlists of the DJ's own (mine.h): how they are made and changed. All of it in the LIST MENU.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   Make a playlist of it     the list in view as it stands there, sorted and filtered. What was played tonight in the order it was played
 *   Add to playlist           the song under the cursor; the playlist used last is under the cursor
 *   in a playlist             move a song (SHIFT + turn too), take it off, another name, delete (asks)
 * A name is one of the ready ones: PUSH, or a turn and PUSH in the dark, no letters; one that is taken gets a number. Or it is written
 * (the row above them, browser_more.c). For another name the cursor is on that row, for a new playlist on the first ready one.
 */
#include <string.h>
#include "browser_in.h"
#include "mine.h"
#include "taglist.h"

static const char *const READY[] = { "WARM UP", "OPENING", "PEAK TIME", "CLOSING", "AFTER HOURS", "DEEP", "HARD", "CLASSICS", "NEW SONGS", "REQUESTS", "SUNSET", "SUNRISE", "LAST SONGS", "BACK TO BACK" };
#define READY_N (int)(sizeof READY / sizeof *READY)
enum { ROW_MAKE, ROW_ADD, ROW_NEW, ROW_RENAME, ROW_DELETE, ROW_MOVE, ROW_OFF, ROW_NO, ROW_YES, ROW_WRITE, ROW_NAME = 32, ROW_TO = 64 };
static uint32_t g_to[MY_LISTS + 48]; static int g_tn;           /* the playlists of the rows ROW_TO + i */
static uint32_t g_last;                          /* the one a song went to last */
static int g_what, g_from;                       /* what the name is for: ROW_MAKE, ROW_NEW, ROW_RENAME; and the list it was opened from, -1 = the LIST MENU */

static int here(void) { return brw_v.lvl == L_TRK && brw_v.cat == C_MY; }
/* the playlist that is open, or the one under the cursor */
static const struct brw_mine *mine(void)
{
    int n; const char *text; const struct item *it = brw_items(&n, &text);
    if (brw_v.cat != C_MY || brw_v.lvl < L_LIST) return NULL;
    return brw_my_of(here() ? brw_v.ctx : brw_v.cur < n ? it[brw_v.cur].key : 0);
}
static void count(char *o, size_t cap, int n) { snprintf(o, cap, "%d song%s", n, n == 1 ? "" : "s"); }
static void say2(int kind, const char *fmt, const char *name, int n) { char t[64]; snprintf(t, sizeof t, fmt, name, n); brw_say(kind, t); }
/* it was done; or it is, but not on the stick */
static void done(const char *fmt, const char *name, int n)
{
    const int st = brw_my_state();
    brw_tag_start();
    if (st >= TAGS_OUT) brw_say(M_WAIT, st == TAGS_OUT ? "NOT SAVED: EXTENDRR STICK IS OUT" : "NOT SAVED: SEE TAG LIST");
    else say2(M_DONE, fmt, name, n);
}

/* song i of the list in view as that list has it: only of those that keep songs of both sticks */
static const struct xrr_played *entry(int i)
{
    const struct brw_place *v = &brw_v;
    return v->lvl != L_TRK ? NULL : v->cat == C_UP ? brw_up(i) : v->cat == C_TAG ? brw_tag_at(i) : v->cat == C_MY ? brw_my_at(i) : v->cat == C_HIST && v->ctx == HIST_NOW ? brw_hist(i) : NULL;
}
static int put(uint32_t id, int i)
{
    int n; const char *text; const struct item *it = brw_items(&n, &text); const brw_play *p = brw_plays();
    if (brw_v.lvl != L_TRK || i >= n || it[i].type != I_TRACK) return MY_NONE;
    if (!p || !p[i].gone) return brw_my_song(id, p ? p[i].src : brw_v.src, it[i].key);
    if (!entry(i)) return MY_NONE;
    struct xrr_played s = *entry(i);
    if (brw_v.cat == C_HIST) s.at = 0;           /* there it says when it was played */
    return brw_my_copy(id, &s);
}
static void add(uint32_t id)
{
    const struct brw_mine *m = brw_my_of(id); if (!m) return;
    const int r = put(id, brw_v.cur);
    g_last = id;
    if (r == MY_ADDED) { brw_find_used(); done("+ %s", m->name, 0); }
    else if (r == MY_THERE) say2(M_HINT, "ALREADY IN %s", m->name, 0);
    else if (r == MY_FULL) say2(M_WAIT, m->n >= MY_MOST ? "%s IS FULL: %d SONGS" : "PLAYLISTS ARE FULL", m->name, MY_MOST);
    else brw_say(M_WAIT, "CHOOSE A SONG FIRST");
}
/* the list in view, as it is there; what was played stands with the last one on top, and becomes a playlist from the first one on */
static void make(const char *name)
{
    int n, put_n = 0, full = 0; const char *text; brw_items(&n, &text);
    const uint32_t id = brw_my_new(name); const int turned = brw_v.cat == C_HIST && brw_v.ctx == HIST_NOW;
    if (!id) { say2(M_WAIT, "%sNO MORE THAN %d PLAYLISTS", "", MY_LISTS); return; }
    for (int i = 0; i < n && !full; i++) { const int r = put(id, turned ? n - 1 - i : i); put_n += r == MY_ADDED; full = r == MY_FULL; }
    g_last = id; brw_my_news();
    if (put_n) brw_find_used();
    done(put_n == 1 ? "IN MY PLAYLISTS: %s, %d SONG" : full ? "IN MY PLAYLISTS: %s, FIRST %d SONGS" : "IN MY PLAYLISTS: %s, %d SONGS", name, put_n);
}

/* ---- names ---- */
static int taken(const char *t, uint32_t but) { for (int i = 0; i < brw_my_count(); i++) if (brw_my(i)->id != but && !strcmp(brw_my(i)->name, t)) return 1; return 0; }
static void ready(int k, char o[24])             /* 0: PLAYLIST 1, or of what was played SET 1 */
{
    const uint32_t but = g_what == ROW_RENAME && mine() ? mine()->id : 0;
    const char *t = k ? READY[k - 1] : g_what == ROW_MAKE && brw_v.cat == C_HIST ? "SET" : "PLAYLIST";
    if (k) snprintf(o, 24, "%s", t); else snprintf(o, 24, "%s 1", t);
    for (int i = 2; i < 99 && taken(o, but); i++) snprintf(o, 24, "%s %d", t, i);
}

/* ---- the LIST MENU ---- */
void brw_my_menu(int songs, brw_my_row row)
{
    const struct brw_mine *m = mine(), *last = brw_my_of(g_last); char t[40]; int n; const char *text; const struct item *it = brw_items(&n, &text);
    if (songs && it[n - 1].type == I_WIDE) n--;
    if (songs && brw_v.cur < n) row(ROW_ADD, "Add to playlist", last ? last->name : brw_my_count() ? "" : "a new one", 1, 0);
    if (songs && !here() && n > 0) {
        if (n > MY_MOST) snprintf(t, sizeof t, "the first %d", MY_MOST); else count(t, sizeof t, n);
        row(ROW_MAKE, "Make a playlist of it", t, 1, 0);
    }
    if (!m) return;
    if (here() && songs) { row(ROW_MOVE, "Move this song", "or SHIFT + TURN", 0, 0); row(ROW_OFF, "Remove from the playlist", "", 0, 0); }
    row(ROW_RENAME, "Rename playlist", m->name, 1, 0);
    count(t, sizeof t, m->n); row(ROW_DELETE, "Delete playlist", t, 1, 0);
}
static const char *names(int what, int from, brw_my_row row, int *cur)
{
    g_what = what; g_from = from; *cur = what != ROW_RENAME;
    row(ROW_WRITE, "Write a name", "letter by letter", 0, 0);
    for (int k = 0; k <= READY_N; k++) { char t[24]; ready(k, t); row(ROW_NAME + k, t, "", 0, what == ROW_RENAME && mine() && !strcmp(mine()->name, t)); }
    return "CHOOSE A NAME";
}
const char *brw_my_open(int arg, brw_my_row row, int *cur)
{
    static char title[48]; char t[24];
    const struct brw_mine *m = mine();
    *cur = 0;
    if (arg == ROW_ADD && brw_my_count()) {
        const struct lib *l; struct xrr_played s = { 0 };
        pthread_mutex_lock(&g_lib_mx);
        const int ti = brw_song(&l);
        if (ti >= 0) { s.id = l->t[ti].id; s.at = l->t[ti].secs; s.file = xrr_history_file(l->pool + l->t[ti].path); snprintf(s.title, sizeof s.title, "%s", l->pool + l->t[ti].title); }
        pthread_mutex_unlock(&g_lib_mx);
        g_from = -1; g_tn = 0;
        row(ROW_NEW, "New playlist", "", 1, 0);
        for (int i = 0; i < brw_my_count() && i < (int)(sizeof g_to / sizeof *g_to); i++) {
            const int in = ti >= 0 && brw_my_has(brw_my(i)->id, &s);
            if (in) snprintf(t, sizeof t, "already in it"); else count(t, sizeof t, brw_my(i)->n);
            if (brw_my(i)->id == g_last || !i) *cur = i + 1;
            g_to[g_tn++] = brw_my(i)->id; row(ROW_TO + i, brw_my(i)->name, t, 0, in);
        }
        return "ADD TO PLAYLIST";
    }
    if (arg == ROW_ADD || arg == ROW_NEW) return names(ROW_NEW, arg == ROW_NEW ? ROW_ADD : -1, row, cur);
    if (arg == ROW_MAKE) return names(ROW_MAKE, -1, row, cur);
    if (arg == ROW_RENAME && m) return names(ROW_RENAME, -1, row, cur);
    if (arg != ROW_DELETE || !m) return "";
    g_from = -1;
    snprintf(title, sizeof title, "DELETE %s?", m->name);
    row(ROW_NO, "No, keep it", "", 0, 0);
    row(ROW_YES, "Yes, delete it", "the songs stay on the stick", 0, 0);
    return title;
}
/* the name is there: what it was for */
static void named(const char *t)
{
    const struct brw_mine *m = mine();
    if (g_what == ROW_MAKE) make(t);
    else if (g_what == ROW_NEW) { const uint32_t id = brw_my_new(t); brw_my_news(); if (id) add(id); else say2(M_WAIT, "%sNO MORE THAN %d PLAYLISTS", "", MY_LISTS); }
    else if (m) {
        const uint32_t id = m->id;
        brw_my_name(id, t); if (here()) snprintf(brw_v.ctxname, sizeof brw_v.ctxname, "%s", t);
        done("NEW NAME: %s", t, 0);
    }
}
static const char *written(const char *t)
{
    if (taken(t, g_what == ROW_RENAME && mine() ? mine()->id : 0)) return "ANOTHER PLAYLIST HAS THAT NAME";
    named(t);
    return NULL;
}
int brw_my_up(void) { const int f = g_from; g_from = -1; return f; }
void brw_my_take(int arg)
{
    int n; const char *text; brw_items(&n, &text); const brw_play *p = brw_plays(); char t[24];
    const struct brw_mine *m = mine();
    if (arg >= ROW_TO && arg < ROW_TO + g_tn) add(g_to[arg - ROW_TO]);
    else if (arg >= ROW_NAME && arg <= ROW_NAME + READY_N) {
        ready(arg - ROW_NAME, t);
        named(t);
    }
    else if (arg == ROW_WRITE) brw_write_go(g_what == ROW_RENAME ? "A NEW NAME" : "THE NAME OF THE PLAYLIST", g_what == ROW_RENAME && m ? m->name : "", written);
    else if (arg == ROW_MOVE) brw_move_go();
    else if (arg == ROW_OFF && here() && p && brw_v.cur < n) { if (brw_my_off(p[brw_v.cur].nr)) say2(M_HINT, "REMOVED FROM %s", brw_v.ctxname, 0); }
    else if (arg == ROW_YES && m) { snprintf(t, sizeof t, "%s", m->name); brw_my_drop(m->id); say2(M_HINT, "%s DELETED", t, 0); }
}

/* ---- the page ---- */
static int g_state;
static const char *trouble(void) { return g_state == TAGS_OUT ? "NOT SAVED: EXTENDRR STICK IS OUT" : g_state == TAGS_LATER ? "NOT SAVED: NEWER PLAYLISTS ON THE STICK" : g_state == TAGS_MANY ? "NOT SAVED: OTHER PLAYLISTS ON THE STICK"
    : g_state < TAGS_OUT ? "" : brw_my_why() == TAGW_FULL ? "NOT SAVED: STICK IS FULL" : brw_my_why() == TAGW_LOCKED ? "NOT SAVED: STICK IS LOCKED" : "NOT SAVED: STICK ERROR"; }
int brw_my_tick(long now)
{
    static int told; (void)now;
    const int st = brw_my_state(), other = st != g_state;
    g_state = st;
    if (brw_v.cat != C_MY || brw_v.lvl < L_LIST || st < TAGS_OUT) told = 0;
    else if (!told++) brw_say(M_WAIT, trouble());
    return brw_my_news() | other;
}
void brw_my_step_song(int d)
{
    int n; const char *text; brw_items(&n, &text); const brw_play *p = brw_plays();
    if (!d || !here() || !p || brw_v.cur >= n) return;
    const unsigned nr = p[brw_v.cur].nr;
    if (!brw_my_move(nr, d)) return;
    brw_my_news(); brw_make(1, nr);
}
void brw_my_says(char *o, size_t cap)
{
    size_t at = 0; o[0] = 0;
    for (int i = 0; i < brw_my_count() && at + 26 < cap; i++) at += (size_t)snprintf(o + at, cap - at, "%s%s", i ? ", " : "", brw_my(i)->name);
}
void brw_my_out(brw_now *b)
{
    for (int r = 0; r < BRW_ROWS && b->v->top + r < b->n; r++) if (brw_gone(b, b->v->top + r)) b->place[r] = (uint8_t)(PLACE_OUT + (brw_src(b, b->v->top + r) == 3 ? 3 : 2));
}
void brw_my_head(const ui_surface *s, int x, int end, int h)
{
    const int y = (h - UI_S.cap) / 2; const char *bad = trouble(), *t = bad[0] ? bad : g_state == TAGS_WAIT ? "SAVING" : g_state == TAGS_SAVED ? "SAVED" : "";
    x += 2 * UI_PAD;
    if (t[0] && x + ui_text_w(&UI_S, t) <= end) x = ui_text(s, x, y, &UI_S, t, bad[0] ? UI_AMBER : UI_GREY, UI_BAR) + 2 * UI_PAD;
    if (here() && x + ui_text_w(&UI_S, "SHIFT + TURN: move") <= end) ui_text(s, x, y, &UI_S, "SHIFT + TURN: move", UI_GREY, UI_BAR);
}
