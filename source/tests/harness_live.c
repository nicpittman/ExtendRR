/* harness_live.c -- ExtendRR bench: settings changed while the player runs. Each harness mode of
 * a module that can be paused ends with one of these: off = exactly the player's, on = ours again.
 * Included by harness.c before the modes that use it; kept apart so harness.c stays under the 256 KB
 * source-file limit of tools/check_no_secrets.sh.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define LIVELOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define LIVECOUNT(pat) ({ int n_ = 0; FILE *l_ = popen("grep -c -E -- '" pat "' /dev/shm/extendrr/extendrr.log", "r"); \
    if (l_) { if (fscanf(l_, "%d", &n_) != 1) n_ = 0; pclose(l_); } n_; })
#ifndef MCHECK
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#endif

/* One line of the settings file replaced (or added), the rest kept; then long enough for the poll
 * thread to see it (250 ms) and, for stems, to take its three steps */
static void SETKEY(const char *key, const char *val)
{
    static char was[2048], now[2048];
    FILE *f = fopen("/dev/shm/extendrr/config", "r");
    size_t n = f ? fread(was, 1, sizeof was - 1, f) : 0, kl = strlen(key), o = 0;
    if (f) fclose(f);
    was[n] = 0;
    for (char *l = strtok(was, "\n"); l; l = strtok(NULL, "\n"))
        if (strncmp(l, key, kl) || (l[kl] != ' ' && l[kl] != '=')) o += (size_t)snprintf(now + o, sizeof now - o, "%s\n", l);
    snprintf(now + o, sizeof now - o, "%s = %s\n", key, val);
    SETCFG(now);
    usleep(900000);
}

/* a key straight through the patched onKey slot */
static void live_key(unsigned id, unsigned ch, unsigned op, int32_t d)
{
    static uint8_t kb[40];
    memset(kb, 0, sizeof kb); kb[8] = id & 0xff; kb[9] = (uint8_t)(id >> 8); kb[10] = (uint8_t)ch; kb[11] = (uint8_t)op;
    memcpy(kb + 12, &d, 4);
    ((int (*)(void *, void *))(uintptr_t)W32(0x4771d4))((void *)0x1234, kb);
}

static int live_fxtime(uint32_t *mi)
{
    int fails = 0;
    mi[60 / 4] = 1;                                                  /* Echo: a time in ms */
    SETKEY("fxtime", "off");
    int c = g_onkey_calls, set = g_ft_set;
    live_key(0x4103, 1, 0, 0); live_key(0x448e, 0, 5, 300); live_key(0x448e, 0, 5, 700); live_key(0x4103, 1, 2, 0);
    MCHECK(LIVELOG("MODULE fxtime PAUSED") && g_onkey_calls == c + 4 && g_ft_set == set,
           "T12 fxtime = off while running: SHIFT + LEVEL/DEPTH reaches the player, no time change");
    SETKEY("fxtime", "on");
    c = g_onkey_calls;
    live_key(0x4103, 1, 0, 0); live_key(0x448e, 0, 5, 600); live_key(0x448e, 0, 5, 500); live_key(0x4103, 1, 2, 0);
    MCHECK(LIVELOG("MODULE fxtime ON again") && g_onkey_calls == c + 2 && g_ft_set > set, "T13 on again: SHIFT + LEVEL/DEPTH sets the time and is kept");
    live_key(0x4207, 0, 0, 0); live_key(0x4207, 0, 2, 0);            /* close the menu: the readout may show again */
    SETKEY("menu_style", "professional");
    live_key(0x4103, 1, 0, 0); live_key(0x448e, 0, 5, 560); usleep(200000);
    struct stat st;
    MCHECK(LIVELOG("MENU_STYLE professional") && stat("/dev/shm/extendrr/ro.raw", &st) == 0 && st.st_size == 104 * 28 * 2,
           "T14 menu_style = professional while running: the readout is drawn at its old size (104 x 28)");
    live_key(0x4103, 1, 2, 0);
    return fails;
}

