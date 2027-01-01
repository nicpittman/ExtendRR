/* host_monitor_test.c -- ExtendRR: the Performance page and its line (src/mods/monitor): the sums and the words with made-up numbers,
 * the reader against made-up files, what it costs in files a second, the page and the line drawn, and random keys.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MON_SHOTS=<folder>: pictures as .ppm.
 */
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../src/core/xrr.h"
#include "../src/mods/menu/filled.h"
#include "../src/ask/look.h"
#include "../src/ask/menu.h"
#define MON_PROC "/tmp/mon_proc"
static long t_syscall(long nr, ...);
#define syscall t_syscall   /* the numbers are ARM's */
#include "../src/mods/monitor/mon_read.c"
#undef syscall
#include "../src/mods/monitor/mon.h"
extern const xrr_module xrr_mod_monitor;

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); } } while (0)

/* ---- the player as numbers ---- */
static int t_race; static long t_now = 1000; static int t_on, t_mods = 1, t_vj, t_live, t_there = 1, t_note_calls, t_changed, t_box; static uint32_t t_drops; static int t_refused; static char t_log[4000];
static const rrp_view *t_note;
static long t_syscall(long nr, ...) { if (nr == SYS_gettid) return 700; return 0; }
long xrr_now_ms(void) { return t_race ? __atomic_add_fetch(&t_now, 40, __ATOMIC_RELAXED) : t_now; }
void xrr_log(const char *f, ...) { size_t n = strlen(t_log); va_list a; va_start(a, f); if (n < sizeof t_log - 400) { vsnprintf(t_log + n, 390, f, a); strcat(t_log, "\n"); } va_end(a); }
int xrr_cfg(const char *k, char *o, size_t n) { if (!strcmp(k, "view")) { snprintf(o, n, t_vj ? "vj view" : "cdj view"); return 1; } if (!strcmp(k, "monitor") && t_on == 2) { snprintf(o, n, "sign"); return 1; } return 0; }
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "monitor") ? t_on == 1 : def; }
int xrr_cfg_set(const char *k, const char *v) { if (strcmp(k, "monitor")) fails++; t_on = !strcmp(v, "on") ? 1 : !strcmp(v, "sign") ? 2 : 0; return 0; }
int xrr_mods_on(void) { return t_mods; }
int xrr_module_switch(const char *n, int *on) { *on = t_on; return !strcmp(n, "monitor") && t_there ? 0 : -2; }
int xrr_note(const rrp_view *v, int changed) { if (t_race) return 1; t_note = v; t_note_calls++; t_changed += changed; if (v && changed) v->render(); return v != NULL; }
int xrr_note_mine(const rrp_view *v) { (void)v; return !t_box; }
int ts_live_strip(int on) { if (on >= 0) t_live = on; return t_live; }
int xrr_prof_start(void) { return t_refused ? -1 : 0; }
uint32_t xrr_prof_drops(void) { return t_drops; }
static int t_own; int li_own(struct li_own *o) { memset(o, 0, sizeof *o); t_own++; return 9 * 1024 + 300; }
static int t_rescue[2], t_rescue_mb; int xrr_keep_percent(int d) { return t_rescue[d]; } int xrr_keep_mb(void) { return t_rescue_mb; }
static int t_bare[2]; const char *xrr_keep_bare(int d) { return t_bare[d] ? "no memory free" : NULL; }
static void poll_(int ms) { for (int i = 0; i < ms / 250; i++) { t_now += 250; xrr_mod_monitor.poll(); } }

