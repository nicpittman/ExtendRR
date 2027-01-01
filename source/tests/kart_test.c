/* kart_test.c -- RACERR's rules: driven by made-up people of different skill, by nobody, and to songs that are treated badly.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * Usage: kart_test [rules | quick | song | rough [steps]]   without a word: all of it; EVEN=n: that many equal races for two
 */
#include "fk_song.h"
#include "../src/mods/arcade/kart.h"

#ifndef FI_WITH_PICTURE
void kart_draw(const void *g, struct arc_canvas *c, const struct arc_music *m) { (void)g; (void)c; (void)m; }
void kart_summary(const void *g, struct arc_canvas *c, const struct arc_final *f) { (void)g; (void)c; (void)f; }
void kart_cover(struct arc_canvas *c, float x, float y, float z, float beat) { (void)c; (void)x; (void)y; (void)z; (void)beat; }
#endif

/* ---- somebody at a wheel ---- */
/* slow: steps between two looks at the road; hand: the most wheel steps in one step; wild: how far off they are, in %; far: pieces they look ahead; drifts: they know about CUE */
struct who { int slow, hand, wild, far, drifts, gears; double feel; uint8_t was; int t, cue; double want, left; };
static const struct who GOOD = { .slow = 8, .hand = 14, .wild = 8, .far = 6, .drifts = 1, .gears = 1, .feel = 1 }, FAIR = { .slow = 18, .hand = 10, .wild = 25, .far = 4, .drifts = 0, .feel = 1 }, POOR = { .slow = 45, .hand = 8, .wild = 110, .far = 2, .drifts = 0, .feel = 1 };
#define THEY_THINK 110                    /* wheel steps to full lock, as their hands have learned it */

static void who_drives(struct who *w, const struct ka_game *g, int p, const struct arc_music *m, struct arc_input *in)
{
    const struct ka_kart *k = &g->k[p]; uint8_t held = ARC_TOUCH; double jog = 0; w->t++; memset(in, 0, sizeof *in);
    if (g->phase == KP_GRID) held |= w->t % 40 > 30 ? ARC_PLAY : 0;
    else if (g->phase == KP_COUNT) held |= (g->song ? g->s.road > (8 << 16) - 9000 && g->count : g->t > 3 * 650 - 20 * w->slow && g->t < 3 * 650 - 20 * w->slow + 100) ? ARC_PLAY : 0;
    else {
        if (!(k->rocket & 2)) held |= w->t % 20 < 10 ? ARC_PLAY : 0;
        if (w->t % w->slow == 0) {
            int32_t i = k->z / KA_SEG, lane = 0, best = 1 << 30; double bend = 0, need;
            for (int j = 1; j <= w->far; j++) bend += ka_at(g, i + j)->curve;
            bend /= w->far;
            for (int j = 2; j < w->far * 4; j++) { const struct ka_seg *s = ka_at(g, i + j); if (s->what & (KW_PAD | KW_BOX)) for (int b = -1; b < 2; b++) if (s->what & KW_BOX ? !k->item : (s->what & KW_LANE) == b + 1) { int32_t x = b * s->half * 58; if (abs(x - k->x) < best) best = abs(x - k->x), lane = x; } if (best < 1 << 30) break; }
            for (int j = 0; j < KA_MATS; j++) if (g->mat[j].on) { int32_t dz = ka_place(g, g->mat[j].z) - ka_place(g, k->z); if (dz > 0 && dz < w->far * 4000 && abs(g->mat[j].x - lane) < 1500) lane = g->mat[j].x + (g->mat[j].x > 0 ? -2200 : 2200); }
            need = bend * .62 * ka_tune.push[g->level] / 100. * 10 + (lane - k->x - k->vx * .25) * .16; need *= 1 + ((int)(t_rnd() % 201) - 100) * w->wild / 10000.; need += ((int)(t_rnd() % 201) - 100) * w->wild / 100.;
            w->want = need > 950 ? 950 : need < -950 ? -950 : need;
            if (w->drifts && !w->cue && fabs(bend) > 38) w->cue = 1;
            if (w->cue && ((k->drift > 700 && m->beat_q8 < 40) || fabs(bend) < 12)) w->cue = 0;
            if (w->cue && !k->drifts) w->want = bend > 0 ? 420 : -420;
        }
        jog = (w->want - k->steer) * THEY_THINK / 1000. * w->feel; if (jog > w->hand) jog = w->hand; if (jog < -w->hand) jog = -w->hand;
        if (w->cue && (k->drifts || fabs((double)k->steer) > 200)) held |= ARC_CUE;
        if (k->item && k->item_t > 700 + 40 * w->slow && w->t % 20 < 10) held |= ARC_PAD2;
        if (w->gears && w->t % 4 < 2) { if (ka_green(k, ka_full(g))) held |= ARC_PAD4; else if (k->low_t > 150) held |= ARC_PAD3; }
    }
    w->left += jog; in->jog = (int)w->left; w->left -= in->jog;
    in->held = held; in->down = (uint8_t)(held & ~w->was); in->up = (uint8_t)(w->was & ~held); w->was = held;
}
static void anybody(struct arc_input *in, uint8_t *was)
{
    uint32_t r = t_rnd(); uint8_t held = *was;
    if (r % 7 == 0) held ^= (uint8_t)(1 << (r >> 8 & 7));
    held &= 127; in->held = held; in->down = (uint8_t)(held & ~*was); in->up = (uint8_t)(*was & ~held);
    in->tempo = (int16_t)(t_rnd() % 2001 - 1000); in->tempo_is = (uint8_t)(r >> 9) % 2;
    in->jog = r % 11 == 0 ? (int)(t_rnd() % 4001) - 2000 : (int)(t_rnd() % 25) - 12; if (r % 5003 == 0) in->jog = r & 1 ? INT32_MAX : INT32_MIN;
    *was = held;
}

