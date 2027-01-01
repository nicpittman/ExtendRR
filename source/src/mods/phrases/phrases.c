/* phrases.c -- ExtendRR: reads rekordbox's own phrases (the PSSI tag of ANLZ0000.EXT).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The layout is the published one (Deep Symmetry's analysis of the rekordbox export): 32 bytes, then 24 per
 * phrase: number, first beat, kind ... rekordbox 6 and later mask everything from byte 18 on with 19 bytes
 * that repeat, each plus the number of phrases. What a kind means depends on the track's mood.
 *
 * Everything is checked. A tag with one odd value is not used at all: a wrong phrase is worse than none.
 *
 * Cues are the PCO2 tags of the same file: 20 bytes, then an entry for each: which hot cue, or 0 for a memory cue, when (ms),
 * a name in UTF-16, a colour. They are read whatever becomes of the phrases, and kept here for whoever asks.
 */
#include "phrases.h"
#include "ui/layered_wave_source.h"              /* XZ Mods, build/xz: the PPTH reader */
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { HEAD = 32, ENTRY = 24, MASKED = 18, PATH_TAG = 4096, TAGS = 64 };

static unsigned be16(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

const char *phr_name(int kind)
{
    static const char *const N[PHR_KINDS] = { "", "INTRO", "UP", "DOWN", "VERSE", "BRIDGE", "CHORUS", "OUTRO", "FULL", "BREAK", "BUILD" };
    return kind > 0 && kind < PHR_KINDS ? N[kind] : "";
}
static int kind_of(unsigned mood, unsigned k)
{
    static const uint8_t HIGH[] = { 0, PHR_INTRO, PHR_UP, PHR_DOWN, 0, PHR_CHORUS, PHR_OUTRO };
    if (mood == 1) return k < sizeof HIGH ? HIGH[k] : 0;
    return k == 1 ? PHR_INTRO : k >= 2 && k <= 7 ? PHR_VERSE : k == 8 ? PHR_BRIDGE : k == 9 ? PHR_CHORUS : k == 10 ? PHR_OUTRO : 0;
}

struct tag { const uint8_t *t; unsigned n; int masked; };
static unsigned byte_at(const struct tag *g, size_t i)
{
    static const uint8_t M[19] = { 0xcb, 0xe1, 0xee, 0xfa, 0xe5, 0xee, 0xad, 0xee, 0xe9, 0xd2, 0xe9, 0xeb, 0xe1, 0xe9, 0xf3, 0xe8, 0xe9, 0xf4, 0xe1 };
    return g->t[i] ^ (g->masked ? (M[(i - MASKED) % sizeof M] + g->n) & 255 : 0);
}
static unsigned half_at(const struct tag *g, size_t i) { return byte_at(g, i) << 8 | byte_at(g, i + 1); }

int phr_decode(const uint8_t *t, size_t len, uint32_t beats, struct xrr_phrases *o, unsigned room, const char **why)
{
    struct tag g = { t, 0, 0 };
    *why = "the phrase tag is damaged";
    if (len < HEAD || memcmp(t, "PSSI", 4) || be32(t + 4) != HEAD || be32(t + 12) != ENTRY) return -1;
    g.n = be16(t + 16);
    if (!g.n) { *why = "rekordbox found no phrases"; return -1; }
    if (g.n > room || g.n > (len - HEAD) / ENTRY) return -1;
    unsigned mood = be16(t + MASKED);                          /* a masked mood is never 1 .. 3 */
    if (mood < 1 || mood > 3) { g.masked = 1; mood = half_at(&g, MASKED); }
    *why = "the phrases do not make sense";
    if (mood < 1 || mood > 3) return -1;
    unsigned end = half_at(&g, 26), last = 0;
    for (unsigned i = 0; i < g.n; i++) {
        size_t e = HEAD + (size_t)i * ENTRY;
        unsigned beat = half_at(&g, e + 2); int kind = kind_of(mood, half_at(&g, e + 4));
        if (half_at(&g, e) != i + 1 || !kind || beat <= last) return -1;
        if (beat > beats) { *why = "the phrases do not fit the beat grid"; return -1; }
        o->p[i].beat = (uint16_t)(beat - 1); o->p[i].kind = (uint16_t)kind; last = beat;
    }
    if (end <= last) return -1;
    o->n = (uint16_t)g.n; o->end = (uint16_t)(end - 1); o->ticks = o->none = 0;
    return 0;
}

static uint32_t find_grid(const uint8_t *f, size_t n, size_t *first)
{
    if (n < 12 || memcmp(f, "PMAI", 4)) return 0;
    for (size_t at = be32(f + 4), k = 0; at >= 12 && at <= n && n - at >= 24 && k < TAGS; k++) {
        uint32_t head = be32(f + at + 4), total = be32(f + at + 8);
        if (head < 12 || total < head || total > n - at) return 0;
        if (!memcmp(f + at, "PQTZ", 4)) { uint32_t c = head >= 24 ? be32(f + at + 20) : 0; *first = at + head; return c <= (total - head) / 8 ? c : 0; }
        at += total;
    }
    return 0;
}
uint32_t phr_beats(const uint8_t *f, size_t n) { size_t first; return find_grid(f, n, &first); }
uint32_t *phr_grid(const uint8_t *f, size_t n, uint32_t *beats)
{
    size_t first = 0; uint32_t c = *beats = find_grid(f, n, &first), last = 0, *g = c && c <= 65535 ? malloc(c * sizeof *g) : NULL;
    for (uint32_t i = 0; g && i < c; i++) {                    /* 8 bytes a beat: beat of the bar, BPM x 100, ms */
        const uint8_t *q = f + first + (size_t)i * 8; uint32_t bar = be16(q), ms = be32(q + 4);
        if (ms < last || ms > 24u * 3600000u) { free(g); return NULL; }
        g[i] = ms << 3 | (bar <= 4 ? bar : 0); last = ms;
    }
    return g;
}

static int part(int fd, uint32_t at, uint8_t *b, size_t n)
{
    size_t got = 0;
    if (lseek(fd, (off_t)at, SEEK_SET) != (off_t)at) return -1;
    while (got < n) { ssize_t r = read(fd, b + got, n - got); if (r <= 0) return -1; got += (size_t)r; }
    return 0;
}
/* the tag at, as a file of its own, so the reader of whole files can have it */
static int same_track(int fd, uint32_t at, uint32_t total, const char *source)
{
    uint8_t *b = total <= PATH_TAG ? malloc(12 + total) : NULL; char name[512]; int ok = 0;
    if (!b) return 0;
    memcpy(b, "PMAI\0\0\0\14\0\0", 10); b[10] = (uint8_t)((12 + total) >> 8); b[11] = (uint8_t)(12 + total);
    if (!part(fd, at, b + 12, total) && !xz_anlz_track_path(b, 12 + total, name, sizeof name)) {
        size_t n = strlen(name), s = strlen(source);
        ok = n && name[0] == '/' && n <= s && !strcmp(source + s - n, name);
    }
    free(b);
    return ok;
}
static struct xrr_phrases *from_file(int fd, const char *source, uint32_t beats, const char **why)
{
    uint8_t h[12]; off_t size = lseek(fd, 0, SEEK_END); uint32_t at, left; int same = 0;
    *why = "ANLZ0000.EXT is damaged";
    if (size < 12 || size > (64 << 20) || part(fd, 0, h, 12) || memcmp(h, "PMAI", 4) || (at = be32(h + 4)) < 12) return NULL;
    for (int k = 0; k < TAGS && at < (uint32_t)size && (left = (uint32_t)size - at) >= 12; k++) {
        if (part(fd, at, h, 12)) return NULL;
        uint32_t total = be32(h + 8);
        if (be32(h + 4) < 12 || total < be32(h + 4) || total > left) return NULL;
        if (!memcmp(h, "PPTH", 4) && !(same = same_track(fd, at, total, source))) { *why = "ANLZ0000.EXT names another track"; return NULL; }
        if (!memcmp(h, "PSSI", 4)) {
            if (!same) return NULL;                             /* rekordbox puts the track's name first */
            *why = "the phrase tag is damaged";
            if (total > HEAD + PHR_MAX * ENTRY + 64) return NULL;
            unsigned room = total < HEAD ? 0 : (total - HEAD) / ENTRY;
            uint8_t *t = malloc(total); struct xrr_phrases *o = malloc(sizeof *o + room * sizeof o->p[0]);
            if (!t || !o || part(fd, at, t, total) || phr_decode(t, total, beats, o, room, why)) { free(o); o = NULL; }
            free(t);
            return o;
        }
        at += total;
    }
    *why = "rekordbox wrote no phrases for this track";
    return NULL;
}
/* ---------------------------------- cues ---------------------------------- */
enum { CUE_HEAD = 20, CUE_MIN = 28, CUE_TEXT = 44, CUE_TAG = 32768, CUE_DAY = 24 * 3600 * 1000, KEPT = 4 };
static void utf8(char *o, size_t cap, const uint8_t *t, size_t n)              /* whole letters only; what is outside the first plane is left out */
{
    size_t k = 0;
    for (; n >= 2; t += 2, n -= 2) {
        unsigned c = be16(t), w = c < 0x80 ? 1 : c < 0x800 ? 2 : 3;
        if (!c || k + w >= cap) break;
        if (c < 32 || (c >= 0xd800 && c < 0xe000)) continue;
        if (w == 1) o[k++] = (char)c;
        else if (w == 2) { o[k++] = (char)(0xc0 | c >> 6); o[k++] = (char)(0x80 | (c & 63)); }
        else { o[k++] = (char)(0xe0 | c >> 12); o[k++] = (char)(0x80 | (c >> 6 & 63)); o[k++] = (char)(0x80 | (c & 63)); }
    }
    o[k] = 0;
}
static int cue_decode(const uint8_t *t, size_t len, struct xrr_filecue *o, int room)       /* one PCO2 tag -> how many; stops at the first entry that is not right */
{
    if (len < CUE_HEAD || be32(t + 4) != CUE_HEAD) return 0;
    size_t at = CUE_HEAD; int n = 0;
    for (unsigned left = be16(t + 16); left && n < room && len - at >= CUE_MIN; left--) {
        const uint8_t *e = t + at; uint32_t size = be32(e + 8), hot = be32(e + 12), ms = be32(e + 20), text = 0;
        if (memcmp(e, "PCP2", 4) || size < CUE_MIN || size > len - at || hot > 8 || ms >= CUE_DAY) break;
        if (size >= CUE_TEXT && (text = be32(e + 40)) > size - CUE_TEXT) break;
        struct xrr_filecue *q = &o[n++]; memset(q, 0, sizeof *q);
        q->ms = ms; q->hot = (uint8_t)hot; utf8(q->name, sizeof q->name, e + CUE_TEXT, text);
        if (size >= CUE_TEXT && size - CUE_TEXT - text >= 4) memcpy(q->rgb, e + CUE_TEXT + text + 1, 3);
        at += size;
    }
    return n;
}
static struct { char source[512]; int n; struct xrr_filecue c[PHR_CUES]; } g_cues[KEPT];
static int g_next;
static pthread_mutex_t g_cues_mx = PTHREAD_MUTEX_INITIALIZER;
static void cues_read(int fd, const char *source)               /* the same walk as from_file, over all of the file: the names of the tags cost 12 bytes each */
{
    static struct xrr_filecue c[PHR_CUES];                      /* one reader: the wave thread */
    uint8_t h[12]; off_t size = lseek(fd, 0, SEEK_END); uint32_t at, left; int same = 0, n = 0;
    if (strlen(source) >= sizeof g_cues[0].source || size < 12 || size > (64 << 20) || part(fd, 0, h, 12) || memcmp(h, "PMAI", 4) || (at = be32(h + 4)) < 12) return;
    for (int k = 0; k < TAGS && at < (uint32_t)size && (left = (uint32_t)size - at) >= 12; k++) {
        if (part(fd, at, h, 12)) return;
        uint32_t total = be32(h + 8);
        if (be32(h + 4) < 12 || total < be32(h + 4) || total > left) return;
        if (!memcmp(h, "PPTH", 4) && !(same = same_track(fd, at, total, source))) return;
        if (!memcmp(h, "PCO2", 4) && same && total <= CUE_TAG) {
            uint8_t *t = malloc(total);
            if (t && !part(fd, at, t, total)) n += cue_decode(t, total, c + n, PHR_CUES - n);
            free(t);
        }
        at += total;
    }
    if (!same) return;
    pthread_mutex_lock(&g_cues_mx);
    int to = -1;
    for (int i = 0; i < KEPT; i++) if (!strcmp(g_cues[i].source, source)) to = i;
    if (to < 0) { to = g_next; g_next = (g_next + 1) % KEPT; }
    strcpy(g_cues[to].source, source); g_cues[to].n = n; memcpy(g_cues[to].c, c, sizeof c[0] * (size_t)n);
    pthread_mutex_unlock(&g_cues_mx);
}
int phr_cues(const char *source, struct xrr_filecue *out, int room)
{
    int n = -1;
    if (!source[0] || room < 0) return -1;
    pthread_mutex_lock(&g_cues_mx);
    for (int i = 0; i < KEPT; i++) if (!strcmp(g_cues[i].source, source)) { n = g_cues[i].n < room ? g_cues[i].n : room; memcpy(out, g_cues[i].c, sizeof *out * (size_t)n); }
    pthread_mutex_unlock(&g_cues_mx);
    return n;
}

struct xrr_phrases *phr_load(const char *ext, const char *source, uint32_t beats, const char **why)
{
    int fd = open(ext, O_RDONLY | O_NOFOLLOW);                 /* a link may lead out of the stick */
    if (fd < 0) { *why = "no ANLZ0000.EXT"; return NULL; }
    cues_read(fd, source);
    struct xrr_phrases *o = from_file(fd, source, beats, why);
    close(fd);
    return o;
}
