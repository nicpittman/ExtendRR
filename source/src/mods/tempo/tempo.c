/* tempo.c -- ExtendRR: custom tempo ranges for the TEMPO RANGE button.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * tempo_ranges = 4,8,16,50 replaces the player's 6, 10, 16, WIDE (100); off, or no line, is the
 * player's own. tempo_own = 12 puts that one range among the four, in place of the nearest. Both can change at any time (MODS menu, ExtendRR.txt when the stick goes in again).
 * Until ranges are asked for the first time nothing of the player is changed, only checked.
 * Anything but off or four rising whole numbers from 1 to 100 is refused: what is in force stays.
 *
 * How (addresses and what they mean: rr108.h, "tempo"):
 *  1. The player's step table stays as it is. We build our own, and the four places in the Tempo code
 *     that hold the table's address get ours: one aligned word each, and each function reads its word
 *     once, so another thread sees a whole old or a whole new table, never a mix. We have two tables
 *     and use them in turn; the one in force is never edited. Off = the player's address again.
 *  2. BpmSync::compareBpm has 6 / 10 / 16 / 100 built in. SYNC takes the row a deck needs from it: with
 *     the player's numbers it could choose a row that cannot reach the master's tempo. Hooked: our rows.
 *  3. StatWatcher::getPlayTempoRange feeds the picture beside the tempo. It gets our number, so the
 *     player shows a picture only where it is true (6, 10, 16, 100) and none for other numbers: it
 *     has no picture for those. A readout on the MODS menu plane ("RNG 8%") names the new range.
 * The two hooks go in with the first ranges and stay; when off they hand on the player's own answers.
 * The UI's own names for the rows (6, 10, 16, 100) stay: the player saves them, and the saved
 * settings must mean the same without the mod.
 *
 * When: the tempo is only worked out again when the slider or the range moves, so a table changed under
 * a playing track would jump later, at the first touch. Every change, back to stock too, waits until
 * neither deck plays and no SYNC tempo is set; then the four words change on the player's message
 * thread, and both decks' tempo is worked out again there. The latest choice counts; choosing what
 * is in force ends the wait. While waiting, the readout says "RNG WAIT" (or "SLIDER 1": that one
 * still has a tempo from SYNC) once and at each RANGE press, and "RNG SET" when it is done.
 *
 * Log: TEMPO_WAIT, TEMPO_SET, TEMPO_KEPT (the wait is over, nothing changed), TEMPO_REFUSED.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/msgask.h"
#include "../../platform/peek.h"
#include "../../ui/say.h"
#include "tempo.h"
#include "tempo_table.h"

typedef int  (*fn_deck_get)(void *dj, int ch);
typedef void (*fn_deck_set)(void *dj, int ch, int v);
typedef int  (*fn_ui_range)(void *watcher, int deck);
typedef int  (*fn_compare)(const void *sync, const int *idx, const uint8_t *which, const double *master);

static tt_ranges g_tab[2];
static int g_turn;                               /* the table for the next change */
static const tt_ranges *g_now;                   /* the one in force, NULL = the player's own */
static fn_ui_range g_ui_orig;
static fn_compare g_cmp_orig;
static int g_hooked, g_stuck;

/* What is wanted now, as text; "off" = the player's own ranges. The only place that decides it. */
static void wanted(char *v, size_t n)
{
    int r[TT_ROWS] = { 6, 10, 16, 100 };
    char o[8];
    int own = 0;
    if (!xrr_mods_on() || !xrr_cfg("tempo_ranges", v, n)) snprintf(v, n, "off");
    if (!xrr_mods_on() || !xrr_cfg("tempo_own", o, sizeof o) || !strcmp(o, "off")) return;
    for (const char *c = o; *c; c++) { if (*c < '0' || *c > '9' || own > TT_MAX) return; own = own * 10 + (*c - '0'); }       /* by hand: the player's library is glibc 2.13 */
    if (own < TT_MIN || own > TT_MAX) return;                            /* not a range: as if it were not there */
    if (strcmp(v, "off") && tt_parse(v, r)) return;                      /* the list is wrong: that is what the log says */
    if (!strcmp(v, "off") && (own == 6 || own == 10 || own == 16 || own == 100)) return;    /* the player has it */
    tt_own(r, own);
    snprintf(v, n, "%d,%d,%d,%d", r[0], r[1], r[2], r[3]);
}

