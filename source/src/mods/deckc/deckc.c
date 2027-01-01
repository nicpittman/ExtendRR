/* deckc.c -- ExtendRR: deck C, a third song beside the two decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   deckc_decks = 2 decks / 3 decks (default) / 4 decks: how many the DJ wants. deckc = off (default) / mix: whether the engine runs. It is switched on
 *   by the first song for an extra deck, or by the menu's Number of decks. Both are followed live.
 *
 *   headphones   the next song, in time with the deck that plays, only in the headphones. Of the player's sound only the
 *                headphones' own function is changed (decks/xd_out.c): there is no way from here to the speakers.
 *   mix          the same, and the room can hear it: by its side's fader while the hands are on it, by MIC EQ, by the crossfader, or on the fader of a deck that
 *                has stopped and is faded out (dc_core.h). deckc_fader = fader 1 (default: the channel of its side) / mic knobs / left, right: the crossfader's silent end / empty: that deck
 *
 * The sound is src/mods/decks, the rule and the keys dc_core and dc_keys, the timing dc_sync, the screen dc_show and dc_scene.
 * This is the setting, the thread that looks every 10 ms, the commands, and the guard.
 *
 * COST. This player has little to spare: three decks were "only just" possible in the deck test. So
 *   - all of it works on cpu1, the drawing too, and VJ View draws half as many pictures, CDJ View only while cpu1 is short (decks/xd_power.c),
 *   - Master Tempo, the dearest part, is off by itself while the tempos are within 2 %. MASTER TEMPO decides otherwise,
 *   - no song comes on while less than DC_NEED is left; Master Tempo not while less than DC_NEED_MT is left.
 * GUARD (dc_guard.c, with the numbers of a real player). While deck C has a song, the first gap between two blocks of the audio
 * thread that is longer than what the output holds ends deck C, never deck 1 or 2; so do little memory, a deck of the player that
 * runs dry, and a deck C that comes too late itself. What comes then is a ladder (dc_ladder.h): a warning, an emergency loop that ends
 * automatically (dc_busy.c), and only if that is not enough a pause: the song stops, the deck stays on and says why, and PLAY starts it
 * again (halt). Only where that is not enough either, or in a test, it switches the setting off (stop_it).
 */
#include "deckc_int.h"
#include "dc_guard.h"                          /* the limits */
#include "deckc.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/stockui.h"
#include "../decks/xd_look.h"
#include "../decks/xd_need.h"
#include "../fxeq/fxeq.h"
#include "../../ask/deck3.h"
#include "../../ask/warn.h"
#include "dc_run.h"

#pragma weak xrr_fxeq_lend
#pragma weak xrr_warn_say
#pragma weak xd_four

#define STEP_US   10000
#define WISH_MS   20000            /* a song waits so long for its deck to wake */

struct dc_shared DS = { .m = PTHREAD_MUTEX_INITIALIZER, .ours = 1 };
struct deckc dc_decks[DC_OURS] = { { .n = 0, .ref = -1, .side = -1 }, { .n = 1, .ref = -1, .side = -1 } }, *dc_in_work = dc_decks;
enum { DOWN, UP, LEAVING };
#define AWAKE_MS 60000
volatile int dk_mode, dk_state, dk_plays;     /* dk_plays: its song plays, for other threads */
static volatile unsigned g_run; static volatile int g_threads;
static volatile int g_refused;
int dk_known, dk_gap_us = DC_HOLDS_US, dk_left = -1;          /* the last two: for the bench */
struct dk_watch dk_watch;

int dc_mode_now(void) { return DS.out_at ? DC_OFF : dk_mode; }
/* How many decks are on the screens: one rule. The number the DJ has (chosen in the menu, or by a song that came to that deck), and for as long as a song
 * loads or stays on a deck above it, that one too. So a deck with a song is never hidden, and a first song that fails leaves what was there before.
 * Ready in the background shows nothing. A deck that is not shown holds no side: its buttons would work something nobody sees.
 * g_chosen and g_shown change with the lock only (count_shown), and are read without it */
static volatile int g_shown = 2, g_chosen = 2;
/* `headphones` was a choice of its own until 0.9.18c. An old file that has it means: on */
static int mode_read(void) { char v[16] = ""; return xrr_cfg("deckc", v, sizeof v) && (!strcmp(v, "mix") || !strcmp(v, "headphones")) ? DC_MIX : DC_OFF; }
int xrr_deckc_shows(void)
{
    if (D3.hear.how || D3.teach.on || !xrr_mods_on() || dk_state == LEAVING) return 2;
    if (dc_mode_now() == DC_OFF && !(__atomic_load_n(&g_chosen, __ATOMIC_ACQUIRE) > 2 && dk_state == DOWN && mode_read() != DC_OFF)) return 2;
    return __atomic_load_n(&g_shown, __ATOMIC_ACQUIRE);
}
int xrr_deckc_ready(void) { return dk_known > 0 && !g_refused && dk_state != LEAVING; }
int dc_stock_load(void) { return g_refused && dk_state == DOWN; }
int dc_is_shown(int x) { return 3 + x <= __atomic_load_n(&g_shown, __ATOMIC_ACQUIRE); }
void dk_count_shown(void)                    /* with the lock, after a change of anything it looks at */
{
    int n = g_chosen;
    for (int x = 0; x < DS.ours && dk_mode != DC_OFF && !D3.hear.how; x++) {          /* the deck test's song is nobody's choice */
        const struct deckc *const d = &dc_decks[x];
        if (d->in.x >= DC_X_STANDS && n < 3 + x) __atomic_store_n(&g_chosen, n = 3 + x, __ATOMIC_RELEASE);       /* its song is there: from now on that deck stays */
        else if (d->in.x == DC_X_LOADS && n < 3 + x) n = 3 + x;
    }
    __atomic_store_n(&g_shown, n, __ATOMIC_RELEASE);
    for (int x = 0; x < DC_OURS; x++) if (3 + x > n) dc_decks[x].h.side = dc_decks[x].side = -1;
}
void dk_choose_decks(int n) { __atomic_store_n(&g_chosen, n, __ATOMIC_RELEASE); dk_count_shown(); }             /* with the lock */
static int four_wanted(void);
static int g_stay_up;                              /* somebody has just asked for one of ours: the ten minutes of sleepy() begin again */
void dk_asked(void) { __atomic_store_n(&g_stay_up, 1, __ATOMIC_RELEASE); }
int xrr_deckc_show(int n)
{
    if (n < 3 || n > 4 || !xrr_mods_on() || dk_known <= 0 || g_refused || dk_state == LEAVING) return -1;
    if (n == 4 && !four_wanted()) xrr_cfg_set("deckc_decks", "4 decks");
    dk_asked();
    if (mode_read() == DC_OFF) xrr_cfg_set("deckc", "mix");
    dc_lock(n - 3); dk_choose_decks(n); dc_unlock();
    return 0;
}
int xrr_deckc_side(int s) { return dc_mode_now() == DC_OFF ? 0 : s < DS.ours && dc_decks[s & 1].side >= 0 ? s + 3 : s + 1; }          /* which deck a side works, for the song list, the menu and the other mods' pads (dc_sign.h) */
int dc_deck_next(int d) { do d = d % 4 + 1; while (d > 2 && !dc_is_shown(d - 3)); return d; }
int xrr_deckc_sign(void) { return xrr_deckc_side(0); }
int xrr_deckc_hand(void)                                /* the one that is light, as desk_in_hand() */
{
    const int l = xrr_deckc_side(0), b = xrr_deckc_side(1), act = __atomic_load_n(&DS.act, __ATOMIC_RELAXED);
    return !l ? 0 : DS.ours > 1 ? DS.last ? b : l : l > 2 ? l : act == 1 ? 2 : 1;          /* with 4 decks each side has its own: the side that was touched last */
}
int xrr_deckc_hands_song(int *kind, uint32_t *id)       /* TAG TRACK (browse/taglist_deck.c): 1 = the hands are on deck 3, and this is its song; 0, 0 = it has none */
{
    *kind = 0; *id = 0;
    const int d = xrr_deckc_hand(); if (d < 3) return 0;
    dc_lock(d - 3);
    if (D.x.state >= XD_LOADING && D.x.state <= XD_ENDED) { *kind = D.x.kind; *id = D.x.id; }
    dc_unlock();
    return 1;
}

