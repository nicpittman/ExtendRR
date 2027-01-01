/* groove.c -- GROOVEBOX module of ExtendRR: drums and chords over the song, in its beat and in its key.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   groove = off (default) / on / demo, followed live. MODS menu > Decks > Groovebox. Then SLIP LOOP held for half a second opens it.
 *   groove_synth = auto (default) / stab / keys / organ / dub / pad / pluck / sub / acid: the field SYNTH, both ways, also live
 *
 * All that sounds is calculated here (gro_kit.c, gro_stab.c, gro_voices.h): no recordings, no files. The keys are gro_keys.c, the beat gro_clock.c
 * on the grid that gro_room.c reads, the sound gro_play.c, the ways out gro_out.c, the screen gro_show.c and gro_draw.c.
 *
 * DECK 3 OR THIS. Both use the same way into the headphones and there is not the power for both, so the one that was switched on
 * last is there: this module looks at both settings and switches the other one off, with a line that says so. It is polled before
 * deck 3's module, so its way into the headphones is given back before deck 3 asks for it. While the deck test, the 3 and 4 deck demo or the
 * measurement of free power runs, the groove is away as well, and comes back by itself.
 *
 * Off: nothing in the player is changed, no thread, no memory. The first time on: the keys and the way at the master stay patched,
 * and pass everything on.
 */
#include "../../platform/computer.h"
#include "../../platform/stockui.h"
#include "../../ask/menu.h"
#include "../wave/wave.h"
#include "gro_mod.h"
#include "groove.h"

#define STEP_US  10000
#define SETS     3                        /* chords of a key: in use, the next one, and one that may still ring */
static int g_known, g_refused, g_up, g_thread, g_again; static unsigned g_loop;
static struct gro_room g_room = { .deck = -1, .free = -1, .key = -1, .key_auto = -1 };
static struct { char t[80]; long until, ms; } g_say; static pthread_mutex_t g_sm = PTHREAD_MUTEX_INITIALIZER;

int xrr_groove_on(void) { return GRO_GET(gro_dj.runs); }
int gro_key_now(void) { return GRO_GET(g_room.key); }
int gro_free_now(void) { return GRO_GET(g_room.free); }
/* The 10 ms clock below never paints. A face is complete before its sequence is published; the painter drops stale work, never the newest one. */
static struct {
    struct gro_face f[2];
    unsigned seq;
    long ms, drawn;
    int stop, alive, started;
    pthread_mutex_t m;
    pthread_cond_t c;
} g_paint = { .m = PTHREAD_MUTEX_INITIALIZER, .c = PTHREAD_COND_INITIALIZER };
void gro_face_want(const struct gro_face *f, long now)
{
    int wake;
    pthread_mutex_lock(&g_paint.m);
    g_paint.f[g_paint.seq & 1] = *f;
    wake = ++g_paint.seq == 1 || memcmp(&g_paint.f[g_paint.seq & 1], &g_paint.f[(g_paint.seq - 1) & 1], sizeof *f) || now - g_paint.drawn >= 66;
    if (wake) { g_paint.ms = now; g_paint.drawn = now; pthread_cond_signal(&g_paint.c); }
    pthread_mutex_unlock(&g_paint.m);
}
#ifdef GRO_PAINT_INLINE
static void gro_paint_one(void)
{
    pthread_mutex_lock(&g_paint.m);
    const unsigned done = g_paint.seq; struct gro_face f = g_paint.f[(done - 1) & 1]; const long now = g_paint.ms;
    pthread_mutex_unlock(&g_paint.m);
    if (done) gro_show(&f, now);
}
#else
static void *gro_paint_thread(void *arg)
{
    (void)arg;
    unsigned done = 0;
    xrr_thread_tag("gropaint", "xrr-gropaint"); xrr_thread_set_affinity(1ul << 1);
    pthread_mutex_lock(&g_paint.m); g_paint.alive = 1;
    for (;;) {
        while (!g_paint.stop && done == g_paint.seq) pthread_cond_wait(&g_paint.c, &g_paint.m);
        if (g_paint.stop) break;
        done = g_paint.seq; struct gro_face f = g_paint.f[(done - 1) & 1]; long now = g_paint.ms;
        pthread_mutex_unlock(&g_paint.m);
        gro_show(&f, now);
        pthread_mutex_lock(&g_paint.m);
    }
    pthread_mutex_unlock(&g_paint.m);
    __atomic_store_n(&g_paint.alive, 0, __ATOMIC_SEQ_CST);
    return NULL;
}
#endif
void gro_show_start(void)
{
    pthread_mutex_lock(&g_paint.m);
    if (g_paint.stop) { g_paint.stop = g_paint.seq = g_paint.started = 0; g_paint.drawn = 0; }
    if (!g_paint.started) {
        g_paint.started = 1;
#ifndef GRO_PAINT_INLINE
        pthread_t th; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 128 * 1024);
        if (pthread_create(&th, &at, gro_paint_thread, NULL)) { g_paint.started = 0; xrr_log("GROOVE no painter thread: the panel waits for the next run"); }
        pthread_attr_destroy(&at);
#endif
    }
    pthread_mutex_unlock(&g_paint.m);
}
static void gro_paint_stop(void)
{
    pthread_mutex_lock(&g_paint.m); g_paint.stop = 1; pthread_cond_signal(&g_paint.c); pthread_mutex_unlock(&g_paint.m);
    for (int i = 0; i < 50 && __atomic_load_n(&g_paint.alive, __ATOMIC_SEQ_CST); i++) usleep(10000);
}

