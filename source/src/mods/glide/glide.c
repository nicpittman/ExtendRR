/* glide.c -- ExtendRR: tempo glide. SHIFT + MASTER TEMPO brings a deck back to its track's own BPM, slowly; once more
 * brings it back to where the TEMPO slider stands.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * tempo_glide = 8 | 16 | 32 | 64 beats. The tempo goes in the player's own smallest steps (0.02 or 0.05 %), each set
 * the way the slider sets it, on the player's message thread. Meanwhile, and after it, the slider stands somewhere
 * else: its events are kept until it is moved to the tempo that plays (glide_core.c). It also ends when:
 *   SYNC comes on, or another track is loaded: the slider counts again, as it stands;
 *   the TEMPO RANGE changes on the way: it stays where it is.
 * After SYNC the player holds the tempo until the slider says the same: the glide begins with exactly that.
 * The WIDE range moves in steps of 0.5 %, which can be heard: not there.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/msgask.h"
#include "../../platform/peek.h"
#include "../../ui/say.h"
#include "glide.h"
#include "glide_core.h"

#define TICK_US  50000
#define IDLE_US  80000
#define COARSE   10                              /* a step of 0.1 % or more: WIDE */
typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef int   (*fn_dj_ch)(void *dj, int ch);
typedef float (*fn_getf)(void *dj, int ch);
typedef void  (*fn_setf)(void *dj, int ch, float v);
typedef void  (*fn_seti)(void *dj, int ch, int v);
struct deck { struct glide g; volatile int ask; uint32_t rec; int row; };      /* ask: 1 the key, more: so many beats, to its own BPM (glide.h) */
static struct deck g_d[2];
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;            /* the player's key thread and ours, over g_d[].g */
static int g_ready, g_refused;

static int beats(void)                           /* the setting: 0 = off */
{
    char v[8]; int n = 0;
    if (!xrr_mods_on() || !xrr_cfg("tempo_glide", v, sizeof v)) return 0;
    for (const char *p = v; *p >= '0' && *p <= '9' && n < 100; p++) n = n * 10 + *p - '0';
    return n >= 4 && n <= 64 ? n : 0;
}
static float bpm(int d, float (*read)(int, unsigned *, int *)) { unsigned raw = 0; int unit = 0; return read(d, &raw, &unit); }
static int is_free(int d) { return CALL(fn_dj_ch, A_DJ_TEMPOFREE)(xrr_dj(), d) & 0xff; }
static int synced(int d) { uint32_t pe = 0; return !rrp_peek_word(PE_CELL, &pe) && pe && (CALL(fn_pe_ch, A_PE_ISSYNC)((void *)(uintptr_t)pe, d) & 0xff); }
/* the deck's range in % and its step in 1/100 %, from the table the player's own sums use (src/mods/tempo may have put in another) */
static int range_of(int d, int *step)
{
    uint32_t table = 0, w[2]; int row = CALL(fn_dj_ch, A_DJ_GETRANGE)(xrr_dj(), d);
    if (row < 0 || row > 3 || rrp_peek_word(TR_LIT_SLIDER, &table) || rrp_peek(table + 16u * (uint32_t)row, w, sizeof w) || w[0] < 1 || w[0] > 100 || w[1] < 1 || w[1] > 100) return 0;
    g_d[d].row = row; *step = (int)w[1];
    return (int)w[0];
}
/* The message thread sets what is wanted when it gets there: should it be late, then only the last value, and that one for certain */
static float g_wanted[2];
static void *on_message_thread(void *p)
{
    const int d = (int)(intptr_t)p; void *dj = xrr_dj(); float v;
    __atomic_load(&g_wanted[d], &v, __ATOMIC_ACQUIRE);
    if (dj) CALL(fn_setf, A_DJ_SETSLIDER)(dj, d, v);
    return NULL;
}
static void set(int d, float v)
{
    __atomic_store(&g_wanted[d], &v, __ATOMIC_RELEASE);
    rrp_ask("a deck's tempo", on_message_thread, (void *)(intptr_t)d, RRP_ASK_MS + RRP_LATE);
}

