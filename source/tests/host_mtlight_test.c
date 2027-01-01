/* host_mtlight_test.c -- ExtendRR: Light Master Tempo (src/mods/mtlight): its sums against the plain ones, and when it may do the player's work.
 *   from source/: HOST_ONLY=1 HOST_TESTS="mtlight" sh tools/test_host.sh
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The plain sums below are written from what rr108.h says about the player's objects, one number at a time in the player's order. They stand in for the
 * player's functions here. That these ARE what the player's functions do was compared in the emulator with the player's own program, which is not in
 * this repository. The filters' numbers here are made up: a mistake in the order of the sums shows with any numbers.
 */
#define HOST_U32
#include "host.h"
#include "../src/mods/mtlight/mtl_dsp.h"

/* ---- the plain sums ---- */
static int t_bit;                                /* 1 = the "player" rounds one number another way */
static void plain_ds(void *self, int n, const mtl_pair *in, unsigned long *count, mtl_pair *out)
{
    extern int r_ds(float *, int *, int, const mtl_pair *, mtl_pair *);
    *count = (unsigned long)r_ds(self, self, n, in, out);
}
#include "../src/abi/rr108.h"
#define O_N_ 5
int r_ds(float *s, int *w, int n, const mtl_pair *in, mtl_pair *out)
{
    const int kept = w[MTL_DS_KEPT], made = (kept + n) / 8, left = (kept + n) % 8;
    for (int j = 0; j < made; j++) s[MTL_DS_OUT_L + j] = s[MTL_DS_OUT_R + j] = 0;
    for (int i = 0; i < made * 8; i++) {
        s[MTL_DS_L + w[MTL_DS_POS]] = i < kept ? s[MTL_DS_KEEP_L + i] : in[i - kept][0]; s[MTL_DS_R + w[MTL_DS_POS]] = i < kept ? s[MTL_DS_KEEP_R + i] : in[i - kept][1];
        for (int t = 0; t < 14; t++) {
            const float h = s[MTL_DS_H + w[MTL_DS_PHASE] + 8 * t]; const int at = (w[MTL_DS_POS] + 8 * t) % MTL_DS_RING;
            volatile float a = h * s[MTL_DS_L + at], b = h * s[MTL_DS_R + at];
            s[MTL_DS_OUT_L + i / 8] += a; s[MTL_DS_OUT_R + i / 8] += b;
        }
        w[MTL_DS_POS] = (w[MTL_DS_POS] + MTL_DS_RING - 1) % MTL_DS_RING; w[MTL_DS_PHASE] = (w[MTL_DS_PHASE] + 7) % 8;
    }
    int give = made - w[MTL_DS_SKIP];
    for (int k = 0; k < give; k++) { out[k][0] = s[MTL_DS_OUT_L + w[MTL_DS_SKIP] + k]; out[k][1] = s[MTL_DS_OUT_R + w[MTL_DS_SKIP] + k]; }
    w[MTL_DS_SKIP] = give < 0 ? -give : 0;
    for (int i = 0; i < left; i++) { s[MTL_DS_KEEP_L + i] = in[n - left + i][0]; s[MTL_DS_KEEP_R + i] = in[n - left + i][1]; }
    w[MTL_DS_KEPT] = w[MTL_DS_LEFT] = left;
    return give < 0 ? 0 : give;
}
static void r_up(float *s, int *w, int n, const mtl_pair *in)
{
    for (int i = 0; i < n; i++) {
        if (!w[MTL_UP_PHASE]) { s[MTL_UP_L + w[MTL_UP_POS]] = in[i / 8][0]; s[MTL_UP_R + w[MTL_UP_POS]] = in[i / 8][1]; }
        volatile float l = 0, r = 0;
        for (int t = 0; t < 14; t++) {
            const float h = s[MTL_UP_H + w[MTL_UP_PHASE] + 8 * t]; const int at = (w[MTL_UP_POS] + t) % 14;
            volatile float a = h * s[MTL_UP_L + at], b = h * s[MTL_UP_R + at]; l += a; r += b;
        }
        s[MTL_UP_OUT_L + i] = l; s[MTL_UP_OUT_R + i] = r;
        if (++w[MTL_UP_PHASE] == 8) { w[MTL_UP_PHASE] = 0; w[MTL_UP_POS] = (w[MTL_UP_POS] + 13) % 14; }
    }
}
static void plain_os(void *self, int n, mtl_pair *out)
{
    float *s = self; r_up(s, self, n, (const mtl_pair *)out);
    for (int i = 0; i < n; i++) { out[i][0] = s[MTL_UP_OUT_L + i]; out[i][1] = s[MTL_UP_OUT_R + i]; }
}
static void plain_hi(void *self, int m, const mtl_pair *in, int fresh, mtl_pair *song, int *count)
{
    float *s = self; int *w = self; const int n = 8 * m;
    for (int i = 0; i < fresh; i++) { s[MTL_HI_L + w[MTL_HI_PUT]] = song[i][0]; s[MTL_HI_R + w[MTL_HI_PUT]] = song[i][1]; w[MTL_HI_PUT] = (w[MTL_HI_PUT] + 1) % MTL_HI_RING; }
    r_up(s, w, n, in);
    const int late = n < w[MTL_HI_WAIT] ? n : w[MTL_HI_WAIT]; w[MTL_HI_GET] = (w[MTL_HI_GET] + late) % MTL_HI_RING; w[MTL_HI_WAIT] -= late;
    const int give = n - w[MTL_HI_SKIP];
    for (int k = 0; k < give; k++) {
        song[k][0] = s[MTL_HI_L + w[MTL_HI_GET]] - s[MTL_UP_OUT_L + w[MTL_HI_SKIP] + k]; song[k][1] = s[MTL_HI_R + w[MTL_HI_GET]] - s[MTL_UP_OUT_R + w[MTL_HI_SKIP] + k];
        w[MTL_HI_GET] = (w[MTL_HI_GET] + 1) % MTL_HI_RING;
    }
    *count = give > 0 ? give : 0; w[MTL_HI_SKIP] = give > 0 ? 0 : -give;
}
static void r_turns(const float *sines, const int *swaps, float *re, float *im, float sign)
{
    for (int i = 0; i < 256; i++) if (swaps[i] > i) { float x = re[i]; re[i] = re[swaps[i]]; re[swaps[i]] = x; x = im[i]; im[i] = im[swaps[i]]; im[swaps[i]] = x; }
    for (int half = 1; half < 256; half *= 2) for (int j = 0; j < half; j++) {
        const float si = sign * sines[j * 128 / half], co = sines[j * 128 / half + 64];
        for (int a = j; a < 256; a += 2 * half) {
            const int b = a + half; volatile float p = re[b] * co, q = im[b] * si, u = im[b] * co, v = re[b] * si; volatile float tr = p + q, ti = u - v;
            re[b] = re[a] - tr; re[a] = re[a] + tr; im[b] = im[a] - ti; im[a] = im[a] + ti;
        }
    }
}
static void plain_lr(void *self, float *re, float *im_l, float *im, float *im_r)
{
    const float *s = self; r_turns(s + MTL_LR_SINES, (const int *)self + MTL_LR_SWAPS, re, im, 1);
    re[0] /= 256; im[0] /= 256; re[128] /= 256; im[128] /= 256; im_l[0] = im_r[0] = im_l[128] = im_r[128] = 0;
    for (int k = 1; k < 128; k++) {
        const float a = re[k], b = re[256 - k], c = im[k], d = im[256 - k];
        re[k] = re[256 - k] = (a + b) * .5f / 256; im[k] = im[256 - k] = (c + d) * .5f / 256;
        im_l[k] = (c - d) * .5f / 256; im_l[256 - k] = -im_l[k]; im_r[k] = (b - a) * .5f / 256; im_r[256 - k] = -im_r[k];
    }
    if (t_bit) { uint32_t x; memcpy(&x, re + 9, 4); x ^= 1; memcpy(re + 9, &x, 4); }
}
struct ft { int n; const int *swaps; const float *sines; };
static int plain_ft(void *self, int n, float *re, float *im) { const struct ft *f = self; (void)n; r_turns(f->sines, f->swaps, re, im, -1); return 0; }

