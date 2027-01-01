/* kart_track.c -- ExtendRR: RR Arcade, RACERR: the roads: four tracks, and one made from a song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A song's road is laid piece by piece just beyond what can be seen. So a loop, a jump or another song never
 * changes the road in front of anybody: it changes what comes after it. The road itself only goes forwards.
 */
#define FK_SMALL
#include "kart.h"

const char *const ka_tracks[KA_TRACKS] = { "Ring Road", "Cable Spaghetti", "Load-In Hill", "Last Train Home" };

/* length in pieces, curve, climb in dm, half the width in dm; LEFT, MID, RIGHT: a pad in that lane half way; BOX: boxes at the start; STRIP: three pads */
struct piece { uint8_t len; int8_t curve, climb; uint8_t half, with; };
enum { LEFT = 1, MID = 2, RIGHT = 3, BOX = 4, STRIP = 8 };
static const struct piece RING[] = {
    { 34, 0, 0, 72, 0 }, { 40, 42, 0, 70, LEFT }, { 26, 0, 12, 70, BOX }, { 44, 55, -12, 68, RIGHT }, { 30, 0, 0, 74, MID | STRIP },
    { 38, 48, 10, 70, BOX }, { 24, -30, 0, 70, LEFT }, { 44, 62, -10, 68, RIGHT }, { 30, 0, 0, 72, MID }, { 40, 40, 0, 72, BOX }, { 26, 0, 0, 72, 0 } };
static const struct piece CABLE[] = {
    { 24, 0, 0, 68, 0 }, { 22, -60, 0, 64, RIGHT }, { 20, 66, 0, 62, 0 }, { 22, -72, 6, 62, BOX }, { 20, 78, 0, 62, MID }, { 26, 0, -6, 66, STRIP | LEFT },
    { 30, 88, 0, 64, RIGHT }, { 18, -50, 0, 60, 0 }, { 18, 50, 0, 60, BOX }, { 18, -50, 0, 60, MID }, { 28, -84, 8, 64, 0 }, { 24, 0, 0, 68, STRIP | RIGHT },
    { 26, 70, -8, 62, BOX }, { 22, -64, 0, 62, LEFT }, { 24, 0, 0, 68, MID } };
static const struct piece HILL[] = {
    { 26, 0, 0, 70, 0 }, { 34, 20, 60, 66, MID }, { 24, -46, 40, 62, BOX }, { 26, 52, -50, 62, LEFT }, { 24, 0, 70, 66, 0 }, { 30, -34, -90, 68, STRIP | MID },
    { 28, 60, 30, 62, BOX }, { 22, -60, 30, 62, RIGHT }, { 26, 0, -70, 66, 0 }, { 30, 44, 50, 64, BOX }, { 34, -28, -70, 68, STRIP | LEFT }, { 28, 40, 0, 68, RIGHT }, { 24, 0, 0, 70, 0 } };
static const struct piece TRAIN[] = {
    { 40, 0, 0, 78, MID }, { 56, 30, 20, 76, RIGHT }, { 34, 0, 0, 76, BOX | STRIP | LEFT }, { 60, -36, -20, 76, LEFT }, { 30, 26, 0, 74, 0 }, { 44, 0, 24, 78, BOX | STRIP | MID },
    { 54, 44, -24, 74, LEFT }, { 34, -30, 0, 74, RIGHT }, { 40, 0, 0, 78, BOX }, { 48, -48, 0, 74, RIGHT }, { 30, 0, 0, 78, STRIP | MID } };
static const struct { const struct piece *p; uint8_t n; } TRACK[KA_TRACKS] = {
    { RING, sizeof RING / sizeof *RING }, { CABLE, sizeof CABLE / sizeof *CABLE }, { HILL, sizeof HILL / sizeof *HILL }, { TRAIN, sizeof TRAIN / sizeof *TRAIN } };

static int soft(int i, int n) { int f = i * 1024 / n; return f * f / 1024 * (3 * 1024 - 2 * f) / 1024; }                /* 0 .. 1024, slow at both ends */
static int bump(int i, int n) { int e = i < n - i ? i : n - i; return e * 4 >= n ? 1024 : soft(e * 4, n); }             /* in, stay, out */

const struct ka_seg *ka_at(const struct ka_game *g, int32_t i)
{
    if (!g->song) { int32_t n = g->lap_len / KA_SEG; i %= n > 0 ? n : 1; if (i < 0) i += n; }
    return &g->road[i & (KA_ROAD - 1)];
}
int32_t ka_place(const struct ka_game *g, int32_t z) { return g->song || g->lap_len <= 0 ? z : z % g->lap_len; }

