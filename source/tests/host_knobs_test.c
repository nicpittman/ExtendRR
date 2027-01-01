/* host_knobs_test.c -- ExtendRR: host test of the borrowed knobs: param.c, fxeq.c and riser.c together.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * First the rules one by one: two settings for one knob, no value from a broken event, what a refused module leaves behind.
 * Then everything at once: the player's handler thread turns knobs and switches, the poll thread changes the settings as the
 * MODS menu does, the key thread turns AUX with SHIFT, the menu asks what to say, and the audio thread plays blocks. What
 * the sound must be is checked in every block. See tests/host.h.
 */
#include "../src/mods/riser/riser_dsp.h"         /* before host.h: it looks into floats with the real uint32_t */
#include "host.h"
#include "../src/platform/peek.h"

/* ---- the player ---- */
#define LOAD(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define STORE(x,v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
static int t_att, t_mic, t_next = 5, t_sel = 5;                      /* AUX ATT, the mic's status, Beat FX channel: the next one, and the audio thread's */
static int t_par, t_fx, t_ris, t_mods = 1;                    /* the settings */
static int t_no_bfx, t_bfx;                                          /* the hook on the Beat FX block is refused; operateBeatEffect hooked */
static uintptr_t t_vt = 1;                                           /* vtable word of the panel object */
static unsigned t_sent;
static void *t_dj = &t_dj, *t_mm = &t_mm;
static int  s_sw(void *mi, int sw) { (void)mi; STORE(t_att, sw); return 0; }
static int  s_lvl(void *mi, float v) { (void)mi; (void)v; return 0; }
static int  s_att(void *dj) { (void)dj; return LOAD(t_att); }
static float s_trim(void *dj, int ch) { (void)dj; (void)ch; return 0.3f; }
static void s_par(void *dj, int ch, float v) { (void)dj; if (!(v >= 0 && v <= 1) || ch > 1) abort(); __atomic_add_fetch(&t_sent, 1, __ATOMIC_RELAXED); }
static int  s_valid(void *dj, int ch) { (void)dj; (void)ch; return LOAD(t_mic); }
static int  s_enable(void *mi, uint32_t m) { (void)mi; STORE(t_mic, (int)m); return 0; }
static int  s_mic(void *mi, uint32_t v) { (void)mi; (void)v; return 0; }
static void s_exec(void *self, const float *in, float *out, int n) { (void)self; memcpy(out, in, (size_t)n * 8); }
static int  s_sel(void *dj) { (void)dj; return LOAD(t_next); }
/* callFunctionOnMessageThread: the handler thread does it, the caller waits */
static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t t_cv = PTHREAD_COND_INITIALIZER;
static void *(*t_fn)(void *); static void *t_arg; static int t_threads; static pthread_t t_handler;
static void *s_onmsg(void *mm, void *(*fn)(void *), void *arg)
{
    (void)mm;
    if (!LOAD(t_threads) || pthread_equal(pthread_self(), t_handler)) return fn(arg);
    pthread_mutex_lock(&t_mx); t_fn = fn; t_arg = arg; while (t_fn) pthread_cond_wait(&t_cv, &t_mx); pthread_mutex_unlock(&t_mx);
    return NULL;
}
static void t_serve(void) { pthread_mutex_lock(&t_mx); if (t_fn) { t_fn(t_arg); t_fn = NULL; pthread_cond_signal(&t_cv); } pthread_mutex_unlock(&t_mx); }

