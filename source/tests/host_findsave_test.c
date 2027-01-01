/* host_findsave_test.c -- ExtendRR: "Find savings" (src/mods/profile/pf_save.c, pf_rank.c, pf_load.c, profile.c) with the player as numbers
 * and time twenty times as fast. The stand-in for the player is that of host_testpage_run_test.c; here it also has two processors whose
 * work follows the settings, and a sound thread that runs the test's own load. So what comes out is known before.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define main testpage_main
#include "host_testpage_run_test.c"
#undef main
#undef open
int open(const char *, int, ...);
#include "../src/mods/decks/decks.h"
#include "../src/mods/decktest/dt_songs.h"
#include "../src/mods/gfxtest/gfxtest.h"
#include "../src/mods/profile/pf_save.h"
#include "../src/mods/rest/savings.h"

/* ---- the sound thread: the finished mix, once a block ---- */
static void (*t_mix)(float *, int); static int t_mix_on, t_sound_stands, t_dirty, t_mixed;
int xrr_master_install(void) { return 0; }
int xrr_master_set_mix(int who, void (*f)(float *, int)) { CHECK(who == XRR_MASTER_TEST, "L0 the test's own place"); __atomic_store_n(&t_mix, f, __ATOMIC_RELEASE); return 0; }
void xrr_master_run(int who, int on) { (void)who; __atomic_store_n(&t_mix_on, on, __ATOMIC_SEQ_CST); }
int xrr_master_runs(int who) { (void)who; return GET(t_mix_on); }
static uint32_t t_guard; static int t_over;
void xrr_prof_guard(uint32_t us) { SET(t_over, 0); SET(t_guard, us); }
int xrr_prof_guarded(void) { return GET(t_over); }
static int t_groove; const char *xrr_groove_cost_begin(int k) { CHECK(k == 5 && !GET(t_groove), "L1 all of the Groovebox, once"); SET(t_groove, 1); return "all"; }
void xrr_groove_cost_block(void) { CHECK(GET(t_groove) == 1, "L2 it is there while it sounds"); }
void xrr_groove_cost_end(void) { SET(t_groove, 0); }
static int t_groove_on; int xrr_groove_on(void) { return GET(t_groove_on); }
static int block_us(void);
static void *sound_thread(void *a)
{
    static float lr[2 * 64], was[2 * 64]; unsigned seed = 5; (void)a;
    while (!GET(t_end)) {
        if (!GET(t_sound_stands)) {
            for (int i = 0; i < 128; i++) was[i] = lr[i] = (float)((int)((seed = seed * 1664525u + 1013904223u) >> 16) - 32768) * .5f / 32768.f;
            void (*f)(float *, int) = __atomic_load_n(&t_mix, __ATOMIC_ACQUIRE);
            if (f && GET(t_mix_on)) { f(lr, 64); __atomic_fetch_add(&t_mixed, 1, __ATOMIC_RELAXED); }
            if (memcmp(lr, was, sizeof lr)) SET(t_dirty, 1);
            uint32_t g = GET(t_guard); if (g && (uint32_t)block_us() > g) SET(t_over, 1);
        }
        real_ms(1);
    }
    return NULL;
}

/* ---- Deck 3 ---- */
static int t_xd, t_xd_st, t_xd_slow, t_xd_rc, t_xd_songs = 1, t_xd_busy;
int xd_start(int n) { if (n && GET(t_xd_rc)) return GET(t_xd_rc); if (!n && GET(t_xd) && t_xd_slow++ < 2) return -1; t_xd_slow = 0; SET(t_xd, n); SET(t_xd_st, 0); return 0; }
void xd_busy(int who, int on) { (void)who; SET(t_xd_busy, on); }
int dt_songs(struct dt_pick *p, int most, uint32_t bpm) { (void)bpm; memset(p, 0, sizeof *p * (size_t)most); return GET(t_xd_songs); }
const struct dt_pick *dt_song_turn(const struct dt_pick *p, int n, int turn) { (void)turn; CHECK(n > 0, "X0 only with a song"); return p; }
int xd_load_path(int x, const char *path) { (void)x; (void)path; SET(t_xd_st, XD_READY); return 0; }
int xd_get(int x, struct xd_info *o) { (void)x; memset(o, 0, sizeof *o); o->state = GET(t_xd_st); return GET(t_xd) ? 0 : -1; }
int xd_play(int x, int on) { (void)x; if (on) SET(t_xd_st, XD_PLAYING); return 0; }
int xd_eject(int x) { (void)x; SET(t_xd_st, 0); return 0; }
int xd_eq(int x, float a, float b, float c) { (void)x; (void)a; (void)b; (void)c; return 0; }
int xd_volume(int x, float v) { (void)x; (void)v; return 0; }
int xd_tempo(int x, int v) { (void)x; (void)v; return 0; }
int xd_master_tempo(int x, int on) { (void)x; (void)on; return 0; }

