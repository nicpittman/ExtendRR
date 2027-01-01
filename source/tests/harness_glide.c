/* harness_glide.c -- ExtendRR bench: harness modes `glide` (there and back), `glide_ends` (what ends or refuses it),
 * `glide_refused` (tempo glide, src/mods/glide). Included by harness.c after harness_tempo.c and harness_practice.c: the
 * tempo comes out of harness_tempo.c's copy of the player's sum, over the player's own table. After SYNC the fake keeps
 * the tempo until the slider says the same BPM, to a tenth, as Tempo::updateCtrlState does.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile int gf_sets, gf_held[2] = { 99999, 99999 }, gf_least, gf_most, gf_jump; static volatile long gf_other;
static int gf_tenth(int x100) { return (int)((14000.0 * (1 + x100 / 10000.0) + 5) / 10); }
static int gf_tempo(int d) { return gf_held[d] != 99999 ? gf_held[d] : tm_tempo[d]; }
static void gf_set(void *dj, int ch, float v)
{
    int was = gf_tempo(ch), now;
    if (dj != (void *)fake_dj) gf_other++;
    tm_slider[ch] = v; tm_tempo[ch] = tm_sum(0x8f340, tm_row_[ch], v); gf_sets++;
    if (gf_held[ch] != 99999 && !tm_synced[ch] && gf_tenth(gf_held[ch]) == gf_tenth(tm_tempo[ch])) gf_held[ch] = 99999;
    now = gf_tempo(ch); if (now < gf_least) gf_least = now; if (now > gf_most) gf_most = now;
    if (now - was > gf_jump) gf_jump = now - was; if (was - now > gf_jump) gf_jump = was - now;
}
static float gf_get(void *dj, int ch) { (void)dj; return tm_slider[ch]; }
static int gf_free(void *dj, int ch) { (void)dj; return !tm_synced[ch] && gf_held[ch] == 99999; }
static long gf_sync(void *pe, int ch) { (void)pe; return tm_synced[ch]; }
static unsigned gf_bpm(void *pe, int ch, int tempo) { (void)pe; return (unsigned)(14000.0 * (tempo ? 1 + gf_tempo(ch) / 10000.0 : 1) + 0.5); }
static int gf_move(int d, float v)                                  /* the slider itself; 1 = the player got it */
{
    static uint8_t b[40]; int n = g_onkey_calls;
    memset(b, 0, sizeof b); b[8] = 0x09; b[9] = 0x41; b[10] = (uint8_t)(d + 1); b[11] = 5; memcpy(b + 16, &v, 4);
    ((int (*)(void *, void *))(uintptr_t)W32(0x4771d4))((void *)0x1234, b);
    n = g_onkey_calls - n; if (n) gf_set((void *)fake_dj, d, v);
    return n;
}
static int gf_press(int d) { return ln_push(0x4108, (unsigned)d + 1, 1); }
static void gf_mark(void) { gf_least = 99999; gf_most = -99999; gf_jump = 0; gf_sets = 0; }
static int gf_wait(int d, int x100, int ms) { for (; ms > 0; ms -= 20) { if (gf_tempo(d) == x100) return 1; usleep(20000); } return 0; }

