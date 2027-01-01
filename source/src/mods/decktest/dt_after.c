/* dt_after.c -- ExtendRR, deck test: after the parts. The controls that could be deck 3's own, the result, HEAR DECK 3, the log to the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The engine of the test is out by now. HEAR DECK 3 is not ours: it is the real deck C (src/mods/deckc) with its own guard, asked for by a
 * deliberate choice on the result, first in the headphones only, and into the master only by a second one. Without that module
 * the choice is not there.
 */
#include "decktest_int.h"
#include "../../platform/decks.h"
#include "../deckc/deckc.h"
#include "../../ask/savelog.h"
#include "../../ask/deck3.h"
#include "dt_songs.h"
#include "../fullcheck/fullcheck.h"

XRR_MAY_LACK(xrr_deckc_hear);
XRR_MAY_LACK(xrr_deckc_now);
XRR_MAY_LACK(savelog_start);
XRR_MAY_LACK(savelog_text);
XRR_MAY_LACK(xrr_fullcheck_leads);

#define SHOW_MS 600000                           /* a result nobody closes */
static struct dt_controls C; static int g_have_controls; static int32_t g_raw[DT_CONTROLS][2];
static int g_saving; static long g_save_at, g_save_from; static char g_saved[40];
static int g_act[4];                             /* what the choices of the result do */
enum { A_CLOSE, A_LONG3, A_LONG4, A_HEAR, A_CONTROLS };
static struct { int step, pushed; uint32_t told; } H;                /* HEAR DECK 3. step 0 asks, 1 headphones, 2 asks again, 3 the master */

/* ---- the log to the stick ---- */
void dt_save(void)
{
    g_saved[0] = 0; g_saving = 0;
    if (xrr_fullcheck_leads && xrr_fullcheck_leads()) return;
    if (!savelog_start || !savelog_text) { snprintf(g_saved, sizeof g_saved, "NOT SAVED: not in this version"); return; }
    g_saving = 1; g_save_from = xrr_now_ms(); g_save_at = g_save_from + 500;                    /* the last lines are written by then */
    snprintf(g_saved, sizeof g_saved, "SAVING TO USB");
}
void dt_saving(long now)
{
    if (!g_saving || now < g_save_at) return;
    if (g_saving == 1) { if (savelog_start()) { g_save_at = now + 1000; if (now - g_save_from > 30000) { g_saving = 0; snprintf(g_saved, sizeof g_saved, "NOT SAVED: the stick does not answer"); } return; } g_saving = 2; }
    const char *t = savelog_text();
    if (!strcmp(t, "SAVING")) return;
    g_saving = 0;
    snprintf(g_saved, sizeof g_saved, "%s", !strcmp(t, "SAVED") ? "SAVED TO USB" : !strcmp(t, "NO STICK") ? "NOT SAVED: no stick with ExtendRR.txt" : "NOT SAVED: the stick is full or cannot be written");
}

/* ---- the controls ---- */
static void controls_begin(long now)
{
    dt_controls_begin(&C, now); g_have_controls = 0; memset(g_raw, -1, sizeof g_raw);
    dt_t.stage = DS_CONTROLS; dt_t.since = now;
    dt_controls_watch(&C);
    (void)dt_key();
    xrr_log("DECKTEST controls: one move at a time, nothing of it changes the sound of an extra deck");
}
static void controls_end(long now) { dt_controls_watch(NULL); g_have_controls = 1; dt_log_controls(&C, (const int32_t (*)[2])g_raw); (void)now; }
static void result(long now);
static void controls(long now)
{
    int key = dt_key(), at; int32_t engine, raw, v; char t[64];
    dt_controls_lock();
    at = C.at;
    if (at < DT_CONTROLS) {
        int off = dt_switch(at, &engine, &raw);
        if (g_raw[at][0] < 0) g_raw[at][0] = raw;
        if (raw >= 0) g_raw[at][1] = raw;
        if (dt_covered()) C.since = now;                                 /* the DJ is elsewhere: its time does not run */
        else if (key) dt_controls_skip(&C, key == DT_KEY_PUSH, now);
        else dt_controls_tick(&C, off, engine, now);
    }
    at = C.at; v = at < DT_CONTROLS ? C.m[at].now : -1;
    int st = at < DT_CONTROLS ? C.m[at].state : 0, sw = at < DT_CONTROLS && DT_CONTROL[at].is_switch;
    if (at > 0) dt_control_says(t, sizeof t, &C, at - 1);
    dt_controls_unlock();
    if (at >= DT_CONTROLS) { controls_end(now); result(now); return; }
    memset(&dt_s, 0, sizeof dt_s);
    dt_s.state = DT_GUIDE; dt_s.part = at + 1; dt_s.parts = DT_CONTROLS; dt_s.decks = 0;
    dt_s.waits = 1; dt_s.left_s = now - C.since < DT_K_WAIT_MS ? (int32_t)((DT_K_WAIT_MS - (now - C.since) + 999) / 1000) : 0;       /* it ends when all have had their turn: only what it still waits is known */
    dt_s.good = st == DT_KS_STILL;
    snprintf(dt_s.head, sizeof dt_s.head, "%s", dt_s.good ? "Hands off" : DT_CONTROL[at].ask);
    snprintf(dt_s.text, sizeof dt_s.text, "%s", dt_s.good ? "The test checks that it stays still." : DT_CONTROL[at].how);
    if (!sw && v >= 0) snprintf(dt_s.count, sizeof dt_s.count, "%d", (int)v);
    if (sw) snprintf(dt_s.push, sizeof dt_s.push, "it is there already");
    if (at > 0) snprintf(dt_s.todo[0], sizeof dt_s.todo[0], "%.15s: %.40s", DT_CONTROL[at - 1].name, t);
    dt_up(3);
}

