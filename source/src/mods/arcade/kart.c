/* kart.c -- ExtendRR: RR Arcade, RACERR: the rules. kart_draw.c shows them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   wheel    steers. A hand on its top holds the steering, let go it comes back by itself
 *   PLAY     just before the start: a rocket start. After a stop: go on. The gas is on by itself
 *   CUE      straight on: brakes. While turning: drifts; let go for a boost, on the beat for a better one. Before the start: the car's colour
 *   TEMPO    how fast: towards the DJ is faster, as on every deck. The song keeps its own tempo
 *   pads     use what was picked up
 *
 * QUICK RACE: three laps of a made-up track; no song needed, and none changes the race.
 * SONG RACE: the road is the song (kart_track.c). The song has its place on the road, and the karts are never
 * far from it: who is behind gets help, who is ahead less. Nobody is ever out of the race.
 */
#define FK_SMALL
#include "kart.h"
#include <string.h>

struct ka_tune ka_tune = {
    .top = { 26000, 32000, 40000 }, .pieces = { 6, 7, 9 }, .slow = 55, .fast = 112, .speed_up = 3000, .brake = 1100, .roll = 4500, .grass = 48, .lock = 110, .hold = 1600, .centre = 360,
    .cross = 11000, .grip = 100, .push = { 25, 45, 62 }, .boost = 130, .drift = 1100, .help = 8, .line = 45, .scrub = 60 };

static const uint8_t LAPS[ARC_LEVELS] = { 2, 3, 3 };
#define COUNT_MS 650                      /* between the lights of a quick race */
#define LEAD 70000                        /* so far behind the song a kart can be */
int16_t ka_coats = 12;

static void say(struct ka_kart *k, int what) { if (k->who < KA_SYNC) { k->say = (uint8_t)what; k->say_t = 0; } }
static void push_on(struct ka_kart *k, int ms) { if (k->boost < ms) k->boost = (int16_t)ms; }
int32_t ka_full(const struct ka_game *g) { return g->song ? g->s.speed : g->top; }
int ka_slides(const struct ka_game *g, int p) { return g->tempo_is[p] == ARC_TEMPO_FREE; }
int32_t ka_pace(int32_t v, int tempo) { return v / 1000 * (1000 + tempo * (tempo < 0 ? 100 - ka_tune.slow : ka_tune.fast - 100) / 100); }
static int32_t ends_at(const struct ka_game *g) { return g->song ? g->finish_z : g->lap_len * (g->laps + 1); }

/* ------------------------------ what lies on the road ------------------------------ */

