/* host_samples_test.c -- ExtendRR: the sample pad (src/mods/samples) on the build machine: the voices, the folder, the keys, and all of
 * them at once, with a stick that is a folder and a player that is an array. tools/test_host.sh runs it with the memory checker and once
 * more with the race checker. The sounds are tones made here (lizard_tone.h). The lizard button is in it too: both at once.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <arm_neon.h>                                               /* before host.h, which makes the words of the player as wide as here */
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
#include "../third_party/dr_libs/dr_flac.h"
#include "../src/mods/lizard/lizard_wav.h"
#include "lizard_tone.h"
#include "host.h"
#undef syscall
#define syscall(...) (-1L)

/* ---- the player ---- */
static uintptr_t t_call, t_att[2], t_word[4];
#undef TALKOVER_CALL
#undef A_TALKOVER_ATT
#undef SMP_WORDS
#define TALKOVER_CALL ((uintptr_t)&t_call)
#define A_TALKOVER_ATT ((uintptr_t)t_att)
#define SMP_WORDS { { (uintptr_t)&t_word[0], 0xe5d2300bu }, { (uintptr_t)&t_word[1], 0xe203100fu } }
static struct { pthread_mutex_t mx; int n; char key[40][24], val[40][24]; } t_cfg = { .mx = PTHREAD_MUTEX_INITIALIZER };
int xrr_cfg(const char *k, char *o, size_t n)
{
    int f = 0; pthread_mutex_lock(&t_cfg.mx);
    for (int i = 0; i < t_cfg.n; i++) if (!strcmp(t_cfg.key[i], k)) { snprintf(o, n, "%s", t_cfg.val[i]); f = 1; }
    pthread_mutex_unlock(&t_cfg.mx); return f;
}
int xrr_cfg_set(const char *k, const char *v)
{
    int i = 0; pthread_mutex_lock(&t_cfg.mx);
    while (i < t_cfg.n && strcmp(t_cfg.key[i], k)) i++;
    snprintf(t_cfg.key[i], 24, "%s", k); snprintf(t_cfg.val[i], 24, "%s", v); if (i == t_cfg.n) t_cfg.n++;
    pthread_mutex_unlock(&t_cfg.mx); return 0;
}
int xrr_cfg_on(const char *k, int d) { char v[24]; return xrr_cfg(k, v, sizeof v) ? !strcmp(v, "on") : d; }
static int t_hooks, t_nclaim, t_noclaim, t_pc, t_lent, t_menu_open;
static void (*t_hook)(void *, float *, int); static xrr_onkey_fn t_claims[4];
int xrr_mods_on(void) { return 1; }
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn fn) { if (t_noclaim) return -1; t_claims[t_nclaim++] = fn; return 0; }
#define T_GET(x) __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define T_SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_SEQ_CST)
int rrp_computer_mode(void) { return T_GET(t_pc); }
int xrr_cdjview_lent(void) { return T_GET(t_lent); }
int xrr_page_open(void) { return T_GET(t_menu_open); }
int xrr_box_up(void) { return 0; }
int xrr_arcade_on(void) { return 0; }
static int t_led_polls; void smp_led_poll(void) { t_led_polls++; }
static int t_beat; int smp_beat_ok(void) { return 1; }
int32_t smp_next_beat(void) { return T_GET(t_beat); }
static int t_stems; void sct_state(int d, int *on, unsigned *m, int *b) { (void)d; *on = t_stems; *m = 0; *b = 0; }
static struct { int st; unsigned id; } t_deck[2] = { { 1, 0 }, { 1, 0 } };
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = (uint32_t)T_GET(t_deck[d].st); *kind = 2; *id = T_GET(t_deck[d].id); return 0; }
static uint8_t t_inn[2][256];
int rrp_deck_innards(int d, uint32_t *pl, uint32_t *inn) { *pl = 1; *inn = (uintptr_t)t_inn[d]; return 0; }
static void padmode(int d, int m) { memcpy(t_inn[d] + PI_PADMODE, &m, 4); }
int rrp_peek(uintptr_t a, void *o, size_t n) { memcpy(o, (void *)a, n); return 0; }
static char t_media[200];
const char *rrp_media_root(void) { return t_media; }
static void t_attenuate(void *self, float *lr, int n) { (void)self; (void)lr; (void)n; }
int xrr_inline_hook(uint32_t at, uint32_t w0, uint32_t w1, void *fn, void **orig)
{
    uintptr_t *t = (uintptr_t *)at;
    if (t[0] != w0 || t[1] != w1) { xrr_log("HOOK_REFUSED"); return -1; }
    *orig = (void *)t_attenuate; t[0] = 1; T_SET(t_hooks, t_hooks + 1); T_SET(t_hook, (void (*)(void *, float *, int))fn);
    return 0;
}
void xrr_thread_tag(const char *t, const char *n) { (void)t; (void)n; }
void xrr_thread_background(const char *w) { (void)w; }
int xrr_thread_io_low(void) { return 0; }
int xrr_tele_save(int dir) { (void)dir; return 0; }
#include "../src/mods/decks/xd_int.h"
static uint32_t t_mp3;
#undef XD_MP3_CODE
#define XD_MP3_CODE { (uintptr_t)&t_mp3, 1 }
#include "host_aac.h"
#include "../src/mods/decks/xd_dec.c"
#include "../src/core/xrr_master.c"
#include "../src/mods/menu/savelog.c"
#include "../src/mods/lizard/lizard_decode.c"
#include "../src/mods/lizard/lizard.c"
#undef GET
#undef SET
static int t_thread(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *x) { static int once; return once++ ? 0 : pthread_create(t, a, f, x); }      /* its small thread lives on over each again() */
#define mix smp_mix_block
#define pthread_create t_thread
#define g_in g_smp_in                                               /* xrr_master.c has one of that name */
static int t_panel; int smp_panel_back(void) { return __atomic_exchange_n(&t_panel, 0, __ATOMIC_RELAXED); } void smp_panel_in(void) { } void smp_panel_opens(int d) { (void)d; __atomic_store_n(&t_panel, 1, __ATOMIC_RELAXED); }      /* host_sampler_test.c has the real one */
static int t_c, t_two, t_turned; int xrr_deckc_sign(void) { return T_GET(t_c); } int ctc_on(void) { return T_GET(t_two); } void ctc_page_turn(void) { __atomic_fetch_add(&t_turned, 1, __ATOMIC_SEQ_CST); }      /* whose the left side is; CATCH: there are two pages, and one was turned */
#include "../src/mods/samples/samples.c"
#include "../src/mods/samples/smp_over.c"
#undef pthread_create
#undef g_in
#undef mix
#undef GET
#undef SET
static char t_meminfo[220];
#define SMP_MEMINFO t_meminfo
#include "../src/mods/samples/smp_load.c"

