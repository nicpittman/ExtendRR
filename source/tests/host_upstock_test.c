/* host_upstock_test.c -- ExtendRR: host test of SHIFT + TAG TRACK in the player's own browser (upnext_stock.c), on
 * made-up copies of the two places where the player keeps its list (abi/rr108.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The last part scrolls the list on one thread, first the numbers and then the screen as the player does, while the key
 * is pressed on another: every song that is queued has to be the one that was under the cursor. UP_PICS=<folder>
 * writes the pictures of the boxes.
 */
#include <stdarg.h>
#include <sys/wait.h>
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#include "../src/mods/browse/upnext.c"
#include "../src/mods/browse/upnext_stock.c"
#include "mixlist_tracks.h"
#define PICS "UP_PICS"
static const char *t_look = "";
#define xrr_cfg xrr_cfg_none
#define g_px t_px
#include "browser_fake.h"
#include "../src/mods/browse/taglist.h"
#include "../src/platform/input.h"
#undef xrr_cfg
#undef g_px
static int t_ours;                               /* tag_list = ours */
int xrr_cfg(const char *k, char *o, size_t n) { if (!strcmp(k, "tag_list")) { snprintf(o, n, "%s", t_ours ? "ours" : "stock"); return 1; } if (strcmp(k, "menu_style") || !*t_look) return 0; snprintf(o, n, "%s", t_look); return 1; }
unsigned xrr_history_gen(void) { return 0; }
int xrr_history(struct xrr_played *o, int cap) { (void)o; (void)cap; return 0; }
static int t_running = 1; int xrr_browse_running(void) { return t_running; }

/* ------------------------------- the player's memory ----------------------- */
#define AT 0x31000000u
static uint8_t t_ui[0x2800], t_db[0x14cc * 5 + 62300 + 64]; static uint32_t t_ptr = AT; static int t_code = 1;
static pthread_mutex_t t_mem = PTHREAD_MUTEX_INITIALIZER;
int rrp_peek(uint32_t a, void *o, size_t n)
{
    static const uint32_t C[][3] = { DBS_CODE };
    int rc = 0;
    if (a < 0x1000 || n > 4096) return -1;           /* as platform/peek.c */
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (a == C[i][0] && n == 8) { memcpy(o, &C[i][1], 8); if (!t_code && i == 3) ((uint32_t *)o)[0] ^= 1; return 0; }
    pthread_mutex_lock(&t_mem);
    if (a == DBS_STATE && n == 4) memcpy(o, &t_ptr, 4);
    else if (a >= UI_BROWSE && a + n <= UI_BROWSE + sizeof t_ui) memcpy(o, t_ui + (a - UI_BROWSE), n);
    else if (a >= AT && a + n <= AT + sizeof t_db) memcpy(o, t_db + (a - AT), n);
    else rc = -1;
    pthread_mutex_unlock(&t_mem);
    return rc;
}
static void w32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void w16(uint8_t *p, unsigned v) { uint16_t x = (uint16_t)v; memcpy(p, &x, 2); }
static unsigned utf16(const char *s, uint8_t *o)                 /* what the player makes of a title: at most 255 */
{
    unsigned n = 0;
    while (*s && n < 255) {
        unsigned c = (unsigned char)*s++; int k = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        if (k) c &= 0x3f >> k; while (k--) c = c << 6 | (*s++ & 63);
        if (c > 0xffff) { w16(o + 2 * n++, 0xd800 + ((c - 0x10000) >> 10)); c = 0xdc00 + ((c - 0x10000) & 0x3ff); if (n == 255) break; }
        w16(o + 2 * n++, c);
    }
    w16(o + 2 * n, 0);
    return n;
}
static const struct lib *L; static int t_top, t_level = 2;       /* the list: all of L's songs; the first row on the screen */
static const char *title(int i) { return L->pool + L->t[i].title; }
static int rows(void) { int n = (int)L->n - t_top; return n < 8 ? n : 8; }
static void server(void)                                         /* it sends the rows from t_top on */
{
    uint8_t *r = t_db + DBS_ROWS(t_level); uint8_t s[600];
    pthread_mutex_lock(&t_mem); w32(t_db, 2); w32(t_db + 4, (uint32_t)t_level); w32(r, 0); for (int i = 0; i < 8; i++) w32(r + 4 + i * 532, 0); pthread_mutex_unlock(&t_mem);
    for (int i = 0; i < rows(); i++) { memset(s, 0, sizeof s); w32(s, L->t[t_top + i].id); w16(s + 4, 4); utf16(title(t_top + i), s + 20); pthread_mutex_lock(&t_mem); memcpy(r + 4 + i * 532, s, 532); pthread_mutex_unlock(&t_mem); }
    pthread_mutex_lock(&t_mem); w32(r, (uint32_t)rows()); pthread_mutex_unlock(&t_mem);
}
static void screen(int top)                                      /* and this is on the screen then */
{
    static uint8_t l[8 * 548]; memset(l, 0, sizeof l);
    for (int i = 0; i < 8 && top + i < (int)L->n; i++) { uint8_t *p = l + i * 548; p[3] = 8; w16(p + 8, 4); w16(p + 32, utf16(title(top + i), p + 34)); }
    pthread_mutex_lock(&t_mem); memcpy(t_ui + 0x1f0 + 548, l, sizeof l); pthread_mutex_unlock(&t_mem);
}
static void cursor(int c) { pthread_mutex_lock(&t_mem); w32(t_ui + 0x68, (uint32_t)c); pthread_mutex_unlock(&t_mem); }
static void list(const struct lib *l, int top, int cur) { L = l; t_top = top; w32(t_ui, 2); w32(t_ui + 4, l->kind == 2 ? 3 : 2); w32(t_ui + 0x10, 0); w32(t_ui + 0x14, 0); server(); screen(top); cursor(cur); }