/* ---- objects as the player makes them, with made-up filters ---- */
static void taps(float *h) { for (int i = 0; i < 112; i++) h[i] = (float)(sin(i * .37 + 1) / (8 + i % 23)); }
static void *make_ds(void *o) { float *s = o; int *w = o; memset(o, 0, MTL_DS_WORDS * 4); taps(s + MTL_DS_H); w[MTL_DS_POS] = 111; w[MTL_DS_PHASE] = 7; w[MTL_DS_SKIP] = 6; return o; }
static void *make_os(void *o) { float *s = o; int *w = o; memset(o, 0, MTL_OS_WORDS * 4); taps(s + MTL_UP_H); w[MTL_UP_POS] = 13; return o; }
static void *make_hi(void *o) { int *w = o; memset(o, 0, MTL_HI_WORDS * 4); make_os(o); w[MTL_HI_PUT] = 8; w[MTL_HI_SKIP] = w[MTL_HI_WAIT] = 48; return o; }
static void *make_lr(void *o)
{
    float *s = o; int *w = o; w[0] = 256;
    for (int i = 0; i < 256; i++) { int r = 0; for (int b = 0; b < 8; b++) if (i >> b & 1) r |= 128 >> b; w[MTL_LR_SWAPS + i] = r; }
    for (int i = 0; i < 320; i++) s[MTL_LR_SINES + i] = (float)sin(i * 6.283185307179586 / 256);
    return o;
}

