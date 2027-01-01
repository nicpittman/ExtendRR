/* fishing_test.c -- FISHRR's rules: played by made-up people of different skill, and by nobody at all.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * Usage: fishing_test [rules | play [kinds] | rough [steps]]   without a word: all of it; EVEN=n: that many equal tournaments
 */
#include "fk_song.h"
#include "../src/mods/arcade/fishing.h"

#ifndef FI_WITH_PICTURE
void fishing_draw(const void *g, struct arc_canvas *c, const struct arc_music *m) { (void)g; (void)c; (void)m; }
void fishing_summary(const void *g, struct arc_canvas *c, const struct arc_final *f) { (void)g; (void)c; (void)f; }
void fishing_cover(struct arc_canvas *c, float x, float y, float z, float beat) { (void)c; (void)x; (void)y; (void)z; (void)beat; }
#endif

/* ---- somebody at a deck ---- */
/* slow: steps until they react; look: between two looks at the line; care: 0 .. 100, how well they read it and turn */
struct who { int slow, look, care, hold, dig; uint8_t was; int t, wait, out; double want, jog; };
static void who_plays(struct who *w, const struct fi_game *g, int p, const struct arc_music *m, struct arc_input *in)
{
    const struct fi_angler *a = &g->a[p]; uint8_t held = 0; double want = 0; int off = m->beat_q8 < 128 ? m->beat_q8 : 256 - m->beat_q8;
    memset(in, 0, sizeof *in); w->t++;
    switch (a->phase) {
    case FA_READY: held = w->t % 8 < 4 ? ARC_PLAY : 0; w->hold = 25 + (int)(t_rnd() % 95); w->wait = 0; w->dig = t_rnd() % 4 == 0; break;
    case FA_POWER: w->hold--; held = w->hold > 0 || (w->care > 50 && off > 30 && w->hold > -80) ? ARC_PLAY : 0; break;
    case FA_WAIT: {
        int best = -1, best_d = 1 << 30; w->wait++;
        for (int i = 0; i < FI_FISH; i++) { const struct fi_fish *f = &g->f[i]; if (f->mode != FM_SWIM || (fi_kinds[f->kind].flags & FF_JUNK && !w->dig)) continue; int d = abs(f->x - a->x) + abs(f->y - a->y) * 2 - (f->kind == FK_WOBBLE || fi_kinds[f->kind].flags & FF_JUNK ? 200 * 256 : 0); if (d < best_d) best_d = d, best = i; }
        if (best >= 0) {
            const struct fi_fish *f = &g->f[best]; int b = 0; for (int i = 1; i < 4; i++) if (fi_kinds[f->kind].bait[i] > fi_kinds[f->kind].bait[b]) b = i;
            if (a->bait != b && w->t % 40 < 4 && (int)(t_rnd() % 100) < w->care + 20) held |= (uint8_t)(ARC_PAD1 << b);
            held |= f->y > a->y + 1500 ? ARC_CUE : ARC_TOUCH;
        }
        if (w->wait > 1500) held |= w->t % 8 < 4 ? ARC_PLAY : 0;
        break; }
    case FA_BITE: w->wait++; if (a->t / 10 >= w->slow && (w->care < 60 || off < 40 || a->t / 10 > w->slow + 25)) held |= w->t % 8 < 4 ? ARC_PLAY : 0; held |= ARC_TOUCH; break;
    case FA_FIGHT:
        if (a->t <= 10) { w->want = 5; w->out = 0; }
        if (w->t % w->look == 0) {                                        /* a look at the line, and what they make of it */
            int off_by = 100 - w->care, sees = a->tension + (int)(t_rnd() % (unsigned)(off_by * 4 + 1)) - off_by * 2;
            w->out = sees > 940; w->want = sees < 480 ? 8 : sees < 700 ? 5 : sees < 850 ? 3 : 0; if ((g->f[a->fish].warn || g->f[a->fish].run) && (int)(t_rnd() % 100) < w->care) { w->want *= .4; w->out |= sees > 800; } w->want *= 1 + ((int)(t_rnd() % 201) - 100) * off_by / 10000.;
        }
        want = w->want; held = w->out ? ARC_CUE | ARC_TOUCH : ARC_TOUCH; break;
    default: break;
    }
    w->jog += (want - w->jog) / 8; in->jog = (int)(w->jog + (t_rnd() % 100) / 100.); if (want == 0 && w->jog < .6) in->jog = 0;
    in->held = held; in->down = (uint8_t)(held & ~w->was); in->up = (uint8_t)(w->was & ~held); w->was = held;
}
static void anybody(struct arc_input *in, uint8_t *was)
{
    uint32_t r = t_rnd(); uint8_t held = *was;
    if (r % 7 == 0) held ^= (uint8_t)(1 << (r >> 8 & 7));
    held &= 127; in->held = held; in->down = (uint8_t)(held & ~*was); in->up = (uint8_t)(*was & ~held); if (r % 97 == 0) in->up |= in->down;
    in->jog = r % 11 == 0 ? (int)(t_rnd() % 4001) - 2000 : (int)(t_rnd() % 25) - 8; if (r % 5003 == 0) in->jog = r & 1 ? INT32_MAX : INT32_MIN;
    *was = held;
}

