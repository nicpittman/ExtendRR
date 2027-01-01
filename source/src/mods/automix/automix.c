/* automix.c -- ExtendRR: AUTOMIX, from one song to the next like a DJ, until a hand touches something.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * automix = on, or radio = on: the same with the songs of RR Radio's page. The order of things is mix_run.c's; here is what it sees and what it may do. One thread looks at both decks,
 * 20 times a second, and every 4 ms around a start. The key thread only notes what a hand did.
 *   the next song   automix_song.c chooses it; loaded as the song list does it, PLAY and pause as the keys do it (radio.c)
 *   the beats       read as launch on the bar reads them (launch.c); the tempo as the slider sets it (glide.c), which waits
 *   how loud        our own gain and bass behind the player's mixer (fade.c): no fader and no knob of the player is moved.
 *                   If this thread dies, the sound goes back to the player's within three seconds
 * Nothing of the player is patched before it is switched on for the first time (or automix_key = on: SHIFT + SYNC from power-on).
 */
#include "../../platform/bpm.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/panel.h"
#include "../../platform/peek.h"
#include "../autoplay/autoplay.h"
#include "../browse/browse.h"
#include "../browse/library.h"
#include "../glide/glide.h"
#include "../keep/keep.h"
#include "../launch/launch_deck.h"
#include "../radio/radio.h"
#include "../wave/wave.h"
#include "../../ui/ui.h"
#include "auto_way.h"
#include "automix_int.h"
#include "automix_keys.h"
#include "fade.h"
#include "../decks/decks.h"
#include "../deckc/deckc.h"
#include "../../ask/busy.h"

XRR_MAY_LACK(xrr_xd_in_use);
XRR_MAY_LACK(xrr_keep_sounds);
XRR_MAY_LACK(xrr_deckc_apart);      /* ../deckc/deckc.h */
/* It mixes decks 1 and 2 only. Decks 3 and 4 are the DJ's: in its way are only those that need a channel of 1 and 2 */
static int extra_blocks_mix(void)
{
    return xrr_xd_in_use && xrr_xd_in_use() && !(xrr_deckc_apart && xrr_deckc_apart());
}
XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_panel_add);

#define FULL_US  20000                           /* everything but the beats is read no more often than this */
#define NO_GRID  5000                            /* ms: a song has no beats if they are not there by then */
#define SAY_MS   5000
#define OPEN_MS  10000                           /* the window stays so long after it was opened and after the knob was used, then it is one line */
#define TURN_MS  300                             /* it opened or folded so shortly before the key: meant was what was there before. A double press is one */
#define BAR_MS   200                             /* held for longer than a press takes: the bar says what is coming */
#define NEAR_S   45                              /* and it is back so long before a mix */

static int g_ready; static volatile int g_refused;
static volatile int g_state, g_problem;          /* mx_run.st and .problem, for the other threads */
/* ---- from here on automix's thread only ---- */
static struct mx_run g_m; static struct mx_look g_l; static struct mx_port g_p;
static struct seen {                             /* a deck */
    uint32_t state, id, gen; int kind, odd, tried; long there_ms;
    struct ref look, ref; struct mx_song s; struct xrr_phrase ph[PHR_MAX / 4]; int phs; uint8_t open; struct rrp_mix x; uint8_t master;
} g_d[2];
static struct am_song g_next, g_now;             /* the next one and the one that plays, by name */
static uint32_t g_now_rec, g_asked, g_next_rec;
static int g_busy, g_gone, g_key; static long g_gone_ms;
static int g_away, g_vis, g_line; static long g_open_ms, g_turn_ms;         /* put away by hand, for this song; it can be seen, and only as the line; opened, by itself or by hand; it opened or folded */
static int g_hand, g_row = -1; static long g_hand_ms; static volatile int g_brings;     /* SHIFT + SYNC opened it: the knob is its own, and chooses this row, -1 = none yet; xrr_automix_brings */
static int g_radio;                              /* Radio chooses the songs; the last one that was on. The two rows: auto_way.h */

static int wanted(void) { return xrr_mods_on() && auto_on(); }
static int by_hand(void) { return g_m.st > MXS_SETUP ? g_m.change == MXC_HAND : g_l.change == MXC_HAND; }       /* nothing starts by itself: MIX NOW is a mix all the same */
static const char *way_text(void)                /* what is on, for the window */
{
    static const char *const T[2][3] = { { "AUTOMIX", "JUST START", "MANUAL" }, { "RADIO + MIX", "RADIO + START", "RADIO + MANUAL" } };
    return T[g_radio][g_l.change];
}
int xrr_automix_on(void) { return wanted() && __atomic_load_n(&g_state, __ATOMIC_ACQUIRE) != MXS_OFF; }
int xrr_automix_deck(int deck) { (void)deck; return __atomic_load_n(&g_state, __ATOMIC_ACQUIRE) != MXS_OFF; }
int xrr_automix_brings(void) { return __atomic_load_n(&g_brings, __ATOMIC_ACQUIRE); }
static void tell_say(const char *what);          /* automix_tell.h */
static uint32_t name_of(int d, int kind, uint32_t id, uint32_t gen) { (void)d; return (id * 2654435761u ^ (uint32_t)kind << 28 ^ gen * 40503u) | 1u; }      /* the same song loaded again is another one */

