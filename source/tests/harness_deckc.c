/* harness_deckc.c -- ExtendRR bench: harness modes `deckc` and `deckc_refused` (src/mods/deckc). Included by harness.c after
 * the deck test's, CDJ View's and UP NEXT's: the tempo engine, the decks and the library are theirs.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The ARM library itself with the player's keys, its list, and an audio thread that does what the player's does, block for
 * block and in time: two channels that take their sound from the table, the master, the headphones, each called through its
 * vtable word. Deck C's song is a WAV with a click on every beat, a louder one on the first of a bar. So what arrives says to
 * the frame whether it is in time, and any sample in the master that is not deck 1's or 2's is seen.
 * What it says on the screen and every order of keys are host tests (host_deckc_test.c).
 */
#include <math.h>
#include "../src/mods/deckc/deckc.h"
#define DQ_SONG "/dev/shm/extendrr/cmedia/usb1/sda/Contents/beta.wav"
#define DQ_ANLZ "/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/USBANLZ/P009/00000303/ANLZ0000.DAT"
#define DQ_BPM  139

#define DQ_SHOW() system("grep -E 'DECKC|SIG|CRASH' /dev/shm/extendrr/extendrr.log | cut -c1-500 | sed 's/^/    | /'")
#define DLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define DQ_CFG(more) SETCFG("rrfx = on\nsplash = off\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/cmedia\nmenu_dump = /dev/shm/extendrr/menu.raw\nview = player\ndeckc_gap = 900000\n" more)

static uint32_t dq_me[32], dq_ph[16], dq_entry[2][2], dq_hp[16];
static float dq_own[2][128], dq_out[2][128], dq_ears[128];
static struct {
    volatile int on, hold, stall, clicks, down1, late_us, bars, step, one[4], rise, fall; volatile unsigned blocks, master, room[2], left; volatile float third; volatile double rate[2]; volatile long base[2], from[2];
} dq;
static long dq_pos(int d) { return dq.base[d] + (long)((d ? jf_play2 : jf_play) ? (double)(dq.blocks - (unsigned)dq.from[d]) * 64 * dq.rate[d] : 0); }
static void dq_put(int d, long pos, double rate) { dq.rate[d] = rate; dq.base[d] = pos; dq.from[d] = (long)dq.blocks; }
static long dq_getpos(void *pe, int ch) { (void)pe; return dq_pos(ch & 1); }
static unsigned dq_qbpm(void *pe, int ch, int t) { (void)pe; return t ? (unsigned)(14000 * dq.rate[ch & 1] + 0.5) : 14000; }
static float dq_gain(int d, uint32_t at) { float f; memcpy(&f, (char *)cv_ic[d] + at, 4); return f; }

/* ---- the player's three functions ---- */
static void dqs_channel(void *self, int n)
{
    int d = self == cv_ic[1]; const float *s = (const float *)(uintptr_t)((uint32_t *)(uintptr_t)W32(MIXCH_ROUTE + 4 * d))[1]; float g = dq_gain(d, IC_FADE_NOW), to = dq_gain(d, IC_FADE_TO);
    static const float *was[2];
    for (int i = 0; i < 2 * n; i++) dq_out[d][i] = s[i] * g;
    if (was[d] && was[d] != s && (g != 0 || to != 0)) dq.step++;              /* another sound came in while it could be heard */
    was[d] = s;
    if (s != dq_own[d] && g > 0) dq.room[d]++;
    memcpy((char *)cv_ic[d] + IC_FADE_NOW, (char *)cv_ic[d] + IC_FADE_TO, 8);
}
static void dqs_master(void *self, int n)        /* its channels from its own list, as the player does it */
{
    const uint32_t *l = (const uint32_t *)(uintptr_t)((uint32_t *)self)[MO_CHANNELS / 4]; const float *a = (const float *)(uintptr_t)((uint32_t *)(uintptr_t)l[0])[IC_SOUND / 4], *b = (const float *)(uintptr_t)((uint32_t *)(uintptr_t)l[1])[IC_SOUND / 4];
    for (int i = 0; i < 2 * n; i++) dt_out[0][i] = a[i] + b[i];
}
static void dqs_ears(void *self, int n) { (void)self; memset(dq_ears, 0, sizeof *dq_ears * 2 * (unsigned)n); }          /* no CUE is on */

static void dq_listen(unsigned block)            /* deck C in the headphones: each click against deck 1's beats */
{
    static unsigned last; static int more, loud, one, which;      /* a click may begin on the last frames of a block and be loud in the next */
    static float before;                         /* with dq_saw nearly every sample is higher than the one before it, and lower when it runs backwards */
    for (int i = 0; i < 64; i++) {
        dq.rise += dq_ears[2 * i] > before; dq.fall += dq_ears[2 * i] < before; before = dq_ears[2 * i];
        float v = fabsf(dq_ears[2 * i]) / STRIP_GAIN; unsigned at = block * 64 + (unsigned)i;
        if (more) { if (v > 0.72f) loud = 1; if (!--more) { dq.clicks++; dq.down1 += loud; dq.bars += loud == one; if (loud) dq.one[which]++; } }
        if (v < 0.3f || at - last < 4000) continue;
        last = at;
        loud = v > 0.72f; more = 11;
        double tempo = dq.rate[0] - 1, pos = (double)dq.base[0] + ((double)at - (double)dq.from[0] * 64) * dq.rate[0] - 1180 * tempo, best = 1e9; int beat = 0;     /* Master Tempo's sound comes later: rr108.h TSM_MT_LATE */
        for (int k = 0; k < 400; k++) { double e = pos - (jf_beats[k][1] + jf_bp[1]) * 44.1; if (fabs(e) < fabs(best)) { best = e; beat = (int)(jf_beats[k][0] & 0xffff); } }
        int us = (int)(fabs(best) / 44.1 * 1000);
        if (us > dq.late_us) dq.late_us = us;
        one = beat == 1; which = (beat + 3) & 3;
    }
}
static void dq_count(void) { dq.late_us = dq.rise = dq.fall = dq.clicks = dq.down1 = dq.bars = dq.one[0] = dq.one[1] = dq.one[2] = dq.one[3] = 0; }
static void *dq_audio(void *arg)
{
    struct timespec t; double t0 = 0, now; unsigned n0 = 0;
    (void)arg;
    for (;;) {
        if (dq.stall) { usleep((unsigned)dq.stall * 1000); dq.stall = 0; }      /* the test's machine stood still: what was missed comes in one go */
        clock_gettime(CLOCK_MONOTONIC, &t); now = (double)t.tv_sec + t.tv_nsec / 1e9;
        if (dq.hold) { usleep((unsigned)dq.hold * 1000); dq.hold = 0; t0 = 0; continue; }
        if (!t0) { t0 = now; n0 = dq.blocks; }
        while (dq.on && (double)(dq.blocks - n0) * 64 / 44100 < now - t0) {
            for (int d = 0; d < 2; d++) {
                int plays = d ? jf_play2 : jf_play; float f = dq_gain(d, 0x124);
                for (int i = 0; i < 128; i++) dq_own[d][i] = plays ? (float)((dq.blocks * 128 + (unsigned)i) * 2654435761u >> 20) / 16384.f * (d ? 1.f : -1.f) : 0;
                memcpy((char *)cv_ic[d] + IC_FADE_TO, &f, 4); memcpy((char *)cv_ic[d] + IC_FADE_TO + 4, &f, 4);
                ((void (*)(void *, int))(uintptr_t)W32(MIXCH_SLOT_UPDATE))(cv_ic[d], 64);
            }
            float g[2] = { dq_gain(0, IC_FADE_NOW), dq_gain(1, IC_FADE_NOW) }; unsigned r = dq.room[0] + dq.room[1]; static unsigned was;
            ((void (*)(void *, int))(uintptr_t)W32(MASTERCH_SLOT_UPDATE))(cv_mo, 64);
            ((void (*)(void *, int))(uintptr_t)W32(HPCH_SLOT_UPDATE))(dq_hp, 64);
            static float before[2];              /* the gain a block was made with */
            if (r == was) for (int i = 0; i < 128; i++) if (dt_out[0][i] != dq_own[0][i] * before[0] + dq_own[1][i] * before[1]) { dq.master++; break; }
            for (int i = 0; i < 128; i++) {      /* deck C over the crossfader: what is more in the master, of what is in the headphones; and deck 1's channel has its own back */
                float more = dt_out[0][i] - (dq_out[0][i] + dq_out[1][i]);
                if (dq_ears[i] > 0.3f * STRIP_GAIN) dq.third = more / dq_ears[i];
                if (r == was && dq_out[0][i] != dq_own[0][i] * before[0]) { dq.left++; break; }
            }
            was = r; before[0] = g[0]; before[1] = g[1];
            dq_listen(dq.blocks); dq.blocks++;
        }
        usleep(700);
    }
    return NULL;
}

