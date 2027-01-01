/* arcade.c -- ExtendRR: RR Arcade, the module around the games.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Opened by hand from the MODS menu only; never by a setting, never at power-on. While it is open it is a guest on CDJ
 * View's thread (cdjview.h): the whole screen, by that view's rules, so a warning, a list, a menu or another screen of
 * the player's puts it away at once, and a game waits. Closed, it has no memory, no thread and no picture.
 *
 * It reads what the decks play and changes nothing about it: there is no sound code here and no call that loads, starts or
 * stops a deck. What it does take, only while its picture is on the screen, are keys: the wheel and its touch, PLAY, CUE
 * and the pads of both decks (arc_keys.h has who owns a press, and how the wheel is given back), and the keys around the screen:
 * see arcade_key(). Everything else is the player's as always, above all the faders and LOAD; the TEMPO sliders are a game's that uses them while it runs (arc_slider.h).
 *
 * Ways out: SHIFT + BACK, BACK in the list of games, LOAD, a source button, USB STOP and the top row, which then do what they always do;
 * All mods off; another screen chosen. It goes by itself when it can not come up within 3 seconds, or was covered for a minute:
 * a game never turns up long after it was asked for. Before a song that is heard ends, the game waits and the keys are the player's again (arc_shell.c).
 *
 * One block of memory, less than 1 MB, taken when it opens. Threads: the key thread puts keys into g_ev, CDJ View's thread
 * plays and draws, the poll thread opens and reads or writes the scores. Log: ARCADE lines, a few per game.
 */
#include "arc_small.h"
#include "../../core/xrr.h"
#include "../../core/xrr_guard.h"
#include "../../core/xrr_last.h"
#include "../../platform/input.h"
#include "../cdjview/cdjview.h"
#include "../cdjview/cdjview_draw.h"
#include "../../ask/menu.h"
#include "../../ask/saveline.h"
#include "../../ask/padlights.h"
#include "arc_keys.h"
#include "arc_shell.h"
#include "arc_slider.h"
#include "arcade_int.h"
#include "arcade_mod.h"
#include "doom.h"
#include "taptap.h"
#include "../../ask/keys.h"
#include "../../ask/busy.h"
#include "../../ask/rows.h"
#include "../../ask/dc_line.h"
#include "../../platform/decks.h"
#include "../autoplay/autoplay.h"

_Static_assert(ARC_PX_W == CDJV_W && ARC_PX_H == CDJV_H, "both fill the screen");
_Static_assert(sizeof(struct arc_beat) == sizeof(struct cdjv_beat) && offsetof(struct arc_beat, ms) == offsetof(struct cdjv_beat, ms) && offsetof(struct arc_beat, in_bar) == offsetof(struct cdjv_beat, in_bar), "the beats are handed on as they are");

#ifndef ARC_LIST                          /* the tests bring their own */
#define ARC_LIST &arc_pong, &arc_taptap, &arc_invaders, &arc_kart, &arc_fishing, &arc_blocks, &arc_doom      /* only games that are finished. Doom last: see games() */
#endif
static const struct arc_game *const GAMES[] = { ARC_LIST };
#define NGAMES (int)(sizeof GAMES / sizeof *GAMES)
XRR_MAY_LACK(arc_doom); XRR_MAY_LACK(doom_port_there); XRR_MAY_LACK(doom_port_poll); XRR_MAY_LACK(doom_port_stop); /* doom.h */
static volatile int g_doom;               /* a stick has its game file: looked at each time the arcade is opened */
static int games(void) { return NGAMES > 1 && GAMES[NGAMES - 1] == &arc_doom && !g_doom ? NGAMES - 1 : NGAMES; }
#define COMES_MS 3000                     /* so long after the menu it may still come up */
#define COVERED_MS 60000                  /* so long under something else: whoever plays is busy with other things */
XRR_MAY_LACK(home_key); /* ../menu/home.h */ XRR_MAY_LACK(xrr_practice_asks); XRR_MAY_LACK(xrr_automix_brings); XRR_MAY_LACK(xrr_autoplay_follows);      /* the next song comes by itself: its end is none for a game */
#define LATE_MS 400                       /* no picture for so long: something covered it, or there was no time */

