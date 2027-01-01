/* display.c -- ExtendRR platform: fb1 owner.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Moved unchanged from src/mods/menu/menu.c in d19 (d05-d18c behaviour). The
 * log lines keep their MENU_FB1 names so logs stay comparable across builds.
 * Closing blanks fb1, moves it back to 0,0 and restores its old mode (moving
 * it first fixes d05's 240x300 read-back: the driver clipped the old 240x320
 * mode at y = 180).
 */
#include "../core/xrr.h"
#include "display.h"
#include "chip.h"
#include "stockrest.h"
#include "screenrest.h"
#include "../core/xrr_guard.h"
#include <linux/fb.h>
#include <asm-generic/ioctl.h>
/* plain ioctl from the device's glibc 2.13 (the host headers would redirect
 * to __ioctl_time64, which the RR doesn't have) */
extern int dev_ioctl(int fd, unsigned long req, ...) __asm__("ioctl");
#define ioctl dev_ioctl

struct mxcfb_pos { uint16_t x, y; };
struct mxcfb_gbl_alpha { int enable; int alpha; };
#define MXCFB_SET_GBL_ALPHA   _IOW('F', 0x21, struct mxcfb_gbl_alpha)
struct mxcfb_color_key { int enable; uint32_t color_key; };
#define MXCFB_SET_CLR_KEY     _IOW('F', 0x22, struct mxcfb_color_key)      /* handled by the player's kernel (read in it: next to GBL_ALPHA) */
#define MXCFB_SET_OVERLAY_POS _IOWR('F', 0x24, struct mxcfb_pos)

static int g_fd = -1;
static struct fb_var_screeninfo g_orig;
static uint16_t *g_fb;
static size_t g_fblen;
static unsigned g_stride;
static char g_dump[128];                     /* bench: draw into this file instead */
static char g_fbdev[128] = "/dev/fb1";       /* bench: menu_fb = fake device */
static rrp_view g_v;                         /* the view shown (or being shown) */
static int g_shown;                          /* fb1 shows g_v */
static rrp_view g_base;                      /* CDJ View's picture (display.h: who owns fb1) */
static int g_base_want, g_base_on;           /* it wants the plane; it has it, and g_v is painted into it */
static int g_curtain;                        /* the start animation has all of the plane (display.h) */
static long g_c_since;                       /* it began then; 0 = there is none */
static char g_c_who[96];                     /* who took it away, "" = its owner */
static int g_c_alpha;                        /* how much of it is seen, 0 .. 255 */
static int g_night;                          /* that is no animation but the black picture of Auto screen off: g_shown and g_v stay as they are, for afterwards */
static int g_needs;                          /* and what is under it is needed soon; until then the base rests */
static uint32_t g_under[480][RRP_MARKS];     /* what the base has changed under the curtain and nobody has drawn yet */
static long g_hold;                          /* until then the base waits for it (ms); 0 = it does not */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;     /* everything above, and the plane */
static volatile int g_asleep;                /* rrp_fb1_sleep. Not under the lock */
void rrp_fb1_sleep(int on) { __atomic_store_n(&g_asleep, on, __ATOMIC_RELEASE); }
int rrp_fb1_asleep(void) { return __atomic_load_n(&g_asleep, __ATOMIC_ACQUIRE); }

/* The last way out (display.h). No lock: who hangs may have it. What the plane holds stays, and its owner puts it in order once
 * it goes on: closing is right for a dark plane too, and a new picture lights it again. */
static volatile int g_dark;
static volatile unsigned g_nr, g_v_nr, g_base_nr, g_c_nr;         /* display.h rrp_fb1_lit_nr */
unsigned rrp_fb1_last_nr(void) { return g_nr; }
unsigned rrp_fb1_lit_nr(void) { return g_curtain ? g_c_nr : g_base_on ? g_base_nr : g_shown || !g_base_want || g_v_nr > g_base_nr ? g_v_nr : g_base_nr; }      /* neither is up: it comes or goes just now, the later one of the two */
const char *rrp_fb1_lit(void) { return g_fd < 0 || g_dark ? NULL : g_curtain ? g_night ? "black" : "start animation" : g_base_on ? g_base.name : g_shown ? g_v.name : "a picture that never came"; }
void rrp_fb1_dark(void)
{
    int fd = g_fd;
    g_dark = 1;
    if (fd >= 0) ioctl(fd, FBIOBLANK, FB_BLANK_POWERDOWN);
}
int rrp_fb1_covers(void) { return g_fd >= 0 && !g_dark && (g_base_on || (g_shown && g_v.w >= 800 && !g_v.see && g_v.h >= 480 && g_v.alpha >= 255)); }
int rrp_fb1_curtain_up(void) { return g_curtain && !g_night; }
int rrp_fb1_black_up(void) { return g_curtain && g_night; }
static void light(void)                      /* locked */
{
    if (!g_dark || !xrr_mods_on()) return;
    g_dark = 0;
    if (g_fd >= 0) ioctl(g_fd, FBIOBLANK, FB_BLANK_UNBLANK);
}

void rrp_fb1_set_device(const char *dev) { snprintf(g_fbdev, sizeof g_fbdev, "%s", dev); }

/* The display unit reads its pictures in steps of 8 pixels. 25 December, on a unit: a box of 538 beside the stock screen, and all of the
 * screen flashed, also long after it was gone; 536, 400 and 104 never did that (*unconfirmed* that this was why). So the plane is always
 * that wide, whatever a view asks for: what is left over goes on in the view's own last colour, at its edges. */
#define PLANE_STEP 8
static int g_lead, g_wide = 800;             /* columns of the plane before the view's first one; all of them */
static int plane_x(const rrp_view *v, int *w)
{
    *w = (v->w + PLANE_STEP - 1) / PLANE_STEP * PLANE_STEP;
    return v->x + *w > 800 && *w <= 800 ? 800 - *w : v->x;
}
/* ---- the graphics chip (chip.h). Everything that is written on the plane goes through put() ----
 * g_owed: an order to the chip has no answer. It copies the double to the plane whenever it likes, so the double gets everything first. */
