/* decktest.c -- ExtendRR: can this player run 3 decks, or 4? A silent test that can say no, and says why.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   decktest = off (default) / quick / long, followed live. MODS menu > Logs and tests > Deck test. "3 decks" and "4 decks", the words of
 *   the first version, are QUICK.
 *
 * The engine of the extra decks (src/mods/decks) does everything a third and a fourth deck would do: it loads songs from the
 * stick, decodes them, runs Master Tempo, EQ and volume. The result is added up into a number and thrown away. Nothing of it can be
 * heard: the ways out of the engine are never asked for (xd_ways, xd_out are not called here), and its hook writes to nothing of the player's.
 *
 * QUICK runs through the hard cases, one part after the other (dt_plan.h), with 2, 3 and 4 decks. Every part is judged by written rules
 * whose numbers were fixed before (dt_rules.c). A part whose condition breaks (a button is pressed, the screen changes)
 * is run once more; then its answer is NOT KNOWN, never a guess. A NO does not end the test.
 * The songs of decks 1 and 2: PUSH starts them as the test needs them, and between two parts they are kept going (tests/songs.h). When a
 * deck stops all the same the part begins again once both play, up to LOST times.
 * LONG is 20 minutes with a number of decks that passed QUICK, while the DJ plays as always: there the DJ loads the songs.
 *
 * SAFETY: a block that comes more than 2.40 ms after the last one, half a millisecond before a gap, sends the extra decks away within 10 ms
 * (dt_measure.c). They come back once; after the second time, or after a real gap, the part is over. BACK ends everything at once.
 */
#include "decktest_int.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../ask/deck3.h"
#include "../tests/songs.h"
#include "../tests/tests.h"
#include "dt_songs.h"
#include "../../ui/say.h"
#include "../fullcheck/fullcheck.h"

XRR_MAY_LACK(xrr_cfg_set);          /* only in the version with the whole menu */
XRR_MAY_LACK(xrr_page_open);
XRR_MAY_LACK(xrr_fullcheck_leads);

#define READY_MS   30000                         /* an extra deck that takes longer to be ready is a NO */
#define WAIT_MS    300000                        /* nobody answers */
#define FIRST_MS   75000                         /* so much both songs need at the start */
#define SPARE_MS   25000                         /* and so much more than a part takes: near its end a song cannot be measured */
#define CLOSE_US   2400                          /* half a millisecond before a gap */
#define GAP_US     2901
#define BACK_MS    2000                          /* the extra decks were sent away: so long they stay away */
#define MINUTE_MS  60000
#define BOTH_MS    900000                        /* LONG counts only if both decks played for so long */
#define NOTE_MS    6000                          /* why a part was left out, or comes once more: so long it shows */
#define SONGS      8
#define LOST       5

struct dt_test dt_t; struct dt_show dt_s; int dt_scale = 1000;
static int g_gap_div = 1; static char g_did[16];
static volatile int g_mine, g_key, g_turn;       /* what is ours while something is up; PUSH or BACK came; clicks */
static struct {                                  /* the part that runs */
    long at, played, back_at, minute, both_ms, last, fx_ms;
    int loaded, tries, trips, stopped[2], odd[2], turn[2], fails[2], forced; struct dt_did did; int32_t force;
    uint32_t song[2]; char why[56], songs[96]; int32_t v[DT_RULES];
} P;
static struct dt_pick g_pick[SONGS]; static int g_picks, g_turn_at;
static int g_go, g_lost;                         /* PUSH came before both were ready: it starts when they are; how often this part lost a song */
static int g_asked, g_free; static char g_note[72]; static long g_note_at;       /* PUSH came; free: Deck 3 is off for us, -1 = it is being asked for */
static char g_path[2][512];                      /* what decks 1 and 2 play */