/* ---- the keys: key thread -> CDJ View's thread ---- */
struct ev { long ms; int16_t jog; uint8_t player, bit, how; };
#define EVS 512
static struct ev g_ev[EVS];
static unsigned g_ev_w, g_ev_r;           /* one writer, one reader */
static struct arc_keys g_keys;            /* key thread only */
static volatile int g_lent, g_wants, g_loads;      /* open; the shell wants the keys; LOAD and lists do not close it now */
static volatile int g_ask;                /* the menu wants it open: the poll thread does it */
static volatile int g_came;               /* it was up since it was opened */
static volatile int g_bye;                /* closed by SHIFT + BACK: is its picture gone? */
static volatile unsigned g_kept, g_full;

static const struct cdjv_guest GUEST;
static void leave(const char *why) { if (__atomic_exchange_n(&g_lent, 0, __ATOMIC_ACQ_REL)) { xrr_cdjview_lend(NULL); xrr_log("ARCADE closed: %s", why); } }

static void event(struct ev e)
{
    unsigned w = __atomic_load_n(&g_ev_w, __ATOMIC_RELAXED);
    if (w - __atomic_load_n(&g_ev_r, __ATOMIC_ACQUIRE) >= EVS) { g_full++; return; }
    g_ev[w % EVS] = e; g_ev[w % EVS].ms = xrr_now_ms();
    __atomic_store_n(&g_ev_w, w + 1, __ATOMIC_RELEASE);
}
/* The pads' lights, for a game that is played on them: lit while a pad can be pressed, dark while it is and for a moment after a quick tap, then
 * lit again. All the same, so they do not say which one is next. The player's own again as soon as no picture of the game comes */
#define DARK_MS 90
static volatile long g_dark[2][4], g_played;      /* key thread: pressed since, 0 = let go; view thread: when a picture of such a game was made */
static const uint32_t *volatile g_light; static volatile int g_hands;       /* its colours; how many play */
static void pad_dark(int player, unsigned bit, int down)
{
    for (int p = 0; p < 4; p++) if (bit == (unsigned)ARC_PAD1 << p) { long now = xrr_now_ms(); if (down) g_dark[player & 1][p] = -now; else if (g_dark[player & 1][p] < 0) g_dark[player & 1][p] = -g_dark[player & 1][p] + DARK_MS; }
}
static int pad_lights(int d, uint32_t colour[4])
{
    const uint32_t *c = g_light; long now = xrr_now_ms(); int lit = 0;
    if (!c || !g_lent || d >= g_hands || now - g_played > LATE_MS) return -1;
    for (int p = 0; p < 4; p++) { long t = g_dark[d][p]; colour[p] = c[p]; if (t >= 0 && now >= t) lit |= 1 << p; }
    return lit;
}

/* The keys around the screen (0x02.., 0x42..: the top row, the knob, BACK, TAG TRACK, DECK SELECT) would change the player's own
 * screen, which nobody sees now: BACK opens its song list there. So all of them are kept but those that close the game first,
 * and TRACK SEARCH, which is a deck's. A key nobody knows is kept too. */