/* ------------------------------------ what it sees ------------------------------------ */
static uint32_t own_bpm(int d) { unsigned raw = 0; int unit = 0; return rrp_deck_bpm_grid(d, &raw, &unit) > 0 ? raw * (unit == 10 ? 10u : 1u) : 0; }
static void deck_full(int d)
{
    struct seen *k = &g_d[d]; struct mx_deck *o = &g_l.d[d]; struct rrp_transport t; struct rrp_status s; struct rrp_mix x; uint32_t state = 0, id = 0, w; int kind = 0;
    if (!rrp_deck_rec(d, &state, &kind, &id)) {
        if (state == 18 && (k->state != 18 || k->id != id || k->kind != kind)) { k->gen++; k->tried = k->phs = k->open = 0; k->there_ms = xrr_now_ms(); }
        k->state = state; k->id = id; k->kind = kind;
        o->there = state == 18; o->loading = state == 7; o->rec = o->there ? name_of(d, kind, id, k->gen) : 0;
    }
    int rc = rrp_deck_transport(d, &t, &w), odd = rc == RRP_TR_MOVING || (rc == RRP_TR_RANGE && w >= 2 && w <= 6);       /* as Radio reads it: caught in between, or a time past the end */
    k->odd = odd ? k->odd + 1 : 0;
    if (!odd || k->odd >= 20) { o->plays = !rc && t.playing && o->there; if (!rc) { o->left_ms = t.total_ms - t.elapsed_ms; o->pos_ms = t.elapsed_ms; k->s.len_ms = t.total_ms; } }       /* pos_ms: standing still it is read exactly, see() */
    if (!rrp_deck_status(d, &s)) { o->sync = s.sync; k->master = s.master; }
    if (!rrp_deck_mix(d, &x)) { k->x = x; o->level = x.level; o->low = x.low; o->mid = x.mid; o->high = x.high; o->shut = x.shut; o->side = !x.shut && x.fader >= MX_DEAF && x.level < MX_DEAF; keys_stand(d, x.fader / 256.0f, x.high / 255.0f, x.mid / 255.0f, x.low / 255.0f); }
    o->hand = (uint8_t)rrp_load_by_hand(d);
    o->reach = o->there ? xrr_glide_reach(d) * 100 : 0; o->step = o->reach > 200000 ? 5000 : 0;          /* WIDE: the slider's own steps of half a percent */
}
static void deck_beat(int d)
{
    struct seen *k = &g_d[d]; struct mx_deck *o = &g_l.d[d]; struct ln_sample s = { 0 };
    o->known = 0;
    if (!o->there) { o->armed = 0; return; }
    for (int i = 0; i < 3 && !s.ok; i++) if (xrr_launch_look(&k->look, d, &s)) return;
    o->armed = s.playing != 0;
    if (!s.ok) return;
    g_l.now = s.now_us;
    o->bpm_x100 = s.bpm_x100; o->own_x100 = own_bpm(d); o->beat = s.beat_q16; o->known = k->open && s.bar && s.bpm_x100;
}
static void song(int d)                          /* four times a second: its beats and phrases; they come some time after the song */
{
    struct seen *k = &g_d[d]; struct ref r; struct xrr_phrase ph[PHR_MAX / 4]; uint32_t own = own_bpm(d); int none;
    if (k->state != 18) { g_l.song[d] = NULL; return; }
    none = xrr_launch_ref(&r, d) || !own || k->s.len_ms <= 0;
    if (none) {
        if (k->open) { k->open = 0; g_l.song[d] = NULL; k->there_ms = xrr_now_ms(); }
        if (!g_l.song[d] && xrr_now_ms() - k->there_ms > NO_GRID) { int32_t len = k->s.len_ms; memset(&k->s, 0, sizeof k->s); k->s.len_ms = len; g_l.song[d] = &k->s; g_m.planned = 0; xrr_log("AUTOMIX deck %d: this song has no beat grid", d + 1); }
        return;
    }
    int n = xrr_wave_phrases_copy(d, ph, PHR_MAX / 4);
    if (!k->open || !k->s.first_full) {
        struct xrr_phrase sections[PHR_MAX / 4];
        int count = xrr_wave_key_copy(d, sections, PHR_MAX / 4);
        k->s.first_full = 0;
        for (int i = 0; i < count; i++) {
            if (sections[i].kind != PHR_FULL) continue;
            k->s.first_full = sections[i].beat;
            break;
        }
    }
    if (k->open && r.beats == k->ref.beats && r.g.n == k->ref.g.n && r.g.offset_ms == k->ref.g.offset_ms && own == k->s.bpm_x100 && n == k->phs) return;
    k->ref = k->look = r; k->ref.g.ctx = &k->ref; k->look.g.ctx = &k->look;
    k->s.g = k->ref.g; k->s.beats = r.g.n; k->s.bpm_x100 = own; k->phs = n; memcpy(k->ph, ph, sizeof ph);
    mx_lines(&k->s, k->ph, n);
    k->open = 1; g_l.song[d] = &k->s;
    if (g_m.st == MXS_READY && !g_m.ordered) g_m.planned = 0;
    xrr_log("AUTOMIX deck %d: %u beats, %u.%02u BPM, %d lines, %s", d + 1, (unsigned)k->s.beats, (unsigned)own / 100, (unsigned)own % 100, k->s.lines, k->s.known ? "phrases" : "counted");
}
static int problem(int all)                      /* all: also what matters only before it begins */
{
    struct rrp_mix x[2]; int bad = 0, side = 0;
    if (rrp_deck_mix(0, &x[0]) || rrp_deck_mix(1, &x[1])) return MXP_BLIND;
    if (all) {
        if (extra_blocks_mix()) return MXP_DECK3;
        if (xrr_practice_on && xrr_practice_on()) return MXP_PRACTICE;
        if (xrr_autoplay_get() == 1 && xrr_autoplay_use()) return MXP_AUTOPLAY;              /* else it asks us, and rests */
        if (!xrr_browse_running()) return MXP_LIST;
        if (!am_songs(g_l.d[1].plays ? g_d[1].kind : g_d[0].kind)) return MXP_STICK;
    }
    for (int d = 0; d < 2; d++) if (x[d].level < MX_DEAF) { if (x[d].fader <= x[d].cross) bad |= 1 << d; else side = 1; }        /* nobody hears that deck */
    if (by_hand()) return MXP_NONE;              /* the faders are the hand's business then */
    if (bad) return bad == 3 ? MXP_FADERS : bad == 2 ? MXP_FADER2 : MXP_FADER1;
    return x[0].shut ? MXP_TRIM1 : x[1].shut ? MXP_TRIM2 : side ? MXP_CROSS : MXP_NONE;
}
static void see(int slow)
{
    static int64_t full; int64_t now = xrr_launch_now(); char v[12];
    if (slow || now - full >= FULL_US) { full = now; for (int d = 0; d < 2; d++) deck_full(d); for (int d = 0; d < 2; d++) g_l.d[d].led = g_l.d[d].sync && g_d[!d].master; }
    g_l.now = now;
    for (int d = 0; d < 2; d++) deck_beat(d);
    for (int d = 0; d < 2; d++) if (!g_l.d[d].plays) { int32_t p = xrr_launch_pos(d); g_l.d[d].pos_ms = p > 0 ? (int32_t)((int64_t)p * 10 / 441) : 0; }
    g_l.slow = (uint8_t)slow;
    if (!slow) return;
    for (int d = 0; d < 2; d++) song(d);
    g_l.style = xrr_cfg("automix_style", v, sizeof v) ? !strcmp(v, "quick") ? MX_QUICK : !strcmp(v, "cut") ? MX_CUT : MX_SMOOTH : MX_SMOOTH;
    g_l.change = (uint8_t)auto_change();
    g_l.problem = (uint8_t)problem(g_m.st <= MXS_SETUP);
    g_l.anew = g_m.st == MXS_READY && !(g_m.held | g_m.ordered) && am_stale(&g_next);
}

/* ------------------------------------ what it does ------------------------------------ */
static int free_deck(void) { return !g_m.cur; }
static void now_plays(void)                      /* tell the chooser what is on, once for each song */
{
    int c = g_m.cur; const struct seen *k = &g_d[c]; uint32_t rec = g_l.d[c].rec;
    if (!rec || rec == g_now_rec) return;
    g_now_rec = rec;
    am_plays(c, k->kind, k->id, xrr_glide_reach(c), !(g_next.id == k->id && g_next.kind == k->kind));
    am_name(k->kind, k->id, &g_now);
}
/* its stick is out and it plays on from memory: its record says empty, and a song loaded there would cut it off */
static int plays_on(int d) { int kind; uint32_t id; return xrr_keep_sounds && xrr_keep_sounds(d, &kind, &id) != -1 && rrp_deck_may_play(d); }
static int do_load(void *c, int d, int which)
{
    int rc; struct am_song s = g_next;
    (void)c;
    if (plays_on(d)) return 0;                   /* asked again until it is over */
    now_plays();
    if (which == MXL_AGAIN && !s.id) am_name(g_d[d].kind, g_d[d].id, &s);
    if (which == MXL_HERE && !g_busy) { memset(&s, 0, sizeof s); am_name(g_d[d].kind, g_d[d].id, &s); snprintf(s.why, sizeof s.why, "it ran on deck %d", d + 1); s.hand = 1; }
    if (which == MXL_OTHER && s.id && !g_busy) am_not(&s);
    if (which != MXL_AGAIN && which != MXL_HERE && !g_busy && (rc = am_next(&s, xrr_glide_reach(d), g_l.d[!d].known ? g_l.d[!d].bpm_x100 : 0)) <= 0) { memset(&g_next, 0, sizeof g_next); return rc ? 0 : -1; }
    g_next = s;
    rc = rrp_load_id(d, s.kind, s.id, "of Automix");
    if (rc == -5) return 0;                      /* somebody pressed LOAD for that deck just now: mix_run.c sees it in the next round */
    if (rc != 1 && ++g_busy < 10) return 0;      /* the deck is busy: the same one once more */
    g_busy = 0; g_asked = g_next_rec = name_of(d, s.kind, s.id, g_d[d].gen + 1);
    return 1;
}
static uint32_t do_asked(void *c) { (void)c; return g_asked; }
static int  do_play(void *c, int d, int on) { (void)c; return xrr_radio_press(d, on); }
static void do_fade(void *c, int d, float v, float b, int ms) { (void)c; xrr_fade_set(d, v, b, ms); }
static int  do_heard(void *c, int d, float *v, float *b) { float x = 1, y = 1; int own = xrr_fade_heard(d, &x, &y); (void)c; if (v) *v = x; if (b) *b = y; return own; }
static void do_tempo(void *c, int d, int32_t ppm) { (void)c; if (xrr_glide_to(d, ppm)) xrr_log("AUTOMIX deck %d: its tempo cannot be set", d + 1); }
static int  do_home(void *c, int d) { (void)c; if (xrr_glide_reach(d) >= 5000) return 0; xrr_glide_home(d, 0); return 1; }       /* WIDE: mix_run.c goes home in steps of half a percent, on the bars */
static void do_slider(void *c, int d) { (void)c; xrr_glide_free(d); }
static void do_say(void *c, const char *what, int a, int b) { (void)c; xrr_log("AUTOMIX %s (%d, %d)", what, a, b); tell_say(what); }
static void do_tone(void *c, int d, float mid, float high, int ms) { (void)c; xrr_fade_tone(d, mid, high, ms); }
static void do_echo(void *c, int d, int what, int us, float level) { (void)c; xrr_fade_echo(d, what, us, level); }

#include "sync_back.h"

