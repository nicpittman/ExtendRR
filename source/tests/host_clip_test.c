/* host_clip_test.c -- ExtendRR: films from the stick (src/mods/clip) without a player: the reader against anything a stick may hold, the
 * sound, and picture and sound together. tools/test_host.sh runs it with the memory checker and once more with the race checker.
 * host_cliproll_test.c has the module around it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define HOST_U32
#include "host.h"
#include "../src/mods/clip/clip_show.h"
#include "clip_film.h"
#if defined(__SANITIZE_THREAD__)
#define FEW 40                                /* the race checker is slow, and this part has one thread */
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define FEW 40
#endif
#endif
#ifndef FEW
#define FEW 1
#endif

static uint32_t t_seed = 7;
static uint32_t rnd(void) { t_seed ^= t_seed << 13; t_seed ^= t_seed >> 17; t_seed ^= t_seed << 5; return t_seed; }
static struct clip_dec t_d, t_e;

/* ---- a good file ---- */
static uint8_t *t_film; static uint32_t t_size; static struct clip_file t_f;
static void good(void)
{
    static uint32_t sum[60]; int same = 1, n = 60, bad = 0, most = 0;
    CHECK(clip_crc(0, (const uint8_t *)"123456789", 9) == 0xcbf43926u, "the check sum is the one everybody has");
    t_film = film_make(n, 2000, 2, &t_size);
    const char *why = clip_open(&t_f, t_film, t_size);
    CHECK(!why && t_f.pictures == 60 && t_f.ch == 2 && t_f.frames == 132300 && !strcmp(t_f.name, "TEST FILM"), "a film is read");
    clip_dec_reset(&t_d);
    for (int i = 0; i < n; i++) { bad += clip_decode(&t_d, &t_f, (uint32_t)i) != 0; sum[i] = clip_crc(0, (const uint8_t *)t_d.pic[t_d.cur], sizeof t_d.pic[0]); }
    CHECK(!bad, "all its pictures");
    clip_dec_reset(&t_d);
    for (int k = 0; k < 300 / FEW; k++) {     /* anywhere in it */
        uint32_t to = rnd() % 60; int i, steps = 0;
        while ((i = clip_next(&t_d, &t_f, to)) >= 0) { clip_decode(&t_d, &t_f, (uint32_t)i); steps++; }
        if (steps > most) most = steps;
        same &= clip_crc(0, (const uint8_t *)t_d.pic[t_d.cur], sizeof t_d.pic[0]) == sum[to] && t_d.shown == (int)to;
    }
    CHECK(same && most <= CLIP_KEYS, "a jump to anywhere gives the same picture");
    static uint8_t rgb[CLIP_W * CLIP_H * 3]; double err = 0;
    film_rgb(rgb, t_d.shown);
    for (int i = 0; i < CLIP_W * CLIP_H; i++) for (int c = 0; c < 3; c++) { double e = (double)(t_d.pic[t_d.cur][i] >> (16 - 8 * c) & 255) - rgb[3 * i + c]; err += e * e; }
    err = 10 * log10(255 * 255 / (err / (CLIP_W * CLIP_H * 3)));
    printf("     like the one it was made of: %.1f dB\n", err);
    CHECK(err > 26, "and it is the picture that was put in");
    int16_t *a = malloc(t_f.frames * 4), b[2 * 200]; struct clip_snd s = { .next = UINT32_MAX }; double off = 0, all = 0; same = 1;
    for (uint32_t at = 0; at < t_f.frames; at += 64) clip_sound(&s, &t_f, at, a + 2 * at, t_f.frames - at < 64 ? (int)(t_f.frames - at) : 64);
    for (uint32_t i = 0; i < t_f.frames; i++) { double w = film_tone(i, 0), e = w - a[2 * i]; off += e * e; all += w * w; }
    printf("     the sound: %.1f dB over its noise\n", 10 * log10(all / off));
    CHECK(all / off > 1000, "the sound is the one that was put in");
    for (int k = 0; k < 400; k++) { uint32_t at = rnd() % t_f.frames; int m = 1 + (int)(rnd() % 200); clip_sound(&s, &t_f, at, b, m); for (int i = 0; i < 2 * m; i++) same &= b[i] == (at + (uint32_t)i / 2 < t_f.frames ? a[2 * at + (uint32_t)i] : 0); }
    CHECK(same, "and the same from anywhere in it, silence behind its end");
    free(a);
}