#define PANEL 2                           /* ev.player: not a deck */
#define TEMPO_MOVED 10000                 /* so that 0 is a slider nobody has moved since the arcade was opened */
static volatile int g_tempo[2], g_slides;
static int around(unsigned id) { return ((id >> 8) == 0x02 || (id >> 8) == 0x42) && id != RRP_KEY_TRACKFWD && id != RRP_KEY_TRACKREV; }
static int arcade_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own[64]; struct arc_took t; int down = op == RRP_OP_DOWN;
    int shows = g_lent && xrr_cdjview_shows(&GUEST), over = g_lent && xrr_cdjview_covers(&GUEST), comes = g_ask || (g_lent && !g_came), menu = xrr_page_open() || (xrr_practice_asks && xrr_practice_asks());
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    int sh = shift[1] || shift[2];
    if (id == RRP_KEY_TEMPO && (op & 15) == 5 && ch - 1 < 2) {
        static struct arc_slider was[2]; const int game = g_lent && g_slides; float f; memcpy(&f, b + RRP_KEY_TEMPO_AT, sizeof f);
        if (!(f >= -1 && f <= 1)) return 0;
        g_tempo[ch - 1] = (int)(f * 1000) + TEMPO_MOVED;
        if (!arc_slider_keep(&was[ch - 1], f, game)) return 0;
        if (!game) xrr_say_deck((int)ch - 1, f < was[ch - 1].told ? "SLIDER DOWN" : "SLIDER UP");         /* the way back to the song's tempo */
        return 1;
    }
    /* SHIFT + BACK gives everything back at once, whatever is on the screen; the player never sees this BACK. CDJ View gets the same press
     * after this and takes a guest away that shows. Were it gone by then, it would switch off the view below it: so that is left to it, and
     * the poll thread looks whether it did */
    if (id == RRP_KEY_BACK && down && sh && (g_lent || g_ask)) {
        g_ask = 0;
        if (!shows) leave("SHIFT + BACK"); else if (__atomic_exchange_n(&g_lent, 0, __ATOMIC_ACQ_REL)) { g_bye = 1; xrr_log("ARCADE closed: SHIFT + BACK"); }
        const int kept = rrp_press(&own[id & 31], op, !menu), home = kept && home_key ? home_key() : 0;      /* the player's own menu may be open below it: that goes too */
        return home ? home : kept;
    }
    /* SHIFT + BROWSE is CDJ View's, which ends the game itself: closed here first, it would switch off the view under it */
    int theirs = shows && id == RRP_KEY_BROWSE && sh;
    if (down && !g_loads && !theirs && (g_lent || g_ask) && rrp_close_key(id)) { g_ask = 0; leave("a key of the player's"); return 0; }      /* also while something covers it, or before it is up */
    if (around(id) && !rrp_close_key(id)) {
        int mine = (over || comes) && !menu;      /* over: until the picture is gone, however late its thread is */
        if (op == RRP_OP_TURN) { if (mine && over) event((struct ev){ 0, (int16_t)*(const int32_t *)(b + 12), PANEL, 0, 0 }); return mine; }
        if (!rrp_press(&own[(id & 31) | ((id >> 8) == 0x02 ? 32 : 0)], op, down && mine)) return 0;
        if (down && id == RRP_KEY_BACK && !over) { g_ask = 0; leave("BACK before it was up"); }
        else if (down && (id == RRP_KEY_BACK || id == RRP_KEY_KNOB)) event((struct ev){ 0, 0, PANEL, id == RRP_KEY_BACK ? ARC_BACK : ARC_PUSH, 1 });
        return 1;
    }
    /* the count in the event is the one thing that is changed: arc_keys.h */
    if (!arc_keys_event(&g_keys, over && g_wants && !menu, id, ch, op, (uint8_t *)(uintptr_t)b, &t)) return 0;
    g_kept++;
    if (t.bit) pad_dark(t.player, t.bit, t.how);
    if ((t.bit || t.jog) && g_lent) event((struct ev){ 0, t.jog, t.player, t.bit, t.how });
    return 1;
}

/* ---- on CDJ View's thread ---- */
static struct { struct arc_shell shell; uint8_t held[2]; uint64_t canvas[]; } *g_a;
static struct arc_scores g_scores;        /* stay while it is closed, until power off */
static char g_text[ARC_SCORE_TEXT]; static size_t g_text_n;       /* whose turn it is with these: g_file */
/* reading and saving, a step each: the poll thread reads the file (LOOK), this one takes over what is better there (THERE), for SAVE
 * SCORES the poll thread then writes all of it (ASKED). So scores on a stick that came later are not lost */
enum { F_NONE, F_LOOK, F_THERE, F_ASKED, F_DONE, F_NOT };
static volatile int g_file, g_not;           /* and why it was not saved: arcade_file_save */
static long g_clock, g_drawn;
static struct arc_canvas *canvas(void) { return (struct arc_canvas *)(void *)g_a->canvas; }

