/* harness_deckpads.c -- ExtendRR tests: deck 3's pads, loops and jumps with the real engine (mode deckc_pads): real keys go in, what
 * comes out of the headphones is held against deck 1's beats and bars, and the player's round of lights is asked.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
/* hot cues A, on the first beat of a bar, and C, 12 bars later, behind the song's beats */
static void dp_cues(void)
{
    uint8_t a[8192]; FILE *f = fopen(DQ_ANLZ, "rb"); size_t l = fread(a, 1, sizeof a - 200, f); fclose(f);
    uint8_t *t = a + l; memset(t, 0, 116); memcpy(t, "PCO2", 4); BEW(t + 4, 20); BEW(t + 8, 116); BEW(t + 12, 1); t[17] = 2;
    for (int i = 0; i < 2; i++) {
        uint8_t *e = t + 20 + 48 * i; uint32_t ms = (uint32_t)((i ? 64 : 16) * 60000.0 / DQ_BPM + 0.5) + 200;
        memcpy(e, "PCP2", 4); BEW(e + 4, 16); BEW(e + 8, 48); BEW(e + 12, i ? 3 : 1); e[16] = 1; BEW(e + 20, ms); e[44] = 1; e[45] = i ? 0 : 255; e[46] = i ? 200 : 0; e[47] = 0;
    }
    t = a + l + 116; memset(t, 0, 68); memcpy(t, "PCO2", 4); BEW(t + 4, 20); BEW(t + 8, 68); t[17] = 1;      /* and a memory cue 8 bars after A */
    memcpy(t + 20, "PCP2", 4); BEW(t + 24, 16); BEW(t + 28, 48); t[36] = 1; BEW(t + 40, (uint32_t)(48 * 60000.0 / DQ_BPM + 0.5) + 200); t[64] = 1;
    l += 184; BEW(a + 8, (uint32_t)l); f = fopen(DQ_ANLZ, "wb"); fwrite(a, 1, l, f); fclose(f);
}
static int dp_key(unsigned id) { return dq_tap(id, 1, 0) == 0; }        /* 1 = deck 1 gets nothing of it */
static int dp_on_beats(int ms) { dq_intime(ms, 5000); return dq.clicks > ms * DQ_BPM / 60000 - 4 && dq.late_us <= 5000; }       /* on the beats, wherever in the bar */
static int dp_beside(void) { return dp_on_beats(9000) ? dq_bar : -1; }                /* its bars begin so many beats after deck 1's; -1 = not always the same, or not on the beats */
static int dp_lights(const char *a, const char *b)       /* over a second it is always one of the two, and each at least once */
{
    int n[2] = { 0, 0 }, i; for (i = 0; i < 100; i++) { const char *l = dq_lights(0); if (!strcmp(l, a)) n[0]++; else if (!strcmp(l, b)) n[1]++; else break; usleep(10000); }
    if (i < 100 || !n[0] || !n[1]) printf("    lights: %s\n", dq_lights(0));
    return i == 100 && n[0] && n[1];
}
static void deckc_pads(void)
{
    char was[12]; snprintf(was, sizeof was, "%s", dq_lights(0));
    dp_cues(); ((uint8_t *)cv_stat[0])[48] |= PS_Q_BIT;
    cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; cv_cross(0);          /* its volume here: the crossfader, at its silent end all the time */
    DQ_CFG("deckc_left = 500\ndeckc = mix\n");
    MCHECK(dt_wait("DECKC on: in the headphones, and on the crossfader", 5000), "DP0 deck 3 is on"); usleep(5000000); dq_fresh();
    MCHECK(dq_tap(0x4310, 2, 1) == 0 && dt_wait("DECKC song: [0-9]+ beats, 2 hot cues", 6000), "DP1 a song with its beats and its two hot cues"); usleep(1500000);
    MCHECK(!strcmp(dq_lights(0), "1000 1010") && sc_rgb(17, 1) == 255 && sc_rgb(19, 1) == 0, "DP2 the left pads: HOT CUE, A and C in their colours, deck 1's are gone"); if (strcmp(dq_lights(0), "1000 1010")) printf("    %s, before %s\n", dq_lights(0), was);
    MCHECK(!strcmp(dq_lights(1), "1000 1000"), "DP2 the right pads are deck 2's");
    dp_key(0x4101); MCHECK(dt_wait("DECKC plays from .* on the beat of deck 1", 3000), "DP3 PLAY"); usleep(5000000); int bar = dp_beside(), at, then; MCHECK(bar >= 0, "DP3 it lies on deck 1's beats");
    dq_fresh(); MCHECK(dp_key(0x4113) && dp_key(0x4118) && dt_wait("DECKC loops from [0-9]+ to [0-9]+ ms, 128 of 32 beats", 1000), "DP4 BEAT LOOP and pad 2: it loops 4 beats, deck 1 gets nothing of it");
    MCHECK(dp_lights("0100 1111", "0100 1011"), "DP4 the lights: BEAT LOOP, and that pad flashes"); usleep(2000000);
    MCHECK(dq_intime(17000, 5000) && dq_bar == bar, "DP4 ten times round: on deck 1's beats all the time, and its bar where it was");
    MCHECK(dp_key(0x4323) && dt_wait("ms, 64 of 32 beats", 1000) && dp_key(0x4322) && dt_wait("ms, 128 of 32 beats", 1000), "DP5 CALL < and CALL >: half of it, and all of it again");
    MCHECK(dp_key(0x410f) && dt_wait("DECKC loop left", 1500), "DP6 RELOOP/EXIT: out of it"); usleep(3000000);
    at = dp_beside(); MCHECK(at == bar || at == (bar + 2) % 4, "DP6 the song goes on, on the beats: its bar where it was, or half a bar beside it, as often as the 2 beats went round");
    MCHECK(dp_key(0x4114) && dp_key(0x411a) && !usleep(2000000) && (then = dp_beside()) == (at + 2) % 4, "DP7 BEAT JUMP and pad 4: two beats on, on the beats, the bar is another one");
    MCHECK(dp_key(0x4119) && !usleep(2000000) && dp_beside() == at, "DP7 pad 3: two beats back, as before");
    dq_fresh(); MCHECK(dp_key(0x4112) && dp_key(0x4117) && dt_wait("DECKC pads: [0-9]+ 0, answer 0", 500) && !usleep(3000000) && dp_on_beats(7000), "DP8 HOT CUE and pad A while it plays: with QUANTIZE it lands on a beat");
    MCHECK(dp_key(0x4102), "DP9 CUE"); usleep(600000); dq_count(); usleep(1500000); MCHECK(!dq.clicks, "DP9 it stands");
    dq_fresh(); MCHECK(dp_key(0x4119) && dt_wait("DECKC plays from 27[0-9]+ ms, on the beat of deck 1", 3000), "DP10 it stands, pad C: it starts from that hot cue, on the beat of deck 1"); usleep(4000000); MCHECK(dq_intime(9000, 5000), "DP10 and lies on its beats");
    /* a cue of the DJ's own */
    MCHECK(dp_key(0x4118) && dt_wait("DECKC pads: hot cue B set at", 1500), "DP15 pad B, an empty one: it is set");
    mk_key(0x4103, 1, 0, 0); MCHECK(dp_key(0x4118) && dt_wait("DECKC pads: hot cue B deleted", 1500), "DP15 SHIFT + pad B: deleted"); mk_key(0x4103, 1, 2, 0);
    /* CUE, TRACK SEARCH and the memory cues as on decks 1 and 2 */
    MCHECK(dp_key(0x4102), "DP17 CUE while it plays"); usleep(600000); mk_key(0x4102, 1, 0, 0); usleep(400000); dq_count(); usleep(2000000); { int n = dq.clicks; mk_key(0x4102, 1, 2, 0); usleep(400000); dq_count(); usleep(1500000); if (n < 3 || dq.clicks) printf("    %d while held, %d after\n", n, dq.clicks); MCHECK(n >= 3 && !dq.clicks, "DP17 CUE held on the cue point: it plays; let go: it stands"); }
    dq_fresh(); mk_key(0x4102, 1, 0, 0); usleep(700000); MCHECK(dp_key(0x4101) && dt_wait("DECKC plays on from a held CUE", 1000), "DP18 PLAY while CUE is held"); mk_key(0x4102, 1, 2, 0); usleep(4000000); MCHECK(dp_on_beats(9000), "DP18 it plays on, on the beats");
    at = dp_beside(); dq_fresh(); MCHECK(dp_key(0x4212) && dt_wait("DECKC pads: [0-9]+ -[0-9]+, answer 0", 1500) && !usleep(3000000) && dp_beside() == at, "DP19 TRACK SEARCH back while it plays: whole bars back, it stays in time");
    MCHECK(dp_key(0x4102) && !usleep(600000) && dp_key(0x4212) && !usleep(300000) && dp_key(0x4322) && dt_wait("DECKC memory cue 1, at [0-9]+ ms", 1500), "DP20 it stands: TRACK SEARCH back, CALL >: its memory cue"); dq_fresh(); MCHECK(dp_key(0x4101) && dt_wait("DECKC plays from 2[0-9]+ ms, on the beat of deck 1", 3000) && !usleep(5000000) && dq_intime(9000, 5000), "DP20 PLAY: from there, on deck 1's beats"); bar = dq_bar;
    /* SLIP LOOP: a pad held for five and a bit rounds, and it lies on deck 1's beats and bars as if nothing had been */
    dq_fresh(); mk_key(0x4115, 1, 0, 0); mk_key(0x4115, 1, 2, 0); mk_key(0x4119, 1, 0, 0); MCHECK(dt_wait("ms, 8 of 32 beats", 1000) && dp_lights("0010 1111", "0010 1101"), "DP21 SLIP LOOP, pad 3 held: a loop of a quarter beat, its light flashes"); usleep(700000);
    mk_key(0x4119, 1, 2, 0); MCHECK(dt_wait("DECKC loop left", 1500), "DP21 let go: out of it"); usleep(3000000); MCHECK(dq_intime(9000, 5000) && dq_bar == bar, "DP21 the song goes on where it would be without the loop: on deck 1's beats, its bar where it was"); dp_key(0x4112);
    MCHECK(dq_tap(0x4113, 2, 0) == 2 && dq_tap(0x4117, 2, 0) == 2, "DP11 the right side's pads are deck 2's");
    MCHECK(dq_tap(0x420e, 0, 0) == 0 && !usleep(400000) && !strcmp(dq_lights(0), was) && dq_tap(0x4117, 1, 0) == 2, "DP12 DECK 1/2: the left pads and their lights are deck 1's again");
    /* and the song taken off, whosever the hands are */
    mk_key(0x4103, 1, 0, 0); mk_key(0x4310, 1, 0, 0); usleep(1000000); mk_key(0x4310, 1, 2, 0); mk_key(0x4103, 1, 2, 0);
    MCHECK(dt_wait("DECKC the song is taken off", 1500) && !usleep(300000) && !strcmp(dq_lights(0), was) && dq_tap(0x4117, 1, 0) == 2, "DP16 HOLD SHIFT + LOAD: the song is off, the left side and its lights are deck 1's");
    MCHECK(dt_wait("XD deck 3: [0-9.]+ MB given back", 3000), "DP16 and its memory is given back at once");
    MCHECK(dq.master == 0 && dq.left == 0 && !DLOG("DECKC STOPPED"), "DP13 its volume was closed: the master is deck 1 and nothing else, bit for bit, and no fault"); DQ_CFG("deckc_left = 500\ndeckc = off\n"); MCHECK(dq_gone(6000), "DP14 off: nothing left");
}