static int live_jump(void)
{
    int fails = 0;
    SC_MODE(0) = 4; JB_PAGE(0) = 1;
    live_key(0x4114, 1, 0, 0); live_key(0x4114, 1, 2, 0);
    int on3 = LIVECOUNT("JUMP deck 1 page 3 on"), s = jb_stock;
    SETKEY("jump", "off");
    live_key(0x4117, 1, 0, 0); live_key(0x4117, 1, 2, 0);
    MCHECK(LIVELOG("MODULE jump PAUSED") && LIVELOG("JUMP deck 1 page 3 off \\(jump = off\\)") && jb_stock == s + 1 && jb_n == -4,
           "J19 jump = off with page 3 open: the page closes and the pads are the player's page 2 again");
    int k = g_onkey_calls;
    live_key(0x4114, 1, 0, 0); live_key(0x4114, 1, 2, 0);
    MCHECK(g_onkey_calls == k + 2 && JB_PAGE(0) == 0 && LIVECOUNT("JUMP deck 1 page 3 on") == on3, "J20 off: BEAT JUMP on page 2 is the player's (page 1), no page 3");
    SETKEY("jump", "on");
    JB_PAGE(0) = 1; k = g_onkey_calls;
    live_key(0x4114, 1, 0, 0); live_key(0x4114, 1, 2, 0); live_key(0x4117, 1, 0, 0); live_key(0x4117, 1, 2, 0);
    MCHECK(LIVELOG("MODULE jump ON again") && g_onkey_calls == k && jb_n == -16, "J21 on again: page 3 opens, pad 1 = -16");
    return fails;
}

static int live_rev(int d)                       /* SHIFT + DELETE of that deck, once: 10 * reverse while it is down + reverse after it */
{
    live_key(0x4103, (unsigned)d, 0, 0); live_key(0x4124, (unsigned)d, 0, 0); int down = g_frev[d - 1] != 0;
    live_key(0x4124, (unsigned)d, 2, 0); live_key(0x4103, (unsigned)d, 2, 0);
    return 10 * down + (g_frev[d - 1] != 0);
}
static int live_slip(void)
{
    int fails = 0, c;
    live_key(0x4103, 1, 0, 0); live_key(0x4125, 1, 0, 0); live_key(0x4125, 1, 2, 0);   /* SLIP on */
    live_key(0x4124, 1, 0, 0);                                        /* SHIFT + DELETE down and held: reverse */
    int both = g_fslip[0] == 1 && g_frev[0] == 1 && g_fvsa[0] == 255;
    SETKEY("slip", "off");
    MCHECK(both && LIVELOG("MODULE slip PAUSED") && g_fslip[0] == 0 && g_frev[0] == 0 && g_fvsa[0] == 0 &&
           LIVELOG("SLIP_CTL deck 1 slip = off: reverse ON -> OFF, slip mode ON -> OFF, brake value 0"),
           "L12 slip = off with SLIP and reverse engaged: both off, the brake value from before ours back");
    c = g_onkey_calls; live_key(0x4124, 1, 2, 0);
    MCHECK(g_onkey_calls == c && g_frev[0] == 0, "L13 the release of the DELETE press we kept stays kept");
    int sets = g_fset_calls, vsa = g_fvsa_calls;
    live_key(0x4125, 1, 0, 0); live_key(0x4125, 1, 2, 0); live_key(0x4124, 1, 0, 0); live_key(0x4124, 1, 2, 0); live_key(0x4408, 0, 5, 500);
    live_key(0x4103, 1, 2, 0);
    MCHECK(g_onkey_calls == c + 6 && g_fset_calls == sets && g_fvsa_calls == vsa, "L14 off: SHIFT + MEMORY, DELETE and AUX all reach the player, nothing set");
    SETKEY("slip", "on");
    c = g_onkey_calls;
    live_key(0x4103, 1, 0, 0); live_key(0x4125, 1, 0, 0); live_key(0x4125, 1, 2, 0); live_key(0x4103, 1, 2, 0);
    MCHECK(LIVELOG("MODULE slip ON again") && g_fslip[0] == 1 && g_onkey_calls == c + 2, "L15 on again: SHIFT + MEMORY = SLIP");
    /* rev_key, the three choices: SLIP is on for deck 1 and off for deck 2 now */
    c = g_onkey_calls; SETKEY("rev_key", "slip hold"); int a = live_rev(1), b = live_rev(2), d = live_rev(2);
    MCHECK(a == 10 && b == 11 && d == 0, "L16 rev_key = slip hold: with SLIP on reverse ends when DELETE is let go, with SLIP off a press is on and the next one off");
    SETKEY("rev_key", "hold"); a = live_rev(1); b = live_rev(2);
    MCHECK(a == 10 && b == 10, "L17 rev_key = hold: it ends when DELETE is let go, also with SLIP off");
    SETKEY("rev_key", "press"); a = live_rev(1); b = live_rev(1); d = live_rev(2); int e = live_rev(2);
    MCHECK(a == 11 && b == 0 && d == 11 && e == 0 && g_onkey_calls == c + 18, "L18 rev_key = press: on and off, also with SLIP on; the player got nothing but SHIFT in all of these");
    return fails;
}