/* ---- the result ---- */
static void choice(const char *what, int act) { if (dt_s.choices < 4) { snprintf(dt_s.choice[dt_s.choices], sizeof dt_s.choice[0], "%s", what); g_act[dt_s.choices++] = act; } }
static int passed(int w) { return w == DT_YES || w == DT_JUST; }
static void numbers(void)
{
    static const struct { const char *name; int a, b; } ROW[DT_NUMS] = { { "Longest wait for sound (gap from 2.90)", DT_R_GAP, -1 }, { "Music ready, decks 1 and 2, the least", DT_R_REAL1, DT_R_REAL2 }, { "Music ready, decks 3 and 4, the least", DT_R_EXTRA3, DT_R_EXTRA4 },
        { "MASTER TEMPO ready (samples)", DT_R_TEMPO1, DT_R_TEMPO2 }, { "Blocks too late, decks 3 and 4", DT_R_LATE, -1 }, { "Memory free", DT_R_MEMORY, -1 }, { "Processors 1 and 2 free", -1, -1 } };
    char t[24];
    for (int i = 0; i < DT_NUMS; i++) {
        snprintf(dt_s.num_name[i], sizeof dt_s.num_name[i], "%s", ROW[i].name);
        for (int n = 0; n < 3; n++) {
            const struct dt_sum *s = &dt_t.sum[n]; int r = ROW[i].a; int32_t v;
            if (r < 0) { if (s->idle[0] >= 0) snprintf(dt_s.num[i][n], sizeof dt_s.num[i][n], "%d, %d %%", (int)s->idle[0], (int)s->idle[1]); continue; }
            v = s->v[r];
            if (ROW[i].b >= 0 && s->v[ROW[i].b] != DT_NA && (v == DT_NA || s->v[ROW[i].b] < v)) v = s->v[r = ROW[i].b];
            if (v == DT_NA) continue;
            dt_number(t, sizeof t, r, v); t[strcspn(t, "f")] = 0;                    /* "1736", without "frames" */
            snprintf(dt_s.num[i][n], sizeof dt_s.num[i][n], "%.15s", t); dt_s.num_word[i][n] = dt_word_of(r, v);
        }
    }
}
static void result(long now)
{
    const struct dt_part *by; char w[96];
    memset(&dt_s, 0, sizeof dt_s);
    dt_s.state = DT_RESULT; dt_s.decks = dt_t.is_long ? dt_t.decks : 4; dt_s.is_long = dt_t.is_long;
    for (int c = 0; c < DT_CASES; c++) for (int n = 0; n < 3; n++) dt_s.cell[c][n] = -1;
    for (int i = 0; i < dt_t.plan.n; i++) { const struct dt_part *p = &dt_t.plan.p[i]; if (p->what < DT_CASES) dt_s.cell[p->what][p->decks - 2] = p->done && !p->why[0] ? p->a.word : DT_LEFT; }
    for (int x = 0; x < 2; x++) {
        int r = dt_result(&dt_t.plan, x + 3, &by);
        dt_s.extra[x].word = r;
        if (!r || !by) continue;
        dt_why(w, sizeof w, by); if (by->why[0]) w[strcspn(w, "(")] = 0;                    /* what stands in brackets is for the log */
        if (r == DT_YES || by->what == DT_LONG) snprintf(dt_s.extra[x].why, sizeof dt_s.extra[x].why, "%s", r == DT_YES ? "Every part passed." : w);
        else snprintf(dt_s.extra[x].why, sizeof dt_s.extra[x].why, "%s: %.56s", DT_CASE_SAY[by->what], w);
        if (by->a.rule < DT_RULES && !by->why[0]) { char v[24], l[24]; dt_number(v, sizeof v, by->a.rule, by->v[by->a.rule]); if (by->a.rule == DT_R_CPU0 || by->a.rule == DT_R_CPU1) strcat(v, " of the time"); dt_number(l, sizeof l, by->a.rule, DT_LIMIT[by->a.rule].yes); snprintf(dt_s.extra[x].numbers, sizeof dt_s.extra[x].numbers, "Measured %.22s. YES needs %s %.22s.", v, DT_LIMIT[by->a.rule].less ? "at least" : "at most", l); }
    }
    numbers();
    int n = 0;
    if ((dt_t.have0 & 3) == 3) snprintf(dt_s.line[n++], sizeof dt_s.line[0], "Stock screen paused: processor 1 has %d %% free, not %d %%", (int)dt_t.idle0[DT_REST], (int)dt_t.idle0[DT_DRAW]);
    else if (!dt_t.is_long) snprintf(dt_s.line[n++], sizeof dt_s.line[0], "Stock screen paused: %s", dt_rests() ? "not measured" : "not in this version");
    static const uint8_t KNOB[] = { DT_K_CROSS, DT_K_MICLOW, DT_K_MICHI, DT_K_AUX };
    for (unsigned i = 0; g_have_controls && i < sizeof KNOB; i++) { dt_control_says(w, sizeof w, &C, KNOB[i]); snprintf(dt_s.line[n++], sizeof dt_s.line[0], "%s: %.60s", DT_CONTROL[KNOB[i]].name, w); }
    choice("CLOSE", A_CLOSE);
    if (passed(dt_t.passed[0])) choice("3 DECKS, 20 MINUTES", A_LONG3);
    if (passed(dt_t.passed[1])) choice("4 DECKS, 20 MINUTES", A_LONG4);
    if (passed(dt_t.passed[0]) && xrr_deckc_hear && xrr_deckc_now) choice("HEAR DECK 3", A_HEAR);
    if (!g_have_controls && !dt_t.leads) choice("CONTROLS", A_CONTROLS);
    dt_t.stage = DS_DONE; dt_t.since = now; (void)dt_key(); (void)dt_knob();
    dt_save();
}
void dt_after(long now)
{
    dt_log_results(&dt_t.plan);
    int stopped = !dt_t.plan.n || !strncmp(dt_t.plan.p[dt_t.plan.n - 1].why, "stopped", 7);
    if (!stopped && !dt_t.leads && !dt_t.is_long && !dt_warning()) controls_begin(now);
    else result(now);
}

