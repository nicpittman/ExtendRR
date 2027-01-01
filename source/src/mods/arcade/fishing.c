/* fishing.c -- ExtendRR: RR Arcade, FISHRR: the rules. fishing_draw.c shows them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   PLAY held, let go   cast: the longer, the further. Let go on the beat and nothing in the water hears it
 *   pads                bait
 *   a hand on the wheel holds the bait at its depth; turning back or CUE lets it sink, turning winds it in,
 *                       to and fro (a scratch) makes fish curious
 *   PLAY at a bite      hooks the fish; on the beat it is tired before it starts
 *   wheel               winds the fish in. Speed and the fish's pull together are the tension of the line.
 *                       It shows when it is about to run; the run starts on the beat. Wind between the runs
 *   CUE                 lets line out
 *
 * Depth is frequency: hats at the surface, the sub at the bottom, 9 octaves of water.
 * The song decides: its tempo is the water, its key brings some of the rare fish, breakdowns and drops bring
 * others, after a drop everything is hungry, and nothing bites but on the beat, each kind on its own part of the bar.
 */
#define FK_SMALL
#include "fishing.h"
#include <string.h>

#define PX(v) ((v) * 256)
#define CARD_MS 2200
#define SAY_MS 1600
static const int16_t BITE_MS[ARC_LEVELS] = { 1000, 700, 460 }, GRACE_MS[ARC_LEVELS] = { 560, 420, 280 };

static void say(struct fi_angler *a, int what) { a->say = (uint8_t)what; a->say_t = 0; }
static void phase(struct fi_angler *a, int to) { a->phase = (uint8_t)to; a->t = 0; }

int32_t fi_dist(const struct fi_game *g, const struct fi_fish *f, int p)
{
    int32_t dx = f->x / 256 - g->a[p].tip, dy = f->y / 256 - FI_TIP_Y;
    return fk_root((uint32_t)(dx * dx + dy * dy));
}

static int32_t octaves(uint32_t v) { int n = 31 - __builtin_clz(v | 1); return n * 256 + (int32_t)(v << (31 - n) >> 23 & 255); }              /* log2 x 256, good to a pixel here */
int32_t fi_depth(uint32_t hz10) { return fk_clamp(PX(FI_TOP + 2) + (octaves(160000) - octaves(hz10)) * (140 * 256 / 58) / 40, PX(FI_TOP + 8), PX(FI_BED - 4)); }
uint32_t fi_hz10(int kind, uint32_t grams)
{
    const struct fi_kind *k = &fi_kinds[kind];
    return k->flags & FF_TUNED ? k->hz10 : k->hz10 / 100 * (uint32_t)(118 - fk_clamp((int32_t)(grams / 10) - k->small, 0, k->big - k->small) * 36 / (k->big - k->small + 1));
}
char *fi_hz(char *o, uint32_t v)
{
    char t[12]; int n = 0, k = v >= 10000, one = k || v < 1000;
    if (k) v /= 1000;
    if (one) { t[n++] = (char)('0' + v % 10); t[n++] = '.'; }
    v /= 10;
    do t[n++] = (char)('0' + v % 10), v /= 10; while (v && n < 7);
    while (n) *o++ = t[--n];
    memcpy(o, k ? " kHz" : " Hz", k ? 5 : 4); return o + (k ? 4 : 3);
}
char *fi_weight(char *o, uint32_t grams)
{
    char t[12]; int n = 0, kg = grams >= 1000; uint32_t v = kg ? grams / 100 : grams;
    if (kg) { t[n++] = (char)('0' + v % 10); t[n++] = '.'; v /= 10; }
    do t[n++] = (char)('0' + v % 10), v /= 10; while (v && n < 7);
    while (n) *o++ = t[--n];
    memcpy(o, kg ? " kg" : " g", kg ? 4 : 3); return o + (kg ? 3 : 2);
}

/* ------------------------------ the fish ------------------------------ */

static void put(struct fi_game *g, struct fi_fish *f, int kind)
{
    const struct fi_kind *k = &fi_kinds[kind];
    int a = fk_below(&g->rng, 1000), b = fk_below(&g->rng, 1000), left = fk_below(&g->rng, 2);
    memset(f, 0, sizeof *f);
    f->kind = (uint8_t)kind; f->mode = FM_SWIM; f->mate = -1; f->want = 2; f->stamina = 1000; f->tries = k->tries; f->seed = (uint16_t)fk_rnd(&g->rng);
    f->grams = (k->small + (uint32_t)(k->big - k->small) * (uint32_t)(a * b / 1000) / 1000) * 10;          /* two throws: big ones are rare */
    if (kind == FK_WOBBLE && g->players == 2) f->grams = f->grams / 6;                                     /* touring size: a round must stay open */
    f->face = left ? 1 : -1; f->x = PX(left ? FI_LEFT - 20 : FI_RIGHT + 20);
    if (k->flags & (FF_BED | FF_JUNK) || !g->bars_all) f->x = PX(FI_LEFT + 60 + fk_below(&g->rng, FI_RIGHT - FI_LEFT - 120));
    f->lane = f->y = fi_depth(fi_hz10(kind, f->grams)) - (kind == FK_WOBBLE ? PX(14) : 0);
    f->vx = (int16_t)(f->face * k->speed);
}
static struct fi_fish *room(struct fi_game *g) { for (int i = 0; i < FI_FISH; i++) if (!g->f[i].mode) return &g->f[i]; return 0; }

