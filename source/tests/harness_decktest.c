/* harness_decktest.c -- ExtendRR bench: harness modes `decktest`, `decktest_faults` and `decktest_refused` (src/mods/decktest, src/mods/decks).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two fake decks that play WAV files, an audio thread that calls MasterOutChannel::update through its vtable every
 * 1.45 ms, and stand-ins for the tempo engine's functions behind their real first instructions. The stand-in for
 * update fills the four outputs; whatever the hook does, they must be the same afterwards.
 *
 * decktest_faults: the test must be able to fail. One made-up fault at a time (a late block, a deck that runs dry, a slow stick, a full
 * processor, a song that ends), always in the first part with 3 decks: the rule that is named must catch it, and the others must not.
 */
#define DT_STICK "/dev/shm/dt_stick"
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define PLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
static struct { volatile int on, hold, slow, bad; volatile unsigned calls, wrong, made, managers, anew; volatile uint32_t want; } dt;
static float dt_out[4][128];                     /* master, booth, headphones, recording */
static uint32_t dt_self[16], *dt_fg[2], dt_pl[2][128], dt_info[2][8], dt_rd[2][64], dt_stat[2][16];
static struct { char path[0x69c]; uint32_t info, more[8]; } dt_file[2];

/* the module's own reads come here (build.sh exports it): a stick that needs so many ms for its next piece of 64 KB */
static volatile int dt_slow_read;
ssize_t read(int fd, void *b, size_t n) { if (n == 65536 && dt_slow_read) { int ms = dt_slow_read; dt_slow_read = 0; usleep((unsigned)ms * 1000); } return syscall(3 /* read */, fd, b, n); }
/* /proc/stat as the module is told to read it: how much of each core is free, % */
static volatile int dt_free[2] = { 60, 60 };
static void *dt_stats(void *arg)
{
    unsigned long long t[2][2] = { { 1000, 1000 }, { 1000, 1000 } }; char b[200];
    (void)arg;
    for (;;) {
        for (int c = 0; c < 2; c++) { t[c][0] += (unsigned)(100 - dt_free[c]) * 10; t[c][1] += (unsigned)dt_free[c] * 10; }
        int n = snprintf(b, sizeof b, "cpu 0\ncpu0 %llu 0 0 %llu 0 0 0 0\ncpu1 %llu 0 0 %llu 0 0 0 0\n", t[0][0], t[0][1], t[1][0], t[1][1]), fd = open("/dev/shm/dt_stat.new", O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) { if (write(fd, b, n) != n) dt.bad++; close(fd); rename("/dev/shm/dt_stat.new", "/dev/shm/dt_stat"); }
        usleep(10000);
    }
    return NULL;
}
static uint32_t dt_sum(void) { const uint32_t *w = (const void *)dt_out; uint32_t h = 7; for (unsigned i = 0; i < sizeof dt_out / 4; i++) h = h * 31 + w[i]; return h; }
static void dts_update(void *self, int n)
{
    static unsigned k;
    if (self != dt_self || n != 64) dt.wrong++;
    for (unsigned i = 0; i < 512; i++) dt_out[i >> 7][i & 127] = (float)(k * 7919 + i * 31 & 0xffff) / 65536.f;
    k++; dt.want = dt_sum();
}
static void *dt_audio(void *arg)
{
    (void)arg;
    for (;;) {
        if (dt.hold) { usleep((unsigned)dt.hold * 1000); dt.hold = 0; }
        if (dt.on) { ((void (*)(void *, int))(uintptr_t)W32(0x3c0600))(dt_self, 64); dt.calls++; if (dt_sum() != dt.want) dt.wrong++; }
        usleep(1451);
    }
    return NULL;
}
/* the tempo engine: +4 the Master Tempo object, +0x10 itself (emitMessage's first word reads it), +0x20 speed, +0x24 mode, +0x28 reader */
/* Master Tempo in small, by the player's rules (rr108.h FGPR_LEFT): a worker makes 512 frames in 0.7 ms, and nothing comes of the first four times
 * it is asked. It is asked at every 512th frame; if fewer than 512 wait just then it begins anew, 56 blocks the plain way */