/* ---------------------------------- the box -------------------------------- */
static const rrp_view *t_v; static int t_other, t_shown;
int xrr_box(const rrp_view *v, int changed) { if (v && v != t_v) t_shown++; if (v && changed) v->render(); t_v = v; return v != NULL; }
int xrr_box_up(void) { return t_other || t_v != NULL; }
static void run(long ms) { for (long e = T + ms; T < e; ) { T += 15; xrr_upnext_stock_tick(); } }
static const char *order(void) { static char o[1200]; int at = 0; o[0] = 0; for (int i = 0; i < g_n; i++) at += snprintf(o + at, sizeof o - (size_t)at, "%s%c%u", i ? " " : "", g_q[i].kind == 2 ? 'a' : 'b', (unsigned)g_q[i].id); return o; }
static void clear(void) { while (g_n) xrr_upnext_take(g_q[0].nr); run(3000); }
static void picture(const char *name)
{
    const char *to = getenv(PICS); char n[600];
    for (int k = 0; k < 2; k++) {
        rrp_view v = *t_v; int pro = brl_pro; brl_pro = k; v.w = g_v[g_at_v].w = ((k ? brw_toast_w_professional : brw_toast_w_original)(g_text) + 7) & ~7; render(); brl_pro = pro;
        if (v.w > BRW_TOAST_W || v.w % 8) { fails++; printf("FAIL %s: %d wide\n", g_text, v.w); }
        if (!to) continue;
        snprintf(n, sizeof n, "%s/box-%s-%s-%d.raw", to, name, k ? "professional" : "original", v.w); FILE *o = fopen(n, "wb"); if (o) { fwrite(g_px, 2, (size_t)v.w * BRW_TOAST_H, o); fclose(o); }
    }
}
#define SAYS(t) (t_v && !strcmp(g_text, t))

/* Deck C shares the picker with UP NEXT. Cancelling its request may not turn it into UP NEXT or let a later request overwrite it. */
static int t_deck_calls, t_deck_kind; static uint32_t t_deck_id;
static void deck_answer(int kind, uint32_t id) { t_deck_calls++; t_deck_kind = kind; t_deck_id = id; }