static const char *wrong(const struct fi_game *g)
{
    for (int i = 0; i < FI_FISH; i++) {
        const struct fi_fish *f = &g->f[i];
        if (!f->mode) continue;
        if (f->mode > FM_FLEE || f->kind >= FK_KINDS) return "a fish that is none";
        if (abs(f->x) > 1000 * 256 || f->y < FI_TOP * 256 || f->y > FI_BED * 256) return "a fish out of the water";
        if ((f->mode == FM_HOOKED) != (f->hooks != 0)) return "hooks and mode disagree";
        if (f->hooks && f->fake) return "an echo on the line";
        if (f->mate >= 0 && (f->mate >= FI_FISH || !g->f[f->mate].mode)) return "a pair without its other half";
        for (int p = 0; p < 2; p++) if (f->hooks >> p & 1 && g->a[p].fish != i && g->a[p].fish != f->mate) return "a line that knows nothing of its fish";
    }
    for (int p = 0; p < 2; p++) {
        const struct fi_angler *a = &g->a[p];
        if ((a->phase == FA_FIGHT) != (a->fish >= 0)) return "a fight without a fish";
        if (a->fish >= 0 && g->f[a->fish].mode != FM_HOOKED) return "the fish on the line is free";
        if (a->tension < 0 || a->tension > 1300 || a->phase > FA_DONE || a->bait >= FI_BAITS || a->grams < 0) return "an angler out of range";
        if (a->phase != FA_READY && a->phase != FA_DONE && (a->x < 0 || a->x > 400 * 256 || a->y < -40 * 256 || a->y > FI_BED * 256)) return "a bait outside the picture";
        if (p >= g->players && (a->phase != FA_DONE || a->grams)) return "player 2 moves in a game for one";
    }
    return 0;
}

static long hooked, landed; static int by_kind[FK_KINDS][2];
static struct fi_game *play(struct song *s, int players, int level, uint32_t seed, struct who w[2], long most)
{
    struct fi_game *g = calloc(1, arc_fishing.state_bytes); struct arc_music m; struct arc_input in[2]; const char *bad = 0; long n = 0; int over = 0;
    t_seed = seed * 977 + 5; arc_fishing.start(g, players, level, seed);
    while (!over && !bad && n++ < most) {
        song_step(s, &m); memset(in, 0, sizeof in);
        for (int p = 0; p < players; p++) who_plays(&w[p], g, p, &m, &in[p]);
        int was[2] = { g->a[0].fish, g->a[1].fish }, k[2] = { was[0] >= 0 ? g->f[was[0]].kind : 0, was[1] >= 0 ? g->f[was[1]].kind : 0 };
        over = arc_fishing.step(g, in, &m); bad = wrong(g);
        for (int p = 0; p < players; p++) if (was[p] >= 0 && g->a[p].fish < 0) { int got = g->a[p].phase == FA_CARD; hooked++; landed += got; by_kind[k[p]][0]++; by_kind[k[p]][1] += got; }
    }
    if (bad || !over) { printf("FAIL a round: %s (seed %u, step %ld)\n", bad ? bad : "no end", seed, n); all_pass = 0; }
    return g;
}
static const struct who GOOD = { .slow = 20, .look = 22, .care = 90 }, FAIR = { .slow = 32, .look = 45, .care = 55 }, POOR = { .slow = 44, .look = 75, .care = 10 };

