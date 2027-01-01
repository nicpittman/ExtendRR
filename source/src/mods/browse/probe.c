/* probe.c -- ExtendRR: browse module's watch-only logger and Screenshot.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Moved unchanged from browse.c in d19 (d16-d18c behaviour). Nothing here
 * changes what the player does; it only reads and logs:
 *  - deck load records on every change (BROWSE_REC), and which parsed library
 *    track the deck plays (BROWSE_ID: device kind -> stick; d20-d21 looked
 *    it up in XZ Mods' shell library, d22 in our own table again);
 *  - the stock browser state uiBrowse (+0 mode, +4 device, +0x14 menu shown,
 *    +0x24 track info shown, +0x4c depth) on change (BROWSE_UI);
 *  - Screenshot on request (its row in the menu, or SHIFT + REC on any screen): the visible page of fb0 (800x480 RGB565) with what
 *    fb1 shows painted over it, to RAM as shot-N.raw; shot_file.c makes a
 *    picture file on the stick out of it. fb0 is only read. Then the screen goes
 *    a little lighter for a moment, never bright, and the sign says where it is.
 */
#include "browse_int.h"
#include "shot.h"
#include "../../ask/warn.h"
#include "../../platform/peek.h"
#include "../../platform/computer.h"
#include "../../platform/display.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "../../ui/say.h"
#include <linux/fb.h>
#include <asm-generic/ioctl.h>
XRR_MAY_LACK(xrr_warn_say);
XRR_MAY_LACK(xrr_box);       /* menu.h; a build without the menu has no sign */
XRR_MAY_LACK(xrr_box_up);
XRR_MAY_LACK(xrr_box_is);
XRR_MAY_LACK(xrr_say);
extern int dev_ioctl(int fd, unsigned long req, ...) __asm__("ioctl");

/* --------------------------- deck load records ---------------------------- */
static uint8_t g_rec[2][RRP_REC_BYTES];
static int g_rec_known[2];
static char g_checked[2][600];

static void check_id(int deck, const uint8_t *rec)
{
    uint32_t id; memcpy(&id, rec + 12, 4);
    unsigned kind = rec[9];
    char path[512];
    if (!id || rrp_deck_path(deck, path, sizeof path)) return;
    char key[600]; snprintf(key, sizeof key, "%u/%u/%u/%s", g_lib_gen, kind, id, path);   /* again when the libraries change */
    if (!strcmp(key, g_checked[deck])) return;
    snprintf(g_checked[deck], sizeof g_checked[deck], "%s", key);
    int hits = 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int i = 0; i < MAX_LIBS; i++) {           /* d22: our own table (browse.c) */
        const struct lib *L = g_lib[i];
        if (!L) continue;
        int k = brw_lib_find(L, id);
        if (k < 0) continue;
        const char *dir = L->dir, *lp = L->pool + L->t[k].path;
        char full[600]; snprintf(full, sizeof full, "%s%s", dir, lp);
        int match = !strcmp(full, path);
        xrr_log("BROWSE_ID deck=%d device kind %u track id %u -> %s %s (library '%s', deck plays '%s')",
                deck + 1, kind, id, dir, match ? "MATCH" : "same id, other file", lp, path);
        hits++;
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (!hits) xrr_log("BROWSE_ID deck=%d device kind %u track id %u: not in any parsed library (deck plays '%s')", deck + 1, kind, id, path);
}

void probe_decks_tick(void)
{
    for (int d = 0; d < 2; d++) {
        uint8_t r[RRP_REC_BYTES];
        if (rrp_deck_rec_raw(d, r)) continue;
        if (!g_rec_known[d] || memcmp(r, g_rec[d], sizeof r)) {
            char hex[RRP_REC_BYTES * 3 + 1]; for (unsigned i = 0; i < sizeof r; i++) snprintf(hex + 3 * i, 4, "%02x ", r[i]);
            uint32_t st, id; memcpy(&st, r, 4); memcpy(&id, r + 12, 4);
            xrr_log("BROWSE_REC deck=%d state=%u music_id node=%u kind=%u browse=%u b3=%u id=%u | %s",
                    d + 1, st, r[8], r[9], r[10], r[11], id, hex);
            memcpy(g_rec[d], r, sizeof r); g_rec_known[d] = 1;
        }
        check_id(d, r);                          /* path may arrive later than the record */
    }
}

/* ------------------------------ browser state ----------------------------- */
static uint32_t g_ui[5]; static int g_ui_known;
void probe_ui_tick(void)
{
    uint32_t v[5], depth = 0;
    if (rrp_peek_word(UI_BROWSE, &v[0]) || rrp_peek_word(UI_BROWSE + 4, &v[1]) || rrp_peek_word(UI_BROWSE + 0x14, &v[2]) ||
        rrp_peek_word(UI_BROWSE + 0x24, &v[3]) || rrp_peek_word(UI_BROWSE + 0x4c, &depth)) return;
    v[4] = depth & 0xffff;
    if (g_ui_known && !memcmp(v, g_ui, sizeof v)) return;
    memcpy(g_ui, v, sizeof v); g_ui_known = 1;
    xrr_log("BROWSE_UI mode=%u device=%u menu=%u songinfo=%u depth=%u", v[0], v[1], v[2], v[3], v[4]);
}

