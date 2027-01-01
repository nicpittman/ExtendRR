/* host_dcrun_cue.h -- ExtendRR: CUE, AUTO CUE, TRACK SEARCH, the memory cues and QUANTIZE on deck 3 (dc_cue.c), for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The song's file has memory cues at 20 s and at 5 s, in this order. Its first sound is where t_sound says.
 */
#define dk_watch(t) (!strcmp(word(), t))
static int hold(unsigned id, int down) { uint8_t b[32] = { 0 }; return t_key(id, 1, down ? RRP_OP_DOWN : RRP_OP_UP, b); }
static int32_t pos3(void) { struct xd_info i; xd_get(0, &i); return i.pos; }
static void anew(int autocue, int32_t sound)    /* song 11 anew; the list's cursor may stand on another one */
{
    struct xd_info i = { 0 }; int l = loads();
    t_autocue = autocue; t_sound = sound;
    for (int n = 0; n < 40 && (loads() == l || i.id != 11 || i.state != XD_READY); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }
    polls(600);
}
/* The same song once more, while the engine takes its time: 1 = it says XD_EMPTY for a moment, 2 = PLACE and MIXER arrive */
static void slow_again(int autocue, int32_t sound, int how)
{
    struct xd_info i = { 0 }; int l = loads();
    t_autocue = autocue; t_sound = sound;
    dc_lock(0); D3.pick = D3.song; dc_order(&D3.h, DC_C_LOAD, 0); dc_unlock();
    for (int n = 0; n < 200 && loads() == l; n++) polls(10);
    E_IN; X.ready = xd_clock() + 10000000; if (how == 1) X.i.state = XD_EMPTY; E_OUT;
    polls(150);
    if (how == 2) {
        dc_lock(0);
        dc_order(&D3.h, DC_C_PLACE, 0); dc_order(&D3.h, DC_C_MIXER, 0); dc_order(&D3.h, DC_C_MIXER, 0);
        dc_unlock();
        polls(150);
    }
    E_IN; X.i.state = XD_LOADING; X.ready = xd_clock() - 1; E_OUT;
    for (int n = 0; n < 200; n++) { xd_get(0, &i); if (i.state == XD_READY && i.id == 11) break; polls(20); }
    polls(600);
}
static void mem_file(void)                       /* dc_mem.c by itself: damaged files */
{
    uint8_t f[400] = { 0 }; int32_t at[4]; uint32_t n = 28;
    memcpy(f, "PMAI", 4); be4(f + 4, 28); memcpy(f + n, "PCOB", 4); be4(f + n + 4, 24); uint32_t t = n; n += 24;
    static const uint32_t MS[] = { 3000, 1000, 3000, 2000, 9000, 8000 };
    for (int k = 0; k < 6; k++, n += 56) { memcpy(f + n, "PCPT", 4); be4(f + n + 4, 28); be4(f + n + 8, 56); be4(f + n + 12, k == 3); be4(f + n + 32, MS[k]); }
    be4(f + t + 8, n - t);
    int have = dc_mem_read(f, n, at, 4); CHECK(have == 4 && at[0] == 44100 && at[1] == 132300 && at[2] == 352800 && at[3] == 396900, "G30 the older tags: memory cues in the order of the song, each once, no hot cue");
    CHECK(dc_mem_read(f, n, at, 2) == 2, "G30 no more than there is room for");
    unsigned r = 5; int ok = 1; for (int k = 0; k < 20000; k++) { uint8_t g[400]; memcpy(g, f, n); for (int j = 0; j < 4; j++) { r = r * 1103515245u + 12345u; g[r / 65536 % n] = (uint8_t)(r >> 8); } uint8_t *e = malloc(n - (unsigned)k % 40); memcpy(e, g, n - (unsigned)k % 40); have = dc_mem_read(e, n - (unsigned)k % 40, at, 4); ok &= have >= 0 && have <= 4; free(e); }
    CHECK(ok, "G30 damaged files: nothing outside of them is read");
}
static void cues(void)
{
    struct xd_info i; int k;
    mem_file();
    set("off"); is_down(4000); set("mix"); polls(900); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); t_master = 0; t_snap = 8;
    anew(DC_ACUE_OFF, 70000); CHECK(pos3() == 0 && LK(D3.cue) == 0, "G31 AUTO CUE off: a new song stands at 0:00");
    anew(-60, 70000); CHECK(pos3() == 70000 - 64 && LK(D3.cue) == 70000 - 64, "G31 AUTO CUE at a level: just before the first sound, and the cue point is there");
    anew(-60, -1); CHECK(pos3() == 0, "G31 nothing but silence in the part that is decoded: 0:00");
    anew(DC_ACUE_MEMORY, 70000); CHECK(pos3() == 220500 && LK(D3.cue) == 220500, "G31 AUTO CUE at MEMORY: the first memory cue of the song, 5 s");
    static struct dc_seen e; dc_seen_get(&e); pthread_mutex_lock(&dc_about_m); dc_waveform(0, &e.k, dc_about[0].gen); k = e.k.ncues == 6 && e.k.cues[3].kind == CDJV_CUE_MEMORY && e.k.cues[3].smp == 220500 && e.k.cues[4].smp == 882000 && e.k.cues[5].kind == CDJV_CUE_POINT && e.k.cues[5].smp == 220500 && e.k.have & CDJV_MEM && e.k.have & CDJV_CUE; pthread_mutex_unlock(&dc_about_m); CHECK(k, "G31 the painter gets the hot cues, both memory cues and the cue point");
    /* CALL while it stands */
    key(RRP_KEY_CALLNEXT, 0); WANT(dk_watch("MEMORY CUE 2") && pos3() == 882000 && LK(D3.cue) == 882000, "G32 CALL >: memory cue 2, and that is the cue point"); key(RRP_KEY_CALLNEXT, 0); WANT(dk_watch("NO MEMORY CUE AFTER HERE"), "G32 the last one");
    key(RRP_KEY_CALLPREV, 0); WANT(dk_watch("MEMORY CUE 1") && pos3() == 220500, "G32 CALL <: memory cue 1"); key(RRP_KEY_CALLPREV, 0); WANT(dk_watch("NO MEMORY CUE BEFORE HERE"), "G32 none before it");
    /* CUE */
    t_snap = 0; E_IN; X.i.pos = 500000; E_OUT; polls(60); key(RRP_KEY_CUE, 0); WANT(dk_watch("CUE SET HERE") && LK(D3.cue) == 500000, "G33 it stands beside its cue point, CUE: the cue point is here now"); CHECK(pos3() == 500000 && state3() == XD_READY, "G33 and it stands"); t_snap = 8;
    hold(RRP_KEY_CUE, 1); polls(400); xd_get(0, &i); CHECK(i.state == XD_PLAYING && i.pos > 505000 && LK(D3.held), "G33 held on the cue point: it plays"); hold(RRP_KEY_CUE, 0); polls(80); CHECK(state3() == XD_READY && pos3() == 500000, "G33 let go: back on it");
    hold(RRP_KEY_CUE, 1); polls(300); key(RRP_KEY_PLAY, 0); polls(60); hold(RRP_KEY_CUE, 0); polls(300); xd_get(0, &i); CHECK(i.state == XD_PLAYING && i.pos > 515000 && LK(D3.s.st) == DC_S_LOCKED, "G33 PLAY while it is held: it plays on, in time with the MASTER");
    key(RRP_KEY_CUE, 0); polls(80); CHECK(state3() == XD_READY && pos3() == 500000, "G33 CUE while it plays: back to the cue point, and it stands");
    key(RRP_KEY_PLAY, 0); comes_in(); polls(600); key(RRP_KEY_PLAY, 0); polls(80); int32_t at = pos3(); CHECK(state3() == XD_READY && at > 505000 && LK(D3.cue) == 500000, "G33 PLAY and PLAY: it stands where it was stopped, the cue point stays");
    hold(RRP_KEY_CUE, 1); polls(60); hold(RRP_KEY_CUE, 0); polls(60); hold(RRP_KEY_CUE, 1); polls(200); keep(RRP_KEY_VINYL, 1); polls(60); hold(RRP_KEY_CUE, 0); polls(80); CHECK(state3() == XD_READY && LK(D3.side) < 0, "G33 the hands leave deck 3 while CUE is held: let go, and it stands"); keep(RRP_KEY_VINYL, 1); polls(60);
    /* TRACK SEARCH */
    key(RRP_KEY_TRACKFWD, 0); WANT(dk_watch("NEXT SONG: CHOOSE IT, SHIFT + LOAD"), "G34 TRACK SEARCH on: it says how the next song comes"); key(RRP_KEY_TRACKREV, 0); WANT(pos3() == 220500 && LK(D3.cue) == 220500, "G34 back: to the start, which is where AUTO CUE put it"); key(RRP_KEY_TRACKREV, 0); WANT(dk_watch("THIS IS THE START. NEXT SONG: SHIFT + LOAD"), "G34 and once more: it says so");
    key(RRP_KEY_PLAY, 0); comes_in(); E_IN; X.i.pos += 21000 * 21; E_OUT; polls(400); int by = N.by; key(RRP_KEY_TRACKREV, 0); polls(60); CHECK(N.by - by <= -20 && (N.by - by) % 4 == 0 && pos3() < 220500 + 6 * 21000 && state3() == XD_PLAYING, "G34 while it plays: whole bars back, it plays on in time"); key(RRP_KEY_CALLNEXT, 0); WANT(dk_watch("FOR MEMORY CUES FIRST STOP DECK 3"), "G34 CALL while it plays says why not");
    key(RRP_KEY_CUE, 0); polls(80);
    /* SEARCH */
    at = pos3(); { int32_t c = LK(D3.cue); hold(RRP_KEY_SEARCHFWD, 1); polls(600); hold(RRP_KEY_SEARCHFWD, 0); polls(60); int32_t to = pos3(); polls(300); CHECK(to > at + 2 * XD_RATE && pos3() == to && state3() == XD_READY && LK(D3.cue) == c, "G37 SEARCH held while it stands: through the song, let go: it stays there, the cue point where it was"); }
    hold(RRP_KEY_SEARCHREV, 1); polls(2500); hold(RRP_KEY_SEARCHREV, 0); polls(60); CHECK(pos3() == 0, "G37 back, as far as the beginning");
    key(RRP_KEY_PLAY, 0); comes_in(); polls(400); by = N.by; hold(RRP_KEY_SEARCHFWD, 1); polls(900); hold(RRP_KEY_SEARCHFWD, 0); polls(60); k = N.by - by; polls(600); CHECK(k >= 8 && k % 4 == 0 && N.by - by == k && state3() == XD_PLAYING, "G37 while it plays: a bar on, again and again until it is let go, in time");
    hold(RRP_KEY_SEARCHFWD, 1); polls(100); keep(RRP_KEY_VINYL, 1); polls(100); by = N.by; polls(700); CHECK(N.by == by, "G37 the hands leave deck 3 meanwhile: it ends"); hold(RRP_KEY_SEARCHFWD, 0); keep(RRP_KEY_VINYL, 1); polls(60); key(RRP_KEY_CUE, 0); polls(80);
    /* QUANTIZE off */
    t_snap = 0; key(RRP_KEY_PLAY, 0); polls(40); CHECK(LK(D3.s.st) == DC_S_FREE && state3() == XD_PLAYING, "G35 QUANTIZE off: PLAY starts it at once"); WANT(dk_watch("QUANTIZE IS OFF. TAP SYNC: IN TIME"), "G35 and it says so"); xd_get(0, &i); CHECK(i.tempo != 0, "G35 in the MASTER's tempo all the same");
    key(RRP_KEY_SYNC, 0); polls(100); CHECK(LK(D3.s.st) == DC_S_LOCKED, "G35 SYNC tapped: on the beat"); t_snap = 8; k = t_awake; CHECK(k > 0, "G36 while it plays the player hears that somebody is there: no power off"); key(RRP_KEY_CUE, 0); polls(80);
    /* 25 December: a load that says XD_EMPTY for a moment, and commands that are not about the song, keep AUTO CUE */
    anew(DC_ACUE_OFF, 70000);
    slow_again(-60, 70000, 1); CHECK(pos3() == 70000 - 64 && LK(D3.cue) == 70000 - 64, "G31b it says XD_EMPTY for a moment while it loads: AUTO CUE still finds the first sound");
    slow_again(-60, 70000, 2); CHECK(pos3() == 70000 - 64 && LK(D3.cue) == 70000 - 64, "G31c PLACE and MIXER during the load: they do not take AUTO CUE away");
    /* 25 December: a hot cue after the last frame starts from its own place, not from TRACK SEARCH's beginning */
    anew(DC_ACUE_OFF, 70000);
    E_IN; X.i.state = XD_ENDED; X.i.pos = X.i.len; E_OUT; polls(60);
    { int kind = -1; uint32_t id = 0; xd_get(0, &i); CHECK(xrr_deckc_hands_song(&kind, &id) == 1 && i.id && kind == i.kind && id == i.id, "G31e the song has ended: TAG TRACK still knows which one it was"); }
    key(RRP_KEY_PAD1, 0); polls(100);
    CHECK(LK(D3.from) == 441000 && state3() == XD_PLAYING, "G31d the song has ended, hot cue A: it starts from there, not from 0:00");
    t_autocue = 0;
}
/* song_start = beat | bar (../songstart). The song's beats lie at 50 + 476 * i ms, beat 1 of a bar every fourth */
static int32_t at_beat(int i) { return (50 + 476 * i) * 441 / 10; }
static void song_start(void)
{
    t_how = SS_BEAT;
    anew(-60, 70000); CHECK(pos3() == at_beat(4) && LK(D3.cue) == at_beat(4), "G40 FIRST BEAT, the first sound at 1.587 s: the next beat, and the cue point is there");
    key(RRP_KEY_PLAY, 0); comes_in(); polls(600); key(RRP_KEY_CUE, 0); polls(80); CHECK(state3() == XD_READY && pos3() == at_beat(4), "G40 PLAY, CUE: back on that beat");
    E_IN; X.i.pos = 500000; E_OUT; polls(60); key(RRP_KEY_TRACKREV, 0); polls(80); CHECK(pos3() == at_beat(4), "G40 TRACK SEARCH back: on that beat");
    anew(-60, at_beat(3) + 1000); CHECK(pos3() == at_beat(3), "G40 the sound begins 23 ms behind its beat: that beat, not one later");
    anew(-60, 0); CHECK(pos3() == at_beat(0), "G40 sound from 0:00 on: the first beat of the grid");
    anew(-60, -1); CHECK(pos3() == 0, "G40 nothing but silence: 0:00, as before");
    anew(DC_ACUE_MEMORY, 70000); CHECK(pos3() == 220500, "G40 AUTO CUE at MEMORY: a memory cue wins");
    anew(DC_ACUE_OFF, 70000); CHECK(pos3() == 220500, "G40 AUTO CUE off, level MEMORY: a memory cue wins");
    t_cuelevel = -60; anew(DC_ACUE_OFF, 70000); CHECK(pos3() == at_beat(4) && LK(D3.cue) == at_beat(4), "G40 AUTO CUE off, a level in dB: the first beat");
    t_how = SS_BAR; anew(DC_ACUE_OFF, 70000 + 2205); CHECK(pos3() == at_beat(4), "G40 FIRST BAR: beat 1 of the next bar"); anew(-60, at_beat(4) + 3000); CHECK(pos3() == at_beat(8), "G40 the bar has begun already: the next one");
    slow_again(DC_ACUE_OFF, 70000, 2); CHECK(pos3() == at_beat(4), "G40 PLACE and MIXER while it loads change nothing");
    t_how = SS_STOCK; anew(DC_ACUE_OFF, 70000); CHECK(pos3() == 0 && !LK(D3.cue), "G40 STOCK, AUTO CUE off: 0:00"); anew(-60, 70000); CHECK(pos3() == 70000 - 64, "G40 STOCK, AUTO CUE on: just before the first sound");
    t_cuelevel = DC_ACUE_MEMORY; t_autocue = 0;
}
/* PLAY as on decks 1 and 2: it runs and is heard at once, never first at the next bar (the playtest of 25 December) */
static int runs_at_once(int32_t from, int quantize)          /* -> 1 = yes. A key was pressed a moment ago */
{
    struct xd_info i; polls(30); xd_get(0, &i); E_IN; float vol = X.vol; E_OUT; int st = LK(D3.s.st), half = (int)(30.0 / 126 * XD_RATE);          /* half a beat of the song */
    int32_t off = i.pos - from, room = quantize ? half + XD_RATE / 10 : 0; int ok = i.state == XD_PLAYING && vol == 1 && st == (quantize ? DC_S_LOCKED : DC_S_FREE) && off > -room && off < room + XD_RATE / 5;
    if (!ok) printf("    state %d, volume %.0f, timing %d, %d frames from there\n", i.state, vol, st, (int)off);
    return ok;
}
static void at_once(void)
{
    int ok = 1; int32_t at; struct xd_info i;
    set("off"); is_down(4000); set("mix"); polls(900); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); t_master = 0; t_snap = 8; anew(DC_ACUE_MEMORY, 0);
    at = pos3(); for (int n = 0; n < 7; n++) { polls(n * 37 % 90); key(RRP_KEY_PLAY, 0); ok &= runs_at_once(at, 1); polls(200); key(RRP_KEY_CUE, 0); polls(300); } CHECK(ok, "G38 PLAY at any moment, and after CUE: it is heard at once, within half a beat of where it stood");
    key(RRP_KEY_PLAY, 0); CHECK(in_time(3000), "G38 and it lies on the MASTER's beat"); polls(700); key(RRP_KEY_PLAY, 0); polls(80); at = pos3(); polls(300); key(RRP_KEY_PLAY, 0); CHECK(runs_at_once(at, 1), "G38 PLAY, PLAY, PLAY: on from where it was stopped, at once");
    key(RRP_KEY_CUE, 0); polls(100); key(RRP_KEY_PAD1, 0); CHECK(runs_at_once(441000, 1), "G38 it stands, hot cue A: at once from there"); key(RRP_KEY_CUE, 0); polls(300);
    t_snap = 0; ok = 1; at = pos3(); for (int n = 0; n < 4; n++) { polls(n * 53 % 90); key(RRP_KEY_PLAY, 0); ok &= runs_at_once(at, 0); key(RRP_KEY_CUE, 0); polls(300); } CHECK(ok, "G38 QUANTIZE off: exactly from where it stands"); xd_get(0, &i); t_snap = 8;
}
/* "Quantise doesnt work on deck 3/4. cues go wherever". A cue that is set while the deck is paused lies on the beat, as on
 * decks 1 and 2; with QUANTIZE off, exactly where it stands */
