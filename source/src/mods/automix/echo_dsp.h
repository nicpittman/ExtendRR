/* echo_dsp.h -- ExtendRR: a song leaves as an echo: its last beat without its bass, again and again, each time quieter
 * (automix). Part of fade_dsp.h, which includes it. Plain C, no player addresses: tests/host_echo_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   ECHO_LISTEN  the channel is written into a ring, without its bass. Its own sound stays as it is.
 *   ECHO_GO      the channel goes to 0 in FADE_ECHO_RAMP; what was heard in the last `delay` samples comes FADE_ECHO_BACK as loud, that
 *                again FADE_ECHO_BACK as loud and so on, FADE_ECHO_TIMES times, the last time down to nothing. Then it is off by itself.
 *                Coming in and closing are one ramp, so neither the start nor the seam of a round clicks, and the two never add up
 *                to more than the song was.
 *   ECHO_LEVEL   how much of it is heard, when a hand moves the fader.
 *   ECHO_OFF     ends it: with a delay over FADE_ECHO_RAMP, with 0 at once, for a time when it has to be over long ago.
 * The ring is given to it once, long before; nothing is allocated here and nothing waits. It costs one block's filter while it
 * listens, and one read, one write and one sum for each sample while it sounds. Without a sign of life it listens no longer than FADE_LEASE_MS. */