struct seen { int32_t z[KA_KARTS]; };
static const char *wrong(const struct ka_game *g, struct seen *s)
{
    unsigned places = 0;
    if (g->phase > KP_RACE || g->karts != g->players + 4) return "a race that is none";
    if (!g->song && (g->lap_len < 200 * KA_SEG || g->lap_len > KA_ROAD * KA_SEG)) return "a lap that is none";
    for (int i = 0; i < g->karts; i++) {
        const struct ka_kart *k = &g->k[i]; const struct ka_seg *r = ka_at(g, k->z / KA_SEG); int32_t top = ka_full(g) * 2;
        if (!r->half || (g->song && g->s.front && k->z / KA_SEG >= g->s.front)) return "a kart where there is no road";
        if (abs(k->x) > r->half * 100 + 5000) return "a kart in the next village";
        if (k->v < 0 || (k->v > top + 20000 && k->v > 100000)) return "a speed that is none";
        if (g->phase == KP_RACE && g->t > ARC_STEP_MS && k->z < s->z[i]) return "a kart that goes backwards";
        if (g->phase == KP_RACE && g->t > ARC_STEP_MS && !g->song && k->z - s->z[i] > 1300) return "a kart that jumps";
        s->z[i] = k->z; places |= 1u << k->place;
        if (k->gear > KA_GEARS || (i >= g->players && k->gear && !g->song)) return "a gear that is none";
        if (k->item > KI_LEECH || k->say >= KS_WORDS || k->said > 5 || k->host >= g->karts || k->drifts > 2 || k->who >= KA_WHO) return "a kart out of range";
        if (abs(k->steer) > 1000 || k->drift < 0 || k->drift > 1000) return "steering out of range";
    }
    if (g->phase == KP_RACE && g->t > ARC_STEP_MS && places != ((1u << g->karts) - 1) << 1) return "two karts in one place";
    if (g->song && g->s.front && g->phase == KP_RACE) for (int i = 0; i < g->players; i++) if (!g->k[i].done && g->k[i].z / KA_SEG + KA_AHEAD - 25 > g->s.front) return "the road ends in sight";
    return 0;
}

static struct ka_game *race(const struct arc_game *G, struct song *s, int players, int level, uint32_t seed, struct who w[2], long most, void (*event)(struct song *, long, const struct ka_game *))
{
    struct ka_game *g = calloc(1, G->state_bytes); struct arc_music m; struct arc_input in[2]; struct seen z = { { 0 } }; const char *bad = 0; long n = 0; int over = 0;
    t_seed = seed * 977 + 5; G->start(g, players, level, seed);
    while (!over && !bad && n++ < most) {
        if (event) event(s, n, g);
        song_step(s, &m); memset(in, 0, sizeof in);
        for (int p = 0; p < players; p++) if (w[p].slow) who_drives(&w[p], g, p, &m, &in[p]); else if (g->phase == KP_GRID) in[p].down = in[p].held = n == 50 ? ARC_PLAY : 0;
        over = G->step(g, in, &m); bad = wrong(g, &z);
    }
    if (bad || !over) { printf("FAIL a race: %s (seed %u, step %ld)\n", bad ? bad : "no end", seed, n); all_pass = 0; }
    return g;
}

