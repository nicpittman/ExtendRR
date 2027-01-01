/* harness_reverbrest.c -- ExtendRR bench: the Beat FX REVERB rests once it has rung out (src/mods/rest/reverb_rest.c), modes
 * `reverbrest` and `reverbrest_refused`. Uses harness_riser.c's stand-ins, included before it.
 *
 * The library as it is built, through the real hook on the effect's execute. The Reverb is a stand-in that loses a tenth a block; that
 * the player's own one sounds the same was compared with its own code, away from here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static uint32_t rv_obj[0x218 / 4], rv_ramp[3][10]; static float rv_line[7][2 * 64], rv_hall, rv_in[2 * 64], rv_out[2 * 64]; static volatile int rv_calls;
static void rv_exec(void *o, const float *in, float *out, int n)
{
    (void)in; rv_calls++;
    if (((uint8_t *)o)[0x38]) rv_hall = 0.25f;
    for (int i = 0; i < 2 * n; i++) { out[i] = rv_hall; for (int l = 0; l < 7; l++) rv_line[l][i] = rv_hall; }
    if (rv_hall > 1e-36f) rv_hall *= 0.9f;
}
static int rv_block(int on)                      /* one block through operateBeatEffect; 1 = the song came out exactly as it went in */
{
    ((uint8_t *)rv_obj)[0x38] = (uint8_t)on; rv_obj[0x200 / 4] = on ? 0x3f800000u : 0;
    for (int i = 0; i < 128; i++) rv_in[i] = 0.4f * (float)sin(i * 0.02);
    memcpy(rv_out, rv_in, sizeof rv_in); ((void (*)(void *, float *, int, int))(uintptr_t)0x6b59c)(rs_mgr, rv_out, 64, 0);
    return !memcmp(rv_out, rv_in, sizeof rv_in);
}
static int rv_rings(void) { for (int b = 1; b < 4000; b++) { int c = rv_calls; rv_block(0); if (rv_calls == c) return b; } return 0; }      /* the first block it is left out in */
static void rv_code(int refused)
{
    static const uint32_t W[][2] = { { 0x6a994, 0xe3a00f86 }, { 0x6a9a0, 0xeb000db9 }, { 0x6e154, 0xe3a00028 }, { 0x6d9e4, 0xe5903050 }, { 0x6da78, 0xe5902054 }, { 0x6daa0, 0xe5903058 },
        { 0x6ee38, 0xedd57a81 }, { 0x6ee4c, 0xed95ca80 }, { 0x6f2c0, 0xe59a10c4 }, { 0x6f30c, 0xeb001a65 }, { 0x6f310, 0xe59a10c8 }, { 0x6f360, 0xe59a10dc },
        { 0x6f3a8, 0xe59a3058 }, { 0x6f3b8, 0xe5952054 }, { 0x6f3c8, 0xe5d51038 }, { 0x6f404, 0xedc90b00 }, { 0x6ec94, 0xe5d00214 } };
    static const uint32_t PAGES[] = { 0x6a000, 0x6d000, 0x6e000, 0x6f000 };
    for (unsigned i = 0; i < sizeof PAGES / sizeof *PAGES; i++) { unsigned char is; if (mincore((void *)(uintptr_t)PAGES[i], 4096, &is)) map_page(PAGES[i]); }      /* one that is there keeps what it has */
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    if (refused) W32(0x6f3c8) ^= 1;
    stub(0x6ec84, rv_exec);
    rv_obj[0] = 0x3c3fe8 + 8; for (int i = 0; i < 3; i++) rv_obj[0x50 / 4 + i] = (uint32_t)(uintptr_t)rv_ramp[i]; for (int i = 0; i < 7; i++) rv_obj[0xc4 / 4 + i] = (uint32_t)(uintptr_t)rv_line[i];
    rs_mgr[0] = 0; rs_mgr[2] = (uint32_t)(uintptr_t)rv_obj; g_fx_nowrite = 0;
}
static int reverbrest_mode(int refused)
{
    char say[120]; const uint32_t slot = 0x3c3fe8 + 16;
    riser_stubs(); rv_code(refused);
    SETCFG(refused ? "rrfx = on\nbeatx = off\n" : "rrfx = on\nbeatx = off\nreverb_rest = off\n");             /* that one stands at the same place, and by itself */
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1500000);
    if (refused) {
        MCHECK(RLOG("REVERB_REST_REFUSED 0x6f3c8 holds e5d51039, expected e5d51038"), "V1 the player's code is another: refused with the address");
        SETCFG("rrfx = on\nbeatx = off\nreverb_rest = on\n"); usleep(2500000);
        rv_block(1); rv_calls = 0; for (int b = 0; b < 3000; b++) rv_block(0);
        MCHECK(W32(slot) == 0x6ec84 && rv_calls == 3000, "V2 and switched on nothing changes: its place is as it was, every block is calculated");
        goto end;
    }
    rv_block(1); rv_calls = 0; for (int b = 0; b < 3000; b++) rv_block(0);
    MCHECK(W32(slot) == 0x6ec84 && W32(0x6b59c) == 0xe92d45f8 && rv_calls == 3000 && !RLOG("REVERB_REST on"), "V1 OFF: nothing of the player's is changed, and it is calculated for ever");
    SETCFG("rrfx = on\n"); usleep(2500000);
    MCHECK(W32(slot) != 0x6ec84 && RLOG("REVERB_REST on"), "V2 as it comes: ON, live, we stand in its place");
    rv_block(1); int at = rv_rings(); snprintf(say, sizeof say, "V3 OFF: it rings out, and is left out from block %d on", at); MCHECK(at > 690 && at < 1100, say);
    int c = rv_calls, ex = 1; for (int b = 0; b < 2000; b++) ex &= rv_block(0); MCHECK(rv_calls == c && ex, "V4 it stays out, and the song is the song, bit for bit");
    usleep(600000); MCHECK(RLOG("REVERB_REST 1: silent [0-9.]* s after OFF"), "V5 the log says so");
    ex = rv_block(1); MCHECK(rv_calls == c + 1 && !ex && rv_out[0] == rv_in[0] + 0.25f, "V6 ON again: it sounds in that same block");
    at = rv_rings(); usleep(600000); MCHECK(at > 690 && RLOG("REVERB_REST 1: called again. So far [0-9]* s left out"), "V7 and rests again; the log has what was left out");
    c = rv_calls; rv_ramp[2][3] ^= 1; rv_block(0); MCHECK(rv_calls == c + 1, "V8 a word of its LEVEL/DEPTH moves: called in that block"); rv_rings();
    SETCFG("rrfx = on\nreverb_rest = on\nmods = off\n"); usleep(2500000); c = rv_calls; for (int b = 0; b < 50; b++) rv_block(0);
    MCHECK(rv_calls == c + 50 && RLOG("REVERB_REST off"), "V9 all mods off: the player calculates it again");
    SETCFG("rrfx = on\nreverb_rest = on\nmods = on\n"); usleep(2500000); at = rv_rings(); MCHECK(at >= 689 && at < 700, "V10 and on: it rests again, after a whole second");
    SETCFG("rrfx = on\nreverb_rest = off\n"); usleep(2500000); c = rv_calls; for (int b = 0; b < 50; b++) rv_block(0); MCHECK(rv_calls == c + 50, "V11 OFF, live: the player calculates it again");
end:
    MCHECK(RLOG("CORE_READY"), "M4 core ready");
    system("grep -E 'REVERB_REST|BFX_REF' /dev/shm/extendrr/extendrr.log | tail -20 | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