struct seti { uint32_t fn; int d, v; };
static void *int_on_message_thread(void *p) { struct seti *s = p; void *dj = xrr_dj(); if (dj) CALL(fn_seti, s->fn)(dj, s->d, s->v); return NULL; }
static int set_int(uint32_t fn, int d, int v, int late)      /* A_DJ_SETSYNC, A_DJ_SETRANGE. RRP_NO_ANSWER: it is as it was */
{
    struct seti s = { fn, d, v };
    return rrp_ask_with("a deck's SYNC or range", int_on_message_thread, &s, sizeof s, RRP_ASK_MS + late);
}

/* ------------------------------ the player's keys --------------------------- */
static int glide_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int shift[3], own[2];
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if (ch < 1 || ch > 2) return 0;
    int d = (int)ch - 1;
    if (id == RRP_KEY_MASTER_TEMPO) {
        int take = op == RRP_OP_DOWN && (shift[1] || shift[2]) && beats();
        if (take) g_d[d].ask = 1;
        return rrp_press(&own[d], op, take);
    }
    if (id != RRP_KEY_TEMPO || (op & 15) != 5) return 0;
    float v; memcpy(&v, key + 0x10, 4);
    if (!(v >= -1.0f && v <= 1.0f)) return 0;
    pthread_mutex_lock(&g_mx);
    int was = g_d[d].g.state, r = gl_slider(&g_d[d].g, v);
    pthread_mutex_unlock(&g_mx);
    if (r == GL_CATCH) { xrr_say_deck(d, "SLIDER"); xrr_log("GLIDE deck %d: the slider has the tempo again", d + 1); }
    else if (r == GL_STOP || (r == GL_TAKE && was == GL_HOLD && (v - g_d[d].g.was > GL_MOVE || g_d[d].g.was - v > GL_MOVE))) xrr_say_deck(d, "PICK UP");
    return r != GL_PASS && r != GL_CATCH;
}