static const tt_ranges *in_force(void) { return __atomic_load_n(&g_now, __ATOMIC_ACQUIRE); }
int xrr_tempo_range(int name)
{
    const tt_ranges *t = in_force();
    int row = tt_row_of(name);
    return t && row >= 0 ? t->row[row].range : name;
}

/* ---------------------------------- hooks ---------------------------------- */
/* UI thread, for every frame that shows a deck */
static int h_ui_range(void *watcher, int deck)
{
    static int last[2] = { -1, -1 };
    const tt_ranges *t = in_force();
    int v = g_ui_orig(watcher, deck), row = tt_row_of(v);
    if (row < 0) return v;
    if ((unsigned)deck < 2 && last[deck] != row) {
        if (t && last[deck] >= 0) {              /* not for the first look */
            char s[12];
            snprintf(s, sizeof s, "RNG %d%%", (int)t->row[row].range);
            xrr_say(s);
        }
        last[deck] = row;
    }
    return t ? t->row[row].range : v;
}

/* the player's sync code, any of its threads: no lock, no log */
static int h_compare(const void *sync, const int *idx, const uint8_t *which, const double *master)
{
    const tt_ranges *t = in_force();
    int r = g_cmp_orig(sync, idx, which, master);
    if (r < 0 || !t) return r;                   /* -1: one of the two BPMs is unknown */
    const uint8_t *q = *(const uint8_t *const *)((const uint8_t *)sync + BS_QBPM);
    const uint16_t *bpm = *(const uint16_t *const *)(q + QB_BPM);
    int i = *idx;
    if (i < 0 || i >= *(const int *)(q + QB_COUNT)) return r;
    return tt_compare(t, bpm[2 * i + (*which != 0)], *master);
}

/* ---------------------------------- checks --------------------------------- */
static const struct { uint32_t at; const char *what; } LIT[4] = {     /* the words that hold the table's address */
    { TR_LIT_SLIDER, "Tempo::setSliderPosition table" }, { TR_LIT_RANGE, "Tempo::setRange table" },
    { TR_LIT_NEXT,   "Tempo::updateRange table" },       { TR_LIT_CTRL,  "Tempo::setCtrlState table" },
};
static const uint32_t KEEP[][2] = {              /* everything we rely on and never change */
    TR_TABLE_WORDS, TR_CODE_WORDS, TR_LIMIT_WORDS, TR_CMP_WORDS,
    { A_DJ_GETRANGE + 8, DJ_GET_W2 }, { A_DJ_GETRANGE + 12, DJ_GET_W3 },
    { A_DJ_SETRANGE + 8, DJ_SET_W2 }, { A_DJ_SETRANGE + 12, DJ_SET_W3 },
    { A_DJ_TEMPOFREE + 8, DJ_GET_W2 }, { A_DJ_TEMPOFREE + 12, DJ_GET_W3 },
    { A_DJ_ISPLAYING + 8, DJ_GET_W2 }, { A_DJ_ISPLAYING + 12, DJ_GET_W3 },
};
static const uint32_t HOOK[4][2] = {             /* the start of the two functions we hook */
    { TR_UI_RANGE, TR_UI_RANGE_W0 }, { TR_UI_RANGE + 4, TR_UI_RANGE_W1 },
    { TR_CMP_BPM, TR_CMP_BPM_W0 },   { TR_CMP_BPM + 4, TR_CMP_BPM_W1 },
};
static int holds(uint32_t a, uint32_t want, const char *what)
{
    uint32_t w;
    if (rrp_peek_word(a, &w)) { xrr_log("TEMPO_REFUSED %s: 0x%x cannot be read", what, (unsigned)a); return 0; }
    if (w == want) return 1;
    xrr_log("TEMPO_REFUSED %s: 0x%x holds %08x, expected %08x", what, (unsigned)a, (unsigned)w, (unsigned)want);
    return 0;
}
/* everything as we know it, with `table` in the four words. Reads only. */
static int as_known(uint32_t table)
{
    for (unsigned i = 0; i < sizeof KEEP / sizeof *KEEP; i++) if (!holds(KEEP[i][0], KEEP[i][1], "not stock")) return 0;
    for (int i = 0; i < 4 && !g_hooked; i++) if (!holds(HOOK[i][0], HOOK[i][1], "not stock")) return 0;
    for (int i = 0; i < 4; i++) if (!holds(LIT[i].at, table, LIT[i].what)) return 0;
    return 1;
}