static void use(struct ka_game *g, struct ka_kart *k)
{
    int me = (int)(k - g->k), item = k->item, best = -1;
    if (!item || k->spin > 0 || k->done) return;
    k->item = KI_NONE; k->item_t = 0;
    if (item == KI_SLIPMAT) {
        struct ka_mat *a = &g->mat[0];
        for (int i = 0; i < KA_MATS; i++) { if (!g->mat[i].on) { a = &g->mat[i]; break; } if (g->mat[i].t > a->t) a = &g->mat[i]; }
        *a = (struct ka_mat){ k->z - 2600, k->x, 0, 1, (uint8_t)me };
    } else if (item == KI_AIRHORN) {
        for (int i = 0; i < g->karts; i++) {
            struct ka_kart *o = &g->k[i]; int32_t dz = o->z - k->z;
            if (o == k || dz < -9000 || dz > 34000 || o->done) continue;
            o->slow = 1500; o->boost = 0; o->vx += o->x > k->x ? 5000 : -5000; say(o, KS_HORN);
        }
        k->slow = -500;                                                   /* for the picture: that was me */
    } else if (item == KI_ECHO) { push_on(k, 650); k->echo = 3; }
    else {
        for (int i = 0; i < g->karts; i++) if (i != me && !g->k[i].done && g->k[i].z > k->z && (best < 0 || g->k[i].z < g->k[best].z)) best = i;
        if (best < 0) { push_on(k, 650); return; }
        k->leech = 3600; k->host = (int8_t)best; say(&g->k[best], KS_LEECHED);
    }
}
/* Whoever is behind gets what helps more */
static int pick(struct ka_game *g, const struct ka_kart *k)
{
    int r = fk_below(&g->rng, 100), back = (k->place - 1) * 100 / (g->karts - 1);
    if (k->who == KA_MC) return KI_AIRHORN;
    if (k->who == KA_SYNC) return KI_ECHO;
    return r < 55 - back * 45 / 100 ? KI_SLIPMAT : r < 82 - back * 35 / 100 ? KI_ECHO : r < 90 - back * 18 / 100 ? KI_AIRHORN : KI_LEECH;
}
static void touch(struct ka_game *g, struct ka_kart *k)
{
    int32_t i = k->z / KA_SEG; const struct ka_seg *s = ka_at(g, i); int32_t lane = s->half * 58;
    if (i == k->box) return;
    k->box = i;
    if (s->what & KW_PAD && fk_abs(k->x - ((s->what & KW_LANE) - 1) * lane) < 1600) { push_on(k, 1000); say(k, KS_PAD); }
    if (s->what & KW_BOX && !k->item) for (int b = -1; b < 2; b++) if (fk_abs(k->x - b * lane) < 1400) { k->item = (uint8_t)pick(g, k); k->item_t = 0; break; }
}
static void mats(struct ka_game *g)
{
    for (int i = 0; i < KA_MATS; i++) {
        struct ka_mat *a = &g->mat[i];
        if (!a->on) continue;
        a->t = (int16_t)(a->t + ARC_STEP_MS); if (a->t > 25000) { a->on = 0; continue; }
        for (int j = 0; j < g->karts; j++) {
            struct ka_kart *k = &g->k[j];
            if (fk_abs(ka_place(g, k->z) - ka_place(g, a->z)) > 1100 || fk_abs(k->x - a->x) > 1100 || (j == a->from && a->t < 800) || k->spin > 0) continue;
            k->spin = 900; k->drifts = 0; k->boost = 0; a->on = 0; say(k, KS_SLIP); ka_speak(g, k, 0); break;
        }
    }
}
static void bumps(struct ka_game *g)
{
    for (int i = 0; i < g->karts; i++) for (int j = i + 1; j < g->karts; j++) {
        struct ka_kart *a = &g->k[i], *b = &g->k[j]; int32_t dz = a->z - b->z, dx = a->x - b->x, hard;
        if (fk_abs(dz) > 2000 || fk_abs(dx) > 1500) continue;
        hard = (1500 - fk_abs(dx)) / 12; if (dx < 0 || (dx == 0 && g->flip)) hard = -hard;
        a->x += hard * (a->who == KA_MC ? 1 : 2) / 2; b->x -= hard * (b->who == KA_MC ? 1 : 2) / 2;
        if (fk_abs(dx) < 900) { struct ka_kart *rear = dz < 0 ? a : b, *lead = dz < 0 ? b : a; if (rear->v > lead->v) { int32_t d = (rear->v - lead->v) / 8; rear->v -= d; lead->v += d / 2; } }
    }
}

/* ------------------------------ one player ------------------------------ */

static void drift(struct ka_game *g, struct ka_kart *k, int cue, const struct arc_music *m, int32_t base)
{
    if (!k->drifts) { if (cue && fk_abs(k->steer) > 180 && k->v > base * 45 / 100 && !k->off) { k->drifts = k->steer > 0 ? 2 : 1; k->drift = 0; } return; }
    if (cue && k->v > base * 35 / 100 && k->spin <= 0) {
        int with = k->drifts == 2 ? k->steer : -k->steer;
        k->drift = (int16_t)fk_clamp(k->drift + 1000 * ARC_STEP_MS / ka_tune.drift * (with > 100 ? 100 : 45) / 100, 0, 1000); return;
    }
    if (k->drift >= 300 && k->spin <= 0) { int beat = fk_off_beat(&g->ear, m) <= 95; push_on(k, k->drift * (beat ? 14 : 8) / 10); say(k, beat ? KS_BEAT : KS_DRIFT); }
    k->drifts = 0; k->drift = 0;
}