/* ----------------------------------- a glide -------------------------------- */
static void say(int d, float v, int range)       /* the BPM it goes to */
{
    char t[12]; int x = (int)(bpm(d, rrp_deck_bpm_grid) * (1.0f + v * (float)range / 100.0f) * 10.0f + 0.5f);
    if (x < 200 || x > 9999) return;
    snprintf(t, sizeof t, "TO %u.%u", (unsigned)x / 10 % 1000, (unsigned)x % 10);
    xrr_say_deck(d, t);
}
static void refuse(int d, const char *shown, const char *why) { xrr_say_deck(d, shown); xrr_log("GLIDE deck %d: not now, %s", d + 1, why); }
/* after SYNC the tempo is not the slider's yet: it is when the slider says the same BPM. 0 = done, *s says it */
static int take_over(int d, float *s, int range, int step)
{
    int no; float at = gl_value(*s, range, step, &no);
    for (int i = 0; i < 3; i++) {
        float v = gl_value((float)((no + (i == 1) - (i == 2)) * step) / (float)(range * 100), range, step, NULL);
        set(d, i ? v : at);
        if (is_free(d)) { *s = i ? v : at; return 0; }
    }
    return -1;
}
static void begin(int d, int ask)
{
    struct deck *k = &g_d[d]; int step = 0, n = ask > 1 ? ask : beats(), range = range_of(d, &step), home = 1;
    float own = bpm(d, rrp_deck_bpm_grid), now = bpm(d, rrp_deck_bpm), hand, s, to = 0;
    if (!n) return;
    if (!rrp_deck_song(d) || own <= 0 || now <= 0) { refuse(d, "NO BPM", "no track, or it has no BPM"); return; }
    if (!range || step >= COARSE) { refuse(d, "WIDE", "the range is too coarse"); return; }
    int loose = is_free(d);
    if (!loose && synced(d)) { refuse(d, "SYNC ON", "SYNC has the tempo"); return; }
    pthread_mutex_lock(&g_mx);
    if (k->g.state == GL_FREE) k->g.hand = CALL(fn_getf, A_DJ_GETSLIDER)(xrr_dj(), d);
    else if (k->g.home && ask < 2) { home = 0; to = k->g.hand; }
    hand = k->g.hand; s = k->g.state == GL_FREE ? hand : k->g.s;
    pthread_mutex_unlock(&g_mx);
    if (!loose) {
        s = (now / own - 1.0f) * 100.0f / (float)range;
        if (s > 1.0f || s < -1.0f) { refuse(d, "RANGE", "the tempo is outside the slider's range"); return; }
        if (take_over(d, &s, range, step)) { set(d, hand); refuse(d, "NO GLIDE", "the player keeps the tempo SYNC left"); return; }
    }
    k->rec = rrp_deck_song(d);
    pthread_mutex_lock(&g_mx);
    gl_go(&k->g, xrr_now_ms(), s, to, (int)((float)n * 60000.0f / now), home);
    pthread_mutex_unlock(&g_mx);
    say(d, to, range);
    xrr_log("GLIDE deck %d: from %d to %d (%% x 100) in %d beats, range %d, step %d%s", d + 1, (int)(s * (float)range * 100.0f), (int)(to * (float)range * 100.0f), n, range, step, loose ? "" : ", after SYNC");
}
static void let_go(int d, const char *why)       /* the slider counts again, as it stands */
{
    pthread_mutex_lock(&g_mx); g_d[d].g.state = GL_FREE; float hand = g_d[d].g.hand; pthread_mutex_unlock(&g_mx);
    set(d, hand);
    xrr_log("GLIDE deck %d: ended, %s; the slider counts again", d + 1, why);
}
static int glide_step(int d)                     /* 1 = on its way */
{
    struct deck *k = &g_d[d]; int step = 0, row = k->row, r = 0, range;
    if (k->ask) { int ask = __atomic_exchange_n(&k->ask, 0, __ATOMIC_ACQ_REL); begin(d, ask); row = k->row; }
    if (k->g.state == GL_FREE) return 0;
    if (rrp_deck_song(d) != k->rec) { let_go(d, "another track"); return 0; }
    if (!is_free(d)) { let_go(d, "SYNC"); return 0; }
    if (k->g.state != GL_RUN) return 0;
    range = range_of(d, &step);
    pthread_mutex_lock(&g_mx);
    if (!range || k->row != row) { k->g.state = GL_HOLD; k->g.was = k->g.hand; }
    else r = gl_tick(&k->g, xrr_now_ms(), range, step);
    float v = k->g.s; int home = k->g.home;
    pthread_mutex_unlock(&g_mx);
    if (r) set(d, v);
    if (r == 2) { xrr_say_deck(d, home ? "OWN BPM" : "SLIDER"); xrr_log("GLIDE deck %d: there, %s", d + 1, home ? "the track's own BPM" : "back at the slider"); }
    return k->g.state == GL_RUN;
}
static void *glide_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("GLIDE", "xrr-glide");
    for (;;) {
        int on = glide_step(0);
        on |= glide_step(1);
        usleep(on ? TICK_US : IDLE_US);
    }
    return NULL;
}

/* ------------------------------ for automix (glide.h) ------------------------ */
static int words_known(int say);
int xrr_glide_reach(int d) { static int known; int step = 0; if (!known && !words_known(0)) return 0; known = 1; return range_of(d, &step) * 100; }           /* WIDE too: its steps of 0.5 % are coarse, but the beats stay together with them */
static int more_known(void)                      /* the words of what only automix asks for: 1 = these are the known functions */
{
    static const uint32_t W[][2] = { SYNC_WORDS, { A_DJ_SETRANGE + 8, DJ_SET_W2 }, { A_DJ_SETRANGE + 12, DJ_SET_W3 } };
    static int known;
    for (unsigned i = 0; !known && i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { xrr_log("GLIDE_REFUSED 0x%x holds %08x, expected %08x: SYNC stays as it is", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); known = -1; }
    }
    if (!known) known = 1;
    return known > 0;
}
/* SYNC has left a tempo that this range does not have: no place of the slider says it, and the song would keep it for good. WIDE has it. Then the
 * range is the DJ's again. The tempo jumps, so only for a deck that nobody hears: with a song that is heard nobody asks for this */