static void test_rules(void)
{
    struct ka_game *g = calloc(1, sizeof *g); int ok = 1, longest = 0, dash = 0;
    for (int t = 0; t < KA_TRACKS; t++) {
        ka_lay_track(g, t); int n = g->lap_len / KA_SEG, boxes = 0, pads = 0, steep = 0, sharp = 0;
        for (int i = 0; i < n; i++) { const struct ka_seg *a = ka_at(g, i), *b = ka_at(g, i + 1); boxes += !!(a->what & KW_BOX); pads += !!(a->what & KW_PAD); if (abs(b->y - a->y) > steep) steep = abs(b->y - a->y); if (abs(b->curve - a->curve) > sharp) sharp = abs(b->curve - a->curve); }
        printf("     %-16s %4d m, %d rows of boxes, %d pads, at most %d cm up or down and %d of 100 more bend a piece\n", ka_tracks[t], g->lap_len / 1000, boxes, pads, steep, sharp);
        ok &= n > 250 && n < KA_ROAD && boxes > 1 && pads > 3 && steep < 60 && sharp < 25;
    }
    CHECK("K1", ok, "four tracks, closed, without steps or kinks");
    for (int w = KA_SYNC; w < KA_WHO; w++) for (int i = 0; i < 5; i++) { int l = (int)strlen(ka_says[w][i]); if (l > longest) longest = l; dash |= strstr(ka_says[w][i], "\xe2\x80\x94") != 0; }
    CHECK("K2", longest <= 34 && !dash, "the longest line of a rival has %d letters", longest);
    memset(g, 0, sizeof *g); g->players = 2; for (int i = 0; i < 6; i++) { g->k[i].place = (uint8_t)(i + 1); g->k[i].done = i == 1 ? 0 : 90000 + i; } struct arc_result r = { 0 }; int rec = 1;
    for (int t = 0; t < KA_TRACKS; t++) { g->track = (uint8_t)t; g->song = 0; arc_kart.result(g, &r); rec &= r.record == t && r.score[0] == 90000 && r.score[1] == 0; g->song = 1; arc_kart_song.result(g, &r); rec &= r.record == 0 && r.score[0] == 1 && r.score[1] == 0; }
    CHECK("K4", rec, "a best time for each track; to a song the place counts; who never came in has no score");
    /* the slider: always further towards the DJ, always faster; and when it does nothing */
    int more = 1, does = 1; for (int l = 0; l < 3; l++) for (int t = -1000; t < 1000; t += 10) more &= ka_pace(ka_tune.top[l], t) < ka_pace(ka_tune.top[l], t + 10);
    for (int song = 0; song < 2; song++) for (int is = 0; is < 2; is++) { g->song = (uint8_t)song; g->tempo_is[1] = (uint8_t)is; does &= ka_slides(g, 1) == (is == ARC_TEMPO_FREE); }
    CHECK("K7", more && does && ka_pace(32000, 0) == 32000, "TEMPO: every step down is faster, the middle changes nothing; in a song race too, once it was moved");
    /* the map: deck 1 is where it is, everybody else in the right order and not on top of each other */
    int right = 1; for (int c = 0; c < 20000; c++) {
        int32_t z[KA_KARTS], gap = 1 + (int32_t)(t_rnd() % 40000); g->karts = (uint8_t)(5 + c % 2); for (int i = 0; i < g->karts; i++) g->k[i].z = (int32_t)(t_rnd() % (c % 3 ? 60000 : 900000));
        ka_row_up(g, gap, z); right &= z[0] == g->k[0].z;
        for (int i = 0; i < g->karts; i++) for (int j = 0; j < i; j++) { int32_t a = g->k[i].z - g->k[j].z, b = z[i] - z[j]; right &= abs(b) >= gap && (a == 0 || (a > 0) == (b > 0)); }
        int alone = 1; for (int i = 0; i < g->karts; i++) for (int j = 0; j < i; j++) alone &= abs(g->k[i].z - g->k[j].z) >= gap;
        if (alone) for (int i = 0; i < g->karts; i++) right &= z[i] == g->k[i].z;
    }
    CHECK("K8", right, "on the map: deck 1 where it is, the others in their order, never on top of each other, and where they are if there is room");
    /* the colours: CUE before the start; never both the same, never a rival's, and the next race has them again */
    int fine = 1, was = ka_coats; for (int players = 1; players < 3; players++) for (int c = 0; c < 200; c++) {
        struct arc_input in[2]; struct arc_music m; struct song s; memset(in, 0, sizeof in); song_make(&s, 124, 8, 0); song_step(&s, &m); int p = c % 7 % players, had; memset(g, 0, sizeof *g); arc_kart.start(g, players, 1, (uint32_t)c);
        fine &= g->coat[0] + 1 == ka_coats / 10 && g->coat[1] + 1 == ka_coats % 10; had = g->coat[p]; in[p].down = ARC_CUE; arc_kart.step(g, in, &m); fine &= g->coat[p] != had && g->coat[0] != g->coat[1] && g->coat[0] < KA_COATS && g->coat[1] < KA_COATS;
        for (int i = 0; i < 2; i++) fine &= ka_coat(g, i) < KA_SYNC || ka_coat(g, i) >= KA_WHO;
        song_free(&s);
    }
    for (int v = -5; v < 200; v++) { ka_coats = (int16_t)v; memset(g, 0, sizeof *g); arc_kart.start(g, 2, 1, 1); fine &= g->coat[0] < KA_COATS && g->coat[1] < KA_COATS && g->coat[0] != g->coat[1]; }
    ka_coats = (int16_t)was; CHECK("K9", fine, "colours: CUE takes the next one, both cars always differ, no rival's among them, the next race has them again, and any number in the settings is safe");
    CHECK("K3", arc_kart.state_bytes <= ARC_STATE_MAX, "%zu bytes of memory", arc_kart.state_bytes);
    free(g);
}

