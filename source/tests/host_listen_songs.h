/* host_listen_songs.h -- ExtendRR: the songs of host_listen_test.c, a minute each, whose sound says its own place.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "wav": a triangle that goes round once in 100 ms, on a height that rises with each 100 ms: from any 500 samples the place comes out to a
 * millisecond, and there is no step in it. "mp3": every frame holds its own number (the stand-in decoder gives it back as the sound).
 */
#ifndef HOST_LISTEN_SONGS_H
#define HOST_LISTEN_SONGS_H
static char s_dir[200];
static const char *song_path(const char *f) { static __thread char p[4][300]; static __thread int i; i = (i + 1) & 3; snprintf(p[i], sizeof p[i], "%s/%s", s_dir, f); return p[i]; }
static void song_dir(const char *n) { mkdir(song_path(n), 0755); }
static void song_write(const char *f, const uint8_t *b, size_t n) { FILE *o = fopen(song_path(f), "wb"); fwrite(b, 1, n, o); fclose(o); }
static uint8_t *song_read(const char *f, size_t *n) { FILE *o = fopen(song_path(f), "rb"); fseek(o, 0, SEEK_END); *n = (size_t)ftell(o); rewind(o); uint8_t *b = malloc(*n + 1); *n = fread(b, 1, *n, o); fclose(o); return b; }

/* The sound at frame i: a slow ramp, 20 to 20020 in 60 s, so its value is the place; a sample step of it is far below what a click is */
static int song_at(double sec) { return 20 + (int)(sec * 500 + 0.5); }
static int place_of(const char *kind, const int16_t *x, int rate)
{
    if (kind[0] == 'm') return (int)((int64_t)x[0] * 1152 * 1000 / rate);
    double s = 0; for (int i = 0; i < 64; i++) s += x[2 * i];
    return (int)((s / 64 - 20) * 2 - 31.5 * 1000 / rate);
}
static uint8_t *s_w; static uint32_t s_acc; static int s_nacc;
static void s_bits(uint32_t v, int n) { for (int i = n - 1; i >= 0; i--) { s_acc = (s_acc << 1 | (v >> i & 1)) & 0xff; if (++s_nacc == 8) { *s_w++ = (uint8_t)s_acc; s_nacc = 0; } } }
static uint8_t s_crc8(const uint8_t *p, size_t n) { uint8_t c = 0; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 7 : c << 1); } return c; }
static uint16_t s_crc16(const uint8_t *p, size_t n) { uint16_t c = 0; while (n--) { c ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x8005 : c << 1); } return c; }
static void le(uint8_t **w, uint32_t v, int n) { for (int i = 0; i < n; i++) *(*w)++ = (uint8_t)(v >> (8 * i)); }
static void be(uint8_t **w, uint32_t v, int n) { while (n--) *(*w)++ = (uint8_t)(v >> (8 * n)); }