/* ---- the made-up player ---- */
static int t_on, t_mods = 1, t_hooks, t_refuse = -1, t_word_wrong, t_called;      /* t_called: atomic, the worker counts in it too */
 static struct { uint32_t site, callee; void *fn; } t_hook[16];
static void c_ds(void *a, int b, const mtl_pair *c, unsigned long *d, mtl_pair *e) { __atomic_add_fetch(&t_called, 1, __ATOMIC_RELAXED); plain_ds(a, b, c, d, e); }
static void c_hi(void *a, int b, const mtl_pair *c, int d, mtl_pair *e, int *f) { __atomic_add_fetch(&t_called, 1, __ATOMIC_RELAXED); plain_hi(a, b, c, d, e, f); }
static void c_os(void *a, int b, mtl_pair *c) { __atomic_add_fetch(&t_called, 1, __ATOMIC_RELAXED); plain_os(a, b, c); }
static void c_lr(void *a, float *b, float *c, float *d, float *e) { __atomic_add_fetch(&t_called, 1, __ATOMIC_RELAXED); plain_lr(a, b, c, d, e); }
static int c_ft(void *a, int b, float *c, float *d) { __atomic_add_fetch(&t_called, 1, __ATOMIC_RELAXED); return plain_ft(a, b, c, d); }
static void *at(uint32_t a)
{
    return a == A_MTL_DS ? (void *)c_ds : a == A_MTL_HI ? (void *)c_hi : a == A_MTL_OS ? (void *)c_os : a == A_MTL_FFT_LR ? (void *)c_lr : a == A_MTL_FFT ? (void *)c_ft
        : a == A_MTL_DS_CTOR ? (void *)make_ds : a == A_MTL_HI_CTOR ? (void *)make_hi : a == A_MTL_OS_CTOR ? (void *)make_os : a == A_MTL_LR_CTOR ? (void *)make_lr : NULL;
}
static uint32_t word(uint32_t a)
{
    static const struct { uint32_t site, callee; } C[] = { MTL_CALLS };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (a == C[i].site) return (0xeb000000u | (((C[i].callee - a - 8) >> 2) & 0xffffffu)) ^ (t_word_wrong == 2 && i == 4);
    return 0x11111111u ^ (t_word_wrong == 1);
}
int xrr_cfg_on(const char *key, int def) { return strcmp(key, "mtlight") ? def : t_on; }
int xrr_mods_on(void) { return t_mods; }
/* the way from the player's one cell to the objects of decks 1 and 2: made-up numbers, but the last one, which is where a test's object is (its lower half) */
static uint32_t t_obj[O_N_][2]; static int t_other_engine;
int rrp_peek(uint32_t a, void *to, size_t n)
{
    uint32_t v = 0; (void)n;
    if (a == PE_CELL) v = 0x1000; else if (a == 0x1000 + PE_PLAYERS) v = 0x2000; else if (a == 0x2000 || a == 0x2004) v = 0x100000 * (1 + (a - 0x2000) / 4);
    else for (uint32_t d = 0; d < 2; d++) {
        const uint32_t p = 0x100000 * (1 + d), f = 0x10000000 * (1 + d), im = 0x40000000 + 0x100000 * d;
        if (a == p + PLAYER_TSM + TSM_FGPR) v = f; if (a == f) v = FGPR_VPTR + (t_other_engine ? 4 : 0); if (a == f + MTL_FGPR_IMPL) v = im;
        if (a == f + MTL_FGPR_DS) v = t_obj[0][d]; if (a == f + MTL_FGPR_HI) v = t_obj[1][d]; if (a == f + MTL_FGPR_OS) v = t_obj[2][d];
        if (a == im + MTL_IMPL_FFT_LR) v = t_obj[3][d]; if (a == im + MTL_IMPL_FFT) v = t_obj[4][d];
    }
    memcpy(to, &v, 4); return 0;
}
int xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn)
{
    if (t_hooks == t_refuse) return -1;
    t_hook[t_hooks].site = site; t_hook[t_hooks].callee = callee; t_hook[t_hooks++].fn = fn; return 0;
}
#undef MTL_CODE
#define MTL_CODE { 0x1000u, 16, 0x32b84719u }    /* four words 0x11111111 */
#define MTL_PLAYER(type, a) ((type)at(a))
#define MTL_WORD(a) word(a)
#include "../src/mods/mtlight/mtlight.c"