/* From the lights, straight on: how far one comes in so many steps. shifts: 0 the kart does it, 1 in the green, 2 as fast as the finger can */
static struct ka_kart alone(int level, int steps, int shifts, int tempo, int is)
{
    struct ka_game *g = calloc(1, sizeof *g); struct song s; struct arc_music m; struct arc_input in[2]; struct ka_kart k; song_make(&s, 124, 64, 0); s.real = 0;
    arc_kart.start(g, 1, level, 4);
    for (int n = 0; n < 100000 && (g->phase != KP_RACE || g->t < steps * ARC_STEP_MS); n++) {
        k = g->k[0]; memset(in, 0, sizeof in); song_step(&s, &m); in[0].tempo = (int16_t)tempo; in[0].tempo_is = (uint8_t)is; if (g->phase == KP_GRID && n == 9) in[0].down = ARC_PLAY;
        if (g->phase == KP_RACE && (shifts == 1 ? ka_green(&k, ka_full(g)) : shifts == 2 && n % 12 == 0)) in[0].down |= ARC_PAD4;
        g->k[0].x = 0; g->k[0].vx = 0; for (int i = 1; i < g->karts; i++) g->k[i].x = 3000; arc_kart.step(g, in, &m);
        g->k[0].item = 0; if (g->k[0].boost > 400) g->k[0].boost = 0;      /* no pads: only the gears */
    }
    k = g->k[0]; k.z -= g->lap_len; free(g); song_free(&s); return k;
}
static void test_gears(void)
{
    int32_t v[3]; int ok = 1;
    for (int l = 0; l < 3; l++) {
        struct ka_kart a = alone(l, 400, 0, 0, 0), b = alone(l, 400, 1, 0, 0), c = alone(l, 400, 2, 0, 0); v[l] = alone(l, 900, 0, 0, 0).v;
        printf("     level %d: %d km/h; after 4 s the kart alone %.1f m, changed in the green %.1f m, all at once %.1f m; gears %d %d %d\n", l, v[l] * 36 / 10000, a.z / 1000., b.z / 1000., c.z / 1000., a.gear, b.gear, c.gear);
        ok &= b.z == a.z && c.z == a.z && a.gear == KA_GEARS;
    }
    CHECK("K5", ok && v[0] < v[1] && v[1] < v[2], "the kart changes gears by itself, PAD 4 changes nothing; EASY is slower than NORMAL and that than HARD");
    int32_t full = alone(1, 900, 0, 0, ARC_TEMPO_FREE).v, least = alone(1, 900, 0, -1000, ARC_TEMPO_FREE).v, most = alone(1, 900, 0, 1000, ARC_TEMPO_FREE).v, still = alone(1, 900, 0, 700, ARC_TEMPO_STILL).v;
    CHECK("K6", still == full && least > full * 50 / 100 && least < full * 60 / 100 && most > full * 109 / 100 && most < full * 115 / 100, "TEMPO: %d, %d, %d km/h at its ends and in the middle; %d when nobody moved it", least * 36 / 10000, full * 36 / 10000, most * 36 / 10000, still * 36 / 10000);
}