static void drive(struct ka_game *g, struct ka_kart *k, const struct arc_input *in, const struct arc_music *m)
{
    int32_t i = k->z / KA_SEG, base = ka_full(g), pull, half, share, want, back = ka_tune.centre, gap = 0, most = 0, cue = in->held & ARC_CUE, slope, n; const struct ka_seg *s = ka_at(g, i);
    /* the wheel */
    k->steer = fk_clamp(k->steer + fk_clamp(in->jog, -2000, 2000) * 1000 / ka_tune.lock, -1000, 1000);
    if (in->held & ARC_TOUCH || k->drifts) back = ka_tune.hold;
    n = fk_abs(k->steer) * ARC_STEP_MS / back; k->steer = fk_near(k->steer, 0, n > 0 ? n : 1);
    if (in->down & ARC_PLAY) k->rocket |= 2;                              /* the gas is on, until CUE has stopped the kart */
    if (in->down & (ARC_PAD1 | ARC_PAD2)) use(g, k);
    pull = ka_gears(k, 0, 0, base);
    drift(g, k, cue && !k->done, m, base);
    /* how fast it may be */
    if (!g->song) { for (int j = 0; j < g->karts; j++) if (g->k[j].z > most && !g->k[j].done) most = g->k[j].z; gap = fk_clamp(most - k->z - 10000, 0, 70000); want = base + base / 100 * ka_tune.help * (gap / 1000) / 70; }
    else { gap = k->z - g->s.now_z; want = base + base / 1000 * fk_clamp(-gap / 450, -130, 130) + base / 40; }
    if (ka_slides(g, (int)(k - g->k))) want = ka_pace(want, in->tempo);
    if (k->off) want = want * ka_tune.grass / 100;
    if (k->slow > 0) want = want * 62 / 100;
    if (k->drifts) want = want * 95 / 100; else want = want / 1000 * (1000 - fk_abs(k->steer) * ka_tune.scrub / 1000);
    if (k->boost > 0) want = want * ka_tune.boost / 100;
    if (k->leech > 0) { const struct ka_kart *h = &g->k[k->host]; if (h->z < k->z || h->done) k->leech = 0; else if (h->v * 116 / 100 > want) want = h->v * 116 / 100; }
    for (int j = 0; j < g->players; j++) if (g->k[j].leech > 0 && &g->k[g->k[j].host] == k) want = want * 94 / 100;
    slope = ka_at(g, i + 1)->y - s->y; if (slope > -200 && slope < 200) want = want / 1000 * (1000 - slope * 2);
    if (k->done) { want = base * 6 / 10; k->steer = fk_near(k->steer, fk_clamp(-k->x / 4, -400, 400), 40); }
    else if (!(k->rocket & 2)) want = 0;
    if (k->spin > 0) want = base / 6;
    k->lit = cue && !k->done;
    if (cue && !k->drifts && !k->done) { k->v = fk_near(k->v, 0, base / (ka_tune.brake / ARC_STEP_MS)); if (k->v < base / 12) k->rocket &= 1; }
    else if (k->v < want) k->v = fk_near(k->v, want, (k->v * 4 < want * 3 ? base * 13 / 10 : base / 2) / (ka_tune.speed_up / ARC_STEP_MS) * (k->boost > 0 ? 3 : 1) * pull / 100);
    else k->v = fk_near(k->v, want, base / ((k->off || k->spin > 0 ? ka_tune.brake : ka_tune.roll / 2) / ARC_STEP_MS));
    /* where it goes: the wheel, and what the bend does to it */
    share = fk_clamp(k->v * 16 / (base / 100 + 1) / 10, 0, 100);
    want = k->spin > 0 ? 0 : k->steer * (640 + fk_abs(k->steer) * 36 / 100) / 1000 * (ka_tune.cross / 100) / 10 * share / 100;
    if (k->drifts && (k->steer > 0) == (k->drifts == 2)) want = want * 14 / 10;
    k->vx += (want - k->vx) * ARC_STEP_MS / ka_tune.grip;
    n = fk_clamp(k->v / (base / 100 + 1), 0, 130);
    k->x += k->vx / 100 - s->curve * (ka_tune.cross / 100) / 100 * 62 / 100 * n / 100 * n / 100 * ka_tune.push[g->level] / 100 * (k->drifts ? 60 : 100) / 100;
    k->head += s->curve * (k->v / 1000) / 40; half = s->half * 100; k->off = fk_abs(k->x) > half; if (fk_abs(k->x) > half + 3200) { k->x = k->x > 0 ? half + 3200 : -half - 3200; k->vx = 0; }
    k->z += k->v / 100 * (1000 + (k->off ? 0 : s->curve * (k->x / 100) / s->half * ka_tune.line / 100)) / 1000;               /* the inside of a bend is shorter */
    if (g->song && !k->done) { if (k->z < g->s.now_z - LEAD) { k->z = g->s.now_z - LEAD; if (k->v < base) k->v = base; if (!k->tow) say(k, KS_TOW); k->tow = 1; } else if (k->z > g->s.now_z - LEAD * 9 / 10) k->tow = 0; }
}