static int tempo_init(void) { return as_known(TR_STEP_TBL) ? 0 : -1; }

/* both hooks, or none */
static int hooks_in(void)
{
    if (g_hooked) return 1;
    if (xrr_inline_hook(TR_UI_RANGE, TR_UI_RANGE_W0, TR_UI_RANGE_W1, (void *)h_ui_range, (void **)&g_ui_orig) != 0) return 0;
    if (xrr_inline_hook(TR_CMP_BPM, TR_CMP_BPM_W0, TR_CMP_BPM_W1, (void *)h_compare, (void **)&g_cmp_orig) == 0) return g_hooked = 1;
    uint32_t w = 0;                              /* the first one's first instruction back in place */
    rrp_peek_word(TR_UI_RANGE, &w);
    xrr_patch p = { TR_UI_RANGE, w, (void *)(uintptr_t)TR_UI_RANGE_W0, "getPlayTempoRange back to stock" };
    if (xrr_patch_all(&p, 1) == 0) __builtin___clear_cache((char *)(uintptr_t)TR_UI_RANGE, (char *)(uintptr_t)TR_UI_RANGE + 4);
    return 0;
}

/* --------------------------------- a change -------------------------------- */
/* 0 = both decks are stopped and their tempo is the slider's; else the deck that plays (1, 2) or whose slider has to move (3, 4) */
static int busy_deck(void *dj)
{
    for (int d = 0; d < 2; d++) {
        if (CALL(fn_deck_get, A_DJ_ISPLAYING)(dj, d) & 0xff) return d + 1;
        if (rrp_deck_may_play(d)) return d + 1;   /* no track: not valid, not playing */
        if (!(CALL(fn_deck_get, A_DJ_TEMPOFREE)(dj, d) & 0xff)) return d + 3;   /* a SYNC tempo is set, also with SYNC off again, until the slider has passed it */
    }
    return 0;
}

enum { DONE = 0, REFUSED = -1, STUCK = -2, NOT_RUN = -100 };        /* > 0: that deck is busy */
struct change { const tt_ranges *to; int res; };
static uint32_t table_of(const tt_ranges *t) { return t ? (uint32_t)(uintptr_t)t->row : TR_STEP_TBL; }

static void *change_over(void *arg)              /* the player's message thread */
{
    struct change *c = arg;
    void *dj = xrr_dj();
    uint32_t from = table_of(in_force());
    xrr_patch p[4];
    c->res = dj ? busy_deck(dj) : 1;
    if (c->res) return NULL;
    for (int i = 0; i < 4; i++) p[i] = (xrr_patch){ LIT[i].at, from, (void *)(uintptr_t)table_of(c->to), LIT[i].what };
    c->res = as_known(from) ? xrr_patch_all(p, 4) : REFUSED;       /* 0, -1 all four as before, -2 not even that */
    if (c->res) return NULL;
    __atomic_store_n(&g_now, c->to, __ATOMIC_RELEASE);
    for (int d = 0; d < 2; d++)                  /* the same row again: the player works the tempo out anew */
        CALL(fn_deck_set, A_DJ_SETRANGE)(dj, d, CALL(fn_deck_get, A_DJ_GETRANGE)(dj, d));
    return NULL;
}