static void test_play(void)
{
    static const struct { double bpm; const char *name; } SONG[5] = { { 84, "dub" }, { 110, "disco" }, { 124, "house" }, { 134, "techno" }, { 174, "drum & bass" } };
    static const char *LEVEL[3] = { "easy", "normal", "hard" };
    uint64_t met[5] = { 0 }; struct arc_result r; int rounds = 0;
    for (int level = 0; level < 3; level++) {
        double kg[3] = { 0 }, fish[3] = { 0 }, share[3]; int n = 150, got = 0, tried = 0;
        for (int k = 0; k < 3; k++) { hooked = landed = 0; for (int i = 0; i < n; i++) {
            struct song s; struct who w[2] = { k == 0 ? POOR : k == 1 ? FAIR : GOOD, GOOD }; song_make(&s, SONG[i % 5].bpm, 128, 1 + i % 24);
            struct fi_game *g = play(&s, 1, level, (uint32_t)i + 100, w, 60000);
            kg[k] += g->a[0].grams / 1000.; fish[k] += g->a[0].landed; for (int j = 0; j < FK_KINDS; j++) if (g->book[j].n) met[i % 5] |= 1ull << j;
            if (k == 2) { got += g->legend == 3; tried += g->legend >= 2; } rounds++;
            free(g); song_free(&s);
        } share[k] = 100. * landed / (hooked + !hooked); }
        printf("     %-6s  poor %.1f fish, %.1f kg, lands %.0f %%   fair %.1f, %.1f kg, %.0f %%   good %.1f, %.1f kg, %.0f %%   the legend came to the good one in %d of %d rounds and was landed in %d\n", LEVEL[level], fish[0] / n, kg[0] / n, share[0], fish[1] / n, kg[1] / n, share[1], fish[2] / n, kg[2] / n, share[2], tried, n, got);
        CHECK("F1", fish[2] > 5 && kg[2] > kg[1] && kg[1] > kg[0] && got > 0 && got < n && (level > 0 || fish[0] > 1), "one player, %s: skill pays, nobody goes home with nothing on easy, and the legend can be landed but not always", LEVEL[level]);
    }
    printf("     met: "); for (int i = 0; i < 5; i++) printf("%s %d  ", SONG[i].name, __builtin_popcountll(met[i])); puts("");

    int won[2] = { 0 }, even = 0, better = 0, n = getenv("EVEN") ? atoi(getenv("EVEN")) : 240, leg2 = 0; double margin = 0, mean = 0;
    for (int i = 0; i < n; i++) {
        struct song s; struct who w[2] = { FAIR, FAIR }; song_make(&s, SONG[i % 5].bpm, 96, 1 + i % 24);
        struct fi_game *g = play(&s, 2, i % 3, (uint32_t)i + 900, w, 60000); arc_fishing.result(g, &r);
        if (r.winner >= 0) won[r.winner]++; else even++;
        margin += abs(r.score[0] - r.score[1]) / 1000.; mean += (r.score[0] + r.score[1]) / 2000.; leg2 += g->legend == 3; free(g); song_free(&s);
    }
    CHECK("F3", won[0] > n * 40 / 100 && won[1] > n * 40 / 100, "two equal players, %d tournaments: deck 1 wins %d, deck 2 wins %d, even %d; %.1f kg each, %.1f kg apart; the legend was landed in %d", n, won[0], won[1], even, mean / n, margin / n, leg2);
    for (int i = 0; i < 120; i++) {
        struct song s; struct who w[2] = { i & 1 ? GOOD : POOR, i & 1 ? POOR : GOOD }; song_make(&s, SONG[i % 5].bpm, 96, 1 + i % 24);
        struct fi_game *g = play(&s, 2, i % 3, (uint32_t)i + 4000, w, 60000); arc_fishing.result(g, &r); better += r.winner == !(i & 1); free(g); song_free(&s);
    }
    CHECK("F4", better > 85 && better < 120, "good against poor, on either deck: the better one wins %d of 120, so the other always has a chance", better);

    int missing = 0; for (int i = 0; i < FK_KINDS; i++) if (i != FK_SUB && i != FK_BASS && !by_kind[i][1]) { printf("     never landed: %s\n", fi_kinds[i].name); missing++; }
    CHECK("F2", !missing && !by_kind[FK_SUB][0], "every kind was landed by somebody in %d rounds, but for Sub Bass, which never is", rounds + n + 120);
    struct song s, s2; struct who w[2] = { FAIR, GOOD }, v[2] = { FAIR, GOOD }, u[2] = { FAIR, GOOD }; song_make(&s, 124, 96, 9); song_make(&s2, 124, 96, 9);
    struct fi_game *a = play(&s, 2, 1, 42, w, 60000), *b = play(&s2, 2, 1, 42, v, 60000), *c; int same = !memcmp(a, b, sizeof *a); s2.at = 0; s2.playing = 1; s2.beat = 0; c = play(&s2, 2, 1, 43, u, 60000);
    CHECK("F5", same && memcmp(a, c, sizeof *a), "the same song, hands and seed give the same round, to the byte; another seed another one");
    free(a); free(b); free(c); song_free(&s); song_free(&s2);
}

