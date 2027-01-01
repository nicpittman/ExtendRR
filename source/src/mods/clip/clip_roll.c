/* clip_roll.c -- ExtendRR: Rickroll. Armed once in the menu; the next PLAY shows a film first, then the song starts.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MENU > Fun > Rickroll, or SHIFT + MASTER on either side (rickroll_key = off (default) / on), and the same again takes it back.
 * It is no setting: ExtendRR.txt cannot arm it, and it is off again after one time. While it is armed only the menu says so.
 * CLIPS/rickroll.rrclip, or another name that begins so. Without one the menu's rows are grey and SHIFT + MASTER stays the player's. MASTER without SHIFT, without a film or with a computer stays the player's.
 *
 * The next PLAY on any deck with a song, whether it stands or plays, on the PLAY screen or a view, without SHIFT: the press is kept from
 * the player, the film fills the screen with its sound, 30 seconds or its own length, then the song starts from where it stands; one that
 * plays runs on underneath and is heard again (test11: two presses, as the first one stopped the song). Everything else on the master is
 * silent meanwhile (clip_voice.h), but nothing is stopped or turned: the other deck runs on underneath, and is heard again before the
 * song starts. The microphone comes in after our place and stays. A film without sound mutes nothing. Meanwhile
 *   PLAY on that deck again, SHIFT + BACK, SHIFT + BROWSE, SHIFT + MASTER    the song at once
 *   CUE or a new song on that deck                           the film ends, that key does what it always does, nothing starts by itself
 * A PLAY that comes before the film is read, or while its deck still loads, is kept and waits, EARLY_MS at most; then the song starts and
 * it stays armed. A PLAY that does not fire is in the log, with the reason.
 * In every other case the song starts: the picture does not come up or goes away, a warning, All mods off, a computer. PLAY
 * anywhere else (a list, the menu, no song) is the player's, and it stays armed. Should our thread ever hang, PLAY is
 * the player's again after a second, and the music is back before that.
 *
 * Threads: the key thread only turns g_st; ours, which is there from arming to the end, does the rest; CDJ View's draws.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../platform/stockui.h"
#include "../cdjview/cdjview.h"
#include "../../ask/menu.h"
#include "../../ask/visual_draw.h"
#include "clip_int.h"
#include "../../ask/busy.h"
#include "../decks/decks.h"

#define UP_MS   800                           /* the picture has to be there by then ... */
#define GAP_MS  2500                          /* ... and after that never stay away for longer. The sound runs on meanwhile; 1 s was too strict: it cut out on the player (test10) */
#define SONG_MS 700                           /* after the start: PLAY is still kept, so an eager second press does not stop the song */
#define SAY_MS  6000                          /* a line that says why not */
#define LEAVE_MB 80                           /* for the player */
#define EARLY_MS 2500                         /* a PLAY before the film is there waits for it so long */
#define HUNG_MS 1000                          /* our thread says nothing for so long: PLAY is the player's */
typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef void  (*fn_play)(void *dj, int ch, int a, int b, int c, int e);
XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_arcade_on);
XRR_MAY_LACK(xd_mem_left_mb);
void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue cue[2][VIS_MAX_CUES]);

