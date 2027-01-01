/* profile.c -- ExtendRR: where the player's time goes, piece by piece.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   profile = off (default) / run, followed live. MODS menu > More > Tests > Performance profile.
 *   find_savings = off (default) / all / switches / load / sound / facts / graphics, the same way. MODS menu > More > Tests > Find savings:
 *       the same box, keys and thread with other steps (pf_save.c). Only one of the two runs at a time
 *
 * About four minutes while two songs play. If they do not, PUSH loads and starts them, and they are kept going until it is done
 * (tests/songs.h). It asks first (not when the page started it: the page has said it all), shows how far it
 * is as one line at the top (PUSH: a box), and at the end the whole of it in a few plain words. The numbers are in the log as PROFILE_
 * lines (README) and on the stick as profile-N.txt, by itself, also when it was stopped. BACK stops it at once: from that key on it
 * changes nothing any more, and the DJ's own screen is back.
 *
 * What it does is in pf_run.c. This file has the setting, the box and the DJ's settings, all on the poll thread.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../ask/prof.h"
#include "../../ask/deck3.h"
#include "../tests/left.h"
#include "../tests/need.h"
#include "../tests/songs.h"
#include "../tests/tests.h"
#include "../wave/wave.h"
#include "../rest/savings.h"
#include "pf_save.h"

#define LAST_MS   3000                           /* after a stop it has so long to hand over what it found */
enum { OFF, ASK, GATE, RUN, ENDS, RESULT };      /* GATE: Deck 3 plays, and the question about it is up (ask/deck3.h) */
static struct { int st, big, after, quick, all, parts, pushed; long at; struct pf_result r; const char *why; } G = { .quick = 1000, .big = 0 };

/* ---- the DJ's own settings ---- */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static int g_open;                               /* the steps may change something */
static struct { const char *key, *def; char was[24]; int moved; } g_own[24] = {
    { "demo", "off", "", 0 }, { "practice", "off", "", 0 }, { "view", "player", "", 0 }, { "cdjview_layout", "stacked", "", 0 }, { "vj_picture", "aurora", "", 0 }, { "stock_covered", "on", "", 0 }, { PF_WAVE, "stock", "", 0 },
    { "mods", "on", "", 0 },
};
#define OWNS ((int)(sizeof g_own / sizeof *g_own))
static void own_more(const char *key)            /* a saving is in rest/savings.c and nowhere else: here it comes by itself */
{
    int i = 0;
    while (i < OWNS && g_own[i].key && strcmp(g_own[i].key, key)) i++;
    if (i < OWNS && !g_own[i].key) { g_own[i].key = key; g_own[i].def = xrr_savings_bit(key) ? "on" : "off"; }
}
static void give(int i, const char *val) { if (g_own[i].key[0] == '*') xrr_wave_set(wave_look_named(val, WL_STOCK)); else xrr_cfg_set(g_own[i].key, val); }
static void back(int i) { if (g_own[i].moved) { g_own[i].moved = 0; give(i, g_own[i].was); } }
int pf_set(const char *key, const char *val)
{
    int rc = -1;
    pthread_mutex_lock(&g_mx);
    for (int i = 0; g_open && rc && i < OWNS; i++) {
        if (!g_own[i].key || strcmp(key, g_own[i].key)) continue;
        rc = 0;
        if (!val) { back(i); break; }
        if (!g_own[i].moved) {
            int on = 0;
            if (key[0] == '*') snprintf(g_own[i].was, sizeof g_own[i].was, "%s", (on = xrr_wave_pick()) == WL_BANDS ? "3-band" : on <= WL_STOCK ? "stock" : xrr_wave_word(on));
            else if (!xrr_cfg(key, g_own[i].was, sizeof g_own[i].was)) snprintf(g_own[i].was, sizeof g_own[i].was, "%s", g_own[i].def);
        }
        if (g_own[i].moved || strcmp(g_own[i].was, val)) { g_own[i].moved = 1; give(i, val); }
    }
    if (!rc && !strcmp(key, "mods")) G.all = xrr_mods_on();      /* the test did that itself: a change by somebody else ends it */
    pthread_mutex_unlock(&g_mx);
    return rc;
}
static int others(void) { pthread_mutex_lock(&g_mx); int is = G.all != xrr_mods_on(); pthread_mutex_unlock(&g_mx); return is; }
static void own(int open)                        /* 0: everything is the DJ's again, and stays so */
{
    pthread_mutex_lock(&g_mx);
    g_open = open;
    for (int i = OWNS - 1; !open && i >= 0; i--) back(i);
    pthread_mutex_unlock(&g_mx);
}

