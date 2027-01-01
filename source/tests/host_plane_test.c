/* host_plane_test.c -- ExtendRR: one full screen in place of another (src/platform/display.c), on a plane that is only a file here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Between two pictures of the whole screen the plane must not go dark: the player's own screen would flash through. See tests/host.h.
 */
#include "host.h"
#undef uint32_t
#include <fcntl.h>
#include <linux/fb.h>
#include <stdarg.h>
#include <linux/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
static struct fb_var_screeninfo t_var; static struct fb_fix_screeninfo t_fix; static char t_dev[] = "/tmp/xrr_plane.XXXXXX";
struct t_ga { int enable; int alpha; };
int ioctl(int fd, unsigned long req, ...);      /* display.c calls this one */
static int t_lit, t_darks, t_modes, t_alpha;
int ioctl(int fd, unsigned long req, ...)
{
    va_list ap; va_start(ap, req); void *arg = va_arg(ap, void *); va_end(ap);
    if (req == FBIOGET_VSCREENINFO) memcpy(arg, &t_var, sizeof t_var);
    else if (req == FBIOGET_FSCREENINFO) memcpy(arg, &t_fix, sizeof t_fix);
    else if (req == FBIOPUT_VSCREENINFO) {
        memcpy(&t_var, arg, sizeof t_var); t_modes++; t_fix.line_length = t_var.xres_virtual * 2;
        const unsigned need = t_fix.line_length * t_var.yres_virtual; if (need > t_fix.smem_len) t_fix.smem_len = need;
        if (ftruncate(fd, t_fix.smem_len)) return -1;
    }
    else if (req == FBIOBLANK) { const int on = (int)(intptr_t)arg == FB_BLANK_UNBLANK; if (t_lit && !on) t_darks++; t_lit = on; }
    else if (req == _IOW('F', 0x21, struct t_ga)) t_alpha = ((int *)arg)[1];
    return 0;
}
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
void xrr_stock_whole(void) {}
int xrr_screen_resting(void) { return 0; }
int xrr_mods_on(void) { return 1; }
#include "../src/platform/display.c"
/* The graphics chip has a test of its own (host_chip_test.c): here there is none */
uint16_t *rrp_chip_double(void) { return NULL; }
void rrp_chip_double_back(void) {}
int rrp_chip_copy(const struct rrp_chip_screen *s, int from, int to) { (void)s; (void)from; (void)to; return CHIP_NO; }
int rrp_chip_prove(const struct rrp_chip_screen *s, const uint16_t *fb) { (void)s; (void)fb; return -1; }
int rrp_chip_screen_same(const struct rrp_chip_screen *a, const struct rrp_chip_screen *b) { (void)a; (void)b; return 0; }
void rrp_chip_count(int by_chip, uint32_t own_us) { (void)by_chip; (void)own_us; }
uint32_t rrp_chip_own_us(void) { return 0; }

