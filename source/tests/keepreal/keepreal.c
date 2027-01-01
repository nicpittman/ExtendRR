/* keepreal.c -- ExtendRR: src/mods/keep inside the player's own program, in the emulator. A stick goes, and somebody listens.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The other tests of keep play the engine themselves, so they only know what we know of it. Here everything is the player's: engine, reader,
 * decoders, page threads, stick manager. Ours: the stick (from byte `limit` of a song on nobody gets anything, neither the player nor keep), the
 * audio clock, and four calls into the screen that is not there. It is not the player: no real stick, no real time, no sound card.
 * keepreal.sh builds and starts it. CASES = what it does, with a / between them:
 *   loop:BEATS:TEMPO1:MT1:TEMPO2:MT2   both files end where just BEATS fit, the stick is pulled in the first second, three rounds and more are heard
 *   once                               each deck has one short read, the copy gets whole, then the stick is pulled: heard to the end of the song
 *   early                              the stick is pulled as soon as the decks play. What is decoded and read by then, then the loop
 *   whole                              everything is in memory, then the stick is pulled: heard to the end of the song
 *   dying                              everything is in memory, then no read of the stick works any more, and 5 s later it is pulled
 *   saved:BEATS                        the player's own saved loop (setActiveLoop), longer than what it keeps decoded: is the way back heard?
 *   far:SECONDS                        so much of both songs is there, then the stick is pulled: keep sets a long loop with the player's own saved one
 *   back:SECONDS                       the same, and while that loop plays the stick is in again: the loop is left and the song goes on to its end
 *   pulled:S1:S2:KB                    the night of test14: one deck loads and plays, the other one later, and S1 and S2 seconds after their loads the
 *                                      stick, which gives KB for each ms to all of them together, is pulled: heard for two and a half minutes
 *   refuse:SECONDS                     so much of both songs is there, the stick is pulled, and the engine takes no loop (it believes that a track search
 *                                      goes on, Player +0xe67) until 2 s after ours was asked for the first time. The night of test14: asked once, never again
 *   mix                                both decks play and are copied, the stick is pulled, and then what Automix does to the two decks at the end of a mix:
 *                                      the tempo of the new one, pause of the old one, a load on it, from the stick that is gone. Automix itself is not here
 *   restart                            both songs in memory, and both are set back to their beginning while they play: with the stick, then without it
 *   layout                             the player's own load writes a song's stick, list and number: are they where keep_layout.h has them?
 * SONG1, SONG2 = the files of the two decks in STICK. Addresses: rbp 1.08, all of them also in src/abi/rr108.h or read there.
 * A song is loaded with the player's own ui::PlayerInnards::onEv_Load 0x275738. Until 26 December this file filled the engine's track info
 * itself, with the stick at the wrong place, the same one as in keep.c: every case passed, and on the player no song was ever kept */
#include "../keep_layout.h"
#define STICK "/media/usb1/sdb1"
typedef unsigned int u32; typedef unsigned char u8; typedef long long i64;
extern int printf(const char *, ...), snprintf(char *, u32, const char *, ...), fflush(void *), open(const char *, int, ...), close(int), usleep(u32), atoi(const char *), mprotect(void *, u32, int), munmap(void *, u32), clock_gettime(int, void *),
    pthread_create(void *, void *, void *(*)(void *), void *), readlink(const char *, char *, u32), syscall(int, ...), fileno(void *), strcmp(const char *, const char *), strncmp(const char *, const char *, u32);
extern void _exit(int), *memset(void *, int, u32), *dlopen(const char *, int); extern char *dlerror(void), *getenv(const char *), *strstr(const char *, const char *), *strchr(const char *, int), *strncpy(char *, const char *, u32); extern char **environ;
#define U32(a) (*(volatile u32 *)(u32)(a))
#define FN(ret, a, ...) ((ret (*)(__VA_ARGS__))(a))
#define RATE 44100

/* ---- the engine and its decks ---- */
static int zero(void) { return 0; } static int one(void) { return 1; }
static int dv_size(void *s) { (void)s; return 64; } static double dv_rate(void *s) { (void)s; return 44100.0; }
static u32 dv_vt[64], dv[8], pe, pl[2], rd[2]; static void *dj; static const char *song[2];
static int ms(void) { int t[2]; clock_gettime(1, t); return t[0] * 1000 + t[1] / 1000000; }
static int place(int d) { return (int)U32(pl[d] + 0xe78); }
static int decoded(int d) { return (int)(U32(rd[d] + 0x68) + U32(rd[d] + 0x80)); }         /* the end of it */
static u32 page_of(int d) { u32 f = U32(rd[d] + 4), r = f ? U32(f + 0x694) : 0; return r ? U32(r + 4) : 0; }
static int gave_up(int d) { u32 p = page_of(d); return p && (int)U32(p + 0x74c) == -1; }
static int loop_of(int d, int *in) { u32 m = U32(pl[d] + 0xec0); if (!(U32(m + 8) & 255)) return 0; u32 l = U32(U32(m) + 28 * U32(m + 12)); *in = (int)U32(l); return (int)(U32(l + 4) - U32(l)); }