static uint16_t *g_double, *g_owed;
struct band { int from, to; };               /* rows from .. to - 1 */
static const struct band NONE;
static struct band g_far, g_fresh, g_late;   /* the base's rows that are in the double and not in its px. Those of the picture that is drawn and not shown yet. What the lost order copies */
static int g_drawn;                          /* there is such a picture */
static void put(uint16_t *to, const uint16_t *from, size_t n)
{
    const size_t at = (size_t)(to - g_fb);
    if (g_owed && at + n <= CHIP_DOTS) { memcpy(g_owed + at, from, n * 2); __sync_synchronize(); }
    memcpy(to, from, n * 2);
}
static void one_colour(uint16_t *to, uint16_t c, int n) { uint16_t row[800]; for (int i = 0; i < n && i < 800; i++) row[i] = c; put(to, row, (size_t)(n < 800 ? n : 800)); }
static const uint16_t *base_row(int j) { return (j >= g_far.from && j < g_far.to ? g_double : g_base.px) + j * 800; }
static void home(struct band b)                   /* locked. Back into the base's own px: 9 ms for all of it, so only when the chip fails or something else comes up */
{
    if (b.to > b.from) memcpy((uint16_t *)(uintptr_t)g_base.px + b.from * 800, g_double + b.from * 800, (size_t)(b.to - b.from) * 800 * 2);
}
/* locked. A curtain comes: its owner reads the base's px. While a picture is being drawn px belongs to the view's thread, and it brings the rows home itself (far_show) */
static void home_all(void) { if (!g_drawn) { home(g_far); g_far = NONE; } }
static void row_out(uint16_t *to, const uint16_t *from, int w)
{
    if (g_lead) one_colour(to, from[0], g_lead);
    put(to + g_lead, from, (size_t)w);
    if (g_wide > g_lead + w) one_colour(to + g_lead + w, from[w - 1], g_wide - g_lead - w);
}
static void first_of(const rrp_view *v, int W)            /* each size once, also of those that say nothing: what a unit's screen makes of one is known only there */
{
    static uint32_t seen[24]; const uint32_t is = (uint32_t)W << 16 | (uint32_t)v->h; unsigned i = 0;
    while (i < 24 && seen[i] && seen[i] != is) i++;
    if (i == 24 || seen[i]) return;
    seen[i] = is; xrr_log("MENU_FB1 first %dx%d at %d,%d: %s, %d wide", W, v->h, v->x, v->y, v->name, v->w);
}

static int alone(const rrp_view *v) { return v->w >= 800 && !v->see; }       /* over the stock screen, never over the base. One that is see-through is only as wide as the screen: what is under it goes on */

static int curtain_gone(const char *who, const char *name);
static void plane_alpha(int alpha)           /* locked */
{
    struct mxcfb_gbl_alpha ga = { 1, alpha < 0 ? 0 : alpha > 255 ? 255 : alpha };
    if (g_fd >= 0) ioctl(g_fd, MXCFB_SET_GBL_ALPHA, &ga);
}

/* f over b, a = 0..32 of 32 */
static uint16_t blend(uint16_t f, uint16_t b, unsigned a)
{
    uint32_t x = (f | (uint32_t)f << 16) & 0x07e0f81fu, y = (b | (uint32_t)b << 16) & 0x07e0f81fu;
    x = ((x * a + y * (32 - a)) >> 5) & 0x07e0f81fu;
    return (uint16_t)(x | x >> 16);
}
/* ---- a sign over all of it (display.h). Its rows are taken from its own picture, so nothing is drawn twice ---- */
static rrp_sign g_sign;
static int g_sign_up;
static const uint16_t *sign_row(int base, int j)         /* locked. Line j of the screen, all 800 of it; NULL = the sign is not there */
{
    int y = base ? g_sign.y_base : g_sign.y_view;
    return g_sign_up && j >= y && j < y + g_sign.h ? g_sign.px + (j - y) * 800 : NULL;
}
/* ---- a small picture over it (display.h) ---- */
static rrp_decal g_decal;
static int g_decal_up, g_decal_base;                     /* it was put over the base, or over the view: never over the other one */
static int decal_at(int base, int j) { return g_decal_up && g_decal_base == base && j >= g_decal.y && j < g_decal.y + g_decal.h; }
static void decal_row(uint16_t *row, int x, int w, int j)      /* locked. row: line j of the screen, w pixels from x */
{
    const rrp_decal *d = &g_decal; const uint16_t *px = d->px + (j - d->y) * d->w; const uint8_t *c = d->cover + (j - d->y) * d->w;
    const int i0 = x > d->x ? x : d->x, i1 = x + w < d->x + d->w ? x + w : d->x + d->w;
    for (int i = i0; i < i1; i++) { const unsigned a = c[i - d->x]; if (a) row[i - x] = a >= 32 ? px[i - d->x] : blend(px[i - d->x], row[i - x], a); }
}
static const uint16_t *whole_row(int base, const uint16_t *px, int j)      /* locked. Line j of a picture as wide as the screen, with what lies over it */
{
    static uint16_t row[800];
    const uint16_t *sign = sign_row(base, j);
    if (sign || !decal_at(base, j)) return sign ? sign : px;
    memcpy(row, px, sizeof row); decal_row(row, 0, 800, j);
    return row;
}
static void under(int x, int y, int w, int h)      /* the base has changed there, and the curtain hides it: inside the picture, w and h > 0 */
{
    uint32_t m[RRP_MARKS] = { 0 };
    for (int i = x >> 2; i <= (x + w - 1) >> 2; i++) m[i >> 5] |= 1u << (i & 31);
    for (int j = y; j < y + h; j++) for (int i = 0; i < RRP_MARKS; i++) g_under[j][i] |= m[i];
}
/* this part of the 800 x 480 plane: the base, and the view over it */
static void compose(int x, int y, int w, int h)
{
    static uint16_t row[800];
    const rrp_view *v = &g_v;
    unsigned a = ((unsigned)v->alpha + 4) / 8;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (w > g_base.w - x) w = g_base.w - x;
    if (h > g_base.h - y) h = g_base.h - y;
    if (!g_fb || w <= 0) return;
    if (g_curtain) { under(x, y, w, h); return; }
    int i0 = x > v->x ? x : v->x, i1 = x + w < v->x + v->w ? x + w : v->x + v->w;
    for (int j = y; j < y + h; j++) {
        const uint16_t *from = base_row(j) + x, *sign = sign_row(1, j);
        if (sign) from = sign + x;
        else if (g_shown && j >= v->y && j < v->y + v->h && i0 < i1) {      /* put together first: no flicker on the live plane */
            const uint16_t *over = v->px ? v->px + (j - v->y) * v->w : NULL;
            memcpy(row, from, (size_t)w * 2);
            for (int i = i0; i < i1; i++) if (!v->see || !over || over[i - v->x]) row[i - x] = !over ? blend(RRP_VEIL, row[i - x], a) : a >= 32 ? over[i - v->x] : blend(over[i - v->x], row[i - x], a);
            from = row;
        }
        if (!sign && decal_at(1, j)) { if (from != row) memcpy(row, from, (size_t)w * 2); decal_row(row, x, w, j); from = row; }
        put(g_fb + (unsigned)j * g_stride + x, from, (size_t)w);
    }
}