/* The rare kinds that a key brings: two of the twelve hours each, and one that all minor or all major keys do */
static int key_likes(int key, int kind)
{
    static const uint8_t BY_KEY[12] = { FK_DETUNA, FK_CARP, FK_COD, FK_SWORD, FK_RAY, FK_DUBPLATE, FK_DRUM, FK_DETUNA, FK_CARP, FK_SWORD, FK_RAY, FK_DRUM };
    if (!key || key > 24) return 0;
    return BY_KEY[(key - 1) / 2] == kind || (key & 1 ? FK_COD : FK_CARP) == kind;
}
static void stock(struct fi_game *g)
{
    int w[FK_KINDS], all = 0, junk = 0, n = 0, breakdown = g->ear.quiet >= 4, party = g->ear.after < 32; struct fi_fish *f;
    for (int i = 0; i < FI_FISH; i++) if (g->f[i].mode && !g->f[i].fake) { n++; junk += !!(fi_kinds[g->f[i].kind].flags & FF_JUNK); }
    if (n >= 11 || !(f = room(g))) return;
    for (int i = 0; i < FK_KINDS; i++) {
        const struct fi_kind *k = &fi_kinds[i]; int c = k->common * 4;
        if (!(k->water >> g->water & 1) || g->used[i] || (k->flags & FF_JUNK && junk)) c = 0;
        if (k->flags & FF_RARE) c = key_likes(g->key, i) ? c * 4 : c;
        if (k->flags & FF_QUIET) c = breakdown ? c * 5 : c / 4;
        if (k->flags & FF_DROP) c = party ? c * 5 : c / 4;
        w[i] = c; all += c;
    }
    if (!all) return;
    int pick = fk_below(&g->rng, all), i = 0;
    while (pick >= w[i]) pick -= w[i++];
    put(g, f, i);
    if (fi_kinds[i].flags & FF_ONCE) g->used[i] = 1;
    if (i == FK_DRUM) {
        struct fi_fish *b = room(g);
        if (!b) { f->mode = FM_NONE; return; }
        put(g, b, FK_BASS); b->x = f->x - PX(14) * f->face; b->lane = b->y = f->y + PX(14); b->face = f->face; b->vx = f->vx;
        f->mate = (int8_t)(b - g->f); b->mate = (int8_t)(f - g->f);
    }
}
static void leave(struct fi_fish *f)
{
    if (f->mode) { f->mode = FM_FLEE; f->t = 0; f->hooks = 0; f->want = 2; }
}
static void unwant(struct fi_game *g, int p)                              /* the bait is gone: whoever came for it turns away */
{
    for (int i = 0; i < FI_FISH; i++) {
        struct fi_fish *f = &g->f[i];
        if (f->want != p || f->hooks) continue;
        if (f->fake) f->mode = FM_NONE; else if (f->kind == FK_WOBBLE) { f->mode = FM_SWIM; f->want = 2; f->t = 0; } else leave(f);
    }
}

int fi_way(const struct fi_game *g, const struct arc_music *m, const struct fi_fish *f, int32_t reel)
{
    int q = m->beat_q8 & 255, bar = (m->beat_in_bar - 1) & 3, at = bar * 256 + q, s;
    (void)g;
    switch (fi_kinds[f->kind].way) {
    case FW_KICK:   return 1750 - q * 5;
    case FW_DUCK:   return 240 + q * 6;
    case FW_CLIP:   return bar & 1 ? 1750 : 260;
    case FW_ACID:   return 560 + at * 3 / 4 + fk_sin(at * (at > 512 ? 16 : 8)) * at / 2600;
    case FW_SYNC:   return 420 + fk_clamp(reel, 0, 3000) / 2;
    case FW_PAIR:   return (f->kind == FK_DRUM) == !(bar & 1) ? 1500 - q * 3 : 640;
    case FW_WOBBLE: s = f->kind == FK_DETUNA ? 1 : f->stamina > 660 ? 1 : f->stamina > 330 ? 2 : 4; return 1024 + fk_sin(at * s) * 3 / 4;
    case FW_STEADY: return 1024;
    case FW_HALF:   return bar & 1 ? 620 : 1700 - q * 2;
    case FW_TICK:   return (q >> 5) & 1 ? 1400 : 700;
    case FW_ECHO:   return 420 + (1500 >> bar) * (256 - q) / 256;
    case FW_LOOP:   return 1024 + fk_sin(at + f->seed);
    case FW_BREAK:  return FI_AMEN >> (at / 64) & 1 ? 1700 : 520;
    case FW_RAVE:   return 500 + m->level * 5;
    case FW_DEAD:   return 1024;
    default:        return 1024 + fk_sin(at * 2 + f->seed) / 4;
    }
}

