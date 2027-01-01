/* li_what.c -- ExtendRR: what a file is, from its name and its first bytes (see li_what.h). Pure.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Sound (WAV, AIFF, FLAC, MP3): kind, rate, bits, channels and how long it is. Pictures: how large. The files of rekordbox, our clips and
 * movies, our own two files. No byte of it is believed: a file can be cut or wrong.
 */
#include <stdio.h>
#include <string.h>
#include "li_what.h"

static uint32_t le(const unsigned char *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t be(const unsigned char *p) { return p[3] | (uint32_t)p[2] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[0] << 24; }
static void line(char *out, size_t max, const char *kind, uint32_t rate, int bits, int ch, uint64_t frames, const char *about)
{
    int n = snprintf(out, max, "%s", kind);
    if (!rate) return;
    n += snprintf(out + n, max - (size_t)n, "\n%u.%u kHz", (unsigned)(rate / 1000), (unsigned)(rate % 1000 / 100));
    if (bits) n += snprintf(out + n, max - (size_t)n, ", %d bit", bits);
    if (ch) n += snprintf(out + n, max - (size_t)n, ", %s", ch == 1 ? "mono" : ch == 2 ? "stereo" : "more than two channels");
    uint64_t s = frames / rate;
    if (frames && s < 360000) snprintf(out + n, max - (size_t)n, "\n%s%u:%02u long", about, (unsigned)(s / 60), (unsigned)(s % 60));
}
static int mp3(const unsigned char *p, int n, uint32_t from, int64_t size, char *out, size_t max)      /* the first frame in it. 0 = none */
{
    static const short KB[2][16] = { { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 }, { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 } };
    static const int RATE[4] = { 44100, 48000, 32000, 0 };
    for (int i = 0; i + 4 <= n; i++) {
        if (p[i] != 0xff || (p[i + 1] & 0xe6) != 0xe2) continue;      /* layer 3 */
        int v = p[i + 1] >> 3 & 3, low = v != 3, kb = KB[low][p[i + 2] >> 4], rate = RATE[p[i + 2] >> 2 & 3] >> (v == 3 ? 0 : v == 2 ? 1 : 2), ch = p[i + 3] >> 6 == 3 ? 1 : 2;
        if (v == 1 || !kb || !rate) continue;
        int each = low ? 576 : 1152, len = each / 8 * kb * 1000 / rate + (p[i + 2] >> 1 & 1), side = low ? ch == 1 ? 9 : 17 : ch == 1 ? 17 : 32;
        if (i + len + 2 <= n && (p[i + len] != 0xff || (p[i + len + 1] & 0xfe) != (p[i + 1] & 0xfe))) continue;      /* the next one has to be there */
        char kind[40]; uint64_t frames; int x = i + 4 + side; const char *about = "about ";
        if (x + 12 <= n && (!memcmp(p + x, "Xing", 4) || !memcmp(p + x, "Info", 4)) && (p[x + 7] & 1)) { frames = (uint64_t)be(p + x + 8) * (uint32_t)each; about = ""; snprintf(kind, sizeof kind, memcmp(p + x, "Info", 4) ? "MP3, variable bit rate" : "MP3, %d kbit/s", kb); }
        else { frames = size > from ? (uint64_t)(size - from) * 8 / (uint32_t)kb * (uint32_t)rate / 1000 : 0; snprintf(kind, sizeof kind, "MP3, %d kbit/s", kb); }
        line(out, max, kind, (uint32_t)rate, 0, ch, frames, about);
        return 1;
    }
    return 0;
}
static int jpeg(const unsigned char *p, int n, uint32_t *w, uint32_t *h)      /* the size stands behind the tables, often further on than we read */
{
    for (int i = 2; i + 9 <= n && p[i] == 0xff;) {
        int k = p[i + 1], len = p[i + 2] << 8 | p[i + 3];
        if (k >= 0xc0 && k <= 0xcf && k != 0xc4 && k != 0xc8 && k != 0xcc) { *h = (uint32_t)p[i + 5] << 8 | p[i + 6]; *w = (uint32_t)p[i + 7] << 8 | p[i + 8]; return *w && *h; }
        if (len < 2) return 0;
        i += 2 + len;
    }
    return 0;
}
static void picture(char *out, size_t max, const char *kind, uint32_t w, uint32_t h)
{
    if (w && h && w < 100000 && h < 100000) snprintf(out, max, "a picture, %s\n%u x %u pixels", kind, (unsigned)w, (unsigned)h); else snprintf(out, max, "a picture, %s", kind);
}
static int ends(const char *name, const char *with)      /* in capitals or not */
{
    size_t n = strlen(name), k = strlen(with);
    if (n < k) return 0;
    for (name += n - k; *with; name++, with++) if ((*name | (*name >= 'A' && *name <= 'Z' ? 32 : 0)) != *with) return 0;
    return 1;
}
/* rekordbox, ExtendRR. 1 = it is one of them */
static int known(const char *name, const unsigned char *p, int n, int64_t size, char *out, size_t max)
{
    if (n >= 12 && !memcmp(p, "PMAI", 4)) {
        snprintf(out, max, "rekordbox: about one song\n%s", ends(name, ".ext") ? "its waveforms in colour, cues, phrases" : ends(name, ".2ex") ? "its waveform in three bands" : ends(name, ".dat") ? "its beat grid, cues, small waveform" : "its beat grid, cues or waveforms");
        return 1;
    }
    if (n >= 28 && ends(name, ".pdb") && !le(p) && le(p + 4) >= 512 && le(p + 4) <= 65536 && !(le(p + 4) & (le(p + 4) - 1))) {
        snprintf(out, max, ends(name, "ext.pdb") ? "rekordbox: more about the songs\nMy Tags and more, %u lists" : "rekordbox: the library of this stick\nsongs, playlists, history, %u lists", (unsigned)(le(p + 8) < 100 ? le(p + 8) : 0));
        return 1;
    }
    if (n >= 40 && !memcmp(p, "RRCLIP1\n", 8)) {
        uint32_t rate = p[24] | (uint32_t)p[25] << 8, many = le(p + 20), s = rate ? (uint32_t)((uint64_t)many * 100 / rate) : 0; int k;
        k = snprintf(out, max, "a clip for ExtendRR, %d x %d\n%u pictures", p[16] | p[17] << 8, p[18] | p[19] << 8, (unsigned)many);
        if (rate) k += snprintf(out + k, max - (size_t)k, ", %u.%u a second\n%u:%02u long", (unsigned)(rate / 100), (unsigned)(rate % 100 / 10), (unsigned)(s / 60), (unsigned)(s % 60)); else return 1;
        snprintf(out + k, max - (size_t)k, p[26] ? ", with sound" : ", no sound");
        return 1;
    }
    if (n >= 40 && !memcmp(p, "RRMOVIE1", 8)) {
        uint32_t rate = p[20] | (uint32_t)p[21] << 8, s = rate ? (uint32_t)((uint64_t)le(p + 16) * 100 / rate) : 0;
        snprintf(out, max, rate ? "a movie for ExtendRR%s\n%u:%02u:%02u long" : "a movie for ExtendRR", p[22] ? ", with sound" : ", no sound", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
        return 1;
    }
    const char *last = strrchr(name, '/'); last = last ? last + 1 : name;
    if (n >= 20 && !memcmp(p, "\x7f" "ELF", 4)) { snprintf(out, max, "%s", (!strncmp(last, "extendrr_", 9) || !strncmp(last, "rrmodx_", 7) /* OLD_NAME */ || !strncmp(last, "rrmods_", 7)) && ends(last, ".so") ? "ExtendRR: this part runs\ninside the player program" : ends(last, ".so") || strstr(last, ".so.") ? "a library, shared by programs" : ends(last, ".ko") ? "a driver, a part of the system" : "a program"); return 1; }
    if (n && ends(last, "autoexec.bin") && strlen(last) == 12) { snprintf(out, max, "it starts ExtendRR: the player runs\nthis file from the stick (locked)"); return 1; }
    (void)size;
    return 0;
}
/* ---- a text, or something else? ---- */
int li_is_wide(const char *t, int n) { return n >= 4 && ((!memcmp(t, "\xff\xfe", 2) && t[2] && !t[3]) || (!memcmp(t, "\xfe\xff", 2) && !t[2] && t[3])); }
int li_is_text(const char *text, int n)
{
    const unsigned char *t = (const unsigned char *)text; int bad = 0, old = 0, plain = 0;
    if (n > 2 && t[0] == '#' && t[1] == '!') {   /* a script is one, whatever comes behind its first line */
        int i = 2; while (i < n && i < 128 && t[i] != '\n' && t[i] >= 32 && t[i] < 127) i++;
        if (i < n && (t[i] == '\n' || t[i] == '\r')) return 1;
    }
    for (int i = 0; i < n; i++) {
        if (t[i] == '\n' || t[i] == '\r' || t[i] == '\t' || t[i] == '\f' || t[i] == 27 || (t[i] >= 32 && t[i] < 127)) { plain++; continue; }
        if (t[i] < 128) { bad++; continue; }
        int more = t[i] >= 0xc2 && t[i] < 0xe0 ? 1 : t[i] >= 0xe0 && t[i] < 0xf0 ? 2 : t[i] >= 0xf0 && t[i] < 0xf5 ? 3 : -1, k = 1;
        while (k <= more && i + k < n && (t[i + k] & 0xc0) == 0x80) k++;
        if (more < 0 || (k <= more && i + k < n)) old++; else i += k - 1;      /* a letter may be cut at the end of the piece */
    }
    if (bad * 50 > n) return 0;                  /* 2 in 100 that no text has. A log that lost power may have a few zeros in it */
    if (old * 20 <= n) return 1;
    return n >= 64 && plain * 4 >= n && bad * 200 <= n;      /* letters of an old code, Japanese for example: many odd ones, but nothing else is wrong with it */
}
uint32_t li_what(const char *name, const char *t, int n, uint32_t at, int64_t size, char *out, size_t max)
{
    const unsigned char *p = (const unsigned char *)t;
    out[0] = 0;
    if (at) { if (!mp3(p, n, at, size, out, max)) snprintf(out, max, "MP3"); return 0; }
    if (li_is_wide(t, n)) { snprintf(out, max, "text, two bytes per letter"); return 0; }
    if (known(name ? name : "", p, n, size, out, max)) return 0;
    if (n >= 12 && !memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WAVE", 4)) {
        uint32_t rate = 0, each = 0; int bits = 0, ch = 0; uint64_t bytes = 0;
        for (uint32_t i = 12; i + 8 <= (uint32_t)n;) {
            uint32_t len = le(p + i + 4);
            if (!memcmp(p + i, "fmt ", 4) && i + 24 <= (uint32_t)n) { ch = p[i + 10] | p[i + 11] << 8; rate = le(p + i + 12); each = p[i + 20] | (uint32_t)p[i + 21] << 8; bits = p[i + 22] | p[i + 23] << 8; }
            if (!memcmp(p + i, "data", 4)) { bytes = size > (int64_t)i + 8 && (len > (uint64_t)size - i - 8) ? (uint64_t)size - i - 8 : len; break; }
            if (len > 0x10000000u) break;
            i += 8 + len + (len & 1);
        }
        line(out, max, "WAV", rate, bits, ch, each ? bytes / each : 0, "");
        return 0;
    }
    if (n >= 12 && !memcmp(p, "FORM", 4) && !memcmp(p + 8, "AIF", 3)) {
        for (uint32_t i = 12; i + 8 <= (uint32_t)n;) {
            uint32_t len = be(p + i + 4);
            if (!memcmp(p + i, "COMM", 4) && i + 26 <= (uint32_t)n) {
                int e = ((p[i + 16] & 0x7f) << 8 | p[i + 17]) - 16383;      /* 80 bit number: 2 to the power of e, times the bits after it */
                line(out, max, "AIFF", e >= 0 && e < 31 ? be(p + i + 18) >> (31 - e) : 0, p[i + 14] << 8 | p[i + 15], p[i + 8] << 8 | p[i + 9], be(p + i + 10), "");
                return 0;
            }
            if (len > 0x10000000u) break;
            i += 8 + len + (len & 1);
        }
        snprintf(out, max, "AIFF");
        return 0;
    }
    if (n >= 26 && !memcmp(p, "fLaC", 4) && !(p[4] & 0x7f)) {
        const unsigned char *s = p + 8;
        line(out, max, "FLAC", (uint32_t)s[10] << 12 | (uint32_t)s[11] << 4 | s[12] >> 4, ((s[12] & 1) << 4 | s[13] >> 4) + 1, (s[12] >> 1 & 7) + 1, (uint64_t)(s[13] & 15) << 32 | be(s + 14), "");
        return 0;
    }
    if (n >= 10 && !memcmp(p, "ID3", 3)) {       /* a tag, often with the cover in it: the sound is behind it */
        uint32_t len = 10 + ((uint32_t)(p[6] & 127) << 21 | (uint32_t)(p[7] & 127) << 14 | (uint32_t)(p[8] & 127) << 7 | (p[9] & 127));
        snprintf(out, max, "MP3");
        if (len + 2048 < (uint32_t)n) { mp3(p + len, n - (int)len, len, size, out, max); return 0; }
        return (int64_t)len < size ? len : 0;
    }
    if (n >= 24 && !memcmp(p, "\x89PNG", 4)) { picture(out, max, "PNG", be(p + 16), be(p + 20)); return 0; }
    if (size == 768000 && name && !strncmp(name, "shot-", 5) && ends(name, ".raw")) { snprintf(out, max, "a screenshot, pixels only\n800 x 480 pixels"); return 0; }      /* until test14; and one that waits in the memory */
    if (n >= 3 && !memcmp(p, "\xff\xd8\xff", 3)) { uint32_t w = 0, h = 0; jpeg(p, n, &w, &h); picture(out, max, "JPEG", w, h); return 0; }
    if (n >= 10 && !memcmp(p, "GIF8", 4)) { picture(out, max, "GIF", p[6] | (uint32_t)p[7] << 8, p[8] | (uint32_t)p[9] << 8); return 0; }
    if (n >= 26 && !memcmp(p, "BM", 2) && size > 0 && le(p + 2) == (uint64_t)size) { picture(out, max, "BMP", le(p + 18), le(p + 22)); return 0; }
    static const struct { const char *is; int at; const char *what; } KIND[] = { { "ftyp", 4, "MP4, M4A or similar" }, { "SQLite", 0, "a database, SQLite" }, { "PK\3\4", 0, "compressed files, ZIP" }, { "\x1f\x8b\x08", 0, "a compressed file, GZIP" }, { "%PDF", 0, "a document, PDF" }, { "OggS", 0, "sound, Ogg" }, { "OTTO", 0, "a font" }, { "\0\1\0\0\0", 0, "a font" } };
    for (unsigned i = 0; i < sizeof KIND / sizeof *KIND; i++) { int k = i + 1 == sizeof KIND / sizeof *KIND ? 5 : (int)strlen(KIND[i].is); if (n >= KIND[i].at + k && !memcmp(p + KIND[i].at, KIND[i].is, (size_t)k) && (k != 5 || ends(name ? name : "", ".ttf"))) { snprintf(out, max, "%s", KIND[i].what); return 0; } }
    if (n >= 4 && p[0] == 0xff && (p[1] & 0xe6) == 0xe2) mp3(p, n, 0, size, out, max);
    return 0;
}
