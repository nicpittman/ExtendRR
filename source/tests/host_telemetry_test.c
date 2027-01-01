/* host_telemetry_test.c -- ExtendRR: the telemetry recorder (src/mods/telemetry) without a player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The recorder's own two files run here as they are; tele_read.c, which asks the player, is played by a small world of
 * two decks and a mixer (w_*). Its clock is ours, so an hour takes a second. The parts at the end run on the real
 * clock with real threads, for the race checker. Files go to tests/telemetry_reader_test.py, which compares them
 * with a list this test writes and damages them in many ways. All names of songs are made up.
 */
#include "../src/mods/telemetry/tele_core.c"           /* before host.h: 4-byte numbers, as on the player */
#include "host.h"

static long w_ms = 5000; static int w_real;            /* our clock, or the real one */
static long w_clock(void) { return __atomic_load_n(&w_real, __ATOMIC_ACQUIRE) ? h_now() : w_ms; }
static int w_on = 1, w_writes, w_fail_at;              /* fail at this write (0 = never) and all after it */
static ssize_t w_write(int fd, const void *p, size_t n)
{
    if (__atomic_add_fetch(&w_writes, 1, __ATOMIC_RELAXED) >= w_fail_at && w_fail_at) { errno = EIO; return -1; }
    return write(fd, p, n > 1000 && w_fail_at ? 1000 : n);                               /* and now and then only a part, as a stick may */
}
static xrr_onkey_watch_fn w_watch;
void xrr_onkey_watch(xrr_onkey_watch_fn fn) { __atomic_store_n(&w_watch, fn, __ATOMIC_RELEASE); }
int xrr_onkey_install(void) { return 0; }
int xrr_cfg_on(const char *k, int d) { (void)k; (void)d; return w_on; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *a) { (void)a; }
void xrr_autosave_halt(void) {}
static unsigned w_polls, w_news; void xrr_autosave_poll(long now, int plays, unsigned act, unsigned news) { (void)now; (void)plays; (void)act; w_polls++; w_news = news; }      /* tests/host_autosave_test.c has the real one */
#define xrr_now_ms() w_clock()
#define write w_write
#include "../src/mods/telemetry/telemetry.c"
#undef write

/* ---- the world ---- */
static struct { int id, play, loop_in, loop_out, state, bpm, rate, phrases_after; double pos; } w_d[2];
static struct tele_mix w_m = { .knob = { { 0, 500, 500, 500, 500, 500 }, { 0, 500, 500, 500, 500, 500 } }, .cross = 500, .curves = 0x2110 };
static unsigned w_fx; static int w_deaf, w_unknown; static long w_at;
int tele_known(void) { return !w_unknown; }
void tele_pos(struct tele_pos *o)
{
    long now = w_clock(), dt = w_at ? now - w_at : 0;
    w_at = now;
    for (int d = 0; d < 2; d++) {
        if (w_d[d].play) w_d[d].pos += (double)dt * (1 + w_d[d].rate / 10000.0);
        if (w_d[d].loop_out) while (w_d[d].pos >= w_d[d].loop_out) w_d[d].pos -= w_d[d].loop_out - w_d[d].loop_in;
        o->ms[d] = (int)w_d[d].pos; o->play[d] = (uint8_t)w_d[d].play;
    }
    o->ok = !w_deaf;
}
int tele_deck(int d, struct tele_deck *o)
{
    memset(o, 0, sizeof *o);
    if (!w_d[d].id) return 0;
    *o = (struct tele_deck){ .there = 1, .kind = 2, .id = (unsigned)w_d[d].id, .file = (unsigned)w_d[d].id * 7, .bpm_x100 = (unsigned)w_d[d].bpm, .rate_x100 = w_d[d].rate,
        .state = (unsigned)w_d[d].state | (w_d[d].loop_out ? TB_LOOP : 0), .loop_in = w_d[d].loop_out ? (unsigned)w_d[d].loop_in : 0xffffffffu, .loop_out = w_d[d].loop_out ? (unsigned)w_d[d].loop_out : 0xffffffffu };
    return 0;
}
int tele_mix(struct tele_mix *o) { *o = w_m; return 0; }
unsigned tele_bfx(void) { return w_fx; }
int tele_ahead(const struct tele_pos *p, int *a) { int b = (p->ms[1] * 2 - p->ms[0] * 2) % 1000; *a = b >= 500 ? b - 1000 : b < -500 ? b + 1000 : b; return 0; }      /* both 120 BPM: 500 ms a beat */
void tele_song(int d, const struct tele_deck *k, struct tc_song *s)
{
    *s = (struct tc_song){ .stick = 1, .id = k->id, .file = k->file, .key = (uint8_t)(1 + k->id % 24), .bpm_x100 = 12000, .len_ms = 300000 };
    snprintf(s->title, sizeof s->title, "S\303\266ng %u", k->id); snprintf(s->artist, sizeof s->artist, "Nobody"); snprintf(s->name, sizeof s->name, "%u.mp3", k->id);
    if (w_d[d].phrases_after && w_clock() < w_d[d].phrases_after) return;
    for (s->phrases = 0; s->phrases < 6; s->phrases++) s->phrase[s->phrases] = s->phrases * 32000 | (s->phrases + 1) << 24;
}

