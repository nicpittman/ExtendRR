/* host_injaudit_test.c -- ExtendRR: the injector audit, what its numbers mean (src/mods/injaudit/ia_rules.c), and its thread beside those that ask,
 * change the scene and stop it (ia_read.c; for the race checker, on Linux with that computer's own /proc). What it reads from an ARM kernel is proven in
 * an emulated computer and in the bench (mode `injaudit`).
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include "host.h"
#include "../src/mods/injaudit/ia_rules.c"
#include "../src/platform/peek.c"
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
void xrr_thread_background(const char *who) { (void)who; }
int xrr_code_owner(uint32_t at, const char **who, const char **what) { (void)at; *who = *what = "x"; return at & 4; }
int savelog_stick(char *where, size_t n) { (void)where; (void)n; return -1; }
#include "../src/mods/injaudit/ia_read.c"

/* the poll thread's part and the key thread's, while it runs: 12 times to its end, 12 times stopped at another moment each */
static int t_over;
static void *t_keys(void *x) { const int ms = (int)(intptr_t)x; if (ms) { usleep((unsigned)ms * 1000); ia_stop("stopped"); } return NULL; }
static int t_run(int brief, int ms)
{
    pthread_t k; struct ia_show s; char head[48], why[200]; const long t0 = h_now();
    h_nlog = 0; ia_scene(IA_IDLE);
    if (ia_start(brief, 10)) return 0;
    if (!ia_start(1, 10)) return 0;              /* two at once: the second is refused */
    pthread_create(&k, NULL, t_keys, (void *)(intptr_t)ms);
    for (int i = 0; ia_state(&s); i++) { ia_scene(i / 40 % IA_SCENES); usleep(5000); if (h_now() - t0 > 60000) return 0; }
    const int v = ia_verdict(ia_result(), head, sizeof head, why, sizeof why); pthread_join(k, NULL);
    t_over += log_has("INJECT_AUDIT RESULT ") == 1;
    return !ms || v == IA_UNKNOWN || v == IA_NO || h_now() - t0 >= ms;
}