/* ------------------------------- all at once ------------------------------- */
static volatile int t_stop; static volatile int t_pressed, t_song; 
static void *t_player(void *u)                                   /* scrolls: the server, a moment, the screen; a press at any time in between */
{
    unsigned r = 7; int top = 0, c = 0; (void)u;
    for (int n = 0; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) {
        r = r * 1103515245u + 12345; int to = (int)((r >> 16) % (L->n - 8));
        if (n % 3) { to = top + (r >> 20 & 1 ? 1 : -1); if (to < 0) to = 1; if (to > (int)L->n - 9) to = top - 1; }
        for (int k = 0; k < 4; k++) {
            if (k == 1) { t_top = to; server(); }
            if (k == 2) { screen(to); top = to; }
            if (k == 3) cursor(c = (int)(r >> 24 & 7));
            usleep(r >> 18 & 511);
            if ((r >> (8 + k) & 3) == 0 && !__atomic_load_n(&t_pressed, __ATOMIC_ACQUIRE)) { __atomic_store_n(&t_song, top + c, __ATOMIC_RELEASE); if (xrr_upnext_stock_key() == 1) __atomic_store_n(&t_pressed, 1, __ATOMIC_RELEASE); }
            usleep(r >> 14 & 1023);
        }
        if (n % 8 == 0) usleep(4000);
    }
    return NULL;
}