/* ------------------------------- the screen and the keys ------------------------------ */
void dt_up(int keys)                             /* a step stays to be read over a list, but there the keys are the player's */
{
    int covered = dt_covered(), step = covered && dt_s.state == DT_GUIDE && dt_s.steps && !dt_warning();
    dt_s.thin = step;
    int up = dt_show(covered && !step ? NULL : &dt_s);
    g_mine = up && !covered ? keys : 0;
    if (!g_mine) g_key = 0;
    dt_steps_strip(step ? dt_s.head : NULL);
}
static void hidden(void) { dt_show(NULL); dt_steps_strip(NULL); g_mine = g_key = 0; }
void dt_away(void) { hidden(); dt_t.stage = DS_IDLE; }
int dt_key(void) { return __atomic_exchange_n(&g_key, 0, __ATOMIC_ACQ_REL); }
int dt_knob(void) { return __atomic_exchange_n(&g_turn, 0, __ATOMIC_ACQ_REL); }
static int decktest_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)       /* key thread; the menu has them first */
{
    static volatile int own[2];
    (void)ch;
    if (id != RRP_KEY_KNOB && id != RRP_KEY_BACK) return 0;
    int back = id == RRP_KEY_BACK, menu = (xrr_page_open && xrr_page_open()) || (xrr_poll_lost && xrr_poll_lost("decktest"));
    if (op == RRP_OP_TURN) {
        int32_t by = 0;
        if (back || menu || !(g_mine & 4) || !key) return 0;
        memcpy(&by, key + 12, 4); __atomic_fetch_add(&g_turn, by > 0 ? 1 : by < 0 ? -1 : 0, __ATOMIC_RELAXED);
        return 1;
    }
    int take = op == RRP_OP_DOWN && g_mine & (back ? 2 : 1) && !menu;
    if (take) g_key = back ? DT_KEY_BACK : DT_KEY_PUSH;
    return rrp_press(&own[back], op, take);
}
static void setting_off(void) { if (xrr_cfg_set && strcmp(g_did, "off")) { strcpy(g_did, "off"); xrr_cfg_set("decktest", "off"); } }

/* ------------------------------- the end of a run ------------------------------ */
static void engine_out(void)
{
    if (dt_t.stage != DS_WAIT && dt_t.stage != DS_LOAD && dt_t.stage != DS_PLAY) return;
    dt_measure_stop();
    int rc = xd_start(0);
    xd_busy(XD_BY_TEST, 0);
    if (rc) xrr_log("DECKTEST the hook could not be taken out (%d)", rc);
    dt_scene_back();
}
static void not_started(const char *why) { xrr_log("DECKTEST not started: %s", why); engine_out(); setting_off(); dt_away(); }
static void broke(const char *why) { char t[80]; not_started(why); snprintf(t, sizeof t, "not started: %s", why); if (xrr_tests_ended) xrr_tests_ended(TS_DECKTEST, "%s", t); dt_save(); }
void dt_ended(const char *how)
{
    const struct dt_plan *q = &dt_t.plan;
    if (xrr_tests_ended) xrr_tests_ended(TS_DECKTEST, "%s, part %d of %d", how, q->at < q->n ? q->at + 1 : q->n, q->n);
}
/* Over before its time: what was measured stays, also of the part that ran; the rest is not known */
static void stop(const char *why, long now)
{
    char t[56]; struct dt_measured m; struct dt_plan *q = &dt_t.plan; struct dt_part *p = &q->p[q->at];
    snprintf(t, sizeof t, "stopped: %s", why);
    dt_ended(t);
    if (q->at < q->n && (dt_t.stage == DS_PLAY || dt_t.stage == DS_LOAD)) { dt_measure_end(&m, now); dt_next(q, m.v, t); dt_log_part(p, &m, P.songs); }
    if (dt_t.stage == DS_PLAY || dt_t.stage == DS_LOAD || dt_t.stage == DS_WAIT) while (q->at < q->n && dt_next(q, NULL, t)) { }
    xrr_log("DECKTEST %s", t);
    engine_out(); setting_off();
    dt_after(now);
}