void gro_say(const char *text, long ms)
{
    pthread_mutex_lock(&g_sm); snprintf(g_say.t, sizeof g_say.t, "%s", text); g_say.ms = ms; g_say.until = xrr_now_ms() + ms; pthread_mutex_unlock(&g_sm);
    xrr_log("GROOVE says: %s", text);
}
void gro_unsay(void) { pthread_mutex_lock(&g_sm); g_say.until = 0; pthread_mutex_unlock(&g_sm); }
/* it was just switched on: which button is it */
static void say_how(const char *first) { char t[80]; snprintf(t, sizeof t, "%s: HOLD %s TO OPEN", first, gro_opener()); gro_say(t, 9000); }
static int is_off(const char *key) { char v[16] = ""; return !xrr_cfg(key, v, sizeof v) || !v[0] || !strcmp(v, "off"); }

/* ---- own thread ---- */
/* A step of the chords is 20 to 90 ms of work on the player, a new key 2 to 7 s, and CDJ View gets only the time that nobody else wants (SCHED_IDLE): it
 * stood still. So a step is made in that same time, beside it. In there is no lock and no malloc: whoever waited for one would wait for idle time too.
 * But the old chords sound in the old key. After SHARE_MS the rest goes first again, with a pause after each step, as long as the step, at most REST_MS */
