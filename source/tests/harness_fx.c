/* harness_fx.c -- ExtendRR bench: harness modes `fx`, `fx_refused`, `fx_nomem` (the FX page, src/mods/beatx/fx_play.c).
 * Included by harness.c just before main().
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The Beat FX manager is a stand-in as in the beatx mode: it calls the current effect's object for every block, and an object that
 * does nothing while FX is OFF. The stock effect adds 0.01, so that it can be told from the song. Deck 1's position goes on
 * by a block with every block; the grid (140 BPM), the screen and the plane are those of the practice and CDJ View modes.
 */
#define FM_HOLDER 0x1872d70u                                        /* the chain to MasterInnards */
static uint32_t fm_mgr[64], fm_obj[32], fm_off[32], fm_vt[4];
static volatile long fm_pos = 18900 * 8; static int fm_step = 64;
static long fm_getpos(void *pe, int ch) { (void)pe; return ch == 0 ? fm_pos : 0; }
static void fm_pass(void *o, const float *in, float *out, int n) { (void)o; memcpy(out, in, (size_t)n * 8); }
static float fm_in[128], fm_out[128];
static uint8_t *fm_mi(void) { return (uint8_t *)(uintptr_t)W32(W32(W32(FM_HOLDER + 0x110) + 0xe4) + 0xa0); }
static void fm_level(float l) { memcpy(&fm_obj[6], &l, 4); memcpy(fm_mi() + 228, &l, 4); }
/* mode fx_spin only: the sound follows so many blocks after the button (0: at once); the player does not switch at all; its ECHO rings on for so many blocks after OFF, called with the song beside it */
static int fm_late, fm_deaf, fm_tail; static int fm_due = -1, fm_due_in, fm_rings;
static void fm_engine(int on, int rings)
{
    float dry = rings ? 1.f : 0.f;
    ((uint8_t *)fm_obj)[56] = (uint8_t)on; ((uint8_t *)fm_obj)[76] = (uint8_t)(rings != 0); fm_rings = rings; g_fx_tail = rings != 0;
    memcpy(&fm_mgr[136 / 4], &dry, 4);
    fm_mgr[0x38 / 4] = fm_mgr[0x34 / 4] = on ? 2 : 0;
    fm_mgr[2] = (uint32_t)(uintptr_t)(on || rings ? fm_obj : fm_off);
}
static void fm_on(int on)                                            /* what the player does at FX ON/OFF */
{
    fm_mi()[68] = (uint8_t)on;
    if (!fm_late) { fm_engine(on, 0); return; }
    fm_due_in = fm_late; __atomic_store_n(&fm_due, on, __ATOMIC_RELEASE);
}
static void fm_follow(void)                                          /* the sound thread, before each block */
{
    int on = __atomic_load_n(&fm_due, __ATOMIC_ACQUIRE);
    if (fm_rings && !--fm_rings) fm_engine(0, 0);
    if (on < 0 || --fm_due_in > 0) return;
    __atomic_compare_exchange_n(&fm_due, &on, -1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    fm_engine(on, !on && fm_obj[0] == 0x3ca8f8 + 8 ? fm_tail : 0);
}
/* the player's own switching, for what the page asks of it: the effect in the manager, and FX ON/OFF on its message thread */
static int fm_worst; static void fm_heard(void);                      /* 1 = the sound thread comes in the middle of a change of the type: a block right there */
static void fm_settype(void *d, int t)
{
    static const uint32_t VT[9] = { 0, 0x3c3fe8, 0x3c53b8, 0x3c5110, 0x3ca9a0, 0x3ca8f8, 0x3ca830, 0x3c51f0, 0x3c3e98 };
    (void)d; engine_type = t; if (t > 0 && t < 9 && VT[t]) fm_obj[0] = VT[t] + 8;
    fm_on(t != 0);
    if (fm_worst) fm_heard();
}
static int fm_was;
static int fm_isup(void);
static int fm_enable(void *mi, int sw) { (void)mi; if (fm_deaf) return 0; int is = fm_mi()[68], to = sw == 2 ? !is : sw; if (to && fm_late && fm_mi()[60] == 1) fm_obj[0] = 0x3ca8f8 + 8; if (to != is) fm_on(to); return to != is; }
/* the Color FX: the two calls, with the words the page looks for, then on to these */
static int fm_color[2];
static int fm_getcolor(void *d, int ch) { (void)d; return fm_color[ch & 1]; }
static void fm_setcolor(void *d, int ch, int t) { (void)d; fm_color[ch & 1] = t; }
/* where the COLOR knobs stand, and the record the player takes the four lights of the COLOR FX buttons from (rr108.h, MXUPD_CODE): the same way. The
 * record keeps what it was told: a change of the page's is in the lights only once it was made new with the COLOR FX, all = 1 */
static float fm_knob[2] = { .5f, .5f }; static int fm_lamp[2], fm_news[2];
static uint32_t fm_getknob(void *d, int ch) { uint32_t w; (void)d; memcpy(&w, &fm_knob[ch & 1], 4); return w; }
static void fm_record(void *st, int ch, int all) { (void)st; if (all) { fm_news[ch & 1]++; fm_lamp[ch & 1] = fm_color[ch & 1]; } }
static void fm_known(uint32_t a, const uint32_t *w, int n, void *fn)
{
    int fd[2]; if (pipe(fd)) exit(2);
    if (write(fd[1], (void *)(uintptr_t)a, 4) != 4) map_page(a & ~0xfffu);
    close(fd[0]); close(fd[1]);
    memcpy((void *)(uintptr_t)a, w, (size_t)n * 4); if (fn) { W32(a + 4 * n) = 0xe51ff004u; W32(a + 4 * n + 4) = (uint32_t)(uintptr_t)fn; }
    __builtin___clear_cache((char *)(uintptr_t)a, (char *)(uintptr_t)a + 4 * n + 8);
}
static void fm_leds(int times)                                       /* the lights are refreshed, with a mixer as the player's own code reads it: two channels */
{
    static uint32_t mixer[64], its[2] = { 1, 2 }, rec[8]; ((uint8_t *)mixer)[0x70] = 2; mixer[0x94 / 4] = (uint32_t)(uintptr_t)its; mixer[0xb4 / 4] = (uint32_t)(uintptr_t)rec;
    for (int i = 0; i < times; i++) { led_refresh(); ((void (*)(void *, void *))(uintptr_t)W32(0x46d3d4))(mixer, ls); }
}
static void fm_players(void)
{
    static const uint32_t KN[] = { 0xe92d40f8, 0xe1a05001, 0xe59f4090, 0xe5940000, 0xe8bd40f8 }, KI[] = { 0xe5903028, 0xe5930010, 0xe12fff1e },
        UP[] = { 0xe2511001, 0x412fff1e, 0xe5d03070, 0xe1530001, 0xd12fff1e, 0xe590c094, 0xe59030b4, 0xe79c0101 };
    static uint32_t engine; fm_known(0x4b700, KN, 5, (void *)fm_getknob); W32(0x4b7a0) = (uint32_t)(uintptr_t)&engine; fm_known(0x77cfc, KI, 3, NULL); fm_known(0x247ad4, UP, 8, (void *)fm_record);
    static uint32_t dj; static const uint32_t S[] = { 0xe92d41f0, 0xe1a05001, 0xe59f6098, 0xe1a04002, 0xe8bd41f0, 0xe51ff004 }, G[] = { 0xe92d40f8, 0xe1a05001, 0xe59f4090, 0xe5940000, 0xe8bd40f8, 0xe51ff004 },
        I[] = { 0xe5903078, 0xe3530000, 0x13530005, 0x05801044 };
    stub(0x4a740, fm_settype); stub(0x2bedfc, fm_enable);
    int fd[2]; if (pipe(fd)) exit(2);
    if (write(fd[1], (void *)0x77c78, 4) != 4) map_page(0x77000);      /* the other page, 0x4b000, is there: it has more of the player's calls */
    close(fd[0]); close(fd[1]);
    memcpy((void *)0x4b4e0, S, sizeof S); W32(0x4b4e0 + sizeof S) = (uint32_t)(uintptr_t)fm_setcolor;
    memcpy((void *)0x4b598, G, sizeof G); W32(0x4b598 + sizeof G) = (uint32_t)(uintptr_t)fm_getcolor; W32(0x4b638) = (uint32_t)(uintptr_t)&dj;
    memcpy((void *)0x77c78, I, sizeof I);
    __builtin___clear_cache((char *)0x4b4e0, (char *)0x4b640);
}
static int fm_switch(void *mi, int sw) { (void)mi; memcpy(fm_mi() + 60, &sw, 4); fm_settype(NULL, sw == 1 ? 5 : sw == 3 ? 1 : 4); fm_on(fm_was); return 1; }      /* the Beat FX switch: 1 ECHO, 3 REVERB, 5 FLANGER */
static void fm_move(int sw) { fm_was = fm_isup(); ((int (*)(void *, int))(uintptr_t)W32(0x4777f8 + 52))(fm_mi(), sw); usleep(400000); }
static uint32_t fm_n;
static int fm_blk(void)                                              /* 0 = the song as it was, 1 = with the stock effect, 2 = something else */
{
    int same = 1, stock = 1;
    for (int i = 0; i < 64; i++, fm_n++) fm_in[2 * i] = fm_in[2 * i + 1] = 0.4f * (float)sin(fm_n * 0.0571);
    memcpy(fm_out, fm_in, sizeof fm_in);
    fm_pos += fm_step; fm_follow();
    ((void (*)(void *, float *, int, int))(uintptr_t)0x6b59c)(fm_mgr, fm_out, 64, 0);
    for (int i = 0; i < 128; i++) { if (fm_out[i] != fm_in[i]) same = 0; if (fm_out[i] != fm_in[i] + 0.01f) stock = 0; }
    return same ? 0 : stock ? 1 : 2;
}
static int fm_all(int blocks, int what) { int ok = 1; while (blocks--) ok &= fm_blk() == what; return ok; }
/* so many blocks, each after a little time for the other threads: how many of them were the bare TRANS, and the largest step from one sample to the next */
static int fm_trans; static float fm_jump;
static void fm_heard(void)
{
    static float last; int is = fm_blk(); if (is == 1 && engine_type == 2) fm_trans++;
    for (int i = 0; i < 64; i++) { float d = fm_out[2 * i] - last; if (d < 0) d = -d; if (d > fm_jump && fm_n > 64) fm_jump = d; last = fm_out[2 * i]; }
}
static void fm_wait(int blocks, int *trans, float *jump)
{
    while (blocks--) { fm_heard(); usleep(1000); }
    *trans = fm_trans; *jump = fm_jump; fm_trans = 0; fm_jump = 0;
}
static void fm_over(int sw, int blocks, int *trans, float *jump)     /* the switch is moved while the song plays */
{
    int t; float j; fm_wait(2, &t, &j);                               /* so that `last` is the block before */
    fm_was = fm_isup(); fm_worst = 1; ((int (*)(void *, int))(uintptr_t)W32(0x4777f8 + 52))(fm_mi(), sw); fm_worst = 0; fm_wait(blocks, trans, jump);
}
/* how loud it is where the gate is open and where it is shut by the song's own position; per: samples of one round */
static void fm_gate(int blocks, double per, double *open, double *shut)
{
    double e[2] = { 0, 0 }, s[2] = { 0, 0 };
    for (int b = 0; b < blocks; b++) {
        double p = fmod((double)fm_pos - 37 * 2 * 44.1, per) / per; int k = p > 0.1 && p < 0.38 ? 0 : p > 0.62 && p < 0.88 ? 1 : -1;
        fm_blk();
        for (int i = 0; k >= 0 && i < 128; i++) { e[k] += fm_out[i] * fm_out[i]; s[k] += fm_in[i] * fm_in[i]; }
    }
    *open = sqrt(e[0] / (s[0] + 1e-9)); *shut = sqrt(e[1] / (s[1] + 1e-9));
}
static int fm_press(unsigned id, unsigned ch) { int n = g_onkey_calls; mk_key(id, ch, 0, 0); mk_key(id, ch, 2, 0); return g_onkey_calls - n; }      /* what the player got of it */
static int fm_shift(unsigned id, unsigned ch) { mk_key(0x4103, 1, 0, 0); int n = fm_press(id, ch); mk_key(0x4103, 1, 2, 0); return n; }
static int fc_log(const char *name);                                 /* harness_fxchain.c: this one was chosen, the names of two with their + */
static int fm_page(void) { return pp_box(800, 190, 0, 290); }      /* 796 at 2, on a plane in steps of 8 */
/* what the page shows as on: the tiles that are green, by their place, bit 6 * row + column; every row of the page, the ways out too. Four rows (the pairs) stand closer: PLACE in fx_draw.c */
static unsigned fm_lit_at(int rows, int top, int step)
{
    static uint16_t px[CV_N]; unsigned lit = 0; int w = (int)ffb_fix.line_length / 2;
    usleep(200000); cv_snap(px);
    for (int r = 0; r < rows; r++) for (int c = 0; c < 6; c++) {
        uint16_t p = px[(top + r * step + 4) * w + 108 + c * 114 + 5]; int red = (p >> 11) * 8, green = (p >> 5 & 63) * 4, blue = (p & 31) * 8;
        if (green > red + 24 && green > blue + 24) lit |= 1u << (6 * r + c);
    }
    return lit;
}
static unsigned fm_lit(void) { return fm_lit_at(3, 7, 33); }
static void fm_rows(int by) { mk_key(0x4103, 1, 0, 0); for (int i = 0; i < (by < 0 ? -by : by); i++) mk_key(0x4206, 1, 4, by < 0 ? -1 : 1); mk_key(0x4103, 1, 2, 0); usleep(150000); }
static int fm_isup(void) { return fm_mi()[68]; }
static int fm_open(void) { int n = fm_shift(0x50a5, 1) + fm_shift(0x50a5, 2); usleep(500000); return n; }
static void fm_take(int by) { for (int i = 0; i < (by < 0 ? -by : by); i++) mk_key(0x4206, 1, 4, by < 0 ? -1 : 1); usleep(80000); fm_press(0x4206, 0); usleep(200000); }
static void fm_end(void) { system("grep -E 'FX_PAGE|BEATX' /dev/shm/extendrr/extendrr.log"); printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); }

