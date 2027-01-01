/* fade_host.c -- ExtendRR Studio: Automix's own volume and bass on a deck (source/src/mods/automix/fade.h), and channel 1 lent to deck 3 (hold.h). On the unit fade.c
 * works on the finished samples of a channel; Studio plays no sound, so here only the way from one level to the next runs.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include <stdint.h>
#include "player.h"
#include "../../source/src/core/xrr.h"
#include "../../source/src/mods/automix/fade.h"
#include "../../source/src/mods/automix/hold.h"

static struct way { float from, to; long at; int ms; } g_way[2][4] = { [0 ... 1] = { [0 ... 3] = { 1, 1, 0, 0 } } };       /* volume, bass, mids, highs */
static float now(const struct way *w)
{
    long gone = xrr_now_ms() - w->at;
    return gone >= w->ms || w->ms <= 0 ? w->to : w->from + (w->to - w->from) * (float)gone / (float)w->ms;
}
static void aim(struct way *w, float to, int ms) { if (w->to != to) *w = (struct way){ now(w), to, xrr_now_ms(), ms < 20 ? 20 : ms }; }
int xrr_fade_init(void) { return 0; }
void xrr_fade_set(int d, float volume, float bass, int ms) { if (d == 0 || d == 1) { aim(&g_way[d][0], volume, ms); aim(&g_way[d][1], bass, ms); } }
void xrr_fade_tone(int d, float mid, float high, int ms) { if (d == 0 || d == 1) { aim(&g_way[d][2], mid, ms); aim(&g_way[d][3], high, ms); } }
void xrr_fade_tones(int d, float *mid, float *high) { *mid = d == 0 || d == 1 ? now(&g_way[d][2]) : 1; *high = d == 0 || d == 1 ? now(&g_way[d][3]) : 1; }
int xrr_fade_echoes(void) { return 1; }
void xrr_fade_echo(int d, int what, int us, float level) { (void)d; (void)what; (void)us; (void)level; }         /* a tail without a sound */
void xrr_fade_free(int d, int ms) { xrr_fade_set(d, 1, 1, ms); xrr_fade_tone(d, 1, 1, ms); }
int xrr_fade_heard(int d, float *volume, float *bass)
{
    float v = d == 0 || d == 1 ? now(&g_way[d][0]) : 1, b = d == 0 || d == 1 ? now(&g_way[d][1]) : 1;
    if (volume) *volume = v;
    if (bass) *bass = b;
    return v == 1 && b == 1;
}
unsigned xrr_fade_lost(void) { return 0; }

/* The channel of a side while its hands are on deck 3 or 4: hold_core.h as on the unit, over the five values of the drawn player (player_fx.c). hold.c
 * itself reads the player's code, which is not here */
static hold_ctl g_c[2][HOLD_N] = { [0 ... 1] = { [0 ... HOLD_N - 1] = { HOLD_PASS, HOLD_UNSEEN, 0, 0 } } };
#define EACH(d) if ((d) == 0 || (d) == 1) for (int c = 0; c < HOLD_N; c++)
static int there(int d, int c) { return (d == 0 || d == 1) && c >= 0 && c < HOLD_N; }
int sim_hold_keeps(int d, int c, float v) { return !hold_event(&g_c[d][c], v); }
void sim_hold_run(long now)
{
    static long was; int n = (int)((now - was) * 441 / 10); float to; was = now;
    for (int d = 0; d < 2; d++) EACH(d) if (H_GET(g_c[d][c].state) == HOLD_BACK && hold_tick(&g_c[d][c], sim_strip(d, c, 0), n, &to)) sim_strip(d, c, &to);
}
int xrr_hold_init(void) { return 0; }
int xrr_hold_these(int d, int controls) { if (!there(d, 0) || !xrr_cfg_on("mods", 1)) return -1; EACH(d) if (controls >> c & 1) hold_start(&g_c[d][c], sim_strip(d, c, 0)); return 0; }
int xrr_hold_deck(int d) { return xrr_hold_these(d, (1 << HOLD_N) - 1); }
void xrr_hold_free(int d) { EACH(d) hold_release(&g_c[d][c], sim_strip(d, c, 0)); }
void xrr_hold_drop(int d) { EACH(d) hold_drop(&g_c[d][c]); }
void xrr_hold_ease(int d) { EACH(d) hold_ease(&g_c[d][c], sim_strip(d, c, 0)); }
void xrr_hold_alive(void) { if (!xrr_cfg_on("mods", 1)) { xrr_hold_ease(0); xrr_hold_ease(1); } }
int xrr_hold_state(int d, int c) { return there(d, c) ? (int)H_GET(g_c[d][c].state) : HOLD_PASS; }
float xrr_hold_value(int d, int c) { return there(d, c) ? sim_strip(d, c, 0) : -1; }
float xrr_hold_hand(int d, int c) { unsigned h = there(d, c) ? H_GET(g_c[d][c].hand) : HOLD_UNSEEN; return h == HOLD_UNSEEN ? xrr_hold_value(d, c) : hold_val(h); }
unsigned xrr_hold_lost(void) { return 0; }
