/* radio_rows.c -- ExtendRR: RR Radio's settings, and its page in the MODS menu.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * offer() says what each row has to choose from on this stick. The words are the settings: `radio_play = same vibe` is
 * what the menu shows as SAME VIBE. A setting this stick cannot do counts as the first choice, and the menu says so.
 * Next song and Change are two questions with one switch behind them (../automix/auto_way.h): MANUAL twice is off, so that is
 * what both of them show then, whatever comes back with SHIFT + SYNC.
 */
#include "../automix/auto_way.h"
#include "../automix/automix.h"
#include "../browse/letters.h"
#include "../browse/library.h"
#include "radio_int.h"

#pragma weak xrr_automix_help

#define MOST (PICK_GENRES + 3)
static const char *const KEY[RR_ROWS] = { "radio", "radio_play", "radio_order", "radio_key", "radio_songs", "auto_change" };
enum { MANUAL, JUST_START, MIX };                /* Change, as the row has them */
static const char VIBE[] = "SAME VIBE", LIST[] = "THIS LIST", ALL[] = "EVERYTHING", STARRED[] = "STARRED", NEW[] = "NEVER PLAYED";
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static radio_can g_can;                          /* g_mx */
static radio_can g_shown;                        /* the menu's thread: what the rows on the screen were made of */
static long g_looked;

void radio_can_set(const radio_can *c) { pthread_mutex_lock(&g_mx); g_can = *c; pthread_mutex_unlock(&g_mx); }
void radio_can_get(radio_can *c) { pthread_mutex_lock(&g_mx); *c = g_can; pthread_mutex_unlock(&g_mx); }
int  radio_page(void) { long at = __atomic_load_n(&g_looked, __ATOMIC_RELAXED); return at && xrr_now_ms() - at < 2000; }