/* A fish that no line holds */
static void swim(struct fi_game *g, struct fi_fish *f)
{
    const struct fi_kind *k = &fi_kinds[f->kind];
    int32_t aim_x = f->face * k->speed, aim_y = (f->lane - f->y) / 256;
    f->t = (uint16_t)fk_clamp(f->t + ARC_STEP_MS, 0, 60000);
    if (f->seen < 252) f->seen = (uint8_t)(f->seen + 4);
    if (k->flags & FF_JUNK && f->mode == FM_SWIM && f->t > 40000) {        /* nobody wants it: something else drifts by, and this one may come again */
        f->seen = (uint8_t)(f->seen > 8 ? f->seen - 8 : 0);
        if (!f->seen) { f->mode = FM_NONE; g->used[f->kind] = 0; return; }
    }
    if (f->mode == FM_COME || f->mode == FM_NIBBLE || f->mode == FM_BITE) {
        const struct fi_angler *a = &g->a[f->want & 1]; int32_t dx = a->x - f->x, dy = a->y - f->y, d;
        dx -= f->face * PX(f->fake ? 10 + f->fake * 5 : 7);
        if (f->mode != FM_COME) { aim_x = dx / 40; aim_y = dy / 40; }
        else {
            d = fk_root((uint32_t)(dx / 256 * (dx / 256) + dy / 256 * (dy / 256)));
            if (fk_abs(dx) > PX(12)) f->face = dx > 0 ? 1 : -1;
            if (d < 4) { f->mode = FM_NIBBLE; f->t = 0; } else { int v = 22 + k->speed; aim_x = dx / 256 * v / d; aim_y = dy / 256 * v / d; }
            if (f->mode == FM_COME && f->t > 9000) leave(f);
        }
    } else if (f->mode == FM_FLEE) {
        aim_x = f->face * 130; aim_y = 0;
        if (f->t > 3500 || f->x < PX(FI_LEFT - 30) || f->x > PX(FI_RIGHT + 30)) { f->mode = FM_NONE; if (f->mate >= 0) g->f[f->mate].mate = -1; return; }
    } else {
        if (k->way == FW_LOOP) { int at = (int)(g->ear.beats & 3) * 256 + g->ear.slot % 4 * 64; aim_x = fk_sin(at + f->seed) / 24; aim_y += fk_sin(at + f->seed + 256) / 40; f->face = aim_x >= 0 ? 1 : -1; }
        else {
            if (k->way == FW_HALF && g->ear.beats & 1) aim_x /= 3;
            if (k->way == FW_DUCK) aim_y += g->ear.slot % 4 == 0 ? 34 : -6;
            if (f->x < PX(FI_LEFT + (g->players == 2 ? 40 : 14)) && f->face < 0) f->face = 1;                         /* the strip with the depth marks stays free */
            if (f->x > PX(FI_RIGHT - 40) && f->face > 0) f->face = -1;
        }
        if (f->mate >= 0 && f->kind == FK_BASS) { const struct fi_fish *d = &g->f[f->mate]; aim_x = (d->x - PX(14) * d->face - f->x) / 100; aim_y = (d->y + PX(14) - f->y) / 100; f->face = d->face; }
        aim_y += fk_sin((int32_t)(f->t + f->seed) / 3) / 200;
    }
    f->vx = (int16_t)(f->vx + (aim_x - f->vx) / 8 + fk_clamp(aim_x - f->vx, -1, 1)); f->vy = (int16_t)(f->vy + (aim_y - f->vy) / 8 + fk_clamp(aim_y - f->vy, -1, 1));
    f->x += f->vx * 256 / 100; f->y = fk_clamp(f->y + f->vy * 256 / 100, PX(FI_TOP + 5), PX(FI_BED - 1));
}

/* Once a beat: who wants the bait of player p */
static void tempt(struct fi_game *g, int p)
{
    struct fi_angler *a = &g->a[p]; int best = -1, best_v = 0;
    for (int i = 0; i < FI_FISH; i++) if (g->f[i].mode > FM_SWIM && g->f[i].mode < FM_HOOKED && g->f[i].want == p) return;
    for (int i = 0; i < FI_FISH; i++) {
        struct fi_fish *f = &g->f[i]; const struct fi_kind *k = &fi_kinds[f->kind];
        if (f->mode != FM_SWIM || f->t < 400) continue;
        int dx = fk_abs(a->x - f->x) / 256, dy = fk_abs(a->y - f->y) / 256, far = f->kind == FK_WOBBLE ? 190 : 100, v;
        if (dx > far || dy > (f->kind == FK_WOBBLE ? 90 : 36)) continue;
        v = k->bait[a->bait] * (g->ear.after < 16 ? 2 : 1) * (240 - dx - dy) / 240 * (1000 + a->scratch * 2) / 1000 * (g->level == ARC_EASY ? 6 : g->level == ARC_NORMAL ? 5 : 4) / 5;
        if (v > fk_below(&g->rng, 100) && v > best_v) { best = i; best_v = v; }
    }
    if (best < 0) return;
    struct fi_fish *f = &g->f[best];
    f->mode = FM_COME; f->want = (uint8_t)p; f->t = 0; f->tries = fi_kinds[f->kind].tries;
    if (f->mate >= 0) { struct fi_fish *b = &g->f[f->mate]; b->mode = FM_COME; b->want = (uint8_t)p; b->t = 0; b->tries = f->tries; }
    if (fi_kinds[f->kind].flags & FF_REVERB)
        for (int i = 1; i < 4; i++) { struct fi_fish *r = room(g); if (!r) break; *r = *f; r->fake = (uint8_t)i; r->seen = (uint8_t)(200 - i * 45); r->x -= PX(9 * i) * f->face; r->tries = 1; }
}

