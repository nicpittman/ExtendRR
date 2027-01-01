/* harness_arcade.c -- ExtendRR bench: harness mode `arcade` (RR Arcade, src/mods/arcade), in the real library.
 * Included by harness.c after harness_visual.c, whose player, decks and fake plane it uses. The rules of the games, every
 * way out and any keys at any moment are the arcade's own tests; here it has to come up, borrow its keys and nothing else,
 * play each game, and leave everything as it was.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <elf.h>
#include <link.h>
static const char *ar_lib = "./" XRR_LIB;
static void *ar_find(const char *name)     /* the library exports nothing: its list of names says where. build.sh keeps that beside it, for the player gets it without */
{
    char names[200]; snprintf(names, sizeof names, "%s.names", ar_lib);
    struct link_map *m = dlopen(ar_lib, RTLD_NOW | RTLD_NOLOAD); FILE *f = fopen(access(names, R_OK) ? ar_lib : names, "rb"); void *at = NULL; Elf32_Ehdr e;
    if (m && f && fread(&e, sizeof e, 1, f) == 1) for (int i = 0; i < e.e_shnum && !at; i++) {
        Elf32_Shdr s, t; Elf32_Sym y; char n[32];
        if (fseek(f, (long)(e.e_shoff + (unsigned)i * sizeof s), SEEK_SET) || fread(&s, sizeof s, 1, f) != 1 || s.sh_type != SHT_SYMTAB) continue;
        if (fseek(f, (long)(e.e_shoff + s.sh_link * sizeof t), SEEK_SET) || fread(&t, sizeof t, 1, f) != 1) break;
        for (unsigned k = 0; k < s.sh_size / sizeof y && !at; k++) {
            if (fseek(f, (long)(s.sh_offset + k * sizeof y), SEEK_SET) || fread(&y, sizeof y, 1, f) != 1) break;
            if (ELF32_ST_TYPE(y.st_info) != STT_FUNC || fseek(f, (long)(t.sh_offset + y.st_name), SEEK_SET) || !fgets(n, sizeof n, f)) continue;
            if (!strcmp(n, name)) at = (void *)(uintptr_t)(m->l_addr + y.st_value);
        }
    }
    if (f) fclose(f);
    return at;
}
static int ar_kept(int ch, unsigned id)    /* a tap: how much of it the player did not get, 0 .. 2 */
{
    int n = g_onkey_calls; mk_key(id, (unsigned)ch, 0, 0); usleep(30000); mk_key(id, (unsigned)ch, 2, 0); usleep(30000);
    return 2 - (g_onkey_calls - n);
}
static void ar_wheel(int ch, int step)
{
    static int32_t count[2]; typedef int (*okf)(void *, void *); float v = step ? 1.f : 0.f; uint16_t c = (uint16_t)(count[ch - 1] += step); int32_t c32 = c;
    memset(mk_kb, 0, sizeof mk_kb); mk_kb[8] = 0x05; mk_kb[9] = 0x43; mk_kb[10] = (uint8_t)ch; mk_kb[11] = 4; memcpy(mk_kb + 12, &step, 4); memcpy(mk_kb + 16, &v, 4); memcpy(mk_kb + 20, &c32, 4);
    ((okf)(uintptr_t)*(volatile uint32_t *)(uintptr_t)0x4771d4)((void *)0x1234, mk_kb);
}
static int ar_all(int kept)                /* the wheel, its touch, PLAY, CUE and pads of both decks */
{
    static const unsigned K[] = { 0x4306, 0x4102, 0x4119, 0x411a }; int ok = 1;
    for (int ch = 1; ch <= 2; ch++) for (unsigned i = 0; i < 4; i++) ok &= ar_kept(ch, K[i]) == (kept ? 2 : 0);
    int n = g_onkey_calls; ar_wheel(2, 3); ar_wheel(2, 0);
    return ok & (g_onkey_calls - n == (kept ? 0 : 2));
}
static int ar_fork_ms, ar_leak_ms, ar_leaks;  /* the longest fork; the fork just before a key that reached the player, and how many keys did */
static int ar_logged(const char *pat)      /* a fork holds up every thread of an emulated program: how long is kept */
{
    char t[200]; snprintf(t, sizeof t, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", pat);
    long t0 = jf_ms(); int rc = system(t); ar_leak_ms = (int)(jf_ms() - t0); if (ar_leak_ms > ar_fork_ms) ar_fork_ms = ar_leak_ms;
    return rc == 0;
}
static int arcade_mode(void)
{
    static const char *const NAME[] = { "PONGRR", "TAPRR", "INVADERR", "RACERR", "FISHRR", "BLOCKRR" };
    static const char *const RUNS[] = { "ARCADE pong,.*first picture", "ARCADE taptap,.*(first picture|choose a song)", "ARCADE invaders,.*first picture", "ARCADE kart,.*first picture", "ARCADE fishing,.*first picture", "ARCADE blocks,.*first picture" };
    static uint16_t a[CV_N], b[CV_N]; int (*open_)(void), (*on)(void), (*vj_on)(void);
    fails = 0;
    cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); cv_cfg("off", "");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    open_ = (int (*)(void))ar_find("xrr_arcade_open"); on = (int (*)(void))ar_find("xrr_arcade_on"); vj_on = (int (*)(void))ar_find("xrr_cdjview_guest_on");
    CV(open_ && on && vj_on, "AR0 it is in the library"); if (!open_ || !on || !vj_on) return 1;
    cv_play(4000);
    CV(cv_boot() && !on() && !CV_LOG("ARCADE"), "AR1 it does not open by itself, and says nothing");
    CV(ar_all(0), "AR2 closed: all its keys are the player's");
    for (int g = 0; g < 6; g++) {
        CV(!open_(), "AR3 it opens"); cv_play(900); for (int i = 0; i < 80 && !cv_up(); i++) cv_play(100);
        cv_play(300); cv_snap(a);
        int up = cv_up() && on(), keys = ar_all(1), n = g_onkey_calls; ar_kept(1, 0x4102); cv_play(300);
        for (int i = 0; i < g * 45; i += 15) { ar_wheel(1, 15); cv_play(40); }
        ar_wheel(1, 0); cv_play(500); cv_snap(b);
        int moved = !g || cv_differ(a, b, 0, 0, 800, 480, 1) > 500; char t[90];
        for (int i = 0; i < 8 && !ar_logged(RUNS[g]); i++) { int ms = ar_leak_ms, k = ar_kept(1, 0x4101); if (k != 2) { ar_leaks++; printf("INFO PLAY no. %d reached the player (%d of 2 kept), %d ms of fork just before it\n", i, k, ms); } cv_play(400); if (i > 2) cv_play(2200); }      /* the questions, START, the count */
        int runs = ar_logged(RUNS[g]); ar_kept(1, 0x4101); cv_play(400); ar_kept(1, 0x4101); cv_play(2500); cv_snap(a); for (int i = 0; i < 20; i++) { ar_wheel(1, 12); if (i % 5 == 0) ar_kept(1, 0x4117); cv_play(40); } ar_wheel(1, 0); cv_snap(b);      /* it has to rest: a wheel that turns does not change hands */
        int plays = runs && cv_differ(a, b, 0, 0, 800, 480, 1) > 100, others = g_onkey_calls - n;
        snprintf(t, sizeof t, "AR4 %s: up, has its keys, can be chosen, plays", NAME[g]); CV(up && keys && moved && plays && !others, t);
        if (!(up && keys && moved && plays) || others) printf("INFO up %d keys %d moved %d plays %d, %d keys to the player; longest fork %d ms\n", up, keys, moved, plays, others, ar_fork_ms), system("grep -E 'CDJVIEW|EXCEPTION' /dev/shm/extendrr/extendrr.log | tail -8 | cut -c1-200");
        CV(ar_kept(0, 0x4207) == 2 && ar_kept(0, 0x4206) == 2 && on(), "AR14 BACK and BROWSE in a game are the game's: the player opens nothing under it");
        cv_shift_back(0); int back = ar_all(0); cv_play(700);
        CV(back && !on() && cv_boot(), "AR5 SHIFT + BACK: the keys are the player's at once, and so is the screen");
    }
    cv_cfg("off", "view = vj view\nvj_picture = terrain\n"); cv_play(1200); int vj = cv_up();
    CV(vj && !open_(), "AR6 over VJ View"); cv_play(900); int k = ar_kept(2, 0x4102) == 2 && on(); cv_shift_back(0); cv_play(900);
    CV(k && !on() && cv_up() && ar_kept(2, 0x4102) == 0 && vj_on(), "AR7 left again: VJ View is back, CUE is the player's");
    CV(!open_(), "AR8 again"); cv_play(900); k = on(); int n = g_onkey_calls; mk_key(0x4310, 1, 0, 0); mk_key(0x4310, 1, 2, 0); CV(k && g_onkey_calls == n + 2 && ar_all(0), "AR9 LOAD: the player gets it, and the game is over at once");
    cv_play(900); CV(!open_(), "AR10 again"); cv_play(900); W32(CV_MSG_STATUS) = 201; cv_play(400); CV(cv_boot() && ar_all(0), "AR11 a USB error: the player's own screen, and all keys are its own"); W32(CV_MSG_STATUS) = 0; cv_play(700);
    CV(cv_up() && ar_kept(1, 0x4102) == 2, "AR12 the error is gone: the game waits there"); cv_shift_back(0); cv_play(700);
    CV(!CV_LOG("ARCADE scores saved") && !CV_LOG("ARCADE_REFUSED|KEY not connected|SHIFT_SHEET not there"), "AR13 nothing was saved unasked, and nobody went without a place for keys");
    system("grep -E 'ARCADE|CDJVIEW' /dev/shm/extendrr/extendrr.log | tail -40 | cut -c1-160 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