/* ---- the two runs: the profile (parts 0) and "Find savings" ---- */
static const struct { const char *word; int parts; } PARTS[] = { { "all", PA_ALL }, { "switches", PA_SWITCHES }, { "load", PA_LOAD }, { "sound", PA_SOUND }, { "facts", PA_FACTS }, { "graphics", PA_GRAPHICS } };
static int my_test(void) { return G.parts ? TS_SAVINGS : TS_PROFILE; }
static const char *my_key(void) { return G.parts ? "find_savings" : "profile"; }
static int saves_wanted(void)                    /* PA_, 0 = off */
{
    char v[16];
    if (!xrr_cfg("find_savings", v, sizeof v)) return 0;
    for (unsigned i = 0; i < sizeof PARTS / sizeof *PARTS; i++) if (!strcmp(v, PARTS[i].word)) return PARTS[i].parts;
    return 0;
}
static int takes(int *steps) { return G.parts ? pf_saves_takes(G.parts, steps) : pf_takes(steps); }
static int chip(void) { return G.parts & PA_GRAPHICS && pf_graphics() == 2; }         /* that part has a question of its own: it is always asked */
static int songs(void) { return !G.parts ? SO_TWO : G.st == RUN ? pf_saves_wants() : chip() ? SO_STILL | SO_LATER : SO_TWO | SO_MASTER; }
#define STEPS (G.parts ? "steps" : "screens")