static float t_a[MTL_HI_WORDS], t_b[MTL_HI_WORDS]; static uint32_t t_seed = 5;
static int dice(int n) { t_seed = t_seed * 1664525u + 1013904223u; return (int)((t_seed >> 8) % (unsigned)n); }
static void sound(mtl_pair *x, int n) { for (int i = 0; i < n; i++) for (int c = 0; c < 2; c++) x[i][c] = (float)(dice(65536) - 32768) / 32768.f; }
static mtl_pair t_in[2][4200], t_out[2][4200];

static void sums(void)
{
    int bad = 0, no = 0;
    make_ds(t_a); make_ds(t_b);
    for (int k = 0; k < 400; k++) {
        const int n = k & 1 ? 512 : 8 + dice(MTL_MOST - 8); unsigned long ca = 9, cb = 7; sound(t_in[0], n);
        if (k % 50 == 49) ((int *)t_a)[MTL_DS_SKIP] = ((int *)t_b)[MTL_DS_SKIP] = dice(300);
        plain_ds(t_a, n, t_in[0], &ca, t_out[0]); no += !mtl_ds(t_b, n, t_in[0], &cb, t_out[1]);
        bad += ca != cb || memcmp(t_out[0], t_out[1], ca * 8) || memcmp(t_a, t_b, MTL_DS_WORDS * 4);
    }
    CHECK(!bad && !no, "eight times slower: 400 calls of 8 to 2048 frames, sound and object the same to the bit");
    make_os(t_a); make_os(t_b); bad = no = 0;
    for (int k = 0; k < 300; k++) {
        const int m = k & 1 ? 64 : 1 + dice(MTL_MOST / 8); sound(t_in[0], m); memcpy(t_out[0], t_in[0], (size_t)m * 8); memcpy(t_out[1], t_in[0], (size_t)m * 8);
        plain_os(t_a, 8 * m, t_out[0]); no += !mtl_os(t_b, 8 * m, t_out[1]); bad += memcmp(t_out[0], t_out[1], (size_t)m * 64) || memcmp(t_a, t_b, MTL_OS_WORDS * 4);
    }
    CHECK(!bad && !no, "eight times faster: 300 calls of 1 to 256 frames, the same to the bit");
    make_hi(t_a); make_hi(t_b); bad = no = 0;
    for (int k = 0; k < 400; k++) {
        const int m = k & 1 ? 64 : dice(MTL_MOST / 8 + 1), n = k % 7 ? 8 * m : dice(600); int ca = 3, cb = 4;
        sound(t_in[0], m); sound(t_out[0], MTL_MOST); memcpy(t_out[1], t_out[0], sizeof t_out[0]);
        if (k % 60 == 59) { int *w = (int *)t_a, *v = (int *)t_b; w[MTL_HI_SKIP] = v[MTL_HI_SKIP] = dice(700); w[MTL_HI_WAIT] = v[MTL_HI_WAIT] = dice(700); }
        plain_hi(t_a, m, t_in[0], n, t_out[0], &ca); no += !mtl_hi(t_b, m, t_in[0], n, t_out[1], &cb); bad += ca != cb || memcmp(t_out[0], t_out[1], sizeof t_out[0]) || memcmp(t_a, t_b, MTL_HI_WORDS * 4);
    }
    CHECK(!bad && !no, "what is above: 400 calls, over the end of its ring as well, the same to the bit");
    static float lr[MTL_LR_WORDS], f[2][4][256]; make_lr(lr); struct ft ft = { 256, (const int *)lr + MTL_LR_SWAPS, lr + MTL_LR_SINES }; bad = no = 0;
    CHECK(!mtl_fft_lr(lr, f[0][0], f[0][1], f[0][2], f[0][3]) && !mtl_fft(&ft, -256, f[0][0], f[0][1]), "no transform before there are numbers for it");
    CHECK(!mtl_fft_table(ft.sines, ft.swaps), "the numbers for the transform");
    for (int k = 0; k < 300; k++) {
        for (int i = 0; i < 256; i++) for (int p = 0; p < 4; p++) f[0][p][i] = k == 3 ? 0.f : (float)(dice(65536) - 32768) / (k % 5 ? 32768.f : 3e9f);
        memcpy(f[1], f[0], sizeof f[0]);
        if (k & 1) { plain_lr(lr, f[0][0], f[0][1], f[0][2], f[0][3]); no += !mtl_fft_lr(lr, f[1][0], f[1][1], f[1][2], f[1][3]); }
        else { plain_ft(&ft, -256, f[0][0], f[0][1]); no += !mtl_fft(&ft, -256, f[1][0], f[1][1]); }
        bad += !!memcmp(f[0], f[1], sizeof f[0]);
    }
    CHECK(!bad && !no, "300 transforms, there and back, the same to the bit");
    /* what it does not know it does not touch */
    static float was[MTL_HI_WORDS]; unsigned long c = 77; int d = 78; int *w = (int *)t_b; no = 0;
    make_ds(t_b); w[MTL_DS_POS] = 112; memcpy(was, t_b, sizeof was); no += mtl_ds(t_b, 512, t_in[0], &c, t_out[0]); w[MTL_DS_POS] = 0; no += mtl_ds(t_b, 7, t_in[0], &c, t_out[0]) + mtl_ds(t_b, MTL_MOST + 1, t_in[0], &c, t_out[0]) + mtl_ds(t_b, -512, t_in[0], &c, t_out[0]);
    w[MTL_DS_POS] = 112; bad = !!memcmp(was, t_b, sizeof was);
    make_hi(t_b); w[MTL_UP_PHASE] = 3; memcpy(was, t_b, sizeof was); no += mtl_hi(t_b, 64, t_in[0], 512, t_out[0], &d) + mtl_os(t_b, 512, t_out[0]); w[MTL_UP_PHASE] = 0; no += mtl_os(t_b, 12, t_out[0]) + mtl_hi(t_b, 300, t_in[0], 512, t_out[0], &d) + mtl_hi(t_b, 64, t_in[0], -1, t_out[0], &d);
    w[MTL_UP_PHASE] = 3; bad += !!memcmp(was, t_b, sizeof was); lr[0] = 0; no += mtl_fft_lr(lr, f[0][0], f[0][1], f[0][2], f[0][3]) + mtl_fft(&ft, 256, f[0][0], f[0][1]);
    CHECK(!no && !bad && c == 77 && d == 78, "a call it does not know: refused, and nothing was touched");
}
static void polls(int n) { while (n--) xrr_mod_mtlight.poll(); }
static float t_lr[MTL_LR_WORDS]; static struct ft t_ft;
static void belong(int d) { memset(t_obj, 0, sizeof t_obj); void *o[] = { t_b, t_b, t_b, t_lr, &t_ft }; for (int k = 0; k < 5; k++) t_obj[k][d] = (uint32_t)(uintptr_t)o[k]; }      /* the objects below are deck d + 1's */
static int same_calls(void)                      /* one call through each hook on an object like the player's, against the plain sums */
{
    static float x[2][4][256]; float *const lr = t_lr; int bad = 0, ca = 1, cb = 2; unsigned long la, lb;
    make_lr(lr); t_ft = (struct ft) { 256, (const int *)lr + MTL_LR_SWAPS, lr + MTL_LR_SINES }; sound(t_in[0], 512);
    make_ds(t_a); make_ds(t_b); plain_ds(t_a, 512, t_in[0], &la, t_out[0]); ((fn_ds)t_hook[0].fn)(t_b, 512, t_in[0], &lb, t_out[1]); bad += la != lb || !!memcmp(t_out[0], t_out[1], la * 8);
    make_hi(t_a); make_hi(t_b); sound(t_out[0], 512); memcpy(t_out[1], t_out[0], 4096); plain_hi(t_a, 64, t_in[0], 512, t_out[0], &ca); ((fn_hi)t_hook[1].fn)(t_b, 64, t_in[0], 512, t_out[1], &cb); bad += ca != cb || !!memcmp(t_out[0], t_out[1], 4096);
    make_os(t_a); make_os(t_b); memcpy(t_out[1], t_out[0], 4096); plain_os(t_a, 512, t_out[0]); ((fn_os)t_hook[2].fn)(t_b, 512, t_out[1]); bad += !!memcmp(t_out[0], t_out[1], 4096);
    for (int i = 0; i < 1024; i++) x[0][i / 256][i % 256] = (float)(dice(2000) - 1000) * 1e-3f;
    for (int h = 3; h < 7; h++) { memcpy(x[1], x[0], sizeof x[0]); if (h < 5) { plain_lr(lr, x[0][0], x[0][1], x[0][2], x[0][3]); ((fn_lr)t_hook[h].fn)(lr, x[1][0], x[1][1], x[1][2], x[1][3]); } else { plain_ft(&t_ft, -256, x[0][0], x[0][1]); bad += ((fn_ft)t_hook[h].fn)(&t_ft, -256, x[1][0], x[1][1]); } bad += !!memcmp(x[0], x[1], sizeof x[0]); }
    return !bad;
}
static void again(void) { stop(); free(g_t); g_t = NULL; g_state = g_rounds = g_wait = g_hooked = g_go = 0; g_ours = g_theirs = 0; t_hooks = t_called = t_bit = t_word_wrong = 0; t_refuse = -1; t_on = 0; t_mods = 1; }      /* a new day */