/* ---- the stick ---- */
static volatile int limit[2], once[2], ours;                         /* bytes; 0 = none. ours: only keep gets no more, the player does */
static int which(const char *path) { for (int d = 0; d < 2; d++) if (song[d] && strstr(path, song[d])) return d; return -1; }
static int may(int d, int pos, int n, int size)                     /* so many of n come. The last pages do: a length or a tag is looked for there */
{
    if (d < 0 || !limit[d] || pos >= size - 40000 || pos + n <= limit[d]) return n;
    return pos < limit[d] ? limit[d] - pos : 0;
}
static volatile int speed; static volatile i64 free_at;               /* KB for each ms, 0 = as fast as it goes; one read after another, whoever asks */
static i64 us(void) { int t[2]; clock_gettime(1, t); return (i64)t[0] * 1000000 + t[1] / 1000; }
static void takes(int n)
{
    i64 now = us(), was_, end; if (!speed || n <= 0) return;
    do { was_ = __atomic_load_n(&free_at, 5); end = (was_ > now ? was_ : now) + n * 1000 / 1024 / speed; } while (!__atomic_compare_exchange_n(&free_at, &was_, end, 0, 5, 5));
    while (us() < end) usleep((u32)(end - us() > 300 ? end - us() : 300));
}
/* MEMORY = MB that are free with nothing of keep's: the computer has more. What keep holds: the pages of its 128 MB that are there */
static int memory; static u32 store;
void *mmap(void *a, u32 n, int prot, int flags, int fd, int off) { u32 r = (u32)syscall(192, a, n, prot, flags, fd, off >> 12); if (n >= 128u << 20 && n < 160u << 20 && r < 0xfffff000u) store = r; return (void *)r; }
void *mmap64(void *a, u32 n, int prot, int flags, int fd, i64 off) { return mmap(a, n, prot, flags, fd, (int)off); }
static int free_now(void) { static u8 v[32768]; int n = 0; if (store && !syscall(219, store, 128u << 20, v)) for (int i = 0; i < 32768; i += 16) n += v[i] & 1; return memory - n / 16; }
int read(int fd, void *b, u32 n)                                     /* keep's reads: this library is asked before the C library */
{
    char p[40], l[200]; snprintf(p, sizeof p, "/proc/self/fd/%d", fd); int k = readlink(p, l, sizeof l - 1);
    if (k > 0 && memory) { l[k] = 0; if (strstr(l, "/meminfo")) { if (syscall(19, fd, 0, 1)) return 0; syscall(19, fd, 1, 0); int m = free_now(); return snprintf(b, n, "MemTotal: 506000 kB\nMemFree: %d kB\nBuffers: 0 kB\nCached: 0 kB\nShmem: 0 kB\n", m > 0 ? m * 1024 : 0); } }
    if (k > 0) { l[k] = 0; if (strstr(l, STICK "/")) { int at = syscall(19, fd, 0, 1), size = syscall(19, fd, 0, 2); syscall(19, fd, at, 0); int d = which(l); if (d >= 0 && !once[d]) n = (u32)may(d, at, (int)n, size); if (!n && at < size) return -1; takes((int)n); } }
    return syscall(3, fd, b, n);
}
static int s_read(u8 *s, void *buf, int n)                           /* LocalInputStream::read */
{
    void *f = (void *)U32(s + 0x31c); i64 *pos = (i64 *)(s + 0x320), len = *(i64 *)(s + 0x328); if (!f) return 0;
    char p[40], l[200]; int fd = fileno(f); snprintf(p, sizeof p, "/proc/self/fd/%d", fd); int k = readlink(p, l, sizeof l - 1); l[k > 0 ? k : 0] = 0;
    int d = which(l), want = ours ? n : may(d, (int)*pos, n, (int)len); if (d >= 0 && want < n && once[d]) { once[d] = 0; limit[d] = 0; }
    takes(want);
    int r = want > 0 ? syscall(180, fd, buf, want, 0, (u32)*pos, 0) : 0; if (r < 0) r = 0;
    *pos += r; s[0x330] = 1; return r;
}

/* ---- the clock, and the ears ---- */
#define QUIET 0.004f
static volatile int run = 1, hears, pace = 15; static volatile int frames_heard, silent[2], longest[2], longest_at[2], longest_to[2], wraps[2], was[2];
static void *audio(void *x)
{
    int t0 = 0, n = 0; (void)x;
    while (run) {
        if (!hears) t0 = 0; else if (!t0) { t0 = ms(); n = 0; }
        if (t0 && n / 441 * 100 > (ms() - t0) * pace) { usleep(500); continue; }
        FN(void, 0x59440, u32, int)(pe, 64); n += 64;
        if (!t0) { usleep(400); continue; }
        for (int d = 0; d < 2; d++) {
            float *o = (float *)U32(pl[d] + 8), top = 0; for (int i = 0; o && i < 128; i++) { float v = o[i] < 0 ? -o[i] : o[i]; if (v > top) top = v; }
#ifdef DUMP
            { static int f[2]; char nm[40]; if (!f[d]) { snprintf(nm, 40, "/out/dump%d.f32", d + 1); f[d] = open(nm, 0x241, 0644); } if (o && frames_heard < 20 * RATE) syscall(4, f[d], o, 512); }
#endif
            if (top < QUIET) { silent[d] += 64; if (silent[d] > longest[d]) { longest[d] = silent[d]; longest_at[d] = frames_heard; longest_to[d] = place(d); } } else silent[d] = 0;
            int at = place(d); if (at < was[d] - 2000) wraps[d]++; was[d] = at;
        }
        frames_heard += 64;
    }
    return 0;
}