/* TAPRR's: weak, for the tests bring other games */
extern int16_t tap_timing __attribute__((weak)), tap_learnt __attribute__((weak)); XRR_MAY_LACK(tap_tell);
static int g_taps;                         /* TIMING and what was learnt of these hands (taptap.h), both in one: from here to the poll thread, which keeps them */
static int tap_hands(void) { return &tap_timing && &tap_learnt ? (__atomic_load_n(&tap_timing, __ATOMIC_ACQUIRE) + 512) * 1024 + __atomic_load_n(&tap_learnt, __ATOMIC_ACQUIRE) + 512 : 0; }
/* What a crash would want to know, a few lines a game: which one is about to start, that its first picture came, and what its pictures cost
 * here on the player. s NULL: it closes */
static const char *g_name;                 /* the game on the screen */
static struct told { char game[40], page[60]; int state; unsigned n, sum, most; struct tap_tells tap; } g_told;
static void tell(const struct arc_shell *s)
{
    static const char *const PAGE[] = { "list", "start page", "choose a song", "count", "plays", "pause", "result" };
    int now = s ? s->state : -1;
    static const char *const LEVEL[] = { "easy", "normal", "hard" };
    if (now == SH_PLAY && tap_tell && !strcmp(arc_shell_game(s)->id, "taptap")) tap_tell(s->game, &g_told.tap);
    if (now == g_told.state) return;
    if (now != SH_PLAY && now != SH_PAUSE && now != SH_COUNT) __atomic_store_n(&g_taps, tap_hands(), __ATOMIC_RELEASE);      /* after a game, not in it: this may write to the stick */
    if (g_told.tap.hits && now != SH_PLAY && now != SH_PAUSE) {      /* at its end, and also when it is left before: is the sound late on this player? */
        const struct tap_tells *k = &g_told.tap;
        xrr_log("ARCADE taptap: %d hits, %d ms late on average, learnt %d, TIMING %d, a picture is seen after %d ms", k->hits, k->late, &tap_learnt ? __atomic_load_n(&tap_learnt, __ATOMIC_ACQUIRE) : 0, &tap_timing ? __atomic_load_n(&tap_timing, __ATOMIC_ACQUIRE) : 0, xrr_cdjview_seen());
        xrr_log("ARCADE taptap, %s: %d perfect, %d missed, %d presses for nothing, %d long notes, %d let go too soon", LEVEL[k->level % 3], k->perfect, k->missed, k->stray, k->longs, k->dropped);
        g_told.tap.hits = 0;
    }
    if (g_told.n && now != SH_PLAY && now != SH_PAUSE && now != SH_COUNT) { xrr_log("ARCADE %s: %u pictures, %u ms each, most %u", g_told.game, g_told.n, g_told.sum / g_told.n, g_told.most); g_told.n = g_told.sum = g_told.most = 0; }
    g_told.state = now;
    if (!s) return;
    g_name = arc_shell_game(s)->name;
    snprintf(g_told.game, sizeof g_told.game, "%.16s, %d player%s, level %d", arc_shell_game(s)->id, 1 + (s->choice > 2), s->choice > 2 ? "s" : "", s->choice % 3 + 1);
    snprintf(g_told.page, sizeof g_told.page, "%s: %s", g_told.game, PAGE[now]);
    if (now == SH_COUNT || now == SH_SONG) xrr_log("ARCADE %s", g_told.page);
}
static int writing(void) { return savelog_line_busy && savelog_line_busy(); }      /* saveline.c has one line at a time: after that one */
/* So do the colours of RACERR's cars: race_colours, two digits (kart.h). Chosen on the view's thread, written once the arcade is closed */
extern int16_t ka_coats __attribute__((weak));
static void colours(int first)
{
    static int saved; char t[16]; if (!&ka_coats) return;
    if (first) { int v = xrr_cfg("race_colours", t, sizeof t) ? atoi(t) : 0; if (v > 10 && v < 100) ka_coats = (int16_t)v; saved = ka_coats; return; }      /* kart.c looks whether there are such colours */
    int now = __atomic_load_n(&ka_coats, __ATOMIC_ACQUIRE); if (g_lent || now == saved || writing()) return;
    saved = now; snprintf(t, sizeof t, "%d", saved); if (!xrr_cfg_set("race_colours", t) && savelog_line) savelog_line("race_colours", t, t);
}
/* TAPRR's TIMING and how late these hands are stay, also over power-off: tap_timing = 40, -90 in ExtendRR.txt, ms (one line, for saveline.c
 * has one at a time). Poll thread. A few ms more or less of what was learnt are not worth writing to the stick */
