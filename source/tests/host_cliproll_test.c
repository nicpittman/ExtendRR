/* host_cliproll_test.c -- ExtendRR: the module of the films (src/mods/clip: clip.c, clip_roll.c) with a stick that is a folder, a view that
 * is a thread, a sound thread and two decks that are two numbers. tools/test_host.sh runs it with the memory checker and once more with
 * the race checker. The films are made here (clip_plain.h). host_clip_test.c has the file and the sound.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <arm_neon.h>
#define HOST_U32
#include "host.h"
#include "clip_plain.h"
#include "../src/mods/decks/xd_int.h"
#include "../src/ask/visual_draw.h"
#if defined(__SANITIZE_THREAD__)
#define FEW2 2
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define FEW2 2
#endif
#endif
#ifndef FEW2
#define FEW2 1
#endif
#define CLIP_ROLL_MS 2500                  /* 30 s on the player */
#define G(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define S(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

/* One clock for all of it: the blocks of 64 frames that the stand-in's sound thread has made. On a busy computer everything goes slower
 * together, so what is promised in ms or in frames can be held to the letter. */
static uint32_t t_blocks; static int t_stop;
long t_now(void) { return 100000 + (long)((uint64_t)G(t_blocks) * 640 / 441); }
static int t_sleep(unsigned us) { long to = t_now() + (us + 999) / 1000; do usleep(us < 1000 ? us : 1000); while (t_now() < to && !G(t_stop)); return 0; }
#define xrr_now_ms t_now
#define h_now t_now
/* ---- the core ---- */
static struct { char k[24], v[24]; } t_cfg[12]; static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
int xrr_cfg_set(const char *k, const char *v)
{
    pthread_mutex_lock(&t_mx);
    for (int i = 0; i < 12; i++) if (!t_cfg[i].k[0] || !strcmp(t_cfg[i].k, k)) { snprintf(t_cfg[i].k, 24, "%s", k); snprintf(t_cfg[i].v, 24, "%s", v); break; }
    pthread_mutex_unlock(&t_mx); return 0;
}
int xrr_cfg(const char *k, char *o, size_t n)
{
    int is = 0; pthread_mutex_lock(&t_mx);
    for (int i = 0; i < 12; i++) if (!strcmp(t_cfg[i].k, k) && t_cfg[i].v[0]) { snprintf(o, n, "%s", t_cfg[i].v); is = 1; }
    pthread_mutex_unlock(&t_mx); return is;
}
int xrr_cfg_on(const char *k, int d) { char v[24]; return xrr_cfg(k, v, sizeof v) ? !strcmp(v, "on") : d; }
static int t_slow, t_mods = 1, t_pc, t_vj, t_noway, t_noview, t_elsewhere, t_menu;
int xrr_mods_on(void) { return G(t_mods); }
int rrp_computer_mode(void) { return G(t_pc); }
static xrr_onkey_fn t_key;
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn f) { __atomic_store_n(&t_key, f, __ATOMIC_SEQ_CST); return 0; }
static __thread int t_is_roll; static int t_hang;
void xrr_thread_tag(const char *a, const char *b) { (void)b; t_is_roll = !strcmp(a, "ROLL"); }
int xrr_arcade_on(void) { return 0; }
void xrr_thread_background(const char *a) { (void)a; }
int xrr_thread_io_low(void) { return 0; }
int xrr_tele_save(int d) { (void)d; return 0; }
static char t_media[200];
const char *rrp_media_root(void) { return t_media; }
static void (*t_mix)(float *, int); static unsigned t_runs;
int xrr_master_install(void) { return t_noway ? -1 : 0; }
int xrr_master_set_mix(int who, void (*fn)(float *, int)) { (void)who; __atomic_store_n(&t_mix, fn, __ATOMIC_SEQ_CST); return 0; }
void xrr_master_run(int who, int on) { (void)who; S(t_runs, (unsigned)on); }
int xrr_master_runs(int who) { (void)who; return (int)G(t_runs); }

/* ---- the player ---- */
static struct { int plays, state, starts; uint32_t id; } t_d[2] = { { 0, 18, 0, 11 }, { 0, 18, 0, 22 } };
static uint32_t t_badword; static int t_dj = 0x5000;
void *xrr_dj(void) { return (void *)0x5000; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = (uint32_t)G(t_d[d].state); *kind = 2; *id = G(t_d[d].id); return 0; }
int rrp_deck_innards(int d, uint32_t *pl, uint32_t *inn) { *pl = 1; *inn = 0x20000000u + (uint32_t)d * 0x1000; return 0; }
int rrp_peek(uint32_t at, void *o, size_t n)
{
    static const uint32_t W[][2] = LAUNCH_WORDS; uint32_t *v = o;
    if (n != 4) { memset(o, 0, n); return 0; }      /* the flag of PLAY */
    *v = at == PE_CELL ? 0x1000 : at >= 0x20000000u ? (uint32_t)G(t_dj) : 0;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (W[i][0] == at) *v = W[i][1] ^ (t_badword == at);
    return 0;
}
static int t_left = 1000, t_first, t_soon;   /* what is left of the music, 0 to 1000, -1 = not to be told; songs whose first block was not whole */
static long t_isplay(void *pe, int d) { (void)pe; while (t_is_roll && G(t_hang)) usleep(1000); return G(t_d[d].plays); }
static void t_play(void *dj, int d, int a, int b, int c, int e) { if (dj == (void *)0x5000 && !a && b == 1 && !c && e == 1) { S(t_first, 1); __atomic_add_fetch(&t_d[d].starts, 1, __ATOMIC_SEQ_CST); S(t_d[d].plays, 1); } }
#undef A_PE_ISPLAY
#undef A_DJ_PLAY
#define A_PE_ISPLAY ((uintptr_t)t_isplay)
#define A_DJ_PLAY ((uintptr_t)t_play)
int rrp_stock_play_screen(void) { return !G(t_elsewhere); }
const char *rrp_stock_elsewhere(void) { return G(t_elsewhere) ? "a list" : NULL; }
int xrr_page_open(void) { return G(t_menu); }
int xrr_practice_on(void) { return 0; }
void xrr_say_deck(int d, const char *t) { (void)d; (void)t; }
void xd_real_deck(int d, struct xd_real *o) { memset(o, 0, sizeof *o); o->needs = d == 1 && (G(t_pc) == 7 || G(t_slow)); }

