/* harness_automix.c -- ExtendRR bench: harness modes `automix` (from one song to the next, a hand, off) and
 * `automix_refused` (src/mods/automix); `automix_stacked`, `automix_double` and `automix_vj` are harness_autoview.c. Included by harness.c after harness_glide.c, _cdjview.c and _fade.c, and before
 * harness_radio.c, which plays on the same decks.
 *
 * What is decided when is a host test with hundreds of mixes (host_automix_test.c). Here the ARM library itself, once
 * through: the stick's songs, the player's load, PLAY, pause and tempo with the values it uses, the one patched word, our
 * gain in the samples, the window's place. Both decks play harness_jump.c's 140 BPM grid at the tempo they are set to.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define AX_BEATS 140                             /* a song: lines at beat 0, 64, 128 */
#define AX_BEAT  18900
static volatile int ax_slow = 40, ax_master = -1, ax_syncs, ax_auto, ax_heard, ax_end, ax_state[2] = { 1, 1 }, ax_busy[2], ax_loads, ax_plays, ax_pauses, ax_bad, ax_audio; static volatile uint32_t ax_id[2];
static volatile double ax_high[2] = { 1, 1 }, ax_low[2] = { 1, 1 }, ax_step, ax_err, ax_start;
static double ax_beat(int d) { return ((double)jf_now_pos(d) / 44.1 - 74) / (6000000.0 / 14000); }
static int ax_isplay(void *dj, int ch) { if (dj != (void *)fake_dj) ax_bad++; return ch ? jf_play2 : jf_play; }
static void ax_play(void *dj, int ch, int a, int b, int c, int e)
{
    ax_plays++; if (dj != (void *)fake_dj || ch < 0 || ch > 1 || a || b != 1 || c || e != 1 || ax_state[ch & 1] != 18) ax_bad++;
    ax_start = ax_beat(ch ^ 1);
    jf_put(ch, jf_now_pos(ch), 6); if (ch) jf_play2 = 1; else jf_play = 1;
}
/* what is heard of a deck is only its echo: that has no bass, comes from our own memory and goes on when the deck stops (automix/echo_dsp.h) */
static int ax_echo(int ch) { return fabs(ax_low[ch]) < .002 && !system("grep 'AUTOMIX_PLAN' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q 'PLAN echo'"); }
static void ax_pause(void *dj, int ch, int a, int b, int c)
{
    ax_pauses++; if (dj != (void *)fake_dj || ch < 0 || ch > 1 || a != 1 || b != 1 || c) ax_bad++;
    if (ax_high[ch & 1] > .001) { double hi = ax_high[ch & 1], lo = ax_low[ch & 1]; int echo = ax_echo(ch & 1); printf("INFO deck %d stops with %.4f high, %.4f low%s\n", ch + 1, hi, lo, echo ? ": its echo" : ""); if (!echo) ax_bad += 100; }      /* never stopped while it is heard */
    long at = jf_now_pos(ch); if (ch) jf_play2 = 0; else jf_play = 0;
    jf_put(ch, at, 0);
}
static int ax_load(int ch, const uint8_t *id, int how)
{
    if (ch < 0 || ch > 1 || how != 3 || id[1] != 2 || ax_state[ch & 1] == 7 || (ch ? jf_play2 : jf_play)) { ax_bad++; return 0; }
    ax_loads++; ax_busy[ch] = ax_slow; memcpy((void *)&ax_id[ch], id + 4, 4); ax_state[ch] = 7;
    return 1;
}
static void ax_sync(void *dj, int ch, int on)    /* the SYNC key's function: off, the tempo it held stays (gf_held) */
{
    ax_syncs++; if (dj != (void *)fake_dj || ch < 0 || ch > 1 || on < 0 || on > 1) { ax_bad++; return; }
    if (tm_synced[ch] && !on && gf_held[ch] == 99999) gf_held[ch] = tm_tempo[ch];
    tm_synced[ch] = on;
}
static void *ax_run(void *arg)                   /* the player's own time: records, the end of a song; and the sound, block by block */
{
    double was[2] = { 1, 1 }; (void)arg;
    for (int n = 0; !ax_end; n++) {
        for (int d = 0; d < 2; d++) {
            uint8_t *s = (uint8_t *)cv_stat[d]; int on = d ? jf_play2 : jf_play;
            if (ax_state[d] == 7 && !--ax_busy[d]) { jf_put(d, 74 * 441 / 10 + 40, 0); ax_state[d] = 18; if (ax_auto) { if (d) jf_play2 = 1; else jf_play = 1; ax_heard += ax_high[d] > .001; } }        /* auto: AUTO CUE is off, a loaded song plays */
            if (on && jf_now_pos(d) > AX_BEATS * AX_BEAT) { if (d) jf_play2 = 0; else jf_play = 0; jf_put(d, AX_BEATS * AX_BEAT, 0); on = 0; }
            cv_load(d, (unsigned)ax_state[d], ax_id[d]);
            p32(s, 8, AX_BEATS * 60000 / 140); p32(s, 12, (uint32_t)(jf_now_pos(d) * 10 / 441)); p32(s, 4, ax_state[d] != 18 ? 0 : on ? 2 : 3); p32(s, 20, gf_bpm(0, d, 1)); p32(s, 24, 14000); s[33] = 10; s[46] = 0x10; s[48] = (uint8_t)((tm_synced[d] ? 0x10 : 0) | (ax_master == d ? 8 : 0));
            double rate = 44.1 * (1 + gf_tempo(d) / 10000.0); volatile double *r = d ? &jf_rate2 : &jf_rate;
            if (*r != rate) { long at = jf_now_pos(d); if (jf_ms() >= jf_hold[d]) jf_put(d, at, 0); *r = rate; }        /* from here on, not since the start */
            for (int i = 0; i < 256; i++) fd_src[d][2 * i] = fd_src[d][2 * i + 1] = i & 1 ? .5f : 0;       /* half of it the lowest there is, half the highest */
            ((void (*)(void *, int))(uintptr_t)W32(0x3c9418))(fd_ch[d], 256);
            ax_high[d] = 2 * (fd_buf[d][510] - fd_buf[d][508]) * (fd_buf[d][510] > fd_buf[d][508] ? 1 : -1); ax_low[d] = 2 * (fd_buf[d][510] + fd_buf[d][508]);
            if (on && fabs(ax_high[d] - was[d]) > ax_step) ax_step = fabs(ax_high[d] - was[d]);
            was[d] = ax_high[d];
        }
        if (jf_play && jf_play2 && ax_high[0] > .02 && ax_high[1] > .02) { double e = ax_beat(1) - ax_beat(0); e = fabs(e - (double)(long)(e + (e < 0 ? -.5 : .5))) * 428.6; if (e > ax_err) ax_err = e; }
        ax_audio++; usleep(5800);
    }
    return NULL;
}
static int ax_until(int (*what)(void), int ms) { for (; ms > 0; ms -= 40) { if (what()) return 1; cv_play(40); } return 0; }
static int ax_loaded2(void) { return ax_state[1] == 18; }
static int ax_loaded1(void) { return ax_state[0] == 18 && !jf_play; }
static int ax_both(void) { return jf_play && jf_play2; }
static int ax_only2(void) { return !jf_play && jf_play2; }
static int ax_heard1(void) { return jf_play && jf_play2 && ax_high[0] > .2; }
static int ax_never(void) { return 0; }
static int ax_box(void) { return ffb_var.yres == 114 && ffb_y == 94 && ((ffb_var.xres == 368 && ffb_x == 300) || (ffb_var.xres == 272 && ffb_x == 410)) && ffb_blank == FB_BLANK_UNBLANK; }          /* automix_place.h: the playhead on the left, or in the middle */
static int ax_log(const char *pat, int ms) { char c[300]; snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); for (; ; ms -= 200) { if (!system(c)) return 1; if (ms <= 0) return 0; cv_play(200); } }
static int ax_tap(unsigned id, unsigned ch, int shift, int ms)       /* how many of the two events the player got */
{
    if (shift) mk_key(0x4103, 1, 0, 0);
    int n = g_onkey_calls;
    mk_key(id, ch, 0, 0); cv_play(ms); mk_key(id, ch, 2, 0); n = g_onkey_calls - n;
    if (shift) mk_key(0x4103, 1, 2, 0);
    return n;
}
static void ax_knob(unsigned id, unsigned ch, float v) { static uint8_t b[40]; memset(b, 0, sizeof b); b[8] = id & 0xff; b[9] = (uint8_t)(id >> 8); b[10] = (uint8_t)ch; b[11] = 5; memcpy(b + 16, &v, 4); ((int (*)(void *, void *))(uintptr_t)W32(0x4771d4))((void *)0x1234, b); }
static void ax_cfg(const char *more)
{
    char c[500]; snprintf(c, sizeof c, "rrfx = on\nwave = off\nbrowse = on\nbrowser = mods\nbrowse_settle_ms = 300\nsplash = off\nbrowse_media = " MX_MEDIA "\nmenu_fb = " FAKEFB1 "\n%s", more);
    SETCFG(c);
}
static void rd_code(uintptr_t at, const uint32_t *w, int n, void *fn)        /* the known words, then on to fn with the caller's registers */
{ memcpy((void *)at, w, (size_t)n * 4); W32(at + 4 * (uintptr_t)n) = (uint32_t)(uintptr_t)fn; __builtin___clear_cache((char *)at, (char *)at + 4 * n + 4); }
static int ax_start_player(pthread_t *th, int refused, const char *cfg)     /* a song stands on deck 1, the library is loaded. 0 = done */
{
    static const uint32_t F[][2] = { FADE_CODE }; static uint32_t objs[2];
    tm_engine(); pr_sites(); cv_setup(); cv_mixer(1); pr_calls();
    static const uint32_t G[4][3] = { { 0x236990, 0x05930014, 0x012fff1e }, { 0x2369d0, 0x05930018, 0x012fff1e }, { 0x236a50, 0x05d30021, 0x012fff1e }, { 0x276eb0, 0xe7c43210, 0xe5c4302e } };
    for (int i = 0; i < 4; i++) { fd_page(G[i][0]); W32(G[i][0]) = G[i][1]; W32(G[i][0] + 4) = G[i][2]; }
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) { fd_page(F[i][0] & ~0xfffu); W32(F[i][0]) = F[i][1]; }
    static const uint32_t B[] = { 0xe59fc004, 0xe12fff3c, 0xe8bd8038 };
    memcpy((void *)0x79b14, B, sizeof B); W32(0x79b20) = (uint32_t)(uintptr_t)fd_update; fd_page(0x3c9000); W32(0x3c9418) = 0x79b08;
    for (int d = 0; d < 2; d++) { fd_ch[d][0] = 0x3c9410; fd_ch[d][0x14 / 4] = (uint32_t)d; fd_ch[d][0x20 / 4] = (uint32_t)(uintptr_t)fd_buf[d]; }
    stub(0x43ec8, (void *)gf_set); stub(0x43f80, (void *)gf_get); stub(0x44248, (void *)gf_free);
    stub(0x5b51c, (void *)gf_bpm); W32(0x5b51c + 8) = 0xe3500000u; W32(0x5b51c + 12) = 0xe24dd014u;
    fd_words();
    {   /* each: the player's first words, its registers and stack given back, then the stand-in */
        static const uint32_t play[] = { 0xe92d4ff0, 0xe24dd004, 0xe1a00000, 0xe1a05001, 0xe1a04002, 0xe1a06003, 0xe28dd004, 0xe8bd4ff0, 0xe51ff004 },
            pause[] = { 0xe92d47f0, 0xe1a05001, 0xe1a00000, 0xe1a04002, 0xe1a06003, 0xe5dd8020, 0xe8bd47f0, 0xe51ff004 },
            is[] = { 0xe92d40f8, 0xe1a05001, 0xe8bd40f8, 0xe51ff004 },
            sync[] = { 0xe92d41f0, 0xe1a05001, 0xe1a00000, 0xe1a04002, 0xe8bd41f0, 0xe51ff004 },
            load[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001, 0xe1a00004, 0xe28dd048, 0xe8bd41f0, 0xe51ff004 };
        fd_page(0x138000);
        rd_code(0x43600, play, 9, (void *)ax_play); rd_code(0x437a0, pause, 8, (void *)ax_pause);
        rd_code(0x439e0, is, 4, (void *)ax_isplay); rd_code(0x138ae4, load, 8, (void *)ax_load);
        fd_page(0x48000); fd_page(0x278000); rd_code(0x48c9c, sync, 6, (void *)ax_sync); W32(0x2780c4) = 0xe1a02005u; W32(0x2780c8) = 0xebf742f3u; jf_tramp(0x5bbe4, 0xe590005c, 0xe3500000, 0, (void *)gf_sync);
    }
    __builtin___clear_cache((char *)0x43000, (char *)0x45000); __builtin___clear_cache((char *)0x79000, (char *)0x7a000);
    if (refused) W32(0x27794c) = 0xebf72f94u;
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);                  /* the PLAY screen is up */
    sc_objects();
    for (int d = 0; d < 2; d++) { objs[d] = (uint32_t)(uintptr_t)sc_pl[d]; *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj; ((uint8_t *)sc_inn[d])[0x99] = 0; }
    { uint32_t *ui = (uint32_t *)(uintptr_t)W32(0x187266c); ui[0x3c / 4] = (uint32_t)(uintptr_t)objs; ui[0x44 / 4] = 2; }
    system("rm -rf " MX_MEDIA "; mkdir -p " MX_DIR "/PIONEER/rekordbox"); mx_pdb(200);
    jf_noise = 1; jf_play = jf_play2 = 0; tm_row_[0] = tm_row_[1] = 1; gf_set((void *)fake_dj, 0, .2f); gf_set((void *)fake_dj, 1, -.1f);      /* deck 1 at + 2 %, the slider of deck 2 at - 1 % */
    jf_put(0, 10 * AX_BEAT, 0); jf_put(1, 0, 0); ax_id[0] = 101; ax_state[0] = 18;
    pthread_create(th, NULL, ax_run, NULL);
    ax_cfg(cfg);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    return 0;
}
static int automix_mode(const char *mode)
{
    int fails = 0, refused = !strcmp(mode, "automix_refused"); pthread_t th; uint32_t word;
    if (ax_start_player(&th, refused, refused ? "automix = on\n" : "automix_key = off\n")) return 2;
    cv_play(1500); word = W32(0x3c9418);
    if (refused) {
        MCHECK(ax_log("AUTOMIX_REFUSED 0x27794c holds ebf72f94, expected ebf72f93", 0) && ax_log("MODULE automix REFUSED", 0), "AXR1 the pause of the PLAY key is not the known one: refused, logged");
        jf_play = 1; cv_play(3000);
        MCHECK(word == 0x79b08 && !ax_loads && !ax_plays && !ax_log("AUTOMIX ready", 0) && !ax_box(), "AXR2 nothing is patched, nothing is loaded, no window");
        MCHECK(ax_tap(0x410a, 1, 1, 60) == 2, "AXR3 SHIFT + SYNC is the player's");
        goto done;
    }
    jf_play = 1; cv_play(1200);
    for (int v = 0; v < 3; v++) if (!strcmp(mode, v == 0 ? "automix_stacked" : v == 1 ? "automix_double" : "automix_vj")) { fails += av_views(v); goto done; }      /* (harness_autoview.c) */
    MCHECK(word == 0x79b08 && !ax_loads && !ax_log("AUTOMIX ready", 0) && ax_tap(0x410a, 1, 1, 60) == 2, "AX1 both off: the word is the player's, SHIFT + SYNC too, a song plays and nothing happens");
    MCHECK(mx_log("open rc=0, tracks 200 \\(rc=0\\)"), "AX2 bench: the stick is read, 200 songs");
    jf_put(0, 40 * AX_BEAT, 0);
    ax_cfg("automix = on\nautomix_style = quick\n");
    MCHECK(ax_log("AUTOMIX ready", 4000) && W32(0x3c9418) != 0x79b08 && ax_log("AUTOMIX on", 6000), "AX3 switched on while a song plays: ready, and only now the one word is changed");
    MCHECK(ax_until(ax_loaded2, 8000) && ax_loads == 1 && ax_log("AUTOMIX next: USB1 id [0-9]+, ", 0), "AX4 the next song is chosen and loaded on deck 2");
    MCHECK(ax_until(ax_box, 3000), "AX5 the window is there: right of the playhead, between the two waveforms");
    MCHECK(ax_until(ax_both, 45000) && fabs(ax_start - 96) < .1 && gf_tempo(1) >= 195 && gf_tempo(1) <= 205, "AX6 deck 2 starts 8 bars before deck 1's phrase ends, at its tempo (+ 2 %)");
    printf("INFO it was called at beat %.3f of deck 1, tempo %d\n", ax_start, gf_tempo(1));
    cv_play(2500); double h0 = ax_high[0], h1 = ax_high[1], l1 = ax_low[1];          /* six beats: these two keys clash, so the basses go over after eight */
    MCHECK(h1 > .05 && h0 > .8 && l1 < .02, "AX7 two and a half seconds on: the new song comes up without its bass"); printf("INFO old %.2f, new %.2f, its bass %.3f\n", h0, h1, l1);
    MCHECK(ax_until(ax_only2, 20000) && ax_pauses == 1 && ax_plays == 1, "AX8 the old song is silent, then it is stopped");
    cv_play(600); printf("INFO beats %.1f ms apart at most while both were heard, steepest %.3f of full in 5.8 ms\n", ax_err, ax_step);
    MCHECK(ax_err < 25 && ax_step < .35, "AX9 the beats stayed together, no gain jumps (a busy computer; the host test has the exact figures)");
    MCHECK(ax_until(ax_loaded1, 10000) && ax_loads == 2 && !ax_bad, "AX11 the next one is on deck 1; every call was as the player makes it");
    cv_play(1500);
    MCHECK(!memcmp(fd_src, fd_buf, sizeof fd_src), "AX10 afterwards every sample is the player's own again, on both decks");
    jf_put(1, 92 * AX_BEAT, 0); cv_play(100);
    MCHECK(ax_until(ax_heard1, 25000), "AX12 the next mix, from deck 2 to deck 1");
    h0 = ax_high[0]; ax_step = 0; int p = ax_plays + ax_pauses; ax_knob(0x5019, 2, .5f); ax_knob(0x5019, 2, .42f); cv_play(1500);
    MCHECK(!ax_log("AUTOMIX .*yours", 0) && ax_high[0] >= h0 && ax_both(), "AX13 a hand on deck 2's EQ: it only helps, the mix goes on");
    MCHECK(ax_tap(0x4102, 2, 0, 60) == 2 && ax_log("AUTOMIX .*yours \\(1, 7\\)", 1000), "AX13b CUE on deck 2: the player gets it, and the mix is the hand's"); cv_play(300); h1 = ax_high[0]; ax_step = 0;
    cv_play(1500);
    MCHECK(fabs(ax_high[0] - h1) < .02 && ax_plays + ax_pauses == p && ax_both() && ax_step < .1, "AX14 both songs go on as they are, nothing moves by itself"); printf("INFO it was %.2f and is %.2f\n", h0, ax_high[0]);
    for (int i = 10; i >= 0; i--) { cv_fader(1, i / 10.0f); cv_play(120); }
    cv_play(1200);
    MCHECK(ax_high[0] == 1 && ax_low[0] > .99 && !memcmp(fd_src, fd_buf, sizeof fd_src), "AX15 deck 2's fader goes down: deck 1 comes up, and all is the player's again");
    int l = ax_loads;
    MCHECK(ax_box() && ax_tap(0x4206, 0, 0, 100) == 2 && ax_tap(0x410a, 1, 1, 60) == 0 && !ax_until(ax_never, 400) && ax_box() && ax_tap(0x4206, 0, 0, 100) == 0, "AX16 the window came by itself: PUSH is the player's; after SHIFT + SYNC it is the window's"); cv_fader(1, 1); jf_play2 = 0; jf_put(1, 100 * AX_BEAT, 0); cv_play(400); ax_tap(0x4206, 0, 0, 100);
    for (int i = 0; i < 100 && ax_loads == l; i++) cv_play(100);
    MCHECK(ax_loads == l + 1, "AX17 and it carries on: the next song is loaded");
    MCHECK(ax_tap(0x4207, 0, 1, 60) == 0 && !ax_until(ax_never, 1000) && !ax_box() && ax_tap(0x4207, 0, 1, 60) == 2 && !ax_until(ax_never, 1500) && !ax_log("AUTOMIX off", 0), "AX18 SHIFT + BACK folds the window; once more it is a way out, the player's: Automix goes on");
    MCHECK(ax_tap(0x410a, 1, 1, 1100) == 0 && ax_log("AUTOMIX off by SHIFT . SYNC", 1500) && ax_log("SETTING automix = off|AUTOMIX off: ", 1500) && jf_play, "AX18b SHIFT + SYNC held: off, the song plays on"); cv_play(6500);
    MCHECK(!ax_box(), "AX19 the window is gone");
    MCHECK(ax_tap(0x410a, 1, 1, 60) == 0 && ax_log("AUTOMIX on by SHIFT . SYNC", 1500), "AX20 SHIFT + SYNC: on again, kept from the player");
    MCHECK(ax_tap(0x410a, 1, 0, 60) == 2, "AX21 SYNC alone is the player's");
    MCHECK(ax_tap(0x410a, 1, 1, 1100) == 0 && ax_log("AUTOMIX off by SHIFT . SYNC", 0) && jf_play, "AX23 SHIFT + SYNC held: off");
    MCHECK(!ax_bad, "AX22 no call with a value the player would not use, no song stopped while it was heard");
done:
    MCHECK(ax_log("CORE_READY", 0) && ax_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    fflush(stdout);
    system("grep -E 'AUTOMIX' /dev/shm/extendrr/extendrr.log | cut -c1-200 | tail -60 | sed 's/^/    | /'");
    ax_end = 1; pthread_join(th, NULL);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