static struct ia_facts good(void)                /* a player on which all is well: 2000 looks in each scene, 20 s, 1 % work */
{
    struct ia_facts f; memset(&f, 0, sizeof f);
    for (int i = 0; i < IA_OTHER; i++) { f.seen[i].n = 2000; f.seen[i].waits = 1996; f.seen[i].ms = 20000; f.seen[i].ticks = 20; f.seen[i].longest = 9; }
    f.files = 21; f.changed = 143; f.libdl = f.zero = 1; f.room = 8u << 20; f.held_ms = 104; f.tries = 1;
    return f;
}
int main(void)
{
    int good_runs = 0;
    struct ia_stat s; struct ia_map m; const char *l; char head[48], why[200];

    CHECK(!ia_stat_of("812 (a b) c) S 1 2 3 4 5 6 7 8 9 10 31 12 13 14 -20 0 60 0 4242 0 0 1 2 3 3204444 3203400 1074000040 0 0 0 0 3222 0 0 17 1 2 3 0 0\n", &s) && !strcmp(s.name, "a b) c") && s.state == 'S' && s.ticks == 43 && s.prio == -20 && s.sp == 3203400 && s.pc == 1074000040 && s.cpu == 1 && s.rt == 2 && s.policy == 3, "A1 a thread's line, with blanks and brackets in its name");
    CHECK(ia_stat_of("", &s) && ia_stat_of("812 (rbp", &s) && ia_stat_of("812 (rbp) S 1 2 3", &s), "A2 half a line is no line");

    l = ia_map_line("40157000-40159000 r-xp 00000000 1f:07 512        /lib/libdl-2.13.so\nbeb0c000-beb2d000 rw-p 00000000 00:00 0\n", &m);
    CHECK(l && m.from == 0x40157000 && m.to == 0x40159000 && !strcmp(m.perms, "r-xp") && m.off == 0 && m.len == 18 && !strncmp(m.name, "/lib/libdl-2.13.so", 18), "A3 a piece of the map with its file");
    l = ia_map_line(l, &m); CHECK(l && !*l && m.to == 0xbeb2d000 && !m.name, "A4 one without a file; then it is over"); CHECK(!ia_map_line(l, &m) && !ia_map_line("40157000-4015", &m), "A5 the end, and a line that was cut off");
    CHECK(ia_num(ia_value("MemTotal:  500 kB\nCached:     77 kB\nSwapCached: 1\n", "Cached:"), 10) == 77 && !ia_value("SwapCached: 1\n", "Cached:"), "A6 a value by its name at the beginning of a line");

    const uint32_t sleeps[6] = { 0xe92d4080, 0xe1a0c007, 0xe3a070a2, SVC, 0xe1a0700c, 0 }, at_it[6] = { 0, 0, 0, 0xe3a0705b, 0, SVC }, large[6] = { 0, 0, 0xe3a07f42, 0xe2877001, SVC, 0 }, wide[6] = { 0, 0, 0, 0xe300714f, SVC, 0 }, none[6] = { 0xe3a070a2, 0, 0, 0, 0, 0 }, hidden[6] = { 0, 0, 0, 0xe59f7010, SVC, 0 };
    CHECK(ia_call_nr(sleeps, 4) == 162 && !strcmp(ia_call_name(162), "nanosleep"), "A7 it stands behind a system call: nanosleep");
    CHECK(ia_call_nr(at_it, 5) == 91 && ia_call_memory(91) && !ia_call_memory(162), "A8 or at one that the kernel starts again; munmap belongs to malloc"); CHECK(ia_call_nr(wide, 5) == 335 && ia_call_nr(large, 5) == 264, "A9 numbers over 255, in one word or a rounded one");
    CHECK(ia_call_nr(none, 5) == -1 && ia_call_nr(hidden, 5) == -2, "A10 none, and one whose number is not to be seen");

    /* 10 looks 10 ms apart: waits; then it works over 4 looks without a sleep; waits; works, sleeps and works: two short stretches */
    struct ia_seen e; memset(&e, 0, sizeof e); memset(&s, 0, sizeof s);
    static const struct { char st; int wakes, ticks; } K[] = { { 'S', 1, 0 }, { 'S', 3, 0 }, { 'R', 4, 0 }, { 'R', 4, 1 }, { 'R', 4, 2 }, { 'R', 4, 3 }, { 'S', 5, 3 }, { 'R', 6, 3 }, { 'R', 8, 4 }, { 'S', 9, 4 } };
    for (int i = 0; i < 10; i++) { s.state = K[i].st; s.ticks = (unsigned long)K[i].ticks; s.pc = 100; ia_add(&e, 5000 + i * 10, &s, 162, K[i].wakes); }
    CHECK(e.n == 10 && e.waits == 4 && e.longest == 30 && e.ms == 90 && e.wakes == 8 && e.ticks == 4 && e.at[0].n == 4 && !e.at[1].n, "A11 the longest stretch without a wait: 30 ms, and a sleep between two looks ends one");
    ia_break(&e); s.state = 'R'; ia_add(&e, 900000, &s, -1, 9); CHECK(e.longest == 30 && e.ms == 90, "A12 what lies between two scenes counts for neither");
    for (int i = 0; i < 12; i++) { s.state = 'S'; s.pc = 200 + (uint32_t)i * 4; ia_add(&e, 900010 + i * 10, &s, i ? 240 : 45, 10 + i); }
    unsigned all = 0; for (int i = 0; i < IA_ATS; i++) all += e.at[i].n;
    CHECK(all == e.waits && e.memory == 1, "A13 more places than there is room for: none is lost, and brk is seen");

    struct ia_facts f = good(); CHECK(ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_YES && !strcmp(head, "Feasible") && strstr(why, "1.0 % bad moments"), "A14 all is well: feasible, and its own clock counts where the looks see too little");
    f.seen[IA_LOADS].waits = 1500; f.seen[IA_LOADS].longest = 80; CHECK(ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_LIMITS && strstr(why, "wait up to 160 ms") && strstr(why, "25.0 % bad moments while a song loads"), "A15 busy while a song loads: with limits, and which");
    f = good(); f.seen[IA_SONGS].memory = 1; CHECK(ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_LIMITS && strstr(why, "never inside malloc"), "A16 seen inside malloc once: a limit");
    f = good(); memset(&f.seen[IA_LOADS], 0, sizeof f.seen[0]); CHECK(ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_YES && strstr(why, "Not seen: a load"), "A17 what was not seen is said");
    int no = 0;
    f = good(); f.strange = 1; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_NO && strstr(why, "1 changed places that nobody owns");
    f = good(); f.tracer = 77; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_NO; f = good(); f.libdl = 0; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_NO;
    f = good(); f.zero = 0; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_NO; f = good(); f.room = 4096; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_NO;
    CHECK(no == 5, "A18 a place that nobody owns, a tracer, another libdl, address 0 in use, no stack left: not feasible");
    f = good(); f.why = "the player was busy"; no = ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_UNKNOWN && !strcmp(why, f.why); f = good(); f.libdl = -1; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_UNKNOWN; memset(&f, 0, sizeof f); f.zero = f.libdl = 1; f.room = 1u << 20; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_UNKNOWN;
    memset(&f, 0, sizeof f); f.libdl = -1; f.why = "stopped"; no += ia_verdict(&f, head, sizeof head, why, sizeof why) == IA_UNKNOWN && !strcmp(why, "stopped");      /* it said "address 0 is in use" here at first */
    CHECK(no == 4, "A19 stopped early, not compared, or nothing seen: no answer, never \"feasible\"");
    for (int i = 0; i < 12; i++) good_runs += t_run(i % 3 != 0, 0) + t_run(i & 1, 1 + i * 17);
    CHECK(good_runs == 24 && t_over == 24, "A20 24 runs beside a thread that asks and one that stops it: each ends, once, with a result, and a second one beside it is refused");
    RESULT();
}
