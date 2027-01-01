/* host_warn_test.c -- ExtendRR: host test of src/mods/warn, the warnings on our own screens.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player is four words here (the bar, the box, a text over each deck), the screen is what rrp_fb1_sign was given. The clock stands
 * still between the looks. What it has to show: every message the strip stands for is seen on every screen, in any order and
 * however many there are; every question and every number we do not know is left to the player; each of our own five says its
 * piece once, and says nothing in ordinary use. See tests/host.h.
 */
#include "host.h"
static long g_ms = 100000;
static int g_real;                                /* 1 = the race test: the real clock */
static long t_now(void) { return g_real ? h_now() : g_ms; }
#define xrr_now_ms t_now
#define WARN_STATFS(dir) t_statfs(dir)
static long t_free = -1; static long t_statfs(const char *d) { (void)d; return __atomic_load_n(&t_free, __ATOMIC_RELAXED); }

/* ---- the player and the rest of ours, as this module sees them ---- */
#include "../src/platform/display.h"
#include "../src/platform/decks.h"
#include "../src/platform/peek.h"
#include "../src/ui/ui.h"
struct cdjv_guest;
static _Atomic int p_line, p_box, p_deck[2], p_play = 1, p_menu, p_cdj = 1, p_room = RRP_SIGN_BASE;
int rrp_stock_line(void) { return p_line; }
int rrp_stock_box(void) { return p_box; }
int rrp_stock_message(void) { return p_line ? p_line : p_box; }
int rrp_stock_deck_message(int d) { return p_deck[d]; }
int rrp_stock_play_screen(void) { return p_play; }
const char *rrp_stock_elsewhere(void) { return p_line || p_box || !p_play ? "something" : NULL; }
int xrr_cdjview_shows(const struct cdjv_guest *g) { (void)g; return p_cdj && p_room == RRP_SIGN_BASE; }
int xrr_cdjview_shows_any(void) { return p_room == RRP_SIGN_BASE; }
int xrr_demo_shows(void) { return 0; }
static int t_lent; int xrr_cdjview_lent(void) { return t_lent; }
static unsigned t_frames; static int t_step = 50; unsigned xrr_cdjview_pace(int *step) { *step = t_step; return t_frames; }
int xrr_page_open(void) { return p_menu; }
static _Atomic int p_list; int xrr_menu_list_open(void) { return p_list; }
int xrr_box_up(void) { return 0; }
const char *cdjv_feed_text(int m) { static char t[24]; snprintf(t, sizeof t, "DECK TEXT %d", m); return t; }
static int n_sign, n_note; static rrp_sign t_sign; static int t_up;
static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER; static unsigned t_sum;
int rrp_fb1_sign(const rrp_sign *s)
{
    pthread_mutex_lock(&t_mx);
    n_sign++; __atomic_store_n(&t_up, s != NULL, __ATOMIC_RELAXED); if (s) t_sign = *s;
    if (t_up) for (int i = 0; i < 800 * t_sign.h; i++) t_sum += t_sign.px[i];                 /* the plane reads it */
    pthread_mutex_unlock(&t_mx);
    return p_room;
}
int rrp_fb1_sign_room(void) { return p_room; }
static _Atomic long p_film; static _Atomic int n_warned; long rrp_fb1_curtain_since(void) { return p_film; }                       /* the start animation runs since */
void rrp_fb1_curtain_warned(const char *words) { (void)words; n_warned++; p_film = 0; }
static const rrp_view *t_note; int xrr_note(const rrp_view *v, int changed) { t_note = v; n_note += v && changed; if (v && changed) v->render(); return v != NULL; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
static char t_cfg[16][16]; static int t_ncfg;                                                 /* the settings that are on */
int xrr_cfg_on(const char *k, int def) { (void)def; for (int i = 0; i < t_ncfg; i++) if (!strcmp(t_cfg[i], k)) return 1; return 0; }
static int t_hand; int xrr_cfg(const char *k, char *o, size_t n) { if (!t_hand || strcmp(k, "auto_change")) return 0; snprintf(o, n, "manual"); return 1; }
static void cfg(const char *k) { snprintf(t_cfg[t_ncfg++], sizeof t_cfg[0], "%s", k); }
static int t_auto, t_mix, t_practice; int xrr_autoplay_get(void) { return t_auto; }
int xrr_automix_on(void) { return t_mix; }
int xrr_practice_on(void) { return t_practice; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }          /* the reading itself is the ARM test's */
static struct { uint32_t state; struct rrp_transport t; struct rrp_status st; struct rrp_mix mix; int fail; } D[2];
int rrp_deck_rec(int d, uint32_t *s, int *k, uint32_t *id) { *s = D[d].state; *k = 2; *id = 1; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *s) { *o = D[d].t; *s = 0; return D[d].fail; }
int rrp_deck_status(int d, struct rrp_status *o) { *o = D[d].st; return 0; }
int rrp_deck_mix(int d, struct rrp_mix *o) { *o = D[d].mix; return 0; }

#include "../src/mods/warn/warn_watch.c"
#include "../src/mods/warn/warn.c"

/* ---- helpers ---- */
static const struct wq_item *now_said(void) { return t_up && g_q.cur >= 0 ? &g_q.it[g_q.cur] : NULL; }
static void go(int ms) { for (int t = 0; t < ms; t += 100) { g_ms += 100; look(); } }
static void quiet(void) { p_line = p_box = p_deck[0] = p_deck[1] = 0; p_menu = 0; p_play = 1; go(20000); }
static void room(int r, int cdj) { p_room = r; p_cdj = cdj; go(200); }
static int says(const char *w) { const struct wq_item *i = now_said(); return i && strstr(i->words, w) != NULL; }
static void put(const struct warn_text *t, int deck, int on) { *(t->what == WT_LINE ? &p_line : t->what == WT_BOX ? &p_box : &p_deck[deck - 1]) = on ? t->number : 0; }
static uint16_t ink(void) { return t_up ? t_sign.px[799 + 800 * (t_sign.h / 2)] : 0; }          /* the bar's colour at its right end */

static void table(void)
{
    int bad = 0, n = 0, ours = 0, twice = 0; char w[200];
    const struct warn_text *t;
    for (int i = 0; (t = warn_text_at(i)); i++) {
        n++; ours += t->ours;
        for (int k = 0; k < i; k++) twice += warn_text_at(k)->what == t->what && warn_text_at(k)->number == t->number;
        if (!t->ours) continue;
        for (int h = WARN_LOW; h <= WARN_HIGH; h += WARN_HIGH - WARN_LOW) {
            struct wq q; wq_init(&q);
            const struct wq_item *it = wq_player(&q, 1, t, t->words ? t->words : "E-8302 SONG IS NOT READY", t->what == WT_DECK ? 2 : 0);
            int need = warn_draw_needs(WARN_W, h, it);
            if (need > WARN_W - 44) { bad++; printf("     %d at %d high needs %d: %s | %s\n", t->number, h, need, it->words, it->plain); }
            if (strchr(it->plain, '%')) bad++;
        }
    }
    snprintf(w, sizeof w, "WT1 %d messages, %d in our strip, %d the player's own; each once, each fits on one line at both sizes with the counter beside it", n, ours, n - ours);
    CHECK(!bad && !twice && n >= 80, w);
    static const short ASK[] = { 300, 301, 303, 315, 319, 322, 323, 324, 326, 327, 328, 400, 401 };
    int wrong = 0, open = 0;
    for (unsigned k = 0; k < sizeof ASK / sizeof *ASK; k++) wrong += xrr_warn_tells(1, ASK[k]);
    for (int m = 1; m < 65536; m++) { const struct warn_text *l = warn_text(WT_LINE, m), *b = warn_text(WT_BOX, m); open += xrr_warn_tells(0, m) != (l && l->ours) || xrr_warn_tells(1, m) != (b && b->ours) || (!l && xrr_warn_tells(0, m)); }
    CHECK(!wrong && !open, "WT2 questions, boxes that wait and every number that is not in the table, 1 to 65535: the player's own picture");
    CHECK(!xrr_warn_tells(0, 0) && !xrr_warn_tells(1, -1) && !xrr_warn_tells(0, 0x7fffffff), "WT3 no message, one that cannot be read, a number as big as can be: not ours either");
}

/* Over our song list (playtest 18c: "a little bit aggressive"): only what cannot wait, once, for some seconds */
static void over_the_list(void)
{
    int bad = 0, now = 0, quiet_ = 0; const struct warn_text *t;
    #define LIST_ON(on) do { p_list = p_menu = (on); room((on) ? RRP_SIGN_VIEW : RRP_SIGN_BASE, !(on)); } while (0)
    quiet(); LIST_ON(1);
    for (int i = 0; (t = warn_text_at(i)); i++) {
        if (!t->ours) continue;
        const int deck = t->what == WT_DECK ? 1 + i % 2 : 0; put(t, deck, 1); go(100);
        const int is = t_up, may = warn_text_now(t->what, t->number); bad += is != may; now += is; quiet_ += !is;
        if (is) { go(7000); bad += t_up != (t->number == 122 && t->what == WT_DECK); }
        put(t, deck, 0); go(1500); bad += t_up;
    }
    char w[200]; snprintf(w, sizeof w, "WT70 the song list is open: %d of the player's messages are said there, for 6 s, EMERGENCY LOOP as long as it holds; the other %d are not", now, quiet_); CHECK(!bad && now > 15 && quiet_ > 30, w);
    p_box = 325; p_deck[0] = 106; go(1500); p_box = 0; go(1000); const int none = !t_up; LIST_ON(0); go(3000);
    CHECK(none && !t_up, "WT71 LOAD on a deck that has just ended, with LOAD LOCK on: the list and its foot say it, no line over it, and none when it is closed"); quiet();
    LIST_ON(1); p_deck[1] = 104; go(500); const int there = says("104"); go(6000); const int gone = !t_up; LIST_ON(0); go(1000);
    CHECK(there && gone && !t_up, "WT72 a song that cannot be played: said there for 6 s, and not again when the list is closed"); quiet();
    LIST_ON(1); const struct xrr_warn info = { "logs", XRR_WARN_INFO, 0, "LOG PAUSED", NULL, 3000 }, next = { "next", XRR_WARN_ATTENTION, 1, "30 SECONDS LEFT", "Deck 2 is empty. Load a song.", 0 };
    xrr_warn_say(&info); go(1000); const int waits = !t_up; xrr_warn_say(&next); go(20000); const int stays = says("30 SECONDS"); xrr_warn_done("next"); go(200); const int over_ = !t_up; LIST_ON(0); go(500);
    CHECK(waits && stays && over_ && says("LOG PAUSED"), "WT73 ours: 30 SECONDS LEFT is said over the list as long as it holds, LOG PAUSED waits until it is closed"); quiet();
    #undef LIST_ON
}
static void each(void)
{
    static const struct { int room, cdj, y, h; const char *n; } R[] = { { RRP_SIGN_BASE, 1, CDJ_Y, WARN_LOW, "CDJ View" }, { RRP_SIGN_BASE, 0, 0, WARN_HIGH, "a whole picture (VJ View, arcade, demo)" }, { RRP_SIGN_VIEW, 0, 0, WARN_HIGH, "the song list" } };
    for (int r = 0; r < 3; r++) {
        int late = 0, place = 0, gone = 0, colour = 0, kept = 0, n = 0, row = 0; char w[160]; const struct warn_text *t;
        quiet(); room(R[r].room, R[r].cdj);
        for (int i = 0; (t = warn_text_at(i)); i++) {
            if (!t->ours) continue;
            int deck = t->what == WT_DECK ? 1 + i % 2 : 0;
            put(t, deck, 1); go(100);
            if (r == 0 && t->what == WT_DECK && t->grade == XRR_WARN_INFO) { row++; late += t_up; put(t, deck, 0); go(300); continue; }      /* at the deck itself */
            n++;
            const struct wq_item *it = now_said();
            if (!it || it->number != t->number || it->deck != deck) late++;
            place += !t_up || t_sign.y_base != R[r].y || t_sign.y_view != 0 || t_sign.h != R[r].h;
            colour += ink() != (t->grade == XRR_WARN_INFO ? UI_SELECT : t->grade == XRR_WARN_ATTENTION ? UI_AMBER : UI_RED);
            go(2500); if (!(it = now_said()) || it->number != t->number) kept++;
            put(t, deck, 0); go(100); if (t_up) gone++;
        }
        snprintf(w, sizeof w, "WT%d %s: each of %d is there with the next look, in its colour and place, stays, and goes with its cause (%d stand at the deck)", 4 + r, R[r].n, n, row);
        CHECK(!late && !place && !gone && !colour && !kept, w);
        if (late || place || gone || colour || kept) printf("     late %d place %d gone %d colour %d kept %d\n", late, place, gone, colour, kept);
    }
}

static void several(void)
{
    quiet(); room(RRP_SIGN_BASE, 0);
    p_box = 312; p_deck[1] = 122; go(100);
    int one = says("DECK TEXT 122") && now_said()->deck == 2 && strstr(now_said()->plain, "Deck 2 is in an emergency loop. Load a song on deck 1.");
    go(60000); one &= says("DECK TEXT 122") && ink() == UI_AMBER;
    CHECK(one, "WT7 EMERGENCY LOOP: the text and the box are one thing, with the deck's number and what to do, for as long as it holds (60 s)");
    p_deck[0] = 116; go(100); int note = says("116"); go(1000); note &= says("116"); go(200); p_deck[0] = 0; go(100);
    CHECK(note && says("122"), "WT8 a note in between is seen, then the loop is said again");
    p_line = 201; go(100); int first = says("STICK NOT READ"); go(1500); p_line = 0; go(200);
    CHECK(first && says("122"), "WT9 an error goes before it at once; the loop is back when that is over");
    { int k = 0; while (stx_list[k].what != STX_LINE || stx_list[k].number != 201) k++; stx_where[k] = 1; strcpy(stx_pool + 1, "THE PLAYER'S OWN"); p_line = 201; go(100); int own = says("THE PLAYER'S OWN"); go(1500); p_line = 0; stx_where[k] = 0; go(200);
      CHECK(own && says("122"), "WT9b its words were read at start (platform/stocktext.c): they are said, not ours"); }
    p_deck[1] = 0; p_box = 0; go(100); CHECK(!t_up, "WT10 loaded: gone at once");
    int n = n_sign; go(10000); CHECK(n_sign == n, "WT11 nothing to say: the screen is not touched");
    p_line = 210; go(100); n = n_sign; go(10000); CHECK(n_sign == n && says("WRONG KIND OF DEVICE"), "WT12 one thing that stays: drawn once"); p_line = 0;
    quiet();
    /* a deck's error that stands for good: where CDJ View has a row for it the strip is free again after 10 s, on a whole picture it stays */
    room(RRP_SIGN_BASE, 1); p_deck[0] = 103; go(9000); int there = says("103"); go(1500); int free_ = !t_up;
    room(RRP_SIGN_VIEW, 0); int again = !t_up; go(11000); again &= !t_up; room(RRP_SIGN_BASE, 0); go(30000);
    CHECK(there && free_ && again && says("103"), "WT13 E-8304 stands: 10 s, then only the deck's own row, and not once more on the next screen; all the time over VJ View");
    /* END and NOT LOADED stand for hours: no strip each time the menu opens */
    quiet(); room(RRP_SIGN_BASE, 1); p_deck[0] = 106; p_deck[1] = 125; go(5000); int nag = 0;
    for (int i = 0; i < 20; i++) { p_menu = 1; go(500); nag += t_up; p_menu = 0; go(500); nag += t_up; }
    CHECK(!nag, "WT14 END and NOT LOADED were seen at the deck: the menu opens 20 times and nothing is said again");
    p_menu = 1; go(300); p_deck[0] = 119; go(200); CHECK(says("119"), "WT15 but a new note under the open menu is"); p_menu = 0;
    quiet();
}

/* Everything in any order: whatever the player says has to be on the strip for 1.2 s */
static void any_order(void)
{
    enum { EV = 6000 };
    static struct { int number, deck, what, grade, shown, live, at; } e[EV];
    int n = 0, cur[4] = { -1, -1, -1, -1 }, lost = 0, lost_info = 0, wrong = 0, most = 0; long rest[4] = { 0 }; unsigned x = 1;
    static const struct warn_text *L[4][64]; int nl[4] = { 0 }; const struct warn_text *t;
    for (int i = 0; (t = warn_text_at(i)); i++) if (t->ours) { int s = t->what == WT_LINE ? 0 : t->what == WT_BOX ? 1 : 2; if (t->number != 312) L[s][nl[s]++] = t; if (s == 2) L[3][nl[3]++] = t; }
    quiet(); room(RRP_SIGN_BASE, 0);
#define RND(m) ((x = x * 1103515245u + 12345u) / 65536u % (m))
    while (n < EV) {
        for (int s = 0; s < 4; s++) {
            if (rest[s] - g_ms > 0) continue;
            if (cur[s] >= 0) { e[cur[s]].live = 0; cur[s] = -1; if (s == 0) p_line = 0; else if (s == 1) p_box = 0; else p_deck[s - 2] = 0; rest[s] = g_ms + 200 + RND(12000); continue; }
            if (n == EV) continue;
            t = L[s][RND(nl[s])];
            cur[s] = n; e[n].number = t->number; e[n].deck = s < 2 ? 0 : s - 1; e[n].what = t->what; e[n].grade = t->grade; e[n].live = 1; e[n].at = (int)g_ms; n++;
            if (s == 0) p_line = t->number; else if (s == 1) p_box = t->number; else p_deck[s - 2] = t->number;
            rest[s] = g_ms + 500 + RND(6000);
        }
        go(100);
        const struct wq_item *it = now_said(); int alive_ = 0;
        for (int s = 0; s < 4; s++) alive_ += cur[s] >= 0 && e[cur[s]].grade > XRR_WARN_INFO;
        if (alive_ && !it) wrong++;
        if (!it) continue;
        int hit = 0;
        for (int k = n - 1; k >= 0 && k > n - 40 && !hit; k--) if (e[k].number == it->number && e[k].deck == it->deck && e[k].what == it->what) { e[k].shown += 100; hit = 1; for (int o = k - 1; o >= 0 && o > n - 40; o--) if (e[o].number == it->number && e[o].deck == it->deck && e[o].what == it->what && e[o].shown < WQ_SEEN) e[o].shown += 100; }      /* the same words said twice are one thing */
        wrong += !hit;
    }
    for (int s = 0; s < 4; s++) cur[s] = -1;
    p_line = p_box = p_deck[0] = p_deck[1] = 0;
    for (int i = 0; i < 300; i++) { go(100); const struct wq_item *it = now_said(); if (it) for (int k = n - 1; k >= 0 && k > n - 40; k--) if (e[k].number == it->number && e[k].deck == it->deck && e[k].what == it->what) { e[k].shown += 100; break; } }
    for (int k = 0; k < n; k++) if (e[k].shown < WQ_SEEN - 100) { if (e[k].grade > XRR_WARN_INFO) lost++; else lost_info++; if (lost + lost_info < 6) printf("     %d on deck %d, grade %d: %d ms\n", e[k].number, e[k].deck, e[k].grade, e[k].shown); }
    char w[200]; snprintf(w, sizeof w, "WT16 %d messages in any order, up to four at a time, 0.5 to 6.5 s each: every one was on the strip for 1.2 s (errors and warnings missed: %d, notes: %d)", n, lost, lost_info);
    (void)most; CHECK(!lost && !lost_info, w); CHECK(!wrong, "WT17 at no moment was an error there and the strip empty, and it never said what was not");
    quiet();
}

/* ---- the call for the others ---- */
static void others(void)
{
    struct xrr_warn a = { "guard", XRR_WARN_ERROR, 0, "RACERR STOPPED", "The music continues. Restart the player when you can.", 5000 }, b = { "radio", XRR_WARN_INFO, 1, "NO MORE SONGS", "Radio starts again from the top on deck %d.", 0 };
    quiet(); room(RRP_SIGN_BASE, 0);
    CHECK(xrr_warn_say(&b) == 1 && xrr_warn_say(&a) == 1, "WT18 two things of ours are taken"); go(100);
    int one = says("RACERR") && ink() == UI_RED; go(1000); one &= says("RACERR"); CHECK(one, "WT19 the error first; it is read before anything else has its turn");
    int turns = 0, was = -1; for (int i = 0; i < 40; i++) { go(100); int k = says("NO MORE"); turns += k != was; was = k; } go(4000);
    CHECK(says("NO MORE") && turns >= 1 && strstr(now_said()->plain, "on deck 1."), "WT20 the note is seen too, and the error is over after its 5 s");
    int n = n_sign; for (int i = 0; i < 50; i++) { xrr_warn_say(&b); go(100); } CHECK(n_sign == n, "WT21 the same words again keep it, and are not drawn again");
    b.words = "RADIO IS OFF"; xrr_warn_say(&b); go(100); CHECK(says("RADIO IS OFF"), "WT22 other words for the same thing take its place");
    p_deck[0] = 102; go(100); CHECK(says("102"), "WT23 the player's error goes before all of ours"); p_deck[0] = 0; go(4000);
    xrr_warn_done("radio"); go(100); CHECK(!t_up, "WT24 done: gone"); xrr_warn_done("radio"); xrr_warn_done("nobody"); xrr_warn_done(NULL);
    CHECK(!xrr_warn_say(NULL) && !xrr_warn_say(&(struct xrr_warn){ NULL, 0, 0, "X", NULL, 0 }) && !xrr_warn_say(&(struct xrr_warn){ "x", 7, 0, "X", NULL, 0 }), "WT25 nonsense is not taken");
    { struct wq q; static uint16_t px[5][800 * WARN_HIGH]; int kept = 1, own = 1;      /* + TAGGED with deck 3 in the hands: the message has its number (browse/taglist_deck.c) */
      for (int d = 0; d < 6; d++) {
          wq_init(&q); struct wq_item it; const struct xrr_warn w = { "deck", XRR_WARN_INFO, d, "+ TAGGED", "Glass Garden", 0 };
          kept &= wq_say(&q, 1, &w) == 1; for (int i = 0; i < WQ_N; i++) if (q.it[i].used) it = q.it[i];
          kept &= it.deck == (d < 5 ? d : 0); if (d < 5) warn_draw(px[d], 800, WARN_HIGH, &it, 0, 1);
      }
      for (int d = 1; d < 5; d++) for (int e = 0; e < d; e++) own &= memcmp(px[d], px[e], sizeof px[d]) != 0;
      CHECK(kept && own, "WT25b a message about deck 3 or 4 says so, as one about deck 1 or 2; there is no fifth"); }
    int in = 0; char id[8]; for (int i = 0; i < 40; i++) { snprintf(id, sizeof id, "n%d", i); in += xrr_warn_say(&(struct xrr_warn){ id, XRR_WARN_ATTENTION, 0, id, "x", 0 }); }
    p_deck[1] = 104; p_line = 201; go(100); int e1 = says("104"); go(1300); int e2 = says("STICK NOT READ"); CHECK(in == 40 && e1 && e2, "WT26 forty things at once: the player's two errors still come first");
    for (int i = 0; i < 40; i++) { snprintf(id, sizeof id, "n%d", i); xrr_warn_done(id); } quiet(); CHECK(!t_up, "WT27 and all of it goes away");
    /* the player's own PLAY screen: only ours, in the line of the notes */
    b.words = "NO MORE SONGS"; room(RRP_SIGN_NOWHERE, 0); xrr_warn_say(&b); go(100); int line = t_note == &NOTE && xrr_warn_notes() && !t_up;
    p_line = 205; go(200); int away = !t_note; p_line = 0; go(200); int back = t_note == &NOTE; p_menu = 1; go(200); away &= !t_note; p_menu = 0; go(200); p_play = 0; go(200); away &= !t_note; p_play = 1; go(200);
    CHECK(line && away && back && t_note == &NOTE, "WT28 the player's own PLAY screen: a line for ours, not over a message of the player's, the menu or another screen"); xrr_warn_done("radio"); go(1500);
    CHECK(!t_note && !xrr_warn_notes(), "WT29 and it goes");
    p_line = 205; go(3000); p_line = 0; room(RRP_SIGN_BASE, 0); CHECK(!t_up, "WT30 what the player's own screen has shown is not told again on the next one");
    /* off, and a thread that hangs */
    p_line = 211; go(200); int up = t_up && xrr_warn_tells(0, 211) && xrr_warn_tells(2, 0); g_ms += 2500; int hangs = !xrr_warn_tells(0, 211) && !xrr_warn_say(&a) && !xrr_warn_tells(2, 0); go(100);
    CHECK(up && hangs && xrr_warn_tells(0, 211), "WT31 no look for more than two seconds: nobody relies on it, so the player's picture comes to the front");
    p_line = 0; quiet();
}

/* ---- our own five ---- */
static char s_id[12]; static int s_n, s_done; static char s_plain[80];
static int t_say(const struct xrr_warn *w) { s_n++; snprintf(s_id, sizeof s_id, "%s", w->id); snprintf(s_plain, sizeof s_plain, "%s", w->plain ? w->plain : ""); return 1; }
static void t_done(const char *id) { (void)id; s_done++; }
static struct ww W; static struct ww_in I;
static void begin(void) { memset(&W, 0, sizeof W); memset(&I, 0, sizeof I); s_n = s_done = 0; s_id[0] = 0; I.free_kb = -1; I.level = -99; I.decks = 1; I.now = 1000; }
static void run(int ms, unsigned on) { for (int t = 0; t < ms; t += 100) { I.now += 100; ww_look(&W, &I, on, t_say, t_done); } }
#define ON(k) (1u << (k))
static void next_case(void) { begin(); I.d[0] = (struct ww_deck){ 1, 1, 0, 1, 256, 0, 29000, 300000, 0 }; I.d[1] = (struct ww_deck){ 1, 0, 0, 0, 0, 1, 0, 0, 0 }; }
static void five(void)
{
    unsigned N = ON(WW_NEXT); int bad = 0;
    next_case(); run(900, N); int early = s_n; run(400, N); CHECK(!early && s_n == 1 && !strcmp(s_id, "next") && W.next_said == 1, "WT32 30 s left on deck 1, deck 2 empty: said after a second of it");
    I.d[0].left_ms = 5000; run(20000, N); CHECK(s_n == 1 && !s_done, "WT33 said once, and it stays"); I.d[1].loading = 1; run(200, N); CHECK(s_done == 1, "WT34 a song comes on deck 2: gone");
    I.d[1].loading = 0; run(3000, N); CHECK(s_n == 1, "WT35 taken off again in the same half minute: not said a second time");
    I.d[0].left_ms = 280000; run(300, N); I.d[0].left_ms = 20000; run(1500, N); CHECK(s_n == 2, "WT36 the next song that ends: said again");
#define SILENT(what, change) do { next_case(); change; run(40000, N); if (s_n) { bad++; printf("     said although %s\n", what); } } while (0)
    SILENT("31 s are left", I.d[0].left_ms = 31000); SILENT("deck 2 has a song", I.d[1].loaded = 1); SILENT("deck 2 loads", I.d[1].loading = 1);
    SILENT("Radio, Automix or AUTO PLAY has the next", I.helped = 1); SILENT("the fader is down", I.d[0].level = 5); SILENT("the deck stands", I.d[0].playing = 0);
    SILENT("it loops", I.d[0].looping = 1); SILENT("the song is over", I.d[0].left_ms = 0); SILENT("it is a sound of 40 s", I.d[0].total_ms = 40000); SILENT("deck 2 cannot be read", I.d[1].known = 0);
    SILENT("deck 1 cannot be read", I.d[0].known = 0); SILENT("no deck was read", I.decks = 0); SILENT("both decks are empty", I.d[0].loaded = I.d[0].playing = 0);
    next_case(); run(5000, 0); bad += s_n != 0; CHECK(!bad, "WT37 14 cases in which it must not be said, 40 s each: silent");

    unsigned F = ON(WW_FADER); begin(); I.d[0] = (struct ww_deck){ .known = 1, .loaded = 1, .playing = 1, .down = 1 }; run(1900, F); int soon = s_n; run(300, F);
    CHECK(!soon && s_n == 1 && !strcmp(s_id, "fader1") && strstr(s_plain, "fader of deck"), "WT60 a deck plays for 2 s, its fader is down and nothing else is heard: said"); I.d[0].level = 200; run(200, F); I.d[0].level = 0; run(9000, F);
    CHECK(s_done == 1 && s_n == 1, "WT61 the fader goes up: gone, and not again for this song"); bad = 0;
#define QUIET(what, change) do { begin(); I.d[0] = (struct ww_deck){ .known = 1, .loaded = 1, .playing = 1, .down = 1 }; change; run(20000, F); if (s_n) { bad++; printf("     said although %s\n", what); } } while (0)
    QUIET("the other deck is heard", I.d[1].playing = 1; I.d[1].level = 200); QUIET("Deck 3 is heard", I.others = 1); QUIET("Automix has the decks", I.helped = 1); QUIET("it stands", I.d[0].playing = 0); QUIET("no deck was read", I.decks = 0);
    CHECK(!bad, "WT62 a song that is prepared in a mix: silent");
    unsigned R = ON(WW_ROOM); begin(); I.rec = 1; I.free_kb = 11 * WAV_KB_MIN; run(60000, R); int none = s_n; I.free_kb = 9 * WAV_KB_MIN + 500; run(60000, R);
    int first = s_n == 1 && strstr(s_plain, "About 9 minutes of recording time left."); I.free_kb = WAV_KB_MIN + 9; run(60000, R); int second = s_n == 2 && strstr(s_plain, "About 1 minute of recording"); I.free_kb = 0; run(60000, R);
    CHECK(!none && first && second && s_n == 2, "WT38 recording room: silent with 11 minutes, once under 10, once under 2, and no more");
    begin(); I.rec = 0; I.free_kb = 0; run(9000, R); none = s_n; I.rec = 1; I.free_kb = -1; run(9000, R); none += s_n; I.free_kb = 2 << 20; run(60000, R); CHECK(!none && !s_n, "WT39 not while nothing is recorded, not when the room is not known, not with 2 GB");
    begin(); I.rec = 1; I.free_kb = 5 * WAV_KB_MIN; run(500, R); I.rec = 0; run(500, R); I.rec = 1; run(500, R); CHECK(s_n == 2 && s_done == 1, "WT40 each recording has its own");

    unsigned M = ON(WW_RED); begin(); I.level = 20; run(600000, M); none = s_n; for (int i = 0; i < 600; i++) { I.level = i % 4 == 0 ? 21 : 12; run(100, M); } none += s_n;
    I.level = 0; run(5000, M); I.level = 21; run(1000, M); none += s_n; run(1000, M); first = s_n == 1; run(3000, M); I.level = 10; run(3000, M); CHECK(!none && first && s_done == 1, "WT41 the master: silent just below full scale and with a peak on every fourth look, said when it stays there, gone 3 s after");
    I.level = 21; run(200000, M); int more = s_n; run(150000, M); CHECK(more == 1 && s_n == 2, "WT42 not again for five minutes, however long it goes on"); begin(); I.level = -99; run(60000, M); CHECK(!s_n, "WT43 cannot be read: silent");

    unsigned S = ON(WW_STICK); begin(); I.d[1].text = 123; run(9900, S); none = s_n; run(400, S); CHECK(!none && s_n == 1 && !strcmp(s_id, "stick2"), "WT44 NOW LOADING for 10 s: said for that deck"); run(60000, S); I.d[1].text = 0; run(100, S);
    CHECK(s_n == 1 && s_done == 1, "WT45 once, gone with it"); for (int i = 0; i < 100; i++) { I.d[i & 1].text = 123; run(4000, S); I.d[i & 1].text = i % 3 ? 0 : 104; run(300, S); } CHECK(s_n == 1, "WT46 a hundred songs that load in 4 s: silent");

    unsigned B = ON(WW_BUSY); begin(); I.view = 1; I.step = 50; for (int i = 0; i < 600; i++) { I.frames += 1 + i % 2; run(100, B); } none = s_n; for (int i = 0; i < 200; i++) { I.frames += i % 2; run(100, B); }
    CHECK(!none && s_n == 1, "WT47 a view with three of four pictures: silent; with one of four for 8 s: said"); for (int i = 0; i < 5000; i++) { I.frames += i % 2; run(100, B); } none = s_n; for (int i = 0; i < 1200; i++) { I.frames += i % 2; run(100, B); } CHECK(none == 1 && s_n == 2, "WT48 not again for ten minutes");
    begin(); I.step = 50; for (int i = 0; i < 600; i++) { I.view = i % 60 < 50; I.frames += i % 60 < 50 ? 0 : 1; run(100, B); } CHECK(!s_n, "WT49 a view that comes and goes, 5 s at a time, is not measured");
    begin(); I.view = 1; I.step = 100; for (int i = 0; i < 300; i++) { I.frames += i % 10 < 7; run(100, B); } CHECK(!s_n, "WT50 half speed on purpose (stems) is not slow");
}
/* the same through the module: its settings, the reading of the decks, Automix's word for it */
static void whole(void)
{
    quiet(); room(RRP_SIGN_BASE, 1);
    D[0].state = 18; D[0].t = (struct rrp_transport){ 275000, 300000, 1 }; D[0].mix.level = 256; D[1].state = 1;
    go(5000); CHECK(!t_up, "WT51 all five are off as they come: silent"); cfg("warn_next"); go(3000);
    CHECK(says("30 SECONDS LEFT") && now_said()->deck == 1 && strstr(now_said()->plain, "Deck 2 is empty. Load a song."), "WT52 warn_next = on: said on CDJ View");
    xrr_warn_next(3000); go(800); int hushed = !t_up; go(4000); CHECK(hushed && !t_up, "WT53 xrr_warn_next: somebody has the next song, and it is not said again for this one");
    D[0].t.elapsed_ms = 1000; go(1000); t_auto = 1; D[0].t.elapsed_ms = 275000; go(5000); CHECK(!t_up, "WT54 AUTO PLAY MODE of the player is on: silent"); t_auto = 0;
    for (int i = 0; i < 3; i++) { D[0].t.elapsed_ms = 1000; go(1000); t_mix = i == 0; t_practice = i == 1; if (i == 2) cfg("radio"); D[0].t.elapsed_ms = 275000; go(5000); CHECK(!t_up, i == 0 ? "WT54b Automix is on: silent" : i == 1 ? "WT54c practice: silent" : "WT54d Radio is on: silent"); }
    t_mix = 1; t_hand = 1; D[0].t.elapsed_ms = 1000; go(1000); D[0].t.elapsed_ms = 275000; go(5000); CHECK(t_up, "WT54e Radio, and the songs are started MANUAL: said, nobody else starts the next one"); t_hand = 0; D[0].t.elapsed_ms = 1000; go(12000);
    t_mix = t_practice = 0; t_ncfg--;
    D[0].t.elapsed_ms = 1000; go(1000); D[0].t.elapsed_ms = 275000; go(3000); t_ncfg = 0; go(1000); CHECK(!t_up, "WT55 switched off while it stands: gone"); D[0].state = 1; quiet();
}

static _Atomic int r_stop;
static void *r_say(void *a) { char id[8]; snprintf(id, sizeof id, "r%d", (int)(intptr_t)a); for (int i = 0; !r_stop; i++) { xrr_warn_say(&(struct xrr_warn){ id, i % 3, i % 3, i & 1 ? "ONE" : "TWO", "x %d", i % 5 ? 0 : 1500 }); if (i % 7 == 0) xrr_warn_done(id); xrr_warn_next(i % 100); usleep(300); } return NULL; }
static void *r_ask(void *a) { (void)a; int n = 0; while (!r_stop) { n += xrr_warn_tells(0, 201) + xrr_warn_tells(1, 324) + xrr_warn_notes(); usleep(100); } return NULL; }
static void *r_menu(void *a) { (void)a; while (!r_stop) { note_draw(); usleep(5000); } return NULL; }
static void *r_player(void *a) { (void)a; unsigned x = 7; while (!r_stop) { x = x * 1103515245u + 12345u; p_line = x >> 28 ? 0 : 201; p_deck[x >> 20 & 1] = 101 + (int)(x >> 16 & 31); p_room = (int)(x >> 24 & 3) % 3; usleep(20000); } return NULL; }

/* The start animation, src/mods/splash. test14 on the real player: both decks say NOT LOADED at power-on, and that line ended it after 114 ms */
static void film(void)
{
    quiet(); room(RRP_SIGN_NOWHERE, 1); p_deck[0] = p_deck[1] = 125; go(300);
    p_room = RRP_SIGN_BASE; p_film = g_ms; int n = n_sign; go(4000); const int in = n_sign - n; p_film = 0; n = n_sign; go(5000);
    CHECK(!in && n_sign == n && !t_up, "WT59 two empty decks at power-on: nothing over the start animation, and nothing after it, as CDJ View says it at the deck");
    p_film = g_ms; p_box = 317; go(3000); int up = t_up; p_film = 0; go(100); int then = says("on the stick now") || says("SETTINGS") || t_up; go(1000); then &= t_up; p_box = 0; go(3000);
    CHECK(!up && then && !t_up, "WT60 only good to know: it waits, and is there long enough after it");
    quiet(); room(RRP_SIGN_NOWHERE, 1); p_deck[0] = 104; go(200); const int unread = xrr_warn_unread(); go(1500);
    CHECK(unread && !xrr_warn_unread(), "WT61 an error on the player's own screen: unread at first, read after 1.2 s");
    p_room = RRP_SIGN_BASE; p_film = g_ms; go(4000); up = t_up; p_film = 0; go(200);
    CHECK(!up && says("104"), "WT62 one that stood before the start animation does not end it, and is there after it");
    quiet(); p_film = g_ms; go(1000); p_deck[1] = 104; go(100);
    CHECK(says("104") && !t_sign.yields && t_sign.name && strstr(t_sign.name, "104"), "WT63 one that comes while it runs is there with the next look, ends it, and has its name for the log");
    p_film = 0; quiet(); p_box = 317; go(100); CHECK(t_up && t_sign.yields, "WT64 what is only good to know would not end it");
    quiet(); room(RRP_SIGN_NOWHERE, 0); p_film = g_ms; go(500); n = n_warned; p_deck[0] = 104; go(100); const int w = n_warned - n; go(1000);
    CHECK(w == 1 && n_warned - n == 1 && !p_film, "WT65 over the player's own screen: it ends once, and the player's own picture says it");
    p_film = 0; quiet(); room(RRP_SIGN_BASE, 1);
}

int main(void)
{
    CHECK(!awake() && !xrr_warn_tells(0, 201) && !xrr_warn_say(&(struct xrr_warn){ "x", 0, 0, "X", NULL, 0 }), "WT0 before it runs: every message is the player's own");
    wq_init(&g_q); g_ready = 1; g_on = 1; look();
    table(); each(); over_the_list(); several(); any_order(); others(); five(); whole(); film();
    /* the real thread, on and off, with everybody at it */
    g_ready = 0; g_on = 0; g_real = 1; p_box = 0; cfg("warnings"); cfg("warn_next"); cfg("warn_stick"); cfg("warn_busy");
    CHECK(warn_init() == 0, "WT56 it starts");
    pthread_t th[6]; for (int i = 0; i < 3; i++) pthread_create(&th[i], NULL, r_say, (void *)(intptr_t)i);
    pthread_create(&th[3], NULL, r_ask, NULL); pthread_create(&th[4], NULL, r_menu, NULL); pthread_create(&th[5], NULL, r_player, NULL);
    for (int i = 0; i < 12; i++) { usleep(400000); warn_live(i % 4 == 2 ? 0 : 1); }
    r_stop = 1; for (int i = 0; i < 6; i++) pthread_join(th[i], NULL);
    p_line = p_deck[0] = p_deck[1] = 0; warn_live(0); usleep(400000);
    CHECK(!__atomic_load_n(&t_up, __ATOMIC_RELAXED) && !xrr_warn_tells(0, 201) && log_has("WARN off"), "WT57 5 s with everybody at it, on and off; off: the strip is gone and every message is the player's own");
    p_line = -1; CHECK(warn_init() == -1 && log_has("WARN_REFUSED"), "WT58 the player's messages cannot be read: refused, and nothing is claimed");
    RESULT();
}
