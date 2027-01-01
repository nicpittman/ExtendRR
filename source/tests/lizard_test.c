/* lizard_test.c -- ExtendRR: the Lizard button's sound and its check of the file (lizard_voice.h, lizard_wav.h), nothing else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdlib.h>
#include "../src/mods/lizard/lizard_wav.h"
#include "lizard_tone.h"
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); puts(""); } } while (0)
static uint32_t g_seed = 11;
static uint32_t rnd(void) { g_seed = g_seed * 1664525u + 1013904223u; return g_seed >> 8; }
static float noise(float a) { return a * ((float)(rnd() % 20001) / 10000.f - 1.f); }

enum { FR = 22050, B = 64 };
static int16_t mono[FR], both[2 * FR];
static float was[2 * B], b[2 * B];
static struct liz_voice v;
static uint32_t pressed;
static float peak, jump, last;                                    /* of what the word adds, left; its largest step from one sample to the next */
/* one block of music of loudness a. Returns: 1 = there is more; checks what holds for every block */
static int block(float a, int on, int press)
{
    if (press) pressed++;
    for (int i = 0; i < 2 * B; i++) b[i] = was[i] = noise(a);
    int silent = v.at >= v.frames && pressed == v.seen, r = liz_run(&v, b, B, pressed, on), low = 0, over = 0;
    for (int i = 0; i < 2 * B; i++) {
        float w = b[i] - was[i], m = fabsf(was[i]);
        if (fabsf(b[i]) > (m > LIZ_TOP ? m : LIZ_TOP) + 1e-6f) over++;
        if (m > 0.2f && b[i] * was[i] < 0 && fabsf(w) > LIZ_LEVEL) low++;
        if (!(i & 1)) { peak = fmaxf(peak, fabsf(w)); jump = fmaxf(jump, fabsf(w - last)); last = w; }
    }
    if (silent) CHECK(!memcmp(b, was, sizeof b) && !r, "silent, but the block is another one");
    if (over || low) CHECK(0, "%d samples above full scale, %d far from the music", over, low);
    return r;
}
static void run(int frames, float a, int on) { for (int i = 0; i < frames; i += B) block(a, on, 0); }

static const char *say; static struct liz_at at;
static const char *wav(const uint8_t *f, int n) { uint8_t *c = malloc(n ? (size_t)n : 1); memcpy(c, f, (size_t)n); say = liz_wav(c, (uint32_t)n, &at); free(c); return say; }      /* exactly n bytes, so a look past them is seen */

