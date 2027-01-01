/* host_audit_lifecycle_test.c -- ExtendRR: the injector audit's controller, its end, and what runs after it.
 *
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
 *
 * This is deliberately not another ia_read.c loop. The player failure happened after the worker had finished,
 * while injaudit.c still owned the box, the song controller and the setting. Drive that real state machine here,
 * with so_hold and all of tests/songs.c present. A canary around that call makes an overwritten poll return path
 * fail the test instead of disappearing as ia_state() -> 0.
 */
#include "host.h"
#include "../src/core/xrr.h"
#include "../src/mods/tests/tests.h"
#include "../src/mods/injaudit/injaudit.h"

#include "../src/mods/injaudit/ia_rules.c"
#include "../src/platform/peek.c"
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
void xrr_thread_background(const char *who) { (void)who; }
int xrr_code_owner(uint32_t at, const char **who, const char **what) { (void)at; *who = *what = "audit test"; return 1; }
int savelog_stick(char *where, size_t n) { (void)where; (void)n; return -1; }
#define D ia_scaled_ms
#define result ia_worker_result
#define rest ia_worker_rest
/* The worker must keep time while the controller's simulated ticks pause.
 * On Linux watch() has a live /proc task to sample until its deadline. */
#include "../src/mods/injaudit/ia_read.c"
#undef D
#undef result
#undef rest

static int t_saved, t_ended, t_last_grade = -1;
static int t_answer = TA_NONE;
static char t_value[24] = "on";
int ts_from_audit_page(void) { return 1; }
int ts_box_init(void) { return 0; }
int ts_covered(void) { return 0; }
int ts_box(const struct ts_box *b) { (void)b; return 1; }
void ts_songs_box(struct ts_box *b, const struct so_say *s) { (void)b; (void)s; }
void ts_box_ends(struct ts_box *b, int deck3) { (void)b; (void)deck3; }
void ts_box_begin(int who, void (*stop)(void)) { (void)who; (void)stop; }
void ts_box_end(void) {}
int ts_box_answer(void) { const int a = t_answer; t_answer = TA_NONE; return a; }
int ts_box_free(int who) { (void)who; return 1; }
int ts_box_lost(int who) { (void)who; return 0; }
int ts_box_runs(void) { return 0; }
void ts_songs_lines(struct ts_box *b, int at, const struct so_say *s) { (void)b; (void)at; (void)s; }
void ts_still_lines(struct ts_box *b, int at, const struct so_say *s) { (void)b; (void)at; (void)s; }
#include <math.h>

static void *t_at(uint32_t a);
#undef CALL
#define CALL(t, a) ((t)t_at(a))
#include "../src/mods/tests/need.c"
#include "../src/mods/tests/songs.c"

void xrr_tests_said(int test, int grade, const char *text, int saved) { (void)test; (void)saved; t_last_grade = grade; (void)text; }
void xrr_tests_ended(int test, const char *fmt, ...) { (void)test; (void)fmt; t_ended++; }

static long t_now = 1000;
#define xrr_now_ms audit_clock
static long audit_clock(void) { return t_now; }
#define h_now audit_clock
void ts_save_later(void) { t_saved++; }
void ts_save(const char *name, const char *text) { (void)name; (void)text; t_saved++; }
const char *ts_save_says(void) { return "SAVED TO USB"; }
int xrr_cfg(const char *key, char *out, size_t n) {
    if (!strcmp(key, "inject_audit_scale")) { snprintf(out, n, "40"); return 1; }
    if (strcmp(key, "inject_audit")) return 0;
    snprintf(out, n, "%s", t_value); return 1;
}
int xrr_cfg_set(const char *key, const char *val) { (void)key; snprintf(t_value, sizeof t_value, "%s", val); return 0; }
int xrr_mods_on(void) { return 1; }

static long t_real_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }
static void wait_ended(void)
{
    const long at = t_real_ms();
    for (int i = 0; i < 30000 && ia_state(NULL); i++) usleep(1000);
    if (ia_state(NULL)) { ia_stop("audit test timed out"); CHECK(0, "C0b the real audit worker ends within its test timeout"); }
    CHECK(t_real_ms() - at < 30000, "C0c the real audit worker does not stall its poll caller");
}


#define wants ia_wants
#define ia_poll ia_poll_real
#include "../src/mods/injaudit/injaudit.c"
#undef wants
#undef ia_poll
static void audit_poll_real(void) { ia_poll_real(); }

