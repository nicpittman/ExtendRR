/* keepload.c -- ExtendRR: is any deck worse off with Song rescue than without it, and what fits into the memory? keepstress.sh runs it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * In the small world of host_keepstress_test.c, whose clock is made up: the same minutes once with keep_songs = off and once with on. Two decks
 * play FLACs or WAVs of real size and jump every 20 s, a song is loaded on Deck 3 from the same stick (as xd_load.c reads: only while no deck needs
 * the stick, half of the time), the player records to USB2. The stick gives what the player's own have given (3.5 to 7.2 MB/s). Asked is
 *   - each deck's reserve: the least it has while nobody jumps, and how long after a jump until 10 s are decoded again;
 *   - how long Deck 3 waits for its song.
 * Then who gets how much of the memory that was free on the player with two, three and four decks. The player here is a model, see there. */
#define KEEPLOAD 1
#define main stress_main
#include "host_keepstress_test.c"
#undef main

#define FLAC 1                                   /* places in SIZE: 35 MB, 5 min; 6 minutes of WAV; 6 minutes of 24 bit, 96 kHz */
#define WAV  2
#define HIRES 3
static const double RATE_OF[] = { 0, 110000, 176400, 576000 };
struct seen { double least[2], again[2], deck3; int silent; };
static int g_d3_strict, g_d3_no, g_d3_left; static int g_d3_port; static int64_t g_d3_from, g_d3_ready;
static void *deck3(void *none)
{
    static uint8_t b[65536]; (void)none;
    for (;;) {
        struct xd_real r; int need = 0;
        if (g_d3_size <= 0 || g_d3_got >= g_d3_size || vt < g_d3_from) { st_yield(20000); continue; }
        if (!g_d3_got) xrr_keep_room((int)(g_d3_size >> 20) + 2);
        if (!g_d3_got && g_d3_strict && (g_d3_left = xd_mem_left_mb()) < (int)(g_d3_size >> 20) + 80) { g_d3_no = 1; g_d3_size = -1; continue; }      /* xd_file_open: NOT ENOUGH MEMORY */
        for (int d = 0; d < 2; d++) { xd_real_deck(d, &r); need |= r.needs && xrr_keep_state(d) != KEEP_ALONE; }
        if (need) { st_yield(20000); continue; }
        struct stick *s = &g_stick[g_d3_port]; int64_t t = vt, from = s->busy > vt ? s->busy : vt; s->busy = from + 150 + s->us; (void)b;
        while (vt < from + 150 + s->us) st_yield(from + 150 + s->us - vt);
        g_d3_got += 65536; if (g_d3_got >= g_d3_size) { g_d3_got = g_d3_size; g_d3_ready = vt; }
        st_yield(vt - t + 2000);
    }
    return NULL;
}
static void *recorder(void *none)                /* 176 KB a second to USB2, four times a second */
{
    (void)none;
    for (;;) { if (g_rec_is > 0) { struct stick *s = &g_stick[1]; int64_t from = s->busy > vt ? s->busy : vt; s->busy = from + 150 + (int64_t)s->us * 44100 / 65536; } st_yield(250000); }
    return NULL;
}
static void clear(void) { g_d3_size = g_d3_got = 0; g_deck3 = 0; eject(0); eject(1); char why[80]; int64_t t = vt; while (!empty(why, sizeof why) && vt - t < 60000000) st_yield(20000); }
/* One look in 2000 lets another thread in, so a look at a word costs 0.4 us of the made-up clock. With one in 80 it was 11 us, a hundred times what it is on a player: choosing
 * a piece of a long song took five times as long as reading it, and with some seeds the copy fell behind the deck for that alone */
static void start_deck(int us, int mb, uint64_t seed) { clear(); good_sticks(); g_next = vt + (1ll << 40); g_stick[0].us = g_stick[1].us = us; g_memory = mb; g_prob = 2000; g_drag = 2; g_rng = mix(seed); kl_new(0); }
static void song_on(int d, int port, int song) { load(d, port, song, 1, 1); D[d].bps = RATE_OF[song]; D[d].bpm = 12800; }