/* ---- keys: what goes in is kept, to be compared ---- */
static struct tc_rec *sent; static unsigned n_sent, cap_sent;
static void send(unsigned id, unsigned ch, unsigned op, int v)
{
    uint8_t b[24] = { 0 }, was[24]; int f = v;
    b[8] = (uint8_t)id; b[9] = (uint8_t)(id >> 8); b[10] = (uint8_t)ch; b[11] = (uint8_t)op;
    memcpy(b + 12, &v, 4); if (id == RRP_KEY_JOG) memcpy(b + 20, &f, 4);
    memcpy(was, b, sizeof b);
    xrr_onkey_watch_fn fn = __atomic_load_n(&w_watch, __ATOMIC_ACQUIRE);
    if (!fn) return;
    if (op < 4 && sent && n_sent < cap_sent) sent[n_sent++] = (struct tc_rec){ (unsigned)(w_clock() - T->t0), TC_V(TK_KEY, ch == 1 || ch == 2 ? ch : 0, id | ch << 20 | op << 16) };
    fn(id, ch, op, b);
    if (memcmp(b, was, sizeof b)) { fails++; printf("FAIL a key was changed on its way\n"); }
}
static void run(long ms) { for (long t = 0; t < ms; t += 50) { w_ms += 50; step(); } }
static void fresh(void)                                /* power on */
{
    if (T) { munmap(T, sizeof *T); T = NULL; }
    memset(w_d, 0, sizeof w_d); w_at = 0; w_deaf = 0; w_fx = 0; w_m.knob[0][0] = w_m.knob[1][0] = 0; w_m.cross = 500;
    g_want = 1; begin(); w_watch = on_key; n_sent = 0;
}
static void load(int d, int id, int play) { w_d[d].id = id; w_d[d].pos = 0; w_d[d].play = play; w_d[d].bpm = 12000; w_d[d].rate = 0; w_d[d].loop_out = 0; }
static int count(unsigned kind, unsigned deck) { int n = 0; for (unsigned i = 0; i < T->st.n; i++) n += tc_kind(T->st.r[i]) == kind && (deck > 2 || tc_deck(T->st.r[i]) == deck); return n; }
static const struct tc_rec *last(unsigned kind, unsigned deck) { for (unsigned i = T->st.n; i--;) if (tc_kind(T->st.r[i]) == kind && tc_deck(T->st.r[i]) == deck) return &T->st.r[i]; return NULL; }
static int in_order(void) { for (unsigned i = 1; i < T->st.n; i++) if (T->st.r[i].ms < T->st.r[i - 1].ms) return 0; return 1; }
static int same_keys(void)                             /* every key that was sent, once, in order, at its millisecond */
{
    unsigned k = 0;
    for (unsigned i = 0; i < T->st.n; i++) if (tc_kind(T->st.r[i]) == TK_KEY) { if (k >= n_sent || memcmp(&T->st.r[i], &sent[k], 8)) return 0; k++; }
    return k == n_sent;
}
static unsigned rnd(void) { static unsigned s = 20261223; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }

/* ---- the parts ---- */
static void parts(void)
{
    struct tc_rec all = { 1, TC_V(TK_RATE, 7, 0xffffff) };
    CHECK(tc_kind(all) == TK_RATE && tc_deck(all) == 7 && tc_val(all) == 0xffffff && TK_RATE < 32, "C0 kind, deck (up to 7) and value do not touch each other");
    static struct tc_ring q; struct tc_rec r[64], k; struct tc_knob kn = { 0 }; char s[8];
    CHECK(tc_crc(0, "123456789", 9) == 0xcbf43926 && tc_crc(tc_crc(0, "1234", 4), "56789", 5) == 0xcbf43926, "C1 the checksum is zlib's, also in two parts");
    for (unsigned i = 0; i < TC_KEYS + 5; i++) tc_key_put(&q, i, i, 1, 0);
    int ok = q.lost == 5;
    for (unsigned i = 0; i < TC_KEYS; i++) ok &= tc_key_get(&q, 10000, &k) && k.ms == i && tc_val(k) == (i | 1u << 20);
    CHECK(ok && !tc_key_get(&q, 10000, &k), "C2 the queue: 512 keys in order, 5 more are counted as lost and nothing is written over");
    tc_key_put(&q, 20, 7, 2, 2);
    CHECK(!tc_key_get(&q, 19, &k) && tc_key_get(&q, 20, &k) && tc_deck(k) == 2 && tc_val(k) == (7 | 0x22 << 16), "C3 a key from later than this round waits for the next");
    int n = tc_knob_feed(&kn, 0, 500);
    for (unsigned t = 50; t < 60000; t += 50) n += tc_knob_feed(&kn, t, 500 + (int)(t / 50 % 4) - 1);
    CHECK(n == 1, "C4 a fader that trembles by 3 in 1000 for a minute: only its start is written");
    for (unsigned t = 60000; t < 62000; t += 20) n += tc_knob_feed(&kn, t, 500 + (int)(t - 60000) / 4);
    for (unsigned t = 62000; t < 63000; t += 20) n += tc_knob_feed(&kn, t, 1000);
    CHECK(n > 14 && n <= 23 && kn.val == 1000, "C5 pushed up in 2 seconds: at most 10 a second, and where it came to rest");
    n = tc_knob_feed(&kn, 70000, 0); n += tc_knob_feed(&kn, 70050, 1000); n += tc_knob_feed(&kn, 70100, 1000);
    CHECK(n == 2 && kn.val == 1000, "C6 a cut down and up in 50 ms: both are written");
    kn.val = kn.last = 994; for (unsigned t = 80000; t < 81000; t += 50) n += tc_knob_feed(&kn, t, 1000);
    CHECK(n == 3 && kn.val == 1000, "C7 the last small bit to the end counts: 0 and 1000 are never missed");
    memcpy(s, "ab\303\266", 5); n = tc_utf8(s) == 4 && !strcmp(s, "ab\303\266"); s[3] = 0; n &= tc_utf8(s) == 2 && !strcmp(s, "ab");
    memcpy(s, "\342\202", 3); CHECK(n && tc_utf8(s) == 0 && !s[0], "C8 a name cut in the middle of a letter loses that letter only");
    struct tc_store st = { .r = r, .cap = 64 };
    tc_put(&st, 100, TK_STATE, 1, 1); tc_put(&st, 200, TK_PLACE, 1, 5); tc_put(&st, 150, TK_KEY, 1, 9);
    CHECK(st.n == 3 && r[1].ms == 150 && r[2].ms == 200, "C9 a key that came in a moment before goes to its place in time");
    st.floor = 3; tc_put(&st, 180, TK_KEY, 1, 10);
    CHECK(r[2].ms == 200 && r[3].ms == 200 && st.n == 4, "C10 but never below what is being saved"); st.floor = 0;
    while (tc_put(&st, 300, TK_STATE, 1, 0)) ;
    CHECK(st.n == 60 && tc_note(&st, 301, TN_FULL, 0) && st.n == 61 && st.refused == 1, "C11 full: the last places are kept for the notes");
}
static void thinning(void)
{
    static struct tc_rec r[4000], before[4000]; struct tc_store st = { .r = r, .cap = 4000 }; unsigned n, k = 0; int pulses = 0, after = 0;
    for (unsigned t = 0; st.n < 3900; t += 100) {
        if (t % 5000 == 0) for (unsigned d = 1; d < 3; d++) tc_put(&st, t, TK_PLACE, d, t);
        if (t % 1000 == 0) tc_put(&st, t, TK_BEAT, 0, 5);
        if (t % 700 == 0) { tc_put(&st, t, TK_TURN, 1, 100); pulses += 100; }
        if (t % 1300 == 0) { tc_put(&st, t, TK_TURN, 1, (unsigned)-30 & 0xffff); pulses -= 30; }
        if (t % 61000 == 60000) { tc_put(&st, t, TK_KEY, 2, 0x4101 | 0x20 << 16); tc_put(&st, t + 60, TK_PLACE, 2, 77777); }
        if (t % 900 == 0) tc_put(&st, t, TK_KNOB, 1, 1 | t % 1000 << 8);
    }
    memcpy(before, r, sizeof r); n = st.n;
    int ok = 1, passes = 0, marks_ = 0, marks2 = 0;
    unsigned at[7] = { n };
    for (unsigned i = 0; i < n; i++) marks_ += tc_val(r[i]) == 77777;
    while (tc_thin(&st, r[st.n - 1].ms)) at[++passes < 7 ? passes : 6] = st.n;
    for (unsigned i = 0; i < n; i++) {                 /* all but places, beats and turns are there, in order */
        unsigned kd = tc_kind(before[i]);
        if (kd == TK_PLACE || kd == TK_BEAT || kd == TK_TURN) continue;
        while (k < st.n && memcmp(&r[k], &before[i], 8)) k++;
        ok &= k < st.n;
    }
    for (unsigned i = 0; i < st.n; i++) { marks2 += tc_val(r[i]) == 77777; if (tc_kind(r[i]) == TK_TURN) after += (short)tc_val(r[i]); ok &= !i || r[i].ms >= r[i - 1].ms; }
    printf("     records after each pass: %u %u %u %u %u %u %u\n", at[0], at[1], at[2], at[3], at[4], at[5], at[6]);
    CHECK(ok && passes == 6 && at[6] < at[3] && at[3] < at[2] && at[2] < at[1] && at[1] < at[0], "H1 six passes: every one makes room, and no key, knob or other record goes or moves");
    CHECK(marks_ > 5 && marks2 == marks_, "H2 a place that belongs to a key press stays");
    CHECK(after == pulses, "H3 the pulses of the jog wheel still add up");
    st.floor = 1; CHECK(!tc_thin(&st, 0), "H4 never while a save reads");
}
static void a_session(void)
{
    fresh();
    CHECK(!count(TK_KNOB, 9) && (step(), count(TK_KNOB, 1) == 6 && count(TK_KNOB, 2) == 6 && count(TK_KNOB, 0) == 1) && count(TK_CURVES, 0) == 1, "S1 the first round writes where all 13 faders and knobs stand, and the curves");
    unsigned n = T->st.n; run(600000);
    CHECK(T->st.n == n, "S2 ten minutes without anything: not one record");
    w_d[0].phrases_after = (int)w_ms + 4000; load(0, 11, 0); w_d[0].phrases_after = (int)w_ms + 4000; run(6000);
    unsigned a = T->so.used;
    CHECK(count(TK_LOAD, 1) == 1 && tc_val(*last(TK_LOAD, 1)) == 1 && T->songs == 1 && T->song[0].had == 31, "S3 a song: number 1, and its phrases when they are there");
    run(60000); CHECK(T->so.used == a, "S4 and then nobody asks again");
    n = T->st.n; send(RRP_KEY_PLAY, 1, 0, 0); w_d[0].play = 1; run(1000); send(RRP_KEY_PLAY, 1, 2, 0); run(29000);
    CHECK(count(TK_KEY, 1) == 2 && (tc_val(*last(TK_STATE, 1)) & TB_PLAY) && count(TK_PLACE, 1) >= 7 && count(TK_PLACE, 1) <= 10 && !count(TK_JUMP, 1), "S5 PLAY: two keys, playing, a place every 5 seconds, no jump");
    int j = (int)w_d[0].pos; w_d[0].pos = 100000; run(200);
    CHECK(count(TK_JUMP, 1) == 1 && abs((int)tc_val(*last(TK_JUMP, 1)) - j) < 60 && abs((int)tc_val(*last(TK_PLACE, 1)) - 100050) < 101, "S6 a hot cue: from where, and to where");
    w_d[0].loop_in = 100000; w_d[0].loop_out = 102000; run(1000); n = (unsigned)count(TK_PLACE, 1); run(20000);
    CHECK(count(TK_JUMP, 1) == 1 && tc_val(*last(TK_LOOP, 1)) == 2000 && (tc_val(*last(TK_STATE, 1)) & TB_LOOP) && count(TK_PLACE, 1) - (int)n == 4, "S7 ten times round a loop: its length once, and no jump");
    w_d[0].loop_out = 0; load(1, 12, 0); run(500);
    for (int i = 0; i <= 20; i++) { send(RRP_KEY_CHFADER, 2, 5, i * 1023 / 20); w_m.knob[1][0] = (uint16_t)(i * 50); run(50); }
    run(1500);
    CHECK(tc_val(*last(TK_KNOB, 2)) == (1 | 1000 << 8) && T->checked == 1 && !T->differ, "S8 a fader up in one second: it ends at 1000, and the key said the same as the engine");
    send(RRP_KEY_EQLOW, 1, 5, 0); w_m.knob[0][KN_LOW] = 300; run(1500);
    CHECK(tc_val(*last(TK_KNOB, 1)) == (5 | 300 << 8) && T->checked == 2 && T->differ == 1, "S9 where they do not agree the engine counts, and the difference is counted"); w_m.knob[0][KN_LOW] = 500;
    send(RRP_KEY_HPLEVEL, 0, 5, 512); run(500); CHECK(tc_val(*last(TK_KNOB, 0)) == (10 | 500 << 8), "S10 the headphone level: only the key says it");
    w_d[1].play = 1; w_d[1].pos = w_d[0].pos + 40; run(5000);
    CHECK(count(TK_BEAT, 0) >= 4 && (short)tc_val(*last(TK_BEAT, 0)) == 80 && tc_val(*last(TK_BEAT, 0)) >> 16 == 1, "S11 both play: deck 2 is 80 thousandths of a beat ahead, every second");
    w_d[1].state = TB_SLIP; run(3000); CHECK(tc_val(*last(TK_BEAT, 0)) >> 16 == 0, "S12 in slip that number is marked as not reliable"); w_d[1].state = 0;
    w_d[1].rate = 160; w_d[1].bpm = 12192; run(1000);
    CHECK(tc_val(*last(TK_TEMPO, 2)) == 12192 && tc_val(*last(TK_RATE, 2)) == 160, "S13 the tempo slider: BPM and percent");
    int jog = 1000; send(RRP_KEY_JOG, 2, 4, jog); send(RRP_KEY_JOG, 2, 4, jog + 7); send(RRP_KEY_JOG, 2, 4, jog + 5); run(300);
    j = (int)tc_val(*last(TK_TURN, 2)); send(RRP_KEY_JOGTOUCH, 2, 0, 0); send(RRP_KEY_JOG, 2, 4, jog - 95); run(300);
    CHECK(j == 5 && tc_val(*last(TK_TURN, 2)) == ((unsigned)-100 & 0xffff | 1 << 16), "S14 the jog wheel: pulses add up, and whether its top was touched");
    w_fx = 0x103; w_m.cfx[0] = 0x101; run(1000); CHECK(tc_val(*last(TK_BFX, 0)) == 0x103 && tc_val(*last(TK_CFX, 1)) == 0x101, "S15 Beat FX and Color FX");
    pthread_mutex_lock(&T->mx); n = T->st.n; int logs = h_nlog, kn = T->keys;       /* the background thread was put aside in the middle of its work */
    for (int i = 0; i < 100; i++) { send(RRP_KEY_CUE, 1, i & 1 ? 2 : 0, 0); send(RRP_KEY_CHFADER, 1, 5, i); send(RRP_KEY_JOG, 1, 4, i); }
    CHECK(T->st.n == n && h_nlog == logs, "S15b keys while the recorder's lock is taken: none of them waits for it or writes to the log");
    pthread_mutex_unlock(&T->mx); run(100); CHECK((int)T->keys == kn + 100 && !T->lost, "S15c and all of them are there afterwards"); run(5000);
    n = T->st.n; w_deaf = 1; run(5000); CHECK(T->st.n == n && T->missed >= 99, "S16 decks that cannot be read: nothing is made up, and it is counted"); w_deaf = 0;
    load(0, 0, 0); run(500); load(0, 11, 0); run(500);
    CHECK(T->songs == 2 && tc_val(*last(TK_LOAD, 1)) == 1, "S17 the same song again has its number again"); CHECK(in_order(), "S18 all of it is in order of time");
}