/* ------------------------------------- the window ------------------------------------- */
static const char *const PROBLEM[] = { "", "Press PLAY to start", "Waits until one song ends or its fader is down", "Fader 1 is down: raise it to hear deck 1", "Fader 2 is down: raise it to hear deck 2",
    "Both faders are down: raise them", "The crossfader silences a deck: put it in the middle", "TRIM 1 is closed: turn it up to hear deck 1", "TRIM 2 is closed: turn it up to hear deck 2", "Waits for a stick with songs", "Needs the ExtendRR song list: MENU, Song list", "Waits until Deck 3 or 4 is faded out",
    "Beatmatching is on: switch it off first", "AUTO PLAY is on: switch it off first", "The faders cannot be read on this firmware" };
static const char *const BRIEF[] = { "", "Press PLAY", "Waits for one song", "Fader 1 is down", "Fader 2 is down", "The faders are down", "Crossfader: middle", "TRIM 1 is closed", "TRIM 2 is closed", "Waits for a stick", "Needs ExtendRR list", "Waits for Deck 3 or 4", "Beatmatching is on", "AUTO PLAY is on", "Not on this firmware" };       /* for the one line */
static const char *const WRONG[][2] = { [MXP_FADER1] = { "FADER 1 IS DOWN", "Push it up to hear deck 1" }, [MXP_FADER2] = { "FADER 2 IS DOWN", "Push it up to hear deck 2" }, [MXP_FADERS] = { "BOTH FADERS ARE DOWN", "Push them up" }, [MXP_CROSS] = { "CROSSFADER SILENCES A DECK", "Put it in the middle" }, [MXP_TRIM1] = { "TRIM 1 IS CLOSED", "Turn it up to hear deck 1" }, [MXP_TRIM2] = { "TRIM 2 IS CLOSED", "Turn it up to hear deck 2" } };
static const char *const TOUCHED[] = { "", "the fader", "the crossfader", "the EQ", "TRIM", "the jog wheel", "PLAY", "CUE", "TEMPO", "a deck", "SYNC", "LOAD", "SEARCH" };
static const char *const GONE[] = { "Switched off: you mix", "No more songs load", "The next song does not start", "That was the last song", "All mods are off", "AUTO PLAY is on now", "Deck 3 or 4 is in use" };
#include "automix_tell.h"
static void clock_text(char *o, size_t n, const char *what, int s) { snprintf(o, n, "%s %d:%02d", what, s / 60, s % 60); }
static void in_text(char *o, size_t n, const char *what, int64_t beat)        /* until that beat of the song that plays: in beats, as a DJ counts, or minutes while that is far */
{
    const struct mx_deck *k = &g_l.d[g_m.cur]; int left = (int)((beat - k->beat + 65535) >> 16);
    if (left > 64 && k->bpm_x100) clock_text(o, n, what, (int)(left * 6000LL / k->bpm_x100)); else snprintf(o, n, "%s %d BEAT%s", what, left < 1 ? 1 : left, left > 1 ? "S" : "");
}
static void wrong_text(struct am_win *w, int p)
{
    w->colour = AMW_AMBER; w->word[0] = w->side[0] = 0;
    if (p >= MXP_FADER1 && p <= MXP_TRIM2) { snprintf(w->head, sizeof w->head, "%s", WRONG[p][0]); snprintf(w->main, sizeof w->main, "%s", WRONG[p][1]); } else snprintf(w->main, sizeof w->main, "%s", PROBLEM[p]);
    snprintf(w->brief, sizeof w->brief, "%s", BRIEF[p]);
}
enum { MV_BASS, MV_MID, MV_VOL, MV_HIGH, MV_N };
static struct { float was[MV_N][2]; long at, last[MV_N][2]; int8_t way[MV_N][2]; } g_mv;          /* what Automix turns, read from what is heard, not from the plan: [MV_][deck], and which way it went last, and when */
static int moves(int what, int d, long now) { return g_mv.way[what][d] && now - g_mv.last[what][d] < (what == MV_BASS ? 4000 : 1500) ? g_mv.way[what][d] : 0; }        /* the bass goes over in a moment: that is shown a little longer */
static void watch(long now)
{
    int all = now - g_mv.at >= 240; if (all) g_mv.at = now;
    for (int d = 0; d < 2; d++) {
        float at[MV_N] = { 1, 1, 1, 1 }; xrr_fade_heard(d, &at[MV_VOL], &at[MV_BASS]); xrr_fade_tones(d, &at[MV_MID], &at[MV_HIGH]);
        for (int i = 0; i < MV_N; i++) {
            float x = at[i], by = x - g_mv.was[i][d];
            if (!g_l.d[d].plays) { g_mv.was[i][d] = x; g_mv.way[i][d] = 0; continue; }          /* set before it starts: nobody hears that */
            if (!all) continue;
            if (by > .004f || by < -.004f) { g_mv.way[i][d] = by > 0 ? 1 : -1; g_mv.last[i][d] = now; }
            g_mv.was[i][d] = x;
        }
    }
}
static int now_text(char *o, size_t n, long now)         /* what moves now, in words. 0 = nothing */
{
    static const char *const WHAT[] = { "BASS", "MIDS", "VOLUME", "HIGHS" };
    /* Volume is moving throughout the blend. Surface it when both faders move,
     * then show the bass handover once it reaches the middle. */
    static const int ORDER[] = { MV_VOL, MV_BASS, MV_MID, MV_HIGH };
    for (int j = 0; j < MV_N; j++) {
        int i = ORDER[j];
        if (g_m.swapped && (i == MV_VOL || i == MV_BASS)) i = i == MV_VOL ? MV_BASS : MV_VOL;
        int a = moves(i, 0, now), b = moves(i, 1, now);
        if (a * b < 0 && i == MV_MID) snprintf(o, n, "MIDS: DECK %d BACK, DECK %d IN", a < 0 ? 1 : 2, a < 0 ? 2 : 1);
        else if (a * b < 0) snprintf(o, n, "%s: DECK %d OUT, DECK %d IN", WHAT[i], a < 0 ? 1 : 2, a < 0 ? 2 : 1);
        else if (a > 0 && b > 0) snprintf(o, n, "%s: DECKS 1 AND 2 UP", WHAT[i]);
        else if (a || b) snprintf(o, n, "%s: DECK %d %s", WHAT[i], a ? 1 : 2, a + b > 0 ? "UP" : "DOWN");
        if (a || b) return 1;
    }
    return 0;
}
static void small_letters(char *t) { for (int i = 1; t[i]; i++) if (t[i] >= 'A' && t[i] <= 'Z') t[i] = (char)(t[i] + 32); }
static void picture(struct am_win *w, long now)  /* both decks as they are heard: the knobs, and what of them the mix lets through */
{
    for (int d = 0; d < 2; d++) {
        static const int BIT[MV_N] = { 4, 2, 8, 1 }; struct am_pic *p = &w->pic[d];
        for (int i = 0; i < MV_N; i++) { int way = moves(i, d, now); if (way > 0) p->up |= (uint8_t)BIT[i]; if (way < 0) p->down |= (uint8_t)BIT[i]; }
        const struct rrp_mix *x = &g_d[d].x; float v = 1, b = 1, mid = 1, high = 1; int lev = x->level > 255 ? 255 : x->level;
        xrr_fade_heard(d, &v, &b); xrr_fade_tones(d, &mid, &high);
        p->knob[0] = x->high; p->now[0] = (uint8_t)(x->high * high); p->knob[1] = x->mid; p->now[1] = (uint8_t)(x->mid * mid); p->knob[2] = x->low; p->now[2] = (uint8_t)(x->low * b); p->knob[3] = (uint8_t)lev; p->now[3] = (uint8_t)(lev * v);
        if (g_m.st >= MXS_START && g_m.st <= MXS_OUT) p->mine = (uint8_t)((g_m.mine & (MXM_TONE << d) ? 3 : 0) | (g_m.mine & (MXM_LOW << d) ? 4 : 0) | (g_m.mine & (MXM_FADER << d) ? 8 : 0));
    }
}
static void next_text(struct am_win *w, int turn)
{
    const struct mx_deck *f = &g_l.d[free_deck()]; uint32_t bpm = g_next.bpm ? g_next.bpm : f->own_x100;
    snprintf(w->word, sizeof w->word, "Next"); snprintf(w->main, sizeof w->main, "%s", g_next.title[0] ? g_next.title : free_deck() ? "the song on deck 2" : "the song on deck 1");
    if (turn && g_next.why[0]) snprintf(w->side, sizeof w->side, "%s", g_next.why);
    else if (g_now.key[0] && g_next.key[0]) snprintf(w->side, sizeof w->side, "%s to %s   " BPM1_F, g_now.key, g_next.key, BPM1(bpm));
    else if (bpm) snprintf(w->side, sizeof w->side, BPM1_F " BPM", BPM1(bpm));
}
static void keys_text(struct am_win *w)          /* the right end of the foot: as much of it as there is room for */
{
    if (!g_key) { snprintf(w->out, sizeof w->out, "Off: menu, Automix"); return; }
    if (g_m.dark) w->out[0] = 0;                 /* PUSH and the fader need the room */
    else if (g_m.st == MXS_READY && g_m.rec[free_deck()]) snprintf(w->out, sizeof w->out, "%s", g_m.change == g_l.change ? way_text() : w->sign);
    else if (ui_text_w(&UI_S, w->foot) < 200) snprintf(w->out, sizeof w->out, ui_text_w(&UI_S, w->foot) > 120 || xrr_now_ms() / 4000 % 2 ? "BACK: back" : "HOLD SHIFT + SYNC: off");
    snprintf(w->key, sizeof w->key, "SHIFT + SYNC: open");
}
static int silent(int d) { return g_l.d[d].plays && (g_m.mute >> d & 1); }              /* it runs, and nobody hears it */
static void silent_text(struct am_win *w)        /* nothing is heard: the next song waits for PUSH */
{
    int c = g_m.cur; const struct mx_deck *k = &g_l.d[c];
    if (!g_m.dark) return;
    w->colour = AMW_AMBER; w->rows = w->bar = 0; next_text(w, 0); snprintf(w->brief, sizeof w->brief, "Deck %d is silent", c + 1); snprintf(w->right, sizeof w->right, "WAITS");
    snprintf(w->head, sizeof w->head, k->plays ? "DECK %d IS SILENT" : "SONG %d HAS ENDED", c + 1);
    snprintf(w->foot, sizeof w->foot, "PUSH: deck %d starts%s", 2 - c, !k->plays ? "" : k->shut ? "   TRIM up: continue" : k->side ? "   Crossfader back: continue" : "   Fader up: continue");
}
/* the knob's row. Without a planned mix there is nothing to wait with; before it is ready only SETTINGS */
enum { ROW_NOW, ROW_WAIT, ROW_OTHER, ROW_NEXT, ROW_CHANGE, ROW_STYLE, ROW_SETTINGS };
static int row_count(void) { return g_m.st == MXS_SETUP ? 1 : g_m.change == MXC_MIX ? AM_ROWS : AM_ROWS - 1; }
static int row_in(int i, int n) { return i < 0 ? -1 : n == 1 ? ROW_SETTINGS : n == AM_ROWS || !i ? i : i + 1; }
static int row_is(int i) { return row_in(i, row_count()); }
static void row_opens(void) { if (g_row < 0 && row_count() == AM_ROWS) g_row = ROW_WAIT; }        /* where there is no WAIT on nothing, until TURN: a PUSH from habit never starts a mix */
/* The three settings, by the menu's own rows and words (radio/radio_rows.c, menu/settings.c). to: what PUSH makes of it, the next choice; MANUAL twice would be off, so it is passed over */
static const char *setting(int row, int to)
{
    static const char *const CH[] = { "MANUAL", "JUST START", "MIX" }, *const ST[] = { "SMOOTH", "QUICK", "CUT" }; static const int AT[] = { [MXC_MIX] = 2, [MXC_START] = 1, [MXC_HAND] = 0 };
    int radio = auto_radio(), k = AT[auto_change()];
    if (row == ROW_NEXT) return (to ? !radio : radio) ? "RADIO" : to && !k ? "" : "MANUAL";
    if (row == ROW_CHANGE) return CH[to ? k == 2 ? !radio : k + 1 : k];
    return row == ROW_STYLE ? ST[to ? (g_l.style + 1) % 3 : g_l.style] : "";
}
static void set_row(int row)
{
    const char *to = setting(row, 1); char v[16]; int i = 0;
    if (!*to) return;
    do v[i] = to[i] >= 'A' && to[i] <= 'Z' ? (char)(to[i] + 32) : to[i]; while (to[i++]);
    if (row == ROW_NEXT) xrr_radio_set(RR_NEXT, !strcmp(v, "radio"));
    else if (row == ROW_CHANGE) xrr_radio_set(RR_CHANGE, *v == 'm' ? v[1] == 'i' ? 2 : 0 : 1);
    else { xrr_cfg_set("automix_style", v); g_l.style = *v == 'q' ? MX_QUICK : *v == 'c' ? MX_CUT : MX_SMOOTH; if (!g_m.ordered) g_m.planned = 0; }
    xrr_log("AUTOMIX window: %s = %s", row == ROW_NEXT ? "Next song" : row == ROW_CHANGE ? "Change" : "Mix", v);
}
static void row_words(struct am_win *w)
{
    static const char *const T[] = { "MIX NOW", "WAIT", "OTHER SONG", "NEXT SONG", "CHANGE", "MIX", "SETTINGS" };
    w->rows = row_count(); w->row = g_row;
    for (int i = 0; i < w->rows; i++) { int r = row_is(i); const char *v = setting(r, 0); snprintf(w->chip[i], sizeof w->chip[i], "%s%s%s", T[r], *v ? ": " : "", v); }
}
static void row_help(struct am_win *w)           /* on a setting: what PUSH does. Nothing changes before that */
{
    int r = row_is(g_row); const char *to = setting(r, 1);
    if (!w->rows || w->rows == 1 || r < ROW_NEXT || r > ROW_STYLE) return;
    w->bar = 0;
    if (*to) snprintf(w->does, sizeof w->does, "PUSH: %s", r == ROW_NEXT ? *to == 'R' ? "Radio chooses" : "your list continues" : r == ROW_CHANGE ? *to == 'J' ? "next song starts" : *to == 'M' && to[1] == 'I' ? "next song is mixed" : "you start the song" : *to == 'S' ? "up to 32 bars" : *to == 'Q' ? "8 bars" : "a cut on beat 1");
    else snprintf(w->does, sizeof w->does, "Off: hold SHIFT + SYNC");
}
static uint32_t next_bpm(void) { const struct mx_song *s = g_l.song[free_deck()]; return s && s->bpm_x100 ? s->bpm_x100 : g_next.bpm; }
static void ready_text(struct am_win *w, long now)
{
    const struct mx_run *m = &g_m; int turn = now / 4000 % 2, third = now / 4000 % 3, secs = m->secs < 0 ? 0 : m->secs;
    if (g_hand) { row_opens(); row_words(w); } else if (g_key) snprintf(w->foot, sizeof w->foot, row_count() == AM_ROWS && g_l.change == MXC_MIX ? "SHIFT + SYNC: MIX NOW, WAIT" : "SHIFT + SYNC: MIX NOW");
    if (!m->rec[free_deck()]) { clock_text(w->right, sizeof w->right, "ENDS IN", secs); clock_text(w->head, sizeof w->head, "LAST SONG, ENDS IN", secs); w->rows = 0; snprintf(w->main, sizeof w->main, "No next song found"); snprintf(w->brief, sizeof w->brief, "Last song"); w->foot[0] = 0; return; }
    next_text(w, turn);
    if (g_hand && third) snprintf(w->side, sizeof w->side, third == 2 ? "BACK: back" : "HOLD SHIFT + SYNC: off");      /* the rows have the foot: it must still say what takes it away, and what ends it */
    if (m->change == MXC_HAND) {
        snprintf(w->does, sizeof w->does, "You start the next song");
        int nw = free_deck() + 1, whole = (g_l.d[m->cur].left_ms + g_l.d[m->cur].pos_ms) / 1000;
        snprintf(w->head, sizeof w->head, "YOU START IT: PLAY ON DECK %d", nw); if (turn) clock_text(w->right, sizeof w->right, "ENDS IN", secs); else snprintf(w->right, sizeof w->right, "PLAY DECK %d", nw);
        if (!g_l.d[m->cur].plays) { w->colour = AMW_AMBER; snprintf(w->head, sizeof w->head, "SONG HAS ENDED: PLAY DECK %d", nw); snprintf(w->right, sizeof w->right, "PLAY DECK %d", nw); return; }
        w->bar = 1; w->filled = whole > 0 && secs <= whole ? 1000 - secs * 1000 / whole : 0;
        return;
    }
    if (m->held) { clock_text(w->right, sizeof w->right, "HELD, ENDS IN", secs); clock_text(w->head, sizeof w->head, "NO MIX, ENDS IN", secs); return; }
    if (m->plan.kind == MX_BLEND) in_text(w->head, sizeof w->head, "MIXES IN", m->plan.from);
    else if (m->plan.kind == MX_CHANGE) in_text(w->head, sizeof w->head, "CUTS IN", m->plan.from);
    else if (m->plan.kind == MX_ECHO) in_text(w->head, sizeof w->head, "ECHO OUT IN", m->plan.from);
    else if (m->plan.kind == MX_FADE) { if (m->plan.clock) clock_text(w->head, sizeof w->head, "FADES OUT IN", secs); else in_text(w->head, sizeof w->head, "FADES OUT IN", m->plan.from); }
    else clock_text(w->head, sizeof w->head, m->change == MXC_START ? "NEXT SONG STARTS IN" : "NEXT SONG IN", secs);
    if (!m->planned) snprintf(w->head, sizeof w->head, "READING THE SONG");
    if (m->problem) wrong_text(w, m->problem);
    if (!m->planned) { snprintf(w->right, sizeof w->right, "READING THE SONG"); return; }
    int nw = free_deck() + 1, on = (int)((m->plan.swap - m->plan.from) >> 16);
    if (m->plan.kind == MX_END) snprintf(w->does, sizeof w->does, "Deck %d starts when %d ends", nw, m->cur + 1);
    else if (third != 1) kind_text(w->does, sizeof w->does, &m->plan, g_l.d[m->cur].bpm_x100, next_bpm());         /* what comes and why; in between how */
    else if (m->plan.kind == MX_CHANGE) snprintf(w->does, sizeof w->does, "Cut: deck %d in, deck %d out", nw, m->cur + 1);
    else if (m->plan.kind != MX_BLEND) snprintf(w->does, sizeof w->does, m->plan.kind == MX_ECHO ? "Deck %d echoes, %d comes in" : "Deck %d fades, %d comes in", m->cur + 1, nw);
    else if (turn || on < 1) snprintf(w->does, sizeof w->does, "First: deck %d without bass", nw);
    else snprintf(w->does, sizeof w->does, "Bass swap %d beats later", on);
    w->bar = 1; w->tick[0] = 250; w->tick[1] = 500; w->tick[2] = 750;
    int whole = m->plan.kind == MX_END ? (g_l.d[m->cur].left_ms + g_l.d[m->cur].pos_ms) / 1000 : m->whole_secs;
    w->filled = whole > 0 && secs <= whole ? 1000 - secs * 1000 / whole : 0;
    clock_text(w->right, sizeof w->right, m->plan.kind == MX_BLEND ? "MIX IN" : m->plan.kind == MX_END ? m->change == MXC_START ? "STARTS IN" : "NEXT IN" : m->plan.kind == MX_ECHO ? "ECHO OUT IN" : m->plan.kind == MX_FADE ? "FADE OUT IN" : "CUT IN", secs);
}
static void mine_text(struct am_win *w)          /* what the hand has in this mix */
{
    const struct mx_run *m = &g_m; int n = 0; char t[48] = "";
    for (int d = 0; d < 2; d++) {
        if (m->mine & (MXM_FADER << d)) n += snprintf(t + n, sizeof t - (size_t)n, "%sfader %d", n ? ", " : "", d + 1);
        if (m->mine & (MXM_LOW << d)) n += snprintf(t + n, sizeof t - (size_t)n, "%sLOW %d", n ? ", " : "", d + 1);
        if (m->mine & (MXM_TONE << d)) n += snprintf(t + n, sizeof t - (size_t)n, "%sEQ %d", n ? ", " : "", d + 1);
        if (n > (int)sizeof t - 1) n = (int)sizeof t - 1;
        if (m->mine & (MXM_BEATS << d)) n += snprintf(t + n, sizeof t - (size_t)n, "%sbeats", n ? ", " : "");
    }
    if (n) { snprintf(w->main, sizeof w->main, "Yours: %s", t); w->side[0] = 0; w->green = 0; }
}
static void mix_text(struct am_win *w, long now)
{
    const struct mx_run *m = &g_m; int old = m->cur + 1, nw = free_deck() + 1, sync = g_l.d[free_deck()].sync, bars = m->swapped ? m->end_bars : m->swap_bars;
    w->colour = AMW_GREEN; w->bar = 2; w->from = m->cur + 1;
    snprintf(w->head, sizeof w->head, m->st == MXS_START ? "DECK %d STARTS" : "DECK %d PLAYS ON", nw);
    if (m->st == MXS_START && m->plan.kind != MX_END && !m->plan.clock) in_text(w->head, sizeof w->head, m->plan.kind == MX_BLEND ? "MIXES IN" : m->plan.kind == MX_ECHO ? "ECHO OUT IN" : m->plan.kind == MX_FADE ? "FADES OUT IN" : "CUTS IN", m->plan.from);          /* it runs up to its place unheard */
    if (m->st == MXS_MIX) {
        int64_t next = m->plan.from + (int64_t)(m->swap_x * (float)(m->plan.to - m->plan.from));
        char t[24]; snprintf(t, sizeof t, m->swapped ? "DECK %d OUT IN" : "BASS SWAPS IN", old); in_text(w->head, sizeof w->head, t, m->swapped ? m->plan.to : next);       /* what comes next; and over it what moves now */
        snprintf(w->does, sizeof w->does, "%s", w->head); small_letters(w->does); if (!now_text(w->head, sizeof w->head, now)) w->does[0] = 0;
    }
    w->filled = m->st == MXS_OUT ? 1000 : (int)(m->x * 1000); w->tick[0] = (int)(m->swap_x * 1000);
    if (m->st == MXS_START) { w->filled = 0; w->bar = 0; if (m->plan.kind == MX_BLEND) snprintf(w->does, sizeof w->does, "First without bass"); else if (m->plan.kind == MX_ECHO) kind_text(w->does, sizeof w->does, &m->plan, g_l.d[m->cur].bpm_x100, next_bpm()); }
    if (m->st == MXS_OUT) snprintf(w->does, sizeof w->does, m->plan.kind == MX_ECHO ? "Deck %d echoes out" : "Deck %d has ended", old);
    if (m->st != MXS_OUT && g_took && now - g_took_ms < SAY_MS) snprintf(w->does, sizeof w->does, "Automix syncs the beats");       /* the light of that key went out: why */
    if (m->st != MXS_MIX) snprintf(w->right, sizeof w->right, m->st == MXS_OUT ? "DONE" : "STARTS NOW");
    else snprintf(w->right, sizeof w->right, m->swapped ? "ENDS IN %d BAR%s" : "BASS SWAP IN %d BAR%s", bars < 1 ? 1 : bars, bars > 1 ? "S" : "");
    if (m->plan.kind == MX_BLEND) {
        w->green = m->locked || sync;
        snprintf(w->main, sizeof w->main, sync ? "SYNC keeps the beats" : m->locked ? "Beats locked" : "Finding the beat");
        mine_text(w);
    } else if (m->plan.kind == MX_FADE && m->st == MXS_MIX) {
        snprintf(w->main, sizeof w->main, "%s", g_next.title); in_text(w->does, sizeof w->does, nw == 2 ? "deck 2 comes in" : "deck 1 comes in", m->plan.swap); small_letters(w->does);
        snprintf(w->head, sizeof w->head, m->swapped ? "DECK %d PLAYS ON" : "DECK %d FADES OUT", m->swapped ? nw : old); if (m->swapped || m->plan.clock) w->does[0] = 0; w->tick[0] = 0;
        snprintf(w->right, sizeof w->right, "FADES OUT"); mine_text(w);
    } else { snprintf(w->head, sizeof w->head, "CHANGES TO DECK %d", nw); snprintf(w->main, sizeof w->main, "%s", g_next.title); w->bar = 0; }
    snprintf(w->brief, sizeof w->brief, m->plan.kind == MX_BLEND ? "Mixing" : m->plan.kind == MX_FADE ? "Fading" : "Changing");
    snprintf(w->foot, sizeof w->foot, now / 4000 % 2 ? "Fader, LOW: you control it" : "PLAY: you take over");
    if (m->st == MXS_MIX && m->waits == MXN_NEW) wrong_text(w, m->cur ? MXP_FADER1 : MXP_FADER2);
    if (m->st == MXS_MIX && m->waits == MXN_OLD) { w->colour = AMW_AMBER; w->green = 0; w->side[0] = 0; snprintf(w->head, sizeof w->head, "PULL FADER %d DOWN", old); snprintf(w->main, sizeof w->main, "The mix is done. You moved that fader"); snprintf(w->brief, sizeof w->brief, "Pull fader %d down", old); }
}
static void yours_text(struct am_win *w)
{
    const struct mx_run *m = &g_m;
    w->colour = AMW_WHITE; snprintf(w->head, sizeof w->head, "YOUR MIX"); snprintf(w->brief, sizeof w->brief, "%s", m->problem ? BRIEF[m->problem] : m->wait ? "YOURS" : "YOUR MIX");
    if (m->wait) snprintf(w->right, sizeof w->right, "BACK IN %d", m->wait); else snprintf(w->right, sizeof w->right, "%s STAYS ON", w->sign);
    if (m->problem) snprintf(w->main, sizeof w->main, "%s", PROBLEM[m->problem]);
    else if (by_hand()) snprintf(w->main, sizeof w->main, "The next song loads when a deck is free");
    else snprintf(w->main, sizeof w->main, "You used %s: you control the mix", TOUCHED[m->touch]);
    if (m->wait) snprintf(w->head, sizeof w->head, "CONTINUES IN %d SECOND%s", m->wait, m->wait > 1 ? "S" : "");
    int q = silent(0) ? 0 : silent(1) ? 1 : -1;
    if (q >= 0 && g_l.d[!q].plays && !silent(!q) && (m->wait || m->beside)) {
        snprintf(w->main, sizeof w->main, m->on[q] == g_l.d[q].rec ? "Deck %d is silent: it gets the next song" : "Deck %d is silent: it plays next", q + 1);
        if (m->beside) clock_text(w->side, sizeof w->side, "in", m->left / 1000 - NEAR_S);
    }
    snprintf(w->foot, sizeof w->foot, !g_l.d[0].plays && !g_l.d[1].plays ? "PLAY: continue" : g_hand || !g_key ? "PUSH: continue" : "SHIFT + SYNC, then PUSH: continue");
}
static void open_it(long now) { g_open_ms = now; }
static int small(long now)                       /* only the line, and the knob is the player's */
{
    const struct mx_run *m = &g_m;
    int near = (m->st >= MXS_START && m->st <= MXS_OUT) || (m->st == MXS_READY && (m->secs <= NEAR_S || m->dark));
    if (m->st == MXS_OFF || m->st == MXS_LEAVE || g_hand) return 0;            /* what a button opened, a button closes; what came by itself goes by itself */
    if (am_covers()) return 1;                   /* nothing comes by itself over the digits */
    return now - g_open_ms > OPEN_MS && (g_away || !near);
}
static void opens(long now)                      /* what opens it by itself, and until when it stays away */
{
    static int was, told; static long told_ms; static uint32_t song;
    const struct mx_run *m = &g_m; uint32_t rec = m->st >= MXS_PICK && m->st <= MXS_OUT ? m->rec[m->cur] : song; long used = keys_used();
    static int dark; if (m->dark && !dark) { g_away = 0; open_it(now); }
    dark = m->dark;
    if (rec != song || was == MXS_OFF) { if (was == MXS_OFF && m->st) open_it(now); song = rec; g_away = told = 0; }
    if (m->st == MXS_YOURS && was != MXS_YOURS && !g_away) open_it(now);
    was = m->st;
    if (m->st && m->problem > MXP_TWO) { if (m->problem != told) open_it(now); told = m->problem; told_ms = now; }       /* it cannot mix: said also when it is away, once */
    else if (now - told_ms > OPEN_MS) told = 0;
    if (g_vis && !g_line && !g_away && used > g_open_ms) open_it(used);          /* not after it was put away: the knob was used before that */
}
static int offers(void) { return (g_m.st == MXS_READY && g_m.rec[free_deck()]) || g_m.st == MXS_YOURS || g_m.st == MXS_SETUP; }         /* something for the knob */
/* TRACK MARK hides whatever panel is on the screen, and brings back what it hid (platform/panel.h) */
static volatile int g_shown = -1, g_tuck;        /* xrr_panel.up: 1 = the window can be seen, 0 = TRACK MARK put it away; else -1, also while it is the line: then that key opens the settings line, as always. g_tuck: 1 = away, 2 = up again */
static int panel_up(void) { int st = __atomic_load_n(&g_state, __ATOMIC_ACQUIRE); return st == MXS_OFF || st == MXS_LEAVE ? -1 : __atomic_load_n(&g_shown, __ATOMIC_ACQUIRE); }
static void panel_ask(int what) { __atomic_store_n(&g_tuck, what, __ATOMIC_RELEASE); __atomic_store_n(&g_shown, what - 1, __ATOMIC_RELEASE); }        /* key thread; in this order: our own thread's window() leaves g_shown alone, or is overruled */
static void panel_hide(void) { panel_ask(1); }
static void panel_show(void) { panel_ask(2); }
static void by_key(long now, long at) { open_it(now); g_hand = 1; g_hand_ms = at; g_row = -1; }       /* it is up, and has the knob */
static void put_away(long now) { g_away = 1; g_hand = 0; g_open_ms = now - OPEN_MS - 1; }
static int tuck(long now)
{
    int what = __atomic_exchange_n(&g_tuck, 0, __ATOMIC_ACQ_REL);
    if (!what || g_m.st == MXS_OFF || g_m.st == MXS_LEAVE) return 0;
    if (what == 1) put_away(now); else by_key(now, xrr_now_ms());
    return 1;
}
/* What a short SHIFT + SYNC goes through, one further with each press and round again */
enum { STEP_LINE, STEP_WINDOW, STEPS };
static void step_to(int step, long now, long at)
{
    if (step == STEP_WINDOW) by_key(now, at);
    else { put_away(now); __atomic_store_n(&g_shown, -1, __ATOMIC_RELEASE); }
}
static int flip(long now)                        /* a short SHIFT + SYNC */
{
    long at; int line = g_line;
    if (!keys_flip(&at) || g_m.st == MXS_OFF || g_m.st == MXS_LEAVE || !g_vis) return 0;       /* under the menu, a list or a message nobody sees it */
    int again = g_turn_ms && at - g_turn_ms < TURN_MS;
    if (again) line = !line;
    if (!line && g_hand && at - g_hand_ms < TURN_MS) return 0;       /* a double press is one */
    int is = line ? STEP_LINE : STEP_WINDOW, to = (is + 1) % STEPS;
    if (is == STEP_WINDOW && !again && !g_hand && offers() && !g_m.dark) to = is;       /* one that came by itself: first the knob is given to it */
    step_to(to, now, at);
    return 1;
}
static void choose(void)                         /* the knob in the window: which row, and PUSH */
{
    int before, by = keys_turned(&before), n = row_count();
    g_l.soon = g_l.later = 0;
    keys_rows(0, g_m.st == MXS_SETUP ? 0 : -1);
    if (g_m.st != MXS_READY) { if (g_m.st != MXS_PICK) g_row = -1; return; }       /* OTHER SONG, and again OTHER SONG: the row stays */
    if (g_m.dark) { g_l.soon = g_l.push; g_l.push = 0; return; }      /* the one thing it offers */
    static int had; int was = had ? row_in(g_row, had) : -1;          /* WAIT comes or goes with a setting: the same one stays chosen */
    if (had && had != n) { g_row = -1; for (int i = 0; i < n && was >= 0; i++) if (row_in(i, n) == was) g_row = i; }
    had = n; row_opens();
    int hit = !before ? g_row : g_row + before < 0 ? 0 : g_row + before >= n ? n - 1 : g_row + before;          /* what PUSH meant: the row as it was then */
    if (by) g_row = g_row + by < 0 ? 0 : g_row + by >= n ? n - 1 : g_row + by;
    keys_rows(g_row, n - 1);
    int row = row_is(hit);
    if (g_l.push && row != ROW_OTHER) { g_l.push = 0; if (row == ROW_NOW) g_l.soon = 1; else if (row == ROW_WAIT) g_l.later = 1; else if (row >= ROW_NEXT && row <= ROW_STYLE) set_row(row); }      /* SETTINGS is the key thread's */
}
static void window(long now)
{
    struct am_win w; const struct mx_run *m = &g_m; int line, held = keys_holds();
    opens(now); watch(now);
    memset(&w, 0, sizeof w);
    snprintf(w.sign, sizeof w.sign, g_radio ? "RADIO" : g_l.change == MXC_MIX ? "AUTOMIX" : "AUTO"); snprintf(w.head, sizeof w.head, "%s", w.sign); snprintf(w.now, sizeof w.now, "%s", g_now.title);
    switch (m->st) {
    case MXS_OFF:
        g_line = g_away = g_hand = 0; __atomic_store_n(&g_shown, -1, __ATOMIC_RELEASE);
        if (!g_gone_ms || now - g_gone_ms > SAY_MS) { g_gone_ms = 0; g_vis = 0; am_window(NULL, 0); keys_window(0, 0, 0); return; }
        w.colour = AMW_WHITE; snprintf(w.right, sizeof w.right, "OFF"); snprintf(w.main, sizeof w.main, "%s", GONE[g_gone]);
        if (g_key) snprintf(w.out, sizeof w.out, "SHIFT + SYNC: on");
        break;
    case MXS_SETUP:
        w.colour = m->problem > MXP_TWO ? AMW_AMBER : AMW_CYAN; snprintf(w.right, sizeof w.right, "WAITS"); snprintf(w.head, sizeof w.head, "%s WAITS", w.sign); snprintf(w.main, sizeof w.main, "%s", PROBLEM[m->problem]); snprintf(w.brief, sizeof w.brief, "%s", BRIEF[m->problem]); if (g_hand) { row_words(&w); w.row = 0; }
        break;
    case MXS_PICK:
        if (m->theirs) { snprintf(w.right, sizeof w.right, "LOADING YOURS"); snprintf(w.head, sizeof w.head, "LOADING YOUR SONG"); snprintf(w.main, sizeof w.main, "Your song is next"); break; }
        snprintf(w.right, sizeof w.right, "LOADING"); snprintf(w.head, sizeof w.head, "LOADING THE NEXT SONG"); if (g_next.id && m->asked) next_text(&w, 1); else snprintf(w.main, sizeof w.main, "Looking for the next song");
        snprintf(w.does, sizeof w.does, g_l.change == MXC_MIX ? g_radio ? "Radio mixes it in" : "Automix mixes it in" : g_l.change == MXC_START ? "Starts automatically" : "You start it"); break;
    case MXS_READY: ready_text(&w, now); row_help(&w); silent_text(&w); break;
    case MXS_START: case MXS_MIX: case MXS_OUT: mix_text(&w, now); break;
    case MXS_YOURS: yours_text(&w); if (now_text(w.does, sizeof w.does, now)) { char *t = strstr(w.does, ": "); if (t) memmove(w.does, t + 2, strlen(t + 2) + 1); small_letters(w.does); } else snprintf(w.does, sizeof w.does, "You control the mix"); break;
    case MXS_LEAVE: w.colour = AMW_WHITE; snprintf(w.right, sizeof w.right, "OFF"); snprintf(w.main, sizeof w.main, "Levels return to the faders"); break;
    }
    line = small(now); if (line) g_hand = 0;
    if (m->st != MXS_OFF && m->st != MXS_LEAVE) keys_text(&w);
    if (!line && m->st > MXS_SETUP && m->st < MXS_LEAVE) { w.decks = 1; picture(&w, now); }
    if (line) {
        int bars = m->end_bars < 1 ? 1 : m->end_bars;
        w.turn = now / 2000 % 4 == 3;
        if (m->st == MXS_PICK) { snprintf(w.right, sizeof w.right, "LOADS"); snprintf(w.brief, sizeof w.brief, m->theirs ? "Your song" : "Next song"); }
        if (m->st == MXS_READY && !m->planned && m->change != MXC_HAND) clock_text(w.right, sizeof w.right, m->held ? "HELD" : "ENDS", m->secs);
        const char *in = strstr(w.right, " IN "); if (in && strncmp(w.right, "MIX", 3)) memmove(w.right, in + 1, strlen(in));       /* CHANGE IN, NEXT IN: IN 4:12 */
        if (m->st == MXS_START) snprintf(w.right, sizeof w.right, "STARTS");
        if (m->st == MXS_MIX) snprintf(w.right, sizeof w.right, "%d BAR%s LEFT", bars, bars > 1 ? "S" : "");
        if ((m->st == MXS_YOURS && !m->wait) || (m->problem && !strcmp(w.brief, BRIEF[m->problem]))) w.right[0] = 0;      /* what is wrong needs the room */
    }
    if (held > BAR_MS && m->st != MXS_OFF && m->st != MXS_LEAVE) w.hold = 1 + (held - BAR_MS) * 1000 / (KEYS_HOLD_MS - BAR_MS);
    if (g_vis && line != g_line) g_turn_ms = now;
    g_line = line; g_vis = am_window(&w, line);
    if (!__atomic_load_n(&g_tuck, __ATOMIC_ACQUIRE)) { if (g_vis && !line) __atomic_store_n(&g_shown, 1, __ATOMIC_RELEASE); else if (panel_up() == 1) __atomic_store_n(&g_shown, -1, __ATOMIC_RELEASE); }
    int loads = g_hand && m->st == MXS_PICK;                         /* the choice comes back: the knob stays here meanwhile */
    keys_window(g_vis && !line, g_vis && !line && ((g_hand && offers()) || loads || m->dark), g_vis && !line && ((g_hand && w.rows) || loads));
}
const char *xrr_automix_help(int radio)
{
    static const char *const ST[] = { NULL, NULL, "On: loading the next song", "On: the next song is mixed in automatically. SHIFT + SYNC: MIX NOW or WAIT", "On: starting the next song", "On: mixing", "On: the last song has ended",
        "On: you control the mix. Automix continues when only one song plays, or with PUSH in its window", "Off: the levels return to the faders" };
    int s = __atomic_load_n(&g_state, __ATOMIC_ACQUIRE);
    if (__atomic_load_n(&g_refused, __ATOMIC_RELAXED)) return "Not on this firmware";
    if (s <= MXS_OFF || s > MXS_LEAVE || __atomic_load_n(&g_radio, __ATOMIC_RELAXED) != radio) return NULL;
    if (s == MXS_READY && auto_change() != MXC_MIX) return auto_change() == MXC_HAND ? "On: the next song is loaded. Press PLAY on that deck, or SHIFT + SYNC and MIX NOW" : "On: the next song starts when this one ends. SHIFT + SYNC and MIX NOW: earlier";
    return s == MXS_SETUP ? PROBLEM[__atomic_load_n(&g_problem, __ATOMIC_RELAXED)] : ST[s];
}

