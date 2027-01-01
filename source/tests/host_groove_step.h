/* host_groove_step.h -- ExtendRR, part of host_groove_test.c: the chords of a new key are made beside CDJ View (groove.c, set_step).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The clock, the class of the thread and how long a step takes are made up here; the module around the steps is the real one.
 */
#include <sched.h>
#include "../src/mods/groove/gro_mod.h"
#include "../src/mods/wave/wave.h"
#define chords chords_                           /* the test has one of its own */
#ifndef SCHED_IDLE
#define SCHED_IDLE 5
#endif
enum { ST_GET = 9001, ST_PAR, ST_SET };
static struct { long now, step, slept, longest; int class, prio, idle, own, steps, late, other; } st;
static long st_call(int what, long tid, ...)
{
    va_list a; va_start(a, tid); if (tid) st.other++;
    if (what == ST_PAR) *va_arg(a, int *) = st.prio;
    if (what == ST_SET) { st.class = va_arg(a, int); st.prio = *va_arg(a, int *); }
    va_end(a); return what == ST_GET ? st.class : 0;
}
static int st_more(struct gro_set *s, const struct gro_set *old)      /* 80 steps, as a key */
{
    (void)old; st.steps++; if (st.class == SCHED_IDLE) { st.idle++; if (s->made * st.step >= 1500 + st.step) st.late++; } else st.own++;
    st.now += st.step; return ++s->made == 80;
}
static int st_begin(int key, unsigned which, int sound, struct gro_set *s) { if (st.class == SCHED_IDLE) st.other++; memset(s, 0, sizeof *s); s->mem = (int16_t *)&st; s->key = key; s->which = which; s->sound = sound; return 0; }
static int st_sleep(unsigned us) { if (st.class == SCHED_IDLE) st.other++; st.slept += us / 1000; if (us / 1000 > (unsigned long)st.longest) st.longest = us / 1000; st.now += us / 1000; return 0; }
static long st_now(void) { return st.now; }
/* what the module asks of its neighbours */
struct gro_dj gro_dj; int gro_limit_us; static const struct gro_set *st_set;
void gro_out_set(const struct gro_set *s) { if (st.class == SCHED_IDLE) st.other++; st_set = s; }
int gro_out_set_rings(const struct gro_set *s) { (void)s; return 0; } int gro_out_kits(void) { return 0; } int gro_out_in(void) { return 0; } int gro_out_away(void) { return 0; }
void gro_out_run(int on) { (void)on; } void gro_out_now(struct gro_now *o) { memset(o, 0, sizeof *o); } void gro_out_cost(struct gro_cost *c) { memset(c, 0, sizeof *c); }
int gro_room_known(void) { return 1; } void gro_room_look(struct gro_room *r, unsigned n) { (void)r; (void)n; } int gro_chan_in(void) { return 0; }
int gro_keys_in(void) { return 0; } void gro_keys_hold(int u) { (void)u; } void gro_close(const char *w) { (void)w; } void gro_panel_add(void) { } const char *gro_opener(void) { return "SLIP LOOP"; }
void gro_demo_want(int on) { (void)on; } int gro_demo_over(void) { return 0; } void gro_demo_new(void) { } void gro_demo_look(const struct gro_room *r, const struct gro_now *o, int may) { (void)r; (void)o; (void)may; } const char *gro_demo_text(void) { return NULL; }
void gro_led_poll(void) { } void gro_show(const struct gro_face *f, long now) { (void)f; (void)now; } void gro_show_off(void) { }
int xrr_cdjview_lent(void) { return 0; } int xrr_page_open(void) { return 0; } int xrr_mods_on(void) { return 1; } int xrr_wave_reader(void) { return 0; } int rrp_computer_mode(void) { return 0; }
static char y_cfg[16]; static int y_set, y_idle, y_freed;      /* host_groove_synth.h: the setting groove_synth, and the end of the thread */
int xrr_cfg(const char *k, char *o, size_t n) { int y = !strcmp(k, "groove_synth"); if (n) snprintf(o, n, "%s", y ? y_cfg : ""); return y && y_cfg[0]; } int xrr_cfg_on(const char *k, int d) { (void)k; return d; } int xrr_cfg_set(const char *k, const char *v) { if (!strcmp(k, "groove_synth")) { snprintf(y_cfg, sizeof y_cfg, "%s", v); y_set++; } return 0; }
int gro_demo_on(void) { return 0; } int gro_out_idle(void) { return y_idle; } void gro_out_free(void) { y_freed++; }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; } void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
#pragma push_macro("syscall")
#undef syscall
#undef SYS_sched_getscheduler
#undef SYS_sched_getparam
#undef SYS_sched_setscheduler
#define SYS_sched_getscheduler ST_GET
#define SYS_sched_getparam     ST_PAR
#define SYS_sched_setscheduler ST_SET
#define syscall st_call
#define gro_set_more st_more
#define gro_set_begin st_begin
#define xrr_now_ms st_now
#define usleep st_sleep
#include "../src/mods/groove/groove.c"
#undef gro_set_more
#undef gro_set_begin
#undef xrr_now_ms
#undef usleep
#undef syscall
#pragma pop_macro("syscall")

static void a_set(int key, long step, int class)              /* one key's chords, a step with every look of 10 ms */
{
    memset(&st, 0, sizeof st); st.now = 5000; st.step = step; st.class = class; st.prio = class == SCHED_RR ? 3 : 0; st_set = NULL;
    for (int i = 0; i < 200 && !st_set; i++) { chords(key, 0, 0); st.now += STEP_US / 1000; }
    printf("     a step of %ld ms: %d of %d beside CDJ View, %d first and then a pause, the longest %ld ms; %.1f s for the key\n", step, st.idle, st.steps, st.own, st.longest, (st.now - 5000) / 1000.0);
}
static void beside(void)
{
    a_set(3, 10, SCHED_OTHER); CHECK(st_set && st.steps == 80 && st.idle >= 70 && st.class == SCHED_OTHER, "the chords of a new key are made in idle time, beside CDJ View, and the thread is an ordinary one again after each step");
    CHECK(!st.other, "nothing else is done in idle time: no memory asked for, no set handed over, no sleep");
    a_set(5, 30, SCHED_OTHER); CHECK(st_set && st.idle > 20 && st.own > 20 && !st.late && st.longest == 30 && st.class == SCHED_OTHER, "not ready after 1.5 s: the rest goes first again, and rests after a step as long as the step was");
    a_set(7, 90, SCHED_OTHER); CHECK(st_set && st.idle && !st.late && st.longest == 40, "a long step: it rests 40 ms, no longer");
    a_set(9, 30, SCHED_RR); CHECK(st_set && st.class == SCHED_RR && st.prio == 3, "whatever class the thread has, it gets that one back");
    chords(-1, 0, 0); CHECK(!st_set, "no key: no chords");
}