/* ---- CDJ View: the thread the pictures come from ---- */
#include "../src/mods/cdjview/cdjview.h"
static void t_pause(void) { usleep(1000); }      /* of the sound thread: in real time */
#define usleep(us) t_sleep(us)
static const struct cdjv_guest *t_lent; static int t_opens, t_open, t_frames, t_dark, t_stall;
static uint32_t t_px; static uint16_t t_screen[4]; static char t_says[48];
int xrr_cdjview_guest_on(void) { return G(t_vj); }
int xrr_cdjview_ready(void) { return t_noview ? -1 : 0; }
int xrr_cdjview_lend(const struct cdjv_guest *g) { if (g && t_noview) return -1; __atomic_store_n(&t_lent, g, __ATOMIC_SEQ_CST); return 0; }
int xrr_cdjview_lent(void) { return G(t_lent) != NULL; }
void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue c[2][VIS_MAX_CUES]) { (void)s; (void)c; memset(v, 0, sizeof *v); }
int vis_draw(const struct vis_state *s, struct vis_canvas *c) { (void)c; if (s->clip) { S(t_px, s->clip[200 * 400 + 200]); __atomic_add_fetch(&t_frames, 1, __ATOMIC_SEQ_CST); } else __atomic_add_fetch(&t_dark, 1, __ATOMIC_SEQ_CST); return 0; }
static int t_openf(const char *p, int how) { char q[260]; if (!strcmp(p, "/proc/meminfo")) { snprintf(q, sizeof q, "%s/meminfo", t_media); p = q; } return open(p, how); }
static void mem(int mb) { char q[260], n[262]; snprintf(q, sizeof q, "%s/meminfo", t_media); snprintf(n, sizeof n, "%s.new", q); FILE *f = fopen(n, "w"); fprintf(f, "MemFree: %d kB\n", mb * 1024); fclose(f); rename(n, q); }
#define open t_openf
#include "../src/mods/decks/xd_file.c"
#undef open
#include "../src/mods/clip/clip.c"
#define g_thread g_roll
static int t_nofilm;                          /* Rickroll asks for its film, and there is none */
static struct film *t_take(int i) { return G(t_nofilm) ? NULL : clip_take(i); }
#define clip_take t_take
#include "../src/mods/clip/clip_roll.c"
#undef clip_take
#undef g_thread

static void *t_view(void *a)
{
    static struct cdjv_state s; const struct cdjv_guest *in = NULL; (void)a;
    while (!G(t_stop)) {
        const struct cdjv_guest *l = G(t_lent); char v[24];
        usleep(5000);
        if (in && in != l) { in->close(); in = NULL; S(t_open, 0); }
        if (G(t_stall) || G(t_elsewhere)) continue;
        if (l) { if (!in) { uint16_t *px = l->open(); in = l; __atomic_add_fetch(&t_opens, 1, __ATOMIC_SEQ_CST); S(t_open, 1); if (!px) continue; } l->draw(&s, xrr_now_ms()); continue; }
        if (!G(t_vj)) { xrr_clip_quiet(); continue; }
        if (!xrr_cfg("vj_picture", v, sizeof v) || strcmp(v, "clip")) { xrr_clip_quiet(); continue; }
        const char *says; const uint32_t *p = xrr_clip_picture(&s, xrr_now_ms(), &says);
        if (p) { S(t_px, p[200 * 400 + 200]); __atomic_add_fetch(&t_frames, 1, __ATOMIC_SEQ_CST); }
        pthread_mutex_lock(&t_mx); snprintf(t_says, sizeof t_says, "%s", p ? "" : says); pthread_mutex_unlock(&t_mx);
        xrr_clip_drawn();
    }
    if (in) in->close();
    return NULL;
}
static int t_heard, t_ran[2], t_back[2];     /* frames from the last sign of life of who shows it: to silence, to all of the music */
static void count(int i)
{
    static uint32_t alive[2]; static int n[2], sounds[2], down[2]; const struct clip_voice *v = clip_voice(i);
    uint32_t a = CV_GET(v->alive);
    if (a != alive[i]) { alive[i] = a; n[i] = 0; } else n[i] += 64;
    if (sounds[i] && !v->gain) S(t_ran[i], n[i]);
    if (down[i] && !v->down) S(t_back[i], n[i]);
    sounds[i] = v->gain; down[i] = v->down;
}
static void *t_audio(void *a)
{
    float b[128]; (void)a;                                             /* the music is the difference of left and right, the film for Rickroll has none */
    while (!G(t_stop)) {
        t_pause(); int first = __atomic_exchange_n(&t_first, 0, __ATOMIC_SEQ_CST);
        for (int i = 0; i < 128; i++) b[i] = i & 1 ? -0.01f : 0.01f;
        void (*mix_)(float *, int) = __atomic_load_n(&t_mix, __ATOMIC_SEQ_CST);
        if (G(t_runs) && mix_) mix_(b, 64);
        count(CLIP_VIEW); count(CLIP_ROLL);
        int same = 1; for (int i = 0; i < 128; i++) same &= b[i] == (i & 1 ? -0.01f : 0.01f);
        float lo = 9, hi = -9; for (int i = 0; i < 128; i += 2) { float l = (b[i] - b[i + 1]) / 0.02f; if (l < lo) lo = l; if (l > hi) hi = l; }
        S(t_left, lo < -0.001f || hi > 1.001f || hi - lo > 0.05f ? -1 : lo > 0.9999f ? 1000 : hi < 1e-5f ? 0 : 1 + (int)(hi * 998));
        if (first && G(t_left) != 1000) __atomic_add_fetch(&t_soon, 1, __ATOMIC_SEQ_CST);
        if (!same) __atomic_add_fetch(&t_heard, 1, __ATOMIC_SEQ_CST);
        __atomic_add_fetch(&t_blocks, 1, __ATOMIC_SEQ_CST);
    }
    return NULL;
}
static pthread_mutex_t t_names = PTHREAD_MUTEX_INITIALIZER;      /* the list of films is written once, at power-on: only a test changes it later */
static void *t_poll(void *a) { (void)a; while (!G(t_stop)) { pthread_mutex_lock(&t_names); xrr_mod_clips.poll(); pthread_mutex_unlock(&t_names); usleep(20000); } return NULL; }