void ka_lay_track(struct ka_game *g, int track)
{
    int n = 0, y = 0; uint32_t h = (uint32_t)track * 77 + 5;
    g->track = (uint8_t)track;
    for (int p = 0; p < TRACK[track].n; p++) {
        const struct piece *q = &TRACK[track].p[p]; int lane = (q->with & 3) - 1, half0 = TRACK[track].p[p ? p - 1 : TRACK[track].n - 1].half;
        for (int i = 0; i < q->len && n < KA_ROAD; i++, n++) {
            struct ka_seg *s = &g->road[n]; int mid = i - q->len / 2;
            s->y = (int16_t)(y * 10 + q->climb * 10 * soft(i, q->len) / 1024); s->curve = (int8_t)(q->curve * bump(i, q->len) / 1024);
            s->half = (uint8_t)(half0 + (q->half - half0) * soft(i, q->len) / 1024); s->amp = (uint8_t)(60 + fk_below(&h, 150)); s->what = 0;
            if (lane >= 0 && (mid == 0 || (q->with & STRIP && (mid == 4 || mid == 8)))) s->what = (uint8_t)(KW_PAD | lane);
            if (q->with & BOX && i == 3) s->what = KW_BOX;
        }
        y += q->climb;
    }
    g->road[0].what = KW_LINE; g->lap_len = n * KA_SEG;
}

void ka_row_up(const struct ka_game *g, int32_t gap, int32_t z[KA_KARTS])
{
    int at[KA_KARTS], n = g->karts, me = 0;
    for (int i = 0; i < n; i++) { int j = i; for (; j > 0 && g->k[at[j - 1]].z < g->k[i].z; j--) at[j] = at[j - 1]; at[j] = i; }      /* the first in front */
    for (int i = 0; i < n; i++) { z[i] = g->k[i].z; if (at[i] == 0) me = i; }
    for (int i = me - 1; i >= 0; i--) if (z[at[i]] < z[at[i + 1]] + gap) z[at[i]] = z[at[i + 1]] + gap;
    for (int i = me + 1; i < n; i++) if (z[at[i]] > z[at[i - 1]] - gap) z[at[i]] = z[at[i - 1]] - gap;
}

/* ------------------------------ the road from a song ------------------------------ */

static uint32_t mixed(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }

/* What each bar is: quiet ones are a breakdown, their second half before it gets loud again the build, then the drop */
static void hear_song(struct ka_game *g, const struct arc_music *m)
{
    struct ka_song *s = &g->s; uint32_t spb = 0, first = 0, last = 0; int seen = 0, top = 1, n;
    for (uint32_t i = 0; m->notes && i < m->note_count && seen < 9; i++) {                 /* the beats as they are on the stick: exact, whatever the tempo fader does */
        if (!m->notes[i].in_bar) continue;
        if (!seen && m->notes[i].in_bar != 1) continue;
        if (!seen++) first = m->notes[i].smp;
        last = m->notes[i].smp;
    }
    if (seen > 1) spb = (last - first) / (uint32_t)(seen - 1);
    if (spb < 8000 || spb > 80000) {                                      /* no grid: from what can be heard now, a little rounded */
        spb = 264600000u / (uint32_t)fk_clamp((int32_t)(m->bpm_x100 > 30000 ? 30000 : m->bpm_x100), 3500, 30000);
        first = m->pos_smp - (uint32_t)((m->beat_in_bar - 1) & 3) * spb - (m->beat_q8 & 255u) * spb / 256;
    }
    s->spb = spb; s->first = first % (spb * 4); s->sig = m->note_count * 31 + m->band_count * 7 + 1; s->per_beat = (uint8_t)fk_clamp((int32_t)((ka_tune.pieces[g->level] * spb + 22050) / 44100), 2, 12);
    n = m->bands ? (int)((m->band_count / 150 * 44100u) / (spb * 4)) : m->note_count && m->notes ? (int)(m->notes[m->note_count - 1].smp / (spb * 4)) + 1 : 0;
    s->bars = (uint16_t)fk_clamp(n, 0, KA_BARS); n = s->bars;
    for (int b = 0; b < n; b++) s->loud[b] = 0;
    if (m->bands) for (int b = 0; b < n; b++) {
        uint32_t at = (s->first + (uint32_t)b * spb * 4) / 294, sum = 0, step = spb * 4 / 294 / 32;
        for (uint32_t i = 0; i < 32; i++) if (at + i * step < m->band_count) sum += m->bands[(at + i * step) * 3];
        s->loud[b] = (uint8_t)(sum / 32);
    } else for (uint32_t i = 0; n && i < m->note_count; i++) if (m->notes[i].band == 0 && m->notes[i].smp >= s->first) {
        uint32_t b = (m->notes[i].smp - s->first) / (spb * 4); if (b < (uint32_t)n) s->loud[b] = (uint8_t)fk_clamp(s->loud[b] + m->notes[i].power / 5, 0, 255);
    }
    for (int b = 0; b < n; b++) if (s->loud[b] > top) top = s->loud[b];
    for (int b = 0; b < n;) {
        int e = b, quiet = s->loud[b] * 100 < top * 38;
        while (e < n && (s->loud[e] * 100 < top * 38) == quiet) e++;
        for (int i = b; i < e; i++)
            s->parts[i] = (uint8_t)(quiet ? (e - b < 3 ? KR_GROOVE : e >= n ? KR_OUT : i >= e - fk_clamp((e - b) / 2, 2, 8) ? KR_BUILD : KR_BREAK) : b > 2 && s->parts[b - 1] == KR_BUILD && i < b + 16 ? KR_DROP : KR_GROOVE);
        b = e;
    }
}
static int part_of(const struct ka_song *s, int32_t beat)
{
    static const uint8_t MADE_UP[8] = { KR_GROOVE, KR_GROOVE, KR_BREAK, KR_BUILD, KR_DROP, KR_DROP, KR_GROOVE, KR_GROOVE };                /* no waveform, no beats: eight bars of each */
    int32_t bar = beat < 0 ? 0 : beat / 4;
    if (s->end && beat >= s->end) return KR_OUT;
    if (!s->bars) return MADE_UP[(bar >> 3) & 7];
    return bar < s->bars ? s->parts[bar] : KR_OUT;
}