static uint16_t g_plain = RRP_VEIL;          /* the one colour of a view without px */
static int g_keyed;                          /* the plane has its see-through colour now */
static int see(int fd, int on) { struct mxcfb_color_key k = { on, 0 }; const int rc = ioctl(fd, MXCFB_SET_CLR_KEY, &k); if (!rc) g_keyed = on; return rc; }
int rrp_fb1_sees(void)
{
    static int is = -1;
    if (is >= 0) return is;
    pthread_mutex_lock(&g_mx);
    if (is < 0) {
        const int fd = open(g_fbdev, O_RDWR); struct mxcfb_color_key off = { 0, 0 }; const int rc = fd < 0 ? -1 : ioctl(fd, MXCFB_SET_CLR_KEY, &off);      /* off is what it is already */
        if (fd >= 0) close(fd);
        is = rc == 0; xrr_log("MENU_FB1 see-through: the driver says %s", is ? "yes" : "no");
    }
    pthread_mutex_unlock(&g_mx);
    return is;
}
static int parts(const rrp_view *v)          /* only what has changed. 0 = not this view */
{
    rrp_rect r[8]; int n;
    if (!v->parts || !g_fb || g_dump[0] || !v->px || alone(v)) return 0;
    if (v->render) v->render();
    n = v->parts(r, 8);
    for (int i = 0; i < n; i++) {
        if (r[i].x < 0 || r[i].y < 0 || r[i].w <= 0 || r[i].x + r[i].w > v->w || r[i].y + r[i].h > v->h) continue;
        for (int y = r[i].y; y < r[i].y + r[i].h; y++) put(g_fb + (unsigned)y * g_stride + g_lead + r[i].x, v->px + y * v->w + r[i].x, (size_t)r[i].w);
    }
    return 1;
}
static void present(const rrp_view *v)       /* render and copy v: the whole plane is its */
{
    if (v->render) v->render();
    size_t bytes = (size_t)v->w * v->h * 2;
    if (g_dump[0]) {
        if (!v->px) return;
        char tmp[140]; snprintf(tmp, sizeof tmp, "%s.tmp", g_dump);
        int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) { ssize_t wr = write(fd, v->px, bytes); close(fd); if (wr == (ssize_t)bytes) rename(tmp, g_dump); }
        return;
    }
    if (!g_fb) return;
    if (!v->px) { for (int j = 0; j < v->h; j++) one_colour(g_fb + (unsigned)j * g_stride, g_plain, g_wide); return; }
    for (int j = 0; j < v->h; j++) {
        const uint16_t *from = v == &g_base ? base_row(j) : v->px + j * v->w;
        row_out(g_fb + (unsigned)j * g_stride, alone(v) ? whole_row(v == &g_base, from, v->y + j) : from, v->w);
    }
}
static void sign_paint(int y, int h)         /* locked. These lines of the screen again, nothing is rendered for it */
{
    if (g_base_on) { compose(0, y, 800, h); return; }
    if (!g_fb || g_curtain || !g_shown || !alone(&g_v)) return;
    for (int j = y < g_v.y ? g_v.y : y; j < y + h && j < g_v.y + g_v.h; j++) put(g_fb + (unsigned)(j - g_v.y) * g_stride, whole_row(0, g_v.px + (j - g_v.y) * 800, j), 800);
}
static int sign_room(void) { return g_base_on ? RRP_SIGN_BASE : g_shown && alone(&g_v) && !g_dump[0] ? RRP_SIGN_VIEW : RRP_SIGN_NOWHERE; }
int rrp_fb1_sign(const rrp_sign *s)
{
    pthread_mutex_lock(&g_mx);
    if (s && !s->yields) curtain_gone("a warning: ", s->name);      /* it comes first */
    int was = g_sign_up, y = g_base_on ? g_sign.y_base : g_sign.y_view, h = g_sign.h;
    g_sign_up = s != NULL;
    if (s) { g_sign = *s; g_sign.name = NULL; }
    if (was) sign_paint(y, h);
    if (s) sign_paint(g_base_on ? s->y_base : s->y_view, s->h);
    int room = sign_room();
    pthread_mutex_unlock(&g_mx);
    return room;
}
static void decal_paint(const rrp_decal *d, int base)      /* locked. These lines again, if the screen still shows what it was put over */
{
    if (g_base_on != base) return;
    if (base) compose(d->x, d->y, d->w, d->h); else sign_paint(d->y, d->h);
}
int rrp_fb1_decal(const rrp_decal *d)
{
    pthread_mutex_lock(&g_mx);
    const rrp_decal old = g_decal; const int was = g_decal_up, on = g_decal_base, room = sign_room();
    g_decal_up = d != NULL && room != RRP_SIGN_NOWHERE;
    if (d) { g_decal = *d; g_decal_base = room == RRP_SIGN_BASE; }
    if (was && !(g_decal_up && on == g_decal_base && old.x == d->x && old.y == d->y && old.w == d->w && old.h == d->h)) decal_paint(&old, on);
    if (g_decal_up) decal_paint(&g_decal, g_decal_base);
    pthread_mutex_unlock(&g_mx);
    return room;
}
int rrp_fb1_sign_room(void) { return sign_room(); }         /* a look without the lock, as rrp_fb1_covers: a key asks it, and the view's thread may hold the lock for a whole picture */