static struct dts_mt { uint32_t *m, *f, *ring; int asked, done, plain, turn; } dts_mt[4]; static pthread_mutex_t dts_m = PTHREAD_MUTEX_INITIALIZER;
static struct dts_mt *dts_of(const uint32_t *m) { for (int i = 0; i < 4; i++) if (dts_mt[i].m == m) return &dts_mt[i]; return NULL; }
static void dts_anew(struct dts_mt *t) { t->asked = t->done = t->plain = 0; t->turn++; t->ring[4] = 0; t->f[0x199794 / 4] = 0; t->f[0x1a1bfc / 4] = 0; }
static void *dts_worker(void *a)
{
    struct dts_mt *t = a; syscall(SYS_prctl, 15 /* PR_SET_NAME */, (unsigned long)"mt_standin", 0UL, 0UL, 0UL);      /* made by xrr_xd, it would carry that name and count as the engine's; it never ends */
    for (;;) {
        pthread_mutex_lock(&dts_m); int turn = t->turn, work = t->done < t->asked; pthread_mutex_unlock(&dts_m);
        usleep(work ? 700 : 200);
        pthread_mutex_lock(&dts_m); if (work && turn == t->turn && ++t->done > 4) t->ring[4] += 512; pthread_mutex_unlock(&dts_m);
    }
    return NULL;
}
static void dts_step(struct dts_mt *t)           /* one block of 64 */
{
    pthread_mutex_lock(&dts_m);
    int32_t *left = (int32_t *)&t->f[0x199794 / 4]; uint32_t *way = &t->f[0x1a1bfc / 4];
    if (*left <= 0) {
        if (*way == 2 ? t->ring[4] < 512 : t->plain >= 56 && t->ring[4] < 1024) { dts_anew(t); dt.anew++; }
        else if (t->plain >= 56) *way = 2;
        t->asked++; *left += 512;
    }
    *left -= 64;
    if (*way == 2) t->ring[4] -= 64; else t->plain++;
    t->f[0x199888 / 4] = t->plain < 56 ? 3584u - 64u * (unsigned)t->plain : 0;       /* FGPR_PLAIN */
    pthread_mutex_unlock(&dts_m);
}
static void dts_ctor(uint32_t *m, int n, void *ref)
{
    pthread_t th; struct dts_mt *t = &dts_mt[dt.managers % 4]; (void)n; (void)ref;
    t->m = m; t->f = calloc(1, 0x1a1c20); t->ring = calloc(1, 64); t->f[0] = 0x3ca670; t->f[0x1996f0 / 4] = (uint32_t)(uintptr_t)t->ring;
    m[1] = (uint32_t)(uintptr_t)t->f; m[4] = (uint32_t)(uintptr_t)m; dt.managers++; pthread_create(&th, NULL, dts_worker, t);
}
static void dts_track(uint32_t *m) { struct dts_mt *t = dts_of(m); if (t) { pthread_mutex_lock(&dts_m); dts_anew(t); pthread_mutex_unlock(&dts_m); } }
static void dts_reader(uint32_t *m, uint32_t r) { m[10] = r; }
static void dts_none(void) { }
static void dts_speed(uint32_t *m, float v, int now) { (void)now; memcpy(&m[8], &v, 4); }
static void dts_mode(uint32_t *m, int v) { m[9] = v; dts_track(m); }
static int32_t dts_operate(uint32_t *m, int32_t pos, float *out, int32_t n, int32_t p2)
{
    float v; uint32_t *r = (uint32_t *)(uintptr_t)m[10], *vt = (uint32_t *)(uintptr_t)r[0];
    (void)p2; memcpy(&v, &m[8], 4);
    ((uint32_t (*)(void *, uint32_t, float *, uint32_t))(uintptr_t)vt[4])(r, pos, out, n);
    if (dt.slow) usleep((unsigned)dt.slow * 1000);
    if (m[9] && dts_of(m)) dts_step(dts_of(m));
    dt.made++;
    float left; memcpy(&left, &m[12], 4); left += (float)n * v; n = (int32_t)left; left -= (float)n; memcpy(&m[12], &left, 4);         /* the part of a frame goes into the next block */
    return pos + n;
}
/* a stand-in behind the two real first words of a function: undo1, undo2 take back what those did */
static void dt_fn(uint32_t a, uint32_t w0, uint32_t w1, uint32_t undo1, uint32_t undo2, void *fn)
{
    uint32_t *w = (uint32_t *)(uintptr_t)a; int i = 2;
    w[0] = w0; w[1] = w1; if (undo1) w[i++] = undo1; if (undo2) w[i++] = undo2;
    w[i++] = 0xe51ff004u; w[i] = (uint32_t)(uintptr_t)fn;
    __builtin___clear_cache((char *)a, (char *)a + 32);
}
static void dt_wav(const char *path, int seconds)
{
    uint8_t h[44] = "RIFF....WAVEfmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\x10\xb1\2\0\4\0\x10\0data"; uint32_t n = (uint32_t)seconds * 44100 * 4;
    static int16_t b[8820]; FILE *f = fopen(path, "wb");
    memcpy(h + 40, &n, 4); n += 36; memcpy(h + 4, &n, 4); fwrite(h, 1, 44, f);
    for (int k = 0; k < seconds * 10; k++) { for (int i = 0; i < 8820; i++) b[i] = (int16_t)((k * 8820 + i) * 2654435761u >> 18); fwrite(b, 2, 8820, f); }
    fclose(f);
}
static volatile uint32_t dt_left[2];             /* ms of the song that are left; 0 = plenty */
static void dt_decks(int d, int playing, uint32_t ahead, uint32_t waiting)      /* how deck d stands */
{
    dt_stat[d][1] = playing ? 2 : 3;                         /* mode, total, elapsed */
    dt_stat[d][2] = 400000; dt_stat[d][3] = dt_left[d] ? 400000 - dt_left[d] : 60000;
    dt_rd[d][0x80 / 4] = ahead;
    ((uint32_t *)(uintptr_t)dt_fg[d][0x1996f0 / 4])[4] = waiting;
}
static void dt_page(uintptr_t a)                 /* unless it is there already, with something of another bench in it: then write() can read it */
{
    int p[2]; if (pipe(p)) exit(2);
    if (write(p[1], (const void *)(a & ~0xfffu), 4) != 4) map_page(a);
    close(p[0]); close(p[1]);
}
static void dt_code(void)                        /* the player's functions that the engine calls, and the output's */
{
    for (uint32_t p = 0x90000; p <= 0x97000; p += 0x1000) dt_page(p);
    dt_page(0x55000); dt_page(0x3c0000); dt_page(0x1e2a000);
    dt_fn(0x902f8, 0xe92d4030u, 0xe24dd014u, 0xe28dd014u, 0xe8bd4030u, dts_ctor);
    dt_fn(0x906c8, 0xe5903004u, 0xe92d4010u, 0xe8bd4010u, 0, dts_reader);
    dt_fn(0x90748, 0xe92d4010u, 0xe1a04000u, 0xe8bd4010u, 0, dts_track);
    dt_fn(0x90794, 0xe92d4070u, 0xe1a04000u, 0xe8bd4070u, 0, dts_speed);
    dt_fn(0x90830, 0xe92d41f0u, 0xe1a08001u, 0xe8bd41f0u, 0, dts_operate);
    dt_fn(0x90b14, 0xe92d4038u, 0xe1a04000u, 0xe8bd4038u, 0, dts_mode);
    dt_fn(0x90ba0, 0xe92d40f8u, 0xe1a04000u, 0xe8bd40f8u, 0, dts_none);
    dt_fn(0x90d70, 0xe5902008u, 0xe5903004u, 0, 0, dts_none);
    dt_fn(0x91158, 0xe5900010u, 0xe92d4008u, 0xe8bd4008u, 0, dts_none);
    W32(0x9581c) = 0xe92d40f8u; W32(0x95820) = 0xe1a05000u; W32(0x95dc0) = 0xe5953010u; W32(0x95dc4) = 0xe1570003u;
    W32(0x96dfc) = 0xe3093794u; W32(0x96e00) = 0xe3403019u; W32(0x96e0c) = 0xda0000edu; W32(0x97260) = 0xe153000cu;
    W32(0x96b8c) = 0xe3091888u; W32(0x96b94) = 0xe3401019u; W32(0x971c8) = 0xe3092778u; W32(0x971cc) = 0xe3093808u;
    dt_fn(0x55050, 0xe92d41f0u, 0xe3a07000u, 0xe8bd41f0u, 0, dts_update);
    W32(0x3c0600) = 0x55050;
}
static void dt_player(void)                      /* and two decks with a song */
{
    static uint32_t pe[8], players[2], man[32], watch[16];
    dt_code();
    mkdir(DT_STICK, 0700); dt_wav(DT_STICK "/one.wav", 40); dt_wav(DT_STICK "/two.wav", 40);
    for (int d = 0; d < 2; d++) {
        uint32_t *ring = calloc(1, 64);
        dt_fg[d] = calloc(1, 0x1a1c20); dt_fg[d][0] = 0x3ca670; dt_fg[d][0x1996f0 / 4] = (uint32_t)(uintptr_t)ring; dt_fg[d][0x1a1bfc / 4] = 2;
        players[d] = (uint32_t)(uintptr_t)dt_pl[d];
        dt_pl[d][0xd4 / 4] = (uint32_t)(uintptr_t)dt_fg[d]; dt_pl[d][0xc8 / 4] = (uint32_t)(uintptr_t)dt_rd[d];
        dt_rd[d][0] = 0x3a7cc0; dt_rd[d][1] = (uint32_t)(uintptr_t)&dt_file[d]; dt_rd[d][0x68 / 4] = 2646000;
        strcpy(dt_file[d].path, d ? DT_STICK "/two.wav" : DT_STICK "/one.wav"); dt_file[d].info = (uint32_t)(uintptr_t)dt_info[d]; dt_info[d][2] = 17640000;
        W32(0x1e291a4 + 0x1610 + d * 0x5c) = 18;             /* a song is loaded */
        watch[3 + d] = (uint32_t)(uintptr_t)dt_stat[d];
        dt_decks(d, 0, 800000, 2000);
    }
    pe[3] = (uint32_t)(uintptr_t)&players[0]; pe[4] = (uint32_t)(uintptr_t)&players[2]; W32(0x10d68b0) = (uint32_t)(uintptr_t)pe;
    man[0] = 0x46afc0; man[56 / 4] = (uint32_t)(uintptr_t)watch; W32(0x187266c) = (uint32_t)(uintptr_t)man;
}
static int dt_wait(const char *pat, int ms) { char c[400]; snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); for (;; ms -= 100) { if (system(c) == 0) return 1; if (ms <= 0) return 0; usleep(100000); } }
static int dt_ours(void)                         /* threads of the engine that are still there; Master Tempo's own do not count */
{
    int n = 0; DIR *d = opendir("/proc/self/task"); struct dirent *e; char p[64], b[32];
    while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/task/%.12s/comm", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue; if (fgets(b, sizeof b, f) && (!strncmp(b, "xrr_xd", 6) || !strncmp(b, "xrr-deckdemo", 12) || !strncmp(b, "xrr-dd", 6))) n++; fclose(f); }
    if (d) closedir(d);
    return n;
}
/* gaps / 60: this machine is busy, and 150 ms here stand for the 2.5 ms of the player; its own processor time says nothing either */
#define DT_BASE "rrfx = on\nsplash = off\nbrowse = off\nmenu_dump = /dev/shm/extendrr/menu.raw\ndecktest_scale = 60\ndecktest_gap_div = 60\ndecktest_stat = /dev/shm/dt_stat\ndecktest_screens = off\n"
#define DT_CFG(v) SETCFG(DT_BASE "decktest_guided = off\ndecktest = " v "\n")
#define DT_ALONE 1                               /* parts with two decks before the first with three */
static void dt_push(void)
{
#if __has_include("../src/ui/ui.h")
    mk_key(0x4206, 1, 0, 0); mk_key(0x4206, 1, 2, 0);
#endif
}
static void dt_back(void) { mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); }
/* with the menu it asks first, so PUSH until it starts; without one it starts by itself */
static int dt_go(void)
{
    for (int i = 0; i < 25; i++) {
        if (PLOG("DECKTEST (QUICK|LONG): starts") || PLOG("DECKTEST not started")) return i;
        dt_push(); usleep(200000);
    }
    return -1;
}
static void dt_well(void) { dt_left[0] = dt_left[1] = 0; dt_free[0] = dt_free[1] = 60; dt_slow_read = 0; dt.slow = dt.hold = 0; dt_decks(0, 1, 800000, 2000); dt_decks(1, 1, 800000, 2000); }
/* one test from off to its start; what happens in the middle is up to the caller */
static void dt_begin(void)
{
    DT_CFG("off"); usleep(900000);
    system("> /dev/shm/extendrr/extendrr.log");
    dt_well(); usleep(300000);
    DT_CFG("quick");
    dt_go();
}
static int dt_clear(void)                          /* the hook is out, nothing of ours runs */
{
    for (int i = 0; i < 60 && (dt_ours() || W32(0x3c0600) != 0x55050); i++) usleep(50000);
    if (W32(0x3c0600) != 0x55050 || dt_ours()) printf("    slot %x, threads %d\n", W32(0x3c0600), dt_ours());
    return W32(0x3c0600) == 0x55050 && !dt_ours();
}
static int dt_over(const char *result, int ms) { int ok = dt_wait(result, ms), out = dt_clear(); if (!ok) system("grep DECKTEST_ /dev/shm/extendrr/extendrr.log | cut -c1-200"); return ok && out; }
/* the first part with 3 decks: which rules did not say YES? "1 14" */
static const char *dt_rules_hit(void)
{
    static char t[128]; char line[1200]; FILE *f = fopen("/dev/shm/extendrr/extendrr.log", "r"); int in = 0, rule = 0;
    t[0] = 0;
    while (f && fgets(line, sizeof line, f)) {
        if (strstr(line, "DECKTEST_PART")) { if (in) break; in = strstr(line, "PART 3 DECKS, CDJ VIEW, STOCK DRAWS") != NULL; continue; }
        if (!in || !strstr(line, "DECKTEST   ") || !strstr(line, "(YES ")) continue;
        for (char *p = line, *e; (p = strstr(p, "(YES ")) != NULL; p = e) { e = strchr(p, ')'); if (!e) break; rule++; if (!strncmp(e + 2, "NO", 2) || !strncmp(e + 2, "ONLY", 4)) snprintf(t + strlen(t), sizeof t - strlen(t), "%s%d", t[0] ? " " : "", rule); }
    }
    if (f) fclose(f);
    return t;
}
/* the rules are numbered as in dt_rules.h, from 1. On a busy machine 7 the extra blocks too late, 10 the ring and 14 the waiting for a processor can say
 * something of their own: they are shown, and only the exact test (tests/host_dtrules_test.c) can forbid them */