/* ---- the player stand-in: no song loads or button work in this controller-only check ---- */
static struct deck { int state, kind; uint32_t id; long total, pos; int play, mt, rate; } T[2];
int rrp_deck_loads(int d, int *kind, uint32_t *id) { (void)kind; (void)id; return T[d].state == 7 ? RRP_LOADS : 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { *seen = 0; memset(o, 0, sizeof *o); o->total_ms = T[d].total; o->elapsed_ms = T[d].pos; o->playing = T[d].play; return 0; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = (uint32_t)T[d].state; *kind = T[d].kind; *id = T[d].id; return 0; }
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); o->master_tempo = (uint8_t)T[d].mt; o->rate_x100 = (int16_t)T[d].rate; return 0; }
int rrp_deck_tempo(int d, struct rrp_tempo *o) { (void)d; memset(o, 0, sizeof *o); o->own = 12600; return 0; }
int rrp_media_state(int kind) { (void)kind; return RRP_STICK_NONE; }
int rrp_load_id(int d, int kind, uint32_t id, const char *title) { (void)title; T[d].kind = kind; T[d].id = id; return 0; }
int xrr_radio_press(int d, int on) { T[d].play = on; return 0; }
int xrr_glide_use(void) { return 1; }
int xrr_glide_reach(int d) { (void)d; return 1000; }
int xrr_glide_to(int d, int ppm) { T[d].rate = ppm / 100; return 0; }
void xrr_glide_free(int d) { T[d].rate = 0; }
int xrr_autoplay_get(void) { return 0; }
int xrr_automix_on(void) { return 0; }
int xrr_practice_on(void) { return 0; }
int xrr_arcade_on(void) { return 0; }
int xrr_groove_on(void) { return 0; }
int xrr_xd_in_use(void) { return 0; }
void *hotcue_player(int d) { return &T[d]; }
int hotcue_words(const uint32_t (*c)[2], int n, const char *tag) { (void)c; (void)n; (void)tag; return 1; }
void *xrr_dj(void) { return T; }
int rrp_ask(const char *who, void *(*fn)(void *), void *a, int wait_ms) { (void)who; (void)wait_ms; fn(a); return RRP_DONE; }
pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER;
const struct lib *brw_lib_of(int kind) { (void)kind; return NULL; }
static long p_pos(void *pe, int d) { (void)pe; return (long)((double)T[d].pos * 44.1); }
static long p_slip(void *pe, int d) { (void)pe; return 0; }
static long p_len(void *pl) { return (long)((double)((struct deck *)pl)->total * 44.1); }
static long p_bpm(void *pl) { (void)pl; return 12600; }
static void p_set(void *pl, long at, int f) { (void)f; ((struct deck *)pl)->pos = (long)((double)at / 44.1); }
static int p_master(void *dj, int d, int on) { (void)dj; T[d].mt = on; return 0; }
static void *t_at(uint32_t a)
{
    return a == A_PE_GETPOS ? (void *)p_pos : a == A_PE_ISSLIPON ? (void *)p_slip : a == A_PL_SETPOS ? (void *)p_set : a == A_PL_TOTLEN ? (void *)p_len : a == A_PL_QBPM ? (void *)p_bpm : a == A_DJ_SETMASTER ? (void *)p_master : (abort(), NULL);
}

static void guarded_poll(void)
{
    volatile uint32_t canary[16];
    for (unsigned i = 0; i < sizeof canary / sizeof *canary; i++) canary[i] = 0xa5a50000u + i;
    audit_poll_real();
    for (unsigned i = 0; i < sizeof canary / sizeof *canary; i++) CHECK(canary[i] == 0xa5a50000u + i, "C0 the poll return path has not overwritten its caller's stack");
}
static void press_back(void) { t_answer = TA_BACK; }
static void tick(void)
{
    t_now += 250;
    guarded_poll();
}
static void fresh(void)
{
    memset(&G, 0, sizeof G); memset(T, 0, sizeof T); memset(&J, 0, sizeof J); memset(D, 0, sizeof D); memset(N, 0, sizeof N); memset(g_wants, 0, sizeof g_wants);
    t_now += 4000;
    t_answer = TA_NONE; t_saved = t_ended = 0; t_last_grade = -1; snprintf(t_value, sizeof t_value, "run");
    for (int d = 0; d < 2; d++) { T[d].state = 18; T[d].kind = 2; T[d].id = (uint32_t)(11 + d); T[d].total = T[d].pos = 240000; T[d].mt = 1; }
}

int main(void)
{
    char say[200];
    CHECK(ia_init() == 0 && xrr_ia_offered(), "C1 the standalone audit is available only after its explicit opt-in");
    for (int round = 0; round < 20; round++) {
        fresh();
        for (int i = 0; i < 8 && G.st != RESULT; i++) { tick(); usleep(1000); }
        wait_ended();
        if (G.st != RESULT) tick();
        snprintf(say, sizeof say, "C2 completed: st %d hold %d ended %d saved %d grade %d value %s", G.st, G.holding, t_ended, t_saved, t_last_grade, t_value);
        CHECK(G.st == RESULT && G.holding == 0 && t_ended == 1 && t_saved == 1 && t_last_grade >= TG_OK && !strcmp(t_value, "on"), say);
        press_back(); tick();
        CHECK(G.st == OFF && !G.holding, "C3 BACK closes the result");
        snprintf(t_value, sizeof t_value, "run"); tick();
        CHECK(G.st == RUN, "C4 a fresh page request starts the next audit after the previous controller returned");
        press_back(); tick();
        wait_ended();
        if (G.st != RESULT) tick();
        snprintf(say, sizeof say, "C4b closed: st %d running %d", G.st, ia_state(NULL));
        CHECK(G.st == RESULT && !G.holding && !ia_state(NULL), say);
    }
    fresh(); t_now += 250; guarded_poll(); snprintf(say, sizeof say, "C5 start: st %d", G.st); CHECK(G.st == RUN, say);
    snprintf(t_value, sizeof t_value, "off"); for (int i = 0; i < 8 && G.st != RESULT; i++) { tick(); usleep(1000); }
    wait_ended();
    if (G.st != RESULT) tick();
    snprintf(say, sizeof say, "C6 stop: st %d hold %d ended %d saved %d value %s", G.st, G.holding, t_ended, t_saved, t_value);
    CHECK(G.st == RESULT && G.holding == 0 && t_saved == 1 && t_ended == 1 && !strcmp(t_value, "off"), say);
    RESULT();
}