/* ---- the stick manager's surroundings ---- */
static u32 mm_vt[16], mm[4], ui_vt[64], ui[2][0x800 / 4], list[4], mgrs[1], mgr[0x480 / 4];
static void s_nothing(void) { }
static void s_done(u32 *m) { m[0x88 / 4] = 0; }
static volatile int unloads;                                         /* the player's own unload was asked for */
static void s_unload(void) { unloads++; }
static void s_emer(u32 *p) { FN(int, 0x472ac, void *, int)(dj, *((u8 *)p + 0x26) - 1); FN(void, 0x269a9c, u32 *, int, int)(p, 1, 1); }
static void put(u32 a, void *fn, int keep, u32 undo) { mprotect((void *)(a & ~4095u), 8192, 7); u32 *w = (u32 *)a; int i = keep; if (undo) w[i++] = undo; w[i++] = 0xe51ff004; w[i] = (u32)fn; __builtin___clear_cache((char *)a, (char *)a + 32); }
static int count(const char *s) { static char b[400000]; int fd = open("/dev/shm/extendrr/extendrr.log", 0), n = 0, k; while (n < (int)sizeof b - 1 && (k = syscall(3, fd, b + n, sizeof b - 1 - n)) > 0) n += k; close(fd); b[n] = 0; int c = 0; for (char *p = b; (p = strstr(p, s)); p++) c++; return c; }
static void pull(void) { mgr[0x88 / 4] = 1; ((u8 *)mgr)[0x95] = ((u8 *)mgr)[0x96] = ((u8 *)mgr)[0x97] = 0; FN(void, 0x295bcc, u32 *, void *)(mgr, 0); usleep(300000); FN(void, 0x295484, u32 *)(mgr); }

/* ---- the cases ---- */
static int fails, checks;
static void check(int ok, const char *what, int d, const char *of) { checks++; fails += !ok; printf("%s %s, deck %d %s: longest silence %d ms at %d.%d s, %d rounds, place %d ms\n", ok ? "PASS" : "FAIL", of, d + 1, what, longest[d] * 10 / 441, longest_at[d] / RATE, longest_at[d] % RATE / 4410, wraps[d], place(d) / 441 * 10); fflush(0); }
static volatile u32 *st(int d) { return (volatile u32 *)(0x1e291a4 + 0x1610 + d * 0x5c); }
static void grid(int d, int bpm)                                     /* bpm x 100, 0 = take it away: before the player deletes the song it was put into */
{
    static struct { unsigned short nr, bpm; u32 at; } b[2][2000]; static u32 info[2][8]; u32 f = U32(rd[d] + 4); if (!f) return;
    for (int i = 0; i < 2000 && bpm; i++) { b[d][i].nr = (unsigned short)(i % 4 + 1); b[d][i].bpm = (unsigned short)bpm; b[d][i].at = 20 + (u32)((i64)i * 6000000 / bpm); }
    info[d][0] = 1; info[d][4] = (u32)b[d]; info[d][5] = (u32)(b[d] + 2000); U32(f + 0x6a0) = bpm ? (u32)info[d] : 0;
}
/* What the screen does with a song: its own track info (path at +8, then node, stick, list, 0 and the number from +0x314 on) goes to onEv_Load, which
 * makes the engine's track info of it and calls DjEngineIF::load. Nothing of the engine's is written here */
