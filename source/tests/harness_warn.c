/* harness_warn.c -- ExtendRR bench: harness modes `warn`, `warn_refused` (src/mods/warn, the warnings on our own screens; and the
 * MODS menu and the song list with a message of the player's). Included by harness.c after harness_cdjview.c and harness_setlist.c, whose
 * player, decks, fake plane and recorder it uses. The messages are the words the player's own drawing code reads (CV_MSG_*).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <sys/vfs.h>
#include "../src/mods/warn/warn_int.h"
#define T wr_table                                   /* the table itself, for the walk through all of it */
#include "../src/mods/warn/warn_text.c"
#undef T
#undef INFO
#undef ATT
#undef ERR
#define WR_WHITE 0xef7e
#define WR_AMBER 0xfde0
#define WR_RED   0xfaa9
static uint16_t wr_px[CV_N];
static int wr_near(uint16_t a, uint16_t b) { return abs((a >> 11) - (b >> 11)) < 3 && abs((a >> 5 & 63) - (b >> 5 & 63)) < 5 && abs((a & 31) - (b & 31)) < 3; }
/* what colour the strip has at line y: 0 info, 1 attention, 2 error, -1 = no strip there */
static int wr_strip(int y)
{
    static const uint16_t C[3] = { WR_WHITE, WR_AMBER, WR_RED };
    cv_snap(wr_px);
    for (int g = 0; g < 3; g++) { int n = 0; for (int x = 0; x < 800; x++) n += wr_near(wr_px[y * 800 + x], C[g]); if (n > 780) return g; }
    return -1;
}
/* a busy computer is slow: look every 50 ms until it is so, 4 s at most; the last look counts */
static int wr_wait(int y, int want) { int got = wr_strip(y); for (int i = 0; i < 80 && got != want; i++) { cv_play(50); got = wr_strip(y); } return got; }
static int wr_until(int (*is)(void)) { for (int i = 0; i < 120 && !is(); i++) cv_play(50); return is(); }
static void wr_cfg(const char *view, const char *more) { char t[300]; snprintf(t, sizeof t, "warnings = on\n%s", more); cv_cfg(view, t); }
static int wr_vj(void) { return CV_LOG("VISUALISER terrain"); }
static uint32_t wr_word(const struct warn_text *t) { return t->what == WT_LINE ? CV_MSG_STATUS : t->what == WT_BOX ? CV_MSG_BROWSE : CV_MSG_DECK(1); }
static int wr_key(unsigned id, unsigned ch) { int n = g_onkey_calls; mk_key(id, ch, 0, 0); mk_key(id, ch, 2, 0); return g_onkey_calls - n; }      /* 2 = the player had it */
static void wr_none(void) { W32(CV_MSG_STATUS) = W32(CV_MSG_BROWSE) = W32(CV_MSG_DECK(0)) = W32(CV_MSG_DECK(1)) = 0; }