/* The next piece of road: the song's beat decides what it is */
static void lay(struct ka_game *g)
{
    static const uint8_t HALF[5] = { 68, 62, 46, 88, 80 }, CURVE[5] = { 58, 84, 26, 30, 0 };
    struct ka_song *s = &g->s; int32_t i = s->front++, beat = i / s->per_beat, sub = i % s->per_beat, sb = beat + s->off; struct ka_seg *r = &g->road[i & (KA_ROAD - 1)];
    int part = part_of(s, sb), in8 = (sb & 7) * s->per_beat + sub, n8 = 8 * s->per_beat, slope, wave = fk_sin(in8 * 512 / n8);              /* one bend, one hill: eight beats */
    uint32_t h = mixed(s->sig + (uint32_t)(sb >> 3) * 2 + (uint32_t)part), b = mixed(s->sig ^ (uint32_t)(sb >> 2) * 5);
    r->curve = (int8_t)(CURVE[part] * wave / 1024 * (h & 1 ? 1 : -1) * (int)(55 + (h >> 8) % 46) / 100);
    slope = part == KR_BREAK ? fk_sin(in8 * 1024 / n8) * 28 / 1024 : part == KR_BUILD ? 14 : part == KR_DROP ? (s->y > 0 ? -12 : 0) : fk_sin(in8 * 1024 / n8) * (h & 2 ? 7 : -7) / 1024;         /* cm a piece */
    s->y = fk_clamp(s->y + slope, -20000, 20000); s->half = fk_near(s->half, HALF[part], 1);
    r->y = (int16_t)s->y; r->half = (uint8_t)s->half; r->what = (uint8_t)(part << KW_PART);
    r->amp = sb >= 0 && sb / 4 < s->bars ? s->loud[sb / 4] : (uint8_t)(90 + (b >> 20) % 100);
    if (sub == 0 && sb >= 0 && part != KR_OUT) {
        if ((sb & 15) == 8) r->what |= KW_BOX;
        else if (part == KR_DROP ? !(sb & 1) : part == KR_BREAK ? (sb & 7) == 4 : !(sb & 3)) r->what |= (uint8_t)(KW_PAD | (b >> 4) % 3);
    }
    if (s->end && !g->finish_z && sb >= s->end) { r->what = (uint8_t)(KW_LINE | KR_OUT << KW_PART); g->finish_z = i * KA_SEG; }
}
static int32_t song_beat(const struct ka_song *s, const struct arc_music *m, int32_t *q16)
{
    uint32_t d = m->pos_smp > s->first ? m->pos_smp - s->first : 0;
    *q16 = (int32_t)(d % s->spb * 256 / s->spb) << 8;
    return (int32_t)(d / s->spb);
}
/* Where it ends: 24 s before the song does (the frame stops the game at 15, and the fader may go up on the way), or after about 96 bars; if there is a drop, 16 bars into it and not in the middle of nothing */
static int32_t find_end(const struct ka_game *g, const struct arc_music *m, int32_t from)
{
    const struct ka_song *s = &g->s; int32_t tenths = (int32_t)(m->left_ms / 100 > 60000 ? 60000 : m->left_ms / 100), bpm = fk_clamp((int32_t)(m->bpm_x100 / 100), 30, 400), left = m->left_ms ? tenths * bpm / 600 : 384, most, best = 0;
    if (m->left_ms && (tenths - 240) * bpm / 600 >= 24) left = (tenths - 240) * bpm / 600;           /* less than that left: then to its very end */
    most = left < 384 ? left : 384;
    if (most < 32) return from + most;
    for (int32_t b = 32; b <= most; b += 32) if (part_of(s, from + b - 1) == KR_DROP && part_of(s, from + b - 32) == KR_DROP) best = b;
    return from + (best >= most / 2 ? best : most & ~15);
}