static void test_quick(void)
{
    static const char *LEVEL[3] = { "easy", "normal", "hard" }; const struct who *W[3] = { &POOR, &FAIR, &GOOD }; struct arc_result r; double sum_ms = 0; int races = 0;
    for (int level = 0; level < 3; level++) {
        double place[3] = { 0 }, ms[3] = { 0 }, who[KA_WHO] = { 0 }; int first[3] = { 0 }, n = 40;
        for (int k = 0; k < 3; k++) for (int i = 0; i < n; i++) {
            struct song s; struct who w[2] = { *W[k], GOOD }; song_make(&s, 124, 64, 0); s.real = i % 3 != 0;
            struct ka_game *g = race(&arc_kart, &s, 1, level, (uint32_t)i + 10, w, 40000, 0); arc_kart.result(g, &r);
            place[k] += g->k[0].place; first[k] += g->k[0].place == 1; ms[k] += r.score[0] / 1000.; sum_ms += r.score[0] / 1000.; races++; if (k == 1) for (int j = 1; j < g->karts; j++) who[g->k[j].who] += g->k[j].place;
            free(g); song_free(&s);
        }
        printf("     %-6s  poor place %.1f, %.0f s, first %d of %d   fair %.1f, %.0f s, %d   good %.1f, %.0f s, %d   rivals against the fair one: Sync %.1f, Vince %.1f, MC %.1f, Larry %.1f\n", LEVEL[level], place[0] / n, ms[0] / n, first[0], n, place[1] / n, ms[1] / n, first[1], place[2] / n, ms[2] / n, first[2], who[2] / n, who[3] / n, who[4] / n, who[5] / n);
        CHECK("K10", place[2] <= place[1] && place[1] <= place[0] && place[2] < 2 * n && ms[2] < ms[1] && ms[1] < ms[0] && first[2] > n / 4 && first[1] > 0, "one player, %s: better driving is a better place, and the race can be won", LEVEL[level]);
    }
    printf("     a race lasts %.0f s on average\n", sum_ms / races);
    int won[2] = { 0 }, n = getenv("EVEN") ? atoi(getenv("EVEN")) : 200, better = 0; double apart = 0;
    for (int i = 0; i < n; i++) {
        struct song s; struct who w[2] = { FAIR, FAIR }; song_make(&s, 124, 64, 0); struct ka_game *g = race(&arc_kart, &s, 2, i % 3, (uint32_t)i + 500, w, 40000, 0); arc_kart.result(g, &r);
        if (r.winner >= 0) won[r.winner]++;
        apart += abs(r.score[0] - r.score[1]) / 1000.; free(g); song_free(&s);
    }
    CHECK("K11", won[0] > n * 40 / 100 && won[1] > n * 40 / 100, "two equal players, %d races: deck 1 wins %d, deck 2 wins %d; %.1f s apart", n, won[0], won[1], apart / n);
    for (int i = 0; i < 100; i++) {
        struct song s; struct who w[2] = { i & 1 ? GOOD : FAIR, i & 1 ? FAIR : GOOD }; song_make(&s, 124, 64, 0); struct ka_game *g = race(&arc_kart, &s, 2, i % 3, (uint32_t)i + 4000, w, 40000, 0); arc_kart.result(g, &r); better += r.winner == !(i & 1); free(g); song_free(&s);
    }
    CHECK("K12", better > 65 && better < 100, "good against fair, on either deck: the better one wins %d of 100", better);

    double base = 0; int32_t lock = ka_tune.lock; int fine = 1;           /* the wheel: what if a step is not what we think */
    printf("     a hand that has learned %d steps to full lock, and the wheel needs:", THEY_THINK);
    static const int LOCK[7] = { 110, 28, 55, 80, 160, 240, 440 };
    for (int k = 0; k < 7; k++) {
        double ms = 0; ka_tune.lock = LOCK[k];
        for (int i = 0; i < 12; i++) { struct song s; struct who w[2] = { FAIR, FAIR }; song_make(&s, 124, 64, 0); struct ka_game *g = race(&arc_kart, &s, 1, 1, (uint32_t)i + 60, w, 40000, 0); arc_kart.result(g, &r); ms += r.score[0] / 12000.; free(g); song_free(&s); }
        if (!k) base = ms;
        printf("  %d: %.0f s", LOCK[k], ms); if (LOCK[k] >= 55 && LOCK[k] <= 240) fine &= ms < base * 1.12;
    }
    ka_tune.lock = lock; puts("");
    CHECK("K13", fine, "from half to twice the steps the same hand still drives nearly as well");

    struct song s, s2; struct who w[2] = { FAIR, GOOD }, v[2] = { FAIR, GOOD }, z[2] = { { 0 }, { 0 } }; song_make(&s, 124, 96, 9); song_make(&s2, 124, 96, 9);
    struct ka_game *a = race(&arc_kart, &s, 2, 1, 42, w, 40000, 0), *b = race(&arc_kart, &s2, 2, 1, 42, v, 40000, 0); CHECK("K14", !memcmp(a, b, sizeof *a), "the same hands and seed give the same race, to the byte"); free(a); free(b);
    a = race(&arc_kart, &s, 2, 1, 7, z, 40000, 0); arc_kart.result(a, &r); CHECK("K15", 1, "PLAY and nothing more, both players: the race ends after %d s, places %d and %d", a->t / 1000, a->k[0].place, a->k[1].place); free(a);
    s2.real = 0; song_free(&s); song_free(&s2);
}

