/* harness_riser.c -- ExtendRR bench: harness modes `riser`, `riser_refused` and `riser_eqlow`
 * (src/mods/riser: a mic EQ knob as a noise wash with its own hall, into the master).
 * Included by harness.c just before main().
 *
 * The stock pieces are stubs: the mic status (getInputChValidStatus, rs_mic: 0 = OFF), the Beat
 * FX select (getBeatEffectSelectChannel, rs_sel) with its stock guard words, the Beat FX
 * execute slots (as in the beatx mode) and operateBeatEffect (s_operate: music * G + the
 * effect's buffer; here the effect writes nothing and G = 1, Beat FX OFF). The mic EQ handlers
 * are the main bench's s_mic in slots 0x477964 (EQ HI) and 0x477968 (EQ LOW).
 *
 * The physical MIC LEVEL pot is analog on the unit (no onEv_Trim, MicChannel TRIM fixed; PR #10),
 * so the riser rides MIC EQ HI (default) or MIC EQ LOW, read through fxeq, which has the hooks of
 * both. `riser` runs with fxeq = on as well: riser wins. The stub of the manager carries the select
 * value of the block, as the player's own does.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef MCHECK
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#endif

static volatile int rs_mic = 0, rs_sel = 5;
static int s_rs_getvalid(void *dj, int ch) { (void)dj; return ch == 2 ? rs_mic : 1; }
static int s_rs_getsel(void *dj) { (void)dj; return rs_sel; }

static uint32_t rs_mgr[64], rs_obj[32];
/* one block of music through operateBeatEffect (n = 512); returns the RMS (dBFS) of what came
 * out minus what went in, and whether the block came out bit-exact */
static double rs_block(float level, int *exact, double *peak)
{
    static float in[2 * 512], out[2 * 512];
    typedef void (*opf)(void *, float *, int, int);
    rs_mgr[0] = (uint32_t)rs_sel;                                    /* whose block this is */
    for (int i = 0; i < 2 * 512; i++) in[i] = level * (float)sin(i * 0.01);
    memcpy(out, in, sizeof in);
    ((opf)(uintptr_t)0x6b59c)(rs_mgr, out, 512, 0);
    double e = 0; int ex = 1; if (peak) *peak = 0;
    for (int i = 0; i < 2 * 512; i++) { double d = (double)out[i] - in[i]; e += d * d; if (out[i] != in[i]) ex = 0;
        if (peak && fabs(d) > *peak) *peak = fabs(d); }
    if (exact) *exact = ex;
    return 10 * log10(e / 1024.0 + 1e-30);
}
static double rs_run(int blocks, int *all_exact, double *peak)
{
    double last = -300, pk = 0, p; int ae = 1, ex;
    for (int b = 0; b < blocks; b++) { last = rs_block(0.0f, &ex, &p); if (!ex) ae = 0; if (p > pk) pk = p; }
    if (all_exact) *all_exact = ae;
    if (peak) *peak = pk;
    return last;
}

static void riser_stubs(void)
{
    map_page(0x4d000);
    stub(0x4d144, s_rs_getvalid);
    stub(0x4a698, s_rs_getsel); W32(0x4a698 + 8) = 0xe5940000u; W32(0x4a698 + 12) = 0xe3500000u;
    static const uint32_t SL[12][2] = { {0x3c3e98,0x6d2d0},{0x3c3fe8,0x6ec84},{0x3c5110,0x70360},{0x3c51f0,0x712c8},{0x3c53b8,0x7197c},
        {0x3ca830,0x98474},{0x3ca8f8,0x98f80},{0x3ca9a0,0x99c00},{0x3d29c0,0x9d05c},{0x3d2ad0,0x9ea10},{0x3d2b70,0x9f5b4},{0x3d3058,0xa0c04} };
    for (int i = 0; i < 12; i++) { stub(SL[i][1], s_fx_exec); W32(SL[i][0] + 16) = SL[i][1]; W32(SL[i][0] + 24) = 0x6bf18; }
    { uint32_t *o = (uint32_t *)0x6b59c; o[0] = 0xe92d45f8; o[1] = 0xe1a06001; o[2] = 0xe8bd45f8; o[3] = 0xe51ff004; o[4] = (uint32_t)(uintptr_t)s_operate;
      __builtin___clear_cache((char *)o, (char *)(o + 5)); }
    rs_obj[0] = 0x3ca8f8 + 8; rs_obj[1] = 44100;                     /* the current Beat FX: Echo */
    rs_mgr[2] = (uint32_t)(uintptr_t)rs_obj;
    { float g = 1.f; memcpy(&rs_mgr[136/4], &g, 4); memcpy(&rs_mgr[128/4], &g, 4); ((uint8_t *)rs_mgr)[156] = 1; }   /* Beat FX OFF: G = 1 */
    g_fx_nowrite = 1; memset(g_mbuf, 0, sizeof g_mbuf);              /* the effect adds nothing */
}