/* ---- single rules, set up by hand ---- */
struct bench { struct song s; struct arc_music m; struct fi_game *g; struct arc_input in[2]; };
static void bench_open(struct bench *b, double bpm, int players, int level) { song_make(&b->s, bpm, 128, 0); b->g = calloc(1, sizeof *b->g); memset(b->in, 0, sizeof b->in); arc_fishing.start(b->g, players, level, 7); song_step(&b->s, &b->m); arc_fishing.step(b->g, b->in, &b->m); memset(b->g->f, 0, sizeof b->g->f); }
static void bench_step(struct bench *b, int n) { while (n--) { song_step(&b->s, &b->m); arc_fishing.step(b->g, b->in, &b->m); for (int p = 0; p < 2; p++) b->in[p].down = b->in[p].up = 0; } }
static void bench_shut(struct bench *b) { free(b->g); song_free(&b->s); }
static struct fi_fish *bench_fish(struct bench *b, int i, int kind, int x, int y)
{
    struct fi_fish *f = &b->g->f[i]; const struct fi_kind *k = &fi_kinds[kind]; memset(f, 0, sizeof *f);
    f->kind = (uint8_t)kind; f->mode = FM_SWIM; f->mate = -1; f->want = 2; f->face = 1; f->stamina = 1000; f->tries = k->tries; f->x = x * 256; f->y = f->lane = y * 256; f->t = 500; f->grams = (k->small + k->big) * 5u; return f;
}
static void bench_wait(struct bench *b, int p, int x, int y) { struct fi_angler *a = &b->g->a[p]; a->phase = FA_WAIT; a->t = 0; a->x = x * 256; a->y = y * 256; b->in[p].held = ARC_TOUCH; }
static void bench_hook(struct bench *b, int p, int i) { struct fi_angler *a = &b->g->a[p]; b->g->f[i].mode = FM_HOOKED; b->g->f[i].hooks |= (uint8_t)(1 << p); a->fish = (int8_t)i; a->phase = FA_FIGHT; a->tension = 420; b->in[p].held = 0; }

