/* full.c -- ExtendRR: a page of the MODS menu in the words full_draw.c draws (see full.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Everything comes from where the small menu has it: the rows from settings.c, the state from menu.c. Menu thread only.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/dc_sign.h"
#include "buttons.h"
#include "cpu_words.h"
#include "filled.h"
#include "../../ask/full.h"
#include "../../ask/live.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"

#define DECKS_MS 200
static fm_page g_now, g_was;
static int g_drawn;                              /* 0 = the picture holds something else */
static int g_top[PG_ALL];                         /* first row shown, per page: the list is where it was after a page */
static fm_deck g_deck[FM_DECKS]; static int g_decks = 2, g_left;     /* how many there are; the deck that the left side works */

int full_on(void)
{
    char v[24];
    if (xrr_cfg("menu_style", v, sizeof v) && !strcmp(v, "original")) return 0;      /* that look stays as it was released */
    return !(xrr_cfg("menu_size", v, sizeof v) && !strcmp(v, "small"));
}
void full_reset(void) { g_drawn = 0; }

static void rows(fm_page *p, const menu_now *m)
{
    static const uint8_t LOOK[] = { [SET_PLAIN] = UI_PLAIN, [SET_ON] = UI_ON, [SET_OFF] = UI_OFF, [SET_STOCK] = UI_STOCK, [SET_NA] = UI_NA, [SET_RUN] = UI_RUNS };
    tree_line line[TREE_LINES]; int at, n = tree_lines(m, line, &at), top = g_top[m->page] = ui_window(g_top[m->page], at, FM_ROWS, n);
    p->top = top; p->n = n;
    for (int i = 0; i < FM_ROWS && top + i < n; i++) {
        fm_row *r = &p->row[i]; int it = line[top + i].item;
        if (line[top + i].head) { r->label = line[top + i].head; r->kind = FM_HEAD; continue; }
        r->label = set_name(it);
        r->st = LOOK[set_shown(it)];
        if (r->st == UI_NA) snprintf(r->v, sizeof r->v, "N/A"); else set_text(it, m->edit && it == m->cur ? m->cand : -1, r->v, sizeof r->v);
        r->kind = (uint8_t)set_kind(it);
        r->ok = r->kind != ROW_SHOWN;
        const btn *b = btn_of_row ? btn_of_row(it) : NULL; if (b) btn_hint(b, r->btn, sizeof r->btn);
        r->cur = it != m->cur ? UI_IDLE : m->edit ? UI_EDITING : UI_SELECTED;
    }
}
static void chip(fm_page *p, const char *t, int is, int offer)
{
    if (p->pane.chips >= FM_CHIPS || !t[0]) return;
    fm_chip *c = &p->pane.chip[p->pane.chips++];
    snprintf(c->t, sizeof c->t, "%s", t); c->is = (uint8_t)is; c->offer = (uint8_t)offer;
}
static void pane(fm_page *p, const menu_now *m)
{
    int i = m->cur, kind = set_kind(i), used = set_now(i), k = m->edit ? m->cand : used, n = set_choices(i), to = set_opens(i); char t[24], help[96];
    p->pane.head = set_name(i); p->pane.no = m->no;
    snprintf(p->pane.help, sizeof p->pane.help, "%s", set_help(i, help, sizeof help));
    if (kind == ROW_OPEN) {                      /* what is there, before it is opened */
        if (set_lists(i)) p->pane.help[0] = 0;      /* the same names follow */
        uint16_t row[TREE_LINES];
        for (int r = 0, all = to && to != PG_INFO && !filled(to) ? set_rows(to, row, TREE_LINES) : 0; r < all; r++) chip(p, set_name(row[r]), FM_NAME, 0);
        return;
    }
    if (!m->no) set_brings(i, m->page, p->pane.more, sizeof p->pane.more);
    if (kind != ROW_DO && set_default(i) >= 0 && set_usable(i) > 0) set_text(i, set_default(i), p->pane.def, sizeof p->pane.def);
    if (kind == ROW_SWITCH || kind == ROW_DO) { p->pane.push = set_push(i); return; }
    if (kind != ROW_CHOOSE) return;
    if (set_max(i)) { p->pane.whole = set_max(i); p->pane.part = k > 0 ? k : 0; return; }
    struct menu_bank b; p->pane.keys = set_bank(i, k, &b);      /* the names, also while the knob goes through the banks */
    for (int c = 0; c < p->pane.keys; c++) { memcpy(p->pane.key[c], b.at[c].key, sizeof p->pane.key[0]); memcpy(p->pane.fx[c], b.at[c].fx, sizeof p->pane.fx[0]); p->pane.ours[c] = b.at[c].ours; }
    int from = n <= FM_CHIPS || k < FM_CHIPS / 2 ? 0 : k - FM_CHIPS / 2, own = set_shown(i) != SET_RUN;      /* in use: light; green while it does something, and ON */
    if (from > n - FM_CHIPS && n > FM_CHIPS) from = n - FM_CHIPS;
    for (int c = from; c < n && c < from + FM_CHIPS; c++) { set_text(i, c, t, sizeof t); chip(p, t, c != used ? FM_PLAIN : own ? FM_USED_STOCK : FM_USED, m->edit && c == m->cand); }
}
/* "RAM 245 MB free": a name, then from its first figure, or after a tab, what it is */
static void line(char o[2][40], const char *l)
{
    int k = 0, e;
    while (l[k] && l[k] != '\t' && l[k] != '.' && (l[k] < '0' || l[k] > '9')) k++;
    for (e = k; e > 0 && l[e - 1] == ' '; ) e--;
    snprintf(o[0], 40, "%.*s", e, l); snprintf(o[1], 40, "%s", l + k + (l[k] == '\t'));
}
static void info(fm_page *p, const menu_now *m)
{
    int on = 0, bad = 0; char l[48];
    p->nmod = m->nmod < XRR_MAX_MODULES ? m->nmod : XRR_MAX_MODULES; p->info_at = m->info_at;
    for (int k = 0; k < p->nmod; k++) { p->mod[k].name = m->mod[k].name; p->mod[k].st = m->mod[k].st; on += m->mod[k].st > 0; bad += m->mod[k].st < 0; }
    for (int i = 0; i < N_INFO; i++) {
        if (i == 1 && bad) snprintf(l, sizeof l, "Mods\t%d on, %d refused", on, bad);
        else if (i == 1) snprintf(l, sizeof l, "Mods\t%d on", on);
        else if (i == 5) snprintf(l, sizeof l, "Your choices\tlast until power off");
        else snprintf(l, sizeof l, "%s", m->info[i]);
        line(p->info[i], l);
    }
    if (m->busy >= 0) { p->busy = 1 + m->busy; cpu_long(p->info[2][1], sizeof p->info[2][1], m->busy, m->cores); }
}