/* ------------------------------------- the marks ------------------------------------- */
enum { MK_NONE, MK_MIX, MK_CUT, MK_START, MK_IN, MK_ECHO, MK_FADE };
static volatile uint32_t g_mark[2];              /* ms << 3 | MK_ */
int xrr_automix_mark(int deck, uint32_t *ms, const char **word)
{
    static const char *const W[] = { "", "MIX", "CUT", "START", "IN", "ECHO", "FADE" }; uint32_t v = deck < 0 || deck > 1 ? 0 : __atomic_load_n(&g_mark[deck], __ATOMIC_ACQUIRE);
    if (!(v & 7) || (v & 7) > MK_FADE) return 0;
    *ms = v >> 3; *word = W[v & 7];
    return 1;
}
static void marks(void)                          /* with every step: they move and go with the plan */
{
    const struct mx_run *m = &g_m; uint32_t to[2] = { 0, 0 }; int c = m->cur, f = !c, at = -1, in = -1, kind = MK_START;
    int on = m->rec[f] && ((m->st == MXS_READY && m->planned && !m->held && m->change != MXC_HAND) || m->st == MXS_START || m->st == MXS_MIX);
    if (on && m->plan.kind == MX_END) at = m->st == MXS_READY ? g_d[c].s.len_ms : -1;
    else if (on && m->plan.kind != MX_NONE && g_l.song[c] && g_l.song[f]) {
        at = m->plan.clock ? (int)((m->plan.from >> 16) * 500) : mx_ms(g_l.song[c], m->plan.from > 0 ? (uint32_t)(m->plan.from >> 16) : 0); in = mx_ms(g_l.song[f], m->plan.line); kind = m->plan.kind == MX_BLEND ? MK_MIX : m->plan.kind == MX_ECHO ? MK_ECHO : m->plan.kind == MX_FADE ? MK_FADE : MK_CUT;
    }
    if (at > 0) to[c] = (uint32_t)at << 3 | (uint32_t)kind;
    if (in >= 0) to[f] = (uint32_t)in << 3 | MK_IN;
    for (int d = 0; d < 2; d++) __atomic_store_n(&g_mark[d], to[d], __ATOMIC_RELEASE);
}