static double off_beat(int32_t smp)              /* ms to the nearest beat */
{
    double best = 1e9; pthread_mutex_lock(&dc_about_m);
    for (uint32_t i = 0; i < dc_about[0].nbeats; i++) { const double d = fabs(dc_about[0].beats[i].ms - smp / 44.1); if (d < best) best = d; }
    pthread_mutex_unlock(&dc_about_m); return best;
}
static void stand_at(int32_t at) { dc_lock(0); dc_stand(at, 1); dc_unlock(); polls(60); }
static void cues_snap(void)
{
    set("off"); is_down(4000); set("mix"); polls(900); __atomic_store_n(&t_plays[0], 0, __ATOMIC_SEQ_CST); t_snap = 8; anew(DC_ACUE_OFF, 0);
    int ok = 1; double far = 0;
    for (int n = 0; n < 9; n++) {
        const int32_t at = 700000 + n * 4211; stand_at(at); far = fmax(far, off_beat(at)); key(RRP_KEY_CUE, 0); polls(60);
        ok &= off_beat(LK(D3.cue)) < 1. && abs(pos3() - LK(D3.cue)) < 50 && abs(LK(D3.cue) - at) < 12000 && state3() == XD_READY;
    }
    CHECK(ok && far > 50, "G41 QUANTIZE on, the deck is paused beside the beat: CUE sets the cue point on the nearest beat, and it stands there");
    int32_t hot = 0; stand_at(761234); key(RRP_KEY_HOTCUE, 0); key(RRP_KEY_PAD1 + 1, 0); polls(80); { struct xd_hop_info h; xd_hop_get(0, &h); for (int i = 0; i < 8; i++) if (h.c[i].set && abs(h.c[i].at - 761234) < 12000) hot = h.c[i].at; }
    CHECK(hot && off_beat(hot) < 1., "G41 and a hot cue lies there too");
    t_snap = 0; stand_at(745678); key(RRP_KEY_CUE, 0); polls(60); CHECK(LK(D3.cue) == 745678, "G41 QUANTIZE off: exactly where it stands"); t_snap = 8;
    /* the box after PUSH on a song */
    CHECK(xrr_deckc_offers() == 3, "G42 3 decks: a song in the list can go to Deck 3"); set("off"); is_down(4000);
    CHECK(xrr_deckc_shows() == 2 && xrr_deckc_offers() == 3, "G42 also while no extra deck runs, with two decks on the screens");
    set_decks(2); CHECK(xrr_deckc_offers() == 2, "G42 2 decks: only the player's own"); set_decks(4); CHECK(xrr_deckc_offers() == 4 && !xrr_deckc_four_why(), "G42 4 decks: both extra decks"); set_decks(3); CHECK(xrr_deckc_four_why() && strstr(xrr_deckc_four_why(), "DECK 4 IS OFF"), "G42 3 decks: it says that Deck 4 is off"); set_decks(4);
    set_decks(3); t_auto[0] = 1; CHECK(xrr_deckc_offers() == 3, "G42 also while Automix is on: it has decks 1 and 2"); t_auto[0] = 0; set("mix"); polls(900);
}
/* Its headphones CUE: SHIFT + MASTER TEMPO or SHIFT + TEMPO RANGE while the hands are on it, and nothing else */
static int out_now(void) { polls(60); E_IN; int w = X.want; E_OUT; return w; }
static int over_all(int want) { int ok = 1; for (int c = 0; c <= 1000; c += 50) { cross(c); ok &= out_now() == want; } for (int c = 1000; c >= 0; c -= 50) { cross(c); ok &= out_now() == want; } return ok; }
static void own_cue(void)
{
    struct xd_info i; int mt, bad = X.bad; char v[16];
    set("off"); is_down(4000); set("mix"); set_fader("left"); polls(900); anew(DC_ACUE_OFF, 0); key(RRP_KEY_PLAY, 0); polls(200); cross(500); polls(60);
    CHECK(over_all(XD_MIX | XD_PHONES), "G39 the crossfader from one end to the other and back: the headphones have it all the way, at 99 % and at 100 %");
    xd_get(0, &i); mt = i.master_tempo; cross(1000); polls(100); CHECK(shifted(RRP_KEY_MASTERTEMPO, 1) && out_now() == XD_MIX && dk_watch("DECK 3 IS OUT OF THE HEADPHONES"), "G39 SHIFT + MASTER TEMPO 1: out of the headphones, and it says so"); xd_get(0, &i); CHECK(i.master_tempo == mt && i.state == XD_PLAYING, "G39 its Master Tempo stays as it was, and it plays on");
    CHECK(over_all(XD_MIX), "G39 off is off, also with the crossfader closed"); shifted(RRP_KEY_MASTERTEMPO, 1); CHECK(shifted(RRP_KEY_MASTERTEMPO, 1) && out_now() == XD_MIX, "G39 on and off again"); later(3500); polls(400); CHECK(desk_says("Nobody hears it. Press CUE 1 for headphones") && UNTIL(t_desk.d[2].state == DS_SILENT && !t_desk.d[2].cue), "G39 and then the screen says that nobody hears it");
    CHECK(shifted(RRP_KEY_TEMPORANGE, 1) && out_now() == (XD_MIX | XD_PHONES) && dk_watch("DECK 3 IS IN THE HEADPHONES"), "G39 SHIFT + TEMPO RANGE 1 is the same key: on again"); WANT(t_desk.d[2].cue == 1 && t_desk.d[2].state == DS_PHONES, "G39 and the screen shows it");
    key(RRP_KEY_MASTERTEMPO, 0); polls(80); xd_get(0, &i); CHECK(i.master_tempo == !mt && out_now() == (XD_MIX | XD_PHONES), "G39 MASTER TEMPO alone is Master Tempo"); key(RRP_KEY_MASTERTEMPO, 0); polls(60);
    CHECK(!shifted(RRP_KEY_MASTERTEMPO, 2) && !shifted(RRP_KEY_TEMPORANGE, 2), "G39 the right side's go to the player"); keep(RRP_KEY_VINYL, 1); polls(60); CHECK(!shifted(RRP_KEY_MASTERTEMPO, 1) && !shifted(RRP_KEY_TEMPORANGE, 1) && out_now() == (XD_MIX | XD_PHONES), "G39 the hands are on deck 1: so do the left side's"); keep(RRP_KEY_VINYL, 1); polls(60);
    shifted(RRP_KEY_MASTERTEMPO, 1); cross(0); polls(900); CHECK(out_now() == XD_MIX, "G39 still off");
    __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(900); __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(500); CHECK(!(out_now() & XD_PHONES) && LK(D3.halted_at), "G39 the guard pauses the song, after the loop: its CUE stays off"); key(RRP_KEY_CUE, 0); polls(60);
    anew(DC_ACUE_OFF, 0); CHECK(out_now() == (XD_MIX | XD_PHONES) && LK(D3.in.cue), "G39 the next song: on"); shifted(RRP_KEY_MASTERTEMPO, 1); slow_again(-60, 70000, 0); CHECK(pos3() == 70000 - 64 && LK(D3.in.cue), "G39 the same with a song that takes its time, and AUTO CUE");
    { struct xd_info j; dc_lock(0); D3.pick = D3.song; dc_order(&D3.h, DC_C_LOAD, 0); dc_order(&D3.h, DC_C_PHONES, 0); dc_unlock(); for (int n = 0; n < 200; n++) { polls(20); xd_get(0, &j); if (n > 5 && j.state == XD_READY) break; } polls(600); CHECK(!LK(D3.in.cue) && pos3() == 70000 - 64, "G39 switched off while it loads: off, and AUTO CUE does its work all the same"); }
    t_autocue = 0; CHECK(X.bad == bad, "G39 nobody asked for a way that is not there"); set("off"); is_down(4000); set("mix"); polls(900); CHECK(LK(D3.phones), "G39 deck 3 off and on: on");
}
#undef dk_watch
