/* monitor.c -- ExtendRR: is the player busy, and is it because of us? The line at the bottom of the screen, and who reads for it (mon.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   monitor = off (default) / sign / on   sign: only a small one in the corner, green, amber or red. When it is not green the line comes with the
 *                                     cause: amber for ten seconds, red as long as it lasts.
 *                                     on: one line over every screen: "Fine: the sound has 78 % in reserve", or what to switch off.
 *                                     The page (mon_page.c) is there either way
 *
 * The line is a note of the menu's (menu.h): it takes no key, and everything that has something to say goes before it. It lies over
 * the last line of CDJ View. The Live log's four lines have the same place: whoever is switched on last has it (../tests/tests.h).
 * Nothing is patched here. The poll thread reads once a second while somebody looks, the menu's thread draws.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ui/say.h"
#include "../tests/tests.h"
#include "mon.h"

extern __typeof__(ts_live_strip) ts_live_strip __attribute__((weak));
#define EVERY_MS 1000
#define CALM_MS  2000                            /* the line changes at most so often, but at once when it turns bad */
#define LOG_MS   60000
#define LW 792                                   /* not 800: that would be the whole width, and CDJ View makes way for such a one (display.c alone) */
#define LX 4
#define LH 24
#define SLATE UI_RGB(27, 35, 51)
#define LIGHT UI_RGB(154, 163, 173)
#define DW 40                                    /* the small sign */
#define BUSY_MS 10000
enum { NOTHING, SIGN, LINE };

static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct mon_now g_now;                     /* under g_mx */
static unsigned g_nr;
static char g_left[180], g_right[96]; static int g_grade;      /* the line's words */
static int g_look;                               /* the page is open */
static uint32_t g_draw_us;                       /* what drawing took since the last reading */
static struct mon_sum g_sum;                     /* poll thread */

void mon_look(int on) { __atomic_store_n(&g_look, on, __ATOMIC_RELEASE); }
unsigned mon_get(struct mon_now *o) { pthread_mutex_lock(&g_mx); *o = g_now; unsigned nr = g_nr; pthread_mutex_unlock(&g_mx); return nr; }
int xrr_monitor_there(void) { int on; return xrr_module_switch("monitor", &on) != -2; }
static int mode(void) { char v[8]; return xrr_cfg("monitor", v, sizeof v) && !strcmp(v, "sign") ? SIGN : xrr_cfg_on("monitor", 0) ? LINE : NOTHING; }
int xrr_monitor_strip(int on)
{
    if (on > 0 && ts_live_strip) ts_live_strip(0);
    if (on >= 0 && !on != !mode()) xrr_cfg_set("monitor", on ? "on" : "off");
    return mode() != NOTHING;
}

