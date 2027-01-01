/* host_lizard_test.c -- ExtendRR: the Lizard button (src/mods/lizard/lizard.c) and the way into the master (src/core/xrr_master.c)
 * on the build machine, with a stick that is a folder and a player that is an array. tools/test_host.sh runs it with the memory checker
 * and once more with the race checker. The sound is a tone made here (lizard_tone.h).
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

static uintptr_t t_call, t_att[2];                                  /* the player's two places */
#undef TALKOVER_CALL
#undef A_TALKOVER_ATT
#define TALKOVER_CALL ((uintptr_t)&t_call)
#define A_TALKOVER_ATT ((uintptr_t)t_att)
#define t_stock() do { t_call = TALKOVER_CALL_W; t_att[0] = TALKOVER_ATT_W0; t_att[1] = TALKOVER_ATT_W1; } while (0)

static char t_cfg[16] = "off"; static int t_mods = 1, t_hooks, t_claims, t_noclaim, t_pc, t_game;
static void (*t_hook)(void *, float *, int); static xrr_onkey_fn t_key;
int xrr_cfg_on(const char *k, int d) { (void)d; return !strcmp(k, "instant_sample") && !strcmp(t_cfg, "on"); }
int xrr_mods_on(void) { return t_mods; }
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn fn) { if (t_noclaim) return -1; t_key = fn; t_claims++; return 0; }
int rrp_computer_mode(void) { return t_pc; }
int xrr_arcade_on(void) { return __atomic_load_n(&t_game, __ATOMIC_RELAXED); }
static char t_media[200];
const char *rrp_media_root(void) { return t_media; }
/* the player's function: the talkover turns the music down, or not */
static void t_attenuate(void *self, float *lr, int n) { if (((uint8_t *)self)[3]) for (int i = 0; i < 2 * n; i++) lr[i] *= 0.25f; }
int xrr_inline_hook(uint32_t at, uint32_t w0, uint32_t w1, void *fn, void **orig)
{
    uintptr_t *t = (uintptr_t *)at;
    if (t[0] != w0 || t[1] != w1) { xrr_log("HOOK_REFUSED"); return -1; }
    *orig = (void *)t_attenuate; t_hook = (void (*)(void *, float *, int))fn; t[0] = 1; t_hooks++;
    return 0;
}
/* the extra decks' decoder, with a libmpg123 that is not the known one: MP3 is refused here, tests/host_decks_test.c has that part */
#include "../src/mods/decks/xd_int.h"
int rrp_peek(uint32_t a, void *o, size_t n) { memcpy(o, (const void *)(uintptr_t)a, n); return 0; }
static uint32_t t_word;
#undef XD_MP3_CODE
#define XD_MP3_CODE { (uintptr_t)&t_word, 1 }
#include "host_aac.h"
#include "../src/mods/decks/xd_dec.c"
#include "../src/core/xrr_master.c"
#include "../src/mods/lizard/lizard_decode.c"
#include "../src/mods/lizard/lizard.c"

void xrr_thread_tag(const char *t, const char *n) { (void)t; (void)n; }
int xrr_thread_io_low(void) { return 0; }
int xrr_tele_save(int dir) { (void)dir; return 0; }        /* savelog.c asks for it where the build has the telemetry */
#include "../src/mods/menu/savelog.c"

static uint8_t t_file[LIZ_FILE + 70000];
static const char *t_name = "sample.wav";
static void put(int len) { char p[260]; snprintf(p, sizeof p, "%s/usb1/sda/%s", t_media, t_name); FILE *f = fopen(p, "wb"); fwrite(t_file, 1, (size_t)len, f); fclose(f); }
static void drop(void) { char p[260]; snprintf(p, sizeof p, "%s/usb1/sda/%s", t_media, t_name); unlink(p); rmdir(p); }

