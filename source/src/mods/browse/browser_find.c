/* browser_find.c -- ExtendRR: SEARCH in the song list.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The letters lie along the bottom, the songs found so far above them. The knob goes only to letters that can still follow, PUSH takes
 * one, and the knob then stands on the letter most of the songs have next: often PUSH, PUSH, PUSH is enough. BACK takes one away.
 * All the way to the left is SONGS: PUSH there leaves the letters, and the songs are a list like every other, to put in order, to load, to
 * queue. BACK in it is back at the letters. With six songs left they are all in view and the knob stands on SONGS by itself.
 * Without a letter the last searches are in the list, from the first to the last of tonight: memory only.
 *
 * It goes through the whole stick, or only through the list that was open (browser_here.c). Then ALL stands above SONGS, one step further
 * to the left, and the list ends with a row for the same: these letters in the whole stick. BROWSE held once more does it too.
 *
 * What is found, and how: find.c.
 */
#include <string.h>
#include "browser_in.h"
#include "find.h"

#define WORDS 8                                  /* searches kept */
#define FEW (BRW_ROWS - PAN_FIND_ROWS)           /* so many are in view above the letters */
#define DROP_MS 60000                            /* the copy of the texts goes so long after the last search */
#define SONGS (-1)
#define ALL (-2)                                 /* only while it goes through one list */
static struct {
    char q[FIND_MOST + 2]; int types, at;        /* what is typed; the knob is on a letter: this one, or SONGS, ALL */
    struct brw_find f; unsigned gen; int src; uint32_t in; char of[FIND_MOST + 2];            /* the answer, and to what */
    int have; long used;
} F;
static char g_word[WORDS][FIND_MOST + 2]; static int g_words;

int brw_find_types(void) { return F.types && brw_v.cat == C_FIND && brw_v.lvl >= L_LIST; }
int brw_find_words(void) { return g_words; }
const char *brw_find_word(int i) { return g_word[i]; }

/* under g_lib_mx. l NULL: that stick is out; one list may have songs of the other */
static void ask(const struct lib *l)
{
    const int here = brw_here_name() != NULL;
    if (F.have && F.gen == g_lib_gen && F.src == brw_v.src && F.in == brw_v.ctx && !strcmp(F.of, F.q)) return;
    const long t = xrr_now_ms();
    int rc = 0;
    memset(&F.f, 0, sizeof F.f);
    if (here) rc = brw_here_find(F.q, &F.f); else if (l) rc = brw_find(l, g_lib_gen, F.q, &F.f);
    F.have = 1; F.gen = g_lib_gen; F.src = brw_v.src; F.in = brw_v.ctx; memcpy(F.of, F.q, sizeof F.of); F.used = xrr_now_ms();
    if (rc || F.used - t > 60) xrr_log("BRW_FIND %d letters, %u songs, %ld ms%s", (int)strlen(F.q), F.f.found, F.used - t, rc ? ": no memory" : "");
}
const uint32_t *brw_find_songs(const struct lib *l, uint32_t *n) { ask(l); if (brw_here_name()) return brw_here_songs(l, &F.f, n); *n = F.f.n; return F.f.ti; }
int brw_find_both(int i, int *kind, uint32_t *id)
{
    if (!i) ask(brw_lib_of(brw_v.src));
    if ((uint32_t)i >= F.f.n) return 0;
    *kind = brw_here_song(&F.f, (uint32_t)i, id);
    return 1;
}

/* the answer to what is typed now; the list follows, the knob goes to `at`, or where it is best */
static void news(void)
{
    brw_v.lvl = F.q[0] ? L_TRK : L_LIST; brw_v.top = brw_v.cur = 0; brw_v.chips = 0;
    snprintf(brw_v.ctxname, sizeof brw_v.ctxname, "%s", F.q);
    pthread_mutex_lock(&g_lib_mx);
    ask(brw_lib_of(brw_v.src));
    pthread_mutex_unlock(&g_lib_mx);
    if (!F.q[0]) F.at = F.f.can >> ('M' - 'A') & 1 ? 'M' - 'A' : F.f.likely;     /* the middle of the alphabet */
    else F.at = F.f.found <= FEW ? -1 : F.f.likely;
    brw_make(0, 0);
}

void brw_find_enter(void) { F.q[0] = 0; F.types = 1; F.have = 0; news(); }
static int stick(void)                           /* the one in view, or one that is in */
{
    pthread_mutex_lock(&g_lib_mx);
    const int kind = brw_lib_of(brw_v.src) ? brw_v.src : brw_lib_of(2) ? 2 : brw_lib_of(3) ? 3 : 0;
    pthread_mutex_unlock(&g_lib_mx);
    if (!kind) brw_say(M_WAIT, "NO LIBRARY TO SEARCH IN");
    return kind;
}
static void to_find(int kind, unsigned in)
{
    const int away = brw_v.cat != C_FIND || brw_v.lvl < L_LIST;
    if (away) brw_trip();
    brw_v.src = kind; brw_v.cat = C_FIND; brw_v.nfold = 0; brw_v.ctx = in;
    if (away) brw_trip_to();
    brw_find_enter();
}
void brw_find_go(void)
{
    brw_more_off();
    const int kind = stick();
    if (!kind || brw_find_types()) return;
    to_find(kind, 0);
}
void brw_find_wide(void)
{
    if (!brw_here_name()) return;
    brw_v.ctx = 0;
    news();
}
void brw_find_here(void)
{
    brw_more_off();
    if (brw_v.cat == C_FIND && brw_v.lvl >= L_LIST) { if (brw_here_name()) brw_find_wide(); else brw_find_go(); return; }
    const int kind = stick();
    if (!kind) return;
    to_find(kind, brw_here_take());
}