/* ---- two processors, tenths of a percent ---- */
static int t_noise, t_drift, t_alone_more, t_d3_us = 150, t_late_alone; static long t_from;
static int block_us(void) { int cdj = is("view", "cdj view"); return 600 + 20 * cdj + (GET(t_xd) ? GET(t_d3_us) : 0) + (GET(t_mix_on) ? 200 : 0) + GET(t_alone_more); }
static int busy(int c)
{
    int cdj = GET(t_mods) && is("view", "cdj view"), b = c ? 520 : 300;
    if (cdj) b += c ? 100 : 0;
    if (!c && cdj && !is("screen_rest", "on")) b += 90;              /* the player goes on drawing under it */
    if (c && !cdj && is("wave_quick", "on") && !GET(t_wave)) b -= 57;
    if (c && is("reverb_rest", "on") && GET(t_reverb)) b -= 23;
    if (GET(t_drift)) b += (int)((xrr_now_ms() - t_from) / 4000);
    if (GET(t_noise)) b += (int)(xrr_now_ms() / 1000 % 2 ? GET(t_noise) : 0);
    return b;
}
int t_open(const char *path, int how, ...)       /* what stands below /proc this moment */
{
    static double all, idle[2]; static long last; char t[1024] = "", name[] = "/tmp/rrmods-findsave.XXXXXX";
    if (!strcmp(path, "/proc/stat")) {
        long now = xrr_now_ms(); if (!last) last = now;
        double jiffies = (double)(now - last) / 10; last = now; all += jiffies;
        for (int c = 0; c < 2; c++) idle[c] += jiffies * (1000 - busy(c)) / 1000;
        snprintf(t, sizeof t, "cpu  1 0 1 1 0 0 0 0 0\ncpu0 %ld 0 0 %ld 0 0 0 0 0\ncpu1 %ld 0 0 %ld 0 0 0 0 0\nintr 5\nctxt 7\nprocs_running 1\nprocs_blocked 0\n", (long)(all - idle[0]) + 100000, (long)idle[0], (long)(all - idle[1]) + 100000, (long)idle[1]);
    } else if (!strcmp(path, "/proc/meminfo")) snprintf(t, sizeof t, "MemTotal: 500000 kB\nMemFree: 200000 kB\nBuffers: 0 kB\nCached: 20000 kB\n");
    else if (!strcmp(path, "/proc/cpuinfo")) snprintf(t, sizeof t, "Processor\t: ARMv7 Processor rev 10 (v7l)\nCPU variant\t: 0x2\nCPU part\t: 0xc09\nCPU revision\t: 10\n\nHardware\t: A Board\nRevision\t: 61012\nSerial\t\t: 00SECRET00\n");
    else if (!strcmp(path, "/proc/asound/card0/pcm0p/sub0/hw_params")) snprintf(t, sizeof t, "access: RW_INTERLEAVED\nformat: S32_LE\nchannels: 2\nrate: 44100 (44100/1)\nperiod_size: 64\nbuffer_size: 128\n");
    else return -1;
    int fd = mkstemp(name); (void)how;
    if (fd < 0) return -1;
    unlink(name); if (write(fd, t, strlen(t)) < 0) { } lseek(fd, 0, SEEK_SET);
    return fd;
}
static int t_silent;                             /* the sound stands still: no block at all */
void xrr_prof_near(struct xrr_prof_near *o)      /* 689 blocks a second, all but one of the same length */
{
    static long last; long now = xrr_now_ms(); int us = block_us() < 1390 ? block_us() : 1390, late = GET(t_late_alone) && !GET(t_mods);
    memset(o, 0, sizeof *o);
    o->blocks = (uint32_t)(last ? (now - last) * 689 / 1000 : 0); last = now;
    if (GET(t_silent)) o->blocks = 0;
    if (!o->blocks) return;
    o->us = o->blocks * (uint32_t)us; o->step[us / 25] = o->blocks - 1; o->step[late ? 60 : (us + 100) / 25]++;
    o->late = (uint32_t)late; o->close = o->late + (us + 100 > XRR_PROF_CLOSE); o->gap_us = 1500; o->waited_us = 40; o->clocks = 7 * o->blocks;
    if (GET(t_xd)) o->part[PT_DECKS] = o->blocks * (uint32_t)GET(t_d3_us);
    o->n = 2; o->top[0] = (struct xrr_prof_long){ late ? 1600 : (uint32_t)us + 100, (uint32_t)now, 1500, 40, { 0 } }; o->top[1] = o->top[0]; o->top[1].us = (uint32_t)us;
    if (GET(t_xd)) o->top[0].part[PT_DECKS] = o->top[1].part[PT_DECKS] = (uint32_t)GET(t_d3_us);
}