/* ---- the voices alone ---- */
enum { B = 64, N = 6000 };
static int16_t t_pcm[8][2 * N];
static uintptr_t t_ord[8];
static struct smp_mix t_m;
static float t_out[2 * 40000];
static void voices(void) { memset(&t_m, 0, sizeof t_m); for (int p = 0; p < 8; p++) { t_ord[p] = 0; t_m.v[p] = (struct smp_voice){ .pcm = t_pcm[p], .frames = N, .ch = 2, .at = N }; } }
static void say(int p, int what, int in) { t_ord[p] = smp_order(t_ord[p], what, (uintptr_t)in); }
static unsigned t_left; static float t_vol = 1;
static int play(int at, int blocks, float music, int on)            /* into t_out from frame at; returns the frame after it */
{
    for (; blocks--; at += B) { for (int i = 0; i < 2 * B; i++) t_out[2 * at + i] = music; t_left = smp_run(&t_m, t_out + 2 * at, B, t_ord, t_vol, on); }
    return at;
}
static float step(int from, int to) { float m = 0; for (int i = from > 0 ? from : 1; i < to; i++) for (int c = 0; c < 2; c++) m = fmaxf(m, fabsf(t_out[2 * i + c] - t_out[2 * i - 2 + c])); return m; }
static float peak(int from, int to) { float m = 0; for (int i = 2 * from; i < 2 * to; i++) m = fmaxf(m, fabsf(t_out[i])); return m; }
static int first(int from, int to) { for (int i = from; i < to; i++) if (t_out[2 * i] != 0) return i; return -1; }
static void test_voices(void)
{
    for (int p = 0; p < 8; p++) for (int i = 0; i < N; i++) for (int c = 0; c < 2; c++) t_pcm[p][2 * i + c] = (int16_t)(32000 * sin(i * (0.03 + 0.004 * p)));      /* 210 to 410 Hz, from 0 */
    const float ONE = 0.3f * 0.06f * 1.1f;                            /* the steepest one of them, one frame to the next, and a little */
    voices(); int same = 1; for (int k = 0; k < 200; k++) { float b[2 * B], w[2 * B]; for (int i = 0; i < 2 * B; i++) w[i] = b[i] = (float)sin(k * 99 + i) * 1.3f; smp_run(&t_m, b, B, t_ord, 1, 1); same &= !memcmp(b, w, sizeof b); }
    CHECK(same, "S1 nothing asked for: the music bit for bit");
    { struct liz_voice v; float l[2 * B]; int eq = 1; voices(); liz_begin(&v, t_pcm[2], N, 2); say(2, SMP_START, 0);
      for (int k = 0; k < 100; k++) { for (int i = 0; i < 2 * B; i++) l[i] = 0.1f; play(0, 1, 0.1f, 1); liz_run(&v, l, B, 1, 1); for (int i = 0; i < 2 * B; i++) eq &= fabsf(l[i] - t_out[i]) < 1e-6f; }
      CHECK(eq && !t_left, "S2 one sound alone: as the lizard button would play it, and then it is over"); }
    voices(); for (int p = 0; p < 8; p++) say(p, SMP_START, 0); { int e = play(0, 100, 0, 1); printf("  peak %.3f, steepest %.4f (one alone %.4f)\n", peak(0, e), step(0, e), ONE); CHECK(peak(0, e) <= LIZ_TOP && peak(640, 5000) > 0.35f && step(0, e) < 3 * ONE, "S3 eight at once: below full scale, and no crackle"); }
    voices(); for (int p = 0; p < 8; p++) say(p, SMP_START, 0); { int e = play(0, 100, 0.9f, 1), ok = 1; for (int i = 0; i < 2 * e; i++) ok &= t_out[i] <= 0.9f && t_out[i] >= -LIZ_TOP; CHECK(ok, "S4 on top of music that is louder than that: never above the peak it had"); }
    voices(); for (int p = 0; p < 4; p++) say(p, SMP_START, 0); { int e = play(0, 40, 0, 1); for (int p = 0; p < 4; p++) say(p, SMP_STOP, 0); int f = play(e, 3, 0, 1); CHECK(!t_left && step(0, f) < 3 * ONE && t_out[2 * f - 1] == 0, "S5 four stopped at once: silent in 3 ms, without a click"); }
    voices(); say(0, SMP_START, 0); { int e = play(0, 30, 0, 1), n = 0; for (int k = 0; k < 40; k++) { say(0, SMP_START, 0); e = play(e, 1 + k % 5, 0, 1); n += t_left & 1; } CHECK(n == 40 && step(0, e) < 2 * ONE, "S6 pressed again and again while it sounds: it starts again each time, without a click"); }
    for (int p = 0; p < 8; p++) for (int i = 0; i < 2 * N; i++) t_pcm[p][i] = 20000;                  /* no tone: a level, so the start can be seen to the frame */
    voices(); say(1, SMP_START, 1000); { int e = play(0, 14, 0, 1); CHECK(t_left == SMP_WAITS(1), "S7 a start on the beat waits"); e = play(e, 20, 0, 1); CHECK(first(0, e) == 1000 && t_left == 2, "S7b and comes to the frame"); 
      say(1, SMP_START, 777); int g = play(e, 20, 0, 1), at = -1; for (int i = e; i < g; i++) if (at < 0 && t_out[2 * i] == 0) at = i; float mid = t_out[2 * (e + 700)];
      CHECK(t_out[2 * (e + 640)] == t_out[2 * e] && mid > 0 && mid < t_out[2 * e] && t_out[2 * (e + 776)] < 0.01f && t_out[2 * (e + 777)] > 0.15f, "S8 a restart on the beat: it sounds on until 3 ms before it, and starts again to the frame"); (void)at; }
    voices(); say(1, SMP_START, 1000); play(0, 4, 0, 1); say(1, SMP_CANCEL, 0); { int e = play(0, 40, 0, 1); CHECK(first(0, e) < 0 && !t_left, "S9 a start that is called off does not come"); }
    voices(); say(1, SMP_START, 0); play(0, 4, 0, 1); say(1, SMP_START, 3000); play(0, 4, 0, 1); say(1, SMP_CANCEL, 0); play(0, 4, 0, 1); CHECK(t_left == 2, "S10 called off while it sounds: only the restart does not come");
    voices(); say(3, SMP_START, 0); { int e = play(0, 20, 0, 1); e = play(e, 4, 0, 0); CHECK(!t_left && t_out[2 * e - 2] == 0, "S11 switched off while it sounds: silent in 3 ms"); say(3, SMP_START, 0); play(0, 4, 0, 0); CHECK(!t_left && peak(0, 4 * B) == 0, "S12 a press while it is off: nothing"); }
    for (int p = 0; p < 8; p++) for (int i = 0; i < N; i++) for (int c = 0; c < 2; c++) t_pcm[p][2 * i + c] = (int16_t)(32000 * sin(i * (0.03 + 0.004 * p)));
    voices(); say(0, SMP_START, 0); { int e = play(0, 20, 0, 1); for (int k = 0; k < 30; k++) { t_vol = k % 2 ? 1.5f : 0.5f; e = play(e, 2, 0, 1); } t_vol = 1; CHECK(step(0, e) < 2.2f * ONE, "S13 the volume jumps up and down: no click"); }
}