static void screen_loads(int d, int kind, u32 id)
{
    static u8 inn[2][0x400], ti[2][0x4a4]; static u32 fn[64], ob[2]; for (int i = 0; i < 64; i++) fn[i] = (u32)one; ob[0] = (u32)fn;
    memset(inn[d], 0, sizeof inn[d]); inn[d][0x26] = (u8)(d + 1); *(u32 *)(inn[d] + 0x30) = (u32)dj; *(u32 *)(inn[d] + 0x9c) = (u32)ob;
    memset(ti[d], 0, sizeof ti[d]); snprintf((char *)ti[d] + 8, 200, STICK "/%s", song[d]); ti[d][0x315] = (u8)kind; ti[d][0x316] = 1; *(u32 *)(ti[d] + 0x318) = id;
    u8 *rec = (u8 *)st(d); rec[8] = 0; rec[9] = (u8)kind; rec[10] = 1; *(u32 *)(rec + 12) = id;       /* the load record, as BROWSE_REC shows it on the player */
    FN(int, 0x275738, void *, void *)(inn[d], ti[d]);
}
static int load_both(int bpm)
{
    static u32 id = 9000; int ok = 1;
    for (int d = 0; d < 2; d++) { grid(d, 0); *st(d) = 7; screen_loads(d, 2, ++id); }
    usleep(200000);
    for (int d = 0; d < 2; d++) { int i = 0; while (i < 2000 && !*(volatile u8 *)(pl[d] + 0xe66)) { usleep(10000); i++; } ok &= i < 2000; *st(d) = 18; if (bpm) grid(d, bpm); FN(int, 0x437a0, void *, int, int, int, int)(dj, d, 0, 0, 0); }      /* loaded: it plays by itself here, the screen would have stopped it */
    usleep(300000); for (int d = 0; d < 2; d++) { FN(int, 0x43a90, void *, int, int)(dj, d, 0); usleep(100000); ok &= !*(u8 *)(pl[d] + 0xe77) && place(d) < 4410; }
    for (int t = ms(), last = -1, now; ms() - t < 600; last = now) { now = decoded(0) + decoded(1); if (now != last) t = ms(); usleep(20000); }      /* all is decoded that will be */
    return ok;
}
static void play(void) { for (int d = 0; d < 2; d++) FN(int, 0x43600, void *, int, int, int, int, int)(dj, d, 0, 1, 0, 0); usleep(300000); for (int d = 0; d < 2; d++) silent[d] = longest[d] = longest_at[d] = wraps[d] = 0, was[d] = place(d); frames_heard = 0; hears = 1; }
#ifdef SAY
static void hear(int until_ms) { for (int t = ms(), n = 0; frames_heard / 441 * 10 < until_ms && ms() - t < 300000; n++) { usleep(10000); if (n % 25 == 0) for (int d = 0; d < 2; d++) { int in = 0, l = loop_of(d, &in); printf("    %d ms deck %d: place %d of %d, plays %d, loop %d from %d, silent %d, page state %d next %u window %d %d %d ends %d %d buf %d %d error %d %d\n", frames_heard / 441 * 10, d + 1, place(d), decoded(d), *(u8 *)(pl[d] + 0xe77), l, in, silent[d], (int)U32(page_of(d) + 0x74c), U32(page_of(d) + 0x60), U32(page_of(d) + 0x720), U32(page_of(d) + 0x724), *(u8 *)(page_of(d) + 0x750), U32(page_of(d) + 0x704), U32(page_of(d) + 0x6fc), U32(rd[d] + 0x90), U32(rd[d] + 0x94), U32(rd[d] + 0x140d9e8), U32(rd[d] + 0x140d9ec)); } } }
#else
static void hear(int until_ms) { for (int t = ms(); frames_heard / 441 * 10 < until_ms && ms() - t < 300000; ) usleep(10000); }
#endif
static void tempo(int d, int percent, int mt)                        /* range 2 = 16 %, the fader from -1 to 1 */
{
#ifdef NOTEMPO
    return;
#endif
    FN(int, 0x440e0, void *, int, int)(dj, d, 2); FN(int, 0x43ec8, void *, int, float)(dj, d, (float)percent / 16); FN(int, 0x442f8, void *, int, int)(dj, d, mt);
}
static int per_second(int d) { static const char *const W[] = { ".mp3", ".wav" }; return strstr(song[d], W[0]) ? 40000 : strstr(song[d], ".flac") ? 69600 : 176400; }