static int plane_open(const rrp_view *v)
{
    int W, H = v->h, X = plane_x(v, &W), Y = v->y;
    g_dump[0] = 0; g_dark = 0;
    if (xrr_cfg("menu_dump", g_dump, sizeof g_dump) && g_dump[0] == '/') { if (!v->quiet) xrr_log("MENU_SHOWN bench: drawing %dx%d to %s", W, H, g_dump); return 0; }
    g_dump[0] = 0;
    int fd = open(g_fbdev, O_RDWR);
    if (fd < 0) { xrr_log("MENU_FB1 open failed errno=%d -- menu not shown", errno); return -1; }
    struct fb_var_screeninfo var; struct fb_fix_screeninfo fix;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &var) || ioctl(fd, FBIOGET_FSCREENINFO, &fix)) {
        xrr_log("MENU_FB1 get info failed -- menu not shown"); close(fd); return -1;
    }
    if (!v->quiet) xrr_log("MENU_FB1 before: id='%.16s' smem=%u line=%u var %ux%u virt %ux%u bpp=%u",
            fix.id, fix.smem_len, fix.line_length, var.xres, var.yres, var.xres_virtual, var.yres_virtual, var.bits_per_pixel);
    unsigned smem0 = fix.smem_len;
    g_orig = var;
    struct fb_var_screeninfo n = var;
    n.xres = n.xres_virtual = W; n.yres = n.yres_virtual = H; n.xoffset = n.yoffset = 0;
    n.bits_per_pixel = 16; n.activate = FB_ACTIVATE_NOW;
    int rp = ioctl(fd, FBIOPUT_VSCREENINFO, &n);
    if (rp) { xrr_log("MENU_FB1 set %dx%d rc=%d errno=%d -- menu not shown", W, H, rp, errno); ioctl(fd, FBIOPUT_VSCREENINFO, &g_orig); close(fd); return -1; }
    memset(&fix, 0, sizeof fix);
    int rf = ioctl(fd, FBIOGET_FSCREENINFO, &fix);
    if (fix.smem_len != smem0 && !v->quiet) xrr_log("MENU_FB1 set %dx%d: driver grew smem %u -> %u", W, H, smem0, fix.smem_len);
    if (rf || fix.line_length < (unsigned)W * 2 || fix.smem_len < fix.line_length * (unsigned)H) {
        xrr_log("MENU_FB1 too little memory after set %dx%d: smem=%u line=%u need %u -- not shown", W, H, fix.smem_len, fix.line_length, fix.line_length * (unsigned)H);
        ioctl(fd, FBIOPUT_VSCREENINFO, &g_orig); close(fd); return -1;
    }
    struct mxcfb_pos pos = { X, Y };
    int rpos = ioctl(fd, MXCFB_SET_OVERLAY_POS, &pos);
    struct mxcfb_gbl_alpha ga = { 1, v->alpha };
    int ra = ioctl(fd, MXCFB_SET_GBL_ALPHA, &ga);
    int ea = ra ? errno : 0;
    if (v->see && see(fd, 1)) { xrr_log("MENU_FB1 see-through: errno=%d -- not shown", errno); ioctl(fd, FBIOPUT_VSCREENINFO, &g_orig); close(fd); return -1; }
    g_fblen = fix.smem_len;
    void *m = mmap(NULL, g_fblen, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED) {
        xrr_log("MENU_FB1 mmap failed -- menu not shown"); if (g_keyed) see(fd, 0);
        ioctl(fd, FBIOPUT_VSCREENINFO, &g_orig); close(fd); return -1;
    }
    g_fd = fd; g_fb = m; g_stride = fix.line_length / 2; g_lead = v->x - X; g_wide = W; first_of(v, W);
    present(v);
    int ru = ioctl(fd, FBIOBLANK, FB_BLANK_UNBLANK);
    if (!v->quiet || rpos || ra || ru) xrr_log("MENU_FB1 shown %dx%d at %d,%d: pos rc=%d, alpha %d rc=%d errno=%d, line=%u, unblank rc=%d",
            W, H, X, Y, rpos, v->alpha, ra, ea, fix.line_length, ru);
    return 0;
}

static int overlay(uint16_t *img, char *what, size_t n)
{
    for (int j = 0; j < 480 && g_base_on; j++) memcpy(img + j * 800, base_row(j), 800 * 2);
    if (!g_shown || !g_v.px) { if (g_base_on) snprintf(what, n, "%s 800x480", g_base.name); return g_base_on; }
    int w = g_v.w, h = g_v.h, x = g_v.x, y = g_v.y; const uint16_t *px = g_v.px;
    int a = g_v.alpha;
    for (int j = y < 0 ? -y : 0; j < h && y + j < 480; j++)
        for (int i = x < 0 ? -x : 0; i < w && x + i < 800; i++) {
            uint16_t f = px[j * w + i], *b = &img[(y + j) * 800 + x + i];
            if (g_keyed && !f) continue;  /* the hardware leaves fb0 visible at the colour key */
            if (a >= 255) { *b = f; continue; }
            int r = (((f >> 11) & 31) * a + ((*b >> 11) & 31) * (255 - a)) / 255;
            int g = (((f >> 5) & 63) * a + ((*b >> 5) & 63) * (255 - a)) / 255;
            int bl = ((f & 31) * a + (*b & 31) * (255 - a)) / 255;
            *b = (uint16_t)(r << 11 | g << 5 | bl);
        }
    snprintf(what, n, "%s %dx%d at %d,%d alpha %d%s%s", g_v.name, w, h, x, y, a, g_base_on ? " over " : "", g_base_on ? g_base.name : "");
    return 1;
}
/* d18c: Screenshot composites fb1 over fb0 (the shot reads fb0 only). Called from
 * the browse worker; the base may be mid-redraw, which is fine for a shot. */
int rrp_fb1_overlay(uint16_t *img, char *what, size_t n)
{
    pthread_mutex_lock(&g_mx);
    if (g_curtain && g_fb) {
        for (int j = 0; j < 480; j++) memcpy(img + j * 800, g_fb + (unsigned)j * g_stride, 800 * 2);
        snprintf(what, n, "%s 800x480", g_night ? "black" : "start animation");
        pthread_mutex_unlock(&g_mx);
        return 1;
    }
    int r = overlay(img, what, n);
    for (int j = 0; j < 480 && r && sign_room(); j++) { const uint16_t *at = img + j * 800, *is = whole_row(g_base_on, at, j); if (is != at) memcpy(img + j * 800, is, 800 * 2); }
    pthread_mutex_unlock(&g_mx);
    return r;
}

