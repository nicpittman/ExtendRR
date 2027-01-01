/* smp_load.c -- ExtendRR: the sample pad's sounds, from the folder SAMPLES into memory.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * SAMPLES lies next to ExtendRR.txt on the stick. WAV, MP3, FLAC and AIFF, 44.1 or 48 kHz; of a longer one the first 10 s. In the order
 * of their names, where a number in front counts as a number and is not shown ("2 horn.wav" is pad 2 and says "horn"). The first
 * four are deck 1's pads, the next four deck 2's; more than eight stay out, and the page says so.
 *
 * Once, in the background, the first time the sample pad is on. A thread of its own on the spare core, with the lowest place in the
 * line for the stick, in small pieces, and none of them while a deck loads a song. One file at a time: it is closed before it is
 * decoded, so USB STOP waits for nobody. What is in memory stays there until power off; pulling the stick changes nothing.
 *
 * How much memory: eight sounds of 10 s in stereo are 14 MB, and 4 MB more are used while reading. The player had about 245 MB left
 * when it was measured. With less than SMP_FLOOR MB left a sound stays out, and the page says so.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/meminfo.h"
#include "../lizard/lizard_decode.h"
#include "../lizard/lizard_wav.h"
#include "../../ask/savelog.h"
#include "smp_int.h"
#include <dirent.h>

#ifndef SMP_MEMINFO
#define SMP_MEMINFO "/proc/meminfo"
#endif
#define SMP_FLOOR   64                    /* MB that must be left for the player */
#define SMP_PIECE   65536
#define SMP_FILES   256                   /* so many names are looked at */
#define SOFT        32                    /* frames: a sound that begins in the middle of a wave gets so short a start */
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)

struct smp_pad smp_pad[SMP_PADS];
char smp_left[SMP_MOST_LEFT][SMP_NAME];
int  smp_n_left;
static int g_folder;                      /* SMP_NOT_READ .. */
static char g_names[SMP_PADS + 1][256];    /* the loader's: the first eight in order, and room to move one in */

int smp_folder(void) { return __atomic_load_n(&g_folder, __ATOMIC_ACQUIRE); }

/* ---- names ---- */
/* 1 to 99 in front, with something between it and the name: the number; *from: where the name begins. Else 100 */
static int number(const char *s, const char **from)
{
    int n = 0, i = 0;
    *from = s;
    while (i < 2 && s[i] >= '0' && s[i] <= '9') n = n * 10 + s[i++] - '0';
    const char *p = s + i;
    while (*p == ' ' || *p == '.' || *p == '_' || *p == '-') p++;
    if (!n || p == s + i || !*p) return 100;
    *from = p;
    return n;
}
static int before(const char *a, const char *b)
{
    const char *an, *bn; int x = number(a, &an), y = number(b, &bn);
    return x != y ? x < y : strcasecmp(an, bn) < 0;
}
static int is_sound(const char *name)
{
    static const char *const END[] = { ".wav", ".mp3", ".flac", ".aif", ".aiff" };
    const char *dot = strrchr(name, '.');
    for (unsigned i = 0; dot && dot != name && i < sizeof END / sizeof *END; i++) if (!strcasecmp(dot, END[i])) return 1;      /* ".x.wav", as a Mac leaves them: not at all */
    return 0;
}
static void shown(char o[SMP_NAME], const char *file)
{
    char t[256]; const char *from; size_t n;
    snprintf(t, sizeof t, "%s", file);
    char *dot = strrchr(t, '.'); if (dot) *dot = 0;
    number(t, &from);
    n = strlen(from); if (n >= SMP_NAME) for (n = SMP_NAME - 1; n && ((unsigned char)from[n] & 0xc0) == 0x80;) n--;      /* not through the middle of a letter */
    for (size_t i = 0; i < n; i++) o[i] = from[i] == '_' ? ' ' : from[i];
    while (n && o[n - 1] == ' ') n--;
    o[n] = 0;
}