#ifndef ECHO_DSP_H
#define ECHO_DSP_H
#define FADE_ECHO_RING  32768                    /* samples, 743 ms: one beat from 81 BPM on, else half a beat */
#define FADE_ECHO_RAMP  882                      /* 20 ms */
#define FADE_ECHO_BACK  0.6f
#define FADE_ECHO_TIMES 8
#define FADE_ECHO_LEAST 4410                     /* 100 ms: with less than that there is no echo, the channel only goes to 0 */
enum { ECHO_OFF, ECHO_LISTEN, ECHO_GO, ECHO_LEVEL };
struct fade_echo {
    uint64_t order;                              /* delay | level << 16 | what << 32 | number << 48 */
    float *ring;                                 /* FADE_ECHO_RING stereo samples; set before the first order */
    /* audio thread only */
    unsigned seq, at; int on, next, age, have, delay, n;         /* on: ECHO_LISTEN or ECHO_GO; next: listen again after it; have: samples heard so far; n: since ECHO_GO */
    fade_line level, end; fade_f2 a1[2], a2[2];
};
/* the same thread as fade_order */
static inline void fade_echo(struct fade_echo *e, int what, int delay, float level)
{
    unsigned seq = ((unsigned)(__atomic_load_n(&e->order, __ATOMIC_RELAXED) >> 48) + 1u) & 0xffffu;
    if (!seq) seq = 1;
    while (delay > FADE_ECHO_RING) delay /= 2;
    level = level >= 1.0f ? 1.0f : level > 0.0f ? level : 0.0f;
    __atomic_store_n(&e->order, (uint64_t)(delay < 0 ? 0 : delay) | (uint64_t)(level * 65535.0f + 0.5f) << 16 | (uint64_t)what << 32 | (uint64_t)seq << 48, __ATOMIC_RELEASE);
}
static inline void echo_close(struct fade_echo *e) { e->next = 0; if (e->on == ECHO_GO) fade_aim(&e->end, 0.0f, FADE_ECHO_RAMP); else e->on = 0; }
static inline int echo_order(struct fade_echo *e)        /* the audio thread: 1 = the song itself goes now */
{
    uint64_t w = __atomic_load_n(&e->order, __ATOMIC_ACQUIRE); int what = (int)(w >> 32 & 0xff), delay = (int)(w & 0xffff);
    if ((unsigned)(w >> 48) == e->seq) return 0;
    e->seq = (unsigned)(w >> 48);
    float level = (float)(w >> 16 & 0xffff) / 65535.0f;
    if (what == ECHO_LISTEN) {
        e->age = 0;
        if (e->on == ECHO_GO) e->next = 1;
        else if (!e->on && e->ring) { e->on = ECHO_LISTEN; e->have = 0; for (int s = 0; s < 2; s++) e->a1[s] = e->a2[s] = F2_ZERO; }
    } else if (what == ECHO_GO) {
        while (delay > e->have) delay /= 2;
        if (e->on == ECHO_LISTEN && delay >= FADE_ECHO_LEAST) {
            e->on = ECHO_GO; e->next = 0; e->n = 0; e->delay = delay;
            e->level = (fade_line){ level, level, 0, 0 }; e->end = (fade_line){ 1, 1, 0, 0 };
        } else if (e->on == ECHO_LISTEN) e->on = 0;
        return 1;
    } else if (what == ECHO_LEVEL) { if (e->on == ECHO_GO) fade_aim(&e->level, level, FADE_ECHO_RAMP); }
    else if (delay) echo_close(e); else e->on = e->next = 0;
    return 0;
}
static inline void echo_listen(struct fade_echo *e, const float *x, int n)       /* what the channel has now goes into the ring */
{
    if (e->on == ECHO_GO && e->n >= FADE_ECHO_RAMP) return;
    if (e->on == ECHO_LISTEN && (e->age += n) > FADE_LEASE_MS * (FADE_RATE / 100) / 10) { e->on = 0; return; }
    const fade_filter f = fade_filter_at(FADE_BASS_HZ, 1.41421356f); fade_f2 sum = F2_ZERO;
    for (int i = 0; i < n; i++) {
        fade_f2 y = F2_LOAD(x + 2 * i), band, low;
        for (int s = 0; s < 2; s++) { fade_split(&f, y, &e->a1[s], &e->a2[s], &band, &low); y = F2_SUB(y, F2_ADD(F2_MUL(band, f.k), low)); }
        if (e->on == ECHO_GO) y = F2_MUL(y, e->n + i < FADE_ECHO_RAMP ? 1.0f - (float)(e->n + i) / FADE_ECHO_RAMP : 0.0f);
        sum = F2_ADD(sum, F2_MUL(y, 1e-3f));
        F2_STORE(e->ring + 2 * ((e->at + (unsigned)i) % FADE_ECHO_RING), y);
    }
    if (!fade_sane(sum, sum) || !fade_sane(e->a1[0], e->a2[0]) || !fade_sane(e->a1[1], e->a2[1])) {      /* no number: silence in its place */
        for (int s = 0; s < 2; s++) e->a1[s] = e->a2[s] = F2_ZERO;
        for (int i = 0; i < n; i++) F2_STORE(e->ring + 2 * ((e->at + (unsigned)i) % FADE_ECHO_RING), F2_ZERO);
    }
    if (e->on == ECHO_LISTEN) { e->at += (unsigned)n; e->have = e->have + n > FADE_ECHO_RING ? FADE_ECHO_RING : e->have + n; }
}
static inline void echo_sound(struct fade_echo *e, float *x, int n)      /* on top of the channel, which is at 0 or on its way there */
{
    if (e->on != ECHO_GO) return;
    const int coming = e->n < FADE_ECHO_RAMP;    /* echo_listen has written this block too */
    if (e->n >= (FADE_ECHO_TIMES - 1) * e->delay && e->end.to != 0.0f) fade_aim(&e->end, 0.0f, e->delay);
    for (int i = 0; i < n; i++) {
        float *to = e->ring + 2 * ((e->at + (unsigned)i) % FADE_ECHO_RING), by = FADE_ECHO_BACK;
        if (coming && e->n + i < FADE_ECHO_RAMP) by *= (float)(e->n + i) / FADE_ECHO_RAMP;
        fade_f2 y = F2_MUL(F2_LOAD(e->ring + 2 * ((e->at + (unsigned)i - (unsigned)e->delay) % FADE_ECHO_RING)), by);
        F2_STORE(to, coming ? F2_ADD(F2_LOAD(to), y) : y);
        F2_STORE(x + 2 * i, F2_ADD(F2_LOAD(x + 2 * i), F2_MUL(y, fade_next(&e->level) * fade_next(&e->end))));
    }
    e->at += (unsigned)n; e->n += n;
    if (e->end.to == 0.0f && !e->end.left) { e->on = e->next ? ECHO_LISTEN : 0; e->next = e->have = e->age = 0; for (int s = 0; s < 2; s++) e->a1[s] = e->a2[s] = F2_ZERO; }
}
#endif