static int glide_mode(const char *mode)
{
    static const uint32_t W[][2] = GLIDE_WORDS;
    int fails = 0, refused = !strcmp(mode, "glide_refused"), ends = !strcmp(mode, "glide_ends");
    pr_sites(); jf_setup(0, 0); pr_calls(); tm_engine();
    map_page(0x277000); map_page(0x27a000);
    stub(0x43ec8, (void *)gf_set); stub(0x43f80, (void *)gf_get); stub(0x44248, (void *)gf_free);
    stub(0x5b51c, (void *)gf_bpm); W32(0x5b51c + 8) = 0xe3500000u; W32(0x5b51c + 12) = 0xe24dd014u;
    jf_tramp(0x5bbe4, 0xe590005c, 0xe3500000, 0, (void *)gf_sync);
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    __builtin___clear_cache((char *)0x43000, (char *)0x45000);
    if (refused) W32(0x277c88) = 0xe5913014u;                       /* the slider's value is somewhere else */
    tm_row_[0] = 0; tm_row_[1] = 1; gf_set((void *)fake_dj, 0, 0.5f); gf_set((void *)fake_dj, 1, 0.3f);      /* +3.00 % at 6, +3.00 % at 10 */
    unlink(PR_DUMP);
    if (refused || ends) SETCFG("rrfx = on\nbrowse = off\nsplash = off\ntempo_glide = 8\nmenu_dump = " PR_DUMP "\n");
    else SETCFG("rrfx = on\nbrowse = off\nsplash = off\nmenu_dump = " PR_DUMP "\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000); pr_load(0, 11); pr_load(1, 12); gf_mark();
    if (refused) {
        MCHECK(pr_log("GLIDE_REFUSED 0x277c88 holds e5913014", 0) && pr_log("MODULE tempo_glide REFUSED", 0), "GR1 the slider's event is not the known one: refused, logged");
        MCHECK(gf_press(0) == 2 && gf_move(0, 0.4f) == 1 && gf_sets == 1, "GR2 the button and the slider are the player's");
        goto done;
    }
    if (ends) goto ends;
    MCHECK(gf_press(1) == 2 && gf_move(1, 0.31f) == 1 && gf_move(1, 0.3f) == 1 && !pr_log("GLIDE ready", 0), "G1 not set: SHIFT + MASTER TEMPO and the slider are the player's, no thread");
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\ntempo_glide = 8\nmenu_dump = " PR_DUMP "\n");
    MCHECK(pr_log("GLIDE ready: SHIFT . MASTER TEMPO, 8 beats", 2000), "G2 switched on while the player runs: ready");
    MCHECK(ln_push(0x4108, 2, 0) == 2, "G3 MASTER TEMPO alone: the player's");
    gf_mark(); long t0 = jf_ms();
    MCHECK(gf_press(1) == 0 && pr_wait("TO 140.0", 600), "G4 SHIFT + MASTER TEMPO: kept from the player, TO 140.0");
    MCHECK(gf_wait(1, 0, 6000), "G5 the track's own BPM"); long took = jf_ms() - t0;
    MCHECK(took > 3000 && took < 4300, "G6 in 8 beats (3.4 s)"); printf("INFO %ld ms, %d sets, largest step %d\n", took, gf_sets, gf_jump);
    MCHECK(gf_sets >= 30 && gf_jump <= 25 && gf_least == 0 && gf_most <= 300, "G7 in many small steps, never past it, never back up");
    MCHECK(pr_wait("OWN BPM", 800), "G8 OWN BPM");
    int n = gf_sets; MCHECK(gf_move(1, 0.304f) == 0 && gf_move(1, 0.297f) == 0 && gf_sets == n && gf_tempo(1) == 0, "G9 the slider wavers: kept, the tempo stands");
    gf_mark(); MCHECK(gf_press(1) == 0 && gf_wait(1, 295, 6000) && gf_jump <= 25, "G10 once more: back to the slider in small steps"); usleep(200000);
    MCHECK(gf_move(1, 0.2f) == 1 && gf_tempo(1) == 200, "G11 and the slider works as always");
    gf_mark(); MCHECK(gf_press(0) == 0 && gf_wait(0, 0, 6000) && gf_jump <= 25 && gf_tempo(1) == 200, "G12 deck 1, range 6: the same, deck 2 is left alone");
    MCHECK(!gf_other, "G13 always with the player's own engine");
    goto done;
ends:
    MCHECK(pr_log("GLIDE ready", 1000), "GE1 ready");
    gf_press(1); usleep(1500000); int at = gf_tempo(1);
    MCHECK(at > 20 && at < 280 && gf_move(1, 0.25f) == 0 && pr_wait("PICK UP", 500), "GE2 the slider is moved on the way: kept, PICK UP");
    int where = gf_tempo(1); usleep(700000); MCHECK(gf_tempo(1) == where, "GE3 and the glide ends there");
    MCHECK(gf_move(1, (float)where / 1000 + 0.02f) == 0 && gf_move(1, (float)where / 1000 - 0.01f) == 1 && gf_move(1, 0.1f) == 1 && gf_tempo(1) == 100, "GE4 moved past the tempo that plays: the slider's again");
    gf_press(1); usleep(700000); tm_synced[1] = 1; usleep(400000);
    MCHECK(pr_log("GLIDE deck 2: ended, SYNC; the slider counts again", 300) && tm_slider[1] == 0.1f, "GE5 SYNC comes on: ended, the slider's value is back");
    MCHECK(gf_press(1) == 0 && pr_wait("SYNC ON", 600), "GE6 SYNC is on: not now, SYNC ON");
    gf_held[1] = 237; tm_synced[1] = 0; gf_mark();                  /* SYNC off: the player keeps + 2.37 %, the slider says + 1 % */
    MCHECK(gf_press(1) == 0 && gf_wait(1, 0, 6000), "GE7 after SYNC: from the tempo that plays to the track's own");
    MCHECK(gf_jump <= 25 && gf_most <= 240, "GE8 without a jump to where the slider stands"); printf("INFO after SYNC: largest step %d, at most %d\n", gf_jump, gf_most);
    usleep(300000); pr_load(1, 13); usleep(300000);
    MCHECK(pr_log("GLIDE deck 2: ended, another track", 300) && gf_tempo(1) == 100 && gf_move(1, 0.12f) == 1, "GE9 another track: the tempo is where the slider stands");
    gf_press(1); usleep(700000); tm_row_[1] = 2; usleep(300000); where = gf_tempo(1); usleep(500000);
    MCHECK(gf_tempo(1) == where && gf_move(1, 0.12f) == 0, "GE10 TEMPO RANGE on the way: it stays where it is, the slider has to come to it"); 
    gf_press(1); gf_press(1); pr_load(1, 14); usleep(400000);
    tm_row_[1] = 3; MCHECK(gf_press(1) == 0 && pr_wait("WIDE", 600), "GE11 the WIDE range: not there"); tm_row_[1] = 1;
    BREC(1) = 1; gf_mark(); MCHECK(gf_press(1) == 0 && pr_wait("NO BPM", 600) && !gf_sets, "GE12 no track: NO BPM"); pr_load(1, 15);
    gf_set((void *)fake_dj, 1, 0.3f); gf_press(1); usleep(700000);
    SETCFG("rrfx = on\nbrowse = off\nsplash = off\ntempo_glide = off\nmenu_dump = " PR_DUMP "\n");
    MCHECK(gf_wait(1, 0, 6000) && gf_move(1, 0.29f) == 0 && gf_move(1, 0.2f) == 0 && gf_move(1, -0.05f) == 1, "GE13 switched off on the way: it arrives, and the slider still has to come to it");
    MCHECK(gf_press(1) == 2, "GE14 and then the button is the player's");
done:
    if (fails) system("grep -E 'GLIDE|READOUT' /dev/shm/extendrr/extendrr.log | cut -c1-220 | sed 's/^/    | /'");
    MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