/* ---- the module ---- */
static uint8_t t_file[LIZ_MOST * 4 + 9000];
static void path(char o[320], const char *name) { snprintf(o, 320, "%s/usb1/sda/%s", t_media, name); }
static void put(const char *name, int len) { char p[320]; path(p, name); FILE *f = fopen(p, "wb"); fwrite(t_file, 1, (size_t)len, f); fclose(f); }
static void clean(void) { char c[400]; snprintf(c, sizeof c, "rm -rf %s/usb1/sda/SAMPLES %s/usb1/sda/sample.wav", t_media, t_media); if (system(c)) fails++; }
static void folder(void) { char p[320]; clean(); path(p, "SAMPLES"); mkdir(p, 0755); }
static void smp_test_forget(void)
{
    float b[2 * 64] = { 0 };
    T_SET(g_live, 0); for (int d = 0; d < 2; d++) { T_SET(g_pads[d], 0); T_SET(g_arm[d].st, IDLE); }
    T_SET(g_have, 0); smp_mix_block(b, 64); T_SET(g_smp_in, 0);
}
static void again(void)                                             /* as after power-on */
{
    memset(g_mix, 0, sizeof g_mix); g_orig = NULL; T_SET(g_run, 0); g_in = 0; T_SET(t_hook, NULL); t_nclaim = t_hooks = t_noclaim = 0; t_call = TALKOVER_CALL_W; t_att[0] = TALKOVER_ATT_W0; t_att[1] = TALKOVER_ATT_W1;
    t_word[0] = 0xe5d2300bu; t_word[1] = 0xe203100fu;
    smp_test_forget(); T_SET(g_folder, SMP_NOT_READ); smp_n_left = 0; memset(smp_left, 0, sizeof smp_left); memset(smp_pad, 0, sizeof smp_pad); pthread_mutex_lock(&h_mx); h_nlog = 0; pthread_mutex_unlock(&h_mx);
}
static int ready(void) { samples_poll(); for (int i = 0; i < 4000 && smp_folder() == SMP_READING; i++) usleep(1000); samples_poll(); return smp_folder(); }
static float t_b[2 * B];
static int block(void) { for (int i = 0; i < 2 * B; i++) t_b[i] = 0.1f; void (*hook)(void *, float *, int) = T_GET(t_hook); if (hook) hook(NULL, t_b, B); for (int i = 0; i < 2 * B; i++) if (t_b[i] != 0.1f) return 1; return 0; }
static int blocks(int most) { int n = 0; while (n < most && block()) n++; return n; }
static int key(unsigned id, unsigned ch, unsigned op) { uint8_t b[16] = { 0 }; int r = 0; for (int i = 0; i < t_nclaim; i++) r |= t_claims[i](id, ch, op, b); return r; }
static int tap(unsigned id, unsigned ch) { int r = key(id, ch, RRP_OP_DOWN); return r + 10 * key(id, ch, RRP_OP_UP); }
static int hold(unsigned id, unsigned ch) { int r = key(id, ch, RRP_OP_DOWN); later(520); for (int i = 0; i < 200 && !xrr_samples_pads((int)ch - 1); i++) usleep(1000); return r + 10 * key(id, ch, RRP_OP_UP); }
static int again_held(unsigned ch) { int r = key(RRP_KEY_HOTCUE, ch, RRP_OP_DOWN); later(520); usleep(90000); return r + 10 * key(RRP_KEY_HOTCUE, ch, RRP_OP_UP); }      /* the pads are open already: hold() would not wait */
static int gone(int d) { for (int i = 0; i < 600 && xrr_samples_pads(d); i++) usleep(1000); return !xrr_samples_pads(d); }
#define PAD(n) (RRP_KEY_PAD1 + (n))
static void eight(int frames) { char n[40]; int len = tone_wav(t_file, frames, 2, 16, 44100, 0); for (int i = 1; i <= 8; i++) { snprintf(n, sizeof n, "SAMPLES/%d tone_%c.wav", i, 'a' + 8 - i); put(n, len); } }

