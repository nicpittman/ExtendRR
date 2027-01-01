/* host_chip_test.c -- ExtendRR: the graphics chip copies VJ View to the screen (src/platform/chip*.c with display.c), attacked.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The plane is a file, the chip a stand-in (fake_g2d.c) that can be late, refuse, answer never, or see another screen. What is on the plane is read
 * where the "chip" writes it, not through display.c. It says nothing about speed, and nothing about the real chip. See tests/host.h.
 */
#define HOST_U32 1
#include "host.h"
#include <linux/fb.h>
#include <linux/ioctl.h>
#include "fake_g2d.c"
#undef ADD
#define FB_AT 0x4a800000u
#define FB_ALL (800 * 480 * 2)
static struct fb_var_screeninfo t_var; static struct fb_fix_screeninfo t_fix; static char t_dev[] = "/tmp/xrr_chip.XXXXXX";
static int t_lit; static _Atomic int t_on = 1, t_no_library;
int ioctl(int fd, unsigned long req, ...);
int ioctl(int fd, unsigned long req, ...)
{
    va_list ap; va_start(ap, req); void *arg = va_arg(ap, void *); va_end(ap);
    if (req == FBIOGET_VSCREENINFO) memcpy(arg, &t_var, sizeof t_var);
    else if (req == FBIOGET_FSCREENINFO) memcpy(arg, &t_fix, sizeof t_fix);
    else if (req == FBIOPUT_VSCREENINFO) {
        memcpy(&t_var, arg, sizeof t_var); t_fix.line_length = t_var.xres_virtual * 2;
        const unsigned need = t_fix.line_length * t_var.yres_virtual; if (need > t_fix.smem_len) t_fix.smem_len = need;
        if (ftruncate(fd, FB_ALL)) return -1;
    }
    else if (req == FBIOBLANK) t_lit = (int)(intptr_t)arg == FB_BLANK_UNBLANK;
    return 0;
}
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int d) { (void)k; (void)d; return t_on; }
#include <signal.h>
static pthread_t t_chip; static _Atomic int t_hold; static void held_up(int s) { (void)s; while (t_hold) usleep(500); }      /* the chip's thread gets no time */
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; t_chip = pthread_self(); signal(SIGUSR1, held_up); }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
void xrr_stock_whole(void) {}
int xrr_screen_resting(void) { return 0; }
int xrr_mods_on(void) { return 1; }
#undef TAKE
#include "../src/platform/chip_screen.c"
#include "../src/platform/chip.c"
#include "../src/platform/display.c"
int rrp_chip_lib(struct rrp_chip_lib *o, char *why, size_t n)
{
    if (t_no_library) { snprintf(why, n, "The library of the graphics chip is another one"); return -1; }
    *o = (struct rrp_chip_lib){ .open = fake_open, .close = fake_close, .make_current = fake_make_current, .blit = (void *)fake_blit, .finish = fake_finish, .alloc = (void *)fake_alloc, .free = (void *)fake_free, .clear = (void *)fake_clear, .cache_op = (void *)fake_cache_op };
    return 0;
}

/* ---- a view that draws as VJ View does ---- */
#define TOP 30                                   /* rows TOP .. ROWS - 1 go by the double: over them stand words, and under them the strip */
#define ROWS 360
static uint16_t *scr, t_px[480 * 800], t_menu[480 * 800], t_other[480 * 800]; static rrp_rect t_all[32];
static const rrp_view VIEW = { 800, 480, 0, 0, 255, t_px, NULL, "VJ View", 0 }, OTHER = { 800, 480, 0, 0, 255, t_other, NULL, "CDJ View", 0 },
                      MENU = { 800, 480, 0, 0, 255, t_menu, NULL, "menu", 0 }, BOX = { 400, 100, 200, 100, 255, t_menu, NULL, "box", 0 };