/* ---- the player around it ---- */
static void dq_page(uintptr_t a) { int p[2]; if (pipe(p)) exit(2); if (write(p[1], (const void *)(a & ~0xfffu), 4) != 4) map_page(a); close(p[0]); close(p[1]); }
static void dq_far(uintptr_t at, uint32_t undo, uintptr_t from, void *fn)       /* the word at `from` goes to `at`: takes back what the first two did, then on to fn */
{ dq_page(at); W32(at) = undo; W32(at + 4) = 0xe51ff004u; W32(at + 8) = (uint32_t)(uintptr_t)fn; W32(from) = 0xea000000u | (((at - from - 8) >> 2) & 0xffffff); __builtin___clear_cache((char *)at, (char *)at + 12); __builtin___clear_cache((char *)from, (char *)from + 4); }
static int dq_saw;                               /* between the clicks: 0 a noise, 1 a slow saw that climbs for 128 frames and falls in one, so that one hears which way it runs */
static void dq_song(int damaged)                 /* a click on each beat, and its analysis with the beats */
{
    static int16_t b[2 * 4410]; uint8_t h[44] = "RIFF....WAVEfmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\x10\xb1\2\0\4\0\x10\0data"; int secs = 90, beats = (secs - 1) * DQ_BPM / 60; uint32_t n = (uint32_t)secs * 176400;
    FILE *f = fopen(DQ_SONG ".new", "wb");
    memcpy(h + 40, &n, 4); n += 36; memcpy(h + 4, &n, 4); if (damaged) memset(h, 0x5a, sizeof h);
    fwrite(h, 1, 44, f);
    for (int k = 0; k < secs * 10; k++) {
        for (int i = 0; i < 8820; i++) b[i] = (int16_t)((dq_saw ? i & 254 : i * 37 & 255) - 128);
        for (int q = 0; q < beats; q++) { long at = (long)(((int)(q * 60000.0 / DQ_BPM + 0.5) + 200) * 44.1) - (long)k * 4410; for (long i = at; i < at + 8; i++) if (i >= 0 && i < 4410) b[2 * i] = b[2 * i + 1] = q % 4 ? 18000 : 30000; }
        fwrite(b, 2, 8820, f);
    }
    fclose(f); rename(DQ_SONG ".new", DQ_SONG);
    uint8_t a[8192]; f = fopen(DQ_ANLZ, "rb"); size_t l = fread(a, 1, 1024, f); fclose(f);
    uint32_t all = 24 + 8 * (uint32_t)beats;
    memset(a + l, 0, 24); memcpy(a + l, "PQTZ", 4); BEW(a + l + 4, 24); BEW(a + l + 8, all); BEW(a + l + 20, beats);
    for (int q = 0; q < beats; q++) { uint8_t *e = a + l + 24 + 8 * q; uint32_t ms = (uint32_t)(q * 60000.0 / DQ_BPM + 0.5) + 200; e[0] = 0; e[1] = (uint8_t)(q % 4 + 1); e[2] = DQ_BPM * 100 >> 8; e[3] = DQ_BPM * 100 & 255; BEW(e + 4, ms); }
    BEW(a + 8, l + all); f = fopen(DQ_ANLZ, "wb"); fwrite(a, 1, l + all, f); fclose(f);
}
static void dq_player(void)
{
    static const uint32_t JC[][2] = { MIXJOIN_CODE }, HC[][2] = { HPCH_CODE }, MC[][2] = { MIXCH_CODE };
    static float knob[8] = { 0, 0, 1, 1, 1, 1 }; static const uint32_t PC[][2] = { PHONES_CODE }, TC[][3] = { PS_TEMPO_CODE }, BC[][3] = { DBS_CODE };
    dt_player(); cv_setup(); cv_mixer(1);
    jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)dq_getpos);
    stub(0x5b51c, (void *)dq_qbpm); W32(0x5b51c + 8) = 0xe3500000u; W32(0x5b51c + 12) = 0xe24dd014u;
    cv_code(TC, sizeof TC / sizeof *TC); cv_code(BC, sizeof BC / sizeof *BC);
    for (unsigned i = 0; i < sizeof HC / sizeof *HC; i++) { dq_page(HC[i][0]); W32(HC[i][0]) = HC[i][1]; }
    for (unsigned i = 0; i < sizeof MC / sizeof *MC; i++) { dq_page(MC[i][0]); W32(MC[i][0]) = MC[i][1]; }
    for (unsigned i = 0; i < sizeof PC / sizeof *PC; i++) { dq_page(PC[i][0]); W32(PC[i][0]) = PC[i][1]; }
    for (unsigned i = 0; i < sizeof JC / sizeof *JC; i++) { dq_page(JC[i][0]); W32(JC[i][0]) = JC[i][1]; }
    cv_mo[MO_CHANNELS / 4] = (uint32_t)(uintptr_t)cv_vec; cv_mo[MO_KNOB / 4] = (uint32_t)(uintptr_t)knob; for (int d = 0; d < 2; d++) cv_ic[d][IC_SOUND / 4] = (uint32_t)(uintptr_t)dq_out[d];
    dq_page(MIXCH_SLOT_UPDATE); dq_page(HPCH_SLOT_UPDATE);
    W32(MIXCH_SLOT_UPDATE) = A_MIXCH_UPDATE; W32(HPCH_SLOT_UPDATE) = A_HPCH_UPDATE;
    dq_far(0x79f00, 0xe8bd4038u, A_MIXCH_UPDATE + 8, (void *)dqs_channel);         /* its second word only copies r1: the pop takes all of it back */
    dt_fn(A_HPCH_UPDATE, HC[0][1], HC[1][1], 0xe8bd40f0u, 0, (void *)dqs_ears);
    dt_fn(0x55050, 0xe92d41f0u, 0xe3a07000u, 0xe8bd41f0u, 0, (void *)dqs_master);
    memcpy(dq_me, cv_me, sizeof cv_me); dq_me[ME_PHONES / 4] = (uint32_t)(uintptr_t)dq_ph; W32(A_ME_SINGLETON) = (uint32_t)(uintptr_t)dq_me;
    cv_float(&dq_ph[PHONES_MIXING / 4], 0); cv_float(&dq_ph[PHONES_LEVEL / 4], 0.7f);
    dq_hp[HPCH_BUFFER / 4] = (uint32_t)(uintptr_t)dq_ears;
    for (int d = 0; d < 2; d++) {
        dq_entry[d][0] = (uint32_t)d; dq_entry[d][1] = (uint32_t)(uintptr_t)dq_own[d]; W32(MIXCH_ROUTE + 4 * d) = (uint32_t)(uintptr_t)dq_entry[d];
        cv_ic[d][IC_NUMBER / 4] = (uint32_t)d; ((uint8_t *)cv_ic[d])[IC_CUE_ON] = 0;
        jf_pl[d][0xd4 / 4] = dt_pl[d][0xd4 / 4]; jf_pl[d][0xc8 / 4] = (uint32_t)(uintptr_t)dt_rd[d];
        cv_stat[d][5] = cv_stat[d][6] = 14005; ((uint8_t *)cv_stat[d])[33] = 10; ((uint8_t *)cv_stat[d])[46] = 0x10; ((uint8_t *)cv_stat[d])[48] = d ? PS_Q_BIT : PS_Q_BIT | PS_MASTER_BIT;
        dt_decks(d, 1, 800000, 2000);
    }
    for (int i = 0, n = 0; i < pdb_pages * PG - 20; i++) { uint32_t w[5]; memcpy(w, pdb_img + i, sizeof w); if (w[0] == 9000 && w[4] == 303) { w[0] = DQ_BPM * 100; memcpy(pdb_img + i, w, 4); n++; } else if (i == pdb_pages * PG - 21 && !n) printf("     the song's BPM is not in the library\n"); }
    { FILE *o = fopen("/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/rekordbox/export.pdb", "wb"); fwrite(pdb_img, 1, (size_t)pdb_pages * PG, o); fclose(o); }
    system("mkdir -p /dev/shm/extendrr/cmedia/usb1/sda/Contents"); dq_song(0);
    /* the player's own list, the cursor on that song */
    up_page(DBS_STATE); up_page(UIB_LINES + UIB_LIST_STRIDE); W32(DBS_STATE) = (uint32_t)(uintptr_t)up_state;
    memset(up_state, 0, sizeof up_state); W32((uintptr_t)up_state) = 2; W32((uintptr_t)up_state + DBS_LEVEL) = 1;
    for (unsigned r = 0; r < UIB_ROWS; r++) brw_line(r, "", 0);
    up_row(0, "Alpha Night", 101); up_row(1, "Beta", 303); up_row(2, "Folder", 0); W32((uintptr_t)up_state + DBS_ROWS(1)) = 3;
    W32(UI_BROWSE + UIB_ACTIVE_LIST) = 0; W32(UI_BROWSE + UIB_CURSOR) = 1; W32(UI_BROWSE + UIB_MENU) = 0; W32(UI_BROWSE + UIB_DEVICE) = 3; W32(UI_BROWSE) = 2;
    dq_put(0, 441000, 1); dq_put(1, 441000, 1); jf_play = 1; jf_play2 = 0; cv_stat[1][1] = 3;
    cv_fader(0, 1); cv_fader(1, 0);
}
/* deck C's threads. *stray: how many of them may work on another core than cpu1 */
static int dq_threads(int *stray)
{
    int n = 0; DIR *d = opendir("/proc/self/task"); struct dirent *e; char p[64], b[32], on[32];
    *stray = 0;
    while (d && (e = readdir(d))) {
        snprintf(p, sizeof p, "/proc/self/task/%.12s/comm", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue;
        if (fgets(b, sizeof b, f) && (!strncmp(b, "xrr_xd", 6) || !strncmp(b, "xrr-deckc", 9))) { n++; if (cpus_allowed(atoi(e->d_name), on, sizeof on) && strcmp(on, "1")) { ++*stray; printf("    %.12s may work on %s\n", b, on); } }
        fclose(f);
    }
    if (d) closedir(d);
    return n;
}
static int dq_tap(unsigned id, unsigned ch, int shift)      /* -> how many of the key's own two events the player got */
{
    if (shift) mk_key(0x4103, ch ? ch : 1, 0, 0);
    int n = g_onkey_calls; mk_key(id, ch, 0, 0); usleep(40000); mk_key(id, ch, 2, 0); n = g_onkey_calls - n;
    if (shift) mk_key(0x4103, ch ? ch : 1, 2, 0);
    return n;
}
static int dq_none(void) { return W32(HPCH_SLOT_UPDATE) == A_HPCH_UPDATE && W32(MIXCH_SLOT_UPDATE) == A_MIXCH_UPDATE && W32(MASTERCH_SLOT_UPDATE) == 0x55050; }
static int dq_gone(int ms) { int s; for (; ms > 0; ms -= 50) { if (dq_none() && !dq_threads(&s)) return 1; usleep(50000); } printf("    slots %x %x, threads %d\n", W32(HPCH_SLOT_UPDATE), W32(MIXCH_SLOT_UPDATE), dq_threads(&s)); return 0; }
static int dq_until(volatile unsigned *what, unsigned n, int ms) { for (; ms > 0 && *what < n; ms -= 20) usleep(20000); return *what >= n; }
static void dq_fresh(void) { system("> /dev/shm/extendrr/extendrr.log"); }
/* it plays for so long: how it lies on deck 1's beats. PLAY starts it on the nearest one, as on decks 1 and 2, so its bar may begin on any of
 * them, but always on the same: dq_bar, 0 = with deck 1's bar, 1 to 3 = so many beats later, -1 = now here, now there */
static int dq_bar;
static int dq_intime(int ms, int most_us)
{
    if (dq_pos(0) + ms * 49L > 390 * 18900L) { dq_put(0, dq_pos(0) - 256 * 18900L, dq.rate[0]); usleep(2000000); }       /* deck 1 has 400 beats, 171 s: 64 bars back, or a slow machine measures against its last one */
    dq_count(); usleep((unsigned)ms * 1000);
    int c = dq.clicks, ok = c > ms * DQ_BPM / 60000 - 4 && dq.late_us <= most_us && dq.down1 > 1;
    dq_bar = -1; for (int k = 0; k < 4; k++) if (dq.one[k] && dq.one[k] == dq.down1) dq_bar = k;
    ok = ok && dq_bar >= 0 && (dq_bar || dq.bars == c);
    printf("    %d clicks in %d ms, %d of them loud, %d where they belong in the bar (its bar begins %d beats after deck 1's), at most %.2f ms off\n", c, ms, dq.down1, dq.bars, dq_bar, dq.late_us / 1000.0);
    return ok;
}

/* HEAR DECK 3, as the deck test asks for it. The library exports nothing, so the module writes down where the two calls are */
static int (*dq_hear)(int, int, uint32_t); static void (*dq_now)(struct xrr_deckc_now *);
static int dq_state(int want, int ms, struct xrr_deckc_now *o) { for (; ms > 0; ms -= 50) { dq_now(o); if (o->state == want) return 1; usleep(50000); } printf("    state %d, \"%s\"\n", o->state, o->say); return 0; }
static void dq_calls(void)
{
    unsigned a = 0, b = 0; FILE *f = popen("grep -o 'DECKC calls .*' /dev/shm/extendrr/extendrr.log | tail -1", "r");
    if (fscanf(f, "DECKC calls %x %x", &a, &b) != 2) a = b = 0;
    pclose(f); MCHECK(a && b, "DC0 the two calls for the deck test are there");
    dq_hear = (int (*)(int, int, uint32_t))(uintptr_t)a; dq_now = (void (*)(struct xrr_deckc_now *))(uintptr_t)b;
}
static int dq_settings(void) { int n = -1; FILE *f = popen("grep -c 'SETTING deckc' /dev/shm/extendrr/extendrr.log", "r"); if (fscanf(f, "%d", &n) != 1) n = -1; pclose(f); return n; }
static void deckc_test_step(void)
{
    struct xrr_deckc_now w; unsigned m;
    if (!dq_hear || !dq_now) return;
    m = dq.master; dq_put(0, 441000, 1); jf_play2 = 1; cv_stat[1][1] = 2; cv_fader(1, 1); dq.step = 0; dq.room[0] = dq.room[1] = 0; dq_fresh();
    dq_now(&w); MCHECK(w.state == XRR_DC_NONE && dq_none(), "DCH1 nothing asked: nothing there");
    MCHECK(dq_hear(XRR_DC_MASTER, 0, 0) == -3 && dq_hear(XRR_DC_PHONES, 2, 777) == -2, "DCH2 the master before it plays, or a song that is not in the library: refused");
    MCHECK(dq_hear(XRR_DC_PHONES, 2, 303) == 0 && dq_state(XRR_DC_COMES, 2000, &w) && dq_state(XRR_DC_PLAYS, 16000, &w) && W32(MIXCH_SLOT_UPDATE) == A_MIXCH_UPDATE, "DCH3 one call, the setting is off and no key is pressed: it comes, starts by itself and plays; the channels' function is the player's");
    usleep(2000000); MCHECK(dq_intime(8000, 3500) && !dq_bar, "DCH4 on deck 1's beats and bars: the deck test waits for the bar"); dq_now(&w);
    MCHECK(w.in_time == 1 && !w.fader && !w.waits && dq.master == m && dq.room[0] + dq.room[1] == 0, "DCH5 it says it is in time; the master is the two decks bit for bit");
    MCHECK(dq_tap(0x4101, 2, 0) == 2 && dq_tap(0x4101, 1, 0) == 2 && dq_tap(0x4102, 2, 0) == 2, "DCH6 PLAY and CUE of both sides stay the player's");
    MCHECK(dq_hear(XRR_DC_MASTER, 0, 0) == 0, "DCH7 the second step"); usleep(1500000); dq_now(&w);
    MCHECK(w.waits && !strcmp(w.say, "WAITS: FADE A DECK OUT AND STOP IT") && dq.master == m && dq.room[0] + dq.room[1] == 0, "DCH8 both decks play: it waits and says for what, the master is as before");
    cv_fader(1, 0); usleep(400000); jf_play2 = 0; cv_stat[1][1] = 3; usleep(900000); dq_now(&w);
    MCHECK(!w.waits && !w.fader && dq.room[1] == 0, "DCH9 deck 2 faded out and stopped: it has that fader, at zero"); cv_fader(1, 1);
    MCHECK(dq_until(&dq.room[1], 200, 3000) && !dq.step, "DCH10 and comes in from zero"); dq_now(&w); MCHECK(w.fader == 2, "DCH11 it says the room hears it on fader 2");
    dq_hear(XRR_DC_STOP, 0, 0); unsigned r = dq.blocks, n = dq.room[1]; usleep(300000); dq_count(); usleep(700000); (void)r; (void)n;
    MCHECK(dq.clicks == 0 && dq_gone(5000), "DCH12 STOP: silent, and hooks and threads are gone"); dq_now(&w); MCHECK(w.state == XRR_DC_NONE, "DCH13 nothing there");
    int set = dq_settings(); dq.step = 0; m = dq.master; dq_hear(XRR_DC_PHONES, 2, 303); dq_state(XRR_DC_PLAYS, 20000, &w); usleep(1000000); dq.hold = 1300;
    MCHECK(dq_state(XRR_DC_ENDED, 4000, &w) && !strncmp(w.say, "A GAP OF ", 9) && dq_gone(6000) && dq_settings() == set, "DCH14 a gap: the guard ends it, and `say` has the reason. No setting was touched");
    dq_hear(XRR_DC_STOP, 0, 0); usleep(500000); MCHECK(dq.master == m, "DCH15 the master stayed the player's");

    /* the other way for the second step: the crossfader. It rests a little past the middle, as on the test player */
    cv_ic[0][IC_XF_SIDE / 4] = 1; cv_ic[1][IC_XF_SIDE / 4] = 2; cv_cross(0.55f); jf_play2 = 1; cv_stat[1][1] = 2; cv_fader(1, 0.4f); usleep(300000);         /* deck 1 is the MASTER: that is the one it follows */ m = dq.master; dq.left = 0;
    MCHECK(dq_hear(XRR_DC_PHONES, 2, 303) == 0 && dq_state(XRR_DC_PLAYS, 20000, &w) && dq_hear(XRR_DC_XFADER, 0, 0) == 0, "DCX1 the second step with the crossfader"); usleep(1000000); dq_now(&w);
    MCHECK(w.waits && !strcmp(w.say, "TO MIX: CROSSFADER CURVE TO THRU") && dq.master == m && W32(MIXCH_SLOT_UPDATE) == A_MIXCH_UPDATE, "DCX2 the switch is not at THRU: it says so; the channels' function is the player's");
    cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; usleep(500000); cv_cross(0.7f); usleep(300000); cv_cross(0.4f); usleep(1200000); dq_now(&w);
    MCHECK(w.waits && !strcmp(w.say, "FIRST: CROSSFADER ALL THE WAY LEFT") && dq.master == m, "DCX3 THRU, and it is moved about in the middle: the master is the two decks bit for bit");
    cv_cross(0); usleep(500000); dq_now(&w); MCHECK(!w.waits && !w.fader && !w.percent && dq.master == m, "DCX4 at the silent end: it may, and still nothing is changed");
    for (int i = 1; i <= 80; i++) { cv_cross((float)i / 100.f); usleep(8000); } usleep(2500000); dq_now(&w); float x = (0.8f - 0.02f) / 0.96f, g = x * (0.76f + 0.24f * x);
    printf("    at 80 %% of its way: %.3f of a deck, expected %.3f; it says %d %%\n", (double)dq.third, (double)g, w.percent);
    MCHECK(w.fader == 3 && fabsf(dq.third - g) < 0.01f && abs(w.percent - (int)(g * 100)) < 2 && dq.master > m, "DCX5 at four fifths: the master is both decks and that much of deck C"); MCHECK(dq.left == 0, "DCX6 deck 1's channel has its own sound back after every block"); MCHECK(dq_intime(6000, 5000) && !dq_bar, "DCX7 and it stays on deck 1's beats and bars");
    cv_cross(1); usleep(600000); dq_count(); usleep(2000000); MCHECK(dq.clicks > 2, "DCX7b the crossfader open to the end: it is still in the headphones, its CUE is on"); cv_cross(0.8f); usleep(600000);
    cv_cross(0); usleep(600000); m = dq.master; usleep(1500000); MCHECK(dq.master == m, "DCX8 back at the silent end: the master is the two decks bit for bit again");
    cv_cross(0.6f); usleep(500000); cv_ic[0][IC_XF_SIDE / 4] = 1; cv_ic[1][IC_XF_SIDE / 4] = 2; usleep(600000); m = dq.master; usleep(1000000); cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; usleep(1000000);
    MCHECK(dq.master == m, "DCX9 the switch leaves THRU: it is out, and does not come back by itself"); cv_cross(0); usleep(300000); cv_cross(0.9f); usleep(800000); MCHECK(dq.master > m, "DCX10 from the silent end again: it is there"); dq.hold = 1300;
    MCHECK(dq_state(XRR_DC_ENDED, 4000, &w) && !strncmp(w.say, "A GAP OF ", 9) && dq_gone(6000), "DCX11 a gap while the room hears it: the guard ends it, all hooks are out"); m = dq.master; usleep(1000000);
    MCHECK(dq.master == m && dq.left == 0, "DCX12 the master is the two decks bit for bit"); dq_hear(XRR_DC_STOP, 0, 0); usleep(500000);
}

/* one round of the player's lights: a side's mode buttons and pads as they are after everyone's hooks; 0 = dark, also when nobody said anything */
static const char *dq_lights(int d)
{
    static char o[12]; sc_refresh(d);
    for (int i = 0; i < 8; i++) { int v = sc_led(13 + (unsigned)i, (unsigned)d + 1); o[i + i / 4] = (char)('0' + (v > 9 ? 0 : v)); }
    o[4] = ' '; o[9] = 0; return o;
}
#include "harness_deckwrap.c"
#include "harness_deck3view.c"
#include "harness_deck3vj.c"
#include "harness_deckpads.c"
#include "harness_deckleft.c"
#include "harness_deckfour.c"
#include "harness_deckwheel.c"
static int deckc_mode(const char *mode)
{
    pthread_t th; int stray = 0, n, refused = !strcmp(mode, "deckc_refused"), wrap = !strcmp(mode, "deckc_wrap");
    if (wrap) dw_clock(50);
    fails = 0; dq_saw = !strcmp(mode, "deckc_wheel"); dq_player();
    if (refused) W32(0x54d18) = 0xe5966024u;
    sc_objects(); dq_page(0x26e618); up_page(0x470f00); stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618;
    if (!strcmp(mode, "deckc_view") || !strcmp(mode, "deckc_vj")) { W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); dv_effects(); }
    if (!strcmp(mode, "deckc_left") || !strcmp(mode, "deckc_four") || !strcmp(mode, "deckc_sides")) dl_words();
    if (!strcmp(mode, "deckc_sides")) { dq_page(A_ACTIVE_DECK); dq_page(ACTIVE_DECK); W32(A_ACTIVE_DECK) = ACTIVE_DECK_W0; W32(A_ACTIVE_DECK + 4) = ACTIVE_DECK_W1; W32(A_ACTIVE_DECK + 8) = ACTIVE_DECK_W2; W32(ACTIVE_DECK) = 1; }          /* which deck the player's DECK 1/2 is on */
    if (!strcmp(mode, "deckc_wheel")) dv_words();
    if (!strcmp(mode, "deckc_view") || !strcmp(mode, "deckc_vj")) DV_CFG("vertical", "off"); else DQ_CFG("deckc_left = 500\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    dq.on = 1; pthread_create(&th, NULL, dq_audio, NULL); usleep(2500000);
    MCHECK(DLOG("CORE_READY") && DLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    MCHECK(DLOG("MODULE deckc READY") && !DLOG("DECKC [^c]") && dq_none() && !dq_threads(&stray), "DC1 off, as delivered: ready, no hook, no thread, no line");
    dq_calls();
    MCHECK(dq_tap(0x4101, 1, 0) == 2 && dq_tap(0x4104, 1, 0) == 2 && dq_tap(0x4104, 1, 1) == 2, "DC2 off: PLAY, VINYL and SHIFT + VINYL are the player's");
    if (wrap) { deckc_wrap(); goto done; }
    if (!strcmp(mode, "deckc_view")) { deckc_view(); goto done; }
    if (!strcmp(mode, "deckc_vj")) { deckc_vj(); goto done; }
    if (!strcmp(mode, "deckc_pads")) { deckc_pads(); goto done; }
    if (!strcmp(mode, "deckc_left")) { deckc_left(); goto done; }
    if (!strcmp(mode, "deckc_four")) { deckc_four(); goto done; }
    if (!strcmp(mode, "deckc_sides")) { deckc_sides(); goto done; }
    if (!strcmp(mode, "deckc_row")) { deckc_row(); goto done; }
    if (!strcmp(mode, "deckc_wheel")) { deckc_wheel(); goto done; }
    if (refused) {
        DQ_CFG("deckc_left = 500\ndeckc = headphones\n");
        MCHECK(dt_wait("DECKC refused: the sound.s functions are not the known ones", 5000) && dq_gone(4000), "DCR1 the headphones' function is another one: refused, no hook, no thread");
        MCHECK(dq_tap(0x4310, 2, 1) == 2 && dq_tap(0x4101, 1, 0) == 2 && DLOG("MODULE rrfx ON"), "DCR2 and every key is the player's, the rest runs");
        W32(0x54d18) = 0xe5966020u; W32(0x79b5c) = 0xe5d000beu; DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(700000); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc_fader = empty\ndeckc = mix\n");
        MCHECK(dt_wait("DECKC refused", 5000) && dq_gone(4000), "DCR3 the channel's function is another one: MIX on an empty deck's fader is refused as a whole");
        W32(0x79b5c) = 0xe5d000bdu; W32(0x5509c) = 0xe595301cu; DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(700000); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = mix\n");
        MCHECK(dt_wait("DECKC refused", 5000) && dq_gone(4000), "DCR3 the master's function is another one: the same for MIX on the crossfader");
        DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(700000); dq_fresh(); DQ_CFG("deckc_left = 90\ndeckc = headphones\n");
        MCHECK(dt_wait("DECKC refused", 5000) && dq_gone(4000) && !DLOG("DECKC on"), "DCR4 an old file with HEADPHONES is MIX: refused as a whole too, no deck that the room never hears");
        W32(0x5509c) = 0xe5953018u; DQ_CFG("deckc_left = 90\ndeckc = off\n"); usleep(700000); dq_fresh(); DQ_CFG("deckc_left = 90\ndeckc = mix\n");
        MCHECK(dt_wait("DECKC on: in the headphones, and on the crossfader", 5000), "DCR4b every function is the known one again, off and on: it comes"); usleep(5000000);
        MCHECK(dq_tap(0x4310, 2, 1) == 0 && dt_wait("DECKC not loaded: THE PLAYER IS TOO BUSY", 3000) && !DLOG("DECKC song"), "DCR5 9 % of the processor left: no song comes, and it says why");
        rename(DQ_SONG, DQ_SONG ".away"); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = mix\n"); usleep(5500000); dq_tap(0x4310, 2, 1);
        MCHECK(dt_wait("DECKC song 303 of USB1", 3000) && dt_wait("DECKC the song failed: THE SONG IS NOT ON THE STICK", 4000), "DCR6 the file is not there: it says so"); DQ_SHOW(); fflush(stdout); rename(DQ_SONG ".away", DQ_SONG);
        dq_song(1); dq_fresh(); dq_tap(0x4310, 2, 1);
        MCHECK(dt_wait("DECKC the song failed: THIS FILE TYPE CANNOT PLAY", 5000), "DCR7 a damaged file: it says so");
        MCHECK(dq.master == 0, "DCR8 and nothing of all this was in the master");
        goto done;
    }

    /* ---- in the mix, its volume closed: only the headphones have it ----
     * This player has not the words of the channel's faders (harness_deckleft.c has), so its volume is the crossfader. The switch is on THRU, and it stays at its silent end but for DC8b */
    const uint32_t side[2] = { cv_ic[0][IC_XF_SIDE / 4], cv_ic[1][IC_XF_SIDE / 4] }, cross = cv_mo[0x64 / 4]; cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; cv_cross(0);
    dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = headphones\n");
    MCHECK(dt_wait("DECKC on: in the headphones, and on the crossfader", 5000) && !DLOG("DECKC on: in the headphones only") && W32(HPCH_SLOT_UPDATE) != A_HPCH_UPDATE && W32(MIXCH_SLOT_UPDATE) == A_MIXCH_UPDATE, "DC3 HEADPHONES in an old file is MIX: the headphones' function is hooked and it has a way into the mix; the channels' is the player's"); DQ_CFG("deckc_left = 500\ndeckc = mix\n");
    usleep(5000000);
    MCHECK(dq_threads(&stray) >= 4 && !stray, "DC4 its threads work on cpu1 only");
    MCHECK(dq_tap(0x4310, 2, 1) == 0 && dt_wait("DECKC song 303 of USB1 comes, side 1", 3000) && dt_wait("DECKC song: [0-9]+ beats", 5000), "DC5 SHIFT + LOAD 2 in the player's list: the song under its cursor, with its beats, for the left side; LOAD is kept from the player");
    usleep(1500000); dq_count(); n = dq_tap(0x4101, 1, 0); usleep(900000); int fast = dq.clicks > 0;
    MCHECK(n == 0 && dt_wait("DECKC plays from .* on the beat of deck 1.*tempo .7[0-9][0-9] of 100000", 3000), "DC6 PLAY 1: it starts on the beat of deck 1, the MASTER, with its tempo; kept from the player");
    MCHECK(fast, "DC6b and it is heard at once");
    usleep(5000000); n = dq_intime(12000, 3500); if (!n) DQ_SHOW(); MCHECK(n, "DC7 in the headphones it lies on deck 1's beats");
    MCHECK(dq.master == 0 && dq.left == 0 && dq.room[0] + dq.room[1] == 0, "DC8 its volume is closed: the master is deck 1 and nothing else, bit for bit");
    for (int i = 1; i <= 80; i++) { cv_cross((float)i / 100.f); usleep(8000); } usleep(1500000); { unsigned m = dq.master; usleep(300000); float x = (0.8f - 0.02f) / 0.96f, g = x * (0.76f + 0.24f * x); printf("    open to 80 %%: the room has %.3f of it, expected %.3f\n", (double)dq.third, (double)g);
      MCHECK(dq.master > m && fabsf(dq.third - g) < 0.01f && dq.left == 0 && DLOG("DECKC") && !DLOG("DECKC STOPPED"), "DC8b opened: the room hears it, as far as it is open, and deck 1's channel is deck 1's");
      cv_cross(0); usleep(600000); m = dq.master; usleep(1500000); MCHECK(dq.master == m && dq.left == 0, "DC8c closed: at once the master is deck 1 and nothing else again, bit for bit"); dq.master = 0; }
    MCHECK(dq_tap(0x4101, 2, 0) == 2 && dq_tap(0x4310, 2, 0) == 2 && dq_tap(0x4124, 1, 0) == 0 && dq_tap(0x4104, 1, 1) == 2, "DC9 the right side is the player's as ever; the other buttons of the left one are kept from it, but SHIFT + VINYL: that setting is deck C's as well");
    MCHECK(dq_tap(0x4104, 1, 0) == 0 && dq_tap(0x4104, 1, 1) == 2 && dq_tap(0x4104, 1, 0) == 0 && dq_tap(0x4104, 1, 1) == 2, "DC9b VINYL: the left side is deck 1; VINYL again: deck C; SHIFT + VINYL is the player's on both");
    dq_tap(0x4102, 1, 0); usleep(500000); dq_count(); usleep(1500000); MCHECK(dq.clicks == 0, "DC10 CUE: it stands");
    dq_put(0, dq_pos(0), 1.02); cv_stat[0][5] = 14285; usleep(300000); dq_fresh(); dq_tap(0x4101, 1, 0);
    MCHECK(dt_wait("on the beat of deck 1.*tempo .27[0-9][0-9] of 100000, Master Tempo by itself", 3000), "DC11 deck 1 is 2 % faster now: it starts with 2.7 %, and Master Tempo comes on by itself");
    usleep(5000000); MCHECK(dq_intime(9000, 5000) && dq.master == 0, "DC12 and lies on its beats again");
    dq_put(0, dq_pos(0), 0.99); cv_stat[0][5] = 13865; usleep(6000000); MCHECK(dq_intime(8000, 5000) && dq.master == 0, "DC12b deck 1's slider goes to -1 % while deck C plays: it follows");
    /* PLAY with the player's own Master Tempo code at the tempos of 24 December, when the guard stopped it 0.2 to 0.3 s after PLAY */
    {   static const struct { double rate; int stat; const char *tempo; } T[] = { { 1.0925, 15295, ".(9[89]|10[01])[0-9][0-9] of" }, { 0.8938, 12513, "-(9[89]|10[01])[0-9][0-9] of" }, { 1.0230, 14322, ".(29|30)[0-9][0-9] of" }, { 0.9932, 13905, ".[0-9]?[0-9] of" } }; char p[160];
        for (int k = 0; k < 4; k++) {
            dq_tap(0x4102, 1, 0); dq_put(0, dq_pos(0), T[k].rate); cv_stat[0][5] = (uint32_t)T[k].stat; usleep(1500000); dq_fresh(); dq_count(); dq_tap(0x4101, 1, 0); usleep(900000); fast = dq.clicks > 0;
            snprintf(p, sizeof p, "on the beat of deck 1.*tempo %s", T[k].tempo); int on = dt_wait(p, 3000), heard = dt_wait("DECKC start: [0-9]+ blocks", 9000); usleep(1500000);
            snprintf(p, sizeof p, "DC12c PLAY with deck 1 at %.0f %%: that tempo, it is heard at once, on the beat, and stays", T[k].rate * 100); MCHECK(on && fast && heard && DLOG("DECKC start: .* [0-9] after") && !DLOG("DECKC STOPPED") && dq_intime(8000, 5000) && dq.master == 0, p);
            system("grep -a 'DECKC \\(start\\|plays\\|STOP\\)' /dev/shm/extendrr/extendrr.log | cut -d' ' -f3- | cut -c1-150 | sed 's/^/    /'"); fflush(stdout);
        }
        dq_put(0, dq_pos(0), 1.0925); cv_stat[0][5] = 15295; dq_tap(0x4102, 1, 0); usleep(1000000); dq_fresh(); for (int k = 0; k < 7; k++) { dq_tap(0x4101, 1, 0); usleep(330000); }
        MCHECK(dt_wait("DECKC start: .* [0-9] after", 9000) && !DLOG("DECKC STOPPED"), "DC12d PLAY 1 seven times in 2.3 s at +10 %: it plays, no fault"); usleep(1500000); MCHECK(dq_intime(8000, 5000) && dq.master == 0, "DC12e on the beats");
        dq_put(0, dq_pos(0), 0.99); cv_stat[0][5] = 13865; usleep(1000000); }
    /* its headphones CUE */
    dq_fresh(); n = dq_tap(0x4108, 1, 1); usleep(500000); dq_count(); usleep(2000000); MCHECK(n == 0 && dt_wait("DECKC headphones CUE off", 100) && !dq.clicks, "DC13a SHIFT + MASTER TEMPO 1: out of the headphones; kept from the player");
    n = dq_tap(0x4107, 1, 1); usleep(500000); dq_count(); usleep(2500000); MCHECK(n == 0 && dt_wait("DECKC headphones CUE on", 100) && dq.clicks > 2 && dq.master == 0, "DC13b SHIFT + TEMPO RANGE 1: in them again; kept from the player");
    MCHECK(dq_tap(0x4207, 0, 1) == 0 && dq_tap(0x4101, 1, 0) == 2, "DC13 SHIFT + BACK: hands off. A PLAY 1 right after it is the player's at once (18i: nothing for two seconds)"); dq_count(); usleep(2500000); MCHECK(dq.clicks > 2, "DC14 deck C plays on");
    MCHECK(dq_tap(0x420e, 0, 0) == 0 && dq_tap(0x4124, 1, 0) == 0 && dq_tap(0x4124, 2, 0) == 2 && dq_tap(0x420e, 0, 1) == 2, "DC14b DECK 1/2, as delivered: the left side works deck 3 again; with SHIFT it is the player's");
    MCHECK(dq_tap(0x420e, 0, 0) == 0 && dq_tap(0x4124, 1, 0) == 2, "DC14c and once more: it does not"); DQ_CFG("deckc_left = 500\ndeckc_hand = off\ndeckc = mix\n"); usleep(700000);
    MCHECK(dq_tap(0x420e, 0, 0) == 2 && dq_tap(0x4124, 1, 0) == 2 && dq_tap(0x4310, 2, 1) == 0 && dt_wait("DECKC song 303 of USB1 comes", 3000), "DC14d set to stock: the key is the player's, and SHIFT + LOAD still deck 3's"); usleep(1500000); dq_tap(0x4101, 1, 0); usleep(2000000);
    dq_put(0, 441000, 1); cv_stat[0][5] = 14005;

    /* ---- Automix beside it: neither switches the other off. Only the settings are looked at here: this bench's player has not the words that Automix needs, so it does not run beside deck 3. What it does itself is harness_automix.c's ---- */
    usleep(1500000); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = mix\nautomix = on\n"); usleep(3000000); dq_count(); usleep(2500000);
    MCHECK(!DLOG("DECKC (STOPPED|switched off|not now|off)|SETTING (deckc|automix) = off") && dq.clicks > 2 && dq.master == 0, "DC14e the setting automix = on: deck 3 plays on, and nothing of it is in the master"); if (DLOG("DECKC (STOPPED|not now)")) DQ_SHOW();
    DQ_CFG("deckc_left = 500\ndeckc = off\nautomix = on\n"); n = dq_gone(8000); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = mix\nautomix = on\n");
    MCHECK(n && dt_wait("DECKC on: in the headphones, and on the crossfader", 8000) && !usleep(2000000) && !DLOG("DECKC (STOPPED|not now)|SETTING (deckc|automix) = off"), "DC14f deck 3 off and on while automix = on: it comes, and that setting stays on");
    DQ_CFG("deckc_left = 500\ndeckc_idle = 4\ndeckc = off\n"); dq_gone(8000); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc_idle = 4\ndeckc = mix\n"); n = dt_wait("DECKC on", 8000) && dt_wait("DECKC asleep", 15000) && dq_gone(8000); dq_fresh();
    MCHECK(n && dq_tap(0x4310, 2, 1) == 0 && dt_wait("DECKC song 303 of USB1 comes", 9000), "DC14g no song for its time: asleep, its threads are gone; SHIFT + LOAD wakes it"); usleep(2000000);
    MCHECK(!DLOG("DECKC asleep"), "DC14h with a song it stays awake");
    DQ_CFG("deckc_left = 500\ndeckc_idle = 600\ndeckc = mix\n"); usleep(700000);
    usleep(3000000); dq_tap(0x4310, 2, 1); dt_wait("DECKC song: [0-9]+ beats", 6000); usleep(1500000); dq_tap(0x4101, 1, 0); usleep(2000000); DQ_CFG("deckc_left = 500\ndeckc = mix\n"); usleep(700000);

    /* ---- on the fader of an empty deck ---- */
    dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc_fader = empty\ndeckc = mix\n"); dq_put(1, 441000, 1); jf_play2 = 1; cv_stat[1][1] = 2; cv_fader(1, 1); usleep(3000000);
    MCHECK(W32(MIXCH_SLOT_UPDATE) != A_MIXCH_UPDATE && dq.room[0] + dq.room[1] == 0 && dq.master == 0, "DC15 EMPTY FADER, both decks busy: it waits, the master is the two decks bit for bit");
    cv_fader(0, 0); usleep(1000000); MCHECK(dq.room[0] == 0 && dq.master == 0, "DC16 deck 1 faded out but still running: it waits"); cv_fader(0, 1); usleep(500000); cv_fader(0, 0); usleep(300000);
    MCHECK(dq.room[0] == 0 && dq.master == 0, "DC17 faded in again before it stopped: deck 1 as before, bit for bit");
    jf_play = 0; cv_stat[0][1] = 3; usleep(800000); cv_fader(0, 1);
    MCHECK(dq_until(&dq.room[0], 200, 3000) && dq.room[1] == 0 && !dq.step, "DC18 deck 1 stops: its fader is deck C's now, and that only changed at zero");
    dq_put(0, 441000, 1); jf_play = 1; cv_stat[0][1] = 2; usleep(1000000); n = (int)dq.room[0]; usleep(500000); MCHECK((int)dq.room[0] > n && !dq.step, "DC19 deck 1 is started again while the room hears deck C: nothing changes in the room");
    cv_fader(0, 0); usleep(1000000); n = (int)dq.room[0]; cv_fader(0, 1); usleep(1200000); MCHECK((int)dq.room[0] == n && dq.master == 0 && !dq.step, "DC20 fader down and up: deck 1 again, bit for bit, no step");

    /* ---- the guard ---- */
    usleep(1000000); dq_fresh(); dt_decks(0, 1, 800000, 2000); dq_tap(0x4310, 2, 1); dt_wait("DECKC song 303", 3000); usleep(3000000);
    cv_stat[0][3] = 237000; dt_decks(0, 1, 100000, 2000); usleep(1500000);
    MCHECK(!DLOG("DECKC STOPPED"), "DC21 deck 1's song is ending, 2.3 s are left to decode and to play: that is no fault");
    cv_stat[0][3] = 10000; dt_decks(0, 1, 800000, 2000); usleep(600000); dt_decks(0, 1, 9000, 2000); usleep(700000); dt_decks(0, 1, 160000, 2000); usleep(600000);
    MCHECK(!DLOG("DECKC STOPPED"), "DC21b a hot cue far away on deck 1: what was decoded is gone at once and comes again, that is no fault");
    for (int a = 800000; a > 100000; a -= 35000) { dt_decks(0, 1, a, 2000); usleep(250000); }                  /* it starves: a little less every time */
    MCHECK(dt_wait("DECKC STOPPED: DECK 1 RAN SHORT OF SOUND", 3000) && dq_gone(6000) && DLOG("SETTING deckc = off"), "DC22 the same with 230 s to play: deck C ends at once, its setting is off, hooks and threads are gone");
    dt_decks(0, 1, 800000, 2000); DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(12000000); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = mix\n"); dt_wait("DECKC on", 5000); usleep(5000000);
    dq_tap(0x4310, 1, 1); dt_wait("DECKC song: [0-9]+ beats", 6000); usleep(1500000); n = dq_tap(0x4101, 1, 0); { int on = dt_wait("DECKC plays from", 3000), (*its)(int) = (int (*)(int))ar_find("xrr_deckc_side"); if (n || !on) { printf("    the player got %d of PLAY 1, the left side is deck %d's\n", n, its ? its(0) : -1); fflush(stdout); DQ_SHOW(); }
      MCHECK(!n && on, "DC22a switched on again, a song by SHIFT + LOAD 1, PLAY 1: it plays"); } usleep(1500000);
    dq.stall = 300; usleep(1500000); MCHECK(!DLOG("DECKC STOPPED"), "DC22b the test's machine stands still for 300 ms and catches up: not deck C's fault, and under the bench's limit"); dq.hold = 1300;
    MCHECK(dt_wait("DECKC too much at once: A GAP OF [0-9.]+ ms IN THE SOUND. Deck 3: the emergency loop", 4000) && !DLOG("DECKC STOPPED") && !DLOG("SETTING deckc = off") && !dq_none(), "DC23 one long gap between two blocks while it plays: the emergency loop, it is not stopped, it stays on"); if (!DLOG("the emergency loop")) DQ_SHOW();
    MCHECK(dt_wait("DECKC all is well: ", 20000) && !DLOG("DECKC STOPPED"), "DC23a no other gap: the song goes on by itself"); if (!DLOG("DECKC all is well")) DQ_SHOW();
    usleep(3000000); dq_fresh(); int own = dq_tap(0x4101, 1, 0) == 0; usleep(900000); own &= !DLOG("DECKC plays from") && dq_tap(0x4101, 1, 0) == 0; MCHECK(own && dt_wait("DECKC plays from", 3000), "DC23b the buttons are still its own: PLAY 1 pauses it, and PLAY 1 starts it again"); DQ_CFG("deckc_left = 500\ndeckc = off\n");
    MCHECK(dq_gone(6000) && dq_tap(0x4101, 1, 0) == 2, "DC24 switched off: hooks and threads are gone, the buttons are the player's");
    dq_count(); usleep(1000000); MCHECK(dq.clicks == 0 && dq.master == 0 && !dq.step, "DC25 the master never had a sample that was not deck 1's or 2's, or deck C's on its fader");
    cv_ic[0][IC_XF_SIDE / 4] = side[0]; cv_ic[1][IC_XF_SIDE / 4] = side[1]; cv_mo[0x64 / 4] = cross; usleep(10000000); DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(1000000); deckc_test_step();
done:
    printf("    %u blocks, %u wrong in the master, deck C on fader 1 in %u and on fader 2 in %u\n", dq.blocks, dq.master, dq.room[0], dq.room[1]);
    DQ_SHOW();
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef DLOG