static void plane_close(int quiet)
{
    if (g_dump[0]) { g_dump[0] = 0; return; }
    if (g_fd < 0) return;
    int rb = ioctl(g_fd, FBIOBLANK, FB_BLANK_POWERDOWN);
    if (g_fb) munmap(g_fb, g_fblen);
    g_fb = NULL; if (g_keyed) see(g_fd, 0);
    struct mxcfb_pos pos = { 0, 0 };
    int rpos = ioctl(g_fd, MXCFB_SET_OVERLAY_POS, &pos);   /* first, so the old size fits again */
    int rv = ioctl(g_fd, FBIOPUT_VSCREENINFO, &g_orig);
    struct fb_var_screeninfo back; memset(&back, 0, sizeof back);
    ioctl(g_fd, FBIOGET_VSCREENINFO, &back);
    close(g_fd); g_fd = -1;
    if (!quiet || rb || rpos || rv) xrr_log("MENU_FB1 hidden: blank rc=%d, pos 0,0 rc=%d, old mode rc=%d, now %ux%u virt %ux%u (was %ux%u virt %ux%u)",
            rb, rpos, rv, back.xres, back.yres, back.xres_virtual, back.yres_virtual,
            g_orig.xres, g_orig.yres, g_orig.xres_virtual, g_orig.yres_virtual);
}

XRR_MAY_LACK(xrr_guard_outer);      /* xrr_guard.h: a view's render() may fall and is over then; this lock is let go here as always */
static int held(void) { return g_hold && g_hold - xrr_now_ms() > 0; }
static void base_back(void)                  /* the plane is free: the base takes it if it wants to */
{
    g_base_on = g_base_want && !held() && plane_open(&g_base) == 0;
}
static int base_in(void)                     /* locked. It wants the plane: 0 = it has it, 1 = it waits, -1 = there is none for it */
{
    if (g_base_on) return 0;
    if (g_curtain && !(g_night && g_shown && alone(&g_v))) { g_base_on = 1; under(0, 0, 800, 480); return 0; }                        /* the same mode: from now on its picture is what comes after the curtain */
    if (held() || (g_shown && alone(&g_v))) return 1;
    if (g_shown) plane_close(1);                                       /* that view goes on over the base */
    base_back();
    if (g_base_on && g_shown) compose(g_v.x, g_v.y, g_v.w, g_v.h);
    if (!g_base_on) {                                                  /* no 800 x 480 plane: as before */
        g_base_want = 0;
        if (g_shown) g_shown = plane_open(&g_v) == 0;
    }
    return g_base_on ? 0 : -1;
}