enum { B = 64 };
static uint8_t t_self[8];
static float t_b[2 * B], t_was[2 * B];
static int t_others;
static void t_other(float *lr, int n) { (void)lr; (void)n; t_others++; }      /* a second user of the way into the master */
static int block(float a)                                           /* 1 = it is what the player alone would make of it */
{
    static uintptr_t seed = 3; for (int i = 0; i < 2 * B; i++) { seed = (seed * 1664525u + 1013904223u) & 0xffffffffu; t_b[i] = t_was[i] = a * ((float)((seed >> 8) % 20001) / 10000.f - 1.f); }
    t_attenuate(t_self, t_was, B); t_hook(t_self, t_b, B);
    return !memcmp(t_b, t_was, sizeof t_b);
}
static int key(unsigned id, unsigned ch, unsigned op) { uint8_t b[16] = { 0 }; return t_key(id, ch, op, b); }
static int press(void) { key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN); int r = key(RRP_KEY_INFO, 0, RRP_OP_DOWN); r += 2 * key(RRP_KEY_INFO, 0, RRP_OP_UP); key(RRP_KEY_SHIFT, 1, RRP_OP_UP); return r; }
static int sounds(void) { int n = 0; while (!block(0.2f) && n < 10000) n++; return n; }

/* two threads and the menu: nothing is lost, nothing is read half */
static int t_stop;
static void *t_audio(void *a) { (void)a; while (!__atomic_load_n(&t_stop, __ATOMIC_RELAXED)) { block(0.3f); usleep(20); } return NULL; }
static void *t_menu(void *a) { (void)a; for (int i = 0; i < 300; i++) { liz_live(i % 7 != 0); liz_poll(); xrr_lizard_sounds(); xrr_lizard_ready(); xrr_lizard_help(); usleep(300); } liz_live(1); return NULL; }