static void a_loop(const char *c)
{
    int v[5] = { 0 }; char name[80]; for (int i = 0; i < 5 && (c = strchr(c, ':')); i++) v[i] = atoi(++c);
    int beats = v[0], len = beats * 46875 / 100, sound = len + 500 + 1900;      /* ms, at 128 */
    for (int d = 0; d < 2; d++) limit[d] = (int)((i64)sound * per_second(d) / 1000);
    int ok = load_both(12800); for (int d = 0; d < 2; d++) { tempo(d, v[1 + 2 * d], v[2 + 2 * d]); printf("  deck %d: %d ms decoded, tempo %d, reading %s\n", d + 1, decoded(d) / 441 * 10, FN(int, 0x43e18, void *, int)(dj, d), gave_up(d) ? "over" : "goes on"); }
    play(); usleep(200000); pull(); hear((sound + 3 * len + len / 2) * 100 / 84);
    for (int d = 0; d < 2; d++) {
        int in = 0, n = loop_of(d, &in), got = (n * 128 / 60 + RATE / 2) / RATE; snprintf(name, sizeof name, "%d beats, tempo %d, Master Tempo %s", beats, v[1 + 2 * d], v[2 + 2 * d] ? "on" : "off");
        if (got != beats) printf("  deck %d loops %d beats, not %d\n", d + 1, got, beats);
        check(ok && got == beats && longest[d] < RATE / 25 && wraps[d] >= 3, song[d], d, name);
    }
}
static void to_the_end(const char *c)
{
    int o = !strcmp(c, "once"), k = count("in memory, "), ok, len[2];
    for (int d = 0; d < 2; d++) limit[d] = o ? 12 * per_second(d) : 0, once[d] = o;
    ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0);
    if (o) for (int d = 0; d < 2; d++) { int up = gave_up(d); printf("  deck %d: reading %s\n", d + 1, up ? "over" : "goes on"); ok &= up; }
    play(); for (int i = 0; i < 600 && count("in memory, ") < k + 2; i++) usleep(50000);
    ok &= count("in memory, ") >= k + 2; for (int d = 0; d < 2; d++) len[d] = FN(int, 0x7c4a0, u32)(pl[d]);
    if (!strcmp(c, "dying")) { limit[0] = limit[1] = 1; usleep(5000000); for (int d = 0; d < 2; d++) printf("  deck %d: reading %s\n", d + 1, gave_up(d) ? "over" : "goes on"); }
    pull(); int shorter = len[0] < len[1] ? len[0] : len[1]; hear(shorter / 441 * 10 - 1000);
    /* one bad read: the player's MP3 decoder has lost up to four frames there, about 90 ms, once. Without keep it is silent for good */
    for (int d = 0; d < 2; d++) check(ok && longest[d] < (o ? RATE / 10 : RATE / 25) && !wraps[d] && place(d) > shorter - 3 * RATE, song[d], d, o ? "one short read, then all of it in memory, then pulled" : *c == 'd' ? "in memory, no read works for 5 s, then pulled" : "all of it in memory, then pulled");
}
static void early(void)
{
    for (int d = 0; d < 2; d++) limit[d] = 6 * per_second(d);        /* else the whole WAV can be here before the pull, and nothing has to loop */
    int ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0);
    play(); pull(); hear(17600 + 17600 + 45000 + 5000);              /* a WAV: what is decoded, the 3 MB the player has read, three rounds */
    for (int d = 0; d < 2; d++) check(ok && longest[d] < RATE / 25 && (wraps[d] >= 2 || strstr(song[d], ".mp3")), song[d], d, "pulled as soon as it plays");
}
static void saved(const char *c)
{
    static u8 cue[2][0x338]; int beats = atoi(strchr(c, ':') + 1), in = 20 + 16 * 46875 / 100, out = in + beats * 46875 / 100; char name[80];
    limit[0] = limit[1] = 0; int ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0);
    for (int d = 0; d < 2; d++) { *(u32 *)(cue[d] + 0x318) = in; *(u32 *)(cue[d] + 0x324) = out; *(unsigned short *)(cue[d] + 0x330) = beats; *(unsigned short *)(cue[d] + 0x332) = 1; cue[d][0x334] = cue[d][0x335] = 1; printf("  deck %d: set %d\n", d + 1, FN(int, 0x46a04, void *, int, void *)(dj, d, cue[d])); }
    play(); hear(in + 1000); for (int d = 0; d < 2; d++) { int at = 0, n = loop_of(d, &at); printf("  deck %d: loop %d ms from %d ms, place %d ms\n", d + 1, n * 10 / 441, at * 10 / 441, place(d) * 10 / 441); }
    hear(out + (out - in) + 6000); snprintf(name, sizeof name, "saved loop of %d beats", beats);
    for (int d = 0; d < 2; d++) check(ok && longest[d] < RATE / 25 && wraps[d] >= 2, song[d], d, name);
}
static void far(const char *c)
{
    int s = atoi(strchr(c, ':') + 1), back = *c == 'b', k = count("same file: the rest"), end[2], in = 0, most = 0; char name[80];
    for (int d = 0; d < 2; d++) limit[d] = s * per_second(d);
    ours = 1; int ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0), end[d] = FN(int, 0x7c4a0, u32)(pl[d]);
    play(); usleep(4000000); pull(); syscall(38, STICK, STICK "-gone");
    for (int t = ms(); ms() - t < 200000 && !(loop_of(0, &in) && loop_of(1, &in)); ) usleep(20000);
    for (int d = 0; d < 2; d++) { int n = loop_of(d, &in), b = (n * 128 / 60 + RATE / 2) / RATE; printf("  deck %d: at %d ms, a loop of %d beats from %d ms on\n", d + 1, place(d) / 441 * 10, b, in / 441 * 10); ok &= b >= 64; if (n > most) most = n; }
    if (back) {
        hear(frames_heard / 441 * 10 + 3000); limit[0] = limit[1] = 0; syscall(38, STICK "-gone", STICK);
        for (int t = ms(); ms() - t < 30000 && count("same file: the rest") < k + 2; ) usleep(50000); ok &= count("same file: the rest") == k + 2;
        for (int t = ms(); ms() - t < 250000 && (place(0) < end[0] - 2 * RATE || place(1) < end[1] - 2 * RATE); ) usleep(20000);
    } else hear(frames_heard / 441 * 10 + 2 * (most / 441 * 10) + 33000);
    snprintf(name, sizeof name, back ? "%d s here, a long loop, then the stick is in again" : "%d s here: a long loop", s);
    for (int d = 0; d < 2; d++) check(ok && longest[d] < RATE / 25 && (back ? wraps[d] <= 1 && place(d) >= end[d] - 3 * RATE && !loop_of(d, &in) : wraps[d] >= 2), song[d], d, name);
}
/* TRACK SEARCH back inside memory (src/mods/keep/keep_jump.c): the same call, Player::setPlayingPosition(0), while the song plays. Three times with the
 * stick, three times without it. What the key itself does, and AUTO CUE, are not here: there is no screen */
