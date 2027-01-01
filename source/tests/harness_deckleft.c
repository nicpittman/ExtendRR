/* harness_deckleft.c -- ExtendRR tests: while the hands are on deck 3 the whole left side is deck 3 (mode deckc_left), in the order of the
 * log of 25 December 2026: load, PLAY, FADER 1, the EQ, DECK 1/2, back. Included by harness_deckc.c, whose player this is.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's channel here has its own first words, its own setters for fader, TRIM and EQ, and takes a knob only from a key that
 * reached it. So its five numbers say what deck 1 sounds like, and dq.third how loud deck 3 is in the master, sample for sample.
 */
#include <signal.h>
#include "../src/mods/deckc/dc_hands.h"
enum { DL_TRIM = 0x5018, DL_HI, DL_MID, DL_LOW, DL_FADER = 0x501d, DL_CUE = 0x5020 };
static uint32_t dl_vt[16]; static volatile int dl_jumps, dl_sleep; static float dl_hand[2] = { 1, 1 }; static int dl_side;          /* the side whose knobs the hand turns */
static uint32_t *dl_at(int d, unsigned id) { return id == DL_FADER ? &cv_ic[d][0x124 / 4] : id == DL_TRIM ? &cv_ic[d][0xc0 / 4] : &cv_eqo[d][4 + id - DL_HI]; }
static float dl_has(unsigned id) { float f; memcpy(&f, dl_at(0, id), 4); return f; }
static void dl_player(const uint8_t *k)          /* the player's own handlers: what reaches them goes to the channel */
{
    unsigned id = k[8] | k[9] << 8, d = k[10] - 1u; float v; memcpy(&v, k + 16, 4);
    if (d > 1 || (id != DL_FADER && (id < DL_TRIM || id > DL_LOW))) { if (id == DL_CUE && d < 2 && !k[11]) ((uint8_t *)cv_ic[d])[IC_CUE_ON] ^= 1; return; }
    if (k[11] != 5) return;
    { float was; memcpy(&was, dl_at((int)d, id), 4); if (fabsf(v - was) > .07f) dl_jumps++; }
    memcpy(dl_at((int)d, id), &v, 4);
}
static void dl_send(unsigned id, float v)
{
    typedef int (*okf)(void *, void *); static uint8_t k[40]; int raw = (int)(v * 1023);
    memset(k, 0, sizeof k); k[8] = id & 0xff; k[9] = id >> 8; k[10] = (uint8_t)(1 + dl_side); k[11] = 5; memcpy(k + 12, &raw, 4); memcpy(k + 16, &v, 4);
    ((okf)(uintptr_t)*(volatile uint32_t *)(uintptr_t)0x4771d4)((void *)0x1234, k);
}
static void dl_move(unsigned id, float from, float to) { int n = 1 + (int)(fabsf(to - from) / .04f); for (int i = 1; i <= n; i++) { dl_send(id, i == n ? to : from + (to - from) * (float)i / (float)n); usleep(30000); } if (id == DL_FADER) dl_hand[dl_side] = to; usleep(300000); }
static void dl_fader(float to) { dl_move(DL_FADER, dl_hand[0], to); }
static float dl_third(void) { dq.third = 0; for (int ms = 0; ms < 3000 && dq.third == 0; ms += 20) usleep(20000); return dq.third; }          /* at its next click; 0 = none came or it is silent */
static int dl_near(float a, float b) { return fabsf(a - b) < .03f; }
static int dl_deck1(float trim, float hi, float mid, float low, float fader) { int ok = dl_has(DL_TRIM) == trim && dl_has(DL_HI) == hi && dl_has(DL_MID) == mid && dl_has(DL_LOW) == low && dl_has(DL_FADER) == fader; if (!ok) printf("    deck 1: TRIM %.3f HI %.3f MID %.3f LOW %.3f FADER %.3f\n", dl_has(DL_TRIM), dl_has(DL_HI), dl_has(DL_MID), dl_has(DL_LOW), dl_has(DL_FADER)); return ok; }
static void dl_mic(uint32_t slot, float to) { static float at[2] = { .5f, .5f }; float *a = &at[slot == MIC_SLOT_EQLOW]; uint32_t u; for (int i = 1; i <= 10; i++) { float v = *a + (to - *a) * (float)i / 10; memcpy(&u, &v, 4); ((int (*)(void *, uint32_t))(uintptr_t)W32(slot))(0, u); usleep(30000); } *a = to; usleep(300000); }
static void dl_nap(int s) { (void)s; for (int i = 0; dl_sleep && i < 200; i++) usleep(50000); }
static int dl_thread(void)                       /* deck 3's own */
{
    DIR *d = opendir("/proc/self/task"); struct dirent *e; char p[64], b[32]; int id = 0;
    while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/task/%.12s/comm", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue; if (fgets(b, sizeof b, f) && !strncmp(b, "xrr-deckc\n", 10)) id = atoi(e->d_name); fclose(f); }
    if (d) closedir(d);
    return id;
}
/* before the library: the first words of the channel's function as they are, and the way on behind them; the setters */
static void dl_groove_words(void);
static void dl_words(void)
{
    static const uint32_t F[][2] = { FADE_CODE }, H[][2] = { HOLD_CODE };
    static const uint32_t MORE[][2] = { { 0x66ca4, 0xe3500000 }, { 0x66cac, 0xe12fff1e }, { 0x79b1c, 0xe1a00005 }, { 0x79b20, 0xe1a01004 },       /* the number, the table; both arguments back */
        { 0x9c984, 0xe5801000 }, { 0x9c988, 0xe12fff1e }, { 0x78068, 0xe12fff1e }, { 0x7757c, 0xe5903000 }, { 0x77584, 0xe1a00000 }, { 0x77590, 0xe12fff1e } };      /* Trim::setValue; the ends of the other two */
    dq_page(0x9c984); dq_page(0x66ca4);
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) { dq_page(F[i][0]); W32(F[i][0]) = F[i][1]; }
    for (unsigned i = 0; i < sizeof H / sizeof *H; i++) { dq_page(H[i][0]); W32(H[i][0]) = H[i][1]; }
    for (unsigned i = 0; i < sizeof MORE / sizeof *MORE; i++) W32(MORE[i][0]) = MORE[i][1];
    dq_far(0x79f00, 0xe8bd4038u, 0x79b24, (void *)dqs_channel);
    __builtin___clear_cache((char *)0x77000, (char *)0x7a000); __builtin___clear_cache((char *)0x66000, (char *)0x67000); __builtin___clear_cache((char *)0x9c000, (char *)0x9d000);
    for (int d = 0; d < 2; d++) { cv_eqo[d][0] = (uint32_t)(uintptr_t)dl_vt; cv_knobs(d, .5f, .5f, .5f); cv_float(dl_at(d, DL_TRIM), .38f); }
    signal(SIGUSR2, dl_nap); g_onkey_extra = dl_player; dl_groove_words();
}
#define DL_ON "deckc_left = 500\ndeckc_fader = fader 1\ndeckc = mix\n"
#define DL_KNOBS "deckc_left = 500\ndeckc_fader = mic knobs\ndeckc = mix\n"         /* the choice: MIC EQ HI and LOW are deck 3's own */
static void dl_song(void) { dq_tap(0x4310, 2, 1); dt_wait("DECKC song: [0-9]+ beats", 6000); usleep(1500000); const int n = dq_tap(0x4101, 1, 0); if (!dt_wait("DECKC plays from", 3000)) { int (*its)(int) = (int (*)(int))ar_find("xrr_deckc_side"); printf("    PLAY 1 did not start it: the player got %d of the key, the left side is deck %d's\n", n, its ? its(0) : -1); fflush(stdout); DQ_SHOW(); } usleep(3000000); }
static void dl_cfg(const char *more) { char b[700]; snprintf(b, sizeof b, "rrfx = on\nsplash = off\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/cmedia\nmenu_dump = /dev/shm/extendrr/menu.raw\nview = player\ndeckc_gap = 900000\n%s", more); SETCFG(b); }          /* as DQ_CFG */
static void dl_again(const char *cfg) { dq_fresh(); dl_cfg(cfg); dt_wait("DECKC on", 6000); usleep(5000000); dl_song(); }
/* The groovebox and deck 3: whoever is switched on last is there, and SHIFT + SLIP LOOP is that one's */
static void gqs_att(void *self, float *lr, int n);
static void dl_groove_words(void)                /* what harness_groove.c puts there beyond this player */
{
    dq_page(0x76298); W32(0x55158) = 0xeb00844eu;
    { uint32_t *w = (uint32_t *)0x76298; w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)gqs_att; __builtin___clear_cache((char *)w, (char *)(w + 4)); }
    sc_objects(); dq_page(0x26e618); up_page(0x470f00); stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618;
}
#define DL_BOX "groove_limit = 100000\ngroove = "
static void dl_groove(void)
{
    int n; float f; char p[160];
    dl_again(DL_ON DL_BOX "off\n"); dl_fader(0); dl_fader(.7f); f = dl_has(DL_FADER); dq_fresh(); dl_cfg(DL_ON DL_BOX "on\n");
    MCHECK(dt_wait("EXTRA DECKS OFF, GROOVEBOX ON", 6000) && dt_wait("GROOVE ready: hold SLIP LOOP", 12000) && dl_has(DL_FADER) == f, "DL18 the Groovebox is switched on with the hands on deck 3 and FADER 1 up: deck 3 goes, deck 1 as it was"); usleep(1000000);
    dl_fader(f); MCHECK(dl_near(dl_has(DL_FADER), f) && !dl_jumps, "DL18 FADER 1 is deck 1's again");
    mk_key(0x4115, 1, 0, 0); usleep(800000); mk_key(0x4115, 1, 2, 0); usleep(500000); n = dq_tap(0x4115, 1, 1); MCHECK(!n && dt_wait("GROOVE goes out: SHIFT . its button", 2000), "DL19 SLIP LOOP held opens it, SHIFT + SLIP LOOP ends it"); usleep(3000000);
    dl_cfg("deckc_left = 500\ndeckc = off\n" DL_BOX "on\n"); usleep(1500000); dq_fresh(); dl_cfg(DL_ON DL_BOX "on\n"); int there = dt_wait("GROOVEBOX OFF, EXTRA DECKS ON", 6000) && dt_wait("DECKC on", 6000); usleep(5000000); dl_song(); dq_fresh(); n = dq_tap(0x4115, 1, 1); usleep(500000);
    snprintf(p, sizeof p, "DL20 deck 3 switched on again: the Groovebox goes, and SHIFT + SLIP LOOP is deck 3's (%d, %d)", there, n); MCHECK(there && !n && !DLOG("GROOVE (goes|on)"), p);
}
static void deckc_left(void)
{
    char p[200]; float f, was; int n; unsigned m;
    MCHECK(dl_deck1(.38f, .5f, .5f, .5f, 1), "DL0 deck 1 as in the log: TRIM 380, EQ in the middle, FADER 1 up"); dl_fader(.95f); dl_fader(1); MCHECK(dl_has(DL_FADER) == 1 && !dl_jumps, "DL0 deck 3 off: its knobs are the player's");
    dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = mix\n"); MCHECK(dt_wait("DECKC on: .*on FADER 1 while the hands are on it", 6000) && DLOG("FADE_READY") && DLOG("HOLD_READY"), "DL1 Deck 3 on MIX and nothing else set: FADER 1 is its volume"); usleep(5000000);
    dl_song(); MCHECK(DLOG("the left side is deck 3.s, with its fader and knobs; FADER 1 stands at 1000, deck 1 has 1000, deck 3 0 "), "DL2 SHIFT + LOAD, PLAY 1: the hands are on it, with fader and knobs");
    MCHECK(dq.clicks > 3 && dl_third() < .01f, "DL2 it plays in the headphones, the room hears nothing");
    m = dq.master; dl_fader(.5f); f = dl_third(); dl_fader(.8f); MCHECK(f < .01f && dl_deck1(.38f, .5f, .5f, .5f, 1) && dq.master == m && !m, "DL3 FADER 1 down to the half and up: the master is decks 1 and 2 bit for bit, and deck 1 stays where it is");
    dl_fader(0); usleep(500000); MCHECK(dq.master == m, "DL3 all the way down: still bit for bit"); dl_fader(.7f); MCHECK(dq.master > m, "DL4 up from there: the room has deck 3"); f = dl_third(); snprintf(p, sizeof p, "DL4 all the way down, then to 700: the room hears deck 3 at %.2f of it (%.2f), deck 1 as loud as before", f, lh_volume(.7f)); MCHECK(dl_near(f, lh_volume(.7f)) && dl_deck1(.38f, .5f, .5f, .5f, 1), p);
    dl_move(DL_LOW, .5f, .1f); dl_move(DL_MID, .5f, .7f); dl_move(DL_HI, .5f, .3f); dl_move(DL_TRIM, .38f, .6f); MCHECK(dl_deck1(.38f, .5f, .5f, .5f, 1), "DL5 LOW 1, MID 1, HI 1, TRIM 1: deck 1 has nothing of it");
    n = ((uint8_t *)cv_ic[0])[IC_CUE_ON]; int none = dq_tap(DL_CUE, 1, 0); usleep(600000); dq_count(); usleep(2000000); MCHECK(!none && !dq.clicks && ((uint8_t *)cv_ic[0])[IC_CUE_ON] == n && dt_wait("DECKC headphones CUE off", 100), "DL6 CUE of channel 1: deck 3 is out of the headphones, deck 1's CUE as it was");
    dq_tap(DL_CUE, 1, 0); usleep(600000); dq_count(); usleep(2000000); MCHECK(dq.clicks > 2, "DL6 again: in them");
    was = dl_third(); dq_fresh(); n = dq_tap(0x420e, 0, 0); usleep(400000); f = dl_third(); snprintf(p, sizeof p, "DL7 DECK 1/2, the hands on deck 1: deck 3 as loud as before (%.2f, %.2f), deck 1 too", was, f); MCHECK(!n && dt_wait("the left side is deck 1.s, .*FADER 1 stands at 700, deck 1 has 1000, deck 3 700 ", 1000) && dl_near(f, was) && was > .3f && dl_deck1(.38f, .5f, .5f, .5f, 1), p);
    dl_fader(.85f); MCHECK(dl_deck1(.38f, .5f, .5f, .5f, 1) && dl_near(dl_third(), was), "DL8 FADER 1 from 700 to 850: deck 1 has 1000, so it waits, and deck 3 does not move either"); dl_fader(1); dl_fader(.8f); MCHECK(dl_has(DL_FADER) == .8f && dl_near(dl_third(), was) && !dl_jumps, "DL8 up to 1000 and down again: deck 1 follows it, without a jump");
    dl_move(DL_LOW, .1f, .6f); MCHECK(dl_has(DL_LOW) == .6f && !dl_jumps, "DL8 LOW 1 past the middle: deck 1's again"); dl_move(DL_LOW, .6f, .5f);
    n = DLOG("SIG|CRASH"); dq_fresh(); for (int k = 0; k < 21; k++) { dq_tap(0x420e, 0, 0); usleep(k % 4 ? 250000 : 900000); } usleep(300000);
    { int in = 0, out = 0; FILE *q = popen("grep -c \"the left side is deck 3's\" /dev/shm/extendrr/extendrr.log; grep -c \"the left side is deck 1's\" /dev/shm/extendrr/extendrr.log", "r"); if (fscanf(q, "%d %d", &in, &out) != 2) in = -1; pclose(q); snprintf(p, sizeof p, "DL9 DECK 1/2 21 times: %d times to deck 3, %d times back, and neither deck moved", in, out); MCHECK(in == 11 && out == 10 && dl_has(DL_FADER) == .8f && dl_near(dl_third(), was) && !n, p); }
    dl_fader(.75f); MCHECK(dl_has(DL_FADER) == .8f && dl_near(dl_third(), was), "DL10 the hands on deck 3 again, FADER 1 at 800 and it has 700: it waits"); dl_fader(.4f); MCHECK(dl_near(dl_third(), lh_volume(.4f)) && dl_has(DL_FADER) == .8f, "DL10 past 700: it follows, deck 1 stays at 800"); dl_fader(.8f); was = dl_third();

    /* deck 3's thread stands still */
    int id = dl_thread(); dl_sleep = 1; syscall(SYS_tgkill, getpid(), id, SIGUSR2); usleep(1200000); dl_fader(.7f); MCHECK(id && dl_has(DL_FADER) == .8f, "DL11 deck 3's thread stands still: for two seconds deck 1's values are kept"); usleep(1500000); f = dl_has(DL_FADER);
    dl_fader(.6f); usleep(700000); MCHECK(f == .8f && dl_near(dl_has(DL_FADER), .6f) && dl_near(dl_third(), was), "DL11 then they are let go: deck 1 as it was, and the next touch has it"); dl_sleep = 0; usleep(500000); f = dl_has(DL_FADER); dl_fader(.5f); MCHECK(dl_has(DL_FADER) == f, "DL11 it goes on: FADER 1 is deck 3's alone again");
    dl_fader(0); usleep(600000); m = dq.master; usleep(1000000); MCHECK(dq.master == m, "DL11 all the way down: the master is decks 1 and 2 bit for bit again"); dl_fader(.5f);
    /* SHIFT + BACK, as when leaving for the player's own screen */
    MCHECK(dq_tap(0x4207, 0, 1) == 0 && !usleep(300000) && dl_has(DL_FADER) == f, "DL12 SHIFT + BACK: hands off, deck 1 as it was"); dl_fader(f); dl_fader(1); MCHECK(dl_has(DL_FADER) == 1 && !dl_jumps, "DL12 and FADER 1 is its again from where it was");
    /* the pads: SHIFT + SLIP LOOP is deck 3's while the hands are on it */
    dq_tap(0x420e, 0, 0); usleep(300000); MCHECK(dq_tap(0x4115, 1, 1) == 0 && !DLOG("GROOVE (says|on|off)"), "DL13 SHIFT + SLIP LOOP with the hands on deck 3 is deck 3's: nothing for deck 1, nothing for the Groovebox");
    dl_fader(.6f); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(3000000); MCHECK(!dq_threads(&n) && dl_has(DL_FADER) == 1 && dq_tap(DL_CUE, 1, 0) == 2, "DL14 Deck 3 off with the hands on it: deck 1 as it was, CUE 1 is the player's"); m = dq.master; usleep(1000000); MCHECK(dq.master == m, "DL14 and the master is decks 1 and 2 bit for bit"); dq_tap(DL_CUE, 1, 0); dl_fader(.5f); usleep(900000); MCHECK(dl_near(dl_has(DL_FADER), .5f) && !dl_jumps, "DL14 the next touch of FADER 1 has it");
    usleep(7000000); dl_again(DL_ON); dl_fader(0); dl_fader(.7f); f = dl_has(DL_FADER); MCHECK(dl_third() > .3f && dl_near(f, .5f), "DL15 on again, in the mix"); dq_fresh(); DQ_CFG(DL_ON "mods = off\n"); usleep(4000000); MCHECK(DLOG("ALL_MODS OFF") && !dq_threads(&n) && dl_has(DL_FADER) == f, "DL15 all mods off: deck 3 is gone, deck 1 as it was"); dl_fader(.8f); usleep(900000); MCHECK(dl_near(dl_has(DL_FADER), .8f) && !dl_jumps, "DL15 and FADER 1 is the player's");
    DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(8000000); dl_again("deckc_left = 500\ndeckc_fader = left\ndeckc = mix\n"); dl_fader(.6f); MCHECK(dl_has(DL_FADER) == .6f, "DL16 Volume of 3/4 on LEFT: FADER 1 stays deck 1's"); dl_move(DL_MID, .7f, .3f); MCHECK(dl_has(DL_MID) == .5f, "DL16 its MID 1 goes with the hands");
    /* MIC KNOBS: two knobs of its own, and the left side stays whole for deck 1 */
    DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(8000000); dl_fader(1); dl_again(DL_KNOBS); ((int (*)(void *, uint32_t))(uintptr_t)W32(MIC_SLOT_ENABLE))(0, 0); usleep(200000);          /* the MIC switch on OFF: only then the knobs are a deck's */
    MCHECK(DLOG("DECKC on: .*on MIC EQ HI"), "DL20 MIC KNOBS: its volume is MIC EQ HI");
    MCHECK(dl_third() < .01f, "DL20 the knob stands in the middle, as it is found: silent"); dl_mic(MIC_SLOT_EQHI, .8f); MCHECK(dl_third() < .01f, "DL20 turned up from there: still silent, it was not all the way left yet"); dl_fader(.6f); MCHECK(dl_has(DL_FADER) == .6f && dl_third() < .01f, "DL20 FADER 1 with the hands on deck 3: deck 1's, and only that");
    dl_mic(MIC_SLOT_EQHI, 0); dl_mic(MIC_SLOT_EQHI, 1); f = dl_third(); MCHECK(f > .3f && dl_has(DL_FADER) == .6f && !dl_jumps, "DL21 all the way left, then up: the room hears it, deck 1 as it was"); if (f <= .3f || dl_jumps) { printf("    the room has %.3f of it, FADER 1 %.3f, %d jumps\n", (double)f, (double)dl_has(DL_FADER), (int)dl_jumps); fflush(stdout); DQ_SHOW(); } dl_mic(MIC_SLOT_EQHI, .5f); MCHECK(dl_third() < f * .9f, "DL21 half: quieter"); dl_mic(MIC_SLOT_EQHI, 0); MCHECK(dl_third() < .01f, "DL22 all the way left: silent at once");
    DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(8000000); dl_groove();
    snprintf(p, sizeof p, "DL17 all the time: no jump for deck 1 (%d), its channel never had another sound (%u, %d), nothing crashed", dl_jumps, dq.left, dq.step); MCHECK(!dl_jumps && !dq.left && !dq.step && !DLOG("CRASH|SIGSEGV"), p);
    DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(3000000);
}