/* ---- pictures ---- */
static uint16_t *px;
static void shot(const char *name, const uint16_t *p, int stride, int w, int h)
{
    const char *dir = getenv("MON_SHOTS"); char f[300]; FILE *o;
    if (!dir) return;
    snprintf(f, sizeof f, "%s/%s.ppm", dir, name);
    if (!(o = fopen(f, "wb"))) return;
    fprintf(o, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint16_t v = p[y * stride + x]; uint8_t c[3] = { (uint8_t)((v >> 11) * 255 / 31), (uint8_t)((v >> 5 & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31) }; fwrite(c, 1, 3, o); }
    fclose(o);
}
static int draws(const char *name)               /* in both sizes; nothing beside the ground it was given. 1 = so */
{
    static const struct { int stride, x, y, w, h, tall; } G[2] = { { 400, 12, 36, 376, 252, 316 }, { 800, 12, 60, 776, 336, 480 } }; int ok = 1;
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 800 * 482; i++) px[i] = 0x1234;
        for (int y = 0; y < G[k].h; y++) for (int x = 0; x < G[k].w; x++) px[(G[k].y + y) * G[k].stride + G[k].x + x] = 0;
        filled_draw(px, G[k].stride, G[k].x, G[k].y, G[k].w, G[k].h, -1);
        for (int y = 0; y < G[k].tall; y++) for (int x = 0; x < G[k].stride; x++) if ((x < G[k].x || x >= G[k].x + G[k].w || y < G[k].y || y >= G[k].y + G[k].h + 6) && px[y * G[k].stride + x] != 0x1234) { if (ok) printf("     %s: drawn at %d,%d\n", name, x, y); ok = 0; }
        if (name) { char n[80]; snprintf(n, sizeof n, "%s-%s", name, k ? "full" : "small"); shot(n, px, G[k].stride, G[k].stride, G[k].tall); }
    }
    return ok;
}

/* The large picture in px against another one: how many points differ in the row of the memory (its name and its bar, lines 288 to 335 on the left), and
 * how many beside it. The graphs of the last minute stand to the right of the three bars above: they move with every reading */
static int differs(const uint16_t *was, int beside)
{
    int n = 0; for (int y = 60; y < 60 + 336; y++) for (int x = 12; x < 12 + 776; x++) n += (x < 12 + 506 && y >= 288 && y < 336) != beside && px[y * 800 + x] != was[y * 800 + x];
    return n;
}