#ifndef SCHED_IDLE
#define SCHED_IDLE 5
#endif
#define SHARE_MS 1500
#define REST_MS  40
static long g_set_at;                            /* when this set was begun */
static int set_step(struct gro_set *s, const struct gro_set *old)
{
#ifndef SYS_sched_getscheduler                   /* Studio's player has one thread and no classes */
    return gro_set_more(s, old);
#else
    long from = xrr_now_ms(), took; int done;
    struct { int prio; } p = { 0 }, idle = { 0 }; int was = from - g_set_at < SHARE_MS ? (int)syscall(SYS_sched_getscheduler, 0) : -1;
    if (was >= 0 && (syscall(SYS_sched_getparam, 0, &p) || syscall(SYS_sched_setscheduler, 0, SCHED_IDLE, &idle))) was = -1;
    done = gro_set_more(s, old);
    if (was >= 0) { syscall(SYS_sched_setscheduler, 0, was, &p); return done; }
    if (!done && (took = xrr_now_ms() - from) > 0) usleep((unsigned)(took > REST_MS ? REST_MS : took) * 1000);
    return done;
#endif
}
/* The chords of the key it is in now, one chord with each look, so the beat is never late for them */
static struct gro_set g_sets[SETS]; static int g_ready = -1, g_making = -1;     /* which one the sound thread has; which one is being made */
int gro_out_set_ready(void) { return GRO_GET(g_ready) >= 0; }
static void chords(int key, unsigned which, int sound)
{
    int r = g_ready, m = g_making;
    if (key < 0) { if (r >= 0) { GRO_SET(g_ready, -1); gro_out_set(NULL); } g_making = -1; return; }
    if (r >= 0 && g_sets[r].key == key && g_sets[r].which == which && g_sets[r].sound == sound && g_sets[r].mem) { g_making = -1; return; }
    if (m < 0 || g_sets[m].key != key || g_sets[m].which != which || g_sets[m].sound != sound) {      /* begin: a place nobody can still hear */
        for (int i = m < 0 ? 0 : SETS; i < SETS && m < 0; i++) if (i != r && !gro_out_set_rings(&g_sets[i])) m = i;
        if (m < 0) return;
        if (gro_set_begin(key, which, sound, &g_sets[m])) { g_making = -1; return; }
        g_making = m; g_set_at = xrr_now_ms();
    }
    if (!set_step(&g_sets[m], r >= 0 ? &g_sets[r] : NULL)) return;
    GRO_SET(g_ready, m); gro_out_set(&g_sets[m]); g_making = -1;
    xrr_log("GROOVE synth %s ready in %ld ms", gro_synth_name(sound), xrr_now_ms() - g_set_at);
}
static void face(struct gro_face *f, long now)
{
    memset(f, 0, sizeof *f);
    f->dj.runs = GRO_GET(gro_dj.runs); f->dj.leave = GRO_GET(gro_dj.leave); f->dj.panel = GRO_GET(gro_dj.panel); f->dj.parts = GRO_GET(gro_dj.parts);
    f->dj.pads[0] = GRO_GET(gro_dj.pads[0]); f->dj.pads[1] = GRO_GET(gro_dj.pads[1]); f->dj.energy = GRO_GET(gro_dj.energy); f->dj.rhythm = GRO_GET(gro_dj.rhythm);
    f->dj.synth = GRO_GET(gro_dj.synth); f->comes = f->dj.runs && g_room.key >= 0 && (g_ready < 0 || g_sets[g_ready].sound != gro_sound(f->dj.synth, GRO_GET(gro_dj.kit)));
    f->dj.volume = GRO_GET(gro_dj.volume); f->dj.kit = GRO_GET(gro_dj.kit); f->dj.key = GRO_GET(gro_dj.key); f->dj.room = GRO_GET(gro_dj.room);
    f->dj.beat = GRO_GET(gro_dj.beat); f->dj.field = GRO_GET(gro_dj.field); f->dj.pick = GRO_GET(gro_dj.pick); f->dj.held = GRO_GET(gro_dj.held); f->dj.follow = GRO_GET(gro_dj.follow); f->dj.which = GRO_GET(gro_dj.which);
    f->demo = gro_demo_text(); f->room = g_room; f->room.pitch = 0; gro_out_now(&f->now);
    f->now.step = f->now.step < 0 ? -1 : f->now.step / 4 * 4; f->now.room = f->now.room <= 0 ? 0 : f->now.room < 100 ? 50 : 100;      /* four pictures a bar, not sixteen */
    pthread_mutex_lock(&g_sm);
    if (now < g_say.until) { if (xrr_page_open()) g_say.until = now + g_say.ms; else { f->said = 1; memcpy(f->say, g_say.t, sizeof f->say); } }      /* the time begins when it can be read */
    pthread_mutex_unlock(&g_sm);
}
static void look(unsigned n)
{
    static struct gro_face f; struct gro_cost c; struct gro_now o; long now = xrr_now_ms(); int runs = GRO_GET(gro_dj.runs);
    int all = xrr_mods_on(), lent = xrr_cdjview_lent && xrr_cdjview_lent(), pc = n % 25 == 0 && rrp_computer_mode() == 1; static int was_pc;
    if (n % 25 == 0) was_pc = pc;
    gro_keys_hold(gro_out_kits() == 0 && !lent && !was_pc && all);
    if (runs && !all) gro_close("all mods off"); else if (runs && lent) gro_close("a game or the demo has the screen"); else if (runs && was_pc) gro_close("a computer has the player");
    if (runs || GRO_GET(gro_dj.runs)) {
        gro_room_look(&g_room, n);
        GRO_SET(g_room.key, GRO_GET(gro_dj.key) >= 0 ? GRO_GET(gro_dj.key) : g_room.key_auto);
        chords(g_room.key, GRO_GET(gro_dj.which), gro_sound(GRO_GET(gro_dj.synth), GRO_GET(gro_dj.kit)));
    }
    gro_out_run(GRO_GET(gro_dj.runs));
    gro_out_cost(&c); gro_out_now(&o);
    if (runs && c.stopped) { gro_close("too slow"); gro_say("GROOVEBOX OFF: THE PLAYER WAS TOO BUSY", 8000); xrr_log("GROOVE_COST too slow: mean %u us, longest %u us a block, limit %d", c.mean_us, c.longest_us, gro_limit_us); }
    else if (runs && GRO_GET(gro_dj.leave) && o.over) gro_close("faded out");
    static int counted; if (runs && !GRO_GET(gro_dj.runs)) counted = 0;
    if ((runs && !GRO_GET(gro_dj.runs)) || (runs && c.blocks / 41000 > (unsigned)counted)) {      /* at the end, and once a minute */
        counted = (int)(c.blocks / 41000);
        xrr_log("GROOVE_COST blocks=%u mean_us=%u longest_us=%u of 1451", c.blocks, c.mean_us, c.longest_us);
    }
    gro_demo_look(&g_room, &o, gro_out_kits() == 0 && !lent && !was_pc && all && !c.stopped);
    if (n % 3 == 0) { face(&f, now); gro_face_want(&f, now); }
#ifdef GRO_PAINT_INLINE
    gro_paint_one();
#endif
}
/* At the thread's end: all memory of the sounds goes back. The sound thread has made its last block of the groove (gro_out_idle), and is given
 * another fifth of a second to come out of it. Should it still be in there after a second, the memory stays: the next time uses it again */