/* ------------------------------ the race ------------------------------ */

static int before(const struct ka_kart *a, const struct ka_kart *b)       /* a is ahead of b */
{
    if (a->done && b->done && a->done != b->done) return a->done < b->done;
    if (!a->done != !b->done) return a->done != 0;
    return a->z > b->z;
}
static void places(struct ka_game *g)
{
    int flip = g->flip;                                                   /* side by side to the mm: nobody is always first */
    for (int i = 0; i < g->karts; i++) {
        struct ka_kart *k = &g->k[i]; int p = 1, lap = g->song ? 1 : k->z / g->lap_len;
        for (int j = 0; j < g->karts; j++) if (j != i && (before(&g->k[j], k) || (!before(k, &g->k[j]) && (j ^ flip) < (i ^ flip)))) p++;
        if (k->who < KA_SYNC && !k->done && g->t > 4000 && p == 1 && k->place > 1) say(k, KS_LEAD);
        if (k->who >= KA_SYNC && k->place > p && p < g->karts && fk_below(&g->rng, 3) == 0) ka_speak(g, k, 0);
        if (lap != k->lap && lap == g->laps && !g->song) say(k, KS_LAST);
        k->place = (uint8_t)p; k->lap = (uint8_t)lap;
    }
}

static void line_up(struct ka_game *g, int32_t z)                         /* rivals in front, both players in the same row */
{
    static const uint8_t ROW[KA_WHO] = { 2, 2, 0, 1, 0, 1 }; int i = 0, side = g->rng >> 9 & 1 ? 2200 : -2200, own = g->flip ? 2200 : -2200;
    for (int w = 0; w < KA_WHO; w++) {
        if (w == 1 && g->players == 1) continue;
        struct ka_kart *k = &g->k[i++]; k->who = (uint8_t)w; k->z = z - 5000 - ROW[w] * 6000; k->x = w < 2 ? (w ? -own : own) : w == KA_MC || w == KA_LARRY ? side : -side;
        if (w == 0 && g->players == 1) k->x = 0;
        k->box = k->z / KA_SEG; k->place = (uint8_t)i; k->host = -1;
    }
    g->karts = (uint8_t)i;
}
static void begin(struct ka_game *g, int players, int level, uint32_t seed, int song)
{
    g->players = (uint8_t)(players == 2 ? 2 : 1); g->level = (uint8_t)fk_clamp(level & 15, 0, ARC_LEVELS - 1); g->rng = seed * 2654435761u + 77; g->song = (uint8_t)song; g->laps = LAPS[g->level]; g->top = ka_tune.top[g->level]; g->flip = (uint8_t)(g->rng >> 14 & 1);
    g->coat[0] = (uint8_t)(ka_coats / 10 - 1); g->coat[1] = (uint8_t)(ka_coats % 10 - 1); if (g->coat[0] >= KA_COATS) g->coat[0] = 0;
    while (g->coat[1] >= KA_COATS || g->coat[1] == g->coat[0]) g->coat[1] = (uint8_t)(g->coat[1] < KA_COATS - 1 ? g->coat[1] + 1 : 0);      /* never both the same */
    if (!song) { ka_lay_track(g, (int)(seed % KA_TRACKS)); line_up(g, g->lap_len); }
}
static void start(void *g, int players, int level, uint32_t seed) { begin(g, players, level, seed, 0); }
static void start_song(void *g, int players, int level, uint32_t seed) { begin(g, players, level, seed, 1); }
static void lay_song(struct ka_game *g, const struct arc_music *m) { memset(&g->s, 0, sizeof g->s); g->finish_z = 0; ka_song_start(g, m); line_up(g, g->s.now_z); }