/* ---- the screen ---- */
static void title(struct ts_box *b) { memset(b, 0, sizeof *b); snprintf(b->title, sizeof b->title, "%s", G.parts ? "FIND SAVINGS" : "PERFORMANCE PROFILE"); }
static void hide_or(const struct ts_box *b) { if (ts_covered()) ts_box(NULL); else ts_box(b); }
static void ask(void)
{
    struct ts_box b; struct so_say s;
    title(&b);
    int s_ = takes(NULL);
    snprintf(b.head, sizeof b.head, "%s", G.parts ? "What makes the player lighter? Not during a set." : "How much work is each screen?");
    if (!chip()) ts_songs_lines(&b, 0, so_say(&s, songs()) ? &s : NULL);
    else {                                       /* it comes first, and with both decks still */
        ts_still_lines(&b, 0, so_say(&s, songs()) ? &s : NULL);
        snprintf(b.line[2].text, sizeof b.line[2].text, "Covers may stop loading until you power off."); b.line[2].look = TG_LOOK;
    }
    snprintf(b.line[3].text, sizeof b.line[3].text, G.parts & PA_LOAD ? "The screen will change. All mods is off for a moment." : "The screen will change.");
    if (s_ < 90) snprintf(b.left, sizeof b.left, "about %d seconds", s_); else snprintf(b.left, sizeof b.left, "about %d minutes", (s_ + 30) / 60);
    snprintf(b.push, sizeof b.push, "start"); snprintf(b.back, sizeof b.back, "not now");
    hide_or(&b);
}
static int left_of(const struct pf_show *p, char *o, size_t cap)          /* s, with what the songs still need; and in words */
{
    int s = p->all_s - p->done_s + (p->part <= PF_LOOKS && songs() ? so_left_s(songs()) : 0);
    if (o) ts_left(o, cap, p->step > 0 ? p->step : 1, p->steps, s, 0);
    return s;
}
static void run_box(void)
{
    struct ts_box b; struct pf_show p; struct so_say s;
    pf_look(&p);
    const int need = songs(), has = p.waits && p.waits != PN_AWAY && p.waits != PN_UNREAD && need && so_say(&s, need);
    const int after = p.part >= PF_PIECES && p.part < PF_OVER;      /* the screens are done. Nothing moves any more, so the box is large and says what runs: in test15 this looked like a fault */
    if (after && !G.after) G.big = 1;
    G.after = after;
    title(&b);
    b.small = !G.big; b.done = p.done_s; b.of = p.all_s ? p.all_s : 1;
    if (p.waits == PN_AWAY) { snprintf(b.head, sizeof b.head, "Go back to the decks"); b.head_look = TG_LOOK; }
    else if (p.waits) snprintf(b.head, sizeof b.head, p.waits == PN_UNREAD ? "Hands off. The decks are read again." : "Hands off. One moment.");
    else if (b.small) snprintf(b.head, sizeof b.head, "%s", p.what[0] ? p.what : "Starting");
    else snprintf(b.head, sizeof b.head, ND_HANDS);
    snprintf(b.line[0].text, sizeof b.line[0].text, "Now: %.48s%s%.40s", p.what[0] ? p.what : "it starts", after && p.now[0] ? ". " : "", after ? p.now : "");
    snprintf(b.line[1].text, sizeof b.line[1].text, after ? "The screens are done. The songs play on." : need & SO_STILL ? "Both decks stay stopped. Two songs start later." : "The screen will change. Both songs play on.");
    left_of(&p, b.left, sizeof b.left);
    snprintf(b.push, sizeof b.push, G.big ? "small" : "big"); snprintf(b.back, sizeof b.back, "stop the test");
    if (has) { b.small = 0; memset(b.line, 0, sizeof b.line); ts_songs_box(&b, &s); }
    hide_or(&b);
}
static void first_box(void)                      /* up before anything begins: from here on BACK is the test's */
{
    struct ts_box b; int n, s = takes(&n) + (songs() ? so_left_s(songs()) : 0);
    title(&b); ts_left(b.left, sizeof b.left, 1, n, s, 0);
    b.small = 1; snprintf(b.head, sizeof b.head, "Starting"); snprintf(b.push, sizeof b.push, "big"); snprintf(b.back, sizeof b.back, "stop the test");
    hide_or(&b);
}
static int gone(long now)                         /* that line, for three seconds after the stick is done. 1 = over */
{
    struct ts_box b;
    if (!strcmp(ts_save_says(), "SAVING TO USB")) G.at = now;
    if (now - G.at > LAST_MS) return 1;
    title(&b);
    b.small = 1; snprintf(b.head, sizeof b.head, "Stopped. %.50s", ts_save_says());
    hide_or(&b);
    return 0;
}
static void result_box(void)
{
    static const char *const HEAD[] = { "Done", "Stopped", "Not finished: two songs did not play", "Stopped: the sound came close to a gap", "Stopped: the decks were not on the screen" };
    struct ts_box b;
    title(&b); snprintf(b.title, sizeof b.title, G.parts ? "FIND SAVINGS: RESULT" : "PERFORMANCE PROFILE: RESULT");
    b.head_look = G.r.how == PF_DONE ? TG_OK : TG_LOOK;
    snprintf(b.head, sizeof b.head, "%s", HEAD[G.r.how >= 0 && G.r.how <= PF_AWAY ? G.r.how : 0]);
    for (int i = 0; i < G.r.lines && i < TB_LINES; i++) { b.line[i].look = G.r.line[i].bad ? TG_LOOK : TG_OK; snprintf(b.line[i].text, sizeof b.line[i].text, "%s", G.r.line[i].text); }
    ts_box_ends(&b, 0);
    hide_or(&b);
}