/* deck 1's bank loads again here (mode stemsctl, after the last unload) */
static int live_stems(void)
{
    int fails = 0;
    SETKEY("stems_mute", "none");
    SCREC(0) = 7; usleep(300000); SCREC(0) = 18; usleep(900000);
    SC_MODE(0) = 0; SC_PAGE(0) = 0;
    int ready = LIVECOUNT("STEMS_MIX deck 1 ready");
    live_key(0x4113, 1, 0, 0); usleep(700000); live_key(0x4113, 1, 2, 0);
    live_key(0x4117, 1, 0, 0); live_key(0x4117, 1, 2, 0);             /* pad 1: vocal muted */
    int in = LIVECOUNT("stems mode on"), muted = LASTM("vocal MUTED, drums on, harmonics on \\(pad 1: vocal muted\\)$");
    SETKEY("stems", "off");
    MCHECK(muted && LIVELOG("MODULE stems PAUSED") && LASTM("vocal on, drums on, harmonics on \\(stems = off: mutes reset\\)$") &&
           LIVELOG("STEMS_CTL deck 1 stems mode off \\(stems = off\\)") && system("grep -E 'STEMS_MIX deck 1 (ready|done)' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q 'done (unloaded)'") == 0,
           "C28 stems = off with a stem muted: every stem on again, stems mode left, then the bank let go");
    sc_refresh(0);
    MCHECK(!strcmp(sc_pads(0), "1 99 99 99 | 1 99 99 99") && sc_hb(0) == 0, "C29 off: the LEDs are the player's, no heartbeat");
    int c = g_onkey_calls;
    live_key(0x4113, 1, 0, 0); usleep(700000); live_key(0x4113, 1, 2, 0); live_key(0x4117, 1, 0, 0); live_key(0x4117, 1, 2, 0);
    MCHECK(g_onkey_calls == c + 4 && SC_MODE(0) == 2 && LIVECOUNT("stems mode on") == in, "C30 off: BEAT LOOP held and the pads are the player's");
    SETKEY("stems", "on"); usleep(700000);
    SC_MODE(0) = 0;
    live_key(0x4113, 1, 0, 0); usleep(700000); live_key(0x4113, 1, 2, 0);
    MCHECK(LIVELOG("MODULE stems ON again") && LIVECOUNT("STEMS_MIX deck 1 ready") == ready + 1 && LIVECOUNT("stems mode on") == in + 1,
           "C31 on again: the loaded track's bank comes back without a new load, stems mode works");
    return fails;
}