/* ---- to a song ---- */
static void ev_fader(struct song *s, long n, const struct ka_game *g) { (void)g; s->rate = 1 + .08 * sin(n / 400.); }
static void ev_loop(struct song *s, long n, const struct ka_game *g) { (void)g; if (n == 3000) { int b = (int)s->at & ~3; s->loop_from = b; s->loop_to = b + 4; } if (n == 5000) s->loop_to = 0; if (n == 7000) { s->loop_from = (int)s->at; s->loop_to = s->loop_from + 1; } if (n == 7600) s->loop_to = 0; }
static void ev_seek(struct song *s, long n, const struct ka_game *g) { (void)g; if (n == 3000) s->at += 64; if (n == 5000) s->at -= 96; if (n == 6000) s->at += 33.4; }
static void ev_stop(struct song *s, long n, const struct ka_game *g) { (void)g; if (n == 4000) s->playing = 0; }
static void ev_unload(struct song *s, long n, const struct ka_game *g) { (void)g; if (n == 4000) s->real = 0; }
static void ev_pause(struct song *s, long n, const struct ka_game *g) { (void)g; if (n == 3000) s->playing = 0; if (n == 3150) s->playing = 1; }
static double left_s;                      /* what was left of the song when the race was over, in seconds */
static void ev_left(struct song *s, long n, const struct ka_game *g) { (void)g; (void)n; left_s = (s->bars * 4 - s->at) * song_spb(s) / s->rate; }
static void ev_up(struct song *s, long n, const struct ka_game *g) { if (n == 1500) s->rate = 1.16; ev_left(s, n, g); }
static void ev_leap(struct song *s, long n, const struct ka_game *g) { (void)g; if (n == 3000) s->playing = 0; if (n == 3400) { s->playing = 1; s->at += 47.6; } }
static void ev_other(struct song *s, long n, const struct ka_game *g) { (void)g; if (n == 4000) { song_free(s); song_make(s, 140, 100, 3); s->at = 40.3; } }
static uint32_t road_of(const struct ka_game *g) { uint32_t h = 7; int end = g->finish_z / KA_SEG; for (int i = end - 700; i <= end; i++) { const struct ka_seg *s = ka_at(g, i); h = h * 31 + (uint32_t)s->y; h = h * 31 + (uint32_t)(s->curve + 200); h = h * 31 + s->half; h = h * 31 + s->what; } return h; }

