/* injaudit.c -- ExtendRR: MODS menu > More > Tests > "Injector audit": how well could a library be brought into this player? It only reads.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   inject_audit = off (default): the audit stays idle, including in Developer mode.
 *                  on: make the standalone test available. Only a request from the Tests page starts it.
 *                  run: a request from the menu, never a startup setting. Old automatic settings are ignored.
 *
 * It has to see three things: nothing plays, a song loads, two songs play. The PUSH on the page says that it stops both decks and that two songs come
 * later; both is done by tests/songs.c. What that cannot do, the box asks for, one thing at a time. To the decks it does nothing else.
 * This file is the poll thread's part; the reading is ia_read.c, on a thread of its own. BACK stops it at once.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../tests/left.h"
#include "../tests/need.h"
#include "../tests/songs.h"
#include "../tests/tests.h"
#include "injaudit.h"

static int g_offered, g_quick = 1000;
static int is(const char *w) { char v[16]; return xrr_cfg("inject_audit", v, sizeof v) && !strcmp(v, w); }
int xrr_ia_offered(void) { return __atomic_load_n(&g_offered, __ATOMIC_ACQUIRE) && (is("on") || is("run")); }

static int scene(void)
{
    static int was = IA_OTHER;                   /* one moment that cannot be read is no other scene: it stays as it was */
    uint32_t st, id; int kind, plays = 0, unread = 0, known = 0, loads = 0;
    for (int d = 0; d < 2; d++) {
        const int is = rrp_deck_plays(d);
        plays += is == 1; known += is >= 0; unread += is == -1;
        loads |= rrp_loads_now(d, NULL, NULL) == RRP_LOADS || (!rrp_deck_rec(d, &st, &kind, &id) && st == RRP_DECK_LOADING);
    }
    return was = loads ? IA_LOADS : unread ? was : plays == 2 ? IA_SONGS : !plays && known == 2 ? IA_IDLE : IA_OTHER;
}

/* ---- the box ---- */
enum { OFF, RUN, ENDS, RESULT };
static struct { int st, holding, usb; long at; const char *why; } G;
#define LINE(b, i, l, ...) do { (b)->line[i].look = (l); snprintf((b)->line[i].text, sizeof (b)->line[i].text, __VA_ARGS__); } while (0)
static void hide_or(const struct ts_box *b) { if (ts_covered()) ts_box(NULL); else ts_box(b); }
static int wants(const struct ia_show *s) { return s->phase ? 0 : s->need & 1 << IA_IDLE ? SO_STILL | SO_LATER | SO_ANEW : s->need ? SO_TWO : 0; }
static void run_box(void)
{
    struct ts_box b; struct ia_show s; struct so_say y;
    memset(&b, 0, sizeof b); ia_state(&s);
    snprintf(b.title, sizeof b.title, "INJECTOR AUDIT");
    const int w = wants(&s);
    if (w && so_say(&y, w)) ts_songs_box(&b, &y);
    else if (w == SO_TWO && s.need == 1 << IA_LOADS) { snprintf(b.head, sizeof b.head, "Load another song on deck 1"); b.head_look = TG_LOOK; LINE(&b, 0, 0, "The test has to see a song load."); }
    else { snprintf(b.head, sizeof b.head, ND_HANDS); LINE(&b, 0, 0, "Now: %s", s.phase ? "the player is compared with its own files" : w == SO_TWO ? "two songs play" : "nothing plays"); }
    LINE(&b, 2, 0, "It only reads. Nothing is changed in the player.");
    if (!s.phase) { const int done = !(s.need & 1 << IA_IDLE) + !(s.need & 1 << IA_LOADS) + !(s.need & 1 << IA_SONGS); LINE(&b, 3, 0, "Seen: %s%s%s%s", s.need & 1 << IA_IDLE ? "" : "stopped. ", s.need & 1 << IA_LOADS ? "" : "a load. ", s.need & 1 << IA_SONGS ? "" : "two songs.", done ? "" : "nothing yet"); }
    ts_left(b.left, sizeof b.left, 0, 0, s.left_s, 0);
    snprintf(b.back, sizeof b.back, "stop the test");
    hide_or(&b);
}
static int summary(struct ts_box *b, char *one, size_t n)
{
    const struct ia_facts *f = ia_result(); char head[48], why[200]; const int v = ia_verdict(f, head, sizeof head, why, sizeof why);
    snprintf(b->head, sizeof b->head, "%s", head); int k = 0;
    if (v == IA_LIMITS || v == IA_YES) for (int i = 0; i < IA_OTHER; i++) { const int bad = ia_bad10(&f->seen[i]); if (bad >= 0) LINE(b, k++, 0, "%s: %d.%d %% bad moments, the longest %ld ms", i == IA_IDLE ? "Both stopped" : i == IA_SONGS ? "Two songs" : "A song loads", bad / 10, bad % 10, f->seen[i].longest); }
    else LINE(b, k++, TG_LOOK, "%.90s", why);
    if (f->files) LINE(b, k++, f->strange ? TG_LOOK : TG_OK, "%d places changed by ExtendRR, %d by nobody we know", f->changed - f->strange, f->strange);
    if (f->held_ms >= 0) LINE(b, k++, 0, "At the start the player was held for %d ms", f->held_ms);
    LINE(b, k, 0, "No second injection was tried.");
    if (f->files && !f->why) snprintf(one, n, "%.28s. %d places changed, %d by nobody", head, f->changed, f->strange); else snprintf(one, n, "%.70s", why);
    return v == IA_YES || v == IA_LIMITS ? TG_OK : v == IA_NO ? TG_LOOK : TG_NONE;
}
static void result_box(void)
{
    struct ts_box b; char one[72];
    memset(&b, 0, sizeof b); snprintf(b.title, sizeof b.title, "INJECTOR AUDIT: RESULT");
    b.head_look = summary(&b, one, sizeof one); ts_box_ends(&b, 0); hide_or(&b);
}