static int from_wide(int d, float own)
{
    int row = CALL(fn_dj_ch, A_DJ_GETRANGE)(xrr_dj(), d), step = 0, range, no; float v;
    if (row < 0 || row > 2 || own <= 0 || !more_known()) return -1;
    if (set_int(A_DJ_SETRANGE, d, 3, 0) == RRP_NO_ANSWER) return -1;
    range = range_of(d, &step);
    v = range ? (bpm(d, rrp_deck_bpm) / own - 1.0f) * 100.0f / (float)range : 9.0f;
    no = v > 1.0f || v < -1.0f || take_over(d, &v, range, step);
    set_int(A_DJ_SETRANGE, d, row, RRP_LATE); g_d[d].row = row;               /* the DJ's own range, however late */
    xrr_log("GLIDE deck %d: SYNC left a tempo outside the range: %s", d + 1, no ? "it stays" : "set free");
    return no ? -1 : 0;
}
int xrr_glide_to(int d, int ppm)
{
    struct deck *k = &g_d[d]; int step = 0, range = range_of(d, &step); float v;
    if (!range || !rrp_deck_song(d)) return -1;
    if (!is_free(d)) {                                               /* SYNC has it, or has left it behind: as at the start of a glide */
        float own = bpm(d, rrp_deck_bpm_grid);
        v = own > 0 ? (bpm(d, rrp_deck_bpm) / own - 1.0f) * 100.0f / (float)range : 9.0f;
        if (synced(d) || (v > 1.0f || v < -1.0f ? from_wide(d, own) : take_over(d, &v, range, step))) return -1;
    }
    v = (float)ppm / ((float)range * 10000.0f);
    if (v > 1.0f || v < -1.0f) return -1;
    v = gl_value(v, range, step, NULL);
    k->rec = rrp_deck_song(d);
    pthread_mutex_lock(&g_mx);
    if (k->g.state == GL_FREE) k->g.hand = k->g.was = CALL(fn_getf, A_DJ_GETSLIDER)(xrr_dj(), d);
    k->g.state = GL_HOLD; k->g.home = 1; k->g.s = v;
    pthread_mutex_unlock(&g_mx);
    set(d, v);
    return 0;
}
void xrr_glide_home(int d, int n) { if (!n) n = beats(); __atomic_store_n(&g_d[d].ask, n > 1 ? n : 64, __ATOMIC_RELEASE); }
int xrr_glide_sync(int d, int on) { if (synced(d) == on) return 0; if (more_known()) set_int(A_DJ_SETSYNC, d, on, 0); return synced(d) == on ? 0 : -1; }
void xrr_glide_free(int d) { if (g_d[d].g.state != GL_FREE) let_go(d, "automix"); }

/* ---------------------------------- the module ------------------------------ */
static int words_known(int say)                  /* 1 = what we call and read is there; say: the log hears why not */
{
    static const uint32_t W[][2] = GLIDE_WORDS;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { if (say) xrr_log("GLIDE_REFUSED 0x%x holds %08x, expected %08x", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); return 0; }
    }
    return 1;
}
static int glide_init(void) { return words_known(1) ? 0 : -1; }
static void glide_start(void)                    /* the keys and the thread */
{
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER; pthread_t th; pthread_attr_t at;
    pthread_mutex_lock(&one);
    if (g_ready || g_refused) { pthread_mutex_unlock(&one); return; }
    g_refused = 1;
    if (xrr_onkey_install()) { xrr_log("GLIDE_REFUSED no keys"); pthread_mutex_unlock(&one); return; }
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (!pthread_create(&th, &at, glide_thread, NULL)) { g_ready = 1; g_refused = 0; xrr_onkey_subscribe(glide_key); xrr_log(beats() ? "GLIDE ready: SHIFT + MASTER TEMPO, %d beats" : "GLIDE ready for others, its own key is off", beats()); }
    else xrr_log("GLIDE_REFUSED no thread");
    pthread_attr_destroy(&at); pthread_mutex_unlock(&one);
}
static void glide_poll(void) { if (beats()) glide_start(); }         /* they come with the first setting */
int xrr_glide_use(void) { if (glide_init()) return 0; glide_start(); return g_ready; }
static void glide_live(int on) { (void)on; glide_poll(); }           /* off: no new one; a tempo that is held stays until the slider has it */
const xrr_module xrr_mod_glide = { .name = "tempo_glide", .init = glide_init, .poll = glide_poll, .dynamic = 1, .live = glide_live };