/* with the lock: f for each of ours, with that one in work */
void dk_each(void (*f)(void)) { struct deckc *const was = dc_in_work; for (int x = 0; x < DS.ours; x++) { dc_in_work = &dc_decks[x]; f(); } dc_in_work = was; }
int dk_any(int (*is)(void)) { struct deckc *const was = dc_in_work; int y = 0; for (int x = 0; x < DS.ours && !y; x++) { dc_in_work = &dc_decks[x]; y = is(); } dc_in_work = was; return y; }
void dk_whose(void) { static int said; if (D.n != said) { said = D.n; xrr_log("DECKC the next lines are of deck %d", D.n + 3); } }          /* the log's lines say deck 3 or nothing */

/* ---- SHIFT + LOAD in our list while it is off ---- */
static int four_wanted(void) { char v[16] = ""; return xrr_cfg("deckc_decks", v, sizeof v) && v[0] == '4'; }
static int two_wanted(void) { char v[16] = ""; return xrr_cfg("deckc_decks", v, sizeof v) && v[0] == '2'; }
static const char *others(void)                 /* what runs instead of an extra deck, or NULL */
{
    static const char *const OTHER[][2] = { { "groove", "NOT WHILE THE GROOVEBOX IS ON" }, { "decktest", "DECK " DC_NAME " IS OFF DURING THE DECK TEST" },
                                            { "deckdemo", "DECK " DC_NAME " IS OFF DURING THE DEMO" }, { "headroom", "DECK " DC_NAME " IS OFF DURING THE HEADROOM TEST" } };
    char v[16];
    for (unsigned i = 0; i < sizeof OTHER / sizeof *OTHER; i++) if (xrr_cfg(OTHER[i][0], v, sizeof v) && v[0] && strcmp(v, "off")) return OTHER[i][1];
    return NULL;
}
/* The decks that PUSH on a song offers in the list: the DJ's number, also while no extra deck runs yet, for its song switches it on.
 * 2 decks, or nothing but the player's own is possible now: those that are shown */
int xrr_deckc_offers(void)
{
    const int shown = xrr_deckc_shows(), n = four_wanted() && !DS.no_four ? 4 : 3;
    if (!xrr_deckc_ready() || !xrr_mods_on() || rrp_computer_mode() == 1 || D3.hear.how || D3.teach.on || two_wanted() || (dc_mode_now() == DC_OFF && others())) return shown;
    return shown > n ? shown : n;
}
int xrr_deckc_used(void) { return DS.used; }
/* With 3 decks on offer: why it is not 4, for whoever tries. NULL: there is nothing to say */
const char *xrr_deckc_four_why(void) { return xrr_deckc_offers() != 3 ? NULL : four_wanted() ? DS.no_four : "DECK 4 IS OFF. MENU: NUMBER OF DECKS"; }
int dk_wish(const struct dc_song *s, int n)
{
    dc_lock(0); const int may = !DS.wish.on || DS.wish.n == n || xrr_now_ms() - DS.wish.at > WISH_MS;
    if (may) { DS.wish.song = *s; DS.wish.n = n; DS.wish.after = 0; DS.wish.at = xrr_now_ms(); DS.wish.on = 1; }
    dc_unlock();
    return may;
}
const char *dc_wake(const struct dc_song *s, int side)
{
    if (!xrr_cfg_set || dk_known <= 0 || g_refused || !xrr_mods_on() || rrp_computer_mode() == 1) return "DECK " DC_NAME " IS NOT POSSIBLE NOW";
    if (dk_state == LEAVING || (dk_state == UP && (DS.stopped_at || DS.out_at))) return "DECK " DC_NAME " SWITCHED OFF. WAIT, THEN TRY AGAIN";
    const char *const no = others(); if (no) return no;
    if (two_wanted()) xrr_cfg_set("deckc_decks", "3 decks");         /* SHIFT + LOAD says so itself */
    dc_lock(0); DS.wish.on = 0; dc_unlock();
    (void)dk_wish(s, four_wanted() ? side & 1 : 0);
    xrr_cfg_set("deckc", "mix");                 /* the room hears it only after its fader was down once and went up. In the headphones only that fader would do nothing, and nobody knew why (test15) */
    xrr_log("DECKC switched on by SHIFT + LOAD: in the mix, silent until its fader goes up from its lower end");
    return NULL;
}
/* Its song is picked, and the deck still wakes: every screen says LOADING from the press on. With the lock */
int dk_wakes(int n) { return DS.wish.on && DS.wish.n == n && xrr_now_ms() - DS.wish.at <= WISH_MS; }
static void wished(void)                         /* the processor has to be measured first: a second */
{
    if (D.in.ms - DS.wish.at > WISH_MS || (D.n && DS.no_four)) { DS.wish.on = 0; return; }
    if (DS.measured < 1 || !D.h.looked) return;              /* deck 4 comes a little later: it has to know the decks and what is left of the processor, too */
    struct xd_info other;
    if (DS.wish.after && !xd_get(!D.n, &other) && other.state != XD_EMPTY) return;          /* its memory is not free yet */
    DS.wish.on = 0; D.pick = DS.wish.song; if (!DS.wish.after) D.key_at = D.in.ms;          /* else the line that says which deck went stays, until a key */
    dc_press(&D.h, &D.in, DC_K_LOAD, D.n, 1);
}