static int live_mixer(uint32_t *mi, uint32_t hi, uint32_t ml)
{
    int fails = 0;
    typedef int (*swf)(void *, int);
    live_key(0x4103, 2, 0, 0);
    ((swf)(uintptr_t)W32(0x4777f8 + 48))(mi, 0); usleep(60000);       /* SHIFT + switch 0: Beat FX on MIC */
    int mic = mx_cur() == 2;
    SETKEY("mixer", "off"); mx_words(0x3caac0u, 0x3cbec0u);
    MCHECK(mic && MLOG("MODULE mixer PAUSED") && W32(0x9a9a0) == 0x3caac0u && W32(0x9a99c) == 0x3cbec0u && mx_iso[0][96 / 4] == 0x3cf7a0u &&
           mx_iso[1][96 / 4] == 0x3cf7a0u && mx_cur() == 0,
           "X17c mixer = off: both stock EQ words and isolator tables back, Beat FX back on the switch's channel");
    ((swf)(uintptr_t)W32(0x4777f8 + 48))(mi, 0); usleep(60000);
    MCHECK(mx_cur() == 0, "X17d off: SHIFT + switch 0 is stock only");
    live_key(0x4103, 2, 2, 0);
    SETKEY("mixer", "on"); mx_words(hi, ml);
    MCHECK(MLOG("MODULE mixer ON again") && W32(0x9a9a0) == hi && W32(0x9a99c) == ml && mx_iso[0][96 / 4] != 0x3cf7a0u, "X17e on again: the DJM600 EQ and isolator as before");
    ((swf)(uintptr_t)W32(0x4777f8 + 48))(mi, 1); usleep(60000);
    return fails;
}

static int live_playhead(void)
{
    int fails = 0;
    SETKEY("cpu_log_ms", "1100"); sc_wait_frames(3);
    MCHECK(sc_all(144), "SC11 what the menu set (LEFT) stays when another line of the settings file changes");
    SETKEY("playhead", "centre"); sc_wait_frames(3);
    MCHECK(sc_all(268), "SC12 the file's playhead line itself changes (left -> centre): the file counts again, live");
    return fails;
}

/* The rest works on the locals of its harness mode, so these are macros */
#define LIVE_PARAM() do { uint64_t hl; SETKEY("parameter", "off"); PRUN(hl); \
    MCHECK(hl == h_neutral && g_sp_v[0] == 0.5f && g_sp_v[1] == 0.5f && LIVELOG("PARAM_LIVE AUX knob = nothing"), \
           "P13 parameter = off with the knob active: our Color FX neutral, stock PARAMETER back to exactly 0.5"); \
    int lc = g_aux_lvl_calls; PLV(0.9f); PRUN(hl); \
    MCHECK(hl == h_neutral && g_sp_v[0] == 0.5f && g_aux_lvl_calls == lc + 1, "P14 off: the AUX knob is the player's only"); \
    SETKEY("parameter", "on"); PRUN(hl); \
    MCHECK(hl == h_neutral && g_sp_v[0] == 0.5f && LIVELOG("PARAM_LIVE AUX knob = PARAMETER: waiting"), "P15 on again with the knob at 0.9: neutral, pick it up again"); \
    PLV(0.5f); PLV(0.9f); PRUN(hl); int on_ = hl != h_neutral && g_sp_v[0] > 0.5f; SETKEY("mods", "off"); PRUN(hl); int no_ = hl == h_neutral && g_sp_v[0] == 0.5f; SETKEY("mods", "on"); PRUN(hl); \
    MCHECK(on_ && no_ && hl != h_neutral && g_sp_v[0] > 0.5f, "P16 All mods off: neutral; on again, knob not touched: as before"); } while (0)

#define LIVE_FXEQ() do { \
    ((mf2)(uintptr_t)W32(0x47795c))(0, 0); ((mf2)(uintptr_t)W32(0x477968))(0, bh); ((mf2)(uintptr_t)W32(0x477968))(0, b0); RUN(200, lo, hi); \
    int cut = 20 * log10(lo / 0.5) < -20; SETKEY("fxeq", "off"); RUN(200, lo, hi); \
    MCHECK(cut && fabs(lo - 0.5) < 0.02 && fabs(hi - 0.5) < 0.02 && LIVELOG("MODULE fxeq PAUSED"), "F13 fxeq = off with EQ LOW left: the effect is flat again"); \
    SETKEY("fxeq", "on"); RUN(200, lo, hi); \
    MCHECK(fabs(lo - 0.5) < 0.02 && LIVELOG("MODULE fxeq ON again"), "F14 on again with EQ LOW left: flat, pick it up again"); \
    ((mf2)(uintptr_t)W32(0x477968))(0, bh); ((mf2)(uintptr_t)W32(0x477968))(0, b0); RUN(200, lo, hi); cut = 20 * log10(lo / 0.5) < -20; \
    SETKEY("mods", "off"); RUN(200, lo, hi); int no_ = fabs(lo - 0.5) < 0.02; SETKEY("mods", "on"); RUN(200, lo, hi); \
    MCHECK(cut && no_ && 20 * log10(lo / 0.5) < -20, "F15 picked up; All mods off: flat; on again, knob not touched: as before"); } while (0)