static void test_rules(void)
{
    struct bench b; int ok, snap, n, seen, right, all;
    bench_open(&b, 124, 1, ARC_NORMAL); bench_fish(&b, 0, FK_KICK, 330, 170); bench_hook(&b, 0, 0); b.in[0].jog = 24; for (n = 0; n < 1000 && b.g->a[0].phase == FA_FIGHT; n++) bench_step(&b, 1);
    snap = b.g->a[0].say == FS_SNAP; CHECK("F10", snap, "wound in like a madman, the line snaps, after %d ms", n * 10); bench_shut(&b);
    bench_open(&b, 124, 1, ARC_NORMAL); bench_fish(&b, 0, FK_HAT, 200, 170); bench_hook(&b, 0, 0); b.in[0].held = ARC_CUE; for (n = 0; n < 2000 && b.g->a[0].phase == FA_FIGHT; n++) bench_step(&b, 1);
    CHECK("F11", b.g->a[0].say == FS_SLACK, "line let out for ever: the hook falls out, after %d ms", n * 10); bench_shut(&b);
    bench_open(&b, 124, 1, ARC_NORMAL); bench_fish(&b, 0, FK_KICK, 330, 170); bench_hook(&b, 0, 0); b.in[0].jog = 16; bench_step(&b, 25); n = b.g->a[0].tension; b.in[0].jog = 0; b.in[0].held = ARC_CUE; bench_step(&b, 30);
    CHECK("F12", b.g->a[0].tension < n / 2 && b.g->a[0].phase == FA_FIGHT, "CUE saves the line: tension %d to %d in 0.3 s", n, b.g->a[0].tension); bench_shut(&b);
    bench_open(&b, 124, 1, ARC_NORMAL); bench_fish(&b, 0, FK_EEL, 300, 170); seen = 0; right = 1 << 30; for (int i = 0; i < 400; i++) { bench_step(&b, 1); int v = fi_way(b.g, &b.m, &b.g->f[0], 0); if (b.m.beat_q8 < 20) seen = seen > v ? seen : v; if (b.m.beat_q8 > 200) right = right < v ? right : v; }
    CHECK("F13", seen < 400 && right > 1300, "Sidechain Eel ducks on the kick: pull %d %% there, %d %% at the end of the beat", seen * 100 / 1024, right * 100 / 1024); bench_shut(&b);

    ok = 1; all = 0;                                                       /* bites, by the bar */
    for (int k = 0; k < FK_KINDS; k++) {
        if (k == FK_SUB || k == FK_BASS) continue;
        bench_open(&b, 124, 1, ARC_EASY); struct fi_fish *f = bench_fish(&b, 0, k, 230, 150); bench_wait(&b, 0, 230, 150); f->mode = FM_COME; f->want = 0; seen = 0;
        for (int i = 0; i < 1200 && b.g->a[0].phase != FA_BITE; i++) { b.in[0].held = ARC_TOUCH; bench_step(&b, 1); }
        for (int i = 0; i < FI_FISH; i++) if (b.g->f[i].mode == FM_BITE) seen = 1;
        int slot = b.g->ear.slot, at = fi_kinds[k].flags & FF_REVERB ? 1 : fi_kinds[k].bites; right = seen && (at >> slot & 1); all++;
        if (!right) { printf("     %s: %s, sixteenth %d\n", fi_kinds[k].name, seen ? "bit" : "never bit", slot); ok = 0; }
        bench_shut(&b);
    }
    CHECK("F14", ok, "%d kinds bite on their own part of the bar and nowhere else", all);

    bench_open(&b, 124, 1, ARC_NORMAL); { struct fi_fish *f = bench_fish(&b, 0, FK_FLOUNDER, 230, 205); bench_wait(&b, 0, 230, 205); f->mode = FM_COME; f->want = 0; n = 0; int was = 0; for (int i = 0; i < 1500 && b.g->f[0].mode != FM_FLEE; i++) { bench_step(&b, 1); n += b.g->f[0].mode == FM_BITE && !was; was = b.g->f[0].mode == FM_BITE; } }
    CHECK("F15", n == 4 && b.g->a[0].say == FS_ATE, "Flounder on the Floor bites %d times, then the bait is gone", n); bench_shut(&b);

    int early = 0, real = 0;                                              /* the ray and its echoes */
    for (int late = 0; late < 2; late++) {
        bench_open(&b, 124, 1, ARC_NORMAL); bench_fish(&b, 0, FK_RAY, 230, 180); bench_wait(&b, 0, 236, 180); b.g->a[0].bait = FI_SNARE; b.g->a[0].scratch = 1000;
        for (int i = 0; i < 3000 && b.g->a[0].phase != FA_BITE; i++) { b.g->a[0].scratch = 1000; bench_step(&b, 1); if (b.g->f[0].mode == FM_SWIM) b.g->f[0].x = 230 * 256; }
        for (n = 0, seen = 0; seen < FI_FISH; seen++) n += b.g->f[seen].fake != 0 && b.g->f[seen].mode != FM_NONE;
        if (late) for (int i = 0; i < 300; i++) { int fake = 0, true_one = b.g->f[0].mode == FM_BITE; for (int j = 1; j < FI_FISH; j++) fake |= b.g->f[j].mode == FM_BITE; if (fake && !true_one) break; bench_step(&b, 1); }
        b.in[0].down = ARC_PLAY; bench_step(&b, 1); if (late) early = b.g->a[0].say == FS_REVERB && b.g->a[0].fish < 0; else real = n == 3 && b.g->a[0].phase == FA_FIGHT && b.g->f[b.g->a[0].fish].kind == FK_RAY;
        bench_shut(&b);
    }
    CHECK("F16", early && real, "Reverb Ray: three echoes; the first bite is the ray, a later one is only reverb");

    bench_open(&b, 174, 1, ARC_EASY); { struct fi_fish *d = bench_fish(&b, 0, FK_DRUM, 150, 120), *e = bench_fish(&b, 1, FK_BASS, 140, 130); d->mate = 1; e->mate = 0; bench_hook(&b, 0, 0); e->mode = FM_HOOKED; e->hooks = 1; } b.in[0].jog = 9; for (n = 0; n < 2000 && b.g->a[0].phase == FA_FIGHT; n++) { b.in[0].jog = b.g->a[0].tension < 700 ? 11 : 4; bench_step(&b, 1); }
    CHECK("F17", b.g->a[0].phase == FA_CARD && b.g->a[0].card_pair && b.g->book[FK_DRUM].n == 1 && b.g->book[FK_BASS].n == 1, "Drum and Bass come out together"); bench_shut(&b);

    bench_open(&b, 124, 1, ARC_NORMAL); bench_wait(&b, 0, 210, 211); for (n = 0; n < 4000 && b.g->a[0].phase == FA_WAIT; n++) { memset(b.g->f, 0, sizeof b.g->f); b.in[0].held = ARC_TOUCH; bench_step(&b, 1); }
    CHECK("F18", b.g->a[0].say == FS_TOOK && b.g->book[FK_SUB].n && !b.g->a[0].grams, "KICK on the bed: Sub Bass takes it after %.1f s and is not caught", n / 100.); bench_shut(&b);

    bench_open(&b, 124, 2, ARC_NORMAL); bench_fish(&b, 0, FK_TENCH, 200, 170); bench_hook(&b, 0, 0); bench_wait(&b, 1, 204, 170); bench_step(&b, 1); b.in[1].down = ARC_PLAY; b.in[1].held = ARC_TOUCH; bench_step(&b, 1);
    ok = b.g->f[0].hooks == 3 && b.g->a[0].say == FS_THEFT; b.in[1].held = 0; for (n = 0; n < 6000 && b.g->f[0].hooks == 3; n++) { b.in[0].jog = 4; b.in[1].jog = b.g->a[1].tension < 750 ? 12 : 5; bench_step(&b, 1); }
    CHECK("F19", ok && (b.g->a[1].phase == FA_CARD) && b.g->a[0].grams == 0 && b.g->a[0].say == FS_TUG_LOST, "a fish on two lines: the one who winds better has it after %.1f s, deck %d", n / 100., b.g->a[1].grams ? 2 : 1); bench_shut(&b);
    bench_open(&b, 124, 1, ARC_NORMAL); b.in[0].down = b.in[0].held = ARC_PLAY; bench_step(&b, 30); n = b.g->a[0].power; b.in[0].held = 0; b.in[0].up = ARC_PLAY; bench_step(&b, 60); seen = b.g->a[0].x / 256 - b.g->a[0].tip;
    b.g->a[0].phase = FA_READY; b.in[0].down = b.in[0].held = ARC_PLAY; bench_step(&b, 110); b.in[0].held = 0; b.in[0].up = ARC_PLAY; bench_step(&b, 60); right = b.g->a[0].x / 256 - b.g->a[0].tip;
    CHECK("F20", b.g->a[0].phase == FA_WAIT && right > seen + 60, "PLAY held for 0.3 s casts %d pixels, for 1.1 s %d", seen, right); bench_shut(&b);
    char w[3][16]; fi_weight(w[0], 340); fi_weight(w[1], 12440); fi_weight(w[2], 0); char big[16]; fi_weight(big, 4294967295u);
    CHECK("F21", !strcmp(w[0], "340 g") && !strcmp(w[1], "12.4 kg") && !strcmp(w[2], "0 g") && strlen(big) < 16, "weights read \"%s\", \"%s\", \"%s\"", w[0], w[1], w[2]);
    { char h[4][16]; fi_hz(h[0], 412); fi_hz(h[1], 3030); fi_hz(h[2], 80000); fi_hz(h[3], 4294967295u); int up = 1; for (uint32_t q = 300; q < 160000; q += 7) up &= fi_depth(q) >= fi_depth(q + 7);
      CHECK("F24", !strcmp(h[0], "41.2 Hz") && !strcmp(h[1], "303 Hz") && !strcmp(h[2], "8.0 kHz") && strlen(h[3]) < 16 && up, "\"%s\", \"%s\", \"%s\"; the higher the sound, the higher in the water: 8 kHz at %d, 1 kHz at %d, 100 Hz at %d, 30 Hz at %d of %d to %d", h[0], h[1], h[2], fi_depth(80000) / 256, fi_depth(10000) / 256, fi_depth(1000) / 256, fi_depth(300) / 256, FI_TOP, FI_BED); }
    int longest = 0, dash = 0; for (int i = 0; i < FK_KINDS; i++) { int l = (int)strlen(fi_kinds[i].line); if (l > longest) longest = l; dash |= strstr(fi_kinds[i].line, "\xe2\x80\x94") != 0; } CHECK("F22", longest <= 44 && !dash, "the longest line has %d letters", longest);
    CHECK("F23", arc_fishing.state_bytes <= ARC_STATE_MAX, "%zu bytes of memory", arc_fishing.state_bytes);
}