/* ---- the curtain (display.h) ---- */
static void night_over(void)                 /* locked. What was up before the black picture, or came under it, as it is now */
{
    if (g_base_on) {
        if (g_shown && g_v.render) g_v.render();
        plane_alpha(255); compose(0, 0, 800, 480);
        return;
    }
    plane_close(1);
    if (g_shown) g_shown = plane_open(&g_v) == 0;
    if (!g_shown) base_back();
}
static int curtain_gone(const char *who, const char *name)                /* locked. One copy, or the plane goes: no mode is set while a base is there */
{
    if (!g_curtain) return 0;
    const int night = g_night;
    g_curtain = g_night = 0; __atomic_store_n(&g_c_since, 0, __ATOMIC_RELEASE);
    snprintf(g_c_who, sizeof g_c_who, "%s%s", who, name ? name : "");
    if (night) { night_over(); return 1; }
    if (!g_base_on) plane_close(1);
    else { plane_alpha(255); compose(0, 0, 800, 480); }
    return 1;
}
int rrp_fb1_curtain(const uint16_t *px)
{
    const rrp_view v = { 800, 480, 0, 0, px ? 255 : 0, px, NULL, "start animation", 0 };
    pthread_mutex_lock(&g_mx);
    if (g_night) curtain_gone("on the screen now: ", v.name);
    int rc = g_curtain ? -1 : 0; const int seen = !px && g_base_on;
    if (!rc) { const long now = xrr_now_ms(); __atomic_store_n(&g_c_since, now ? now : 1, __ATOMIC_SEQ_CST); }      /* before the base has the plane, and the warnings a place: they ask for both */
    const int mine = !rc;
    const int fits = g_shown && !g_base_on && g_fd >= 0 && g_wide == 800 && g_v.h == 480;      /* the menu over the whole screen: the plane is as it has to be */
    g_hold = 0;
    if (!rc && g_shown) { g_shown = 0; if (!fits && !g_base_on) plane_close(1); }      /* what was up is in the first picture */
    if (!rc && fits && g_fb) {
        for (int j = 0; j < 480; j++) if (px) put(g_fb + (unsigned)j * g_stride, px + j * 800, 800); else one_colour(g_fb + (unsigned)j * g_stride, 0, 800);
        g_c_alpha = 255; plane_alpha(255); g_base_on = g_base_want;
    }
    else if (!rc && !g_base_on) {
        rc = plane_open(&v);
        if (!rc && !g_fb) { plane_close(1); rc = -1; }                 /* the bench file */
        if (!rc && !px) for (int j = 0; j < 480; j++) one_colour(g_fb + (unsigned)j * g_stride, 0, 800);      /* nobody sees it yet */
        if (!rc) { g_base_on = g_base_want; g_c_alpha = v.alpha; }
    } else g_c_alpha = 255;
    if (!rc) { g_curtain = 1; g_needs = 0; g_c_nr = ++g_nr; memset(g_under, 0, sizeof g_under); home_all(); }
    else if (g_base_want && !g_shown && !g_curtain) base_in();
    if (rc && mine) __atomic_store_n(&g_c_since, 0, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_mx);
    return rc ? rc : seen;
}
/* The marked fours of a row. What lies side by side goes as eight pixels or as a block: each way to the plane is dear */
static void marked(uint16_t *to, const uint16_t *of, const uint32_t *m)
{
    typedef uint16_t four __attribute__((vector_size(8), aligned(2), may_alias)); typedef uint16_t eight __attribute__((vector_size(16), aligned(2), may_alias));
    for (int w = 0; w < RRP_MARKS; w++, to += 128, of += 128) {
        uint32_t b = m[w];
        if (b == ~0u) { memcpy(to, of, 256); continue; }
        while (b) {
            const int i = __builtin_ctz(b), at = i * 4;
            if ((b >> i & 3) == 3) { *(eight *)(void *)(to + at) = *(const eight *)(const void *)(of + at); b &= ~(3u << i); }
            else { *(four *)(void *)(to + at) = *(const four *)(const void *)(of + at); b &= b - 1; }
        }
    }
}
int rrp_fb1_curtain_draw(uint16_t *strip, int y, int h, rrp_curtain_fn fn, void *arg)
{
    uint32_t m[RRP_ROWS][RRP_MARKS];
    if (h > RRP_ROWS || y < 0 || y + h > 480) return -2;
    if (xrr_guard_outer) xrr_guard_outer(&g_mx);
    pthread_mutex_lock(&g_mx);
    int rc = g_curtain && g_fb ? 0 : -1;
    if (!rc) memcpy(m, g_under[y], (size_t)h * sizeof *m);
    if (!rc && fn(arg, g_base_on ? g_base.px : NULL, strip, y, h, m)) rc = -2;      /* under the lock: that picture is not given back meanwhile */
    if (!rc) { light();
        for (int j = 0; j < h && g_owed; j++) marked(g_owed + (unsigned)(y + j) * g_stride, strip + j * 800, m[j]);      /* as put() */
        __sync_synchronize();
        for (int j = 0; j < h; j++) marked(g_fb + (unsigned)(y + j) * g_stride, strip + j * 800, m[j]);
        memset(g_under[y], 0, (size_t)h * sizeof *m);
    }
    pthread_mutex_unlock(&g_mx);
    return rc;
}
void rrp_fb1_curtain_needs(void) { pthread_mutex_lock(&g_mx); g_needs = 1; pthread_mutex_unlock(&g_mx); }
int rrp_fb1_curtain_next(void)
{
    pthread_mutex_lock(&g_mx);
    const int on = !g_curtain ? -1 : g_base_on;
    pthread_mutex_unlock(&g_mx);
    return on;
}
void rrp_fb1_alpha(int alpha)
{
    pthread_mutex_lock(&g_mx);
    if (g_night) { if (g_shown) g_v.alpha = alpha; }
    else if (g_curtain) { if (!g_base_on || alpha > g_c_alpha) { g_c_alpha = alpha; plane_alpha(alpha); } }
    else if (g_shown) { g_v.alpha = alpha; if (g_base_on) compose(g_v.x, g_v.y, g_v.w, g_v.h); else plane_alpha(alpha); }
    pthread_mutex_unlock(&g_mx);
}
long rrp_fb1_curtain_since(void) { __sync_synchronize(); return __atomic_load_n(&g_c_since, __ATOMIC_ACQUIRE); }
void rrp_fb1_curtain_warned(const char *words) { pthread_mutex_lock(&g_mx); curtain_gone("a warning: ", words); pthread_mutex_unlock(&g_mx); }
void rrp_fb1_curtain_who(char *o, int n) { pthread_mutex_lock(&g_mx); snprintf(o, n, "%s", g_c_who); pthread_mutex_unlock(&g_mx); }
int rrp_fb1_curtain_end(void)
{
    pthread_mutex_lock(&g_mx);
    const int was = curtain_gone("", NULL);
    pthread_mutex_unlock(&g_mx);
    return was;
}
int rrp_fb1_black(void)
{
    static const rrp_view V = { 800, 480, 0, 0, 255, NULL, NULL, "black", 1 };
    pthread_mutex_lock(&g_mx);
    int rc = g_curtain || g_dark ? -1 : 0;
    if (!rc) { const long now = xrr_now_ms(); __atomic_store_n(&g_c_since, now ? now : 1, __ATOMIC_SEQ_CST); }      /* as the curtain: a warning from now on takes it away */
    const int mine = !rc;
    if (!rc && !g_base_on) {
        if (g_shown) plane_close(1);                                   /* one mode for all of the screen; that view comes back in its own */
        g_plain = 0; rc = plane_open(&V); g_plain = RRP_VEIL;
        if (!rc && !g_fb) { plane_close(1); rc = -1; }                 /* the bench file */
        if (rc && g_shown) g_shown = plane_open(&g_v) == 0;
        if (rc && !g_shown) base_back();
    }
    if (!rc) {
        for (int j = 0; j < 480; j++) one_colour(g_fb + (unsigned)j * g_stride, 0, 800);
        g_curtain = g_night = 1; g_needs = 0; g_c_alpha = 255; g_c_nr = ++g_nr; memset(g_under, 0, sizeof g_under); home_all();
    } else if (mine) __atomic_store_n(&g_c_since, 0, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_mx);
    return rc;
}
int rrp_fb1_black_end(void)
{
    if (xrr_guard_outer) xrr_guard_outer(&g_mx);                       /* a view draws itself anew here */
    pthread_mutex_lock(&g_mx);
    const int was = g_night && curtain_gone("", NULL);
    pthread_mutex_unlock(&g_mx);
    return was;
}
void rrp_fb1_hold(long until)
{
    pthread_mutex_lock(&g_mx);
    g_hold = until;
    if (!until && g_base_want) base_in();
    pthread_mutex_unlock(&g_mx);
}

/* ---- the menu thread's views ---- */
/* One picture of the whole screen in place of another: the plane has the right mode already, so only its pixels change. Closing it and
 * opening it again takes up to 70 ms (measured on a unit), and so long the player's own screen shows through */
