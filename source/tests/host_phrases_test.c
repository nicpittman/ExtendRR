/* host_phrases_test.c -- ExtendRR: host test of the phrase reader (src/mods/phrases/phrases.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every file is made here: no track of anybody's. The damaged tags are decoded from a buffer of exactly
 * their size, so the address checker sees a read outside.
 */
#include <stdio.h>
#include "mods/phrases/phrases.c"

static int fails, checks;
#define CHECK(c, msg) do { checks++; if (c) printf("PASS %s\n", msg); else { fails++; printf("FAIL %s\n", msg); } fflush(stdout); } while (0)
static void p16(uint8_t *b, size_t o, unsigned v) { b[o] = (uint8_t)(v >> 8); b[o + 1] = (uint8_t)v; }
static void p32(uint8_t *b, size_t o, uint32_t v) { p16(b, o, v >> 16); p16(b, o + 2, v & 0xffff); }

/* ------------------------------- the writer ------------------------------- */
static uint8_t g_t[HEAD + (PHR_MAX + 2) * ENTRY]; static size_t g_n;
static void mask(void)                                         /* rekordbox's; twice = plain again */
{
    static const uint8_t M[19] = { 0xcb, 0xe1, 0xee, 0xfa, 0xe5, 0xee, 0xad, 0xee, 0xe9, 0xd2, 0xe9, 0xeb, 0xe1, 0xe9, 0xf3, 0xe8, 0xe9, 0xf4, 0xe1 };
    unsigned n = be16(g_t + 16);
    for (size_t i = 18; i < g_n; i++) g_t[i] ^= (uint8_t)(M[(i - 18) % 19] + n);
}
static void make(unsigned mood, unsigned n, const unsigned *kinds, unsigned nk, unsigned bars)          /* n phrases of bars bars, from beat 1 */
{
    memset(g_t, 0, sizeof g_t); g_n = HEAD + (size_t)n * ENTRY;
    memcpy(g_t, "PSSI", 4); p32(g_t, 4, HEAD); p32(g_t, 8, (uint32_t)g_n); p32(g_t, 12, ENTRY); p16(g_t, 16, n); p16(g_t, 18, mood); p16(g_t, 26, 1 + n * bars * 4);
    for (unsigned i = 0; i < n; i++) { size_t e = HEAD + i * ENTRY; p16(g_t, e, i + 1); p16(g_t, e + 2, 1 + i * bars * 4); p16(g_t, e + 4, kinds[i % nk]); }
}
static struct { struct xrr_phrases o; struct xrr_phrase room[PHR_MAX]; } g_o;
static const char *g_why;
static int run(uint32_t beats)
{
    uint8_t *b = malloc(g_n ? g_n : 1); memcpy(b, g_t, g_n); memset(&g_o, 0xee, sizeof g_o);
    int r = phr_decode(b, g_n, beats, &g_o.o, PHR_MAX, &g_why); free(b); return r;
}
static int kinds_are(const int *k, int n) { for (int i = 0; i < n; i++) if (g_o.o.p[i].kind != k[i]) return 0; return g_o.o.n == n; }

