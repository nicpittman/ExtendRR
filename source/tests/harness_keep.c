/* harness_keep.c -- ExtendRR bench: harness modes `keep` and `keep_refused` (a deck's song stays in memory, src/mods/keep).
 * Included by harness.c after harness_decktest.c: the decks and their two songs are that file's. The stream each deck reads its song
 * through and the way of a stick out of the player are stand-ins behind the real first words.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/keep/keep.h"            /* KEEP_LEAVING */
#include "keep_layout.h"                      /* where the player's own load writes the stick: not out of the header under test */
#define KE_LOG(p) dt_wait(p, 0)
static struct { uint32_t vt; uint8_t rest[0x334]; } __attribute__((aligned(8))) ke_lis[2];
static uint32_t ke_page[2][0x760 / 4], ke_file[2][4], ke_ui[2][16], ke_mgr[0x420 / 4];
static volatile int ke_reads, ke_deleted, ke_answers[2], ke_unloads, ke_mutes, ke_asked;
#define KE_FILE(d) (*(FILE **)((char *)&ke_lis[d] + 0x31c))
#define KE_POS(d)  (*(int64_t *)((char *)&ke_lis[d] + 0x320))
#define KE_SEEK(d) (*((uint8_t *)&ke_lis[d] + 0x330))
static int kes_read(void *s, void *b, int n)                        /* LocalInputStream::read */
{
    FILE *f = *(FILE **)((char *)s + 0x31c); int64_t *pos = (int64_t *)((char *)s + 0x320); uint8_t *seek = (uint8_t *)s + 0x330;
    ke_reads++;
    if (!f) return 0;
    if (*seek) { if (fseek(f, (long)*pos, SEEK_SET) < 0) return 0; *seek = 0; }
    int r = (int)fread(b, 1, (size_t)n, f); *pos += r; return r;
}
static void *kes_d0(void *s) { FILE *f = *(FILE **)((char *)s + 0x31c); if (f) fclose(f); *(FILE **)((char *)s + 0x31c) = NULL; ke_deleted++; return s; }
static uint32_t ke_pl[2][0x1000 / 4];                               /* a Player as large as the real one */
static void ke_plays(int d, int on) { memcpy(ke_pl[d], dt_pl[d], sizeof dt_pl[d]); ((uint8_t *)ke_pl[d])[0xe77] = (uint8_t)on; ((uint32_t *)(uintptr_t)((uint32_t *)(uintptr_t)W32(0x10d68b0))[3])[d] = (uint32_t)(uintptr_t)ke_pl[d]; }
static int ke_loops[2];
static int kes_loop(void *dj, int deck) { (void)dj; ke_loops[deck & 1]++; return 0; }
static void kes_answer(void *p, int looping, int done) { if (looping == 1 && done == 1) ke_answers[*((uint8_t *)p + 0x26) - 1]++; }
static int  kes_unload(void *m, int d) { (void)m; (void)d; ke_unloads++; return 0; }
static void kes_mute(void *p, int on, int kind) { (void)p; (void)on; (void)kind; ke_mutes++; }
static int  kes_emloop(int d) { (void)d; ke_asked++; return 0; }
static int  ke_pulled = -1; static int kes_detach(int usb, int pulled) { (void)usb; ke_pulled = pulled; return 0; }
static void ke_word(uint32_t a, uint32_t v) { up_page(a); W32(a) = v; }
static void ke_load(int d)                                          /* what a load leaves behind */
{
    FILE *f = fopen(dt_file[d].path, "rb");
    memset(&ke_lis[d], 0, sizeof ke_lis[d]); ke_lis[d].vt = 0x3a7698; KE_FILE(d) = f;
    fseek(f, 0, SEEK_END); *(int64_t *)((char *)&ke_lis[d] + 0x328) = ftell(f); fseek(f, 0, SEEK_SET);
    ke_page[d][0] = 0x3a7778; ke_page[d][0x58 / 4] = (uint32_t)(uintptr_t)&ke_lis[d]; ((uint8_t *)ke_page[d])[KL_PAGE_TRACK + KL_TRACK_KIND] = (uint8_t)(2 + d); ke_page[d][(KL_PAGE_TRACK + KL_TRACK_FROM) / 4] = 0;
    ke_file[d][1] = (uint32_t)(uintptr_t)ke_page[d]; *(uint32_t *)(dt_file[d].path + 0x694) = (uint32_t)(uintptr_t)ke_file[d];
    ((uint8_t *)ke_ui[d])[0x26] = (uint8_t)(d + 1); W32(0x1e291a4 + 0x1610 + d * 0x5c) = 18;
}
static int ke_slot_read(int d, int64_t at, uint8_t *b, int n)
{
    if (at != KE_POS(d)) { KE_POS(d) = at; KE_SEEK(d) = 1; }
    return ((int (*)(void *, void *, int))(uintptr_t)W32(0x3a76a8))(&ke_lis[d], b, n);
}
static int ke_same(int d)                                           /* the whole song through the deck's stream: page after page, then backwards */
{
    static uint8_t want[12288], got[12288]; FILE *f = fopen(d ? DT_STICK "/two.copy" : DT_STICK "/one.copy", "rb"); long len; int ok = 1;
    fseek(f, 0, SEEK_END); len = ftell(f);
    for (int back = 0; back < 2 && ok; back++) for (long i = 0; i * 12288 < len && ok; i += back ? 7 : 1) {
        long at = (back ? len / 12288 - i : i) * 12288; int n = (int)(len - at < 12288 ? len - at : 12288);
        if (at < 0) break;
        fseek(f, at, SEEK_SET); if ((int)fread(want, 1, (size_t)n, f) != n) ok = 0;
        if (ke_slot_read(d, at, got, 12288) != n || memcmp(want, got, (size_t)n) || KE_POS(d) != at + n) ok = 0;
    }
    fclose(f); return ok;
}
static int ke_open(const char *name)                                /* how many files of that name are open in the player */
{
    DIR *d = opendir("/proc/self/fd"); struct dirent *e; char p[300], l[300]; int n = 0;
    while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/fd/%s", e->d_name); ssize_t k = readlink(p, l, sizeof l - 1); if (k > 0) { l[k] = 0; n += strstr(l, name) != NULL; } }
    if (d) closedir(d);
    return n;
}
static int ke_unload(int port, int deck)                            /* UsbStorageManager::request_play_unload */
{
    uint8_t *m = (uint8_t *)ke_mgr;
    m[0x95 + deck] = 1; ke_mgr[0x3b0 / 4] = (uint32_t)(2 + port); ke_mgr[0x3d8 / 4] = (uint32_t)(uintptr_t)ke_ui[0]; ke_mgr[0x3dc / 4] = (uint32_t)(uintptr_t)ke_ui[1];
    ((int (*)(void *, int))(uintptr_t)0x2956e0)(ke_mgr, deck);
    return m[0x95 + deck];
}
static void ke_player(void)                                         /* two decks, their songs, and all that Song rescue looks at (also for harness_movies.c) */
{
    static const uint32_t W[][2] = { KEEP_CODE, KEEP_GONE_CODE, KEEP_BEAT_CODE, KEEP_LOOP_CODE };
    dt_player(); system("cp " DT_STICK "/one.wav " DT_STICK "/one.copy; cp " DT_STICK "/two.wav " DT_STICK "/two.copy");
    ke_word(0x3a7698, 0); ke_word(0x364a8, 0); ke_word(0x365b0, 0); ke_word(0x2956e0, 0); ke_word(0x2450f8, 0); ke_word(0xdf9c0, 0); ke_word(0x269a9c, 0);
    stub(0x364a8, (void *)kes_read); stub(0x365b0, (void *)kes_d0); W32(0x3a769c) = 0x365b0; W32(0x3a76a8) = 0x364a8;
    dt_fn(0x2450f8, 0xe92d40f8u, 0xe1a04000u, 0xe8bd40f8u, 0, kes_mute);
    dt_fn(0xdf9c0, 0xe92d4008u, 0xe1a01000u, 0xe8bd4008u, 0, kes_emloop);
    dt_fn(0x269a9c, 0xe92d4070u, 0xe1a04000u, 0xe8bd4070u, 0, kes_answer);
    ke_word(0x2b3310, 0); dt_fn(0x2b3310, 0xe92d41f0u, 0xe1a05000u, 0xe8bd41f0u, 0, kes_detach);
    ke_word(0x472ac, 0); dt_fn(0x472ac, 0xe92d40f8u, 0xe1a05001u, 0xe8bd40f8u, 0, kes_loop); up_page(0x10d7528); W32(0x10d7528) = 0x00010004;
    { uint32_t *w = (uint32_t *)0x2956e0; w[0] = 0xe0802001u; w[1] = 0xe92d4010u; w[3] = 0xe8bd4010u; w[4] = 0xe51ff004u; w[5] = (uint32_t)(uintptr_t)kes_unload; }      /* w[2] is checked: the real word */
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { up_page(W[i][0]); W32(W[i][0]) = W[i][1]; }
    __builtin___clear_cache((char *)0x2956e0, (char *)0x295800);
    ke_word(0x46b6c, 0); dt_fn(0x46b6c, 0xe92d47f0u, 0xe1a05001u, 0xe8bd47f0u, 0, kes_loop); ke_word(0x46344, 0); dt_fn(0x46344, 0xe92d41f0u, 0xe1a05001u, 0xe8bd41f0u, 0, kes_loop); ke_plays(0, 1); ke_plays(1, 1);
}
static int keep_mode(const char *mode)
{
    int fails = 0, refused = !strcmp(mode, "keep_refused");
    ke_player();
    if (refused) W32(0x364dc) = 0xe5941324u;                        /* the stream keeps its place somewhere else */
    ke_load(0); ke_load(1);
    if (refused) SETCFG("rrfx = on\nbrowse = off\nsplash = off\nkeep_songs = on\n"); else SETCFG("rrfx = on\nbrowse = off\nsplash = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    if (refused) {
        MCHECK(KE_LOG("KEEP_REFUSED 0x364dc holds e5941324") && KE_LOG("MODULE keep_songs REFUSED"), "KR1 the stream is not the known one: refused, logged");
        MCHECK(W32(0x3a76a8) == 0x364a8 && W32(0x3a769c) == 0x365b0 && W32(0x2956e0) == 0xe0802001u, "KR2 nothing is hooked");
        goto done;
    }
    MCHECK(W32(0x3a76a8) == 0x364a8 && W32(0x3a769c) == 0x365b0 && W32(0x2956e0) == 0xe0802001u && !KE_LOG("KEEP deck"), "K1 not set: nothing is hooked, nothing is read");
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\nkeep_songs = on\nrescue_screen = on\n");
    MCHECK(dt_wait("KEEP ready", 3000) && W32(0x3a76a8) != 0x364a8, "K2 switched on while the player runs");
    { static uint8_t b[12288]; ke_slot_read(0, 0, b, 12288); }
    MCHECK(dt_wait("KEEP deck 1: in memory", 30000) && dt_wait("KEEP deck 2: in memory", 30000), "K3 both songs are copied");
    { int n = ke_reads; MCHECK(ke_same(0) && ke_same(1) && ke_reads == n, "K4 the same bytes, and the sticks are not read"); }
    MCHECK(ke_open("one.wav") == 1 && ke_open("two.wav") == 1, "K5 only the player's own files are open");
    { int m = open("/proc/self/mem", O_RDONLY); dup2(m, fileno(KE_FILE(0))); close(m); char c; MCHECK(read(fileno(KE_FILE(0)), &c, 1) < 0, "K6 stick 1 gives read errors now"); }
    MCHECK(ke_same(0), "K7 deck 1 reads its song to the end");
    if (!KEEP_LEAVING) {
        MCHECK(W32(0x2956e0) == 0xe0802001u && W32(0x2450f8) == 0xe92d40f8u && W32(0xdf9c0) == 0xe92d4008u && ke_unload(0, 0) == 1 && ke_unloads == 1, "K8 the stick's way out is the player's own");
        W32(0x1e291a4 + 0x1610) = 7; ((void *(*)(void *))(uintptr_t)W32(0x3a769c))(&ke_lis[0]); MCHECK(ke_deleted == 1 && ke_open("one.wav") == 0, "K9 unloaded: no file is open");
        goto loaded_again;
    }
    ((void (*)(void *, int, int))(uintptr_t)0x2450f8)(ke_ui[0], 1, 2); MCHECK(ke_mutes == 0, "K8 USB STOP does not mute it");
    ((void (*)(void *, int, int))(uintptr_t)0x2450f8)(ke_ui[0], 1, 3); ((void (*)(void *, int, int))(uintptr_t)0x2450f8)(ke_ui[0], 0, 2); MCHECK(ke_mutes == 2, "K9 another stick's mute, and mute off, are the player's");
    MCHECK(ke_unload(0, 0) == 2 && ke_answers[0] == 1 && !ke_unloads && !KE_FILE(0), "K10 the stick goes: answered once, the file is closed");
    MCHECK(((int (*)(int))(uintptr_t)0xdf9c0)(0) == 1 && ((int (*)(int))(uintptr_t)0xdf9c0)(1) == 0 && ke_asked == 1, "K11 the library keeps the title of deck 1 only");
    ((int (*)(int, int))(uintptr_t)0x2b3310)(1, 0); MCHECK(ke_pulled == 1 && KE_LOG("KEEP the stock screen keeps a deck.s song after USB STOP: on"), "K11b USB STOP: the library is told to ask first, so the stock screen keeps deck 1");
    MCHECK(ke_unload(0, 1) == 1 && ke_unloads == 1, "K12 deck 2 has its song from the other stick: the player's own way");
    ((int *)ke_mgr)[0x3d0 / 4] = 2; ke_unload(1, 1); MCHECK(ke_unloads == 2 && KE_FILE(1), "K13 standby: everything goes the player's way"); ((int *)ke_mgr)[0x3d0 / 4] = 0;
    MCHECK(ke_same(0) && KE_LOG("KEEP deck 1 plays on, step 1: its stick .USB1. goes"), "K14 it plays on, one line in the log");
    W32(0x1e291a4 + 0x1610) = 7; ((void *(*)(void *))(uintptr_t)W32(0x3a769c))(&ke_lis[0]); MCHECK(ke_deleted == 1 && ((int (*)(int))(uintptr_t)0xdf9c0)(0) == 0, "K15 another song is loaded: over");
    ((int (*)(int, int))(uintptr_t)0x2b3310)(1, 0); MCHECK(ke_pulled == 0, "K15a and USB STOP is the player's own again");
    MCHECK(dt_wait("KEEP deck 1: 7 MB back [0-9]+ ms after its deck let go of it", 1000), "K15b its memory is back at once");
    system("grep 'MB back' /dev/shm/extendrr/extendrr.log | cut -c1-160");
loaded_again:
    system("grep -c 'KEEP deck 1: in memory' /dev/shm/extendrr/extendrr.log > /dev/shm/ke_n"); ke_load(0);
    MCHECK(dt_wait("KEEP deck 1: in memory.* 0 MB held", 0) == 0 && ({ int n = 0; for (int i = 0; i < 300 && n < 2; i++) { FILE *f = popen("grep -c 'KEEP deck 1: in memory' /dev/shm/extendrr/extendrr.log", "r"); if (fscanf(f, "%d", &n) != 1) n = 0; pclose(f); usleep(100000); } n == 2; }), "K16 the next song is copied too");
    ke_reads = 0; SETCFG("rrfx = on\nbrowse = off\nsplash = off\nkeep_songs = off\n"); usleep(1500000);
    MCHECK(ke_same(0) && ke_same(1) && ke_reads > 1000, "K17 switched off: the decks read their sticks again");
done:
    MCHECK(KE_LOG("CORE_READY") && KE_LOG("MODULE rrfx ON"), "K18 core ready, other modules on");
    system("grep -E 'KEEP' /dev/shm/extendrr/extendrr.log | cut -c1-260 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