static void test_song(void)
{
    static const struct { const char *name; double bpm; int bars, waves, hits, real; double at; void (*event)(struct song *, long, const struct ka_game *); } CASE[] = {
        { "slow", 70, 64, 1, 1, 1, 0, 0 }, { "house", 124, 128, 1, 1, 1, 0, 0 }, { "fast", 174, 160, 1, 1, 1, 0, 0 }, { "from the middle", 124, 128, 1, 1, 1, 201.7, 0 }, { "tempo fader", 124, 128, 1, 1, 1, 0, ev_fader }, { "loops", 124, 128, 1, 1, 1, 0, ev_loop },
        { "jumps", 124, 128, 1, 1, 1, 0, ev_seek }, { "stopped", 124, 128, 1, 1, 1, 0, ev_stop }, { "taken off", 124, 128, 1, 1, 1, 0, ev_unload }, { "paused for 1.5 s", 124, 128, 1, 1, 1, 0, ev_pause }, { "paused, then ahead", 124, 128, 1, 1, 1, 0, ev_leap }, { "another song", 124, 128, 1, 1, 1, 0, ev_other },
        { "very short", 124, 8, 1, 1, 1, 0, 0 }, { "one bar left", 124, 32, 1, 1, 1, 123, 0 }, { "no waveform", 124, 128, 0, 1, 1, 0, 0 }, { "no beats", 124, 128, 1, 0, 1, 0, 0 }, { "neither", 124, 128, 0, 0, 1, 0, 0 }, { "no song", 120, 64, 0, 0, 0, 0, 0 } };
    struct arc_result r; int n = (int)(sizeof CASE / sizeof *CASE), all = 1, was_fine = all_pass; all_pass = 1;
    for (int c = 0; c < n; c++) for (int players = 1; players < 3; players++) {
        struct song s; struct who w[2] = { FAIR, POOR }; song_make(&s, CASE[c].bpm, CASE[c].bars, 0); s.waves = CASE[c].waves; s.hits = CASE[c].hits; s.real = CASE[c].real; s.at = CASE[c].at;
        struct ka_game *g = race(&arc_kart_song, &s, players, 1, (uint32_t)c + 3, w, 60000, CASE[c].event); arc_kart_song.result(g, &r);
        if (players == 2) printf("     %-18s %4d s, %4d m, places %d and %d, %.1f s apart, line at beat %d of the song\n", CASE[c].name, g->t / 1000, g->finish_z / 1000, g->k[0].place, g->k[1].place, abs(g->k[0].done - g->k[1].done) / 1000., g->s.end);
        if (!g->finish_z || g->t > 400000) all = 0;
        free(g); song_free(&s);
    }
    all &= all_pass; all_pass = was_fine;
    CHECK("K20", all, "%d kinds of song and of trouble, one and two players: every race ends, the road is always there", n);
    double least = 1e9; int late = 0;                                     /* the frame stops the game 15 s before the song ends */
    for (int c = 0; c < 36; c++) {
        static const double BPM[3] = { 90, 124, 174 }; static const int BARS[3] = { 40, 57, 90 }; struct song s; struct who w[2] = { c & 1 ? POOR : GOOD, POOR };
        song_make(&s, BPM[c % 3], BARS[c / 3 % 3], 0); if (c / 9 % 2) s.at = s.bars * 1.3; struct ka_game *g = race(&arc_kart_song, &s, 1 + c / 18, 1, (uint32_t)c + 40, w, 60000, c & 1 ? ev_up : ev_left);
        if (left_s < least) least = left_s;
        if (left_s < 15) printf("     %.0f BPM, %d bars from beat %.0f, %d players, %s: %.1f s left, line at beat %d, %d s\n", s.bpm, s.bars, c / 9 % 2 ? s.bars * 1.3 : 0, g->players, c & 1 ? "faster" : "steady", left_s, g->s.end, g->t / 1000);
        late += left_s < 15; free(g); song_free(&s);
    }
    CHECK("K24", !late, "36 short songs, half of them made 16 %% faster on the way: the race is over %.1f s before the song ends, or earlier", least);
    uint32_t road[3]; int32_t line[3];                                    /* the same song, faster and slower: the same road */
    for (int k = 0; k < 3; k++) { struct song s; struct who w[2] = { GOOD, FAIR }; song_make(&s, 124, 128, 0); s.rate = k == 0 ? 1 : k == 1 ? .94 : 1.06; struct ka_game *g = race(&arc_kart_song, &s, 1, 1, 5u + (uint32_t)k, w, 60000, 0); road[k] = road_of(g); line[k] = g->finish_z; free(g); song_free(&s); }
    CHECK("K21", line[0] == line[1] && line[0] == line[2] && road[0] == road[1] && road[0] == road[2], "the same song with the fader at 0, -6 and +6 %%: the same %d m of road", line[0] / 1000);
    int won[2] = { 0 }, first = 0, rounds = 90; double place[3] = { 0 }; const struct who *W[3] = { &POOR, &FAIR, &GOOD };
    for (int i = 0; i < rounds; i++) {
        struct song s; struct who w[2] = { FAIR, FAIR }; song_make(&s, i % 3 == 0 ? 90 : i % 3 == 1 ? 126 : 172, 96, 0); struct ka_game *g = race(&arc_kart_song, &s, 2, i % 3, (uint32_t)i + 700, w, 60000, 0); arc_kart_song.result(g, &r); if (r.winner >= 0) won[r.winner]++; free(g);
        s.at = 0; s.playing = 1; w[0] = *W[i / 3 % 3]; w[0].was = 0; g = race(&arc_kart_song, &s, 1, 1, (uint32_t)i + 900, w, 60000, 0); place[i / 3 % 3] += g->k[0].place; first += g->k[0].place == 1; free(g); song_free(&s);
    }
    CHECK("K22", won[0] > rounds * 35 / 100 && won[1] > rounds * 35 / 100, "to a song, two equal players: deck 1 wins %d, deck 2 wins %d", won[0], won[1]);
    CHECK("K23", place[2] < place[1] && place[1] < place[0] && first > 5, "alone to a song: poor place %.1f, fair %.1f, good %.1f", place[0] / rounds * 3, place[1] / rounds * 3, place[2] / rounds * 3);
}

