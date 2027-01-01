/* What the FX page checks (rr108.h), and one silent block for its hook at each pass, with the Beat FX as Studio's panel has it.
 * Studio plays no Beat FX: the block tells the page the channel, the tempo and whether FX is ON. */
void sim_stock_fxpage(void);
void sim_stock_fxpage(void)
{
    static const uint32_t W[][2] = {
        { A_BE_GETBUTTON, BE_GETBUTTON_W0 }, { A_BE_GETBUTTON + 4, BE_GETBUTTON_W1 }, { A_BE_GETBUTTON + 8, FX_BX_LR },
        { A_BE_ISON, BE_ISON_W0 }, { A_BE_ISON + 4, BE_ISON_W1 }, { A_BE_ISON + 8, FX_BX_LR },
        { A_BPMMGR_GET, BPMMGR_GET_W0 }, { A_BPMMGR_GET + 4, BPMMGR_GET_W1 }, { A_BPMMGR_CELLS, BPMMGR_GUARD }, { A_BPMMGR_CELLS + 4, BPMMGR_OBJ },
        { A_BPMMGR_X100 + 8, BPMMGR_X100_W2 }, { A_BPMMGR_X100 + 12, BPMMGR_X100_W3 } };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) POKE(W[i][0], W[i][1]);
    static const struct { uint32_t a, w[4]; } COLOR[] = { CFXTYPE_CODE };
    for (unsigned i = 0; i < sizeof COLOR / sizeof *COLOR; i++) for (int k = 0; k < 4; k++) POKE(COLOR[i].a + 4 * k, COLOR[i].w[k]);
    static const struct { uint32_t a, w[4]; } KNOB[] = { CFXCOLOR_CODE };
    for (unsigned i = 0; i < sizeof KNOB / sizeof *KNOB; i++) for (int k = 0; k < 4 && KNOB[i].w[k]; k++) POKE(KNOB[i].a + 4 * k, KNOB[i].w[k]);
    static const struct { uint32_t a, w[4]; } LIGHT[] = { MXUPD_CODE };
    for (unsigned i = 0; i < sizeof LIGHT / sizeof *LIGHT; i++) for (int k = 0; k < 4; k++) POKE(LIGHT[i].a + 4 * k, LIGHT[i].w[k]);
}
void sim_fxpage_block(int type, int on, int button, int ms, int ch, int deck, int bpm_x100, float level);
void sim_fxpage_block(int type, int on, int button, int ms, int ch, int deck, int bpm_x100, float level)
{
    static uint32_t mgr[64], fx[32];
    static float music[128];
    POKE(BPMMGR_OBJ + BPMMGR_DECK, deck); POKE(BPMMGR_OBJ + BPMMGR_TEMPO, bpm_x100);
    if (!g_ready || g_why) return;
    static const uint32_t VT[9] = { 0, VT_BE_REVERB, VT_BE_TRANS, VT_BE_ROLL, VT_BE_FLANGER, VT_BE_ECHO, VT_BE_DELAY, VT_BE_SPIRAL, VT_BE_PITCH };
    fx[0] = type > 0 && type < 9 ? VT[type] + 8 : 0; fx[1] = 44100; memcpy(&fx[6], &level, 4); fx[7] = (uint32_t)ms;
    fx[14] = !!on; fx[BE_BUTTON / 4] = (uint32_t)button;
    mgr[BEM_OBJ / 4] = (uint32_t)(uintptr_t)fx; mgr[BEM_TYPE_NEXT / 4] = on ? (uint32_t)type : 0;
    memset(music, 0, sizeof music);
    play(mgr, music, 64, ch, ch);
}