/* An evening. wild: hands everywhere, all the time, and both faders moving without a stop a fifth of it (1) or a third
 * of it (2). -> records in the last hour */
static unsigned evening(int hours, int wild, int keep)
{
    static const uint16_t K[] = { 0x4101, 0x4102, 0x4103, 0x4117, 0x4118, 0x4119, 0x411a, 0x410a, 0x410d, 0x410e, 0x410f, 0x4306, 0x4113, 0x411f, 0x4322, 0x50a3, 0x448b };
    unsigned from = 0; int id = 100, jog = 0, last_hour = 0; long next[2] = { 0, 150000 };
    if (!keep) fresh();
    for (long t = 0; t < hours * 3600000L; t += 50) {
        if (T->ended) break;
        if (!last_hour && t >= (hours - 1) * 3600000L) { last_hour = 1; from = T->st.n; }
        for (int d = 0; d < 2; d++) if (t >= next[d]) { load(d, id++, 1); next[d] = t + 240000 + rnd() % 60000; }
        int busy = wild || t % 240000 < 50000;                                           /* calm: hands on it while mixing only */
        if (busy && rnd() % (wild ? 14 : 60) == 0) { unsigned k = K[rnd() % 17], ch = k >= 0x4400 ? 0 : 1 + rnd() % 2; w_ms += 7; t += 7; send(k, ch, 0, 0); w_ms += 13; t += 13; send(k, ch, 2, 0); }
        if (busy) for (int d = 0; d < 2; d++) for (int k = 0; k < KN_DECK; k++) if (rnd() % (wild ? 60 : 300) < 1 || (wild && k == 0 && t / 8000 % (wild == 1 ? 5 : 3) == 0)) {
            int v = (int)w_m.knob[d][k] + (int)(rnd() % 160) - 80; v = v < 0 ? 0 : v > 1000 ? 1000 : v;
            w_m.knob[d][k] = (uint16_t)v; send(KNOBS[k].id, 1 + (unsigned)d, 5, v * 1023 / 1000);
        }
        if (busy && t / 3000 % (wild ? 3 : 9) == 0) send(RRP_KEY_JOG, 1, 4, jog += (int)(rnd() % 9));
        w_ms += 50; step();
    }
    return T->st.n - from;
}
static void evenings(void)
{
    static struct tc_rec keys_[400000];
    sent = keys_; cap_sent = 400000;
    unsigned calm = evening(3, 0, 0);
    CHECK(same_keys() && in_order() && !T->lost && !T->st.refused, "E1 three calm hours: every key once, in order, at its millisecond");
    printf("     calm: %u records an hour, %u KB; 3 h of songs: %u in %u KB; fullest minute %u\n", calm, calm / 128, T->songs, T->so.used / 1024, T->st.fullest);
    unsigned wild = evening(1, 1, 0);
    CHECK(same_keys() && in_order() && !T->lost, "E2 a wild random hour: the same");
    printf("     wild: %u records an hour, %u KB, %u keys, fullest minute %u; the memory lasts %.1f h of it\n", wild, wild / 128, T->keys, T->st.fullest, (double)T->st.cap / wild);
    CHECK((double)T->st.cap / wild >= 8, "E3 eight wild hours fit into 3 MB");
    for (int w = 1; w <= 2; w++) {
        evening(40, w, 0);
        unsigned min_ = (unsigned)(w_ms - T->t0) / 60000;
        printf("     %s without a break: ends after %u.%u h, thinned %u + %u times\n", w == 1 ? "wild" : "wilder", min_ / 60, min_ % 60 / 6, T->st.thinned, T->st.turns);
        CHECK(min_ >= 8 * 60 && same_keys() && !T->st.refused, "E3b at least eight hours of it are kept, with every key");
    }
    CHECK(T->ended && T->st.thinned == 3 && T->st.turns == 3 && same_keys() && in_order() && !T->st.refused, "E4 until the memory is full: places and turns went first, no key is missing up to the end");
    const struct tc_rec *e = &T->st.r[T->st.n - 1];
    CHECK(tc_kind(*e) == TK_NOTE && tc_val(*e) == TN_FULL && log_has("the memory is full"), "E5 its last word is that it is full");
    sent = NULL;
}