/* ---- the stick ---- */
static int samples_dir(int *stick)        /* its folder SAMPLES; -1 = none. *stick: there is one with ExtendRR.txt */
{
    static const char *const NAME[] = { "SAMPLES", "Samples", "samples" };
    char where[320]; int root = savelog_stick(where, sizeof where), dir = -1;
    *stick = root >= 0;
    for (int i = 0; root >= 0 && dir < 0 && i < 3; i++) dir = openat(root, NAME[i], DIR_FLAGS);
    if (root >= 0) close(root);
    return dir;
}
static int look(void)                     /* the names. Returns how many sounds there are, -1 no stick, -2 no folder */
{
    int stick, dir = samples_dir(&stick), n = 0, all = 0; DIR *d;
    if (dir < 0) return stick ? -2 : -1;
    if (!(d = fdopendir(dir))) { close(dir); return -2; }
    for (struct dirent *e; all < SMP_FILES && (e = readdir(d));) {
        if (e->d_name[0] == '.' || !is_sound(e->d_name) || strlen(e->d_name) >= sizeof g_names[0]) continue;
        int at = n; all++;
        while (at && before(e->d_name, g_names[at - 1])) at--;
        const char *out = NULL;                              /* the one that gives way */
        if (n == SMP_PADS) { out = at < n ? g_names[n - 1] : e->d_name; char name[SMP_NAME]; shown(name, out);
            if (smp_n_left < SMP_MOST_LEFT) memcpy(smp_left[smp_n_left], name, sizeof name);
            __atomic_store_n(&smp_n_left, smp_n_left + 1, __ATOMIC_RELEASE); }
        else n++;
        if (at >= SMP_PADS) continue;
        memmove(g_names[at + 1], g_names[at], (size_t)(n - 1 - at) * sizeof g_names[0]);
        snprintf(g_names[at], sizeof g_names[at], "%s", e->d_name);
    }
    closedir(d);
    return n;
}
const char *smp_deck_loads(void)
{
    static const char *const DECK[] = { "deck 1", "deck 2" };
    for (int d = 0; d < 2; d++) if (rrp_deck_loading(d)) return DECK[d];
    return NULL;
}
static void let_decks_load(void) { while (smp_deck_loads()) usleep(100 * 1000); }
static long read_in(const char *file, uint8_t *f)      /* how many bytes, at most LIZ_FILE; -1 = not there any more, or it cannot be read */
{
    int stick, dir; long all = 0; ssize_t k = 1;
    let_decks_load();
    dir = samples_dir(&stick);
    int fd = dir < 0 ? -1 : openat(dir, file, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (dir >= 0) close(dir);
    if (fd < 0) return -1;
    while (all < LIZ_FILE && k) {
        let_decks_load();
        k = read(fd, f + all, LIZ_FILE - all < SMP_PIECE ? (size_t)(LIZ_FILE - all) : SMP_PIECE);
        if (k > 0) all += k; else if (k < 0 && errno == EINTR) k = 1; else if (k < 0) all = -1, k = 0;
    }
    close(fd);
    return all;
}

/* ---- one sound ---- */
static int mem_short(void)                /* not known: there is enough */
{
    char t[2048]; int fd = open(SMP_MEMINFO, O_RDONLY | O_CLOEXEC); ssize_t n = fd < 0 ? 0 : read(fd, t, sizeof t - 1);
    if (fd >= 0) close(fd);
    if (n <= 0) return 0;
    t[n] = 0;
    unsigned long mb = rrp_mem_left_mb(t, NULL);
    return mb && mb < SMP_FLOOR;
}
/* Silence in front goes, at most 0.1 s of it (an MP3 begins with some 50 ms, and a pad has to be on time). Then: no click at the start */
static uint32_t begin(int16_t *s, uint32_t frames, int ch)
{
    uint32_t skip = 0, most = LIZ_RATE / 10, n = 0;
    while (skip < most && skip + LIZ_LEAST < frames && abs(s[skip * (uint32_t)ch]) <= 16 && abs(s[skip * (uint32_t)ch + (uint32_t)ch - 1]) <= 16) skip++;
    if (skip) memmove(s, s + skip * (uint32_t)ch, (frames - skip) * (uint32_t)ch * 2);
    if (abs(s[0]) > 200 || abs(s[ch - 1]) > 200) for (; n < SOFT; n++) for (int c = 0; c < ch; c++) s[n * (uint32_t)ch + (uint32_t)c] = (int16_t)(s[n * (uint32_t)ch + (uint32_t)c] * (int)n / SOFT);
    return frames - skip;
}
static const char *one(int p, uint8_t *f)      /* NULL = pad p can play it; else a few words why not */
{
    struct liz_at at = { 0, 0, 0 }; int16_t *pcm = NULL; const char *bad; uint32_t frames; int ch;
    if (mem_short()) return "Not enough memory";
    long n = read_in(g_names[p], f);
    if (n < 0) return "Cannot be read";
    if (n < 12) return "No sound in the file";
    if (!liz_wav(f, (uint32_t)n, &at)) {
        frames = at.frames; ch = at.ch;
        if (!(pcm = malloc(frames * 2 * (uint32_t)ch))) return "Not enough memory";
        memcpy(pcm, f + at.from, frames * 2 * (uint32_t)ch);
    } else if (ch = 2, !(pcm = liz_decode(f, (uint32_t)n, &frames, &bad))) {
        xrr_log("SAMPLES %s: %s", g_names[p], bad);
        return !strncmp(bad, "no memory", 9) ? "Not enough memory" : !strncmp(bad, "there is no", 11) ? "No sound in the file" : !strncmp(bad, "it is not 44", 12) || (n >= 28 && !memcmp(f, "RIFF", 4) && !memcmp(f + 12, "fmt ", 4) && liz_u32(f + 24) != LIZ_RATE && liz_u32(f + 24) != 48000)
             ? "Not 44.1 or 48 kHz" : "Cannot be played";
    }
    frames = begin(pcm, frames, ch);
    smp_pad[p].ms = frames * 10 / 441;
    smp_sound(p, pcm, frames, ch);
    return NULL;
}
static int read_all(void)                 /* -> SMP_READ, or what is missing */
{
    int n = look(), good = 0; unsigned ms = 0; long t0 = xrr_now_ms();
    static const int NO[] = { SMP_NO_FILE, SMP_NO_STICK, SMP_NO_FOLDER };
    if (n <= 0) return NO[-n];
    uint8_t *f = mem_short() ? NULL : malloc(LIZ_FILE);
    for (int p = 0; p < n; p++) { shown(smp_pad[p].name, g_names[p]); __atomic_store_n(&smp_pad[p].st, SMP_NAMED, __ATOMIC_RELEASE); }
    for (int p = 0; p < n; p++) {
        const char *bad = f ? one(p, f) : "Not enough memory";
        smp_pad[p].why = bad;
        __atomic_store_n(&smp_pad[p].st, bad ? SMP_BAD : SMP_GOOD, __ATOMIC_RELEASE);
        if (bad) xrr_log("SAMPLES %s is not used: %s", g_names[p], bad); else { good++; ms += smp_pad[p].ms; }
    }
    free(f);
    xrr_log("SAMPLES %d of %d sounds are in, %u ms of sound, read in %ld ms; %d more have no pad", good, n, ms, xrr_now_ms() - t0, __atomic_load_n(&smp_n_left, __ATOMIC_ACQUIRE));
    return SMP_READ;
}
static void *smp_loader(void *arg)         /* never two at a time */
{
    static int said = -1;
    (void)arg;
    xrr_thread_tag("SAMPLES", "xrr-samples");
    xrr_thread_background("SAMPLES");
    xrr_thread_io_low();
    int is = read_all();
    if (is != SMP_READ && is != said) xrr_log("SAMPLES %s", (said = is) == SMP_NO_STICK ? "no stick with ExtendRR.txt" : is == SMP_NO_FOLDER ? "no folder SAMPLES next to ExtendRR.txt" : "no sound in the folder SAMPLES");
    __atomic_store_n(&g_folder, is, __ATOMIC_RELEASE);
    return NULL;
}
int smp_load_start(void)
{
    pthread_t th; pthread_attr_t at;
    int was = smp_folder();
    if (was >= SMP_READING) return 0;
    __atomic_store_n(&g_folder, SMP_READING, __ATOMIC_RELEASE);
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 128 * 1024);
    int rc = pthread_create(&th, &at, smp_loader, NULL);
    pthread_attr_destroy(&at);
    if (rc) { __atomic_store_n(&g_folder, was, __ATOMIC_RELEASE); xrr_log("SAMPLES no thread (%d)", rc); }
    return rc ? -1 : 0;
}