static uint16_t shade(int nr, int i) { return (uint16_t)(((uint32_t)(i + 1) * 2654435761u >> 13) + (uint32_t)nr * 977u); }
static int by_chip(void) { return (int)__atomic_load_n(&g_n.chip, __ATOMIC_RELAXED); }
/* A view draws without the lock, and what is taken from under a box meanwhile may be half new: so it was before the chip. Here the two take turns, so that the race checker says only what is new */
static pthread_mutex_t t_draw = PTHREAD_MUTEX_INITIALIZER;
static int picture(int nr)                   /* -> 1: it went by the double */
{
    pthread_mutex_lock(&t_draw); uint16_t row[800], *far = rrp_fb1_far(t_px, 1); const int n = far ? ROWS : 0;
    for (int y = 0; y < 480; y++) { for (int x = 0; x < 800; x++) row[x] = shade(nr, y * 800 + x); memcpy((y >= TOP && y < n ? far : t_px) + y * 800, row, sizeof row); }
    if (far) rrp_fb1_far_drew(TOP, n);
    pthread_mutex_unlock(&t_draw);
    rrp_fb1_base_rects(t_all, 32);
    return far != NULL;
}
static int shows(int nr) { __sync_synchronize(); for (int i = 0; i < 480 * 800; i++) if (scr[i] != shade(nr, i)) return 0; return 1; }
static int shows_all(const uint16_t *p) { __sync_synchronize(); return !memcmp(scr, p, FB_ALL); }
static int t_nr;
static int chip_draws(void)                  /* until a picture has gone by the chip: the double comes, the plane is proved */
{
    for (int i = 0; i < 400; i++) { const int n = by_chip(); picture(++t_nr); if (by_chip() > n) return shows(t_nr); if (GET(g_is) == CS_GONE) return 0; usleep(2000); }
    return 0;
}
static void let_go(void) { fake_g2d.let_go = 1; for (int i = 0; i < 1000 && (GET(g_asked) || GET(g_job.is) != JB_FREE || GET(g_owed)); i++) usleep(2000); }