/* ------------------------------- the start ------------------------------ */
static int sides(int32_t need, struct dt_side s[2])      /* 1 = both are ready */
{
    int ok = 1;
    for (int d = 0; d < 2; d++) {
        dt_side(d, need, !dt_t.leads, &s[d]);
        if (s[d].state == DT_SHORT && so_keeps(d, need)) { s[d].state = DT_READY; snprintf(s[d].say, sizeof s[d].say, "ready"); }
        dt_s.real[d] = s[d].state; snprintf(dt_s.side[d], sizeof dt_s.side[d], "%s", s[d].say);
        ok &= s[d].state == DT_READY;
    }
    return ok;
}
static int wants(void) { return dt_t.stage < DS_ASK || dt_t.stage > DS_PLAY ? 0 : SO_TWO | SO_MASTER | SO_EXTRA | (dt_t.is_long || dt_t.leads ? 0 : SO_TEMPO); }
static void need(void)                           /* what the songs need, in the box */
{
    struct so_say s;
    dt_s.need[0] = dt_s.push[0] = dt_s.head[0] = 0;
    if (so_say(&s, wants())) { snprintf(dt_s.head, sizeof dt_s.head, "%s", s.head); snprintf(dt_s.need, sizeof dt_s.need, "%s", s.line); snprintf(dt_s.push, sizeof dt_s.push, "%s", s.push); }
}
static void ask(long now, int is_long, int decks)
{
    memset(&dt_s, 0, sizeof dt_s);
    dt_t.leads = xrr_fullcheck_leads && xrr_fullcheck_leads();
    dt_t.stage = DS_ASK; dt_t.since = now; dt_t.is_long = is_long; dt_t.decks = decks;
    dt_s.state = DT_ASK; dt_s.is_long = is_long; dt_s.decks = decks; g_key = 0;
    g_go = dt_t.leads; g_lost = g_asked = g_free = 0; g_note[0] = 0;               /* the PUSH that began it all was asked for the songs too */
    xrr_log("DECKTEST asks: play two songs with Master Tempo on and the tempo at +6 %%, then PUSH%s", is_long ? " (LONG)" : "");
}
void dt_start_long(int decks, long now) { ask(now, 1, decks); }
static void coverage(void)
{
    int f[4] = { 0 };
    for (int i = 0; i < g_picks; i++) f[(g_pick[i].kind == 3) * 2 + dt_is_flac(g_pick[i].path)]++;
    xrr_log("DECKTEST songs for the extra decks: USB1 %d MP3 and %d FLAC, USB2 %d MP3 and %d FLAC%s", f[0], f[1], f[2], f[3], g_picks ? "" : "; none in the library: the songs of decks 1 and 2 are used");
}
static void start(long now)
{
    int rc = xd_start(1);
    if (rc == XD_W_BUSY) return;                 /* the last run is still going away */
    g_key = 0;
    if (rc) { broke(rc == XD_W_MEMORY ? "no memory for it" : "this player's code is not the known one"); return; }
    dt_t.stage = DS_WAIT; dt_t.since = now;
    xd_busy(XD_BY_TEST, 1);                      /* from the first part on: the two decks alone are what is compared with */
    dt_measure_bench(dt_scale, g_gap_div, NULL);
    if (dt_measure_start()) { broke("no thread for it"); return; }
    if (dt_t.is_long) dt_long(&dt_t.plan, dt_t.decks); else dt_quick(&dt_t.plan, !dt_t.leads && xrr_cfg_on("decktest_guided", 1), dt_rests());
    for (int n = 0; n < 3; n++) { dt_none(dt_t.sum[n].v); dt_t.sum[n].idle[0] = dt_t.sum[n].idle[1] = -1; }
    if (!dt_t.is_long) { dt_t.have0 = 0; memset(dt_t.passed, 0, sizeof dt_t.passed); }
    g_picks = dt_songs(g_pick, SONGS, 0); g_turn_at = 0; P.tries = 0;
    xrr_log("DECKTEST %s: starts, %d parts, All mods %s, the hidden stock screen %s", dt_t.is_long ? "LONG" : "QUICK", dt_t.plan.n, xrr_cfg_on("mods", 1) ? "on" : "OFF", dt_rests() ? "can rest" : "cannot rest in this build");
    dt_log_limits(); coverage();
    dt_scene(dt_t.plan.p[0].what);
}
static int deck3_off(long now)                   /* 1 = its engine is ours. Before a song of deck 1 or 2 is touched: they are never heard over it */
{
    if (!g_free) { hidden(); g_free = -1; }      /* one question at a time */
    int go = t3_gate(T3_DECKS);
    dt_t.since = now;
    if (go == T3_NOT) not_started("not now, Deck 3 plays");
    if (go == T3_GO) g_free = 1;
    return go == T3_GO;
}
static void asking(long now)
{
    struct dt_side s[2]; int32_t least = dt_t.is_long ? 30000 : FIRST_MS;
    so_least(least);
    int key = dt_key(), ready = sides(least, s);
    if (key == DT_KEY_BACK) { not_started("not now"); return; }
    if (now - dt_t.since > WAIT_MS) { not_started("nobody answered"); return; }
    for (int d = 0; d < 2; d++) if (rrp_deck_path(d, g_path[d], sizeof g_path[d])) ready = 0;
    if (key == DT_KEY_PUSH && (ready || dt_s.push[0])) g_asked = 1;
    need();
    if (!g_asked && !(g_go && g_free <= 0)) {
        if (g_go && !so_need(least)) ready = 0;
        dt_up(3);
        if (dt_covered()) { dt_t.since = now; return; }  /* the DJ looks for the songs: the question comes back */
        if (!ready || (!g_go && g_mine)) return;         /* no box to be had (no menu, or its plane is taken): it starts when both play */
    }
    if (g_free <= 0 && !deck3_off(now)) return;
    if (!ready) { if (g_asked && so_push()) g_go = 1; g_asked = 0; return; }
    g_go = 1; g_asked = 0;
    if (so_need(least)) start(now);
}