/* ---- the deck test's last step (deckc.h): the song comes and starts by itself. No side's buttons are taken for it ---- */
enum { H_MEASURE, H_LOAD, H_PLAY, H_RUNS };
static void by_itself(void)
{
    struct dc_cmd play = { DC_C_PLAY, 0 };
    switch (D.hear.todo) {
    case H_MEASURE: if (DS.measured >= RECENT) D.hear.todo = H_LOAD; break;
    case H_LOAD:
        if (D.in.power == DC_P_NONE) { dk_stop_it("THE PLAYER IS TOO BUSY"); break; }
        D.pick = D.hear.song; dc_press(&D.h, &D.in, DC_K_LOAD, 0, 1); D.h.side = -1;
        D.hear.todo = H_PLAY;
        break;
    case H_PLAY: if (D.x.state == XD_READY && D.x.id == D.hear.song.id && !dc_song_reading(D.n)) { dk_obey(&play); D.hear.todo = H_RUNS; } break;
    default: break;
    }
}
int xrr_deckc_hear(int how, int kind, uint32_t id)
{
    static struct dc_song s; int rc = 0;         /* one caller */
    if (how == XRR_DC_STOP) {
        dc_lock(0);
        if (D.hear.how) { D.hear.how = 0; xd_play(D.n, 0); dk_silent(); dk_out_of_mix(); }          /* the poll thread takes the rest down, or the DJ's song comes back (dc_back.c) */
        D.hear.over = 0;
        dc_unlock();
        return 0;
    }
    if (dk_known <= 0 || g_refused || !xrr_mods_on()) return -1;
    if (how == XRR_DC_PHONES && dc_song_find(kind, id, &s)) return -2;
    if (how == XRR_DC_PHONES && dk_state == UP && !D3.hear.how) dc_back_keep(1);                  /* deck 3 is on: its song is for afterwards */
    dc_lock(0);
    if (how >= XRR_DC_MASTER) { if (D.hear.how && D.hear.todo == H_RUNS && D.x.state == XD_PLAYING) D.hear.how = how; else rc = -3; }
    else { D.hear.song = s; D.hear.todo = H_MEASURE; D.hear.over = 0; D.hear.how = how; }
    dc_unlock();
    if (!rc) xrr_log("DECKC asked by the deck test: %s", how == XRR_DC_MASTER ? "it may have a free fader" : how == XRR_DC_XFADER ? "on the crossfader" : "in the headphones");
    return rc;
}
void xrr_deckc_now(struct xrr_deckc_now *o)
{
    struct dc_words w; struct xd_power p; int t;
    memset(o, 0, sizeof *o); o->in_time = -1;
    xd_power(&p);
    dc_lock(0);
    if (D.hear.how) {
        struct dc_more m = { D.x.why, D.x.state == XD_PLAYING ? dc_sync_beats(&D.s, &D.l) : 0, DS.mixing > 985, DS.level < 5, DC_T_NONE };
        o->state = D.hear.todo < H_RUNS ? D.x.state == XD_FAILED && D.hear.todo == H_PLAY ? XRR_DC_ENDED : XRR_DC_COMES : D.x.state != XD_PLAYING ? XRR_DC_ENDED : D.s.st == DC_S_COMING ? XRR_DC_STARTS : XRR_DC_PLAYS;
        dc_words(&D.h, &D.in, &m, &w); memcpy(o->say, w.say, sizeof o->say);
        if (dk_room_hears()) o->fader = D.in.own ? DC_AIR_XF : D.in.seat + 1;
        o->percent = D.in.own ? D.in.pct : 0;
        o->waits = D.hear.how == XRR_DC_XFADER ? !D.in.own || D.in.xf != DC_XF_OPEN : D.hear.how == XRR_DC_MASTER && D.in.seat < 0; o->silent = !o->fader && (m.mixing_at_master || m.level_zero);
        if (o->state == XRR_DC_PLAYS && D.beats && (t = dc_sync_time(&D.s, &D.l, &D.g)) != DC_T_NONE) o->in_time = t == DC_T_IN;
        if (o->state == XRR_DC_COMES && D.hear.todo < H_PLAY) snprintf(o->say, sizeof o->say, "MEASURING");
        else if (DS.stopped_at) { o->state = XRR_DC_ENDED; o->fader = 0; memcpy(o->say, DS.stopped, sizeof o->say); }          /* the guard was just now */
        else if (o->state == XRR_DC_ENDED && D.x.state != XD_FAILED) snprintf(o->say, sizeof o->say, "THE SONG HAS ENDED");
        o->left = p.left - p.costs > 0 ? p.left - p.costs : 0; o->cost = p.costs;
    } else if (D.hear.over) { o->state = XRR_DC_ENDED; memcpy(o->say, DS.stopped, sizeof o->say); }
    dc_unlock();
}

/* ---- "Show me how" (dc_teach.h): only looked at here. Deck C is in the headphones for as long as it is on (deckc_poll) ---- */
static void teaching(void)
{
    if (!D.teach.on) return;
    struct teach_in i = { .ms = D.in.ms, .side = D.h.side, .x = D.in.x, .coming = D.in.x == DC_X_PLAYS && D.s.st == DC_S_COMING, .over = DS.page != DC_PAGE_TEACH, .xf = (uint8_t)D.teach_xf, .pct = (uint8_t)D.teach_pct, .one = D.in.knob ? 2 : D.in.one,
                          .at = D.in.at, .cue = (uint8_t)D.phones, .mixing = DS.mixing, .level = DS.level, .low = D.in.low, .picks = D.in.knob && D.in.mic ? -1 : D.picks,
                          .time = (uint8_t)(D.in.x == DC_X_PLAYS && D.beats ? dc_sync_time(&D.s, &D.l, &D.g) : DC_T_NONE) };
    if (teach_step(&D.teach, &i)) __atomic_store_n(&D.teach_over, 2, __ATOMIC_SEQ_CST);
}