/* Beat FX on MASTER with a loud song, the riser sounding and one of our effects, then CHANNEL away, MIC ON, FX OFF. Each round is played twice,
 * block for block the same: with FX OFF (the riser alone; fl_a keeps it), and with the effect. What is between the two is the effect's.
 * With the Lizard button in the tree (harness_lizard.c) a third time, its word on top where the player's output has it: before the MASTER knob. */
#if __has_include("harness_lizard.c")
static void lz_player(void); static void lz_file(int frames, int ch, int bits); static int lz_press(void);
enum { FL_WORD = 1 };
#else
static void lz_player(void) {} static void lz_file(int frames, int ch, int bits) { (void)frames; (void)ch; (void)bits; } static int lz_press(void) { return 0; }
enum { FL_WORD = 0 };
#endif
enum { FL_LOOP = 75600, FL_LOUD = 5000, FL_MAX = FL_LOUD + 3000 };                 /* the song: 4 beats of 140 BPM; the rounds in blocks of 64 */
static float fl_song[2 * FL_LOOP], fl_a[FL_MAX][128];
static struct { int b, fx, word, said; float loud, gain, in, out, top, step, last[2]; } fl;     /* loud: the player's own effect adds that much of the song (harness_fxchain.c); in: song and riser, out: with our effect, top: with the word (said: in how many blocks); step: the effect's largest from one sample to the next */
static float fl_d[128];                                              /* the last block: what the effect made different */
static void fl_make(void)                                            /* two decks, each as loud as a finished track; the sum's peak is 1 */
{
    uint32_t r = 7; float top = 0;
    for (int i = 0; i < FL_LOOP; i++) {
        double t = i / 44100., k = fmod(i, 18900) / 44100., h = fmod(i + 4725, 9450) / 44100.; r = r * 1664525u + 1013904223u;
        double one = 1.6 * exp(-k * 9) * sin(2 * M_PI * (50 * k + 3.2 * (1 - exp(-k * 40)))) + 0.8 * sin(2 * M_PI * 55 * t) * (k > 0.1);
        double hat = 0.7 * exp(-h * 60) * ((double)(r >> 8 & 0xffff) / 32768 - 1);
        for (int c = 0; c < 2; c++) {
            double two = 0.5 * (sin(2 * M_PI * 220 * t + c) + sin(2 * M_PI * 277.5 * t) + sin(2 * M_PI * 330 * t + 2 * c)) + hat;
            float v = (float)(tanh(1.5 * one) + tanh(1.5 * two)); fl_song[2 * i + c] = v; top = fmaxf(top, fabsf(v));
        }
    }
    for (int i = 0; i < 2 * FL_LOOP; i++) fl_song[i] /= top;
}
static void fl_knob(float v) { uint32_t u; memcpy(&u, &v, 4); ((int (*)(void *, uint32_t))(uintptr_t)W32(0x477964))(0, u); }      /* MIC EQ HI */
static void fl_loud(void) { float v = 1.f; uint32_t u; memcpy(&u, &v, 4); ((int (*)(void *, uint32_t))(uintptr_t)W32(0x477968))(0, u); }      /* MIC EQ LOW, the riser's volume: all of it */
/* so many blocks. Returns a sum: 1 = all of them were the song, 2 = all were what the riser alone makes of it (while fx), 4 = no step of the effect was above max */
static int fl_run(int blocks, float max)
{
    static uint32_t self[2]; int song = 1, riser = 1, calm = 1;
    for (; blocks--; fl.b++) {
        float in[128], o[128], *a = fl_a[fl.b < FL_MAX ? fl.b : FL_MAX - 1];
        for (int i = 0; i < 128; i++) in[i] = fl.gain * fl_song[(2 * 64 * (long)fl.b + i) % (2 * FL_LOOP)];
        if (fl.loud > 0) for (int i = 0; i < 128; i++) g_wet[i] = fl.loud * in[i];
        memcpy(o, in, sizeof o); fm_pos += 64;
        ((void (*)(void *, float *, int, int))(uintptr_t)0x6b59c)(fm_mgr, o, 64, 0);
        song &= !memcmp(o, in, sizeof o);
        if (!fl.fx) memcpy(a, o, sizeof o);
        riser &= !memcmp(o, a, sizeof o);
        for (int i = 0; i < 128; i++) {
            float d = o[i] - a[i], s = fabsf(d - fl.last[i & 1]); fl.last[i & 1] = fl_d[i] = d;
            if (s > max) calm = 0; if (s > fl.step) fl.step = s;
            fl.in = fmaxf(fl.in, fabsf(a[i])); fl.out = fmaxf(fl.out, fabsf(o[i]));
        }
        if (FL_WORD) { float was[128]; memcpy(was, o, sizeof o); ((void (*)(void *, float *, int))(uintptr_t)0x76298)(self, o, 64); fl.said += memcmp(was, o, sizeof o) != 0; }
        for (int i = 0; i < 128; i++) fl.top = fmaxf(fl.top, fabsf(o[i]));
    }
    return song | riser << 1 | calm << 2;
}
static float fl_first(void) { float m = 0; for (int i = 0; i < 16; i++) m = fmaxf(m, fabsf(fl_d[i] - (i > 1 ? fl_d[i - 2] : 0.f))); return m; }      /* from nothing: its largest step in the first 8 samples */
static void fl_chan(int ch) { fm_mgr[1] = (uint32_t)ch; }                                    /* the switch moves; the player goes there some blocks later */
static int fl_round(float gain, int fx, int word)                    /* one round. Returns what was not as it should be, 0 = nothing */
{
    int bad = 0, r; float most;
    fl.gain = gain; fl.fx = fx; fl.word = word; fl.b = fl.said = 0; fl.in = fl.out = fl.top = fl.step = 0;
    #define FL(c, bit) do { if (!(c)) bad |= bit; } while (0)
    fm_pos = 18900 * 8; rs_mic = 0; ((int (*)(void *, uint32_t))(uintptr_t)W32(0x47795c))(0, 0);
    fm_mgr[0] = fm_mgr[1] = 0; fm_on(0); fl_run(100, 9); fm_mgr[0] = fm_mgr[1] = 5; fl_run(20, 9);
    fl_knob(0.5f); fl_run(20, 9); fl_knob(1.f); r = fl_run(400, 9); FL(!(r & 1), 1);                 /* the riser sounds */
    fm_on(fx); fl_run(FL_LOUD - 150, 9); if (word) FL(!lz_press(), 2); fl_run(150, 9); most = fl.step;
    fl_chan(0); fl_run(3, 9); FL(fl_run(1, 9) & 2, 4);                                              /* CHANNEL away: the last block on MASTER is the riser alone, .. */
    fm_mgr[0] = 0; fl.step = 0; fl_run(1, 9); FL(fl_first() < 0.01f * gain, 8);                          /* .. and on deck 1 the effect begins from nothing, .. */
    r = fl_run(300, 1.05f * most + 1e-6f); FL(r & 4, 8); FL(fx || (r & 1), 16);                       /* .. without the riser */
    fl_chan(5); fl_run(4, 9); fm_mgr[0] = 5; r = fl_run(300, 9); FL(fx || (r & 1), 16);                  /* back, the knob still up: no riser before it was at its centre */
    fl_knob(0.5f); fl_run(20, 9); fl_knob(1.f); r = fl_run(400, 9); FL(!(r & 1), 1);
    if (word) FL(!lz_press(), 2);
    rs_mic = 1; ((int (*)(void *, uint32_t))(uintptr_t)W32(0x47795c))(0, 1); r = fl_run(300, 1.05f * most + 1e-6f); FL(r & 4, 32);     /* MIC ON: the riser fades, the effect stays */
    r = fl_run(60, 9); FL(fx || (r & 1), 16);
    rs_mic = 0; ((int (*)(void *, uint32_t))(uintptr_t)W32(0x47795c))(0, 0); r = fl_run(100, 9); FL(fx || (r & 1), 16);
    fm_on(0); r = fl_run(300, 1.05f * most + 1e-6f); FL(r & 4, 64); if (fx) fl_run(12000, 9);          /* FX OFF: it rings out .. */
    FL(fl_run(200, 9) & 1, 128);                                                                    /* .. and the song is itself again */
    FL(fl.said == 0 || word, 2); if (word) FL(fl.said > 600, 2);                                     /* two words of 345 blocks */
    return bad;
}
static void fl_mode(void)
{
    static const struct { int tile; const char *name; } T[3] = { { 13, "NOISE UP" }, { 7, "TRANS GATE" }, { 12, "SPACE" } };
    static const float GAIN[4] = { 0.25f, 0.7f, 0.98f, 1.4f };                               /* one deck at TRIM 12 o'clock, louder, near full scale, over it */
    int bad[3] = { 0, 0, 0 }, over = 0, wover = 0; float in[4];
    fl_make(); fm_level(1.f); fm_obj[0] = 0x3c53b8 + 8; fl_loud();
    for (int t = 0; t < 3; t++) {
        fm_on(0); if (!fm_page()) fm_open();
        for (int i = 0; i < 30; i++) mk_key(0x4206, 1, 4, -1);
        fm_take(T[t].tile); { char l[60]; snprintf(l, sizeof l, "FX_PAGE chosen: %s", T[t].name); CV(pr_log(l, 1000), "G0 taken"); }
        for (int g = 0; g < 4; g++) {
            float full; bad[0] |= fl_round(GAIN[g], 0, 0); in[g] = fl.in; full = fmaxf(1.f, in[g]);
            int b = fl_round(GAIN[g], 1, 0); bad[1] |= b;
            printf("     %-10s song %.2f, with the riser %.3f, with the effect %.3f%s; steps %.3f%s\n", T[t].name, GAIN[g], in[g], fl.out, fl.out > full ? " OVER" : "", fl.step, b ? " BAD" : "");
            if (fl.out > full) over++;
            if (!FL_WORD) continue;
            b = fl_round(GAIN[g], 1, 1); bad[2] |= b; if (fl.top > full) wover++;
            printf("     %-10s   the word on top, in %d blocks: %.3f%s%s\n", "", fl.said, fl.top, fl.top > full ? " OVER" : "", b ? " BAD" : "");
        }
    }
    printf("     not as it should be: %d %d %d\n", bad[0], bad[1], bad[2]);
    CV(!bad[0], "G1 the riser alone: over with the block that leaves MASTER, gone at MIC ON, and it waits for the knob's centre each time");
    CV(!(bad[1] & ~192), "G2 our effect with it: its last block on MASTER is the riser alone, on deck 1 it begins from nothing, and no step is larger than while it plays");
    CV(!(bad[1] & 192), "G3 FX OFF: no click, it rings out, then the song bit for bit");
    CV(!over, "G4 no peak above the song's (with the riser) or full scale, whichever is higher");
    if (FL_WORD) { CV(!bad[2] && !wover, "G5 the Lizard button's word on top: the same, and no peak above that"); } else printf("     no Lizard button in this tree\n");
}