/* ---- the other helper's part ---- */
static int t_gx, t_gx_st[GX_PARTS], t_gx_n[GX_PARTS], t_gx_ends = GX_DONE; static char t_gx_order[16];
int xrr_gx_offered(void) { return GET(t_gx); }
int xrr_gx_takes(int p) { (void)p; return 4; }
int xrr_gx_start(int p, int quick) { char c[2] = { (char)('0' + p), 0 }; CHECK(quick == 1000 && GET(t_gx), "G0 only when it is switched on"); strcat(t_gx_order, c); SET(t_gx_n[p], 0); SET(t_gx_st[p], GX_RUNS); return 0; }
void xrr_gx_stop(void) { for (int p = 0; p < GX_PARTS; p++) if (GET(t_gx_st[p]) == GX_RUNS) SET(t_gx_st[p], GX_STOPPED); }
int xrr_gx_state(int p, struct gx_show *o)
{
    if (o) { memset(o, 0, sizeof *o); o->part = p; o->waits = p == GX_CHIP && GET(t_plays) ? 1 : 0; o->left_s = 3; }
    if (GET(t_gx_st[p]) == GX_RUNS && !(p == GX_CHIP && GET(t_plays)) && __atomic_add_fetch(&t_gx_n[p], 1, __ATOMIC_ACQ_REL) > 6) SET(t_gx_st[p], p == GX_CHIP ? GET(t_gx_ends) : GX_DONE);
    return GET(t_gx_st[p]);
}
int xrr_gx_screen(struct gx_screen *o) { memset(o, 0, sizeof *o); if (GET(t_gx_st[GX_SCREEN]) != GX_DONE) return 0; o->pages = 1; o->page[0].screen = 1; o->page[0].pictures10 = 200; o->page[0].save_known10 = 121; return 1; }
int xrr_gx_chip(struct gx_chip *o) { memset(o, 0, sizeof *o); if (GET(t_gx_st[GX_CHIP]) != GX_DONE) return 0; o->clean = 1; o->step[GX_WINDOWS].is = 1; o->step[GX_WINDOWS].cpu_us = 9000; o->step[GX_WINDOWS].chip_own_us = 500; return 1; }
int xrr_gx_songs(struct gx_songs *o) { memset(o, 0, sizeof *o); return 0; }

/* ---- the checks ---- */
static int given_back(void) { return own_back() && GET(t_mods) && !GET(t_xd) && !GET(t_xd_busy) && !GET(t_mix_on) && !GET(t_groove) && !GET(t_over) && !GET(xrr_span_users) && (!xrr_tests_deck3 || !xrr_tests_deck3()); }
static int ends(void) { int ok = close_all(); for (int i = 0; i < 300 && !given_back(); i++) real_ms(5); return ok && given_back(); }
static int starts(const char *what)              /* from the page. With the graphics chip in it, it asks all the same */
{
    static const char *const W[] = { "off", "all", "switches", "load", "sound", "facts", "graphics" }; int k = 1;
    while (strcmp(W[k], what)) k++;
    log_clear(); if (ts_start(TS_SAVINGS, k) || (GET(t_gx) && (k == 1 || k == 6) && !(until("FIND_SAVINGS asks", 3000) && kept(RRP_KEY_KNOB)))) return 0;
    return until("PROFILE_BEGIN form=1 kind=savings", 3000);
}
static double num(const char *line, const char *key)       /* of the first line with that text */
{
    double v = -999; pthread_mutex_lock(&t_mx); const char *p = strstr(t_log, line), *e = p ? strchr(p, '\n') : NULL, *k = p ? strstr(p, key) : NULL;
    if (k && e && k < e) sscanf(k + strlen(key), "%lf", &v); pthread_mutex_unlock(&t_mx); return v;
}
static int near_(double a, double b, double by) { return a > b - by && a < b + by; }
static int many(const char *s) { int n = 0; pthread_mutex_lock(&t_mx); for (const char *p = t_log; (p = strstr(p, s)); p++) n++; pthread_mutex_unlock(&t_mx); return n; }
static int before(const char *a, const char *b) { pthread_mutex_lock(&t_mx); const char *x = strstr(t_log, a), *y = strstr(t_log, b); int r = x && y && x < y; pthread_mutex_unlock(&t_mx); return r; }

