/* host_settings_test.c -- ExtendRR: host test of the core's log and settings (src/core/xrr_core.c): nobody waits for
 * anybody, no reader sees half a change, no line is torn or lost, and the rules of what counts.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * See tests/host.h. Under ThreadSanitizer it is the race test of the two.
 */
#include "host.h"
static void *t_mm; static void *t_dj(void) { return NULL; }
#undef A_MM_INSTANCE
#undef A_DJ_GETINSTANCE
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_DJ_GETINSTANCE ((uintptr_t)t_dj)
static char t_file[64];
#undef XRR_CONFIG
#define XRR_CONFIG t_file
#include "host_core.h"

static void file_says(const char *s)          /* as the loader does it: a new file in the old one's place */
{
    char tmp[80]; snprintf(tmp, sizeof tmp, "%s.new", t_file);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644); ssize_t n = write(fd, s, strlen(s)); (void)n; close(fd); rename(tmp, t_file);
}
static int is(const char *key, const char *want) { char v[64]; return xrr_cfg(key, v, sizeof v) ? !strcmp(v, want) : !want[0]; }

/* a and b always have the same value in the file: never seen apart */
static int t_stop, t_bad; static unsigned t_reads;
static void bad(int n) { __atomic_store_n(&t_bad, n, __ATOMIC_RELAXED); }
static void *reader(void *arg)
{
    (void)arg;
    unsigned n = 0;
    while (!__atomic_load_n(&t_stop, __ATOMIC_RELAXED)) {
        int k = cfg_enter(); char a[32] = "", b[32] = "", v[24];
        cfg_find(g_copy[k].file, "a", a, sizeof a); cfg_find(g_copy[k].file, "b", b, sizeof b);
        if (strcmp(a, b) || g_copy[k].n > 3) bad(1);
        cfg_leave(k, 1);
        if (xrr_cfg("own", v, sizeof v) && strncmp(v, "value", 5)) bad(2);
        n++;
    }
    __atomic_add_fetch(&t_reads, n, __ATOMIC_RELAXED);
    return NULL;
}
static void *poller(void *arg)
{
    (void)arg;
    for (int i = 0; i < 1500; i++) { char s[200]; snprintf(s, sizeof s, "a = x%d\n# %0*d\nb = x%d\n", i, 20 + i % 60, 0, i); file_says(s); cfg_load(); }
    return NULL;
}
static void *setter(void *arg)
{
    char v[24];
    for (int i = 0; i < 4000; i++) { snprintf(v, sizeof v, "value%d", i); if (xrr_cfg_set((const char *)arg, v)) bad(3); }
    return NULL;
}
#define LINES 1200              /* of four threads: stays below the 6 MB where the log gets choosy */
static int in_log(const char *f, const char *what)        /* how often */
{
    static char all[1 << 20];
    int fd = open(f, O_RDONLY), n = 0; ssize_t k = read(fd, all, sizeof all - 1); close(fd); all[k > 0 ? k : 0] = 0;
    for (const char *p = all; (p = strstr(p, what)); p++) n++;
    return n;
}
static void *stepper(void *arg) { (void)arg; for (int i = 0; i < 60; i++) core_log("LOAD step %d", i); return NULL; }
static void *talker(void *arg)
{
    for (int i = 0; i < LINES; i++) core_log("line %ld %d %.*s", (long)(intptr_t)arg, i, i % 90, "0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890123456789");
    return NULL;
}