/* NOISE RISER, the last one of that row: it makes sound itself, and nobody is surprised by it */
static void fm_riser(void)
{
    fm_on(0); fm_level(0.8f); fm_obj[0] = 0x3c53b8 + 8; if (!fm_page()) fm_open();
    for (int i = 0; i < 30; i++) mk_key(0x4206, 1, 4, -1);
    fm_take(18); CV(pr_log("FX_PAGE chosen: NOISE RISER", 1000) && fm_isup(), "R1 NOISE RISER is the last tile of the row");
    CV(fm_all(700, 0), "R2 it is on and LEVEL/DEPTH stands at 80: the song bit for bit until the knob was at 0");
    fm_level(0.f); fm_all(60, 2); CV(fm_all(100, 0), "R3 at 0"); fm_level(0.8f); fm_all(200, 2); CV(!fm_all(200, 0), "R4 and up again: it plays");
    fm_on(0); fm_all(20, 2); CV(!fm_all(200, 0), "R5 FX OFF: the hall rings"); fm_all(6000, 2); CV(fm_all(200, 0), "R6 and is out: the song bit for bit");
}

/* the page over the whole screen (fx_full.c). Bit 4 * row + column: the green tiles of its five rows */
static int fm_full(void) { return pp_box(800, 480, 0, 0); }
static unsigned fm_flit(void)
{
    static uint16_t px[CV_N]; static const int Y[5] = { 59, 103, 164, 225, 286 }; unsigned lit = 0; int w = (int)ffb_fix.line_length / 2;
    usleep(250000); cv_snap(px);
    for (int r = 0; r < 5; r++) for (int c = 0; c < 4; c++) { uint16_t p = px[(Y[r] + 20) * w + 12 + c * 125 + 5]; int g = (p >> 5 & 63) * 4; if (g > (p >> 11) * 8 + 24 && g > (p & 31) * 8 + 24) lit |= 1u << (4 * r + c); }
    return lit;
}
static void fm_full_page(void)
{
    if (fm_page()) fm_open();
    fm_on(0); fm_color[0] = fm_color[1] = 0; fm_all(100, 0); cv_cfg("off", "splash = off\nfx_more = off\nfxeq = on\nriser = on\ninstant_sample = on\n"); usleep(1200000);
    fm_open(); CV(fm_page(), "P0 without a word in ExtendRR.txt it stands under the waveforms (mode fx_decks has the rest)"); fm_open();
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = full screen\nfx_tap = stack\nfxeq = on\nriser = on\ninstant_sample = on\n"); usleep(1200000);
    int c = fm_open(); CV(!c && fm_full() && !fm_flit(), "P1 fx_page_size = full screen: SHIFT + a COLOR FX button opens the page over the whole screen; nothing is on, nothing is lit");
    for (int i = 0; i < 40; i++) mk_key(0x4206, 1, 4, -1);
    fm_take(0); CV(CV_LOG("FX_PAGE chosen: DELAY") && fm_isup() && fm_flit() == 1u, "P2 the first tile is DELAY, the player's own: push, it is on and alone lit");
    fm_take(9); CV(fc_log("DELAY+GATE") && fm_isup() && fm_flit() == (1u | 1u << 9), "P3 nine on is TRANS GATE, behind the player's eight: it joins DELAY, both lit");
    fm_all(100, 2); CV(!fm_all(200, 1), "P4 and it is heard, after the player's");
    fm_take(5); CV(fm_isup() && fm_color[0] == 2 && fm_color[1] == 2 && fm_flit() == (1u | 1u << 9 | 1u << 14), "P5 five on is COLOR FX NOISE: on for both decks, three lit");
    CV(fm_press(0x448b, 0) == 2 && !fm_color[0] && !fm_color[1], "P5b FX ON/OFF: the player gets the press for the two, and NOISE goes with it"); fm_on(0); usleep(700000); CV(!fm_flit(), "P5c nothing lit"); fm_all(100, 2);
    fm_on(1); fm_take(0); fm_take(-5); CV(fc_log("DELAY") && fm_isup() && fm_color[0] == 2 && fm_flit() == (1u | 1u << 14), "P5d all three again, then TRANS GATE pushed: that one goes, DELAY and NOISE stay");
    fm_all(100, 2); CV(fm_all(200, 1), "P5e the player's DELAY alone, bit for bit");
    fm_take(-9); CV(!fm_isup() && fm_color[0] == 2 && fm_flit() == 1u << 14, "P5f DELAY pushed: NOISE alone is on");
    fm_all(100, 2); CV(fm_all(200, 0), "P6 nothing of the two is left in the sound");
    fm_open(); usleep(400000); CV(!fm_full() && pp_box(536, 18, 132, 142), "P16 the page closed with it on: a line between the waveforms says so");
    fm_color[0] = fm_color[1] = 0; usleep(1200000); CV(!pp_box(536, 18, 132, 142), "P17 its button on the unit switches it off: the line is gone");
    fm_color[0] = fm_color[1] = 2; usleep(900000); CV(!pp_box(536, 18, 132, 142), "P18 a COLOR FX the DJ switched on at the unit is the player's business: no line");
    fm_open(); usleep(300000);
    fm_take(0); CV(!fm_color[0] && !fm_color[1] && !fm_isup() && !fm_flit(), "P7 opened again it stands on the one that sounds: push, it is off, nothing lit");
    fm_take(-5); fm_color[0] = fm_color[1] = 1; CV(fm_isup() && fm_flit() == (1u << 9 | 1u << 15), "P8 a COLOR FX button pressed beside it: both are heard, both are lit");
    fm_take(10); CV(!fm_isup() && !fm_color[0] && !fm_color[1] && !fm_flit(), "P9 ALL OFF, ten on: both are off, nothing lit"); fm_all(100, 2); CV(fm_all(200, 0), "P10 the song bit for bit");
    fm_rows(-6); mk_key(0x4206, 1, 4, -1); fm_take(0); CV(fm_isup() && fm_flit() == 1u << 2, "P11 SHIFT + turn goes by rows: six up from ALL OFF and one back is SPIRAL");
    c = fm_open(); CV(!c && !fm_full() && fm_isup(), "P12 the same press again closes the page, the effect plays on"); fm_open(); CV(fm_full(), "P13 and opens it");
    mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(400000); CV(!fm_full(), "P14 BACK closes it"); fm_on(0); fm_all(100, 0);
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfxeq = on\nriser = on\ninstant_sample = on\n"); usleep(1200000); fm_open(); CV(fm_page(), "P15 fx_page_size = small: the box under the waveforms");
}
#include "harness_fxdeck.c"                                       /* mode `fx_decks` */
#include "harness_fxspin.c"                                       /* modes `fx_spin`, `fx_spin_rrfxoff` */
static int fx_mode(const char *mode)
{
    double open, shut; int refused = !strcmp(mode, "fx_refused"), nomem = !strcmp(mode, "fx_nomem"), spin = !strncmp(mode, "fx_spin", 7);
    fails = 0;
    pr_sites(); cv_setup(); pr_calls(); riser_stubs();
    jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)fm_getpos);
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    { static const uint32_t W[][2] = { { 0x6ad94, 0xe5903008 }, { 0x6ad98, 0xe5930040 }, { 0x6ad9c, 0xe12fff1e }, { 0x6ac2c, 0xe5903008 }, { 0x6ac30, 0xe5d30038 }, { 0x6ac34, 0xe12fff1e },
          { 0x4dfd4, 0xe92d4038 }, { 0x4dfd8, 0xe59f40a8 }, { 0x4e088, 0x10d64bc }, { 0x4e08c, 0x10d64c0 }, { 0x508e0, 0xe5903014 }, { 0x508e4, 0xe5910000 } };
      map_page(0x4e000); map_page(0x50000); map_page(0x6a000);
      for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1]; }
    W32(0x10d64c8) = 0; W32(0x10d64d4) = 14000;                      /* the Beat FX has deck 1's tempo */
    if (refused) W32(0x508e0) = 0xe5903018;                          /* the tempo is kept elsewhere */
    g_fx_nowrite = 0; for (int i = 0; i < 128; i++) g_wet[i] = 0.01f;
    fm_vt[2] = (uint32_t)(uintptr_t)fm_pass; fm_off[0] = (uint32_t)(uintptr_t)fm_vt; fm_off[1] = 44100;
    fm_obj[0] = 0x3ca8f8 + 8; fm_obj[1] = 44100; fm_obj[7] = 214; fm_obj[0x40 / 4] = 3;       /* ECHO, 1/2 a beat */
    ((uint8_t *)fm_mgr)[156] = 1;
    fm_mi()[60] = 1; fm_level(1.f); fm_on(0);                         /* the Beat FX switch at ECHO */
    if (!refused && !nomem && FL_WORD) { lz_player(); system("echo 'rrfx = on' > /dev/shm/extendrr/cmedia/usb1/sda/ExtendRR.txt"); lz_file(22050, 1, 16); }
    fm_players(); if (!refused) stub(0x2bfa34, fm_switch);
    if (!strcmp(mode, "fx_decks") || spin) fd_player();
    cv_cfg("off", spin ? strstr(mode, "rrfxoff") ? FSP_CFG "rrfx = off\nfx_out = backspin\n" : FSP_CFG : nomem ? "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfx_page_bench = nomem\n" : refused || !strcmp(mode, "fx_decks") ? "splash = off\nfx_more = off\nfx_page_size = with decks\n" : "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfxeq = on\nriser = on\ninstant_sample = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1500000);
    if (refused) {
        CV(pr_log("FX_PAGE refused: BpmManager.s tempo is not stock", 500) && CV_LOG("MODULE fx_page REFUSED") && CV_LOG("BEATX ready"), "R1 one word is not as known: refused, the Beat FX extras are there");
        fm_on(1); CV(fm_all(200, 1), "R2 the player's effect as ever");
        CV(fm_open() == 4 && !fm_page(), "R3 SHIFT + COLOR FX is the player's, no page");
        CV(CV_LOG("CORE_READY"), "M4 core ready"); fm_end(); return fails ? 1 : 0;
    }
    CV(pr_log("FX_PAGE ready", 500) && CV_LOG("MODULE fx_page (ON|READY)"), "F1 ready");
    if (!strcmp(mode, "fx_decks")) return fd_all();
    if (spin) return fsp_all(strstr(mode, "rrfxoff") != NULL);
    fm_on(1); int a = fm_all(400, 1); fm_on(0); int b = fm_all(200, 0); fm_on(1);
    CV(a && b && fm_all(100, 1), "F2 nothing chosen: FX ON is the player's effect bit for bit, FX OFF the song bit for bit");
    CV(fm_open() == 0 && fm_page(), "F3 SHIFT + a COLOR FX button: the page, at its place; the player sees nothing of the button");
    fm_on(0); usleep(150000);
    if (nomem) {
        fm_take(6); CV(!CV_LOG("FX_PAGE chosen"), "N1 no memory: TRANS GATE cannot be taken");
        fm_take(1); CV(CV_LOG("FX_PAGE chosen: ROLL") && CV_LOG("SELECT_APPLIED type=3"), "N2 one of the player's own can");
        CV(fm_isup() && fm_all(200, 1), "N3 and it is the player's, bit for bit");
        CV(CV_LOG("FX_PAGE no memory") && CV_LOG("CORE_READY"), "M4 core ready"); fm_end(); return fails ? 1 : 0;
    }
    { unsigned l = fm_lit(); printf("     FX OFF, lit: %#x\n", l); CV(!l, "L1 FX OFF: no tile is lit, the way out that is set is not either"); }
    /* the cursor stands on ECHO, the player's own now. TRANS GATE is a row down */
    int n = g_onkey_calls;
    fm_rows(1); fm_take(0); fm_level(0.5f);                          /* LEVEL at the middle: the gaps are silent, half of each step is open */
    CV(CV_LOG("FX_PAGE chosen: TRANS GATE") && CV_LOG("SELECT_APPLIED type=2") && fm_isup(), "F4 SHIFT + turn, push: TRANS GATE plays, and the player stands on TRANS, FX ON");
    CV(g_onkey_calls == n + 2, "F5 the knob is the page's: the player got SHIFT alone");
    { unsigned l = fm_lit(); printf("     TRANS GATE, lit: %#x\n", l); CV(l == 1u << 7, "L2 it plays: this one tile is lit and no other"); }
    fm_all(100, 2); fm_gate(1400, 18900 / 4., &open, &shut); printf("     STEADY: open %.3f, shut %.3f\n", open, shut);
    CV(open > 0.9 && shut < 0.02, "F6 it chops in 1/16 on deck 1's own grid, the gaps are silent");
    fm_take(0); fm_all(60, 2); CV(!fm_isup() && fm_all(200, 0), "F7 push again: FX OFF, the song bit for bit");
    fm_take(0); fm_all(60, 2); CV(fm_isup() && !fm_all(200, 0), "F7b and once more: ON");
    fm_level(0.f); fm_all(60, 2); CV(fm_all(300, 0), "F8 LEVEL at 0: the song bit for bit");
    fm_level(0.5f); fm_all(60, 2);
    fm_mgr[1] = 1; fm_all(3, 2); CV(fm_blk() == 0, "F9 the channel switch moves: before the player leaves deck 1 its song is itself again"); fm_mgr[1] = 0; fm_all(20, 2);
    { int k = g_onkey_calls; for (int i = 0; i < 6; i++) fm_press(0x4492, 0); usleep(100000);
      CV(g_onkey_calls == k, "F10 BEAT > goes through its patterns, the player's own BEAT stays");
      mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(400000);
      CV(g_onkey_calls == k && !fm_page() && pp_box(104, 194, 694, 42), "F11 BACK closes the page; the panel over the player's Beat FX column has MANUAL's speed");
      fm_all(200, 2); fm_gate(1400, 18900 / 2., &open, &shut); printf("     MANUAL 1/8: open %.3f, shut %.3f\n", open, shut);
      CV(open > 0.9 && shut < 0.1, "F12 MANUAL starts at 1/8");
      mk_key(0x4206, 1, 4, -1); fm_all(700, 2); fm_gate(2800, 18900, &open, &shut); printf("     MANUAL 1/4: open %.3f, shut %.3f\n", open, shut);
      CV(open > 0.9 && shut < 0.1 && g_onkey_calls == k, "F13 BROWSE a click back: 1/4, the player gets nothing of it"); }
    /* both BEAT keys: the page. Then the patterns with the knob: past the ways out, on the one that is set */
    { mk_key(0x4491, 0, 0, 0); usleep(20000); mk_key(0x4492, 0, 0, 0); usleep(150000); int early = fm_page(); usleep(400000);
      CV(!early && fm_page(), "B1 both BEAT keys held for 0.3 s: the page");
      usleep(900000); mk_key(0x4491, 0, 2, 0); mk_key(0x4492, 0, 2, 0); usleep(100000); CV(fm_page() && !CV_LOG("SELECT_MODE_ENTER"), "B2 let go after 1.4 s: it stays, and the old choice by name does not come");
      fm_all(700, 2); fm_gate(2800, 18900, &open, &shut); CV(open > 0.9 && shut < 0.1, "B3 the first key's step is taken back: still MANUAL");
      fm_rows(2); fm_take(-5); fm_all(700, 2); fm_gate(1400, 18900 / 4., &open, &shut); printf("     STEADY again: open %.3f, shut %.3f\n", open, shut);
      CV(open > 0.9 && shut < 0.02 && fm_isup(), "B4 the knob on the patterns: from MANUAL five back is STEADY, the effect plays on");
      n = g_onkey_calls; fm_take(5); mk_key(0x4206, 1, 4, 1); fm_all(700, 2); fm_gate(1400, 18900 / 2., &open, &shut); int up = open > 0.9 && shut < 0.1; mk_key(0x4206, 1, 4, -1); fm_all(700, 2); fm_gate(2800, 18900, &open, &shut); printf("     TURN on MANUAL: 1/8 %d, back 1/4 open %.3f, shut %.3f\n", up, open, shut);
      CV(up && open > 0.9 && shut < 0.1 && fm_page() && g_onkey_calls == n, "B5 MANUAL pushed, the page open: TURN goes from 1/4 to 1/8 and back, the player gets nothing of it");
      fm_press(0x4206, 0); usleep(200000); int stays = fm_page(); fm_take(-5); fm_all(700, 2); fm_gate(1400, 18900 / 4., &open, &shut); CV(stays && open > 0.9 && shut < 0.02 && fm_isup(), "B6 PUSH: the page stays and TURN chooses again, five back and pushed is STEADY"); fm_rows(-2); }
    /* the same press again closes it, each way it opens */
    { for (int k = 0; k < 2; k++) { mk_key(0x4491, 0, 0, 0); usleep(20000); mk_key(0x4492, 0, 0, 0); usleep(500000); if (!k) CV(!fm_page(), "C1 both BEAT keys held again: the page closes");
          usleep(300000); mk_key(0x4491, 0, 2, 0); mk_key(0x4492, 0, 2, 0); usleep(150000); }
      CV(fm_page(), "C2 and a third time: it is there again, one hold is one step"); fm_all(300, 2); fm_gate(1400, 18900 / 4., &open, &shut); CV(open > 0.9 && shut < 0.02 && fm_isup(), "C3 the effect played on, still STEADY");
      int c = fm_open(); CV(!c && !fm_page(), "C4 SHIFT + a COLOR FX button again: closed, the player sees nothing of the button"); c = fm_open(); CV(!c && fm_page() && !fm_color[0], "C5 and again: open, no Color FX came on"); }
    /* two and three at once. A Color FX of its own button is the DJ's: it stays, whatever is pushed */
    fm_color[0] = fm_color[1] = 3; usleep(100000); n = g_onkey_calls;
    CV(fm_press(0x448b, 0) == 2 && fm_color[0] == 3, "O1 a Color FX beside it, switched on at the unit: FX ON/OFF is the player's, for the Beat FX, the Color FX stays"); fm_on(0);
    fm_color[0] = fm_color[1] = 1; usleep(100000);
    CV(fm_press(0x448b, 0) == 2 && fm_color[0] == 1, "O2 that Color FX alone, page open: the same"); fm_on(0); fm_color[0] = fm_color[1] = 0;
    CV(fm_press(0x448b, 0) == 2, "O3 nothing on: FX ON/OFF is the player's, it switches the chosen one on"); fm_on(1);
    fm_color[0] = fm_color[1] = 2; fm_take(-7); CV(fc_log("DELAY+GATE") && CV_LOG("SELECT_APPLIED type=6") && fm_color[0] == 2 && fm_isup(), "O4 DELAY is pushed while TRANS GATE plays: both, and the Color FX stays"); { unsigned l = fm_lit(); CV(l == (1u | 1u << 7), "O5 both are lit"); }
    fm_all(100, 2); fm_gate(1400, 18900 / 4., &open, &shut); printf("     DELAY+GATE: open %.3f, shut %.3f\n", open, shut); CV(open > 0.9 && shut > 0.2 && shut < 0.3, "O5b the gate chops the player's DELAY, in 1/16");
    fm_take(1); { unsigned l = fm_lit(); CV(fc_log("ECHO+GATE") && pr_log("FX_PAGE DELAY is off: only one stock effect at a time", 500) && l == (1u << 1 | 1u << 7), "O5c ECHO: it takes DELAY's place, the gate stays, and the line says which went and why"); }
    fm_take(4); { unsigned l = fm_lit(); CV(fc_log("ECHO+CRUSH") && pr_log("FX_PAGE TRANS GATE is off: two BEAT FX", 500) && l == (1u << 1 | 1u << 5), "O5d CRUSH as the third: it takes the gate's place"); }
    fm_take(0); { unsigned l = fm_lit(); CV(fc_log("ECHO") && fm_isup() && l == 1u << 1, "O6 CRUSH pushed again: that one goes, ECHO plays on"); } fm_all(700, 2); CV(fm_all(200, 1), "O6b bit for bit the player's");
    fm_take(-4); CV(!fm_isup() && fm_color[0] == 2, "O6c ECHO pushed again: off, the Color FX is still the DJ's");
    fm_take(6); CV(fc_log("TRANS GATE") && fm_isup(), "O7 TRANS GATE again"); fm_color[0] = fm_color[1] = 0; usleep(1300000);
    mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(400000); fm_color[0] = fm_color[1] = 1;
    CV(!fm_page() && fm_press(0x448b, 0) == 2 && fm_color[0] == 1, "O8 the page closed: the same"); fm_all(100, 2);
    /* ways out: ECHO OUT stands there at the start */
    fm_color[0] = fm_color[1] = 1;
    n = g_onkey_calls; mk_key(0x4103, 1, 0, 0); mk_key(0x448b, 0, 0, 0);
    CV(g_onkey_calls == n + 1, "F14 SHIFT + FX ON/OFF: held back while it is down");
    fm_all(1200, 2); { double e = 0; for (int i = 0; i < 100; i++) { fm_blk(); for (int j = 0; j < 128; j++) e += fm_out[j] * fm_out[j]; } printf("     held for 1.7 s: %.4f\n", sqrt(e / 12800)); CV(sqrt(e / 12800) < 0.1 && fm_color[0], "F15 ECHO OUT: the song is gone"); }
    n = g_onkey_calls; mk_key(0x448b, 0, 2, 0); CV(g_onkey_calls == n + 2 && fm_color[0], "F16 let go: the player gets one whole press, FX OFF; the DJ's Color FX stays"); mk_key(0x4103, 1, 2, 0); fm_color[0] = fm_color[1] = 0;
    fm_on(0); fm_all(8000, 2); CV(fm_all(200, 0), "F17 and it rings out: the song bit for bit");
    CV(fm_press(0x448b, 0) == 2, "F18 FX ON/OFF without SHIFT: the player's"); fm_on(0);
    CV(fm_shift(0x448b, 0) == 0, "F18b with SHIFT and nothing on: ours, BACKSPIN"); fm_all(2000, 2); usleep(500000); fm_on(0); fm_all(300, 2);
    /* BACKSPIN, then CUT, on one of the player's own. From TRANS GATE it is 7 to BACKSPIN, from there 13 back to ECHO, from that 11 to CUT */
    fm_open(); fm_take(7); fm_take(-13); usleep(1500000);
    CV(CV_LOG("FX_PAGE chosen: ECHO") && CV_LOG("SELECT_APPLIED type=5") && fm_isup(), "F19 ECHO, the player's own");
    fm_all(700, 1); CV(fm_all(100, 1), "F20 it plays bit for bit");
    mk_key(0x4103, 1, 0, 0); mk_key(0x448b, 0, 0, 0);
    { double e = 0, x = 0; for (int i = 0; i < 100; i++) { fm_blk(); for (int j = 0; j < 128; j++) { double d = fm_out[j] - fm_in[j]; e += d * d; x += fm_in[j] * fm_in[j]; } }
      CV(e > 0.3 * x, "F21 BACKSPIN from it: something else than the song"); fm_all(1000, 2);
      for (int j = 0; j < 128; j++) if (fm_out[j] != 0.f) e = -1; CV(e > 0, "F22 after two beats: silence"); }
    mk_key(0x448b, 0, 2, 0); mk_key(0x4103, 1, 2, 0); fm_on(0); usleep(150000); CV(fm_all(100, 0), "F23 FX OFF: the song");      /* the page has seen it: else it switches off itself once the two beats are over */
    fm_on(1); fm_all(3, 1); CV(fm_all(100, 1), "F24 FX ON again: the player's ECHO bit for bit");
    fm_take(11); usleep(100000);
    CV(fm_page(), "F25 the page is still open");
    n = g_onkey_calls; mk_key(0x4103, 1, 0, 0); mk_key(0x448b, 0, 0, 0);
    CV(g_onkey_calls == n + 3, "F26 CUT: the player switches off at once"); fm_all(3, 2); CV(fm_all(50, 0), "F27 and nothing is left of the effect, though the player still calls it");
    mk_key(0x448b, 0, 2, 0); mk_key(0x4103, 1, 2, 0); CV(g_onkey_calls == n + 4, "F28 the release is not the player's"); fm_on(0);
    /* the player's own switch wins */
    fm_take(-7); usleep(1300000); CV(CV_LOG("FX_PAGE chosen: CRUSH") && fm_isup(), "F29 one of ours again");
    fm_move(3); CV(pr_log("FX_PAGE CRUSH ends: another Beat FX was chosen", 1000) && engine_type == 1, "F30 the Beat FX switch moves: the player's own effect is back");
    /* the switch's three places, each with a setting */
    #define FM_CFG "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfxeq = on\nriser = on\ninstant_sample = on\n"
    fm_on(0); fm_all(100, 0); cv_cfg("off", FM_CFG "beatfx_echo = spiral\nbeatfx_flanger = trans\n"); CV(pr_log("BEATFX_PLACE beatfx_echo = Spiral", 2000) && engine_type == 1 && !fm_isup(), "S1 beatfx_echo = spiral while the switch stands at REVERB: nothing changes yet");
    fm_move(1); CV(CV_LOG("SELECT_APPLIED type=7") && fm_mi()[60] == 2 && !fm_isup(), "S2 moved to ECHO: SPIRAL, also by name on the screen, and FX stays OFF");
    fm_move(3); CV(engine_type == 1 && fm_mi()[60] == 3, "S3 to REVERB, which is at stock: Reverb");
    cv_cfg("off", FM_CFG "beatfx_echo = spiral\nbeatfx_flanger = trans\nbeatfx_reverb = delay\n"); usleep(1000000); CV(fm_mi()[60] == 0, "S4 the place it stands at is set: heard at once");
    cv_cfg("off", FM_CFG "beatfx_echo = spiral\nbeatfx_flanger = trans\n"); usleep(800000); CV(engine_type == 1 && fm_mi()[60] == 3, "S5 back to stock: Reverb again");
    for (int i = 0; i < 30; i++) mk_key(0x4206, 1, 4, -1);
    fm_take(5); usleep(200000); fm_move(5); fm_all(200, 2);
    CV(engine_type == 2 && fm_isup() && fm_all(200, 1), "S6 CRUSH plays, the switch moves to FLANGER, which has TRANS: TRANS bit for bit, and CRUSH is over"); { unsigned l = fm_lit(); CV(l == 1u << 6, "S7 the page lights TRANS alone"); }
    fm_on(0); cv_cfg("off", FM_CFG); usleep(800000); CV(fm_mi()[60] == 5, "S8 all at stock: Flanger");
    /* effects of the page at the places of the switch, with FX ON and the song playing: as it changes, block for block */
    { int trans; float jump; const float song = 0.0229f;               /* the steepest the song itself is */
      fm_level(.5f); cv_cfg("off", FM_CFG "beatfx_echo = filter\nbeatfx_flanger = trans gate\n"); CV(pr_log("BEATFX_PLACE beatfx_flanger = Trans gate", 2000) && pr_log("BEATFX_BANK MY BANK", 100), "S9 trans gate and filter are places too"); usleep(800000);
      fm_move(3); fm_on(1); fm_all(60, 1); CV(fm_all(200, 1), "S10 REVERB is at stock: bit for bit the player's");
      fm_over(1, 500, &trans, &jump); printf("     REVERB to FILTER: %d blocks of TRANS, largest step %.4f (song %.4f)\n", trans, jump, song);
      CV(engine_type == 2 && fm_isup() && pr_log("FX_PAGE the BEAT FX switch plays FILTER", 500), "S11 to ECHO, which has FILTER: the player stands on TRANS, the page plays"); CV(!trans, "S12 TRANS itself is never heard"); CV(jump < song + .012f, "S13 and no click: no step beyond the song's own and the offset of the test's effect");
      CV(fm_all(200, 2), "S14 FILTER sounds");
      fm_over(3, 500, &trans, &jump); printf("     FILTER to REVERB: largest step %.4f\n", jump);
      CV(engine_type == 1 && fm_isup() && jump < song + .012f, "S15 back to REVERB: no click"); CV(fm_all(200, 1), "S16 the player's own, bit for bit");
      fm_over(1, 500, &trans, &jump); cv_cfg("off", FM_CFG "beatfx_echo = crush\nbeatfx_flanger = trans gate\n"); fm_wait(700, &trans, &jump); CV(!trans && pr_log("FX_PAGE the BEAT FX switch plays CRUSH", 500), "S17 the place it stands at gets another one of ours: that one plays, no TRANS between");
      cv_cfg("off", FM_CFG); fm_wait(900, &trans, &jump); CV(engine_type == 5 && fm_isup() && fm_all(200, 1), "S18 all at stock again while CRUSH sounds: the player's ECHO, bit for bit, FX still ON");
      fm_on(0); fm_move(5); }
    cv_screen(1, 0); usleep(500000); CV(!fm_page(), "F31 a browse list: the page closes"); cv_screen(0, 0); usleep(500000);
    fm_color[0] = fm_color[1] = 1; fm_on(1); CV(fm_press(0x448b, 0) == 2 && fm_color[0] == 1, "O9 with an effect the player's own switch chose, page closed: FX ON/OFF leaves the Color FX alone, as ever"); fm_color[0] = fm_color[1] = 0;
    fm_on(0); fm_full_page(); cv_cfg("off", FM_CFG "fx_more = on\n"); CV(pr_log("MODULE fx_more ON", 2000), "F32 the row with seven more"); usleep(300000);
    fl_mode(); fm_riser();
    CV(CV_LOG("CORE_READY"), "M4 core ready"); fm_end();
    return fails ? 1 : 0;
}