/* ---- each attack in a process of its own: "off until power off" is meant ---- */
static void begin(void)
{
    int fd = mkstemp(t_dev); if (fd < 0 || ftruncate(fd, FB_ALL)) exit(2);
    scr = mmap(NULL, FB_ALL, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); close(fd); if (scr == MAP_FAILED) exit(2);
    rrp_fb1_set_device(t_dev); fake_g2d_plane(FB_AT, FB_ALL, scr);
    t_var.xres = 240; t_var.yres = 320; t_var.xres_virtual = 240; t_var.yres_virtual = 960; t_var.bits_per_pixel = 16;
    t_fix.smem_len = 460800; t_fix.line_length = 480; t_fix.smem_start = FB_AT;
    for (int i = 0; i < 32; i++) t_all[i] = (rrp_rect){ 0, i * 15, 800, 15 };
    for (int i = 0; i < 480 * 800; i++) { t_menu[i] = (uint16_t)(0x2222 + i % 5); t_other[i] = (uint16_t)(i * 31); }
    chip_poll(); picture(0); if (rrp_fb1_base_show(&VIEW)) exit(2);
}
static void works(void)
{
    CHECK(chip_draws(), "C1 after the proof the chip copies the picture, and it is right to the last dot");
    int ok = 1, n = by_chip(), own = 0; for (int i = 0; i < 64; i++) { own += !picture(++t_nr); ok &= shows(t_nr); }
    CHECK(ok && by_chip() - n >= 60 && own == 2, "C2 64 pictures in a row, all right; two of them by the processor, for the numbers");
    CHECK(log_has("CHIP_READY") == 1 && log_has("CHIP_SCREEN proved") == 1, "C2 proved once");
    uint16_t *shot = malloc(FB_ALL); picture(++t_nr); int same = 1; for (int j = 0; j < 480; j++) same &= !memcmp(base_row(j), scr + j * 800, 1600); free(shot);
    CHECK(same, "C3 what the screenshot and the menu take from under them is what is on the screen");
    rrp_fb1_show(&BOX); CHECK(scr[150 * 800 + 300] == t_menu[50 * 400 + 100] && scr[0] == shade(t_nr, 0) && scr[300 * 800] == shade(t_nr, 300 * 800), "C4 a box lies over it");
    n = by_chip(); picture(++t_nr); CHECK(by_chip() == n && scr[150 * 800 + 300] == t_menu[50 * 400 + 100] && scr[0] == shade(t_nr, 0), "C4 and with a box over it the processor draws, round the box");
    picture(++t_nr); rrp_fb1_hide(); CHECK(shows(t_nr), "C4 the box goes, and nothing of it stays"); CHECK(chip_draws(), "C4 and the chip draws again");
    rrp_fb1_show(&MENU); CHECK(shows_all(t_menu), "C5 the menu over the whole screen"); picture(++t_nr); CHECK(shows_all(t_menu), "C5 stays while the view draws"); rrp_fb1_hide(); CHECK(shows(t_nr), "C5 and goes");
    CHECK(chip_draws(), "C5 (again)"); rrp_fb1_show(&MENU); rrp_fb1_hide(); CHECK(shows(t_nr), "C5 also when the last picture is still in the double");
    CHECK(chip_draws(), "C6 (again)"); picture(++t_nr); rrp_fb1_base_show(&VIEW); CHECK(shows(t_nr), "C6 the base shown once more: the newest picture, not one from before");
    if (!rrp_fb1_far(t_px, 1)) (void)rrp_fb1_far(t_px, 1);
    { uint16_t row[800], *far = g_double; t_nr++; for (int y = 0; y < 480; y++) { for (int x = 0; x < 800; x++) row[x] = shade(t_nr, y * 800 + x); memcpy((y >= TOP && y < ROWS ? far : t_px) + y * 800, row, sizeof row); } rrp_fb1_far_drew(TOP, ROWS); }
    rrp_fb1_base_rects(t_all, 5); CHECK(scr[74 * 800] == shade(t_nr, 74 * 800) && scr[75 * 800] == shade(t_nr - 1, 75 * 800), "C6 a whole new picture, and only its first rows are to be shown"); rrp_fb1_base_rects(t_all, 32); CHECK(shows(t_nr), "C6 and then the rest");
    /* drawn by the processor, then shown anew: the rows in the double are older */
    CHECK(chip_draws(), "C7 (again)"); (void)rrp_fb1_far(t_px, 0); t_nr++; for (int i = 0; i < 480 * 800; i++) t_px[i] = shade(t_nr, i); rrp_fb1_base_show(&VIEW); rrp_fb1_base_rects(&(rrp_rect){ 0, 0, 800, 480 }, 1); CHECK(shows(t_nr), "C7 a picture of the processor is not covered by an older one from the double");
    CHECK(chip_draws(), "C8 (again)"); rrp_fb1_base_show(&OTHER); rrp_fb1_base_rects(&(rrp_rect){ 0, 0, 800, 480 }, 1); rrp_fb1_far_end(); CHECK(shows_all(t_other), "C8 another view takes the screen");
    for (int i = 0; i < 500 && GET(g_pic) != PIC_NONE; i++) usleep(1000);
    CHECK(fake_g2d.allocs == fake_g2d.frees && !fake_g2d.held, "C8 and all of the chip's memory is given back");
    rrp_fb1_base_show(&VIEW); CHECK(chip_draws() && log_has("CHIP_READY") == 1, "C9 the view comes back, and so does the chip");
    t_on = 0; chip_poll(); n = by_chip(); picture(++t_nr); CHECK(by_chip() == n && shows(t_nr), "C10 switched off in the menu: from the next picture on"); t_on = 1; chip_poll(); CHECK(chip_draws(), "C10 and on");
    rrp_fb1_far_end(); CHECK(shows(t_nr), "C11 the view ends first, its last picture stays"); int same2 = 1; for (int i = 0; i < 480 * 800; i++) same2 &= t_px[i] == shade(t_nr, i); CHECK(same2, "C11 and is whole in its own memory");
    rrp_fb1_base_hide(); CHECK(!t_lit, "C11 then the plane is dark");
    CHECK(!fake_g2d.foreign && !fake_g2d.outside && !log_has("CHIP_OFF"), "C12 one thread, inside its memory, no complaint");
    CHECK(fake_g2d.most <= 2 * (FB_ALL + 8192), "C12 two pictures of memory at most");
    chip_poll(); later(31000); chip_poll(); CHECK(log_has("CHIP_PICTURES s="), "C13 a line with the numbers");
}
static long t_most; static int timed(int nr) { struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); picture(nr); clock_gettime(CLOCK_MONOTONIC, &b); const long ms = (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000; if (ms > t_most) t_most = ms; return 1; }
/* Whatever is put up after the order got lost, it has to be there as it is when the order lands at last. what: 0 newer pictures, 1 menu, 2 box, 3 another view, 4 dark, 5 black, 6 a curtain (splash) */
static int t_painted; static int paint(void *arg, const uint16_t *next, uint16_t *strip, int y, int h, uint64_t (*m)[13]) { (void)arg; (void)next; (void)y; (void)m; (void)h; (void)strip; t_painted++; return 0; }
static void lost(int how, int what)
{
    char t[120]; static const char *W[] = { "a newer picture", "the menu", "a box", "another view", "nothing, the plane is dark", "black", "the view, then the menu, then newer pictures" }, *H[] = { "late", "half done", "without an end" };
    (void)paint;
    if (!chip_draws()) { CHECK(0, "L0 (it works first)"); return; }
    fake_g2d.how = how; fake_g2d.after = 0; timed(++t_nr);
    #define SAY(c, w) do { snprintf(t, sizeof t, "L %s, %s: %s", H[how - FG_LATE], W[what], w); CHECK(c, t); } while (0)
    SAY(shows(t_nr) && log_has("CHIP_OFF") == 1, "the picture is there all the same, one line in the log");
    SAY(t_most >= 35 && t_most < 400, "and nobody waited longer than the deadline and some");
    const int calls = fake_g2d.calls, frees = fake_g2d.frees; uint16_t *was = malloc(FB_ALL);
    for (int i = 0; i < 3; i++) picture(++t_nr);
    if (what == 1) rrp_fb1_show(&MENU);
    if (what == 2) { rrp_fb1_show(&BOX); picture(++t_nr); }
    if (what == 3) { rrp_fb1_base_show(&OTHER); rrp_fb1_base_rects(t_all, 32); rrp_fb1_far_end(); }
    if (what == 4) { rrp_fb1_far_end(); rrp_fb1_base_hide(); rrp_fb1_base_show(&OTHER); rrp_fb1_base_hide(); }
    if (what == 5) rrp_fb1_black();
    if (what == 6) { rrp_fb1_show(&MENU); picture(++t_nr); rrp_fb1_hide(); picture(++t_nr); }
    memcpy(was, scr, FB_ALL);
    SAY(fake_g2d.calls == calls && fake_g2d.frees == frees, "the chip is not asked again, and nothing it may still use is freed");
    if (what == 0) SAY(shows(t_nr), "newer pictures are on the screen");
    if (what == 1) SAY(shows_all(t_menu), "the menu is on the screen");
    if (what == 3) SAY(shows_all(t_other), "the other view is on the screen");
    if (what == 4) SAY(!t_lit && g_fd < 0, "the plane is off");
    if (how == FG_NO_END) land(0);           /* the library said no and the chip does it after all */
    else let_go();
    SAY(how == FG_NO_END || fake_g2d.landed == 1, "then the lost order lands");
    SAY(!memcmp(was, scr, FB_ALL), "and not one dot on the screen changes");
    if (what == 0) { for (int i = 0; i < 5; i++) picture(++t_nr); SAY(shows(t_nr) && by_chip() <= t_nr, "and the processor goes on"); }
    if (how != FG_NO_END) { SAY(!g_owed && log_has("CHIP_LATE") == 1, "it is said in the log, and the double gets no more copies"); }
    SAY(log_has("CHIP_OFF") == 1 && rrp_chip_double() == NULL, "off until power off, one line");
    free(was);
}
/* The menu and newer pictures come and go while the order lands: at the end the screen is right */
static _Atomic int t_stop; static void *flicker(void *a) { (void)a; while (!t_stop) {
    pthread_mutex_lock(&t_draw); rrp_fb1_show(&BOX); pthread_mutex_unlock(&t_draw); usleep(300);
    pthread_mutex_lock(&t_draw); rrp_fb1_hide(); pthread_mutex_unlock(&t_draw); usleep(300); } return NULL; }
