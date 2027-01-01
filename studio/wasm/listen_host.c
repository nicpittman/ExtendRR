/* listen_host.c -- ExtendRR Studio: LISTEN without a sound.
 * The key, the row and the steps are ExtendRR' own (source/src/mods/listen/listen.c, ls_place.c); this file stands in for its thread, its
 * decoder and the way into the headphones: the song "begins" as soon as the press is a hold, and its time goes on while the key is held.
 * Studio plays no audio. Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#include "../../source/src/mods/listen/ls_int.h"

volatile unsigned ls_held;
int ls_turns;
static struct { unsigned press; struct ls_place p; uint32_t from; long t0; int why; } S;
static int g_case;                               /* studio_listen: 0 = as it should be, LS_NO_*, 10 = the decks read first, 11 = MIXING at MASTER, 12 = LEVEL at 0 */
int xrr_brw_keys(void) __attribute__((weak));

int ls_out_known(void) { return 1; }
int ls_out_away(void) { return 0; }
int ls_out_mixing(void) { return g_case == 11 ? 1 : g_case == 12 ? 2 : 0; }
void ls_let_go(unsigned press) { if (ls_held == press) ls_held = 0; }
int ls_run_ask(unsigned press, const char *dir, const char *path, const char *dat, uint32_t secs)
{
    (void)dir; (void)dat;
    if (!path[0]) return 1;
    memset(&S, 0, sizeof S); S.press = press; S.p.ms = secs * 1000; S.from = ls_place_start(&S.p); S.t0 = xrr_now_ms() + LS_HOLD_MS;
    if (g_case > 0 && g_case < 10) S.why = g_case;
    return 0;
}
void ls_run_view(struct ls_view *v)
{
    long now = xrr_now_ms();
    memset(v, 0, sizeof *v); v->ms = S.p.ms;
    if (S.why && !S.press) { v->state = ST_NOT; v->why = S.why; return; }
    if (xrr_brw_keys && !xrr_brw_keys()) ls_let_go(S.press);
    if (!S.press || ls_held != S.press) { if (S.press) S.why = 0; return; }
    if (!ls_is_hold(S.press)) { v->state = ST_OPENS; return; }
    if (S.why) { ls_let_go(S.press); S.press = 0; v->state = ST_NOT; v->why = S.why; return; }
    uint32_t at = S.from + (now > S.t0 ? (uint32_t)(now - S.t0) : 0);
    if (ls_turns) { S.from = at = ls_place_step(&S.p, at, ls_turns); S.t0 = now + 150; ls_turns = 0; }
    v->at = at < v->ms ? at : v->ms;
    v->state = g_case == 10 ? ST_WAITS : now < S.t0 ? ST_OPENS : at >= v->ms ? ST_END : ST_SOUNDS;
}
void ls_run_told(void) { S.why = 0; }
EXPORT(studio_listen) void studio_listen(int which) { g_case = which; }