/* The next colour; two players skip each other's. Alone, deck 2 takes another one if that was its */
static void repaint(struct ka_game *g, int p)
{
    do g->coat[p] = (uint8_t)((g->coat[p] + 1) % KA_COATS); while (g->players == 2 && g->coat[p] == g->coat[!p]);
    if (g->coat[p] == g->coat[!p]) g->coat[!p] = (uint8_t)((g->coat[p] + 1) % KA_COATS);
    __atomic_store_n(&ka_coats, (int16_t)((g->coat[0] + 1) * 10 + g->coat[1] + 1), __ATOMIC_RELEASE);
}
/* On the grid: the wheel or a pad chooses the track, CUE the car's colour, PLAY says ready. Two players: both, or one and some patience */
static void grid(struct ka_game *g, const struct arc_input in[2], const struct arc_music *m)
{
    int t = g->track, was = g->ready;
    if (g->song && !g->s.front) lay_song(g, m);                           /* the start is there to look at; on the one it is laid again */
    for (int p = 0; p < g->players; p++) {
        g->turn += fk_clamp(in[p].jog, -200, 200); if (in[p].down & ARC_PLAY) g->ready |= (uint8_t)(1 << p);
        if (in[p].down & ARC_CUE) repaint(g, p);
        for (int i = 0; i < KA_TRACKS; i++) if (in[p].down >> (2 + i) & 1) t = i;
    }
    if (g->turn > 90) { t = (t + 1) % KA_TRACKS; g->turn = 0; } else if (g->turn < -90) { t = (t + KA_TRACKS - 1) % KA_TRACKS; g->turn = 0; }
    if (t != g->track && !g->song && !g->ready) { ka_lay_track(g, t); line_up(g, g->lap_len); }
    if (g->ready && !was) g->t = 0;
    if (g->ready == (1 << g->players) - 1 || (g->ready && g->t > 8000)) { g->phase = KP_COUNT; g->t = 0; g->count = 0; }
}
/* 1 = go */
static int counts(struct ka_game *g, const struct arc_input in[2], const struct arc_music *m)
{
    int go = 0;
    for (int p = 0; p < g->players; p++) { if (in[p].down & ARC_PLAY) g->k[p].wait = 350; else if (g->k[p].wait > 0) g->k[p].wait = (int16_t)(g->k[p].wait - ARC_STEP_MS); }
    if (!g->song) { g->count = (uint8_t)fk_clamp(3 - g->t / COUNT_MS, 1, 3); go = g->t >= 3 * COUNT_MS; }
    else if (!g->count) {                                                 /* on the one; what comes before the start is already road */
        if (!g->ear.new_beat || m->beat_in_bar != 1) return 0;
        lay_song(g, m); g->count = 4;
    } else {
        ka_song_step(g, m); g->count = (uint8_t)fk_clamp(8 - (g->s.road >> 16), 1, 4); go = g->s.road >= 8 << 16;
        for (int i = 0; i < g->karts; i++) { g->k[i].v = g->s.speed; g->k[i].gear = KA_GEARS; g->k[i].z += g->s.speed / 100; }            /* a rolling start, all at the song's pace */
    }
    if (!go) return 0;
    for (int p = 0; p < g->players; p++) { struct ka_kart *k = &g->k[p]; k->rocket |= 2; if (k->wait > 0) { k->rocket |= 1; push_on(k, 900); say(k, KS_ROCKET); } k->wait = 0; }
    for (int i = g->players; i < g->karts; i += 2) ka_speak(g, &g->k[i], 0);
    return 1;
}

