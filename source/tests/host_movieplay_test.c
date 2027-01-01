/* host_movieplay_test.c -- ExtendRR: a long film and a clip on the screen, and the page that lists them (src/mods/movies: movies.c,
 * movie_play.c, movies_page.c) with a stick that is a folder, a view that is a thread, a sound thread and two decks that are two numbers. tools/test_host.sh runs it with the memory checker and once
 * more with the race checker. host_movie_test.c has the file, the reading and the sound.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define HOST_U32
#include "host.h"
#include "movie_plain.h"
#include "../src/ui/ui.h"
#include "../src/mods/decks/xd_int.h"
#include "../src/ask/visual_draw.h"
#include "../src/mods/cdjview/cdjview_draw.h"
#include "../src/mods/cdjview/cdjview.h"
#include "../src/platform/decks.h"
#define G(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define S(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

/* One clock for all of it, as in host_cliproll_test.c: the blocks of 64 frames that the stand-in's sound thread has made */
static uint32_t t_blocks; static int t_stop;
long t_now(void) { return 100000 + (long)((uint64_t)G(t_blocks) * 640 / 441); }
static int t_sleep(unsigned us) { long to = t_now() + (us + 999) / 1000; do usleep(us < 1000 ? us : 1000); while (t_now() < to && !G(t_stop)); return 0; }
static void t_pause(void) { usleep(500); }
#define xrr_now_ms t_now
/* ---- the core and the menu ---- */
static int t_on, t_mods = 1, t_menu, t_pc, t_xd, t_left = 500; static char t_said[40]; static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
int xrr_cfg_on(const char *k, int d) { return !strcmp(k, "movies") ? G(t_on) : d; }
int xrr_mods_on(void) { return G(t_mods); }
int rrp_computer_mode(void) { return G(t_pc); }
int xrr_page_open(void) { return G(t_menu); }
int xrr_xd_in_use(void) { return G(t_xd); }
static int t_four; int xrr_deck4_on(void) { return G(t_four); }
int xrr_practice_on(void) { return 0; }
static int t_noclips;                          /* leave_out = clips */
int xrr_clip_count(void) { return 0; }
int xrr_left_out(const char *m) { return !strcmp(m, "clips") && G(t_noclips); }
int xd_mem_left_mb(void) { return G(t_left); }
int xrr_fell(const char *n) { (void)n; return 0; }
int xrr_tele_save(int d) { (void)d; return 0; }
void xrr_say(const char *t) { pthread_mutex_lock(&t_mx); snprintf(t_said, sizeof t_said, "%s", t); pthread_mutex_unlock(&t_mx); }
static int said(const char *t) { pthread_mutex_lock(&t_mx); int r = !strcmp(t_said, t); pthread_mutex_unlock(&t_mx); return r; }
static xrr_onkey_fn t_key; static void (*t_mix)(float *, int); static unsigned t_runs;
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn f) { __atomic_store_n(&t_key, f, __ATOMIC_SEQ_CST); return 0; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *a) { (void)a; }
int xrr_thread_io_low(void) { return 0; }
int xrr_master_install(void) { return 0; }
int xrr_master_set_mix(int who, void (*fn)(float *, int)) { (void)who; __atomic_store_n(&t_mix, fn, __ATOMIC_SEQ_CST); return 0; }
void xrr_master_run(int who, int on) { (void)who; S(t_runs, (unsigned)on); }
static char t_media[200];
const char *rrp_media_root(void) { return t_media; }
/* ---- the player ---- */
static int t_plays[2]; static const uint32_t t_none[2];
static long t_isplay(void *pe, int d) { (void)pe; return G(t_plays[d]); }
int rrp_peek(uint32_t at, void *o, size_t n) { memset(o, 0, n); if (at == PE_CELL && n == 4) *(uint32_t *)o = 0x1000; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *t, uint32_t *seen) { *seen = 0; t->playing = G(t_plays[d]); return 0; }
static uint32_t t_rec[2] = { 18, 18 };         /* a song is on both; 1 = empty */
static int t_sounds; int xrr_keep_sounds(int d, int *kind, uint32_t *id) { if (!(G(t_sounds) >> d & 1)) return -1; *kind = 2; *id = 7; return 90; }
int rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = G(t_rec[d]); *kind = 2; *id = 7; return 0; }
static int t_alone[2]; int xrr_keep_state(int d) { return G(t_alone[d]) ? 3 : 0; }      /* Song rescue: that song plays from memory, its stick is gone */
static int t_needs;                            /* a deck needs the stick all the time: reading takes 0.4 s for each 64 KB then */
void xd_real_deck(int d, struct xd_real *o) { (void)d; memset(o, 0, sizeof *o); o->needs = G(t_needs); }
int rrp_stay_awake(long ms) { (void)ms; return 0; }      /* the player's timers: tests/harness_movies.c and host_sleep_test.c have them */
#undef A_PE_ISPLAY
#define A_PE_ISPLAY ((uintptr_t)t_isplay)
/* ---- CDJ View ---- */
static const struct cdjv_guest *t_lent; static int t_up, t_opens, t_stall, t_refuse, t_grey = -1; static char t_hint[300], t_words[300];
int xrr_cdjview_ready(void) { return 0; }
int xrr_cdjview_lend(const struct cdjv_guest *g) { if (g && t_refuse) return -1; __atomic_store_n(&t_lent, g, __ATOMIC_SEQ_CST); return 0; }
int xrr_cdjview_shows(const struct cdjv_guest *g) { return G(t_up) && g == G(t_lent); }
int xrr_cdjview_covers(const struct cdjv_guest *g) { return xrr_cdjview_shows(g); }
void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue c[2][VIS_MAX_CUES]) { (void)s; (void)c; memset(v, 0, sizeof *v); }
int vis_draw(const struct vis_state *s, struct vis_canvas *c)
{
    (void)c; S(t_grey, s->clip ? (int)(s->clip[200 * 400 + 200] & 255) : -1);
    pthread_mutex_lock(&t_mx); memcpy(t_hint, t_words, sizeof t_hint); t_words[0] = 0; pthread_mutex_unlock(&t_mx); return 0;      /* all that was written over the picture before this one */
}
/* the bar is the real one, on real pixels: what it writes is kept */
int vis_text_w(const char *t, int cell) { return (int)strlen(t) * 4 * cell; }
void vis_write(uint16_t *px, int x, int y, const char *t, int cell, uint32_t c, unsigned light)
{
    (void)px; (void)x; (void)y; (void)cell; (void)c;
    pthread_mutex_lock(&t_mx); size_t l = strlen(t_words); if (light) snprintf(t_words + l, sizeof t_words - l, "%s|", t); pthread_mutex_unlock(&t_mx);
}
static int hint(const char *t) { pthread_mutex_lock(&t_mx); int r = t ? strstr(t_hint, t) != NULL : !t_hint[0]; pthread_mutex_unlock(&t_mx); return r; }
#define usleep(us) t_sleep(us)
#include "../src/mods/movies/movie_ring.c"
#include "../src/mods/movies/movies.c"
#undef GET
#undef SET
#include "../src/mods/movies/movie_play.c"
#include "../src/mods/movies/movie_bar.c"
#undef usleep
#define clock_text page_clock
#include "../src/mods/movies/movies_page.c"
#undef clock_text

