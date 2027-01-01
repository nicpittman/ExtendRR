/* demo_test.c -- ExtendRR: demo mode's whole tour, drawn on a computer with the memory checker on.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   sh tests/demo_test.sh <XZ headers>
 * VJ View's scenes get no song here (visual_test.c has theirs). Every scene for as long as it stands, with the made-up songs and with two decks that play; then back and forth at random.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/core/xrr.h"
#include "../src/mods/colorfx/colorfx.h"
#include "../src/ask/visual_draw.h"
#include "../src/mods/menu/filled.h"
#include "../src/mods/demo/demo_int.h"

/* ---- the rest of ExtendRR: everything runs, no setting is set, no player ---- */
void xrr_log(const char *f, ...) { (void)f; }
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; if (n) *o = 0; return 0; }
int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
void *xrr_dj(void) { return NULL; }                       /* no player */
int live_clips(void) { return 0; }                        /* menu/live.c: no films */
int xrr_cfg_set(const char *k, const char *v) { (void)k; (void)v; return 0; }
int xrr_mods_on(void) { return 1; }
int xrr_leds_install(void) { return -1; }                    /* no player: no lights */
void xrr_led_around(void (*fn)(void *, int)) { (void)fn; }
int xrr_module_count(void) { return 0; }
int xrr_module_loaded(int i) { (void)i; return 1; }
const char *xrr_module_state(int i, int *s) { (void)i; *s = 0; return NULL; }
int xrr_module_switch(const char *n, int *on) { (void)n; if (on) *on = 1; return 0; }
int xrr_cfx_bank_fx(int b, const char *fx[XRR_CFX_BUTTONS]) { (void)b; (void)fx; return -1; }
int xrr_cfx_info(int *b, int *n, int *on) { (void)b; (void)n; (void)on; return -1; }
int xrr_cfx_set_bank(int b) { (void)b; return -1; }
int xrr_cfx_choices(void) { return 0; }
const char *xrr_cfx_choice(int i, int show) { (void)i; (void)show; return NULL; }
int xrr_cfx_mine_set(int k, int i) { (void)k; (void)i; return -1; }
int xrr_rrfx_info(int *type, int *on) { (void)type; (void)on; return -1; }
const char *xrr_radio_help(int r) { (void)r; return NULL; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
uint16_t fx_full_px[800 * 480]; void fx_full_page(void) {}       /* fx_full.c needs the player: not here */
const menu_page *filled(int p) { (void)p; return NULL; }
/* live.c's: the rows that show what the player itself says */
int live_choices(int l) { (void)l; return 0; }
int live_now(int l) { (void)l; return -1; }
const char *live_help(int l) { (void)l; return NULL; }
int live_apply(int l, int k) { (void)l; (void)k; return -1; }
int live_bank(int l, int k, struct menu_bank *o) { (void)l; (void)k; (void)o; return 0; }
long xrr_now_ms(void) { return 0; }
void live_text(int l, int k, char *o, size_t n) { (void)l; (void)k; if (n) *o = 0; }
/* visual.c's: the moment and the levels are enough for a picture */
void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue cue[2][VIS_MAX_CUES]) { (void)s; (void)v; (void)cue; }

static int g_fail, g_n;
#define CHECK(c, ...) do { g_n++; if (!(c)) g_fail++; printf("%s ", (c) ? "PASS" : "FAIL"); printf(__VA_ARGS__); puts(""); } while (0)

static struct dm_show *g_d;
static struct cdjv_state g_real;
static struct dm_song g_song;
static unsigned g_dice = 7;
static int dice(int n) { g_dice = g_dice * 1103515245u + 12345; return (int)((g_dice >> 8) % (unsigned)n); }
static int colours(const uint16_t *p)                       /* how many different ones, up to 9: an empty picture has one */
{
    uint16_t c[9]; int n = 0;
    for (int i = 0; i < DM_W * DM_H && n < 9; i += 7) { int k = 0; while (k < n && c[k] != p[i]) k++; if (k == n) c[n++] = p[i]; }
    return n;
}
static int tour(int real, int step, int *empty)             /* once around; the scenes that were seen */
{
    long now = 1000; int seen = 0, at = -1, rc = 0, pics = 0;
    dm_show_start(g_d, now);
    while (pics++ < 900000 / step) {                          /* a limit only: the tour itself is about 7 minutes, longer with each row of the menu */
        memset(&g_real, 0, sizeof g_real); if (real) dm_song_at(&g_song, &g_real, (uint32_t)now, 0);
        rc = dm_show_draw(g_d, &g_real, now);
        if (rc || (seen > 1 && g_d->at < at)) break;                  /* it starts again */
        if (g_d->at != at) { at = g_d->at; seen++; }
        if (now - g_d->since > 1000 && colours(g_d->out) < 3) { if (!*empty) printf("     scene %d has nothing in it\n", at); ++*empty; }
        now += step;
    }
    dm_show_end(g_d); printf("     once around: %ld s\n", now / 1000);
    return rc ? -1 : seen;
}

int main(void)
{
    g_d = calloc(1, sizeof *g_d); dm_song_make(&g_song);
    if (!g_d) return 1;
    int all = 0; for (int i = 0; i < DM_SCENES; i++) all += dm_scene_ms(i) != 0;
    int empty = 0, a = tour(0, 40, &empty), b = tour(1, 90, &empty);
    CHECK(all > 20, "T1 %d of %d scenes are in this build", all, DM_SCENES);
    CHECK(a == all, "T2 with the made-up songs: %d scenes came, then the first again", a);
    CHECK(b == all, "T3 with two decks that play: %d", b);
    CHECK(!empty, "T4 no scene is empty (%d pictures were)", empty);
    long now = 5000; int bad = 0;
    dm_show_start(g_d, now);
    for (int i = 0; i < 2500; i++) {
        if (!dice(6)) dm_show_go(g_d, dice(9) - 4, now);
        now += dice(20) ? 1 + dice(120) : dice(9000);        /* the player was busy for a while */
        memset(&g_real, 0, sizeof g_real); if (dice(3)) dm_song_at(&g_song, &g_real, (uint32_t)now, 0);
        int rc = dm_show_draw(g_d, &g_real, now);
        if (rc || g_d->at < 0 || g_d->at >= DM_SCENES) bad++;
        if (!dice(300)) { dm_show_end(g_d); dm_show_start(g_d, now); }
        dm_show_row(g_d);
    }
    dm_show_end(g_d); dm_show_end(g_d);
    CHECK(!bad, "T5 2500 pictures with the knob turned at random, over both ends, and started again in between");
    free(g_d);
    printf("RESULT %s (%d checks, %d failures)\n", g_fail ? "FAIL" : "ALL_PASS", g_n, g_fail);
    return g_fail != 0;
}
