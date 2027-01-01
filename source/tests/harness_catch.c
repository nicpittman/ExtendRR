/* harness_catch.c -- ExtendRR bench: harness modes `catch` and `catch_refused` (src/mods/samples/ctc_*.c, catch.c). Included by harness.c
 * after the groovebox: the player with its decks and keys is harness_deckc.c's, its words for the pads harness_samples.c's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The ARM library, and an audio thread that does what the player's does, block for block and in time. Deck 1's sound is a click on each of
 * its beats. No folder SAMPLES: all eight pads are empty. What CATCH adds to a silent master is measured against deck 1's beats.
 */
static struct { volatile int stop, hits, worst_us, sum_us, least, most; volatile unsigned added, calls; volatile float top; } cc;
static double cc_off(double pos)                 /* samples since the last beat before pos */
{
    double last = 1e9;
    for (int k = 0; k < 400; k++) { double a = pos - (jf_beats[k][1] + jf_bp[1]) * 44.1; if (a >= 0 && a < last) last = a; }
    return last;
}
static double cc_near(double pos)                /* samples from the nearest beat, before it: less than 0 */
{
    double best = 1e9;
    for (int k = 0; k < 400; k++) { double a = pos - (jf_beats[k][1] + jf_bp[1]) * 44.1; if (fabs(a) < fabs(best)) best = a; }
    return best;
}
static void cc_block(void)
{
    static float sum[128]; static uint8_t talk[64]; static unsigned last; double pos = dq_pos(0), in = cc_off(pos), next = cc_off(pos + 64);
    for (int i = 0; i < 64; i++) { double a = in + i; if (next < 64 && i >= 64 - next) a = i - (64 - next); dq_own[0][2 * i] = dq_own[0][2 * i + 1] = jf_play && a < 160 ? 0.8f * (1 - (float)a / 160) : 0; }
    memset(sum, 0, sizeof sum); dq.blocks++;
    ((void (*)(void *, float *, int))0x76298)(talk, sum, 64); cc.calls++;
    for (int i = 0, some = 0; i < 64; i++) {
        float v = fabsf(sum[2 * i]); unsigned at = dq.blocks * 64 + (unsigned)i;
        if (v > cc.top) cc.top = v;
        if (v != 0 && !some) { some = 1; cc.added++; }
        if (v < 0.05f || at - last < 6000) { if (v >= 0.05f) last = at; continue; }
        double off = cc_near(pos + i);
        int us = (int)(fabs(off) / 44.1 * 1000), is = (int)(off / 44.1 * 1000); cc.sum_us += is; if (!cc.hits || is < cc.least) cc.least = is; if (!cc.hits || is > cc.most) cc.most = is; cc.hits++; if (us > cc.worst_us) cc.worst_us = us; last = at;
    }
}
static void *cc_audio(void *arg)
{
    struct timespec t; double t0 = 0, now; unsigned n0 = 0; (void)arg;
    while (!cc.stop) {
        clock_gettime(CLOCK_MONOTONIC, &t); now = (double)t.tv_sec + t.tv_nsec / 1e9;
        if (!t0 || now - t0 - (double)(dq.blocks - n0) * 64 / 44100 > 0.5) { t0 = now; n0 = dq.blocks; }
        while ((double)(dq.blocks - n0) * 64 / 44100 < now - t0) cc_block();
        usleep(700);
    }
    return NULL;
}
static void cc_wait(int ms) { unsigned to = cc.calls + (unsigned)(ms * 0.689); for (int i = 0; i < 6000 && cc.calls < to; i++) usleep(5000); }
static void cc_new(void) { cc.hits = cc.worst_us = cc.sum_us = cc.least = cc.most = 0; cc.added = 0; cc.top = 0; }
static int cc_hold(int ch) { int n = g_onkey_calls; mk_key(0x4112, (unsigned)ch, 0, 0); usleep(700000); mk_key(0x4112, (unsigned)ch, 2, 0); usleep(300000); return g_onkey_calls - n; }
static int cc_mode(const char *mode)
{
    static const uint32_t SW[][2] = SMP_WORDS, BW[][2] = SMP_BEAT_WORDS; pthread_t th; int n, refused = !strcmp(mode, "catch_refused");
    fails = 0; ffb_init(); ffb_x = ffb_y = 0; dq_player();
    dq_page(0x76298); W32(0x55158) = 0xeb00844eu;
    { uint32_t *w = (uint32_t *)0x76298; w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)gqs_att; __builtin___clear_cache((char *)w, (char *)(w + 4)); }
    sc_objects(); dq_page(0x26e618); up_page(0x470f00); stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618;
    for (unsigned i = 0; i < sizeof SW / sizeof *SW; i++) { dq_page(SW[i][0]); W32(SW[i][0]) = SW[i][1]; }
    for (unsigned i = 0; i < sizeof BW / sizeof *BW; i++) if (W32(BW[i][0]) != BW[i][1]) printf("    0x%x holds %08x, not %08x\n", (unsigned)BW[i][0], (unsigned)W32(BW[i][0]), (unsigned)BW[i][1]);
    if (refused) W32(0x66cb0) = 0x010d6cbcu;
    GQ_CFG("groove = off\nsample_pad = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, cc_audio, NULL); usleep(4000000);
    if (refused) {
        MCHECK(GLOG("CATCH is not for this player: 0x66cb0") && GLOG("CORE_READY") && GLOG("MODULE sample_pad ON"), "CTR1 the table of the decks' sound is another one: refused, the log says which word, the sample pad stays");
        MCHECK(!GLOG("SAMPLES ready") && cc_hold(1) == 2 && dq_tap(0x4117, 1, 0) == 2 && !cc.added, "CTR2 no sound on the stick: HOT CUE held and the pads are the player's, as without CATCH");
        goto done;
    }
    MCHECK(GLOG("CATCH ready: the last 23 s of both decks, 8 MB") && GLOG("SAMPLES ready"), "CT1 no folder SAMPLES: it is there all the same");
    MCHECK(dq_tap(0x4117, 1, 0) == 2 && !cc.added, "CT2 not opened: the pads are the player's, not one sample changed"); cc_wait(9000);
    n = cc_hold(1); n += dq_tap(0x4117, 1, 0); cc_wait(2500); MCHECK(!n && GLOG("CATCH pad 1: 4 bars of deck 1"), "CT3 HOT CUE held, pad 1: four bars are caught, the player gets nothing of it");
    cc_wait(1500); MCHECK(!cc.added, "CT4 ready and silent");
    n = dq_tap(0x4117, 1, 0); cc_wait(1500); cc_new(); cc_wait(14000); printf("    %d clicks in 14 s, worst %d us from deck 1's beats (%d to %d, mean %d), peak %.3f\n", cc.hits, cc.worst_us, cc.least, cc.most, cc.hits ? cc.sum_us / cc.hits : 0, cc.top);
    MCHECK(!n && cc.hits >= 14 * 140 / 60 - 2 && cc.hits <= 14 * 140 / 60 + 2 && cc.worst_us < 2000 && cc.top > 0.1f && cc.top < 0.45f, "CT5 the pad again: its clicks lie on deck 1's beats, over the seam too");
    dq_put(0, dq_pos(0), 1.04); cv_stat[0][5] = 14565; ((uint8_t *)cv_stat[0])[46] = 0; cc_wait(4000); cc_new(); cc_wait(7000); printf("    4 %% faster: %d clicks, worst %d us (%d to %d)\n", cc.hits, cc.worst_us, cc.least, cc.most);
    MCHECK(cc.hits >= 15 && cc.worst_us < 2000, "CT6 the tempo moved: the loop with it");
    jf_play = 0; cv_stat[0][1] = 3; cc_wait(1000); cc_new(); cc_wait(5000); MCHECK(cc.hits >= 10 && cc.top > 0.1f, "CT7 the deck stopped: the loop goes on");
    mk_key(0x4103, 1, 0, 0); n = dq_tap(0x4112, 1, 0); mk_key(0x4103, 1, 2, 0); cc_wait(300); cc_new(); cc_wait(1000); MCHECK(!n && !cc.added && GLOG("CATCH all loops end"), "CT8 SHIFT + HOT CUE: it ends, and the master is the player's bit for bit");
done:
    MCHECK(!GLOG("CRASH|SIGSEGV"), "CT9 nothing broke");
    system("grep -E 'CATCH|SAMPLES|SIG|CRASH' /dev/shm/extendrr/extendrr.log | cut -c1-200 | tail -20 | sed 's/^/    | /'");
    cc.stop = 1; pthread_join(th, NULL);
    printf("RESULT %s\n", fails ? "FAIL" : "ALL_PASS");
    return fails ? 1 : 0;
}