/* ------------------------------ the anglers ------------------------------ */

static void lost(struct fi_game *g, struct fi_angler *a, int why)
{
    if (a->fish >= 0) {
        struct fi_fish *f = &g->f[a->fish]; int p = (int)(a - g->a);
        f->hooks &= (uint8_t)~(1 << p);
        if (f->mate >= 0) g->f[f->mate].hooks = f->hooks;
        if (!f->hooks) {
            if (f->kind == FK_WOBBLE) { f->mode = FM_SWIM; f->want = 2; f->t = 0; f->stamina = (int16_t)fk_clamp(f->stamina + 350, 0, 1000); g->legend_lost++; }     /* it does not run. It waits */
            else { leave(f); if (f->mate >= 0) leave(&g->f[f->mate]); }
        } else say(&g->a[!p], FS_TUG);
    }
    a->fish = -1; a->streak = 0; a->tension = 0; say(a, why); phase(a, FA_LOST);
}
static void enter(struct fi_game *g, struct fi_angler *a, int kind, uint32_t grams)
{
    struct fi_book *b = &g->book[kind]; uint32_t t = grams / 10; int first = !b->n;
    a->card_new |= first; a->card_best |= !first && t > b->best;
    if (b->n < 0xffff) b->n++;
    if (t > b->best) b->best = (uint16_t)t;
    if (first && !(fi_kinds[kind].flags & FF_JUNK)) g->kinds++;
    a->grams += (int32_t)grams; a->card_grams += grams;
}
static void land(struct fi_game *g, int p)
{
    struct fi_angler *a = &g->a[p]; struct fi_fish *f = &g->f[a->fish]; int junk = fi_kinds[f->kind].flags & FF_JUNK;
    a->card = f->kind; a->card_pair = f->mate >= 0; a->card_grams = 0; a->card_new = a->card_best = 0;
    enter(g, a, f->kind, f->grams); a->card_hz10 = f->mate >= 0 ? fi_hz10(g->f[f->mate].kind, g->f[f->mate].grams) : fi_hz10(f->kind, f->grams);
    if (f->mate >= 0) { enter(g, a, g->f[f->mate].kind, g->f[f->mate].grams); g->f[f->mate].mode = FM_NONE; }
    if (a->card_grams > a->best) a->best = a->card_grams;
    if (!junk) { a->landed++; a->streak++; }
    if (f->kind == FK_WOBBLE) g->legend = 3;
    if (f->hooks == 3) { struct fi_angler *o = &g->a[!p]; o->fish = -1; o->tension = 0; say(o, FS_TUG_LOST); phase(o, FA_LOST); }
    f->mode = FM_NONE; a->fish = -1; a->tension = 0; say(a, junk ? FS_NONE : FS_MIX); phase(a, FA_CARD);
}
static void hook(struct fi_game *g, int p, struct fi_fish *f, int on_beat)
{
    struct fi_angler *a = &g->a[p]; int stolen = f->hooks != 0;
    if (f->fake) { say(a, FS_REVERB); unwant(g, p); a->streak = 0; phase(a, FA_LOST); return; }             /* it was only the echo; the real one leaves too */
    if (!stolen) { f->stamina = on_beat ? 700 : 1000; f->t = 0; f->warn = f->run = 0; }
    f->mode = FM_HOOKED; f->hooks |= (uint8_t)(1 << p); f->want = (uint8_t)p; a->fish = (int8_t)(f - g->f);
    if (f->mate >= 0) { g->f[f->mate].mode = FM_HOOKED; g->f[f->mate].hooks = f->hooks; }
    if (stolen) { say(a, FS_TUG); say(&g->a[!p], FS_THEFT); } else say(a, on_beat ? FS_BEAT : FS_HOOK);
    unwant(g, p); a->beat_hook = (uint8_t)on_beat; a->tension = 420; a->over = a->slack = 0; a->pocket = 0; phase(a, FA_FIGHT);
}
/* The end of a wait: nothing on the hook, the bait is back in the boat */
static void home(struct fi_game *g, int p) { unwant(g, p); phase(&g->a[p], FA_READY); }

