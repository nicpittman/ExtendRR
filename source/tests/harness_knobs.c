/* harness_knobs.c -- ExtendRR bench: harness mode `knobs`. The AUX knob goes from PARAMETER to STOCK and back,
 * the mic EQ knobs from the FX EQ to the riser and back, while the player runs, by the settings as the MODS menu writes them.
 * Included by harness.c just before main(), after harness_riser.c and harness_pickup.c, whose stubs it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int kn_same(void) { int e; rs_run(4, &e, NULL); return e; }

static int knobs_mode(uint32_t *mi)
{
    int ex, gone; double r;
    slip_engine();
    riser_stubs();
    g_aux_att = 0; g_aux_trim = 0.0f; rs_mic = 0; rs_sel = 5;
    SETCFG("rrfx = on\nslip = on\nbrowse = off\nparameter = on\nfxeq = on\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(700000);
    MCHECK(LIVELOG("RISER_READY .*off now") && kn_same(), "K1 riser ready but off: the master blocks bit-exact");
    ((int (*)(uint32_t, uint32_t))(uintptr_t)W32(0x47795c))(0, 0);   /* MIC OFF: the bench has no engine to ask at the start */
    knob_aux(mi, 0.5f); knob_aux(mi, 0.0f); knob_mic_high(0.5f); usleep(350000); knob_mic_high(1.0f);
    MCHECK(g_sp_v[0] == 0.0f && LIVELOG("FXEQ knob: .*high \\+6") && kn_same(), "K2 today's use: AUX is PARAMETER, mic EQ HI the FX EQ; the master blocks still bit-exact");

    knob_key(0x4103, 1, 0, 0); knob_key(0x4408, 0, 5, 1023); knob_key(0x4408, 0, 5, 800); knob_key(0x4103, 1, 2, 0);
    knob_aux(mi, 0.8f); knob_aux(mi, 0.6f);
    MCHECK(g_sp_v[0] == 0.0f && LIVELOG("SLIP_BRAKE"), "K5 SHIFT + AUX sets the brake time: PARAMETER stays, also when the knob is turned without SHIFT from its new place");
    knob_aux(mi, 0.01f); knob_aux(mi, 0.25f);
    MCHECK(g_sp_v[0] > 0.2f && g_sp_v[0] < 0.3f, "K6 the knob came by its old place: it is PARAMETER again");
    float was = g_sp_v[0]; SETKEY("mods", "off"); gone = g_sp_v[0] == 0.5f && kn_same(); SETKEY("mods", "on");
    MCHECK(gone && g_sp_v[0] == was, "K7 All mods off: PARAMETER neutral; on again, knob not touched: as before");
    SETKEY("parameter", "off"); knob_aux(mi, 0.5f); knob_aux(mi, 0.2f);
    MCHECK(g_sp_v[0] == 0.5f && kn_same(), "K8 AUX knob to STOCK: it does nothing of ours");
    SETKEY("parameter", "on"); knob_aux(mi, 0.3f); gone = g_sp_v[0] == 0.5f; knob_aux(mi, 0.5f); knob_aux(mi, 1.0f);
    MCHECK(gone && g_sp_v[0] == 1.0f && kn_same(), "K9 back to COLOR FX: neutral until the knob has been in the centre, then it is PARAMETER");
    SETKEY("parameter", "off");

    SETKEY("riser", "on"); rs_run(20, &ex, NULL); knob_mic_high(0.9f); rs_run(20, &gone, NULL);
    MCHECK(ex && gone && LIVELOG("FXEQ riser = on: .*high \\+0\\.0"), "K12 mic EQ knobs to RISER with EQ HI up: FX EQ flat, no noise until the knob has been in the centre");
    knob_mic(0x477968, 1.0f);      /* the other one: its volume */
    knob_mic_high(0.5f); rs_run(1, NULL, NULL); knob_mic_high(1.0f); r = rs_run(200, NULL, NULL);
    MCHECK(r > -24, "K13 been there: the wash");
    SETKEY("mods", "off"); rs_run(2, NULL, NULL); rs_run(20, &ex, NULL); SETKEY("mods", "on"); rs_run(60, &gone, NULL);
    MCHECK(ex && gone, "K14 All mods off while it sounds: gone, bit-exact; on again with the knob up: nothing, noise does not come back by itself");
    knob_mic_high(0.5f); rs_run(1, NULL, NULL); knob_mic_high(1.0f); r = rs_run(200, NULL, NULL);
    SETKEY("riser", "off"); rs_run(2, NULL, NULL); rs_run(20, &ex, NULL);
    MCHECK(r > -24 && ex && LIVELOG("FXEQ fxeq = on: .*high \\+0\\.0 dB, waiting"), "K15 back to FX EQ while it sounds: gone, and FX EQ flat until the knob has been in the centre");

    /* the same from the MODS menu: Effects > EQ and knobs: AUX knob is on STOCK, Mic EQ knobs on FX EQ */
    int row = mk_choose("EQ and knobs", "AUX knob", 1); usleep(400000); knob_aux(mi, 0.5f); knob_aux(mi, 1.0f);
    MCHECK(row && !strcmp(mr.val, "COLOR FX") && g_sp_v[0] == 1.0f && kn_same(), "K16 MODS menu, AUX knob to COLOR FX: it is PARAMETER");
    row = mk_choose("EQ and knobs", "AUX knob", -1); usleep(400000); int back = g_sp_v[0] == 0.5f; knob_aux(mi, 0.5f); knob_aux(mi, 0.2f);
    MCHECK(row && !strcmp(mr.val, "STOCK") && back && g_sp_v[0] == 0.5f, "K17 ... to STOCK: PARAMETER neutral, and it stays so");
    row = mk_choose("EQ and knobs", "Mic EQ knobs", 1); usleep(400000); knob_mic_high(0.5f); rs_run(1, NULL, NULL); knob_mic_high(1.0f); r = rs_run(200, NULL, NULL);
    MCHECK(row && !strcmp(mr.val, "RISER") && r > -24, "K18 Mic EQ knobs to RISER: the wash");
    row = mk_choose("EQ and knobs", "Mic EQ knobs", -2); usleep(400000); rs_run(2, NULL, NULL); knob_mic_high(0.5f); knob_mic_high(1.0f); rs_run(60, &ex, NULL);
    MCHECK(row && !strcmp(mr.val, "STOCK") && ex && LIVELOG("FXEQ off: .*high \\+0\\.0"), "K19 ... to STOCK: nothing of ours on these knobs");
    MCHECK(LIVELOG("CORE_READY"), "M4 core ready");
    system("grep -E 'PARAM_(LIVE|PICKUP)|FXEQ |RISER_ARM' /dev/shm/extendrr/extendrr.log | cut -c1-200 | head -40");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
