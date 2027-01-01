/* dc_core.c -- ExtendRR, deck C: whose buttons work it, whose place it has, and what the screen says of that. See dc_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../decks/decks.h"
#include "dc_core.h"
#include "dc_give.h"

void dc_init(struct dc *h) { memset(h, 0, sizeof *h); h->side = h->want = h->had = h->left = -1; }
static void cmd(struct dc *h, int op, int32_t v) { if (h->n < (int)(sizeof h->cmd / sizeof *h->cmd)) h->cmd[h->n++] = (struct dc_cmd){ (uint8_t)op, v }; }
int dc_take(struct dc *h, struct dc_cmd *o)
{
    if (!h->n) return 0;
    *o = h->cmd[0];
    memmove(h->cmd, h->cmd + 1, (size_t)--h->n * sizeof *h->cmd);
    return 1;
}
void dc_say_why(struct dc *h, const struct dc_in *in, int why, int n) { h->why = (uint8_t)why; h->why_n = (int8_t)n; h->why_at = in->ms; }

/* ---- the place ---- */
static int down(const struct dc_in *in, int d) { return in->d[d].level <= DC_DOWN; }
static int empty(const struct dc *h, const struct dc_in *in, int d)
{
    return !in->d[d].plays && down(in, d) && !h->blocked[d] && (!in->d[d].loaded || h->heard[d] || h->side == d);
}
static int in_room(const struct dc_in *in) { return in->x == DC_X_PLAYS && (in->own ? in->pct > 0 : in->seat >= 0 && !down(in, in->seat)); }
static void put(struct dc *h, const struct dc_in *in) { h->side = (int8_t)in->n; h->blocked[in->n] = 0; h->done = 0; h->left = -1; h->slid = 0; }
static void ask(struct dc *h, int d) { if (h->want != d) { h->want = (int8_t)d; cmd(h, DC_C_PLACE, d); } }
int dc_give_to(const struct dc_in *in)
{
    int f[2];
    for (int d = 0; d < 2; d++) f[d] = !in->d[d].plays && down(in, d);
    if (f[0] != f[1]) return f[1];
    if (f[0]) return in->one && !(in->lent >> !in->n & 1) ? !in->n : in->n;       /* its own side's fader has work already: the other one is simply pushed up, unless that works one of ours, too */
    if (in->d[0].level != in->d[1].level) return in->d[1].level < in->d[0].level;
    return in->master == 0;
}
/* SYNC was held. Another deck gets this song only when it is held a second time while the question is on the screen: once was enough before, and the
 * same song was on two decks while the DJ only wanted it in time (note 151). Calling it off needs no question */
static void hand_over(struct dc *h, const struct dc_in *in)
{
    int d = dc_give_to(in), sure = in->ms < h->give_until && h->give_deck == d;
    h->sync_at = h->give_until = 0;
    cmd(h, in->give || sure ? DC_C_GIVE : DC_C_GIVE_ASK, d);
}
static void let_go(struct dc *h);
/* SHIFT + LOAD was held: deck C is empty and the hands are their own deck's again. A song that the room hears, or that LOAD LOCK keeps, goes
 * only when it is held a second time */
void dc_load_down(struct dc *h, const struct dc_in *in) { if (in->x != DC_X_NONE) { h->load_at = in->ms ? in->ms : 1; h->load_said = 0; } }
static void take_off(struct dc *h, const struct dc_in *in)
{
    int room = in_room(in);
    if ((room || (in->lock && in->x == DC_X_PLAYS)) && in->ms >= h->off_until) { h->off_until = in->ms + DC_ASK_MS; dc_say_why(h, in, room ? DC_W_U_ROOM : DC_W_U_LOCK, 0); return; }
    h->off_until = 0; h->aired = h->done = 0;
    if (h->side >= 0) let_go(h);
    cmd(h, DC_C_EJECT, 0); dc_say_why(h, in, DC_W_U_DONE, 0);
}
void dc_tick(struct dc *h, const struct dc_in *in)
{
    if (h->sync_at && h->side < 0) h->sync_at = 0;
    if (h->sync_at && !h->hold_said && in->ms >= h->give_until && in->ms - h->sync_at >= DC_TAP_MS) { h->hold_said = 1; dc_say_why(h, in, in->give ? DC_W_HOLD_OFF : DC_W_HOLD, (in->give ? in->give_to : dc_give_to(in)) + 1); }
    if (h->sync_at && in->ms - h->sync_at >= DC_HOLD_MS) hand_over(h, in);
    if (h->why == DC_W_G_ASK && h->give_until - in->ms > DC_WHY_MS) h->why_at = in->ms;
    if (h->load_at && in->x == DC_X_NONE) h->load_at = 0;
    if ((h->why == DC_W_U_ROOM || h->why == DC_W_U_LOCK) && h->off_until - in->ms > DC_WHY_MS) h->why_at = in->ms;
    if (h->load_at && !h->load_said && in->ms - h->load_at >= DC_TAP_MS) { h->load_said = 1; dc_say_why(h, in, in->give ? DC_W_HOLD_OFF : DC_W_U_HOLD, 0); }
    if (h->load_at && in->ms - h->load_at >= DC_HOLD_MS) { h->load_at = 0; if (!in->give) take_off(h, in); }
    if (h->deck_at && in->ms - h->deck_at >= DC_MIXER_MS) {      /* the mixer. The hands stay where they were */
        if (h->deck_was >= 0 && h->side < 0) put(h, in);
        h->deck_at = h->tap_at = 0; if (!in->n) cmd(h, DC_C_MIXER, 0);          /* one mixer for all */
    }
    for (int d = 0; d < 2; d++) {
        int news = in->d[d].loaded && (!h->loaded[d] || in->d[d].song != h->song[d]), its = h->want == d || in->seat == d;
        if (news) h->heard[d] = 0;
        if (news && h->looked && h->side == d && !in->d[d].itself && !in->give && (in->own || !in_room(in))) h->side = -1;
                                                 /* the DJ gave that deck a new song: its buttons are its own again. One from Automix leaves the hands where they are */
        h->loaded[d] = in->d[d].loaded; if (in->d[d].loaded) h->song[d] = in->d[d].song;
        if (in->d[d].plays && !down(in, d) && in->seat != d) { h->heard[d] = 1; h->blocked[d] = 0; }
        if (its && (news || in->d[d].plays)) { h->blocked[d] = 1; ask(h, -1); }                       /* it wants its place back */
    }
    h->looked = 1;
    if (in->own) { if (h->want >= 0) ask(h, -1); h->aired = h->done = 0; h->had = -1; return; }         /* it needs no place */
    if (in_room(in)) h->aired = 1;
    if (h->had >= 0 && in->seat < 0 && h->aired) {               /* heard, faded out, and the deck has its place again */
        h->aired = 0; h->done = 1;
        if (h->side == h->had) h->side = -1;
        cmd(h, DC_C_EJECT, 0);
    }
    h->had = in->seat;
    if (in->x == DC_X_NONE || in->mode != DC_MIX) {
        if (h->want >= 0) ask(h, -1);
        if (in->x == DC_X_NONE) h->aired = h->done = 0;
        return;
    }
    if (h->want >= 0 && in->seat != h->want && !down(in, h->want)) ask(h, -1);                      /* the fader is up again before it was there */
    if (h->want < 0 && in->seat < 0 && !h->done && (in->x == DC_X_PLAYS || (in->x == DC_X_STANDS && h->side >= 0))) {
        if (empty(h, in, in->n)) ask(h, in->n);              /* fader and buttons are one side */
        else if (in->any && empty(h, in, !in->n)) ask(h, !in->n);
    }
}