/* ------------------------------------- the thread ------------------------------------- */
static void who(void)                            /* the two rows, and AUTO PLAY MODE and deck 3 */
{
    static int told = -1; int radio = auto_radio(), now = radio << 2 | auto_change();
    if (now != told) xrr_log("AUTOMIX way: %s, %s", radio ? "Radio" : "your songs", now & 3 ? (now & 3) == MXC_HAND ? "manual" : "just start" : "mix");
    told = now;
    if (radio != g_radio) { __atomic_store_n(&g_radio, radio, __ATOMIC_RELAXED); g_away = 0; open_it(xrr_now_ms()); }
    am_by(g_radio);
    if (g_m.st <= MXS_SETUP) return;
    if (xrr_autoplay_get() == 1 && xrr_autoplay_use()) g_l.off = MXO_AUTOPLAY;
    if (extra_blocks_mix()) g_l.off = MXO_DECK3;
}
static int switch_to(int on)                     /* by a key: off is both, on is the one that was on last */
{
    if (on && xrr_cfg_on("automix", 0)) g_radio = 0;                          /* the file says MANUAL */
    if (on && !g_radio && auto_change() == MXC_HAND) xrr_cfg_set("auto_change", "mix");       /* MANUAL twice would be off */
    if (on) xrr_cfg_set(g_radio ? "radio" : "automix", "on");
    else { if (xrr_cfg_on("automix", 0)) xrr_cfg_set("automix", "off"); if (xrr_cfg_on("radio", 0)) xrr_cfg_set("radio", "off"); }
    return wanted();
}
static unsigned automix_step(void)
{
    static long slow_ms, win_ms; static int bar; long now = xrr_now_ms(); int on = wanted(), was = g_m.st, slow = now - slow_ms >= 250, us, ask = keys_ask(), held;
    keys_sync(g_key = xrr_cfg_on("automix_key", 1));
    if (ask == KEYS_ON && !on) g_hand = 1, g_row = -1;
    if (ask && (ask == KEYS_ON) != on) { on = switch_to(ask == KEYS_ON); xrr_log("AUTOMIX %s%s by SHIFT + SYNC", g_radio ? "Radio " : "", on ? "on" : "off"); }
    if (!on && was == MXS_OFF && !g_gone_ms) { keys_clear(); __atomic_store_n(&g_tuck, 0, __ATOMIC_RELEASE); if (g_took) sync_back(); return 50000; }
    if (slow) slow_ms = now;
    g_l.want = (uint8_t)on; g_l.off = 0; if (on) g_l.echo = (uint8_t)xrr_fade_echoes();          /* its memory only once somebody switches this on */
    if (on && (slow || was == MXS_OFF)) who();
    see(slow || was == MXS_OFF);
    keys_take(&g_l); sync_hand(); choose();
    if (!on && !xrr_mods_on()) g_l.off = MXO_MODS;
    g_l.clash = (uint8_t)mx_clash(g_now.keyn, g_next.keyn); g_l.brief = (uint8_t)(g_now.brief | g_next.brief);
    us = mx_step(&g_m, &g_l, &g_p); marks(); tell(was);
    if (g_m.st == MXS_OFF && was != MXS_OFF) {   /* it is over */
        g_gone = g_m.gone_why; g_gone_ms = now;
        if (on && switch_to(0)) xrr_log("AUTOMIX the setting could not be switched off");
        am_songs_free(); g_now_rec = 0; memset(&g_next, 0, sizeof g_next);
        xrr_log("AUTOMIX %soff: %s; %u mixes, %u clean changes, %u at the end of a song", g_radio ? "Radio " : "", GONE[g_gone], g_m.mixes, g_m.changes, g_m.ends);
    }
    if (g_m.st == MXS_READY) {                   /* at any time: a hand may load another one while it waits */
        const struct seen *k = &g_d[free_deck()]; uint32_t rec = g_m.rec[free_deck()];
        if (was != MXS_READY) now_plays();
        if (rec && rec != g_next_rec) { memset(&g_next, 0, sizeof g_next); am_name(k->kind, k->id, &g_next); snprintf(g_next.why, sizeof g_next.why, "you loaded it"); g_next.hand = 1; g_next_rec = rec; }
    }
    if (g_m.st >= MXS_MIX && g_m.st <= MXS_OUT && was < MXS_MIX) tell_heard();
    if (g_m.st == MXS_OUT && was == MXS_MIX) xrr_log("AUTOMIX mixed: the beats were %d us apart at most", (int)g_m.lock.worst);
    __atomic_store_n(&g_problem, g_m.problem, __ATOMIC_RELAXED); __atomic_store_n(&g_state, g_m.st, __ATOMIC_RELEASE);
    __atomic_store_n(&g_brings, on && by_hand() && (g_m.st < MXS_START || g_m.st > MXS_OUT) ? 2 * (g_m.st > MXS_SETUP && g_m.st < MXS_LEAVE) : g_m.st == MXS_SETUP ? g_m.problem == MXP_TWO : g_m.st == MXS_READY ? g_m.dark ? 2 : g_m.rec[free_deck()] != 0 : g_m.st > MXS_SETUP && g_m.st < MXS_LEAVE, __ATOMIC_RELEASE);
    keys_state(g_m.st, g_m.cur);
    held = keys_holds() > BAR_MS;
    if (g_m.st != was || now - win_ms >= (held ? 40 : 200) || held != bar) { win_ms = now; window(now); }
    bar = held;
    if (tuck(now) | flip(now)) window(now);
    return (unsigned)(held && us > 40000 ? 40000 : us);
}
static void *automix_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("AUTOMIX", "xrr-automix");
    for (;;) {
        unsigned us = automix_step();
        usleep(us);
    }
    return NULL;
}