/* ---- made-up seconds for the sums: what each takes, in percent ---- */
static struct mon_raw R; static struct mon_sum S;
struct sec { int c0, c1, sound, view, list, spare, color, beat, mb; };
static void second(struct sec s, int fine)
{
    R.ms += 1000; for (int c = 0; c < 2; c++) R.all[c] += 100;
    R.busy[0] += (unsigned)s.c0; R.busy[1] += (unsigned)(s.c1 + s.spare); R.sound = 1; R.sound_t += (unsigned)s.sound;
    R.n = 4; R.th[0] = (struct mon_thread){ 1, R.th[0].t + (unsigned)s.view, 0, 0, "xrr-cdjview" }; R.th[1] = (struct mon_thread){ 2, R.th[1].t + (unsigned)s.list, 1, 0, "xrr-brw" };
    R.th[2] = (struct mon_thread){ 3, R.th[2].t + (unsigned)s.spare, 1, 1, "xrr-stems" }; R.th[3] = (struct mon_thread){ 4, R.th[3].t + 1, 0, 0, "xrr-menu" };
    R.fine = fine; R.fx_us[MS_COLOR] += (unsigned)s.color * 10000; R.fx_us[MS_BEAT] += (unsigned)s.beat * 10000;
    R.counted = 1; R.left_mb = s.mb; R.all_mb = 496; R.heat = 52; R.cost_us = 1000;
    mon_sum_add(&S, &R, 0);
}
static void seconds(int n, struct sec s, int fine) { for (int i = 0; i < n; i++) second(s, fine); }
static void sums(void)
{
    const struct sec QUIET = { 62, 34, 22, 9, 2, 0, 3, 0, 58 }; struct sec x; const struct mon_now *n = &S.now; char l[180], r[96];
    memset(&R, 0, sizeof R); R.ms = 5000; R.drops = 7; mon_sum_begin(&S);
    CHECK(n->grade == MG_WAIT && n->core[0] == -1, "S1 nothing is said before there are two readings"); mon_line(n, l, sizeof l, r, sizeof r); CHECK(strstr(l, "Measuring") && !r[0], "S2 the line says that too");
    second(QUIET, 1); CHECK(n->grade == MG_WAIT, "S3"); second(QUIET, 1);
    CHECK(n->grade == MG_FINE && n->core[0] == 62 && n->core[1] == 34 && n->ours[0] == 10 && n->ours[1] == 5, "S4 both processors, and ours in them: threads, and on the second one the effects too");
    CHECK(n->sound == 22 && n->sound_ours == 3 && n->left_mb == 58 && n->drop_s == -1 && !n->drops, "S5 the sound, the memory; what broke off before is not counted");
    CHECK(!strcmp(n->say, "All good. Sound: 78 % free"), "S6 in words"); CHECK(n->nparts == 4 && !strcmp(n->part[0].name, "CDJ View") && n->part[0].v == 90 && n->part[0].where == MP_CORE0 && !strcmp(n->part[1].name, "Color FX") && n->part[1].where == MP_SOUND && n->part[1].v == 30 && !strcmp(n->part[2].name, "Song list") && n->part[2].where == MP_CORE1 && !strcmp(n->part[3].name, "Menu"), "S7 what it is made of, by the names in the menu, the most first"); CHECK(n->self == 10, "S8 its own cost: 1 ms a second is 0.10 %");
    mon_line(n, l, sizeof l, r, sizeof r); CHECK(!strcmp(r, "Processor 62 and 34 %, of it ExtendRR 10 and 5   52 C   58 MB free"), "S9 the line");
    seconds(70, QUIET, 1); CHECK(n->npast == MON_PAST && n->past[0][59] == 62 && n->past_ours[2][59] == 3, "S10 the last minute");
    x = QUIET; x.c0 = 99; x.view = 31; second(x, 1); CHECK(n->grade == MG_FINE, "S11 one full second is nothing"); seconds(5, x, 1);
    CHECK(n->grade == MG_BUSY && strstr(n->say, "Processor 0 is full") && !strcmp(n->todo, "Switch off: CDJ View, uses 31 % there"), "S12 a full one, and what to switch off");
    mon_line(n, l, sizeof l, r, sizeof r); CHECK(strstr(l, "is full") && strstr(l, "Switch off: CDJ View") && !r[0], "S13 the line then says only that");
    x.c0 = 88; seconds(6, x, 1); CHECK(n->grade == MG_BUSY, "S14 it does not flicker at the edge"); x.c0 = 70; seconds(6, x, 1); CHECK(n->grade == MG_FINE, "S15 and then it is over");
    x = QUIET; x.c0 = 97; x.view = 1; seconds(6, x, 1); CHECK(n->grade == MG_BUSY && strstr(n->todo, "This is the stock player"), "S16 if it is not us it says so"); seconds(8, QUIET, 1);
    x = QUIET; x.spare = 64; seconds(6, x, 1); CHECK(n->grade == MG_FINE && n->core[1] == 34 && n->spare[1] == 64 && n->ours[1] == 5 && n->part[0].spare && n->part[0].v == 640 && !strcmp(n->part[0].name, "Stems"), "S17 work that waits for everybody else fills a processor and is no trouble");
    x = QUIET; x.sound = 80; x.c1 = 90; seconds(6, x, 0); CHECK(n->grade == MG_BAD && strstr(n->say, "limit: 20 % free") && !strcmp(n->todo, "Finding the reason"), "S18 the sound is tight; the clocks round the effects do not run yet");
    x.color = 24; seconds(6, x, 1); CHECK(!strcmp(n->todo, "Switch off: the COLOR FX, 24 % of its time"), "S19 then it knows"); x.color = 2; seconds(6, x, 1); CHECK(strstr(n->todo, "This is the stock player") != NULL, "S20 or that it is not us"); x.sound = 70; seconds(6, x, 1); CHECK(n->grade == MG_BAD, "S21"); seconds(6, QUIET, 1); CHECK(n->grade == MG_FINE, "S22 over");
    R.drops = 8; second(QUIET, 1); CHECK(n->grade == MG_BAD && !strcmp(n->say, "Sound dropped out, just now"), "S23 it broke off: at once"); R.drops = 10; seconds(4, QUIET, 1); CHECK(n->drops == 3 && !strcmp(n->say, "Sound dropped out 3 times, the last 3 s ago"), "S24"); seconds(58, QUIET, 1); CHECK(n->grade == MG_FINE && n->drops == 3, "S25 a minute later it is fine again, but not forgotten");
    x = QUIET; x.mb = 31; second(x, 1); CHECK(n->grade == MG_BUSY && strstr(n->say, "31 MB free"), "S26 memory"); x.mb = 45; second(x, 1); CHECK(n->grade == MG_BUSY, "S27"); x.mb = 50; second(x, 1); CHECK(n->grade == MG_FINE, "S28");
    CHECK(!strstr(n->todo, "SONG RESCUE"), "S28b no song in memory: it is not named"); R.rescue[1] = 40; R.rescue_mb = 21; x.mb = 31; second(x, 1); CHECK(!strcmp(n->todo, "Switch off Stems, Deck 3, Clip or SONG RESCUE, whichever is on") && n->rescue[1] == 40 && n->rescue_mb == 21, "S28c songs in memory: it is named with what else can go"); R.rescue[1] = R.rescue_mb = 0; x.mb = 58; second(x, 1);
    { struct mon_raw was = R; R.ms += 9000; mon_sum_add(&S, &R, 0); CHECK(n->grade == MG_WAIT, "S29 a gap: from the start"); (void)was; }
    second(QUIET, 0); CHECK(n->sound_ours == -1 && n->ours[1] == 2, "S30 the effects are not known: not said");
    R.th[0].t = 0; second((struct sec){ 0 }, 0); R.all[0] = 0; second(QUIET, 0); CHECK(n->core[0] <= 100 && n->ours[0] <= 100, "S31 numbers that go backwards do no harm");
    { struct mon_now a = S.now, b; a.grade = MG_FINE; a.core[0] = 60; a.sound = 20; a.left_mb = 58; b = a; b.core[0] = 62; b.sound = 21; b.left_mb = 56; mon_calm(&a, &b); CHECK(a.core[0] == 60 && a.sound == 20 && a.left_mb == 58, "S32 the line does not follow small ups and downs"); b.core[0] = 63; b.sound = 24; mon_calm(&a, &b); CHECK(a.core[0] == 63 && a.sound == 24 && strstr(a.say, "76 %"), "S33 it does follow the others"); b.grade = MG_BAD; mon_calm(&a, &b); CHECK(a.grade == MG_BAD && a.left_mb == 56, "S34"); }
    unsigned s = 3; for (int i = 0; i < 200000; i++) { s = s * 1103515245u + 12345u; struct sec q = { (int)(s >> 8 & 127), (int)(s >> 15 & 127), (int)(s >> 22 & 127), (int)(s >> 4 & 63), (int)(s >> 11 & 31), (int)(s >> 18 & 63), (int)(s >> 25 & 63), (int)(s >> 2 & 31), (int)(s >> 20 & 127) }; if (s >> 16 & 1) R.drops++; if (i % 97 == 0) R.sound_t = s; if (i % 89 == 0) R.busy[1] = s >> 3; second(q, s >> 17 & 1);
        for (int c = 0; c < 2; c++) if (n->core[c] < -1 || n->core[c] > 100 || n->ours[c] > n->core[c] || n->ours[c] < -1) { CHECK(0, "S35 in its bounds"); i = 200000; } if (n->sound > 100 || n->sound_ours > n->sound || n->nparts > MON_PARTS || (n->nparts > 1 && n->part[0].v < n->part[n->nparts - 1].v) || strlen(n->say) > 78 || strlen(n->todo) > 90) { CHECK(0, "S36 in its bounds"); i = 200000; } mon_line(n, l, sizeof l, r, sizeof r); }
}