/* A computer with too much to do: CDJ View's own guard gives the player's screen back after a stall, whatever is said (CDJVIEW_STALLED). Not this mode's business */
static int wr_stalls(void) { int n = 0; FILE *p = popen("grep -c CDJVIEW_STALLED /dev/shm/extendrr/extendrr.log", "r"); if (p) { if (fscanf(p, "%d", &n) != 1) n = 0; pclose(p); } return n; }
static int wr_size(int xres, int yres, int stalls)
{
    if ((int)ffb_var.xres == xres && (int)ffb_var.yres == yres) return 1;
    int late = wr_stalls() > stalls;
    if (late) { printf("     (the view stalled: this computer is busy)\n"); wr_until(cv_up); }
    return late;
}
/* every message of the player on this screen. y: the first line under the strip's black edge; bare: CDJ View itself, notes stand at the deck */
static int wr_all(const char *what, int y, int bare, int xres, int yres)
{
    int n = 0, bad = 0, asks = 0, wrong = 0; const struct warn_text *t; char w[200];
    for (int i = 0; (t = warn_text_at(i)); i++) {
        if (!t->ours) { if (!bare) continue;                                        /* a question: the view goes, the player's picture is seen */
            asks++; W32(wr_word(t)) = (uint32_t)t->number; cv_play(200); if (!wr_until(cv_boot)) { wrong++; printf("     %d is asked under our picture\n", t->number); } wr_none(); cv_play(700); if (!wr_until(cv_up)) { wrong++; printf("     not back after %d\n", t->number); } continue; }
        int here = !(bare && t->what == WT_DECK && t->grade == XRR_WARN_INFO), got, stalls = wr_stalls();
        W32(wr_word(t)) = (uint32_t)t->number; cv_play(280); got = wr_wait(y + 1, here ? t->grade : -1);
        if (got != (here ? t->grade : -1) || !wr_size(xres, yres, stalls)) { bad++; printf("     %d: strip %d, wanted %d, plane %ux%u\n", t->number, got, here ? t->grade : -1, ffb_var.xres, ffb_var.yres); }
        n++; cv_play(1200); wr_none(); cv_play(240); if (wr_wait(y + 1, -1) >= 0) { bad++; printf("     %d is still there\n", t->number); }
    }
    snprintf(w, sizeof w, "WN %s: %d messages of the player, each in the strip in its colour (or at its deck), gone with its cause, our screen stays; %d questions: the player's own picture", what, n, asks);
    CV(!bad && !wrong, w);
    return !bad;
}
static int warn_mode(const char *mode)
{
    static uint32_t master[16]; static uint16_t a[CV_N], b[CV_N];
    static const uint32_t REC[][3] = { REC_CODE }, LEVEL[][2] = { MASTER_LEVEL_CODE };
    int refused = !strcmp(mode, "warn_refused");
    fails = 0;
    cv_setup(); cv_mixer(1);
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    if (refused) W32(0xeeb2c + 8) = 0xe3a02d54;                             /* the function that reads the bar's number: one word not stock */
    map_page(0x2c2000); for (unsigned i = 0; i < sizeof LEVEL / sizeof *LEVEL; i++) W32(LEVEL[i][0]) = LEVEL[i][1];
    { uint32_t *ui = (uint32_t *)(uintptr_t)W32(0x187266c), *watcher = (uint32_t *)(uintptr_t)ui[56 / 4]; watcher[7] = (uint32_t)(uintptr_t)master; }
    cv_code(REC, sizeof REC / sizeof *REC);
    wr_cfg("double", "");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    if (refused) {
        CV(CV_LOG("WARN_REFUSED") && CV_LOG("MODULE warnings REFUSED") && !thread_named("xrr-warn"), "WNR1 the messages' code is not stock: refused, and no thread");
        CV(cv_boot() && !CV_LOG("CDJVIEW_SHOWN"), "WNR2 CDJ View does not cover what it cannot read either: the player's own screen");
        goto done;
    }
    CV(CV_LOG("MODULE warnings O[NK]") || CV_LOG("MODULE warnings READY"), "WN1 it runs"); CV(thread_named("xrr-warn") && cv_up(), "WN2 its own thread, and CDJ View is up");
    cv_play(300); cv_snap(a); cv_play(1500); cv_snap(b); CV(wr_strip(457) < 0, "WN3 nothing to say: no strip");
    wr_all("CDJ View", 456, 1, 800, 480);
    /* EMERGENCY LOOP, both words of it, with the menu over it, then a question while the menu is open */
    W32(CV_MSG_DECK(1)) = 122; W32(CV_MSG_BROWSE) = 312; cv_play(300); int loop = wr_strip(457) == 1 && cv_up();
    cv_menu(); cv_play(400); int menu = CV_LOG("MENU_OPEN") && wr_strip(457) == 1 && cv_up() && !CV_LOG("MENU_WARNING");
    CV(loop && menu, "WN4 EMERGENCY LOOP: the strip on CDJ View, and the MODS menu opens above it");
    W32(CV_MSG_BROWSE) = 324; cv_play(500); int down = wr_until(cv_boot) && CV_LOG("MENU_WARNING the player shows message 324"), push = wr_key(0x4206, 0), back = wr_key(0x4207, 0);
    CV(down && push == 2 && back == 2, "WN5 the computer's question (324) comes: the menu and the view go, push and BACK are the player's");
    wr_none(); cv_play(900); cv_menu(); cv_play(400); { int up = CV_LOG("MENU_OPEN"); W32(CV_MSG_BROWSE) = 322; int first = wr_key(0x4206, 0); CV(up && first == 2, "WN5b the menu is open, a question comes and push at once, before the menu has seen it: the player's"); cv_play(500); }
    { int n = g_onkey_calls; cv_menu(); cv_play(400); CV(cv_boot() && g_onkey_calls == n + 2, "WN6 SHIFT + MENU while it asks: no menu over it, and the player hears only SHIFT (its MENU would be an answer)"); }
    wr_none(); cv_play(900); CV(wr_until(cv_up), "WN7 answered: CDJ View is back");
    cv_menu(); cv_play(400); { int before = CV_LOG("MENU_CLOSE.*a page of its own"); cv_screen(2, 0); cv_play(500); CV(!before && CV_LOG("MENU_CLOSE.*a page of its own") && cv_boot(), "WN7b the player goes to a page of its own while the menu is open: the menu closes"); cv_screen(0, 0); cv_play(1200); CV(CV_LOG("ASIDE the way is free: our menu is back"), "WN7c and is back once the page is gone"); cv_menu(); cv_play(400); }
    /* an error, then a question at the same time: the bar and the box are two words */
    W32(CV_MSG_STATUS) = 211; cv_play(300); int bar = cv_up() && wr_strip(457) == 2; W32(CV_MSG_BROWSE) = 322; cv_play(300); CV(bar && cv_boot(), "WN8 a hub error stands and a question comes: the question is seen"); wr_none(); cv_play(900);
    W32(CV_MSG_STATUS) = 212; cv_play(300); CV(cv_boot(), "WN9 a number nobody knows: the player's own picture"); wr_none(); cv_play(900);
    /* VJ View */
    wr_cfg("", "view = vj view\nvj_picture = terrain\n"); cv_play(1500); CV(wr_until(cv_up) && wr_until(wr_vj), "WN10 VJ View");
    wr_all("VJ View", 0, 0, 800, 480);
    /* the song list: the whole plane is its own */
    wr_cfg("double", "browser = mods\n"); cv_play(1500); mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); cv_play(800);
    CV(ffb_var.yres == 310, "WN11 the song list is open");
    { int bad = 0, n = 0, told = 0; const struct warn_text *t;              /* only what cannot wait comes over it (warn_text_now). Its plane is 310 high, and closes by itself after a while without a key: keep it open */
      for (int i = 0; (t = warn_text_at(i)); i++) {
        if (!t->ours) continue;
        if (ffb_var.yres != 310) { mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); cv_play(700); }
        W32(wr_word(t)) = (uint32_t)t->number; const int want = warn_text_now(t->what, t->number) ? t->grade : -1; cv_play(want < 0 ? 900 : 280); int got = wr_wait(1, want); told += want >= 0;
        if (got != want || ffb_var.yres != 310) { bad++; printf("     list, %d: strip %d, wanted %d, plane %u\n", t->number, got, want, ffb_var.yres); }
        n++; cv_play(1200); wr_none(); cv_play(240); if (wr_wait(1, -1) >= 0) { bad++; printf("     list, %d is still there\n", t->number); } }
      char w[120]; snprintf(w, sizeof w, "WN12 the song list: %d messages, the %d that cannot wait in the strip over its title, of the others nothing, the list stays open", n, told); CV(!bad && told > 5 && told < n, w); }
    if (ffb_var.yres != 310) { mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); cv_play(700); }
    W32(CV_MSG_BROWSE) = 322; cv_play(500); CV(cv_boot() && wr_key(0x4206, 0) == 2, "WN13 its question while a deck plays (322) over the list: the list goes, push is the player's");
    { int n = wr_key(0x0208, 0); cv_play(500); CV(cv_boot() && n == 2, "WN14 BROWSE while it asks: the player's too, no list of ours over it"); }
    wr_none(); cv_play(900);
    /* our own: read from the player's words */
    wr_cfg("double", "warn_red = on\nwarn_stick = on\nwarn_next = on\nwarn_room = on\n"); cv_play(4000); CV(wr_strip(457) < 0, "WN15 our own are on: silent, with two songs that play and a master at -21");
    master[0] = 20; master[1] = (uint32_t)-3; cv_play(5000); int low = wr_strip(457); master[1] = 21; cv_play(2500); CV(low < 0 && wr_strip(457) == 1, "WN16 the master at full scale on one side for 2 s: said; one step below: not");
    master[1] = 3; cv_play(5000); CV(wr_strip(457) < 0, "WN17 gone 3 s after it");
    cv_load(1, 1, 0); cv_stat[0][3] = 212000; jf_pos_set(0, 44100 * 212); cv_play(2500); CV(wr_strip(457) == 1, "WN18 deck 2 is empty and deck 1 has 28 s left: said");
    cv_load(1, 18, 303); cv_play(2500); CV(wr_strip(457) < 0, "WN19 a song on deck 2: gone"); cv_stat[0][3] = 10000; jf_pos_set(0, 44100 * 10);
    system("mkdir -p '" SLX_DIR "'"); slx_w[0] = WAVW_VPTR; cv_mo[MO_WAVWRITER / 4] = (uint32_t)(uintptr_t)slx_w; slx_file(1); slx_on(1); cv_play(3000);
    { struct statfs s; statfs(SLX_DIR, &s); long mb = (long)((unsigned long long)s.f_bavail * s.f_bsize >> 20), said = -1;
      FILE *p = popen("grep -o 'WARN_ROOM [-0-9]* MB' /dev/shm/extendrr/extendrr.log | tail -1 | tr -dc '0-9'", "r"); if (p) { if (fscanf(p, "%ld", &said) != 1) said = -1; pclose(p); }
      printf("     free: %ld MB, the C library says %ld\n", said, mb);
      CV(labs(said - mb) < 60 && (wr_strip(457) == 1) == (mb < 100), "WN20 the room on the stick that is recorded to, as the kernel of the bench gives it"); slx_on(0); cv_play(1500); }
    /* the log about the beat grids (phrases/gridlog.c): its thread is there only with debug = on */
    { int before = thread_named("xrr-gridlog"); wr_cfg("double", "debug = on\n"); cv_play(6000); int on = thread_named("xrr-gridlog"); wr_cfg("double", ""); cv_play(2500);
      system("grep -a GRIDLOG /dev/shm/extendrr/extendrr.log | tail -4 | cut -c1-600 | sed 's/^/     /'");
      CV(!before && on && !thread_named("xrr-gridlog") && !CV_LOG("GRIDLOG_REFUSED"), "WN20b debug = on: the grid log has its thread; off: it is gone"); }
    /* off, and All mods off */
    cv_cfg("double", "warnings = off\n"); cv_play(1200); W32(CV_MSG_STATUS) = 201; cv_play(300); CV(cv_boot() && CV_LOG("WARN off"), "WN21 warnings = off: a USB error brings the player's own screen, as before"); wr_none(); cv_play(900);
    W32(CV_MSG_BROWSE) = 314; cv_play(300); CV(cv_boot(), "WN22 and so does a note"); wr_none(); cv_play(900); CV(cv_up(), "WN23 and the view is back");
    cv_menu(); cv_play(400); W32(CV_MSG_BROWSE) = 324; cv_play(400); CV(cv_boot() && wr_key(0x4206, 0) == 2, "WN24 warnings = off: the open menu goes for a question all the same"); wr_none(); cv_play(500);
done:
    if (fails) system("grep -n -E 'CDJVIEW_(HIDDEN|SHOWN|STALLED|KEY)|MENU_(OPEN|CLOSED|KEY|WARNING|NOT)|WARN_|WARN o' /dev/shm/extendrr/extendrr.log | tail -90 | cut -c1-170 | sed 's/^/     /'");
    printf("RESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