static int t_stop;
static void *t_audio(void *a) { (void)a; while (!T_GET(t_stop)) { block(); usleep(50); } return NULL; }
static void *t_menu(void *a)
{
    (void)a; char k[12] = "sample_1", t[16];
    for (int i = 0; !T_GET(t_stop); i++) {
        k[7] = (char)('1' + i % 8); xrr_cfg_set(k, SMP_MODE_NAME[i % 3]); xrr_cfg_set("sample_volume", i % 2 ? "150" : "50");
        if (i % 40 == 39) samples_live(0); else if (i % 40 == 0) samples_live(1);
        samples_poll(); xrr_samples_row(t, sizeof t); xrr_samples_help(); smp_sounding(); smp_no_beat(i & 1); usleep(700);
    }
    samples_live(1); return NULL;
}
int main(void)
{
    char p[320], q[320], t[16]; int len;
    test_voices();
    snprintf(t_media, sizeof t_media, "%s/rrsmpXXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp"); if (!mkdtemp(t_media)) return 2;
    snprintf(t_meminfo, sizeof t_meminfo, "%s/meminfo", t_media);
    #define MEM(mb) do { FILE *m_ = fopen(t_meminfo, "w"); fprintf(m_, "MemTotal: 512000 kB\nMemFree: %d kB\nBuffers: 0 kB\nCached: 0 kB\n", (mb) * 1024); fclose(m_); } while (0)
    MEM(245);

    again(); CHECK(!samples_init() && xrr_samples_row(t, sizeof t) == SMP_ROW_OFF && !strcmp(t, "OFF"), "M1 off");
    samples_poll(); CHECK(smp_folder() == SMP_NOT_READ && !t_hooks && !t_nclaim, "M2 off: the stick is not looked at, nothing is changed");
    xrr_cfg_set("sample_pad", "on");
    again(); samples_init(); CHECK(ready() == SMP_NO_STICK && !t_hooks && !t_nclaim && xrr_samples_row(t, sizeof t) == SMP_ROW_MISSING && !strcmp(t, "NO STICK"), "M3 no stick: nothing changed, and it says so");
    path(p, ""); { char c[400]; snprintf(c, sizeof c, "mkdir -p %s", p); if (system(c)) return 2; } path(p, "ExtendRR.txt"); fclose(fopen(p, "w"));
    later(6000); CHECK(ready() == SMP_NO_FOLDER && !t_hooks && !t_nclaim && xrr_samples_row(t, sizeof t) == SMP_ROW_MISSING && !strcmp(t, "NO FOLDER") && strstr(xrr_samples_help(), "Make a folder SAMPLES"), "M4 no folder: the same, and what to do");
    folder(); later(1000); samples_poll(); CHECK(smp_folder() == SMP_NO_FOLDER, "M5 it does not look again at once"); later(5000); CHECK(ready() == SMP_NO_FILE && !t_hooks && !strcmp((xrr_samples_row(t, sizeof t), t), "NO SOUNDS"), "M5b but after 5 s: an empty folder");
    put("SAMPLES/notes.txt", 50); put("SAMPLES/._1 horn.wav", 50); later(6000); CHECK(ready() == SMP_NO_FILE, "M6 other files, and those a Mac leaves behind, are not sounds");
    again(); t_word[1]++; CHECK(samples_init() && (samples_poll(), !t_hooks) && !t_nclaim && xrr_samples_row(t, sizeof t) == SMP_ROW_REFUSED && log_has("SAMPLES_REFUSED"), "M7 another player: refused, nothing changed");

    /* names and order */
    folder(); len = tone_wav(t_file, 22050, 2, 16, 44100, 0);
    static const char *const NAME[] = { "2_air horn.wav", "1 - Siren.WAV", "10 last.wav", "clap.wav", "808 kick.wav", "Bell.wav", "a_very_long_name_that_does_not_fit_anywhere.wav", "03.zap.wav", "zz.wav", "zzz.wav" };
    for (int i = 0; i < 10; i++) { snprintf(q, sizeof q, "SAMPLES/%s", NAME[i]); put(q, len); }
    again(); samples_init(); CHECK(ready() == SMP_READ && !strcmp((xrr_samples_row(t, sizeof t), t), "ON"), "M8 a folder of ten");
    static const char *const WANT[] = { "Siren", "air horn", "zap", "last", "808 kick", "a very long name that d", "Bell", "clap" };
    { int ok = 1; for (int i = 0; i < 8; i++) { ok &= smp_st(i) == SMP_GOOD && !strcmp(smp_pad[i].name, WANT[i]) && smp_pad[i].ms == 500; if (strcmp(smp_pad[i].name, WANT[i])) printf("  %d: '%s'\n", i, smp_pad[i].name); } CHECK(ok, "M9 numbers in front first, then by name; the number is not shown, 808 is a name"); }
    CHECK(smp_n_left == 2 && !strcmp(smp_left[0], "zz") + !strcmp(smp_left[1], "zz") == 1 && log_has("2 more have no pad"), "M10 the two last ones have no pad, and it knows their names");
    CHECK(t_hooks == 1 && t_nclaim == 1 && log_has("SAMPLES ready"), "M11 now it is in, once");

    /* broken, huge and odd files */
    folder(); put("SAMPLES/1 good.wav", len); memset(t_file, 0, sizeof t_file); put("SAMPLES/2 zero.mp3", 60000); put("SAMPLES/3 empty.wav", 0); path(p, "SAMPLES/4 dir.wav"); mkdir(p, 0755); path(p, "SAMPLES/5 pipe.wav"); mkfifo(p, 0600);
    path(p, "SAMPLES/1 good.wav"); path(q, "SAMPLES/6 link.wav"); if (symlink(p, q)) fails++;
    len = tone_wav(t_file, LIZ_MOST + 2000, 2, 16, 44100, 0); put("SAMPLES/7 long.wav", len); path(p, "SAMPLES/7 long.wav"); if (truncate(p, 300000000)) fails++; len = tone_wav(t_file, 48000, 2, 24, 48000, 0); put("SAMPLES/8 other.wav", len);
    again(); samples_init(); CHECK(ready() == SMP_READ && smp_st(0) == SMP_GOOD && smp_st(6) == SMP_GOOD && smp_pad[6].ms == 10000 && smp_st(7) == SMP_GOOD && abs((int)smp_pad[7].ms - 1000) < 3, "M12 good ones between bad ones; 300 MB: its first 10 s; 48 kHz, 24 bit");
    { int ok = 1; for (int i = 1; i < 6; i++) { ok &= smp_st(i) == SMP_BAD && smp_pad[i].why; printf("  %d: %s\n", i + 1, smp_pad[i].why ? smp_pad[i].why : "?"); } CHECK(ok, "M13 nonsense, empty, a folder, a pipe, a link: each says why, its pad stays empty"); }
    { unsigned r = 7; int n = 0; for (int k = 0; k < 40; k++) { folder(); for (int f = 0; f < 8; f++) { len = tone_wav(t_file, 2000, 1 + f % 2, f % 3 ? 16 : 24, f % 2 ? 48000 : 44100, 30); for (int i = 0; i < 5; i++) { r = r * 1103515245u + 12345u; t_file[(r >> 8 & 0xffff) % 90] = (uint8_t)(r >> 3); } snprintf(q, sizeof q, "SAMPLES/%d.wav", f); put(q, len); }
        again(); samples_init(); n += ready() == SMP_READ; hold(RRP_KEY_HOTCUE, 1); for (int i = 0; i < 4; i++) key(PAD(i), 1, RRP_OP_DOWN); blocks(100); for (int i = 0; i < 4; i++) key(PAD(i), 1, RRP_OP_UP); } CHECK(n == 40, "M14 320 broken heads: nothing outside the memory"); }

    /* memory */
    folder(); eight(22050); MEM(40); again(); samples_init(); CHECK(ready() == SMP_READ && !t_hooks && !t_nclaim && smp_st(0) == SMP_BAD && !strcmp(smp_pad[7].why, "Not enough memory") && !strcmp((xrr_samples_row(t, sizeof t), t), "NO SOUNDS") && strstr(xrr_samples_help(), "No file in SAMPLES"), "M15 little memory left: no sound is read, nothing is changed, the page says why");
    MEM(245); t_deck[1].st = 7; again(); samples_init(); samples_poll(); usleep(250000); CHECK(smp_folder() == SMP_READING && smp_st(0) == SMP_NAMED, "M16 a deck loads a song: it waits"); T_SET(t_deck[1].st, 18); CHECK(ready() == SMP_READ && smp_st(7) == SMP_GOOD, "M16b and goes on after it");

    /* the keys. The stick is gone: all of it is in memory */
    clean(); strcpy(q, "one shot"); for (int i = 0; i < 8; i++) { char k[12] = "sample_1"; k[7] = (char)('1' + i); xrr_cfg_set(k, q); } samples_poll();
    padmode(0, 2); padmode(1, 0); T_SET(t_beat, -1);
    { int same = 1; for (int i = 0; i < 500; i++) same &= !block(); CHECK(same && !xrr_master_runs(XRR_MASTER_SAMPLES), "K1 nothing pressed: the master is as it was, and nothing is called"); }
    CHECK(tap(PAD(0), 1) == 0 && !block(), "K2 the pads are the player's");
    CHECK(tap(RRP_KEY_HOTCUE, 1) == 1 + 10 * XRR_KEY_TAP && !xrr_samples_pads(0), "K3 a short HOT CUE: kept, and handed on as a whole when it is let go");
    CHECK(tap(RRP_KEY_BEATLOOP, 1) == 0 && tap(RRP_KEY_SLIPLOOP, 1) == 0 && tap(RRP_KEY_BEATJUMP, 2) == 0, "K4 the other three are not looked at");
    CHECK(hold(RRP_KEY_HOTCUE, 1) == 11 && xrr_samples_pads(0) && !xrr_samples_pads(1), "K5 held: samples on this deck only, and the player gets nothing of it");
    CHECK(tap(PAD(0), 1) == 11 && blocks(9999) > 330 && tap(PAD(0), 2) == 0, "K6 a pad: ours, and to be heard to its end; deck 2's pads are the player's");
    key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN); CHECK(tap(PAD(1), 1) == 11 && !block(), "K7 SHIFT + pad: ours as well, so no hot cue is deleted; nothing sounds"); key(RRP_KEY_SHIFT, 1, RRP_OP_UP);
    tap(PAD(1), 1); blocks(20); key(RRP_KEY_SHIFT, 2, RRP_OP_DOWN); tap(PAD(1), 1); key(RRP_KEY_SHIFT, 2, RRP_OP_UP); CHECK(blocks(99) <= 3 && !xrr_master_runs(XRR_MASTER_SAMPLES), "K8 it stops the one that sounds, in 3 ms");
    tap(PAD(0), 1); tap(PAD(1), 1); tap(PAD(2), 1); tap(PAD(3), 1); block(); CHECK(smp_sounding() == 15, "K9 four at once"); blocks(9999);
    CHECK(key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN) == 1 && !xrr_samples_pads(0) && key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP) == 1, "K10 BEAT LOOP on a deck that is in that mode: over at once, and the press does only that, so the page stays");
    hold(RRP_KEY_HOTCUE, 1); CHECK(key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN) == 0 && !xrr_samples_pads(0) && (later(800), usleep(80000), !xrr_samples_pads(0)) && key(RRP_KEY_HOTCUE, 1, RRP_OP_UP) == 0, "K11 HOT CUE on a deck in another mode: over at once, the press is the player's, and holding it on does not open it again");
    t_stems = 1; hold(RRP_KEY_HOTCUE, 1); CHECK(tap(RRP_KEY_BEATLOOP, 1) == 0 && !xrr_samples_pads(0), "K12 stems were there before: the button goes on to them"); t_stems = 0;
    hold(RRP_KEY_HOTCUE, 1); hold(RRP_KEY_HOTCUE, 2); CHECK(xrr_samples_pads(0) && xrr_samples_pads(1), "K13 both sides");
    T_SET(t_c, 3); usleep(90000); CHECK(!xrr_samples_pads(0) && xrr_samples_pads(1), "K13d Deck 3 in the hands: the left side only");
    T_SET(t_c, 1); usleep(90000); CHECK(xrr_samples_pads(0), "K13e back on deck 1: samples again"); T_SET(t_c, 0);
    T_SET(t_two, 1); CHECK(again_held(1) == 11 && T_GET(t_turned) == 1 && xrr_samples_pads(0) && xrr_samples_pads(1), "K13f two pages, held once more: the other page, the pads stay, and the player gets nothing of it");
    CHECK(tap(RRP_KEY_HOTCUE, 1) == 1 + 10 * XRR_KEY_TAP && !xrr_samples_pads(0) && T_GET(t_turned) == 1, "K13g short: over as ever, and the player, in another mode, gets the press"); hold(RRP_KEY_HOTCUE, 1);
    CHECK(tap(RRP_KEY_HOTCUE, 2) == 11 && !xrr_samples_pads(1) && T_GET(t_turned) == 1, "K13h short on a deck in that mode: over, and its page stays"); hold(RRP_KEY_HOTCUE, 2);
    CHECK(key(RRP_KEY_HOTCUE, 2, RRP_OP_DOWN) == 1 && key(PAD(1), 2, RRP_OP_DOWN) == 0 && !xrr_samples_pads(1) && (key(PAD(1), 2, RRP_OP_UP), key(RRP_KEY_HOTCUE, 2, RRP_OP_UP)) == 1, "K13i a pad before the button is up again: a hot cue already"); hold(RRP_KEY_HOTCUE, 2);
    CHECK(key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN) == 1 && !xrr_samples_pads(0) && key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP) == 1 && T_GET(t_turned) == 1, "K13j another mode key: at once, as ever"); hold(RRP_KEY_HOTCUE, 1); T_SET(t_two, 0);
    CHECK(tap(RRP_KEY_BACK, 0) == 11 && xrr_samples_pads(0) && xrr_samples_pads(1), "K14a BACK: the panel is hidden, press and release are kept, the pads stay samples"); CHECK(tap(RRP_KEY_BACK, 0) == 0 && xrr_samples_pads(0), "K14 BACK alone, with no panel, is not ours"); key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN); T_SET(t_menu_open, 1); CHECK(tap(RRP_KEY_BACK, 0) == 0 && xrr_samples_pads(1), "K14b nor in the menu"); T_SET(t_menu_open, 0);
    CHECK(tap(RRP_KEY_BACK, 0) == 11 && !xrr_samples_pads(0) && !xrr_samples_pads(1), "K15 SHIFT + BACK ends it on both"); key(RRP_KEY_SHIFT, 1, RRP_OP_UP);
    xrr_cfg_set("sample_2", "hold"); xrr_cfg_set("sample_3", "beat"); samples_poll(); hold(RRP_KEY_HOTCUE, 1);
    key(PAD(1), 1, RRP_OP_DOWN); CHECK(blocks(100) == 100 && key(PAD(1), 1, RRP_OP_UP) == 1 && blocks(99) <= 3, "K16 HOLD: as long as the pad is held");
    key(PAD(1), 1, RRP_OP_DOWN); blocks(5); tap(RRP_KEY_HOTCUE, 1); CHECK(blocks(50) == 50 && key(PAD(1), 1, RRP_OP_UP) == 1 && blocks(99) <= 3, "K17 samples ended while it is held: it is still let go"); hold(RRP_KEY_HOTCUE, 1);
    key(PAD(1), 1, RRP_OP_DOWN); blocks(5); xrr_cfg_set("sample_2", "one shot"); samples_poll(); key(PAD(1), 1, RRP_OP_UP); CHECK(blocks(99) <= 3, "K18 its mode is changed while it is held: it ends as it began");
    T_SET(t_beat, 6400); tap(PAD(2), 1); { int n = 0; while (n < 300 && !block()) n++; CHECK(n == 100 && smp_sounding() == 4 && !smp_no_beat(0), "K19 BEAT: 6400 frames to the beat, 100 blocks later it starts"); } blocks(9999);
    tap(PAD(2), 1); block(); CHECK(smp_sounding() == SMP_WAITS(2), "K20 it waits"); tap(RRP_KEY_HOTCUE, 1); { int n = 0; for (int i = 0; i < 300; i++) n += block(); CHECK(!n && !xrr_master_runs(XRR_MASTER_SAMPLES), "K20b samples ended before the beat: it does not come"); }
    T_SET(t_beat, -1); hold(RRP_KEY_HOTCUE, 1); tap(PAD(2), 1); CHECK(block() && smp_no_beat(0) && !smp_no_beat(1), "K21 no beat anywhere: at once, and the sign can say so"); blocks(9999);
    T_SET(t_deck[0].id, 0); T_SET(t_deck[0].st, 7); CHECK(gone(0), "K22 a new song on that deck ends it"); T_SET(t_deck[0].id, 5); T_SET(t_deck[0].st, 18);
    hold(RRP_KEY_HOTCUE, 1); usleep(300000); CHECK(xrr_samples_pads(0), "K23 the song that was there does not"); T_SET(t_deck[1].id, 9); usleep(300000); CHECK(xrr_samples_pads(0), "K23b nor one on the other deck");
    xrr_cfg_set("sample_load_ends", "off"); samples_poll(); T_SET(t_deck[0].id, 6); usleep(300000); CHECK(xrr_samples_pads(0), "K24 sample_load_ends = off: it stays"); xrr_cfg_set("sample_load_ends", "on"); samples_poll();
    T_SET(t_lent, 1); CHECK(tap(PAD(0), 1) == 0 && gone(0) && hold(RRP_KEY_HOTCUE, 1) == 0, "K25 a game has the screen: its pads, and it cannot be opened"); T_SET(t_lent, 0);
    hold(RRP_KEY_HOTCUE, 1); T_SET(t_pc, 1); CHECK(gone(0) && hold(RRP_KEY_HOTCUE, 1) == 0, "K26 a computer has the player: the same"); T_SET(t_pc, 0);
    hold(RRP_KEY_HOTCUE, 1); tap(PAD(0), 1); blocks(5); samples_live(0); CHECK(!xrr_samples_pads(0) && blocks(99) <= 3 && tap(RRP_KEY_HOTCUE, 1) == 0, "K27 switched off: over, silent in 3 ms, HOT CUE is the player's"); samples_live(1);
    key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN); samples_live(0); CHECK(key(RRP_KEY_HOTCUE, 1, RRP_OP_UP) == XRR_KEY_TAP, "K28 switched off while HOT CUE is down: the player still gets that press"); samples_live(1);
    xrr_cfg_set("sample_key", "beat jump"); samples_poll(); CHECK(tap(RRP_KEY_HOTCUE, 1) == 0 && hold(RRP_KEY_BEATJUMP, 1) == 11 && xrr_samples_pads(0), "K29 sample_key = beat jump"); tap(RRP_KEY_SLIPLOOP, 1); xrr_cfg_set("sample_key", "hot cue"); samples_poll();

    /* with the lizard button */
    len = tone_wav(t_file, 22050, 1, 16, 44100, 0); put("sample.wav", len); g_file = 0; xrr_cfg_set("instant_sample", "on");
    CHECK(!liz_init() && xrr_lizard_on() && t_hooks == 1, "L1 the lizard button beside it");
    { float top = 0; hold(RRP_KEY_HOTCUE, 1); key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN); CHECK(tap(RRP_KEY_INFO, 0) == 11, "L2 SHIFT + INFO is still the lizard's"); key(RRP_KEY_SHIFT, 1, RRP_OP_UP); for (int i = 0; i < 4; i++) tap(PAD(i), 1);
      for (int k = 0; k < 200; k++) { block(); for (int i = 0; i < 2 * B; i++) top = fmaxf(top, fabsf(t_b[i])); } CHECK(top <= LIZ_TOP && top > 0.4f, "L3 lizard and four samples: below full scale"); blocks(9999); CHECK(!xrr_master_runs(XRR_MASTER_LIZARD) && !xrr_master_runs(XRR_MASTER_SAMPLES), "L4 and then it is silent"); tap(RRP_KEY_HOTCUE, 1); }

    /* everything at once */
    { pthread_t a, m; unsigned r = 99; int lost = 0, on = 0; t_stop = 0; T_SET(t_beat, 3000);
      pthread_create(&a, NULL, t_audio, NULL); pthread_create(&m, NULL, t_menu, NULL);
      for (int i = 0; i < 2000; i++) {
          r = r * 1103515245u + 12345u; unsigned k = r >> 16 & 15, ch = 1 + (r >> 20 & 1);
          if (k < 12) { int d = key(PAD(k & 3), ch, RRP_OP_DOWN), u = key(PAD(k & 3), ch, RRP_OP_UP); lost += d != u; }
          else if (k == 12) tap(RRP_KEY_HOTCUE + (r >> 22 & 3), ch); else if (k == 13) { later(100); hold(RRP_KEY_HOTCUE, ch); on += xrr_samples_pads(0) | xrr_samples_pads(1); } else if (k == 14) { key(RRP_KEY_SHIFT, ch, RRP_OP_DOWN); tap(PAD(r >> 24 & 3), ch); key(RRP_KEY_SHIFT, ch, RRP_OP_UP); }
          else { T_SET(t_deck[ch - 1].id, r >> 8); T_SET(t_beat, r >> 22 & 1 ? 3000 : -1); }
          if (i % 8 == 0) usleep(100);
      }
      T_SET(t_stop, 1); pthread_join(m, NULL); pthread_join(a, NULL); for (int d = 0; d < 2; d++) for (int i = 0; i < 4; i++) key(PAD(i), (unsigned)d + 1, RRP_OP_UP);
      samples_live(1); blocks(99999); CHECK(!lost && on > 20 && !xrr_master_runs(XRR_MASTER_SAMPLES), "R1 2,000 random presses, sound and menu at once: no press is torn in two, and then it is silent"); }
    { pthread_t a; unsigned bad = 0; folder(); eight(4000); t_stop = 0; again(); samples_init(); samples_live(1); pthread_create(&a, NULL, t_audio, NULL); samples_poll();
      for (int i = 0; i < 3000 && smp_folder() == SMP_READING; i++) { samples_poll(); if (t_nclaim) { key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN); key(RRP_KEY_HOTCUE, 1, RRP_OP_UP); hold(RRP_KEY_HOTCUE, 1); for (int n = 0; n < 4; n++) tap(PAD(n), 1); bad += smp_sounding() >> 16; } usleep(200); }
      usleep(20000); T_SET(t_stop, 1); pthread_join(a, NULL); CHECK(!bad && smp_folder() == SMP_READ && smp_st(7) == SMP_GOOD, "R2 pads pressed while the other sounds are still read"); }
    { char c[400]; snprintf(c, sizeof c, "rm -rf %s", t_media); if (system(c)) fails++; }
    RESULT();
}