/* ---- HEAR DECK 3 ---- */
static void hear_begin(long now) { memset(&H, 0, sizeof H); dt_t.stage = DS_HEAR; dt_t.since = now; (void)dt_key(); xrr_log("DECKTEST hear deck 3: asked for"); }
static void hear_end(long now) { if (xrr_deckc_hear) xrr_deckc_hear(XRR_DC_STOP, 0, 0); xrr_log("DECKTEST hear deck 3: over"); result(now); }
static void hear(long now)
{
    struct xrr_deckc_now k; int key = dt_key(), rc = 0; static struct dt_pick one[1]; struct rrp_tempo tp;
    if (key == DT_KEY_BACK) { hear_end(now); return; }
    memset(&k, 0, sizeof k); xrr_deckc_now(&k);
    if (key == DT_KEY_PUSH && H.step == 0) {
        uint32_t bpm = 0;
        for (int d = 0; d < 2 && !bpm; d++) { struct dt_side s; dt_side(d, 0, 0, &s); if (s.playing && !rrp_deck_tempo(d, &tp)) bpm = tp.bpm; }
        if (!dt_songs(one, 1, bpm)) snprintf(dt_s.text, sizeof dt_s.text, "There is no song on the stick for it.");
        else if (!(rc = xrr_deckc_hear(XRR_DC_PHONES, one[0].kind, one[0].id))) { H.step = 1; xrr_log("DECKTEST hear deck 3: in the headphones only"); }
    } else if (key == DT_KEY_PUSH && H.step == 1 && k.state == XRR_DC_PLAYS) H.step = 2;
    else if (key == DT_KEY_PUSH && H.step == 2 && !(rc = xrr_deckc_hear(XRR_DC_XFADER, 0, 0))) { H.step = 3; xrr_log("DECKTEST hear deck 3: the crossfader is its volume now, from its silent end"); }
    if (rc) { snprintf(dt_s.text, sizeof dt_s.text, rc == -2 ? "The song is not on the stick." : "Deck 3 does not start here."); H.step = 0; }
    if (H.step && k.state == XRR_DC_ENDED) { H.step = 0; }
    char said[64]; snprintf(said, sizeof said, "%s", H.step == 0 && dt_s.state == DT_HEAR ? dt_s.text : "");
    memset(&dt_s, 0, sizeof dt_s);
    dt_s.state = DT_HEAR; dt_s.part = H.step;
    snprintf(dt_s.text, sizeof dt_s.text, "%s", H.step ? k.say : k.state == XRR_DC_ENDED ? k.say : said);
    char v[12]; const char *end = xrr_cfg("deckc_fader", v, sizeof v) && !strcmp(v, "right") ? "RIGHT" : "LEFT";          /* deck C's own setting: which end is silent. The test hears it on the crossfader, also with FADER 1 */
    int busy = !H.step && xrr_deckc_plays && xrr_deckc_plays();              /* the DJ's own song is on it: never cut without asking */
    static const char *const SAY[4][3] = {       /* what it is, what goes with it, what PUSH does */
        { "Hear Deck 3 in your headphones", "The room does not hear it.", "start" },
        { "Deck 3 is in your headphones", "", "to the speakers" },
        { "Play Deck 3 on the speakers?", "", "yes" },
        { "Deck 3 is on the speakers", "", "" } };
    for (int i = 0; i < 2; i++) snprintf(dt_s.todo[i], sizeof dt_s.todo[i], "%s", SAY[H.step][i]);
    snprintf(dt_s.push3, sizeof dt_s.push3, "%s", SAY[H.step][2]);
    if (busy) { snprintf(dt_s.todo[0], sizeof dt_s.todo[0], "Deck 3 is playing"); snprintf(dt_s.todo[1], sizeof dt_s.todo[1], "This test loads another song on it."); snprintf(dt_s.push3, sizeof dt_s.push3, "stop it and start"); }
    if (H.step == 1) {
        snprintf(dt_s.todo[1], sizeof dt_s.todo[1], "%s", k.state == XRR_DC_COMES ? "The song loads." : k.state == XRR_DC_STARTS ? "It starts on the next bar." : k.silent ? "Turn MIXING to CUE and LEVEL up." : "You hear it now.");
        if (k.state != XRR_DC_PLAYS) dt_s.push3[0] = 0;
    }
    if (H.step == 2) snprintf(dt_s.todo[1], sizeof dt_s.todo[1], "First: CROSSFADER CURVE to THRU, CROSSFADER all the way %s.", end);
    if (H.step == 3 && k.waits) snprintf(dt_s.todo[1], sizeof dt_s.todo[1], "CROSSFADER CURVE to THRU. CROSSFADER all the way %s.", end);
    else if (H.step == 3) snprintf(dt_s.todo[1], sizeof dt_s.todo[1], "The CROSSFADER is its volume: %d %%.", k.percent);
    dt_up(3);
}