void full_menu(uint16_t *px, const menu_now *m)
{
    fm_page *p = &g_now;
    memset(p, 0, sizeof *p);                     /* compared as bytes */
    p->page = m->page + 1; p->kind = m->keys ? FM_FILLED : m->page == PG_INFO ? FM_INFO : FM_LIST;
    p->title.parent = m->parent; p->foot.back = m->back;
    p->title.first = m->page == PG_MAIN; p->title.guide = m->guide; p->title.state = set_page_state(m->page);
    p->title.version = p->title.first && !p->title.state;                   /* the first page names its release, from the one version constant */
    snprintf(p->title.name, sizeof p->title.name, "%s", set_heading(m->page));
    memcpy(p->deck, g_deck, sizeof p->deck); p->decks = g_decks;
    if (p->kind == FM_FILLED) { p->foot.turn = m->keys[0]; p->foot.push = m->keys[1]; }
    else if (p->kind == FM_INFO) { info(p, m); p->foot.turn = full_info_last(p->nmod) ? "more" : NULL; p->foot.push = "show the splash screen"; }
    else {
        rows(p, m); pane(p, m);
        if (p->n > FM_ROWS) { p->title.at = m->at + 1; p->title.n = m->n; }      /* p->n: with the sub-headings */
        p->foot.edit = m->edit;
        p->foot.turn = m->edit ? "change" : "move"; p->foot.part = !m->edit && p->n > FM_ROWS && p->n > m->n ? "next heading" : NULL; p->foot.push = m->edit ? set_takes(m->cur, 1) : set_push(m->cur);
    }
    if (!g_drawn) g_was.page = 0;                /* no page has that number */
    g_drawn = 1;
    full_draw(px, p, &g_was);
    const ui_surface s = { px, FM_W, FM_H };
    if (p->kind == FM_LIST && filled_under(m->page) && m->n < FM_ROWS - 4) {
        int y = FM_ROW_Y + m->n * FM_ROW_H + 10, h = FM_ROW_Y + FM_ROWS * FM_ROW_H - y;
        ui_fill(&s, FM_X, y, FM_ROW_W, h, UI_BLACK);
        filled_draw(px, FM_W, FM_X, y, FM_ROW_W, h, m->edit ? set_offer(m->cur, m->cand) : -1);
    }
    if (p->kind != FM_FILLED) return;
    ui_fill(&s, 0, FM_Y - 6, FM_W, FM_GH + 12, UI_BLACK);
    filled_draw(px, FM_W, FM_X, FM_Y, FM_GW, FM_GH, -1);
}

int full_tick(long now)
{
    static long last;
    fm_deck was[FM_DECKS]; const int had = g_decks;
    if (deck_sign_now() != g_left) { g_left = deck_sign_now(); return 1; }
    if (last && now - last < DECKS_MS) return 0;
    last = now;
    memcpy(was, g_deck, sizeof was);
    g_decks = deckline_all(g_deck, now);
    return had != g_decks || memcmp(was, g_deck, sizeof was) != 0;
}