int main(void)
{
    struct lib *a = lib_make(2, NTRACKS, 0, 0), *b = lib_make(3, NTRACKS, 7, 0);
    lib_swap(0, a); lib_swap(1, b);

    /* other code in the player than we know: asked once, so in a process of its own */
    list(a, 0, 3); fflush(stdout); pid_t kid = fork(); if (!kid) { t_code = 0; int k = xrr_upnext_stock_key(); run(600); _exit(k || g_n || t_v); }
    int st = 1; waitpid(kid, &st, 0); CHECK(!st, "P0 other code in the player: the key stays the player's, nothing else happens");

    list(a, 0, 3); CHECK(xrr_upnext_stock_key() == 1 && !g_n, "P1 a list of songs: the press is ours"); run(30); CHECK(!g_n && !t_v, "P1 two looks first"); run(110); CHECK(!strcmp(order(), "a103") && SAYS("ADDED TO UP NEXT") && g_kind == M_DONE, "P1 the song under the cursor: %s, '%s'", order(), g_text); picture("added");
    CHECK(t_v->x + t_v->w == 800 && !t_v->y && t_v->h == BRW_TOAST_H, "P1 at the top right"); run(1700); CHECK(t_v != NULL, "P1 it stays two seconds"); run(500); CHECK(!t_v, "P1 then it goes");
    CHECK(xrr_upnext_stock_key() == 1, "P2 once more"); run(150); CHECK(!g_n && SAYS("REMOVED FROM UP NEXT") && g_kind == M_HINT, "P2 '%s'", g_text); picture("removed");
    list(b, 9, 7); xrr_upnext_stock_key(); run(150); CHECK(!strcmp(order(), "b116") && t_shown == 3, "P3 the other stick, further down; a box after a box: %s", order()); clear();

    /* what is not a list of songs */
    list(a, 0, 3); t_ui[0x1f0 + 4 * 548 + 3] = 0; CHECK(!xrr_upnext_stock_key(), "P4 a folder, an artist: the player's"); list(a, 0, 3); w32(t_ui, 3); CHECK(!xrr_upnext_stock_key(), "P4 its tag list"); w32(t_ui, 1); CHECK(!xrr_upnext_stock_key(), "P4 the waveforms");
    list(a, 0, 3); w32(t_ui + 0x14, 1); CHECK(!xrr_upnext_stock_key(), "P4 its MENU is open"); list(a, 0, 3); w32(t_ui + 0x10, 1); CHECK(!xrr_upnext_stock_key(), "P4 the other half of the screen"); list(a, 0, 3); w32(t_ui + 4, 1); CHECK(!xrr_upnext_stock_key(), "P4 rekordbox");
    list(a, 0, 3); w16(t_ui + 0x1f0 + 8, 43); CHECK(!xrr_upnext_stock_key(), "P4 a list it does not tag from"); w16(t_ui + 0x1f0 + 8, 0); t_ui[0x1f0 + 3] = 8; CHECK(!xrr_upnext_stock_key(), "P4 the memory cues of a song"); t_ui[0x1f0 + 3] = 0; cursor(9); CHECK(!xrr_upnext_stock_key(), "P4 no such row");
    list(a, 0, 3); t_running = 0; CHECK(!xrr_upnext_stock_key(), "P4 Browse off, All mods off"); t_running = 1; run(1000); CHECK(!g_n && !t_v, "P4 and nothing came of any of them");

    /* the server is ahead */
    list(a, 4, 2); t_top = 5; server(); xrr_upnext_stock_key(); run(200); CHECK(!g_n && !t_v, "P5 the list scrolls, the screen is one row behind: nothing yet"); screen(5); cursor(1); run(150); CHECK(!g_n, "P5 the screen follows, and it is another view than at the press"); run(400); CHECK(!g_n && SAYS("TRY AGAIN") && g_kind == M_WAIT, "P5 that song was not certain: '%s'", g_text); picture("again"); run(3000);
    list(a, 4, 2); t_top = 5; server(); xrr_upnext_stock_key(); run(150); t_top = 4; server(); run(150); CHECK(!strcmp(order(), "a106"), "P5 it comes back to that view: the song of the press"); clear();
    list(a, 4, 2); xrr_upnext_stock_key(); cursor(5); run(150); CHECK(!strcmp(order(), "a106"), "P5 the cursor moves on right after the press: still that song"); clear();
    list(a, 4, 2); t_ui[0x1f0 + 8 * 548 + 34] ^= 1; xrr_upnext_stock_key(); run(150); CHECK(!g_n, "P5 the press came while the rows were written"); t_ui[0x1f0 + 8 * 548 + 34] ^= 1; run(150); CHECK(!strcmp(order(), "a106"), "P5 they are complete, the same song is under the cursor: that one"); clear();
    list(a, 4, 2); w32(t_db + DBS_ROWS(2), 0); xrr_upnext_stock_key(); run(150); CHECK(!g_n, "P5 the server is just writing"); w32(t_db + DBS_ROWS(2), 8); run(150); CHECK(!strcmp(order(), "a106"), "P5 then it is done"); clear();
    list(a, 4, 2); xrr_upnext_stock_key(); run(30); w32(t_db + DBS_ROWS(2) + 4 + 2 * 532, 111); run(30); CHECK(!g_n, "P5 the same texts with another number: starts again"); run(150); CHECK(!g_n && SAYS("NOT IN THE LIBRARY"), "P5 that number has another title in the library: '%s'", g_text); picture("library"); run(3000);
    list(a, 4, 2); xrr_upnext_stock_key(); xrr_upnext_stock_key(); CHECK(xrr_upnext_stock_key() == 1, "P5 pressed again at once: also ours"); run(150); CHECK(!strcmp(order(), "a106"), "P5 but counted once"); clear();

    /* OFF owns only Deck C's outstanding request, never UP NEXT and never a different press that follows it */
    list(a, 4, 2); CHECK(xrr_upnext_stock_pick(deck_answer) == 1, "P11a Deck C asks the stock picker"); xrr_deckc_stock_cancel(); run(600);
    CHECK(!t_deck_calls && !g_n && !t_v, "P11a a cancelled deck request neither answers nor becomes UP NEXT");
    list(a, 4, 2); CHECK(xrr_upnext_stock_pick(deck_answer) == 1, "P11b a later deck request can be made"); xrr_deckc_stock_cancel();
    CHECK(xrr_upnext_stock_pick(deck_answer) == 1 && xrr_upnext_stock_key() == 1, "P11b repeated presses stay captured while the cancelled one finishes");
    run(150); CHECK(!t_deck_calls && !g_n && !t_v, "P11b the cancelled request does not answer or leak UP NEXT");
    list(a, 4, 2); CHECK(xrr_upnext_stock_pick(deck_answer) == 1, "P11b the next request is accepted once the cancelled look has finished"); run(150);
    CHECK(t_deck_calls == 1 && t_deck_kind == 2 && t_deck_id == 106 && !g_n && !t_v, "P11b only the new request answers"); run(3000);
    list(a, 4, 2); xrr_upnext_stock_key(); xrr_deckc_stock_cancel(); run(150); CHECK(!strcmp(order(), "a106") && t_deck_calls == 1, "P11c OFF does not cancel UP NEXT"); clear();
    list(a, 4, 2); xrr_upnext_stock_key(); xrr_deckc_stock_cancel(); CHECK(xrr_upnext_stock_pick(deck_answer) == 1, "P11d UP NEXT remains busy while Deck C is refused its request"); run(150);
    CHECK(!strcmp(order(), "a106") && t_deck_calls == 1, "P11d an unanswered Deck C press cannot replace UP NEXT"); clear();
    list(a, 4, 2); CHECK(xrr_upnext_stock_pick(deck_answer) == 1, "P11e a deck answer is ready for the menu thread");
    xrr_deckc_stock_cancel(); __atomic_store_n(&g_to, deck_answer, __ATOMIC_RELEASE);   /* OFF and the menu thread crossed at the answer */
    CHECK(__atomic_load_n(&g_to, __ATOMIC_ACQUIRE) == deck_answer, "P11e a delivery already claimed by the menu thread may still complete");
    __atomic_store_n(&g_cancelled, 1, __ATOMIC_RELEASE); run(150);
    CHECK(!t_v && !g_n, "P11e a cancelled delivery never falls back to UP NEXT"); clear();

    /* titles */
    struct lib *odd_ = lib_make(2, NTRACKS, 0, 1); lib_swap(0, odd_); char want[64]; static const int OK[9] = { 1, 0, 0, 1, 1, 0, 1, 1, 0 };
    for (int i = 0; i < 9; i++) { if (!OK[i]) continue; list(odd_, i > 4 ? 4 : 0, i > 4 ? i - 4 : i); t_running = 1; xrr_upnext_stock_key(); run(150); snprintf(want, sizeof want, "a%d", 100 + i); CHECK(!strcmp(order(), want), "P6 title %d, other letters, empty or odd: %s", i, order()); clear(); }
    list(odd_, 0, 2); xrr_upnext_stock_key(); run(150); CHECK(!g_n && t_v, "P6 a title longer than the player keeps: '%s'", g_text); clear();
    lib_swap(0, a = lib_make(2, NTRACKS, 0, 0)); list(a, 0, 2); b = lib_make(2, NTRACKS, 5, 0); lib_swap(0, b); xrr_upnext_stock_key(); run(150); CHECK(!g_n && SAYS("NOT IN THE LIBRARY"), "P6 the library is another stick's by now: nothing"); lib_swap(0, NULL); L = NULL; run(3000);

    /* a short list, a full queue, no box, other code */
    lib_swap(0, a = lib_make(2, 3, 0, 0)); list(a, 0, 2); xrr_upnext_stock_key(); run(150); CHECK(!strcmp(order(), "a102"), "P7 a list of three"); list(a, 0, 3); CHECK(!xrr_upnext_stock_key(), "P7 the empty row below them: the player's"); clear();
    lib_swap(0, a = lib_make(2, 200, 0, 0)); for (uint32_t i = 0; i < 99; i++) brw_up_tag(2, 100 + i); list(a, 150, 1); xrr_upnext_stock_key(); run(150); CHECK(g_n == 99 && SAYS("UP NEXT IS FULL"), "P7 '%s'", g_text); picture("full"); clear();
    t_other = 1; xrr_upnext_stock_key(); run(150); CHECK(!strcmp(order(), "a251") && !t_v, "P7 another mod's box is up: queued, that box stays"); t_other = 0; clear();
    t_look = "original"; xrr_upnext_stock_key(); run(150); CHECK(!g_pro && t_v, "P7 the Original look"); t_look = "professional"; clear(); xrr_upnext_stock_key(); run(150); CHECK(g_pro, "P7 the Professional look"); clear();
    t_ptr = 0; xrr_upnext_stock_key(); run(600); CHECK(!g_n && SAYS("TRY AGAIN"), "P8 the server has not begun: nothing"); t_ptr = AT + 2; clear(); xrr_upnext_stock_key(); run(600); CHECK(!g_n, "P8 no address: nothing"); t_ptr = 0x10; clear(); xrr_upnext_stock_key(); run(600); CHECK(!g_n, "P8 not readable: nothing"); t_ptr = AT; clear(); w32(t_db + 4, 9); xrr_upnext_stock_key(); run(600); CHECK(!g_n, "P8 no such level: nothing"); clear();

    /* eight equal titles: the texts cannot tell where the list is, only time can */
    lib_swap(0, a = lib_make(2, 40, 0, 0)); for (uint32_t i = 0; i < 40; i++) a->t[i].title = a->t[0].title;
    list(a, 4, 2); t_top = 9; server(); xrr_upnext_stock_key(); run(60); t_top = 4; server(); run(60); CHECK(!g_n, "P9 the server was ahead for a moment: not that number"); run(100); CHECK(!strcmp(order(), "a106"), "P9 but the one that is there to stay: %s", order()); clear();

    /* tag_list = ours: a tap is for the tag list, held it is UP NEXT */
    lib_swap(0, a = lib_make(2, NTRACKS, 0, 0)); list(a, 0, 3); t_ours = 1; brw_tag_watch(RRP_KEY_TAGTRACK, RRP_OP_DOWN); xrr_upnext_stock_key(); run(60); brw_tag_watch(RRP_KEY_TAGTRACK, RRP_OP_UP); run(300); brw_tag_news();
    CHECK(!g_n && brw_tag_count() == 1 && brw_tag_at(0)->id == 103 && SAYS("+ TAGGED"), "P9b a tap: '%s'", g_text); picture("tagged");
    brw_tag_watch(RRP_KEY_TAGTRACK, RRP_OP_DOWN); xrr_upnext_stock_key(); run(300); brw_tag_news(); CHECK(!g_n && brw_tag_count() == 1, "P9c it is still held: not clear yet"); cursor(5); run(300); brw_tag_watch(RRP_KEY_TAGTRACK, RRP_OP_UP); CHECK(!strcmp(order(), "a103") && brw_tag_count() == 1 && SAYS("ADDED TO UP NEXT"), "P9d held: UP NEXT, the song of the press"); clear(); cursor(3);
    brw_tag_watch(RRP_KEY_TAGTRACK, RRP_OP_DOWN); xrr_upnext_stock_key(); brw_tag_watch(RRP_KEY_TAGTRACK, RRP_OP_UP); run(300); brw_tag_news(); CHECK(!g_n && !brw_tag_count() && SAYS("REMOVED FROM TAG LIST"), "P9e a tap once more: '%s'", g_text); picture("untagged"); t_ours = 0;

    /* all the time */
    lib_swap(0, a = lib_make(2, NTRACKS, 0, 0)); list(a, 0, 0); pthread_t th; pthread_create(&th, NULL, t_player, NULL); int right = 0, wrong = 0, again = 0;
    for (int i = 0; i < 30000 && right < 400; i++) {
        T += 15; xrr_upnext_stock_tick(); usleep(150);
        if (!__atomic_load_n(&t_pressed, __ATOMIC_ACQUIRE) || __atomic_load_n(&g_busy, __ATOMIC_ACQUIRE)) continue;
        if (g_n == 1 && g_q[0].id == 100 + (uint32_t)t_song) right++; else if (g_n) wrong++; else again++;
        while (g_n) xrr_upnext_take(g_q[0].nr);
        __atomic_store_n(&t_pressed, 0, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(th, NULL);
    CHECK(right > 50 && !wrong, "P10 pressed while it scrolls: %d right, %d not certain, %d wrong", right, again, wrong);

    clear();
    lib_swap(0, NULL); lib_swap(1, NULL);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