/* On the downbeat before the count: eight beats of road lie behind the start */
void ka_song_start(struct ka_game *g, const struct arc_music *m)
{
    struct ka_song *s = &g->s; int32_t q = 0, now;
    hear_song(g, m); s->half = 68; now = song_beat(s, m, &q); if (q > 49152) now++;
    if (!m->real) now = 0;
    s->silent = m->real ? 0 : -1000000000;                                /* a race without a song does not end because there is none */
    s->road = 4 << 16; s->off = now - 4; s->end = 0; s->end = m->real ? find_end(g, m, now + 4) : 4 + 128;
    while (s->front < 8 * s->per_beat + KA_AHEAD) lay(g);
    s->speed = s->per_beat * KA_SEG * (int32_t)(m->bpm_x100 > 40000 ? 40000 : m->bpm_x100) / 6000; s->now_z = 4 * s->per_beat * KA_SEG;
}

void ka_song_step(struct ka_game *g, const struct arc_music *m)
{
    struct ka_song *s = &g->s; int32_t bpm = fk_clamp((int32_t)(m->bpm_x100 > 40000 ? 40000 : m->bpm_x100), 3000, 40000), go = bpm * 512 / 4688, e, q, now, len = s->per_beat * KA_SEG;
    s->silent = m->real ? 0 : s->silent + (s->silent < 60000 ? ARC_STEP_MS : 0);
    e = ((int32_t)(m->beat_q8 & 255) << 8) - (s->road & 65535); if (e > 32768) e -= 65536; else if (e < -32768) e += 65536;
    s->road += go + fk_clamp(e / 16, -go / 2, go);                        /* on the beat again within some beats, never backwards */
    s->speed += (len / 100 * bpm / 60 - s->speed) / 40; s->now_z = (s->road >> 16) * len + ((s->road & 65535) >> 6) * (len / 4) / 256;
    if (m->real) {
        if (m->note_count * 31 + m->band_count * 7 + 1 != s->sig) {       /* another song: the race goes on in it, as long as it had to go */
            int32_t left = s->end - (s->road >> 16) - s->off; hear_song(g, m); now = song_beat(s, m, &q); s->off = now - (s->road >> 16); s->end = now + (left > 16 ? left : 16);
        }
        now = song_beat(s, m, &q); e = now - s->off - (s->road >> 16); q -= s->road & 65535; e += q > 32768 ? 1 : q < -32768 ? -1 : 0;
        if (e == 0) s->jump = 0; else if (++s->jump > 3) { s->off += e; s->jump = 0; }                     /* a loop or a jump: only what is laid from now on is another part */
    }
    while (s->front < s->now_z / KA_SEG + KA_AHEAD + 40) lay(g);
    if (!g->finish_z && (s->silent > 2500 || (s->end && (s->road >> 16) + s->off >= s->end))) {            /* it is over, or somebody took it off: the line is right there */
        int32_t i = s->now_z / KA_SEG + 45;
        g->finish_z = i * KA_SEG; g->road[i & (KA_ROAD - 1)].what = (uint8_t)(KW_LINE | KR_OUT << KW_PART);
        for (int p = 0; p < g->players; p++) { g->k[p].say = KS_SONG_OVER; g->k[p].say_t = 0; }
    }
    s->part = ka_at(g, s->now_z / KA_SEG)->what >> KW_PART; s->next = s->part;
    for (int32_t i = s->now_z / KA_SEG, k = i + 16 * s->per_beat; i < k && i < s->front; i++) if (ka_at(g, i)->what >> KW_PART != s->part) { s->next = ka_at(g, i)->what >> KW_PART; break; }
}