/* ---- anything else ---- */
static void play(const struct clip_file *f)   /* all of it, whatever it is */
{
    int16_t b[2 * 300]; struct clip_snd s = { .next = UINT32_MAX };
    clip_dec_reset(&t_d);
    for (uint32_t i = 0; i < f->pictures && i < 70; i++) clip_decode(&t_d, f, i);
    for (int k = 0; k < 20 && f->frames; k++) clip_sound(&s, f, rnd() % (f->frames + 500), b, 1 + (int)(rnd() % 300));
    clip_sound(&s, f, f->frames - 1, b, 300);
}
static void refused(void)
{
    static const struct { int at; uint32_t v; const char *what; } H[] = {
        { 0, 0, "another kind of file" }, { 6, 0x20201132, "another version" }, { 16, 401 | 240 << 16, "another width" }, { 16, 400 | 16 << 16, "another height" }, { 20, 0, "no pictures" }, { 20, 20001, "too many pictures" },
        { 20, 59, "one picture less than it says" }, { 20, 0xffffffffu, "4 billion pictures" }, { 24, 499 | 2 << 16, "too slow" }, { 24, 2501 | 2 << 16, "too fast" }, { 24, 2000 | 3 << 16, "three channels" }, { 24, 2000, "sound without channels" },
        { 28, 0, "sound without a length" }, { 28, 0xffffffffu, "sound for a day" }, { 28, 132301 + 255, "sound longer than the file" }, { 32, 0, "sound without a place" }, { 32, 63, "sound inside the head" }, { 32, 0x7fffffff, "sound behind the end" },
        { 64, 0, "the first picture inside the head" }, { 68, 0, "a picture before the one before it" }, { 72, 0x7ffffff0, "a picture behind the end" }, { 64 + 240, 0, "the end of the pictures at the start" } };
    struct clip_file f; int n = 0; char what[90];
    for (unsigned i = 0; i < sizeof H / sizeof *H; i++) {
        uint8_t *p = malloc(t_size); memcpy(p, t_film, t_size); film_u32(p + H[i].at, H[i].v);
        if (H[i].at != 8) film_seal(p, t_size);
        const char *why = clip_open(&f, p, t_size); snprintf(what, sizeof what, "refused in words: %s", H[i].what); CHECK(why && strlen(why) > 10, what); free(p);
    }
    for (uint32_t cut = 0; cut < t_size; cut += 1 + rnd() % (t_size / 200)) { uint8_t *p = malloc(cut ? cut : 1); memcpy(p, t_film, cut); n += !clip_open(&f, p, cut); free(p); }
    CHECK(!n, "a file that ends too early is refused, wherever it ends");
    for (int k = 0; k < 400 / FEW; k++) { uint8_t *p = malloc(t_size); memcpy(p, t_film, t_size); p[16 + rnd() % (t_size - 16)] ^= (uint8_t)(1 << rnd() % 8); n += !clip_open(&f, p, t_size); free(p); }
    CHECK(!n, "one wrong bit anywhere is found");
}
static void fuzz(void)
{
    int opened = 0, good = 0; struct clip_file f;
    for (int k = 0; k < 1500 / FEW; k++) {    /* a good film with wrong bytes, sealed again as if somebody meant it */
        uint8_t *p = malloc(t_size); memcpy(p, t_film, t_size);
        int hits = 1 + (int)(rnd() % 40), head = rnd() % 4 == 0;
        for (int i = 0; i < hits; i++) p[head ? 16 + rnd() % (CLIP_HEAD + 244 - 16) : CLIP_HEAD + 244 + rnd() % (t_size - CLIP_HEAD - 244)] = (uint8_t)rnd();
        film_seal(p, t_size);
        if (!clip_open(&f, p, t_size)) { opened++; play(&f); }
        free(p);
    }
    printf("     %d of %d changed films get past the look at the file\n", opened, 1500 / FEW);
    CHECK(opened > 500 / FEW, "wrong bytes in the pictures and the sound do no harm");
    clip_dec_reset(&t_d);
    for (int k = 0; k < 60000 / FEW; k++) {  /* a picture of nothing but chance, in memory of its size */
        uint32_t n = 1 + rnd() % (rnd() % 8 ? 300 : 9000); uint8_t *p = malloc(n);
        for (uint32_t i = 0; i < n; i++) p[i] = (uint8_t)(rnd() % 3 ? rnd() : rnd() % 2 * 255);
        p[0] = (uint8_t)(rnd() % 16);
        good += !clip_decode_bytes(&t_d, p, n); free(p);
    }
    printf("     %d of %d pictures of chance are pictures\n", good, 60000 / FEW);
    CHECK(1, "a picture of chance does no harm");
    int rest = 0;
    for (int i = 0; i < CLIP_W * CLIP_H; i++) rest |= (int)((t_d.pic[0][i] | t_d.pic[1][i]) >> 24);
    CHECK(!rest, "and every pixel is a colour");
}