/* ---- every 10 ms ---- */
static const uint8_t STATE[] = { [XD_OFF] = DC_X_NONE, [XD_EMPTY] = DC_X_NONE, [XD_LOADING] = DC_X_LOADS, [XD_READY] = DC_X_STANDS, [XD_PLAYING] = DC_X_PLAYS, [XD_ENDED] = DC_X_STANDS, [XD_FAILED] = DC_X_FAILED };
/* dc_move.c reads this without the lock: field by field, and never empty in between, or a deck that plays seems to stand */
static void put_room(struct dc_room *to, const struct dc_room *o)
{
    #define PUT(x) __atomic_store_n(&to->x, o->x, __ATOMIC_RELEASE)
    PUT(plays); PUT(loaded); PUT(level); PUT(song); PUT(bpm); PUT(tempo); PUT(mt); PUT(range); PUT(itself);
    #undef PUT
}
static void tell_load(void)                      /* how long its song took. BRW_LOAD_TIME is the same for decks 1 and 2 */
{
    if (!D.asked_at || D.x.state == XD_LOADING || D.x.state == XD_EMPTY) return;      /* empty: its thread has not begun with it yet */
    if (D.x.state >= XD_READY && D.x.state != XD_FAILED)
        xrr_log("DECKC_LOAD_TIME deck=%d id=%u ready_ms=%ld read=%u of 1000%s", D.n + 3, (unsigned)D.x.id, xrr_now_ms() - D.asked_at, (unsigned)D.x.loaded, D.x.file_type == RRP_FILE_FLAC ? " FLAC" : "");
    D.asked_at = 0;
}
static void step_deck(unsigned n, int64_t us)          /* the deck in work */
{
    struct dc_cmd c; struct dc_do o; int mode;
    D.in.ms = (long)(us / 1000);                 /* = xrr_now_ms(), which the keys use */
    xd_get(D.n, &D.x); tell_load(); dc_back_look();
    if (D.fade_ms && D.in.ms - D.fade_at >= D.fade_ms) dk_halted();
    const int late_one = dc_busy_look(&c); if (late_one) dk_obey(&c);
    if (n % 2 == 0 || !D.h.looked) for (int d = 0; d < 2; d++) {                 /* also at its first look: deck 4 may come at any n, and a song that is on deck 2 already is no news */
        D.in.d[d].loaded = (uint8_t)DS.room[d].loaded; D.in.d[d].plays = (uint8_t)DS.room[d].plays; D.in.d[d].level = DS.room[d].level;
        D.in.d[d].song = DS.room[d].song; D.in.d[d].itself = DS.room[d].itself;
    }
    if (n % 10 == 0) { D.in.master = (int8_t)dc_room_master(); D.in.lock = (uint8_t)dc_room_lock(); xd_isolator(D.n, dc_room_isolator()); D.in.any = D.hear.how != 0; }
    if (n % 4 == 0) __atomic_store_n(&DS.act, D.in.act = (int8_t)dc_room_active(), __ATOMIC_RELAXED);
    D.in.mode = (uint8_t)dk_mode; D.in.hand = (uint8_t)DS.hand; D.in.sy_player = DS.sy_player; D.in.x = STATE[D.x.state]; D.in.mt = D.x.master_tempo;
    D.in.seat = D.x.out & XD_DECK1 ? 0 : D.x.out & XD_DECK2 ? 1 : -1; dk_headphones();
    if (n % 10 == 0) {
        D.in.view = xrr_cdjview_shows_any && xrr_cdjview_shows_any() ? (xrr_cdjview_info && xrr_cdjview_info(&mode) >= 0 && mode == 3 ? 2 : 1) : 0;
    }
    if (D.x.state == XD_PLAYING && D.in.ms - DS.awake > AWAKE_MS) { DS.awake = D.in.ms; dc_room_awake(); }           /* decks 1 and 2 may stand: no screen saver, no power off */
    const int led = dc_turn_look(n);
    if (D.x.state == XD_PLAYING) {
        if (D.s.st == DC_S_FREE && D.in.ms - D.in_at > 2000) dk_choose_ref();
        D.beats = dc_song_grid(D.n, &D.g); dk_look(us);
        if (D.in.loop == 2 && D.in.n32 % 32) D.s.quiet_us = us + 100000;         /* in a loop that is no whole number of beats there is no distance to the beat */
        if (led == DC_TURN_LEADS) D.s.was_us = us;       /* the hand has it: no distance to the beat counts */
        else {
            if (led == DC_TURN_OVER && D.s.st == DC_S_LOCKED && !D.own) {        /* in sync before the hand came: back on the beat at once, as the player does it */
                if (dc_sync_again(&D.s, &D.l, D.beats ? &D.g : NULL, D.x.bpm_x100, DC_A_STEP, &o) < 0) D.s.st = DC_S_FREE; else dk_orders(&o);
            }
            dc_sync_step(&D.s, &D.l, &D.g, &o); dk_orders(&o);
            dk_follow_master();
        }
    }
    if (D.x.state == XD_FAILED && (D.was != XD_FAILED || D.was_gen != D.x.gen)) { dk_whose(); struct dc_more m = { .why = D.x.why }; struct dc_words w; dc_words(&D.h, &D.in, &m, &w); xrr_log("DECKC the song failed: %s", w.say); D.key_at = D.in.ms; dk_make_room(); }          /* key_at: its reason is said, also when this deck goes from the screen */
    D.was = D.x.state; D.was_gen = D.x.gen;
    dc_hop_look();
    dc_cue_look(); if (D.in.x != DC_X_NONE) dc_song_point(D.n, D.cue);
    if (n % 25 == 12) dk_stands_ready();            /* before any command: D.x is what it is now */
    dk_giving(); dc_left_look(); dk_crossfader(); dc_heard_look(); dc_left_sound(); teaching(); D.in.follow = (uint8_t)dk_follows(); D.in.sync = (uint8_t)dk_sync_light();
    if (DS.wish.on && DS.wish.n == D.n) wished();
    dc_tick(&D.h, &D.in);
    if (D.hear.how) by_itself();
    while (dc_take(&D.h, &c)) dk_obey(&c);
    dc_search_run();
    D.side = D.h.side; dc_led_look();
    if (D.in.x == DC_X_PLAYS && !D.hear.how) D.known |= (uint8_t)(DC_KN_PLAY | (dk_room_hears() ? DC_KN_ROOM : 0));
    D.in.known = D.known;
}
static int its_playing(void) { return D.x.state == XD_PLAYING; }
static void step(unsigned n)
{
    dc_lock(0);
    const int64_t us = xd_clock();
    if (n % 2 == 0) for (int d = 0; d < 2; d++) { struct dc_room now; dc_room_get(d, &now); put_room(&DS.room[d], &now); }          /* once for both */
    if (n % 10 == 0 && dc_phones(&DS.mixing, &DS.level)) DS.mixing = DS.level = 500;         /* not to be read: say nothing of them */
    for (int x = 0; x < DS.ours; x++) { dc_in_work = &dc_decks[x]; step_deck(n, us); }
    dc_in_work = &dc_decks[0]; dk_plays = dk_any(its_playing);
    dk_count_shown();
    dk_costs(D.in.ms);
    if (n % 25 == 0) dk_guard();
    if (DS.out_at || (n % 5 == 0 && dk_mode != DC_OFF && dk_is_off())) dk_ends();
    dc_unlock();
}
/* SYNC in the log, all decks: one line when it is switched, when deck 3's beats leave the MASTER's or come back, and when another deck is the MASTER.
 * On deck 3's own thread while that runs, else on the poll thread: dc_room_beat() has one caller. About four times a second */