static void storm(void)
{
    pthread_t th; CHECK(chip_draws(), "S0 (it works first)"); fake_g2d.how = FG_HALF; fake_g2d.after = 3; pthread_create(&th, NULL, flicker, NULL);
    for (int i = 0; i < 400 && GET(g_is) != CS_GONE; i++) { picture(++t_nr); usleep(500); }
    for (int i = 0; i < 10; i++) picture(++t_nr);
    fake_g2d.let_go = 1; for (int i = 0; i < 60; i++) { picture(++t_nr); usleep(500); }
    let_go(); t_stop = 1; pthread_join(th, NULL); picture(++t_nr); CHECK(log_has("CHIP_OFF") == 1, "S1 (the order was late)"); CHECK(shows(t_nr), "S1 a box comes and goes, pictures come, the lost order lands: at the end the screen is right");
}
static void starved(void)
{
    CHECK(chip_draws(), "T0 (it works first)"); t_hold = 1; pthread_kill(t_chip, SIGUSR1); int ok = 1; t_most = 0; for (int i = 0; i < 4; i++) { timed(++t_nr); ok &= shows(t_nr); }
    CHECK(ok && t_most < 38 && !log_has("CHIP_OFF"), "T1 its thread gets no time for four pictures: the processor draws them, soon, and that is all");
    t_hold = 0; usleep(20000); CHECK(chip_draws(), "T2 then the chip goes on"); t_hold = 1; pthread_kill(t_chip, SIGUSR1); for (int i = 0; i < 6; i++) { picture(++t_nr); ok &= shows(t_nr); } t_hold = 0; usleep(50000);
    CHECK(ok && log_has("CHIP_OFF its thread got no time") == 1 && shows(t_nr), "T3 five in a row: off until power off");
}
static void refused(const char *what, const char *line)
{
    char t[160]; int ok = 1; for (int i = 0; i < 60 && GET(g_is) != CS_GONE; i++) { picture(++t_nr); ok &= shows(t_nr); usleep(3000); }
    for (int i = 0; i < 5; i++) { picture(++t_nr); ok &= shows(t_nr); }
    snprintf(t, sizeof t, "R %s: the processor draws every picture, right", what); CHECK(ok && !by_chip(), t);
    snprintf(t, sizeof t, "R %s: the log says why, once", what); CHECK(log_has("CHIP_OFF") == 1 && log_has(line), t);
    if (!log_has(line)) for (int i = 0; i < h_nlog && i < 256; i++) printf("     %s\n", h_log[i]);
}
static void bounds(void)
{
    struct g2d_surface s = rrp_chip_rows(FB_AT, 0, 480); const struct rrp_chip_screen ok = { .at = FB_AT, .bytes = FB_ALL, .line = 1600, .w = 800, .h = 480, .all_w = 800, .all_h = 480, .bits = 16 };
    CHECK(rrp_chip_inside(&s, FB_AT, FB_ALL) && !rrp_chip_inside(&s, FB_AT, FB_ALL - 2), "B1 a whole picture fits to the last dot, and in one dot less it does not");
    CHECK(!rrp_chip_inside(&s, FB_AT, FB_ALL / 2) && !rrp_chip_inside(&s, FB_AT, FB_ALL * 3 / 4), "B2 the rows are in dots of two bytes: half of the memory is not enough (the earlier helper said yes)");
    s.format = G2D_RGBA; CHECK(!rrp_chip_inside(&s, FB_AT, FB_ALL) && rrp_chip_inside(&s, FB_AT, FB_ALL * 2), "B3 with four bytes to a dot it needs twice as much");
    s = rrp_chip_rows(FB_AT - 64, 0, 480); CHECK(!rrp_chip_inside(&s, FB_AT, FB_ALL), "B4 not before it"); s = rrp_chip_rows(FB_AT, 0, 481); CHECK(!rrp_chip_inside(&s, FB_AT, FB_ALL * 2), "B4 not more rows than there are");
    s = rrp_chip_rows(0xfffff000u, 0, 480); CHECK(!rrp_chip_inside(&s, 0xfffff000u, 0xfff), "B5 it does not go round at the end of the addresses");
    CHECK(!rrp_chip_screen_no(&ok), "B6 our plane"); struct rrp_chip_screen b;
    #define NO(f, v, t) b = ok; b.f = v; CHECK(rrp_chip_screen_no(&b) && !rrp_chip_screen_same(&ok, &b), "B7 refused: " t)
    NO(at, 0, "no address"); NO(at, FB_AT + 2, "an odd address"); NO(at, 0x02000000, "an address among the registers"); NO(at, 0x8ff80000u, "beyond the memory"); NO(bytes, FB_ALL - 1600, "too small"); NO(line, 800, "a row in dots");
    NO(line, 3200, "another row"); NO(w, 400, "another width"); NO(h, 300, "another height"); NO(all_w, 1024, "a wider one"); NO(y, 480, "moved"); NO(x, 16, "moved to the side"); NO(bits, 32, "32 bit"); NO(nonstd, 0x59565955, "YUV"); NO(red, 0x0005, "blue first");
}
int main(int argc, char **argv)
{
    static const struct { const char *name; int how, what; } LOST[] = { { "late", FG_LATE, 0 }, { "late_menu", FG_LATE, 1 }, { "late_box", FG_LATE, 2 }, { "late_view", FG_LATE, 3 }, { "late_dark", FG_LATE, 4 }, { "late_black", FG_LATE, 5 }, { "late_all", FG_LATE, 6 },
        { "half", FG_HALF, 0 }, { "half_menu", FG_HALF, 1 }, { "half_view", FG_HALF, 3 }, { "no_end", FG_NO_END, 0 }, { "no_end_menu", FG_NO_END, 1 } };
    static const struct { const char *name; int how; const char *line; } BAD[] = { { "another library", -1, "is another one" }, { "no memory", FG_NO_MEMORY, "no memory left" }, { "wrong pictures", FG_WRONG, "test picture was wrong" }, { "spills", FG_SPILLS, "wrote outside" },
        { "does not open", FG_NOT_OPEN, "cannot be opened" }, { "refuses", FG_REFUSES, "refused the test picture" }, { "never answers", FG_HANGS, "no answer" }, { "another screen", -2, "sees another screen" }, { "another address", -3, "at another place" }, { "another size", -4, "of another length" } };
    (void)argc; (void)argv; setvbuf(stdout, NULL, _IONBF, 0);
    extern pid_t fork(void); extern pid_t waitpid(pid_t, int *, int); int n = 0;
    #define ALONE(code) do { fflush(stdout); const pid_t p = fork(); if (!p) { fails = 0; strcpy(t_dev, "/tmp/xrr_chip.XXXXXX"); code; unlink(t_dev); fflush(stdout); _exit(fails ? 1 : 0); } int st = 0; waitpid(p, &st, 0); n++; if (st) { fails++; printf("FAIL part %d ended with %x\n", n, st); } } while (0)
    ALONE(bounds());
    ALONE({ begin(); works(); });
    for (unsigned i = 0; i < sizeof LOST / sizeof *LOST; i++) ALONE({ begin(); lost(LOST[i].how, LOST[i].what); });
    ALONE({ begin(); storm(); });
    ALONE({ begin(); starved(); });
    for (unsigned i = 0; i < sizeof BAD / sizeof *BAD; i++) ALONE({
        begin(); const int how = BAD[i].how; static uint8_t elsewhere[FB_ALL];
        if (how >= 0) fake_g2d.how = how; if (how == -1) t_no_library = 1; if (how == -2) fake_g2d_plane(FB_AT, FB_ALL, elsewhere); if (how == -3) t_fix.smem_start = 0; if (how == -4) t_fix.line_length = 800;
        if (how == FG_HANGS) { for (int k = 0; k < 20; k++) { picture(++t_nr); usleep(1000); } later(2500); chip_poll(); CHECK(log_has("CHIP_DEAD no answer to g2d_finish"), "R never answers: and which call"); }
        refused(BAD[i].name, BAD[i].line); });
    checks += n; RESULT();
}