/* a worker in the middle of its calls, while the poll thread switches on and off: its sound stays the plain one */
static int t_stop, t_wrong, t_rounds;
static void *worker(void *x)
{
    static float a[MTL_OS_WORDS]; static mtl_pair in[64], p[512], q[512]; (void)x; make_os(a); uint32_t seed = 9;
    while (!__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE)) {
        for (int i = 0; i < 64; i++) for (int c = 0; c < 2; c++) { seed = seed * 1664525u + 1013904223u; in[i][c] = (float)(int32_t)seed / 2147483648.f; }
        memcpy(p, in, sizeof in); memcpy(q, in, sizeof in); plain_os(a, 512, p); ((fn_os)t_hook[2].fn)(t_b, 512, q); t_wrong += !!memcmp(p, q, sizeof p); __atomic_add_fetch(&t_rounds, 1, __ATOMIC_RELAXED);
    }
    return NULL;
}
static void beside(void)
{
    pthread_t th; make_os(t_b); belong(0); polls(1); pthread_create(&th, NULL, worker, NULL);
    for (int i = 0; i < 40; i++) { xrr_mod_mtlight.live(t_on = 0); usleep(1000); xrr_mod_mtlight.live(t_on = 1); polls(14); usleep(1000); }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(th, NULL); printf("     %d calls beside 40 times off and on, %u of them ours\n", t_rounds, g_ours);
    CHECK(t_rounds > 100 && !t_wrong && g_ours > 0 && g_ours < (unsigned)t_rounds, "switched off and on 40 times beside a worker: each of its calls is the same to the bit");
}