static int whole(const char *t, int most) { int v = t ? atoi(t) : 0; return v > most ? most : v < -most ? -most : v; }
static void timing(int first)
{
    static int kept; char t[24]; if (!&tap_timing || !&tap_learnt) return;
    if (first) {
        if (xrr_cfg("tap_timing", t, sizeof t)) { char *k = strchr(t, ','); __atomic_store_n(&tap_timing, (int16_t)whole(t, 200), __ATOMIC_RELEASE); __atomic_store_n(&tap_learnt, (int16_t)whole(k ? k + 1 : NULL, 180), __ATOMIC_RELEASE); }
        __atomic_store_n(&g_taps, kept = tap_hands(), __ATOMIC_RELEASE); return;
    }
    int now = __atomic_load_n(&g_taps, __ATOMIC_ACQUIRE), by = now % 1024 - kept % 1024;
    if (now == kept || (now / 1024 == kept / 1024 && by < 10 && by > -10)) return;
    if (writing()) return;
    kept = now; snprintf(t, sizeof t, "%d, %d", now / 1024 - 512, now % 1024 - 512);
    if (!xrr_cfg_set("tap_timing", t) && savelog_line) savelog_line("tap_timing", t, t);
}
static uint16_t *arc_open(void)
{
    size_t bytes = sizeof *g_a + arc_canvas_bytes();
    if (bytes > 1u << 20 || !(g_a = calloc(1, bytes))) { __atomic_store_n(&g_lent, 0, __ATOMIC_RELEASE); return NULL; }
    __atomic_store_n(&g_lent, 1, __ATOMIC_RELEASE);
    arc_canvas_clear(canvas()); arc_shell_open(&g_a->shell, GAMES, games(), (uint32_t)xrr_now_ms(), &g_scores);
    __atomic_store_n(&g_ev_r, __atomic_load_n(&g_ev_w, __ATOMIC_ACQUIRE), __ATOMIC_RELEASE);
    g_clock = g_drawn = 0; g_loads = 0; g_wants = 1;
    xrr_log("ARCADE open, %u KB", (unsigned)(bytes / 1024));
    return arc_canvas_px(canvas());
}
static void far_ends(void);
static void doom_ends(void) { if (doom_port_stop) doom_port_stop(); }
static void arc_close(void) { doom_ends(); tell(NULL); g_light = NULL; xrr_doing(NULL, NULL); far_ends(); free(g_a); g_a = NULL; g_wants = 0; __atomic_store_n(&g_lent, 0, __ATOMIC_RELEASE); }      /* SHIFT + BACK ends here, too */