static void waits(struct fi_game *g, int p, const struct arc_input *in, const struct arc_music *m)
{
    struct fi_angler *a = &g->a[p]; struct fi_fish *f = 0, *near = 0; int sink = 15, bed = PX(FI_BED - 3), busy = 0;
    for (int i = 0; i < FI_FISH; i++) {
        struct fi_fish *o = &g->f[i];
        if (!o->mode) continue;
        if (o->want == p && !o->hooks && (o->mode == FM_NIBBLE || o->mode == FM_BITE)) { busy = 1; if (o->mode == FM_BITE && (!f || f->fake)) f = o; }
        if (o->hooks && !(o->hooks >> p & 1) && fk_abs(o->x - a->x) < PX(17) && fk_abs(o->y - a->y) < PX(17)) near = o;
    }
    if (f && f->kind == FK_BASS && f->mate >= 0) f = &g->f[f->mate];
    if (near && near->kind == FK_BASS && near->mate >= 0) near = &g->f[near->mate];
    for (int i = 0; i < FI_BAITS; i++) if (in->down >> (2 + i) & 1 && a->bait != i) { a->bait = (uint8_t)i; if (busy) { unwant(g, p); f = 0; busy = 0; } }
    if (in->held & ARC_CUE) sink = 70; else if (a->reel < -256) sink = 15 - a->reel / 24; else if (in->held & ARC_TOUCH || busy) sink = 0;
    a->y = fk_clamp(a->y + sink * 256 / 100, PX(FI_TOP + 2), bed);
    if (a->reel > 300 && !busy) {                                         /* winding in: towards the rod, and up */
        int32_t dx = a->tip - a->x / 256, dy = FI_TIP_Y - a->y / 256, d = fk_root((uint32_t)(dx * dx + dy * dy)) + 1, v = a->reel * 16;
        a->x += dx * v / d / 100; a->y += dy * v / d / 100;
        if (a->y < PX(FI_TOP + 2)) { a->y = PX(FI_TOP + 2); if (fk_abs(a->x - PX(a->tip)) < PX(8)) { home(g, p); return; } }
    }
    if (in->jog && (in->jog > 0) != (a->last_jog > 0)) { if (a->last_jog && (in->jog > 1 || in->jog < -1)) { a->scratch = (int16_t)fk_clamp(a->scratch + 130, 0, 1000); if (a->scratch > 500 && a->say != FS_SCRATCH) say(a, FS_SCRATCH); } a->last_jog = in->jog > 0 ? 1 : -1; }
    if (g->ear.new_beat && !(g->eyes_t < 0 && fk_abs(g->eyes_x - a->x) < PX(30))) tempt(g, p);
    if (f && a->phase == FA_WAIT) phase(a, FA_BITE);
    if (!f && a->phase == FA_BITE) phase(a, FA_WAIT);
    if (in->down & ARC_PLAY || (g->level == ARC_EASY && f && a->reel > 1100 && f->t > 60)) {
        int beat = in->down & ARC_PLAY && fk_off_beat(&g->ear, m) <= 70;
        if (f) hook(g, p, f, beat);
        else if (near) hook(g, p, near, beat);
        else if (busy) { say(a, FS_EARLY); unwant(g, p); }
        else if (a->t > 400) { say(a, FS_EMPTY); home(g, p); }             /* nobody there: straight back for a new cast */
    }
}