/* ---- beginnings and ends ---- */
static void stop_now(void) { ia_stop("stopped"); }         /* key thread */
static void back_to_on(void) { if (!is("on") && !is("off")) xrr_cfg_set("inject_audit", "on"); }
static void over(long now)
{
    /* Give the decks back before publishing the result and asking for a save.
     * The idle and result screens must never go back into the song controller. */
    if (G.holding) {
        G.holding = 0;
        so_hold(SO_INJECT, 0);
    }
    struct ts_box b; char one[72]; memset(&b, 0, sizeof b);
    const int grade = summary(&b, one, sizeof one);
    if (xrr_tests_said) xrr_tests_said(TS_INJECT, G.why ? TG_NONE : grade, G.why ? "stopped" : one, 1);
    if (xrr_tests_ended) { if (G.why) xrr_tests_ended(TS_INJECT, "stopped %s", G.why); else xrr_tests_ended(TS_INJECT, "%s", ia_result()->why ? ia_result()->why : "done"); }
    if (G.usb) ts_save_later(); else ts_save(NULL, NULL);
    ts_box_begin(TB_INJECT, NULL); G.st = RESULT; G.at = now;
    back_to_on();
}
static void step(long now)
{
    const int want = is("run"); int runs = ia_state(NULL);
    if (runs) ia_scene(scene());
    if (runs && (is("off") || !xrr_mods_on())) ia_stop("switched off");
    if (G.st == OFF && !want) return;
    if (G.st == OFF || (G.st == RESULT && want)) {
        if (!ts_from_audit_page || !ts_from_audit_page() || !ts_box_free(TB_INJECT) || runs) {
            back_to_on();
            return;
        }
        G.why = NULL;
        G.usb = 0;
        ia_scene(scene());
        ts_box_begin(TB_INJECT, stop_now);
        if (ia_start(0, g_quick)) { xrr_log("INJECT_AUDIT not started: no thread"); ts_box_end(); G.st = OFF; back_to_on(); return; }
        G.st = RUN; runs = 1;          /* what was asked above is older than the start: with it the test was "over" at once, and BACK had nothing to stop */
    }
    if (G.st == RESULT && ts_box_lost(TB_INJECT)) { if (ts_box_free(TB_INJECT)) ts_box_end(); G.st = OFF; return; }
    const int said = ts_box_answer();
    if (G.st == RUN && (said >= TA_BACK || !want)) { G.usb = said == TA_USB; G.why = !want ? "by its setting" : G.usb ? "by USB STOP" : "with BACK"; ia_stop("stopped"); ts_box(NULL); G.st = ENDS; }
    if (G.st == RUN && said == TA_PUSH) so_push();
    if (G.st == RUN || G.st == ENDS) { if (!runs) over(now); else if (G.st == RUN) run_box(); return; }
    if (said >= TA_PUSH || (G.why && now - G.at > 3000)) { ts_box_end(); G.st = OFF; return; }
    if (!G.why) { result_box(); return; }
    struct ts_box b; memset(&b, 0, sizeof b); b.small = 1; snprintf(b.title, sizeof b.title, "INJECTOR AUDIT"); snprintf(b.head, sizeof b.head, "Stopped. %.50s", ts_save_says());
    hide_or(&b);
}
static int offer(void)
{
    char v[16];
    if (ts_box_init()) { xrr_log("INJECT_AUDIT_REFUSED it could not hear the keys, so nobody could stop it"); return -1; }
    if (xrr_cfg("inject_audit_scale", v, sizeof v)) { const int m = (int)ia_num(v, 10); if (m >= 10 && m <= 1000) g_quick = m; }      /* bench: thousandths of every time */
    __atomic_store_n(&g_offered, 1, __ATOMIC_RELEASE);
    return 0;
}
static int ia_init(void) { return is("on") ? offer() : 0; }
static void ia_poll(void)
{
    static int no;
    if (!__atomic_load_n(&g_offered, __ATOMIC_ACQUIRE) && (no || !is("on") || (no = offer()) != 0)) return;
    step(xrr_now_ms());
    struct ia_show s; int w = 0;
    if (G.st == RUN && ia_state(&s)) w = wants(&s);
    if (w & SO_TWO) so_need(3000);               /* it waits for them: so they are started, and kept going */
    if (w || G.holding) {
        so_hold(SO_INJECT, w);
        G.holding = w != 0;
    }
}
const xrr_module xrr_mod_injaudit = { "inject_audit", 0, ia_init, ia_poll, 1 };