/* ---- the keys ---- */
/* The hands go back to that side's own deck, and its PLAY and CUE work at once, as on the player. Up to 18i they did nothing for two seconds, and that felt broken */
static void let_go(struct dc *h) { h->side = -1; }
void dc_sync_up(struct dc *h) { if (h->sync_at) h->give_until = 0; if (h->sync_at && h->side >= 0) cmd(h, DC_C_SYNC, 0); h->sync_at = 0; }          /* a tap is no answer to the question */
void dc_cue_up(struct dc *h) { cmd(h, DC_C_CUE_UP, 0); }
void dc_search_up(struct dc *h) { cmd(h, DC_C_SEARCH, 0); }
void dc_order(struct dc *h, int op, int32_t v) { cmd(h, op, v); }
int dc_deck_of(const struct dc *h, const struct dc_in *in) { return h->side >= 0 ? 3 + in->n : in->act >= 0 ? in->act + 1 : 0; }

int dc_play_is_own(const struct dc *h, const struct dc_in *in, int s) { return in->mode == DC_MIX && !in->own && h->side == s && in->seat != s && in->d[s].plays && down(in, s) && in->x >= DC_X_STANDS; }
static int load(struct dc *h, const struct dc_in *in)
{
    if (in_room(in)) { dc_say_why(h, in, DC_W_ON_AIR, 0); return 1; }
    if (in->lock && in->x == DC_X_PLAYS) { dc_say_why(h, in, DC_W_LOCK, 0); return 1; }
    if (in->power == DC_P_NONE) { dc_say_why(h, in, DC_W_POWER, in->view); return 1; }
    put(h, in); h->aired = h->why = 0;
    cmd(h, DC_C_LOAD, in->n);
    return 1;
}
/* DECK 1/2: 1, 2, 3 and back to 1, with 4 decks 1 to 4, when it is let go; held it is the mixer. Where the player's own deck has to change, 1 to 2 or 2 to 1, the
 * press is the player's from the beginning. That goes to a deck with a song only */
static void deck_goes(struct dc *h, const struct dc_in *in)
{
    h->tap_at = in->ms ? in->ms : 1;
    if (in->decks > 3) {                         /* only the side of that deck changes: the other hand stays where it is */
        if (in->to == 3 + in->n) { if (h->side < 0) put(h, in); } else if (in->to == 1 + in->n && h->side >= 0) let_go(h);
        return;
    }
    if (h->side >= 0) let_go(h); else if (h->deck_mine) put(h, in);
}
static int deck_down(struct dc *h, const struct dc_in *in)
{
    int own = in->decks > 3 ? (in->to == 1 || in->to == 2) && in->act == 2 - in->to && in->d[in->to - 1].loaded : h->side >= 0 ? in->act == 1 && in->d[0].loaded : in->act == 0 && in->d[1].loaded;
    h->deck_at = in->ms ? in->ms : 1; h->deck_was = h->side; h->deck_mine = in->hand && !own;
    if (in->hand && own) deck_goes(h, in);
    return h->deck_mine;
}
void dc_deck_up(struct dc *h, const struct dc_in *in)
{
    if (h->deck_at && h->deck_mine) deck_goes(h, in);
    h->deck_at = 0;
}
/* TRACK SEARCH: back to the start of the song. It has no list to go through: another song is SHIFT + LOAD. SEARCH: through the song. SHIFT
 * changes none of them, as on decks 1 and 2 */