static int whole(const rrp_view *v) { return v->w == 800 && v->h == 480 && !v->x && !v->y && v->alpha >= 255 && !v->see; }
static int same_plane(const rrp_view *up, const rrp_view *next) { return g_fd >= 0 && g_fb && !g_dump[0] && !g_curtain && !g_dark && whole(up) && whole(next); }
int rrp_fb1_show(const rrp_view *v)
{
    int rc = 0;
    if (xrr_screen_resting() && g_base_on && alone(v) && (v->h < 480 || v->alpha < 255)) xrr_stock_whole();
    if (xrr_guard_outer) xrr_guard_outer(&g_mx);
    pthread_mutex_lock(&g_mx);
    /* Remember the latest passive view for wake-up. A black screen can begin
     * between a refresh request and taking the display lock. */
    if (rrp_fb1_asleep() || (g_night && v->quiet)) {
        g_v = *v;
        g_v_nr = ++g_nr;
        g_shown = 1;
        pthread_mutex_unlock(&g_mx);
        return 0;
    }
    curtain_gone("on the screen now: ", v->name);
    /* What was up may still be: the menu opens the song list and the other way round without a hide() in between */
    const rrp_view *up = g_base_on ? &g_base : g_shown ? &g_v : NULL, was = g_v; const char *name = up ? up->name : "";
    const int swap = up && same_plane(up, v), under_it = g_base_on && g_shown;
    if (up && !swap && (!g_base_on || alone(v))) plane_close(1);
    if (alone(v)) g_base_on = 0;
    g_v = *v; g_v_nr = ++g_nr; g_shown = 0;
    if (swap) {
        present(&g_v); g_shown = 1;
        if (!v->quiet) xrr_log("MENU_FB1 shown %dx%d at %d,%d in place of %s", v->w, v->h, v->x, v->y, name);
        pthread_mutex_unlock(&g_mx);
        return 0;
    }
    if (g_base_on) {
        if (v->render) v->render();
        g_shown = 1;
        if (under_it) compose(was.x, was.y, was.w, was.h);
        compose(v->x, v->y, v->w, v->h);
        if (!v->quiet) xrr_log("MENU_FB1 shown %dx%d at %d,%d over %s", v->w, v->h, v->x, v->y, g_base.name);
    } else {
        rc = plane_open(v);
        g_shown = rc == 0;
        if (!rc && g_dump[0]) present(&g_v);          /* as the live plane, which has its picture from the first moment */
        if (rc) base_back();
    }
    pthread_mutex_unlock(&g_mx);
    return rc;
}
void rrp_fb1_present(void)
{
    if (rrp_fb1_asleep()) return;
    long span = xrr_span_in();
    pthread_mutex_lock(&g_mx);
    light();
    if (g_curtain) ;
    else if (!g_base_on) { if (!parts(&g_v)) present(&g_v); }
    else if (g_shown) {
        if (g_v.render) g_v.render();
        compose(g_v.x, g_v.y, g_v.w, g_v.h);
    }
    pthread_mutex_unlock(&g_mx);
    xrr_span_out(SP_BOX, span);
}
void rrp_fb1_hide(void)
{
    if (!g_base_want && rrp_fb1_covers()) xrr_stock_whole();          /* what is under it may rest: first a whole picture */
    pthread_mutex_lock(&g_mx);
    const int swap = g_shown && !g_base_on && g_base_want && !held() && same_plane(&g_v, &g_base);
    g_shown = 0;
    if (g_curtain) ;                                                   /* it was hidden before */
    else if (swap) { g_base_on = 1; compose(0, 0, 800, 480); if (!g_v.quiet) xrr_log("MENU_FB1 hidden: %s is back in its place", g_base.name); }
    else if (g_base_on) compose(g_v.x, g_v.y, g_v.w, g_v.h);
    else { plane_close(g_v.quiet); base_back(); }
    pthread_mutex_unlock(&g_mx);
}

/* ---- the base ---- */
int rrp_fb1_base_show(const rrp_view *v)
{
    char dump[8];
    int rc;
    if (v->w != 800 || v->h != 480 || xrr_cfg("menu_dump", dump, sizeof dump)) return -1;      /* the bench file holds one view */
    pthread_mutex_lock(&g_mx);
    if (g_base.px == v->px) home(g_drawn ? g_fresh : g_far);
    g_far = g_fresh = NONE; g_drawn = 0;
    g_base = *v;
    if (!g_base_want) g_base_nr = ++g_nr;
    g_base_want = 1;
    rc = base_in();
    pthread_mutex_unlock(&g_mx);
    return rc;
}
/* ---- the base and the graphics chip (display.h, rrp_fb1_far) ---- */
static struct rrp_chip_screen g_seen; static int g_proved;      /* the plane on which the chip saw what we see */
static uint32_t g_began; static int g_offered, g_own_turn;      /* the double is there for this picture; it is one of those that the processor makes for the numbers */
static int screen_now(struct rrp_chip_screen *s)                /* locked. 0 = as the kernel says it now */
{
    struct fb_var_screeninfo v; struct fb_fix_screeninfo f;
    if (g_fd < 0 || !g_fb || g_dump[0] || ioctl(g_fd, FBIOGET_VSCREENINFO, &v) || ioctl(g_fd, FBIOGET_FSCREENINFO, &f)) return -1;
    #define BITS(c) (v.c.offset << 8 | v.c.length)
    *s = (struct rrp_chip_screen){ .at = (uint32_t)f.smem_start, .bytes = f.smem_len, .line = f.line_length, .w = v.xres, .h = v.yres, .all_w = v.xres_virtual, .all_h = v.yres_virtual,
        .x = v.xoffset, .y = v.yoffset, .bits = v.bits_per_pixel, .nonstd = v.nonstd, .red = BITS(red), .green = BITS(green), .blue = BITS(blue) };
    #undef BITS
    return 0;
}
static int alone_up(void) { return g_base_on && !g_shown && !g_curtain && !g_sign_up && !g_decal_up && !g_dark; }        /* nothing lies over the base */
uint16_t *rrp_fb1_far(const uint16_t *px, int may)
{
    static unsigned nth;
    pthread_mutex_lock(&g_mx);
    uint16_t *d = may && !g_owed && g_base.px == px ? rrp_chip_double() : NULL;
    if (d) g_double = d;
    const int on = d && alone_up() && g_proved;
    g_own_turn = on && ++nth % RRP_FAR_OWN == 0;
    g_drawn = 1; g_fresh = NONE; g_began = rrp_chip_own_us(); g_offered = d != NULL;
    pthread_mutex_unlock(&g_mx);
    return on && !g_own_turn ? d : NULL;
}
void rrp_fb1_far_drew(int from, int to) { pthread_mutex_lock(&g_mx); g_fresh = (struct band){ from, to }; pthread_mutex_unlock(&g_mx); }
void rrp_fb1_far_end(void)
{
    pthread_mutex_lock(&g_mx);
    if (g_base_want) home(g_drawn ? g_fresh : g_far);
    g_far = g_fresh = NONE; g_drawn = 0;
    pthread_mutex_unlock(&g_mx);
    rrp_chip_double_back();
}
static struct band far_show(int on)          /* locked. The base has a new, whole picture. -> these rows of it are on the plane */
{
    const struct band b = g_fresh; struct rrp_chip_screen s; int rc = CHIP_NO;
    g_fresh = g_far = NONE; g_drawn = 0;
    if (b.to <= b.from) return NONE;
    if (on && alone_up() && !screen_now(&s)) {
        if (!rrp_chip_screen_same(&s, &g_seen)) g_proved = 0;
        else rc = rrp_chip_copy(&s, b.from, b.to);
    }
    if (rc == CHIP_DONE) return g_far = b;
    home(b);                                 /* on the view's thread, who has px: the processor takes it from here */
    if (rc == CHIP_LATE) { g_late = b; g_owed = g_double; }
    return NONE;
}
static void far_prove(void)                  /* locked. The picture that was just copied by the processor is the test */
{
    static int nth; struct rrp_chip_screen s;
    if (g_proved || !g_offered || !alone_up() || nth++ % 5 || screen_now(&s)) return;
    g_proved = rrp_chip_prove(&s, g_fb) == 1; g_seen = s;
}
/* chip.c's thread: the answer came after all. The double was kept as the plane, so this changes nothing but the last few dots that the chip had in its hands */
void rrp_fb1_landed(void)
{
    for (int y = g_late.from; y < g_late.to; y += 15) {
        pthread_mutex_lock(&g_mx);
        const size_t at = (size_t)y * 800, n = 15 * 800;
        if (g_owed && g_fb && (at + n) * 2 <= g_fblen) memcpy(g_fb + at, g_owed + at, n * 2);
        pthread_mutex_unlock(&g_mx);
    }
    pthread_mutex_lock(&g_mx); g_owed = NULL; pthread_mutex_unlock(&g_mx);
}
static int whole_base(const rrp_rect *r, int n) { int dots = 0; for (int i = 0; i < n; i++) dots += r[i].w * r[i].h; return dots >= 800 * 480; }
int rrp_fb1_base_rects(const rrp_rect *r, int n)
{
    int on = 0; struct band done = NONE; const int all = whole_base(r, n);
    for (int i = -1; i < n; i++) {                                     /* one at a time: the menu never waits for a whole frame */
        pthread_mutex_lock(&g_mx);
        if (g_hold && g_base_want && !g_base_on && !held()) { g_hold = 0; base_in(); }      /* it did not come: the base waits no longer */
        on = g_base_on && (!g_curtain || g_needs);
        if (on) light();
        if (all && i < 0) done = far_show(on); else if (n && i < 0 && g_drawn) { home(g_fresh); g_far = g_fresh = NONE; g_drawn = 0; }      /* drawn whole, and only a part is to be shown */
        if (on && i >= 0 && (r[i].y < done.from || r[i].y + r[i].h > done.to)) compose(r[i].x, r[i].y, r[i].w, r[i].h);
        if (all && i == n - 1 && (done.to || g_own_turn)) rrp_chip_count(done.to > 0, rrp_chip_own_us() - g_began);
        if (all && i == n - 1 && on && !done.to) far_prove();
        if (all && i == n - 1) g_offered = g_own_turn = 0;
        pthread_mutex_unlock(&g_mx);
    }
    return on ? 0 : 1;
}
static void base_gone(void)                /* locked */
{
    g_base_want = 0; g_far = g_fresh = NONE;
    if (g_curtain) g_base_on = 0;              /* the plane is the curtain's: it stays */
    else if (g_base_on) {
        plane_close(1);
        g_base_on = 0;
        if (g_shown) g_shown = plane_open(&g_v) == 0;                  /* the view goes on over the stock screen */
    }
}
void rrp_fb1_base_hide(void) { if (g_base_on) xrr_stock_whole(); pthread_mutex_lock(&g_mx); base_gone(); pthread_mutex_unlock(&g_mx); }
int rrp_fb1_base_hide_try(void)
{
    if (g_base_on) xrr_stock_whole();
    if (pthread_mutex_trylock(&g_mx)) return -1;
    base_gone();
    pthread_mutex_unlock(&g_mx);
    return 0;
}