#define LIVE_FLAC() do { static uint8_t rl[2][0x6f0], tl[0x694]; memset(rl, 0, sizeof rl); memset(tl, 0, sizeof tl); \
    *(uint32_t *)rl[0] = *(uint32_t *)rl[1] = 0x3a7640; strcpy((char *)tl, "t44.flac"); \
    int r0 = ((fof)(uintptr_t)0x2ec34)(rl[0], tl); double worst = 0; \
    SETKEY("flac", "off"); \
    ((frf)(uintptr_t)(*(uint32_t **)rl[0])[3])(rl[0], 50000, buf, 4096); \
    for (int i = 0; i < 4096; i++) { double d = fabs(buf[2 * i] - 0.5 * sin(2 * M_PI * 440 * (50000.0 + i) / 44100)); if (d > worst) worst = d; } \
    MCHECK(r0 == 0 && worst < 1.0 / 16384 && LIVELOG("MODULE flac PAUSED"), "L20 flac = off: a FLAC loaded before plays on, exact"); \
    ((fof)(uintptr_t)0x2ec34)(rl[1], tl); \
    MCHECK(((ewf)(uintptr_t)0x3d288)("/x/a.flac", ".WAV") == 0 && ((ftf)(uintptr_t)0x21e884)(0, n1) == -1 && *(uint32_t *)rl[1] == 0x3a7640, \
           "L21 off: a new .flac is an unknown file again (load, folder list, reader)"); \
    ((dtf)(uintptr_t)(*(uint32_t **)rl[0])[1])(rl[0]); \
    SETKEY("flac", "on"); \
    MCHECK(((ewf)(uintptr_t)0x3d288)("/x/a.flac", ".WAV") == 1 && ((ftf)(uintptr_t)0x21e884)(0, n1) == 11, "L22 on again: .flac loads and is listed"); } while (0)

#define LIVE_BROWSE() do { SETKEY("browse", "off"); SETKEY("browser", "stock"); SETKEY("browser", "mods"); \
    int oc_ = g_onkey_calls, no = LIVECOUNT("BRW_OPEN_KEY"), ns = LIVECOUNT("BROWSE_SHOT .* written"); \
    BPRESS(0x0208, 0); \
    mk_open(); mk_row("Logs and tests", "Screenshot"); BKEY(0x4206, 0, 0); BKEY(0x4206, 0, 2); usleep(1200000); mk_shut(); \
    MCHECK(LIVELOG("MODULE browse PAUSED") && g_onkey_calls >= oc_ + 2 && LIVECOUNT("BRW_OPEN_KEY") == no && LIVECOUNT("BROWSE_SHOT .* written") == ns, \
           "B54 browse = off: BROWSE is the player's although Song list = ExtendRR, no screenshot"); \
    SETKEY("browse", "on"); \
    mk_open(); mk_row("Logs and tests", "Screenshot"); BKEY(0x4206, 0, 0); BKEY(0x4206, 0, 2); usleep(1200000); \
    MCHECK(LIVELOG("MODULE browse ON again") && LIVECOUNT("BROWSE_SHOT .* written") == ns + 1, "B55 on again: the screenshot works"); mk_shut(); \
    ns = LIVECOUNT("BROWSE_SHOT .* written"); mk_key(0x4103, 1, 0, 0); oc_ = g_onkey_calls; mk_key(0x0401, 0, 0, 0); mk_key(0x0401, 0, 2, 0); int kept_ = g_onkey_calls == oc_; mk_key(0x4103, 1, 2, 0); usleep(1200000); \
    MCHECK(kept_ && LIVECOUNT("BROWSE_SHOT .* written") == ns + 1, "B56 SHIFT + REC: a screenshot, and the player hears no REC"); \
    oc_ = g_onkey_calls; mk_key(0x0401, 0, 0, 0); mk_key(0x0401, 0, 2, 0); usleep(400000); MCHECK(g_onkey_calls == oc_ + 2 && LIVECOUNT("BROWSE_SHOT .* written") == ns + 1, "B56 REC alone is the player's"); } while (0)