static int track(struct dc *h, const struct dc_in *in, int key)
{
    int why = in->x == DC_X_LOADS ? DC_W_LOADS : in->x < DC_X_STANDS ? DC_W_NO_SONG : key == DC_K_NEXT ? DC_W_NEXT : in->give ? DC_W_H_GIVE :
              in->x == DC_X_PLAYS && in->follow == DC_FW_WILL ? DC_W_WILL : in->loop == 2 ? DC_W_LOOP_FIRST : 0;
    if (why) dc_say_why(h, in, why, why == DC_W_H_GIVE ? in->give_to + 1 : why == DC_W_WILL ? in->master + 1 : 0); else { h->why = 0; if (key == DC_K_BEGIN) cmd(h, DC_C_BEGIN, 0); else cmd(h, DC_C_SEARCH, key == DC_K_SON ? 1 : -1); }
    return 1;
}
int dc_press(struct dc *h, const struct dc_in *in, int key, int s, int shift)
{
    if (in->mode == DC_OFF) return 0;
    if (key == DC_K_LOAD) return shift ? load(h, in) : 0;        /* without SHIFT the player's; dc_tick sees whether the song came */
    if (key == DC_K_VINYL && s != in->n) return 0;             /* that side has one deck only: its VINYL is the player's */
    if (key == DC_K_VINYL && !shift) {                           /* with SHIFT the player's vinyl mode: the player knows no SHIFT there */
        if (h->side >= 0) let_go(h);
        else put(h, in);
        return 1;
    }
    if (key == DC_K_DECK) return shift ? 0 : deck_down(h, in);                       /* with SHIFT it is stock */
    if (key == DC_K_BACK) {
        if (!shift || h->side < 0) return 0;
        let_go(h); h->tap_at = in->ms ? in->ms : 1;          /* the same large sign as after DECK 1/2: whose the left side is now */
        return 1;
    }
    if (key == DC_K_VINYL) return 0;                             /* deck 3 goes by the player's VINYL too (dc_turn.c), and only the player changes it */
    if (h->side != s) {
        if ((key != DC_K_PLAY && key != DC_K_CUE) || h->left != s || in->ms >= h->left_until) return 0;
        dc_say_why(h, in, DC_W_BACK, s + 1);
        return 1;
    }
    if (key == DC_K_TOUCH) return 1;
    if (key != DC_K_SYNC) h->give_until = 0;             /* the DJ went on to something else: the question is over */
    if (key == DC_K_HPCUE) {             /* as on a deck: in the headphones, out of them */
        if (!in->strip) return 0;
        if (in->x < DC_X_LOADS) dc_say_why(h, in, DC_W_NO_SONG, 0); else { h->why = 0; cmd(h, DC_C_PHONES, 0); }
        return 1;
    }
    if (key == DC_K_SYNC && !shift && in->x >= DC_X_STANDS) { h->sync_at = in->ms ? in->ms : 1; h->hold_said = 0; return 1; }
    if (key == DC_K_PLAY && dc_play_is_own(h, in, s)) return 0;
    if (key >= DC_K_HOTCUE) return dc_pads_key(h, in, key, shift);
    if (key >= DC_K_BEGIN && key <= DC_K_SON) return track(h, in, key);
    if (shift && (key == DC_K_MT || key == DC_K_RANGE) && in->x >= DC_X_LOADS) { h->why = 0; cmd(h, DC_C_PHONES, 0); return 1; }
    if (key == DC_K_MASTER) dc_say_why(h, in, DC_W_NO_MASTER, 0);
    else if (key == DC_K_OTHER || (key == DC_K_RANGE && !shift) || (key == DC_K_SYNC && shift)) dc_say_why(h, in, DC_W_NOT_HERE, 0);
    else if (in->x == DC_X_LOADS) dc_say_why(h, in, DC_W_LOADS, 0);
    else if (in->x < DC_X_STANDS) dc_say_why(h, in, DC_W_NO_SONG, 0);
    else if (key == DC_K_MT && !in->mt && in->power != DC_P_ALL) dc_say_why(h, in, DC_W_MT_POWER, 0);
    else { h->why = 0; cmd(h, key == DC_K_PLAY ? DC_C_PLAY : key == DC_K_CUE ? DC_C_CUE : DC_C_MT, 0); }
    return 1;
}
/* The slider of deck C's side moves deck C's tempo by as much, and it is no longer in sync then. The real deck does not hear of it, so
 * afterwards the slider does nothing there until it is where that deck left it: no jump in a song that plays */
int dc_slider(struct dc *h, const struct dc_in *in, int s, int32_t v)
{
    int32_t was = h->slider[s].last, by; int known = h->slider[s].known;
    h->slider[s].last = v; h->slider[s].known = 1;
    if (in->mode != DC_OFF && h->side == s) {
        if (!h->slider[s].away) { h->slider[s].away = 1; h->slider[s].at = known ? was : v; }
        by = known ? v - was : 0;
        if (!by) return 1;
        if (in->follow) h->slid += by; else h->slid = 0;
        if (in->follow && h->slid < DC_BRUSH && h->slid > -DC_BRUSH) return 1;           /* a brush does not end it */
        if (in->x < DC_X_STANDS) dc_say_why(h, in, in->x == DC_X_LOADS ? DC_W_LOADS : DC_W_NO_SONG, 0);
        else if (in->follow == DC_FW_WILL) dc_say_why(h, in, DC_W_WILL, in->master + 1);
        else { if (in->follow) dc_say_why(h, in, DC_W_OWN, 0); cmd(h, DC_C_TEMPO, by); }
        return 1;
    }
    if (!h->slider[s].away) return 0;
    int32_t to = h->slider[s].at, off = v - to;
    if ((off < 5 && off > -5) || (known && (was < to) != (v < to))) { h->slider[s].away = 0; return 0; }
    if (in->mode != DC_OFF) dc_say_why(h, in, DC_W_SLIDER, s + 1);
    return 1;
}
int dc_jog(struct dc *h, int s, int32_t us)
{
    if (h->side != s) return 0;
    if (!us) return 1;
    if (h->n && h->cmd[h->n - 1].op == DC_C_JOG) h->cmd[h->n - 1].v += us; else cmd(h, DC_C_JOG, us);
    return 1;
}

