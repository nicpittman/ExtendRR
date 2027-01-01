/* host_mp4_test.c -- ExtendRR: host test of src/platform/mp4.c (where the frames of an .m4a are) and aac.c (one frame after the other, and jumps).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The decoder is a stand-in (host_aac.h). That the player's own one gives the right sound: tests/aac_player_test.sh, which needs your own firmware.
 */
#include "host.h"
#include "host_aac.h"
struct file { const uint8_t *p; uint32_t size, here; long asked; int wild; };
static const uint8_t *get(void *who, uint32_t at, uint32_t want)
{
    struct file *f = who; static uint8_t b[64]; f->asked++;                /* a copy of its own, so that reading past `want` or keeping the pointer is seen */
    if (!want || want > 64 || at > f->size || want > f->size - at) { f->wild++; return NULL; }
    if (at + want > f->here) return NULL;
    memset(b, 0xdd, sizeof b); memcpy(b, f->p + at, want); return b;
}
static int right(const struct mp4_song *s, const struct file *f, int frames)       /* every frame holds its own number */
{
    if ((int)s->n != frames) return 0;
    for (int k = 0; k < frames; k++) { const uint8_t *p = f->p + s->f[k].at; if (s->f[k].at + s->f[k].len > f->size || (int)(p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]) != k) return 0; }
    return 1;
}
int main(void)
{
    static const struct m4a KIND[] = { { 1300, 44100, 2, 0, 0, 21, 5000, 0, 2, 0 }, { 1300, 48000, 2, 1, 0, 21, 100, 0, 2, 0 }, { 1300, 44100, 1, 0, 1, 1, 0, 0, 2, 0 }, { 40, 44100, 2, 1, 1, 100, 0, 1, 2, 0 }, { 42, 44100, 2, 0, 0, 21, 0, 0, 2, 0 } };
    int ok = 1; uint32_t size; uint8_t *p; struct mp4_song s; struct file f;
    for (unsigned i = 0; i < sizeof KIND / sizeof *KIND; i++) {
        p = m4a_make(&KIND[i], &size); f = (struct file){ p, size, size, 0, 0 }; const int rc = mp4_open(&s, size, get, &f);
        if (rc || !right(&s, &f, KIND[i].frames) || (int)s.rate != KIND[i].rate || s.ch != KIND[i].ch || f.wild) { ok = 0; printf("     song %u: rc %d, %u frames, wild %d\n", i, rc, s.n, f.wild); }
        mp4_close(&s); free(p);
    }
    CHECK(ok, "M1 every frame is found: the table first or last, long places, one length for all, pieces of 1 to 100 frames");
    struct m4a no[] = { KIND[0], KIND[0], KIND[0], KIND[0] }; no[0].drm = 1; no[1].kind = 5; no[2].rate = 32000; no[3].ch = 6; ok = 1;
    for (int i = 0; i < 4; i++) { p = m4a_make(&no[i], &size); f = (struct file){ p, size, size, 0, 0 }; ok &= mp4_open(&s, size, get, &f) == MP4_OTHER && !s.f; free(p); }
    CHECK(ok, "M2 copy protection, HE-AAC, another rate and six channels: not this one, and nothing is kept");

    /* it comes in from a slow stick */
    ok = 1;
    for (int last = 0; last < 2; last++) {
        struct m4a m = KIND[0]; m.table_last = last; p = m4a_make(&m, &size); f = (struct file){ p, size, 0, 0, 0 }; uint32_t opened = 0;
        for (uint32_t here = 64; ; here = here + 4096 > size ? size : here + 4096) { f.here = here; const int rc = mp4_open(&s, size, get, &f); if (!rc) { opened = here; break; } if (rc != MP4_WAIT || here == size) { ok = 0; break; } }
        printf("     table %s: opened with %u of %u bytes here\n", last ? "last" : "first", opened, size); ok &= last ? opened > size - 16384 : opened < 32768; ok &= !f.wild; mp4_close(&s); free(p);
    }
    CHECK(ok, "M3 it says WAIT until its table is here, and never that the song is none");

    /* sound */
    static int16_t out[2048]; struct aac a;
    p = m4a_make(&KIND[0], &size); f = (struct file){ p, size, size, 0, 0 }; ok = !mp4_open(&s, size, get, &f) && !aac_open(&a, s.rate, s.ch);
    for (uint32_t k = 0; ok && k < s.n; k++) { ok = !aac_read(&a, &s, k, get, &f, out); for (int i = 0; i < 1024; i += 341) ok &= out[2 * i] == AAC_SOUND(k * 1024 + (unsigned)i) && out[2 * i + 1] == out[2 * i]; }
    CHECK(ok && t_aac_inits == 1 && t_aac_frames == 1300, "M4 from the beginning to the end: each frame once, and the first one is the song's beginning");
    srand(5); ok = 1; for (int i = 0; ok && i < 500; i++) { const uint32_t k = (uint32_t)rand() % s.n; ok = !aac_read(&a, &s, k, get, &f, out) && out[0] == AAC_SOUND(k * 1024); }
    CHECK(ok, "M5 500 jumps: right from the first sample, as a jump begins two frames before its place");
    f.here = s.f[700].at + 10; ok = aac_read(&a, &s, 699, get, &f, out) == 0 && aac_read(&a, &s, 700, get, &f, out) == -1 && aac_read(&a, &s, 700, get, &f, out) == -1; f.here = size; const int was = t_aac_inits;
    CHECK(ok && !aac_read(&a, &s, 700, get, &f, out) && out[0] == AAC_SOUND(700 * 1024) && t_aac_inits == was, "M6 a frame that is not here yet: asked again, it goes on without a new beginning");
    p[s.f[800].at] = 0xff; ok = !aac_read(&a, &s, 799, get, &f, out) && !aac_read(&a, &s, 800, get, &f, out) && !out[0] && !out[2047]; aac_read(&a, &s, 801, get, &f, out);
    CHECK(ok && !aac_read(&a, &s, 802, get, &f, out) && out[0] == AAC_SOUND(802 * 1024), "M7 a damaged frame is silent, and the song goes on after it");
    s.f[900].len = 5000; ok = !aac_read(&a, &s, 900, get, &f, out) && !out[0] && aac_read(&a, &s, s.n, get, &f, out) == -1; aac_close(&a); aac_close(&a);
    CHECK(ok && !a.room, "M8 a frame that is too long is not given to the decoder; behind the end there is none; closed twice");
    mp4_close(&s); t_aac_ch = 1; struct m4a one = KIND[2]; free(p); p = m4a_make(&one, &size); f = (struct file){ p, size, size, 0, 0 };
    ok = !mp4_open(&s, size, get, &f) && !aac_open(&a, s.rate, s.ch) && !aac_read(&a, &s, 3, get, &f, out); for (int i = 0; i < 1024; i++) ok &= out[2 * i] == AAC_SOUND(3 * 1024 + i) && out[2 * i + 1] == out[2 * i];
    CHECK(ok, "M9 mono comes out on both sides"); aac_close(&a); mp4_close(&s); free(p);

    /* somebody else's data */
    struct m4a small = { 60, 44100, 2, 0, 0, 7, 40, 0, 2, 0 }; int opened = 0, wild = 0, out_of = 0; uint8_t *good = m4a_make(&small, &size); p = malloc(size); long most = 0;
    for (int i = 0; i < 60000; i++) {
        memcpy(p, good, size); uint32_t cut = size; for (int c = rand() % 4; c >= 0; c--) { const uint32_t at = (uint32_t)rand() % 900; p[at] = (uint8_t)(rand() % 3 ? rand() : rand() % 2 ? 0xff : 0); }
        if (!(rand() % 4)) cut = 8 + (uint32_t)rand() % (size - 8);
        f = (struct file){ p, cut, cut, 0, 0 };
        if (!mp4_open(&s, cut, get, &f)) { opened++; for (uint32_t k = 0; k < s.n; k++) out_of += s.f[k].at > cut || s.f[k].len > cut - s.f[k].at; }
        wild += f.wild; if (f.asked > most) most = f.asked; mp4_close(&s);
    }
    printf("     %d of 60000 damaged files still open, at most %ld looks at one\n", opened, most);
    CHECK(!wild && !out_of && opened > 1000 && most < 100000, "M10 60000 damaged files: no byte outside the file is asked for, no frame lies outside it, and it always ends");
    free(p); free(good);
    RESULT();
}
