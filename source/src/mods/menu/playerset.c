/* playerset.c -- ExtendRR: settings of the player's own UTILITY menu as rows of the MODS menu.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * These are not settings of ExtendRR: the player keeps them after power off, as when they are changed in UTILITY.
 *
 *   - Read from the player's own table by peek, so also when My Settings changed one; at most every FRESH_MS, as the
 *     menu asks for a row's value many times for one picture.
 *   - Changed once, when a choice is taken, by the function the player's own menu or My Settings uses. Each change makes
 *     the player write its settings file anew, so never while the knob turns. On the message thread, as the list of
 *     the save timer has no lock (rr108.h "autoplay").
 *   - All or nothing, for the first seven rows and for the other six: with one word of the player that is not stock, none of those
 *     can be used.
 */
#include "../../core/xrr.h"
#include "../../platform/awake.h"
#include "../../platform/msgask.h"
#include "../../ask/playerset.h"

#define FRESH_MS 250

typedef void (*fn_set)(int number);
/* value: what the table holds; number: what the setter wants for it (rr108.h "player's page"). In the order of UTILITY */
static const struct { const char *name; int id, unset; uint32_t set; struct { short value, number; const char *text; } c[10]; } PS_ROWS[PS_N] = {      /* unset: the choice while there is no entry */
    [PS_LOADLOCK] = { "LOAD LOCK", 96, 0, A_UI_SET_LOADLOCK, { { 16, 0, "OFF" }, { 17, 1, "ON" } } },
    [PS_QUANTIZE] = { "QUANTIZE", 98, 3, A_UI_SET_QUANTVAL, { { 48, 3, "1/8 BEAT" }, { 49, 2, "1/4 BEAT" }, { 50, 1, "1/2 BEAT" }, { 51, 0, "1 BEAT" } } },
    [PS_HOTCUE]   = { "HOT CUE AUTO LOAD", 99, 1, A_UI_SET_HOTLOAD, { { 64, 0, "OFF" }, { 65, 2, "REKORDBOX" }, { 66, 1, "ON" } } },
    [PS_CUELEVEL] = { "AUTO CUE LEVEL", 101, 8, A_UI_SET_CUELEVEL, { { -36, 7, "-36 DB" }, { -42, 6, "-42 DB" }, { -48, 5, "-48 DB" }, { -54, 4, "-54 DB" },
                                                                     { -60, 3, "-60 DB" }, { -66, 2, "-66 DB" }, { -72, 1, "-72 DB" }, { -78, 0, "-78 DB" }, { 1, 8, "MEMORY" } } },
    [PS_EQCURVE]  = { "EQUALIZER CURVE", 128, 0, A_UI_SET_EQCURVE, { { 160, 0, "EQUALIZER" }, { 161, 1, "ISOLATOR" } } },
    [PS_PHONES]   = { "HEADPHONES", 132, 0, A_UI_SET_PHONES, { { 193, 1, "STEREO" }, { 192, 0, "MONO SPLIT" } } },
    [PS_BRIGHT]   = { "LCD BRIGHTNESS", 145, 2, A_SET_BRIGHTNESS, { { 1, 1, "1" }, { 2, 2, "2" }, { 3, 3, "3" }, { 4, 4, "4" }, { 5, 5, "5" } } },
    [PS_CUECOLOR]  = { "HOT CUE COLOR", 100, 0, A_UI_SET_CUECOLOR, { { 80, 0, "OFF" }, { 81, 1, "ON" } } },
    [PS_ONAIR]     = { "ON AIR DISPLAY", 103, 1, A_UI_SET_ONAIR, { { 112, 0, "OFF" }, { 113, 1, "ON" } } },
    [PS_CHFADER]   = { "CHANNEL FADER CURVE", 129, 1, A_UI_SET_CHFADER, { { 176, 0, "CURVE 1" }, { 177, 1, "CURVE 2" }, { 178, 2, "CURVE 3" } } },
    [PS_MASTERATT] = { "MASTER ATTENUATOR", 130, 2, A_UI_SET_MASTERATT, { { -12, 0, "-12 DB" }, { -6, 1, "-6 DB" }, { 0, 2, "0 DB" } } },
    [PS_SAVER]     = { "SCREEN SAVER", 146, 1, A_UI_SET_SAVER, { { 224, 0, "OFF" }, { 225, 1, "ON" } } },
    [PS_STANDBY]   = { "POWER MANAGEMENT", 160, 1, A_UI_SET_STANDBY, { { 240, 0, "NEVER" }, { 241, 1, "20 MIN" } } },
};
static int g_now[PS_N];
static long g_read;                              /* when g_now was read, 0 = never */

static int code_known(int r)
{
    static const uint32_t C[][2] = { PS_CODE }, C2[][2] = { PS_CODE2 };
    static int known[2];                         /* 1 yes, -1 no: the code does not change while it runs */
    int more = r >= PS_FIRST2;
    if (!known[more]) known[more] = xrr_autoplay_words(more ? C2 : C, (int)(more ? sizeof C2 / sizeof *C2 : sizeof C / sizeof *C), more ? "page Player settings, second part" : "page Player settings") ? 1 : -1;
    return known[more] > 0;
}
int playerset_choices(int r) { int n = 0; while (PS_ROWS[r].c[n].text) n++; return n; }
const char *playerset_text(int r, int k) { return k >= 0 && k < playerset_choices(r) ? PS_ROWS[r].c[k].text : ""; }

static int read_one(int r)
{
    int v, got = xrr_player_setting(PS_ROWS[r].id, &v);
    if (got <= 0) return got ? -2 : PS_ROWS[r].unset;
    for (int k = 0; PS_ROWS[r].c[k].text; k++) if (PS_ROWS[r].c[k].value == v) return k;
    return -1;
}
int playerset_now(int r)
{
    long now = xrr_now_ms();
    if (!code_known(r)) return -2;
    if (!g_read || now - g_read >= FRESH_MS) { for (int i = 0; i < PS_N; i++) g_now[i] = read_one(i); g_read = now ? now : 1; }
    return g_now[r];
}

int xrr_load_locked(void) { int k = playerset_now(PS_LOADLOCK); return k < 0 ? -1 : k; }

struct job { uint32_t set; int number; };
static void *set_it(void *arg) { const struct job *j = arg; CALL(fn_set, j->set)(j->number); return NULL; }
int playerset_apply(int r, int k)
{
    if (!code_known(r) || k < 0 || k >= playerset_choices(r)) return -1;
    struct job j = { PS_ROWS[r].set, PS_ROWS[r].c[k].number };
    rrp_ask_with(PS_ROWS[r].name, set_it, &j, sizeof j, RRP_ASK_MS);          /* whether it was done is read back */
    g_read = 0;
    int ok = playerset_now(r) == k;
    xrr_log("PLAYERSET %s -> %s: %s", PS_ROWS[r].name, PS_ROWS[r].c[k].text, ok ? "the player has it" : "NOT taken");
    if (ok && r == PS_STANDBY && PS_ROWS[r].c[k].number) {             /* the player's own setter stops the time in place of starting it (rr108.h, A_PM_NOTIFY) */
        const int runs = rrp_standby_begin();
        xrr_log("PLAYERSET POWER MANAGEMENT: %s", runs > 0 ? "the 20 minutes run" : runs ? "NOT asked to begin, its code is not the known one" : "the 20 minutes do not run now: a stick is in, or something plays");
    }
    return ok ? 0 : -1;
}
