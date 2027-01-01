/* radio.c -- ExtendRR: RR Radio. Songs that fit, one after the other, until it is switched off.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * radio = on. The mixing from one deck to the other, and what a hand may do meanwhile, is Automix's (src/mods/automix): one
 * engine and one window for both. Radio is the choice of the songs, by its page in the menu. Here is what else it needs:
 *   the list of the song list each deck was loaded from (THIS LIST), and PLAY and pause as the key does them
 *   a thread that reads the stick for the page while it is looked at and nothing runs yet
 * No setting of the player is changed and nothing is patched here.
 */
#include <sys/resource.h>
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../automix/automix.h"
#include "../browse/library.h"
#include "radio_int.h"

#pragma weak xrr_automix_start                   /* a build without Automix: no Radio */
#pragma weak xrr_automix_deck

typedef void (*fn_play)(void *dj, int ch, int a, int b, int c, int e);
typedef int  (*fn_pause)(void *dj, int ch, int a, int b, int c);          /* as gate.c calls it */
typedef int  (*fn_deck_get)(const void *dj, int ch);

static volatile int g_refused; static int g_ready;
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
struct from { int kind; uint32_t *id, n; char name[64]; };           /* a list of the song list; id[0] is the song that was loaded */
static struct from g_from[2];                    /* g_mx: the last LOAD of the song list on each deck */
static pick_lib g_shown; static unsigned g_shown_gen;  /* the page's thread: the stick's songs, of that g_lib_gen */
static int g_shown_for = -1, g_shown_src;                    /* the stick that was asked for, and the one they are of */

static int wanted(void) { return xrr_mods_on() && xrr_cfg_on("radio", 0); }
static int refused(void) { return __atomic_load_n(&g_refused, __ATOMIC_RELAXED); }
int radio_state(void) { return refused() ? -1 : 0; }

/* --------------------------------- for the engine ------------------------------- */
void xrr_radio_from(int deck, int kind, uint32_t *id, uint32_t n, const char *name)
{
    struct from f = { kind, id, n, "" };
    snprintf(f.name, sizeof f.name, "%s", name);
    if (deck >= 0 && deck < 2) { pthread_mutex_lock(&g_mx); id = g_from[deck].id; g_from[deck] = f; pthread_mutex_unlock(&g_mx); }
    free(id);
}
uint32_t xrr_radio_list(int deck, int kind, uint32_t id, uint32_t **to, char name[64])
{
    const struct from *f = &g_from[deck & 1]; uint32_t n = 0;
    *to = NULL; name[0] = 0;
    pthread_mutex_lock(&g_mx);
    if (f->n && f->kind == kind && f->id[0] == id && (*to = malloc(f->n * sizeof *f->id))) { n = f->n; memcpy(*to, f->id, n * sizeof *f->id); snprintf(name, 64, "%s", f->name); }
    pthread_mutex_unlock(&g_mx);
    return n;
}
int xrr_radio_press(int d, int play)
{
    uint32_t pl, inn, dj = 0; uint8_t f = 0; void *own = xrr_dj();
    if (rrp_deck_innards(d, &pl, &inn) || rrp_peek_word(inn + PI_DJ, &dj) || rrp_peek(inn + PI_PLAY_FLAG, &f, 1) || !dj || (void *)(uintptr_t)dj != own) return -1;
    if (((CALL(fn_deck_get, A_DJ_ISPLAYING)(own, d) & 0xff) != 0) == play) return 0;
    if (play) CALL(fn_play, A_DJ_PLAY)(own, d, 0, 1, 0, f ^ 1);
    else CALL(fn_pause, A_DJ_PAUSE)(own, d, 1, 1, 0);
    return 0;
}
void radio_offer(const pick_lib *l, const char *list)
{
    radio_can c;
    memset(&c, 0, sizeof c);
    memcpy(c.genre, l->genre, sizeof c.genre); c.genres = l->genres;
    c.keys = l->keys; c.stars = l->stars; c.plays = l->plays;
    if (list) { c.list = 1; snprintf(c.list_name, sizeof c.list_name, "%s", list); }
    radio_can_set(&c);
}

/* ------------------------- the page, while nothing runs yet ---------------------- */
static void radio_step(void)
{
    struct { uint32_t state, id; int kind; } k[2]; struct rrp_transport t; uint32_t seen, *l = NULL, n = 0; char name[64]; int plays[2], d, at;
    if (!radio_page() || (xrr_automix_deck && xrr_automix_deck(0))) { if (g_shown_for >= 0) { pick_free(&g_shown); g_shown_for = -1; } return; }
    for (d = 0; d < 2; d++) {
        if (rrp_deck_rec(d, &k[d].state, &k[d].kind, &k[d].id)) k[d].state = 0;
        plays[d] = !rrp_deck_transport(d, &t, &seen) && t.playing;
    }
    d = plays[1] && !plays[0];
    int kind = k[d].state == RRP_DECK_LOADED ? k[d].kind : 0;
    if (g_shown_for != kind || g_shown_gen != __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE)) {
        pick_free(&g_shown); g_shown_for = kind; at = kind == 3 ? 3 : 2;
        if (!radio_lib_read(&g_shown, at, &g_shown_gen)) radio_lib_read(&g_shown, at = 5 - at, &g_shown_gen);
        g_shown_src = at;
    }
    if (kind && kind == g_shown_src) { n = xrr_radio_list(d, kind, k[d].id, &l, name); free(l); }
    radio_offer(&g_shown, n > 1 ? name : NULL);
}
static void *radio_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("RADIO", "xrr-radio");
    setpriority(PRIO_PROCESS, (int)syscall(SYS_gettid), 10);
    for (;;) {
        usleep(250000);
        radio_step();
    }
    return NULL;
}

/* ---------------------------------- the module ------------------------------ */
static int radio_init(void)
{
    static const uint32_t W[][2] = RADIO_WORDS, L[][2] = LAUNCH_WORDS;
    for (unsigned i = 0; i < (sizeof W + sizeof L) / sizeof *W; i++) {
        const uint32_t *k = i < sizeof W / sizeof *W ? W[i] : L[i - sizeof W / sizeof *W]; uint32_t w = 0;
        if (rrp_peek_word(k[0], &w) || w != k[1]) { xrr_log("RADIO_REFUSED 0x%x holds %08x, expected %08x", (unsigned)k[0], (unsigned)w, (unsigned)k[1]); g_refused = 1; return -1; }
    }
    return 0;
}
static void radio_poll(void)                     /* the engine comes with the first ON, the page's thread when it is opened */
{
    pthread_t th; pthread_attr_t at;
    if (refused()) return;
    if (wanted() && (!xrr_automix_start || xrr_automix_start())) { __atomic_store_n(&g_refused, 1, __ATOMIC_RELAXED); xrr_log("RADIO_REFUSED no Automix"); return; }
    if (g_ready || !radio_page()) return;
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (!pthread_create(&th, &at, radio_thread, NULL)) g_ready = 1;
    pthread_attr_destroy(&at);
}
static void radio_live(int on) { if (on) radio_poll(); }
const xrr_module xrr_mod_radio = { .name = "radio", .init = radio_init, .poll = radio_poll, .dynamic = 1, .live = radio_live };
