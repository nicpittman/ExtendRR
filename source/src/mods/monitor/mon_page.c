/* mon_page.c -- ExtendRR: MODS menu > More > Logs and tests > Performance: the page (see mon.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h. At the top one sentence: fine, or what to switch off. Under it both processors, the time of the sound and
 * the memory, each a bar: grey is the stock player, white in it is ExtendRR. Over the whole screen the last minute stands beside them.
 * Turn: what ExtendRR is made of, each part with what it takes, the most first. PUSH keeps the sentence as one line on every screen, also after the menu is closed. BACK leaves.
 * It is drawn when there is a new reading, once a second.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/page.h"
#include "mon.h"

#define PLAYER UI_USED_STOCK
#define GROUND UI_RGB(27, 35, 51)
#define LIGHT  UI_RGB(154, 163, 173)
static struct mon_now N;                         /* menu thread */
static unsigned g_nr;
static int g_parts;                              /* the second view: what ExtendRR is made of */

static void page_open(void) { memset(&N, 0, sizeof N); g_nr = 0; g_parts = 0; mon_look(1); }
static void page_close(void) { mon_look(0); }
static int page_turn(int d, int fast) { int was = g_parts; (void)fast; g_parts = d > 0; return g_parts != was; }
static int page_push(void) { xrr_monitor_strip(!xrr_monitor_strip(-1)); return 1; }
static int page_tick(long now)
{
    (void)now;
    static struct mon_now n; unsigned nr = mon_get(&n);
    if (nr == g_nr || !nr) return 0;
    g_nr = nr; N = n;
    return 1;                                    /* and the menu stays: no page of ours closes by time */
}
static void page_keys(const char *w[3]) { w[0] = g_parts ? "summary" : "each part"; w[1] = xrr_monitor_strip(-1) ? "hide line" : "on every screen"; w[2] = "back"; }

static int right(const page_pen *p, int x, int y, int size, const char *t, uint16_t c) { x -= p->text_w(size, t) + 1; p->text(x, y, size, t, c, p->c[PC_BG]); return x; }
/* As much of it as fits */
static void fit(const page_pen *p, int x, int y, int w, int size, const char *t, uint16_t c, uint16_t on)
{
    char b[120]; int n = snprintf(b, sizeof b, "%s", t);
    if (n >= (int)sizeof b) n = (int)sizeof b - 1;
    while (n > 0 && p->text_w(size, b) > w) b[--n] = 0;
    p->text(x, y, size, b, c, on);
}
/* used and ours in percent, ours inside of used; less than one percent of ours is still to be seen */
static void bar(const page_pen *p, int x, int y, int w, int h, int used, int ours)
{
    int u = used > 0 ? used * w / 100 : 0, o = ours > 0 ? ours * w / 100 : 0;
    p->fill(x, y, w, h, GROUND);
    if (ours > 0 && o < 2) o = 2;
    if (o > u) o = u;
    p->fill(x, y, u - o, h, PLAYER); p->fill(x + u - o, y, o, h, p->c[PC_TEXT]);
}
static void past(const page_pen *p, int x, int y, int w, int h, const uint8_t *used, const uint8_t *ours)
{
    int step = w / MON_PAST;
    x += w - step * MON_PAST;
    p->fill(x, y, step * MON_PAST, h, GROUND);
    for (int i = 0; i < N.npast; i++) {
        int at = x + (MON_PAST - N.npast + i) * step, u = used[i] * h / 100, o = ours[i] * h / 100;
        if (o > u) o = u;
        p->fill(at, y + h - u, step - 1, u - o, PLAYER); p->fill(at, y + h - o, step - 1, o, p->c[PC_TEXT]);
    }
}
/* The memory that the songs take which play on without their stick: "SONG RESCUE 84 MB", or how much of each song is there. A song that would not
 * play on comes before that. -> 0 = none */