/* poll thread: ranges r, r[0] == 0 = the player's own */
static int try_change(void *dj, const int r[TT_ROWS])
{
    struct change c = { NULL, NOT_RUN };
    int busy = busy_deck(dj);                    /* ask from here first: no message while a deck plays */
    if (busy) return busy;
    if (g_stuck || !as_known(table_of(in_force())) || !hooks_in()) return REFUSED;
    if (r[0]) {                                  /* not in force since the change before: at least 250 ms, decks stopped */
        tt_build(&g_tab[g_turn], r);
        c.to = &g_tab[g_turn];
    }
    if (rrp_ask_with("the tempo ranges", change_over, &c, sizeof c, RRP_ASK_MS) == RRP_UNSURE) c.res = STUCK;      /* not run: NOT_RUN stays */
    if (c.res == DONE && r[0]) g_turn ^= 1;
    if (c.res == STUCK) g_stuck = 1;             /* some words may still name either table: neither is edited again */
    return c.res;
}

static void rows_in_force(int r[TT_ROWS])
{
    const tt_ranges *t = in_force();
    for (int i = 0; i < TT_ROWS; i++) r[i] = t ? t->row[i].range : 0;
}
static const char *name(const int r[TT_ROWS], char *s, size_t n)
{
    if (r[0]) snprintf(s, n, "%d,%d,%d,%d", r[0], r[1], r[2], r[3]);
    else snprintf(s, n, "6,10,16,WIDE (the player's own)");
    return s;
}

static void tempo_poll(void)
{
    static char seen[64] = "off", s[40];         /* the choice this follows */
    static int want[TT_ROWS], pending, said, row[2];
    char v[sizeof seen];
    int now[TT_ROWS];
    wanted(v, sizeof v);
    if (strcmp(v, seen)) {
        int r[TT_ROWS] = { 0 }, bad = TT_OK;
        strcpy(seen, v);
        rows_in_force(now);
        if (strcmp(v, "off")) bad = strlen(v) >= sizeof v - 1 ? TT_SYNTAX : tt_parse(v, r);   /* a full buffer: the end is cut off */
        if (bad) {
            memcpy(r, now, sizeof r);
            xrr_log("TEMPO_REFUSED tempo_ranges = %s: %s. Write off or four rising whole numbers, e.g. 4,8,16,50. In force stays %s", v, tt_why(bad), name(now, s, sizeof s));
        }
        said = 0;
        if (memcmp(r, now, sizeof r)) { memcpy(want, r, sizeof want); pending = 1; }
        else if (pending) { pending = 0; xrr_log("TEMPO_KEPT %s is in force already: nothing to wait for", name(now, s, sizeof s)); }
    }
    if (!pending) return;
    void *dj = xrr_dj();
    if (!dj) return;
    int res = try_change(dj, want);
    if (res == NOT_RUN) return;                  /* no message thread now: next poll */
    if (res > 0) {
        int moved = 0, slider = res > 2;
        if (slider && said == 1) said = 0;       /* a new reason: say it */
        for (int d = 0; d < 2; d++) { int k = CALL(fn_deck_get, A_DJ_GETRANGE)(dj, d); moved |= k != row[d]; row[d] = k; }
        if (!said && slider) xrr_log("TEMPO_WAIT for %s: deck %d still has a tempo from SYNC; it starts once SYNC is off and its slider was moved past that", name(want, s, sizeof s), res - 2);
        else if (!said) xrr_log("TEMPO_WAIT for %s: deck %d plays; it starts once both decks are stopped", name(want, s, sizeof s), res);
        if (!said || moved) xrr_say(!slider ? "RNG WAIT" : res == 3 ? "SLIDER 1" : "SLIDER 2");       /* not seen while the menu is open */
        said = 1 + slider;
        return;
    }
    pending = 0;
    if (res == DONE) { xrr_log("TEMPO_SET ranges %s", name(want, s, sizeof s)); if (said) xrr_say("RNG SET"); }      /* it came later than it was asked for, and a cued deck has another tempo now */
    else { rows_in_force(now); xrr_log("TEMPO_REFUSED not set. In force stays %s", name(now, s, sizeof s)); }
}

/* def_on 0, dynamic: always started, follows the setting itself */
const xrr_module xrr_mod_tempo = { "tempo_ranges", 0, tempo_init, tempo_poll, 1 };