/* -------------------------------- screenshot ------------------------------ */
static volatile long g_shot_at;
static int g_shots;
static int shot_take(void)                     /* its number; 0 = it did not work, -1 = nine wait for the stick */
{
    if (shot_waiting() >= SHOTS_WAIT) { xrr_log("BROWSE_SHOT limit of %d reached: they wait in memory for the stick", SHOTS_WAIT); return -1; }
    char dump[160] = "";
    const char *dev = xrr_cfg("browse_fb0", dump, sizeof dump) && dump[0] == '/' ? dump : "/dev/fb0";   /* bench: a file */
    int fd = open(dev, O_RDONLY);
    if (fd < 0) { xrr_log("BROWSE_SHOT open %s failed errno=%d", dev, errno); return 0; }
    struct fb_var_screeninfo var; struct fb_fix_screeninfo fix;
    int isfb = !dev_ioctl(fd, FBIOGET_VSCREENINFO, &var) && !dev_ioctl(fd, FBIOGET_FSCREENINFO, &fix);
    if (!isfb) {                                 /* bench file: 800x480, 1600 bytes a line */
        memset(&var, 0, sizeof var); memset(&fix, 0, sizeof fix);
        var.xres = 800; var.yres = 480; var.bits_per_pixel = 16; fix.line_length = 1600; fix.smem_len = 1600 * 480;
    }
    if (var.bits_per_pixel != 16 || var.xres != 800 || var.yres != 480 || fix.line_length < 1600) {
        xrr_log("BROWSE_SHOT unexpected mode %ux%u bpp=%u line=%u -- no shot", var.xres, var.yres, var.bits_per_pixel, fix.line_length);
        close(fd); return 0;
    }
    size_t off = (size_t)var.yoffset * fix.line_length + (size_t)var.xoffset * 2, need = off + (size_t)fix.line_length * 480;
    uint8_t *img = malloc(800 * 480 * 2);
    int ok = 0;
    if (img) {
        uint8_t *line = malloc(fix.line_length);
        ok = line && need <= fix.smem_len;
        for (int y = 0; ok && y < 480; y++) {
            if (pread(fd, line, fix.line_length, (off_t)(off + (size_t)y * fix.line_length)) != (ssize_t)fix.line_length) ok = 0;
            else memcpy(img + y * 1600, line, 1600);
        }
        free(line);
    }
    close(fd);
    char ov[80] = "";
    if (ok && !rrp_fb1_overlay((uint16_t *)img, ov, sizeof ov)) snprintf(ov, sizeof ov, "nothing on fb1");   /* d18c */
    if (ok) {
        char f[160]; snprintf(f, sizeof f, "%s/shot-%d.raw", XRR_DIR, ++g_shots);
        int o = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        ok = o >= 0 && write(o, img, 800 * 480 * 2) == 800 * 480 * 2;
        if (o >= 0) close(o);
        xrr_log("BROWSE_SHOT %s %s: 800x480 RGB565 (page yoffset %u, line %u, smem %u), fb1: %s", f, ok ? "written" : "WRITE FAILED",
                var.yoffset, fix.line_length, fix.smem_len, ov);
    } else xrr_log("BROWSE_SHOT read failed (yoffset %u line %u smem %u)", var.yoffset, fix.line_length, fix.smem_len);
    free(img);
    return ok ? g_shots : 0;
}
/* A tick later (200 ms) it goes and the words come; should this thread stop, the menu takes it down by itself (PN_ALIVE) */
static const rrp_view FLASH = { 784, 464, 8, 8, 48, NULL, NULL, "screenshot", 1 };           /* 800 wide would take the plane from a view */
static int g_sign;                           /* at the next tick: a number = to the stick with it, which says its own sign; -1 = nine wait, -2 = it did not work */
static void shot_sign(int n)                 /* only after the picture is saved, so it is never in it */
{
    g_sign = n ? n : -2;
    if (n > 0 && xrr_box && xrr_box_is && xrr_box_up && !xrr_box_up()) xrr_box(&FLASH, 1);
}
static void sign_tick(void)
{
    static const struct xrr_warn FULL = { "shot", XRR_WARN_INFO, 0, "NO SCREENSHOT", "Nine are waiting in memory for the stick", 6000 };
    const int n = g_sign;
    if (!n) return;
    if (xrr_box && xrr_box_is && xrr_box_is(&FLASH)) xrr_box(NULL, 0);
    g_sign = 0;
    if (n > 0) shot_new(n);
    else if (!(n == -1 && xrr_warn_say && xrr_warn_say(&FULL)) && xrr_say) xrr_say(n == -1 ? "SHOTS FULL" : "NO SHOT");
}
void probe_shot_tick(void)
{
    long at = g_shot_at;
    sign_tick();
    if (at && xrr_now_ms() >= at) { g_shot_at = 0; shot_sign(shot_take()); }
}
/* SHIFT + REC. To the player REC is REC, with SHIFT or without (CODE), so with SHIFT the button is ours; while a recording runs it stays the
 * player's, so nobody has to think of SHIFT to end one */
XRR_MAY_LACK(xrr_onkey_claim);
static int shot_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own;
    (void)b;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    if (id != RRP_KEY_REC) return 0;
    int take = op == RRP_OP_DOWN && (shift[1] || shift[2]) && xrr_mods_on() && rrp_stock_records() <= 0 && rrp_computer_mode() != 1;
    if (take) xrr_browse_capture(0);
    return rrp_press(&own, op, take);
}
void probe_keys(void) { if (!xrr_onkey_claim || xrr_onkey_claim(shot_key)) xrr_log("BROWSE_SHOT SHIFT + REC is not there: only the row in the menu"); }
int xrr_browse_capture(long delay_ms)
{
    if (!xrr_browse_running()) return -1;
    g_shot_at = xrr_now_ms() + (delay_ms > 0 ? delay_ms : 1);
    return 0;
}