static uint16_t t_view[480][800], t_menu[480][800], t_strip[300][800], t_box[100][400], t_list[480][800];
static void fill(uint16_t *p, int n, uint16_t c) { while (n--) *p++ = c; }
static int seen(int y, uint16_t c) { for (int x = 0; x < 800; x += 7) if (g_fb[y * (int)g_stride + x] != c) return 0; return 1; }
int main(void)
{
    int fd = mkstemp(t_dev); if (fd < 0 || ftruncate(fd, 460800)) return 2;
    close(fd); rrp_fb1_set_device(t_dev);
    t_var.xres = 240; t_var.yres = 320; t_var.xres_virtual = 240; t_var.yres_virtual = 960; t_var.bits_per_pixel = 16; t_fix.smem_len = 460800; t_fix.line_length = 480;
    fill(t_view[0], 480 * 800, 0x1111); fill(t_menu[0], 480 * 800, 0x2222); fill(t_list[0], 480 * 800, 0x6666); fill(t_strip[0], 300 * 800, 0x3333); fill(t_box[0], 100 * 400, 0x4444);
    const rrp_view base = { 800, 480, 0, 0, 255, t_view[0], NULL, "CDJ View", 0 }, menu = { 800, 480, 0, 0, 255, t_menu[0], NULL, "menu", 0 },
                   strip = { 800, 300, 0, 0, 255, t_strip[0], NULL, "strip", 0 }, box = { 400, 100, 200, 100, 255, t_box[0], NULL, "box", 0 }, veil = { 800, 480, 0, 0, 128, t_menu[0], NULL, "veil", 0 };
    CHECK(!rrp_fb1_base_show(&base) && t_lit && seen(0, 0x1111) && seen(479, 0x1111), "PL1 CDJ View has the plane");
    if (fails) for (int i = 0; i < h_nlog; i++) printf("     %s\n", h_log[i]);
    t_darks = t_modes = 0;
    CHECK(!rrp_fb1_show(&menu) && t_lit && seen(0, 0x2222) && seen(479, 0x2222) && !strcmp(rrp_fb1_lit(), "menu"), "PL2 the menu over the whole screen is there");
    CHECK(!t_darks && !t_modes, "PL2 and the plane was lit all the time, in one mode: nothing of the player's screen in between");
    CHECK(rrp_fb1_base_rects(NULL, 0) == 1, "PL2 CDJ View waits meanwhile");
    fill(t_view[0], 480 * 800, 0x5555); rrp_fb1_hide();
    CHECK(t_lit && !t_darks && !t_modes && seen(0, 0x5555) && seen(479, 0x5555) && !strcmp(rrp_fb1_lit(), "CDJ View") && !rrp_fb1_base_rects(NULL, 0), "PL3 the menu closes: CDJ View as it is now, and again never dark");
    int ok = 1; for (int i = 0; i < 20; i++) { ok &= !rrp_fb1_show(&menu) && seen(200, 0x2222); rrp_fb1_hide(); ok &= seen(200, 0x5555); }
    CHECK(ok && !t_darks && !t_modes, "PL4 twenty times in a row");
    CHECK(!rrp_fb1_show(&box) && g_fb[150 * (int)g_stride + 300] == 0x4444 && seen(300, 0x5555) && !t_darks, "PL5 a box still lies over CDJ View"); rrp_fb1_hide(); CHECK(seen(150, 0x5555), "PL5 and goes");
    CHECK(!rrp_fb1_show(&strip) && t_var.yres == 300 && t_lit && t_darks == 1, "PL6 a picture that leaves a part of the player's screen free has its own mode, as before");
    rrp_fb1_hide(); CHECK(t_var.yres == 480 && t_lit && seen(479, 0x5555), "PL6 and CDJ View comes back after it");
    CHECK(!rrp_fb1_show(&veil) && t_alpha == 128, "PL7 a picture that is seen through is not taken for a whole one"); rrp_fb1_hide(); CHECK(t_alpha == 255 && seen(10, 0x5555), "PL7 and nothing of that stays");
    CHECK(!rrp_fb1_show(&menu), "PL8 (the menu again)"); rrp_fb1_base_hide(); CHECK(t_lit && seen(5, 0x2222), "PL8 CDJ View goes under the menu: the menu stays");
    /* the menu and the song list, with no hide() in between, over the player's own screen and over CDJ View */
    const rrp_view list = { 800, 480, 0, 0, 255, t_list[0], NULL, "list", 0 };
    t_darks = t_modes = 0; ok = 1; for (int i = 0; i < 10; i++) { ok &= !rrp_fb1_show(&list) && seen(479, 0x6666); ok &= !rrp_fb1_show(&menu) && seen(479, 0x2222); }
    CHECK(ok && t_lit && !t_darks && !t_modes, "PL9 menu, list, menu: one over the other, never dark");
    CHECK(!rrp_fb1_show(&box) && t_lit && t_var.yres == 100, "PL9 a small one after a whole one gets a plane of its size"); CHECK(!rrp_fb1_show(&menu) && t_lit && seen(479, 0x2222), "PL9 and back");
    rrp_fb1_base_show(&base); rrp_fb1_hide(); t_darks = t_modes = 0; rrp_fb1_show(&menu); rrp_fb1_show(&list); CHECK(seen(0, 0x6666) && !t_darks, "PL10 the same with CDJ View under it");
    rrp_fb1_hide(); CHECK(seen(0, 0x5555) && !t_darks && !t_modes, "PL10 which is there again at the end");
    const rrp_view low = { 200, 60, 500, 400, 255, t_box[0], NULL, "low", 0 }; rrp_fb1_show(&box); rrp_fb1_show(&low);
    CHECK(g_fb[150 * (int)g_stride + 300] == 0x5555 && g_fb[420 * (int)g_stride + 600] == 0x4444 && !t_darks, "PL11 one box after another over CDJ View: nothing of the first one stays"); rrp_fb1_hide(); CHECK(seen(420, 0x5555), "PL11 nor of the second");
    /* ExtendRR sleep: the plane is left as it is, and what came meanwhile is there afterwards */
    rrp_fb1_sleep(1); ok = !rrp_fb1_show(&box); rrp_fb1_present(); CHECK(ok && rrp_fb1_asleep() && seen(150, 0x5555), "PL12 asleep: a picture is remembered, and nothing is drawn");
    rrp_fb1_sleep(0); rrp_fb1_present(); CHECK(g_fb[150 * (int)g_stride + 300] == 0x4444 && !rrp_fb1_asleep(), "PL12 awake: there it is"); rrp_fb1_hide();
    rrp_fb1_show(&menu); rrp_fb1_base_hide();
    rrp_fb1_hide(); CHECK(!t_lit && g_fd < 0 && t_var.xres == 240 && t_var.yres_virtual == 960, "PL8 nothing of ours is up: the plane is dark, in the mode it had at power-on");
    unlink(t_dev);
    RESULT();
}