enum { OFF, GET, ARMED, RUN, RUN2, SONG };    /* RUN + deck: the film; SONG: that deck starts, or just did */
static int g_st, g_ask, g_thread, g_code, g_back, g_cue, g_closed, g_deck, g_key, g_early;   /* g_early: deck + 1 whose PLAY waits for the film. from several threads, so always by __atomic_ */
static long g_say_at, g_t0, g_drawn, g_lives, g_early_at;
static const char *g_say;                     /* why it is not armed, for the menu; NULL = nothing to say */
#define GETA(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SETA(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
static int cas(int from, int to) { return __atomic_compare_exchange_n(&g_st, &from, to, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
static int lives(void) { return xrr_now_ms() - GETA(g_lives) < HUNG_MS; }
int clip_roll_runs(void) { int st = GETA(g_st); return st == RUN || st == RUN2; }
int clip_roll_says(void)
{
    int st = GETA(g_st);
    if (st == ARMED) return ROLL_SAYS_ARMED;
    if (st == GET) return ROLL_SAYS_WAIT;
    return st == OFF && GETA(g_say) && xrr_now_ms() - GETA(g_say_at) < SAY_MS ? ROLL_SAYS_NO : ROLL_SAYS_NOTHING;
}

/* ---- the deck, as launch.c has it ---- */
static void *engine(void) { uint32_t e = 0; return rrp_peek_word(PE_CELL, &e) ? NULL : (void *)(uintptr_t)e; }
static int plays(int d) { void *pe = engine(); return pe ? (CALL(fn_pe_ch, A_PE_ISPLAY)(pe, d) & 0xff) != 0 : 0; }
static int start(int d)
{
    uint32_t pl, inn, dj = 0; uint8_t f = 0;
    void *own = xrr_dj();
    if (rrp_deck_innards(d, &pl, &inn) || rrp_peek_word(inn + PI_DJ, &dj) || rrp_peek(inn + PI_PLAY_FLAG, &f, 1) || !dj || (void *)(uintptr_t)dj != own) return -1;
    CALL(fn_play, A_DJ_PLAY)(own, d, 0, 1, 0, f ^ 1);
    return 0;
}
static int g_miss;                            /* armed, and PLAY did not fire: MISS_... + 16 * deck, for the log */
static const char *const MISS[] = { "", "the player's engine is not there", "no song on that deck", "the menu or a game is up", "a list or a message of the player is up" };
static int may_run(int d)                     /* key thread; also while its song is still loading: early() waits for that */
{
    int miss = !engine() ? 1 : !rrp_deck_song(d) && !rrp_deck_loading(d) ? 2 : xrr_page_open() || (xrr_cdjview_lent && xrr_cdjview_lent()) || (xrr_practice_on && xrr_practice_on()) ? 3
             : rrp_stock_play_screen() != 1 || rrp_stock_elsewhere() || !xrr_mods_on() ? 4 : 0;
    if (miss) SETA(g_miss, miss + 16 * d);
    return !miss;
}
static int roll_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own[2], own_key[2];
    (void)b;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    int st = GETA(g_st), run = (st == RUN || st == RUN2) && lives();
    if (op == RRP_OP_DOWN && run && id == RRP_KEY_BACK && (shift[1] || shift[2])) SETA(g_back, 1);
    if (ch < 1 || ch > 2) return 0;
    int d = (int)ch - 1, take = 0;
    if (op == RRP_OP_DOWN && run && id == RRP_KEY_CUE && st == RUN + d) SETA(g_cue, 1);
    if (id == RRP_KEY_MASTER) {
        take = op == RRP_OP_DOWN && (shift[1] || shift[2]) && xrr_roll_key_on() && !(xrr_arcade_on && xrr_arcade_on()) && rrp_computer_mode() != 1;
        if (take) xrr_roll_set(!GETA(g_ask));
        return rrp_press(&own_key[d], op, take);
    }
    if (op == RRP_OP_DOWN && id == RRP_KEY_CUE && GETA(g_early) == d + 1) SETA(g_early, 0);
    if (id != RRP_KEY_PLAY) return 0;
    if (op == RRP_OP_DOWN && GETA(g_early) == d + 1) { SETA(g_early_at, 0); take = 1; }                  /* again: the song at once */
    else if (op == RRP_OP_DOWN && (st == GET || (st == OFF && GETA(g_ask)) || (st == ARMED && !rrp_deck_song(d))) && lives() && !shift[1] && !shift[2] && !GETA(g_early) && may_run(d)) { SETA(g_early_at, xrr_now_ms()); SETA(g_early, d + 1); take = 1; }
    else if (op == RRP_OP_DOWN && st == ARMED && rrp_deck_song(d) && !shift[1] && !shift[2] && may_run(d)) { SETA(g_back, 0); SETA(g_cue, 0); SETA(g_lives, xrr_now_ms()); take = cas(ARMED, RUN + d); }
    else if (op == RRP_OP_DOWN && run && st == RUN + d) { SETA(g_back, 1); take = 1; }
    else if (op == RRP_OP_DOWN && st == SONG && GETA(g_deck) == d && lives()) take = 1;
    return rrp_press(&own[d], op, take);
}

/* ---- the picture, CDJ View's thread ---- */
static struct vis_canvas *g_c;
static uint16_t *roll_open(void) { g_c = calloc(1, sizeof *g_c); return g_c ? g_c->px : NULL; }
static void roll_close(void) { free(g_c); g_c = NULL; SETA(g_closed, 1); }
static void roll_draw(const struct cdjv_state *s, long now)
{
    static struct vis_state v; static struct vis_cue cue[2][VIS_MAX_CUES];
    struct film *m = clip_take(CLIP_ROLL);
    long t = now - GETA(g_t0);
    xrr_visual_take(s, &v, cue);
    v.now_ms = v.seed = (uint32_t)now; v.scene = VIS_CLIP; v.clip = NULL;
    for (int d = 0; d < 2; d++) v.deck[d].have &= ~(uint32_t)(VIS_TITLE | VIS_ARTIST);
    if (m) {
        uint32_t at = (uint32_t)(t < 0 ? 0 : t) * 441 / 10, p = cv_place(clip_voice(CLIP_ROLL)), whole = clip_frames(&m->f);
        if (m->f.ch && p && p + CLIP_RATE / 2 > at && p < at + CLIP_RATE / 2) at = p;      /* the sound is the clock, if it runs */
        at += SHOW_LEAD;
        v.clip = clip_pixels(m, at < whole ? at : whole - 1);
    }
    v.hint_text = "PLAY or SHIFT + BACK: start the song"; v.hint = (uint8_t)(t < 3000 ? 255 : t < 3500 ? (3500 - t) / 2 : 0);
    vis_draw(&v, g_c);
    if (m) clip_give(CLIP_ROLL);
    SETA(g_drawn, xrr_now_ms());
}
static const struct cdjv_guest GUEST = { "rickroll", roll_open, roll_draw, roll_close };

/* ---- our thread ---- */
static void run(int d)
{
    struct film *m = clip_take(CLIP_ROLL); struct clip_voice *v = clip_voice(CLIP_ROLL);
    uint32_t rec = rrp_deck_song(d);
    long t0 = xrr_now_ms(), most = 0; const char *why = NULL; int song = 1; const int on = plays(d);      /* on: its song runs on underneath, as the other deck's does */
    SETA(g_deck, d); SETA(g_closed, 0); SETA(g_drawn, 0); SETA(g_t0, t0);
    cv_stop(clip_voice(CLIP_VIEW));
    if (m) {
        uint32_t whole = clip_frames(&m->f), n = whole < CLIP_ROLL_MS / 100 * (CLIP_RATE / 10) ? whole : CLIP_ROLL_MS / 100 * (CLIP_RATE / 10);
        most = (long)(n * 10ull / 441);
        if (xrr_cdjview_lend(&GUEST)) why = "the picture is refused";
        else if (m->f.ch && clip_sound_way()) { CV_SET(v->alone, 1); cv_start(v, &m->f, 0, n); clip_sounds(); }
    } else why = "the film is gone";
    for (int n = 0; !why; n++) {
        usleep(10000);
        long now = xrr_now_ms(), seen = GETA(g_drawn);
        cv_alive(v); SETA(g_lives, now);
        if (!on && plays(d)) { why = "the deck plays already"; song = 0; }
        else if (GETA(g_cue)) { why = "CUE"; song = 0; }
        else if (rrp_deck_song(d) != rec) { why = "another song"; song = 0; }
        else if (GETA(g_back)) why = "PLAY or SHIFT + BACK";
        else if (GETA(g_closed)) why = "the picture was put away";
        else if (now - t0 >= most) why = "it was over";
        else if (seen ? now - seen > GAP_MS : now - t0 > UP_MS) why = "no picture";
        else if (!xrr_mods_on()) why = "All mods off";
        else if (n % 50 == 49 && rrp_computer_mode() == 1) why = "a computer has the keys";
    }
    SETA(g_st, song ? SONG : OFF);
    cv_stop(v);
    for (int i = 0; i < 12 && CV_GET(v->muted); i++) usleep(10000);      /* the music first, 50 ms: else the song's first beat would come in with it */
    SETA(g_lives, xrr_now_ms());
    int bad = song && !on && rrp_deck_song(d) == rec && !plays(d) ? start(d) : 0;
    long t1 = xrr_now_ms(); SETA(g_lives, t1);
    if (!GETA(g_closed)) xrr_cdjview_lend(NULL);
    if (m) clip_give(CLIP_ROLL);
    xrr_log("ROLL deck %d: %s after %ld ms; %s", d + 1, why, t1 - t0, !song ? "nothing started" : bad ? "the player's engine is not where it should be: PRESS PLAY" : on ? "the music is back" : "the song starts");
    if (bad) xrr_say_deck(d, "PLAY");
    while (song && !bad && xrr_now_ms() - t1 < SONG_MS) usleep(10000);
}
static const char LOW[] = "Not enough memory for the clip now. Use a shorter clip";
static int claim(int e) { return __atomic_compare_exchange_n(&g_early, &e, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
static void owed(void)                        /* nothing will show: the song that waited starts */
{
    int e = GETA(g_early);
    if (e && claim(e) && !plays(e - 1) && rrp_deck_song(e - 1) && start(e - 1)) xrr_say_deck(e - 1, "PLAY");
}
/* our thread, while it is not running yet: the PLAY that came before the film. armed: the film is there now */
static void early(int armed)
{
    static uint32_t rec; static int was, on;
    int e = GETA(g_early), d = e - 1;
    if (e != was) { was = e; rec = e ? rrp_deck_song(d) : 0; on = e && plays(d); }
    if (!e) return;
    if (!rec) rec = rrp_deck_song(d);                    /* it was still loading */
    if ((!on && plays(d)) || (rec && rrp_deck_song(d) != rec)) { claim(e); return; }
    long waited = xrr_now_ms() - GETA(g_early_at);
    if (armed && rec && claim(e)) {
        SETA(g_back, 0); SETA(g_cue, 0);
        if (cas(ARMED, RUN + d)) xrr_log("ROLL deck %d: its PLAY waited %ld ms for the clip", d + 1, waited);
        else SETA(g_early, e);                /* taken back in this moment: owed() */
    } else if (waited >= EARLY_MS) {
        xrr_log("ROLL deck %d: %s; still armed", d + 1, rec ? "the clip is not read yet, the song starts" : "the song is still loading");
        owed();
    }
}
static void not_armed(const char *say) { SETA(g_say_at, xrr_now_ms()); SETA(g_say, say); }
static void *roll_thread(void *arg)
{
    const char *why; int st;
    (void)arg;
    xrr_thread_tag("ROLL", "xrr-roll");
    int armed = 0;
    while ((st = GETA(g_st)) == GET || st == ARMED) {
        armed |= st == ARMED;
        int is = clip_state(CLIP_ROLL, &why);
        if (is == CLIP_READY && st == GET && cas(GET, ARMED)) xrr_log("ROLL armed: the next PLAY");
        if (is == CLIP_BAD || is == CLIP_NONE) { not_armed(why && !strcmp(why, "NO MEMORY FOR THE CLIP") ? LOW : "The clip cannot be used: the log says why. Convert it again"); cas(st, OFF); SETA(g_ask, 0); }
        if (!xrr_mods_on()) SETA(g_ask, 0);
        if (!GETA(g_ask)) cas(st, OFF);
        SETA(g_lives, xrr_now_ms());
        early(GETA(g_st) == ARMED);
        int miss = __atomic_exchange_n(&g_miss, 0, __ATOMIC_SEQ_CST);
        if (miss) xrr_log("ROLL deck %d: PLAY is the player's: %s; still armed", miss / 16 + 1, MISS[miss % 16]);
        usleep(10000);
    }
    if (st != RUN && st != RUN2) owed();      /* taken back, or a bad clip */
    if (st == RUN || st == RUN2) { run(st - RUN); SETA(g_ask, 0); }
    else if (armed) xrr_log("ROLL not armed any more");
    clip_want(CLIP_ROLL, -1);
    SETA(g_st, OFF);
    SETA(g_thread, 0);
    return NULL;
}

/* ---- arming, poll thread ---- */
static const char NO_ROOM[] = "the player needs its memory itself";
static const char *no_way(void)               /* NULL = all it needs is there */
{
    int left = xd_mem_left_mb ? xd_mem_left_mb() : -1;
    if (!GETA(g_code)) return "the player's code for a start is not as known";
    if (left >= 0 && left < LEAVE_MB + 6) return NO_ROOM;
    if (xrr_onkey_install() || xrr_onkey_claim(roll_key)) return "PLAY can not be borrowed";
    return xrr_cdjview_ready() ? "there is no way to the whole screen" : NULL;
}
static int the_film(void)                     /* the first by name that begins with rickroll; -1 = there is none, and then no Rickroll */
{
    int film = -1;
    for (int i = xrr_clip_count() - 1; i >= 0; i--) if (!strncmp(xrr_clip_name(i), "rickroll", 8)) film = i;
    return film;
}
static void key_poll(void)                    /* the film is there: only then this is asked */
{
    static int way;
    int want = xrr_cfg_on("rickroll_key", 0) && GETA(g_code) && the_film() >= 0;
    if (want && !way) { way = xrr_onkey_install() || xrr_onkey_claim(roll_key) ? -1 : 1; if (way < 0) xrr_log("ROLL_KEY_REFUSED no place before the player: SHIFT + MASTER stays MASTER"); }
    SETA(g_key, want && way > 0);
}
void clip_roll_poll(void)
{
    key_poll();
    if (!GETA(g_ask) || GETA(g_thread) || GETA(g_st) != OFF) return;
    pthread_t th; pthread_attr_t at; int rc = -1;
    const char *why = no_way();
    if (!why) {
        clip_sound_way();                     /* without one: the picture alone */
        clip_want(CLIP_ROLL, the_film());
        SETA(g_say, NULL); SETA(g_thread, 1); SETA(g_st, GET);
        pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        if ((rc = pthread_create(&th, &at, roll_thread, NULL))) { why = "no thread"; SETA(g_st, OFF); SETA(g_thread, 0); clip_want(CLIP_ROLL, -1); }
        pthread_attr_destroy(&at);
    }
    if (why) { not_armed(!strcmp(why, NO_ROOM) ? LOW : "Not armed: the log says why"); SETA(g_ask, 0); owed(); xrr_log("ROLL_REFUSED %s", why); }
}
void clip_roll_begin(void)
{
    static const uint32_t W[][2] = LAUNCH_WORDS;
    int good = 1;
    for (unsigned i = 0; i < sizeof W / sizeof *W && good; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { good = 0; xrr_log("ROLL_REFUSED 0x%x holds %08x, expected %08x", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); }
    }
    SETA(g_code, good);
}

/* ---- the menu ---- */
int xrr_roll_key_on(void) { return GETA(g_key) && xrr_mods_on(); }
int xrr_roll_now(void) { return the_film() < 0 || !GETA(g_code) ? -2 : GETA(g_ask) != 0; }
int xrr_roll_set(int on)
{
    if (xrr_roll_now() == -2) return -1;
    if (on) SETA(g_lives, xrr_now_ms());      /* a PLAY may come before the poll has seen this */
    SETA(g_ask, on);
    if (!on && !cas(ARMED, OFF) && clip_roll_runs()) SETA(g_back, 1);
    return 0;
}
const char *xrr_roll_text(void)
{
    int st = GETA(g_st);
    return !GETA(g_ask) ? "OFF" : st == OFF || st == GET ? "LOADING" : st == ARMED ? "ARMED" : "RUNS";
}
const char *xrr_roll_help(void)
{
    if (the_film() < 0) return "Copy rickroll.rrclip to the folder CLIPS on the stick. ExtendRR Studio makes it from a video";
    const char *say = GETA(g_say);
    return say ? say : xrr_roll_key_on() ? "ARM or SHIFT + MASTER, then PLAY: the music stops, the clip plays, then your song starts" : NULL;
}
