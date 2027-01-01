/* harness_listen.c -- ExtendRR bench: harness modes `listen` and `listen_refused` (src/mods/listen). Included by harness.c after
 * harness_keep.c: the stick is harness_mixes.c's, the way into the list harness_taglist.c's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The ARM library itself with the keys as the player brings them, and an audio thread that calls the headphones' way out through its vtable
 * word, block for block, as the player's mixer does. Beside the headphones' sum lie the master's and the booth's: noise that must come back bit
 * for bit. The decoder, the places and every order of keys are the host test's (host_listen_test.c); the player's own mixer and its own MP3
 * decoder ran with these files in the real program (the numbers are in the state page).
 */
#include "../src/ask/listen.h"
#define LS_SONG MX_DIR "/Contents/Alpha.mp3"
#define CALL_ 0x4322u
static struct { uint32_t before[4]; float at[128]; uint32_t after[4]; } __attribute__((aligned(16))) lsh_sum[3];         /* master, headphones, booth */
static uint32_t lsh_obj[3][12], lsh_list[3], lsh_self[16];
static volatile int lsh_on, lsh_calls, lsh_wrong; static volatile float lsh_peak, lsh_last;
static void lshs_out(void *self, int frames, int out) { if (self == lsh_self && frames == 64 && out == 64) lsh_calls++; }        /* HeadPhone::update itself */
static void *lsh_audio(void *arg)
{
    static float was[2][128]; uint32_t r = 5; struct timespec t; double t0 = 0; (void)arg;
    while (lsh_on) {
        clock_gettime(CLOCK_MONOTONIC, &t); const double now = (double)t.tv_sec + t.tv_nsec / 1e9;
        if (!t0) t0 = now;
        for (; t0 < now; t0 += 64 / 44100.0) {
            for (int i = 0; i < 128; i++) { r = r * 1664525u + 1013904223u; was[0][i] = lsh_sum[0].at[i] = (float)(int32_t)r / 4294967296.f; was[1][i] = lsh_sum[2].at[i] = -was[0][i]; lsh_sum[1].at[i] = 0; }
            ((void (*)(void *, int, int))(uintptr_t)W32(PHONES_SLOT_UPDATE))(lsh_self, 64, 64);
            if (memcmp(was[0], lsh_sum[0].at, sizeof was[0]) || memcmp(was[1], lsh_sum[2].at, sizeof was[1])) lsh_wrong++;
            for (int b = 0; b < 3; b++) for (int k = 0; k < 4; k++) if (lsh_sum[b].before[k] != 0x5a5a5a5au || lsh_sum[b].after[k] != 0x5a5a5a5au) lsh_wrong++;
            float p = 0; for (int i = 0; i < 128; i++) if (fabsf(lsh_sum[1].at[i]) > p) p = fabsf(lsh_sum[1].at[i]);
            lsh_last = p; if (p > lsh_peak) lsh_peak = p;
        }
        usleep(1500);
    }
    return NULL;
}
static void lsh_song(void)                       /* a minute whose height says the place: 20 at the beginning, 500 more each second */
{
    static int16_t b[2 * 44100]; uint8_t h[44] = "RIFF....WAVEfmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\x10\xb1\2\0\4\0\x10\0data"; uint32_t n = 60 * 176400;
    system("mkdir -p " MX_DIR "/Contents"); FILE *f = fopen(LS_SONG, "wb"); memcpy(h + 40, &n, 4); fwrite(h, 1, 44, f);
    for (int s = 0; s < 60; s++) { for (int i = 0; i < 44100; i++) b[2 * i] = b[2 * i + 1] = (int16_t)(20 + (int)((s + i / 44100.0) * 500)); fwrite(b, 4, 44100, f); }
    fclose(f);
}
static float lsh_second(void) { return (lsh_last / STRIP_GAIN * 32768.f - 20) / 500; }          /* the place that is heard */
static char lsh_got[24]; static int lsh_ngot;                  /* what the player had of CALL >: its op and side */
static void lsh_key(const uint8_t *k) { if ((k[8] | k[9] << 8) == (int)CALL_ && lsh_ngot < 20) { lsh_got[lsh_ngot++] = "PLR???"[(k[11] & 15) > 3 ? 3 : k[11] & 15]; lsh_got[lsh_ngot++] = (char)('0' + k[10]); lsh_got[lsh_ngot] = 0; } }
static int lsh_is(const char *want) { const int ok = !strcmp(lsh_got, want); if (!ok) printf("    the player got '%s', not '%s'\n", lsh_got, want); lsh_ngot = 0; lsh_got[0] = 0; return ok; }
static int lsh_wait(int loud, int ms) { for (; ms > 0; ms -= 10) { if (loud ? lsh_last > 0.01f : lsh_last == 0) return 1; usleep(10000); } return 0; }
static void lsh_player(void)
{
    static const uint32_t CODE[][2] = { LISTEN_CODE }; static const uintptr_t P[] = { 0x1e2a000, 0x1e2f000, 0x1e29000, 0x138000, 0xee000, 0xb8000, 0x12e000, 0xeb000, UI_BROWSE & ~0xfffu,
                                    UI_CTRL & ~0xfffu, UI_MENU_SHOWN & ~0xfffu, UI_WINDOW & ~0xfffu, A_ACTIVE_DECK & ~0xfffu, ACTIVE_DECK & ~0xfffu };
    static const uint32_t KEYS[][2] = SK_PRESS_CODE, MODE[] = UI_MODE_CODE;
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) up_page(P[i]);
    for (unsigned i = 0; i < sizeof KEYS / sizeof *KEYS; i++) W32(KEYS[i][0]) = KEYS[i][1];
    for (unsigned i = 0; i < 3; i++) W32(A_UI_MODE + 4 * i) = MODE[i];
    W32(FLG_UI_EVENT) = 5; W32(UI_BROWSE) = 1; W32(UI_BROWSE + UIB_MENU) = 0;
    for (int k = 0; k < 6; k++) W32(CV_ENTRY(k)) = (uint32_t)k;
    W32(UI_WINDOW + 16) = CV_ENTRY(0); cv_screen(0, 0);
    W32(A_ACTIVE_DECK) = ACTIVE_DECK_W0; W32(A_ACTIVE_DECK + 4) = ACTIVE_DECK_W1; W32(A_ACTIVE_DECK + 8) = ACTIVE_DECK_W2; W32(ACTIVE_DECK) = 1;
    /* the headphones' way out: its words, its list of sums, and itself behind its two first words */
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) { dq_page(CODE[i][0]); W32(CODE[i][0]) = CODE[i][1]; }
    dq_page(PHONES_SLOT_UPDATE); W32(PHONES_SLOT_UPDATE) = A_PHONES_UPDATE; dt_fn(A_PHONES_UPDATE, CODE[0][1], CODE[1][1], 0xe8bd4070u, 0, (void *)lshs_out);
    for (int b = 0; b < 3; b++) { memset(&lsh_sum[b], 0x5a, sizeof lsh_sum[b]); lsh_obj[b][0] = b == 1 ? HPCH_VPTR : 0x3c0500u + 64u * (uint32_t)b; lsh_obj[b][HPCH_BUFFER / 4] = (uint32_t)(uintptr_t)lsh_sum[b].at; lsh_list[b] = (uint32_t)(uintptr_t)lsh_obj[b]; }
    const float mix = 0.2f, level = 0.5f; lsh_self[PHONES_SUMS / 4] = (uint32_t)(uintptr_t)lsh_list; lsh_self[PHONES_SUMS / 4 + 1] = (uint32_t)(uintptr_t)(lsh_list + 3); memcpy(&lsh_self[PHONES_MIXING / 4], &mix, 4); memcpy(&lsh_self[PHONES_LEVEL / 4], &level, 4);
    static const uint32_t code[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001, 0xe59f3020, 0xe5834000, 0xe5832008, 0xe5901000, 0xe583100c, 0xe5901004, 0xe5831010,
                                     0xe28dd048, 0xe3a00001, 0xe8bd81f0, 0x00138f00 };       /* load by id, as in harness_taglist.c */
    memcpy((void *)0x138ae4, code, sizeof code); __builtin___clear_cache((char *)0x138ae4, (char *)0x138ae4 + sizeof code);
    system("rm -rf " MX_MEDIA "; mkdir -p " MX_DIR "/PIONEER/rekordbox"); mx_pdb(MX_N); lsh_song();
    mx_deck(0, 0, 0, 0, 6, 1); mx_deck(1, 0, 0, 0, 10, 1);
}
static int listen_mode(const char *mode)
{
    const int refused = !strcmp(mode, "listen_refused"); pthread_t th; int oc;
    fails = 0; lsh_player(); if (refused) W32(0x57044) ^= 4;
    SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nscreen_keys = extendrr\nshift_help = off\nmenu_style = professional\nbrowse_settle_ms = 300\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 99; }
    g_onkey_extra = lsh_key; lsh_on = 1; pthread_create(&th, NULL, lsh_audio, NULL);
    MCHECK(mx_log("open rc=0, tracks 11 \\(rc=0\\)") && lsh_calls > 100, "LS1 the stick is read, the sound runs"); usleep(700000);
    if (refused) {
        MCHECK(mx_log("LISTEN_REFUSED") && mx_log("MODULE preview REFUSED") && mx_log("MODULE rrfx ON"), "LSR1 the headphones' way out is another one: refused, the rest runs");
        mx_press(0x0208, 0); mx_press(0x4206, 0); mk_key(CALL_, 1, 0, 0); usleep(1200000); mk_key(CALL_, 1, 2, 0); MCHECK(lsh_is("P1R1"), "LSR1b in the list the key is the player's, held or not");
        MCHECK(W32(PHONES_SLOT_UPDATE) == A_PHONES_UPDATE && lsh_peak == 0 && !lsh_wrong && !ke_open("Alpha"), "LSR2 the key in the list: no hook, no sound, no file");
        goto done;
    }
    MCHECK(mx_log("MODULE preview ON") && W32(PHONES_SLOT_UPDATE) == A_PHONES_UPDATE, "LS2 on as delivered, and nothing is hooked before the first press");
    oc = g_onkey_calls; mk_key(CALL_, 1, 0, 0); usleep(500000); mk_key(CALL_, 1, 2, 0); MCHECK(lsh_is("P1R1") && g_onkey_calls == oc + 2 && lsh_peak == 0 && W32(PHONES_SLOT_UPDATE) == A_PHONES_UPDATE, "LS3 on the decks the key is the player's");
    mx_press(0x0208, 0); mx_press(0x4206, 0); usleep(600000);
    {   int bad = 0; const int log = sh_n("LISTEN sounds");
        for (int i = 0; i < 8; i++) { const int d = i & 1; mk_key(CALL_, 1u + d, 0, 0); usleep(40000u + 40000u * i); bad += lsh_ngot != 0; mk_key(CALL_, 1u + d, 2, 0); bad += !lsh_is(d ? "P2R2" : "P1R1"); usleep(i & 2 ? 20000 : 700000); }
        usleep(400000); MCHECK(!bad && lsh_peak == 0 && sh_n("LISTEN sounds") == log && !ke_open("Alpha"), "LS3b in the list, 8 short presses of 40 to 320 ms: when it is let go the player has press and release, in that order, for that deck; not a sample was heard"); }
    oc = g_onkey_calls; mx_mark();
    mk_key(CALL_, 1, 0, 0); MCHECK(lsh_wait(1, 5000) && mx_log("LISTEN sounds after [0-9]+ ms at 24 s of 60 .2/5."), "LS4 BROWSE, a stick, TRACK, > held: the song is in the headphones, from two fifths of it");
    usleep(300000); const float at = lsh_second(); MCHECK(at > 24 && at < 29 && ke_open("Alpha") == 1, "LS5 it is that place, and its file is open once");
    mk_turn(1); usleep(900000); const float on = lsh_second(); MCHECK(on > at + 2.8f && on < at + 6, "LS6 TURN while it is held: on in the song");
    printf("    heard at second %.1f, then %.1f\n", at, on);
    mk_key(CALL_, 1, 2, 0); MCHECK(lsh_wait(0, 200) && (usleep(200000), lsh_last == 0) && !ke_open("Alpha") && g_onkey_calls == oc && lsh_is(""), "LS7 let go: silent, its file is closed, and the player heard none of it");
    mx_again(); MCHECK(mx_log("BRW_VIEW level=3 .* cur=0 "), "LS7b the cursor stayed on its song"); mk_turn(1); mx_again(); MCHECK(mx_log("BRW_VIEW level=3 .* cur=1 "), "LS8 and now TURN is the cursor's again"); mk_turn(-1);
    mk_key(CALL_, 2, 0, 0); lsh_wait(1, 3000); mk_key(0x8002, 0, 0, 0); usleep(250000); MCHECK(lsh_last == 0 && !ke_open("Alpha"), "LS9 the right side's key too; USB STOP closes the file while the key is still held"); mk_key(0x8002, 0, 2, 0); mk_key(CALL_, 2, 2, 0); mx_press(0x0208, 0);        /* that closed the list too: open again */
    mk_key(CALL_, 1, 0, 0); MCHECK(lsh_wait(1, 3000), "LS10 there again"); mx_press(0x0208, 0); usleep(250000); MCHECK(lsh_last == 0 && !ke_open("Alpha"), "LS10b the list closes: gone too"); mk_key(CALL_, 1, 2, 0); lsh_is("");
    mx_press(0x0208, 0); oc = g_onkey_calls; mk_key(0x4103, 1, 0, 0); mk_key(CALL_, 1, 0, 0); usleep(400000); mk_key(CALL_, 1, 2, 0); mk_key(0x4103, 1, 2, 0); MCHECK(lsh_is("P1R1") && lsh_last == 0, "LS11 with SHIFT it is the player's own call");
    MCHECK(lsh_peak < STRIP_GAIN * 0.95f && lsh_peak > 0.05f, "LS12 never louder than a deck with TRIM in the middle");
    mx_mark(); mk_turn(1); mk_key(CALL_, 1, 0, 0); MCHECK(mx_log("LISTEN not: reason 1"), "LS13 a song whose file is not there: said, nothing else"); mk_key(CALL_, 1, 2, 0);
    SETKEY("preview", "off"); usleep(900000); MCHECK(W32(PHONES_SLOT_UPDATE) == A_PHONES_UPDATE, "LS14 preview = off: the hook is gone");
    SETKEY("preview", "on"); usleep(900000); mk_turn(-1); mk_key(CALL_, 1, 0, 0); MCHECK(lsh_wait(1, 3000), "LS15 and on again"); mx_mark(); mx_press(0x4310, 1); MCHECK(mx_log("BRW_LOAD deck=1 .*Alpha"), "LS15b LOAD 1 while it is held: that song on deck 1"); mk_key(CALL_, 1, 2, 0); lsh_wait(0, 300);
    MCHECK(!lsh_wrong && lsh_calls > 3000, "LS16 all that time the master and the booth came back bit for bit, and nothing was written beside the headphones' sum");
done:
    g_onkey_extra = NULL; lsh_on = 0; pthread_join(th, NULL);
    system("grep -E 'LISTEN' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    return mx_result();
}