static void sync_log(int up)
{
    static struct sy_seen seen[2 + DC_OURS], who; struct dc_room r[2]; struct rrp_status s[2]; int64_t q[2]; uint32_t bar; char t[120]; int ok[2], m = -1;
    for (int d = 0; d < 2; d++) {
        dc_room_get(d, &r[d]); if (!(ok[d] = !rrp_deck_status(d, &s[d]))) return;          /* caught in the middle of a change: the next time */
        if (s[d].master) m = d;
    }
    const int beats = m >= 0 && r[0].plays && r[1].plays && r[0].bpm && r[1].bpm && !dc_room_beat(0, r[0].mt ? r[0].tempo : 0, &q[0], &bar) && !dc_room_beat(1, r[1].mt ? r[1].tempo : 0, &q[1], &bar);
    if (sy_news(&who, m)) xrr_log(m < 0 ? "SYNC no deck is the MASTER" : "SYNC the MASTER is deck %d", m + 1);
    for (int d = 0; d < 2; d++) {
        if (!sy_news(&seen[d], s[d].sync)) continue;
        struct sy_says l = { d + 1, s[d].sync, 0, m + 1, DC_T_NONE, 0 };
        if (beats && m != d) {
            int64_t off = (q[d] - q[m]) & 0xffff; if (off > 0x8000) off -= 0x10000;
            const int64_t apart = (int64_t)r[d].bpm - r[m].bpm; l.time = apart * 200 > r[m].bpm || -apart * 200 > r[m].bpm ? DC_T_TEMPO : DC_T_IN; l.ms = (int)(off * 6000000 / r[m].bpm / 65536);
        }
        sy_line(t, sizeof t, &l); xrr_log("%s", t);
    }
    for (int x = 0; x < DC_OURS; x++) {
    if (!up || x >= DS.ours) { seen[2 + x].known = 0; continue; }
    dc_lock(x);
    int light = dk_sync_light(), has = D.x.state >= XD_READY, ms = 0, k = 0; struct sy_says l = { x + 3, light, D.own, D.ref >= 0 ? D.ref + 1 : m + 1, D.x.state == XD_PLAYING && D.beats && D.s.st != DC_S_OFF ? dc_sync_beside(&D.s, &D.l, &D.g, &ms, &k) : DC_T_NONE, 0 };
    dc_unlock();
    l.ms = ms;
    if (has && sy_news(&seen[2 + x], light)) { sy_line(t, sizeof t, &l); xrr_log("%s", t); }
    }
}
static void *deckc_thread(void *run)
{
    xrr_thread_tag("deckc", "xrr-deckc"); xrr_thread_set_affinity(1ul << XD_CORE);
    xd_worker_prio();                            /* the bar does not wait for CDJ View's drawing */
    for (unsigned n = 0, hands = 0; g_run == (unsigned)(uintptr_t)run; n++) {
        step(n);
        if (dc_obey) dc_obey(n);
        const unsigned now = (unsigned)(dc_decks[0].side + 1) << 2 | (unsigned)(dc_decks[1].side + 1); const int turned = now != hands;
        hands = now;          /* VINYL, DECK 1/2: the other deck's panel at once, not with the next round. */
        if (n % 4 == 0 || turned) dc_show(xrr_now_ms());
        if (n % 25 == 6) sync_log(1);
        usleep(STEP_US);
    }
    __atomic_sub_fetch(&g_threads, 1, __ATOMIC_SEQ_CST);
    return NULL;
}

