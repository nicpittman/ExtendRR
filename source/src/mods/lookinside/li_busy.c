/* li_busy.c -- ExtendRR: Look inside > Processor and > Memory: the last minute, second by second, and what has it now (see li_view.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Both pages look the same: a number, columns for the last minute, then the parts. Grey is the stock player, white is ExtendRR, as on the
 * Performance page (../monitor), which also knows how much of a processor is ours: while one of the two is open it measures, once a second.
 * The minute stays when the page is left, up to test15 it was empty each time it opened. Where nobody looked there is a gap of one column.
 * Menu thread. The memory of ExtendRR is what is ours for sure (li_size.h), so the page says "at least".
 */
#include "../../core/xrr.h"
#include "../../platform/meminfo.h"
#include "li_view.h"
#include "../monitor/mon.h"

XRR_MAY_LACK(mon_look);
XRR_MAY_LACK(mon_get);

#define SECONDS 60
#define AWAY_MS 2500                             /* one question a second: after this there was nobody */
#define NONE    (-1)                             /* a column that nobody measured */
#define MIDDLE  UI_RGB(64, 72, 84)               /* neither the player nor us: the system, files in the memory */
enum { MEMORY = 2, ROWS = 3 };                   /* 0 and 1 are the processors */
static struct { struct li_cpu was[2]; int8_t all[ROWS][SECONDS], ours[ROWS][SECONDS]; int cores, n; long at; } B;
static struct mon_now N; static unsigned g_nr;

static void column(const int all[ROWS], const int ours[ROWS])
{
    if (B.n == SECONDS) { for (int k = 0; k < ROWS; k++) { memmove(B.all[k], B.all[k] + 1, SECONDS - 1); memmove(B.ours[k], B.ours[k] + 1, SECONDS - 1); } B.n--; }
    for (int k = 0; k < ROWS; k++) { B.all[k][B.n] = (int8_t)all[k]; B.ours[k][B.n] = (int8_t)ours[k]; }
    B.n++;
}
void li_busy_open(void) { memset(B.was, 0, sizeof B.was); g_nr = 0; if (mon_look) mon_look(1); }
void li_busy_close(void) { if (mon_look) mon_look(0); }

static struct { unsigned long all, free, rss, own, files, kept; } M;      /* KB */
static void memory(const struct li_answer *f)
{
    const char *m = li_live(f, LV_MEMINFO); unsigned long cache = li_kb(m, "Cached:") + li_kb(m, "Buffers:");
    M.all = li_kb(m, "MemTotal:"); M.files = li_kb(m, "Shmem:"); M.kept = cache > M.files ? cache - M.files : 0;
    M.free = rrp_mem_left_mb(m, NULL) * 1024; if (M.free > M.all) M.free = M.all;          /* never what is free by itself: meminfo.h */
    M.rss = li_kb(li_live(f, LV_STATUS), "VmRSS:"); M.own = li_kb(li_live(f, LV_OWN), "Sum:"); if (M.own > M.rss) M.own = M.rss;
}
void li_busy_sample(const struct li_answer *f, long now)
{
    struct li_cpu is; int all[ROWS] = { NONE, NONE, NONE }, ours[ROWS] = { 0 };
    if (B.n && now - B.at > AWAY_MS) column(all, ours);
    B.at = now; B.cores = 0;
    if (mon_get) g_nr = mon_get(&N);
    for (int k = 0; k < 2 && li_cpu(li_live(f, LV_STAT), k, &is); k++) {
        all[k] = li_percent(&B.was[k], &is); B.was[k] = is; B.cores++;
        if (g_nr && N.ours[k] > 0) ours[k] = N.ours[k] < all[k] ? N.ours[k] : all[k] < 0 ? 0 : all[k];
    }
    memory(f);
    if (M.all) { all[MEMORY] = (int)((M.all - M.free) * 100 / M.all); ours[MEMORY] = (int)(M.own * 100 / M.all); if (M.own && !ours[MEMORY]) ours[MEMORY] = 1; }
    column(all, ours);
}

