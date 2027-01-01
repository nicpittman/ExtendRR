/* gfxtest.c -- ExtendRR: MODS menu > More > Tests > "Screen work" and "Graphics chip": what the player's screen costs, and what its
 * graphics chip can do. The functions for other runs are in gfxtest.h, the files in gfx.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   gfxtest = off    nothing of it is there, not even its lines on the page
 *             on     the two lines are on the page. With test_profile = developer it is "on" without a line in ExtendRR.txt. In the
 *                    other test modes the module is never started, whatever is written here (core/features.c)
 *             screen / chip     one of them runs; the page writes it, and at the end it is "on" again
 *
 * "Screen work" only looks. "Graphics chip" asks first, needs both decks stopped, for a chip that does not answer takes the covers with it until power off. Nothing
 * of either is written to the player, and nothing of it is shown. BACK stops both at once.
 *
 * This file is the poll thread's part: the boxes, the songs, and the watch over the thread that asks the chip.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/stockui.h"
#include "../../ask/prof.h"
#include "../tests/left.h"
#include "../../ask/deck3.h"
#include "../tests/need.h"
#include "../tests/songs.h"
#include "../tests/tests.h"
#include "gfx.h"

#define NOTHING_MS 60000                         /* so long "Screen work" waits for the PLAY screen */
#define LAST_MS 3000                             /* after a stop: so long the line stays, and so long it has to put away what it had */
static int g_offered, g_quick = 1000;
static int is(const char *w) { char v[16]; return xrr_cfg("gfxtest", v, sizeof v) && !strcmp(v, w); }