/* ---- on and off: the poll thread ---- */
static int ways_of(int mode, int fader) { return mode != DC_MIX ? XD_PHONES : fader == DC_F_EMPTY ? XD_PHONES | XD_DECK1 | XD_DECK2 : XD_PHONES | XD_MIX; }
static const char *mix_of(void) { return DS.fader == DC_F_EMPTY ? "on the fader of an empty deck" : DS.fader == DC_F_KNOBS ? DS.four ? "on MIC EQ HI, deck 4 on MIC EQ LOW" : "on MIC EQ HI" : DS.fader == DC_F_ONE ? DS.four ? "on FADER 1, deck 4 on FADER 2, while the hands are on them" : "on FADER 1 while the hands are on it" : "on the crossfader"; }
static void refuse(const char *why) { g_refused = 1; xrr_log("DECKC refused: %s. The rest runs", why); }
static void untouched(void)                         /* the deck in work, as nobody has touched it yet */
{
    dc_init(&D.h); D.side = D.h.side; memset(&D.in, 0, sizeof D.in); D.in.n = (uint8_t)D.n; memset(&D.s, 0, sizeof D.s);
    memset(&D.xf, 0, sizeof D.xf); memset(&D.eq, 0, sizeof D.eq); D.phones = 1; memset(&D.full, 0, sizeof D.full); D.sent = XD_PHONES; D.place = 0; D.new_song = 0; D.picks = 0; D.knob[0] = D.knob[1] = -1;
    lh_init(&D.st); own_init(VOL3); memset(D.back, 0, sizeof D.back); memset(D.trims, -1, sizeof D.trims); D.loud = D.trim = 1; D.eq_was[0] = D.eq_was[1] = D.eq_was[2] = -1;
    D.in.seat = D.in.act = D.in.master = -1; D.ref = -1; D.own = 0; D.in_at = D.next_at = 0; D.halted_at = 0; D.fade_ms = 0; D.set = 0; dc_busy_new(); D.key_at = D.moved_at = 0; memset(&D.x, 0, sizeof D.x); dc_turn_new();
}
static void go_up(int mode)
{
    int rc = xd_start(1);
    if (rc == XD_W_BUSY) return;                 /* the last run, or the deck test's, is still going away */
    if (rc) { refuse(rc == XD_W_MEMORY ? "no memory for it" : "this player's code is not the known one"); return; }
    if (xd_ways(ways_of(mode, DS.fader)) || xd_out(0, XD_PHONES)) { xd_start(0); refuse("the sound's functions are not the known ones, or another mod is in them"); return; }
    if (dc_keys_in()) { xd_start(0); refuse("no place before the other mods' keys"); return; }
    dc_lock(0);
    memset(&dk_watch, 0, sizeof dk_watch); DS.ours = 1; DS.mixer = 0; DS.off_at = 0; DS.stopped_at = 0; DS.out_at = 0; DS.measured = 0;
    untouched(); own_init(&DS.own_vol[1]);
    dc_unlock();
    pthread_t t; pthread_attr_t a; unsigned run = ++g_run;
    g_threads = 1;
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    rc = pthread_create(&t, &a, deckc_thread, (void *)(uintptr_t)run);
    pthread_attr_destroy(&a);
    if (rc) { g_threads = 0; xd_start(0); if (DS.wish.on) { DS.wish.on = 0; dc_lock(0); dk_choose_decks(2); dc_unlock(); } refuse("no thread"); return; }
    dk_mode = mode; dk_state = UP; if (!D3.hear.how) DS.ever = 1;
    xrr_log("DECKC on: in the headphones%s%s", mode != DC_MIX ? " only" : ", and ", mode != DC_MIX ? "" : mix_of());
}
static void go_down(void)
{
    if (xrr_deckc_stock_cancel) xrr_deckc_stock_cancel();
    dk_mode = DC_OFF; dc_lock(0); dk_choose_decks(2); dc_unlock();
    g_run++; dk_state = LEAVING; DS.mixer = 0; dk_plays = 0;
    for (int x = 0; x < DS.ours; x++) { xd_play(x, 0); xd_out(x, XD_NOWHERE); }
}
static int a_test(void), teaches(void);
/* Deck 4 beside deck 3 (deckc_decks = 4 decks). Nothing of deck 3 stops when it comes or goes. It goes as the engine asks for it: first faded out, then its
 * song let go of, and only then its place, for xd_start(1) alone would cut what is heard and keep the song's memory */
enum { F_NOT, F_THERE, F_FADES, F_EMPTIES };
static int g_four;
static void no_four(const char *why)
{
    if (DS.no_four != why) { DS.no_four = why; DS.no_four_at = xrr_now_ms(); xrr_log("DECKC deck 4 does not come: %s", why); }
}
static void four(int want)                       /* the poll thread, while deck 3 is on */
{
    struct xd_info x;
    if (g_four >= F_FADES) {
        if (dc_move_any()) return;               /* its song is on its way to a deck of the player: called off, and that thread still looks at it */
        if (g_four == F_FADES) { xd_eject(1); g_four = F_EMPTIES; return; }
        if (!xd_get(1, &x) && x.state != XD_EMPTY) return;
        dc_lock(1); dc_move_seen(); dc_song_drop(1); dc_unlock();
        xd_start(1); xd_four(0); g_four = F_NOT;
        xrr_log("DECKC deck 4 is off, deck 3 goes on");
        return;
    }
    if (!want) DS.no_four = NULL;
    if (want == (g_four == F_THERE)) return;
    if (!want) {
        dc_lock(1); if (dc_move_busy()) dc_move_off(); dk_silent(); dc_back_drop(); D.h.side = D.side = -1; DS.ours = 1; if (g_chosen > 3) g_chosen = 3; dk_count_shown(); dc_unlock();
        dc_left_off_four(); g_four = F_FADES;
        return;
    }
    const char *const no = xd_four(1);
    if (no) { no_four(no); return; }
    const int rc = xd_start(2);
    if (rc) { xd_four(0); no_four(rc == XD_W_MEMORY ? "NOT ENOUGH MEMORY" : "NOT POSSIBLE NOW"); return; }
    xd_out(1, XD_PHONES);
    dc_lock(1); untouched(); DS.ours = 2; dc_unlock();
    DS.no_four = NULL; g_four = F_THERE;
    xrr_log("DECKC deck 4 is on: SHIFT + LOAD 2, its volume is %s", DS.fader == DC_F_KNOBS ? "MIC EQ LOW" : "FADER 2 while the hands are on it");
}
static void leaving(void)                        /* a place in the mixer is given back in silence; then the hooks go */
{
    if (__atomic_load_n(&g_threads, __ATOMIC_ACQUIRE)) return;
    dc_lock(0); dc_left_off(); dc_unlock();      /* a key may still have the lock, with deck 4 in work */
    if (dc_move_any()) return;
    for (int x = 0; x < DC_OURS; x++) { dc_lock(x); dc_move_seen(); dc_unlock(); }
    dc_show(xrr_now_ms());
    if (xd_start(0) == XD_W_BUSY) return;
    for (int x = 0; x < DC_OURS; x++) dc_song_drop(x);
    xd_four(0); DS.ours = 1; g_four = F_NOT;
    if (DS.stopped_at && xrr_now_ms() - DS.stopped_at < 10000 && !a_test()) return;             /* why it stopped still shows; a test that wants the engine does not wait for that */
    dc_show_off();
    dk_state = DOWN;
    xrr_log("DECKC off");
}
static void number(const char *key, int least, int most, int *to)        /* for the bench; by hand (glibc 2.13) */
{
    char v[12]; int n = 0;
    if (!xrr_cfg(key, v, sizeof v)) return;
    for (const char *c = v; *c >= '0' && *c <= '9' && n < 1000000; c++) n = n * 10 + (*c - '0');
    if (n >= least && n <= most) *to = n;
}
/* Automix, and Radio which is the same engine, mix decks 1 and 2 and leave ours alone: both run together, with 3 decks as with 4. Two
 * things still need decks 1 and 2 themselves. "Empty fader" is a channel of theirs: while Automix is on our deck has its side's FADER, and
 * a song that the room hears on an empty one is faded out first, Automix waits for that (xrr_deckc_apart). And the deck test, which takes
 * the decks for itself: of these two the one that was switched on last runs, and a line says so */