/* ---- the sound ---- */
enum { B = 64 };
static float t_b[2 * B];
static float loud(void) { float m = 0; for (int i = 0; i < 2 * B; i++) { float a = t_b[i] < 0 ? -t_b[i] : t_b[i]; if (a > m) m = a; } return m; }
static int run(struct clip_voice *v, float music) { for (int i = 0; i < 2 * B; i++) t_b[i] = music * (i / 2 % 2 ? 1 : -1); return cv_run(v, t_b, B); }
static void voice(void)
{
    static struct clip_voice v; float last = 0, jump = 0, peak = 0; int blocks = 0;
    CHECK(!run(&v, 0.1f) && loud() == 0.1f, "no film: the music is not touched");
    cv_start(&v, &t_f, 0, 0);
    for (int k = 0; k < 3 * CLIP_RATE / B * 2; k++) {        /* twice round */
        if (k % 100 == 0) cv_alive(&v);
        if (!run(&v, 0)) break;
        for (int i = 0; i < B; i++) { float s = t_b[2 * i], d = s > last ? s - last : last - s; if (d > jump) jump = d; last = s; }
        if (loud() > peak) peak = loud();
        blocks++;
    }
    printf("     a film alone: peak %.3f, largest step %.4f\n", peak, jump);
    CHECK(blocks == 3 * CLIP_RATE / B * 2 && peak > 0.19f && peak < 0.3f, "it goes round, as loud as a voice in a song");
    CHECK(jump < 0.03f, "without a click where it begins again");
    cv_alive(&v); run(&v, 0.9f);
    CHECK(loud() == 0.9f, "over loud music it gives way, the music stays");
    float top = 0; for (int k = 0; k < 2000; k++) { if (k % 100 == 0) cv_alive(&v); run(&v, 0.4f); if (loud() > top) top = loud(); }
    CHECK(top > 0.41f && top <= 0.5601f, "both together stay below the limit");
    cv_stop(&v); run(&v, 0); run(&v, 0); run(&v, 0);
    CHECK(!run(&v, 0.1f) && loud() == 0.1f, "stopped: silent after 3 ms, and the music is not touched");
    cv_start(&v, &t_f, 44100, 0); for (int k = 0; k < 10; k++) run(&v, 0);
    CHECK(cv_place(&v) == 44100 + 640, "it starts where it is told");
    cv_start(&v, &t_f, 1000, 0);
    CHECK(cv_place(&v) == 1000, "another start: the place is the new one at once"); run(&v, 0); run(&v, 0); run(&v, 0); run(&v, 0);
    CHECK(cv_place(&v) > 1000 && cv_place(&v) < 1200, "and after a fade it is there");
    int n = 0; while (run(&v, 0) && n < 5000) n++;
    CHECK(n > 300 && n < 380, "nobody shows the picture any more: silent after half a second");
    cv_start(&v, &t_f, 0, 22050); n = 0; last = 0; while (run(&v, 0) && n < 5000) { n++; last = t_b[2 * B - 2]; }
    CHECK(n >= 22050 / B - 1 && n <= 22050 / B + 1 && last < 0.01f && last > -0.01f && CV_GET(v.ends) == 1, "a film for a while ends there, faded out");
    CHECK(!run(&v, 0.1f) && loud() == 0.1f, "and is silent then");
    cv_let_go(&v);
    CHECK(cv_free(&v) && !run(&v, 0.1f) && loud() == 0.1f, "let go: its memory may go");
}
/* Rickroll: the music goes silent under it. Two equal voices, one with music and one without: what is left of the music is the difference */
static float t_was[2 * B];
static int both(struct clip_voice *v, struct clip_voice *w, float music, float *lo, float *hi)      /* the music's level in this block, 0 to 1: from, to */
{
    int a = run(w, 0); memcpy(t_was, t_b, sizeof t_b); int b = run(v, music); *lo = 9; *hi = -9;
    for (int i = 0; i < 2 * B; i++) { float d = (t_b[i] - t_was[i]) * (i / 2 % 2 ? 1 : -1) / music; if (d < *lo) *lo = d; if (d > *hi) *hi = d; }
    return a == b || CV_GET(v->muted);
}
static int back(struct clip_voice *v, int most)            /* blocks until the music is all there again, bit for bit, and it stays so; 9999 = it does not */
{
    int n = 0; do run(v, 0.1f); while (++n < most && (CV_GET(v->muted) || loud() != 0.1f));
    for (int k = 0; k < 40; k++) { run(v, 0.1f); for (int i = 0; i < 2 * B; i++) if (t_b[i] != (i / 2 % 2 ? 0.1f : -0.1f)) return 9999; }
    return n;
}
static void go(struct clip_voice *v, const struct clip_file *f, uint32_t most) { CV_SET(v->alone, 1); cv_start(v, f, 0, most); }
static void alone(void)
{
    static struct clip_voice v, w; float lo, hi, last = 1, step = 0; int bad = 0, n = 0, same = 1; const int DOWN = CV_DOWN / B + 2, HALF = CLIP_RATE / 2 / B;
    CV_SET(v.alone, 1); run(&v, 0.1f); CHECK(loud() == 0.1f && !CV_GET(v.muted), "Rickroll before its start: the music is not touched");
    go(&v, &t_f, 0); go(&w, &t_f, 0);
    for (int k = 0; k < 60; k++) { cv_alive(&v); cv_alive(&w); same &= both(&v, &w, 0.1f, &lo, &hi); if (hi > last + 1e-4f) bad = 1; if (last - lo > step) step = last - lo; last = lo; if (hi > 1e-5f) n = k + 1; }
    printf("     the music is gone after %d blocks of 1.45 ms, at most %.3f of it in one of them\n", n, step);
    CHECK(!bad && n >= CV_DOWN / B && n <= DOWN && step < 0.04f && same, "started: the music goes down evenly in 50 ms");
    bad = 0; for (int k = 0; k < 2000; k++) { cv_alive(&v); cv_alive(&w); run(&w, 0); memcpy(t_was, t_b, sizeof t_b); run(&v, k & 1 ? 0.9f : 0.3f); bad |= memcmp(t_was, t_b, sizeof t_b) != 0; }
    CHECK(!bad, "then there is not one sample of it, and the film is as loud as over silence, however loud the music is");
    { float x[2 * B]; for (int i = 0; i < 2 * B; i++) x[i] = i % 3 ? NAN : INFINITY; cv_alive(&v); cv_run(&v, x, B); bad = 0; for (int i = 0; i < 2 * B; i++) bad |= !(x[i] > -1 && x[i] < 1); CHECK(!bad, "no numbers in the music: none of them comes through"); }
    cv_stop(&v); n = back(&v, 200); CHECK(n >= CV_DOWN / B && n <= DOWN, "stopped: the music is back in 50 ms, bit for bit");
    go(&v, &t_f, 0); for (int k = 0; k < 60; k++) run(&v, 0.1f); cv_alive(&v); run(&v, 0.1f);
    n = back(&v, 2000); printf("     nobody says it is alive: back after %d ms\n", n * B * 10 / 441); CHECK(n > HALF * 7 / 10 && n <= HALF, "a thread that hangs: the music is back within half a second");
    cv_alive(&v); for (int k = 0; k < 60; k++) { cv_alive(&v); run(&v, 0.1f); } CHECK(CV_GET(v.muted) == CV_DOWN, "it goes on after all: silent again");
    cv_let_go(&v); n = back(&v, 200); CHECK(cv_free(&v) && n <= DOWN, "the film is taken away: the music is back in 50 ms");
    cv_stop(&w); while (run(&w, 0)) continue;
    go(&v, &t_f, 22050); go(&w, &t_f, 22050); bad = 0; n = 0;
    while (!CV_GET(v.ends) && n < 5000) { cv_alive(&v); cv_alive(&w); both(&v, &w, 0.1f, &lo, &hi); bad |= n > 60 && !CV_GET(v.ends) && hi > 1e-5f; n++; }
    int m = back(&v, 200); CHECK(!bad && n >= 22050 / B && n <= 22050 / B + 2 && m <= DOWN, "it ends by itself: silent up to there, then the music comes back though nobody stopped it");
    { struct clip_file mute = t_f; mute.ch = 0; cv_let_go(&v); run(&v, 0); go(&v, &mute, 0); bad = 0; for (int k = 0; k < 200; k++) { cv_alive(&v); run(&v, 0.1f); bad |= loud() != 0.1f; } CHECK(!bad, "a film without sound mutes nothing"); cv_let_go(&v); run(&v, 0); }
    cv_let_go(&w); run(&w, 0); CV_SET(w.alone, 0); cv_start(&w, &t_f, 0, 0); CV_SET(v.alone, 0); cv_start(&v, &t_f, 0, 0); bad = 0;
    for (int k = 0; k < 300; k++) { cv_alive(&v); cv_alive(&w); both(&v, &w, 0.1f, &lo, &hi); bad |= lo < 0.9999f || hi > 1.0001f; } CHECK(!bad && !CV_GET(v.muted), "the picture CLIP in VJ View: its sound lies on top, the music is never turned down");
}
/* the owner takes films away and frees them while the sound runs */
static struct clip_voice t_v; static int t_stop;
static void *audio(void *a) { float b[2 * B] = { 0 }; (void)a; while (!__atomic_load_n(&t_stop, __ATOMIC_RELAXED)) { cv_run(&t_v, b, B); memset(b, 0, sizeof b); } return NULL; }
static void race(void)
{
    pthread_t th; pthread_create(&th, NULL, audio, NULL);
    for (int k = 0; k < 400; k++) {
        uint8_t *p = malloc(t_size); struct clip_file *f = malloc(sizeof *f); memcpy(p, t_film, t_size); clip_open(f, p, t_size);
        CV_SET(t_v.alone, k >> 1 & 1); cv_start(&t_v, f, rnd() % 100000, k & 1 ? 3000 : 0); usleep(rnd() % 1500); cv_alive(&t_v);
        if (k % 3 == 0) cv_stop(&t_v);
        cv_let_go(&t_v); while (!cv_free(&t_v)) usleep(10);
        memset(p, 0xff, t_size); free(p); free(f);
    }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELAXED); pthread_join(th, NULL);
    CHECK(1, "a film is freed while the sound runs");
}