static void fight(struct fi_game *g, int p, const struct arc_input *in, const struct arc_music *m)
{
    struct fi_angler *a = &g->a[p]; struct fi_fish *f = &g->f[a->fish]; const struct fi_kind *k = &fi_kinds[f->kind];
    int tug = f->hooks == 3, out = in->held & ARC_CUE, r = fk_clamp(a->reel, -1500, 3000), other = tug ? fk_clamp(g->a[!p].reel, 0, 2600) : 0, want, v, d;
    int heavy = 90 + (int)fk_clamp((int32_t)(f->grams / 10 - k->small) * 40 / (k->big - k->small + 1), 0, 40);              /* a big one of its kind pulls more: 90 .. 130 % */
    int pull = k->pull * 10 * heavy / 100 * fi_way(g, m, f, r) / 1024 * (350 + f->stamina * 65 / 100) / 1000 * (g->level == ARC_EASY ? 90 : g->level == ARC_NORMAL ? 100 : 114) / 100;
    if (f->mate >= 0) pull = pull * 5 / 4;
    if (g->ear.new_beat && (!tug || p == 0) && k->way != FW_DEAD) {       /* the stronger and the fresher, the more often */
        if (f->run) f->run--;
        if (f->warn) { f->warn = 0; f->run = (uint8_t)(1 + fk_below(&g->rng, 2)); }
        else if (!f->run && fk_below(&g->rng, 1000) < (k->pull - 14) * (3 + g->level) * (260 + f->stamina) / 400) f->warn = 1;
    }
    if (f->run) pull = pull * 9 / 4;
    d = fi_dist(g, f, p);
    want = out ? pull / 7 : pull * 62 / 100 + r * 78 / 256 + other * 26 / 256;
    if (r < 0 && !out) want = pull * 4 / 10;
    if (d > 330) want += 260;                                             /* the end of the line */
    a->tension = (int16_t)fk_clamp(a->tension + (want - a->tension) / 13 + fk_clamp(want - a->tension, -1, 1), 0, 1300);
    a->over = (int16_t)fk_clamp(a->over + (a->tension > 1000 ? ARC_STEP_MS : -ARC_STEP_MS * 2), 0, 2000);
    a->slack = (int16_t)fk_clamp(a->slack + (a->tension < 90 ? ARC_STEP_MS : -ARC_STEP_MS * 3), 0, 9000);
    a->pocket = a->tension >= 420 && a->tension <= 860;
    f->stamina = (int16_t)fk_clamp(f->stamina - ((a->pocket ? 16 : a->tension > 860 ? 13 : 4) * 1000 / k->stamina + fk_below(&g->rng, 1000)) / 1000, 0, 1000);
    if (a->over > GRACE_MS[g->level]) { lost(g, a, FS_SNAP); return; }
    if (a->slack > 2800) { lost(g, a, FS_SLACK); return; }
    /* along the line: wound in, or pulled out. Pixels a second, each player's share */
    v = out ? -(pull / 10 + 10) : r * 16 / 256 - pull * 8 / 100;
    if (tug) v = v * 3 / 4;
    if (d > 335 && v < 0) v = 0;
    f->x += (a->tip - f->x / 256) * v * 256 / 100 / (d + 1); f->y += (FI_TIP_Y - f->y / 256) * v * 256 / 100 / (d + 1);
    if (!tug || p == 0) {                                                 /* and across it, its own idea */
        int s = fk_sin((int32_t)(f->t / 2 + f->seed)) * (200 + f->stamina) / 1000;
        f->t = (uint16_t)(f->t + ARC_STEP_MS); f->y += s * 38 / 1024 * 256 / 100; f->x += fk_sin((int32_t)(f->t / 3 + f->seed)) * 16 / 1024 * 256 / 100;
        f->face = f->x / 256 > a->tip ? (f->stamina > 300 ? 1 : -1) : (f->stamina > 300 ? -1 : 1);
    }
    f->x = fk_clamp(f->x, PX(FI_LEFT), PX(FI_RIGHT)); f->y = fk_clamp(f->y, PX(FI_TOP + 6), PX(FI_BED - 1));
    if (f->mate >= 0) { struct fi_fish *b = &g->f[f->mate]; b->x += (f->x + PX(12) * f->face - b->x) / 12; b->y = fk_clamp(b->y + (f->y + PX(12) - b->y) / 12, PX(FI_TOP + 6), PX(FI_BED - 1)); b->face = f->face; b->hooks = f->hooks; }
    a->x = f->x; a->y = f->y;
    if (fi_dist(g, f, p) < 68) land(g, p);
}

static void fly(struct fi_game *g, struct fi_angler *a)
{
    int32_t k = a->t / ARC_STEP_MS;
    a->x += a->vx; a->y = PX(FI_TIP_Y) + PX(FI_TOP + 2 - FI_TIP_Y) * k / 50 - PX(26) * k * (50 - k) / 625;
    if (a->t < 500) return;
    a->y = PX(FI_TOP + 2); a->scratch = 0; a->last_jog = 0;
    if (!a->vy) for (int i = 0; i < FI_FISH; i++) {                       /* a splash off the beat frightens what is near */
        struct fi_fish *f = &g->f[i];
        if (f->mode == FM_SWIM && f->kind != FK_WOBBLE && !(fi_kinds[f->kind].flags & FF_JUNK) && fk_abs(f->x - a->x) < PX(26) && f->y < PX(FI_TOP + 60)) { leave(f); if (f->mate >= 0) leave(&g->f[f->mate]); }
    }
    a->vx = a->vy = 0; phase(a, FA_WAIT);
}

static void angler(struct fi_game *g, int p, const struct arc_input *in, const struct arc_music *m)
{
    struct fi_angler *a = &g->a[p]; int32_t to;
    a->t = (int16_t)fk_clamp(a->t + ARC_STEP_MS, 0, 30000); a->say_t = (int16_t)fk_clamp(a->say_t + ARC_STEP_MS, 0, 30000);
    if (a->say_t > SAY_MS) a->say = FS_NONE;
    a->reel += (fk_clamp(in->jog, -40, 40) * 256 - a->reel) / 9;
    a->scratch = (int16_t)(a->scratch > 2 ? a->scratch - 2 : 0);
    switch (a->phase) {
    case FA_READY:
        for (int i = 0; i < FI_BAITS; i++) if (in->down >> (2 + i) & 1) a->bait = (uint8_t)i;
        if (g->phase != FP_FISH) { phase(a, FA_DONE); break; }
        if (in->down & ARC_PLAY) { a->power = 0; phase(a, FA_POWER); }
        break;
    case FA_POWER:
        a->power = (int16_t)fk_clamp(a->power + 8, 0, 1000);
        if (in->held & ARC_PLAY && !(in->up & ARC_PLAY)) break;
        to = PX(fk_clamp(a->tip + a->dir * (24 + a->power * 27 / 100), FI_LEFT + 6, FI_RIGHT - 6));
        a->x = PX(a->tip); a->y = PX(FI_TIP_Y); a->vx = (to - a->x) / 50; a->vy = fk_off_beat(&g->ear, m) <= 80;       /* vy: a clean cast */
        if (a->vy) say(a, FS_CLEAN);
        phase(a, FA_FLY);
        break;
    case FA_FLY: fly(g, a); break;
    case FA_WAIT: case FA_BITE: waits(g, p, in, m); break;
    case FA_FIGHT: fight(g, p, in, m); break;
    case FA_CARD: if (a->t > CARD_MS || (a->t > 500 && in->down & ARC_PLAY)) phase(a, FA_READY); break;
    case FA_LOST: if (a->t > 900) phase(a, FA_READY); break;
    default: break;
    }
}