static void *t_view(void *a)
{
    static struct cdjv_state s; const struct cdjv_guest *in = NULL; (void)a;
    while (!G(t_stop)) {
        const struct cdjv_guest *l = G(t_lent);
        t_sleep(20000);
        if (in && in != l) { S(t_up, 0); in->close(); in = NULL; }
        if (G(t_stall) || !l) continue;
        if (!in) { if (!l->open()) continue; in = l; S(t_up, 1); __atomic_add_fetch(&t_opens, 1, __ATOMIC_SEQ_CST); }
        l->draw(&s, t_now());
    }
    if (in) in->close();
    return NULL;
}
static int t_heard;
static void *t_audio(void *a)
{
    float b[128]; (void)a;
    while (!G(t_stop)) {
        t_pause(); memset(b, 0, sizeof b); void (*m)(float *, int) = G(t_mix); int n = 0;
        if (G(t_runs) && m) m(b, 64);
        for (int i = 0; i < 128; i++) n |= b[i] != 0;
        if (n) __atomic_add_fetch(&t_heard, 1, __ATOMIC_SEQ_CST);
        __atomic_add_fetch(&t_blocks, 1, __ATOMIC_SEQ_CST);
    }
    return NULL;
}
static void *t_poll(void *a)              /* as the core: live() when the setting changed */
{
    (void)a;
    for (int on = 1; !G(t_stop); t_sleep(50000)) { if (G(t_on) != on && xrr_mod_movies.live) xrr_mod_movies.live(on = G(t_on)); xrr_mod_movies.poll(); }
    return NULL;
}
#define UNTIL(c, ms) ({ long t_ = t_now(); while (!(c) && t_now() - t_ < (ms)) usleep(1000); (c); })
static void rest(int ms) { t_sleep((unsigned)ms * 1000); }
static int ev(unsigned id, unsigned ch, unsigned op, int by) { uint8_t b[24] = { 0 }; memcpy(b + 12, &by, 4); xrr_onkey_fn f = G(t_key); return f ? f(id, ch, op, b) : 0; }
static int press(unsigned id, unsigned ch) { int a = ev(id, ch, 0, 0); rest(20); return a + 2 * ev(id, ch, 2, 0); }      /* 3 = both kept, 0 = both the player's */
static int t_passed;                           /* the count that the player got with the last step that went on to it */
static int t_count[2];                         /* the wheels' own counts, 16 bits, as the player sends them */
static int wheel(int side, int steps, float speed) { uint8_t b[24] = { 0 }; t_count[side - 1] = (uint16_t)(t_count[side - 1] + steps); memcpy(b + 12, &steps, 4); memcpy(b + 16, &speed, 4); memcpy(b + 20, &t_count[side - 1], 4); xrr_onkey_fn f = G(t_key); int r = f ? f(RRP_KEY_JOG, (unsigned)side, 4, b) : 0; if (!r) memcpy(&t_passed, b + 20, 4); return r; }
static int turned(int by) { return ev(RRP_KEY_KNOB, 1, 4, by); }
static int sounds(int ms) { int was = G(t_heard); rest(ms); return G(t_heard) - was; }
static int second(void) { return (int)(mv_place(&g_voice) / CLIP_RATE); }
static int fits(void) { int g = G(t_grey), n = (int)(mv_place(&g_voice) / 2205); for (int i = -4; i <= 4; i++) if (n + i >= 0 && abs(plain_grey(n + i) - g) <= 3) return 1; printf("  grey %d at picture %d\n", g, n); return 0; }
static int up(int film) { return !xrr_movie_start(film) && UNTIL(G(t_grey) >= 0 && G(t_up) && sounds(30), 4000); }
static int off(void) { int r = UNTIL(!xrr_movie_on() && !G(t_up), 1500) && !sounds(50); S(t_grey, -1); return r; }
static void path(char *q, const char *name) { snprintf(q, 300, "%s/usb1/sda/%s", t_media, name); }