static int one(int d)                            /* a step to the next letter that can be; 0 = there is none */
{
    int a = F.at;
    do a += d; while ((a >= 0 && a < FIND_SYMS && !(F.f.can >> a & 1)) || (a == SONGS && !F.q[0] && !g_words));       /* SONGS: nothing there yet */
    if (a >= FIND_SYMS || a < (brw_here_name() ? ALL : SONGS)) return 0;
    F.at = a;
    return 1;
}
int brw_find_turn(int d)
{
    if (!brw_find_types()) return 0;
    int n = d > 0 ? d : -d;                      /* a quick turn goes further: to SONGS from everywhere in two or three */
    n = n >= 20 ? 6 : n >= 10 ? 3 : 1;
    while (n-- && one(d > 0 ? 1 : -1)) brw_dirty();
    return 1;
}
static void keep(void)
{
    size_t n = strlen(F.q); int i = 0;
    while (n && F.q[n - 1] == ' ') F.q[--n] = 0;
    if (n < 2) return;
    while (i < g_words && strcmp(g_word[i], F.q)) i++;
    if (i == g_words) { if (g_words < WORDS) g_words++; else i = WORDS - 1; }
    memmove(g_word[1], g_word[0], (size_t)i * sizeof *g_word);
    memcpy(g_word[0], F.q, sizeof *g_word);
}
static void songs(void)                          /* from the letters into the list */
{
    if (F.q[0] && !F.f.n) { brw_say(M_WAIT, "NO SONG FOUND"); return; }
    F.types = 0;
    if (F.q[0]) keep();
    brw_dirty();
}
void brw_find_rest(void) { if (brw_find_types() && F.q[0]) songs(); }      /* no letters yet: nothing to rest from, and the letters stay */
int brw_find_push(void)
{
    if (!brw_find_types()) return 0;
    const size_t n = strlen(F.q);
    if (F.at == ALL) { brw_find_wide(); return 1; }
    if (F.at < 0) { songs(); return 1; }
    if (n >= FIND_MOST || !(F.f.can >> F.at & 1)) return 1;
    F.q[n] = brw_find_char(F.at); F.q[n + 1] = 0;
    news();
    return 1;
}
int brw_find_back(void)
{
    if (brw_v.cat != C_FIND || brw_v.lvl < L_LIST) return 0;
    if (!F.types) { F.types = 1; F.at = -1; brw_v.cur = brw_v.top = 0; brw_dirty(); if (!F.q[0]) news(); return 1; }
    const size_t n = strlen(F.q);
    if (!n) { F.types = 0; return 0; }           /* out of it, the browser knows where to */
    const char was = F.q[n - 1];
    F.q[n - 1] = 0;
    news();
    for (int s = 0; s < FIND_SYMS; s++) if (brw_find_char(s) == was && F.f.can >> s & 1) F.at = s;         /* where the knob was */
    return 1;
}
int brw_find_load(void)
{
    if (!brw_find_types()) return 0;
    if (F.q[0] && F.f.n == 1) { songs(); return 0; }
    if (F.q[0]) songs();
    if (F.f.n || !F.q[0]) brw_say(M_WAIT, "CHOOSE A SONG, THEN LOAD");
    return 1;
}
void brw_find_used(void) { if (brw_v.cat == C_FIND && F.q[0]) keep(); }
void brw_find_again(void)
{
    if (brw_v.cat != C_FIND || brw_v.lvl < L_LIST || !strcmp(F.q, brw_v.ctxname)) return;
    snprintf(F.q, sizeof F.q, "%.*s", FIND_MOST, brw_v.ctxname);
    F.types = 0; F.at = SONGS;
}
void brw_find_word_push(int i)
{
    if (i < 0 || i >= g_words) return;
    memcpy(F.q, g_word[i], sizeof F.q);
    news(); songs();
}
void brw_find_pan(brw_panel *p)
{
    p->kind = PAN_FIND; p->word = F.q; p->can = F.f.can; p->at = F.at; p->found = F.f.found; p->last = g_words; p->all = brw_here_name() ? brw_v.src == 3 ? "ALL USB2" : "ALL USB1" : NULL;
}
void brw_find_tick(long now)
{
    if (brw_v.cat == C_FIND && brw_v.lvl >= L_LIST) F.used = now;
    else if (F.have && now - F.used > DROP_MS) { brw_find_drop(); F.have = 0; }
}