static void again(void)                                             /* as after power-on */
{
    g_file = 0; g_on = 0; g_run = 0; g_in = 0; memset(g_mix, 0, sizeof g_mix); g_orig = NULL; memset(&g_v, 0, sizeof g_v); g_presses = 0; h_nlog = 0; t_hooks = t_claims = t_noclaim = 0; t_stock();
}
int main(void)
{
    snprintf(t_media, sizeof t_media, "%s/rrlizXXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp"); if (!mkdtemp(t_media)) return 2;
    { char p[260]; snprintf(p, sizeof p, "%s/usb1", t_media); mkdir(p, 0755); strcat(p, "/sda"); mkdir(p, 0755); strcat(p, "/ExtendRR.txt"); fclose(fopen(p, "w")); }
    int len = tone_wav(t_file, 22050, 1, 16, 44100, 0);
    strcpy(t_cfg, "on");
    again(); CHECK(!liz_init() && !t_hooks && !t_claims && t_att[0] == TALKOVER_ATT_W0 && !xrr_lizard_ready() && !xrr_lizard_on(), "H1 no file: no hook, no key, not one word changed");
    CHECK(!strcmp(xrr_lizard_help(), "Copy sample1.wav or sample1.mp3 next to ExtendRR.txt") && log_has("no sample1.wav or sample1.mp3 in"), "H2 it says what is missing");
    { char p[260]; snprintf(p, sizeof p, "%s/usb1/sda/sample.wav", t_media); mkdir(p, 0755); again(); CHECK(!liz_init() && !t_hooks && !xrr_lizard_ready(), "H3 a folder of that name"); drop();
      char q[260]; snprintf(q, sizeof q, "%s/usb1/sda/other.wav", t_media); put(len); rename(p, q); symlink(q, p); again(); CHECK(!liz_init() && !t_hooks, "H4 a link is not followed"); drop(); unlink(q);
      mkfifo(p, 0600); again(); CHECK(!liz_init() && !t_hooks, "H5 a pipe does not hold it up"); drop(); }
    tone_wav(t_file, 22050, 1, 16, 22050, 0); put(40000); again(); CHECK(!liz_init() && !t_hooks && !t_claims && strstr(xrr_lizard_help(), "Use WAV or MP3 with 44.1 or 48 kHz") && log_has("sample.wav is not used: it is no WAV, MP3, FLAC or AIFF with 44.1 or 48 kHz"), "H6 a file it cannot play: the same, and it says what it has to be");
    put(0); again(); CHECK(!liz_init() && !t_hooks && !xrr_lizard_ready(), "H7 an empty file");
    len = tone_wav(t_file, LIZ_MOST + 9000, 2, 16, 44100, 0); put(len); again(); CHECK(!liz_init() && xrr_lizard_ready() && log_has("INSTANT_SAMPLE sample.wav: 10000 ms"), "H8 a long one: its first 10 s");
    { char p[260], q[260]; snprintf(p, sizeof p, "%s/usb1/sda/ExtendRR.txt", t_media); snprintf(q, sizeof q, "%s/usb1/sda/x", t_media); rename(p, q); again();
      CHECK(!liz_init() && !t_hooks && log_has("no stick"), "H9 no stick with ExtendRR.txt: its sample.wav does not count either"); rename(q, p); }

    /* other names and other kinds: the decoder. The same tone, so the same sound comes out */
    drop(); t_name = "sample1.wav";
    len = tone_wav(t_file, 22050, 2, 24, 44100, 40); put(len); again();
    { int same = 1; CHECK(!liz_init() && xrr_lizard_ready() && log_has("INSTANT_SAMPLE sample1.wav: 500 ms, stereo"), "H9a sample1.wav, 24 bit: taken");
      for (int i = 0; i < 22050; i++) for (int c = 0; c < 2; c++) same &= abs(g_v.pcm[2 * i + c] - tone_at(i, c)) <= 2;
      CHECK(same && g_v.frames == 22050, "H9b and it is the tone, sample for sample"); }
    press(); { int seen = 0; for (int i = 0; i < 10; i++) { block(0.2f); seen |= xrr_lizard_sounds(); } CHECK(seen && xrr_master_runs(XRR_MASTER_LIZARD), "H9c it plays, and it says so"); }
    { static const int BITS[] = { 16, 24, 32 }; int bad = 0;
      for (int b = 0; b < 3; b++) for (int ch = 1; ch <= 2; ch++) { len = tone_wav(t_file, 48000, ch, BITS[b], 48000, 0); put(len); again(); bad += liz_init() || !xrr_lizard_ready() || abs((int)g_v.frames - 44100) > 2;
          for (int i = 0; i < (int)g_v.frames && !bad; i++) { double p = i * 480. / 441; int w = (int)p; double t = tone_at(w, 0) + (p - w) * (tone_at(w + 1, 0) - tone_at(w, 0)); if (fabs(g_v.pcm[g_v.ch * i] - t) > 3) bad++; } }
      CHECK(!bad, "H9d 48 kHz, 16, 24 and 32 bit, mono and stereo: as long and as high as it was"); }
    len = tone_wav(t_file, LIZ_MOST / 441 * 480 + 4800, 2, 16, 48000, 0); put(len); again(); CHECK(!liz_init() && xrr_lizard_ready() && g_v.frames >= LIZ_MOST - 2 && g_v.frames <= LIZ_MOST, "H9e longer than 10 s at 48 kHz: the first 10 s");
    memset(t_file, 0, sizeof t_file); put((int)sizeof t_file); again(); CHECK(!liz_init() && !xrr_lizard_ready() && log_has("sample1.wav is not used"), "H9f a large file of nothing: only its first 4 MB are looked at");
    { int r = 12345; for (int k = 0; k < 400; k++) { len = tone_wav(t_file, 3000, 1 + k % 2, 24, k % 3 ? 44100 : 48000, 30); for (int i = 0; i < 6; i++) { r = (int)((unsigned)r * 1103515245u + 12345u); t_file[(r >> 8 & 0xffffff) % 90] = (uint8_t)(r >> 3); } put(len); again(); liz_init(); if (xrr_lizard_ready()) { press(); sounds(); } } CHECK(1, "H9g 400 broken heads: nothing outside the memory"); }
    { char p[260]; put(tone_wav(t_file, 22050, 1, 16, 44100, 0)); snprintf(p, sizeof p, "%s/usb1/sda/sample.wav", t_media); FILE *f = fopen(p, "wb"); fwrite(t_file, 1, 44 + 22050, f); fclose(f); again();
      CHECK(!liz_init() && log_has("INSTANT_SAMPLE sample.wav: 250 ms"), "H9h both are there: sample.wav"); drop();
      t_name = "sample.wav"; drop(); }

    len = tone_wav(t_file, 22050, 1, 16, 44100, 100); put(len);
    again(); t_att[1]++; CHECK(liz_init() && !t_hooks && t_att[0] == TALKOVER_ATT_W0 && !xrr_lizard_ready() && !xrr_lizard_on() && !xrr_lizard_help() && log_has("INSTANT_SAMPLE_REFUSED"), "H10 the player's function is another one: refused, nothing changed");
    again(); t_call++; CHECK(liz_init() && !t_hooks && t_att[0] == TALKOVER_ATT_W0 && log_has("MASTER_REFUSED") && !xrr_lizard_ready(), "H11 its only caller is another one: the same");
    again(); t_noclaim = 1; CHECK(liz_init() && !xrr_lizard_on() && block(1) && !xrr_lizard_ready(), "H12 no place for its key: refused, the music as it was");

    again(); CHECK(!liz_init() && t_hooks == 1 && t_claims == 1 && t_att[0] == 1 && xrr_lizard_ready() && xrr_lizard_on() && !xrr_lizard_help() && log_has("500 ms, mono, 43 KB"), "H13 a good file: in, and on as ExtendRR.txt says");
    CHECK(!xrr_master_install() && t_hooks == 1 && !xrr_master_set_mix(XRR_MASTER_LIZARD, mix) && xrr_master_set_mix(XRR_MASTER_LIZARD, t_other) == -1 && xrr_master_set_mix(XRR_MASTER_N, t_other) == -1, "H14 the way into the master: once, one user for each place, a second one is told no");
    { int same = 1, n = 0; CHECK(!xrr_master_set_mix(XRR_MASTER_CLIP, t_other), "H14b another place is free"); xrr_master_run(XRR_MASTER_CLIP, 1); block(0.2f); n = t_others; press(); block(0.2f);
      CHECK(n == 1 && t_others == 2 && xrr_master_runs(XRR_MASTER_LIZARD) && xrr_master_runs(XRR_MASTER_CLIP), "H14c two at once: each is called once for a block"); xrr_master_run(XRR_MASTER_CLIP, 0); sounds(); n = t_others;
      for (int i = 0; i < 10; i++) same &= block(1); CHECK(same && t_others == n && !xrr_master_runs(XRR_MASTER_CLIP), "H14d one stops, the other plays to its end, then nothing is called"); xrr_master_set_mix(XRR_MASTER_CLIP, NULL); }
    { int same = 1; for (int t = 0; t < 2; t++) { t_self[3] = (uint8_t)t; for (int i = 0; i < 2000; i++) same &= block(1.2f); } t_self[3] = 0; CHECK(same && !xrr_lizard_sounds(), "H15 not pressed: bit for bit the player's own, talkover on and off"); }
    CHECK(press() == 3 && xrr_master_runs(XRR_MASTER_LIZARD) && !block(0.2f), "H16 SHIFT + INFO: kept from the player, both ends of it, and it is in the next block");
    { int n = sounds(); CHECK(n > 340 && n < 346 && !xrr_master_runs(XRR_MASTER_LIZARD), "H17 half a second later it is over, and nothing of it is left"); }
    CHECK(key(RRP_KEY_INFO, 0, RRP_OP_DOWN) == 0 && key(RRP_KEY_INFO, 0, RRP_OP_UP) == 0 && block(1), "H18 INFO alone is not its business");
    for (int side = 1; side <= 2; side++) { key(RRP_KEY_SHIFT, (unsigned)side, RRP_OP_DOWN); int d = key(RRP_KEY_INFO, 0, RRP_OP_DOWN); key(RRP_KEY_SHIFT, (unsigned)side, RRP_OP_UP); d += 2 * key(RRP_KEY_INFO, 0, RRP_OP_HOLD) + 4 * key(RRP_KEY_INFO, 0, RRP_OP_UP);
        CHECK(d == 7 && sounds() > 300, side == 1 ? "H19 SHIFT let go first, INFO held: it stays the button's to the end, and it sounds once" : "H19 with the other SHIFT too"); }
    { t_self[3] = 1; press(); float most = 0; for (int i = 0; i < 100; i++) { block(0.2f); for (int k = 0; k < 2 * B; k++) most = fmaxf(most, fabsf(t_b[k] - t_was[k])); } t_self[3] = 0; sounds();
      CHECK(most > 0.16f && most < 0.22f, "H20 while the talkover has the music down, the word is as loud as ever"); }
    for (int i = 0; i < 60; i++) { press(); for (int k = 0; k < 20; k++) block(0.2f); }
    CHECK(sounds() > 300 && xrr_master_runs(XRR_MASTER_LIZARD) == 0, "H21 60 presses, one each 30 ms: then once to its end");
    t_game = 1; CHECK(press() == 0 && block(1), "H22 a game of the arcade is open: nothing"); t_game = 0;
    t_pc = 1; CHECK(press() == 0 && block(1), "H23 a computer has the keys: nothing"); t_pc = 0;
    strcpy(t_cfg, "off"); liz_live(0); CHECK(press() == 0 && block(1) && !xrr_lizard_on() && xrr_lizard_ready(), "H24 switched off in the menu: SHIFT + INFO is the player's again");
    liz_live(1); press(); for (int i = 0; i < 50; i++) block(0.2f); liz_live(0); CHECK(sounds() <= 3 && !xrr_lizard_sounds(), "H25 switched off while it sounds: gone in 3 ms");
    liz_live(1); CHECK(press() == 3 && sounds() > 300, "H26 on again");
    { int same = 1; press(); xrr_master_set_mix(XRR_MASTER_LIZARD, NULL); for (int i = 0; i < 10; i++) same &= block(1); CHECK(same && !xrr_master_runs(XRR_MASTER_LIZARD) && !xrr_master_set_mix(XRR_MASTER_LIZARD, mix), "H27 let go of while it sounds: the music alone, no call left behind"); xrr_master_run(XRR_MASTER_LIZARD, 1); sounds(); }
    { char q[260]; snprintf(q, sizeof q, "%s/usb1/sda/sample.wav", t_media); unlink(q); CHECK(press() == 3 && sounds() > 300, "H28 the stick is pulled out: it is in memory"); }

    { pthread_t a, m; int n0 = (int)__atomic_load_n(&g_presses, __ATOMIC_RELAXED), took = 0; pthread_create(&a, NULL, t_audio, NULL); pthread_create(&m, NULL, t_menu, NULL);
      for (int i = 0; i < 2000; i++) { took += press() == 3; usleep(50); }
      pthread_join(m, NULL); took += press() == 3; usleep(300000); __atomic_store_n(&t_stop, 1, __ATOMIC_RELAXED); pthread_join(a, NULL); sounds();
      CHECK((int)g_presses - n0 == took && took > 1000 && !xrr_master_runs(XRR_MASTER_LIZARD) && g_v.seen == g_presses, "H29 2000 presses, sound and menu at the same time: every one is answered, and then it is silent"); }
    strcpy(t_cfg, "on"); again(); CHECK(!liz_init() && !t_hooks && press == press, "H30 power-on without the file: nothing again");
    { char p[260]; snprintf(p, sizeof p, "%s/usb1/sda/ExtendRR.txt", t_media); unlink(p); *strrchr(p, '/') = 0; rmdir(p); *strrchr(p, '/') = 0; rmdir(p); rmdir(t_media); }
    RESULT();
}