int main(void)
{
    char v[64], logf[80];
    snprintf(t_file, sizeof t_file, "/tmp/xrr-set-%d", (int)getpid()); snprintf(logf, sizeof logf, "%s.log", t_file);

    /* what counts */
    file_says("wave = on\n Browser = Stock \nwave = off\n"); CHECK(cfg_load() == 1 && cfg_load() == 0, "ST1 the file is taken once");
    CHECK(is("wave", "off") && is("BROWSER", "stock") && is("nothing", ""), "ST2 the last line counts, any case, trimmed; a key that is not there");
    CHECK(!xrr_cfg_set("wave", "on") && is("wave", "on"), "ST3 the menu's value goes on top");
    file_says("wave = off\nbrowser = mods\n"); CHECK(cfg_load() == 1 && is("wave", "on") && is("browser", "mods"), "ST4 another line of the file changed: the menu's value stays");
    file_says("wave = stock\nbrowser = mods\n"); CHECK(cfg_load() == 1 && is("wave", "stock"), "ST5 the file has another value for that key: it counts again");
    unlink(t_file); CHECK(cfg_load() == 1 && is("browser", "mods") && is("nothing", ""), "ST6 no file: every setting is what we ship (host_shipped_test.c)");
    int all = 1; for (int i = 0; i < XRR_MAXSET; i++) { snprintf(v, sizeof v, "key%d", i); all &= !xrr_cfg_set(v, "1"); }
    CHECK(all && xrr_cfg_set("onemore", "1") == -1 && is("onemore", "") && !xrr_cfg_set("key7", "2") && is("key7", "2"), "ST7 room for every setting of the menu, one more is refused, the others can still change");
    CHECK(xrr_cfg_set("a key that is much too long for it", "1") == -1 && xrr_cfg_set("k", "a value that is much too long") == -1, "ST8 too long: refused, not cut");

    /* a background thread is put aside in the middle: of reading, of changing something. The key thread goes on */
    g_copy[g_now].n = 0; file_says("wave = on\n"); cfg_load();
    int held = cfg_enter(), half = cfg_blank(); memset(&g_copy[half], '#', sizeof g_copy[half]);
    int ok = 1; for (int i = 0; i < 100; i++) { snprintf(v, sizeof v, "v%d", i); ok &= !xrr_cfg_set("x", v) && is("x", v) && is("wave", "on"); }
    CHECK(ok && !strcmp(g_copy[held].file, "wave = on\n") && !g_copy[held].n, "ST9 one reader and one change stuck half way: 100 changes and reads by another thread, and the stuck reader's copy is as it was");
    CHECK(!cfg_swap(held, half) && is("x", "v99") && is("wave", "on"), "ST10 the stuck change is too late: it does not count, nothing of the 100 is lost");
    cfg_leave(held, 1);
    int nobody = 0; for (int k = 0; k < COPIES; k++) nobody += !g_users[k];
    CHECK(nobody == COPIES, "ST11 nobody has a copy any more");
    int pin[COPIES]; for (int i = 0; i < COPIES; i++) { pin[i] = cfg_enter(); snprintf(v, sizeof v, "p%d", i); ok = xrr_cfg_set("x", v); }
    CHECK(ok == -1 && is("x", "p6"), "ST12 readers stuck on every copy: a change is refused, no wait, the settings are still there");
    for (int i = 0; i < COPIES; i++) cfg_leave(pin[i], 1);
    CHECK(!xrr_cfg_set("x", "again") && is("x", "again"), "ST13 and it works again after it");

    /* all at once */
    g_copy[g_now].n = 0; file_says("a = 0\nb = 0\n"); cfg_load();
    pthread_t r[3], p, s1, s2; for (int i = 0; i < 3; i++) pthread_create(&r[i], NULL, reader, NULL);
    pthread_create(&p, NULL, poller, NULL); pthread_create(&s1, NULL, setter, (void *)"own"); pthread_create(&s2, NULL, setter, (void *)"other");
    pthread_join(p, NULL); pthread_join(s1, NULL); pthread_join(s2, NULL); __atomic_store_n(&t_stop, 1, __ATOMIC_RELAXED); for (int i = 0; i < 3; i++) pthread_join(r[i], NULL);
    CHECK(!t_bad && is("own", "value3999") && is("other", "value3999") && is("a", "x1499"), "ST14 three readers, a file that changes 1500 times, two keys that change 4000 times each: no half change seen, no change lost");
    printf("     (%u reads, bad %d)\n", t_reads, t_bad);

    /* where a key's line is, is worked out once: the same answers as from looking through the text */
    static const char *const KEYS[] = { "a", "ab", "abc", "b", "B", "wave", "wav", "wave3", "menu", "for", "#a", "a b", "", "x=y", "deckc", "deckc_stock" };
    static const char *const VALS[] = { "on", "OFF", " Stock ", "", "a = b", "\tx\r", "a value that is much longer than there is room for it here" };
    unsigned rnd = 1; int same = 1, there = 0; g_copy[g_now].n = 0;
    for (int run = 0; run < 3000; run++) {
        char text[3000]; int at = 0;
        for (int i = 0, n = (int)((rnd = rnd * 1103515245u + 12345u) >> 16) % 30; i < n; i++) {
            const unsigned q = (rnd = rnd * 1103515245u + 12345u) >> 8; static const char *const SEP[] = { "=", " = ", "\t=", " " };
            at += snprintf(text + at, sizeof text - (size_t)at, "%s%s%s%s%s", q & 1 ? "" : " \t", KEYS[(q >> 1) % (sizeof KEYS / sizeof *KEYS)], SEP[(q >> 6) & 3], VALS[(q >> 8) % (sizeof VALS / sizeof *VALS)], i == n - 1 && q & 1 << 13 ? "" : "\n");
        }
        text[at] = 0; file_says(text); cfg_load();
        for (unsigned i = 0; i < sizeof KEYS / sizeof *KEYS; i++) { char o[24] = "-", w[24] = "-"; int x, y, k = cfg_enter(); if (strchr(KEYS[i], '=') || !KEYS[i][0]) { cfg_leave(k, 1); continue; } x = cfg_text(k, KEYS[i], o, sizeof o); y = cfg_find(text, KEYS[i], w, sizeof w); cfg_leave(k, 1); same &= x == y && !strcmp(o, w); there += x; }
    }
    CHECK(same && there > 3000, "ST14b 3000 texts, keys that are the beginning of others, twice in it, any case, without a value: the same as from looking through all of it");
    char *big = malloc(sizeof g_copy[0].file); int at = 0; for (int i = 0; at < (int)sizeof g_copy[0].file - 12; i++) at += snprintf(big + at, 12, "%x=%d\n", i, i % 10);
    file_says(big); cfg_load(); same = 1; for (int i = 0; i < 2000; i++) { char key[8], o[24] = "-", w[24] = "-"; snprintf(key, sizeof key, "%x", i); int k = cfg_enter(), x = cfg_text(k, key, o, sizeof o); cfg_leave(k, 1); same &= x == cfg_find(big, key, w, sizeof w) && !strcmp(o, w); }
    CHECK(same && g_index[g_now].full, "ST14c more keys than there is room for: it looks through the text, as before"); free(big);
    at = 0; char *some = malloc(4096); for (int i = 0; i < 186; i++) at += snprintf(some + at, 4096 - (size_t)at, "setting_%d = on\n", i); file_says(some); cfg_load(); CHECK(!g_index[g_now].full && xrr_cfg_on("setting_185", 0), "ST14d the settings of the stick have room");
    volatile int sink = 0; char o[24]; struct timespec t0, t1, t2; int k_ = cfg_enter();
    clock_gettime(CLOCK_MONOTONIC, &t0); for (int i = 0; i < 20000; i++) sink += cfg_find(some, "setting_90", o, sizeof o);
    clock_gettime(CLOCK_MONOTONIC, &t1); for (int i = 0; i < 20000; i++) sink += cfg_text(k_, "setting_90", o, sizeof o);
    clock_gettime(CLOCK_MONOTONIC, &t2); cfg_leave(k_, 1); free(some);
#define NS(a, b) (((b).tv_sec - (a).tv_sec) * 1e9 + (double)((b).tv_nsec - (a).tv_nsec)) / 20000
    printf("     (one setting: %.0f ns from the text, %.0f ns with the index)\n", NS(t0, t1), NS(t1, t2));
    CHECK(NS(t1, t2) * 5 < NS(t0, t1), "ST14e and five times as quick at least");

    g_log = open(logf, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644); g_logged = 0;
    pthread_t t[4]; for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, talker, (void *)(intptr_t)i);
    for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
    FILE *f = fopen(logf, "r"); char line[1000]; int next[4] = { 0 }, whole = 1, lines = 0; long bytes = 0;
    while (fgets(line, sizeof line, f)) {
        long ms, tid; int who, i, at = 0; lines++; bytes += (long)strlen(line);
        if (sscanf(line, "%ld tid=%ld line %d %d%n", &ms, &tid, &who, &i, &at) != 4 || who < 0 || who > 3 || i != next[who]++ || (int)strlen(line + at) != i % 90 + 2) whole = 0;
    }
    fclose(f);
    printf("     (%d lines, %ld bytes)\n", lines, bytes);
    CHECK(whole && lines == 4 * LINES && bytes < LOG_NO_STATS && bytes == g_logged, "ST15 four threads write at once: every line whole, in its thread's order, none lost");
    g_logged = 0; memset(line, 'y', sizeof line); line[999] = 0; core_log("%s", line); off_t end = lseek(g_log, 0, SEEK_END); char last[2] = "";
    int rd = open(logf, O_RDONLY); ssize_t got = pread(rd, last, 1, end - 1); close(rd);
    CHECK(got == 1 && last[0] == '\n' && end - bytes == 768, "ST16 a line that is too long is cut and still ends");
    g_logged = LOG_FULL + 1; core_log("x"); CHECK(lseek(g_log, 0, SEEK_END) == end, "ST17 a full log takes no more");

    /* the last part of it is for what went wrong */
    g_logged = LOG_NO_STATS - 900; for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, stepper, NULL);
    for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
    CHECK(in_log(logf, "LOG_SHORT 6 MB") == 1 && in_log(logf, "LOAD step") == 240, "ST18 four threads step over 6 MB: said once, no line of theirs is lost");
    static const char *const ST[] = { "JOGSPIN 3 deck 1 forwards, not playing: 9 events", "WAVE_STAT mode=x refused 0", "SCREEN_STAT no frames", "PMWATCH_SUM 60 s", "MEM player", "CPU 10.0 s: player, not much", "CPU_T x", "CFX_CPU x", "PROF_AUDIO 30 s: other errors 0", "OVERVIEW_STAT fills" };
    static const char *const BAD[] = { "WAVE_REFUSED x", "MODULE cdjview REFUSED (player left stock for this module)", "extendrr v1 loaded", "CORE_READY", "PROF_XRUN audio underruns", "MENU_FB1 open failed errno=5",
        "MENU_NOT_OPENED -- knob and BACK stay stock", "MENU_WARNING x", "CDJVIEW_STALLED no time", "CDJVIEW_OFF a word; off until it is switched on again", "PM_ONKEY power manager's onKey slot is 0x1, not stock -- not called" };
    int kept[3] = { 0 }, n[3] = { 0 };
    for (int step = 0; step < 3; step++) {
        long at = step == 0 ? 0 : step == 1 ? LOG_NO_STATS : LOG_FAULTS; g_logged = at;
        for (unsigned i = 0; i < sizeof ST / sizeof *ST; i++) { g_logged = at + 1; core_log("%s", ST[i]); kept[step] += g_logged != at + 1; }
        for (unsigned i = 0; i < sizeof BAD / sizeof *BAD; i++) { g_logged = at + 1; core_log("%s", BAD[i]); n[step] += g_logged != at + 1; }
    }
    int faults = (int)(sizeof BAD / sizeof *BAD);
    CHECK(kept[0] == (int)(sizeof ST / sizeof *ST) && !kept[1] && !kept[2], "ST19 statistics: all of them below 6 MB, none after it, whatever words are in them");
    CHECK(n[0] == faults && n[1] == faults && n[2] == faults, "ST20 starts, refusals and errors: always");
    g_logged = LOG_FAULTS - 5; core_log("LOAD deck 1"); g_logged = LOG_FAULTS + 200; int before = in_log(logf, "LOAD deck 2"); core_log("LOAD deck 2");
    CHECK(in_log(logf, "LOG_SHORT 7 MB") == 1 && !before && !in_log(logf, "LOAD deck 2"), "ST21 from 7 MB on other lines stay out, and the log says so once");
    g_logged = 3 << 20; g_logged_keys = LOG_KEYS_MOST - 5; core_log("KEYLOG one"); core_log("KEYLOG two"); core_log("OBS_KEY two"); core_log("AUTOMIX mixes now"); core_log("CPU 10 s");
    CHECK(in_log(logf, "KEYLOG one") == 1 && in_log(logf, "LOG_KEYS 1 MB") == 1 && !in_log(logf, "KEYLOG two") && !in_log(logf, "OBS_KEY two") && in_log(logf, "AUTOMIX mixes now") == 1, "ST22 keys fill no more than 1 MB, all else goes on");
    g_logged_keys = 0; core_log("KEYLOG three"); g_logged = LOG_NO_STATS + 200; core_log("KEYLOG four"); CHECK(in_log(logf, "KEYLOG three") == 1 && !in_log(logf, "KEYLOG four"), "ST23 keys have a megabyte of their own, also late in the night, up to 6 MB of log");
    /* debug = on: every knob at once, a value every 5 ms, for ten seconds */
    static const uint16_t ID[] = { 0x448f, 0x5020, 0x6016, 0x501a, 0x501b, 0x6017, 0x4402, 0x4403, 0x4405, 0x4407, 0x4408, 0x448b, 0x448e, 0x4490, 0x509c, 0x50a3, 0x50a4, 0x50a5, 0x50a6, 0x814, 0x815, 0x5018, 0x5019, 0x501d };
    char say[120]; int two = 0, logged = 0, busiest = 0, in = 0, said = 0, less = 0, past = 0;
    for (long t = 100000; t < 110000; t += 5) for (int k = 0; k < 2; k++) two += keylog_takes(ID[k], 5, t, &less);      /* these two share a place */
    snprintf(say, sizeof say, "ST24 two knobs turned at once: four lines a second of each, also when they fall on one place (%d in 10 s)", two); CHECK(two >= 78 && two <= 82 && !less, say);
    for (long t = 200000; t < 210000; t += 5) { if (t % 1000 == 0) in = 0; for (unsigned k = 0; k < sizeof ID / sizeof *ID; k++) { less = 0; if (keylog_takes(ID[k], 5, t, &less)) { logged++; in++; said += less; } else past++; } if (in > busiest) busiest = in; }
    snprintf(say, sizeof say, "ST25 24 at once: %d lines a second at most, and %d that were left out are counted", busiest, said); CHECK(busiest == KEYLOG_SEC && logged == 10 * KEYLOG_SEC && said > 400 && past > 40000, say);
    g_copy[g_now].n = 0;
    /* last, because from the first settings with our line on no others count. A stick with another version goes in: its loader may write its settings over ours */
    const uint32_t turn = xrr_cfg_turn();
    file_says("#for " XRR_BUILD "\nwave = on\n"); CHECK(cfg_load() == 1 && is("wave", "on") && xrr_cfg_turn() != turn, "ST26 the loader's line for our version: taken, and the turn is another one");
    const uint32_t mine = xrr_cfg_hash(), was = xrr_cfg_turn();
    file_says("wave = off\nmods = off\n"); CHECK(cfg_load() == 0 && is("wave", "on") && is("mods", ""), "ST27 settings without that line, from an older stick: not ours, nothing changes");
    file_says("#for " XRR_BUILD "x\nwave = off\n"); CHECK(cfg_load() == 0 && is("wave", "on"), "ST28 those of another version: the same");
    file_says("#for " XRR_BUILD "\nwave = on\n"); CHECK(cfg_load() == 0 && is("wave", "on") && xrr_cfg_hash() == mine && xrr_cfg_turn() == was, "ST29 our own stick again, with the same settings: nothing to do");
    file_says("#for " XRR_BUILD "\nwave = off\n"); CHECK(cfg_load() == 1 && is("wave", "off"), "ST30 and with others: they count");
    unlink(logf); unlink(t_file);
    RESULT();
}