/* ---- drawing ---- */
static void chart(const struct li_ground *g, int y, int h, int k)
{
    ui_fill(g->s, g->x, y, g->w, h, UI_LINE);
    for (int i = 0; i < B.n; i++) {
        int all = B.all[k][i], u = all * h / 100, o = B.ours[k][i] * h / 100, at = SECONDS - B.n + i, x = g->x + g->w * at / SECONDS, w = g->x + g->w * (at + 1) / SECONDS - x - 1;
        if (all < 0) continue;
        if (B.ours[k][i] > 0 && !o) o = 1;
        if (o > u) o = u;
        ui_fill(g->s, x, y + h - u, w, u - o, all >= 90 ? UI_AMBER : UI_USED_STOCK); ui_fill(g->s, x, y + h - o, w, o, UI_USED_OURS);
    }
}
static int newest(int k) { return B.n ? B.all[k][B.n - 1] : NONE; }
static void at_most(const struct li_ground *g, int y, int k)
{
    int most = 0, seconds = 0; char t[48];
    for (int i = 0; i < B.n; i++) if (B.all[k][i] >= 0) { seconds++; if (B.all[k][i] > most) most = B.all[k][i]; }
    if (seconds > 1) { snprintf(t, sizeof t, "at most %d %% in %d s", most, seconds); ui_text_right(g->s, g->x + g->w, y, &UI_S, t, UI_GREY, UI_BLACK); }
}
static int key(const struct li_ground *g, int x, int y, uint16_t c, const char *t)      /* a colour, and what it stands for */
{
    ui_fill(g->s, x, y, UI_S.cap, UI_S.cap, c); return ui_text(g->s, x + UI_S.cap + 6, y, &UI_S, t, UI_GREY, UI_BLACK) + 16;
}
void li_busy_cpu(const struct li_ground *g, const struct li_answer *f)
{
    static const char *const WHERE[] = { [MP_CORE0] = "core 1", [MP_CORE1] = "core 2", [MP_BOTH] = "both cores", [MP_SOUND] = "in the sound" };
    char t[96]; const char *load = li_live(f, LV_LOAD); unsigned long up = 0; int n = 0, y = g->y + 4, end = g->y + g->h - 40, x;
    for (int k = 0; k < B.cores; k++, y += 90) {
        const int now = newest(k);
        snprintf(t, sizeof t, "Core %d", k + 1); ui_text(g->s, g->x, y, &UI_B, t, UI_WHITE, UI_BLACK);
        if (now >= 0) snprintf(t, sizeof t, "%d %%", now); else snprintf(t, sizeof t, "one second");
        x = ui_text(g->s, g->x + 70, y, &UI_B, t, now >= 90 ? UI_AMBER : UI_WHITE, UI_BLACK);
        if (now >= 0 && g_nr && N.ours[k] >= 0) { snprintf(t, sizeof t, XRR_PRODUCT " %d %%", N.ours[k]); ui_text(g->s, x + 14, y + 2, &UI_S, t, UI_GREY, UI_BLACK); }
        at_most(g, y + 2, k); chart(g, y + 20, 56, k);
    }
    x = key(g, g->x, y, UI_USED_STOCK, "Stock player"); if (g_nr) key(g, x, y, UI_USED_OURS, XRR_PRODUCT);
    if (g_nr && N.heat > 0) { snprintf(t, sizeof t, "%d C", N.heat); x = g->x + g->w - ui_text_w(&UI_B, t); ui_text(g->s, x, y, &UI_B, t, UI_WHITE, UI_BLACK); ui_text_right(g->s, x - 8, y + 2, &UI_S, "Temperature", UI_GREY, UI_BLACK); }
    y += 22;
    for (int i = 0; g_nr && i < N.nparts && y + 18 <= end; i++, y += 18) {      /* what of ours works most */
        const struct mon_part *m = &N.part[i];
        x = ui_text(g->s, g->x, y, &UI_S, m->name, UI_WHITE, UI_BLACK) + UI_GAP; ui_text(g->s, x, y, &UI_S, m->spare ? "in spare time" : WHERE[m->where], UI_GREY, UI_BLACK);
        snprintf(t, sizeof t, "%d.%d %%", m->v / 10, m->v % 10); ui_text_right(g->s, g->x + g->w, y, &UI_S, t, UI_WHITE, UI_BLACK);
    }
    for (int sp = 0; load[n] && sp < 3; n++) sp += load[n] == ' ';
    for (const char *p = li_live(f, LV_UPTIME); *p >= '0' && *p <= '9'; p++) up = up * 10 + (unsigned)(*p - '0');
    int slash = 0; while (load[n + slash] && load[n + slash] != '/' && slash < 6) slash++;
    int last = slash + 1; while (load[n + slash] && load[n + last] && load[n + last] != ' ' && last < 14) last++;
    if (load[n]) snprintf(t, sizeof t, "%.*s of %.*s threads want to run now", slash, load + n, last - slash - 1, load + n + slash + 1); else t[0] = 0;
    ui_text(g->s, g->x, g->y + g->h - 34, &UI_S, t, UI_GREY, UI_BLACK);
    snprintf(t, sizeof t, "Power is on for %lu h %02lu min", up / 3600, up / 60 % 60); ui_text(g->s, g->x, g->y + g->h - 16, &UI_S, t, UI_GREY, UI_BLACK);
}
static int wide_(const struct li_ground *g, unsigned long kb) { return (int)((uint64_t)kb * (unsigned)g->w / M.all); }
void li_busy_mem(const struct li_ground *g, const struct li_answer *f)
{
    char t[90]; const int low = M.free < 40 * 1024, high = g->h >= 300 ? 56 : 30, step = g->h >= 300 ? 24 : 20; int y = g->y + 4, x = g->x, end = g->x + g->w;
    (void)f;
    if (!M.all) { ui_text(g->s, g->x, g->y + 92, &UI_B, "Cannot be read", UI_AMBER, UI_BLACK); return; }
    /* what is in use, in this order; the ground behind it is free. "In use" by nobody we know: the system itself */
    const unsigned long used = M.all - M.free, stock = M.rss - M.own, known = M.rss + M.files, rest = used > known ? used - known : 0;
    const struct { const char *name; unsigned long kb; uint16_t c; } PART[] = { { M.own ? "Stock player" : "Stock player and " XRR_PRODUCT, stock, UI_USED_STOCK }, { XRR_PRODUCT, M.own, UI_USED_OURS },
        { "Files in memory, also of " XRR_PRODUCT, M.files, UI_CYAN }, { "The system", rest, MIDDLE }, { "Free", M.free, UI_LINE } };
    ui_text(g->s, x, y, &UI_B, "In use", UI_WHITE, UI_BLACK); snprintf(t, sizeof t, "%lu %%", used * 100 / M.all); ui_text(g->s, x + 70, y, &UI_B, t, low ? UI_AMBER : UI_WHITE, UI_BLACK);
    at_most(g, y + 2, MEMORY); chart(g, y + 20, high, MEMORY); y += 20 + high + 12;
    ui_fill(g->s, x, y, g->w, 16, UI_LINE);
    for (int i = 0; i < 4 && x < end; i++) { int w = wide_(g, PART[i].kb); if (PART[i].kb && w < 2) w = 2; if (w > end - x) w = end - x; ui_fill(g->s, x, y, w, 16, PART[i].c); x += w; }
    y += 28;
    for (int i = 0; i < 5; i++) {
        if (i == 1 && !M.own) continue;          /* it cannot be measured here */
        ui_fill(g->s, g->x, y, UI_R.cap, UI_R.cap, PART[i].c); ui_text(g->s, g->x + 22, y, &UI_R, PART[i].name, UI_WHITE, UI_BLACK);
        if (i == 1) snprintf(t, sizeof t, "at least %lu.%lu MB, %lu.%lu %%", M.own / 1024, M.own % 1024 * 10 / 1024, M.own * 100 / M.all, M.own * 1000 / M.all % 10); else snprintf(t, sizeof t, "%lu MB", PART[i].kb / 1024);
        ui_text_right(g->s, end, y, &UI_B, t, i < 4 ? UI_WHITE : low ? UI_AMBER : UI_GREEN, UI_BLACK);
        y += step;
    }
    snprintf(t, sizeof t, "Of %lu MB. Free includes %lu MB of cached files.", M.all / 1024, (M.kept < M.free ? M.kept : M.free) / 1024); y = g->y + g->h - (g->w > 600 ? 34 : 52);
    ui_text_fit(g->s, g->x, y, g->w, &UI_S, t, UI_GREY, UI_BLACK);
    if (!M.own) return;
    if (g->w > 600) ui_text(g->s, g->x, y + 18, &UI_S, XRR_PRODUCT ": program and fixed memory only. Memory for pictures, lists and sounds is not included.", UI_GREY, UI_BLACK);
    else { ui_text_fit(g->s, g->x, y + 18, g->w, &UI_S, XRR_PRODUCT ": program and fixed memory only. Memory", UI_GREY, UI_BLACK); ui_text_fit(g->s, g->x, y + 36, g->w, &UI_S, "for pictures, lists and sounds is not included.", UI_GREY, UI_BLACK); }
}