static int rescue(char *t, size_t n)
{
    if (N.bare[0] || N.bare[1]) return snprintf(t, n, N.bare[0] && N.bare[1] ? "SONG RESCUE: both songs NOT PROTECTED" : "SONG RESCUE: song %d NOT PROTECTED", N.bare[0] ? 1 : 2);
    if (N.rescue_mb > 0) return snprintf(t, n, "SONG RESCUE: %d MB", N.rescue_mb);
    if (N.rescue[0] && N.rescue[1]) return snprintf(t, n, "SONG RESCUE: %d %% of song 1, %d %% of song 2", N.rescue[0], N.rescue[1]);
    return N.rescue[0] || N.rescue[1] ? snprintf(t, n, "SONG RESCUE: %d %% of song %d", N.rescue[0] | N.rescue[1], N.rescue[0] ? 1 : 2) : 0;
}
static void draw_all(const page_pen *p, int y, int foot)
{
    static const char *const NAME[4] = { "Processor 0", "Processor 1", "Sound", "Memory" }, *const IS[4] = { "the screen", "the sound, songs", "its time", "" };
    const uint16_t bg = p->c[PC_BG], ink = p->c[PC_TEXT], dim = p->c[PC_DIM]; char t[96];
    const int big = p->w > 400, small = p->cap(PEN_SMALL), text = p->cap(PEN_TEXT), side = big ? 250 : 0, w = p->w - (big ? side + 20 : 0);
    int each = (foot - (big ? 8 : 4) - y) / 4, high = each - text - (big ? 16 : 13);
    for (int i = 0; i < 4; i++, y += each) {
        int used = i < 2 ? N.core[i] : i == 2 ? N.sound : N.all_mb > 0 && N.left_mb >= 0 ? 100 - N.left_mb * 100 / N.all_mb : -1, ours = i < 2 ? N.ours[i] : i == 2 ? N.sound_ours : N.all_mb > 0 ? (int)((int64_t)N.own_kb * 100 / 1024 / N.all_mb) : 0, x, from;
        if (!g_nr || N.grade == MG_WAIT) used = -1;
        from = p->text(p->x, y, PEN_TEXT, NAME[i], ink, bg) + 8;
        if (used < 0) snprintf(t, sizeof t, "%s", N.grade == MG_WAIT ? "" : "not known"); else if (i < 2) snprintf(t, sizeof t, "%d %%", used);
        else if (i == 2) snprintf(t, sizeof t, "%d %% to spare", 100 - used); else snprintf(t, sizeof t, "%d of %d MB free", N.left_mb, N.all_mb);
        x = right(p, p->x + w, y, PEN_TEXT, t, ink);
        if (used >= 0 && i < 3 && ours >= 0) { snprintf(t, sizeof t, ours ? XRR_PRODUCT " %d %%" : XRR_PRODUCT " 0 %%", ours); x = right(p, x - 10, y + text - small, PEN_SMALL, t, LIGHT); }
        if (used >= 0 && i == 3 && N.own_kb > 0) { snprintf(t, sizeof t, XRR_PRODUCT " at least %d MB", N.own_kb / 1024); if (from + p->text_w(PEN_SMALL, t) > x - 10) snprintf(t, sizeof t, XRR_PRODUCT " %d MB", N.own_kb / 1024); x = right(p, x - 10, y + text - small, PEN_SMALL, t, LIGHT); }
        if (from + p->text_w(PEN_SMALL, IS[i]) + 8 < x) p->text(from, y + text - small, PEN_SMALL, IS[i], dim, bg);      /* if there is room */
        bar(p, p->x, y + text + 6, w, high, used, i < 3 ? ours : N.own_kb > 0 && !ours ? 1 : ours);
        if (i == 3 && used >= 0 && rescue(t, sizeof t) && p->text_w(PEN_SMALL, t) + 12 >= used * w / 100 - ours * w / 100) snprintf(t, sizeof t, N.bare[0] || N.bare[1] ? "NOT PROTECTED" : "SONG RESCUE");
        if (i == 3 && used >= 0 && (N.rescue_mb > 0 || N.rescue[0] || N.rescue[1] || N.bare[0] || N.bare[1])) p->text(p->x + 6, y + text + 6 + (high - small) / 2, PEN_SMALL, t, bg, PLAYER);      /* in the bar: a part of what is in use */
        if (big && i < 3) past(p, p->x + p->w - side, y, side, text + 6 + high, N.past[i], N.past_ours[i]);
        if (big && i == 3) {
            p->text(p->x + p->w - side + side % MON_PAST, y + text - small, PEN_SMALL, "Above: the last minute", dim, bg);
            snprintf(t, sizeof t, "This page: %d.%02d %%", N.self / 100, N.self % 100);
            if (g_nr > 1) p->text(p->x + p->w - side + side % MON_PAST, y + text + 6 + high - small, PEN_SMALL, t, dim, bg);
        }
    }
}
/* the second view: what ExtendRR is made of */
static void draw_parts(const page_pen *p, int y, int foot)
{
    static const char *const WHERE[] = { [MP_CORE0] = "processor 0", [MP_CORE1] = "processor 1", [MP_BOTH] = "both processors", [MP_SOUND] = "in the sound" };
    const uint16_t bg = p->c[PC_BG], ink = p->c[PC_TEXT], dim = p->c[PC_DIM]; const int big = p->w > 400, small = p->cap(PEN_SMALL), text = p->cap(PEN_TEXT), step = text + (big ? 13 : 9), most = N.nparts ? N.part[0].v : 1;
    char t[96]; int left = N.nparts, bar_x = p->x + p->w * 62 / 100, bar_w = p->x + p->w - bar_x - (big ? 90 : 62);
    if (!N.nparts) { p->text(p->x, y, PEN_TEXT, g_nr > 1 ? XRR_PRODUCT " is idle" : "", dim, bg); return; }
    for (int i = 0; i < N.nparts && y + 2 * step <= foot; i++, y += step, left--) {
        const struct mon_part *m = &N.part[i]; int x = p->text(p->x, y, PEN_TEXT, m->name, ink, bg) + 8;
        const char *w = m->spare ? "in spare time" : WHERE[m->where];
        if (x + p->text_w(PEN_SMALL, w) + 8 < bar_x) p->text(x, y + text - small, PEN_SMALL, w, dim, bg);
        p->fill(bar_x, y, bar_w, text, GROUND); p->fill(bar_x, y, m->v * bar_w / most > 1 ? m->v * bar_w / most : 2, text, m->spare ? PLAYER : ink);
        snprintf(t, sizeof t, "%d.%d %%", m->v / 10, m->v % 10); right(p, p->x + p->w, y, PEN_TEXT, t, ink);
    }
    if (left > 0) { snprintf(t, sizeof t, "and %d smaller", left); p->text(p->x, y, PEN_SMALL, t, dim, bg); }
}
static void draw(const page_pen *p)
{
    const uint16_t bg = p->c[PC_BG], ink = p->c[PC_TEXT], dim = p->c[PC_DIM];
    const int big = p->w > 400, small = p->cap(PEN_SMALL), value = p->cap(PEN_VALUE);
    char t[96]; int y = p->y, h = value + small + (big ? 28 : 20), bad = N.grade > MG_FINE, foot = p->y + p->h - 2 * small - (big ? 16 : 10);
    /* the sentence: when it is not fine it stands out by being light */
    p->fill(p->x, y, p->w, h, N.grade == MG_BAD ? ink : N.grade == MG_BUSY ? LIGHT : GROUND);
    { uint16_t on = N.grade == MG_BAD ? ink : N.grade == MG_BUSY ? LIGHT : GROUND, fg = bad ? bg : ink; int x = p->x + 8;
      const char *say = g_nr ? N.say : "Measuring"; int room = p->w - 16;
      int under = room;                            /* the second line's */
      if (g_nr && N.heat > 0) {                    /* how warm the player is has a place of its own, at the right; the small menu has no room for its name */
          static const char L[] = "Temperature"; const int pen = big ? PEN_VALUE : PEN_TEXT, lw = big ? p->text_w(PEN_SMALL, L) : 0; snprintf(t, sizeof t, "%d C", N.heat); const int tw = p->text_w(pen, t), r = p->x + p->w - 8;
          p->text(r - tw, y + (big ? 10 : 7), pen, t, fg, on); room -= (tw > lw ? tw : lw) + (big ? 20 : 10);
          if (big) { p->text(r - lw, y + h - small - 8, PEN_SMALL, L, bad ? bg : LIGHT, on); under = room; }
      }
      int size = p->text_w(PEN_VALUE, say) <= room ? PEN_VALUE : p->text_w(PEN_TEXT, say) <= room ? PEN_TEXT : PEN_SMALL;
      fit(p, x, y + (big ? 10 : 7), room, size, say, fg, on);
      fit(p, x, y + h - small - (big ? 8 : 6), under, PEN_SMALL, g_nr ? N.todo : "", bad ? bg : LIGHT, on); }
    y += h + (big ? 14 : 9);
    if (g_parts) draw_parts(p, y, foot); else draw_all(p, y, foot);
    /* what of ours works most, and what this page needs itself */
    int n = 0; t[0] = 0;
    for (int i = 0, k = 0; i < N.nparts && k < 2; i++) if (!N.part[i].spare) n += snprintf(t + n, sizeof t - (size_t)n, "%s%s %d.%d %%", k++ ? ", " : "Busiest: ", N.part[i].name, N.part[i].v / 10, N.part[i].v % 10);
    if (N.spare[0] + N.spare[1] > 1 && n < 60) n += snprintf(t + n, sizeof t - (size_t)n, ", %d %% in spare time", N.spare[0] + N.spare[1]);
    if (p->text_w(PEN_SMALL, t) > p->w) t[0] = 0;
    if (g_parts) snprintf(t, sizeof t, "100 %% = one processor");
    fit(p, p->x, foot, p->w, PEN_SMALL, t[0] ? t : "Grey: stock. White: " XRR_PRODUCT, ink, bg);
    snprintf(t, sizeof t, xrr_monitor_strip(-1) ? "Shown on every screen. PUSH: hide" : "PUSH: show on every screen");
    p->text(p->x, foot + small + (big ? 10 : 7), PEN_SMALL, t, dim, bg);
    if (big && g_nr > 1 && !g_parts) right(p, p->x + p->w, foot + small + 10, PEN_SMALL, "Grey: stock. White: " XRR_PRODUCT, dim);
}
static const char *page_row(void) { return N.grade == MG_WAIT ? "wait" : N.grade == MG_FINE ? "fine" : N.grade == MG_BUSY ? "busy" : "bad"; }
const menu_page xrr_monitor_page = { "Performance", page_open, page_close, page_turn, page_push, NULL, page_tick, page_keys, draw, NULL, NULL, NULL, NULL, page_row };