/* MODS menu > All mods: OFF and ON again, and the list in between. From the first row each time: how far the list is moved depends on the way */
#define LIVE_ALL() do { OPEN(); mk_row("MODS", "Screen"); mk_row("MODS", "All mods"); WAIT(); SAVE("all_on"); PUSH(); usleep(600000); SAVE("all_off"); \
    MCHECK(LOGHAS("MENU_SET All mods -> OFF rc=0") && LOGHAS("SETTING mods = off (MODS menu, until power off)") && \
           LOGHAS("ALL_MODS OFF: everything is the player.s own") && LOGHAS("MENU_RRFX OFF"), "N31 All mods OFF: the modules follow"); \
    mr_read(0); { int a_ = !strcmp(mr.row, "All mods"), b_, c_; mk_turn(1); mr_read(300); b_ = !strcmp(mr.row, "Save log"); mk_turn(1); mr_read(300); c_ = !strcmp(mr.row, "Info"); mk_turn(1); mr_read(300); \
      MCHECK(a_ && b_ && c_ && !strcmp(mr.row, "Info"), "N32 the list is then All mods, Save log, Info"); } mk_shut(); \
    OPEN(); { int info_ = !strcmp(mr.row, "All mods"); mk_row("MODS", "All mods"); MCHECK(info_ && !strcmp(mr.val, "OFF"), "N32b opened again: on All mods, which says OFF"); } PUSH(); usleep(600000); mk_shut(); OPEN(); mk_row("MODS", "Screen"); mk_row("MODS", "All mods"); WAIT(); SAVE("all_back"); \
    MCHECK(LOGHAS("MENU_SET All mods -> ON rc=0") && LOGHAS("ALL_MODS ON again, as they were set") && system("cmp -s menu_all_on.raw menu_all_off.raw") != 0 && \
           system("cmp -s menu_all_on.raw menu_all_back.raw") == 0, "N33 ON again: the menu shows what it showed before, pixel for pixel"); \
    mk_shut(); } while (0)

/* MODS menu > More..., in mode menu (FLAC does not run there) */
#define LIVE_SETTINGS() do { OPEN(); mk_row("Display", "Menu style"); WAIT(); SAVE("set_original"); \
    mk_flip(); WAIT(); WAIT(); SAVE("set_professional"); \
    MCHECK(LOGHAS("MENU_SET Menu style -> PROFESSIONAL rc=0") && LOGHAS("SETTING menu_style = professional (MODS menu, until power off)") && \
           LOGHAS("MENU_STYLE professional") && system("cmp -s menu_set_original.raw menu_set_professional.raw") != 0, \
           "N26 Display > Menu style: PROFESSIONAL at once, the open page is drawn again"); \
    mk_flip(); WAIT(); WAIT(); SAVE("set_back"); \
    MCHECK(LOGHAS("MENU_STYLE original") && system("cmp -s menu_set_original.raw menu_set_back.raw") == 0, "N27 and back: the same picture as before, pixel for pixel"); \
    { int b_ = mk_row("Decks", "FLAC"); PUSH(); WAIT(); \
    MCHECK(b_ && LOGHAS("MENU_PUSH FLAC: not available") && !LOGHAS("SETTING flac"), \
           "N28 FLAC, whose module did not start: not switched here"); } \
    mk_shut(); \
    SETKEY("menu_style", "professional"); \
    MCHECK(LOGCOUNT("MENU_STYLE professional", 2), "N29 ExtendRR.txt gives menu_style another value: the file counts again"); \
    OPEN(); SAVE("list_professional"); \
    MCHECK(stat(DUMP, &st) == 0 && st.st_size == 400 * 316 * 2 && system("cmp -s menu_list.raw menu_list_professional.raw") != 0, "N30 the main list in Professional (same 400 x 316 plane)"); \
    mk_shut(); SETKEY("menu_style", "original"); LIVE_ALL(); } while (0)
