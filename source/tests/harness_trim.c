/* harness_trim.c -- ExtendRR bench: harness modes `trim` and `trim_show` (src/mods/gain): a song's own correction in the running player.
 * Included by harness.c after harness_groove.c: the channels and the songs are deck C's stand-ins, the waveforms those of the sections.
 * How loud a song is and the way of the gain: host_loud_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define TLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define TQ_CFG(more) SETCFG("rrfx = on\nwave = on\nwave_media = /dev/shm/extendrr/cmedia\nsplash = off\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/cmedia\nmenu_dump = /dev/shm/extendrr/menu.raw\nview = player\n" more)
static struct { volatile int stop, table, other[2]; volatile float is[2], most; volatile unsigned blocks; } tq;
static void tr_song(const char *ex, int low, int mid, int high)
{
    FILE *f = fopen(ex, "r+b"); if (!f) return;
    fseek(f, 52, SEEK_SET); for (int i = 0; i < 30000; i++) { fputc(low, f); fputc(mid, f); fputc(high, f); } fclose(f);
}
static void *tr_audio(void *arg)                 /* both channels, a block each, as the mixer does it: how much of its deck's sound comes out */
{
    struct timespec t; double t0 = 0, now; float was[2] = { 0, 0 }; unsigned at[2] = { 0, 0 }; (void)arg;
    for (unsigned n = 0; !tq.stop; ) {
        clock_gettime(CLOCK_MONOTONIC, &t); now = (double)t.tv_sec + t.tv_nsec / 1e9; if (!t0) t0 = now;
        for (; (double)n * 64 / 44100 < now - t0; n++) for (int d = 0; d < 2; d++) {
            float f = 1; int other = 0, plays = d ? jf_play2 : jf_play;
            for (int i = 0; i < 128; i++) dq_own[d][i] = plays ? 0.2f * cosf((float)(n * 64 + (unsigned)i / 2) * (d ? 0.013f : 0.011f)) : 0;
            memcpy((char *)cv_ic[d] + IC_FADE_NOW, &f, 4); memcpy((char *)cv_ic[d] + IC_FADE_TO, &f, 4); memcpy((char *)cv_ic[d] + IC_FADE_TO + 4, &f, 4);
            ((void (*)(void *, int))(uintptr_t)W32(MIXCH_SLOT_UPDATE))(cv_ic[d], 64);
            for (int i = 0; i < 128; i++) {
                if (dq_out[d][i] != dq_own[d][i]) other = 1;
                if (fabsf(dq_own[d][i]) < 0.1f) continue;
                unsigned here = n * 64 + (unsigned)i / 2, gap = here > at[d] ? here - at[d] : 1;      /* a step for each sample: the quiet ones between are left out */
                float is = dq_out[d][i] / dq_own[d][i], step = was[d] ? fabsf(is - was[d]) / (float)gap : 0; was[d] = is; at[d] = here; if (step > tq.most) tq.most = step;
            }
            if (!plays) was[d] = 0;
            tq.other[d] = other; tq.is[d] = was[d]; tq.blocks++;
            if (((uint32_t *)(uintptr_t)W32(MIXCH_ROUTE + 4 * d))[1] != (uint32_t)(uintptr_t)dq_own[d]) tq.table++;
        }
        usleep(700);
    }
    return NULL;
}
static int trim_mode(const char *mode)
{
    static const uint16_t AT[] = { 1, 353 }; static const uint8_t KIND[] = { 1, 6 }; pthread_t th; char p[200]; int show = !strcmp(mode, "trim_show"); float g, trim = .5f;
    fails = 0; dq_player();
    for (int d = 0; d < 2; d++) dt_rd[d][1] = (uint32_t)(uintptr_t)cv_impl[d];      /* the two songs that have a waveform, as harness_groove.c */
    dl_words();                                  /* the channel's function behind its real first words (harness_deckleft.c) */
    phr_files(SX_ALPHA, "/Contents/Alpha Night.mp3", 400, AT, KIND, 2); tr_song(SX_ALPHA "/ANLZ0000.2EX", 50, 38, 18);
    phr_files(SX_BETA, "/Contents/beta.wav", 400, AT, KIND, 2); tr_song(SX_BETA "/ANLZ0000.2EX", 40, 30, 14);
    { float *tc = (float *)0x3d2ba8; dq_page(0x3d2ba8); dq_page(0x3d2ba8 + 1020); for (int i = 0; i < 256; i++) tc[i] = powf(10, (i - 255) * 8.79f / 128 / 20); W32(A_TRIM_CURVE + 127 * 4) = TRIM_CURVE_G127; W32(A_TRIM_CURVE + 255 * 4) = TRIM_CURVE_G255; }
    for (int d = 0; d < 2; d++) memcpy((char *)cv_ic[d] + IC_TRIM, &trim, 4);
    jf_play = 1; jf_play2 = 0; cv_fader(0, 1); cv_fader(1, 0);
    if (show) TQ_CFG("trim_helper = show\n"); else TQ_CFG("trim_helper = auto\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, tr_audio, NULL);
    for (int i = 0; i < 200 && !(TLOG("TRIM deck 1: this song") && TLOG("TRIM deck 2: this song")); i++) cv_play(100);
    cv_play(1500); system("grep -E 'TRIM|FADE|WAVE deck' /dev/shm/extendrr/extendrr.log | sed 's/^/     | /'");
    MCHECK(TLOG("TRIM deck 1: this song is at -10\\.") && TLOG("TRIM deck 2: this song is at -12\\."), "TR1 both songs are known from their waveforms, the second one is quieter");
    if (show) {
        MCHECK(W32(MIXCH_SLOT_UPDATE) == A_MIXCH_UPDATE && !tq.other[0] && !TLOG("by itself"), "TR2 SHOW: nothing of ours is in the channels, every sample is the player's own");
        int (*gs)(char *, size_t) = (int (*)(char *, size_t))ar_find("xrr_gain_says"); char t[24] = "";
        MCHECK(gs && gs(t, sizeof t) < 0 && !TLOG("REFUSED word"), "TR3 SHOW: a small difference, no message");
        trim = .53f; memcpy((char *)cv_ic[1] + IC_TRIM, &trim, 4); cv_play(900); MCHECK(gs && gs(t, sizeof t) == 1 && !strncmp(t, "TRIM +", 6), "TR3b TRIM of the next deck is turned: it counts, also for a small difference");
        cv_play(6000); MCHECK(gs && gs(t, sizeof t) < 0, "TR3c the knob is left alone and the difference is small: the message goes");
        trim = .3f; memcpy((char *)cv_ic[1] + IC_TRIM, &trim, 4); cv_play(9000); MCHECK(gs && gs(t, sizeof t) == 1 && !strncmp(t, "TRIM +", 6), "TR3d far too quiet: it says so for as long as it is");
    } else {
        MCHECK(TLOG("TRIM deck 1: heard already") && TLOG("TRIM deck 2: \\+[23]\\.[0-9] dB by itself") && !TLOG("TRIM_REFUSED"), "TR2 AUTO: the song that is heard stays as it is, the other one gets its correction");
        MCHECK(!tq.other[0], "TR3 deck 1: every sample is the player's own");
        jf_play2 = 1; cv_fader(1, 1); cv_play(1500); g = tq.is[1]; snprintf(p, sizeof p, "TR4 deck 2 comes in with it: x %.3f", (double)g); MCHECK(g > 1.25f && g < 1.5f, p);
        tq.most = 0; cv_play(4000); MCHECK(fabsf(tq.is[1] - g) < .0001f && tq.most < 0.00001f, "TR5 while it is heard nothing changes");
        cv_fader(1, 0); cv_play(800); cv_fader(1, 1); cv_play(800); MCHECK(fabsf(tq.is[1] - g) < .0001f, "TR6 fader down and up again: the same");
        tq.most = 0; TQ_CFG("trim_helper = off\n"); cv_play(3000); snprintf(p, sizeof p, "TR7 OFF while it is heard: back over a second, the largest step %.6f a sample", (double)tq.most); MCHECK(!tq.other[1] && tq.most < 0.00005f, p);
        cv_fader(1, 0); jf_play2 = 0; TQ_CFG("trim_helper = auto\n"); cv_play(2500); jf_play2 = 1; cv_fader(1, 1); cv_play(1200); MCHECK(fabsf(tq.is[1] - g) < .001f, "TR8 on again, the deck not heard: its correction is back");
        tq.most = 0; TQ_CFG("trim_helper = auto\nmods = off\n"); cv_play(3500); MCHECK(!tq.other[1] && tq.most < 0.00005f, "TR9 all mods off: the song as it is, without a step");
        snprintf(p, sizeof p, "TR10 all the time the player's table says where its own sound lies (%d of %u blocks not)", tq.table, tq.blocks); MCHECK(!tq.table && tq.blocks > 5000, p);
    }
    tq.stop = 1; pthread_join(th, NULL);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