static int g_tell;                               /* 1 Automix, 2 Radio was switched off: said once it can be seen */
static void say_why(int why, int n) { dc_lock(0); D.in.ms = D.key_at = xrr_now_ms(); dc_say_why(&D.h, &D.in, why, n); dc_unlock(); }
static int gives_way(int c)                      /* c: the deck test asks for deck C. 1 = Automix has the decks */
{
    static int was_c, was_a, told; static char text[32];
    int a = xrr_automix_deck && xrr_cfg_set ? xrr_cfg_on("automix", 0) | xrr_cfg_on("radio", 0) << 1 : 0, last = a & ~was_a, dk_give = 0;
    if (a && c && !was_c && !last) {
        if (a & 1) xrr_cfg_set("automix", "off");
        if (a & 2) xrr_cfg_set("radio", "off");
        g_tell = a & 2 ? 2 : 1; a = 0; xrr_log("DECKC is on now, so %s is off", g_tell == 2 ? "Radio" : "Automix");
    }
    was_c = c; was_a = a;
    if (!a || !c) { told = 0; return 0; }
    dc_lock(0);
    if (dk_state != UP || !dk_any(dk_sounds)) {
        dk_give = 1; g_tell = 0; snprintf(text, sizeof text, "%s WAS SWITCHED ON", a & 2 ? "RADIO" : "AUTOMIX");
        if (dk_state == UP) dk_stop_it(text);
        else if (D.hear.how) { snprintf(DS.stopped, sizeof DS.stopped, "%s", text); D.hear.over = 1; D.hear.how = 0; }
    }
    dc_unlock();
    if (dk_give && dk_state != UP) xrr_log("DECKC not now: %s", text);
    if (!dk_give && !told) { told = 1; say_why(DC_W_AUTO_WAITS, a & 2 ? 2 : 1); }
    return dk_give;
}
static int automix_there(void) { return xrr_automix_deck && (xrr_automix_deck(0) || xrr_automix_deck(1)); }
static int beside_auto(int fader)                /* the way into the mix that leaves Automix its two decks */
{
    if (fader != DC_F_EMPTY || !xrr_automix_deck || !(xrr_cfg_on("automix", 0) || xrr_cfg_on("radio", 0))) return fader;
    dc_lock(0); const int heard = dk_state == UP && DS.fader == DC_F_EMPTY && dk_any(dk_sounds); dc_unlock();
    return heard ? fader : DC_F_ONE;
}
int xrr_deckc_apart(void) { return dk_state != DOWN && !D3.hear.how && DS.fader != DC_F_EMPTY; }

/* The setting deckc_teach: on = "Show me how" is wanted. Off by itself when it is left or done, and at power-on */
static int teach_poll(int want)                  /* want: what deck C is switched to. -> what it is meanwhile */
{
    static int first = 1, had; int on = xrr_cfg_on("deckc_teach", 0), over;
    if (first) { first = 0; if (on && xrr_cfg_set) xrr_cfg_set("deckc_teach", "off"); return want; }
    dc_lock(0);
    over = __atomic_exchange_n(&D.teach_over, 0, __ATOMIC_SEQ_CST);          /* taken and cleared in one: the last step says it under the lock, BACK without. Read before the lock and cleared in it, an end in between was lost, and the lesson never ended */
    if (on && !D.teach.on && !over && !had) {
        if (dk_state == UP && D.in.x == DC_X_PLAYS && dk_room_hears()) { dc_say_why(&D.h, &D.in, DC_W_ON_AIR, 0); D.key_at = D.in.ms; over = 1; }
        else { teach_begin(&D.teach, xrr_now_ms()); D.phones = 1; memset(&D.txf, 0, sizeof D.txf); had = 1; DS.mixer = 0; xrr_log("DECKC show me how: begins, headphones only"); }
    }
    if (had && (over || !on || (DS.stopped_at && dk_state != DOWN))) {          /* DOWN: that stop is an old one, the lesson was asked for after it */
        xrr_log("DECKC show me how: %s at step %d", over == 2 ? "all done" : "left", D.teach.t.step + 1);
        D.teach.on = 0; had = 0; over = over ? over : 1;
    }
    if (over) dk_silent();                          /* before it may come into the mix: from the bottom of its fader again */
    dc_unlock();
    if (over && xrr_cfg_set) { if (over == 2 && want == DC_OFF) { xrr_cfg_set("deckc", "mix"); want = DC_MIX; } xrr_cfg_set("deckc_teach", "off"); }          /* who has done it all keeps it. This order: is_off() */
    return had ? DC_PHONES : want;
}
static int teaches(void) { return __atomic_load_n(&D3.teach.on, __ATOMIC_RELAXED); }
/* 1 = a test needs the engine. headroom = log is no test with a question: it waits until this deck stands still by itself */
static int a_test(void)
{
    char v[16] = "";
    if (xrr_tests_deck3 && xrr_tests_deck3() == T3_ENGINE) return 1;
    return xrr_cfg("headroom", v, sizeof v) && !strcmp(v, "log") && !dk_plays;
}
int xrr_deckc_plays(void) { return dk_state == UP && dk_plays; }
int xrr_deckc_there(void) { return dk_state != DOWN; }
/* "On, but asleep": nobody has had a song on Deck 3 or 4, or a side on one of them, for ten minutes. The engine ends and gives back its
 * memory and up to 4.5 % of the sound's processor. deckc_decks stays: PUSH on a song and SHIFT + LOAD offer them as before, and the next song wakes them */