/* ---- the stick ---- */
static void put(const char *name, const uint8_t *p, uint32_t n) { char q[300]; snprintf(q, sizeof q, "%s/usb1/sda/%s", t_media, name); FILE *f = fopen(q, "wb"); fwrite(p, 1, n, f); fclose(f); }
static void film(const char *name, int pictures, int ch, int harm)
{
    uint32_t n = plain_size(pictures, ch ? (uint32_t)pictures * 2205 : 0, ch); uint8_t *p = malloc(n);
    plain_film(p, pictures, 2000, ch); if (harm) p[n / 2] ^= 1; put(name, p, harm == 2 ? n - 9 : n); free(p);
}
#define UNTIL(c, ms) ({ long t_ = h_now(); while (!(c) && h_now() - t_ < (ms)) usleep(3000); (c); })
static int says(const char *t) { pthread_mutex_lock(&t_mx); int r = !strcmp(t_says, t); pthread_mutex_unlock(&t_mx); return r; }
static int key(unsigned id, unsigned ch, unsigned op) { uint8_t b[16] = { 0 }; xrr_onkey_fn f = __atomic_load_n(&t_key, __ATOMIC_SEQ_CST); return f ? f(id, ch, op, b) : 0; }
static int press(unsigned id, unsigned ch) { int a = key(id, ch, 0); usleep(30000); return a + 2 * key(id, ch, 2); }      /* 3 = both kept from the player, 0 = both the player's */
static void still(void) { for (int d = 0; d < 2; d++) { S(t_d[d].plays, 0); S(t_d[d].starts, 0); } S(t_soon, 0); }
static int arm(void) { xrr_roll_set(1); return UNTIL(!strcmp(xrr_roll_text(), "ARMED"), 6000); }
static int done(void) { return UNTIL(!strcmp(xrr_roll_text(), "OFF") && !G(g_roll), 6000); }
static int over(void) { return done() && UNTIL(G(t_left) == 1000, 300) && !G(t_soon); }          /* and the music is all there again, since before the song began */