static struct seen minutes(int on, int us, int one, int two, int port2, int third, int rec, uint64_t seed)
{
    struct seen o = { { 99, 99 }, { 0, 0 }, 0, 0 }; int full[2] = { 0, 0 }; int64_t jumped[2];
    start_deck(us, 214, seed); g_set = on; g_rec_is = rec; st_yield(600000); song_on(0, 0, one); song_on(1, port2, two); jumped[0] = jumped[1] = vt;
    g_deck3 = 1; g_d3_got = 0; g_d3_port = 0; g_d3_from = vt + 15000000; g_d3_ready = 0; g_d3_size = SIZE[third];
    for (int64_t t0 = vt, next = vt + 20000000; vt - t0 < 150000000; st_yield(20000)) {
        if (vt >= next) { next += 20000000; int d = (int)((vt - t0) / 20000000) & 1; jump(d, (int64_t)((double)D[d].len * (0.1 + 0.8 * ((double)((vt - t0) / 20000000 * 7 % 10) / 10)))); jumped[d] = vt; full[d] = 0; }
        for (int d = 0; d < 2; d++) {
            double a = ahead_s(&D[d]); if (at_end(&D[d])) { full[d] = 0; continue; }
            if (!full[d] && a >= 10) { full[d] = 1; double s = (double)(vt - jumped[d]) / 1e6; if (s > o.again[d]) o.again[d] = s; }
            if (full[d] == 1 && a >= 17) full[d] = 2;                               /* a deck keeps 17.6 s ahead */
            if (full[d] == 2 && a < o.least[d]) o.least[d] = a;
            o.silent += a < 0.2 && vt - jumped[d] > 1000000;
        }
    }
    o.deck3 = g_d3_ready ? (double)(g_d3_ready - g_d3_from) / 1e6 : 999; g_set = 1; return o;
}
static void compare(const char *what, int us, int one, int two, int port2, int third, int rec)
{
    struct seen a[2] = { { { 99, 99 }, { 0, 0 }, 0, 0 }, { { 99, 99 }, { 0, 0 }, 0, 0 } }; char b[200]; long x = 0;
    for (int s = 0; s < 4; s++) for (int on = 0; on < 2; on++) {
        struct seen o = minutes(on, us, one, two, port2, third, rec, 100 + (uint64_t)s);
        for (int d = 0; d < 2; d++) { if (o.least[d] < a[on].least[d]) a[on].least[d] = o.least[d]; if (o.again[d] > a[on].again[d]) a[on].again[d] = o.again[d]; }
        if (o.deck3 > a[on].deck3) a[on].deck3 = o.deck3;
        a[on].silent += o.silent;
    }
    x = n_halted; n_halted = 0;
    printf("INFO %s, %.1f MB/s: least reserve without rescue %.1f and %.1f s, with %.1f and %.1f; 10 s again after a jump %.2f and %.2f s, with %.2f and %.2f; Deck 3 has its song after %.1f s, with %.1f; stopped by itself %ld times\n", what, 65536.0 / us / 1.048576,
        a[0].least[0], a[0].least[1], a[1].least[0], a[1].least[1], a[0].again[0], a[0].again[1], a[1].again[0], a[1].again[1], a[0].deck3, a[1].deck3, x);
    snprintf(b, sizeof b, "%s, %.1f MB/s: no deck's reserve is lower with Song rescue, none waits longer after a jump, nor does Deck 3", what, 65536.0 / us / 1.048576);
    int ok = a[1].silent <= a[0].silent && a[1].deck3 <= a[0].deck3 * 1.05 + 0.5; for (int d = 0; d < 2; d++) ok &= a[1].least[d] >= a[0].least[d] - 0.25 && a[1].again[d] <= a[0].again[d] + 0.3;
    CHECK(ok && !x, b);
}

