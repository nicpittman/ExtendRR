/* harness_phrases.c -- ExtendRR bench: rekordbox's phrases beside a track's waveform (included by harness.c after
 * write_anlz; the reader's own test is host_phrases_test.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static void phb16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void phb32(uint8_t *p, uint32_t v) { phb16(p, v >> 16); phb16(p + 2, v & 0xffff); }
static void phr_save(const char *dir, const char *name, uint8_t *f, uint32_t n)
{
    char path[600]; snprintf(path, sizeof path, "%s/%s", dir, name);
    phb32(f + 8, n); FILE *o = fopen(path, "wb"); fwrite(f, 1, n, o); fclose(o);
}
/* write_anlz's folder for the track tp gets a grid of beats beats (500 ms each) and an ANLZ0000.EXT with n phrases, masked as
 * rekordbox does it: at[i] = the beat it begins on, from 1; kind[i] = rekordbox's number for a track of mood high */
static void phr_files(const char *dir, const char *tp, unsigned beats, const uint16_t *at, const uint8_t *kind, unsigned n)
{
    static const uint8_t M[19] = { 0xcb, 0xe1, 0xee, 0xfa, 0xe5, 0xee, 0xad, 0xee, 0xe9, 0xd2, 0xe9, 0xeb, 0xe1, 0xe9, 0xf3, 0xe8, 0xe9, 0xf4, 0xe1 };
    static uint8_t f[65536]; uint32_t L = (uint32_t)strlen(tp) + 1, h = 28 + 16 + 2 * L, e = h;
    memset(f, 0, sizeof f); memcpy(f, "PMAI", 4); phb32(f + 4, 28);
    memcpy(f + 28, "PPTH", 4); phb32(f + 32, 16); phb32(f + 36, 16 + 2 * L); phb32(f + 40, 2 * L);
    for (uint32_t i = 0; i < L; i++) f[45 + 2 * i] = (uint8_t)tp[i];
    memcpy(f + e, "PQTZ", 4); phb32(f + e + 4, 24); phb32(f + e + 8, 24 + 8 * beats); phb32(f + e + 20, beats); e += 24;
    for (unsigned i = 0; i < beats; i++, e += 8) { phb16(f + e, i % 4 + 1); phb16(f + e + 2, 12000); phb32(f + e + 4, i * 500); }
    phr_save(dir, "ANLZ0000.DAT", f, e);
    memset(f + h, 0, sizeof f - h); e = h;
    memcpy(f + e, "PWV3", 4); phb32(f + e + 4, 24); phb32(f + e + 8, 5000); e += 5000;
    uint8_t *t = f + e; uint32_t size = 32 + 24 * n;
    memcpy(t, "PSSI", 4); phb32(t + 4, 32); phb32(t + 8, size); phb32(t + 12, 24); phb16(t + 16, n); phb16(t + 18, 1); phb16(t + 26, beats + 1);
    for (unsigned i = 0; i < n; i++) { phb16(t + 32 + 24 * i, i + 1); phb16(t + 34 + 24 * i, at[i]); phb16(t + 36 + 24 * i, kind[i]); }
    for (uint32_t i = 18; i < size; i++) t[i] ^= (uint8_t)(M[(i - 18) % 19] + n);
    phr_save(dir, "ANLZ0000.EXT", f, e + size);
}
/* wave3: the track of deck 1 */
static void phr_wave3(const char *dir, const char *tp)
{
    static const uint16_t AT[5] = { 1, 33, 97, 113, 145 }; static const uint8_t KIND[5] = { 1, 2, 3, 5, 6 };
    phr_files(dir, tp, 200, AT, KIND, 5);
}