/* ---- the runs, whoever started them ---- */
static struct { int st, songs, late, done; long waits, at, moved; } S;       /* GX_SCREEN's: st as GX_ */
static int g_runs = -1;                          /* the part that is at work */
static char g_view[24]; static int g_view_moved; /* the DJ's own view, while the player's screen is looked at */
static void view(int players)
{
    char v[24];
    if (players && !g_view_moved && xrr_cfg("view", v, sizeof v) && strcmp(v, "player")) { snprintf(g_view, sizeof g_view, "%s", v); g_view_moved = 1; xrr_cfg_set("view", "player"); }
    if (!players && g_view_moved) { g_view_moved = 0; xrr_cfg_set("view", g_view); }
}
int xrr_gx_offered(void) { return __atomic_load_n(&g_offered, __ATOMIC_ACQUIRE) && !is("off"); }
int xrr_gx_takes(int part) { return part == GX_SCREEN ? GS_MS / 1000 + 2 : gc_takes(part); }
int xrr_gx_screen(struct gx_screen *o) { gs_numbers(o); return o->pages > 0; }
int xrr_gx_chip(struct gx_chip *o) { gc_chip(o); for (int i = 0; i < GX_STEPS; i++) if (o->step[i].is) return 1; return 0; }
int xrr_gx_songs(struct gx_songs *o) { gc_songs(o); return o->load[0].is; }
int xrr_gx_start(int part, int quick)
{
    if (!g_offered || part < 0 || part >= GX_PARTS) return -2;
    if (g_runs >= 0 || gs_busy()) return -1;
    g_quick = quick;
    if (part != GX_SCREEN) {
        const int rc = gc_start(part, quick);
        if (!rc) { g_runs = part; S.waits = 0; if (part == GX_CHIP) gs_ask_windows(1); }
        return rc;
    }
    if (gs_start(quick)) { S.st = GX_CANNOT; return -2; }
    if (xrr_prof_start()) xrr_log("GFXTEST_SCREEN the sound is not watched here");
    view(1); S.st = GX_RUNS; S.waits = 0; S.at = S.moved = xrr_now_ms(); g_runs = part; (void)xrr_prof_gap();
    return 0;
}
void xrr_gx_stop(void) { gs_stop(); gc_stop(); }
int xrr_gx_state(int part, struct gx_show *o)
{
    if (part < 0 || part >= GX_PARTS) return GX_NOT_YET;
    if (part != GX_SCREEN) return gc_state(part, o);
    if (o) {
        const int left = (GS_MS - gs_done_ms() + 999) / 1000;
        memset(o, 0, sizeof *o); o->part = part; o->at = o->of = 1; o->left_s = left > 0 ? left : 1; o->waits = !S.songs ? 2 : rrp_stock_screen() == 1 ? 0 : 3;
        snprintf(o->what, sizeof o->what, "The player's screen");
    }
    return S.st;
}
static void say_screen(void)
{
    static const char *const NAME[] = { "?", "PLAY", "song list", "TAG LIST", "details", "?", "UTILITY" };
    struct gx_screen s; gs_numbers(&s);
    for (int i = 0; i < s.pages; i++) {
        const struct gx_page *p = &s.page[i];
        xrr_log("GFXTEST_SCREEN screen=\"%s\" seconds=%d pictures=%d.%d copies=%d.%d dots=%d see_through=%d box=%d known=%d blocks=%d changed=%d compared=%d", p->screen > 0 && p->screen < 7 ? NAME[p->screen] : "?", (int)p->seconds,
                (int)p->pictures10 / 10, (int)p->pictures10 % 10, (int)p->copies10 / 10, (int)p->copies10 % 10, (int)p->dots, (int)p->keyed, (int)p->box, (int)p->known, (int)p->blocks, (int)p->changed, (int)p->pairs);
        xrr_log("GFXTEST_SAVING screen=\"%s\" copy_us=%d wall_us=%d points=%d.%d own_boxes=%d.%d changed_blocks=%d.%d", p->screen > 0 && p->screen < 7 ? NAME[p->screen] : "?", (int)p->copy_us, (int)p->wall_us, (int)p->points10 / 10, (int)p->points10 % 10,
                (int)p->save_known10 / 10, (int)p->save_known10 % 10, (int)p->save_blocks10 / 10, (int)p->save_blocks10 % 10);
    }
    if (!s.pages) xrr_log("GFXTEST_SCREEN nothing was looked at");
}
static void work(long now)                       /* every poll: what is at work gets what it needs, and is watched */
{
    struct gw_pic p;
    const int dead = gc_watch(now), part = g_runs;
    if (part < 0) return;
    const int may = part == GX_CHIP ? so_still() == 0 : so_need(3000) == 1;
    if (may) S.waits = 0; else if (!S.waits) S.waits = now;
    if (S.waits && now - S.waits > (g_quick < 1000 ? 20000 : SO_NOBODY_MS)) { xrr_log("GFXTEST nobody %s", part == GX_CHIP ? "stopped the decks" : "brought two songs"); xrr_gx_stop(); }
    if (rrp_computer_mode() == 1 || !xrr_mods_on()) xrr_gx_stop();
    if (part == GX_SCREEN) {
        S.songs = may; gs_run(may);
        if (gs_done_ms() != S.done || !may) { S.done = gs_done_ms(); S.moved = now; }
        else if (now - S.moved > (g_quick < 1000 ? 20000 : NOTHING_MS)) { xrr_log("GFXTEST_SCREEN the main screen was not there for a minute"); gs_stop(); }
        const uint32_t gap = xrr_prof_gap();
        if (gap > (g_quick < 1000 ? 3000000u : 2400u)) { xrr_log("GFXTEST_LATE %u us between two blocks of the sound", (unsigned)gap); S.late = 1; gs_stop(); }
        const int over = gs_done_ms() >= GS_MS;
        if (over) gs_stop();
        if (gs_busy()) return;
        gs_ended(); view(0); say_screen();
        struct gx_screen n; gs_numbers(&n);
        S.st = S.late ? GX_LATE : over && n.pages ? GX_DONE : over ? GX_CANNOT : GX_STOPPED; S.late = 0; g_runs = -1;
        xrr_log("GFXTEST_END part=screen how=%d seconds=%ld", S.st, (now - S.at) / 1000);
        return;
    }
    if (part == GX_CHIP && gs_windows(&p, 1)) gs_ask_windows(0);
    gc_go(may);
    if (dead || gc_state(part, NULL) != GX_RUNS) { gs_ask_windows(0); g_runs = -1; }
}