static int g_idle_s = 600;
static int sleepy(void)
{
    static long since; const long now = xrr_now_ms(); struct xd_info x;
    int used = __atomic_exchange_n(&g_stay_up, 0, __ATOMIC_ACQ_REL) || dk_state != UP || D3.hear.how || teaches() || DS.wish.on || DS.mixer || DS.stopped_at || DS.out_at;
    for (int n = 0; n < DS.ours && !used; n++) used = dc_decks[n].side >= 0 || (!xd_get(n, &x) && x.state != XD_EMPTY && x.state != XD_OFF);
    if (used || !since) since = now ? now : 1;
    if (used || now - since < g_idle_s * 1000L) return 0;
    since = 0; return 1;
}
static void fall_asleep(void)
{
    const int n = xrr_deckc_shows();
    const struct xrr_warn w = { "dc sleep", XRR_WARN_INFO, 0, n > 3 ? "DECKS 3 AND 4 ASLEEP" : "DECK 3 ASLEEP", "Load a song there, and it wakes up.", 5000 };
    xrr_log("DECKC asleep: no song on Deck 3 or 4 for %d s. The next one wakes it", g_idle_s);
    if (n > 2 && xrr_warn_say) xrr_warn_say(&w);          /* the view goes from four decks to two: not without a word */
    xrr_cfg_set("deckc", "off");
}
static void look_after(void)
{
    char v[16] = ""; int want = DC_OFF; static int told;
    if (!told && xrr_cfg("deckc_gap", v, sizeof v)) { told = 1; xrr_log("DECKC calls %x %x", (unsigned)(uintptr_t)xrr_deckc_hear, (unsigned)(uintptr_t)xrr_deckc_now); }       /* the bench has no other way to them */
    v[0] = 0;
    number("deckc_gap", DC_HOLDS_US, 900000, &dk_gap_us); number("deckc_left", 0, 1000, &dk_left); number("deckc_idle", 1, 3600, &g_idle_s);
    int hear = D3.hear.how;
    int fader = DC_F_ONE, mix = 0;
    if (xrr_cfg("deckc_fader", v, sizeof v)) fader = !strcmp(v, "left") ? DC_F_LEFT : !strcmp(v, "right") ? DC_F_RIGHT : !strcmp(v, "empty") ? DC_F_EMPTY : !strncmp(v, "mic", 3) ? DC_F_KNOBS : DC_F_ONE;
    DS.four = four_wanted() && !hear && !teaches();
    if (DS.four && fader != DC_F_KNOBS) fader = DC_F_ONE;      /* each on its own side, or each with a knob of its own; the other ways are for three decks */
    fader = beside_auto(fader);
    v[0] = 0; DS.hand = xrr_cfg("deckc_hand", v, sizeof v) ? !strcmp(v, "off") ? DC_H_OFF : DC_H_TAP : DC_H_TAP;
    DS.cueoff = xrr_cfg_on("deckc_cueoff", 0);
    v[0] = 0; DS.vinyl_both = xrr_cfg("deckc_vinyl", v, sizeof v) && !strcmp(v, "both sides");
    v[0] = 0; DS.sy_player = !xrr_cfg("deckc_sync", v, sizeof v) || strcmp(v, "to the beat");
    v[0] = 0;
    want = mode_read();
    want = teach_poll(want);
    if (want != DC_OFF && xrr_cfg_set && sleepy()) { fall_asleep(); want = DC_OFF; }
    if (dk_state == UP) dc_names();
    const int set = want != DC_OFF && !hear;     /* its setting is on: what takes it down now does so for a while */
    if (want == DC_OFF && !hear) { g_refused = 0; for (int x = 0; x < DC_OURS; x++) { dc_lock(x); dc_back_drop(); dc_unlock(); } }
    if (gives_way(hear != 0) && dk_state != UP) return;
    if (g_tell && dk_state == UP && !(xrr_page_open && xrr_page_open())) { say_why(DC_W_AUTO_OFF, g_tell); g_tell = 0; }
    if (DS.stopped_at && dk_state == UP) {
        if (hear) { dc_lock(0); D.hear.over = 1; D.hear.how = 0; dc_unlock(); } else if (xrr_cfg_set) xrr_cfg_set("deckc", "off");
        go_down();
        return;
    }
    if (dk_state == LEAVING) { leaving(); return; }
    if (dk_state == UP && (DS.out_at || (want == DC_OFF && !hear))) {
        dc_lock(0); const int quiet = dk_ends(); dc_unlock();
        if (!quiet) return;
        if (want != DC_OFF && !hear) dc_back_keep(0);          /* switched on again meanwhile: it comes back with its song, paused */
        go_down();
        return;
    }
    const int test = a_test(); if (test) want = DC_OFF;          /* it has the engine for itself, and has asked before (ask/deck3.h); or it asks for deck C with xrr_deckc_hear */
    if (hear) { want = hear == XRR_DC_PHONES ? DC_PHONES : DC_MIX; fader = hear == XRR_DC_MASTER ? DC_F_EMPTY : fader == DC_F_RIGHT ? DC_F_RIGHT : DC_F_LEFT; }
    if (want && fader == DC_F_KNOBS && dc_knobs_in()) fader = DC_F_ONE;
    if (want && dc_left_in() && fader == DC_F_ONE) { fader = DS.four && !dc_knobs_in() ? DC_F_KNOBS : DC_F_LEFT; if (DS.four && fader == DC_F_LEFT) { DS.four = 0; no_four("ITS FADER CANNOT BE READ"); } }          /* the controls cannot be had: the knobs, or the crossfader for deck 3 alone */
    DS.fader = fader;
    if (g_refused || !xrr_mods_on() || rrp_computer_mode() == 1) want = DC_OFF;
    if (dk_state == DOWN) {
        if (!want) { dc_lock(0); dk_choose_decks(2); dc_unlock(); }
        else if (!hear || !automix_there()) go_up(want);
        return;
    }
    if (!want) { if (set) dc_back_keep(test); go_down(); return; }
    four(DS.four);
    if (want == dk_mode && xd_ways_in() == ways_of(want, fader)) return;
    if ((mix = xd_ways(ways_of(want, fader))) != XD_OK && want == DC_MIX) want = DC_PHONES;        /* again until what it had is given back; so long only the headphones */
    static int said;
    if (mix == XD_W_OFF && !said) { said = 1; xrr_log("DECKC no way into the mix on this player's code: headphones only"); }
    dk_mode = want;
}

static int deckc_init(void)
{
    dk_known = dc_room_known() ? 1 : -1;
    if (dk_known < 0) return -1;
    if (dc_keys_in()) { refuse("no place before the other mods' keys"); return -1; }
    return 0;
}
/* With deckc_fader = mic knobs MIC EQ HI and LOW are ours, and FX EQ and RISER, which have them as delivered, wait. On the crossfader or a real fader they are
 * deck 3's bass and highs, and only FX EQ waits. With the side's own channel nobody waits */
static void deckc_poll(void)
{
    static int lent, told; long now = xrr_now_ms();
    look_after();
    dc_led_poll(dk_state == UP);
    if (dk_state == DOWN && (DS.off_at || told)) {             /* SHIFT + LOAD while it is off: a line says so */
        told = DS.off_at && now - DS.off_at < DC_WHY_MS;
        if (!told) DS.off_at = 0;
        dc_show(now);
    }
    if (dk_state == DOWN) sync_log(0);
    int want = dk_state != UP || dk_mode == DC_OFF || D3.hear.how ? 0 : DS.fader == DC_F_KNOBS ? 2 : DS.fader == DC_F_ONE ? 0 : 1;
    if (xrr_fxeq_lend && want != lent) xrr_fxeq_lend(lent = want);
}
const xrr_module xrr_mod_deckc = { .name = "deckc", .init = deckc_init, .poll = deckc_poll, .dynamic = 1 };