/* ---- picture and sound together ---- */
static struct cdjv_state t_s; static struct cdjv_beat t_beat[400];
static void together(void)
{
    static struct clip_voice v; struct clip_show k = { 0 }; int start; double late = 0, early = 0; int64_t done = 0;
    long now = 5000; double shown_from = 0; int pic = -1, seen = 0;
    /* 60 s; a picture each 50 ms, sometimes 90, on the screen 15 ms after it was asked for; the sound in blocks of 64 */
    for (int i = 0; i < 1200; i++) {
        long step = rnd() % 10 ? 50 : 90;
        uint32_t at = clip_show_now(&k, &t_f, &v, 1, NULL, now, &start);
        int64_t to = (int64_t)(now + step - 5000) * 441 / 10;
        double from = (double)(now - 5000 + 15);
        if (pic >= 0 && i > 3) {              /* the one before was there from shown_from until from: its middle, against the middle of its 50 ms in the film */
            double heard = fmod((shown_from + from) / 2, 3000), own = pic * 50.0 + 25, off = own - heard;
            if (off > 1500) off -= 3000; if (off < -1500) off += 3000;
            if (off > early) early = off; if (off < late) late = off; seen++;
        }
        shown_from = from; pic = (int)clip_picture_at(&t_f, at);
        while (done < to) { run(&v, 0); done += B; }
        now += step;
    }
    printf("     over %d pictures the picture is %.0f ms before to %.0f ms behind the sound\n", seen, early, -late);
    CHECK(early < 40 && late > -40, "the picture stays with the sound");
    uint32_t was = clip_show_now(&k, &t_f, &v, 1, NULL, now, &start); CHECK(!start, "it plays on");
    CHECK(clip_show_now(&k, &t_f, &v, 1, NULL, now + 5000, &start) - was < 2500 && start, "hidden for 5 s: both go on from where they were");
    k = (struct clip_show){ 0 }; cv_stop(&v);
    CHECK(clip_show_now(&k, &t_f, &v, 0, NULL, 100, &start) == 0 && clip_show_now(&k, &t_f, &v, 0, NULL, 400, &start) == 13230 && !start && !CV_GET(v.want), "silent: its own speed from the start");
    k = (struct clip_show){ 0 }; uint32_t at = 0;
    for (int i = 0; i < 40; i++) at = clip_show_now(&k, &t_f, &v, 1, NULL, 1000 + 50 * i, &start);
    CHECK(at > 50000, "the sound does not run: the picture does");
}
static void beat(void)
{
    static struct clip_voice v; struct clip_show k = { 0 }; int start, good = 1; struct cdjv_deck *q = &t_s.deck[1];
    for (int i = 0; i < 400; i++) t_beat[i] = (struct cdjv_beat){ .ms = 200 + (uint32_t)i * 500, .in_bar = (uint8_t)((i + 2) % 4 + 1) };      /* 120 BPM, the first 1 is beat 2 */
    q->have = CDJV_PLAY | CDJV_POS | CDJV_BPM | CDJV_GRID; q->playing = 1; q->bpm_x100 = 12000; q->beats = t_beat; q->nbeats = 400; q->load_gen = 1;
    uint32_t whole = clip_frames(&t_f);       /* 3 s = 6 beats: 8 is nearer than 4 */
    for (int i = 0; i < 100; i++) {
        long ms = 1200 + 137 * i; q->pos_smp = (uint32_t)(ms * 441 / 10); uint32_t at = clip_show_now(&k, &t_f, &v, 0, &t_s, 1000 + 50 * i, &start);
        double want = fmod((ms - 1200) / 4000.0, 1) * whole, off = at - want; good &= (off < 100 && off > -100) || off > whole - 100.0;
    }
    CHECK(good && k.beats == 8, "to the beat: 3 s take 8 beats at 120 BPM and begin on a first beat");
    q->bpm_x100 = 17000; clip_show_now(&k, &t_f, &v, 0, &t_s, 6100, &start); CHECK(k.beats == 8, "the tempo slider does not change how many");
    q->load_gen = 2; clip_show_now(&k, &t_f, &v, 0, &t_s, 6150, &start); CHECK(k.beats == 8, "170 BPM: 8.5 beats are 8"); 
    q->playing = 0; uint32_t a = clip_show_now(&k, &t_f, &v, 0, &t_s, 6200, &start), b = clip_show_now(&k, &t_f, &v, 0, &t_s, 6300, &start);
    CHECK((b + whole - a) % whole == 4410, "nothing plays: on at its own speed");
    q->playing = 1; q->pos_smp = 100; CHECK(clip_show_now(&k, &t_f, &v, 0, &t_s, 6400, &start) < whole, "before the first beat: too");
    q->pos_smp = 0xfffffff0u; CHECK(clip_show_now(&k, &t_f, &v, 0, &t_s, 6450, &start) < whole, "behind the last: too");
}
int main(void)
{
    good(); refused(); fuzz(); voice(); alone(); race(); together(); beat();
    free(t_film);
    RESULT();
}