/* ------------------------------- one part ------------------------------- */
static struct dt_part *part(void) { return &dt_t.plan.p[dt_t.plan.at]; }
int xrr_decktest_takes(void) { struct dt_plan q; dt_quick(&q, 0, dt_rests()); return dt_left_ms(&q, 0) / 1000; }
/* s to go. In this part: the load, then what counts; a part that is done again counts again, and what a hand has to do stands still until it is done */
static int32_t to_go(long now)
{
    const struct dt_part *p = part(); long in = 0, load = p->decks > 2 ? DT_LOADS_MS : 0, whole = dt_part_ms(p), t = (now - P.at) * 1000 / dt_scale;
    if (dt_t.stage == DS_WAIT) return dt_left_ms(&dt_t.plan, 0) / 1000 + so_left_s(SO_TWO);
    if (P.played) { in = (p->what == DT_FX ? P.fx_ms : now - P.played) * 1000 / dt_scale; in = DT_SETTLE_MS + load + (in < whole ? in : whole); }
    else if (P.loaded) in = DT_SETTLE_MS + (t < load ? t : load);
    else in = t < DT_SETTLE_MS ? t : DT_SETTLE_MS;
    return dt_left_ms(&dt_t.plan, (int32_t)in) / 1000;
}
static void add_up(const struct dt_part *p, const struct dt_measured *m)         /* for the numbers of the result */
{
    struct dt_sum *s = &dt_t.sum[p->decks - 2];
    dt_worse(s->v, p->v);
    for (int c = 0; c < 2; c++) if (m->idle[c] >= 0 && (s->idle[c] < 0 || m->idle[c] < s->idle[c])) s->idle[c] = m->idle[c];
    if (p->decks == 2 && p->what <= DT_REST && m->idle[0] >= 0) { dt_t.idle0[p->what] = m->idle[0]; dt_t.have0 |= 1 << p->what; }
}
static void note(const char *what, const char *why, long now)          /* the next line says it: nothing goes away without a word */
{
    int n = (int)strcspn(why, "(");              /* what stands in brackets is for the log */
    snprintf(g_note, sizeof g_note, "%s: %.*s", what, n && why[n] && why[n - 1] == ' ' ? n - 1 : n, why); g_note_at = now;
}
static void noted(long now) { snprintf(dt_s.note, sizeof dt_s.note, "%s", g_note[0] && now - g_note_at < NOTE_MS ? g_note : ""); }
static void end_part(const char *why, long now)
{
    struct dt_measured m; struct dt_part *p = part();
    if (why) note("Left out", why, now);
    dt_measure_end(&m, now);
    for (int x = 0; x < 2; x++) { xd_play(x, 0); xd_eject(x); }
    if (P.forced) m.v[P.forced - 1] = P.force;
    if (p->what == DT_LONG) { dt_worse(P.v, m.v); memcpy(m.v, P.v, sizeof m.v); }
    int more = dt_next(&dt_t.plan, m.v, why);
    dt_log_part(p, &m, P.songs);
    if (!why) add_up(p, &m);
    P.tries = g_lost = 0;
    dt_t.stage = DS_WAIT; dt_t.since = now;
    if (more) { dt_scene(part()->what); return; }
    engine_out();
    for (int n = 3; n <= 4 && !dt_t.is_long; n++) dt_t.passed[n - 3] = dt_result(&dt_t.plan, n, NULL);
    setting_off(); dt_ended("done");
    dt_after(now);
}
static void harm(int rule, int32_t v, long now) { P.forced = rule + 1; P.force = v; end_part(NULL, now); }
/* A condition of this part is broken: once more, then NOT KNOWN. song: it was a deck that stopped, or was not as it has to be */
static void broken(const char *why, int song, long now)
{
    if (song ? g_lost++ >= LOST : P.tries++) { end_part(why, now); return; }
    struct dt_measured m;
    note("Once more", why, now);
    dt_measure_end(&m, now);
    for (int x = 0; x < 2; x++) { xd_play(x, 0); xd_eject(x); }
    xrr_log("DECKTEST this part again, because %s", why);
    dt_t.stage = DS_WAIT; dt_t.since = now;
}
static void load_one(int x)
{
    const char *path = g_path[x & 1]; char *t = P.songs; size_t at = strlen(t);
    xd_tempo(x, x ? -6000 : 6000); xd_master_tempo(x, 1);
    xd_eq(x, 0.6f, 1.1f, 0.9f); xd_volume(x, 0.8f);                      /* so that every filter works */
    P.turn[x] = g_turn_at++;
    if (g_picks && !P.fails[x]) { const struct dt_pick *k = dt_song_turn(g_pick, g_picks, P.turn[x]); path = k->path; if (at + 24 < sizeof P.songs) snprintf(t + at, sizeof P.songs - at, "%sdeck %d %s USB%d", at ? ", " : "", x + 3, dt_is_flac(path) ? "FLAC" : "MP3", k->kind - 1); }
    else { path = g_path[(x + P.fails[x]) & 1]; if (at + 24 < sizeof P.songs) snprintf(t + at, sizeof P.songs - at, "%sdeck %d as deck %d", at ? ", " : "", x + 3, ((x + P.fails[x]) & 1) + 1); }
    dt_measure_loads(x); xd_load_path(x, path);
}
static void begin_part(long now)
{
    struct dt_part *p = part(); int n = p->decks - 2, tries = P.tries, rc = xd_start(n ? n : 1);
    memset(&P, 0, sizeof P); P.tries = tries; P.at = P.last = P.minute = now; dt_none(P.v);
    dt_measure_begin(n, n ? CLOSE_US : 0, now);
    dt_t.stage = DS_LOAD; dt_t.since = now;
    if (rc) { if (rc == XD_W_MEMORY) harm(DT_R_MEMORY, 0, now); else end_part("the extra deck could not be switched on", now); return; }
    dt_turns(); dt_key_seen(); dt_steps_begin(now);
}
/* what the DJ has to do on a deck, if songs.c cannot tell */
static void by_hand(char *o, size_t cap, int d, const struct dt_side *s)
{
    const char *f = s->state == DT_SILENT ? s->loaded ? "Press PLAY on deck %d" : "Load a song on deck %d" : s->state == DT_NO_TEMPO ? "Press MASTER TEMPO on deck %d" : s->state == DT_SLOW ? "Move the TEMPO slider of deck %d to +6 %%" : s->state == DT_SHORT ? "Load a longer song on deck %d" : "Hands off. One moment.";
    snprintf(o, cap, f, d + 1);
}
static void waiting(long now)
{
    struct dt_part *p = part(); struct dt_side s[2];
    int32_t least = p->what == DT_LONG ? 30000 : dt_part_ms(p) + DT_SETTLE_MS + SPARE_MS;
    int ready = sides(least, s);
    if (!dt_covered() && !so_need(least)) ready = 0;                         /* between two parts they go back in the song, or start again */
    dt_s.state = DT_GUIDE; dt_s.decks = p->decks; dt_s.part = dt_t.plan.at + 1; dt_s.parts = dt_t.plan.n; dt_s.left_s = to_go(now); dt_s.waits = 0;
    dt_s.steps = dt_s.good = 0; dt_s.count[0] = dt_s.text[0] = 0;
    noted(now); need();
    int d = s[0].state == DT_READY;              /* the first that is not ready */
    if (!dt_s.head[0]) by_hand(dt_s.head, sizeof dt_s.head, d, &s[d]);
    if (s[d].state != DT_READY) snprintf(dt_s.text, sizeof dt_s.text, "Deck %d: %s", d + 1, s[d].say);
    if (!dt_scene_holds(p->what)) dt_scene(p->what);
    if (ready && !dt_covered() && dt_scene_holds(p->what)) { for (int d = 0; d < 2; d++) rrp_deck_path(d, g_path[d], sizeof g_path[d]); begin_part(now); return; }
    if (now - dt_t.since > WAIT_MS) { stop("no two songs played for 5 minutes", now); return; }
    if (now - dt_t.since > 700 || dt_covered()) dt_up(dt_s.push[0] ? 3 : 2);                    /* not for the moment between two parts; but never over a list */
}
/* the extra decks: load, start, and keep going. 1 = the part is over */
static int extras(long now)
{
    struct xd_info i; int n = part()->decks - 2, ready = 1;
    if (!P.loaded) { if (now - P.at < dt_ms(DT_SETTLE_MS)) return 0; for (int x = 0; x < n; x++) load_one(x); P.loaded = 1; P.at = now; return 0; }
    for (int x = 0; x < n; x++) {
        if (xd_get(x, &i)) continue;
        if (i.state == XD_FAILED) {
            if (i.why == XD_W_MEMORY) { harm(DT_R_MEMORY, 0, now); return 1; }
            if (i.why == XD_W_SLOW) { harm(DT_R_STICK, 60000, now); return 1; }
            if (P.fails[x]++ < 2) { load_one(x); ready = 0; continue; }                      /* copy protection, too big, not readable: another song */
            end_part(i.why == XD_W_FORMAT ? "it needs MP3, AAC, FLAC, WAV or AIFF songs" : i.why == XD_W_TOO_BIG ? "the song files are too big" : "the stick could not be read", now);
            return 1;
        }
        if (i.state == XD_ENDED) { dt_measure_loaded(x); load_one(x); }
        else if (P.played && i.state == XD_READY && !P.back_at) xd_play(x, 1);
        ready &= i.state == XD_READY || i.state == XD_PLAYING;
    }
    if (P.played) return 0;
    if (ready) { for (int x = 0; x < n; x++) xd_play(x, 1); dt_measure_plays(now); P.played = P.last = P.minute = now; dt_t.stage = DS_PLAY; return 0; }
    if (now - P.at <= dt_ms(READY_MS)) return 0;
    struct xd_load_info l; uint32_t wait = 0;
    for (int x = 0; x < n; x++) { xd_load_info(x, &l); if (!l.ready_ms && l.wait_ms > wait) wait = l.wait_ms; }
    if ((long)wait * 2 >= now - P.at) end_part("the stick was busy (decks 1 and 2 were reading)", now); else harm(DT_R_READY, READY_MS + 1, now);
    return 1;
}
static void loaded(const struct dt_side s[2])    /* a song that the DJ put on a deck in this part */
{
    for (int d = 0; d < 2; d++) if (s[d].song != P.song[d]) { if (P.song[d]) { P.did.loads++; P.did.on = d; } P.song[d] = s[d].song; }
}
/* what the DJ was asked for in this part (dt_steps.c); 1 = all done */
static int asked(long now, const struct dt_side s[2])
{
    const char *why = NULL; int done;
    dt_s.state = DT_GUIDE; dt_s.need[0] = dt_s.push[0] = 0;
    if (part()->what == DT_FX) {
        int fx = dt_fx_state();
        if (fx < 0) { end_part("the effects cannot be read in this version", now); return 0; }
        if ((fx & 3) == 3) P.fx_ms += now - P.last;
        done = dt_steps_fx(now, fx, dt_ms(dt_part_ms(part())) - P.fx_ms, &why);
    } else {
        P.did.turned += dt_turns(); loaded(s);
        done = dt_steps_list(now, P.played, &P.did, s, &why);
    }
    if (why) end_part(why, now);
    return done;
}
static int conditions(long now, const struct dt_side s[2])             /* 0 = one is broken, and the part is over */
{
    static char t[56]; int c = part()->what; unsigned key = dt_key_seen();
    for (int d = 0; d < 2; d++) {
        P.stopped[d] = s[d].playing && s[d].loaded ? 0 : P.stopped[d] + 1;
        P.odd[d] = s[d].state == DT_NO_TEMPO || s[d].state == DT_SLOW ? P.odd[d] + 1 : 0;
    }
    if (c == DT_LONG || c == DT_LIST) {
        if (P.stopped[0] > 3 && P.stopped[1] > 3 && c == DT_LIST) { broken("both decks stopped", 1, now); return 0; }
        return 1;
    }
    for (int d = 0; d < 2; d++) {
        if (P.stopped[d] > 3) { snprintf(t, sizeof t, "deck %d stopped", d + 1); broken(t, 1, now); return 0; }
        if (P.odd[d] > 1) {
            xrr_log("DECKTEST deck %d: tempo %d/100 %%, SYNC %s", d + 1, (int)s[d].rate, s[d].sync ? "on" : "off");
            snprintf(t, sizeof t, s[d].state != DT_SLOW ? "MASTER TEMPO of deck %d was switched off" : s[d].sync ? "SYNC changed the tempo of deck %d" : "the tempo of deck %d was changed", d + 1);
            broken(t, 1, now); return 0;
        }
    }
    if (key && !dt_t.leads) { snprintf(t, sizeof t, "a button of a deck was pressed (0x%04x)", key); broken(t, !s[0].playing || !s[1].playing, now); return 0; }
    if (dt_covered()) { broken(dt_warning() ? "the player showed a message" : "a list was open", 0, now); return 0; }
    if (!dt_scene_holds(c)) { broken(c == DT_VJ ? "VJ View was not up" : "CDJ View was not up", 0, now); return 0; }
    return 1;
}
static void a_minute(long now)                   /* LONG: each minute is measured by itself, the worst counts */
{
    struct dt_measured m; struct dt_part one = *part(); char t[40];
    int n = one.decks - 2;
    dt_measure_end(&m, now); dt_worse(P.v, m.v);
    memcpy(one.v, m.v, sizeof one.v); one.a = dt_judge(m.v, NULL); one.done = 1; one.why[0] = 0;
    snprintf(t, sizeof t, "minute %d", (int)((now - P.played) / (dt_ms(MINUTE_MS) + 1)) + 1);
    dt_log_part(&one, &m, t); add_up(&one, &m);
    dt_measure_begin(n, CLOSE_US, now); if (!P.back_at) dt_measure_plays(now);
    P.minute = now; P.songs[0] = 0;
}
static void running(long now)
{
    struct dt_part *p = part(); struct dt_side s[2]; uint32_t gap; char t[56];
    int trips = dt_measure_tripped(&gap), n = p->decks - 2;
    sides(0, s);
    if (dt_warning() && !dt_guided(p->what)) { stop("the player has a warning", now); return; }         /* a part for the hands waits until it is answered: LOAD LOCK alone brings one */
    if (!dt_files_there(g_path) && p->what != DT_LIST && p->what != DT_LONG) { stop("the stick is gone", now); return; }
    if (trips > P.trips) {                       /* the measuring thread has sent them away already */
        P.trips = trips; P.back_at = now + dt_ms(BACK_MS);
        xrr_log("DECKTEST %u.%02u ms between two blocks with %d decks: the extra decks were sent away", (unsigned)gap / 1000, (unsigned)gap / 10 % 100, p->decks);
        if (gap >= GAP_US || trips > 1) { end_part(NULL, now); return; }
    }
    if (P.back_at && now >= P.back_at) { P.back_at = 0; if (P.played) for (int x = 0; x < n; x++) xd_play(x, 1); dt_measure_plays(now); if (!P.played) P.loaded = 0; }
    if (!conditions(now, s)) return;
    int was = dt_t.stage;
    if (n) { if (extras(now)) return; }
    else if (!P.played && now - P.at >= dt_ms(DT_SETTLE_MS)) { dt_measure_plays(now); P.played = P.last = now; dt_t.stage = DS_PLAY; }
    if (was != dt_t.stage) for (int d = 0; d < 2; d++) P.song[d] = s[d].song;
    dt_s.state = DT_RUN; dt_s.decks = p->decks; dt_s.part = dt_t.plan.at + 1; dt_s.parts = dt_t.plan.n;
    long in = P.played ? now - P.played : 0, whole = dt_ms(dt_part_ms(p));
    dt_s.left_s = to_go(now); dt_s.waits = 0;
    snprintf(dt_s.text, sizeof dt_s.text, "%s", DT_CASE_SAY[p->what]); noted(now);
    if (P.played) {
        if (s[0].playing && s[1].playing) P.both_ms += now - P.last;
        if (p->what == DT_LONG) {
            dt_turns();
            loaded(s);
            snprintf(dt_s.text, sizeof dt_s.text, "Play as always. Songs loaded: %d", P.did.loads);
            if (now - P.minute >= dt_ms(MINUTE_MS) && in < whole) a_minute(now);
        }
        int over = dt_guided(p->what) ? asked(now, s) : in >= whole;
        P.last = now;
        if (dt_t.stage != DS_PLAY) return;
        if (over) {
            if (p->what != DT_LONG) end_part(NULL, now);
            else if (P.both_ms < dt_ms(BOTH_MS)) { snprintf(t, sizeof t, "both decks played only %ld of 20 minutes", P.both_ms * 1000 / dt_scale / 60000); end_part(t, now); }
            else end_part(P.did.loads ? NULL : "no song was loaded in that time", now);
            return;
        }
    }
    struct dt_live l;                            /* the box with the numbers */
    dt_measure_live(&l);
    static const struct { const char *name; int a, b; } ROW[] = { { "Longest wait for sound (gap from 2.90)", DT_R_GAP, -1 }, { "Music ready, decks 1 and 2", DT_R_REAL1, DT_R_REAL2 }, { "Music ready, decks 3 and 4", DT_R_EXTRA3, DT_R_EXTRA4 },
        { "MASTER TEMPO ready (samples)", DT_R_TEMPO1, DT_R_TEMPO2 }, { "Blocks too late, decks 3 and 4", DT_R_LATE, -1 }, { "Memory free", DT_R_MEMORY, -1 } };
    memset(dt_s.num_name, 0, sizeof dt_s.num_name); memset(dt_s.num, 0, sizeof dt_s.num);
    for (int i = 0; i < 6; i++) {
        snprintf(dt_s.num_name[i], sizeof dt_s.num_name[i], "%s", ROW[i].name);
        dt_number(dt_s.num[i][0], sizeof dt_s.num[i][0], ROW[i].a, l.v[ROW[i].a]); dt_s.num_word[i][0] = dt_word_of(ROW[i].a, l.v[ROW[i].a]);
        dt_s.num[i][0][strcspn(dt_s.num[i][0], "f")] = 0;                    /* "1736", without "frames" */
        if (ROW[i].b >= 0) { dt_number(dt_s.num[i][1], sizeof dt_s.num[i][1], ROW[i].b, l.v[ROW[i].b]); dt_s.num_word[i][1] = dt_word_of(ROW[i].b, l.v[ROW[i].b]); dt_s.num[i][1][strcspn(dt_s.num[i][1], "f")] = 0; }
    }
    snprintf(dt_s.num_name[6], sizeof dt_s.num_name[6], "Processors 1 and 2 free");
    for (int c = 0; c < 2; c++) if (l.idle[c] < 0) strcpy(dt_s.num[6][c], "?"); else snprintf(dt_s.num[6][c], sizeof dt_s.num[6][c], "%d %%", (int)l.idle[c]);
    dt_up(dt_s.state == DT_RUN ? 3 : 2);
}