/* ---- the core ---- */
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int d)
{
    return !strcmp(k, "parameter") ? LOAD(t_par) : !strcmp(k, "fxeq") ? LOAD(t_fx) : !strcmp(k, "riser") ? LOAD(t_ris) : d;
}
int xrr_mods_on(void) { return LOAD(t_mods); }
void *xrr_dj(void) { return t_dj; }
static int (*u_sw)(void *, int); static int (*u_lvl)(void *, float); static int (*u_en)(void *, uint32_t), (*u_hi)(void *, uint32_t), (*u_lo)(void *, uint32_t);
static void (*u_inj)(float *, int);
#undef MSI_VPTR
#define MSI_VPTR 1
int xrr_patch_all(const xrr_patch *p, int n)
{
    for (int i = 0; i < n; i++) switch (p[i].slot) {
        case MSI_SLOT_AUXSW:   u_sw = (int (*)(void *, int))p[i].fn; break;
        case MSI_SLOT_AUXLVL:  u_lvl = (int (*)(void *, float))p[i].fn; break;
        case MIC_SLOT_ENABLE:  u_en = (int (*)(void *, uint32_t))p[i].fn; break;
        case MIC_SLOT_EQHI:    u_hi = (int (*)(void *, uint32_t))p[i].fn; break;
        case MIC_SLOT_EQLOW:   u_lo = (int (*)(void *, uint32_t))p[i].fn; break;
    }
    return 0;
}
int xrr_bfx_install(void) { t_bfx = !t_no_bfx; return 0; }
int xrr_bfx_op_hooked(void) { return t_bfx; }
int xrr_bfx_channel(void) { return t_sel; }
void xrr_bfx_set_inject(void (*f)(float *, int)) { STORE(u_inj, f); }
void xrr_bfx_set_eq(xrr_bfx_eq_fn f) { (void)f; }
int xrr_bfx_dry(float *d, int n) { (void)d; (void)n; return -1; }
int rrp_peek(uintptr_t a, void *o, size_t n) { (void)a; (void)n; *(uintptr_t *)o = 0; return -1; }

#undef MSI_ORIG_AUXSW
#undef MSI_ORIG_AUXLVL
#undef A_DJ_GETAUXATT
#undef A_DJ_GETDTRIM
#undef A_DJ_SETCFXPARAM
#undef DJIF_GETVALID
#undef A_DJ_GETBFXSEL
#undef DJIF_CELL
#undef DJIF_GETEQ
#undef MIC_ORIG_ENABLE
#undef MIC_ORIG_EQHI
#undef MIC_ORIG_EQLOW
#undef A_MM_INSTANCE
#undef A_MM_CALLONMSG
#define MSI_ORIG_AUXSW   s_sw
#define MSI_ORIG_AUXLVL  s_lvl
#define A_DJ_GETAUXATT   s_att
#define A_DJ_GETDTRIM    s_trim
#define A_DJ_SETCFXPARAM s_par
#define DJIF_GETVALID    s_valid
#define DJIF_GETEQ       s_exec
#define MIC_ORIG_ENABLE  s_enable
#define MIC_ORIG_EQHI    s_mic
#define MIC_ORIG_EQLOW   s_mic
#define A_MM_INSTANCE    &t_mm
#define A_MM_CALLONMSG   s_onmsg
static uintptr_t t_nodj;
#define DJIF_CELL        &t_nodj

/* ---- the three modules; where two have the same name for something, each gets its own ---- */
#define g_on param_on
#define g_pick param_pick
#define g_row param_row
#define g_use param_use_now
#define g_why param_whyw
#define g_amount param_amt
#define ours param_ours
#define whose param_whose
#define NOBODY PARAM_NOBODY
#include "ask_here.h"
#include "../src/mods/param/param.c"
#undef g_on
#undef g_pick
#undef g_row
#undef g_use
#undef g_why
#undef g_amount
#undef ours
#undef whose
#undef NOBODY
#undef GET
#undef SET
#undef logmsg
#define g_fc fxeq_fc
#define g_blocks fxeq_blocks
#define g_full fxeq_full
#define g_odd fxeq_odd
#include "../src/mods/fxeq/fxeq.c"
#undef g_fc
#undef g_blocks
#undef g_full
#undef g_odd
#undef GET
#undef SET
#define g_pick riser_pick
#undef A_DJ_GETBFXSEL
#undef GETBFXSEL_W2
#undef GETBFXSEL_W3
#define A_DJ_GETBFXSEL ((uintptr_t)s_sel)
#define GETBFXSEL_W2   U32(s_sel, 8)              /* the check of its code words finds what is there */
#define GETBFXSEL_W3   U32(s_sel, 12)
#include "../src/mods/riser/riser.c"