/* ---- the reader, with files ---- */
static void put(const char *name, const char *t) { char p[200]; snprintf(p, sizeof p, MON_PROC "/%s", name); FILE *f = fopen(p, "w"); if (!f) { fails++; return; } fputs(t, f); fclose(f); }
static void thread(int tid, const char *name, unsigned long t, int core, int policy)
{
    char p[200], s[400]; snprintf(p, sizeof p, MON_PROC "/self/task/%d", tid); mkdir(p, 0700); snprintf(p, sizeof p, "self/task/%d/stat", tid);
    snprintf(s, sizeof s, "%d (%s) S 1 700 700 0 -1 4194368 100 0 0 0 %lu 0 0 0 -20 0 88 0 500 300000000 40000 4294967295 1 1 1 1 1 0 0 0 0 0 0 0 -1 %d 0 %d 0 0 0\n", tid, name, t, core, policy); put(p, s);
}
static void many(int n) { char s[300]; snprintf(s, sizeof s, "700 (rbp) S 1 700 700 0 -1 4194368 100 0 0 0 9 9 0 0 20 0 %d 0 500 300000000 40000 1 1 1 1 1 1 0 0 0 0 0 0 0 -1 0 0 0 0 0 0\n", n); put("self/stat", s); }
static unsigned long T[20];
static void world(int c0, int c1)                /* a second of the player goes by */
{
    static unsigned long all, b0, b1; char s[400];
    all += 100; b0 += (unsigned)c0; b1 += (unsigned)c1;
    snprintf(s, sizeof s, "cpu  1 0 0 1 0 0 0 0\ncpu0 %lu 0 0 %lu 0 0 0 0\ncpu1 %lu 0 0 %lu 0 0 0 0\nintr 5 5 5\n", b0, all - b0, b1, all - b1); put("stat", s);
    T[0] += 22; T[1] += 12; T[2] += 1; T[3] += 40;
    thread(713, "JuceALSA", T[0], 1, 2); thread(718, "xrr-cdjview", T[1], 0, 0); thread(717, "xrr-menu", T[2], 0, 0); thread(720, "a) S (rrm", T[3], 0, 0); thread(700, "rbp", 5, 0, 0); thread(712, "gui_task", T[3], 0, 0);
}
static void reader(void)
{
    struct mon_raw r;
    if (system("rm -rf " MON_PROC "; mkdir -p " MON_PROC "/self/task")) fails++;
    mon_read(&r, 0); CHECK(r.left_mb == -1 && !r.sound && !r.n && !r.all[0], "R1 no files at all: nothing is known, and nothing happens"); M.at = 0;
    world(50, 30); many(6); put("meminfo", "MemTotal:        508000 kB\nMemFree:           6100 kB\nBuffers:          9000 kB\nCached:          60000 kB\nShmem:           14000 kB\n");
    mon_read(&r, 0); CHECK(r.sound && r.sound_t == T[0] && r.n == 3 && r.all[0] == 100 && r.busy[1] == 30, "R2 the sound, our two threads and the one that reads");
    CHECK(r.left_mb == 59 && r.all_mb == 496, "R3 the memory, as the menu says it"); { int ok = 0; for (int i = 0; i < r.n; i++) ok |= !strcmp(r.th[i].name, "xrr-cdjview") && !r.th[i].core && !r.th[i].spare; CHECK(ok, "R4 its name and processor"); }
    CHECK(r.reads > 8, "R5 the first one reads every thread"); t_now += 1000; mon_read(&r, 0); CHECK(r.reads == 3 + 1 + 3, "R6 then seven files a second: three, the sound, and one for each of our threads");
    thread(719, "xrr-brw", 3, 1, 5); many(7); t_now += 1000; mon_read(&r, 0); CHECK(r.n == 4 && r.reads > 8, "R7 one thread more: looked for once"); { int ok = 0; for (int i = 0; i < r.n; i++) ok |= !strcmp(r.th[i].name, "xrr-brw") && r.th[i].core && r.th[i].spare; CHECK(ok, "R8 it only works in spare time"); }
    if (system("rm -rf " MON_PROC "/self/task/719")) fails++;
    t_now += 1000; mon_read(&r, 0); CHECK(r.n == 3, "R9 it is gone"); t_now += 1000; mon_read(&r, 0); t_now += 1000; mon_read(&r, 0); CHECK(r.reads == 7, "R10 and that is noticed once"); t_now += 61000; mon_read(&r, 0); CHECK(r.reads > 7, "R11 once a minute all of them");
    for (int i = 0; i < 40; i++) thread(800 + i, "xrr-x", 1, 0, 0); many(60); t_now += 1000; mon_read(&r, 0); CHECK(r.n <= MON_OURS, "R12 more than there is room for"); if (system("rm -rf " MON_PROC "/self/task/8*")) fails++; many(6);
    CHECK(!xrr_span_users, "R13 the clocks round the effects do not run by themselves"); CHECK(!t_own && !r.own_kb, "R13b nor is our own memory looked at"); mon_read(&r, 1); CHECK(xrr_span_users == 1 && r.fine && t_own == 1 && r.own_kb == 9516, "R14 only when asked for"); t_now += 9000; mon_read(&r, 1); CHECK(t_own == 1, "R14b our memory every 10 s"); t_now += 1000; mon_read(&r, 1); CHECK(t_own == 2, "R14c"); mon_read(&r, 1); CHECK(xrr_span_users == 1, "R15 once"); mon_read_end(); CHECK(!xrr_span_users, "R16 and they stop");
}

