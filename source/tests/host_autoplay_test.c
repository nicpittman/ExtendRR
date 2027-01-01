/* host_autoplay_test.c -- ExtendRR: host test of src/mods/autoplay/autoplay.c, the player's AUTO PLAY
 * MODE for songs of our own list, against a small stand-in player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in keeps what the module reads: the load records (state, id, track number), the time on the
 * deck, the setting's table, the words the module checks. A song's end is what ui::Player does: once per
 * end it asks reqLoadNext (rr108.h "autoplay"). See tests/host.h.
 */
#include "host.h"
#include "../src/abi/rr108.h"
#include "../src/mods/decks/decks.h"
static void *t_mm = &t_mm;
static int t_next(void *db, int deck);
static void t_set(int on);
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg) { (void)mm; return fn(arg); }
#undef A_DB_NEXT
#undef A_UI_SET_AUTOPLAY
#undef A_MM_INSTANCE
#undef A_MM_CALLONMSG
#define A_DB_NEXT ((uintptr_t)t_next)
#define A_UI_SET_AUTOPLAY ((uintptr_t)t_set)
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_MM_CALLONMSG ((uintptr_t)t_onmsg)
#include "ask_here.h"
#include "../src/mods/autoplay/autoplay.c"
#include "../src/mods/autoplay/acue.c"

/* ------------------------------ the stand-in ------------------------------ */
static pthread_mutex_t p_mx = PTHREAD_MUTEX_INITIALIZER;
static struct { unsigned state, load, id, track; int kind, el, playing, byid; } p[2];
static int p_refuse, p_asked[2], p_stock, p_hooks, p_setcalls; static unsigned p_last[2]; static int p_lastk[2], p_wait[2];
static struct { unsigned at, w; } mem[512]; static int nmem; static unsigned p_unreadable;
static void poke(unsigned at, unsigned w) { for (int i = 0; i < nmem; i++) if (mem[i].at == at) { mem[i].w = w; return; } mem[nmem].at = at; mem[nmem++].w = w; }
int rrp_peek(uint32_t a, void *out, size_t n)
{
    if (n != 4 || a == p_unreadable) return -1;
    for (int i = 0; i < nmem; i++) if (mem[i].at == a) { memcpy(out, &mem[i].w, 4); return 0; }
    return -1;
}
int rrp_deck_rec_raw(int d, uint8_t *r)
{
    pthread_mutex_lock(&p_mx);
    unsigned mid = (unsigned)p[d].kind << 8 | 1u << 16;
    memset(r, 0, RRP_REC_BYTES); memcpy(r, &p[d].state, 4); memcpy(r + 4, &p[d].load, 4); memcpy(r + 8, &mid, 4); memcpy(r + 12, &p[d].id, 4); memcpy(r + 16, &p[d].track, 4);
    uint32_t list[2] = { p[d].byid ? 50 : 5, p[d].byid ? 0 : 229 }; memcpy(r + 20, list, 8);
    pthread_mutex_unlock(&p_mx);
    return 0;
}
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)seen; pthread_mutex_lock(&p_mx); o->elapsed_ms = p[d].el; o->playing = p[d].playing; pthread_mutex_unlock(&p_mx); return 0; }
int rrp_load_id(int d, int kind, uint32_t id, const char *t)
{
    (void)t; int rc = 1;
    pthread_mutex_lock(&p_mx);
    if (p[d].state == 7) rc = -4;
    else { p_asked[d]++; p_last[d] = (unsigned)id; p_lastk[d] = kind; }
    pthread_mutex_unlock(&p_mx);
    return rc;
}
/* a load that the player has not answered yet: until it is there, or a second (decks.c g_watch) */
int rrp_load_asked(int d, int *kind, uint32_t *id) { if (!p_wait[d]) return 0; *kind = p_lastk[d]; *id = p_last[d]; return 1; }
static int t_x; static uint32_t t_xid; int xd_get(int x, struct xd_info *o) { memset(o, 0, sizeof *o); o->state = (uint8_t)t_x; o->kind = 2; o->id = t_xid; return x ? -1 : 0; }      /* deck 3 */
static int t_brings; int xrr_automix_brings(void) { return t_brings; }
static int t_lock; int xrr_load_locked(void) { return t_lock; }
static int p_mods = 1;
int xrr_cfg_on(const char *key, int def) { (void)def; return !strcmp(key, "mods") ? __atomic_load_n(&p_mods, __ATOMIC_RELAXED) : def; }
int xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn) { p_hooks++; return site == AP_NEXT_SITE && callee == A_DB_NEXT && fn == (void *)next_song ? 0 : -1; }
static int t_next(void *db, int deck) { (void)db; __atomic_add_fetch(&p_stock, 1, __ATOMIC_RELAXED); return p[deck != 0].byid ? -1 : 0; }       /* 0 = the player loads its own next */
static unsigned p_first = 1;       /* a load by id: on the unit it stands there as track 1 of list 50, with no songs (seen in logs); by the code it could be 0 */
/* track: its number in the player's own list; 0 = loaded by id */
static void put(int d, int kind, unsigned id, unsigned track) { p[d].state = 18; p[d].kind = kind; p[d].id = id; p[d].track = track; p[d].byid = !track; if (!track) p[d].track = p_first; p[d].el = 0; p[d].playing = 1; }
static void deliver(int d) { p_wait[d] = 0; if (!p_refuse) put(d, p_lastk[d], p_last[d], 0); }      /* the asked-for load arrives, by id */
static int song_ends(int d) { p[d].el = 300000 + d; p[d].playing = 0; return next_song(&p, d); }
enum { SET = 0x20000, TAB = 0x30000 };
static void stock_words(void)
{
    static const uint32_t A[][2] = { AP_NEXT_CODE }, B[][2] = { AP_SETTING_CODE };
    for (unsigned i = 0; i < sizeof A / sizeof *A; i++) poke((unsigned)A[i][0], (unsigned)A[i][1]);
    for (unsigned i = 0; i < sizeof B / sizeof *B; i++) poke((unsigned)B[i][0], (unsigned)B[i][1]);
}
static void table(int n, const int (*e)[2])
{
    poke(AP_SETTINGS_CELL, SET); poke(SET, AP_SETTINGS_VPTR); poke(SET + AP_SET_ARRAY, TAB); poke(SET + AP_SET_COUNT, (unsigned)n);
    for (int i = 0; i < n; i++) { poke(TAB + (unsigned)i * AP_SET_STRIDE, (unsigned)e[i][0]); poke(TAB + (unsigned)i * AP_SET_STRIDE + AP_SET_VALUE, (unsigned)e[i][1]); }
}
static void t_set(int on) { p_setcalls++; const int e[][2] = { { 1, 9 }, { 12, 40 }, { 105, on == 1 ? 145 : 144 }, { 106, 145 }, { 160, 3 } }; table(5, e); }
static void list(int d, int n, unsigned first) { xrr_autoplay_from(d, 2, first); for (int i = 1; i < n; i++) xrr_autoplay_then(d, 2, first + (unsigned)i); put(d, 2, first, 0); p_asked[d] = 0; }