/* ---- the file ---- */
static char dir_[200]; static int dirfd_;
static int there(const char *ext) { char c[260]; snprintf(c, sizeof c, "test -n \"$(ls %s | grep '%s$')\"", dir_, ext); return system(c) == 0; }
static int reader(const char *file, int damage)
{
    char c[700]; snprintf(c, sizeof c, "%s/want.csv", dir_);
    FILE *f = fopen(c, "w");
    for (unsigned i = 0; i < T->st.n; i++) if (!(tc_kind(T->st.r[i]) == TK_NOTE && tc_val(T->st.r[i]) == TN_SAVED)) fprintf(f, "%u,%u,%u,%u\n", T->st.r[i].ms, tc_kind(T->st.r[i]), tc_deck(T->st.r[i]), tc_val(T->st.r[i]));
    fclose(f);
    snprintf(c, sizeof c, "python3 -I tests/telemetry_reader_test.py %s/%s %s/want.csv %u %d", dir_, file, dir_, T->songs, damage);
    return system(c) == 0;
}
static void saving(void)
{
    snprintf(dir_, sizeof dir_, "%s/rrmods-tele.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (!mkdtemp(dir_)) { CHECK(0, "a folder to write to"); return; }
    dirfd_ = open(dir_, O_RDONLY | O_DIRECTORY);
    struct tele *t = T; T = NULL; CHECK(xrr_tele_save(dirfd_) == 0 && !there("rrt"), "F1 never switched on: nothing to save, no file"); T = t;
    evening(1, 0, 0);
    CHECK(xrr_tele_save(dirfd_) == 1 && there("session-1.rrt") && !there("tmp") && reader("session-1.rrt", 0), "F2 an hour: the Python reader finds every record and every song");
    CHECK(tc_val(*last(TK_NOTE, 0)) == TN_SAVED && log_has("TELEMETRY saved as session-1.rrt") && log_has("records, "), "F3 the record and the log say so");
    run(1000); CHECK(xrr_tele_save(dirfd_) == 1 && there("session-2.rrt"), "F4 again: a new file, the first one stays");
    fresh(); for (int i = 0; i < 2 * KN_DECK; i++) w_m.knob[i / KN_DECK][i % KN_DECK] = i % KN_DECK ? 500 : 0;
    w_m.knob[0][0] = 1000; load(0, 1, 1); run(60000); load(1, 2, 1); w_m.knob[1][0] = 1000; run(40000); w_m.knob[0][0] = 0; run(9000); send(RRP_KEY_CUE, 1, 0, 0); w_d[0].play = 0; run(11000);      /* a mix of 40 s = 80 beats */
    w_writes = 0; CHECK(xrr_tele_save(dirfd_) == 1 && reader("session-3.rrt", 1), "F5 a small one: cut anywhere, or any byte changed, the reader never tells a wrong record");
    const char *keep = getenv("TELE_KEEP");            /* for studio/tests/fixtures: what a file from this recorder looks like */
    if (keep) { char c[700]; snprintf(c, sizeof c, "cp %s/session-3.rrt '%s'", dir_, keep); CHECK(system(c) == 0, "the small one is kept"); }
    int all = w_writes, clean = 1, n = (int)T->st.n;
    for (int i = 1; i <= all + 3 && clean; i++) { w_writes = 0; w_fail_at = i; int r = xrr_tele_save(dirfd_); clean = r == -1 ? !there("session-4.rrt") && !there("tmp") : r == 1; if (r == 1) break; }
    w_fail_at = 0;
    CHECK(clean && log_has("TELEMETRY not saved") && T->st.floor == 0, "F6 the stick fails at each write in turn: -1, no half file, and the next one may try");
    CHECK(xrr_tele_save(dirfd_) == 1 && (int)T->st.n > n, "F7 a new stick: it is saved, nothing was lost");
    int bad = open("/dev/null", O_RDONLY); CHECK(xrr_tele_save(bad) == -1 && !T->st.floor, "F8 the folder is gone: -1"); close(bad);
}
static void switching(void)
{
    if (T) { munmap(T, sizeof *T); T = NULL; } g_want = 0; w_watch = NULL; w_unknown = 1;
    CHECK(tele_init() == -1 && !T, "M1 the player's code is another one: refused"); w_unknown = 0; w_on = 0;
    CHECK(tele_init() == 0 && (tele_poll(), !T) && !w_watch && !g_alive, "M2 off: no memory, no thread, no key comes here");
    w_real = 1; w_at = 0; memset(w_d, 0, sizeof w_d); load(0, 5, 1); load(1, 6, 1);
    tele_live(1); tele_poll(); usleep(300000);
    CHECK(T && w_watch == on_key && GET(g_alive), "M3 switched on while it runs");
    for (int i = 0; i < 50; i++) send(0x4117, 1, i & 1 ? 2 : 0, 0);
    tele_live(0); send(0x4118, 1, 0, 0);
    for (int i = 0; i < 100 && GET(g_alive); i++) usleep(20000);
    CHECK(!GET(g_alive) && !w_watch && count(TK_KEY, 1) == 50 && tc_val(*last(TK_NOTE, 0)) == TN_OFF, "M4 off again: the thread is gone, the 50 keys are there, the one after is not");
    CHECK(xrr_tele_save(dirfd_) == 1, "M5 what was written down can still be saved");
    tele_live(1); tele_live(0); tele_live(1); tele_poll(); usleep(200000); send(0x4119, 1, 0, 0); usleep(400000);
    pthread_mutex_lock(&T->mx); int loads = count(TK_LOAD, 1); pthread_mutex_unlock(&T->mx);
    CHECK(GET(g_alive) && w_watch == on_key && loads == 2, "M6 on once more: the same session goes on, with the decks as they are now");
}
static volatile int t_go = 1;
static void *t_keys(void *a) { unsigned ch = 1 + (unsigned)(size_t)a; int j = 0; while (__atomic_load_n(&t_go, __ATOMIC_RELAXED)) { for (int i = 0; i < 20; i++) { send(0x4100 + (unsigned)i, ch, i & 3, 0); send(RRP_KEY_CHFADER, ch, 5, i * 50); send(RRP_KEY_JOG, ch, 4, j += 3); } usleep(3000); } return NULL; }
static void together(void)                             /* all three threads at once, on the real clock */
{
    pthread_t a, b; int saved = 0; unsigned n0 = 0;
    pthread_mutex_lock(&T->mx); n0 = T->st.n; pthread_mutex_unlock(&T->mx);
    pthread_create(&a, NULL, t_keys, NULL); pthread_create(&b, NULL, t_keys, (void *)1);
    for (int i = 0; i < 12; i++) { saved += xrr_tele_save(dirfd_) == 1; usleep(150000); }
    __atomic_store_n(&t_go, 0, __ATOMIC_RELAXED); pthread_join(a, NULL); pthread_join(b, NULL);
    usleep(500000); tele_live(0);
    for (int i = 0; i < 100 && GET(g_alive); i++) usleep(20000);
    unsigned all = __atomic_load_n(&T->q.w, __ATOMIC_RELAXED) + T->q.lost;
    printf("     %u keys in all, %u lost, queue at most %u, %d saves\n", all, T->q.lost, T->q.most, saved);
    CHECK(saved == 12 && T->st.n > n0 + 2000 && (unsigned)(count(TK_KEY, 1) + count(TK_KEY, 2)) + T->q.lost == all, "R1 keys from two threads while it writes and saves: each one is there or counted as lost");
    CHECK(in_order() && xrr_tele_save(dirfd_) == 1, "R2 in order of time to the end");
}
int main(void)
{
    parts(); thinning(); a_session(); evenings(); saving(); switching(); together();
    char c[260]; snprintf(c, sizeof c, "rm -rf %s", dir_); if (system(c)) fails++;
    RESULT();
}