/* ------------------------------- the module ------------------------------ */
static void one_look(void)
{
    char v[16] = "";
    long now = xrr_now_ms();
    if (!xrr_cfg("decktest", v, sizeof v) || (strcmp(v, "quick") && strcmp(v, "long") && v[0] != '3' && v[0] != '4')) strcpy(v, "off");
    if (strcmp(v, g_did)) {                      /* the setting was changed by somebody else: also in the middle of a run */
        snprintf(g_did, sizeof g_did, "%s", v);
        const char *why = v[0] == 'o' ? "switched off" : "it was restarted";
        if (dt_t.stage >= DS_CONTROLS) dt_after_stop(why);
        if (dt_t.stage == DS_WAIT || dt_t.stage == DS_LOAD || dt_t.stage == DS_PLAY) { stop(why, now); if (v[0] == 'o') return; dt_after_stop(why); }
        if (dt_t.stage != DS_IDLE) dt_away();
        if (v[0] != 'o') {
            int best = dt_t.passed[1] == DT_YES || dt_t.passed[1] == DT_JUST ? 4 : dt_t.passed[0] == DT_YES || dt_t.passed[0] == DT_JUST ? 3 : 0;
            ask(now, v[0] == 'l' && best, v[0] == 'l' && best ? best : 4);
            if (v[0] == 'l' && !best) snprintf(dt_s.text, sizeof dt_s.text, "The short test comes first. It says how many decks can run.");
        }
    }
    dt_saving(now);

    if (dt_t.stage == DS_IDLE) return;
    int off = !xrr_cfg_on("mods", 1), runs = dt_t.stage >= DS_WAIT && dt_t.stage <= DS_PLAY;
    if (off && runs) { stop("All mods are off", now); return; }
    if (off && dt_t.stage == DS_ASK) { not_started("All mods are off"); return; }
    if (off) { dt_after_stop("All mods are off"); dt_away(); return; }
    if (dt_t.stage == DS_ASK) { asking(now); return; }
    if (!runs) { dt_after_poll(now); return; }
    int key = dt_key();
    if (key == DT_KEY_BACK) { stop("with BACK", now); return; }
    if (key && !(dt_t.stage == DS_WAIT && so_push())) dt_s.big = !dt_s.big;
    if (dt_t.stage == DS_WAIT) waiting(now); else running(now);
}
static int engine(void)                          /* what of Deck 3's engine this test needs now (ask/deck3.h) */
{
    if (dt_t.stage == DS_ASK) return g_free > 0 ? T3_ENGINE : -1;                /* the gate holds it itself */
    return dt_t.stage >= DS_WAIT && dt_t.stage <= DS_PLAY ? T3_ENGINE : dt_t.stage == DS_CONTROLS || dt_t.stage == DS_HEAR ? T3_QUIET : T3_NONE;
}
static void decktest_poll(void) { one_look(); so_hold(SO_DECKS, wants()); if (engine() >= 0) t3_keep(T3_DECKS, engine()); }     /* after BACK was heard */
static int number_of(const char *key, int lo, int hi, int def)           /* bench; parsed by hand (glibc 2.13) */
{
    char v[12]; int m = 0;
    if (!xrr_cfg(key, v, sizeof v)) return def;
    for (const char *c = v; *c >= '0' && *c <= '9' && m < 1000000; c++) m = m * 10 + (*c - '0');
    return m >= lo && m <= hi ? m : def;
}
static int decktest_init(void)
{
    char v[64] = "";
    strcpy(g_did, "off");
    if (xrr_onkey_install() == 0) { dt_keys_install(); xrr_onkey_subscribe(decktest_key); }
    dt_scale = number_of("decktest_scale", 20, 1000, 1000);
    g_gap_div = number_of("decktest_gap_div", 1, 1000, 1);
    dt_scene_bench(!xrr_cfg_on("decktest_screens", 1));
    xrr_cfg("decktest_stat", v, sizeof v);
    if (dt_scale != 1000 || g_gap_div > 1 || v[0]) { dt_measure_bench(dt_scale, g_gap_div, v); xrr_log("DECKTEST bench: times x %d/1000, gaps / %d", dt_scale, g_gap_div); }
    return 0;
}
const xrr_module xrr_mod_decktest = { "decktest", 0, decktest_init, decktest_poll, 1 };