static void decoding(void)
{
    static const unsigned HI[] = { 1, 2, 3, 5, 6 }, MID[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    static const int WH[] = { PHR_INTRO, PHR_UP, PHR_DOWN, PHR_CHORUS, PHR_OUTRO };
    static const int WM[] = { PHR_INTRO, PHR_VERSE, PHR_VERSE, PHR_VERSE, PHR_VERSE, PHR_VERSE, PHR_VERSE, PHR_BRIDGE, PHR_CHORUS, PHR_OUTRO };
    make(1, 5, HI, 5, 8); CHECK(!run(200) && kinds_are(WH, 5) && g_o.o.p[0].beat == 0 && g_o.o.p[1].beat == 32 && g_o.o.end == 160, "P1 a plain tag, mood high: kinds, beats from 0, the end");
    make(1, 5, HI, 5, 8); mask(); CHECK(!run(200) && kinds_are(WH, 5) && g_o.o.p[4].beat == 128 && g_o.o.end == 160, "P1 the same tag masked as rekordbox 6 does: the same");
    make(2, 10, MID, 10, 4); mask(); CHECK(!run(200) && kinds_are(WM, 10), "P1 mood mid: verses, bridge, chorus");
    make(3, 10, MID, 10, 4); mask(); CHECK(!run(200) && kinds_are(WM, 10), "P1 mood low: the same names");
    int bad = 0;
    for (unsigned n = 1; n <= PHR_MAX; n++) for (unsigned mood = 1; mood <= 3; mood++) {      /* the mask changes with n: never taken for a plain tag */
        make(mood, n, HI, 2, 1); mask(); bad += run(PHR_MAX * 4) || g_o.o.n != n || g_o.o.p[n - 1].beat != (n - 1) * 4;
    }
    CHECK(!bad, "P1 1 to 1024 phrases, every mood, masked: all read");
    make(1, 5, HI, 5, 8); p16(g_t, 26, 900); CHECK(!run(129) && g_o.o.end == 899, "P1 the last phrase may end after the grid does");
}
static void refusals(void)
{
    static const unsigned HI[] = { 1, 2, 3, 5, 6 };
#define ODD(change, msg) do { int r_[2]; for (int m_ = 0; m_ < 2; m_++) { make(1, 5, HI, 5, 8); change; if (m_) mask(); r_[m_] = run(200); } CHECK(r_[0] && r_[1] && g_why[0], msg); } while (0)
    ODD(p16(g_t, 18, 4), "P2 mood 4: no phrases");
    ODD(p16(g_t, HEAD + ENTRY, 3), "P2 numbers out of order: no phrases");
    ODD(p16(g_t, HEAD + 2 * ENTRY + 2, 33), "P2 two phrases on one beat: no phrases");
    ODD(p16(g_t, HEAD + 2 * ENTRY + 2, 9), "P2 a phrase before the one before it: no phrases");
    ODD(p16(g_t, HEAD + 2, 0), "P2 beat 0: no phrases");
    ODD(p16(g_t, HEAD + 4, 4), "P2 a kind that mood does not have: no phrases");
    ODD(p16(g_t, HEAD + 4, 700), "P2 kind 700: no phrases");
    ODD(p16(g_t, 26, 100), "P2 an end before the last phrase: no phrases");
    ODD(p16(g_t, HEAD + 4 * ENTRY + 2, 201), "P2 a phrase after the last beat of the grid: no phrases"); CHECK(!strcmp(g_why, "the phrases do not fit the beat grid"), "P2 and the log says so");
    make(1, 5, HI, 5, 8); CHECK(run(0), "P2 a track without a beat grid: no phrases");
    make(1, 5, HI, 5, 8); p16(g_t, 16, 6); CHECK(run(200), "P2 more phrases than the tag has room for: no phrases");
    make(1, 5, HI, 5, 8); p16(g_t, 16, 0); CHECK(run(200) && strstr(g_why, "found no"), "P2 no phrases in the tag: said so");
    make(1, 5, HI, 5, 8); p32(g_t, 12, 20); CHECK(run(200), "P2 entries of another size: no phrases");
    make(1, 5, HI, 5, 8); p32(g_t, 4, 0xfffffff0u); CHECK(run(200), "P2 head length 0xfffffff0: no phrases");
    make(1, PHR_MAX, HI, 2, 1); { uint8_t *b = malloc(g_n); memcpy(b, g_t, g_n); CHECK(phr_decode(b, g_n, 9999, &g_o.o, 7, &g_why), "P2 more than there is room for: no phrases"); free(b); }
    uint32_t s = 99; int took = 0;
    for (int i = 0; i < 40000; i++) {                          /* damaged and cut at random */
        make(1 + (unsigned)i % 3, 1 + (unsigned)i % 40, HI, 2, 8); if (i & 1) mask();
        for (int k = 0; k < 3; k++) { s = s * 1103515245u + 12345; g_t[(s >> 8) % g_n] = (uint8_t)(s >> 3); }
        s = s * 1103515245u + 12345; if (i % 5 == 0) g_n = (s >> 8) % (g_n + 1);
        if (!run(1280)) { took++; for (int k = 0; k < g_o.o.n; k++) if (g_o.o.p[k].beat >= 1280 || !*phr_name(g_o.o.p[k].kind) || (k && g_o.o.p[k].beat <= g_o.o.p[k - 1].beat)) { CHECK(0, "P3 a damaged tag gave a wrong phrase"); return; } }
    }
    printf("     40,000 damaged tags: %d still made sense\n", took);
    CHECK(took < 40000, "P3 40,000 damaged tags: never a read outside, and what is taken is in order and in the grid");
}

/* ---------------------------------- files ---------------------------------- */
static char g_dir[300], g_file[400];
static uint8_t g_f[200000]; static uint32_t g_len;
static void begin(void) { memset(g_f, 0, sizeof g_f); memcpy(g_f, "PMAI", 4); p32(g_f, 4, 28); g_len = 28; }
static void put(const void *t, uint32_t n) { memcpy(g_f + g_len, t, n); g_len += n; p32(g_f, 8, g_len); }
static void put_path(const char *s) { uint8_t t[1200] = "PPTH"; uint32_t n = 2 * ((uint32_t)strlen(s) + 1); p32(t, 4, 16); p32(t, 8, 16 + n); p32(t, 12, n); for (uint32_t i = 0; s[i]; i++) t[17 + 2 * i] = (uint8_t)s[i]; put(t, 16 + n); }
static void put_other(const char *name, uint32_t n) { static uint8_t t[150000]; memset(t, 7, sizeof t); memcpy(t, name, 4); p32(t, 4, 24); p32(t, 8, n); put(t, n); }
static void save(uint32_t n) { FILE *f = fopen(g_file, "wb"); if (f) { fwrite(g_f, 1, n, f); fclose(f); } }
static int taken(const char *source, uint32_t beats) { struct xrr_phrases *p = phr_load(g_file, source, beats, &g_why); int n = p ? p->n : 0; free(p); return n; }
static void files(void)
{
    static const unsigned HI[] = { 1, 2, 3, 5, 6 };
    const char *src = "/media/usb1/sda1/Contents/A/one.mp3";
    char c[700]; const char *t = getenv("TMPDIR"); snprintf(g_dir, sizeof g_dir, "%s/xrr-phr.XXXXXX", t && *t ? t : "/tmp");
    if (!mkdtemp(g_dir)) { CHECK(0, "a folder to work in"); return; }
    snprintf(g_file, sizeof g_file, "%s/ANLZ0000.EXT", g_dir);
    CHECK(!taken(src, 200) && strstr(g_why, "no ANLZ0000.EXT"), "P4 no file: no phrases, said so");
    make(1, 5, HI, 5, 8); mask();
    begin(); put_path("/Contents/A/one.mp3"); put_other("PWV3", 60000); put_other("PWV5", 120000); put(g_t, (uint32_t)g_n); save(g_len);
    CHECK(taken(src, 200) == 5, "P4 a file as rekordbox writes it: read, past the waveforms");
    CHECK(!taken("/media/usb1/sda1/Contents/A/two.mp3", 200) && strstr(g_why, "another track"), "P4 it names another track: no phrases");
    CHECK(!taken("one.mp3", 200), "P4 a shorter path than the file's: no phrases");
    int cut = 0; for (uint32_t n = 0; n < g_len; n += n < 300 || n > g_len - 200 ? 1 : 997) { save(n); cut += taken(src, 200) != 0; }
    CHECK(!cut, "P4 the file cut off anywhere: no phrases");
    begin(); put_path("/Contents/A/one.mp3"); put_other("PWV3", 6000); save(g_len); CHECK(!taken(src, 200) && strstr(g_why, "wrote no phrases"), "P4 rekordbox analysed no phrases: said so");
    begin(); put(g_t, (uint32_t)g_n); put_path("/Contents/A/one.mp3"); save(g_len); CHECK(!taken(src, 200), "P4 phrases before the track's name: not used");
    begin(); put_path("/Contents/A/one.mp3"); for (int i = 0; i < 80; i++) put_other("PXXX", 24); put(g_t, (uint32_t)g_n); save(g_len); CHECK(!taken(src, 200), "P4 80 unknown tags first: given up, no phrases");
    begin(); put_path("/Contents/A/one.mp3"); put(g_t, (uint32_t)g_n); save(g_len);
    snprintf(c, sizeof c, "mv '%s' '%s/x' && ln -s x '%s'", g_file, g_dir, g_file); int rc = system(c); CHECK(!rc && !taken(src, 200), "P4 the file is a link: not followed");
    begin(); { uint8_t q[24 + 80 * 8] = "PQTZ"; p32(q, 4, 24); p32(q, 8, sizeof q); p32(q, 20, 80); put_path("/Contents/A/one.mp3"); put(q, sizeof q); CHECK(phr_beats(g_f, g_len) == 80, "P5 the grid's beats are counted"); }
    { int out = 0; for (uint32_t n = 0; n < g_len; n++) { uint8_t *b = malloc(n ? n : 1); memcpy(b, g_f, n); out += phr_beats(b, n) != 0; free(b); } CHECK(!out, "P5 a grid cut off anywhere: none"); }
    snprintf(c, sizeof c, "rm -rf '%s'", g_dir); rc = system(c);
}

/* cues: a tag as rekordbox writes it */
static uint8_t g_c[4000]; static uint32_t g_cn;
static void cue_tag(unsigned hot) { memset(g_c, 0, sizeof g_c); memcpy(g_c, "PCO2", 4); p32(g_c, 4, 20); p32(g_c, 12, hot); g_cn = 20; }
static void cue(unsigned hot, uint32_t ms, const char *name, unsigned rgb)
{
    uint8_t *e = g_c + g_cn; uint32_t nb = name ? 2 * ((uint32_t)strlen(name) + 1) : 0;
    memcpy(e, "PCP2", 4); p32(e, 4, 16); p32(e, 12, hot); e[16] = 1; p32(e, 20, ms); p32(e, 24, 0xffffffffu); p32(e, 40, nb);
    for (uint32_t i = 0; name && name[i]; i++) p16(e, 44 + 2 * i, (uint8_t)name[i]);
    e[44 + nb] = 9; e[45 + nb] = (uint8_t)(rgb >> 16); e[46 + nb] = (uint8_t)(rgb >> 8); e[47 + nb] = (uint8_t)rgb;
    p32(e, 8, 48 + nb); g_cn += 48 + nb; p32(g_c, 8, g_cn); p16(g_c, 16, be16(g_c + 16) + 1u);
}
static void cues(void)
{
    static const unsigned HI[] = { 1, 2 }; struct xrr_filecue o[PHR_CUES];
    const char *a = "/media/usb1/sda1/Contents/A/one.mp3", *t = getenv("TMPDIR"); char c[700], s[600];
    snprintf(g_dir, sizeof g_dir, "%s/xrr-cue.XXXXXX", t && *t ? t : "/tmp");
    if (!mkdtemp(g_dir)) { CHECK(0, "a folder to work in"); return; }
    snprintf(g_file, sizeof g_file, "%s/ANLZ0000.EXT", g_dir);
    CHECK(phr_cues("/Contents/A/never.mp3", o, PHR_CUES) == -1 && phr_cues("", o, 1) == -1, "P6 no file read yet: not known");
    begin(); put_path("/Contents/A/one.mp3"); cue_tag(1); cue(1, 1500, "Drop", 0x28e214); cue(3, 60000, "Vocal and more of it", 0xff0000); put(g_c, g_cn);
    cue_tag(0); cue(0, 30000, NULL, 0); cue(0, 90000, "", 0); put(g_c, g_cn); put_other("PWV5", 90000); make(1, 2, HI, 2, 8); put(g_t, (uint32_t)g_n); save(g_len);
    CHECK(taken(a, 200) == 2 && phr_cues(a, o, PHR_CUES) == 4, "P6 two hot cues and two memory cues, and the phrases as before");
    CHECK(o[0].hot == 1 && o[0].ms == 1500 && !strcmp(o[0].name, "Drop") && o[0].rgb[0] == 0x28 && o[0].rgb[2] == 0x14, "P6 letter, time, name and colour");
    CHECK(o[1].hot == 3 && !strcmp(o[1].name, "Vocal and mor") && !o[2].hot && o[2].ms == 30000 && !o[2].name[0] && o[3].ms == 90000, "P6 a long name is cut, memory cues have no letter");
    CHECK(phr_cues(a, o, 1) == 1 && phr_cues("/media/usb1/sda1/Contents/A/two.mp3", o, 4) == -1, "P6 as many as asked for; another track: not known");
    begin(); put_path("/Contents/A/two.mp3"); put(g_c, g_cn); save(g_len);
    CHECK(!taken("/media/usb1/sda1/Contents/A/three.mp3", 200) && phr_cues("/media/usb1/sda1/Contents/A/three.mp3", o, 4) == -1, "P6 the file names another track: nothing of it is kept");
    CHECK(!taken("/media/usb1/sda1/Contents/A/two.mp3", 200) && phr_cues("/media/usb1/sda1/Contents/A/two.mp3", o, 4) == 2, "P6 no phrases, but cues");
    for (int i = 0; i < KEPT; i++) { snprintf(s, sizeof s, "/Contents/B/%d.mp3", i); begin(); put_path(s); save(g_len); snprintf(s, sizeof s, "/m/Contents/B/%d.mp3", i); taken(s, 9); }
    CHECK(phr_cues(a, o, 4) == -1 && phr_cues("/m/Contents/B/0.mp3", o, 4) == 0, "P6 four tracks are kept; one without cues has none, which is known");
    { static const unsigned char J[] = { 0x30, 0xc9, 0x30, 0xed, 0x00, 0xe9, 0xd8, 0x3d, 0xde, 0x00, 0x00, 0x41, 0, 0 }; char u[14]; utf8(u, sizeof u, J, sizeof J); CHECK(!strcmp(u, "\xe3\x83\x89\xe3\x83\xad\xc3\xa9" "A"), "P6 letters of other languages are UTF-8, a smiley is left out");
      char v[6]; utf8(v, 6, J, sizeof J); CHECK(!strcmp(v, "\xe3\x83\x89"), "P6 never half a letter"); }
    uint32_t r = 7; int wrong = 0;
    for (int i = 0; i < 60000; i++) {                          /* damaged and cut at random, from a buffer of its size */
        cue_tag(1); for (int k = 0; k < 1 + i % 9; k++) cue((unsigned)k, 1000u * (unsigned)k, i & 1 ? "Name" : NULL, 77);
        for (int k = 0; k < 3; k++) { r = r * 1103515245u + 12345; g_c[(r >> 8) % g_cn] = (uint8_t)(r >> 3); }
        r = r * 1103515245u + 12345; uint32_t n = i % 4 ? g_cn : (r >> 8) % (g_cn + 1);
        uint8_t *b = malloc(n ? n : 1); memcpy(b, g_c, n); int got = cue_decode(b, n, o, i % 7); free(b);
        if (got < 0 || got > i % 7) wrong++;
        for (int k = 0; k < got; k++) if (o[k].hot > 8 || o[k].ms >= CUE_DAY || memchr(o[k].name, 0, sizeof o[k].name) == NULL) wrong++;
    }
    CHECK(!wrong, "P6 60,000 damaged tags: never a read outside, never more than asked for");
    snprintf(c, sizeof c, "rm -rf '%s'", g_dir); int rc = system(c); (void)rc;
}

int main(void)
{
    decoding(); refusals(); files(); cues();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