static void forget(void)
{
    for (int i = 0; i < 50 && !gro_out_idle(); i++) usleep(20000);
    if (!gro_out_idle()) { xrr_log("GROOVE keeps its memory: the sound still runs"); return; }
    gro_out_set(NULL); usleep(200000);
    gro_out_free(); GRO_SET(g_ready, -1); g_making = -1;
    for (int i = 0; i < SETS; i++) gro_set_free(&g_sets[i]);
}
static void *groove_thread(void *run)
{
    xrr_thread_tag("groove", "xrr-groove"); xrr_thread_set_affinity(1ul << 1); gro_demo_new(); gro_show_start();
    for (unsigned n = 0; GRO_GET(g_loop) == (unsigned)(uintptr_t)run; n++) { look(n); usleep(STEP_US); }
    gro_out_run(0);
    static struct gro_face f;                     /* why it went is still to be read */
    do { face(&f, xrr_now_ms()); gro_face_want(&f, xrr_now_ms()); usleep(50000); pthread_mutex_lock(&g_sm); f.said = xrr_now_ms() < g_say.until; pthread_mutex_unlock(&g_sm); } while (f.said && !GRO_GET(g_again));
    gro_paint_stop(); gro_show_off(); forget();
    __atomic_sub_fetch(&g_thread, 1, __ATOMIC_SEQ_CST);
    return NULL;
}

