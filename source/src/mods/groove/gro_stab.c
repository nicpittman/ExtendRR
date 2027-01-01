/* gro_stab.c -- ExtendRR: the groovebox: how its chords sound. See gro_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every kit has its own: HOUSE a stab of five saws, 808 an electric piano, GARAGE an organ, DUB a dark chord with a filter that
 * opens and closes. The field SYNTH has these four and four more (gro_voices.h), with any kit. Left and right are a little different, so a chord is wide and the song's middle stays free. All of them in
 * the same room as the drums. Which notes they are is gro_chord.c's; the echo is gro_play.c's.
 * A key has eight chords. One is made in five steps, a step with each look of the own thread, so the beat is never late for them.
 */
#include <stdlib.h>
#include "gro_synth.h"
#include "gro_voices.h"

static const struct { float fall, stay, rise, room, dark, level, wide, cut; } HOW[GRO_KITS] = {       /* s, s, samples; wide: how much of what is only on one side stays, so one speaker still has the chord; nothing below cut Hz */
    [GRO_K_HOUSE]  = { 0.17f, 0,     70,  0.16f, 0.6f, 0.84f, 0.8f, 200 },
    [GRO_K_808]    = { 0.36f, 0,     60,  0.10f, 0.6f, 0.86f, 1, 270 },
    [GRO_K_GARAGE] = { 0.07f, 0.16f, 90,  0.14f, 0.6f, 0.74f, 1, 200 },
    [GRO_K_DUB]    = { 0.21f, 0.03f, 160, 0.34f, 0.4f, 0.84f, 0.55f, 200 },
};
static void saws(float *to, float hz, int nth)                        /* five, two of them only left, two only right */
{
    static const float APART[5] = { 0.9942f, 1.0061f, 1.f, 0.9968f, 1.0035f }; float p[5]; struct flt f[2] = { { 0 } };
    for (int k = 0; k < 5; k++) p[k] = fmodf(0.37f * (float)(k + 1) + 0.21f * (float)nth, 1.f);
    for (int i = 0; i < GRO_STAB_N; i++) {
        if (i % 32 == 0) for (int c = 0; c < 2; c++) flt_set(&f[c], 430 + 3300 * expf(-(float)i / GRO_RATE / 0.08f), 1.5f);
        float s[5], x[2]; for (int k = 0; k < 5; k++) s[k] = saw(&p[k], hz * APART[k] / GRO_RATE);
        x[0] = s[2] + s[0] + 0.6f * s[3]; x[1] = s[2] + s[1] + 0.6f * s[4];
        for (int c = 0; c < 2; c++) { flt_run(&f[c], x[c]); to[2 * i + c] += f[c].low; }
    }
}
static void piano(float *to, float hz, int nth)                       /* a sine that a second one bends, and the small bell of the hammer */
{
    float p = 0, m[2] = { 0, 0.03f }, b = 0, tine = 1, body = 1, dt = fall(28), db = fall(420); (void)nth;
    for (int i = 0; i < GRO_STAB_N; i++) {
        float bell = 0.32f * tine * sinf(PI2 * b);
        for (int c = 0; c < 2; c++) to[2 * i + c] += sinf(PI2 * p + (0.25f + 1.05f * body) * sinf(PI2 * m[c]) + bell);
        p += hz / GRO_RATE; if (p >= 1) p -= 1;
        for (int c = 0; c < 2; c++) { m[c] += hz * (c ? 1.0016f : 0.9984f) / GRO_RATE; if (m[c] >= 1) m[c] -= 1; }       /* it moves slowly from side to side */
        b += 14 * hz / GRO_RATE; b -= floorf(b); tine *= dt; body *= db;
    }
}
static void organ(float *to, float hz, int nth)
{
    static const float OF[6] = { 1, 2, 3, 4, 6, 8 }, G[6] = { 1, 0.62f, 0.34f, 0.24f, 0.12f, 0.07f }; float p[6] = { 0 }, q[6] = { 0 }, hit = 1, dh = fall(22); (void)nth;
    for (int i = 0; i < GRO_STAB_N; i++) {
        float l = 0, r = 0;
        for (int k = 0; k < 6; k++) {
            if (hz * OF[k] > 9000) break;
            float g = G[k] * (k == 2 || k == 4 ? 1 + 2.5f * hit : 1);          /* the knock at its beginning */
            l += g * sine(&p[k], hz * OF[k] * 0.9993f / GRO_RATE); r += g * sine(&q[k], hz * OF[k] * 1.0007f / GRO_RATE);
        }
        hit *= dh; to[2 * i] += l; to[2 * i + 1] += r;
    }
}
static void dub(float *to, float hz, int nth)
{
    float p[4]; struct flt f[2] = { { 0 } };
    for (int k = 0; k < 4; k++) p[k] = fmodf(0.29f * (float)(k + 1) + 0.17f * (float)nth, 1.f);
    for (int i = 0; i < GRO_STAB_N; i++) {
        float t = (float)i / GRO_RATE;
        if (i % 32 == 0) for (int c = 0; c < 2; c++) flt_set(&f[c], 320 + (c ? 1250.f : 1350.f) * (1 - expf(-t / 0.012f)) * expf(-t / 0.16f), 2.4f);
        float sq = 0.5f * square(&p[0], hz / GRO_RATE), a = saw(&p[1], hz * 0.9965f / GRO_RATE), b = saw(&p[2], hz * 1.004f / GRO_RATE), m = saw(&p[3], hz * 1.0007f / GRO_RATE);
        flt_run(&f[0], sq + a + 0.6f * m); flt_run(&f[1], sq + b + 0.6f * m);
        for (int c = 0; c < 2; c++) to[2 * i + c] += f[c].low + 0.35f * f[c].band;
    }
}
static uint32_t sounds_of(const struct form *f) { return 2u * f->sets * f->each * f->frames; }
int gro_set_begin(int key, unsigned which, int sound, struct gro_set *s)
{
    const struct form *f = &FORM[sound]; uint32_t all = sounds_of(f), room = all * (uint32_t)sizeof *s->mem + 2 * f->frames * (uint32_t)sizeof(float) + (uint32_t)sizeof(struct room);       /* behind the sounds: the place to work in */
    if (s->mem && s->room != room) { free(s->mem); s->mem = NULL; }        /* the last one had another size */
    if (!s->mem && !(s->mem = malloc(room))) return -1;
    memset(s->c, 0, sizeof s->c); memset(s->line, 0, sizeof s->line); s->key = key; s->which = which; s->sound = sound; s->made = 0; s->all = all; s->room = room;
    s->plays = f->plays; s->rate = 65536 / f->div; s->send = f->send; s->loud = 0;
    if (f->plays == GRO_LINE) acid_line(s);
    return 0;
}
/* the same notes in another set: one pad with another chord is there in a tenth of a second, not in half a one */
static const struct gro_snd *there(const struct gro_set *o, int sound, const int note[4])
{
    const struct form *f = &FORM[sound];
    for (int c = 0; o && o->mem && o->sound == sound && c < f->sets; c++) {
        int is[4];
        gro_chord_notes(o->key, o->which, c % GRO_CHORDS, c / GRO_CHORDS, is);
        if (o->c[c * f->each + f->each - 1].n && !memcmp(is, note, sizeof is)) return &o->c[c * f->each];
    }
    return NULL;
}
/* how it comes and goes, the room, how wide, and nothing low. -> its `even`: AUTO has each kit's chord as loud as that kit wants it, and they differ by up to 4 dB */
static float finish(int sound, float *w, int16_t *to, struct room *r)
{
    struct flt cut[2]; float top = 1e-6f; memset(cut, 0, sizeof cut); memset(r, 0, sizeof *r); r->dark = HOW[sound].dark;
    for (int c = 0; c < 2; c++) flt_set(&cut[c], HOW[sound].cut, 0.7071f);
    for (int i = 0; i < GRO_STAB_N; i++) {
        float t = (float)i / GRO_RATE, e = i < HOW[sound].rise ? (float)i / HOW[sound].rise : 1, left = (float)(GRO_STAB_N - i), end = left < 1764 ? left / 1764 : 1, wet[2];
        if (t > HOW[sound].stay) e *= expf(-(t - HOW[sound].stay) / HOW[sound].fall);
        for (int c = 0; c < 2; c++) { flt_run(&cut[c], w[2 * i + c] * e); w[2 * i + c] = cut[c].high; }
        room_run(r, 0.5f * (w[2 * i] + w[2 * i + 1]), &wet[0], &wet[1]);
        float l = w[2 * i] + HOW[sound].room * wet[0], q = w[2 * i + 1] + HOW[sound].room * wet[1], mid = 0.5f * (l + q), side = 0.5f * (l - q) * HOW[sound].wide;
        for (int c = 0; c < 2; c++) { float y = (c ? mid - side : mid + side) * end; w[2 * i + c] = y; if (fabsf(y) > top) top = fabsf(y); }
    }
    for (int i = 0; i < 2 * GRO_STAB_N; i++) to[i] = (int16_t)(w[i] / top * HOW[sound].level * 32767);
    float by = even_by(&FORM[sound], ear(w, 0, EAR_N, 1)) * top / HOW[sound].level, most = 0.86f / HOW[sound].level;
    return by < most ? by : most;
}
static float hz_of(int note) { return 440.f * powf(2.f, (float)(note - 69) / 12); }
/* one step of the four that no kit has; the last one of a chord makes it ready */
static void other(int sound, int i, const int note[4], float *w, int16_t *to, struct gro_snd *snd, struct room *r)
{
    const struct form *f = &FORM[sound]; uint32_t n = f->frames, loop = 0; float hz[4]; for (int k = 0; k < 4; k++) hz[k] = hz_of(note[k]);
    if (sound == GRO_Y_ACID) { acid(w, n, 2 * hz[0], i); to += 2 * (uint32_t)i * n; snd += i; }
    else if (sound == GRO_Y_SUB) sub(w, n, hz[0] / 4);
    else {
        if (sound == GRO_Y_PAD) {                                      /* the length of its loop is found in a step of its own, and kept in the sound's place until it is made */
            uint32_t *len = (uint32_t *)(void *)to; if (!i) { *len = pad_loop(hz); return; }
            loop = PAD_IN; n = PAD_IN + *len + 1; if (--i < 4) { pad(w, n, *len, hz[i], i); return; }
        } else if (i < 4) { pluck(w, n, hz[i], i); return; }
    }
    ready(f, w, to, n, loop, r); *snd = (struct gro_snd){ to, n, loop, 0 };
}
int gro_set_more(struct gro_set *s, const struct gro_set *old)
{
    static void (*const NOTE_OF[GRO_KITS])(float *, float, int) = { saws, piano, organ, dub };
    const struct form *f = &FORM[s->sound]; int c = s->made / f->steps, i = s->made % f->steps, note[4]; uint32_t each = 2u * f->each * f->frames;
    float *work = (float *)(void *)(s->mem + s->all); struct room *r = (struct room *)(void *)(work + 2 * f->frames); const struct gro_snd *is = NULL; struct gro_snd *snd = &s->c[c * f->each];
    if (c >= f->sets) return 1;
    int16_t *to = s->mem + (uint32_t)c * each;
    gro_chord_notes(s->key, s->which, c % GRO_CHORDS, c / GRO_CHORDS, note);
    if (!i && (is = there(old, s->sound, note))) {
        memcpy(to, is->pcm, each * sizeof *to); for (int k = 0; k < f->each; k++) { snd[k] = is[k]; snd[k].pcm = to + 2 * (uint32_t)k * f->frames; }
        s->made += f->steps; return c + 1 == f->sets;
    }
    if (!i) memset(work, 0, 2 * f->frames * sizeof *work);
    s->made++;
    if (s->sound >= GRO_KITS) other(s->sound, i, note, work, to, snd, r);
    else if (i < 4) NOTE_OF[s->sound](work, hz_of(note[i]), i);
    else *snd = (struct gro_snd){ to, GRO_STAB_N, 0, finish(s->sound, work, to, r) };
    return i + 1 == f->steps && c + 1 == f->sets;
}
int gro_set_make(int key, unsigned which, int sound, struct gro_set *s)
{
    memset(s, 0, sizeof *s);
    if (gro_set_begin(key, which, sound, s)) return -1;
    while (!gro_set_more(s, NULL)) { }
    return 0;
}
void gro_set_free(struct gro_set *s) { free(s->mem); memset(s, 0, sizeof *s); s->key = -1; }
