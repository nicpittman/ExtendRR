/* host_fxeq_test.c -- ExtendRR: host test of src/mods/fxeq/fxeq.c (every effect object gets the EQ).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real EQ runs on blocks of a constant level, one stand-in object after the other. See tests/host.h.
 */
#include "host.h"
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
int xrr_mods_on(void) { return 1; }
int xrr_patch_all(const xrr_patch *p, int n) { (void)p; (void)n; return -1; }
int xrr_bfx_install(void) { return -1; }
void xrr_bfx_set_eq(xrr_bfx_eq_fn f) { (void)f; }
int xrr_bfx_dry(float *d, int n) { (void)d; (void)n; return -1; }
#include "../src/mods/fxeq/fxeq.c"

static char t_obj[400];
static float level(int i)                           /* object i plays 100 blocks of 0.1; its level at the end */
{
    static float in[128], out[128]; memset(in, 0, sizeof in);
    for (int b = 0; b < 100; b++) { for (int k = 0; k < 128; k++) out[k] = 0.1f; xrr_fxeq_apply(&t_obj[i], 48000.f, in, out, 64); }
    return out[127];
}

int main(void)
{
    g_on = g_mic_off = 1; g_use = FXEQ;
    xrr_pickup_turn(&g_pick[0], 0.5f, 1); xrr_pickup_turn(&g_pick[0], 1.0f, 1); publish();      /* MIC LOW through its centre, then full up */
    float first = level(0); int n = 1;
    CHECK(first > 0.19f && first < 0.21f, "F14 MIC LOW full up: an effect's low end is 6 dB louder");
    while (n < 400 && level(n) == first) n++;
    printf("     %d effect objects one after the other get the same EQ\n", n);
    CHECK(n >= 160 + 15, "F14 every object that Color FX can make (160) and the player's own 15 get it");
    CHECK(level(0) == first && level(n - 1) == first, "F14 the first and the last still have it");
    CHECK(level(n) == 0.1f, "F14 one too many plays as it is");
    later(20000); fxeq_poll(); later(20000); fxeq_poll();
    CHECK(log_has("entries are taken") == 1, "F14 and that is logged, once");
    /* the hooks refused with riser = on: deck 3's volume must not wait for a riser that cannot sound */
    xrr_mic_knob k; g_knobs = 1; g_use = RISER; CHECK(!xrr_mic_knob_get(1, &k) && k.riser == 1, "F15 riser on, hooks in: the knob is the riser's");
    g_on = 0; CHECK(!xrr_mic_knob_get(1, &k) && k.riser == 0, "F15 riser on, hooks refused: the knob is free for deck 3");
    RESULT();
}