/* ---- beginnings and ends ---- */
static int profile_wanted(void)
{
    char v[16];
    return xrr_cfg("profile", v, sizeof v) && (!strcmp(v, "run") || !strcmp(v, "on"));
}
static int wanted(void) { return G.st != OFF && G.parts ? saves_wanted() != 0 : profile_wanted(); }        /* the one at work */
static int leads(void) { return xrr_tests_leads && xrr_tests_leads(); }
static void off(void) { own(0); ts_box_end(); if (wanted()) xrr_cfg_set(my_key(), "off"); G.st = OFF; t3_keep(T3_SAVINGS, T3_NONE); }
static void begin(long now)
{
    if (xrr_prof_start()) xrr_log("PROFILE the sound's blocks cannot be counted here");
    G.at = now; G.big = G.after = 0; G.all = xrr_mods_on();
    ts_box_begin(TB_PROFILE, pf_stop); first_box();
    own(1); pf_set("demo", "off"); pf_set("practice", "off");
    pf_saves_first(G.parts);
    if (pf_start(G.quick, G.parts)) {
        xrr_log("PROFILE not started: the one before is still at work");
        if (xrr_tests_said) xrr_tests_said(my_test(), TG_NONE, "the one before is still at work", 1);
        off(); return;
    }
    G.st = RUN;
}
static void over(int usb, long now)              /* the thread has handed over what it found */
{
    char *text = NULL;
    if (!pf_take(&G.r, &text)) {
        if (G.st != ENDS || now - G.at < LAST_MS) return;
        xrr_log("PROFILE stopped; its thread still waits for something");       /* the settings are back all the same */
        if (xrr_tests_said) xrr_tests_said(my_test(), TG_NONE, "stopped", 1);
        if (xrr_tests_ended) xrr_tests_ended(my_test(), "stopped %s, its thread still waits for something", G.why);
        if (usb) ts_save_later(); else ts_save(NULL, NULL);
        off(); return;
    }
    own(0);
    int look = 0;
    for (int i = 0; i < G.r.lines; i++) look |= G.r.line[i].bad;
    char t[72];
    if (G.r.how == PF_DONE) snprintf(t, sizeof t, "%s", G.r.say[0] ? G.r.say : "done"); else snprintf(t, sizeof t, "%s, %d of %d %s", G.r.how == PF_SONG ? "no two songs played" : G.r.how == PF_LATE ? "the sound came close to a gap" : "stopped", (int)G.r.measured, (int)G.r.of, STEPS);
    if (xrr_tests_said) xrr_tests_said(my_test(), G.r.how == PF_DONE ? look ? TG_LOOK : TG_OK : G.r.how == PF_STOPPED ? TG_NONE : TG_LOOK, t, 1);
    if (G.r.how != PF_STOPPED) G.why = G.r.how == PF_SONG ? "because nobody brought two songs" : G.r.how == PF_LATE ? "because the sound came close to a gap" : "because nobody came back to the main screen";
    if (xrr_tests_ended) xrr_tests_ended(my_test(), G.r.how == PF_DONE ? "done, %.0s%d of %d %s" : "stopped %s, %d of %d %s", G.why, (int)G.r.measured, (int)G.r.of, STEPS);
    if (usb) ts_save_later(); else ts_save(text ? G.parts ? "savings" : "profile" : NULL, text);
    free(text);
    t3_keep(T3_SAVINGS, T3_NONE);
    if (leads()) { off(); if (G.r.how == PF_STOPPED) ts_stop_all(); return; }
    ts_box_begin(TB_PROFILE, NULL);
    G.st = RESULT; G.at = now;        /* stopped by hand: no page, only a line that says where it went */
    xrr_cfg_set(my_key(), "off");
}
static void gate(long now)                       /* a song on Deck 3 is never ended without a question */
{
    int is = G.parts & PA_LOAD || chip() ? t3_gate(T3_SAVINGS) : T3_GO;
    if (is == T3_WAIT) return;
    if (is == T3_NOT) { xrr_log("FIND_SAVINGS not started: Deck 3 plays"); off(); return; }
    if (G.pushed) so_push();
    begin(now);
}
static void step(void)
{
    static int usb;
    long now = xrr_now_ms();
    int want = wanted(), said;

    if (G.st == OFF) { G.parts = want ? 0 : saves_wanted(); want |= G.parts != 0; }
    if (G.st == OFF && !want) return;
    if (G.st == OFF) {
        usb = 0; G.at = now; G.pushed = 0;
        if (G.parts & PA_GRAPHICS && G.parts != PA_ALL && pf_graphics() != 2) { xrr_log("PROFILE not started: the graphics chip's part is not in this build, or it is off"); xrr_cfg_set(my_key(), "off"); return; }
        if (G.parts && !chip() && ts_from_page(1)) { G.st = GATE; return; }
        if (!G.parts && (leads() || ts_from_page(1))) { begin(now); return; }
        if (!ts_box_free(TB_PROFILE)) return;     /* the other one's box first */
        ts_box_begin(TB_PROFILE, NULL); G.st = ASK; xrr_log("%s asks: PUSH starts it, BACK does not", G.parts ? "FIND_SAVINGS" : "PROFILE");
    }
    if (G.st == RESULT && ts_box_lost(TB_PROFILE)) { if (ts_box_free(TB_PROFILE)) ts_box_end(); G.st = OFF; return; }
    if (G.st == GATE) { if (want) gate(now); else off(); return; }      /* the answers are that question's */
    said = ts_box_answer();
    if (said >= TA_BACK) G.why = said == TA_USB ? "by USB STOP" : "with BACK";
    if (G.st == RUN && (!want || others() || rrp_computer_mode() == 1)) { pf_stop(); said = TA_BACK; G.why = !want ? "by its setting" : others() ? "by All mods" : "by computer mode"; }
    switch (G.st) {
    case ASK:
        if (xrr_mods_on() && ts_covered()) G.at = now;
        if (said >= TA_BACK || !want) { xrr_log("PROFILE not started"); off(); }
        else if (said == TA_PUSH && G.parts) { ts_box_end(); G.pushed = 1; G.st = GATE; }        /* that question has a box of its own */
        else if (said == TA_PUSH) { so_push(); begin(now); }
        else ask();
        break;
    case RUN:
        if (said == TA_PUSH && !so_push()) G.big = !G.big;
        if (said >= TA_BACK) { pf_stop(); usb = said == TA_USB; own(0); ts_box(NULL); G.st = ENDS; G.at = now; }      /* pf_stop again: pf_start forgets one that came while it began */
        else run_box();
        over(usb, now);
        break;
    case ENDS: over(usb, now); break;
    case RESULT:
        if (want || profile_wanted() || saves_wanted() || said >= TA_PUSH) { ts_box_end(); G.st = OFF; break; }        /* PUSH and BACK both close it, and so does the next run */
        if (G.r.how == PF_STOPPED) { if (gone(now)) { ts_box_end(); G.st = OFF; } break; }
        result_box();
        break;
    default: break;
    }
}
static int profile_init(void)
{
    char v[8];
    if (ts_box_init()) { xrr_log("PROFILE_REFUSED it could not hear the keys, so nobody could stop it"); return -1; }
    if (xrr_cfg("profile_scale", v, sizeof v)) {  /* bench: thousandths of every time; by hand (glibc 2.13) */
        int m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 1000; c++) m = m * 10 + (*c - '0');
        if (m >= 20 && m <= 1000) G.quick = m;
    }
    for (int i = 0; xrr_saving[i].key; i++) { own_more(xrr_saving[i].key); if (xrr_saving[i].more) own_more(xrr_saving[i].more); }
    return 0;
}
static void profile_poll(void)
{
    static int late;                             /* the silent deck has to go away after the end as well */
    step();
    if (G.st == RUN && G.parts) late = 1;
    if (late) { pf_saves_poll(G.st != RUN); if (G.st != RUN && !pf_busy() && pf_deck3(0) == D3_OFF) late = 0; }
    int runs = G.st == ASK || G.st == RUN || G.st == GATE;
    so_hold(SO_PROFILE, runs && !G.parts ? SO_TWO : 0); so_hold(SO_SAVINGS, runs && G.parts ? songs() : 0);
}        /* after BACK was heard */
const xrr_module xrr_mod_profile = { "profile", 0, profile_init, profile_poll, 1 };