/* ------------------------------ threads (TSan) ---------------------------- */
static volatile int t_stop;
static int stopped(void) { return __atomic_load_n(&t_stop, __ATOMIC_RELAXED); }
static void *th_menu(void *a) { (void)a; for (unsigned i = 0; !stopped(); i++) { xrr_autoplay_from((int)i & 1, 2 + (int)(i & 1), i); for (unsigned k = 1; k < 40; k++) xrr_autoplay_then((int)i & 1, 2 + (int)(k & 1), i + k); } return NULL; }
static void *th_ui(void *a) { (void)a; while (!stopped()) { next_song(&p, 0); next_song(&p, 1); } return NULL; }
static void *th_poll(void *a) { (void)a; while (!stopped()) autoplay_poll(); return NULL; }
static void *th_stick(void *a) { (void)a; while (!stopped()) { xrr_autoplay_drop(3); xrr_autoplay_step(0, 1); xrr_autoplay_step(1, -1); usleep(50); } return NULL; }

/* ------------------------------ two decks, one list ----------------------- */
static void both(int n, unsigned first) { t_x = XD_EMPTY; t_lock = p_refuse = 0; p_wait[0] = p_wait[1] = 0; t_set(1); list(1, n, first); list(0, n, first); put(1, 2, 9000, 0); p[1].playing = 1; }
static void two_decks(void)
{
    char t[160];
    /* HW, test14, 1406.8 s: the other deck had the next one, loaded by hand, and played it */
    both(5, 900); put(1, 2, 901, 0); song_ends(0);
    snprintf(t, sizeof t, "M1 the next song plays on deck 2: deck 1 gets the one after it (%u), though deck 2 plays", p_last[0]); CHECK(p_asked[0] == 1 && p_last[0] == 902 && log_has("deck 2 has the next song of our list, so it is song 3 of 5"), t);
    deliver(0); autoplay_poll(); CHECK(g_l[0].at == 2, "M1 and the list goes on from there");
    both(5, 900); put(1, 2, 901, 0); p[1].playing = 0; song_ends(0); CHECK(p_last[0] == 902, "M2 also while it only stands there");
    both(5, 900); put(1, 2, 901, 4); song_ends(0); CHECK(p_last[0] == 902, "M2 also when it came from the player's own list");
    both(5, 900); put(1, 3, 901, 0); song_ends(0); CHECK(p_last[0] == 901, "M2 the same number from the other stick is another song");
    both(5, 900); p[1].id = 901; p[1].state = 7; song_ends(0); CHECK(p_last[0] == 902, "M3 it is being loaded there right now");
    both(5, 900); p_last[1] = 901; p_lastk[1] = 2; p_wait[1] = 1; song_ends(0); CHECK(p_last[0] == 902, "M3 or was asked for there a moment ago and does not show yet"); p_wait[1] = 0;
    both(5, 900); put(1, 2, 901, 0); p[1].state = 6; song_ends(0); CHECK(p_last[0] == 901, "M3 it was unloaded there: free again");
    int ok = 1; static const int X[] = { XD_LOADING, XD_READY, XD_PLAYING, XD_ENDED };
    for (int i = 0; i < 4; i++) { both(5, 900); t_x = X[i]; t_xid = 901; song_ends(0); ok &= p_last[0] == 902; }
    CHECK(ok && log_has("deck 3 has the next song of our list"), "M4 deck 3 has it, loading, standing, playing or at its end: the one after it"); t_x = XD_EMPTY;
    both(5, 900); put(1, 2, 901, 0); t_x = XD_PLAYING; t_xid = 902; song_ends(0); CHECK(p_last[0] == 903, "M4 decks 2 and 3 have the next two: the third"); t_x = XD_EMPTY;
    both(2, 900); put(1, 2, 901, 0); int f = xrr_autoplay_follows(); p_stock = 0; int r = song_ends(0);
    CHECK(!f && r == -1 && !p_asked[0] && p_stock == 1 && !g_l[0].asked && log_has("deck 2 has the last song of our list"), "M5 only that one is left: nothing is loaded, the deck stands at END as after the last song");

    /* HW, test14, 1502.8 s: both ended in the same millisecond and both got the same song */
    both(6, 910); put(1, 2, 910, 0); song_ends(0); song_ends(1); int a0 = p_asked[0], a1 = p_asked[1]; autoplay_poll(); later(250); autoplay_poll();
    CHECK(a0 == 1 && !a1 && p_asked[1] == 0 && log_has("its song ended too; first deck 1 gets its song"), "M6 both decks end together: one load, the other deck waits");
    p[0].state = 7; p[0].id = p_last[0]; later(3000); autoplay_poll(); CHECK(p_asked[0] == 1 && !p_asked[1], "M6 while deck 1 reads its song, too");
    deliver(0); autoplay_poll(); autoplay_poll(); deliver(1); autoplay_poll();
    snprintf(t, sizeof t, "M6 then deck 2 gets another one: %u and %u", p[0].id, p[1].id); CHECK(p[0].id == 911 && p[1].id == 912 && p_asked[0] == 1 && p_asked[1] == 1, t);
    both(6, 920); put(1, 2, 920, 0); song_ends(0); song_ends(1); later(1600); autoplay_poll(); int two = p_asked[0], still = p_asked[1]; deliver(0); autoplay_poll(); autoplay_poll();
    CHECK(two == 2 && !still && p_last[0] == 921 && p_last[1] == 922, "M7 the first load is refused once (box 325): it is asked again, and only then comes deck 2");
    both(6, 930); put(1, 2, 930, 0); song_ends(0); song_ends(1); for (int i = 0; i < 60 && !p_asked[1]; i++) { later(250); autoplay_poll(); }
    CHECK(p_asked[0] == 2 && p_asked[1] == 1 && p_last[1] == 931, "M8 deck 1 never takes it: deck 2 does not wait for ever, and that song is free then");
    both(6, 940); put(1, 2, 940, 0); song_ends(0); song_ends(1); put(0, 2, 5555, 0); autoplay_poll(); autoplay_poll(); CHECK(p_asked[1] == 1 && p_last[1] == 941, "M9 a hand loads something else on deck 1 meanwhile: deck 2 goes on at once");
    both(6, 950); put(1, 2, 950, 0); song_ends(0); song_ends(1); p[1].el = 1000; p[1].playing = 1; deliver(0); autoplay_poll(); autoplay_poll(); CHECK(!p_asked[1] && !g_l[1].asked && log_has("it was moved while it waited"), "M10 a hand plays deck 2 again while it waits: nothing is loaded over it");
    both(6, 960); put(1, 2, 960, 0); song_ends(0); song_ends(1); t_set(0); deliver(0); autoplay_poll(); autoplay_poll(); CHECK(!p_asked[1] && !g_l[1].asked, "M10 AUTO PLAY MODE goes off while it waits: nothing"); t_set(1);
    both(6, 970); put(1, 2, 970, 0); t_lock = 1; p[0].el = p[1].el = 300000; next_song(&p, 0); next_song(&p, 1); int none = p_asked[0] + p_asked[1]; p[0].playing = p[1].playing = 0;
    later(250); autoplay_poll(); int one = p_asked[0] + p_asked[1]; deliver(0); autoplay_poll(); later(250); autoplay_poll(); deliver(1); autoplay_poll(); t_lock = 0;
    CHECK(!none && one == 1 && p[0].id == 971 && p[1].id == 972, "M11 the same with LOAD LOCK on, where both have to stand first");
    both(6, 980); put(1, 2, 980, 0); song_ends(0); song_ends(1); p[0].id = 981; p[0].state = 19; p_wait[0] = 0; autoplay_poll(); int nf = p_last[0]; deliver(0); autoplay_poll(); autoplay_poll();
    int tried = p_last[1]; p[1].id = 981; p[1].state = 19; p_wait[1] = 0; autoplay_poll(); deliver(1); autoplay_poll();
    CHECK(nf == 982 && tried == 981 && p[0].id == 982 && p[1].id == 983, "M12 a song without a file is on no deck: deck 1 passes it over first, then deck 2, and both have another one");

    /* one list on two decks, anything in any order: never one song on two decks by us, and never two loads at once */
    srand(14); int same = 0, twice = 0, got = 0;
    for (int run = 0; run < 2000; run++) {
        int n = 3 + rand() % 20; both(n, 2000); put(1, 2, 2000 + (unsigned)(rand() % n), 0); xrr_autoplay_from(1, 2, p[1].id); for (unsigned i = p[1].id + 1; i < 2000 + (unsigned)n; i++) xrr_autoplay_then(1, 2, i);
        t_x = rand() & 1 ? XD_PLAYING : XD_EMPTY; t_xid = 2000 + (unsigned)(rand() % n);
        for (int i = 0; i < 60; i++) {
            int d = rand() & 1, w0 = p_asked[0], w1 = p_asked[1];
            switch (rand() % 5) {
            case 0: song_ends(d); break;
            case 1: song_ends(0); song_ends(1); break;
            case 2: if (p_wait[d]) { deliver(d); got++; } break;
            case 3: later(rand() % 2500); break;
            case 4: if (p_wait[d]) { p[d].state = 7; p[d].kind = p_lastk[d]; p[d].id = p_last[d]; } break;
            }
            autoplay_poll();
            int ask0 = p_asked[0] != w0, ask1 = p_asked[1] != w1;
            for (int k = 0; k < 2; k++) if (k ? ask1 : ask0) { p_wait[k] = 1; if ((p[!k].id == p_last[k] && p[!k].kind == p_lastk[k]) || (t_x != XD_EMPTY && t_xid == p_last[k])) same++; }
            if ((ask0 && ask1) || (p_wait[0] && p_wait[1] && p_last[0] == p_last[1])) twice++;
        }
    }
    snprintf(t, sizeof t, "M13 2000 evenings with one list on both decks: %d songs loaded, %d times one that another deck had, %d times two loads at once", got, same, twice); CHECK(got > 5000 && !same && !twice, t);
    t_x = XD_EMPTY; p_wait[0] = p_wait[1] = 0;
}