static void make_wav(const char *f, int rate, int bits, int flt)
{
    const uint32_t n = (uint32_t)rate * 60, data = n * 2 * (uint32_t)bits / 8; uint8_t *b = malloc(data + 200), *w = b;
    memcpy(w, "RIFF", 4); w += 4; le(&w, data + 60, 4); memcpy(w, "WAVELIST", 8); w += 8; le(&w, 11, 4); memset(w, 7, 12); w += 12;     /* an odd part first */
    memcpy(w, "fmt ", 4); w += 4; le(&w, 16, 4); le(&w, flt ? 3 : 1, 2); le(&w, 2, 2); le(&w, (uint32_t)rate, 4); le(&w, (uint32_t)(rate * bits / 4), 4); le(&w, (uint32_t)bits / 4, 2); le(&w, (uint32_t)bits, 2);
    memcpy(w, "data", 4); w += 4; le(&w, data, 4);
    for (uint32_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) {
        const int v = song_at((double)i / rate);
        if (flt) { float x = (float)v / 32767.f + 1e-6f; memcpy(w, &x, 4); w += 4; } else le(&w, (uint32_t)v << (bits - 16), bits / 8);
    }
    song_write(f, b, (size_t)(w - b)); free(b);
}
static void make_aiff(const char *f)
{
    const uint32_t n = 44100 * 60, data = n * 4; uint8_t *b = malloc(data + 200), *w = b;
    memcpy(w, "FORM", 4); w += 4; be(&w, data + 46, 4); memcpy(w, "AIFFCOMM", 8); w += 8; be(&w, 18, 4); be(&w, 2, 2); be(&w, n, 4); be(&w, 16, 2); be(&w, 0x400e, 2); be(&w, 0xac440000u, 4); be(&w, 0, 4);
    memcpy(w, "SSND", 4); w += 4; be(&w, data + 8, 4); be(&w, 0, 8);
    for (uint32_t i = 0; i < n; i++) { be(&w, (uint32_t)song_at(i / 44100.0), 2); be(&w, (uint32_t)song_at(i / 44100.0), 2); }
    song_write(f, b, (size_t)(w - b)); free(b);
}
static void make_flac(const char *f)             /* plain blocks, no table to jump by: dr_flac has to look for the place */
{
    enum { BLK = 4096 }; const int blocks = 44100 * 60 / BLK + 1; uint8_t *b = malloc((size_t)blocks * (BLK * 4 + 64) + 100); s_w = b; memcpy(s_w, "fLaC", 4); s_w += 4; s_acc = 0; s_nacc = 0;
    s_bits(0x80, 8); s_bits(34, 24); s_bits(BLK, 16); s_bits(BLK, 16); s_bits(0, 24); s_bits(0, 24); s_bits(44100, 20); s_bits(1, 3); s_bits(15, 5); s_bits(0, 4); s_bits((uint32_t)blocks * BLK, 32); for (int i = 0; i < 16; i++) s_bits(0, 8);
    for (int k = 0; k < blocks; k++) {
        uint8_t *at = s_w;
        s_bits(0x3ffe, 14); s_bits(0, 2); s_bits(12, 4); s_bits(9, 4); s_bits(1, 4); s_bits(4, 3); s_bits(0, 1);
        if (k < 128) s_bits((uint32_t)k, 8); else { s_bits(0xc0 | (uint32_t)k >> 6, 8); s_bits(0x80 | ((uint32_t)k & 63), 8); }
        s_bits(s_crc8(at, (size_t)(s_w - at)), 8);
        for (int c = 0; c < 2; c++) { s_bits(2, 8); for (int i = 0; i < BLK; i++) s_bits((uint32_t)song_at((k * BLK + i) / 44100.0) & 0xffff, 16); }
        s_bits(s_crc16(at, (size_t)(s_w - at)), 16);
    }
    song_write(f, b, (size_t)(s_w - b)); free(b);
}
/* kind: 0 one bit rate, 1 many with the encoder's table, 2 many without */
static void make_mp3(const char *f, int kind)
{
    static const int KBIT[4] = { 128, 192, 256, 320 }, CODE[4] = { 9, 11, 13, 14 }; enum { N = 2297 }; uint8_t *b = calloc(1, N * 1100 + 90000), *w = b; static uint32_t at[N + 1];
    if (!kind) { memcpy(w, "ID3\3\0\0", 6); w += 6; be(&w, 0x00020420, 4); memset(w, 0xff, 0x8000 + 512 + 32 + 4); w = b + 10 + (2 << 14 | 4 << 7 | 0x20); }      /* a cover full of 0xff bytes */
    uint8_t *table = w; if (kind == 1) { be(&w, 0xfffb9064u, 4); w = table + 417; }
    const uint8_t *first = w; double pad = 0;
    for (int k = 0; k < N; k++) {
        const int q = kind ? (k / 300) % 4 : 0; const double len = 144.0 * KBIT[q] * 1000 / 44100; int n = (int)len, more = 0;
        pad += len - n; if (pad >= 1) { pad -= 1; more = 1; }
        at[k] = (uint32_t)(w - first);
        w[0] = 0xff; w[1] = 0xfb; w[2] = (uint8_t)(CODE[q] << 4 | more << 1); w[3] = 0x64; w[50] = 0x5a; w[51] = (uint8_t)(k >> 8); w[52] = (uint8_t)k;
        w += n + more;
    }
    at[N] = (uint32_t)(w - first);
    if (kind == 1) {
        uint8_t *t = table + 4 + 32; memcpy(t, "Xing", 4); t += 4; be(&t, 7, 4); be(&t, N, 4); be(&t, at[N] + 417, 4);
        for (int i = 0; i < 100; i++) *t++ = (uint8_t)((double)at[N * i / 100] * 256 / at[N]);
    }
    memcpy(w, "TAG", 3); w += 128;
    song_write(f, b, (size_t)(w - b)); free(b);
}
static void make_anlz(const char *dir, int phrases, int by)        /* by: ms the DJ moved the beats by with GRID ADJUST */
{
    static uint8_t b[4000]; uint8_t *w = b; char f[64];
    song_dir(dir);
    memcpy(w, "PMAI", 4); w += 4; be(&w, 28, 4); be(&w, 0, 4); w = b + 28; memcpy(w, "PPTH", 4); w += 4; be(&w, 16, 4); be(&w, 20, 4); be(&w, 4, 4); be(&w, 0, 4);
    memcpy(w, "PQTZ", 4); w += 4; be(&w, 24, 4); be(&w, 24 + 8 * 120, 4); be(&w, 0, 4); be(&w, 8, 2); be(&w, (uint16_t)by, 2); be(&w, 120, 4);
    for (uint32_t i = 0; i < 120; i++) { be(&w, i % 4 + 1, 2); be(&w, 12000, 2); be(&w, 100 + 500 * i, 4); }
    snprintf(f, sizeof f, "%s/ANLZ0000.DAT", dir); song_write(f, b, (size_t)(w - b));
    if (!phrases) return;
    w = b + 28; memcpy(w, "PSSI", 4); w += 4; be(&w, 32, 4); be(&w, 32 + 24 * 4, 4); be(&w, 24, 4); be(&w, 4, 2); be(&w, 1, 2); be(&w, 0, 6); be(&w, 121, 2); be(&w, 0, 4);
    static const uint8_t KIND[4] = { 1, 2, 5, 6 }; static const uint8_t AT[4] = { 1, 33, 65, 97 };                     /* mood high: intro, up, chorus, outro */
    for (int i = 0; i < 4; i++) { uint8_t *e = w; memset(e, 0, 24); be(&w, (uint32_t)i + 1, 2); be(&w, AT[i], 2); be(&w, KIND[i], 2); w = e + 24; }
    snprintf(f, sizeof f, "%s/ANLZ0000.EXT", dir); song_write(f, b, (size_t)(w - b));
}
static void songs_make(void)
{
    snprintf(s_dir, sizeof s_dir, "/tmp/listenXXXXXX"); if (!mkdtemp(s_dir)) exit(9);
    make_wav("s16.wav", 44100, 16, 0); make_wav("s24.wav", 44100, 24, 0); make_wav("f32.wav", 48000, 32, 1); make_aiff("s16.aif"); make_flac("s.flac");
    make_mp3("cbr.mp3", 0); make_mp3("vbr.mp3", 1); make_mp3("bare.mp3", 2); make_anlz("a", 1, 0); make_anlz("b", 0, 0); make_anlz("d", 1, 37); make_anlz("e", 1, -152);
    struct m4a m = { 2584, 44100, 2, 0, 0, 21, 60000, 0, 2, 0 }; uint32_t n; uint8_t *b = m4a_make(&m, &n); song_write("first.m4a", b, n); free(b);
    m.table_last = 1; b = m4a_make(&m, &n); song_write("last.m4a", b, n); free(b);
    uint8_t x[2000]; memset(x, 'x', sizeof x); song_write("text", x, sizeof x); memcpy(x, "\0\0\0\40ftypM4A ", 12); song_write("m4a", x, sizeof x);
}
#endif