static int dt_only(const char *hit, const char *want)
{
    char b[128], *save = NULL; int found = !want[0];
    snprintf(b, sizeof b, "%s", hit);
    for (char *w = strtok_r(b, " ", &save); w; w = strtok_r(NULL, " ", &save)) { if (!strcmp(w, want)) found = 1; else if (strcmp(w, "7") && strcmp(w, "10") && strcmp(w, "14") && !(!strcmp(want, "1") && !strcmp(w, "2")) && !(!strcmp(want, "2") && !strcmp(w, "1"))) return 0; }
    return found;
}
static void dt_plays(void) { dt_wait("DECKTEST_PART 2 DECKS", 9000); for (int i = 0; i < 100 && !dt.made; i++) usleep(50000); usleep(900000); }          /* the part with 3 decks: settled, loaded, plays */
#define PART3 "DECKTEST_PART 3 DECKS, CDJ VIEW, STOCK DRAWS: "
static void dt_fault(const char *id, const char *what, const char *line, const char *rule)
{
    char t[300]; int ok = dt_wait(line, 9000); usleep(200000);
    const char *hit = dt_rules_hit();
    snprintf(t, sizeof t, "%s %s: \"%s\", rules that did not say YES: %s", id, what, line + strlen(PART3), hit[0] ? hit : "none");
    MCHECK(ok && dt_only(hit, rule), t);
    if (!ok) system("grep -E 'DECKTEST_PART|again' /dev/shm/extendrr/extendrr.log | cut -c1-220");
}
static int decktest_mode(const char *mode)
{
    pthread_t th;
    int refused = !strcmp(mode, "decktest_refused"), faults = !strcmp(mode, "decktest_faults");
    fails = 0;
    dt_player();
    if (refused) W32(0x90834) = 0xe1a00000u;
    pthread_create(&th, NULL, dt_stats, NULL); usleep(50000);
    DT_CFG("off");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    dt.on = 1; pthread_create(&th, NULL, dt_audio, NULL);
    MCHECK(PLOG("CORE_READY") && PLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    MCHECK(PLOG("MODULE decktest READY") && !PLOG("DECKTEST (asks|QUICK|rule)") && W32(0x3c0600) == 0x55050 && !dt_ours(), "DT1 off: ready, no hook, no thread, nothing asked");
    if (refused) {
        dt_begin();
        MCHECK(dt_over("DECKTEST not started: this player.s code is not the known one", 4000) && !dt.managers, "DTR1 the tempo code is another one: refused, nothing called, no hook");
        W32(0x90834) = 0xe1a08001u; dt.on = 0; usleep(100000); W32(0x3c0600) = 0x55978;
        DT_CFG("off"); usleep(700000); system("> /dev/shm/extendrr/extendrr.log"); DT_CFG("quick"); dt_go();
        MCHECK(dt_wait("PATCH_GROUP_REFUSED extra decks", 4000) && W32(0x3c0600) == 0x55978 && !dt_ours(), "DTR2 another module is in the output's function: refused, left as it is");
        W32(0x3c0600) = 0x55050;
        goto done;
    }
    if (faults) goto faulty;
    DT_CFG("quick"); usleep(1800000);
    MCHECK(PLOG("DECKTEST asks") && !PLOG("DECKTEST QUICK: starts") && W32(0x3c0600) == 0x55050 && !dt_ours(), "DT2 nobody plays: it waits, without a hook");
    dt_fg[1][0x1a1bfc / 4] = 0; dt_well(); usleep(300000); dt_push(); usleep(1500000);
    MCHECK(!PLOG("DECKTEST QUICK: starts"), "DT3 deck 2 without Master Tempo: it still waits");
    dt_fg[1][0x1a1bfc / 4] = 2; dt_left[0] = 40000; dt_decks(0, 1, 800000, 2000); usleep(300000); dt_push(); usleep(1200000);
#if __has_include("../src/ui/ui.h")
    MCHECK(!PLOG("DECKTEST QUICK: starts"), "DT3b deck 1 has only 40 s left: it does not start, PUSH or not");
#endif
    dt_well(); dt_go();
    MCHECK(dt_wait("DECKTEST QUICK: starts, .* All mods on", 3000) && PLOG("DECKTEST rule 1, longest time between two blocks: YES up to 2.40 ms, NO from 2.90 ms, has to be known") && PLOG("DECKTEST rule 17, memory left") && !PLOG("DECKTEST_PART"),
           "DT4 both play with it: it starts, and the limits are in the log before anything was measured");
    MCHECK(dt_wait("DECKTEST_PART 2 DECKS, CDJ VIEW, STOCK DRAWS: (YES|ONLY JUST)", 9000), "DT5 the two decks alone come first");
    MCHECK(dt_over("DECKTEST_RESULT 4 DECKS: (YES|ONLY JUST)", 40000) && PLOG("DECKTEST_RESULT 3 DECKS: (YES|ONLY JUST)") && PLOG("DECKTEST_RESULT 2 DECKS: YES"), "DT6 all parts ran: an answer for 2, 3 and 4 decks, the hook is out, the threads are gone");
    MCHECK(PLOG("DECKTEST_PART 3 DECKS, VJ VIEW, HEAVIEST: ") && PLOG("DECKTEST_PART 4 DECKS, CDJ VIEW, STOCK DRAWS: ") && PLOG("DECKTEST_PART 4 DECKS, VJ VIEW, HEAVIEST: "), "DT7 each case by its name, including VJ View with 4 decks");
    MCHECK(PLOG("DECKTEST   deck 1, least decoded 18.1 s .YES 8.0 s, NO 3.9 s. YES . deck 2, least decoded 18.1 s") && PLOG("Master Tempo ahead 2000 frames .YES 512 frames, NO 127 frames. YES") && PLOG("DECKTEST   deck 3, WAV or AIFF: ready after [0-9]+ ms, of them [0-9]+ for its turn at the stick; [1-9]") && PLOG("audio thread: [1-9][0-9]{2,} blocks,.*[1-9][0-9]{2,} blocks made, checksum") && dt.managers == 2,
           "DT8 every number beside its limits; the work of decks 3 and 4 was done");
    { char t[200]; snprintf(t, sizeof t, "DT8c Master Tempo of decks 3 and 4 never had to begin anew because we worked ahead faster than its worker (%u times; a very busy computer may do it once or twice)", dt.anew);
      MCHECK(dt.anew <= 2 && PLOG("DECKTEST   working ahead: stood [0-9]+.[0-9] ms at most .*; Master Tempo began anew by itself: deck 3 [0-2] times, deck 4 [0-2]; late: deck 3"), t); }
    MCHECK(PLOG("free: processor 1 (59|60|61) % .fullest second .*, 0 of [1-9]"), "DT8b second by second, each processor by itself");
    MCHECK(PLOG("DECKTEST   threads: .*xrr_xd.* on processor [0-9]+ ran [0-9.]+ %, waited for it [0-9.]+ %, for the stick [0-9.]+ %"), "DT9 the workers: where they ran, and their two kinds of waiting");
#if __has_include("../src/ui/ui.h")
    MCHECK(dt_wait("DECKTEST controls: one move at a time", 3000), "DT10 then the controls");
    { int n = g_onkey_calls; mk_key(0x6016, 0, 5, 300); n = g_onkey_calls - n; MCHECK(n == 1, "DT10b a move of the cross fader is the player's as ever"); }
    dt_push(); usleep(700000);                   /* the curve switch: it stands there */
    for (int v = 500; v >= 0; v -= 50) { mk_key(0x6016, 0, 5, v); usleep(5000); } for (int v = 0; v <= 1000; v += 50) { mk_key(0x6016, 0, 5, v); usleep(5000); } mk_key(0x6016, 0, 5, 1023);
    usleep(1000000); mk_key(0x6016, 0, 5, 1022); usleep(2600000);
    for (int i = 0; i < 7 && !PLOG("DECKTEST_CONTROL CROSSFADER"); i++) { dt_back(); usleep(700000); }          /* a switch that already says off needs none */
    MCHECK(dt_wait("DECKTEST_CONTROL CROSSFADER .0x6016.: 0 to 1023, varies by 1; ", 3000) && PLOG("DECKTEST_CONTROL MIC EQ LOW .0x0815.: skipped") && PLOG("DECKTEST_CONTROL CURVE SWITCH .0x6017.: (works|in position)"), "DT11 the cross fader: its range and how steadily it stands; BACK leaves out one move at a time");
    usleep(1500000);
    { int n = g_onkey_calls; dt_back(); n = g_onkey_calls - n; MCHECK(n == 0, "DT12 BACK closes the result and is kept from the player"); usleep(700000); n = g_onkey_calls; dt_back(); MCHECK(g_onkey_calls - n == 2, "DT12b after that BACK is the player's again"); }
#endif
    dt_begin(); dt_plays(); { int n = g_onkey_calls; dt_back(); n = g_onkey_calls - n;
#if __has_include("../src/ui/ui.h")
      MCHECK(n == 0 && dt_over("DECKTEST_RESULT 3 DECKS: NOT KNOWN\\. stopped: with BACK", 3000), "DT13 BACK in the middle: over at once, and kept from the player");
#else
      MCHECK(n == 2, "DT13 no line in this version: BACK is the player's");
#endif
    }
    dt_begin(); dt_plays(); SETCFG(DT_BASE "decktest_guided = off\nmods = off\ndecktest = quick\n");
    MCHECK(dt_over("DECKTEST_RESULT 3 DECKS: NOT KNOWN\\. stopped: All mods are off", 3000), "DT14 All mods off: over");
    dt_begin(); dt_plays(); rename(DT_STICK "/two.wav", DT_STICK "/gone");
    MCHECK(dt_over("DECKTEST_RESULT 3 DECKS: NOT KNOWN\\. stopped: the stick is gone", 3000), "DT15 the stick is pulled: over"); rename(DT_STICK "/gone", DT_STICK "/two.wav");
    dt_begin(); dt_plays(); DT_CFG("off");
    MCHECK(dt_over("DECKTEST_RESULT 3 DECKS: NOT KNOWN\\. stopped: switched off", 3000), "DT16 the row to OFF: over");
    { FILE *f = fopen(DT_STICK "/song.m4a", "wb"); char z[4096] = "....ftypM4A "; fwrite(z, 1, sizeof z, f); fclose(f); strcpy(dt_file[0].path, DT_STICK "/song.m4a"); }
    dt_begin();
    MCHECK(dt_wait(PART3 "(YES|ONLY JUST)", 16000) && PLOG("deck 3 as deck 1, deck 3 as deck 2") && PLOG("DECKTEST   deck 3, WAV or AIFF: ready after"), "DT17 deck 1 plays an AAC file: it takes deck 2's song"); strcpy(dt_file[0].path, DT_STICK "/one.wav");
    DT_CFG("off"); usleep(900000);
    goto silent;
faulty:
    dt_begin(); dt_fault("F0", "nothing wrong", PART3 "(YES|ONLY JUST)", "");
    dt_begin(); dt_plays(); dt.hold = 260;       /* / 60 = 4.3 ms */
    dt_fault("F1", "a gap", PART3 "NO\\. a gap in the sound", "1"); MCHECK(PLOG("ms between two blocks with 3 decks: the extra decks were sent away"), "F1b the extra decks were sent away");
    dt_begin(); dt_plays(); dt.hold = 160;       /* 2.7 ms */
    dt_fault("F2", "one block close to a gap", PART3 "(ONLY JUST\\. close to a gap in the sound|NO\\. a gap in the sound)", "1"); MCHECK(PLOG("sent away [12] times"), "F2b sent away; on a busy Mac a second block may be late by itself, then NO is right. The exact case: host_decktest_test.c");
    dt_begin(); dt_plays(); for (int a = 800000; a > 130000; a -= 33000) { dt_decks(1, 1, a, 2000); usleep(40000); }
    dt_fault("F3", "deck 2 runs dry down to 3 s", PART3 "NO\\. deck 2 had little sound ready", "4");
    dt_begin(); dt_plays(); for (int a = 780; a > 154; a -= 30) { dt_left[0] = (uint32_t)a * 1000 * 10 / 441 + 100; dt_decks(0, 1, (uint32_t)a * 1000, 2000); usleep(40000); }
    dt_fault("F4", "deck 1's song ends, 3.5 s decoded and 3.6 s left (test9)", PART3 "(YES|ONLY JUST\\. the extra deck)", "");
    dt_begin(); dt_plays(); for (int a = 20000; a <= 800000; a += 60000) { dt_decks(0, 1, (uint32_t)a, 2000); usleep(40000); }
    dt_fault("F5", "SEARCH on deck 1: 0.4 s decoded all at once, then it fills up again", PART3 "(YES|ONLY JUST\\. the extra deck)", "");
    dt_begin(); dt_plays(); dt_decks(0, 1, 800000, 100);
    dt_fault("F6", "Master Tempo of deck 1 has 100 frames", PART3 "NO\\. Master Tempo of deck 1 was nearly late", "5");
    dt_begin(); dt_plays(); dt.slow = 5;
    dt_fault("F7", "deck 3 is made more slowly than it plays", PART3 "(NO|ONLY JUST)\\. the extra deck had gaps in its sound", "7"); dt.slow = 0;
    dt_begin(); dt_slow_read = 900;
    dt_fault("F8", "one piece of 64 KB takes 900 ms", PART3 "ONLY JUST\\. (the stick was slow|the extra deck had gaps in its sound)", "12");
    dt_begin(); dt_plays(); dt_free[0] = 0;
    dt_fault("F9", "processor 1 is full", PART3 "NO\\. processor 1 was nearly full", "15");
    dt_begin(); dt_plays(); dt_free[1] = 2;
    dt_fault("F10", "processor 2 has 2 % free", PART3 "(NO|ONLY JUST)\\. processor 2 was nearly full", "16");
    dt_begin(); dt_wait("DECKTEST_PART 2 DECKS", 9000); dt_decks(0, 1, 370000, 2000); dt_decks(1, 1, 370000, 2000);
    dt_fault("F11", "decks 1 and 2 have 8.4 s all the time, so the stick is theirs", PART3 "NOT KNOWN\\. the stick was busy \\(decks 1 and 2 were reading\\)", "13");
    dt_begin(); dt_plays(); dt_decks(0, 0, 800000, 2000); MCHECK(dt_wait("DECKTEST this part again, because deck 1 stopped", 4000), "F12 a deck stops: the part is run again");
    for (int k = 0; k < 5; k++) { MCHECK(!PLOG(PART3), "F12a it waits for the song, as often as that happens"); dt_decks(0, 1, 800000, 2000); unsigned m = dt.made; for (int i = 0; i < 160 && dt.made < m + 40; i++) usleep(25000); dt_decks(0, 0, 800000, 2000); usleep(1300000); }          /* it plays again: now */
    dt_fault("F12b", "it stops for the sixth time: not known, and no fault", PART3 "NOT KNOWN\\. deck 1 stopped", "");
    DT_CFG("off"); usleep(900000);
silent:
    dt_clear();
    MCHECK(dt.wrong == 0 && dt.calls > 5000, "DT19 nothing was heard: in every block the output's function got what it always gets, and master, booth, headphones and recording stayed as it left them");
    printf("    %u blocks, %u wrong; %u blocks made for the extra decks, %u tempo engines\n", dt.calls, dt.wrong, dt.made, dt.managers);
    { unsigned c = dt.made; usleep(500000); MCHECK(dt.made == c, "DT20 afterwards nothing is made any more"); }
done:
    system("grep -E 'DECKTEST' /dev/shm/extendrr/extendrr.log | cut -c1-420 | sed 's/^/    | /'; rm -rf " DT_STICK);
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
#undef MCHECK
#undef PLOG