/* ---- the boxes ---- */
enum { OFF, ASK, GATE, RUN, ENDS, RESULT };      /* GATE: Deck 3 plays, and the question about it is up (ask/deck3.h) */
#define FIRST (SO_STILL | SO_LATER)              /* the chip: nothing plays at first, two songs later */
static struct { int st, chip, part, big, how, usb; long at; const char *why; } G;
static void hide_or(const struct ts_box *b) { if (ts_covered()) ts_box(NULL); else ts_box(b); }
static void title(struct ts_box *b, const char *more) { memset(b, 0, sizeof *b); snprintf(b->title, sizeof b->title, "%s%s", G.chip ? "GRAPHICS CHIP" : "SCREEN WORK", more); }
#define LINE(b, i, l, ...) do { (b)->line[i].look = (l); snprintf((b)->line[i].text, sizeof (b)->line[i].text, __VA_ARGS__); } while (0)
static void ask_box(void)
{
    struct ts_box b; struct so_say y; title(&b, "");
    snprintf(b.head, sizeof b.head, "Test the graphics chip?");
    ts_still_lines(&b, 0, so_say(&y, FIRST) ? &y : NULL);
    LINE(&b, 2, TG_LOOK, "Covers may stop loading until you power off.");
    LINE(&b, 3, TG_LOOK, "Not during a set.");
    snprintf(b.left, sizeof b.left, "about 2 minutes"); snprintf(b.push, sizeof b.push, "start"); snprintf(b.back, sizeof b.back, "not now");
    hide_or(&b);
}
static void run_box(void)
{
    struct ts_box b; struct gx_show s; struct so_say y;
    xrr_gx_state(G.part, &s); title(&b, "");
    const int first = xrr_gx_takes(GX_CHIP), all = G.chip ? first + xrr_gx_takes(GX_SONGS) : xrr_gx_takes(GX_SCREEN), left = s.left_s + (G.chip && G.part == GX_CHIP ? xrr_gx_takes(GX_SONGS) : 0);
    const int songs = (s.waits == 1 || s.waits == 2) && so_say(&y, s.waits == 1 ? FIRST : SO_TWO);
    const int must = s.waits == 3 || songs;      /* it asks for something: always the large one */
    b.small = !G.big && !must; b.of = all; b.done = all > left ? all - left : 0;
    if (s.waits == 3) { b.head_look = TG_LOOK; snprintf(b.head, sizeof b.head, "Go back to the decks"); LINE(&b, 0, 0, "The test waits for you."); }
    else if (b.small) snprintf(b.head, sizeof b.head, "%s", s.what);
    else { snprintf(b.head, sizeof b.head, ND_HANDS); LINE(&b, 0, 0, "Now: %s", s.what); LINE(&b, 1, 0, G.part == GX_CHIP ? "You see and hear nothing of it. Two songs start later." : G.chip ? "Both songs play on." : "Both songs play on, and the main screen stays."); }
    ts_left(b.left, sizeof b.left, G.chip ? s.at + (G.part == GX_SONGS ? 9 : 0) : 0, G.chip ? 9 + GX_LOADS : 0, left, 0);
    if (!must) snprintf(b.push, sizeof b.push, G.big ? "small" : "big");
    snprintf(b.back, sizeof b.back, "stop the test");
    if (songs) { memset(b.line, 0, sizeof b.line); ts_songs_box(&b, &y); }
    hide_or(&b);
}
#define T10(x) (int)(x) / 10, (int)(x) % 10
static int summary(struct ts_box *b, char *one, size_t n)      /* the result: a few plain lines, and one for the page. -> TG_ */
{
    int k = 0;
    if (!G.chip) {
        struct gx_screen s; const struct gx_page *p = &s.page[0];
        if (!xrr_gx_screen(&s)) { const char *w = G.how == GX_CANNOT ? "This player's screen cannot be read" : "Nothing was measured"; snprintf(b->head, sizeof b->head, "%s", w); snprintf(one, n, "%s", w); return TG_NONE; }
        snprintf(b->head, sizeof b->head, "One picture copies %d.%d screens", p->dots / GX_DOTS, p->dots % GX_DOTS * 10 / GX_DOTS);
        LINE(b, 0, 0, "%d.%d frames per second, %d.%d windows each", T10(p->pictures10), T10(p->copies10));
        LINE(b, 1, 0, "The copies take %d.%d %% of processor 1", T10(p->points10));
        LINE(b, 2, 0, "%d.%d %% of the screen really changed", T10((int64_t)p->changed * 1000 / GX_DOTS));
        LINE(b, 3, TG_OK, "Copy only each window's own part: at most %d.%d %% less", T10(p->save_known10));
        LINE(b, 4, TG_OK, "Copy only what changed: at most %d.%d %% less", T10(p->save_blocks10));
        snprintf(one, n, "copies take %d.%d %%, at most %d.%d %% of that can go", T10(p->points10), T10(p->save_blocks10));
        return TG_OK;
    }
    static const uint8_t SHOW[] = { GX_COPY10, GX_LARGER, GX_FILL, GX_PIECES, GX_THERE_BACK, GX_WINDOWS };
    struct gx_chip c; struct gx_songs s;
    xrr_gx_chip(&c); xrr_gx_songs(&s);
    for (unsigned i = 0; i < sizeof SHOW; i++) {
        const struct gx_step *t = &c.step[SHOW[i]]; const char *name = SHOW[i] == GX_COPY10 ? "Copy" : xrr_gx_step_name[SHOW[i]];
        if (!t->is) continue;
        if (t->is > 1) LINE(b, k, TG_LOOK, "%s: %s", name, t->is == 2 ? "the picture was wrong" : "the chip refused it");
        else LINE(b, k, TG_OK, "%s: chip %d.%d ms, processor %d.%d ms, core free %d %%", name, (int)t->chip_us / 1000, (int)t->chip_us / 100 % 10, (int)t->cpu_us / 1000, (int)t->cpu_us / 100 % 10, (int)t->free_pc);
        k++;
    }
    const struct gx_load *a = &s.load[GX_ALONE], *z = NULL;
    for (int i = GX_AT20; i < GX_LOADS; i++) if (s.load[i].is) z = &s.load[i];
    if (a->is && z) { LINE(b, k, z->drops > a->drops || z->late_blocks > a->late_blocks ? TG_LOOK : TG_OK, "Two songs: longest sound block %d.%02d ms, without the chip %d.%02d ms", (int)z->longest_us / 1000, (int)z->longest_us / 10 % 100, (int)a->longest_us / 1000, (int)a->longest_us / 10 % 100); }
    const char *w = gc_why();
    snprintf(b->head, sizeof b->head, "%s", w[0] ? w : G.how == GX_DONE ? "Done. The chip works" : "Stopped");
    if (G.how == GX_DEAD) { memset(b->line, 0, sizeof b->line); LINE(b, 0, TG_LOOK, "Power off and on. Until then covers may not load."); LINE(b, 1, 0, "The music plays on. The chip is not asked again."); }
    if (w[0]) snprintf(one, n, "%s", w); else snprintf(one, n, "copy: chip %d.%d ms, processor %d.%d ms", (int)c.step[GX_COPY10].chip_us / 1000, (int)c.step[GX_COPY10].chip_us / 100 % 10, (int)c.step[GX_COPY10].cpu_us / 1000, (int)c.step[GX_COPY10].cpu_us / 100 % 10);
    return G.how == GX_DONE ? TG_OK : G.how == GX_STOPPED && !w[0] ? TG_NONE : TG_LOOK;
}
static void result_box(void)
{
    struct ts_box b; char one[72];
    title(&b, ": RESULT"); b.head_look = summary(&b, one, sizeof one);
    ts_box_ends(&b, 0); hide_or(&b);
}