/* ---- the module, the line, the page ---- */
static void line(void)
{
    t_now = 1000000; t_log[0] = 0; world(50, 30); poll_(2000); CHECK(!t_note_calls, "L1 off and no page: nothing is read, nothing is said");
    t_live = 1; CHECK(xrr_monitor_strip(1) == 1 && t_on && !t_live, "L2 on: the Live log's lines make way"); for (int i = 0; i < 4; i++) { world(50, 30); poll_(1000); }
    CHECK(t_note && t_note->y + t_note->h == 480 && t_note->h == 24 && t_note->w < 800 && t_note->x + t_note->w <= 800 && t_changed >= 1, "L3 it lies on the last line of the screen"); shot("line-fine", t_note->px, t_note->w, t_note->w, 24);
    { struct mon_now n; CHECK(mon_get(&n) >= 3 && n.grade == MG_FINE && n.sound == 22 && n.core[0] == 50 && n.ours[0] == 13 && !strcmp(n.part[0].name, "CDJ View"), "L4 the numbers of the files"); }
    int was = t_changed; for (int i = 0; i < 20; i++) { world(50 + i % 2, 30); poll_(1000); } CHECK(t_changed - was <= 1, "L5 while all is well it stands still"); CHECK(!xrr_span_users, "L6 and no clock runs for it");
    int calls = t_note_calls; t_drops = 2; world(50, 30); poll_(1000); CHECK(t_changed > was && xrr_span_users == 0, "L7 it broke off: said at once"); shot("line-bad", t_note->px, t_note->w, t_note->w, 24); world(50, 30); poll_(1000); CHECK(xrr_span_users == 1, "L8 and now it looks for the reason"); CHECK(t_note_calls - calls == 8, "L9 it says that it is still there with every poll");
    CHECK(strstr(t_log, "MONITOR Sound dropped out") != NULL, "L10 a line in the log"); { int k = 0; for (const char *p = t_log; (p = strstr(p, "MONITOR")); p++) k++; CHECK(k == 1, "L11 one"); }
    for (int i = 0; i < 70; i++) { world(50, 30); poll_(1000); } CHECK(!xrr_span_users, "L12 over: the clocks stop");
    for (int i = 0; i < 8; i++) { world(99, 30); T[1] += 30; poll_(1000); } shot("line-busy", t_note->px, t_note->w, t_note->w, 24); for (int i = 0; i < 8; i++) { world(50, 30); poll_(1000); }
    t_mods = 0; poll_(250); CHECK(!t_note, "L13 all mods off: away"); t_mods = 1; world(50, 30); poll_(1000); CHECK(t_note != NULL, "L14 and back"); t_box = 1; calls = t_note_calls; poll_(1000); CHECK(t_note_calls == calls, "L15 somebody else has the place: it is left to him"); t_box = 0;
    xrr_monitor_strip(0); poll_(250); CHECK(!t_note && !t_on, "L16 off: away"); calls = t_note_calls; poll_(3000); CHECK(t_note_calls == calls, "L17 and quiet");
    xrr_cfg_set("monitor", "sign"); for (int i = 0; i < 12; i++) { world(50, 30); poll_(1000); } CHECK(t_note && t_note->w == 40 && t_note->x + t_note->w <= 800 && t_note->y + t_note->h == 480 && xrr_monitor_strip(-1) == 1, "L18 SIGN: only a small one in the corner"); shot("sign-fine", t_note->px, 40, 40, 24);
    t_drops++; world(50, 30); poll_(1000); CHECK(t_note && t_note->w == 792, "L19 the sound breaks off: the line comes with the reason, at once"); int bad_s = 0; for (; bad_s < 90 && t_note->w == 792; bad_s++) { world(50, 30); poll_(1000); } CHECK(bad_s > 5 && bad_s < 90 && t_note->w == 40, "L20 when that is over: the small sign again"); printf("  red for %d s\n", bad_s);
    int busy_s = 0; for (int i = 0; i < 30; i++) { world(99, 30); T[1] += 30; poll_(1000); busy_s += t_note->w == 792; } printf("  busy for 30 s: the line for %d s\n", busy_s); CHECK(busy_s >= 9 && busy_s <= 12 && t_note->w == 40, "L21 busy: the line for ten seconds, then only the amber sign"); shot("sign-busy", t_note->px, 40, 40, 24);
    xrr_monitor_strip(1); CHECK(t_on == 2, "L22 the page asks for a line and there is one: SIGN stays"); xrr_monitor_strip(0); poll_(250); CHECK(!t_note && !t_on, "L23 away"); for (int i = 0; i < 8; i++) { world(50, 30); poll_(1000); }
}
static void page(void)
{
    const char *w[3] = { 0 };
    filled_show(PG_MONITOR); CHECK(filled(PG_MONITOR) != NULL && draws("wait"), "P1 it opens, and waits"); CHECK(!filled_tick(t_now) && !strcmp(filled_row(), "wait"), "P2");
    int drew = 0; for (int i = 0; i < 70; i++) { world(50 + i * 7 % 30, 30 + i * 5 % 20); poll_(1000); drew += filled_tick(t_now); drew += filled_tick(t_now); } CHECK(drew >= 69 && drew <= 71, "P3 one picture for each reading"); CHECK(draws("fine") && !strcmp(filled_row(), "fine"), "P4"); t_rescue[0] = 100; t_rescue[1] = 6; world(50, 30); poll_(1000); filled_tick(t_now); CHECK(draws("rescue"), "P4b with the songs that are in memory"); t_rescue_mb = 84; world(50, 30); poll_(1000); filled_tick(t_now); CHECK(draws("rescue-mb"), "P4c and how much that is"); 
    { static uint16_t plain[800 * 482]; memcpy(plain, px, sizeof plain); t_bare[1] = 1; world(50, 30); poll_(1000); filled_tick(t_now); struct mon_now n; mon_get(&n);
      CHECK(!n.bare[0] && n.bare[1] && draws("rescue-bare") && differs(plain, 0) > 200, "P4d a song that is not protected: the page says it"); t_bare[0] = 1; world(50, 30); poll_(1000); filled_tick(t_now); CHECK(draws("rescue-bare2"), "P4e both");
      t_bare[0] = t_bare[1] = 0; world(50, 30); poll_(1000); filled_tick(t_now); mon_get(&n); CHECK(!n.bare[0] && !n.bare[1] && draws(NULL) && !differs(plain, 0), "P4f and takes it back"); printf("INFO P4f: %d points differ in the memory's row, %d beside it (the graphs)\n", differs(plain, 0), differs(plain, 1)); }
    t_rescue[0] = t_rescue[1] = t_rescue_mb = 0; CHECK(xrr_span_users == 1, "P5 while it is open the effects are measured too"); CHECK(!t_note, "P6 the page does not bring the line");
    filled(PG_MONITOR)->keys(w); CHECK(w[0] && !strcmp(w[1], "on every screen"), "P7 what the keys do"); CHECK(filled(PG_MONITOR)->turn(1, 0) && !filled(PG_MONITOR)->turn(1, 0) && draws("parts"), "P7b turn: what ExtendRR is made of"); filled(PG_MONITOR)->keys(w); CHECK(!strcmp(w[0], "summary"), "P7c"); CHECK(filled(PG_MONITOR)->turn(-1, 0) && !filled(PG_MONITOR)->turn(-1, 0), "P7d and back"); CHECK(filled_push() && t_on, "P8 PUSH: the line is on"); filled(PG_MONITOR)->keys(w); CHECK(!strcmp(w[1], "hide line") && draws("line-on"), "P9 and it says so"); filled_push(); CHECK(!t_on, "P10 again: off"); CHECK(!filled_back(), "P11 BACK leaves");
    static const char *const MANY[] = { "xrr-brw", "xrr-cover", "xrr-wave", "xrr-stems", "xrr-pads", "xrr-tele", "xrr-automix", "xrr-radio", "xrr-groove", "xrr-warn" }; many(16);
    for (int k = 0; k < 12; k++) { world(70, 60); for (int i = 0; i < 10; i++) thread(740 + i, MANY[i], (unsigned long)(k * (i + 1)), i & 1, i == 3 ? 5 : 0); poll_(1000); filled_tick(t_now); }
    { struct mon_now n; mon_get(&n); CHECK(n.nparts == 11, "P11b many parts; covers are the song list's"); } filled(PG_MONITOR)->turn(1, 0); CHECK(draws("many"), "P11c"); filled(PG_MONITOR)->turn(-1, 0); CHECK(draws("many-all"), "P11d");
    for (int i = 0; i < 10; i++) { char c[80]; snprintf(c, sizeof c, "rm -rf " MON_PROC "/self/task/%d", 740 + i); if (system(c)) fails++; } many(6);
    t_drops += 2; for (int i = 0; i < 3; i++) { world(97, 60); poll_(1000); filled_tick(t_now); } CHECK(!strcmp(filled_row(), "bad") && draws("bad"), "P12"); for (int i = 0; i < 65; i++) { world(98, 40); T[1] += 20; poll_(1000); filled_tick(t_now); } CHECK(!strcmp(filled_row(), "busy") && draws("busy"), "P13");
    filled_turn(1, 0); drew = 0; for (int i = 0; i < 400; i++) { world(50, 30); poll_(1000); drew += filled_tick(t_now); } CHECK(drew >= 399 && drew <= 401, "P14 it does not close by time"); filled_show(-1); poll_(250); CHECK(!xrr_span_users, "P15 closed: the clocks stop, nothing is read");
    t_there = 0; CHECK(!filled(PG_MONITOR), "P16 left out: no page"); t_there = 1;
}
/* the two threads as they are: one polls, the menu's draws the line and the page and presses PUSH. For ThreadSanitizer */
static void *race_poll(void *a) { (void)a; for (int i = 0; i < 1500; i++) xrr_mod_monitor.poll(); return NULL; }
static void race(void)
{
    pthread_t th; struct mon_now n; const rrp_view *v = t_note;
    t_race = 1; __atomic_store_n(&t_on, 1, __ATOMIC_RELAXED); mon_look(1); pthread_create(&th, NULL, race_poll, NULL);
    for (int i = 0; i < 400; i++) { mon_get(&n); if (i % 7 == 0) mon_look(i % 14 == 0); if (v) v->render(); usleep(50); }
    pthread_join(th, NULL); mon_look(0); t_race = 0; t_on = 0; CHECK(1, "Q1 two threads");
}
int main(void)
{
    px = malloc(800 * 482 * 2);
    reader(); sums(); line(); t_on = 1; for (int i = 0; i < 4; i++) { world(50, 30); poll_(1000); } race(); poll_(500); page();
    if (system("rm -rf " MON_PROC)) fails++;
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return !!fails;
}