/* free: what is free without a song of ours, with so many extra decks that have their songs */
static uint64_t g_from = 5;                      /* SEED */
static void memory(int mb, int extra, int one, int two)
{
    static const char *const NAME[] = { "", "FLAC 35 MB", "WAV 61 MB", "24/96 198 MB" }; char b[200]; int left = 999; double held = 0;
    start_deck(14200, mb, g_from); g_rec_is = 0; g_deck3 = extra; g_d3_size = g_d3_got = extra > 0; song_on(0, 0, one); song_on(1, 0, two);
    for (int64_t t0 = vt; vt - t0 < 200000000; st_yield(50000)) { int m = xd_mem_left_mb(); double h = (double)g_held / 1048576; if (m < left) left = m; if (h > held) held = h; }
    printf("INFO %d MB free, %d decks, %s and %s:", mb, 2 + extra, NAME[one], NAME[two]);
    for (int d = 0; d < 2; d++) { struct kp_song *k = kp_of(d, 0); printf(" deck %d %s %.0f MB%s", d + 1, !k ? "nothing" : k->state == KP_WHOLE ? "whole" : kp_ready(d, 0) == 1 ? "to its end" : "a part", k ? k->held / 16.0 : 0, d ? "" : ","); if (xrr_keep_part(d) >= 0) printf(" = %d:%02d", xrr_keep_part(d) / 60, xrr_keep_part(d) % 60); if (xrr_keep_bare(d)) printf(" (%s)", xrr_keep_bare(d)); }
    printf("; %.0f MB held at most, %d MB free at least\n", held, left);
    /* two of 24/96 on one stick of 4.4 MB/s are more than it gives: the copy cannot stay ahead of them. Then nothing is claimed */
    int two_large = one == HIRES && two == HIRES, ok = held <= 128 && left >= 79 && kp_of(0, 0) && (two_large || kp_ready(0, 0));
    for (int d = 0; d < 2; d++) { int here = kp_ready(d, 0), all = xrr_keep_state(d) == KEEP_ALL, part = xrr_keep_part(d) >= 0; ok &= here == 1 ? all : here ? part && !all : !part && !all; }
    snprintf(b, sizeof b, "%d MB free, %d decks, %s and %s: at most 128 MB, 80 MB stay free, the screen says what is here", mb, 2 + extra, NAME[one], NAME[two]); CHECK(ok, b);
}
/* Two, three and four decks that are loaded one after the other, each with a song of so many MB, as the DJ does it. all: MB that are free with no song on any
 * deck. On the player 220 in the first minutes, 185 with decks 3 and 4 open (its logs of 26 December). An extra deck's song is there as a whole, or is
 * refused as xd_file_open does, never because of what is kept; and what the two decks that the room hears get is never nothing */