static void restart(void)
{
    int k = count("in memory, "), ok, near = 0; char name[90]; ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0);
    play(); for (int i = 0; i < 1200 && count("in memory, ") < k + 2; i++) usleep(50000);
    ok &= count("in memory, ") >= k + 2;
    for (int r = 0; r < 6; r++) {
        if (r == 3) pull();
        hear(frames_heard / 441 * 10 + 9000);
        for (int d = 0; d < 2; d++) { int from = place(d); FN(void, 0x7c540, u32, int, int)(pl[d], 0, 0); usleep(400000); near += place(d) < 3 * RATE && from > 5 * RATE; }
    }
    hear(frames_heard / 441 * 10 + 15000); snprintf(name, sizeof name, "back to its beginning six times (%d of 12 seen), the stick out after three", near);
    /* an MP3 begins with the 50 ms its coder put there: silence that ends there is the song's own */
    for (int d = 0; d < 2; d++) printf("  deck %d: that silence ends at %d ms of the song\n", d + 1, longest_to[d] * 10 / 441);
    for (int d = 0; d < 2; d++) check(ok && near == 12 && (longest[d] < RATE / 25 || (longest_to[d] < 60 * RATE / 1000 && longest[d] <= longest_to[d] + 128)) && wraps[d] == 6 && place(d) > 10 * RATE, song[d], d, name);
}
/* USB STOP, by the player's own request_usb_stop: both decks stand, or deck 1 plays, or only a part of the songs is here. Then the stick is gone and
 * they play. The stick is let go of when both decks have answered (+0x95, +0x96), the library has (+0x97, not here) and check_usb_stop_state agrees */
