/* host_mtlog_test.c -- ExtendRR: the log's line for MASTER TEMPO (src/core/xrr_mt.c), with the real key path of xrr_core.c. A press goes
 * in where the player's keys come in; the player behind it switches, as its own code does.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Deck 3's line: host_dcrun_keep.h. The player's own state byte: the emulator's `testsongs`.
 */
#include "host.h"
static int p_onkey(void *m, void *key);
#define HOST_ONKEY p_onkey
#include "host_core.h"
#include "../src/platform/decks.h"

static int p_mt[2], p_blind, p_late, p_wait[2];      /* the player: Master Tempo; its state cannot be read; a press shows only at the next look() */
int rrp_deck_tempo(int d, struct rrp_tempo *o)
{
    if (__atomic_load_n(&p_blind, __ATOMIC_RELAXED)) return RRP_TR_MOVING;
    memset(o, 0, sizeof *o); o->range = 10; o->master_tempo = (uint8_t)__atomic_load_n(&p_mt[d], __ATOMIC_RELAXED); return 0;
}
static int p_got;
static int p_onkey(void *m, void *key)
{
    const uint8_t *k = key; (void)m; p_got++;
    if (*(const uint16_t *)(k + 8) == 0x4108 && !(k[11] & 15) && k[10] >= 1 && k[10] <= 2) { if (p_late) p_wait[k[10] - 1] ^= 1; else __atomic_xor_fetch(&p_mt[k[10] - 1], 1, __ATOMIC_RELAXED); }
    return 78;
}
static void p_shows(void) { for (int d = 0; d < 2; d++) { p_mt[d] ^= p_wait[d]; p_wait[d] = 0; } }

static int t_takes; static int t_other(unsigned id, unsigned ch, unsigned op, const uint8_t *k) { (void)ch; (void)op; (void)k; return id == 0x4108 && t_takes; }      /* the tempo glide with SHIFT, or Deck 3 */
static void key(unsigned id, unsigned ch, unsigned op)
{
    uint8_t k[40] __attribute__((aligned(8))) = { 0 }; k[8] = (uint8_t)id; k[9] = (uint8_t)(id >> 8); k[10] = (uint8_t)ch; k[11] = (uint8_t)op;
    ((fn_onkey)t_slot[1])((void *)1, k);
}
static void press(unsigned ch) { key(0x4108, ch, 0); key(0x4108, ch, 2); }
static FILE *t_log;                                  /* the core's own log is a file */
static int lines(const char *t)
{
    char l[400]; int n = 0; pthread_mutex_lock(&h_mx);
    for (int i = 0; i < 256 && i < h_nlog; i++) { snprintf(l, sizeof l, "%s", h_log[i]); if (!strncmp(l, "MASTER_TEMPO ", 13) && (!t || !strcmp(l + 13, t))) n++; }
    pthread_mutex_unlock(&h_mx); return n;
}
static void fresh(void) { h_nlog = 0; memset(h_log, 0, sizeof h_log); }
#include "../src/core/xrr_mt.c"

static int t_go;                                     /* the race: the poll thread looks while the key thread presses */
static void *looks(void *a) { (void)a; while (__atomic_load_n(&t_go, __ATOMIC_ACQUIRE)) { xrr_mt_tick(); usleep(300); } return NULL; }

int main(void)
{
    t_log = tmpfile(); g_log = t_log ? fileno(t_log) : -1;
    t_stock_core(); CHECK(xrr_onkey_install() == 0, "M0 the key path is in"); xrr_onkey_subscribe(t_other);

    p_blind = 1; xrr_mt_tick(); p_blind = 0; p_mt[0] = 1; xrr_mt_tick(); xrr_mt_tick();
    CHECK(!lines(NULL), "M1 at the start: how it stands is no line");
    press(1); xrr_mt_tick(); CHECK(lines(NULL) == 1 && lines("deck 1: off") == 1, "M2 a press on deck 1: one line, off");
    for (int i = 0; i < 40; i++) { later(250); xrr_mt_tick(); } CHECK(lines(NULL) == 1, "M3 ten seconds without a press: no line more");
    press(2); later(200); xrr_mt_tick(); press(1); later(200); xrr_mt_tick();
    CHECK(lines(NULL) == 3 && lines("deck 2: on") == 1 && lines("deck 1: on") == 1, "M4 each deck by itself, with its own number");
    fresh(); for (int i = 0; i < 5; i++) { press(2); later(60); } xrr_mt_tick();
    CHECK(lines(NULL) == 5 && lines("deck 2: off") == 3 && lines("deck 2: on") == 2, "M5 five presses between two looks: five lines");
    fresh(); key(0x4101, 1, 0); key(0x4109, 1, 5); key(0x4108, 1, 1); key(0x4108, 0, 0); key(0x4108, 3, 0); key(0x4108, 255, 0); xrr_mt_tick();
    CHECK(!lines(NULL), "M6 other keys, a held one, a deck that is none: no line");
    int got = p_got; t_takes = 1; press(1); later(100); xrr_mt_tick(); t_takes = 0;
    CHECK(!lines(NULL) && p_got == got, "M7 the press was the tempo glide's or Deck 3's: nothing changed, no line");
    later(5000); p_mt[1] ^= 1; xrr_mt_tick(); CHECK(lines(NULL) == 1 && lines("deck 2: on, not by its button") == 1, "M8 it changed without a press: the line says so");
    fresh(); p_late = 1; press(1); xrr_mt_tick(); CHECK(!lines(NULL), "M9 the player has not switched yet: nothing is guessed"); p_shows(); later(250); xrr_mt_tick(); p_late = 0;
    CHECK(lines(NULL) == 1 && lines("deck 1: off") == 1, "M9 a moment later it has: the line");
    fresh(); p_blind = 1; press(1); later(250); xrr_mt_tick(); CHECK(!lines(NULL), "M10 it cannot be read: no line"); p_blind = 0; later(250); xrr_mt_tick(); CHECK(lines("deck 1: on") == 1, "M10 it can again: the line");
    fresh(); int all = 1; for (int i = 0; i < 256 && i < h_nlog; i++) all &= strlen(h_log[i]) < 60; CHECK(all, "M11 short");

    /* two threads, as on the player */
    pthread_t th; fresh(); int from[2] = { p_mt[0], p_mt[1] }; __atomic_store_n(&t_go, 1, __ATOMIC_RELEASE); pthread_create(&th, NULL, looks, NULL);
    for (int i = 0; i < 100; i++) { press(1 + (unsigned)i % 2); usleep(1500); }
    usleep(20000); __atomic_store_n(&t_go, 0, __ATOMIC_RELEASE); pthread_join(th, NULL); xrr_mt_tick();
    CHECK(lines(NULL) == 100 && p_mt[0] == from[0] && p_mt[1] == from[1] && lines("deck 1: on") == 25 && lines("deck 1: off") == 25 && lines("deck 2: on") == 25 && lines("deck 2: off") == 25, "M12 100 presses while the poll thread looks: 100 lines, none twice, none wrong");
    RESULT();
}