/* ---- beginnings and ends ---- */
static void stop_now(void) { xrr_gx_stop(); }    /* key thread */
static void off(void) { ts_box_end(); G.st = OFF; t3_keep(T3_CHIP, T3_NONE); if (!is("on") && !is("off")) xrr_cfg_set("gfxtest", "on"); }
static void over(int how, long now)
{
    struct ts_box b; char one[72] = "stopped"; int grade;
    G.how = how; memset(&b, 0, sizeof b); grade = summary(&b, one, sizeof one);
    const int test = G.chip ? TS_CHIP : TS_SCREENWORK;
    if (xrr_tests_said) xrr_tests_said(test, how == GX_STOPPED && G.why ? TG_NONE : grade, how == GX_STOPPED && G.why ? "stopped" : one, 1);
    if (xrr_tests_ended) { if (how == GX_STOPPED) xrr_tests_ended(test, "stopped %s", G.why ? G.why : "because nobody came"); else xrr_tests_ended(test, "%s", how == GX_DONE ? "done" : one); }
    if (G.usb) ts_save_later(); else ts_save(NULL, NULL);
    t3_keep(T3_CHIP, T3_NONE); ts_box_begin(TB_GFX, NULL); G.st = RESULT; G.at = now;
    if (!is("on") && !is("off")) xrr_cfg_set("gfxtest", "on");
}
static void begin(int part, long now)
{
    if (part != GX_SONGS) { G.big = 0; G.why = NULL; G.usb = 0; }
    G.part = part; G.at = now; ts_box_begin(TB_GFX, stop_now);
    const int rc = xrr_gx_start(part, g_quick);
    G.st = RUN;
    if (rc) { xrr_log("GFXTEST not started: %s", gc_dead() ? "the chip did not answer before" : "it cannot run now"); over(gc_dead() ? GX_DEAD : GX_CANNOT, now); return; }
    run_box();
}
static void step(long now)
{
    const int want = is("screen") ? 1 : is("chip") ? 2 : 0;
    if (G.st == OFF && !want) return;
    if (G.st == OFF || (G.st == RESULT && want)) {
        const int page = ts_from_page(1);
        if (g_runs >= 0) return;                 /* another run is at it */
        if (!page && G.st == OFF && !ts_box_free(TB_GFX)) return;
        G.chip = want == 2; G.at = now;
        if (!G.chip && page) { begin(GX_SCREEN, now); return; }
        if (G.chip && gc_dead()) { G.usb = 0; G.why = NULL; over(GX_DEAD, now); return; }
        ts_box_begin(TB_GFX, NULL); G.st = ASK;
        if (!G.chip) { begin(GX_SCREEN, now); return; }
        xrr_log("GFXTEST asks: PUSH starts it, BACK does not");
    }
    if (G.st == RESULT && ts_box_lost(TB_GFX)) { if (ts_box_free(TB_GFX)) ts_box_end(); G.st = OFF; return; }
    if (G.st == GATE) {                          /* the answers are that question's. The chip is asked while nothing at all sounds */
        const int go = want ? t3_gate(T3_CHIP) : T3_NOT;
        if (go == T3_NOT) { xrr_log("GFXTEST not started"); off(); }
        if (go == T3_GO) { so_push(); begin(GX_CHIP, now); }
        return;
    }
    const int said = ts_box_answer();
    switch (G.st) {
    case ASK:
        if (said >= TA_BACK || !want) { xrr_log("GFXTEST not started"); off(); }
        else if (said == TA_PUSH) { ts_box_end(); G.st = GATE; }
        else ask_box();
        break;
    case RUN: {
        const int st = xrr_gx_state(G.part, NULL);
        if (said >= TA_BACK || !want) { G.usb = said == TA_USB; G.why = !want ? "by its setting" : G.usb ? "by USB STOP" : "with BACK"; xrr_gx_stop(); view(0); ts_box(NULL); G.st = ENDS; G.at = now; }
        if (st == GX_RUNS && G.st == RUN) { if (said == TA_PUSH && !so_push()) G.big = !G.big; run_box(); break; }
        if (st == GX_RUNS || g_runs >= 0) break;
        if (st == GX_DONE && G.part == GX_CHIP && G.st == RUN) { begin(GX_SONGS, now); break; }
        over(G.st == ENDS && st != GX_DEAD ? GX_STOPPED : st, now);
        break; }
    case ENDS:                                   /* the thread puts away what it had; a chip that hangs shows after 2 s */
        if (g_runs < 0) over(gc_dead() && G.chip ? GX_DEAD : GX_STOPPED, now);
        else if (now - G.at > 2 * LAST_MS) { xrr_log("GFXTEST stopped; its thread still waits for something"); over(GX_STOPPED, now); }
        break;
    case RESULT:
        if (said >= TA_PUSH) { ts_box_end(); G.st = OFF; break; }
        if (G.how == GX_STOPPED && G.why) {      /* by hand: no page, only a line that says where it went */
            struct ts_box b; title(&b, ""); b.small = 1; snprintf(b.head, sizeof b.head, "Stopped. %.50s", ts_save_says()); hide_or(&b);
            if (!strcmp(ts_save_says(), "SAVING TO USB")) G.at = now;
            if (now - G.at > LAST_MS) { ts_box_end(); G.st = OFF; }
            break;
        }
        result_box();
        break;
    default: break;
    }
}
static int offer(void)                           /* once, when it is switched on: until then nothing of it is there */
{
    char v[16];
    if (ts_box_init()) { xrr_log("GFXTEST_REFUSED it could not hear the keys, so nobody could stop it"); return -1; }
    if (!is("on")) xrr_cfg_set("gfxtest", "on"); /* never by itself at power on */
    if (xrr_cfg("gfxtest_scale", v, sizeof v)) { /* bench: thousandths of every time; by hand (glibc 2.13) */
        int m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 1000; c++) m = m * 10 + (*c - '0');
        if (m >= 20 && m <= 1000) g_quick = m;
    }
    __atomic_store_n(&g_offered, 1, __ATOMIC_RELEASE);
    xrr_log("GFXTEST_READY Tests > Screen work, Graphics chip");
    return 0;
}
static int wanted(void) { char v[16]; return xrr_cfg("gfxtest", v, sizeof v) && strcmp(v, "off"); }
static int gfx_init(void) { return wanted() ? offer() : 0; }
static void gfx_poll(void)
{
    static int no;
    if (!g_offered && (no || !wanted() || (no = offer()) != 0)) return;
    const long now = xrr_now_ms();
    work(now); step(now);
    so_hold(SO_GFX, g_runs == GX_SCREEN || g_runs == GX_SONGS ? SO_TWO : g_runs == GX_CHIP || ((G.st == ASK || G.st == GATE) && G.chip) ? FIRST : 0);
}
const xrr_module xrr_mod_gfxtest = { "gfxtest", 0, gfx_init, gfx_poll, 1 };