/* ---- anybody, anything ---- */
static void test_rough(long steps)
{
    long n = 0; int rounds = 0; const char *bad = 0; struct arc_result r; uint8_t was[2] = { 0 }; double bpm[6] = { 40, 61, 99.99, 128, 180, 250 };
    for (uint32_t seed = 1; n < steps && !bad; seed++, rounds++) {
        const struct arc_game *G = seed % 5 < 3 ? &arc_kart_song : &arc_kart; struct song s; struct arc_music m; struct arc_input in[2]; struct ka_game *g = calloc(1, G->state_bytes); struct seen z = { { 0 } }; int over = 0, mad = seed % 4 == 3;
        t_seed = seed * 7919; song_make(&s, bpm[seed % 6], 32 + (int)seed % 40, (int)seed % 26); s.waves = seed & 1; s.hits = seed & 2; s.real = seed % 7 != 0;
        G->start(g, 1 + (int)(seed & 1), (int)(seed / 2 % 3), seed);
        for (long k = 0; !over && !bad && k < 60000; k++, n++) {
            uint32_t q = t_rnd(); if (q % 1500 == 0) s.at = t_rnd() % (uint32_t)(s.bars * 4); if (q % 2500 == 1) s.rate = .5 + (t_rnd() % 100) / 100.; if (q % 6000 == 2) s.playing = !s.playing; if (q % 9000 == 3) s.real = !s.real;
            song_step(&s, &m); memset(in, 0, sizeof in); anybody(&in[0], &was[0]); anybody(&in[1], &was[1]);
            if (mad) { m.beat_in_bar = (uint8_t)q; m.beat_q8 = (uint16_t)(q >> 3); m.beat = t_rnd(); m.bpm_x100 = q % 5 == 0 ? 0 : t_rnd(); m.pos_smp = t_rnd(); m.left_ms = t_rnd(); m.low = (uint8_t)(q >> 4); m.level = (uint8_t)(q >> 14); }
            over = G->step(g, in, &m); bad = wrong(g, &z);
        }
        G->result(g, &r); if (!r.line || r.winner < -1 || r.winner > 1) bad = "a result that is none";
        if (!over && !bad) bad = "no end";
        if (bad) printf("     seed %u, step %ld: %s\n", seed, n, bad);
        free(g); song_free(&s);
    }
    CHECK("K30", !bad, "%ld steps of hammering in %d races, with jumps, stops, no song and numbers that are none", n, rounds);
}

/* The deck is unloaded, its data goes, it jumps back, another song comes: at any moment, and twice */
static void test_deck(void)
{
    static const int WHEN[4] = { 5, 260, 1200, 4000 }; int games = 0; const char *bad = 0; struct arc_result r; uint8_t was[2] = { 0 };
    for (int c = 0; c < TROUBLES * 16; c++, games++) {
        const struct arc_game *G = c / 8 & 1 ? &arc_kart_song : &arc_kart; struct song s; struct arc_music m; struct arc_input in[2]; struct ka_game *g = calloc(1, G->state_bytes); struct seen z = { { 0 } }; int over = 0, when = WHEN[c / 2 % 4]; long k = 0; const char *now = 0;
        t_seed = 7703u + (uint32_t)c; song_make(&s, 124, 96, 4); G->start(g, 1 + (c & 1), c % 3, (uint32_t)c + 11);
        for (; !over && !now && k < 60000; k++) {
            if (k == when || k == when + 700) song_trouble(&s, c / 16, k != when);
            song_step(&s, &m); memset(in, 0, sizeof in); anybody(&in[0], &was[0]); anybody(&in[1], &was[1]); over = G->step(g, in, &m); now = wrong(g, &z);
        }
        G->result(g, &r); if (!r.line) now = "a result that is none";
        if (!over && !now) now = "no end";
        if (now) printf("     %s, at %d ms, %d players, %s: %s after %ld ms\n", TROUBLE[c / 16], when * 10, 1 + (c & 1), G->id, now, k * 10);
        if (now) bad = now;
        free(g); song_free(&s);
    }
    CHECK("K25", !bad, "stick pulled, beats gone, jumps back, another song, 4 moments, 1 and 2 players, both kinds: all %d races end, and the road is always there", games);
}

int main(int argc, char **argv)
{
    const char *what = argc > 1 ? argv[1] : "";
    if (!*what || !strcmp(what, "rules")) { test_rules(); test_gears(); }
    if (!*what || !strcmp(what, "quick")) test_quick();
    if (!*what || !strcmp(what, "song")) test_song();
    if (!*what || !strcmp(what, "deck")) test_deck();
    if (!*what || !strcmp(what, "rough")) test_rough(argc > 2 ? atol(argv[2]) : 1000000);
    puts(all_pass ? "ALL_PASS" : "FAILED"); return !all_pass;
}