/* d16: how big can the fb1 plane get? Run only right after the menu closed
 * (plane blanked and back in its old mode). Tries 800x308 and 800x480 with
 * the plane hidden, logs what the driver gives, restores the old mode. */
static void probe(void)
{
    char v[8];
    if (xrr_cfg("menu_dump", v, sizeof v)) { xrr_log("MENU_FB1_PROBE bench: skipped"); return; }
    int fd = open(g_fbdev, O_RDWR);
    if (fd < 0) { xrr_log("MENU_FB1_PROBE open failed errno=%d", errno); return; }
    struct fb_var_screeninfo orig, back; struct fb_fix_screeninfo fix;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &orig) || ioctl(fd, FBIOGET_FSCREENINFO, &fix)) { close(fd); xrr_log("MENU_FB1_PROBE get info failed"); return; }
    xrr_log("MENU_FB1_PROBE start: smem=%u var %ux%u virt %ux%u", fix.smem_len, orig.xres, orig.yres, orig.xres_virtual, orig.yres_virtual);
    static const int H[2] = { 308, 480 };
    for (int i = 0; i < 2; i++) {
        struct fb_var_screeninfo n = orig;
        n.xres = n.xres_virtual = 800; n.yres = n.yres_virtual = H[i]; n.xoffset = n.yoffset = 0;
        n.bits_per_pixel = 16; n.activate = FB_ACTIVATE_NOW;
        int rs = ioctl(fd, FBIOPUT_VSCREENINFO, &n), es = rs ? errno : 0;
        struct fb_fix_screeninfo f2; memset(&f2, 0, sizeof f2);
        ioctl(fd, FBIOGET_FSCREENINFO, &f2);
        ioctl(fd, FBIOBLANK, FB_BLANK_POWERDOWN);
        int rr = ioctl(fd, FBIOPUT_VSCREENINFO, &orig);
        memset(&back, 0, sizeof back); ioctl(fd, FBIOGET_VSCREENINFO, &back);
        xrr_log("MENU_FB1_PROBE 800x%d: set rc=%d errno=%d -> smem=%u line=%u (need %u); restore rc=%d now %ux%u",
                H[i], rs, es, f2.smem_len, f2.line_length, 800u * H[i] * 2, rr, back.xres, back.yres);
    }
    ioctl(fd, FBIOBLANK, FB_BLANK_POWERDOWN);
    close(fd);
}
void rrp_fb1_probe(void)
{
    pthread_mutex_lock(&g_mx);
    if (g_base_want || g_curtain) xrr_log("MENU_FB1_PROBE skipped: %s is on the plane", g_base_want ? g_base.name : "the start animation");
    else probe();
    pthread_mutex_unlock(&g_mx);
}