/* ---- the words ---- */
/* They are written for deck 3 on the left side. Deck 4 says the same with its own names. Only for a sentence before its numbers are in it: what comes in
 * as %d is what it is. The first one is a button, and stays */
const char *dc_words_of(int n, const char *t, char *to, unsigned room)
{
    static const char *const AS[][2] = { { "DECK 1/2", "DECK 1/2" }, { "FADER 1", "FADER 2" }, { "TRIM 1", "TRIM 2" }, { "HI 1", "HI 2" }, { "MID 1", "MID 2" }, { "LOW 1", "LOW 2" }, { "DECK 3", "DECK 4" }, { "Deck 3", "Deck 4" }, { "MIC EQ HI", "MIC EQ LOW" }, { "CUE 1", "CUE 2" }, { "LOAD 1", "LOAD 2" }, { "PLAY 1", "PLAY 2" }, { "LEFT SIDE", "RIGHT SIDE" }, { "left side", "right side" } };
    unsigned i = 0;
    if (!n) return t;
    while (*t && i + 1 < room) {
        unsigned k = 0, l = 0;
        for (; k < sizeof AS / sizeof *AS; k++) if (!strncmp(t, AS[k][0], l = (unsigned)strlen(AS[k][0]))) break;
        if (k == sizeof AS / sizeof *AS) { to[i++] = *t++; continue; }
        for (const char *c = AS[k][1]; *c && i + 1 < room; ) to[i++] = *c++;
        t += l;
    }
    to[i] = 0;
    return to;
}
static void put_words(const struct dc_in *in, char *o, unsigned n, const char *f, ...) __attribute__((format(printf, 4, 5)));
static void put_words(const struct dc_in *in, char *o, unsigned n, const char *f, ...)
{
    char own[120]; va_list a; va_start(a, f); vsnprintf(o, n, dc_words_of(in->n, f, own, sizeof own), a); va_end(a);
}
static const char *failed(int why)
{
    switch (why) {
    case XD_W_FORMAT:  return "THIS FILE TYPE CANNOT PLAY";
    case XD_W_TOO_BIG: return "THIS SONG IS TOO LONG";
    case XD_W_MEMORY:  return "NOT ENOUGH MEMORY";
    case XD_W_STICK:   return "THE STICK WAS PULLED OUT";
    case XD_W_SLOW:    return "THE STICK IS TOO SLOW";
    case XD_W_NO_SONG: return "THE SONG IS NOT ON THE STICK";
    default:           return "THE SONG COULD NOT BE LOADED";
    }
}
static const char *const ST[] = { "TRIM", "HI", "MID", "LOW", "FADER" }, *const ST_OF[] = { "TRIM", "HIGHS", "MIDS", "BASS" };          /* as LH_* */
/* The song of deck 3 does not run yet and the room hears deck 1: a hand on FADER 1 means deck 1, but it has deck 3's now. So who plays, and the key back */
#define PLAYS_ON "DECK %d PLAYS ON. VINYL: BACK TO DECK %d"
static int plays_on(const struct dc_in *in) { return in->one && in->x < DC_X_PLAYS && in->d[in->n & 1].plays && !down(in, in->n & 1); }
static void strip_words(const struct dc *h, const struct dc_in *in, char *o, unsigned n)
{
    int i = h->why_n & 7, up = h->why_n & DC_ST_UP, fader = i >= 4, g = i == 0 ? in->trim : i == 1 ? in->high : i == 2 ? in->mid : in->low; if (fader) i = 4;
    const char *way = fader ? up ? "UP" : "DOWN" : up ? "RIGHT" : "LEFT";
    const int ch = in->n + 1;                    /* as printed on the unit: FADER 1, FADER 2 */
    if (h->why == DC_W_ST1) put_words(in, o, n, "%s %d: FIRST %s TO WHERE DECK %d HAS IT", ST[i], ch, way, ch);
    else if (h->why_n & DC_ST_WAITS) {
        if (fader && in->fval <= 30 && plays_on(in)) put_words(in, o, n, PLAYS_ON, ch, ch);
        else if (fader && in->fval <= 30) put_words(in, o, n, "FIRST: FADER 1 ALL THE WAY DOWN");
        else if (!fader && !g) put_words(in, o, n, "%s %d: FIRST %s TO THE MIDDLE", ST[i], ch, way);
        else put_words(in, o, n, "%s %d: FIRST %s TO WHERE DECK " DC_NAME " HAS IT", ST[i], ch, way);
    }
    else if (g < -98) put_words(in, o, n, "DECK " DC_NAME ": %s OFF", ST_OF[i & 3]);
    else if (!g) put_words(in, o, n, "DECK " DC_NAME ": %s AS IN THE SONG", ST_OF[i & 3]);
    else put_words(in, o, n, "DECK " DC_NAME ": %s %d %%", ST_OF[i & 3], 100 + g);
}
static int reason(const struct dc *h, const struct dc_in *in, char *o, unsigned n)
{
    switch (h->why) {
    case DC_W_ST: case DC_W_ST1: strip_words(h, in, o, n); break;
    case DC_W_ST_PHONES: put_words(in, o, n, "HEADPHONES ONLY FOR NOW"); break;
    case DC_W_K_LEFT:   if (h->why_n) put_words(in, o, n, "MIC EQ HI: TURN %s TO %d %%", h->why_n > 1 ? "RIGHT" : "LEFT", (in->fval + 5) / 10); else put_words(in, o, n, "MIC EQ HI ALL THE WAY LEFT, THEN UP"); break;
    case DC_W_NOT_HERE: put_words(in, o, n, "NOT ON DECK " DC_NAME " YET"); break;
    case DC_W_NO_SONG:  put_words(in, o, n, "NO SONG ON DECK " DC_NAME ": SHIFT + LOAD"); break;
    case DC_W_LOADS:    put_words(in, o, n, "THE SONG IS STILL LOADING"); break;
    case DC_W_ON_AIR:   put_words(in, o, n, "THE ROOM HEARS IT: FADE IT OUT FIRST"); break;
    case DC_W_LOCK:     put_words(in, o, n, "DECK " DC_NAME " PLAYS: LOAD LOCK IS ON"); break;
    case DC_W_SLIDER:   put_words(in, o, n, "DECK %d: MOVE TEMPO BACK TO ITS LAST VALUE", h->why_n); break;
    case DC_W_AUTO_OFF:   put_words(in, o, n, "%s IS OFF NOW: DECK " DC_NAME " IS ON", h->why_n == 2 ? "RADIO" : "AUTOMIX"); break;          /* why_n: 1 Automix, 2 Radio */
    case DC_W_AUTO_WAITS: put_words(in, o, n, "%s WAITS: FADE DECK " DC_NAME " OUT", h->why_n == 2 ? "RADIO" : "AUTOMIX"); break;
    case DC_W_MENU:     put_words(in, o, n, "CLOSE THE MENU FIRST"); break;
    case DC_W_NO_PICK:  put_words(in, o, n, "CHOOSE A SONG IN THE LIST FIRST"); break;
    case DC_W_UNSURE:   put_words(in, o, n, "TRY AGAIN"); break;
    case DC_W_NO_LIB:   put_words(in, o, n, "NOT IN REKORDBOX: CHOOSE ANOTHER SONG"); break;
    case DC_W_POWER:
        if (h->why_n) put_words(in, o, n, "THE PLAYER IS TOO BUSY: CLOSE %s VIEW", h->why_n == 1 ? "CDJ" : "VJ");
        else put_words(in, o, n, "THE PLAYER IS TOO BUSY FOR DECK " DC_NAME);
        break;
    case DC_W_LOW_MEM:  put_words(in, o, n, "MEMORY IS LOW: NO NEW SONG NOW"); break;
    case DC_W_WAITS:    put_words(in, o, n, "SONG RESCUE WAITS: 4 DECKS NEED THE TIME"); break;
    case DC_W_MT_POWER: put_words(in, o, n, "THE PLAYER IS TOO BUSY FOR MASTER TEMPO"); break;
    case DC_W_BACK:     put_words(in, o, n, "LEFT SIDE IS DECK %d AGAIN: NOT STOPPED", h->why_n); break;
    case DC_W_HOLD:     put_words(in, o, n, "HOLD SYNC: THIS SONG TO DECK %d?", h->why_n); break;
    case DC_W_G_ASK:    put_words(in, o, n, "HOLD SYNC AGAIN: THIS SONG TO DECK %d", h->why_n); break;
    case DC_W_SYNCED:   put_words(in, o, n, "SYNC ON: WITH MASTER (%d)", h->why_n < 0 ? -h->why_n : h->why_n); break;
    case DC_W_NO_MASTER: put_words(in, o, n, "DECK " DC_NAME " CANNOT BE MASTER YET"); break;
    case DC_W_M_STANDS:                                          /* the left MASTER button is deck 1's only while the left side is */
        if (h->why_n == 2 - in->n && in->d[in->n].plays && h->side == in->n) put_words(in, o, n, "MASTER (%d) STOPPED. VINYL, THEN MASTER ON DECK %d", h->why_n, in->n + 1);
        else if (in->d[h->why_n == 2 ? 0 : 1].plays) put_words(in, o, n, "MASTER (%d) STOPPED. PRESS MASTER ON DECK %d", h->why_n, 3 - h->why_n);
        else put_words(in, o, n, "MASTER (%d) STOPPED. DECK " DC_NAME " WAITS FOR IT", h->why_n);
        break;
    case DC_W_M_GRID:   put_words(in, o, n, "MASTER (%d) HAS NO BEAT GRID: NO SYNC", h->why_n); break;
    case DC_W_M_FAR:    put_words(in, o, n, "MASTER (%d): TEMPO TOO FAR. PICK ANOTHER", h->why_n); break;
    case DC_W_TAP:      put_words(in, o, n, in->sy_player ? "SYNC OFF AND ON: IN TIME WITH MASTER (%d)" : "TAP SYNC: IN TIME WITH MASTER (%d)", h->why_n); break;
    case DC_W_VINYL:    put_words(in, o, n, h->why_n ? "VINYL ON: THE TOP HOLDS THE SONG" : "VINYL OFF: THE WHEEL ONLY NUDGES"); break;
    case DC_W_M_NONE:   put_words(in, o, n, "NO MASTER DECK: NOTHING TO SYNC WITH"); break;
    case DC_W_X_GRID:   put_words(in, o, n, "THIS SONG HAS NO BEAT GRID: NO SYNC"); break;
    case DC_W_X_BEATS:  put_words(in, o, n, "NO BEATS READ: ONLY THE TEMPO IS SYNCED"); break;
    case DC_W_WILL:     if (h->why_n) put_words(in, o, n, "DECK " DC_NAME " TAKES THE TEMPO OF MASTER (%d)", h->why_n); else put_words(in, o, n, "DECK " DC_NAME " TAKES THE MASTER'S TEMPO"); break;
    case DC_W_OWN:      put_words(in, o, n, "SYNC OFF: THE TEMPO IS YOURS"); break;
    case DC_W_G_XF:     put_words(in, o, n, in->one ? "NOT NOW: DECK " DC_NAME " IS NOT IN THE MIX" : "NOT NOW: DECK " DC_NAME " IS NOT ON THE CROSSFADER"); break;
    case DC_W_G_EMPTY:  put_words(in, o, n, "FIRST: STOP DECK %d, FADER %d DOWN", h->why_n, h->why_n); break;
    case DC_W_G_PLAY:   put_words(in, o, n, h->why_n ? "WAIT: DECK " DC_NAME " STARTS ON THE BAR" : "FIRST: PLAY DECK " DC_NAME); break;
    case DC_W_G_NOT:    put_words(in, o, n, "THIS SONG CANNOT MOVE TO DECK %d", h->why_n); break;
    case DC_W_G_HAS:    put_words(in, o, n, "SONG IS ON DECK %d. SYNC %d KEEPS IT IN TIME", h->why_n, h->why_n); break;
    case DC_W_G_FADER:  put_words(in, o, n, in->lent >> ((h->why_n - 1) & 1) & 1 ? "FIRST: VINYL, THEN FADER %d ALL THE WAY DOWN" : "FIRST: FADER %d ALL THE WAY DOWN", h->why_n); break;
    case DC_W_G_RANGE:  put_words(in, o, n, "FIRST: A LARGER TEMPO RANGE ON DECK %d", h->why_n); break;
    case DC_W_G_STICK:  put_words(in, o, n, "THE STICK IS OUT: DECK " DC_NAME " KEEPS THE SONG"); break;
    case DC_W_G_MT:     put_words(in, o, n, "FIRST: MASTER TEMPO OF DECK %d AS ON DECK " DC_NAME, h->why_n); break;
    case DC_W_G_LOAD:   put_words(in, o, n, "DECK %d DID NOT LOAD IT: DECK " DC_NAME " PLAYS ON", h->why_n); break;
    case DC_W_G_USED:   put_words(in, o, n, "DECK %d WAS USED: DECK " DC_NAME " PLAYS ON", h->why_n); break;
    case DC_W_G_OFF:    put_words(in, o, n, "CANCELLED: DECK " DC_NAME " PLAYS ON"); break;
    case DC_W_G_UP:     put_words(in, o, n, "FADER %d IS ALREADY UP. DOWN: CANCEL", h->why_n); break;
    case DC_W_G_QUIET:  put_words(in, o, n, "SONG IS ON DECK %d. RAISE FADER %d", h->why_n, h->why_n); break;
    case DC_W_G_CUE:    put_words(in, o, n, "SONG IS ON DECK %d. CUE %d: HEADPHONES", h->why_n, h->why_n); break;
    case DC_W_G_SOON:   put_words(in, o, n, "FADER %d MOVED TOO EARLY: DECK " DC_NAME " PLAYS ON", h->why_n); break;
    case DC_W_HOLD_OFF: put_words(in, o, n, "HOLD SYNC: CANCEL, DECK " DC_NAME " PLAYS ON"); break;
    case DC_W_CUE_HERE: put_words(in, o, n, "CUE SET HERE"); break;
    case DC_W_NO_TRACK: put_words(in, o, n, "THIS IS THE START. NEXT SONG: SHIFT + LOAD"); break;
    case DC_W_NEXT:     put_words(in, o, n, "NEXT SONG: CHOOSE IT, SHIFT + LOAD"); break;
    case DC_W_NO_MEM:   put_words(in, o, n, "THIS SONG HAS NO MEMORY CUES"); break;
    case DC_W_LAST_MEM: put_words(in, o, n, "NO MEMORY CUE %s HERE", h->why_n ? "AFTER" : "BEFORE"); break;
    case DC_W_MEM:      put_words(in, o, n, "MEMORY CUE %d", h->why_n); break;
    case DC_W_MEM_STAND: put_words(in, o, n, "FOR MEMORY CUES FIRST STOP DECK " DC_NAME); break;
    case DC_W_LOOP_FIRST: put_words(in, o, n, "FIRST END THE LOOP: RELOOP/EXIT"); break;
    case DC_W_AT_ONCE:  put_words(in, o, n, "QUANTIZE IS OFF. TAP SYNC: IN TIME"); break;
    case DC_W_U_HOLD:   put_words(in, o, n, "HOLD SHIFT + LOAD: EMPTY DECK " DC_NAME); break;
    case DC_W_U_ROOM:   put_words(in, o, n, "THE ROOM HEARS IT. HOLD AGAIN: EMPTY"); break;
    case DC_W_U_LOCK:   put_words(in, o, n, "LOAD LOCK IS ON. HOLD AGAIN: EMPTY"); break;
    case DC_W_U_DONE:   put_words(in, o, n, "DECK " DC_NAME " IS EMPTY NOW"); break;
    case DC_W_CUE_ON:   put_words(in, o, n, "DECK " DC_NAME " IS IN THE HEADPHONES"); break;
    case DC_W_CUE_OFF:  put_words(in, o, n, "DECK " DC_NAME " IS OUT OF THE HEADPHONES"); break;
    case DC_W_CUE_CH:   put_words(in, o, n, "CUE %d IS ON: STILL IN THE HEADPHONES", h->why_n); break;
    case DC_W_G_FAILED: put_words(in, o, n, "NOT MOVED TO DECK %d: DECK " DC_NAME " PLAYS ON", h->why_n); break;
    default: { char t[64]; if (!dc_pads_say(h->why, h->why_n, t, sizeof t)) return 0; put_words(in, o, n, "%s", t); break; }
    }
    return 1;
}
static void eq_words(const struct dc *h, const struct dc_in *in, char *o, unsigned n)           /* why_n: DC_EQ_* (dc_eq.h) */
{
    int high = !(h->why_n & 1), g = high ? in->high : in->low; const char *what = high ? "HIGHS" : "BASS";
    if (h->why_n & 4) put_words(in, o, n, "MIC EQ %s: FIRST %s", high ? "HI" : "LOW", g <= -100 ? "ALL THE WAY LEFT" : g ? "WHERE IT WAS LEFT" : "TO THE MIDDLE");
    else if (g < -98) put_words(in, o, n, "DECK " DC_NAME ": %s OFF", what);
    else if (!g) put_words(in, o, n, "DECK " DC_NAME ": %s AS IN THE SONG", what);
    else put_words(in, o, n, "DECK " DC_NAME ": %s %d %%", what, 100 + g);
}
static int calm(int why)                         /* said in white: it did what was asked. All others are amber */
{
    switch (why) {
    case DC_W_SYNCED: case DC_W_HOLD: case DC_W_HOLD_OFF: case DC_W_G_HAS: case DC_W_G_QUIET: case DC_W_G_CUE: case DC_W_G_OFF: case DC_W_PADS: case DC_W_U_HOLD: case DC_W_U_DONE:
    case DC_W_H_SET: case DC_W_H_GONE: case DC_W_CUE_HERE: case DC_W_MEM: case DC_W_AT_ONCE: case DC_W_CUE_ON: case DC_W_CUE_OFF: case DC_W_CUE_CH: case DC_W_VINYL: return 1;
    default: return 0;
    }
}
void dc_words(const struct dc *h, const struct dc_in *in, const struct dc_more *m, struct dc_words *o)
{
    int s = h->side >= 0 ? h->side : 0, seat = in->seat, n = seat + 1, air = in->own ? in->pct > 0 : seat >= 0 && !down(in, seat), quiet = 0;
    memset(o, 0, sizeof *o);
    o->phones = in->x >= DC_X_STANDS && in->cue; o->air = (uint8_t)(!air ? 0 : in->own ? DC_AIR_XF : n); o->pct = in->own ? in->pct : 0;
#define SAY(...) put_words(in, o->say, sizeof o->say, __VA_ARGS__)
    if (h->why == DC_W_EQ && in->x >= DC_X_STANDS && in->ms - h->why_at < DC_WHY_MS) { eq_words(h, in, o->say, sizeof o->say); return; }
    if (h->why && in->ms - h->why_at < DC_WHY_MS && reason(h, in, o->say, sizeof o->say)) { o->warn = !calm(h->why) && !(h->why == DC_W_ST && !(h->why_n & DC_ST_WAITS)); return; }
    if (in->x == DC_X_FAILED) { SAY("%s", failed(m->why)); o->warn = 1; return; }
    if (in->x < DC_X_STANDS) { SAY(in->x == DC_X_LOADS ? "LOADING" : ""); return; }
    if (in->give == GV_THERE && in->first_down) { SAY("FADER %d DOWN, THEN UP: DECK %d TAKES OVER", in->give_to + 1, in->give_to + 1); o->strong = 1; return; }          /* it stands where ours has it */
    if (in->give == GV_THERE && in->give_eq) { SAY(in->give_eq == 1 ? "LOW %d ALL THE WAY LEFT, THEN FADER %d UP" : "TRIM AND EQ %d TO THE MIDDLE, THEN FADER %d UP", in->give_to + 1, in->give_to + 1); o->strong = 1; return; }
    if (in->give == GV_THERE || in->give == GV_GOES) { SAY(in->give == GV_THERE ? "NOW PUSH FADER %d UP: DECK %d TAKES OVER" : "FADER %d FURTHER UP: DECK %d TAKES OVER", in->give_to + 1, in->give_to + 1); o->strong = 1; return; }
    if (in->give > GV_OFF && in->give < GV_THERE) { SAY("SONG MOVES TO DECK %d: LEAVE FADER %d DOWN", in->give_to + 1, in->give_to + 1); return; }
    if (in->x == DC_X_PLAYS && !air) {                           /* the hand plays it and hears nothing: say why, before anything else */
        quiet = !in->cue || m->mixing_at_master || m->level_zero;          /* only while somebody listens for it: on 26 December it stood there all the time, and was in the way */
        if (quiet && m->listens) { SAY(!in->cue ? in->strip ? "NOBODY HEARS IT. PRESS CUE 1 FOR HEADPHONES" : "NOBODY HEARS IT: ITS HEADPHONES CUE IS OFF" : m->level_zero ? "HEADPHONES: LEVEL IS AT 0" : "HEADPHONES: TURN MIXING TOWARDS CUE"); o->strong = 1; return; }
    }
    if (in->loop == 2 && in->x == DC_X_PLAYS) { char t[24]; dc_loop_text(in->n32, t, sizeof t); if (h->pads.n) SAY("SLIP %s, WHILE YOU HOLD THE PAD", t); else SAY("%s. RELOOP/EXIT: END THE LOOP", t); return; }
    if (in->loop_in && in->x == DC_X_PLAYS) { SAY("LOOP START SET. LOOP OUT: SET THE END"); o->strong = 1; return; }
    if (in->mode != DC_MIX) { SAY(in->cue ? "ONLY IN THE HEADPHONES" : "NOT IN THE HEADPHONES"); return; }
    if (in->own && in->knob) {
        int plays = in->x == DC_X_PLAYS;
        if (in->held && air) { SAY("TOO LOUD TOGETHER: DECK " DC_NAME " IS TURNED DOWN"); o->warn = 1; }
        else if (air) SAY(plays ? "THE ROOM HEARS DECK " DC_NAME ": %d %%%s" : "MIC EQ HI IS UP: THE ROOM HEARS PLAY", in->pct, in->low < -90 ? ", NO BASS" : "");
        else if (in->mic) SAY("MIC IS ON: IT HAS THE KNOBS OF DECK " DC_NAME);
        else if (in->xf == DC_XF_LOCKED) { SAY("MIC EQ HI ALL THE WAY LEFT, THEN UP"); o->strong = plays; }
        else { SAY(plays ? "MIC EQ HI UP: THE ROOM HEARS IT" : "PLAY, THEN MIC EQ HI UP"); o->strong = plays && !m->starts_in; }
        return;
    }
    if (in->own && in->one) {
        int plays = in->x == DC_X_PLAYS, mine = h->side >= 0;
        if (!air && !mine) { SAY(plays ? "VINYL, THEN FADER 1: THE ROOM HEARS IT" : "VINYL, PLAY, THEN FADER 1 UP"); }
        else if (!air && in->xf == DC_XF_LOCKED && plays_on(in)) SAY(PLAYS_ON, in->n + 1, in->n + 1);
        else if (!air && in->xf == DC_XF_LOCKED) { SAY("FIRST: FADER 1 ALL THE WAY DOWN"); o->strong = plays; }
        else if (!air) { SAY(plays ? "FADER 1 UP: THE ROOM HEARS IT" : "PLAY, THEN FADER 1 UP"); o->strong = plays && !m->starts_in; }
        else if (!plays) SAY(mine ? "FADER 1 IS UP: THE ROOM HEARS PLAY" : "ITS FADER IS UP: THE ROOM HEARS PLAY");
        else if (in->held) { SAY("TOO LOUD TOGETHER: DECK " DC_NAME " IS TURNED DOWN"); o->warn = 1; }
        else SAY("THE ROOM HEARS DECK " DC_NAME ": %d %%%s%s", in->pct, in->low < -90 ? ", NO BASS" : "", in->high < -90 ? ", NO HIGHS" : "");
        return;
    }
    if (in->own) {
        int plays = in->x == DC_X_PLAYS;
        if (in->xf == DC_XF_NOT_THRU) SAY("TO MIX: CROSSFADER CURVE TO THRU");
        else if (in->xf == DC_XF_LOCKED) { SAY("FIRST: CROSSFADER ALL THE WAY %s", in->right ? "RIGHT" : "LEFT"); o->strong = plays; }
        else if (!air) { SAY(plays ? "CROSSFADER %s: THE ROOM HEARS IT" : "PLAY, THEN CROSSFADER %s", in->right ? "LEFT" : "RIGHT"); o->strong = plays && !m->starts_in; }
        else if (!plays) SAY("CROSSFADER IS OPEN: THE ROOM HEARS PLAY");
        else if (in->held) { SAY("TOO LOUD TOGETHER: DECK " DC_NAME " IS TURNED DOWN"); o->warn = 1; }
        else SAY("THE ROOM HEARS DECK " DC_NAME ": %d %%%s%s", in->pct, in->low < -90 ? ", NO BASS" : "", in->high < -90 ? ", NO HIGHS" : "");
        return;
    }
    if (seat >= 0 && h->want < 0) { if (air) SAY("FADER %d DOWN: DECK %d RETURNS", n, n); else SAY("DECK %d RETURNS", n); return; }
    if (seat >= 0 && !air) { SAY(in->x == DC_X_PLAYS ? "PUSH FADER %d UP" : "PLAY, THEN PUSH FADER %d UP", n); o->strong = in->x == DC_X_PLAYS && !m->starts_in; return; }
    if (seat >= 0) { SAY("THE ROOM HEARS DECK " DC_NAME " ON FADER %d", n); return; }

    if (h->want >= 0) { SAY("PULL FADER %d ALL THE WAY DOWN", h->want + 1); o->strong = 1; return; }
    if (dc_play_is_own(h, in, s)) { SAY("PLAY: DECK %d STOPS, FADER %d IS FOR DECK " DC_NAME, s + 1, s + 1); o->strong = 1; return; }
    if (h->side >= 0 && !in->d[s].plays && !down(in, s)) { SAY("WAITS: PULL FADER %d DOWN", s + 1); return; }
    if (h->side >= 0) SAY("WAITS: FADE DECK %d OUT AND STOP IT", s + 1); else SAY("WAITS: FADE A DECK OUT AND STOP IT");
#undef SAY
}