/* ---- helpers ---- */
#define N 64
static char t_word[32]; static int t_words, t_hears = 1, t_page;
void xrr_say(const char *t) { if (!LOAD(t_threads)) snprintf(t_word, sizeof t_word, "%s", t); __atomic_add_fetch(&t_words, 1, __ATOMIC_RELAXED); }
int xrr_cfx_hears(void) { return LOAD(t_hears); }
int xrr_fxpage_up(void) { return t_page; }
static const xrr_module *const M[] = { &xrr_mod_param, &xrr_mod_fxeq, &xrr_mod_riser };
enum { NM = sizeof M / sizeof *M };
static void aux(float v) { u_lvl(&t_vt, v); }
static void bits(int (*h)(void *, uint32_t), float v) { unsigned b; memcpy(&b, &v, 4); h(&t_vt, b); }
static void hi(float v) { bits(u_hi, v); }
static void lo(float v) { bits(u_lo, v); }
static long t_ph;
static void tone(float *b) { for (int i = 0; i < N; i++) b[2 * i] = b[2 * i + 1] = 0.25f * sinf(6.2831853f * 1000 * (t_ph++) / 44100.0f); }
/* one block of the Beat FX channel: 1 = it was changed, 0 = bit for bit; -1 = not a number, or too loud */
static int play(void)
{
    static float bfx[2 * N], was[2 * N]; int r = 0;
    tone(bfx); memcpy(was, bfx, sizeof was);
    void (*f)(float *, int) = LOAD(u_inj); if (f) f(bfx, N);
    for (int i = 0; i < 2 * N; i++) if (!(fabsf(bfx[i]) <= 1.0f)) return -1;
    if (memcmp(bfx, was, sizeof bfx)) r = 1;
    t_sel = LOAD(t_next);                                            /* the player hands the switch over at the end of a block */
    return r;
}
static int plays(int n) { int r = 0; while (n--) { int x = play(); if (x < 0) return -1; r |= x; } return r; }
static void set(int *key, int v) { STORE(*key, v); for (int i = 0; i < NM; i++) M[i]->live(0); }
static void init_all(void) { for (int i = 0; i < NM; i++) M[i]->init(); for (int i = 0; i < NM; i++) M[i]->poll(); }