static int on_stick(void) { char p[64], to[200]; int n = 0; for (int i = 3; i < 1024; i++) { snprintf(p, sizeof p, "/proc/self/fd/%d", i); int k = readlink(p, to, sizeof to - 1); if (k > 0) { to[k] = 0; n += !strncmp(to, STICK, sizeof STICK - 1); } } return n; }
static void stop(const char *c)
{
    int part = !strcmp(c, "stop:part"), one_ = !strcmp(c, "stop:one"), k = count("in memory, "), stay = count("its stick (USB1) goes, USB STOP"), ok; char name[90];
    for (int d = 0; d < 2; d++) limit[d] = part ? 6 * per_second(d) : 0, once[d] = 0;
    ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0);
    if (one_) FN(int, 0x43600, void *, int, int, int, int, int)(dj, 0, 0, 1, 0, 0);
    for (int i = 0; i < (part ? 60 : 1200) && count("in memory, ") < k + 2; i++) usleep(50000);
    int whole = count("in memory, ") - k, before = on_stick(); unloads = 0; mgr[0x88 / 4] = 2; mgr[0x3b0 / 4] = 2;
    for (int d = 0; d < 2; d++) FN(void, 0x2450f8, void *, int, int)(ui[d], 1, 2);         /* the button goes down */
    usleep(500000); int t = ms(); FN(int, 0x295f78, u32 *, void *)(mgr, 0); t = ms() - t;             /* and was held */
    int stays = count("its stick (USB1) goes, USB STOP") - stay, open_ = on_stick(), steps = ((u8 *)mgr)[0x95] + ((u8 *)mgr)[0x96];
    printf("  %d songs in memory; %d files open on the stick before, %d after; %d decks stay, %d unloaded by the player; it took %d ms, open answers %d\n", whole, before, open_, stays, unloads, t, steps);
    if (part) { check(ok && !whole && unloads == 2 && !stays, "both", 0, "USB STOP with a part of the songs in memory: the player's own way"); mgr[0x88 / 4] = 0; limit[0] = limit[1] = 0; return; }
    ((u8 *)mgr)[0x97] = 0; FN(void, 0x29642c, u32 *)(mgr); int done = !mgr[0x88 / 4];
    limit[0] = limit[1] = 1; syscall(38, STICK, STICK "-gone");       /* unmounted: nothing can be read or opened any more */
    int len[2]; for (int d = 0; d < 2; d++) len[d] = FN(int, 0x7c4a0, u32)(pl[d]); int shorter = len[0] < len[1] ? len[0] : len[1];
    if (one_) { silent[0] = longest[0] = wraps[0] = 0; usleep(200000); }
    play(); hear(4000); for (int d = 0; d < 2; d++) FN(void, 0x7c540, u32, int, int)(pl[d], 0, 0);
    hear(4000 + shorter / 441 * 10 - 1500); syscall(38, STICK "-gone", STICK); snprintf(name, sizeof name, "USB STOP, %s, the stick out, PLAY, back to the beginning", one_ ? "deck 1 plays" : "both stand");
    for (int d = 0; d < 2; d++) check(ok && whole == 2 && !unloads && stays == 2 && !open_ && !steps && done && (longest[d] < RATE / 25 || longest_to[d] < 60 * RATE / 1000) && place(d) > shorter - 4 * RATE, song[d], d, name);
}
static int load_one(int d, u32 id)
{
    int i = 0; *st(d) = 7; screen_loads(d, 2, id); usleep(200000);
    while (i < 2000 && !*(volatile u8 *)(pl[d] + 0xe66)) { usleep(10000); i++; }
    *st(d) = 18; grid(d, 12800); tempo(d, 0, 0); FN(int, 0x43600, void *, int, int, int, int, int)(dj, d, 0, 1, 0, 0); return i < 2000;
}
static void pulled(const char *c)
{
    int v[4] = { 0 }, in, ok, step = 0, least = 9999, most[2] = { 0, 0 }, at_[2] = { 0, 0 }; char name[120]; for (int i = 0; i < 4 && (c = strchr(c, ':')); i++) v[i] = atoi(++c);
    limit[0] = limit[1] = 0; speed = v[2];
    ok = load_one(0, 7001); int t0 = ms(); usleep((u32)(v[0] - v[1]) * 1000000u); ok &= load_one(1, 7002); int t1 = ms(); usleep((u32)v[1] * 1000000u); if (memory) printf("  %d MB free when it is pulled\n", free_now());
    printf("  loaded %d ms and %d ms ago, at %d ms and %d ms, decoded to %d ms and %d ms\n", ms() - t0, ms() - t1, place(0) / 441 * 10, place(1) / 441 * 10, decoded(0) / 441 * 10, decoded(1) / 441 * 10);
    for (int d = 0; d < 2; d++) silent[d] = longest[d] = longest_at[d] = wraps[d] = 0, was[d] = place(d);
    frames_heard = 0; hears = 1; limit[0] = limit[1] = 1; syscall(38, STICK, STICK "-gone"); pull();
    for (int t = ms(); frames_heard / 441 * 10 < 150000 && ms() - t < 400000; usleep(20000)) for (int d = 0; d < 2; d++) { int n = loop_of(d, &in), b = (n * 128 / 60 + RATE / 2) / RATE; if (b > most[d]) most[d] = b, at_[d] = frames_heard / 441 * 10;
        int h = frames_heard / 441 * 10; if (memory && free_now() < least) least = free_now();
        if (v[3] && !step && h > v[3] * 1000) { step = 1; limit[0] = limit[1] = 0; syscall(38, STICK "-gone", STICK); }                  /* the stick is in again ... */
        else if (step == 1 && h > v[3] * 1000 + 5000) { step = 2; limit[0] = limit[1] = 1; syscall(38, STICK, STICK "-gone"); pull(); } }      /* ... and 5 s later it is pulled once more */
    speed = 0; syscall(38, STICK "-gone", STICK); snprintf(name, sizeof name, "pulled %d s and %d s after the loads, %d MB/s%s%s", v[0], v[1], v[2], memory ? ", little memory" : "", v[3] ? ", in again, pulled again 5 s later" : "");
    if (memory) printf("  %d MB free without its copies, at least %d MB with them; the stick was pulled %d times\n", memory, least, 1 + step / 2);
    for (int d = 0; d < 2; d++) { printf("  deck %d: its longest loop %d beats, %d ms after the pull\n", d + 1, most[d], at_[d]); check(ok && longest[d] < RATE / 25 && most[d] >= 64 && (at_[d] > 20000 || memory || v[3]), song[d], d, name); }
}
static void refuse(const char *c)
{
    int s = atoi(strchr(c, ':') + 1), k = count("step 4, loops"), in = 0, asked = 0, n[2]; char name[80];
    for (int d = 0; d < 2; d++) limit[d] = s * per_second(d);
    int ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0);
    play(); usleep(200000); for (int d = 0; d < 2; d++) *(volatile u8 *)(pl[d] + 0xe67) = 1;
    pull();
    for (int t = ms(); ms() - t < 60000 && frames_heard / 441 * 10 < s * 1000 + 3000 && !asked; usleep(5000)) asked = count("step 4, loops") >= k + 2;
    usleep(2000000 * 10 / pace); for (int d = 0; d < 2; d++) n[d] = loop_of(d, &in), *(volatile u8 *)(pl[d] + 0xe67) = 0;
    printf("  ours was %s; as long as the engine refuses: %s\n", asked ? "asked for on both decks" : "not asked for", n[0] || n[1] ? "a loop all the same" : "no loop");
    hear(s * 1000 + 30000); snprintf(name, sizeof name, "%d s here, the first loop refused", s);
    for (int d = 0; d < 2; d++) { int l = loop_of(d, &in); printf("  deck %d: a loop of %d beats\n", d + 1, (l * 128 / 60 + RATE / 2) / RATE); check(ok && !n[d] && l && longest[d] < RATE / 25 && wraps[d] >= 2, song[d], d, name); }
}
static void mix(void)
{
    int k = count("in memory, "), ok, old; limit[0] = limit[1] = 0; ok = load_both(12800); for (int d = 0; d < 2; d++) tempo(d, 0, 0);
    play(); for (int i = 0; i < 600 && count("in memory, ") < k + 2; i++) usleep(50000);
    ok &= count("in memory, ") >= k + 2; limit[0] = limit[1] = 1; syscall(38, STICK, STICK "-gone"); pull(); hear(frames_heard / 441 * 10 + 3000);
    tempo(1, 2, 1); hear(frames_heard / 441 * 10 + 5000); old = longest[0]; FN(int, 0x437a0, void *, int, int, int, int)(dj, 0, 1, 1, 0); hear(frames_heard / 441 * 10 + 2000);
    int held = count("deck 1: "), stood = !*(u8 *)(pl[0] + 0xe77); grid(0, 0); *st(0) = 7; screen_loads(0, 2, 8001); usleep(1500000); *st(0) = 19;      /* 19: no file, as the player says it */
    hear(94000); printf("  deck 1: longest silence %d ms before its pause, then %s; %d lines about it in the log since the load\n", old * 10 / 441, stood ? "it stands" : "it plays", count("deck 1: ") - held);
    check(ok && stood && old < RATE / 25 && longest[1] < RATE / 25 && !wraps[1] && *(u8 *)(pl[1] + 0xe77) && place(1) > 85 * RATE, song[1], 1, "pulled in a mix, the other deck is paused and loaded from the stick that is gone");
    syscall(38, STICK "-gone", STICK); limit[0] = limit[1] = 0;
}
/* The numbers of keep_layout.h, which the tests without the player's program use, against what the program does */
static void layout(void)
{
    int ok = load_both(0); u32 id = 9000;
    for (int d = 0; d < 2; d++) {
        u32 p = page_of(d); u8 *t = (u8 *)p + KL_PAGE_TRACK; id = *(u32 *)((u8 *)st(d) + 12);
        printf("  deck %d: from +0x%x of the page stream's track info: %x %x %x %x, number %u, source %d\n", d + 1, KL_TRACK_NODE, t[KL_TRACK_NODE], t[KL_TRACK_KIND], t[KL_TRACK_LIST], t[KL_TRACK_LIST + 1], *(u32 *)(t + KL_TRACK_ID), *(int *)(t + KL_TRACK_FROM));
        for (int i = 0x300; i < 0x330; i++) if (t[i]) printf("    +0x%x = %x\n", i, t[i]);
        int good = ok && !strcmp((char *)t, (char *)U32(rd[d] + 4)) && t[KL_TRACK_KIND] == 2 && !t[KL_TRACK_NODE] && t[KL_TRACK_LIST] == 1 && *(u32 *)(t + KL_TRACK_ID) == id && !*(int *)(t + KL_TRACK_FROM) && U32(p) == KL_PAGE_VT && U32(U32(p + KL_PAGE_SOURCE)) == KL_LOCAL_VT;
        checks++; fails += !good; printf("%s %s, deck %d: keep_layout.h is what the player's load writes\n", good ? "PASS" : "FAIL", song[d], d + 1);
    }
}
static void probe(void)
{
    char so[80]; if (getenv("MEMORY")) memory = atoi(getenv("MEMORY")); munmap((void *)0x18b0000, 4096); song[0] = getenv("SONG1"); song[1] = getenv("SONG2"); if (getenv("PACE")) pace = atoi(getenv("PACE"));
    put(0x364a8, s_read, 0, 0); put(0x2450f8, s_nothing, 2, 0xe8bd40f8); put(0x2b4c08, s_nothing, 0, 0); put(0x2b33d8, zero, 0, 0); put(0x2b3310, zero, 0, 0); put(0x293de4, s_done, 0, 0);
    snprintf(so, sizeof so, "/out/%s", getenv("LIB")); if (!dlopen(so, 2)) { printf("FAIL %s\n", dlerror()); return; }
    for (int i = 0; i < 64; i++) dv_vt[i] = (u32)zero, ui_vt[i] = (u32)one; dv_vt[16] = (u32)dv_size; dv_vt[17] = (u32)dv_rate; dv[0] = (u32)dv_vt;
    dj = FN(void *, 0x29ed8, void)(); FN(void, 0x42710, void *, void *)(dj, dv); pe = U32(0x010d68b0);
    for (int d = 0; d < 2; d++) { pl[d] = U32(U32(pe + 0xc) + 4 * d); rd[d] = U32(pl[d] + 0xc8); }
    for (int i = 0; i < 16; i++) mm_vt[i] = (u32)one; mm[0] = (u32)mm_vt; ui_vt[4] = (u32)s_unload; ui_vt[6] = (u32)s_emer; mgrs[0] = (u32)mgr; list[0] = (u32)mgrs; list[2] = 1;
    for (int d = 0; d < 2; d++) { ui[d][0] = (u32)ui_vt; ui[d][1] = (u32)mm; ((u8 *)ui[d])[0x26] = (u8)(d + 1); ui[d][0x1b4 / 4] = (u32)list; }
    mgr[1] = (u32)mm; mgr[0x84 / 4] = 1; mgr[0x3b0 / 4] = 2; mgr[0x3ac / 4] = 1; mgr[0x3d8 / 4] = (u32)ui[0]; mgr[0x3dc / 4] = (u32)ui[1];
    usleep(1500000); int t; pthread_create(&t, 0, audio, 0);
    static char all[2000]; strncpy(all, getenv("CASES"), sizeof all - 1);
    for (char *c = all, *e; c && *c; c = e) { e = strchr(c, '/'); if (e) *e++ = 0; printf("== %s\n", c); fflush(0); hears = 0; if (!strncmp(c, "loop", 4)) a_loop(c); else if (!strcmp(c, "early")) early(); else if (!strcmp(c, "layout")) layout(); else if (!strcmp(c, "mix")) mix(); else if (!strncmp(c, "refuse", 6)) refuse(c); else if (!strncmp(c, "pulled", 6)) pulled(c); else if (!strcmp(c, "restart")) restart(); else if (!strncmp(c, "stop", 4)) stop(c); else if (!strncmp(c, "saved", 5)) saved(c); else if (!strncmp(c, "far", 3) || !strncmp(c, "back", 4)) far(c); else to_the_end(c); }
    run = 0; usleep(100000); printf("KEEPREAL: %d checks, %d failures\n", checks, fails);
}
int __libc_start_main(int (*m)(int, char **, char **), int argc, char **argv, void (*init)(int, char **, char **), void (*fini)(void), void (*rf)(void), void *se)
{ (void)m; (void)fini; (void)rf; (void)se; init(argc, argv, environ); probe(); fflush(0); _exit(0); }
