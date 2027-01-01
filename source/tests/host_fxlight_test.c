/* host_fxlight_test.c -- ExtendRR: the lights of the COLOR FX buttons after a change by the FX page, and where the COLOR knobs stand
 * (src/mods/beatx/fx_on.c), on the build machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player here keeps a record per channel that its lights are taken from, and makes it new only when it is asked to, as the real one
 * does (rr108.h, MXUPD_CODE). At the end the page's thread and the thread of the lights run at the same time: whatever was chosen last is
 * what the lights show.
 */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "../src/core/xrr.h"
#include "../src/platform/peek.h"

static int done, bad;
static void check(int ok, const char *what) { done++; bad += !ok; printf("%s %s\n", ok ? "PASS" : "FAIL", what); }

/* the player */
static int t_type[2], t_lamp[2], t_asked, t_led = 0, t_logs; static float t_knob[2] = { .5f, .5f }; static uintptr_t t_other;
#define GET(x) __atomic_load_n(&(x), __ATOMIC_RELAXED)
#define SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_RELAXED)
static void t_set(void *dj, int ch, int type) { (void)dj; SET(t_type[ch], type); }
static int t_get(void *dj, int ch) { (void)dj; return GET(t_type[ch]); }
static uint32_t t_color(void *dj, int ch) { uint32_t w; (void)dj; memcpy(&w, &t_knob[ch], 4); return w; }
static void t_update(void *mixer, int ch, int all) { if (!mixer || ch < 1 || ch > 2) abort(); __atomic_add_fetch(&t_asked, 1, __ATOMIC_RELAXED); if (all) SET(t_lamp[ch - 1], GET(t_type[ch - 1])); }
static uintptr_t t_call(uint32_t a)
{
    switch (a) { case A_DJ_SETCFXTYPE: return (uintptr_t)t_set; case A_DJ_GETCFXTYPE: return (uintptr_t)t_get; case A_DJ_GETCFXCOLOR: return (uintptr_t)t_color; case A_MX_UPDCHANNEL: return (uintptr_t)t_update; }
    abort();
}
#undef CALL
#define CALL(T, a) ((T)t_call(a))
/* its code: the known words, or another word at t_other */
static int t_peek(uint32_t a, uint32_t *w, size_t n)
{
    static const struct { uint32_t a, w[4]; } W[] = { CFXTYPE_CODE, CFXCOLOR_CODE, MXUPD_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (W[i].a == a) { memcpy(w, W[i].w, n); if (a == t_other) w[1] ^= 1; return 0; }
    return -1;
}
#define rrp_peek(a, w, n) t_peek(a, w, n)
void *xrr_dj(void) { return t_type; }
void xrr_log(const char *f, ...) { (void)f; __atomic_add_fetch(&t_logs, 1, __ATOMIC_RELAXED); }
static void (*t_before)(void *, int);
int xrr_leds_install(void) { return t_led; }
void xrr_led_around(void (*fn)(void *, int)) { t_before = fn; }
int xrr_cfx_info(int *b, int *n, int *on) { *b = *n = *on = 0; return 0; }
int xrr_cfx_bank_fx(int b, const char **fx) { (void)b; (void)fx; return 0; }
int xrr_cfx_set_bank(int b) { (void)b; return 0; }
/* something that happens right after the thread of the lights has read how many refreshes are to go, once */
static void (*t_gap)(void);
static void t_in_gap(void) { void (*f)(void) = t_gap; if (f) { t_gap = NULL; f(); } }
#define __atomic_load_n(p, o) __extension__ ({ __typeof__(*(p)) v_ = __atomic_load_n(p, o); t_in_gap(); v_; })
#include "../src/mods/beatx/fx_on.c"
#undef __atomic_load_n
static void gap_change(void) { fx_color_set(4); }

static int t_mixer;
static void lights(int n) { for (int i = 0; i < n; i++) if (t_before) { t_before(&t_mixer, 0); t_before(&t_mixer, 1); } }
static int lamps(int type) { return t_lamp[0] == type && t_lamp[1] == type; }

static int t_end; enum { CHANGES = 200000 };
static void *page(void *a) { (void)a; unsigned r = 7; for (int i = 0; i < CHANGES; i++) { r = r * 1664525u + 1013904223u; fx_color_set((int)(r >> 20) % 5); } fx_color_set(3); __atomic_store_n(&t_end, 1, __ATOMIC_RELEASE); return NULL; }
int main(void)
{
    int at;
    t_other = 0x77c78u; check(!fx_color_check() && !t_before && t_logs == 1, "the call that chooses a COLOR FX is not as known: all of it stays the player's, one line says so"); fx_color_set(2); check(!t_type[0] && !fx_color_on(), "   and nothing is chosen");
    t_other = 0x247ae4u; check(fx_color_check() == 1 && !t_before && fx_color_knob(0, &at), "only the lights are not as known: they stay the player's, all else works"); t_logs = 0;
    t_other = 0x77cfcu; check(fx_color_check() == 1 && !fx_color_knob(0, &at) && !at, "only the call for the COLOR knobs is not: the page does not show them"); t_before = NULL;
    t_other = 0; t_led = -1; check(fx_color_check() == 1 && !t_before, "the lights are somebody else's: left alone"); t_led = 0;
    check(fx_color_check() == 1 && t_before, "all as known: all of it is there");
    lights(50); check(!t_asked, "nothing chosen: the player is asked for nothing, however often the lights are refreshed");
    fx_color_set(2); check(fx_color_on() == 2 && lamps(0), "NOISE by the page: it is on, and the lights are still as they were"); lights(1); check(lamps(2), "   with the next refresh its button is the chosen one, on both channels");
    lights(50); check(t_asked == 4, "   asked twice for each channel, then no more"); fx_color_off(); lights(1); check(lamps(0) && !fx_color_on(), "off by the page: none is chosen");
    lights(9); t_asked = 0; t_before(NULL, 0); fx_color_set(1); t_before(NULL, 0); check(!t_asked, "no mixer yet: nothing is asked"); lights(1); check(lamps(1), "   and it is made up for with the first one"); lights(9);
    t_asked = 0; fx_color_set(5); fx_color_set(-1); lights(9); check(!t_asked && fx_color_on() == 1, "a number that is no COLOR FX changes nothing");
    fx_color_set(2); lights(1); t_gap = gap_change; lights(1); int seen = lamps(4) && !t_gap; t_asked = 0; lights(9);
    check(seen && t_asked == 4, "a change while a refresh is counted down: that refresh has it, and its own two are still to come"); fx_color_set(1); lights(9);
    static const struct { float v; int at; } K[] = { { 0.f, -100 }, { .25f, -50 }, { .49f, 0 }, { .5f, 0 }, { .51f, 0 }, { .75f, 50 }, { 1.f, 100 } }; int all = 1;
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) for (int ch = 0; ch < 2; ch++) { t_knob[ch] = K[i].v; all &= fx_color_knob(ch, &at) == 1 && at == K[i].at; }
    check(all, "the COLOR knobs from end to end, and the middle has a little room"); t_knob[0] = 7.f; t_knob[1] = 0.f / 0.f; check(!fx_color_knob(0, &at) && !fx_color_knob(1, &at) && !fx_color_knob(2, &at) && !fx_color_knob(-1, &at), "a place that cannot be is not shown");
    int wrong = 0;
    for (int i = 0; i < 5; i++) {
        pthread_t t; int last; __atomic_store_n(&t_end, 0, __ATOMIC_RELEASE); pthread_create(&t, NULL, page, NULL);
        do { last = __atomic_load_n(&t_end, __ATOMIC_ACQUIRE); lights(1); } while (!last);
        lights(2); wrong += !lamps(3); pthread_join(t, NULL);
    }
    check(!wrong && fx_color_on() == 3, "changes and refreshes on threads of their own, 200,000 at a time: the lights end up on the last one, every time");
    printf("RESULT %s (%d checks, %d failures)\n", bad ? "FAIL" : "ALL_PASS", done, bad);
    return bad != 0;
}