/* ---- the page: a pen that keeps the words, and says which are too wide ---- */
static char t_page[4000]; static int t_big, t_wide;
static const ui_font *pen_font(int size) { return size == PEN_SMALL ? t_big ? &UI_R : &UI_S : t_big ? &UI_M : &UI_R; }      /* as filled.c */
static void pen_fill(int x, int y, int w, int h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static int pen_w(int size, const char *t) { return ui_text_w(pen_font(size), t); }
static int pen_cap(int size) { return pen_font(size)->cap; }
static int pen_text(int x, int y, int size, const char *t, uint16_t fg, uint16_t bg)
{
    size_t l = strlen(t_page); (void)fg; (void)bg; snprintf(t_page + l, sizeof t_page - l, "%s\n", t);
    if (x + pen_w(size, t) > (t_big ? 776 : 376) || y + pen_cap(size) > (t_big ? 336 : 252)) { t_wide++; printf("  too wide or too low, %s: %s\n", t_big ? "large" : "small", t); }
    return x + pen_w(size, t);
}
static void drawn(void)
{
    page_pen p = { .fill = pen_fill, .text = pen_text, .text_w = pen_w, .cap = pen_cap };
    for (t_big = 1; t_big >= 0; t_big--) { p.w = t_big ? 776 : 376; p.h = t_big ? 336 : 252; t_page[0] = 0; xrr_movies_page.draw(&p); }      /* the small one's words stay */
}
static int shows(const char *t) { drawn(); int r = strstr(t_page, t) != NULL; if (!r) printf("  no \"%s\" in:\n%s", t, t_page); return r; }
static int key(int k, const char *t) { const char *w[3] = { 0 }; xrr_movies_page.keys(w); return t ? w[k] && !strcmp(w[k], t) : !w[k]; }
static int at_row(const char *t) { return !strcmp(xrr_movies_page.row(), t); }
static void go_to(const char *folder) { xrr_movies_page.open(); while (xrr_movies_page.turn(-1, 0)) { } while (strcmp(xrr_movie_folder(g_folder)->name, folder) && xrr_movies_page.turn(1, 0)) { } }
static int no_names(void)                 /* the log is kept, and people send it: no name of a file or a folder of theirs in it */
{
    static const char *const N[] = { "rrmovie", "rrclip", "MP4", "B long", "a short", "c broken", "Beach", "beach", "Holiday", "Party", "party", "loop", "Nothing", "torn" }; int n = 0;
    for (unsigned i = 0; i < sizeof N / sizeof *N; i++) if (log_has(N[i])) { n++; printf("  the log has %s\n", N[i]); }
    return !n;
}
static void folders(void)                 /* with the whole stick, before anything ran */
{
    const menu_page *p = &xrr_movies_page; S(t_on, 1);
    p->open(); CHECK(at_row("folder 1") && shows("MOVIES\n4 films, 4 do not play\n") && shows("Holiday\n1 film, 1 does not play, in MOVIES\n") && shows("Nothing\nno films, in MOVIES\n") && shows("CLIPS\n3 clips, 1 does not play\n") && !strstr(t_page, "a short"), "G1 first the folders, each with how many are in it, and no film");
    CHECK(key(0, "choose") && key(1, "open") && key(2, "back") && !p->back(), "G2 BACK here leaves the page");
    CHECK(p->push() == 1 && at_row("film 1") && shows("a short\n0:00:03") && shows("B long\n0:02:30") && shows("MOVIES\n") && !strstr(t_page, "Holiday") && !strstr(t_page, "Party") && key(1, "start"), "G3 PUSH goes into MOVIES: its films, and only those");
    CHECK(p->turn(1, 0) == 1 && at_row("film 2") && p->back() == 1 && at_row("folder 1") && p->push() == 1 && at_row("film 2") && p->back() == 1 && !p->back(), "G4 BACK goes up to the folders, once more and it is out; the cursor is where it was");
    p->turn(1, 0); CHECK(at_row("folder 2") && p->push() == 1 && at_row("film 1") && shows("MOVIES / Holiday\n") && shows("Beach\n0:00:05") && shows("clip.mov\ndoes not play"), "G5 a folder in MOVIES"); p->turn(1, 0); CHECK(key(1, NULL) && shows("A video: convert it to a film") && p->push() == 1 && !xrr_movie_on(), "G6 a video in it says what helps and does not start"); p->back();
    p->turn(1, 0); CHECK(shows("Copy .rrmovie files to this folder") && p->push() == 1 && shows("This folder is empty") && shows("Copy .rrmovie files to this folder") && key(1, NULL) && !p->push() && !p->turn(1, 0) && p->back() == 1, "G7 an empty folder says how to fill it, outside and inside");
    p->turn(1, 0); CHECK(at_row("folder 4") && p->push() == 1 && at_row("clip 1") && shows("CLIPS\n") && shows("loop\n0:03\n") && shows("Party\n2:00\n") && shows("torn\n0:15"), "G8 CLIPS: their files' names and lengths"); p->turn(1, 1); CHECK(at_row("clip 4") && shows("Copy is incomplete") && shows("Convert clips with"), "G9 half a clip stands behind them and says what helps"); p->back();
    p->turn(1, 0); CHECK(at_row("folder 5") && shows("Deep\n1 clip, in CLIPS") && !p->turn(1, 0), "G10 a folder in CLIPS, the last one: a folder in a folder is not among them");
    p->open(); CHECK(at_row("folder 5"), "G11 opened again: the folders, on the last one"); go_to("MOVIES");
    S(t_plays[0], 1); p->push(); CHECK(shows("Stop all decks first") && p->push() == 1 && !xrr_movie_on(), "G12 a deck plays: PUSH starts nothing, the page stays and says why"); S(t_plays[0], 0); S(t_on, 0); p->back(); CHECK(!t_wide, "G13 every line fits, in both sizes of the menu");
}
static void clip(void)
{
    const menu_page *p = &xrr_movies_page; char q[300]; int a; go_to("CLIPS"); const int first = xrr_movie_folder(g_folder)->first; const int loop = first, party = first + 1, torn = first + 2;
    p->push(); p->turn(1, 0); CHECK(p->push() == PAGE_LEAVE && UNTIL(G(t_grey) >= 0 && G(t_up) && sounds(30), 4000) && fits() && hint("PUSH: pause"), "C1 PUSH on a clip of 2 minutes: the menu closes, it fills the screen, with its sound");
    a = second(); rest(1500); CHECK(second() > a && fits() && sounds(300) > 100, "C2 it runs, and the picture is that of the sound");
    a = (int)mv_place(&g_voice); turned(1); rest(500); CHECK((int)mv_place(&g_voice) >= a + 10 * CLIP_RATE && (int)mv_place(&g_voice) < a + 11 * CLIP_RATE && fits() && sounds(100) > 30, "C3 a turn: 10 s on, not to its beginning"); turned(1); turned(1); turned(-1); rest(500); CHECK((int)mv_place(&g_voice) >= a + 20 * CLIP_RATE && (int)mv_place(&g_voice) < a + 22 * CLIP_RATE && fits(), "C4 two on, one back");
    CHECK(press(RRP_KEY_KNOB, 1) == 3 && (rest(150), !sounds(200)) && hint("PUSH: play"), "C5 push: it stands, silent"); a = (int)mv_place(&g_voice); rest(3000); CHECK(a == (int)mv_place(&g_voice) && fits(), "C6 and stays there"); press(RRP_KEY_KNOB, 1); rest(100); CHECK(sounds(300) > 100 && fits(), "C7 push: it goes on");
    for (int i = 0; i < 15; i++) turned(1); rest(700); CHECK(xrr_movie_on() && second() >= 115 && second() < 118 && fits(), "C8 turned far: 5 s before its end"); CHECK(UNTIL(!xrr_movie_on(), 9000) && off() && log_has("it was over"), "C9 at its end the player's screen is back");
    CHECK(up(party) && second() <= 2 && !xrr_movie_goes_on(party), "C10 again: from its start"); rest(3000); CHECK(press(RRP_KEY_BACK, 1) == 3 && off() && !xrr_movie_goes_on(party), "C11 BACK: over, its place is not kept");
    CHECK(up(party), "C12 again"); a = ev(RRP_KEY_PLAY, 1, 0, 0); S(t_plays[0], 1); rest(6); CHECK(!a && !sounds(20), "C13 PLAY: the player's, and the clip is silent within 6 ms"); ev(RRP_KEY_PLAY, 1, 2, 0); CHECK(off(), "C14 and it is over");
    CHECK(strstr(xrr_movie_why_it(party), "Stop all decks") && xrr_movie_start(party), "C15 a deck plays: none starts"); S(t_plays[0], 0); CHECK(up(party), "C16 again"); a = ev(RRP_KEY_CUE, 2, 0, 0); rest(6); CHECK(!a && !sounds(20), "C17 CUE on the other deck: the same"); ev(RRP_KEY_CUE, 2, 2, 0); CHECK(off(), "C18 and it is over");
    CHECK(up(loop) && UNTIL(!xrr_movie_on(), 9000) && off(), "C19 one of 3 s runs to its end, once");
    go_to("CLIPS"); p->push(); p->turn(1, 0); a = 80 + (int)(movie_list_of[party].whole >> 20) + 2; S(t_left, a - 1); CHECK(xrr_movie_why_it(party) && xrr_movie_start(party) && !xrr_movie_why_it(loop) && p->push() == 1 && shows("Not enough free memory for this film") && !xrr_movie_on() && !t_wide, "C20 too large for the memory that is left: the page stays and says so, a small one can start"); S(t_left, a); CHECK(p->tick(t_now() + 1000) == 1 && (drawn(), !strstr(t_page, "Not enough free memory")) && up(party), "C21 one MB more: it plays"); press(RRP_KEY_BACK, 1); off(); S(t_left, 500);
    xrr_say(""); a = G(t_heard); CHECK(!xrr_movie_bad(torn) && !xrr_movie_start(torn) && UNTIL(said("CLIP DAMAGED"), 4000) && off() && G(t_heard) == a, "C22 a clip with a wrong byte: seen when it is read, not a sound of it"); CHECK(xrr_movie_bad(torn) && xrr_movie_start(torn) && (go_to("CLIPS"), shows("2 clips, 2 do not play")), "C23 from then on the list says so");
    snprintf(q, sizeof q, "CLIPS/Party.rrclip"); char w[300]; path(w, q); CHECK(up(party), "C24 again"); unlink(w); rest(3000); CHECK(xrr_movie_on() && sounds(200) > 60 && fits(), "C25 the stick is pulled: it plays on, all of it is in memory"); press(RRP_KEY_BACK, 1); off();
    xrr_say(""); CHECK(!xrr_movie_start(party) && UNTIL(said("NO CLIP"), 4000) && off() && !xrr_movie_bad(party), "C26 it is not there any more: it says so"); go_to("Deep"); p->push(); CHECK(p->push() == PAGE_LEAVE && UNTIL(G(t_grey) >= 0 && G(t_up) && sounds(30), 4000), "C27 one from a folder in CLIPS"); press(RRP_KEY_BACK, 1); off();
    S(t_needs, 1); a = G(t_heard); long t0 = t_now(); CHECK(!xrr_movie_start(first + 4) && (rest(15000), xrr_movie_on()) && G(t_grey) == -1 && G(t_heard) == a && UNTIL(G(t_grey) >= 0 && sounds(30), 25000) && t_now() - t0 > 20000 && fits(), "C28 a stick so slow that it takes longer than 20 s: it waits, silent, as long as something comes, and plays from its start"); S(t_needs, 0);
    CHECK(press(RRP_KEY_BACK, 1) == 3 && off(), "C29 BACK"); CHECK(no_names(), "C30 no name of a file or a folder is in the log");
}
/* an empty side: PLAY, CUE and the wheel work the film; a side with a song: with SHIFT */
static long t_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000L + t.tv_nsec / 1000; }
static int t_spin, t_spins, t_passes; static long t_spin_most;      /* a hand that turns the wheel of deck 1, 100 times a second, as the player's own key thread would report it */
static void *spinner(void *none)
{
    (void)none; S(t_spins, 0); S(t_passes, 0); S(t_spin_most, 0);
    while (G(t_spin)) { long t = t_us(); int kept = wheel(1, 9, 1.f); t = t_us() - t; if (t > G(t_spin_most)) S(t_spin_most, t); if (!kept) S(t_passes, G(t_passes) + 1); S(t_spins, G(t_spins) + 1); usleep(10000); }
    return NULL;
}
static void shift(int on) { ev(RRP_KEY_SHIFT, 1, on ? 0 : 2, 0); }
static void deck(void)
{
    int a, b, n; S(t_rec[0], 1); S(t_rec[1], 6);
    CHECK(up(1) && hint("WHEEL, PLAY, CUE") && !hint("SHIFT"), "D1 no song on either side: the bar says that WHEEL, PLAY and CUE are the film's"); turned(1); turned(1); turned(1); rest(400);
    CHECK(press(RRP_KEY_PLAY, 1) == 3 && (rest(150), !sounds(200)) && xrr_movie_on() && hint("PUSH: play"), "D2 PLAY: kept from the player, the film stands, silent"); a = second(); CHECK(press(RRP_KEY_PLAY, 2) == 3 && (rest(100), sounds(300) > 100) && xrr_movie_on() && second() >= a, "D3 PLAY on the other side: it goes on");
    a = (int)mv_place(&g_voice); CHECK(press(RRP_KEY_CUE, 1) == 3 && (rest(200), mv_place(&g_voice) == 0) && !sounds(200) && fits() && a > 20 * CLIP_RATE, "D4 CUE while it plays: back to the start, it stands there");
    a = ev(RRP_KEY_CUE, 1, 0, 0); rest(700); b = sounds(300); n = (int)mv_place(&g_voice); CHECK(a == 1 && b > 100 && n > CLIP_RATE / 2 && fits(), "D5 CUE held on the cue point: it plays"); ev(RRP_KEY_CUE, 1, 2, 0); rest(150); CHECK(mv_place(&g_voice) == 0 && !sounds(100), "D6 let go: back, and silent");
    turned(3); rest(300); a = (int)mv_place(&g_voice); press(RRP_KEY_CUE, 2); rest(100); CHECK(hint("Cue point set: 0:10") && (int)mv_place(&g_voice) == a && !sounds(100), "D7 CUE standing somewhere else: the cue point is here"); press(RRP_KEY_PLAY, 1); rest(1500); press(RRP_KEY_CUE, 1); rest(200); CHECK((int)mv_place(&g_voice) == a && fits(), "D8 and that is where CUE goes from now on");
    ev(RRP_KEY_CUE, 1, 0, 0); rest(200); press(RRP_KEY_PLAY, 1); ev(RRP_KEY_CUE, 1, 2, 0); rest(300); CHECK(sounds(300) > 100 && (int)mv_place(&g_voice) > a, "D9 PLAY while CUE is held: it plays on when CUE is let go");
    CHECK(UNTIL(hint(NULL), 5000), "D10 the bar goes by itself");
    a = (int)mv_place(&g_voice); for (n = b = 0; n < 40; n++) { b += wheel(1, 9, 1.f); rest(10); } CHECK(b == 40 && hint("PUSH: pause") && !sounds(60), "D11 the wheel: kept from the player, the bar is there, no sound while it turns"); b = (int)mv_place(&g_voice); CHECK(b > a + 7 * CLIP_RATE / 2, "D12 the film went with it"); rest(100); CHECK(fits(), "D13 and so did the picture");
    wheel(1, 0, 0); rest(500); CHECK(sounds(300) > 100 && (int)mv_place(&g_voice) >= b && fits(), "D14 the wheel rests: it plays on from there");
    a = (int)mv_place(&g_voice); wheel(1, 3, .2f); rest(20); wheel(1, 0, 0); CHECK(sounds(300) > 200 && (int)mv_place(&g_voice) < a + CLIP_RATE, "D15 a bump of three steps: nothing, it plays on");
    CHECK(ev(RRP_KEY_JOGTOUCH, 2, 0, 0) == 1 && (rest(100), !sounds(200)), "D16 a hand on the top of the wheel: it stands"); a = (int)mv_place(&g_voice); for (n = 0; n < 30; n++) { wheel(2, -12, -1.f); rest(10); } wheel(2, 0, 0); rest(700); b = (int)mv_place(&g_voice); CHECK(b < a && !sounds(100) && fits(), "D17 it takes the film back, and holds it as long as it is there"); CHECK(ev(RRP_KEY_JOGTOUCH, 2, 2, 0) == 1 && (rest(100), sounds(300) > 100) && fits(), "D18 let go: it plays on");
    for (n = 0; n < 60; n++) { wheel(1, -60, -6.f); rest(10); } CHECK(mv_place(&g_voice) == 0 && !sounds(30), "D19 far back: at the start it stops"); for (n = 0; n < 250; n++) { wheel(1, 60, 6.f); rest(10); } a = (int)mv_place(&g_voice); CHECK(xrr_movie_on() && a == (int)g_ring.f.frames - 5 * CLIP_RATE, "D20 far on: 5 s before the end it stops, the film stays"); rest(150); CHECK(fits(), "D21 with that picture");
    for (n = 0; n < 60; n++) { wheel(1, -40, -4.f); rest(10); } wheel(1, 0, 0); rest(400); press(RRP_KEY_PLAY, 1); rest(100); a = (int)mv_place(&g_voice); wheel(1, 20, 1.f); rest(10); wheel(1, 0, 0); rest(600); CHECK((int)mv_place(&g_voice) > a && !sounds(100) && fits() && hint("PUSH: play"), "D22 in a pause the wheel moves it, and it stands on"); a = second();
    CHECK(press(RRP_KEY_BACK, 1) == 3 && off() && (int)xrr_movie_goes_on(1) >= a - 2, "D23 BACK ends it, its place is kept"); n = 5; for (int i = 0; i < 3; i++) { a = t_passed; CHECK(!wheel(1, n, .5f) && (i == 0 || (uint16_t)(t_passed - a) == n), i ? "D24 the player's count goes on without a gap" : "D24 after it the wheel is the player's"); }
    CHECK(!press(RRP_KEY_PLAY, 1) && !press(RRP_KEY_CUE, 2) && !ev(RRP_KEY_JOGTOUCH, 1, 0, 0) && !ev(RRP_KEY_JOGTOUCH, 1, 2, 0), "D25 and PLAY, CUE and the wheel's top"); wheel(1, 0, 0);
    CHECK(up(1) && (press(RRP_KEY_PLAY, 1), rest(100), press(RRP_KEY_CUE, 1), rest(100), press(RRP_KEY_CUE, 1), 1), "D26 again"); press(RRP_KEY_PLAY, 1); rest(500); S(t_rec[1], 18); rest(200); turned(1); rest(100);
    CHECK(hint("SHIFT + ") && hint("WHEEL, PLAY, CUE"), "D27 a song is on deck 2 now: the bar says SHIFT for that side"); a = (int)mv_place(&g_voice); for (n = b = 0; n < 20; n++) { b += wheel(2, 9, 1.f); rest(10); } wheel(2, 0, 0); CHECK(!b && sounds(200) > 60 && (int)mv_place(&g_voice) < a + 2 * CLIP_RATE, "D28 its wheel is the song's, the film plays on");
    shift(1); CHECK(press(RRP_KEY_PLAY, 2) == 3 && (rest(100), !sounds(200)) && xrr_movie_on(), "D29 SHIFT + PLAY there: the film stands"); a = (int)mv_place(&g_voice); for (n = b = 0; n < 20; n++) { b += wheel(2, 9, 1.f); rest(10); } wheel(2, 0, 0); rest(400); CHECK(b == 20 && (int)mv_place(&g_voice) > a, "D30 SHIFT + the wheel there: the film's"); shift(0);
    CHECK(press(RRP_KEY_PLAY, 1) == 3 && (rest(100), sounds(200) > 60), "D31 PLAY on the empty side: it goes on"); a = ev(RRP_KEY_PLAY, 2, 0, 0); rest(6); CHECK(!a && !sounds(20), "D32 PLAY on the side with the song: the player's, the film is silent within 6 ms"); ev(RRP_KEY_PLAY, 2, 2, 0); CHECK(off() && log_has("PLAY or CUE"), "D33 and it is over");
    S(t_rec[0], 7); CHECK(up(1), "D34 again, a song is being loaded on deck 1"); a = ev(RRP_KEY_CUE, 1, 0, 0); ev(RRP_KEY_CUE, 1, 2, 0); CHECK(!a && off(), "D35 that counts as a song: CUE is the player's"); S(t_rec[0], 1);
    S(t_sounds, 1); CHECK(up(1), "D35b again, deck 1 has its song in memory and its stick is out"); a = ev(RRP_KEY_PLAY, 1, 0, 0); ev(RRP_KEY_PLAY, 1, 2, 0); CHECK(!a && off(), "D35c that is a song, too: PLAY is the player's"); S(t_sounds, 0);
    CHECK(up(1), "D36 again"); S(t_menu, 1); CHECK(!press(RRP_KEY_CUE, 1) && off(), "D37 the menu lies over it: no key is the film's, CUE ends it"); S(t_menu, 0);
    S(t_needs, 1); S(t_alone[0], 1); S(t_alone[1], 1); CHECK(up(1), "D38 both songs play from memory, their stick is gone (Song rescue)"); turned(6); long t0 = t_now(); a = second(); UNTIL(sounds(20) > 5, 4000); CHECK(t_now() - t0 < 1000, "D39 then the film does not wait for the decks: a jump is there within a second"); press(RRP_KEY_BACK, 1); off(); S(t_needs, 0); S(t_alone[0], 0); S(t_alone[1], 0);
    /* a song that is started while the wheel turns the film */
    for (int cue = 0; cue < 2; cue++) {
        S(t_rec[0], 1); S(t_rec[1], 18); CHECK(up(1), "D40 again, a song is on deck 2"); turned(1); rest(300); S(t_spin, 1); pthread_t th; pthread_create(&th, NULL, spinner, NULL); rest(400); a = GETA(g_state); int before = G(t_passes);
        CHECK(a == MB_FORWARD && before == 0, "D41 the wheel of deck 1 turns the film"); long t1 = t_us(); n = ev(cue ? RRP_KEY_CUE : RRP_KEY_PLAY, 2, 0, 0); long took = t_us() - t1; rest(6); b = sounds(20); ev(cue ? RRP_KEY_CUE : RRP_KEY_PLAY, 2, 2, 0);
        int gone = off(); printf("INFO %s while the wheel turns: the player had the key after %ld us, the film was gone %ld ms after it; %d steps meanwhile, the longest took %ld us\n", cue ? "CUE" : "PLAY", took, (t_us() - t1) / 1000, G(t_spins), G(t_spin_most));
        CHECK(!n && took < 1000 && !b, "D42 PLAY or CUE on deck 2: the player has it at once, the film is silent"); CHECK(gone && t_us() - t1 < 500000 && log_has("PLAY or CUE"), "D43 and over, though the wheel still turns");
        rest(200); CHECK(!G(t_passes), "D44 the wheel turns on: its steps are still not the player's, no song is pushed by them"); S(t_spin, 0); pthread_join(th, NULL); wheel(1, 0, 0); rest(300); CHECK(!wheel(1, 2, .3f), "D45 it rested: now they are"); wheel(1, 0, 0);
    }
    /* who else wants the stick: only what is fetched for later waits for the film, and only while it fetches */
    CHECK(!xrr_movie_reads(), "D46 no film: nobody waits for one"); CHECK(up(1) && UNTIL(!xrr_movie_reads(), 3000), "D47 a film: once it has what it shows next it does not need the stick"); for (n = a = 0; n < 300; n++) { a += xrr_movie_reads(); rest(10); } CHECK(a < 150, "D48 it plays: most of the time others may have it"); printf("INFO a film that plays needs the stick %d %% of the time here\n", a / 3);
    S(t_needs, 1); a = second(); turned(-1); rest(60); CHECK(a > 12 && xrr_movie_reads(), "D49 a jump back while a deck needs the stick: the film waits for the deck, and the copies for the film"); S(t_needs, 0); CHECK(UNTIL(!xrr_movie_reads(), 3000), "D50 both have it: free again");
    turned(-1); press(RRP_KEY_BACK, 1); off(); CHECK(!xrr_movie_reads(), "D51 it ended in the middle of it: nobody waits for it");
    S(t_rec[0], 18); S(t_rec[1], 18);
}
static void film(void)
{
    int a, b; char q[300];
    CHECK(xrr_movie_why() && xrr_movie_start(0) && (rest(200), !t_key) && !t_mix && !G(t_lent), "P1 movies = off: none starts, no key, no sound and no screen is asked for");
    S(t_on, 1); S(t_four, 1); CHECK(strstr(xrr_movie_why(), "Not with 4 decks") && xrr_movie_start(0) && !t_mix, "P1b with 4 decks: none starts, and it says what to do"); S(t_four, 0); S(t_plays[1], 1); CHECK(strstr(xrr_movie_why(), "Stop all decks") && xrr_movie_start(0), "P2 deck 2 plays: none starts, and it says why"); S(t_plays[1], 0);
    S(t_xd, 1); CHECK(xrr_movie_start(0), "P3 a third deck is in use: none starts"); S(t_xd, 0);
    CHECK(up(1) && hint("PUSH: pause"), "P4 it starts: the picture, the sound, the line with the keys"); a = second(); rest(1500); CHECK(second() > a && fits() && sounds(300) > 100, "P5 it runs, and the picture is that of the sound");
    CHECK(UNTIL(hint(NULL), 4000), "P6 the line goes away");
    CHECK(press(RRP_KEY_KNOB, 1) == 3 && (rest(150), !sounds(200)) && hint("PUSH: play"), "P7 push: kept from the player, silent, the line says PAUSE"); a = (int)mv_place(&g_voice); rest(4500); CHECK(a == (int)mv_place(&g_voice) && fits() && hint("PUSH: play"), "P8 it stands, and stays longer than any wait");
    CHECK(turned(1) == 1 && (rest(300), second() >= a / CLIP_RATE + 8) && fits() && !sounds(100), "P9 a turn while it stands: 10 s on, that picture shows, still silent"); press(RRP_KEY_KNOB, 1); rest(100); CHECK(sounds(300) > 100 && fits(), "P10 push: it goes on");
    a = second(); turned(1); turned(1); rest(300); b = second(); CHECK(b >= a + 16 && b <= a + 23 && fits(), "P11 two quick turns: 20 s on"); ev(RRP_KEY_SHIFT, 1, 0, 0); turned(-1); ev(RRP_KEY_SHIFT, 1, 2, 0); rest(300); CHECK(second() <= 2 && fits(), "P12 SHIFT + a turn back: a minute, to the start");
    turned(1); turned(1); rest(300); a = second(); CHECK(press(RRP_KEY_BACK, 1) == 3 && off() && (int)xrr_movie_goes_on(1) >= a - 2, "P13 BACK: kept, it ends, and where it was is known"); CHECK(turned(1) == 0 && press(RRP_KEY_KNOB, 1) == 0 && press(RRP_KEY_BACK, 1) == 0, "P14 after it the keys are the player's");
    a = (int)xrr_movie_goes_on(1); CHECK(up(1) && second() >= a && second() <= a + 3 && fits(), "P15 again: it goes on there");
    b = (int)G(t_blocks); a = ev(RRP_KEY_PLAY, 2, 0, 0); S(t_plays[1], 1); rest(6); CHECK(!a && !sounds(20), "P16 PLAY: the player's, and the film is silent within 6 ms"); ev(RRP_KEY_PLAY, 2, 2, 0); CHECK(off() && log_has("PLAY or CUE"), "P17 and it is over"); S(t_plays[1], 0);
    CHECK(up(1), "P18 again"); S(t_plays[0], 1); CHECK(UNTIL(!sounds(5), 60) && off() && log_has("a deck plays"), "P19 a deck starts without a key: over at once"); S(t_plays[0], 0);
    CHECK(up(1) && press(RRP_KEY_MENU, 0) == 0 && off(), "P20 MENU: the player's (and ours), it is over"); CHECK(up(1) && press(RRP_KEY_LOAD, 1) == 0 && off(), "P21 LOAD: the same");
    CHECK(up(1) && press(RRP_KEY_TAGTRACK, 0) == 3 && press(RRP_KEY_DECKSELECT, 0) == 3 && press(RRP_KEY_HOTCUE, 1) == 0 && xrr_movie_on(), "P22 keys that would change the hidden screen are kept, a deck's are not");
    ev(RRP_KEY_SHIFT, 2, 0, 0); a = ev(RRP_KEY_BACK, 1, 0, 0); S(t_lent, NULL); ev(RRP_KEY_BACK, 1, 2, 0); ev(RRP_KEY_SHIFT, 2, 2, 0); CHECK(a && off() && log_has("the picture was put away"), "P23 SHIFT + BACK: CDJ View takes it away, it is over");
    CHECK(up(1), "P24 again"); S(t_mods, 0); CHECK(off() && xrr_movie_start(1), "P25 All mods off: over, and none starts"); S(t_mods, 1); CHECK(up(1), "P26 again"); S(t_on, 0); CHECK(xrr_mod_movies.dynamic && xrr_mod_movies.live && off(), "P27 movies = off in the menu: over. Without a live() the row could not be used"); S(t_on, 1);
    CHECK(up(1), "P28 again"); S(t_stall, 1); rest(2000); a = xrr_movie_on(); CHECK(a && UNTIL(!xrr_movie_on(), 1500) && !sounds(50) && log_has("no picture"), "P29 the picture stays away: over after 2.5 s"); S(t_stall, 0); off();
    CHECK(up(0) && UNTIL(!xrr_movie_on(), 9000) && off() && !xrr_movie_goes_on(0) && log_has("it was over"), "P30 a film of 3 s runs to its end, the next time from the start");
    for (int i = 0, n = 0; i < 6; i++) { n += !xrr_movie_start(1); rest(i * 40); press(RRP_KEY_BACK, 1); if (i == 5) CHECK(n >= 5 && off(), "P31 started and ended quickly, six times"); UNTIL(!xrr_movie_on(), 1500); }
    S(t_left, 82); xrr_say(""); CHECK(!xrr_movie_start(1) && UNTIL(said("NO MEMORY"), 1500) && off(), "P32 the player needs its memory itself: it says so"); S(t_left, 500);
    t_refuse = 1; xrr_say(""); CHECK(!xrr_movie_start(1) && UNTIL(said("NO MOVIE"), 1500) && off(), "P33 no way to the screen: it says so"); t_refuse = 0;
    CHECK(up(2), "P34 the film whose list is good and a piece is not"); rest(3000); a = second(); rest(2000); CHECK(second() > a && fits(), "P35 it goes on over the broken piece"); press(RRP_KEY_BACK, 1); off();
    path(q, "MOVIES/gone.rrmovie"); xrr_say(""); CHECK(up(3), "P36 the last one"); if (truncate(q, 9000)) abort(); rest(3000); CHECK(xrr_movie_on() && sounds(200) > 60, "P37 the stick is pulled: it plays on what is read"); CHECK(UNTIL(!xrr_movie_on(), 30000) && off() && said("NO MOVIE") && log_has("the stick is gone") && xrr_movie_goes_on(3) >= 10, "P38 then it is over, and says so");
}
int main(void)
{
    pthread_t th[3]; char q[300]; const char *const D[] = { "usb1", "usb1/sda", "usb1/sda/MOVIES" };
    snprintf(t_media, sizeof t_media, "/tmp/rrmovies-XXXXXX"); if (!mkdtemp(t_media)) return 1;
    CHECK(!xrr_mod_movies.init() && !xrr_movie_count(), "M1 no stick: nothing");
    for (int i = 0; i < 3; i++) { snprintf(q, sizeof q, "%s/%s", t_media, D[i]); mkdir(q, 0755); if (i == 1) { path(q, "ExtendRR.txt"); fclose(fopen(q, "w")); CHECK(!xrr_mod_movies.init() && !xrr_movie_count(), "M2 a stick without MOVIES: nothing"); } }
    static const struct { const char *file, *name; int pictures, ch, harm; } F[] = { { "zz.rrmovie", "B long", 3000, 2, 0 }, { "short.RRMOVIE", "a short", 60, 1, 0 }, { "broken.rrmovie", "c broken", 600, 1, 1 }, { "gone.rrmovie", "d gone", 2000, 2, 0 }, { "half.rrmovie", "half", 200, 1, 2 }, { "._zz.rrmovie", "mac", 60, 1, 0 } };
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) { snprintf(q, sizeof q, "%s/usb1/sda/MOVIES/%s", t_media, F[i].file); mp_film(q, F[i].name, F[i].pictures, F[i].ch, F[i].harm); }
    path(q, "MOVIES/a clip.rrclip"); fclose(fopen(q, "w")); path(q, "MOVIES/words.rrmovie"); fclose(fopen(q, "w")); path(q, "MOVIES/holiday.MP4"); fclose(fopen(q, "w")); path(q, "MOVIES/notes.txt"); fclose(fopen(q, "w"));
    CHECK(!xrr_mod_movies.init() && xrr_movie_count() == 8 && !strcmp(xrr_movie_name(0), "a short") && !strcmp(xrr_movie_name(1), "B long") && xrr_movie_seconds(1) == 150 && !xrr_movie_goes_on(1), "M3 four films, by name, with their length");
    CHECK(log_has("MOVIES does not play: it is incomplete") && log_has("MOVIES does not play: it cannot be read") && !*xrr_movie_name(8) && !*xrr_movie_name(-1), "M4 half a copy and an empty file are no films, and the log says so");
    { static const char *const N[] = { "a clip.rrclip", "half.rrmovie", "holiday.MP4", "words.rrmovie" }, *const W[] = { "folder CLIPS", "copy the file again", "convert it to a film", "copy the file again" }; int ok = 1, wide = 0;
      for (int i = 0; i < 4; i++) ok &= !xrr_movie_bad(i) && xrr_movie_bad(4 + i) && !strcmp(xrr_movie_name(4 + i), N[i]) && strstr(xrr_movie_bad(4 + i), W[i]) && xrr_movie_start(4 + i) && !xrr_movie_on();
      CHECK(ok, "M5 they stand behind the films, each with what helps, and none starts");
      static const char *const S[] = { "Copy is incomplete: copy the file again", "Not a film: convert the video again on a computer", "Made for another version: convert it again", "The file name is too long: rename the file", MOVIE_DAMAGED, "Convert films with ExtendRR Studio on a computer", "PLAY or CUE ends it at once: the music wins", "In the film, browse knob: PUSH pause, TURN 10 s" };
      for (int i = 0; i < 12; i++) { const char *t = i < 8 ? S[i] : xrr_movie_bad(i - 4); int s = ui_text_w(&UI_S, t), l = ui_text_w(&UI_R, t); if (s > 360 || l > 760) { wide++; printf("  %d %d %s\n", s, l, t); } }
      CHECK(!wide, "M6 each of those lines fits the small menu and the large one"); }
    { char a[600], w[300]; const char *const S[] = { "MOVIES/Holiday", "MOVIES/Nothing", "MOVIES/.hidden", "CLIPS", "CLIPS/Deep", "CLIPS/Deep/Deeper" }; for (int i = 0; i < 6; i++) { path(q, S[i]); mkdir(q, 0755); }
      static const struct { const char *file; int pictures, harm; } K[] = { { "Party.rrclip", 2400, 0 }, { "loop.RRCLIP", 60, 0 }, { "torn.rrclip", 300, 1 }, { "half.rrclip", 300, 2 }, { "._loop.rrclip", 60, 0 }, { "Deep/deep.rrclip", 900, 0 }, { "Deep/Deeper/x.rrclip", 60, 0 } };
      for (int i = 0; i < 7; i++) { snprintf(w, sizeof w, "CLIPS/%s", K[i].file); path(q, w); mp_clip(q, K[i].pictures, 2, K[i].harm); }
      path(q, "MOVIES/Holiday/beach.rrmovie"); mp_film(q, "Beach", 100, 1, 0); path(q, "MOVIES/Holiday/clip.mov"); fclose(fopen(q, "w")); path(q, "MOVIES/.hidden/no.rrmovie"); mp_film(q, "no", 60, 1, 0);
      const menu_page *p = &xrr_movies_page; path(q, "MOVIES"); path(w, "away"); rename(q, w); S(t_on, 1);
      CHECK(!xrr_mod_movies.init() && xrr_movie_count() == 5 && xrr_movie_folders() == 3 && (p->open(), at_row("folder 2")) && shows("CLIPS\n3 clips, 1 does not play") && shows("MOVIES\nno films\n"), "N1 only clips: MOVIES stands there all the same, the cursor is on CLIPS"); p->turn(-1, 0); CHECK(shows("Copy .rrmovie files to MOVIES next to ExtendRR.txt"), "N2 and it says how it is filled");
      S(t_noclips, 1); CHECK(!xrr_mod_movies.init() && !xrr_movie_count(), "N3 clips are left out, and no film: nothing, so no row in the menu"); rename(w, q); CHECK(!xrr_mod_movies.init() && xrr_movie_count() == 10 && xrr_movie_folders() == 3 && (p->open(), shows("MOVIES\n")) && !strstr(t_page, "CLIPS"), "N4 left out, with films: no word of clips"); S(t_noclips, 0);
      path(q, "CLIPS"); path(w, "away2"); rename(q, w); CHECK(!xrr_mod_movies.init() && xrr_movie_count() == 10 && (p->open(), at_row("folder 1")) && shows("CLIPS\nno clips\n"), "N5 only films: CLIPS is there, empty");
      mkdir(q, 0755); for (int i = 0; i < 40; i++) { snprintf(a, sizeof a, "%s/bad %d.rrclip", q, i); fclose(fopen(a, "w")); } for (int i = 0; i < 9; i++) { snprintf(a, sizeof a, "%s/folder %d", q, i); mkdir(a, 0755); } snprintf(a, sizeof a, "%s/good.rrclip", q); mp_clip(a, 40, 0, 0);
      snprintf(a, sizeof a, "%s/folder 3/%0120d.rrclip", q, 7); fclose(fopen(a, "w")); snprintf(a, sizeof a, "%s/big.rrclip", q); mp_clip(a, 100, 1, 4);
      CHECK(!xrr_mod_movies.init() && xrr_movie_count() == 42 && xrr_movie_folders() == 3 + 1 + 6 && !strcmp(xrr_movie_name(10), "good") && !xrr_movie_bad(10) && xrr_movie_bad(11) && log_has("11 are too many") && log_has("there are 6 already"), "N6 too many of them: 32, the good one among them, and 6 folders");
      int big = 0; for (int i = 10; i < 42; i++) big += strstr(xrr_movie_bad(i) ? xrr_movie_bad(i) : "", "Over 24 MB") != NULL; printf("  over 24 MB: %d in the list\n", big); p->open(); go_to("CLIPS"); p->push(); shows("good"); p->turn(1, 1); drawn();
      snprintf(a, sizeof a, "rm -rf '%s'", q); if (system(a)) abort(); rename(w, q); S(t_on, 0); CHECK(!t_wide && !xrr_mod_movies.init() && xrr_movie_count() == 15 && xrr_movie_folders() == 5, "N7 both, with folders in them"); g_folder = g_at = g_top = 0; }
    folders();
    pthread_create(&th[0], NULL, t_view, NULL); pthread_create(&th[1], NULL, t_audio, NULL); pthread_create(&th[2], NULL, t_poll, NULL);
    film(); S(t_on, 1); deck(); clip();
    S(t_stop, 1); for (int i = 0; i < 3; i++) pthread_join(th[i], NULL);
    snprintf(q, sizeof q, "rm -rf '%s'", t_media); if (system(q)) return 1;
    RESULT();
}