/* Bites come when the bar says so, not when the fish is there */
static void bites(struct fi_game *g)
{
    if (!g->ear.new_16) return;
    for (int i = 0; i < FI_FISH; i++) {
        struct fi_fish *f = &g->f[i]; const struct fi_kind *k = &fi_kinds[f->kind];
        int late = f->kind == FK_WOBBLE ? BITE_MS[g->level] * 5 / 4 : BITE_MS[g->level], at = f->fake ? 1 << (f->fake * 4) : k->flags & FF_REVERB ? 1 : k->bites;
        if (f->kind == FK_BASS && f->mate >= 0) continue;                 /* Drum bites for both */
        if (f->mode == FM_NIBBLE && f->t >= 150 && at >> g->ear.slot & 1 && (!f->fake || f->tries == 9)) {
            f->mode = FM_BITE; f->t = 0;
            if (k->flags & FF_REVERB && !f->fake) for (int j = 0; j < FI_FISH; j++) if (g->f[j].fake && g->f[j].want == f->want) g->f[j].tries = 9;       /* the real one came first: now the echoes may */
        } else if (f->mode == FM_BITE && f->t >= late) {
            struct fi_angler *a = &g->a[f->want & 1];
            if (f->fake) { f->mode = FM_NONE; continue; }
            if (f->tries > 1) { f->tries--; f->mode = FM_NIBBLE; f->t = 150; continue; }
            say(a, FS_ATE); a->streak = 0;
            if (f->kind == FK_WOBBLE) { f->mode = FM_SWIM; f->want = 2; f->t = 0; } else { leave(f); if (f->mate >= 0) leave(&g->f[f->mate]); }
        }
    }
}

/* Sub Bass: two eyes at the bottom. A bait on the bed with KICK, for long enough, is gone */
static void sub_bass(struct fi_game *g)
{
    int look = -1, open;
    for (int p = 0; p < g->players; p++) if (g->a[p].phase == FA_WAIT && g->a[p].bait == FI_KICK && g->a[p].y > PX(FI_BED - 12)) look = p;
    if (g->eyes_t < 0) g->eyes_t = (int16_t)(g->eyes_t + ARC_STEP_MS);
    else if (look >= 0) {
        struct fi_angler *a = &g->a[look];
        g->eyes_x += fk_clamp((a->x - g->eyes_x) / 200, -90, 90);
        g->eyes_t = (int16_t)(fk_abs(a->x - g->eyes_x) < PX(20) ? g->eyes_t + ARC_STEP_MS : 0);
        if (g->eyes_t > g->ear.beat_ms * 8) { g->eyes_t = -6000; g->book[FK_SUB].n = 1; unwant(g, look); lost(g, a, FS_TOOK); }
    } else { g->eyes_x += fk_sin((int32_t)(g->ear.beats * 16 & 1023)) / 24; g->eyes_t = 0; }
    g->eyes_x = fk_clamp(g->eyes_x, PX(FI_LEFT + 40), PX(FI_RIGHT - 40));
    open = g->eyes_t < 0 ? 0 : look >= 0 || g->ear.quiet >= 8 || (g->ear.beats & 63) < 20 ? 255 : 0;
    g->eyes = (uint8_t)fk_near(g->eyes, open, open ? 3 : 12);
}

static void legend(struct fi_game *g)
{
    int need = g->level == ARC_EASY ? 3 : g->level == ARC_NORMAL ? 4 : 5, weight = g->a[0].grams + g->a[1].grams;
    if (g->legend == 0) { if (g->players == 1 ? g->kinds >= need && weight > 5000 * need : g->bars <= 24) { g->legend = 1; g->legend_bars = 8; } }
    else if (g->legend == 1) {
        if (g->legend_bars) g->legend_bars--;
        if (!g->legend_bars || g->ear.after < 4) { struct fi_fish *f = room(g); if (f) { put(g, f, FK_WOBBLE); g->legend = 2; } }
    } else if (g->legend == 2 && g->legend_lost >= 2) {
        for (int i = 0; i < FI_FISH; i++) if (g->f[i].kind == FK_WOBBLE && g->f[i].mode == FM_SWIM) { leave(&g->f[i]); g->legend = 4; }
    }
}

