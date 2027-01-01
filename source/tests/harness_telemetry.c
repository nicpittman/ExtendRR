/* harness_telemetry.c -- ExtendRR bench: harness modes `telemetry`, `telemetry_keys`, `telemetry_refused` (the
 * telemetry recorder, src/mods/telemetry). Included by harness.c after harness_cdjview.c, whose player, decks and mixer
 * it uses. What is written and when is tests/host_telemetry_test.c's job; here the real key path, the real readers, the
 * real menu and the real file take part. Every file is opened with tools/telemetry/read_session.py.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <time.h>
#define TX_STICK "/dev/shm/extendrr/cmedia/usb1/sda"
#define TX_LOGS TX_STICK "/ExtendRR_LOG"
#define TX_SH(c) (system(c) == 0)
#define TX_COUNT(kind, more) tx_num("grep -c '^[0-9]*," kind "," more "' /tmp/tx.csv")
static int tx_num(const char *c) { int n = -1; FILE *f = popen(c, "r"); if (f) { if (fscanf(f, "%d", &n) != 1) n = -1; pclose(f); } return n; }
static int tx_thread(void) { return TX_SH("cat /proc/$PPID/task/*/comm | grep -q xrr-tele"); }
static void tx_mixer(int known)                        /* what tele_read.c asks for on top of cv_mixer() */
{
    static const uint32_t C[][3] = { TELE_CODE };
    cv_mixer(1); cv_code(C, sizeof C / sizeof *C);
    if (!known) W32(C[2][0]) = 0xe28000c4u;
    for (int d = 0; d < 2; d++) { cv_float(&cv_ic[d][192 / 4], 0.5f); cv_ic[d][0x44 / 4] = 0; cv_ic[d][0x120 / 4] = 1; cv_ic[d][0x154 / 4] = 2; cv_float((uint32_t *)(uintptr_t)cv_ic[d][0x28 / 4] + 4, 0.5f); }
}
static int tx_save(void)                               /* Logs and tests > Save log; what the row says after */
{
    mk_open();
    if (!mk_row("Logs and tests", "Save log")) { mk_shut(); return 0; }
    mk_push();
    for (int t = 0; t < 60; t++) { mr_read(100); if (strcmp(mr.val, "SAVE") && strcmp(mr.val, "SAVING")) break; }
    mk_shut();
    return !strcmp(mr.val, "SAVED") ? 1 : -1;
}
static int tx_read(int n)                              /* session-n through the Python reader, as /tmp/tx.csv and /tmp/tx.txt */
{
    char c[300]; snprintf(c, sizeof c, "p=../..; [ -d $p/tools ] || p=../../../..; python3 -I $p/tools/telemetry/read_session.py " TX_LOGS "/session-%d.rrt --csv /tmp/tx.csv > /tmp/tx.txt 2>&1 && ! grep -q damaged /tmp/tx.txt", n);
    return TX_SH(c);
}
/* the player's own handler: what comes through must be the key as it was sent */
static uint8_t tx_was[32]; static int tx_bad;
static void tx_sees(const uint8_t *b) { tx_bad += memcmp(b, tx_was, 16) != 0; }
static long long tx_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec % 1000 * 1000000000LL + t.tv_nsec; }
static int tx_key(unsigned id, unsigned ch, unsigned op, int v)
{
    typedef int (*okf)(void *, void *);
    memset(tx_was, 0, sizeof tx_was); tx_was[8] = (uint8_t)id; tx_was[9] = (uint8_t)(id >> 8); tx_was[10] = (uint8_t)ch; tx_was[11] = (uint8_t)op;
    memcpy(tx_was + 12, &v, 4); if (id == 0x4305) memcpy(tx_was + 20, &v, 4);
    memcpy(mk_kb, tx_was, sizeof tx_was);
    return ((okf)(uintptr_t)W32(0x4771d4))((void *)0x1234, mk_kb);
}
static int tx_cmp(const void *a, const void *b) { long x = *(const long *)a, y = *(const long *)b; return x < y ? -1 : x > y; }
static long tx_time(long *worst)                       /* the middle time of 4,001 keys, in ns */
{
    static long t[4001];
    for (int i = 0; i < 4001; i++) { long long a = tx_ns(); tx_key(0x4104, 1, i & 1 ? 2 : 0, 0); t[i] = (long)(tx_ns() - a); if (i % 50 == 49) usleep(20000); }
    qsort(t, 4001, sizeof *t, tx_cmp); *worst = t[4000 - 4];
    return t[2000];
}
static unsigned tx_rnd(void) { static unsigned s = 12345; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }

static void phr_files(const char *, const char *, unsigned, const uint16_t *, const uint8_t *, unsigned);      /* harness_phrases.c */
static void sx_song(const char *, const char *, int);          /* harness_sections.c */
static int telemetry_mode(const char *mode)
{
    int refused = !strcmp(mode, "telemetry_refused"), fast = !strcmp(mode, "telemetry_keys");
    long w0 = 0, w1 = 0;
    fails = 0;
    cv_setup(); tx_mixer(!refused); cv_fader(1, 0);
    if (!fast) {                                       /* the fast one: a player whose tempo we cannot read */
        static const uint32_t C[][3] = { PS_TEMPO_CODE };
        cv_code(C, sizeof C / sizeof *C);
        for (int d = 0; d < 2; d++) { cv_stat[d][PS_BPM / 4] = 12400 + PS_BPM_MORE; cv_stat[d][PS_BPM_OWN / 4] = 12000 + PS_BPM_MORE; }
    }
    phr_files(TX_STICK "/PIONEER/USBANLZ/P009/00000101", "/Contents/Alpha Night.mp3", 400, (const uint16_t[]){ 1, 33, 97 }, (const uint8_t[]){ 1, 2, 5 }, 3);
    sx_song(TX_STICK "/PIONEER/USBANLZ/P009/00000101/ANLZ0000.2EX", "k8 f16 k60 f99", 36000);
    CV(TX_SH("echo 'rrfx = on' > " TX_STICK "/ExtendRR.txt"), "T0 the bench stick has the mods");
    cv_cfg("off", refused ? "telemetry = on\nmenu = on\n" : "menu = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(1500);
    if (refused) {
        CV(CV_LOG("TELEMETRY_REFUSED the player.s code at 0x77e98 is not stock") && CV_LOG("MODULE telemetry REFUSED") && !tx_thread(), "TR1 one word of the mixer is not stock: refused, and named");
        CV(tx_key(0x4101, 1, 0, 0) == 7 && g_onkey_calls == 1, "TR2 keys go to the player");
        CV(tx_save() == 1 && TX_SH("test \"$(ls " TX_LOGS ")\" = saved_log-1.txt"), "TR3 Save writes the log, and no session");
        goto done;
    }
    CV(CV_LOG("MODULE telemetry READY") && !CV_LOG("TELEMETRY") && !tx_thread(), "T1 not asked for: no thread, no memory, no word");
    g_onkey_extra = tx_sees;
    long off = tx_time(&w0); int calls = g_onkey_calls;
    CV(calls == 4001 && !tx_bad, "T2 4,001 keys without it: each one reaches the player as it was");
    cv_cfg("off", "menu = on\ntelemetry = on\n"); cv_play(1500);
    CV(CV_LOG("MODULE telemetry ON again") && CV_LOG("TELEMETRY records, [0-9]+ KB set aside") && CV_LOG("TELEMETRY_CPU worker: SCHED_IDLE") && tx_thread(), "T3 switched on: its thread runs in idle time");
    long on = tx_time(&w1);
    CV(g_onkey_calls == calls + 4001 && !tx_bad, "T4 4,001 keys with it: the same");
    printf("     one key through all our code (qemu): %ld ns without, %ld ns with it; one in 1,000 takes longer than %ld and %ld ns\n", off, on, w0, w1);
    CV(on <= off + 20000, "T5 and in time: not 0.02 ms more, even here");
    int sent = 4001;
    if (fast) {                                        /* the keys of a wild hour in half a minute, in random order */
        static const uint16_t K[] = { 0x4101, 0x4102, 0x4117, 0x4118, 0x4119, 0x411a, 0x410a, 0x410d, 0x410e, 0x410f, 0x4306, 0x4111, 0x411f, 0x4322, 0x448b, 0x4104 };
        int all = g_onkey_calls, n = 0;
        for (int i = 0; i < 12000; i++) {
            unsigned r = tx_rnd(), id = K[r >> 4 & 15], ch = id == 0x448b ? 0 : 1 + (r >> 8 & 1);
            if (r % 3 == 0) tx_key(0x501d, ch ? ch : 1, 5, (int)(r >> 10 & 1023)); else if (r % 3 == 1) tx_key(0x4305, ch ? ch : 1, 4, i); else { tx_key(id, ch, r >> 20 & 3, 0); sent++; }
            n++; if (i % 8 == 7) usleep(15000);
        }
        CV(g_onkey_calls == all + n && !tx_bad, "TK1 12,000 keys, faders and jog steps in random order: each one reaches the player as it was");
        cv_play(1500);
        CV(tx_save() == 1 && tx_read(1), "TK2 saved, and the reader finds nothing wrong");
        int lost = tx_num("sed -n 's/^ *\\([0-9]*\\) keys came too fast.*/\\1/p' /tmp/tx.txt | grep . || echo 0"), have = tx_num("awk -F, '$2 == \"KEY\"' /tmp/tx.csv | grep -c -v -E 'SHIFT|MENU|BROWSE KNOB|BACK'");
        printf("     %d keys sent, %d in the file, %d counted as lost\n", sent, have, lost);
        CV(have + lost == sent && lost == 0, "TK3 every key of it is in the file");
        CV(TX_COUNT("LOAD", "1,1,.*Alpha Night") == 1 && TX_COUNT("TEMPO", "") == 0 && TX_COUNT("PLACE", "") > 4, "TK5 where the tempo cannot be read all the rest is there");
        CV(TX_SH("awk -F, 'NR > 2 && $1 + 0 < was { exit 1 } { was = $1 + 0 }' /tmp/tx.csv"), "TK4 in order of time");
        goto done;
    }
    /* a short set: two songs, a jump, a fader up, EQ, the menu in between */
    cv_play(1500); jf_pos_set(0, 44100 * 60); cv_play(600);
    for (int i = 1; i <= 20; i++) { cv_fader(1, (float)i / 20); tx_key(0x501d, 2, 5, i * 1023 / 20); cv_play(80); }
    cv_knobs(0, 0.5f, 0.5f, 0); tx_key(0x501b, 1, 5, 0); cv_cross(0.75f); tx_key(0x6016, 0, 5, 767); tx_key(0x4405, 0, 5, 512);
    tx_key(0x4305, 2, 4, 100); tx_key(0x4305, 2, 4, 109); cv_play(2500);
    calls = g_onkey_calls; g_onkey_extra = NULL;
    mk_open(); mk_turn(1); mk_shut(); int held = g_onkey_calls;
    CV(!CV_LOG("TELEMETRY saved") && !TX_SH("test -e " TX_LOGS), "T6 nothing is written to a stick by itself");
    CV(tx_save() == 1 && TX_SH("test \"$(ls " TX_LOGS " | tr '\\n' ' ')\" = 'saved_log-1.txt session-1.rrt '") && tx_read(1), "T7 Save: the log and the session, and the reader finds nothing wrong");
    CV(CV_LOG("TELEMETRY saved as session-1.rrt") && TX_SH("grep -q 'TELEMETRY [0-9.]* min: ' " TX_LOGS "/saved_log-1.txt && grep -q 'TELEMETRY_KEYS seen .*4104:4001' " TX_LOGS "/saved_log-1.txt"), "T8 the log that is saved with it has the recorder's summary");
    TX_SH("sed 's/^/     | /' /tmp/tx.txt; grep 'TELEMETRY' /dev/shm/extendrr/extendrr.log | cut -c1-420 | sed 's/^/     | /'");
    CV(TX_COUNT("LOAD", "1,1,.*Alpha Night") == 1 && TX_COUNT("LOAD", "2,2,.*[Bb]eta") == 1, "T9 both songs, by the names in the stick's library");
    CV(TX_SH("p=../..; [ -d $p/tools ] || p=../../../..; python3 -I $p/tools/telemetry/read_session.py " TX_LOGS "/session-1.rrt --songs > /tmp/tx.songs; cat /tmp/tx.songs; grep -q -E 'Alpha Night +8A 120.00 +intro 0:00, full 0:13, outro 0:41' /tmp/tx.songs && grep -q -E '[Bb]eta +11B' /tmp/tx.songs"), "T9b their keys, and the key sections of the first one at their times (the fake grid: 140 BPM)");
    CV(TX_COUNT("KNOB", "1,[0-9]*,fader 100.0 %") == 1 && TX_COUNT("KNOB", "2,[0-9]*,fader 0.0 %") == 1 && TX_COUNT("KNOB", "2,[0-9]*,fader 100.0 %") == 1 && TX_COUNT("KNOB", "[12],[0-9]*,TRIM 50.0 %") == 2 &&
       TX_COUNT("KNOB", "[12],[0-9]*,COLOR 50.0 %") == 2, "T10 where the knobs stood, and the fader that went up");
    CV(TX_COUNT("KNOB", "1,[0-9]*,LOW 0.0 %") == 1 && TX_COUNT("KNOB", ",[0-9]*,cross fader 75.0 %") == 1 && TX_COUNT("KNOB", ",[0-9]*,master level 50.0 %") == 1, "T11 EQ, cross fader, and the master level from its key alone");
    CV(TX_COUNT("CURVES", ",[0-9]*,.fader curve 1, cross fader curve 2, sides 1 and 2") == 1, "T12 the fader curves and sides");
    CV(TX_COUNT("JUMP", "1,") >= 1 && TX_SH("grep -A3 'JUMP,1,' /tmp/tx.csv | grep -q 'PLACE,1,6[0-9][0-9][0-9][0-9],1:0'") && TX_COUNT("TURN", "2,") == 1 && TX_SH("grep -q 'TURN,2,9,+9 jog' /tmp/tx.csv"), "T13 the jump to 1:00, and nine steps of the jog wheel");
    CV(TX_COUNT("BEAT", "") >= 2 && TX_COUNT("TEMPO", "[12],12400,124.00 BPM") == 2, "T14 how far the beats are apart, and both tempos");
    CV(TX_COUNT("KEY", ".*MENU press") >= 3 && TX_COUNT("KEY", ".*MENU press") == TX_COUNT("KEY", ".*MENU release") && held - calls < 6, "T15 keys that our menu keeps for itself are in the record too");
    CV(CV_LOG("[1-9][0-9]* values checked, 0 differ"), "T16 what the faders' keys say is what the engine has");
    cv_play(1000); CV(tx_save() == 1 && tx_read(2) && tx_num("cat /tmp/tx.csv | wc -l") > 4001, "T17 saved again: a new file with all of it");
    TX_SH("rm -rf " TX_LOGS "; mkdir " TX_LOGS);
    TX_SH(": > /dev/shm/extendrr/extendrr.log");              /* a short log, so that it is the session which does not fit: 32 KB. The library appends to it */
    if (TX_SH("mount -t tmpfs -o size=24k tmpfs " TX_LOGS)) {
        CV(tx_save() == -1 && CV_LOG("TELEMETRY not saved: No space") && TX_SH("ls -la " TX_LOGS " | sed 1d; ! ls " TX_LOGS " | grep -q session && ls " TX_LOGS " | grep -q saved_log"), "T18 a stick with room for the log only: FAILED, the log is there, and no half session stays behind");
        CV(TX_SH("umount " TX_LOGS), "T19 nothing of it is still open");
    } else printf("     T18, T19 not run: no right to mount here\n");
    CV(tx_save() == 1 && tx_read(1), "T20 with room again it is saved, nothing was lost");
    cv_cfg("off", "menu = on\ntelemetry = off\n"); cv_play(1500);
    CV(!tx_thread() && CV_LOG("MODULE telemetry PAUSED"), "T21 switched off: the thread is gone");
    cv_cfg("off", "menu = on\ntelemetry = on\nmods = off\n"); cv_play(1500); CV(!tx_thread(), "T22 All mods off: it stays off");
done:
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