static void decks(const struct cdjv_state *s, struct arc_deck d[2])
{
    for (int i = 0; i < 2; i++) {
        const struct cdjv_deck *k = &s->deck[i]; struct arc_deck *o = &d[i]; unsigned key = 0;
        *o = (struct arc_deck){ .loaded = k->loaded, .gen = k->load_gen + 1, .rate_q16 = 65536 };
        if (k->have & CDJV_PLAY) o->playing = k->playing;
        if (!(k->have & CDJV_POS)) o->loaded = o->playing = 0;                    /* where it is can not be told: no use to a game */
        o->pos_smp = k->pos_smp; o->level = k->have & CDJV_MIX ? k->level : 256;        /* faders not known: a deck that plays is heard */
        if (k->have & CDJV_BPM) o->bpm_x100 = k->bpm_x100;
        if (k->have & CDJV_PITCH && k->pitch_x100 > -10000 && k->pitch_x100 <= 10000) o->rate_q16 = (uint32_t)((int64_t)(10000 + k->pitch_x100) * 65536 / 10000);
        if (k->have & CDJV_ELAPSED && k->have & CDJV_TOTAL && k->total_ms >= k->elapsed_ms) { o->left_ms = k->total_ms - k->elapsed_ms; o->total_ms = k->total_ms; o->left_known = 1; }
        for (const char *t = k->key; k->have & CDJV_KEY && t < k->key + sizeof k->key && *t; t++) { if (*t >= '0' && *t <= '9') key = key * 10 + (unsigned)(*t - '0'); else { o->key = (uint8_t)(key >= 1 && key <= 12 ? key * 2 - (*t == 'A' || *t == 'a') : 0); break; } }
        if (k->have & CDJV_TITLE) o->title = k->title;
        if (k->have & CDJV_ARTIST) o->artist = k->artist;
        if (k->have & CDJV_MSG && k->msg_bad && k->msg[0] && !(xrr_warn_tells && xrr_warn_tells(2, 0))) o->alarm = k->msg;
        if (k->have & CDJV_WAVE) { o->bands = k->bands; o->nbands = k->band_count; }
        if (k->have & CDJV_GRID) { o->beats = (const struct arc_beat *)(const void *)k->beats; o->nbeats = k->nbeats; }
    }
}
static void inputs(struct arc_input in[2], long until)         /* what happened up to then */
{
    unsigned r = __atomic_load_n(&g_ev_r, __ATOMIC_RELAXED), w = __atomic_load_n(&g_ev_w, __ATOMIC_ACQUIRE);
    memset(in, 0, 2 * sizeof *in);
    for (; r != w && g_ev[r % EVS].ms <= until; r++) {
        const struct ev *e = &g_ev[r % EVS];
        if (e->player == PANEL) { int k = in[0].knob + e->jog; in[0].knob = (int8_t)(k > 100 ? 100 : k < -100 ? -100 : k); in[0].panel |= e->bit; continue; }
        struct arc_input *k = &in[e->player & 1]; uint8_t *held = &g_a->held[e->player & 1];
        k->jog += e->jog;
        if (!e->bit) continue;
        if (e->how) { k->down |= e->bit; *held |= e->bit; } else { k->up |= e->bit; *held &= (uint8_t)~e->bit; }
        for (int b = 0; b < 6 && e->how; b++) if (e->bit >> b & 1) k->at_smp[b] = (int32_t)(until - e->ms);
    }
    __atomic_store_n(&g_ev_r, r, __ATOMIC_RELEASE);
    for (int p = 0; p < 2; p++) { int t = g_tempo[p]; in[p].held = g_a->held[p]; if (t) { in[p].tempo = (int16_t)(t - TEMPO_MOVED); in[p].tempo_is = ARC_TEMPO_FREE; } }      /* the shell looks whether it is */
}
static void saving(struct arc_shell *s)
{
    int f = __atomic_load_n(&g_file, __ATOMIC_ACQUIRE);
    if (f == F_THERE) {
        if (g_text_n && arc_score_read(&g_scores, g_text, g_text_n)) xrr_log("ARCADE the scores on the stick are damaged: taken as empty");
        if (s->saved == 1) g_text_n = arc_score_text(&g_scores, g_text, sizeof g_text);
        __atomic_store_n(&g_file, f = s->saved == 1 ? F_ASKED : F_NONE, __ATOMIC_RELEASE);
    }
    if (f == F_NONE && s->saved == 1) __atomic_store_n(&g_file, F_LOOK, __ATOMIC_RELEASE);
    if (f < F_DONE) return;
    s->saved = f == F_DONE ? 2 : g_not == -2 ? 4 : g_not == -3 ? 5 : 3; if (f == F_DONE) g_scores.unsaved = 0;
    g_file = F_NONE;
}
static uint32_t g_rows;                    /* which strips the last picture made anew */
static uint32_t arc_rows(void) { return g_rows; }
_Static_assert(ARC_STRIP == CDJV_STRIP, "the strips");
/* The graphics chip brings DoomRR's picture to the screen, as it does VJ View's (display.h): the processor writes it once and not twice. No other game has a film: for those
 * everything is as ever. The core that makes the sound is short: the chip rests, as in visual.c */
