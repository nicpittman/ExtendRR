/* harness_savings.c -- ExtendRR bench: the three savings at work together (reverb_rest, screen_rest, wave_quick), as the delivered
 * ExtendRR.txt has them. Used by the pairs modes (harness_pairs.c), included before it: Deck 3, every view, the Groovebox, the menu, the list and
 * the FX page come and go in any order, and all the time
 *   the player's screen task draws beside it (harness_screenrest.c): whenever our plane goes dark, its picture has to be whole and of now
 *   the player's REVERB is used and let go, every few seconds, in a sound thread (harness_reverbrest.c): heard from the first block on, left
 *     out once it is silent, and then the song is itself, bit for bit
 *   the player's columns go through our hook, with the word that wave_quick changes where it is on the player
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SV_MORE "reverb_rest = on\nscreen_rest = on\nstock_covered = rest\nwave_quick = on\n"
enum { SV_ROUND = 2400, SV_ON = 40 };            /* blocks: the REVERB is on for the first of them */
static struct { volatile int stop, blocks, left, deaf, dirty; } sv;
static pthread_t sv_th;

static void sv_lay(void)                         /* on pages that are in use already: after the player's own things */
{
    static const uint32_t SU[][2] = SU_WORDS, WQ[][2] = WQ_WORDS;
    static const uintptr_t PAGE[] = { 0x145000, 0x157000, 0x15a000, 0x13d000, 0x1f4000 };
    /* harness_cdjview.c's column has its last word where wave_quick's is on the player: a shorter one, which jumps */
    const uint32_t col[] = { WV_W0, WV_W1, 0xecbd8b02 /* vpop {d8} */, 0xe8bd4ff0 /* pop {r4-r11, lr} */, 0xe51ff004 /* ldr pc, [pc, #-4] */, (uint32_t)(uintptr_t)s_wave };
    for (unsigned i = 0; i < sizeof PAGE / sizeof *PAGE; i++) dq_page(PAGE[i]);
    rs_code(0);
    for (unsigned i = 0; i < sizeof SU / sizeof *SU; i++) W32(SU[i][0]) = SU[i][1];
    W32(0x145b4c) = 0xe52de004u; W32(0x145b50) = 0xe3a00000u; W32(0x145b54) = pf_bl(0x145b54, 0x15736c); W32(0x145b58) = 0xe49df004u;
    wu_code(0);
    memcpy((void *)0x1f4dfc, col, sizeof col); for (unsigned i = 0; i < sizeof WQ / sizeof *WQ; i++) W32(WQ[i][0]) = WQ[i][1];
    W32(WQ_SITE) = WQ_STOCK;
    rv_code(0); { float g = 1.f; memcpy(&rs_mgr[136 / 4], &g, 4); memcpy(&rs_mgr[128 / 4], &g, 4); ((uint8_t *)rs_mgr)[156] = 1; }
    __builtin___clear_cache((char *)0x145000, (char *)0x146000); __builtin___clear_cache((char *)0x1f4d00, (char *)0x1f4f00);
}
/* What screenrest.c promises where ours has to go without waiting (one full picture of ours after another, both SHIFT): the player's screen is a second old at
 * most, and only for a moment. So such a one is noted and looked at until ours covers all of it again or it is whole and of now. Longer than SV_MOMENT is a
 * fault: 100 ms on the player, more here, where the bench runs beside others. How long it really was is printed */
enum { SV_OLDEST = 1300, SV_MOMENT = 600 };
static volatile long sv_old_at; static volatile int sv_olds, sv_longest;
static void sv_note(int lit)
{
    const int was = wu_ok; wu_note(lit);
    if (!lit && was && !wu_ok && wu_ms() - wu_at <= SV_OLDEST) { wu_ok = 1; sv_olds++; if (!sv_old_at) sv_old_at = wu_ms(); }
}
static void sv_look(void)
{
    int age; const long from = sv_old_at; if (!from) return;
    const int ms = (int)(wu_ms() - from), covered = ffb_blank == FB_BLANK_UNBLANK && ffb_var.xres == 800 && ffb_var.yres == 480;
    if (!covered && !wu_look(&age)) { if (ms <= SV_MOMENT) return; wu_ok = 0; }
    if (ms > sv_longest) sv_longest = ms;
    sv_old_at = 0;
}
static void *sv_sound(void *a)
{
    (void)a;
    for (; !sv.stop; sv.blocks++) {
        const int at = sv.blocks % SV_ROUND, was = rv_calls, song = rv_block(at < SV_ON), left = rv_calls == was;
        sv.left += left; sv.dirty += left && !song; sv.deaf += at < SV_ON && song;
        if (sv.blocks % 16 == 15) { usleep(23000); sv_look(); }
    }
    return NULL;
}
static void sv_start(void (*next)(int)) { wu_next = next; ffb_note = sv_note; wu_start(); pthread_create(&sv_th, NULL, sv_sound, NULL); }
static void sv_end(void) { sv.stop = 1; pthread_join(sv_th, NULL); wu_end(); }
static int sv_step(void) { const int ok = wu_ok; wu_ok = 1; return ok; }                 /* since the last question: was the player's screen whole each time it was seen? */
/* the player's own: every block of the REVERB, every update of its screen, its own word */
static int sv_stock(void) { const int c = rv_calls, b = sv.blocks; cv_play(400); return W32(WQ_SITE) == WQ_STOCK && wu_draws() && rv_calls - c >= sv.blocks - b - 2; }
static int sv_all(void)
{
    printf("     savings: %d of %d blocks of the REVERB left out, heard late %d times, not the song itself %d times; %d of %d updates of the player's screen made; seen %d times, %d rounds old at most, %d times old for a moment (at most %d ms)\n",
           sv.left, sv.blocks, sv.deaf, sv.dirty, wu_upds, wu_n, wu_gone, wu_age, sv_olds, sv_longest);
    system("grep -a -E 'SAVINGS|WAVE_QUICK|SCREEN_REST|REVERB_REST' /dev/shm/extendrr/extendrr.log | tail -6 | cut -c1-200 | sed 's/^/     | /'");
    return sv.left > sv.blocks / 20 && !sv.deaf && !sv.dirty && wu_upds < wu_n - wu_n / 20 && !wu_bad && CV_LOG("SAVINGS at the start: reverb_rest=on screen_rest=on wave_quick=on") && CV_LOG("WAVE_QUICK on: 0x1f4e1c holds e3a00001");
}