static int water_of(uint32_t bpm) { return bpm < 10000 ? 0 : bpm < 11800 ? 1 : bpm < 12800 ? 2 : bpm < 14500 ? 3 : 4; }

/* ------------------------------ the round ------------------------------ */

static void start(void *v, int players, int level, uint32_t seed)
{
    struct fi_game *g = v;
    g->players = (uint8_t)(players == 2 ? 2 : 1); g->level = (uint8_t)fk_clamp(level & 15, 0, ARC_LEVELS - 1); g->rng = seed * 2654435761u + 77; g->eyes_x = PX(200); g->water = 0xff;
    for (int p = 0; p < 2; p++) {
        struct fi_angler *a = &g->a[p];
        a->fish = -1; a->dir = p ? -1 : 1; a->tip = p ? ARC_W - 52 - FI_TIP_X : 52 + FI_TIP_X; a->bait = FI_KICK; a->phase = p < g->players ? FA_READY : FA_DONE;
    }
}

static void last_fights(struct fi_game *g)
{
    int busy = 0;
    g->end_t += ARC_STEP_MS;
    for (int p = 0; p < g->players; p++) {
        struct fi_angler *a = &g->a[p];
        busy |= a->phase == FA_FIGHT || a->phase == FA_CARD;
        if (a->phase == FA_WAIT || a->phase == FA_BITE || a->phase == FA_POWER || a->phase == FA_FLY) { unwant(g, p); phase(a, FA_DONE); }
    }
    if (busy && g->end_t <= (uint32_t)g->ear.beat_ms * 32) return;
    for (int p = 0; p < g->players; p++) { if (g->a[p].phase == FA_FIGHT) lost(g, &g->a[p], FS_SLACK); phase(&g->a[p], FA_DONE); }
    g->phase = FP_END; g->end_t = 0;
}

static int step(void *v, const struct arc_input in[2], const struct arc_music *m)
{
    struct fi_game *g = v; int w = water_of(m->bpm_x100), slow = m->bpm_x100 < 10000;
    fk_hear(&g->ear, m); g->key = m->key;
    if (g->water == 0xff) {
        g->water = g->water_was = (uint8_t)w; g->water_t = 60000;
        for (int i = 0; i < 8; i++) stock(g);
        g->bars_all = g->bars = (uint16_t)(g->players == 2 ? (slow ? 48 : 64) : (slow ? 72 : 96));
    }
    g->water_t = (uint16_t)fk_clamp(g->water_t + ARC_STEP_MS, 0, 60000);
    if (w != g->water && g->water_t > 8000 && g->ear.new_beat) { g->water_was = g->water; g->water = (uint8_t)w; g->water_t = 0; }              /* another song: another water, the fish stay */
    bites(g);
    for (int i = 0; i < FI_FISH; i++) if (g->f[i].mode && g->f[i].mode != FM_HOOKED) swim(g, &g->f[i]);
    for (int k = 0; k < g->players; k++) { int p = g->players == 2 ? k ^ (int)(g->ear.slot & 1) : k; angler(g, p, &in[p], m); }     /* nobody is always first */
    sub_bass(g);
    if (g->ear.new_beat && g->phase != FP_END) stock(g);
    if (g->ear.new_beat && (g->ear.beats & 3) == 0 && g->phase == FP_FISH) { legend(g); if (g->bars && --g->bars == 0) { g->phase = FP_LAST; g->end_t = 0; } }
    if (g->phase == FP_LAST) last_fights(g);
    return g->phase == FP_END ? ARC_OVER : ARC_RUNS;
}

static void result(const void *v, struct arc_result *r)
{
    const struct fi_game *g = v; int32_t a = g->a[0].grams, b = g->a[1].grams;
    r->score[0] = a; r->score[1] = b; r->winner = (int8_t)(g->players == 2 && a != b ? b > a : -1);
    r->stars = (uint8_t)(g->players == 2 ? 0 : (a >= 5000) + (a >= 15000) + (g->legend == 3));
    r->line = g->legend == 3 ? "The Legendary Wobblefish. Nobody will believe you." : g->book[FK_SUB].n ? "Something down there has your bait." : a + b == 0 ? "The fish had a lovely evening." : g->players == 2 && a == b ? "The scales cannot decide." : g->kinds >= 10 ? "You have met everyone." : "It was this big.";
}

const struct arc_game arc_fishing = {
    "fishing", "FISHRR", "Hold PLAY to cast. PLAY when it bites. Wind it in with the jog.",
    sizeof(struct fi_game), FI_FULL, start, step, fishing_draw, result,
    .says = { "The fish are half asleep.", "The fish have done this before.", "The fish have read about you." },
    .keys = "JOG reel   PLAY cast, hook   CUE give line   PADS bait", .level2 = 1, .song = ARC_SONG_ANY, .summary = fishing_summary, .cover = fishing_cover, .tint = 0x3ca0ff
};