static int offer(int row, const radio_can *c, const char *o[MOST])       /* in the order of radio_pick.h ORDER_, KEY_; how many */
{
    int n = 0;
    switch (row) {
    case RR_NEXT: o[n++] = "MANUAL"; o[n++] = "RADIO"; break;
    case RR_CHANGE: o[n++] = "MANUAL"; o[n++] = "JUST START"; o[n++] = "MIX"; break;
    case RR_PLAY:
        o[n++] = VIBE;
        if (c->list) o[n++] = LIST;
        for (int i = 0; i < c->genres; i++) o[n++] = c->genre[i];
        o[n++] = ALL;
        break;
    case RR_ORDER: o[n++] = "STEADY"; o[n++] = "FASTER"; o[n++] = "SLOWER"; o[n++] = "SHUFFLE"; o[n++] = "IN ORDER"; break;
    case RR_KEY: if (c->keys) { o[n++] = "STAY"; o[n++] = "MOVE"; o[n++] = "ANY"; } break;
    case RR_SONGS:
        if (c->stars || c->plays) o[n++] = "ALL";
        if (c->stars) o[n++] = STARRED;
        if (c->plays) o[n++] = NEW;
        break;
    }
    return n;
}
static int chosen(int row, const radio_can *c, const char *o[MOST])      /* which of them counts; also fills o */
{
    char v[32], name[PICK_NAME]; int n = offer(row, c, o), first = row == RR_KEY;
    if (row == RR_NEXT) return auto_radio();
    if (row == RR_CHANGE) return !auto_on() || auto_change() == MXC_HAND ? MANUAL : auto_change() == MXC_START ? JUST_START : MIX;
    if (!xrr_cfg(KEY[row], v, sizeof v)) return first;
    for (int k = 0; k < n; k++) if (!strcasecmp(v, o[k])) return k;
    if (row != RR_PLAY) return first;
    pick_genre(v, name);                         /* written another way: dnb */
    for (int k = 0; k < n; k++) if (!strcmp(name, o[k])) return k;
    return first;
}
void radio_want(pick_want *w)
{
    const char *o[MOST]; radio_can c; int k;
    radio_can_get(&c);
    memset(w, 0, sizeof *w);
    k = chosen(RR_PLAY, &c, o);
    w->play = o[k] == VIBE ? PLAY_VIBE : o[k] == LIST ? PLAY_LIST : o[k] == ALL ? PLAY_ALL : PLAY_GENRE;
    if (w->play == PLAY_GENRE) w->genre = (uint8_t)((o[k] - c.genre[0]) / PICK_NAME + 1);
    w->order = (uint8_t)chosen(RR_ORDER, &c, o);
    w->key = (uint8_t)chosen(RR_KEY, &c, o);
    k = chosen(RR_SONGS, &c, o);
    if (c.stars || c.plays) w->songs = o[k] == STARRED ? SONGS_STARRED : o[k] == NEW ? SONGS_NEW : SONGS_ALL;
}
/* ---------------------------------- the menu -------------------------------- */
int xrr_radio_choices(int row)
{
    const char *o[MOST];
    __atomic_store_n(&g_looked, xrr_now_ms(), __ATOMIC_RELAXED);
    radio_can_get(&g_shown);
    if (row >= RR_PLAY && row <= RR_SONGS && !auto_radio()) return 0;        /* what Radio chooses by: only with RADIO */
    return offer(row, &g_shown, o);
}
int xrr_radio_now(int row)
{
    const char *o[MOST];
    return row < 0 || row >= RR_ROWS || radio_state() < 0 ? -2 : chosen(row, &g_shown, o);
}
void xrr_radio_text(int row, int k, char *out, size_t n)
{
    const char *o[MOST]; int count = offer(row, &g_shown, o);
    if (count && k < 0) k = chosen(row, &g_shown, o);
    out[0] = 0;
    if (k >= 0 && k < count) brw_font_text(out, n, o[k], strlen(o[k]));
}
static int set_next(int radio)                   /* Change stays what the settings say, also when all was off: RADIO with MIX mixes. It never starts a second song at once, the one that plays goes to its end */
{
    if (radio) return xrr_cfg_set("radio", "on");
    if (xrr_cfg_set("automix", auto_on() && auto_change() != MXC_HAND ? "on" : "off")) return -1;     /* before the other goes: it runs on */
    return xrr_cfg_set("radio", "off");
}
static int set_change(int k)
{
    if (k == MANUAL && !auto_radio()) return xrr_cfg_set("automix", "off");          /* off; SHIFT + SYNC brings back the way it was */
    if (xrr_cfg_set("auto_change", k == MANUAL ? "manual" : k == JUST_START ? "just start" : "mix")) return -1;
    return auto_radio() ? 0 : xrr_cfg_set("automix", "on");
}
int xrr_radio_set(int row, int k)
{
    const char *o[MOST]; char v[PICK_NAME]; int i = 0;
    if (k < 0 || k >= offer(row, &g_shown, o)) return -1;
    if (row == RR_NEXT) return set_next(k);
    if (row == RR_CHANGE) return set_change(k);
    do v[i] = o[k][i] >= 'A' && o[k][i] <= 'Z' ? (char)(o[k][i] + 32) : o[k][i]; while (o[k][i++]);
    return xrr_cfg_set(KEY[row], v);
}
const char *xrr_radio_help(int row)
{
    static char t[128]; const char *o[MOST];
    if (row == RR_NEXT && auto_on()) return xrr_automix_help ? xrr_automix_help(auto_radio()) : NULL;
    if (row == RR_NEXT) return auto_change() == MXC_MIX ? "MANUAL: you choose the next song. RADIO: chooses the next song and mixes it in" : auto_change() == MXC_START ? "MANUAL: you choose the next song. RADIO: chooses it, and starts it when a song ends" : NULL;
    if (row == RR_CHANGE) return auto_on() || auto_radio() ? NULL : "Off. JUST START: the next song starts when a song ends. MIX: the next song is mixed in";
    if (row != RR_PLAY || o[chosen(row, &g_shown, o)] != LIST) return NULL;
    snprintf(t, sizeof t, "From: %.40s. After its last song: similar songs", g_shown.list_name);
    return t;
}