static int riser_mode(const char *mode)
{
    typedef int (*micf)(void *, uint32_t);
    #define RLOG(t) (system("grep -q '" t "' /dev/shm/extendrr/extendrr.log") == 0)
    /* the riser's chosen mic EQ knob (EQ HI by default, EQ LOW with riser_knob = lo), driven the
     * way the panel does: the onEv_EqHi / onEv_EqLow event with the value as float bits. */
    uint32_t rs_slot = !strcmp(mode, "riser_eqlow") ? 0x477968u : 0x477964u;      /* EQ LOW : EQ HI */
    uint32_t rs_orig = !strcmp(mode, "riser_eqlow") ? 0x2c4f5cu : 0x2c4e6cu;      /* its stock handler */
    #define RKNOB(v) do { float f_ = (v); uint32_t u_; memcpy(&u_, &f_, 4); ((micf)(uintptr_t)W32(rs_slot))(0, u_); } while (0)
    #define RVOL(v) do { float f_ = (v); uint32_t u_; memcpy(&u_, &f_, 4); ((micf)(uintptr_t)W32(rs_slot ^ 0x477964u ^ 0x477968u))(0, u_); } while (0)      /* the other knob: its volume */
    riser_stubs();
    int ex; double pk, r;

    if (!strcmp(mode, "riser_refused")) {
        W32(0x4a698 + 8) = 0xe5940004u;                              /* getBeatEffectSelectChannel is another one */
        SETCFG("rrfx = on\nfxeq = on\nriser = on\n");
        if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
        usleep(400000);
        ((micf)(uintptr_t)W32(0x47795cu))(0, 0); RKNOB(0.5f); usleep(350000); RKNOB(1.0f);
        MCHECK(RLOG("RISER_REFUSED getBeatEffectSelectChannel not stock") && RLOG("MODULE riser REFUSED"), "Q1 the player's select is another one: riser refused");
        MCHECK(W32(0x477964) != 0x2c4e6c && RLOG("MODULE fxeq ON") && RLOG("FXEQ knob: mic OFF (knobs = FX EQ) .*high +6"), "Q2 FX EQ has the mic EQ knobs instead");
        rs_run(20, &ex, NULL);
        MCHECK(ex, "Q3 the master blocks stay bit-exact");
        MCHECK(RLOG("CORE_READY"), "M4 core ready");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
        return fails ? 1 : 0;
    }

    const char *KN = !strcmp(mode, "riser_eqlow") ? "MIC EQ LOW" : "MIC EQ HI";
    rs_mic = 0; rs_sel = 5;                                          /* MIC OFF, Beat FX on the master */
    if (!strcmp(mode, "riser_eqlow")) SETCFG("rrfx = on\nriser = on\nriser_knob = lo\n");
    else                              SETCFG("rrfx = on\nfxeq = on\nriser = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(500000);
    MCHECK(W32(rs_slot) != rs_orig && RLOG("RISER_READY") && RLOG("MODULE riser ON"),
           "S1 the mic EQ knob is hooked, riser on");
    ((micf)(uintptr_t)W32(0x47795cu))(0, 0);                          /* the mic switch is OFF: the bench has no engine to ask at the start */
    if (!strcmp(mode, "riser")) MCHECK(RLOG("FXEQ_BOTH .*riser has them") && RLOG("knobs = RISER, FX EQ flat"), "S1b both settings on: riser has the knobs, the log says so");
    rs_run(20, &ex, NULL);
    MCHECK(ex, "S2 loaded, knob never moved: master blocks bit-exact");
    int mc = g_mic_calls; RKNOB(0.7f);
    rs_run(20, &ex, NULL);
    MCHECK(ex && g_mic_calls == mc + 1, "S3 knob moved to 0.7 before its centre: nothing (pickup), stock handler ran");
    RKNOB(0.0f);
    rs_run(20, &ex, NULL);
    MCHECK(ex, "S4 knob fully left: picked up, still bit-exact (riser idle)");
    for (float v = 0.0f; v < 0.52f; v += 0.05f) { RKNOB(v); rs_run(4, &ex, NULL); if (!ex) break; }
    MCHECK(ex, "S4b everything up to the centre is silent, bit-exact");
    RVOL(1.0f); RKNOB(1.0f);
    r = rs_run(400, &ex, &pk);
    printf("INFO riser full on the master: RMS %.1f dBFS, peak %.1f dBFS\n", r, 20 * log10(pk));
    MCHECK(!ex && r > -24 && r < -9, "S5 knob full: a wash in the master (RMS -24..-9 dBFS)");
    MCHECK(20 * log10(pk) <= -5.99, "S6 its peak within the -6 dBFS ceiling");
    { double full = 0, half_ = 0; for (int i = 0; i < 40; i++) full += rs_run(1, NULL, NULL); RVOL(0.5f); rs_run(2, NULL, NULL); for (int i = 0; i < 40; i++) half_ += rs_run(1, NULL, NULL);
      printf("INFO volume knob at the centre: %.1f dB\n", (half_ - full) / 40); MCHECK((half_ - full) / 40 > -7.5 && (half_ - full) / 40 < -4.5, "S6b the other knob is its volume: 6 dB less at the centre");
      RVOL(0.0f); rs_run(1, NULL, NULL); rs_run(40, &ex, NULL); MCHECK(ex, "S6c fully left: silent, the music bit-exact"); RVOL(1.0f); r = rs_run(40, &ex, &pk); MCHECK(!ex && r > -24 && 20 * log10(pk) <= -5.99, "S6d and up again, within its ceiling"); }
    RKNOB(0.5f);
    r = rs_run(8, NULL, NULL);
    MCHECK(r > -60, "S7 knob back to the centre: the hall still rings 93 ms later");
    double r2 = rs_run(900, &ex, NULL);                  /* the full hall: idle after about 8 s */
    rs_run(30, &ex, NULL);
    MCHECK(r2 < -120 && ex, "S8 ... and fades out completely; then bit-exact again");
    RKNOB(1.0f); rs_run(100, NULL, NULL);
    rs_sel = 0;                                                      /* Beat FX switch to a deck, and its block comes at once */
    rs_run(40, &ex, NULL); usleep(400000);
    MCHECK(ex && RLOG("not the master"), "S9 Beat FX switched to a deck channel: from the very next block on nothing lands on the deck");
    rs_sel = 5;
    rs_run(200, &ex, NULL); usleep(400000);
    MCHECK(ex, "S10 back on the master with the knob still up: nothing until it has been in the centre");
    MCHECK(RLOG("RISER_RESET hall cleared (1 so far)"), "S10b the hall was cleared once on the way");
    RKNOB(0.5f); rs_run(1, NULL, NULL); RKNOB(1.0f); r = rs_run(200, &ex, NULL);
    MCHECK(!ex && r > -24, "S10c picked up: the wash again, from a clean hall");
    rs_mic = 1;                                                      /* MIC ON */
    rs_run(2, NULL, NULL); rs_run(40, &ex, NULL); usleep(400000);
    MCHECK(ex && RLOG("mic 1 (on)"), "S11 MIC on: faded out within 23 ms, then bit-exact");
    rs_mic = 0; usleep(400000);                                      /* MIC OFF again, knob still at full */
    rs_run(40, &ex, NULL);
    MCHECK(ex && RLOG("waiting for the knob at the centre"), "S12 MIC OFF again with the knob up: pickup, no surprise noise");
    RKNOB(0.5f); rs_run(1, NULL, NULL); RKNOB(0.7f);
    r = rs_run(200, &ex, NULL);
    MCHECK(!ex && r < -15, "S13 picked up again, knob 0.7: a quieter wash");
    { int c = g_mic_calls; uint32_t bad = 0x7fc00000u;                /* NaN */
      ((micf)(uintptr_t)W32(rs_slot))(0, bad); usleep(400000);
      MCHECK(g_mic_calls == c + 1 && RLOG("RISER_ODD 1 knob values outside 0..1 ignored"), "S14 an odd knob value: stock ran, ignored, logged"); }
    for (int i = 0; i < 200; i++) { RKNOB(0.003f * i); usleep(3000); }
    usleep(1300000);
    MCHECK(system("test $(grep -c RISER_KNOB /dev/shm/extendrr/extendrr.log) -le 8") == 0, "S15 200 knob events: rate-limited knob lines");
    (void)KN;
    RKNOB(0.0f); rs_run(10, NULL, NULL);
    MCHECK(RLOG("CORE_READY"), "M4 core ready");
    system("grep -E 'RISER' /dev/shm/extendrr/extendrr.log | head -30");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