/* ---- the poll ---- */
void dt_after_stop(const char *why)
{
    char t[80];
    if (dt_t.stage != DS_CONTROLS && dt_t.stage != DS_HEAR) return;
    snprintf(t, sizeof t, "stopped in %s: %s", dt_t.stage == DS_HEAR ? "hear deck 3" : "the controls", why); dt_ended(t);
    if (dt_t.stage == DS_CONTROLS) controls_end(xrr_now_ms()); else if (xrr_deckc_hear) xrr_deckc_hear(XRR_DC_STOP, 0, 0);
    dt_t.stage = DS_DONE; dt_save();
}
void dt_after_poll(long now)
{
    if (dt_t.stage == DS_CONTROLS) { controls(now); return; }
    if (dt_t.stage == DS_HEAR) { hear(now); return; }
    if (dt_t.leads) {                            /* Full check or the Tests page has it on a page of its own: handed over once, and nothing of ours stays to keep BACK and PUSH */
        int still = xrr_fullcheck_leads && xrr_fullcheck_leads();
        if (still && dt_covered()) return;
        if (still) dt_up(0);
        dt_away();
        return;
    }
    snprintf(dt_s.line[DT_LINES - 1], sizeof dt_s.line[0], "%s", g_saved);
    snprintf(dt_s.deck3, sizeof dt_s.deck3, "%s", t3_says());
    int key = dt_key(), by = dt_knob();
    if (dt_covered()) dt_t.since = now;
    if (dt_warning() || key == DT_KEY_BACK || now - dt_t.since > SHOW_MS) { dt_away(); return; }
    if (by && dt_s.choices) dt_s.at = (dt_s.at + by % dt_s.choices + dt_s.choices) % dt_s.choices;
    if (key == DT_KEY_PUSH) {
        int a = g_act[dt_s.at];
        if (a == A_CLOSE) { dt_away(); return; }
        if (a == A_HEAR) { hear_begin(now); return; }
        if (a == A_CONTROLS) { controls_begin(now); return; }
        dt_start_long(a == A_LONG4 ? 4 : 3, now);
        return;
    }
    dt_up(7);
}
