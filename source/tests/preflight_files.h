/* preflight_files.h -- ExtendRR: made-up song files and analysis files for host_preflight_test.c. No music is in them: heads
 * that are right, and zeros or a counter where the sound would be.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t B[6 << 20]; static size_t bn;     /* the file at hand */
static void b_raw(const void *p, size_t n) { memcpy(B + bn, p, n); bn += n; }
static void b_be(uint64_t v, int n) { while (n--) B[bn++] = n < 8 ? (uint8_t)(v >> 8 * n) : 0; }
static void b_le(uint64_t v, int n) { while (n--) { B[bn++] = (uint8_t)v; v >>= 8; } }
static void b_pad(size_t n) { memset(B + bn, 0x55, n); bn += n; }

static void mk_wav(int tag, int rate, int bits, int secs)
{
    uint32_t data = (uint32_t)(rate * 2 * ((bits + 7) / 8) * secs);
    bn = 0; b_raw("RIFF", 4); b_le(36 + data, 4); b_raw("WAVEfmt ", 8); b_le(16, 4); b_le((unsigned)tag, 2); b_le(2, 2); b_le((unsigned)rate, 4); b_le(data / (unsigned)secs, 4);
    b_le((unsigned)(2 * bits / 8), 2); b_le((unsigned)bits, 2); b_raw("data", 4); b_le(data, 4); b_pad(data);
}
static void mk_aiff(int rate, int bits, int secs, const char *packed)
{
    uint32_t data = (uint32_t)(rate * 4 * secs);
    bn = 0; b_raw("FORM", 4); b_be(46 + data, 4); b_raw(packed ? "AIFC" : "AIFF", 4); b_raw("COMM", 4); b_be(packed ? 24 : 18, 4); b_be(2, 2); b_be((unsigned)(rate * secs), 4); b_be((unsigned)bits, 2);
    b_be(16383 + 15, 2); b_be((uint64_t)rate << 48, 8);
    if (packed) { b_raw(packed, 4); b_be(0, 2); }
    b_raw("SSND", 4); b_be(8 + data, 4); b_be(0, 8); b_pad(data);
}
static void mp3_frame(int kbps_at, int rate_at, int version)     /* 4 bytes and what belongs to them */
{
    static const int K[] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 }, K2[] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 }, R[] = { 44100, 48000, 32000 };
    int rate = R[rate_at] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
    b_be(0xff, 1); b_be(0xe0u | (unsigned)version << 3 | 1u << 1 | 1, 1); b_be((unsigned)(kbps_at << 4 | rate_at << 2), 1); b_be(0, 1);
    b_pad((size_t)((version == 3 ? 144 : 72) * (version == 3 ? K : K2)[kbps_at] * 1000 / rate - 4));
}
static void mk_mp3(int frames, int kbps_at, int xing, int id3, int vary)         /* 38.28 frames a second */
{
    bn = 0;
    if (id3) { b_raw("ID3\3\0\0", 6); b_be((unsigned)id3 >> 21 & 127, 1); b_be((unsigned)id3 >> 14 & 127, 1); b_be((unsigned)id3 >> 7 & 127, 1); b_be((unsigned)id3 & 127, 1); memset(B + bn, 0, (size_t)id3); bn += (size_t)id3; }
    size_t head = bn;
    mp3_frame(kbps_at, 0, 3);
    if (xing) memset(B + head + 4, 0, 200);
    for (int i = 0; i < frames; i++) mp3_frame(vary && i % 7 == 3 ? 9 : kbps_at, 0, 3);
    if (xing) { size_t all = bn; bn = head + 36; b_raw("Xing", 4); b_be(3, 4); b_be((unsigned)frames, 4); b_be(all - head, 4); bn = all; }
}
static void mk_adts(int frames, int rate_at) { bn = 0; for (int i = 0; i < frames; i++) { unsigned len = 300 + (unsigned)i % 90; b_be(0xfff1, 2); b_be(0x40u | (unsigned)rate_at << 2, 1); b_be(0x80 | len >> 11, 1); b_be(len >> 3 & 255, 1); b_be((len & 7) << 5 | 0x1f, 1); b_be(0xfc, 1); b_pad(len - 7); } }
static size_t box_(const char *name) { size_t at = bn; b_be(0, 4); b_raw(name, 4); return at; }
static void end_(size_t at) { size_t now = bn; bn = at; b_be(now - at, 4); bn = now; }
static void mk_m4a(const char *codec, int secs, int moov_first, int moov)
{
    bn = 0; size_t f = box_("ftyp"); b_raw("M4A \0\0\0\0M4A ", 12); end_(f);
    for (int pass = 0; pass < 2; pass++) if (pass == moov_first) { size_t d = box_("mdat"); b_pad((size_t)secs * 16000); end_(d); }
        else if (moov) {
            size_t m = box_("moov"), h = box_("mvhd"); b_be(0, 12); b_be(1000, 4); b_be((unsigned)secs * 1000, 4); b_be(0, 80); end_(h);
            for (int t = 0; t < 2; t++) {        /* the cover is a track of its own in some files */
                size_t k = box_("trak"), i = box_("mdia"), n = box_("minf"), s = box_("stbl"), d = box_("stsd");
                b_be(0, 4); b_be(1, 4); b_be(36, 4); b_raw(t ? codec : "jpeg", 4); b_be(0, 28); end_(d); end_(s); end_(n); end_(i); end_(k);
            }
            end_(m);
        }
}
static void flac_frame_(uint32_t nr)
{
    size_t at = bn; uint8_t crc = 0;
    b_be(0xfff8, 2); b_be(0xc9, 1); b_be(0x18, 1);           /* 4096 samples, 44.1 kHz, stereo, 16 bit */
    if (nr < 0x80) b_be(nr, 1); else if (nr < 0x800) { b_be(0xc0 | nr >> 6, 1); b_be(0x80 | (nr & 63), 1); } else { b_be(0xe0 | nr >> 12, 1); b_be(0x80 | (nr >> 6 & 63), 1); b_be(0x80 | (nr & 63), 1); }
    for (size_t i = at; i < bn; i++) { crc ^= B[i]; for (int k = 0; k < 8; k++) crc = (uint8_t)(crc & 0x80 ? crc << 1 ^ 7 : crc << 1); }
    b_be(crc, 1); b_pad(900 + nr % 100);
}
static void mk_flac(int frames)
{
    bn = 0; b_raw("fLaC", 4); b_be(0, 1); b_be(34, 3); b_be(4096, 2); b_be(4096, 2); b_be(0, 6); b_be((uint64_t)44100 << 44 | 1ull << 41 | 15ull << 36 | (uint64_t)frames * 4096, 8); b_be(0, 16);
    b_be(0x84, 1); b_be(20, 3); b_be(0, 20);
    for (int i = 0; i < frames; i++) flac_frame_((uint32_t)i);
}
struct mk_cue { uint32_t ms, end; int hot; };                /* end 0 = no loop */
static void mk_dat(int beats, int bpm100, const struct mk_cue *c, int n)
{
    bn = 0; b_raw("PMAI", 4); b_be(28, 4); b_be(0, 4); b_be(0, 16);
    size_t t = bn; b_raw("PPTH", 4); b_be(16, 4); b_be(0, 4); b_be(4, 4); b_be(0, 4); { size_t e = bn; bn = t + 8; b_be(e - t, 4); bn = e; }
    b_raw("PQTZ", 4); b_be(24, 4); b_be(24 + 8u * (unsigned)beats, 4); b_be(0, 4); b_be(0x80000, 4); b_be((unsigned)beats, 4);
    for (int i = 0; i < beats; i++) { b_be((unsigned)i % 4 + 1, 2); b_be((unsigned)bpm100, 2); b_be((unsigned)(i * 6000000ll / bpm100), 4); }
    for (int hot = 1; hot >= 0; hot--) {
        int k = 0; for (int i = 0; i < n; i++) k += (c[i].hot > 0) == hot;
        b_raw("PCOB", 4); b_be(24, 4); b_be(24 + 56u * (unsigned)k, 4); b_be((unsigned)hot, 4); b_be(0, 2); b_be((unsigned)k, 2); b_be(0xffffffff, 4);
        for (int i = 0; i < n; i++) if ((c[i].hot > 0) == hot) { b_raw("PCPT", 4); b_be(28, 4); b_be(56, 4); b_be((unsigned)c[i].hot, 4); b_be(0, 4); b_be(0x10000, 4); b_be(0, 4); b_be(c[i].end ? 2 : 1, 1); b_be(0, 1); b_be(1000, 2); b_be(c[i].ms, 4); b_be(c[i].end ? c[i].end : 0xffffffff, 4); b_be(0, 16); }
    }
    { size_t all = bn; bn = 8; b_be(all, 4); bn = all; }
}
static void mk_ext(const struct mk_cue *c, int n)
{
    bn = 0; b_raw("PMAI", 4); b_be(28, 4); b_be(0, 4); b_be(0, 16);
    b_raw("PCO2", 4); b_be(20, 4); b_be(20 + 44u * (unsigned)n, 4); b_be(1, 4); b_be((unsigned)n, 2); b_be(0, 2);
    for (int i = 0; i < n; i++) { b_raw("PCP2", 4); b_be(16, 4); b_be(44, 4); b_be((unsigned)c[i].hot, 4); b_be(c[i].end ? 2 : 1, 1); b_be(0, 3); b_be(c[i].ms, 4); b_be(c[i].end ? c[i].end : 0xffffffff, 4); b_be(0, 16); }
}