static void films(void)
{
    CHECK(xrr_clip_count() == 5 && !strcmp(xrr_clip_name(0), "a clip") && !strcmp(xrr_clip_name(4), "short"), "five films, by name; what a Mac leaves and other files are not among them");
    CHECK(!G(g_thread) && !t_mix, "no film wanted: no thread, no way into the sound");
    S(t_vj, 1); usleep(100000); CHECK(!G(g_thread), "VJ View with another picture: still none");
    xrr_cfg_set("vj_picture", "clip");
    CHECK(UNTIL(G(t_frames) > 20, 8000) && says(""), "the picture CLIP: the first film shows");
    { int d = 0; uint32_t was = 0; for (int i = 0; i < 40; i++) { uint32_t p = G(t_px); d += p != was; was = p; usleep(25000); } CHECK(d > 12 && d < 28, "it moves, 20 pictures a second"); }
    CHECK(!G(t_heard) && !t_mix, "without a sound, as nobody asked for it");
    xrr_cfg_set("vj_clip_sound", "on"); CHECK(UNTIL(G(t_heard) > 100, 4000), "vj_clip_sound = on: it is heard");
    { int worst = 0; for (int i = 0; i < 40; i++) { uint32_t p = G(t_px) & 255; int n = (int)clip_picture_at(&g_p[CLIP_VIEW].film->f, cv_place(clip_voice(CLIP_VIEW))), off = 99; for (int k = -3; k <= 3; k++) if (plain_grey((n + k + 40) % 40) == (int)p && abs(k) < abs(off)) off = k; if (abs(off) > worst) worst = abs(off); usleep(30000); }
      printf("     picture and sound are at most %d pictures apart\n", worst); CHECK(worst <= (FEW2 > 1 ? 3 : 2), "the picture that shows is the one that belongs to the sound"); }
    S(t_ran[CLIP_VIEW], 0); S(t_elsewhere, 1); UNTIL(G(t_ran[CLIP_VIEW]), 3000); int ran = G(t_ran[CLIP_VIEW]); S(t_heard, 0); usleep(200000); printf("     silent %d frames after its last sign of life\n", ran);
    CHECK(!G(t_heard) && ran > CV_ALIVE - 256 && ran < CV_ALIVE + CV_FADE + 256, "another screen over it: silent after half a second, counted in frames"); S(t_elsewhere, 0);
    CHECK(UNTIL(G(t_heard) > 20, 2000), "back: it is heard again");
    xrr_cfg_set("vj_picture", "aurora"); usleep(300000); S(t_heard, 0); usleep(200000); CHECK(!G(t_heard) && G(g_p[CLIP_VIEW].film), "the knob goes on: silent, and the film stays in memory");
    xrr_cfg_set("vj_picture", "clip"); xrr_cfg_set("vj_clip", "damaged"); CHECK(UNTIL(says("THIS CLIP IS DAMAGED"), 6000) && log_has("it is damaged: copy it again"), "a damaged film: said in words, and in the log");
    xrr_cfg_set("vj_clip", "half"); CHECK(UNTIL(log_has("it is incomplete: copy it again"), 6000), "half a film: too");
    xrr_cfg_set("vj_clip", "no such"); int f0 = G(t_frames); CHECK(UNTIL(G(t_frames) > f0 + 10, 6000), "a name that is not there: the first one");
    { int left = G(g_p[CLIP_VIEW].users); S(t_vj, 0); CHECK(left <= 1 && UNTIL(!G(g_p[CLIP_VIEW].film) && !G(g_thread), 4000), "VJ View off: its memory is given back and the thread is gone"); }
    S(t_heard, 0); usleep(100000); CHECK(!G(t_heard) && !G(t_runs), "and silent");
    S(t_vj, 1); for (int i = 0; i < 60 / FEW2; i++) { xrr_cfg_set("vj_clip", xrr_clip_name(i % 5)); if (i % 7 == 0) S(t_vj, i & 1); usleep((unsigned)(i * 7919 % 60000)); } S(t_vj, 1);
    xrr_cfg_set("vj_clip", "a clip"); f0 = G(t_frames); CHECK(UNTIL(G(t_frames) > f0 + 10, 8000), "changed and switched as fast as can be: the last one shows");
    S(t_mods, 0); CHECK(UNTIL(!G(g_p[CLIP_VIEW].film), 4000), "All mods off: gone"); S(t_mods, 1); S(t_vj, 0);
    mem(60); S(t_vj, 1); CHECK(UNTIL(says("NO MEMORY FOR THE CLIP"), 4000), "too little memory: said, and the player keeps it"); mem(200); S(t_vj, 0); UNTIL(!G(g_thread), 4000);
}
static void gone(void) { done(); UNTIL(!G(g_p[CLIP_ROLL].film) && G(g_p[CLIP_ROLL].done) < 0, 3000); }      /* armed again within 60 ms the reader keeps the film it has */
static void more_ways(void)
{
    still(); arm(); S(t_d[1].plays, 1); press(RRP_KEY_PLAY, 1); usleep(400000); S(t_d[1].plays, 0); S(t_d[1].id, 23); usleep(200000);
    CHECK(clip_roll_runs() && !G(t_left) && UNTIL(G(t_d[0].starts) == 1, 4000) && over() && !G(t_d[1].starts), "the other deck's song ends meanwhile: the film goes on, then the song starts as always");
    still(); arm(); press(RRP_KEY_PLAY, 1); UNTIL(!G(t_left), 1000); usleep(200000); S(t_back[CLIP_ROLL], 0); S(t_hang, 1); long t0 = h_now(); UNTIL(G(t_back[CLIP_ROLL]), 3000); int after = G(t_back[CLIP_ROLL]);
    printf("     all of the music %d frames after the last sign of life\n", after); CHECK(after > 0 && after <= CLIP_RATE / 2 && UNTIL(G(t_left) == 1000, 20), "our thread hangs: the music is back within half a second, counted in frames");
    t0 += 1100; UNTIL(h_now() > t0, 2000); CHECK(!press(RRP_KEY_PLAY, 1), "and after a second PLAY is the player's"); S(t_d[0].plays, 1); S(t_hang, 0);
    CHECK(over() && !G(t_d[0].starts) && log_has("the deck plays already"), "it goes on after all: it sees the song and starts nothing");
    still(); arm(); { S(t_nofilm, 1); int k = press(RRP_KEY_PLAY, 1); CHECK(k == 3 && UNTIL(G(t_d[0].starts) == 1, 500) && over() && log_has("the film is gone"), "the film is gone when PLAY comes: the song at once"); gone(); S(t_nofilm, 0); }
    char q[300]; snprintf(q, sizeof q, "%s/usb1/sda/CLIPS/rickroll.rrclip", t_media);
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(200000); unlink(q); t0 = h_now(); CHECK(UNTIL(G(t_d[0].starts) == 1, 4000) && h_now() - t0 > 1000 && over(), "the stick is pulled out meanwhile: it plays to its end from memory"); gone();
    xrr_roll_set(1); CHECK(UNTIL(xrr_roll_now() == 0, 3000) && clip_roll_says() == ROLL_SAYS_NO && xrr_roll_help(), "and without it, it is not armed, and said"); gone();
    film("CLIPS/rickroll.rrclip", 40, 1, 1); xrr_roll_set(1); CHECK(UNTIL(xrr_roll_now() == 0, 3000) && xrr_roll_help() && strstr(xrr_roll_help(), "Convert it again"), "a damaged one: not armed, and said"); gone();
    film("CLIPS/rickroll.rrclip", 100, 1, 0); still(); arm();
#ifdef __linux__
    { const struct place *p = &g_p[CLIP_ROLL]; int rest = 0; for (uint32_t i = p->io.size - 20000; i < (p->io.size & ~4095u); i++) rest |= p->io.p[i]; CHECK(!rest, "of a longer film the memory of the rest is given back, in whole pages"); }
#endif
    t0 = h_now(); press(RRP_KEY_PLAY, 1); int f0 = G(t_dark); CHECK(UNTIL(G(t_d[0].starts) == 1, 6000) && over(), "a longer film: the song starts all the same"); t0 = h_now() - t0; printf("     after %ld ms of 5000, at most are %d\n", t0 - 700, CLIP_ROLL_MS);
    CHECK(t0 - 700 > 2350 && t0 - 700 < 3100 && G(t_dark) - f0 < 40, "it is cut at its longest, and showed pictures up to there"); gone();
    film("CLIPS/rickroll.rrclip", 30, 0, 0); still(); arm(); press(RRP_KEY_PLAY, 1); { int all = 1; for (int i = 0; i < 200; i++) { all &= G(t_left) == 1000; usleep(3000); } CHECK(all && clip_roll_runs() && UNTIL(G(t_d[0].starts) == 1, 3000) && over(), "a film without sound: the music plays on"); } gone(); film("CLIPS/rickroll.rrclip", 30, 1, 0);
}
static int shifted(unsigned ch) { key(RRP_KEY_SHIFT, ch, 0); int k = press(RRP_KEY_MASTER, 3 - ch); key(RRP_KEY_SHIFT, ch, 2); return k; }
static void shift_key_(void)
{
    still(); usleep(60000); CHECK(!xrr_roll_key_on() && !shifted(1) && !xrr_roll_now(), "SHIFT + MASTER is the player's until rickroll_key is on");
    xrr_cfg_set("rickroll_key", "on"); CHECK(UNTIL(xrr_roll_key_on(), 1000) && !press(RRP_KEY_MASTER, 1) && !press(RRP_KEY_MASTER, 2) && !xrr_roll_now(), "on: MASTER by itself is still the player's");
    CHECK(shifted(1) == 3 && UNTIL(!strcmp(xrr_roll_text(), "ARMED"), 6000) && clip_roll_says() == ROLL_SAYS_ARMED, "SHIFT + MASTER arms it, kept from the player, and the line says so");
    CHECK(shifted(2) == 3 && UNTIL(!clip_roll_says(), 1000) && done() && !press(RRP_KEY_PLAY, 1), "again, on the other side: taken back, PLAY is the player's");
    shifted(1); shifted(1); shifted(1); CHECK(UNTIL(!strcmp(xrr_roll_text(), "ARMED"), 6000), "three times quickly: armed");
    still(); CHECK(press(RRP_KEY_PLAY, 2) == 3 && UNTIL(!G(t_left), 1500) && !G(t_d[1].starts), "it fires with the next PLAY, not before");
    CHECK(shifted(1) == 3 && UNTIL(G(t_d[1].starts) == 1, 400) && over(), "SHIFT + MASTER while it runs: the song at once");
    key(RRP_KEY_SHIFT, 1, 0); int a = key(RRP_KEY_MASTER, 1, 0); key(RRP_KEY_SHIFT, 1, 2); a += 2 * key(RRP_KEY_MASTER, 1, 2); CHECK(a == 3, "SHIFT is let go first: the release is kept too"); xrr_roll_set(0); done();
    a = key(RRP_KEY_MASTER, 1, 0); key(RRP_KEY_SHIFT, 1, 0); a += key(RRP_KEY_MASTER, 1, 2); key(RRP_KEY_SHIFT, 1, 2); CHECK(!a && !xrr_roll_now(), "SHIFT comes after MASTER: both are the player's");
    S(t_pc, 1); CHECK(!shifted(1) && !xrr_roll_now(), "a computer has the keys: its own"); S(t_pc, 0);
    S(t_mods, 0); CHECK(!shifted(1) && !xrr_roll_now(), "All mods off: the player's"); S(t_mods, 1);
    mem(60); CHECK(shifted(1) == 3 && UNTIL(clip_roll_says() == ROLL_SAYS_NO, 2000) && strstr(xrr_roll_help(), "Not enough memory"), "too little memory: not armed, and the line and the menu say so"); mem(200);
    xrr_cfg_set("rickroll_key", "off"); CHECK(UNTIL(!xrr_roll_key_on(), 1000) && !shifted(1) && !xrr_roll_now(), "switched off: the player's again"); UNTIL(!G(g_roll), 1000);
}
/* Test11 on the player: SHIFT + MASTER, then PLAY at once, while the stick was busy with a song: PLAY went to the player */
static void before_the_film(void)
{
    gone(); still(); film("CLIPS/rickroll.rrclip", 60, 1, 0); S(t_slow, 1);
    xrr_cfg_set("rickroll_key", "on"); UNTIL(xrr_roll_key_on(), 1000);
    int k = shifted(1), p = press(RRP_KEY_PLAY, 1); long t0 = h_now();
    CHECK(k == 3 && p == 3 && !G(t_d[0].starts) && !clip_roll_runs(), "PLAY right after SHIFT + MASTER, the film is not read yet: kept, nothing starts");
    S(t_slow, 0); CHECK(UNTIL(clip_roll_runs(), 2400) && !G(t_d[0].starts) && UNTIL(!G(t_left), 1500), "one press is enough: the film comes when it is there"); printf("     after %ld ms\n", h_now() - t0);
    CHECK(UNTIL(G(t_d[0].starts) == 1, 5000) && over() && log_has("its PLAY waited"), "then the song, once");
    /* one PLAY is enough on a deck that plays, too */
    still(); arm(); S(t_d[0].plays, 1); t0 = h_now(); p = press(RRP_KEY_PLAY, 1); CHECK(p == 3 && UNTIL(!G(t_left), 1500) && G(t_d[0].plays), "a deck that plays: kept, the film, and its song runs on underneath");
    CHECK(UNTIL(!clip_roll_runs(), 5000) && !press(RRP_KEY_CUE, 1) && over() && !G(t_d[0].starts) && G(t_d[0].plays) && log_has("the music is back"), "then the music is back, nothing was started or stopped");
    arm(); press(RRP_KEY_PLAY, 1); usleep(300000); p = press(RRP_KEY_PLAY, 1); int again = press(RRP_KEY_PLAY, 1); CHECK(p == 3 && again == 3 && over() && G(t_d[0].plays) && !G(t_d[0].starts), "PLAY again: the music at once, and an eager third does not stop it");
    still(); arm(); S(t_d[0].state, 7); p = press(RRP_KEY_PLAY, 1); usleep(300000); int held = !clip_roll_runs(); S(t_d[0].state, 18); CHECK(p == 3 && held && UNTIL(clip_roll_runs(), 300) && UNTIL(G(t_d[0].starts) == 1, 5000) && over(), "PLAY while its song is still loading: it waits for that, then the film, then the song");
    still(); arm(); S(t_d[0].state, 7); press(RRP_KEY_PLAY, 1); CHECK(UNTIL(log_has("the song is still loading"), 4000) && xrr_roll_now() == 1 && !G(t_d[0].starts), "it never comes: given up, still armed"); S(t_d[0].state, 18);
    S(t_elsewhere, 1); press(RRP_KEY_PLAY, 1); S(t_elsewhere, 0); CHECK(UNTIL(log_has("PLAY is the player's: a list or a message"), 500), "a PLAY that does not fire is in the log, with the reason"); xrr_roll_set(0); done(); gone();
    /* the film does not come in time, or not at all */
    still(); S(t_slow, 1); film("CLIPS/rickroll.rrclip", 1500, 1, 0); shifted(1); press(RRP_KEY_PLAY, 1); t0 = h_now(); CHECK(UNTIL(G(t_d[0].starts) == 1, 4000) && h_now() - t0 > EARLY_MS - 100 && xrr_roll_now() == 1, "a film that takes longer: the song starts after 2.5 seconds, and it stays armed");
    still(); press(RRP_KEY_PLAY, 1); usleep(300000); press(RRP_KEY_PLAY, 1); CHECK(UNTIL(G(t_d[0].starts) == 1, 300), "PLAY again while it waits: the song at once");
    still(); press(RRP_KEY_PLAY, 1); usleep(100000); k = press(RRP_KEY_CUE, 1); usleep(200000); CHECK(!k && !G(t_d[0].starts) && xrr_roll_now() == 1, "CUE while it waits: nothing starts");
    still(); press(RRP_KEY_PLAY, 1); usleep(100000); shifted(1); CHECK(UNTIL(G(t_d[0].starts) == 1, 500) && over(), "SHIFT + MASTER while it waits: the song at once"); gone();
    still(); S(t_slow, 1); film("CLIPS/rickroll.rrclip", 300, 1, 1); shifted(1); press(RRP_KEY_PLAY, 1); S(t_slow, 0); CHECK(UNTIL(G(t_d[0].starts) == 1, 4000) && UNTIL(!xrr_roll_now(), 3000), "the film turns out to be damaged: the song starts");
    done(); gone(); still(); film("CLIPS/rickroll.rrclip", 30, 1, 0); mem(60); shifted(1); p = press(RRP_KEY_PLAY, 1); CHECK((p == 3 || !p) && UNTIL(!xrr_roll_now(), 1000) && (!p || UNTIL(G(t_d[0].starts) == 1, 1000)), "too little memory: a PLAY that was kept starts the song"); mem(200);
    { int n = g_n; pthread_mutex_lock(&t_names); for (int i = 0; i < n; i++) if (g_list[i].name[0] == 'r') g_list[i].name[0] = 'x'; pthread_mutex_unlock(&t_names);
      CHECK(xrr_roll_now() == -2 && UNTIL(!xrr_roll_key_on(), 1000) && !shifted(1) && strstr(xrr_roll_help(), "rickroll.rrclip") && xrr_roll_set(1) == -1, "other films, but no rickroll among them: no Rickroll, the menu says what is missing, SHIFT + MASTER is the player's");
      pthread_mutex_lock(&t_names); for (int i = 0; i < n; i++) if (g_list[i].name[0] == 'x') g_list[i].name[0] = 'r'; pthread_mutex_unlock(&t_names); }
    xrr_cfg_set("rickroll_key", "off"); UNTIL(!xrr_roll_key_on(), 1000); done(); gone(); CHECK(!G(g_p[CLIP_ROLL].film) && !G(g_early), "the key switched off: nothing is left in memory"); still();
}
static void roll(void)
{
    still(); S(t_heard, 0);
    CHECK(xrr_roll_now() == 0 && !strcmp(xrr_roll_text(), "OFF") && !clip_roll_says() && !key(RRP_KEY_PLAY, 1, 0), "Rickroll is off, PLAY is the player's"); key(RRP_KEY_PLAY, 1, 2);
    CHECK(arm() && clip_roll_says() == ROLL_SAYS_ARMED && g_list[g_p[CLIP_ROLL].want].name[0] == 'r', "armed: the line says so, and it takes rickroll.rrclip before all others");
        S(t_d[0].state, 1); CHECK(!press(RRP_KEY_PLAY, 1), "no song on it: the player's"); S(t_d[0].state, 18);
    S(t_elsewhere, 1); CHECK(!press(RRP_KEY_PLAY, 1), "in a list: the player's"); S(t_elsewhere, 0);
    S(t_menu, 1); CHECK(!press(RRP_KEY_PLAY, 1), "in the menu: the player's"); S(t_menu, 0);
    key(RRP_KEY_SHIFT, 1, 0); CHECK(!press(RRP_KEY_PLAY, 1), "SHIFT + PLAY: the player's, or Launch on bar's"); key(RRP_KEY_SHIFT, 1, 2);
    CHECK(!press(RRP_KEY_CUE, 1) && xrr_roll_now() == 1 && !G(t_opens), "CUE too, and it is still armed");
    S(t_d[1].plays, 1);
    long t0 = h_now(); CHECK(press(RRP_KEY_PLAY, 1) == 3, "PLAY on deck 1, deck 2 plays: kept from the player");
    CHECK(UNTIL(G(t_open), 1000) && !G(t_d[0].plays) && clip_roll_runs(), "the film is there, the song waits");
    CHECK(UNTIL(G(t_heard) > 50, 1500) && G(t_d[1].plays) && !G(t_d[1].starts), "it is heard, and deck 2 plays on untouched");
    { int all = 1; for (int i = 0; i < 100; i++) { all &= G(t_left) == 0; usleep(3000); } CHECK(all, "underneath: nothing of the music is left"); }
    CHECK(UNTIL(G(t_d[0].plays), 4000), "then the song starts"); t0 = h_now() - t0; printf("     after %ld ms, the film has 1500\n", t0); CHECK(t0 > 1450 && t0 < 2100 && log_has("ROLL deck 1: it was over"), "when the film is over");
    CHECK(over() && G(t_d[0].starts) == 1 && !G(t_lent) && UNTIL(!G(t_open), 500) && xrr_roll_now() == 0, "once, and it is off again by itself"); usleep(100000); S(t_heard, 0); usleep(100000);
    CHECK(!G(t_heard) && !G(g_p[CLIP_ROLL].film), "silent, and its memory is given back");
    still(); CHECK(!press(RRP_KEY_PLAY, 1) && !G(t_d[0].starts), "the next PLAY is the player's");

    still(); arm(); press(RRP_KEY_PLAY, 2); usleep(300000); int k = press(RRP_KEY_PLAY, 2); CHECK(k == 3 && UNTIL(G(t_d[1].starts) == 1, 300), "a second PLAY: the song at once");
    k = press(RRP_KEY_PLAY, 2); CHECK(k == 3 && over() && G(t_d[1].plays) && G(t_d[1].starts) == 1, "and a third in the same moment does not stop it");
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(300000); key(RRP_KEY_SHIFT, 1, 0); press(RRP_KEY_BACK, 0); key(RRP_KEY_SHIFT, 1, 2); CHECK(UNTIL(G(t_d[0].starts) == 1, 300) && over(), "SHIFT + BACK: the song at once");
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(300000); xrr_cdjview_lend(NULL); CHECK(UNTIL(G(t_d[0].starts) == 1, 500) && over(), "the view takes the picture away: the song");
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(300000); k = press(RRP_KEY_CUE, 1); CHECK(!k && over() && !G(t_d[0].starts), "CUE: it ends, CUE does what it always does, nothing starts");
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(300000); k = press(RRP_KEY_CUE, 2) + press(RRP_KEY_PLAY, 2); CHECK(!k && clip_roll_runs(), "the other deck's keys are the player's, the film goes on"); over();
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(300000); S(t_d[0].id, 99); CHECK(over() && !G(t_d[0].starts), "another song is loaded: it ends, nothing starts"); 
    still(); arm(); S(t_stall, 1); t0 = h_now(); press(RRP_KEY_PLAY, 1); CHECK(UNTIL(G(t_d[0].starts) == 1, 1500) && log_has("no picture"), "no picture comes: the song after less than a second"); S(t_stall, 0); over();
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(400000); S(t_elsewhere, 1); CHECK(UNTIL(G(t_d[0].starts) == 1, 1600), "a warning covers it: the song"); S(t_elsewhere, 0); over();
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(300000); S(t_mods, 0); CHECK(UNTIL(G(t_d[0].starts) == 1, 500) && over(), "All mods off in the middle: the song"); S(t_mods, 1);
    still(); arm(); press(RRP_KEY_PLAY, 1); usleep(300000); S(t_pc, 1); CHECK(UNTIL(G(t_d[0].starts) == 1, 1000) && over(), "a computer takes the keys: the song"); S(t_pc, 0);
    still(); arm(); S(t_dj, 0x6000); press(RRP_KEY_PLAY, 1); CHECK(over() && !G(t_d[0].starts) && log_has("PRESS PLAY"), "the engine is not where it should be: nothing is called, the log and the screen say so"); S(t_dj, 0x5000);
    still(); CHECK(!press(RRP_KEY_PLAY, 1), "and PLAY is the player's again");
    arm(); xrr_roll_set(0); CHECK(over() && !press(RRP_KEY_PLAY, 1) && !clip_roll_says(), "disarmed in the menu: the player's");
    arm(); S(t_mods, 0); CHECK(over() && !press(RRP_KEY_PLAY, 1), "All mods off: disarmed"); S(t_mods, 1); usleep(100000); CHECK(xrr_roll_now() == 0, "and it does not come back with them");
    mem(60); xrr_roll_set(1); CHECK(UNTIL(xrr_roll_now() == 0, 2000) && xrr_roll_help() && clip_roll_says() == ROLL_SAYS_NO, "no memory: not armed, and said"); mem(200);
    t_noview = 1; xrr_roll_set(1); CHECK(UNTIL(xrr_roll_now() == 0, 2000) && log_has("ROLL_REFUSED there is no way to the whole screen"), "no way to the screen: not armed"); t_noview = 0;
    xrr_cfg_set("rickroll", "on"); usleep(200000); CHECK(xrr_roll_now() == 0, "a line in ExtendRR.txt does not arm it");
    more_ways(); shift_key_(); before_the_film();
    /* over VJ View with a film of its own that is heard */
    S(t_vj, 1); xrr_cfg_set("vj_picture", "clip"); xrr_cfg_set("vj_clip_sound", "on"); still(); S(t_heard, 0); UNTIL(G(t_heard) > 50, 5000);
    CHECK(arm() && press(RRP_KEY_PLAY, 1) == 3 && UNTIL(G(t_d[0].starts) == 1, 4000) && done(), "over VJ View's own film: the same"); S(t_heard, 0); CHECK(UNTIL(G(t_heard) > 50, 3000), "and that one is back"); S(t_vj, 0); UNTIL(G(t_left) == 1000, 1000); S(t_soon, 0);
    /* at random */
    for (int i = 0; i < 60 / FEW2; i++) {
        still(); xrr_roll_set(1); usleep((unsigned)(i * 104729 % 400000)); press(RRP_KEY_PLAY, 1 + i % 2); usleep((unsigned)(i * 7919 % 200000));
        if (i % 5 == 0) xrr_roll_set(0); else if (i % 5 == 1) xrr_cdjview_lend(NULL); else if (i % 5 == 2) S(t_d[i % 2].id, (uint32_t)i + 300); else press(RRP_KEY_PLAY, 1 + i % 2);
    }
    xrr_roll_set(0); CHECK(over() && UNTIL(!G(g_p[CLIP_ROLL].film), 4000) && !G(g_p[CLIP_ROLL].users) && UNTIL(!G(t_open), 1000), "60 times at random: everything is given back");
}
int main(int argc, char **argv)
{
    pthread_t th[3]; char q[300]; (void)argv;
    snprintf(t_media, sizeof t_media, "/tmp/rrclip-XXXXXX"); if (!mkdtemp(t_media)) return 1;
    const char *const D[] = { "usb1", "usb1/sda", "usb1/sda/CLIPS" };
    CHECK(!xrr_mod_clips.init() && !xrr_clip_count() && xrr_roll_now() == -2 && strstr(xrr_roll_help(), "CLIPS"), "no stick: nothing, and Rickroll says what is missing");
    for (int i = 0; i < 2; i++) { snprintf(q, sizeof q, "%s/%s", t_media, D[i]); mkdir(q, 0755); }
    put("ExtendRR.txt", (const uint8_t *)"x", 1); CHECK(!xrr_mod_clips.init() && !xrr_clip_count(), "a stick without CLIPS: the same"); xrr_mod_clips.poll(); CHECK(!t_key && !t_mix, "nothing of the player is touched");
    snprintf(q, sizeof q, "%s/%s", t_media, D[2]); mkdir(q, 0755); mem(200);
    film("CLIPS/A Clip.rrclip", 40, 2, 0); film("CLIPS/short.RRCLIP", 20, 0, 0); film("CLIPS/rickroll.rrclip", 30, 1, 0); film("CLIPS/damaged.rrclip", 40, 2, 1); film("CLIPS/half.rrclip", 40, 2, 2); film("CLIPS/._A Clip.rrclip", 3, 0, 0); film("CLIPS/other.mp4", 3, 0, 0); film("CLIPS/.rrclip", 3, 0, 0);
    if (argc > 1) { t_badword = 0x43600; xrr_cfg_set("rickroll_key", "on"); }
    CHECK(!xrr_mod_clips.init(), "the films are looked up");
    pthread_create(&th[0], NULL, t_view, NULL); pthread_create(&th[1], NULL, t_audio, NULL); pthread_create(&th[2], NULL, t_poll, NULL);
    if (argc > 1) { usleep(200000); CHECK(xrr_roll_now() == -2 && !xrr_roll_key_on() && !shifted(1) && !press(RRP_KEY_PLAY, 1) && !t_key && log_has("ROLL_REFUSED 0x43600"), "another player's code: no Rickroll, no key taken"); }
    else { films(); roll(); }
    S(t_stop, 1); for (int i = 0; i < 3; i++) pthread_join(th[i], NULL);
    snprintf(q, sizeof q, "rm -rf '%s'", t_media); if (system(q)) return 1;
    CHECK(G(t_blocks) > 100, "the sound never stopped");
    RESULT();
}