static uint16_t *g_px;
static void sign(const ui_surface *s, int x, int grade)          /* a round one, 13 high */
{
    static const uint8_t HALF[13] = { 2, 4, 5, 5, 6, 6, 6, 6, 6, 5, 5, 4, 2 };
    uint16_t c = grade == MG_BAD ? UI_RED : grade == MG_BUSY ? UI_AMBER : grade == MG_FINE ? UI_GREEN : UI_GREY;
    for (int i = 0; i < 13; i++) ui_fill(s, x + 6 - HALF[i], (LH - 13) / 2 + i, 2 * HALF[i] + 1, 1, c);
}
static void draw_sign(void)                      /* menu thread */
{
    const ui_surface s = { g_px, DW, LH }; int grade;
    pthread_mutex_lock(&g_mx); grade = g_grade; pthread_mutex_unlock(&g_mx);
    ui_fill(&s, 0, 0, DW, LH, SLATE); sign(&s, (DW - 13) / 2, grade);
}
static void draw_line(void)                      /* menu thread */
{
    const ui_surface s = { g_px, LW, LH }; char left[sizeof g_left], right[sizeof g_right]; int grade; long t = mon_us();
    pthread_mutex_lock(&g_mx); memcpy(left, g_left, sizeof left); memcpy(right, g_right, sizeof right); grade = g_grade; pthread_mutex_unlock(&g_mx);
    uint16_t bg = grade == MG_BAD ? UI_WHITE : grade == MG_BUSY ? LIGHT : SLATE, fg = grade > MG_FINE ? UI_BLACK : UI_WHITE;
    ui_fill(&s, 0, 0, LW, LH, bg); ui_fill(&s, 0, 0, LW, 1, LIGHT);
    int w = right[0] ? ui_text_w(&UI_S, right) : 0, y = (LH - UI_S.cap) / 2 + 1;
    sign(&s, 10, grade); ui_text_fit(&s, 32, y, LW - 42 - (w ? w + 16 : 0), &UI_S, left, fg, bg);
    if (w) ui_text_right(&s, LW - 10, y, &UI_S, right, LIGHT, bg);
    if ((t = mon_us() - t) > 0) __atomic_fetch_add(&g_draw_us, (uint32_t)t, __ATOMIC_RELAXED);
}
static void line(int on, int fresh, long now)
{
    static rrp_view v = { LW, LH, LX, 480 - LH, 255 /* solid: CDJ View has words under it */, NULL, draw_line, "performance", 1 }, small = { DW, LH, 800 - LX - DW, 480 - LH, 255, NULL, draw_sign, "sound health", 1 };
    static const rrp_view *was; static int bad; static long bad_at;
    static struct mon_now shown; static long said, at; int changed = 0; const rrp_view *is; char left[sizeof g_left], right[sizeof g_right];
    if (!on) { if (said && was && xrr_note_mine(was)) xrr_note(NULL, 1); said = 0; was = NULL; return; }
    if (!g_px && !(g_px = calloc(LW * LH, 2))) return;
    v.px = small.px = g_px;
    if (fresh || !said) {
        if (!said) shown.grade = MG_WAIT;
        if (!said || g_sum.now.grade != shown.grade || now - at >= CALM_MS) {
            mon_calm(&shown, &g_sum.now); mon_line(&shown, left, sizeof left, right, sizeof right); at = now;
            pthread_mutex_lock(&g_mx);
            changed = !said || strcmp(left, g_left) || strcmp(right, g_right) || g_grade != shown.grade;
            memcpy(g_left, left, sizeof left); memcpy(g_right, right, sizeof right); g_grade = shown.grade;
            pthread_mutex_unlock(&g_mx);
        }
    }
    said = now ? now : 1;
    if (shown.grade != bad) { bad = shown.grade; bad_at = now; }
    is = on == LINE || bad == MG_BAD || (bad == MG_BUSY && now - bad_at < BUSY_MS) ? &v : &small;
    if (!xrr_note_mine(was ? was : is)) return;
    xrr_note(is, changed || is != was); was = is;
}

static int mon_init(void) { return 0; }
static void mon_poll(void)
{
    static int runs, tight; static long read_at, log_at; static int log_grade;
    int look = __atomic_load_n(&g_look, __ATOMIC_ACQUIRE), on = xrr_mods_on() ? mode() : NOTHING, fresh = 0; long now = xrr_now_ms();
    if (!look && !on) {
        if (!runs) return;
        runs = tight = 0; line(0, 0, now); mon_read_end();
        pthread_mutex_lock(&g_mx); g_nr = 0; pthread_mutex_unlock(&g_mx);
        return;
    }
    if (!runs) { runs = 1; mon_sum_begin(&g_sum); read_at = 0; log_grade = MG_FINE; log_at = 0; }
    if (!read_at || now - read_at >= EVERY_MS - 20 || now < read_at) {
        struct mon_raw r; char v[8];
        read_at = now; fresh = 1;
        mon_read(&r, look || tight);             /* while the line is up: only once there is something to explain */
        r.cost_us += __atomic_exchange_n(&g_draw_us, 0, __ATOMIC_RELAXED);
        mon_sum_add(&g_sum, &r, xrr_cfg("view", v, sizeof v) && !strncmp(v, "vj", 2));
        tight = g_sum.now.grade == MG_BAD;
        pthread_mutex_lock(&g_mx); g_now = g_sum.now; g_nr++; pthread_mutex_unlock(&g_mx);
        const struct mon_now *n = &g_now;
        if (n->grade != MG_WAIT && n->grade != log_grade && (!log_at || n->grade > log_grade || now - log_at >= LOG_MS)) {      /* at most one a minute, but trouble at once */
            xrr_log("MONITOR %s. %s (processors %d and %d %%, " XRR_PRODUCT " %d and %d, sound %d %%, %d MB left; the monitor itself %d.%02d %%)", n->say, n->todo, n->core[0], n->core[1], n->ours[0], n->ours[1], n->sound, n->left_mb, n->self / 100, n->self % 100);
            log_grade = n->grade; log_at = now;
        }
    }
    line(on, fresh, now);
}
static void mon_live(int on) { (void)on; }       /* poll follows the setting; the page is there without it */
const xrr_module xrr_mod_monitor = { .name = "monitor", .def_on = 0, .init = mon_init, .poll = mon_poll, .dynamic = 1, .live = mon_live };
