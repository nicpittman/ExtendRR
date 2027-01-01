/* splash_shot.c -- ExtendRR: what the screen shows at this moment, for the start animation.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player has several pages in fb0, shows one of them and draws into another. The one that shows is read. If it has turned to another one
 * meanwhile, that one is read: it has just come, so nobody draws into it. No half of the next picture, and no waiting. What we have over it
 * (a view, the menu) comes on top. It only reads.
 */
#include "../../core/xrr.h"
#include "../../platform/display.h"
#include "splash.h"
#include <linux/fb.h>
extern int dev_ioctl(int fd, unsigned long req, ...) __asm__("ioctl");       /* the device's, as in display.c */

#define SPD_LINE 800
#define TIMES 3

static int page(int fd, const struct fb_var_screeninfo *var, const struct fb_fix_screeninfo *fix, uint16_t *img)
{
    const size_t line = fix->line_length, off = (size_t)var->yoffset * line + (size_t)var->xoffset * 2;
    int ok = var->bits_per_pixel == 16 && var->xres == SPD_LINE && var->yres == 480 && line >= SPD_LINE * 2 && off + line * 479 + SPD_LINE * 2 <= fix->smem_len;
    for (int y = 0; ok && y < 480; y++) ok = pread(fd, img + y * SPD_LINE, SPD_LINE * 2, (off_t)(off + (size_t)y * line)) == SPD_LINE * 2;
    return ok ? 0 : -1;
}
static char g_said[96];
const char *splash_shot_said(void) { return g_said[0] ? g_said : NULL; }
int splash_shot(uint16_t *img)
{
    g_said[0] = 0;
    char file[128] = "", what[96];
    if (rrp_fb1_covers() && rrp_fb1_curtain_next() < 0) return rrp_fb1_overlay(img, what, sizeof what) ? 0 : -1;      /* nothing of the player's can be seen */
    const char *dev = xrr_cfg("browse_fb0", file, sizeof file) && file[0] == '/' ? file : "/dev/fb0";      /* the bench: a file */
    const int fd = open(dev, O_RDONLY);
    if (fd < 0) { xrr_log("SPLASH_SHOT open %s failed errno=%d", dev, errno); return -1; }
    struct fb_var_screeninfo var, now; struct fb_fix_screeninfo fix;
    const long from = xrr_now_ms();
    int rc = -1, n = 0;
    if (dev_ioctl(fd, FBIOGET_VSCREENINFO, &var) || dev_ioctl(fd, FBIOGET_FSCREENINFO, &fix)) {
        memset(&var, 0, sizeof var); memset(&fix, 0, sizeof fix);
        var.xres = SPD_LINE; var.yres = 480; var.bits_per_pixel = 16; fix.line_length = SPD_LINE * 2; fix.smem_len = SPD_LINE * 2 * 480;
    }
    for (int more = 1; more && n < TIMES; var = now) {
        n++;
        if ((rc = page(fd, &var, &fix, img))) break;
        more = !dev_ioctl(fd, FBIOGET_VSCREENINFO, &now) && now.yoffset != var.yoffset;
        if (!more) break;
    }
    close(fd);
    if (rc) { xrr_log("SPLASH_SHOT no picture: %ux%u bpp=%u line=%u", var.xres, var.yres, var.bits_per_pixel, fix.line_length); return -1; }
    snprintf(g_said, sizeof g_said, "SPLASH_SHOT page %u, read %d x, %ld ms", var.yoffset, n, xrr_now_ms() - from);
    if (rrp_fb1_curtain_next() < 0) rrp_fb1_overlay(img, what, sizeof what);
    return 0;
}
