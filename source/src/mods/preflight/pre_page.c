/* pre_page.c -- ExtendRR: MODS menu > More > Set Preflight: the page (see preflight.h), and the module.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h. First what to look through: a whole stick, or one of its playlists. PUSH starts. Then how far it is; BACK
 * stops it at once, closing the menu does not. Then one word, and under it what was found, the worst first; PUSH on a line says what
 * to do about it. BACK goes one step back; the result stays until the next check, a line on top of the first list leads to it.
 *
 * Setting: preflight = off (as delivered) / on. Off: the page says what it is, and PUSH switches it on until power off. Nothing runs and
 * nothing is read before that, and then only what was chosen with PUSH.
 */
#include "../browse/browse.h"
#include "../browse/library.h"
#include "../../ask/page.h"
#include "../../ask/savelog.h"
#include "../../ui/ui.h"
#include "preflight.h"

#define KEEP_MS 180000                           /* the menu closes after 20 s without a key; here somebody reads, or waits */
#define MOST    1000                             /* lines of the first list */
#define DEEP    8                                /* folders in folders */
enum { CHOOSE, RUNS, RESULT, SONG };
enum { L_LAST, L_STICK, L_LIST };
struct line { uint8_t what, kind; uint32_t list, songs; char name[80]; };
static struct {
    int view, cur, top, n;                       /* the first list */
    struct line *line; unsigned gen;
    int at, first;                               /* the result: 0 = save, then what was found */
    int saving; char said[72];
    const char *no;                              /* why it did not start */
    long key, alive; unsigned news; int waits, silent;
} P;
static struct pre_state Q;

static int is_on(void) { return xrr_cfg_on("preflight", 0); }

static int is_there(void) { return pre_look(&Q) && (Q.st == PS_DONE || Q.st == PS_GONE); }        /* a result */

/* ---- what there is to look through ---- */
static void add(int what, int kind, uint32_t list, uint32_t songs, const char *folder, const char *name)
{
    if (P.n >= MOST) return;
    struct line *l = &P.line[P.n++];
    *l = (struct line){ (uint8_t)what, (uint8_t)kind, list, songs, "" };
    if (folder[0]) snprintf(l->name, sizeof l->name, "%.30s / %.46s", folder, name); else snprintf(l->name, sizeof l->name, "%.79s", name);
}
static void lists(const struct lib *l, uint32_t parent, const char *folder, int deep)        /* they are sorted by folder, then as in rekordbox */
{
    uint32_t lo = 0, hi = l->np;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (l->pl[m].parent < parent) lo = m + 1; else hi = m; }
    for (; lo < l->np && l->pl[lo].parent == parent && P.n < MOST; lo++) {
        const struct pls *p = &l->pl[lo]; const char *name = l->pool + p->name;
        if (!p->folder) { if (p->cnt) add(L_LIST, l->kind, p->id, p->cnt, folder, name); }
        else if (deep < DEEP && p->id != parent) lists(l, p->id, name, deep + 1);
    }
}
static void fill(void)
{
    int what = P.n > P.cur ? P.line[P.cur].what : -1, kind = P.n > P.cur ? P.line[P.cur].kind : 0; uint32_t list = P.n > P.cur ? P.line[P.cur].list : 0;
    if (!P.line && !(P.line = malloc(MOST * sizeof *P.line))) return;
    P.n = 0; P.gen = g_lib_gen;
    if (is_there()) add(L_LAST, 0, 0, 0, "", "");
    pthread_mutex_lock(&g_lib_mx);
    for (int k = 2; k <= 3; k++) {
        const struct lib *l = brw_lib_of(k);
        if (!l || !l->n) continue;
        add(L_STICK, k, PRE_STICK, l->n, "", "");
        lists(l, 0, "", 0);
    }
    pthread_mutex_unlock(&g_lib_mx);
    for (int i = 0; i < P.n; i++) if (P.line[i].what == what && P.line[i].kind == kind && P.line[i].list == list) { P.cur = i; return; }
    P.cur = P.top = 0;
}