static void arithmetic(void)                     /* pf_rank.c alone */
{
    struct pf_pass q[4]; struct pf_saved r[5]; char t[80]; uint32_t step[XRR_PROF_NEAR] = { 0 };
    memset(q, 0, sizeof q); memset(r, 0, sizeof r);
    static const int B[4] = { 400, 500, 510, 420 }; for (int i = 0; i < 4; i++) { q[i].busy[1] = B[i]; q[i].busy[0] = 200 + 10 * i; q[i].s.blocks = 1000; q[i].s.us = 600000; q[i].s.n = 1; q[i].s.top[0].us = 900; q[i].s.step[24] = 1000; }
    strcpy(r[0].name, "A"); pf_gain(&r[0], q); CHECK(r[0].gain[1] == 95 && r[0].spread[1] == 20 && r[0].proven[1] && !r[0].proven[0] && r[0].gain[0] == 0 && r[0].sound == 1, "N1 on, off, off, on: 9.5 points, a slow change takes itself out");
    strcpy(r[1].name, "B"); q[3].busy[1] = 580; pf_gain(&r[1], q); CHECK(!r[1].proven[1] && r[1].spread[1] == 180, "N2 smaller than what two equal quarters lie apart: not proven");
    q[3].busy[1] = 420; q[0].s.late = 1; strcpy(r[2].name, "C"); pf_gain(&r[2], q); CHECK(r[2].sound == 0, "N3 one late block with it and none without: the sound is worse");
    strcpy(r[3].name, "D"); strcpy(r[3].why, "Why"); r[4] = r[0]; strcpy(r[4].name, "E"); r[4].gain[1] = 300;
    pf_rank(r, 5); CHECK(r[0].name[0] == 'E' && r[3].name[0] == 'B' && r[4].name[0] == 'D', "N4 the largest gain first, then what is not proven, then what was not measured");
    pf_saved_line(&r[0], t, sizeof t); CHECK(!strcmp(t, "E: 30.0 points, processor 2, sound as good"), t); pf_saved_line(&r[4], t, sizeof t); CHECK(!strcmp(t, "D: not measured. Why"), t);
    pf_saved_line(&r[3], t, sizeof t); CHECK(!strcmp(t, "B: not proven. 1.5 points, chance makes 18.0"), t);
    pf_gain_one(&r[1], q + 0); strcpy(r[1].name, "Quick waveform"); r[1].gain[1] = 266; r[1].sound = 1; pf_saved_line(&r[1], t, sizeof t); CHECK(!strcmp(t, "Quick waveform: 26.6 points, processor 2, one pair, sound as good"), t); CHECK(!r[1].proven[0] && !r[1].proven[1] && r[1].how == PF_MEASURED, "N10 one on and one off: the number is shown, and it is never called proven");
    strcpy(r[1].name, "P"); r[2].proven[0] = r[2].proven[1] = 0; pf_rank(r, 5); { int p = 0, n = 0; for (int i = 0; i < 5; i++) { if (r[i].one) p = i; else if (r[i].how && !r[i].proven[0] && !r[i].proven[1] && !n) n = i; } CHECK(r[0].name[0] == 'E' && p < n, "N11 its place: after what is proven, before what is not"); }
    { static struct pf_pass a, b, c; for (int i = 0; i < 2; i++) { struct pf_pass *p = i ? &b : &a; memset(p, 0, sizeof *p); p->ms = p->done = 5000; p->mhz = i ? 900 : 1000; p->mb = i ? 100 : 120; p->of[1] = 500; p->idle[1] = i ? 100 : 300; p->s.blocks = 1000; p->s.us = i ? 800000 : 600000; p->s.step[24 + 8 * i] = 1000; p->s.late = (uint32_t)i; p->s.gap_us = i ? 1500 : 2000; p->s.n = XRR_PROF_LONG; for (int k = 0; k < XRR_PROF_LONG; k++) p->s.top[k].us = (uint32_t)(1000 + i - 20 * k); }
      memset(&c, 0, sizeof c); pf_and(&c, &a); pf_and(&c, &b); int down = c.s.n == XRR_PROF_LONG && c.s.top[0].us == 1001 && c.s.top[1].us == 1000; for (int k = 1; k < XRR_PROF_LONG; k++) down &= c.s.top[k].us <= c.s.top[k - 1].us;
      CHECK(c.busy[1] == 600 && c.ms == 10000 && c.done == 10000 && c.mhz == 950 && c.mb == 100 && c.s.blocks == 2000 && c.s.us == 1400000 && c.s.late == 1 && c.s.gap_us == 2000 && down, "N12 two pieces added up: as if they had been one stretch, the ten longest blocks of both"); }
    step[10] = 998; step[40] = 1; step[60] = 1; CHECK(pf_most(step, 1000, 999) == 1025 && pf_most(step, 1000, 500) == 275 && pf_most(step, 0, 999) == 0, "N5 999 of 1,000 blocks took no longer");
    struct pf_step s[3]; memset(s, 0, sizeof s); for (int i = 0; i < 3; i++) s[i].is = 1; s[2].snd.close = 1; CHECK(pf_holds(s, 3) == 1, "N6 the last step without a close block"); s[0].p.mb = 70; CHECK(pf_holds(s, 3) == -1, "N7 too little memory at once: none");
}
static void switches(void)
{
    char t[200]; struct ts_result r;
    CHECK(starts("switches") && until("PROFILE_END how=\"done\"", 60000), "S1 the three savings, to the end");
    snprintf(t, sizeof t, "S2 the hidden screen: %.1f points on processor 1, spread %.1f", num("PROFILE_SAVING key=screen_rest", "gain0="), num("PROFILE_SAVING key=screen_rest", "spread0=")); CHECK(near_(num("PROFILE_SAVING key=screen_rest", "gain0="), 9.0, .6) && num("PROFILE_SAVING key=screen_rest", "proven0=") == 1 && num("PROFILE_SAVING key=screen_rest", "proven1=") == 0, t);
    snprintf(t, sizeof t, "S3 the quick waveform: %.1f points on processor 2", num("PROFILE_SAVING key=wave_quick", "gain1=")); CHECK(near_(num("PROFILE_SAVING key=wave_quick", "gain1="), 5.7, .6) && num("PROFILE_SAVING key=wave_quick", "proven1=") == 1, t);
    CHECK(logged("PROFILE_SAVING key=reverb_rest name=\"Pause silent REVERB\" how=\"not measured\" why=\"Use the Beat FX REVERB once\""), "S4 the Reverb was never used: said so, not measured");
    CHECK(logged("PROFILE_QUARTER key=wave_quick nr=1 on=1 same_place=1") && logged("PROFILE_QUARTER key=wave_quick nr=2 on=0") && logged("PROFILE_QUARTER key=wave_quick nr=3 on=0") && logged("PROFILE_QUARTER key=wave_quick nr=4 on=1") && GET(t_places) >= 8, "S5 on, off, off, on, each from the same place");
    CHECK(before("text=\"Pause hidden screen: ", "text=\"Quick waveform: ") && before("text=\"Quick waveform: ", "text=\"Pause silent REVERB: not measured."), "S6 the page: the largest gain first");
    CHECK(until("TEST_END Find savings: done, 3 of 3 steps", 3000), "S6b the end is in the log"); ts_result(TS_SAVINGS, &r); CHECK(r.grade == TG_OK && strstr(r.text, "Best: Pause hidden screen") && until("TESTS_SAVED SAVED TO USB: the log and savings-1.txt", 3000), "S7 the Tests page has it in one line, the stick the file");
    CHECK(!logged("PROFILE_LOAD") && !logged("mods=off") && ends(), "S8 nothing else ran, and all is as before");
    SET(t_reverb, 1); SET(t_drift, 1); t_from = xrr_now_ms(); CHECK(starts("switches") && until("PROFILE_END how=\"done\"", 60000), "S9 again while the player gets slowly busier"); SET(t_drift, 0);
    snprintf(t, sizeof t, "S10 the same answer: %.1f and %.1f, the Reverb %.1f", num("PROFILE_SAVING key=screen_rest", "gain0="), num("PROFILE_SAVING key=wave_quick", "gain1="), num("PROFILE_SAVING key=reverb_rest", "gain1="));
    CHECK(near_(num("PROFILE_SAVING key=screen_rest", "gain0="), 9.0, .8) && near_(num("PROFILE_SAVING key=wave_quick", "gain1="), 5.7, .8) && near_(num("PROFILE_SAVING key=reverb_rest", "gain1="), 2.3, .8), t); CHECK(ends(), "S11"); SET(t_reverb, 0);
    /* a song ends in the third quarter: that saving begins again and is right all the same */
    CHECK(starts("switches") && until("PROFILE_QUARTER key=screen_rest nr=2", 30000), "S12"); SET(t_plays, 1); real_ms(150); SET(t_plays, 2);
    CHECK(until("PROFILE_END how=\"done\"", 60000) && near_(num("PROFILE_SAVING key=screen_rest", "gain0="), 9.0, .8), "S13 a song ended: that quarter again, and the number is right"); CHECK(ends(), "S14");
    CHECK(many("PROFILE_QUARTER key=screen_rest nr=1 ") == 1 && many("PROFILE_QUARTER key=screen_rest nr=2 ") == 1 && logged("said=\"A deck was stopped\" saw=\"deck 2: read 0, mode 0, state 18\""), "S14b the two before it stay, and the log says which deck and why");
    /* test16 on the player: one look in 600 found the values moving, and four savings were thrown away for "The songs were changed meanwhile" */
    SET(t_unlucky, 7); CHECK(starts("switches") && until("PROFILE_END how=\"done\"", 60000) && !logged("PROFILE_AGAIN") && near_(num("PROFILE_SAVING key=screen_rest", "gain0="), 9.0, .8), "S20 every seventh look at a deck finds it moving: nothing is measured again"); SET(t_unlucky, 0); CHECK(ends(), "S21");
    CHECK(starts("switches") && until("PROFILE_QUARTER key=screen_rest nr=1", 30000), "S22"); SET(t_menu, 1); real_ms(150); SET(t_menu, 0);
    CHECK(until("PROFILE_END how=\"done\"", 60000) && many("PROFILE_AGAIN") == 1 && logged("why=3 said=\"The menu or a list was open\"") && logged("text=\"You opened a menu or a list: one part was measured again\"") && many("PROFILE_QUARTER key=screen_rest nr=1 ") == 1 && !logged("not measured. The menu"), "S23 the menu was opened: that quarter again, and the result says so"); CHECK(ends(), "S24");
    CHECK(starts("switches") && until("PROFILE_QUARTER key=screen_rest nr=2", 30000), "S25"); for (int i = 0; i < 40 && !logged("PROFILE_SAVING key=screen_rest"); i++) { SET(t_unread, 1); real_ms(1300); SET(t_unread, 0); real_ms(120); }
    CHECK(logged("PROFILE_SAVING key=screen_rest name=\"Pause hidden screen\" how=\"one pair\"") && logged("why=\"The decks could not be read\"") && !logged("were changed") && near_(num("PROFILE_SAVING key=screen_rest", "gain0="), 9.0, 1.2), "S26 the decks cannot be read again and again: the pair that was measured is shown, and the reason is the true one");
    CHECK(until("PROFILE_END how=\"done\"", 60000) && logged(" points, processor 1, one pair, sound as good\""), "S27 and so does the result"); CHECK(ends(), "S28");
    CHECK(starts("switches") && until("PROFILE_QUARTER key=screen_rest nr=2", 30000), "S29"); SET(t_song, 9); CHECK(until("PROFILE_END how=\"done\"", 60000) && logged("said=\"A song was changed\"") && many("PROFILE_QUARTER key=screen_rest nr=1 ") == 2, "S30 another song: all four again, for they are compared at one place of the same songs"); CHECK(ends(), "S31");
    SET(t_place_ok, 2); CHECK(starts("switches") && until("PROFILE_END how=\"done\"", 60000) && logged("PROFILE_AGAIN in=\"screen_rest on\" after_ms=0 why=9 said=\"The songs did not go back to the same place\"") && logged("PROFILE_QUARTER key=screen_rest nr=4 on=1 same_place=0") && near_(num("PROFILE_SAVING key=screen_rest", "gain0="), 9.0, .8), "S15 the player does not go back to the place: measured without it, not given up"); SET(t_place_ok, 1); CHECK(ends(), "S16");
    SET(t_place_ok, 0); CHECK(starts("switches") && until("PROFILE_QUARTER key=screen_rest nr=1 on=1 same_place=0", 30000), "S15 the place cannot be kept (SLIP): measured all the same, and it says so"); CHECK(ends(), "S16"); SET(t_place_ok, 1);
    SET(t_mods, 0); CHECK(starts("switches") && until("PROFILE_END how=\"done\"", 30000) && logged("Switch All mods on first"), "S17 All mods is off: said so"); SET(t_mods, 1); CHECK(ends(), "S18");
}
static void loads(void)
{
    char t[200];
    CHECK(starts("load") && until("PROFILE_LOAD nr=\"C0\" name=\"the player alone\" is=1", 30000), "L3 the player alone comes first"); CHECK(until("PROFILE_END how=\"done\"", 60000), "L4 to the end");
    CHECK(before("nr=\"C0\" name", "nr=\"C2\" name") && before("nr=\"C2\" name", "nr=\"C4\" name") && before("nr=\"C4\" name", "nr=\"C5\" name") && before("nr=\"C5\" name", "nr=\"C8\" name") && before("nr=\"C8\" name", "nr=\"C10\" name") && before("nr=\"C10\" name", "nr=\"C0end\" name"), "L5 all steps in their order, the player alone again at the end");
    snprintf(t, sizeof t, "L6 the numbers: alone %.0f us, two effects %.0f, Deck 3 %.0f, all %.0f", num("PROFILE_LOAD nr=\"C0\"", "mean_us="), num("PROFILE_LOAD nr=\"C4\"", "mean_us="), num("PROFILE_LOAD nr=\"C8\"", "mean_us="), num("PROFILE_LOAD nr=\"C10\"", "mean_us="));
    CHECK(num("PROFILE_LOAD nr=\"C0\"", "mean_us=") == 600 && num("PROFILE_LOAD nr=\"C4\"", "mean_us=") == 820 && num("PROFILE_LOAD nr=\"C8\"", "mean_us=") == 770 && num("PROFILE_LOAD nr=\"C10\"", "mean_us=") == 970, t);
    CHECK(logged("PROFILE_MOST holds=\"C10\" tight=\"none\" worse=\"none\"") && logged("Load test: sound as good as stock up to C10. 1070 us, stock 700 us") && logged("PROFILE_YARDSTICK first_us=600 last_us=600 apart_percent=0"), "L7 the answer");
    CHECK(logged("PROFILE_NEAR of=\"C10\" from_us=500 step_us=25 blocks=") && logged("PROFILE_LONG nr=1 us=1070 in=") && logged(" us=1070 in=\"C10\"") && logged("ran=\"Decks 3 and 4 150, the player and what interrupted it 920\"") && logged("PROFILE_PART of=\"C8\" name=\"Decks 3 and 4\" us=150") && logged("PROFILE_COST") && logged("Longest block: 1070 us of 1,451. Decks 3 and 4 150, stock 920"), "L8 the longest blocks, and what ran in them");
    CHECK(GET(t_mixed) > 20 && !GET(t_dirty), "L9 the effects worked, and the sound went on untouched"); CHECK(ends(), "L10 all is as before");
    /* Deck 3 is too much: the load is gone at once, the steps after it are left out, the player alone once more */
    SET(t_d3_us, 800); CHECK(starts("load") && until("PROFILE_END how=\"done\"", 60000) && logged("PROFILE_LOAD nr=\"C8\" name=\"CDJ View, Deck 3\" is=2") == 0, "L11 without a load of ours nothing is guarded"); 
    CHECK(logged("PROFILE_LOAD nr=\"C10\"") && !GET(t_over), "L12"); SET(t_d3_us, 150); CHECK(ends(), "L13");
    SET(t_d3_us, 200); CHECK(starts("load") && until("PROFILE_LOAD nr=\"C0\" ", 60000), "L13a"); SET(t_gap, 9000); CHECK(until("PROFILE_LOAD nr=\"C2\" name=\"CDJ View\" is=2", 20000), "L13b a gap while the load comes on: that step counts as tight"); CHECK(logged("nr=\"C2\" name=\"CDJ View\" is=2 why=\"The sound got tight as the load came on: no figures\"") && !logged("PROFILE_NEAR of=\"C2\""), "L13b2 and has no figures: they would be the player's without it"); SET(t_gap, 1500);
    CHECK(until("PROFILE_END how=\"done\"", 60000) && logged("Load test: the sound got tight at C2") && ends(), "L13c the player alone once more, then the end");
    CHECK(starts("load") && until("PROFILE_LOAD nr=\"C0\" ", 60000), "L13d"); SET(t_silent, 1); CHECK(until("PROFILE_LOAD nr=\"C2\" name=\"CDJ View\" is=2", 20000), "L13e no block of the sound at all: tight too, not good"); SET(t_silent, 0);
    CHECK(until("PROFILE_END how=\"done\"", 60000) && ends(), "L13f");
    SET(t_d3_us, 560); CHECK(starts("load") && until("PROFILE_END how=\"done\"", 60000), "L14 it gets tight in the last step");
    CHECK(logged("PROFILE_LOAD nr=\"C10\" name=\"CDJ View, Deck 3, SWEEP, SPACE, Groovebox\" is=2") && logged("PROFILE_LOAD nr=\"C0end\" name=\"the player alone\" is=1") && logged("Load test: the sound got tight at C10, ALL OF IT TOGETHER"), "L15 it stops by itself, says where, and measures the player alone again"); SET(t_d3_us, 150); CHECK(ends(), "L16");
    SET(t_xd_rc, XD_W_MEMORY); CHECK(starts("load") && until("PROFILE_END how=\"done\"", 60000) && logged("nr=\"C8\" name=\"CDJ View, Deck 3\" is=0 why=\"Not enough memory for Deck 3\"") && logged("PROFILE_MOST holds=\"C5\""), "L17 no memory for Deck 3: those steps are left out"); SET(t_xd_rc, 0); CHECK(ends(), "L18");
    SET(t_late_alone, 1); CHECK(starts("load") && until("PROFILE_END how=\"done\"", 60000) && logged("nr=\"C0\" name=\"the player alone\" is=1") && logged("nr=\"C10\" name=\"CDJ View, Deck 3, SWEEP, SPACE, Groovebox\" is=1"), "L19 the player alone is late now and then: only counted"); SET(t_late_alone, 0); CHECK(ends(), "L20");
    SET(t_groove_on, 1); CHECK(starts("load") && until("PROFILE_END how=\"done\"", 30000) && logged("Load test: not measured. Switch the Groovebox off first") && !logged("PROFILE_LOAD"), "L21 the Groovebox sounds: nothing is switched off under it"); SET(t_groove_on, 0); CHECK(ends(), "L22");
    SET(t_sound_stands, 1); CHECK(!pf_load(LD_SWEEP | LD_SPACE, 1300) && GET(t_mix_on), "L23 the sound stands still"); CHECK(!pf_load(0, 0) && GET(t_mix_on), "L24 nothing is freed that the sound thread may still have"); SET(t_sound_stands, 0); real_ms(20); CHECK(!pf_load(0, 0) && !GET(t_mix_on), "L25 and as soon as it goes on, it is");
}
static void small(void)
{
    CHECK(starts("facts") && until("PROFILE_END how=\"done\"", 30000), "F1 the small questions");
    CHECK(logged("PROFILE_FACT name=\"processor\" part=\"0xc09\" variant=\"0x2\" revision=\"10\" hardware=\"A Board\" board=\"61012\"") && !logged("SECRET"), "F2 the processor, and never its serial number");
    CHECK(logged("PROFILE_FACT name=\"sound store\" output=\"0,0\" rate=44100 frames=128 period=64 ms=2.9") && logged("PROFILE_FACT name=\"temperature\" how=\"not measured\"") && logged("PROFILE_FACT name=\"songs\" deck1=\"mp3\" deck2=\"flac\"") && !logged("Nobody May See") && logged("PROFILE_CACHE"), "F3 the store, the songs' format and never their names"); CHECK(ends(), "F4");
    CHECK(starts("sound") && until("PROFILE_END how=\"done\"", 30000) && logged("PROFILE_LOAD nr=\"now\" name=\"as you have it\" is=1") && logged("PROFILE_NEAR of=\"now\"") && logged("PROFILE_LONG nr=1 us=720 in=\"as you have it\""), "E1 the sound alone, two minutes"); CHECK(ends(), "E2");
}
static void graphics(void)
{
    log_clear(); xrr_cfg_set("find_savings", "graphics"); CHECK(until("PROFILE not started: the graphics chip's part is not in this build, or it is off", 2000) && ends(), "G1 without that part it does not begin");
    SET(t_gx, 1); SET(t_plays, 0); t_gx_order[0] = 0; CHECK(starts("graphics") && until("PROFILE_GRAPHICS part=\"The graphics chip, off screen\" is=\"done\"", 5000), "G2 the chip first, both decks still"); SET(t_plays, 2);
    CHECK(until("PROFILE_END how=\"done\"", 30000) && !strcmp(t_gx_order, "102") && logged("Copy only what changed: up to 12.1 points, processor 2, counted, not tried") && logged("Graphics chip for the screen: up to 17.0 points"), "G3 then the screen and the songs; two rows more on the page"); CHECK(ends(), "G4");
    t_gx_order[0] = 0; CHECK(starts("graphics") && !until("PROFILE_GRAPHICS", 300) && kept(RRP_KEY_BACK) && until("PROFILE_END how=\"stopped\"", 3000) && ends() && GET(t_gx_st[GX_CHIP]) == GX_STOPPED && !strcmp(t_gx_order, "1"), "G5 the songs play on: it waits, and BACK stops that part too");
    SET(t_gx_ends, GX_DEAD); SET(t_plays, 0); t_gx_order[0] = 0; CHECK(starts("graphics") && until("is=\"no answer\"", 5000), "G6 the chip does not answer"); SET(t_plays, 2); CHECK(until("PROFILE_END how=\"done\"", 30000) && !strcmp(t_gx_order, "10"), "G7 it is not asked again"); CHECK(ends(), "G8"); SET(t_gx_ends, GX_DONE); SET(t_gx, 0);
}
static void questions(void)
{
    log_clear(); xrr_cfg_set("find_savings", "all"); CHECK(until("FIND_SAVINGS asks", 2000) && kept(RRP_KEY_BACK) && until("PROFILE not started", 1000) && !logged("PROFILE_BEGIN") && ends(), "Q1 by its setting it asks; BACK: not now");
    SET(t_deck3, 1); log_clear(); ts_start(TS_SAVINGS, 1); CHECK(!until("PROFILE_BEGIN", 300) && GET(t_view), "Q2 Deck 3 plays: it asks before it ends a song"); CHECK(kept(RRP_KEY_BACK) && until("FIND_SAVINGS not started", 2000) && !logged("PROFILE_BEGIN") && GET(t_deck3) == 1, "Q3 BACK there: not now, Deck 3 plays on"); CHECK(ends(), "Q4");
    log_clear(); ts_start(TS_SAVINGS, 1); CHECK(!until("PROFILE_BEGIN", 300) && kept(RRP_KEY_KNOB) && until("TEST_DECK3 PUSH", 2000) && xrr_tests_deck3 && xrr_tests_deck3() == 2, "Q5 PUSH there: Deck 3 may go"); SET(t_deck3, 0); CHECK(until("PROFILE_BEGIN", 2000), "Q6 and it begins"); CHECK(ends(), "Q7");
    SET(t_deck3, 1); CHECK(starts("switches") && until("PROFILE_QUARTER", 20000) && !logged("TEST_DECK3"), "Q8 the savings alone need no Deck 3: no question"); CHECK(ends(), "Q8b"); SET(t_deck3, 0);
    log_clear(); CHECK(!ts_start(TS_PROFILE, 1) && until("PROFILE_BEGIN form=1 build=", 3000), "Q9 the profile itself is as before"); xrr_cfg_set("find_savings", "all"); real_ms(60); CHECK(!logged("kind=savings"), "Q10 the other one waits until it is over"); xrr_cfg_set("find_savings", "off"); CHECK(ends(), "Q11");
}
static void whenever(int rounds)                 /* the song ends, BACK, USB STOP, All mods, the setting, computer mode, the sound comes late: at any moment of any part */
{
    static const char *const W[] = { "all", "switches", "load", "load", "sound", "facts", "graphics" };
    for (int r = 0; r < rounds && fails < 6; r++) {
        const char *w = W[rand() % 7]; int how = rand() % 8; char t[160];
        SET(t_gx, !strcmp(w, "graphics") || rand() & 1); int still = GET(t_gx) && rand() & 1; if (still) SET(t_plays, 0);
        starts(w); real_ms(rand() % 200); SET(t_plays, 2); real_ms(rand() % (rand() % 3 ? 3000 : 12000));
        switch (how) {
        case 0: case 1: tap(RRP_KEY_BACK); break;
        case 2: tap(RRP_KEY_USBSTOP); break;
        case 3: xrr_cfg_set("mods", GET(t_mods) ? "off" : "on"); real_ms(60); break;
        case 4: SET(t_plays, 1); real_ms(rand() % 400); break;
        case 5: SET(t_gap, 9000); real_ms(100); break;
        case 6: xrr_cfg_set("find_savings", "off"); break;
        case 7: SET(t_computer, 1); real_ms(60); break;
        }
        int by_hand = how == 3;                  /* what somebody switched stays as they left it, or it is as before the test */
        SET(t_plays, 2); SET(t_gap, 1500); SET(t_computer, 0);
        int ok = close_all(); if (by_hand) { real_ms(60); SET(t_mods, 1); }
        ok &= ends(); int k = tap(RRP_KEY_BACK) + tap(RRP_KEY_KNOB);
        snprintf(t, sizeof t, "A%d %s ended by %d: idle %d, own %d, mods %d, deck %d, load %d, clocks %d, keys %d", r, w, how, ok, own_back(), GET(t_mods), GET(t_xd), GET(t_mix_on), GET(xrr_span_users), k); CHECK(ok && !k, t);
    }
    SET(t_gx, 0);
}
int main(int argc, char **argv)
{
    pthread_t th, snd;
    srand(argc > 2 ? (unsigned)atoi(argv[2]) : 5); t_modules = 3; SET(t_xd_songs, 1); xrr_cfg_set("profile_scale", "1000");         /* with less it takes the player for a computer, and no block for late */
    CHECK(!xrr_mod_tests.init() && !xrr_mod_profile.init(), "R0 both are there");
    pthread_create(&th, NULL, poll_thread, NULL); pthread_create(&snd, NULL, sound_thread, NULL);
    const char *only = getenv("FS_ONLY"); if (!only) only = "nslfgqa";         /* FS_ONLY=l: only the load test */
    for (; *only; only++) switch (*only) { case 'n': arithmetic(); break; case 's': switches(); break; case 'l': loads(); break; case 'f': small(); break; case 'g': graphics(); break; case 'q': questions(); break; case 'a': whenever(argc > 1 ? atoi(argv[1]) : 14); break; default: break; }
    CHECK(!GET(t_dirty), "Z the sound was never changed");
    SET(t_end, 1); pthread_join(th, NULL); pthread_join(snd, NULL);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