/* ---- anybody, anything ---- */
static void test_rough(long steps)
{
    long n = 0; int rounds = 0; const char *bad = 0; struct arc_result r; uint8_t was[2] = { 0 };
    for (uint32_t seed = 1; n < steps && !bad; seed++, rounds++) {
        struct song s; struct arc_music m; struct arc_input in[2]; struct fi_game *g = calloc(1, arc_fishing.state_bytes); int over = 0, mad = seed % 4 == 3; double bpm[6] = { 40, 61, 99.99, 128, 180, 250 };
        t_seed = seed * 7919; song_make(&s, bpm[seed % 6], 32 + (int)seed % 40, (int)seed % 26); s.waves = seed & 1; s.hits = seed & 2; s.knows = seed % 3 != 0; s.real = seed % 5 != 0;
        arc_fishing.start(g, 1 + (int)(seed & 1), (int)(seed / 2 % 3), seed);
        for (long k = 0; !over && !bad && k < 60000; k++, n++) {
            uint32_t q = t_rnd(); if (q % 1500 == 0) s.at = t_rnd() % (uint32_t)(s.bars * 4); if (q % 2500 == 1) s.rate = .5 + (t_rnd() % 100) / 100.; if (q % 3000 == 2) s.playing = !s.playing; if (q % 4000 == 3) s.real = !s.real;
            song_step(&s, &m); memset(in, 0, sizeof in); anybody(&in[0], &was[0]); anybody(&in[1], &was[1]);
            if (mad) { m.beat_in_bar = (uint8_t)q; m.beat_q8 = (uint16_t)(q >> 3); m.beat = t_rnd(); m.bpm_x100 = q % 5 == 0 ? 0 : t_rnd(); m.drop_beats = (int32_t)t_rnd(); m.key = (uint8_t)(q >> 9); m.low = (uint8_t)(q >> 4); m.level = (uint8_t)(q >> 14); }
            over = arc_fishing.step(g, in, &m); bad = wrong(g);
        }
        arc_fishing.result(g, &r); if (!r.line || r.winner < -1 || r.winner > 1) bad = "a result that is none";
        if (!over && !bad) bad = "no end";
        if (bad) printf("     seed %u, step %ld: %s\n", seed, n, bad);
        free(g); song_free(&s);
    }
    CHECK("F30", !bad, "%ld steps of hammering in %d rounds, with jumps, stops, no song and numbers that are none", n, rounds);
}