/* ---- keys ---- */
static void to_result(void) { P.view = RESULT; P.at = P.first = 0; P.said[0] = 0; }
static int page_turn(int d, int fast)
{
    int *cur = P.view == CHOOSE ? &P.cur : &P.at, n = P.view == CHOOSE ? P.n : Q.hits + 1, to = *cur + (fast ? 10 * d : d), least = P.view == SONG;
    P.key = xrr_now_ms();
    if (!is_on() || P.view == RUNS || n <= least) return 0;
    to = to < least ? least : to >= n ? n - 1 : to;
    if (to == *cur) return 0;
    *cur = to; P.no = NULL;
    return 1;
}
static void save(void)
{
    char *t = P.saving ? NULL : pre_text();
    if (!t || savelog_put("preflight", t)) snprintf(P.said, sizeof P.said, "Wait: the last text is still being saved");
    else { P.saving = 1; snprintf(P.said, sizeof P.said, "Saving"); }
    free(t);
}
static int page_push(void)
{
    P.key = xrr_now_ms();
    if (!is_on()) { if (!xrr_cfg_set("preflight", "on")) xrr_log("PREFLIGHT switched on in the menu"); fill(); return 1; }
    if (P.view == RESULT) { if (P.at) P.view = SONG; else save(); return 1; }
    if (P.view != CHOOSE || P.cur >= P.n) return 0;
    const struct line *l = &P.line[P.cur];
    if (l->what == L_LAST) { to_result(); return 1; }
    int rc = pre_start(l->kind, l->list, l->name);
    P.no = rc == -1 ? "The stick is out. Choose again" : rc == -2 ? "Not enough memory now" : rc == -3 ? "Two checks still wait for a stick. Remove the stick" : NULL;
    if (rc) { fill(); return 1; }
    P.view = RUNS; pre_look(&Q);
    return 1;
}
static int page_back(void)
{
    P.key = xrr_now_ms();
    if (P.view == CHOOSE || !is_on()) return 0;
    if (P.view == SONG) { P.view = RESULT; return 1; }
    if (P.view == RUNS) pre_stop();
    P.view = CHOOSE; fill();
    return 1;
}
static void page_open(void)
{
    P.key = xrr_now_ms(); P.no = NULL; P.saving = 0; P.said[0] = 0;
    if (is_there()) { if (P.view < RESULT) to_result(); if (P.at > Q.hits) P.at = 0; }
    else P.view = Q.st == PS_RUNS ? RUNS : CHOOSE;
    fill();
}
static void page_close(void) { free(P.line); P.line = NULL; P.n = 0; }
static void page_keys(const char *w[3])
{
    if (!is_on()) { w[0] = NULL; w[1] = "switch on"; w[2] = "back"; return; }
    w[0] = P.view == RUNS ? NULL : P.view == SONG ? "next song" : "choose";
    w[1] = P.view == CHOOSE ? P.n ? P.line && P.line[P.cur].what == L_LAST ? "open" : "check" : NULL : P.view == RESULT ? P.at ? "open" : "save" : NULL;
    if (P.view == RUNS) w[2] = "stop the check";
    else if (P.view == SONG) w[2] = "results";
    else w[2] = P.view == RESULT ? "choose a list" : "back";
}
static int page_tick(long now)
{
    int changed = 0, st;
    if (P.view == RUNS) {
        pre_look(&Q);
        if (Q.st != PS_RUNS) { if (Q.st == PS_NONE || Q.st == PS_STOPPED) { P.view = CHOOSE; fill(); } else to_result(); P.key = now; changed = 1; }
        if (Q.news != P.news || Q.wait != P.waits || Q.silent != P.silent) { P.news = Q.news; P.waits = Q.wait; P.silent = Q.silent; changed = 1; }
    } else if (P.view == CHOOSE && P.gen != g_lib_gen) { fill(); changed = 1; }
    if (P.saving) {
        const char *file = savelog_put_said(&st);
        if (st) { P.saving = 0; snprintf(P.said, sizeof P.said, st > 0 ? "Saved: ExtendRR_LOG/%.40s" : st == -1 ? "Not saved: no stick with ExtendRR.txt" : "Not saved: the stick cannot be written", file); changed = 1; }
    }
    if (now - P.key >= KEEP_MS) return 0;        /* nobody is here any more: the menu may close, the check goes on */
    if (now - P.alive >= 5000) { P.alive = now; changed = 1; }
    return changed;
}