int main(void)
{
    /* the words: any one of them different = nothing is patched */
    static const uint32_t A[][2] = { AP_NEXT_CODE };
    int bad = 0, na = (int)(sizeof A / sizeof *A);
    for (int i = 0; i < na; i++) { stock_words(); poke((unsigned)A[i][0], (unsigned)A[i][1] ^ 1u); if (autoplay_init() == 0 || p_hooks || g_on) bad++; }
    CHECK(na == 8 && !bad && log_has("AUTOPLAY_REFUSED the next song") == na, "R1 each of the 8 words around the call, changed alone: refused, no patch");
    xrr_autoplay_from(0, 2, 5);
    CHECK(!xrr_autoplay_then(0, 2, 6) && !g_l[0].n, "R2 without the patch no list is kept");
    stock_words(); poke(AP_SETTINGS_CELL, 0);
    CHECK(autoplay_init() == 0 && p_hooks == 1 && g_on, "R3 stock words: the one call site is taken");

    /* the setting */
    CHECK(xrr_autoplay_get() == -1, "S1 no settings object yet: not known");
    { const int e[][2] = { { 1, 9 }, { 12, 40 }, { 106, 145 } }; table(3, e); }
    CHECK(xrr_autoplay_get() == 0, "S2 no entry 105: off, as the player reads it");
    table(0, NULL); CHECK(xrr_autoplay_get() == 0, "S3 an empty table: off");
    int s1 = xrr_autoplay_set(1), g1 = xrr_autoplay_get(), s0 = xrr_autoplay_set(0), g0 = xrr_autoplay_get();
    CHECK(!s1 && g1 == 1 && !s0 && g0 == 0 && p_setcalls == 2, "S4 set ON / OFF goes through the player's setter once each and reads back");
    { int wrong = 0; for (int n = 1; n < 40; n++) for (int at = 0; at < n; at++) { int e[40][2]; for (int i = 0; i < n; i++) { e[i][0] = i < at ? 105 - (at - i) : 105 + (i - at); e[i][1] = i == at ? 145 : 144; } table(n, e); if (xrr_autoplay_get() != 1) wrong++; }
      CHECK(!wrong, "S5 entry 105 is found at every place in tables of 1 to 39 entries"); }
    poke(TAB + 0, 105); { const int e[][2] = { { 105, 7 } }; table(1, e); } CHECK(xrr_autoplay_get() == -1, "S6 a value that is neither 144 nor 145: not known");
    poke(SET, 0x1234); CHECK(xrr_autoplay_get() == -1, "S7 another object there: not known");
    t_set(1); p_unreadable = SET + AP_SET_ARRAY; CHECK(xrr_autoplay_get() == -1, "S8 unreadable memory: not known, no crash"); p_unreadable = 0;
    { void *mm = t_mm; t_mm = NULL; p_setcalls = 0; CHECK(xrr_autoplay_set(0) == -1 && !p_setcalls, "S9 no message thread yet: not set, says so"); t_mm = mm; }

    /* a list, song after song */
    list(0, 5, 100); p_stock = 0;
    int ok = 1;
    for (unsigned i = 1; i < 5; i++) { ok &= song_ends(0) == -1 && p_asked[0] == (int)i && p_last[0] == 100 + i && p_lastk[0] == 2; deliver(0); if (i & 1) autoplay_poll(); }
    CHECK(ok && !p_stock, "L1 five songs: at each end the next one of the list is asked for, once; the player is never told to wait");
    CHECK(song_ends(0) == -1 && p_asked[0] == 4 && p_stock == 1 && log_has("the last song of our list"), "L2 after the last song the player's own function answers: END");
    list(0, 3, 200); put(0, 2, 200, 7); p_stock = 0;
    CHECK(song_ends(0) == 0 && p_stock == 1 && !p_asked[0], "L3 the same song from the player's own list (track number 7): the player goes on in its own list");
    put(0, 3, 200, 0); CHECK(song_ends(0) == -1 && p_stock == 2 && !p_asked[0], "L4 the same id from the other stick: not ours");
    put(0, 2, 999, 0); CHECK(song_ends(0) == -1 && p_stock == 3 && !p_asked[0], "L5 another song on the deck: not ours");
    static const unsigned NOT[] = { 1, 6, 7 }; ok = 1;
    for (int i = 0; i < 3; i++) { list(0, 3, 200); p[0].state = NOT[i]; ok &= song_ends(0) == -1 && !p_asked[0]; }
    CHECK(ok, "L6 deck empty, unloaded or loading: nothing is asked for");
    xrr_autoplay_from(0, 2, 5); xrr_autoplay_then(0, 2, 5); xrr_autoplay_then(0, 2, 5); xrr_autoplay_then(0, 2, 6); put(0, 2, 5, 0); p_asked[0] = 0;
    for (int i = 0; i < 3; i++) { song_ends(0); deliver(0); }
    CHECK(p_asked[0] == 3 && p_last[0] == 6, "L7 the same song three times in a row does not keep the list in one place");
    list(0, 3, 300); list(1, 3, 400); song_ends(1); deliver(1); autoplay_poll(); song_ends(0); deliver(0); autoplay_poll();
    CHECK(p_last[0] == 301 && p_last[1] == 401, "L8 each deck has its own list");
    xrr_autoplay_from(0, 2, 1); int k = 1; while (xrr_autoplay_then(0, 2, (unsigned)++k)) ;
    CHECK(k == AP_NEXT + 2 && g_l[0].n == AP_NEXT + 1, "L9 1000 songs after the first are kept, then it says full");

    list(0, 3, 700); p_mods = 0; p_stock = 0; int off = song_ends(0); p_mods = 1;
    CHECK(off == -1 && p_stock == 1 && !p_asked[0] && song_ends(0) == -1 && p_asked[0] == 1, "L10 All mods off in the menu: the player's own function; on again: our list goes on");

    /* loads that are not taken */
    list(0, 3, 500); t_set(1); p_refuse = 1; song_ends(0); later(1000); autoplay_poll();
    int one = p_asked[0]; later(600); autoplay_poll(); int two = p_asked[0]; later(1600); autoplay_poll(); later(60000); autoplay_poll();
    CHECK(one == 1 && two == 2 && p_asked[0] == 2 && log_has("song 2 was not loaded"), "N1 not taken: asked once more after 1.5 s, then left alone");
    CHECK(song_ends(0) == -1 && p_asked[0] == 3, "N2 played again to its end: asked again"); p_refuse = 0; deliver(0); autoplay_poll();
    CHECK(!g_l[0].asked && g_l[0].at == 1, "N3 and this time it arrives: the list moves on");
    list(0, 3, 500); song_ends(0); int r1 = song_ends(0); CHECK(r1 == -1 && p_asked[0] == 1, "N4 asked twice within a moment: one load");
    ok = 1;                                                       /* moved, playing, setting off */
    for (int i = 0; i < 3; i++) { list(0, 3, 500); t_set(1); song_ends(0); if (i == 0) p[0].el -= 4000; if (i == 1) p[0].playing = 1; if (i == 2) t_set(0); later(1600); autoplay_poll(); later(9000); autoplay_poll(); ok &= p_asked[0] == 1; }
    CHECK(ok, "N5 no second try when the person moved the deck, plays on, or switched the setting off"); t_set(1);

    /* a stick goes */
    list(0, 3, 600); xrr_autoplay_drop(2); p_stock = 0; song_ends(0); CHECK(p_stock == 1 && !p_asked[0], "D1 its stick is gone: the player's own function answers");
    xrr_autoplay_from(0, 2, 1); xrr_autoplay_then(0, 3, 2); xrr_autoplay_then(0, 3, 3); xrr_autoplay_then(0, 2, 4); put(0, 2, 1, 0); p_asked[0] = 0; xrr_autoplay_drop(3); song_ends(0);
    CHECK(p_asked[0] == 1 && p_last[0] == 4 && p_lastk[0] == 2, "D2 a list over both sticks: songs of the one that is gone are passed over");
    list(0, 3, 600); song_ends(0); xrr_autoplay_drop(2); later(1600); autoplay_poll(); CHECK(p_asked[0] == 1 && !g_l[0].asked, "D3 gone while a song was asked for: no second try");

    /* TRACK > and TRACK <: the list also has what was above the loaded song */
    xrr_autoplay_from(0, 2, 801); for (unsigned i = 2; i < 8; i++) { xrr_autoplay_then(0, 2, 800 + i); if (i == 4) xrr_autoplay_here(0); }
    put(0, 2, 804, 0); p_asked[0] = 0; autoplay_poll();
    int kept = xrr_autoplay_step(0, 1); autoplay_poll(); CHECK(kept && p_asked[0] == 1 && p_last[0] == 805, "K1 forward: the song below the loaded one"); deliver(0); autoplay_poll();
    p[0].el = 9000; CHECK(!xrr_autoplay_step(0, -1) && p_asked[0] == 1, "K2 back in the middle of the song: the player's, to its start");
    p[0].el = 800; kept = xrr_autoplay_step(0, -1); autoplay_poll(); deliver(0); kept &= xrr_autoplay_step(0, -1); autoplay_poll();
    CHECK(kept && p_asked[0] == 3 && p_last[0] == 803, "K3 back near the start, twice: the songs above"); deliver(0); autoplay_poll();
    xrr_autoplay_step(0, 1); autoplay_poll(); xrr_autoplay_step(0, 1); xrr_autoplay_step(0, 1); autoplay_poll(); int held = p_asked[0]; deliver(0); autoplay_poll();
    CHECK(held == 4 && p_asked[0] == 5 && p_last[0] == 806, "K4 presses while one is on its way add up, and one load does it"); deliver(0); autoplay_poll();
    kept = xrr_autoplay_step(0, 1); autoplay_poll(); deliver(0); autoplay_poll(); CHECK(kept && p_last[0] == 807 && !xrr_autoplay_step(0, 1), "K5 after the last song the key is the player's");
    put(0, 2, 803, 5); CHECK(!xrr_autoplay_step(0, 1) && !xrr_autoplay_step(0, -1), "K6 a song from the player's own list: its own keys");
    list(0, 3, 800); p_refuse = 1; p_asked[0] = 0; xrr_autoplay_step(0, 1); autoplay_poll(); later(1600); t_set(0); autoplay_poll(); t_set(1); p_refuse = 0;
    CHECK(p_asked[0] == 1 && !g_l[0].asked && !g_l[0].step, "K7 not taken (LOAD LOCK): left alone, and the next press asks again");
    list(0, 3, 810); p[0].state = 7; kept = xrr_autoplay_step(0, 1); autoplay_poll(); held = p_asked[0]; p[0].state = 18; autoplay_poll();
    CHECK(kept && !held && p_asked[0] == 1 && p_last[0] == 811, "K8 pressed while its song is loading: once that is there"); deliver(0); autoplay_poll();

    /* LOAD LOCK is on: the player says that the song ended while the deck still runs, and would refuse a load then */
    list(0, 3, 820); t_lock = 1; p_stock = 0; int hn = h_nlog; p[0].el = 300000; int lk = next_song(&p, 0), a0 = p_asked[0]; later(200); autoplay_poll(); int a2 = p_asked[0];
    CHECK(lk == -1 && !a0 && !a2 && !p_stock && g_l[0].asked == 2 && h_nlog == hn, "W1 LOAD LOCK on and the deck still runs: nothing is asked for yet, and the player's own function is not asked either");
    p[0].playing = 0; autoplay_poll(); CHECK(p_asked[0] == 1 && p_last[0] == 821, "W2 the deck stands: the next song, once"); deliver(0); autoplay_poll();
    CHECK(g_l[0].at == 1 && !g_l[0].asked && p_asked[0] == 1, "W3 and it arrives");
    list(0, 3, 830); next_song(&p, 0); later(1600); autoplay_poll(); CHECK(p_asked[0] == 1 && p_last[0] == 831, "W4 a deck that never says it stands: asked after 1.5 s all the same"); deliver(0); autoplay_poll();
    list(0, 3, 840); song_ends(0); int soon = p_asked[0]; autoplay_poll(); soon += p_asked[0]; later(250); autoplay_poll(); CHECK(!soon && p_asked[0] == 1 && p_last[0] == 841, "W5 it stands already, but the player has just noted the end: at the next look, so it does not refuse"); deliver(0); autoplay_poll();
    list(0, 3, 850); next_song(&p, 0); xrr_autoplay_drop(2); p[0].playing = 0; autoplay_poll(); CHECK(!p_asked[0] && !g_l[0].asked, "W6 the stick goes while it waits: nothing is asked for"); t_lock = 0;

    /* the player takes the load and has no such file: state 19 */
#define NO_FILE() (deliver(0), p[0].state = 19, autoplay_poll())
    list(0, 8, 860); t_set(1); song_ends(0); NO_FILE(); CHECK(log_has("the player has no file for that song") && g_l[0].at == 1 && p_asked[0] == 2 && p_last[0] == 862, "Y1 no file for the next song: the one after it is asked for");
    NO_FILE(); NO_FILE(); int y3 = p_asked[0]; NO_FILE(); later(20000); autoplay_poll();
    CHECK(y3 == 4 && p_asked[0] == 4 && p_last[0] == 864 && g_l[0].bad == 3 && !g_l[0].asked, "Y2 three in a row are passed over, then it leaves the deck alone");
    list(0, 8, 870); song_ends(0); NO_FILE(); NO_FILE(); deliver(0); autoplay_poll(); CHECK(!g_l[0].bad && g_l[0].at == 3, "Y3 a song that is there: the count starts again");
    list(0, 2, 880); song_ends(0); NO_FILE(); CHECK(p_asked[0] == 1 && !g_l[0].asked, "Y4 no file for the last one: nothing more to ask for");
    list(0, 3, 890); song_ends(0); t_set(0); NO_FILE(); t_set(1); CHECK(p_asked[0] == 1, "Y5 AUTO PLAY MODE went off meanwhile: no other song");

    /* anything in any order, against a plain model: never a song that is not the next one of the list */
    srand(108); int wrong = 0, moved = 0;
    for (int run = 0; run < 3000; run++) {
        int d = rand() & 1, n = 2 + rand() % 12, at = 0; p_refuse = 0; list(d, n, 1000 + (unsigned)run * 20);
        for (int i = 0; i < 40; i++) {
            int before = p_asked[d];
            switch (rand() % 6) {
            case 0: case 1: song_ends(d); if (p_asked[d] != before) { if (p_last[d] != 1000 + (unsigned)run * 20 + (unsigned)at + 1 || at + 1 >= n) wrong++; if (rand() % 4) { deliver(d); at++; moved++; } } break;
            case 2: later(rand() % 3000); autoplay_poll(); if (p_asked[d] != before && p_last[d] != 1000 + (unsigned)run * 20 + (unsigned)at + 1) wrong++; break;
            case 3: p[d].el = rand() % 300000; p[d].playing = rand() & 1; break;
            case 4: song_ends(!d); break;
            case 5: for (int k = 0; k < 4; k++) { later(k & 1 ? 2000 : 20000); autoplay_poll(); } if (g_l[d].asked) wrong++; break;      /* four times: a deck that waited for the other one asks after it, and once more */
            }
        }
    }
    CHECK(!wrong && moved > 10000, "F1 3000 lists, 120000 random steps: only ever the next song of the list, none left hanging");

    two_decks();

    /* what the foot of CDJ View says, and who answers at the end of a song while Radio or Automix is there */
    list(0, 2, 700); put(1, 2, 0, 0); p[1].state = 1; p[1].playing = 0; t_set(1); int f1 = xrr_autoplay_follows(); song_ends(0); deliver(0); later(100); autoplay_poll(); int f2 = xrr_autoplay_follows();
    CHECK(f1 == 1 && f2 == 0, "G1 AUTO PLAY MODE on: green while the list has one more, not at its last song");
    t_brings = 2; int by_hand = xrr_autoplay_follows(); t_brings = 1; int f3 = xrr_autoplay_follows() && !by_hand; t_brings = 0; list(0, 2, 700); t_set(0); int f4 = xrr_autoplay_follows(); t_set(1); put(0, 2, 9999, 0); int f5 = xrr_autoplay_follows();
    CHECK(f3 == 1 && f4 == 0 && f5 == 0, "G2 Radio or Automix brings it: green; the setting off, or a song that is not of the list: not");
    list(0, 3, 800); p_stock = 0; t_brings = 1; int e1 = song_ends(0), a1 = p_asked[0]; t_brings = 0; int e2 = song_ends(0);
    CHECK(e1 == -1 && !a1 && !p_stock && e2 == -1 && p_asked[0] == 1, "G3 it rests only while Radio or Automix has a song: when they only wait, the list goes on");
    int h = p_hooks; CHECK(xrr_autoplay_use() == 0 && xrr_autoplay_use() == 0 && p_hooks == h, "G4 asked for again: the call site is taken once");

    pthread_t th[4]; void *(*const F[4])(void *) = { th_menu, th_ui, th_poll, th_stick };
    for (int i = 0; i < 4; i++) pthread_create(&th[i], NULL, F[i], NULL);
    usleep(1500000); __atomic_store_n(&t_stop, 1, __ATOMIC_RELAXED);
    for (int i = 0; i < 4; i++) pthread_join(th[i], NULL);
    CHECK(g_l[0].n >= 0 && g_l[0].n <= AP_NEXT + 1 && g_l[1].n <= AP_NEXT + 1, "T1 menu, message, poll and stick threads together: the lists stay whole");
    RESULT();
}