#include "../decks/decks.h"
XRR_MAY_LACK(xrr_xd_in_use); XRR_MAY_LACK(xrr_xd_short);
static int g_film;                        /* there was one since the arcade was opened: from then on the plane is told of every picture */
static void far_ask(const struct arc_shell *s)
{
    const int may = s->state == SH_PLAY && arc_shell_game(s) == &arc_doom && !(xrr_xd_in_use && xrr_xd_in_use() && (!xrr_xd_short || xrr_xd_short()));
    g_film |= may; arc_canvas_far(canvas(), g_film ? rrp_fb1_far(arc_canvas_px(canvas()), may) : NULL);
}
static void far_ends(void) { if (g_film) rrp_fb1_far_end(); g_film = 0; }
static void arc_picture(const struct cdjv_state *cs, long now)
{
    static struct arc_deck d[2]; struct arc_input in[2]; struct arc_shell *s = &g_a->shell; int menu = xrr_page_open();
    decks(cs, d); g_came = 1;
    if (!g_drawn || now - g_drawn > LATE_MS || menu) { arc_shell_away(s); g_clock = now - ARC_STEP_MS; }      /* covered: a game goes on when PLAY says so */
    g_drawn = now; xrr_doing(g_told.page, "ARCADE steps");
    s->goes_on = (xrr_automix_brings && xrr_automix_brings() == 1) || (xrr_autoplay_follows && xrr_autoplay_follows());
    while (g_clock + ARC_STEP_MS <= now) { g_clock += ARC_STEP_MS; inputs(in, g_clock); arc_shell_step(s, in, d, (uint32_t)(now - g_clock)); }
    if (!s->game_on || arc_shell_game(s) != &arc_doom) doom_ends();      /* left for the start page or another game */
    s->seen_ms = xrr_cdjview_seen() + (int)(now - g_clock);
    saving(s); tell(s);
    g_slides = arc_shell_slider(s); g_loads = arc_shell_loads(s); g_wants = arc_shell_wants(s);
    if (s->leaves) leave("BACK");
    g_light = s->state == SH_PLAY ? arc_shell_game(s)->pad_light : NULL; g_hands = 1 + (s->choice > 2); g_played = now;
    if (!(g_rows = arc_shell_rows(s, d))) { xrr_doing(g_told.page, "ARCADE stands"); return; }
    int plays = s->state == SH_PLAY; xrr_doing(g_told.page, plays && !g_told.n ? "ARCADE first picture" : "ARCADE picture");
    long from = xrr_now_ms(); far_ask(s); arc_shell_draw(s, canvas(), d); if (arc_canvas_went(canvas())) rrp_fb1_far_drew(0, 480);
    unsigned took = (unsigned)(xrr_now_ms() - from); xrr_doing(g_told.page, "ARCADE to the screen");
    if (!plays) return;
    if (!g_told.n++) xrr_log("ARCADE %s: first picture, %u ms", g_told.game, took);
    g_told.sum += took; if (took > g_told.most) g_told.most = took;
}
static const char *arc_fell(void) { doom_ends(); far_ends(); g_a = NULL; g_told = (struct told){ 0 }; g_wants = g_loads = g_slides = 0; __atomic_store_n(&g_lent, 0, __ATOMIC_RELEASE); return g_name; }      /* its memory stays where it is */
static const struct cdjv_guest GUEST = { "arcade", arc_open, arc_picture, arc_close, arc_fell, arc_rows };

/* ---- the menu and the poll thread ---- */
static int g_ok;
int xrr_arcade_on(void) { return g_lent; }
/* Why it can not open now, for the menu's row; NULL = it can. Extra decks are no reason: it opens beside them. It is the poll thread that opens
 * it, so without that one nothing would happen (it did, in December 2026: the menu closed, three times, and no game came) */