int main(void)
{
    for (int i = 0; i < FR; i++) { mono[i] = tone_at(i, 0); both[2 * i] = tone_at(i, 0); both[2 * i + 1] = tone_at(i, 1); }

    /* the sound */
    liz_begin(&v, mono, FR, 1); run(FR, 1.f, 1); CHECK(v.at == FR, "V1 no press, no sound");
    CHECK(block(0, 1, 1) && fabsf(b[0] - liz_fit(0, mono[0] * (LIZ_LEVEL / 32768))) < 1e-6f && b[0] > 0.1f && b[1] == b[0], "V2 a press: it begins with the very next sample, on both sides");
    int n = 1; while (block(0, 1, 0)) n++;
    CHECK(n == FR / B && v.at == FR && peak < LIZ_LEVEL * TONE_PEAK / 32768 + 1e-4f, "V3 once, to its end: %d blocks, peak %.3f", n, peak);
    CHECK(fabsf(last) < 0.004f, "V4 a recording that is cut off at its end fades out: %.3f", last);
    float one = 0; for (int i = 1; i < FR; i++) one = fmaxf(one, fabsf((float)(mono[i] - mono[i - 1])) * (LIZ_LEVEL / 32768));
    block(0, 1, 1); run(6400, 0, 1); jump = peak = 0; uint32_t mid = v.at; block(0, 1, 1); CHECK(v.at > mid && v.out, "V5 again while it sounds: the fade first"); run(256, 0, 1);
    CHECK(v.at < 512 && v.at > 0, "V6 then from its start: %u", v.at);
    CHECK(jump <= one + LIZ_LEVEL * 0.71f && peak <= LIZ_LEVEL * TONE_PEAK / 32768 + 1e-4f, "V7 never two at once: peak %.3f", peak);
    for (int gap = 1; gap < 300; gap++) {                            /* pressed as fast as one likes, and faster */
        liz_begin(&v, both, FR, 2); v.seen = pressed; peak = 0;
        for (int i = 0; i < 1200; i++) block(gap & 1 ? 0 : 0.3f, 1, i % gap == 0);
        CHECK(peak <= LIZ_LEVEL * TONE_PEAK / 32768 + 1e-4f && v.at <= v.frames, "V8 every %d blocks: peak %.3f", gap, peak);
        n = 0; while (block(0, 1, 0)) n++;
        CHECK(v.at == FR && !v.out && !v.again, "V8 every %d blocks: it does not end", gap);
    }
    for (int d = 0; d < 4 * LIZ_FADE; d++) {                         /* a press at every place near the end */
        liz_begin(&v, mono, FR, 1); v.seen = pressed; block(0, 1, 1); v.at = (uint32_t)(FR - 1 - d); block(0, 1, 1); n = 0; while (block(0, 1, 0)) n++;
        CHECK(n >= (FR - 2 * LIZ_FADE) / B - 2, "V9 %d frames before the end: the new one is lost, %d blocks", d, n);
    }
    liz_begin(&v, mono, FR, 1); v.seen = pressed; block(0, 1, 1); run(3200, 0, 1); n = 0; while (block(0, 0, 0)) n++;
    CHECK(n <= LIZ_FADE / B + 1, "V10 switched off in the middle: gone in 3 ms, %d blocks", n);
    block(0, 0, 1); CHECK(v.at == FR && !block(0, 1, 0), "V11 a press while it is off is not kept for later");
    block(0, 1, 1); run(640, 0, 1); block(0, 1, 1); n = 0; while (block(0, 0, 0)) n++; CHECK(n <= LIZ_FADE / B + 1, "V12 off during the fade of a second press: that is over too");
    for (int i = 0; i < 400; i++) block(1.6f, 1, i % 90 == 0);       /* music that is above full scale by itself */
    for (float m = -1.5f; m <= 1.5f; m += 0.01f) for (float w = -0.8f; w <= 0.8f; w += 0.01f) {
        float f = liz_fit(m, w), top = fmaxf(fabsf(m), LIZ_TOP);
        CHECK(fabsf(m + f) <= top + 1e-6f && f * w >= 0 && fabsf(f) <= fabsf(w) + 1e-6f, "V13 music %.2f and word %.2f: %.4f", m, w, f);
        if (fabsf(m) + 2 * fabsf(w) < LIZ_TOP) CHECK(f == w, "V14 with room it is as it is");
    }
    CHECK(liz_fit(NAN, 0.5f) == 0 && liz_fit(INFINITY, 0.5f) == 0, "V15 a sample that is no number is left alone");
    block(0, 1, 1); v.at = 100; for (int i = 0; i < 2 * B; i++) b[i] = NAN; liz_run(&v, b, B, pressed, 1); CHECK(isnan(b[0]) && v.at == 100 + B, "V16 and it goes on");
    pressed = 0xffffffffu; liz_begin(&v, mono, FR, 1); v.seen = pressed - 1; block(0, 1, 0); CHECK(v.at == B, "V17"); block(0, 1, 1); CHECK(pressed == 0 && v.out, "V18 the count of presses starts again at 0");

    /* the file */
    static uint8_t f[LIZ_MOST * 8 + 9000]; int len;
    len = tone_wav(f, FR, 1, 16, 44100, 0); CHECK(!wav(f, len) && at.from == 44 && at.frames == FR && at.ch == 1, "W1 mono: %s", say);
    len = tone_wav(f, FR, 2, 16, 44100, 333); CHECK(!wav(f, len) && at.from == 44 + 342 && at.frames == FR && at.ch == 2, "W2 stereo, with names before the sound: %s", say);
    CHECK((len = tone_wav(f, LIZ_MOST, 2, 16, 44100, 8000)) <= LIZ_BYTES && !wav(f, len) && at.frames == LIZ_MOST, "W3 10 s stereo, the most: %s", say);
    len = tone_wav(f, LIZ_MOST + 1, 1, 16, 44100, 0); CHECK(!wav(f, len) && at.frames == LIZ_MOST, "W4 longer than 10 s: the first 10 s");
    len = tone_wav(f, FR, 1, 24, 44100, 0); CHECK(wav(f, len), "W5 24 bit");
    len = tone_wav(f, FR, 1, 16, 48000, 0); CHECK(wav(f, len), "W6 48 kHz");
    len = tone_wav(f, 5000, 3, 16, 44100, 0); CHECK(wav(f, len), "W7 three channels");
    len = tone_wav(f, 100, 1, 16, 44100, 0); CHECK(wav(f, len), "W8 next to nothing in it");
    len = tone_wav(f, FR, 1, 16, 44100, 0); memset(f + 40, 0xff, 4); CHECK(!wav(f, len) && at.frames == FR, "W9 a length that is too large: what there is");
    f[20] = 3; CHECK(wav(f, len), "W10 not PCM");
    CHECK(wav((const uint8_t *)"ID3", 3) && wav(f, 0) && wav((const uint8_t *)"RIFFxxxxWAVE", 12), "W11 another file, an empty one");
    len = tone_wav(f, 600, 2, 16, 44100, 20);
    for (int k = 0; k < len; k++) { wav(f, k); CHECK(say || (at.from + at.frames * 2u * (unsigned)at.ch <= (unsigned)k), "W12 cut off after %d bytes", k); }
    for (int t = 0; t < 200000; t++) {                               /* anything at all in the head */
        uint8_t was_[80]; memcpy(was_, f, 80); for (int k = 1 + (int)(rnd() % 6); k > 0; k--) f[rnd() % 80] = rnd() & 1 ? (uint8_t)rnd() : 0xff;
        wav(f, len); if (!say) CHECK(at.from <= (unsigned)len && at.frames * 2u * (unsigned)at.ch <= (unsigned)len - at.from && at.frames <= LIZ_MOST && (at.ch == 1 || at.ch == 2), "W13 a broken head is believed");
        memcpy(f, was_, 80);
    }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