static int step(void *v, const struct arc_input in[2], const struct arc_music *m)
{
    struct ka_game *g = v; int racing = 0, any = 0, part = g->s.part, next = g->s.next; int32_t end;
    fk_hear(&g->ear, m); g->t += ARC_STEP_MS;
    for (int p = 0; p < 2; p++) { g->tempo_t[p] = (int16_t)(in[p].tempo != g->tempo[p] ? 0 : fk_clamp(g->tempo_t[p] + ARC_STEP_MS, 0, 30000)); g->tempo[p] = in[p].tempo; g->tempo_is[p] = in[p].tempo_is; }
    if (g->phase == KP_GRID) { grid(g, in, m); return ARC_RUNS; }
    if (g->phase == KP_COUNT) { if (counts(g, in, m)) { g->phase = KP_RACE; g->t = 0; } return ARC_RUNS; }
    if (g->song) {
        ka_song_step(g, m);
        if (g->s.part == KR_DROP && part != KR_DROP) for (int i = 0; i < g->karts; i++) { push_on(&g->k[i], 1700); say(&g->k[i], KS_DROP); }
        else if (g->s.next != next && g->s.next != g->s.part) for (int i = 0; i < g->players; i++) if (g->s.next == KR_BREAK || g->s.next == KR_BUILD) say(&g->k[i], g->s.next == KR_BREAK ? KS_BREAK : KS_BUILD);
    }
    end = ends_at(g);
    for (int i = 0; i < g->karts; i++) {
        struct ka_kart *k = &g->k[i];
        if (i < g->players) drive(g, k, &in[i], m); else { ka_rival(g, k, m); if (k->item && k->item_t > 1500 + (k->who * 700)) use(g, k); }
        if (g->song && k->z >= g->s.front * KA_SEG) { k->z = g->s.front * KA_SEG - 1; k->v = 0; }         /* the song lays the road: who is far ahead of a song that slows down or stops waits at its end */
        touch(g, k);
        k->boost = (int16_t)fk_near(k->boost, 0, ARC_STEP_MS); k->spin = (int16_t)fk_near(k->spin, 0, ARC_STEP_MS); k->slow = (int16_t)fk_near(k->slow, 0, ARC_STEP_MS); k->leech = (int16_t)fk_near(k->leech, 0, ARC_STEP_MS);
        k->item_t = (int16_t)fk_clamp(k->item_t + ARC_STEP_MS, 0, 30000); k->say_t = (int16_t)fk_clamp(k->say_t + ARC_STEP_MS, 0, 30000); if (k->say_t > 1700) k->say = KS_NONE;
        if (k->who >= KA_SYNC && k->say_t > 2600) k->said = 0;
        if (k->echo && g->ear.new_beat) { k->echo--; push_on(k, 180 + k->echo * 130); }                    /* each one a little quieter */
        if (end && k->z >= end && !k->done) k->done = g->t;
    }
    bumps(g); mats(g); places(g);
    for (int i = 0; i < g->karts; i++) { if (g->k[i].done) any |= i < g->players ? 1 : 2; else racing |= i < g->players ? 1 : 2; }
    if (!(racing & 1)) return ++g->done >= 150 ? ARC_OVER : ARC_RUNS;     /* all players are in: a moment to see it */
    if (any & 1 || !(racing & 2)) { g->late += ARC_STEP_MS; if (g->late > 20000) return ARC_OVER; }
    return ARC_RUNS;
}

static void result(const void *v, struct arc_result *r)
{
    static const char *const LINE[7] = { "", "First. Somebody carry the trophy.", "Second. The first mix nobody remembers.", "Third. There is a sticker for that.", "Fourth. The view was lovely.", "Fifth. You were on the guest list.", "Sixth. Traffic, you know." };
    const struct ka_game *g = v; int a = g->k[0].place, b = g->players == 2 ? g->k[1].place : 7;
    r->record = g->song ? 0 : g->track;        /* a best time for each track; to a song the place counts, since every song has its own length */
    for (int p = 0; p < 2; p++) r->score[p] = p >= g->players || !g->k[p].done ? 0 : g->song ? g->k[p].place : g->k[p].done;       /* 0: never came in */
    r->winner = (int8_t)(g->players == 2 ? b < a : -1); r->stars = (uint8_t)(g->players == 2 || a > 3 ? 0 : 4 - a);
    r->line = LINE[fk_clamp(g->players == 2 && b < a ? b : a, 0, 6)];
}

#define SAYS { "They brake for butterflies.", "They have done this before.", "They sleep in their karts." }
#define KEYS "JOG steer   TEMPO down is faster   CUE brake, drift   PAD 1 use"
#define SONG_KEYS "JOG steer   CUE brake, drift   PAD 1 use   The song sets the speed"
const struct arc_game arc_kart = {
    "kart", "RACERR", "It drives by itself. Steer with the jog, drift with CUE.", sizeof(struct ka_game), 1, start, step, kart_draw, result,
    .says = SAYS, .keys = KEYS, .level2 = 1, .song = ARC_SONG_ANY, .slider = 1, .less_is_better = 1, .kind = "QUICK RACE", .other = &arc_kart_song, .summary = kart_summary, .cover = kart_cover, .tint = 0xff5a3c };
const struct arc_game arc_kart_song = {
    "kart-song", "RACERR", "Race to a song: the road is the music.", sizeof(struct ka_game), 1, start_song, step, kart_draw, result,
    .says = SAYS, .keys = SONG_KEYS, .level2 = 1, .song = ARC_SONG_MUST, .slider = 1, .less_is_better = 1, .kind = "SONG RACE", .other = &arc_kart, .summary = kart_summary, .cover = kart_cover, .tint = 0xff5a3c };
