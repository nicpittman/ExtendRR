/* aac.c -- ExtendRR platform: AAC frames to sound, with the decoder that is in the player's own program. See aac.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdlib.h>
#include <string.h>
#include "../core/xrr.h"
#include "../abi/rr108.h"
#include "peek.h"
#include "aac.h"

enum { RUN_UP = 2 };                             /* frames before a new place: each one is half made of the one before it */

int aac_known(void)
{
    static const uint32_t C[][2] = { AAC_CODE };
    static volatile int known;                   /* 1 yes, -1 no */
    if (!known) {
        int ok = 1;
        for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { uint32_t w = 0; if (rrp_peek_word(C[i][0], &w) || w != C[i][1]) ok = 0; }
        known = ok ? 1 : -1;
    }
    return known > 0;
}
static int aac_begin(struct aac *a)                  /* as the player does it at every jump: FileReadMp4::decode 0x3322c */
{
    struct aac_init p = { a->room, 0, a->rate == 48000 ? 0 : 1, 0, 0 };
    a->lib = CALL(void *(*)(struct aac_init *), A_AAC_INIT)(&p);
    return a->lib && !p.error ? 0 : -1;
}
int aac_open(struct aac *a, uint32_t rate, int ch)
{
    memset(a, 0, sizeof *a);
    if (!aac_known() || (rate != 44100 && rate != 48000) || !(a->room = calloc(1, AAC_ROOM))) return -1;
    a->rate = rate; a->ch = ch;
    if (!aac_begin(a)) return 0;
    aac_close(a);
    return -1;
}
void aac_close(struct aac *a) { free(a->room); memset(a, 0, sizeof *a); }

int aac_read(struct aac *a, const struct mp4_song *s, uint32_t k, mp4_get get, void *who, int16_t *out)
{
    if (k >= s->n || !a->lib) return -1;
    if (a->next > k || k - a->next > RUN_UP) {
        if (aac_begin(a)) return -1;
        a->next = k > RUN_UP ? k - RUN_UP : 0;
    }
    for (; a->next <= k; a->next++) {
        uint8_t in[AAC_MOST + 16]; int32_t info[4]; const struct mp4_frame *f = &s->f[a->next]; int bad = !f->len || f->len > AAC_MOST;
        for (uint32_t at = 0; !bad && at < f->len; at += 64) {             /* a copy: the decoder looks a little past the end of a frame */
            const uint32_t n = f->len - at < 64 ? f->len - at : 64; const uint8_t *p = get(who, f->at + at, n);
            if (!p) return -1;
            memcpy(in + at, p, n);
        }
        if (!bad) { memset(in + f->len, 0, 16); bad = CALL(int (*)(void *, const uint8_t *, int, int16_t *, int32_t *), A_AAC_DECODE)(a->lib, in, (int)f->len, out, info); }
        if (bad) { memset(out, 0, AAC_FRAME * 4); if (aac_begin(a)) return -1; }        /* nothing of a damaged frame goes on into the next one */
        else if (info[1] == 1) for (int i = AAC_FRAME - 1; i >= 0; i--) out[2 * i + 1] = out[2 * i] = out[i];      /* mono: 1024 numbers, then nothing */
    }
    return 0;
}