/* A fresh process for each case that ends another way: the modules start once per power-on. 7 = as it must be; a crash is something else */
#include <sys/wait.h>
static int child(int (*f)(void)) { fflush(stdout); pid_t p = fork(); if (!p) _exit(f()); int st = 0; waitpid(p, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : 99; }
static int c_no_block_hook(void)
{
    t_fx = t_ris = 1; t_no_bfx = 1; init_all(); u_en(&t_vt, 0); hi(0.5f); hi(1.0f); int l, h, o;
    return 7 * (!xrr_riser_there() && !u_inj && xrr_fxeq_info(&l, &h, &o) == 0 && h == 6000 && l == 0);
}
static int c_nothing_on(void) { init_all(); return 7 * (!u_sw && !u_lvl && !u_en && !u_hi && !u_inj && !xrr_param_there() && !xrr_riser_there()); }

/* ---- everything at once ---- */
static int t_stop; static unsigned t_bad, t_wash, t_plain;
static unsigned rnd(unsigned *s) { return *s = *s * 1103515245u + 12345u, *s >> 12; }
static float turn(unsigned *s) { static const float odd[] = { NAN, INFINITY, -1.0f, 2.0f, 0.5f, 0.0f, 1.0f }; unsigned r = rnd(s) % 16; return r < 7 ? odd[r] : (float)(rnd(s) % 1001) / 1000.0f; }
static void *th_handler(void *a)
{
    unsigned s = 1; (void)a;
    while (!LOAD(t_stop)) {
        t_serve();
        switch (rnd(&s) % 8) {
        case 0: u_sw(&t_vt, rnd(&s) % 4 == 0); break;
        case 1: u_en(&t_vt, rnd(&s) % 4 == 0 ? 1 + rnd(&s) % 2 : 0); break;
        case 2: STORE(t_next, rnd(&s) % 2 ? 5 : rnd(&s) % 6); break;
        case 3: case 4: aux(turn(&s)); break;
        case 5: lo(turn(&s)); break;
        default: hi(turn(&s)); break;
        }
        usleep(rnd(&s) % 300);
    }
    for (int i = 0; i < 200; i++) { t_serve(); usleep(1000); }       /* somebody may still wait for us */
    return NULL;
}
static void *th_poll(void *a)
{
    unsigned s = 2; int *const K[] = { &t_par, &t_fx, &t_ris, &t_mods, &t_mods }; (void)a;
    while (!LOAD(t_stop)) { set(K[rnd(&s) % 5], rnd(&s) % 3 != 0); if (rnd(&s) % 4 == 0) xrr_fxeq_lend(rnd(&s) % 2); for (int i = 0; i < NM; i++) M[i]->poll(); usleep(rnd(&s) % 900); }
    return NULL;
}
static void *th_keys(void *a) { unsigned s = 3; (void)a; while (!LOAD(t_stop)) { xrr_param_away(); usleep(rnd(&s) % 2000); } return NULL; }
static void *th_menu(void *a)
{
    (void)a;
    while (!LOAD(t_stop)) {
        float k; int x, y, z;
        xrr_param_info(&k, &x, &y, &z); xrr_fxeq_info(&x, &y, &z);
        if (xrr_param_why() > KNOB_AWAY || xrr_fxeq_why() > FXEQ_DECK3 || xrr_riser_why() > RISER_CENTRE_ONCE) __atomic_add_fetch(&t_bad, 1, __ATOMIC_RELAXED);
        usleep(200);
    }
    return NULL;
}
static void *th_audio(void *a)
{
    (void)a; static float in[2 * N], out[2 * N]; static char obj[8];
    while (!LOAD(t_stop)) {
        int sel = t_sel, r = play();
        if (r < 0 || (sel != 5 && r)) __atomic_add_fetch(&t_bad, 1, __ATOMIC_RELAXED);
        if (r > 0) t_wash++;
        if (!r) t_plain++;
        float p = xrr_param_amount(); if (!(p >= -1 && p <= 1)) __atomic_add_fetch(&t_bad, 1, __ATOMIC_RELAXED);
        for (int i = 0; i < 2 * N; i++) out[i] = 0.1f;
        xrr_fxeq_apply(obj, 48000.f, in, out, N);
        for (int i = 0; i < 2 * N; i++) if (!(fabsf(out[i]) < 4)) { __atomic_add_fetch(&t_bad, 1, __ATOMIC_RELAXED); break; }
        usleep(100);
    }
    return NULL;
}

int main(void)
{
    CHECK(child(c_nothing_on) == 7, "N1 all three off at power-on: no hook at all");
    CHECK(child(c_no_block_hook) == 7, "N3 fxeq and riser on, no hook on the Beat FX block: riser refused, the knobs are FX EQ's");

    t_par = t_fx = t_ris = 1; init_all(); u_en(&t_vt, 0); u_sw(&t_vt, 0);
    CHECK(log_has("FXEQ_BOTH") == 1 && xrr_param_why() == KNOB_CENTRE_ONCE && xrr_fxeq_why() == -1 && xrr_riser_why() == RISER_CENTRE_ONCE,
          "N4 two settings for one knob: the riser has it, the log says so, once");
    aux(0.0f); hi(1.0f); int a = plays(300); aux(0.5f); hi(0.5f); plays(2); aux(0.0f); hi(1.0f); lo(1.0f); plays(2000); int b = play();      /* MIC EQ LOW: the riser's volume */
    CHECK(a == 0 && b == 1 && xrr_param_amount() == -1.0f && xrr_riser_why() == RISER_WORKS && xrr_param_why() == KNOB_WORKS, "N5 from the centre on: PARAMETER follows its knob, noise into the master");
    float am = xrr_param_amount(); float odd[] = { NAN, INFINITY, -INFINITY, -0.1f, 1.1f };
    for (int i = 0; i < 5; i++) { aux(odd[i]); hi(odd[i]); lo(odd[i]); plays(3); }
    CHECK(xrr_param_amount() == am && plays(20) == 1, "N6 NaN, infinity, below 0, above 1 from a knob: nothing changes");
    STORE(t_next, 1); play(); a = plays(30); STORE(t_next, 5); play(); b = plays(100);
    CHECK(!a && !b && xrr_riser_why() == RISER_CENTRE_ONCE, "N7 Beat FX to a deck: the block after the hand-over is left alone, and so is the master later");
    hi(0.5f); play(); hi(1.0f); plays(100); u_en(&t_vt, 1); int c = 0; while (play() > 0) if (++c > 100) break; u_en(&t_vt, 0); b = plays(100);
    printf("     mic on: %d blocks of 64 (%.1f ms)\n", c, c * 64 / 44.1);
    CHECK(c <= 15 && !b, "N8 MIC on: out within 22 ms, MIC off again: nothing by itself");
    set(&t_par, 0); a = xrr_param_why() == -1 && xrr_param_amount() == 0.0f; aux(0.3f); set(&t_par, 1);
    CHECK(a && xrr_param_why() == KNOB_CENTRE_ONCE && xrr_param_amount() == 0.0f, "N9 PARAMETER off and on again: neutral until the knob has been in the centre");
    aux(0.5f); aux(0.9f); float p = xrr_param_amount(); xrr_param_away(); xrr_param_why(); M[0]->poll();
    CHECK(p > 0.7f && xrr_param_amount() == p && xrr_param_why() == KNOB_AWAY, "N10 SHIFT + AUX: the amount stays, and the menu can say why the knob does nothing");
    aux(0.2f); aux(0.95f); CHECK(xrr_param_why() == KNOB_WORKS && xrr_param_amount() > p, "N11 it comes by its old place: it works again");

    /* what the knob does, in a word on the screen */
    #define SAYS(W) (!strcmp(t_word, W))
    int was; aux(0.0f); a = SAYS("PARAM -100"); aux(1.0f); CHECK(a && SAYS("PARAM +100"), "N19 turned with a Color FX on: the amount is on the screen");
    STORE(t_hears, CFX_HEARS_NOT_PITCH); aux(0.9f); a = SAYS("NOT FOR PITCH"); STORE(t_hears, CFX_HEARS_NOT_NOISE); aux(0.8f); b = SAYS("NOT FOR NOISE"); STORE(t_hears, CFX_HEARS_NO_FX); aux(0.7f);
    CHECK(a && b && SAYS("NO COLOR FX"), "N20 the player's Pitch and Noise have no PARAMETER, and without a Color FX there is nothing to change: it says so");
    STORE(t_hears, CFX_HEARS); xrr_param_away(); xrr_param_why(); M[0]->poll(); aux(0.05f); a = SAYS("TURN AUX BACK"); aux(0.7f); aux(0.95f); CHECK(a && !strncmp(t_word, "PARAM +", 7), "N21 after SHIFT + AUX it asks for its old place, then the amount again");
    char w[32]; t_page = 1; was = t_words; aux(0.0f); CHECK(t_words == was && xrr_param_said(w, sizeof w) && !strcmp(w, "PARAM -100"), "N22 the FX page is up: no word over it, the page writes it itself"); t_page = 0;
    usleep(1600 * 1000); was = t_words; a = !xrr_param_said(w, sizeof w); aux(0.01f); aux(0.0f); b = t_words == was; aux(0.5f); CHECK(a && b && t_words > was && SAYS("PARAM 0"), "N23 at rest it says nothing, nor when it only trembles; turned to the centre: PARAM 0");
    usleep(1600 * 1000); u_sw(&t_vt, 1); was = t_words; aux(0.2f); aux(0.9f); CHECK(t_words == was && !xrr_param_said(w, sizeof w), "N24 AUX switch on: the knob is the player's again, no word"); u_sw(&t_vt, 0); aux(0.5f); aux(0.9f);

    STORE(t_threads, 1);
    pthread_t t[5]; void *(*const F[])(void *) = { th_handler, th_poll, th_keys, th_menu, th_audio };
    for (int i = 0; i < 5; i++) { pthread_create(&t[i], NULL, F[i], NULL); if (!i) t_handler = t[0]; }
    sleep(6); STORE(t_stop, 1);
    for (int i = 4; i >= 0; i--) pthread_join(t[i], NULL);
    STORE(t_threads, 0);
    printf("     %u blocks with noise, %u plain, %u values to the stock Color FX\n", t_wash, t_plain, t_sent);
    CHECK(!t_bad && t_wash > 20 && t_plain > 200, "N12 6 s of everything at once: no noise in a block that is not the master's, no value that is none, no unknown state");
    xrr_fxeq_lend(0); STORE(t_next, 5); STORE(t_mods, 1); t_par = t_fx = t_ris = 0; for (int i = 0; i < NM; i++) M[i]->live(0);
    u_en(&t_vt, 0); u_sw(&t_vt, 0); plays(200); aux(0.5f); hi(0.5f); aux(0.0f); hi(1.0f);
    CHECK(plays(100) == 0 && xrr_param_amount() == 0.0f, "N13 then all three off: every block bit for bit");

    int l, h, off; xrr_mic_knob k;
    #define EQ_IS(L, H) (xrr_fxeq_info(&l, &h, &off), l == (L) && h == (H))
    set(&t_fx, 1); hi(0.5f); lo(0.5f); hi(1.0f); CHECK(EQ_IS(0, 6000) && xrr_fxeq_why() == FXEQ_WORKS, "N14 FX EQ has the knobs: highs up");
    xrr_fxeq_lend(1); was = EQ_IS(0, 0); lo(0.0f); hi(0.0f); hi(1.0f);
    CHECK(was && EQ_IS(0, 0) && xrr_fxeq_info(&l, &h, &off) == -1 && off && xrr_fxeq_why() == FXEQ_DECK3 && !xrr_mic_knob_get(0, &k) && k.v == 0.0f && !k.riser, "N15 deck 3 is on: the knobs are its own, FX EQ is flat whatever they do, and the menu can say so");
    xrr_fxeq_lend(0); lo(0.3f); CHECK(EQ_IS(0, 0) && xrr_fxeq_why() == FXEQ_CENTRE_ONCE, "N16 deck 3 is off: nothing jumps, both knobs to the centre once");
    lo(0.5f); hi(0.5f); hi(1.0f); CHECK(EQ_IS(0, 6000) && xrr_fxeq_why() == FXEQ_WORKS, "N17 then FX EQ has them as before");
    xrr_fxeq_lend(1); set(&t_ris, 1); CHECK(!xrr_mic_knob_get(1, &k) && k.riser && xrr_fxeq_why() == -1, "N18 the riser is stronger than deck 3"); xrr_fxeq_lend(2); CHECK(!xrr_mic_knob_get(1, &k) && !k.riser && xrr_fxeq_lent() == 2 && !xrr_mic_knobs_in(), "N18 but not while they are its volume: then the riser waits"); xrr_fxeq_lend(1); CHECK(!xrr_mic_knob_get(1, &k) && k.riser, "N18 and has them again afterwards"); set(&t_ris, 0); xrr_fxeq_lend(0);
    RESULT();
}