/* The deck is unloaded, its data goes, it jumps back, another song comes: at any moment, and twice */
static void test_deck(void)
{
    static const int WHEN[4] = { 5, 260, 1200, 4000 }; int games = 0, played = 0; const char *bad = 0; struct arc_result r; uint8_t was[2] = { 0 };
    for (int c = 0; c < TROUBLES * 8 && !bad; c++, games++) {
        struct song s; struct arc_music m; struct arc_input in[2]; struct fi_game *g = calloc(1, arc_fishing.state_bytes); int over = 0, when = WHEN[c / 2 % 4]; long k = 0;
        t_seed = 5501u + (uint32_t)c; song_make(&s, 124, 64, 4); arc_fishing.start(g, 1 + (c & 1), c % 3, (uint32_t)c + 11);
        for (; !over && !bad && k < 60000; k++) {
            if (k == when || k == when + 700) song_trouble(&s, c / 8, k != when);
            song_step(&s, &m); memset(in, 0, sizeof in); anybody(&in[0], &was[0]); anybody(&in[1], &was[1]); over = arc_fishing.step(g, in, &m); bad = wrong(g);
        }
        arc_fishing.result(g, &r); if (!r.line) bad = "a result that is none";
        if (!over && !bad) bad = "no end";
        if (bad) printf("     %s, at %d ms, %d players: %s after %ld ms\n", TROUBLE[c / 8], when * 10, 1 + (c & 1), bad, k * 10);
        played += k > when + 700; free(g); song_free(&s);
    }
    CHECK("F25", !bad && played == games, "stick pulled, beats gone, jumps back, another song, 4 moments, 1 and 2 players: all %d rounds go on (%d) and end", games, played);
}

int main(int argc, char **argv)
{
    const char *what = argc > 1 ? argv[1] : "";
    if (!*what || !strcmp(what, "rules")) test_rules();
    if (!*what || !strcmp(what, "play")) test_play();
    if (!*what || !strcmp(what, "deck")) test_deck();
    if (!*what || !strcmp(what, "rough")) test_rough(argc > 2 ? atol(argv[2]) : 1000000);
    if (argc > 2 && !strcmp(what, "play")) for (int i = 0; i < FK_KINDS; i++) printf("     %-24s %5d on the line, %3d %% landed\n", fi_kinds[i].name, by_kind[i][0], by_kind[i][0] ? by_kind[i][1] * 100 / by_kind[i][0] : 0);
    puts(all_pass ? "ALL_PASS" : "FAILED"); return !all_pass;
}