/* ---- the poll thread ---- */
static void refuse(const char *why) { g_refused = 1; xrr_log("GROOVE_REFUSED %s. The rest runs", why); }
static void up(void)
{
    static int keys; pthread_t t; pthread_attr_t a; unsigned run;
    static int waits;
    GRO_SET(g_again, 1);
    if (GRO_GET(g_thread)) return;                /* the last one is still going */
    if (*(volatile uint32_t *)(uintptr_t)HPCH_SLOT_UPDATE != A_HPCH_UPDATE && waits++ < 40) return;      /* deck 3 is just giving it back */
    waits = 0; GRO_SET(g_again, 0);
    if (gro_out_in()) { refuse("the ways into the sound are not the known ones, or another mod is in them"); return; }
    if (!keys && gro_keys_in()) { gro_out_away(); refuse("no place before the other mods' keys"); return; }
    if (!keys) gro_panel_add();
    if (xrr_wave_reader()) xrr_log("GROOVE no thread for the waveforms: the sections of a song are not known");
    keys = 1; run = __atomic_add_fetch(&g_loop, 1, __ATOMIC_SEQ_CST); GRO_SET(g_thread, 1);
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    int rc = pthread_create(&t, &a, groove_thread, (void *)(uintptr_t)run);
    pthread_attr_destroy(&a);
    if (rc) { GRO_SET(g_thread, 0); gro_out_away(); refuse("no thread"); return; }
    g_up = 1; xrr_log("GROOVE ready: hold SLIP LOOP");
}
static void down(const char *why)
{
    gro_close(why); gro_keys_hold(0);
    __atomic_add_fetch(&g_loop, 1, __ATOMIC_SEQ_CST); g_up = 0;
    gro_out_run(0); usleep(6000);                 /* four blocks: it fades, so nothing clicks in the headphones */
    gro_out_away();                               /* now, not later: deck 3 may ask for the place in this same round */
    xrr_log("GROOVE away (%s)", why);
}
static int is_demo(void) { char v[16] = ""; return xrr_cfg("groove", v, sizeof v) && !strcmp(v, "demo"); }
/* Deck 3 and this: 1 = deck 3 is there */
static int deck3(int want)
{
    static int was_me = -1; int it = !is_off("deckc"), give = 0;        /* both on at power-on: deck 3 stays */
    if (!it && want && !was_me && !is_demo()) say_how("GROOVEBOX ON");
    if (it && want) {
        if (!was_me) { xrr_cfg_set("deckc", "off"); say_how("EXTRA DECKS OFF, GROOVEBOX ON"); it = 0; }
        else { xrr_cfg_set("groove", "off"); gro_say("GROOVEBOX OFF, EXTRA DECKS ON", 6000); give = 1; want = 0; }
    }
    was_me = want;
    return give;
}
/* The setting groove_synth and the field SYNTH are one: the last one touched counts. No setting, or a word that is none: AUTO */
static void synth_poll(void)
{
    static int was = GRO_AUTO; int now = GRO_GET(gro_dj.synth), is = GRO_AUTO; char v[12];
    if (gro_demo_on()) return;                    /* it shows other ones, and puts this one back */
    if (xrr_cfg("groove_synth", v, sizeof v)) for (int i = 0; i < GRO_SYNTHS; i++) if (!strcasecmp(v, gro_synth_name(i))) is = i;
    if (is != was) { GRO_SET(gro_dj.synth, is); was = is; }
    else if (now != was) { size_t i = 0; for (const char *c = gro_synth_name(now); *c && i < sizeof v - 1; c++) v[i++] = (char)(*c | 32); v[i] = 0; xrr_cfg_set("groove_synth", v); was = now; }
}
static void groove_poll(void)
{
    int demo = is_demo(), want = demo || xrr_cfg_on("groove", 0), limit = 0; char v[12];
    if (demo && gro_demo_over()) { xrr_cfg_set("groove", "on"); demo = 0; }
    gro_demo_want(demo);
    if (xrr_cfg("groove_limit", v, sizeof v)) { for (const char *c = v; *c >= '0' && *c <= '9' && limit < 1000000; c++) limit = limit * 10 + *c - '0'; if (limit >= 50) gro_limit_us = limit; }       /* for the bench, which is slow */
    synth_poll();
    if (!want) g_refused = 0;
    if (g_known > 0 && deck3(want)) want = 0;
    int may = want && !g_refused && xrr_mods_on() && is_off("decktest") && is_off("deckdemo") && is_off("headroom");
    if (may && !g_up) up();
    else if (!may && g_up) down(want ? "a test has the decks, or all mods are off" : "switched off");
    if (g_up && GRO_GET(gro_dj.room) >= GRO_FADER && gro_chan_in()) { GRO_SET(gro_dj.room, 0); GRO_SET(gro_dj.pick, 0); gro_say("NO FREE FADER: GROOVEBOX IN THE HEADPHONES", 6000); }
    if (g_up) gro_led_poll();
}
static void groove_live(int on) { if (!on && g_up) gro_close(xrr_mods_on() ? "switched off" : "all mods off"); }
static int groove_init(void) { g_known = gro_room_known() ? 1 : -1; return g_known > 0 ? 0 : -1; }
const xrr_module xrr_mod_groove = { .name = "groove", .init = groove_init, .poll = groove_poll, .live = groove_live, .dynamic = 1 };