int main(void)
{
    sums();
    const xrr_module *m = &xrr_mod_mtlight; static const struct { uint32_t site, callee; } C[] = { MTL_CALLS };
    CHECK(m->init() == 0 && !m->def_on, "it starts, switched off"); polls(500);
    CHECK(!t_hooks && !t_called && !g_t && !h_nlog, "off: nothing is asked, turned, kept or written");
    belong(0); t_on = 1; polls(12); CHECK(!t_hooks && !g_go && t_called == 11 * 6, "on: first it only compares, one round a poll");
    polls(1); int right = t_hooks == 7; for (int i = 0; i < 7; i++) right &= t_hook[i].site == C[i].site && t_hook[i].callee == C[i].callee;
    CHECK(right && g_go == 1, "after 12 rounds without a different bit the seven calls are ours");
    t_called = 0; CHECK(same_calls() && !t_called && g_ours == 7, "through the seven calls: the same to the bit, and the player's functions are not asked");
    ((int *)t_a)[0] = 0; make_os(t_b); ((int *)t_b)[MTL_UP_PHASE] = 2; sound(t_out[0], 512); ((fn_os)t_hook[2].fn)(t_b, 512, t_out[0]); CHECK(t_called == 1 && g_theirs == 1, "a call it does not know goes to the player's function, once");
    belong(1); polls(1); t_called = 0; g_ours = 0; CHECK(same_calls() && !t_called && g_ours == 7, "the same for deck 2");
    memset(t_obj, 0, sizeof t_obj); polls(1); t_called = 0; g_ours = 0; CHECK(g_go && same_calls() && t_called == 7 && !g_ours, "an engine that is not deck 1's or 2's (Deck 3 and 4): the player's functions, all seven");
    belong(0); t_other_engine = 1; polls(1); t_called = 0; CHECK(same_calls() && t_called == 7, "deck 1 with an engine of another kind: the player's functions"); t_other_engine = 0; polls(1);
    t_mods = 0; polls(1); t_called = 0; CHECK(!g_go && same_calls() && t_called == 7, "all mods off: the player's functions again, all seven");
    t_mods = 1; polls(1); CHECK(!g_go, "on again: it compares again"); polls(12); CHECK(g_go && t_hooks == 7, "then it is on, and no call is turned twice");
    m->live(t_on = 0); t_called = 0; CHECK(!g_go && same_calls() && t_called == 7, "switched off: the player's functions at once");
    m->live(t_on = 1); polls(13); t_called = 0; polls(239); CHECK(g_go && !t_called, "on: a minute of quiet"); polls(1); CHECK(g_go && t_called == 6, "then one round more");
    g_ours = 0; beside(); m->live(t_on = 1); polls(13); g_wait = 0;
    t_bit = 1; polls(240); CHECK(!g_go && g_state == -1, "one bit of difference: off"); t_bit = 0; t_on = 0; polls(2); t_on = 1; polls(500); CHECK(!g_go && t_hooks == 7, "and off it stays, whatever is switched");
    again(); t_on = 1; t_bit = 1; polls(20); CHECK(!t_hooks && !g_go && g_state == -1, "different from the first round on: nothing in the player is ever turned");
    again(); t_on = 1; t_word_wrong = 1; polls(20); CHECK(!t_hooks && !t_called && !g_t && g_state == -1, "another program: nothing is called, nothing is turned");
    again(); t_on = 1; t_word_wrong = 2; polls(20); CHECK(!t_hooks && !t_called && g_state == -1, "one call is somebody else's: none is turned");
    again(); t_on = 1; t_refuse = 3; polls(20); CHECK(t_hooks == 3 && !g_go && g_state == -1, "a call cannot be turned: the three before it only go on to the player's functions");
    again();
    RESULT();
}