/* ------------------------------------- the module ------------------------------------- */
static int automix_init(void)                    /* only looks: nothing is changed before it is switched on */
{
    static const uint32_t R[][2] = RADIO_WORDS, L[][2] = LAUNCH_WORDS;
    for (unsigned i = 0; i < (sizeof R + sizeof L) / sizeof *R; i++) {
        const uint32_t *k = i < sizeof R / sizeof *R ? R[i] : L[i - sizeof R / sizeof *R]; uint32_t w = 0;
        if (rrp_peek_word(k[0], &w) || w != k[1]) { xrr_log("AUTOMIX_REFUSED 0x%x holds %08x, expected %08x", (unsigned)k[0], (unsigned)w, (unsigned)k[1]); g_refused = 1; return -1; }
    }
    return 0;
}
static int begin_once(void)                      /* 0 = it runs */
{
    pthread_t th; pthread_attr_t at; int rc;
    if (xrr_fade_init()) { xrr_log("AUTOMIX_REFUSED no volume of its own"); return -1; }
    if (!xrr_glide_use()) { xrr_log("AUTOMIX_REFUSED no way to set the tempo"); return -1; }
    if (xrr_wave_reader()) xrr_log("AUTOMIX no phrases: it counts 16 bars");
    g_p = (struct mx_port){ do_load, do_asked, do_play, do_fade, do_heard, do_tempo, do_home, do_slider, do_say, do_tone, do_echo, do_loose, NULL };
    if (!xrr_cfg_on("automix_key", 1)) xrr_cfg_set("automix_key", "on");      /* from now on SHIFT + SYNC does it, until power off or until its row says OFF */
    keys_folds(panel_hide);
    if (keys_start()) { xrr_log("AUTOMIX_REFUSED no keys"); return -1; }
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if ((rc = pthread_create(&th, &at, automix_thread, NULL))) xrr_log("AUTOMIX_REFUSED no thread");
    else {
        static const struct xrr_panel P = { "Auto window", panel_up, panel_hide, panel_show };
        xrr_log("AUTOMIX ready: SHIFT + SYNC on, then its window; held: off"); if (xrr_panel_add) xrr_panel_add(&P);
    }
    pthread_attr_destroy(&at);
    return rc ? -1 : 0;
}
int xrr_automix_start(void)                      /* Automix, Radio and the menu may ask at the same time */
{
    static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&mx);
    if (!g_ready && !g_refused) { if (begin_once()) __atomic_store_n(&g_refused, 1, __ATOMIC_RELAXED); else g_ready = 1; }
    int there = g_ready;
    pthread_mutex_unlock(&mx);
    return there ? 0 : -1;
}
static void automix_poll(void) { if (xrr_mods_on() && (xrr_cfg_on("automix", 0) || xrr_cfg_on("automix_key", 1))) xrr_automix_start(); }       /* its keys, thread and hook come with the first ON */
static void automix_live(int on) { if (on) xrr_automix_start(); }
const xrr_module xrr_mod_automix = { .name = "automix", .init = automix_init, .poll = automix_poll, .dynamic = 1, .live = automix_live };