static void decks(int all, int n, const int *mb)
{
    static const int SONG[][2] = { { 30, 4 }, { 40, 12 }, { 50, 5 }, { 95, 13 } }; int song[4], left = 999, refused = 0, want_no = 0, extras = 0; char b[200], words[4][60];
    for (int i = 0; i < n; i++) for (int j = 0; j < 4; j++) if (SONG[j][0] == mb[i]) song[i] = SONG[j][1];
    start_deck(14200, all, 5); g_rec_is = 0; g_d3_strict = 1; g_deck3 = n > 2; g_d3_size = n > 2 ? -1 : 0; g_d3_port = 1;
    for (int d = 0; d < 2; d++) { load(d, 0, song[d], 1, 1); D[d].bps = mb[d] > 90 ? 176400 : 125000; D[d].bpm = 12800; for (int64_t t0 = vt; vt - t0 < 30000000; st_yield(50000)) { int m = xd_mem_left_mb(); if (m < left) left = m; } }
    for (int i = 2; i < n; i++) {
        int no = all - extras - mb[i] < 80; want_no += no; g_d3_no = 0; g_d3_got = 0; g_d3_from = vt; g_d3_size = SIZE[song[i]];
        for (int64_t t0 = vt; vt - t0 < 60000000 && g_d3_size > 0 && g_d3_got < g_d3_size; st_yield(50000)) { int m = xd_mem_left_mb(); if (m < left) left = m; }
        snprintf(words[i], sizeof words[i], g_d3_no ? "Deck %d refuses its %d MB (%d free)" : "Deck %d all %d MB", i + 1, mb[i], g_d3_left);
        if (g_d3_no) refused++; else { extras += mb[i] + 4; g_memory -= mb[i] + 4; }
        g_d3_size = i + 1 < n || g_d3_no ? -1 : 0; g_d3_got = 0;
    }
    for (int64_t t0 = vt; vt - t0 < 20000000; st_yield(50000)) { int m = xd_mem_left_mb(); if (m < left) left = m; }
    printf("TABLE %d MB |", all); int ok = left >= 60 && refused == want_no;
    for (int d = 0; d < 2; d++) { struct kp_song *k = kp_of(d, 0); int has = k ? (int)k->held : 0, part = xrr_keep_part(d); printf(" Deck %d %d of %d MB%s", d + 1, has / 16, mb[d], kp_ready(d, 0) == 1 ? " = to its end" : ""); if (part >= 0) printf(" = %d s from here", part); if (xrr_keep_bare(d)) printf(" (%s)", xrr_keep_bare(d)); printf(" |"); ok &= has >= 64 && kp_ready(d, 0); }
    for (int i = 2; i < n; i++) printf(" %s |", words[i]);
    printf(" %d MB free, %d at least\n", xd_mem_left_mb(), left); g_d3_strict = 0; g_d3_size = 0;
    snprintf(b, sizeof b, "%d decks, %d %d %d %d MB, %d MB free: decks 1 and 2 have a part at least, never less than 60 MB free, a load is refused only as without Song rescue", n, mb[0], mb[1], n > 2 ? mb[2] : 0, n > 3 ? mb[3] : 0, all); CHECK(ok, b);
}
static void gives_back(void)
{
    start_deck(14200, 165, 9); g_rec_is = 0; g_deck3 = 1; g_d3_size = g_d3_got = 1; song_on(0, 0, WAV); song_on(1, 0, WAV); st_yield(90000000); D[1].playing = 0; st_yield(1000000);
    uint32_t a = kp_of(0, 0)->held, b = kp_of(1, 0)->held; int before = xd_mem_left_mb(); int64_t t = vt; xrr_keep_room(37); double took = (double)(vt - t) / 1000; uint32_t a2 = kp_of(0, 0)->held, b2 = kp_of(1, 0)->held;
    printf("INFO Deck 3 wants 37 MB, %d MB are free: %u and %u MB held, then %u and %u, after %.1f ms of the made-up clock; %d MB free\n", before, a / 16, b / 16, a2 / 16, b2 / 16, took, xd_mem_left_mb());
    CHECK(took < 400 && xd_mem_left_mb() >= 37 + 79 && a2 >= a && b2 < b, "Deck 3 wants memory: it has it in less than 0.4 s, the deck that stands gives, the one that plays keeps all");
}
static void *load_main(void *none)
{
    (void)none; static const int US[] = { 18700, 14200, 8700 };
    for (int i = getenv("TABLE") ? 3 : 0; i < 3; i++) {
        compare("two FLACs, a FLAC on Deck 3, all on USB1", US[i], FLAC, FLAC, 0, FLAC, 0);
        compare("two WAVs, a WAV on Deck 3, all on USB1", US[i], WAV, WAV, 0, WAV, 0);
        compare("FLAC on USB1, WAV on USB2, which records", US[i], FLAC, WAV, 1, FLAC, 1);
        compare("two WAVs on USB1, USB2 records", US[i], WAV, WAV, 0, WAV, 1);
        compare("24/96 on both", US[i], HIRES, HIRES, 0, FLAC, 0);
    }
    static const int MB_OF[] = { 214, 194, 174, 139 }, DECKS[] = { 0, 1, 2, 2 };
    for (int i = 0; i < 4; i++) { memory(MB_OF[i], DECKS[i], FLAC, FLAC); memory(MB_OF[i], DECKS[i], WAV, WAV); memory(MB_OF[i], DECKS[i], HIRES, FLAC); memory(MB_OF[i], DECKS[i], HIRES, HIRES); }
    gives_back();
    static const int SETS[][4] = { { 30, 30, 30, 30 }, { 40, 40, 40, 40 }, { 50, 50, 50, 50 }, { 95, 40, 40, 40 }, { 40, 40, 40, 95 } };
    for (int f = 185; f <= 220; f += 35) for (int i = 0; i < 5; i++) for (int n = 2; n < 5; n++) if (i < 4 || n == 4) decks(f, n, SETS[i]);
    return NULL;
}
int main(void)
{
    g_fast = 1; g_trace = getenv("TRACE") != NULL; g_rng = mix(78); if (getenv("SEED")) g_from = (uint64_t)atol(getenv("SEED")); setvbuf(stdout, NULL, _IOLBF, 0);
    w_pe = (uintptr_t)w_engine; w_engine[PE_PLAYERS / 8] = (uintptr_t)w_players; fib[F_HAND].on = 1; put(0, 0); put(1, 0);
    for (int d = 0; d < 2; d++) { wire(d); D[d].state = 6; D[d].stop = 1; }
    st_start(F_PAGE1, page_thread, (void *)0); st_start(F_PAGE2, page_thread, (void *)1); st_start(F_POLL, poll_thread, NULL); st_start(F_DECK3, deck3, NULL); st_start(F_REC, recorder, NULL);
    st_yield(2000000);                           /* its hooks go in once, while it is on */
    load_main(NULL); for (int x = 0; x < X_N; x++) if (x_n[x]) { fails++; printf("FAIL %s (%ld)\n", X[x].name, x_n[x]); }
    RESULT();
}
