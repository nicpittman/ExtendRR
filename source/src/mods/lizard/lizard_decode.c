/* lizard_decode.c -- ExtendRR: a short sound file as samples (lizard_decode.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All through the decoder of the extra decks (mods/decks/xd_dec.c). Where the build is without it, every such file is refused; a plain
 * 16 bit WAV needs none of this (lizard_wav.h).
 */
#include "../../core/xrr.h"
#include "../decks/xd_read.h"
#include "lizard_decode.h"
#include "lizard_wav.h"

XRR_MAY_LACK(xd_dec_open);      /* the Studio is without it */

/* Decoded in one go into memory of its own (10 s of MP3: expected 0.12 s). NULL: bad says why */
static int16_t *decode(const uint8_t *f, uint32_t n, uint32_t *frames, const char **bad)
{
    static struct xd_dec d; static xd_f2 b[1152];
    const volatile uint32_t got = n;
    int16_t *o = NULL; uint32_t at = 0; int k = 0;
    *bad = "it is no WAV, MP3, FLAC or AIFF with 44.1 or 48 kHz";
    if (!xd_dec_open || xd_dec_open(&d, f, n, &got) != XD_OK) return NULL;
    uint32_t most = d.rate == 48000 ? LIZ_MOST / 441 * 480 : LIZ_MOST;       /* the first 10 s of a longer one */
    if (d.frames < most) most = d.frames;
    *bad = most < LIZ_LEAST ? "there is no sound in it" : NULL;
    if ((d.rate != LIZ_RATE && d.rate != 48000)) *bad = "it is not 44.1 or 48 kHz";
    if (!*bad && !(o = malloc((size_t)most * 4))) *bad = "no memory for it";
    while (!*bad && at < most && (k = xd_dec_read(&d, at, b, most - at < 1152 ? (int)(most - at) : 1152)) > 0) {
        for (int i = 0; i < 2 * k; i++) { float v = (&b[0].l)[i] * 32767; o[2 * at + (uint32_t)i] = (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v == v ? v : 0); }      /* no number: silence */
        at += (uint32_t)k;
    }
    int k48 = d.rate == 48000;
    xd_dec_close(&d);
    if (*bad || at < LIZ_LEAST) { if (!*bad) *bad = "it cannot be decoded"; free(o); return NULL; }
    if (k48) {                                              /* to 44.1 kHz in place: what is read is always further on than what is written */
        uint32_t to = 0;
        for (uint64_t p; (p = (uint64_t)to * 480) / 441 + 1 < at; to++) {
            uint32_t w = (uint32_t)(p / 441); int part = (int)(p % 441);
            for (int c = 0; c < 2; c++) o[2 * to + (uint32_t)c] = (int16_t)((o[2 * w + (uint32_t)c] * (441 - part) + o[2 * w + 2 + (uint32_t)c] * part) / 441);
        }
        at = to;
    }
    *frames = at;
    return o;
}

int16_t *liz_decode(const uint8_t *f, uint32_t n, uint32_t *frames, const char **bad)
{
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;      /* the decoder's own memory above is there once */
    pthread_mutex_lock(&one);
    int16_t *o = decode(f, n, frames, bad);
    pthread_mutex_unlock(&one);
    return o;
}