const char *xrr_arcade_why(void)
{
    if (xrr_fell(GUEST.name) || (xrr_poll_stuck && xrr_poll_stuck()) || (xrr_poll_lost && xrr_poll_lost("arcade"))) return "STOPPED. RESTART";
    if (!xrr_mods_on()) return "ALL MODS ARE OFF";
    return g_ok ? NULL : "NOT ON THIS PLAYER";
}
int xrr_arcade_open(void) { if (xrr_arcade_why()) return -1; if (!xrr_cdjview_shows(&GUEST)) g_ask = 1; return 0; }

void xrr_arcade_close(void) { g_ask = 0; leave("CLOSED in the menu"); }

static int arcade_init(void)
{
    if (xrr_onkey_install() || xrr_onkey_claim(arcade_key)) { xrr_log("ARCADE_REFUSED the keys can not be borrowed"); return -1; }
    timing(1); colours(1);
    g_ok = 1;
    return 0;
}
static int deck_loads(void)
{
    struct xdeck x; for (int d = 0; d < DECKS_MOST; d++) if (d < 2 ? rrp_deck_loading(d) : xdeck_now(d, &x) && x.loads) return 1;
    return 0;
}
static void arcade_poll(void)
{
    static unsigned full; int f = __atomic_load_n(&g_file, __ATOMIC_ACQUIRE);
    static long seen; long now = xrr_now_ms();
    if (doom_port_poll) { if (!g_lent) doom_ends(); doom_port_poll(deck_loads()); }
    if (__atomic_exchange_n(&g_bye, 0, __ATOMIC_ACQ_REL) && !g_lent && xrr_cdjview_shows(&GUEST)) xrr_cdjview_lend(NULL);
    if (g_lent && !xrr_mods_on()) leave("all mods off");
    if (xrr_cdjview_shows(&GUEST)) seen = now; else if (g_lent && now - seen > (!g_came ? COMES_MS : g_loads ? 5 * COVERED_MS : COVERED_MS))        /* the DJ looks for the next song: longer */ {
        if (!g_came) xrr_say("NO ARCADE");
        leave(g_came ? "covered for a minute" : "it could not come up");
    }
    if (f == F_LOOK) { g_text_n = (size_t)arcade_file_read(g_text, sizeof g_text); __atomic_store_n(&g_file, F_THERE, __ATOMIC_RELEASE); }
    if (f == F_ASKED) { g_not = arcade_file_save(g_text, g_text_n); __atomic_store_n(&g_file, g_not ? F_NOT : F_DONE, __ATOMIC_RELEASE); }
    timing(0); colours(0);
    if (g_full != full) { full = g_full; xrr_log("ARCADE %u key events were too many at once", full); }
    if (g_lent || !__atomic_exchange_n(&g_ask, 0, __ATOMIC_ACQ_REL)) return;      /* still closing: the next look */
    if (f == F_NONE) __atomic_store_n(&g_file, F_LOOK, __ATOMIC_RELEASE);      /* what the stick has, at the next look */
    seen = now; g_came = g_slides = 0; g_doom = doom_port_there && doom_port_there();
    for (int i = 0; i < 8; i++) g_dark[i / 4][i % 4] = 0;
    g_tempo[0] = g_tempo[1] = 0;
    padl_lend(pad_lights);                /* from the first time it is opened: until then nothing of the player's lights is touched */
    __atomic_store_n(&g_lent, 1, __ATOMIC_RELEASE);
    if (xrr_cdjview_lend(&GUEST)) { __atomic_store_n(&g_lent, 0, __ATOMIC_RELEASE); xrr_say("NO ARCADE"); }
    else if (!__atomic_load_n(&g_lent, __ATOMIC_ACQUIRE)) xrr_cdjview_lend(NULL);      /* a key of the player's came in between */
}
const xrr_module xrr_mod_arcade = { "arcade", 1, arcade_init, arcade_poll, 1 };