/* ---- drawing ---- */
static ui_surface S;
static int X, Y, W, H, BIG;
#define SMALL (BIG ? &UI_R : &UI_S)              /* over the whole screen the letters are a size larger */
#define TEXT  (BIG ? &UI_M : &UI_R)
#define VALUE (BIG ? &UI_L : &UI_B)
static const uint16_t LEVEL[] = { [PL_NOTE] = UI_LINE, [PL_WARN] = UI_DIM, [PL_SONG] = UI_WHITE, [PL_STOP] = UI_WHITE }, WORD[] = { UI_GREEN, UI_GREY, UI_RED };      /* neutral; the only colours are those of READY and DO NOT USE */
static int wrap(int y, const ui_font *f, const char *t, uint16_t c)      /* whole words, line by line; -> y after it */
{
    char b[200];
    while (*t) {
        size_t n = strlen(t), fits;
        if (n >= sizeof b) n = sizeof b - 1;
        for (fits = n; ; ) {
            memcpy(b, t, fits); b[fits] = 0;
            if (ui_text_w(f, b) <= W || !strchr(b, ' ')) break;
            while (fits && b[fits - 1] != ' ') fits--;
            while (fits && b[fits - 1] == ' ') fits--;
        }
        ui_text_fit(&S, X, y, W, f, b, c, UI_BLACK);
        y += f->h + (BIG ? 8 : 5); t += fits;
        while (*t == ' ') t++;
    }
    return y;
}
static void name_of(char *o, size_t n, int kind, const char *list) { if (list[0]) snprintf(o, n, "%s", list); else snprintf(o, n, "USB %d, the whole stick", kind - 1); }
static void draw_choose(void)
{
    char t[120]; int h = BIG ? 30 : 23, rows = (H - 24) / h, bar = P.n > rows, w = W - (bar ? UI_SCROLL + 5 : 0);
    ui_text_fit(&S, X, Y + H - SMALL->h, W, SMALL, P.no ? P.no : "Read-only. PUSH: start. BACK: stop", P.no ? UI_WHITE : UI_GREY, UI_BLACK);
    if (!P.n) {
        int on = xrr_browse_running();
        ui_text_fit(&S, X, Y + H / 2 - 24, W, VALUE, on ? "No stick with a rekordbox library" : "The library has not been read", UI_WHITE, UI_BLACK);
        ui_text_fit(&S, X, Y + H / 2 + 4, W, SMALL, on ? "Insert one. It shows here after some seconds" : "Switch on Songs > Read USB library, then restart", UI_GREY, UI_BLACK);
        return;
    }
    P.top = ui_window(P.top, P.cur, rows, P.n);
    for (int i = 0; i < rows && P.top + i < P.n; i++) {
        const struct line *l = &P.line[P.top + i]; int y = Y + i * h, ty = y + (h - 1 - TEXT->cap) / 2, r = X + w - 6;
        ui_ink in = ui_row(&S, X - 6, y, w + 6, h, P.top + i == P.cur ? UI_SELECTED : UI_IDLE, 1);
        if (l->what == L_LAST) { ui_text(&S, X, ty, TEXT, "The last result", in.text, in.bg); ui_text_right(&S, r, ty, TEXT, Q.st == PS_DONE ? pre_word[Q.word] : "not finished", in.text, in.bg); continue; }
        ui_icon_id ic = l->what == L_STICK ? UI_I_USB : UI_I_LIST; int x = X + (l->what == L_LIST ? 14 : 0);
        ui_icon(&S, x, y + (h - 1 - ui_icon_h(ic)) / 2, ic, in.text);
        snprintf(t, sizeof t, "%u song%s", l->songs, l->songs == 1 ? "" : "s");
        r = ui_text_right(&S, r, y + (h - 1 - SMALL->cap) / 2, SMALL, t, in.sub, in.bg) - UI_GAP;
        name_of(t, sizeof t, l->kind, l->name);
        ui_text_fit(&S, x + 24, ty, r - x - 24, TEXT, t, in.text, in.bg);
    }
    if (bar) ui_scroll(&S, X + W - UI_SCROLL, Y, rows * h - 2, P.top, rows, P.n);
}
static void counts(char *o, size_t n)            /* "2 do not play, 5 to look at, 14 notes" */
{
    uint32_t c[4] = { 0 }; size_t at = 0;
    for (int i = 0; i < PR_N; i++) c[pre_rules[i].level] += Q.by[i];
    o[0] = 0;
    if (c[PL_SONG]) at += (size_t)snprintf(o + at, n - at, "%u %s not play, ", c[PL_SONG], c[PL_SONG] == 1 ? "does" : "do");
    if (c[PL_WARN]) at += (size_t)snprintf(o + at, n - at, "%u to look at, ", c[PL_WARN]);
    if (c[PL_NOTE]) at += (size_t)snprintf(o + at, n - at, "%u note%s, ", c[PL_NOTE], c[PL_NOTE] == 1 ? "" : "s");
    if (at) o[at - 2] = 0; else snprintf(o, n, "nothing found");
}
static void draw_runs(void)
{
    static const char *const WAIT[] = { "", "Paused: a deck is loading", "Paused: deck 1 plays from this stick", "Paused: deck 2 plays from this stick", "Paused: the player is recording" };
    char t[140], c[100]; int y = Y + 6, done = Q.n ? (int)((uint64_t)Q.looked * (unsigned)W / Q.n) : 0, line = SMALL->h + (BIG ? 14 : 8); long left = Q.looked ? (long)((int64_t)Q.ms * (Q.n - Q.looked) / Q.looked / 1000) : 0;
    name_of(t, sizeof t, Q.kind, Q.name);
    ui_text_fit(&S, X, y, W, VALUE, t, UI_WHITE, UI_BLACK); y += VALUE->h + 16;
    ui_fill(&S, X, y, W, BIG ? 14 : 10, UI_LINE); ui_fill(&S, X, y, done, BIG ? 14 : 10, Q.wait ? UI_DIM : UI_SELECT); y += BIG ? 30 : 20;
    snprintf(t, sizeof t, "%u of %u songs", Q.looked, Q.n); ui_text(&S, X, y, TEXT, t, UI_WHITE, UI_BLACK);
    if (Q.looked >= 10 && !Q.wait) { if (left >= 90) snprintf(t, sizeof t, "about %ld minutes", (left + 30) / 60); else snprintf(t, sizeof t, "about %ld seconds", left < 5 ? 5 : (left + 4) / 5 * 5); ui_text_right(&S, X + W, y, TEXT, t, UI_GREY, UI_BLACK); }
    y += TEXT->h + 14;
    counts(c, sizeof c); snprintf(t, sizeof t, "So far: %s", c);
    ui_text_fit(&S, X, y, W, SMALL, t, UI_GREY, UI_BLACK); y += line;
    if (Q.mb10) { snprintf(t, sizeof t, "The stick reads %d.%d MB a second", Q.mb10 / 10, Q.mb10 % 10); ui_text(&S, X, y, SMALL, t, UI_GREY, UI_BLACK); }
    y += line + 6;
    if (Q.wait) { wrap(wrap(y, TEXT, WAIT[Q.wait], UI_WHITE), SMALL, "Playback has priority. The check continues automatically.", UI_GREY); }
    else if (Q.silent) wrap(y, TEXT, "The stick does not answer. The check tries again for half a minute.", UI_WHITE);
    ui_text_fit(&S, X, Y + H - SMALL->h, W, SMALL, "You can close the menu, the check continues. The result shows here", UI_GREY, UI_BLACK);
}
static void draw_result(void)
{
    char t[160], c[100]; struct pre_hit q; int bh = BIG ? 40 : 32, y = Y, x = X, gone = Q.st != PS_DONE, up = BIG ? 5 : 4, under = up + TEXT->cap + (BIG ? 9 : 7), h = under + SMALL->h + 5;
    const char *word = gone ? "NO RESULT" : pre_word[Q.word]; uint16_t bg = gone ? UI_GREY : WORD[Q.word];
    int bw = ui_text_w(VALUE, word) + 24;
    ui_block(&S, x, y, bw, bh, bg, UI_BLACK); ui_text(&S, x + 12, y + (bh - VALUE->cap) / 2, VALUE, word, UI_BLACK, bg);
    x += bw + 12;
    name_of(t, sizeof t, Q.kind, Q.name);
    ui_text_fit(&S, x, y + 2, X + W - x, SMALL, t, UI_WHITE, UI_BLACK);
    if (gone) snprintf(t, sizeof t, "The stick was taken out after %u of %u songs", Q.looked, Q.n);
    else if (Q.mb10) snprintf(t, sizeof t, "%u song%s, %d.%d MB a second", Q.looked, Q.looked == 1 ? "" : "s", Q.mb10 / 10, Q.mb10 % 10);
    else snprintf(t, sizeof t, "%u song%s", Q.looked, Q.looked == 1 ? "" : "s");
    ui_text_fit(&S, x, y + bh - SMALL->cap - 3, X + W - x, SMALL, t, UI_GREY, UI_BLACK);
    y += bh + 8;
    counts(c, sizeof c); ui_text_fit(&S, X, y, W, SMALL, c, UI_GREY, UI_BLACK);
    y += SMALL->h + 6;
    int n = Q.hits + 1, rows = (Y + H - y) / h, bar = n > rows, w = W - (bar ? UI_SCROLL + 5 : 0);
    P.first = ui_window(P.first, P.at, rows, n);
    for (int i = 0; i < rows && P.first + i < n; i++, y += h) {
        int k = P.first + i, sel = k == P.at;
        ui_ink in = ui_row(&S, X - 6, y, w + 6, h, sel ? UI_SELECTED : UI_IDLE, 1);
        if (!k) {
            ui_text(&S, X + 12, y + up, TEXT, "Save as text", in.text, in.bg);
            ui_text_fit(&S, X + 12, y + under, w - 18, SMALL, P.said[0] ? P.said : "On the ExtendRR stick, next to the logs", in.sub, in.bg);
            continue;
        }
        if (!pre_hit(k - 1, &q)) break;
        ui_fill(&S, X - 2, y + 4, 6, h - 9, LEVEL[pre_rules[q.rule].level]);
        if (q.nr) snprintf(t, sizeof t, "%s%s%s", q.title[0] ? q.title : "(no title)", q.artist[0] ? ", " : "", q.artist); else snprintf(t, sizeof t, "The stick");
        if (!q.nr && q.rule == PR_MANY) snprintf(t, sizeof t, "All songs together");
        ui_text_fit(&S, X + 12, y + up, w - 18, TEXT, t, in.text, in.bg);
        snprintf(t, sizeof t, "%s. %s", pre_rules[q.rule].what, pre_rules[q.rule].todo);
        ui_text_fit(&S, X + 12, y + under, w - 18, SMALL, t, in.sub, in.bg);
    }
    if (bar) ui_scroll(&S, X + W - UI_SCROLL, Y + H - rows * h, rows * h - 2, P.first, rows, n);
}
static void draw_song(void)
{
    static const char *const SAYS[] = { "GOOD TO KNOW", "CHECK THIS SONG", "DOES NOT PLAY", "THE STICK" };
    struct pre_hit q; char t[180]; int y = Y + 2;
    if (!pre_hit(P.at - 1, &q)) return;
    const pre_rule *r = &pre_rules[q.rule]; const char *said = q.rule == PR_CUT || q.rule == PR_DAMAGED ? "STOPS EARLY OR DOES NOT PLAY" : SAYS[r->level];
    int bh = BIG ? 28 : 20, bw = ui_text_w(SMALL, said) + 16;
    uint16_t bg = r->level >= PL_SONG ? UI_SELECT : UI_LINE; ui_block(&S, X, y, bw, bh, bg, UI_BLACK); ui_text(&S, X + 8, y + (bh - SMALL->cap) / 2, SMALL, said, bg == UI_LINE ? UI_WHITE : UI_BLACK, bg);
    snprintf(t, sizeof t, "%d of %d", P.at, Q.hits); ui_text_right(&S, X + W, y + (bh - SMALL->cap) / 2, SMALL, t, UI_GREY, UI_BLACK);
    y += bh + 12;
    if (q.nr) {
        ui_text_fit(&S, X, y, W, VALUE, q.title[0] ? q.title : "(no title)", UI_WHITE, UI_BLACK); y += VALUE->h + 6;
        snprintf(t, sizeof t, "%s%snumber %u", q.artist, q.artist[0] ? ", " : "", q.nr); ui_text_fit(&S, X, y, W, SMALL, t, UI_GREY, UI_BLACK); y += SMALL->h + 14;
    }
    y = wrap(y, TEXT, r->what, UI_WHITE);
    if (q.why[0]) y = wrap(y, SMALL, q.why, UI_WHITE);
    y = wrap(y + 6, SMALL, r->help, UI_GREY);
    if (q.nr && q.file[0]) ui_text_fit(&S, X, Y + H - SMALL->h, W, SMALL, q.file, UI_DIM, UI_BLACK);
}
static void draw_off(void)
{
    int y = wrap(Y + 4, VALUE, "Set Preflight is off", UI_WHITE) + 6;
    y = wrap(y, SMALL, "Checks a stick or a playlist before a set: missing, damaged or incomplete songs, no beat grid, a wrong BPM, cues after the end.", UI_GREY) + 6;
    y = wrap(y, SMALL, "Read-only. The check pauses while a deck loads, or plays from that stick.", UI_GREY) + 12;
    wrap(y, TEXT, "PUSH: switch on, until power off", UI_WHITE);
}
static void draw(const page_pen *p)
{
    S = (ui_surface){ p->px, p->stride, p->y + p->h }; X = p->x; Y = p->y; W = p->w; H = p->h; BIG = W > 400;
    if (!is_on()) draw_off(); else if (P.view == CHOOSE) draw_choose(); else if (P.view == RUNS) draw_runs(); else if (P.view == RESULT) draw_result(); else draw_song();
}
static const char *page_row(void)
{
    static char t[120]; struct pre_hit q;
    if (!is_on()) return "off";
    if (P.view == RUNS) return "runs";
    if (P.view == CHOOSE) { if (P.cur >= P.n) return ""; if (P.line[P.cur].what == L_LAST) return "The last result"; name_of(t, sizeof t, P.line[P.cur].kind, P.line[P.cur].name); return t; }
    if (!P.at || !pre_hit(P.at - 1, &q)) return "Save as text";
    snprintf(t, sizeof t, "%s: %s", q.title, pre_rules[q.rule].name);
    return t;
}
const menu_page xrr_pre_page = { .title = "Set Preflight", .open = page_open, .close = page_close, .turn = page_turn, .push = page_push, .back = page_back, .tick = page_tick, .keys = page_keys, .draw = draw, .row = page_row };

static int preflight_init(void) { if (xrr_onkey_install()) xrr_log("PREFLIGHT: USB STOP is not seen, the keys are not stock"); else xrr_onkey_subscribe(pre_key); return 0; }
static void preflight_live(int on) { if (!on) pre_halt(); }      /* also when All mods goes off */
const xrr_module xrr_mod_preflight = { "preflight", 0, preflight_init, NULL, 1, preflight_live };
