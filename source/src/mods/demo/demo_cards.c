/* demo_cards.c -- ExtendRR: demo mode, the pages of the MODS menu one row after the other, and the two lines every
 * picture has (see demo_int.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rows come from settings.c, their order and names from tree_order.h, so what is new there is new here. Not on CDJ View's thread: what a setting is now, or what
 * this stick has to choose from. Only the table and the names of the choices are read.
 */
#include "../../core/xrr.h"
#include "../../platform/bpm.h"
#include "../../ui/ui.h"
#include "../../ask/full.h"
#include "../../ask/live.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"
#include "demo_int.h"

static int shown(int i, int page)
{
    const setting *s = set_at(i); int on;
    if (!tree_on(i, page) || set_door(i) || s->live == LV_STYLE || s->live == LV_SAVE || s->live == LV_PROBE || s->live == LV_SHOT) return 0;
    return !s->module || xrr_module_switch(s->module, &on) >= 0;
}
int dm_card_rows(int page) { uint16_t r[TREE_LINES]; int n = 0, all = tree_all(page, r, TREE_LINES); if (page == PG_INFO) return 4; for (int k = 0; k < all; k++) n += shown(r[k], page); return n; }
int dm_card_at(int page, int row) { uint16_t r[TREE_LINES]; int all = tree_all(page, r, TREE_LINES); for (int k = 0; k < all; k++) if (shown(r[k], page) && !row--) return r[k]; return -1; }

/* What is offered on that row, and what it is as the package comes: names from the table, nothing asked of the player */
static const char *const RADIO[LV_RADIO_END - LV_RADIO + 1][6] = { { "MANUAL", "RADIO" }, { "SAME VIBE", "THIS LIST", "A GENRE", "EVERYTHING" }, { "STEADY", "FASTER", "SLOWER", "SHUFFLE", "IN ORDER" }, { "STAY", "MOVE", "ANY" }, { "ALL", "STARRED", "NEVER PLAYED" }, { "MANUAL", "JUST START", "MIX" } };
static int name(int i, int k, char t[24])
{
    int live = set_at(i)->live;
    t[0] = 0;
    if (live >= LV_RADIO && live <= LV_RADIO_END) { if (k < 6 && RADIO[live - LV_RADIO][k]) snprintf(t, 24, "%s", RADIO[live - LV_RADIO][k]); }
    else if (k < (set_max(i) ? 2 : set_choices(i))) { if (set_max(i) && k) snprintf(t, 24, "1 TO %d %%", set_max(i)); else set_text(i, k, t, 24); }
    return t[0] != 0;
}
static int first(int i)                          /* the choice of a file without that line */
{
    const setting *s = set_at(i); char t[24], d[24];
    for (int k = 0; s->def && !s->live && !set_max(i) && k < set_choices(i); k++) { set_text(i, k, t, sizeof t); ui_caps(d, sizeof d, s->def); if (!strcmp(t, d)) return k; }
    return 0;
}
static void row(fm_row *r, int i, int lit)
{
    char off[24], on[24], more[24]; int k = first(i);
    r->label = set_name(i); r->ok = 1; r->cur = lit ? UI_SELECTED : UI_IDLE;
    if (set_door(i)) { r->kind = ROW_OPEN; r->v[0] = '>'; return; }
    name(i, 0, off); name(i, 1, on);
    r->kind = !strcmp(off, "OFF") && !strcmp(on, "ON") && !name(i, 2, more) ? ROW_SWITCH : on[0] ? ROW_CHOOSE : ROW_DO;
    snprintf(r->v, sizeof r->v, "%s", k ? on : off); r->st = r->kind == ROW_SWITCH ? k ? UI_ON : UI_OFF : UI_STOCK;
    if (k > 1) name(i, k, r->v);
}
static void decks(fm_page *p, const struct cdjv_state *s)
{
    for (int d = 0; d < 2; d++) {
        const struct cdjv_deck *k = &s->deck[d]; fm_deck *o = &p->deck[d]; uint32_t left = k->total_ms > k->elapsed_ms ? (k->total_ms - k->elapsed_ms) / 1000 : 0;
        o->loaded = k->loaded; o->playing = k->playing; o->soon = k->playing && left < 30;
        if (k->have & CDJV_TITLE && k->title) snprintf(o->title, sizeof o->title, "%.*s", (int)sizeof o->title - 1, k->title);
        if (k->have & CDJV_TOTAL) snprintf(o->left, sizeof o->left, "-%u:%02u", (unsigned)(left / 60 % 1000), (unsigned)(left % 60));
        if (k->have & CDJV_BPM) snprintf(o->bpm, sizeof o->bpm, BPM1_F, BPM1(k->bpm_x100));
        o->air = k->have & CDJV_MIX && k->level >= 6;
        if (k->have & CDJV_MSG) { snprintf(o->msg, sizeof o->msg, "%s", k->msg); o->bad = k->msg_bad; }
    }
    p->decks = 2;
}
/* Info as it is in the menu. What only the menu's thread measures is said in words */
static void info(fm_page *p, int at)
{
    static const char *const SAY[N_INFO][2] = { { XRR_PRODUCT, XRR_VERSION " " XRR_BUILD }, { "Mods", "" }, { "Player CPU", "how busy the player is now" }, { "Load", "over 1, 5 and 15 minutes" }, { "RAM", "how much memory is free" }, { "Your choices", "last until power off" } };
    int on, n = 0;
    for (int i = 0; i < N_INFO; i++) for (int k = 0; k < 2; k++) snprintf(p->info[i][k], sizeof p->info[i][k], "%s", SAY[i][k]);
    for (int i = 0; i < xrr_module_count() && p->nmod < XRR_MAX_MODULES; i++) {
        int st, rc; const char *nm = xrr_module_state(i, &st);
        if (!nm || (rc = xrr_module_switch(nm, &on)) == -2) continue;
        p->mod[p->nmod].name = set_module(nm); p->mod[p->nmod++].st = (signed char)(st < 0 ? -1 : rc >= 0 && on); n += st >= 0 && rc >= 0 && on;
    }
    snprintf(p->info[1][1], sizeof p->info[1][1], "%d on", n);
    p->kind = FM_INFO; p->info_at = at; p->foot.push = "splash";
}
/* The menu over the whole screen (ask/full.h), as somebody goes through it */
void dm_card(uint16_t *px, int page, int at, const char *says, const struct cdjv_state *now, int fresh)
{
    static fm_page p, was;                       /* CDJ View's thread only */
    const ui_surface s = { px, DM_W, DM_H }; int n = dm_card_rows(page), i = dm_card_at(page, at), top = page == PG_INFO ? 0 : ui_window(0, at, FM_ROWS, n); char t[24];
    memset(&p, 0, sizeof p);
    p.page = page + 1; p.title.first = page == PG_MAIN;
    snprintf(p.title.name, sizeof p.title.name, "%s", tree_title(page));
    if (page == PG_INFO) info(&p, at);
    else {
        p.top = top; p.n = n; p.foot.push = "change";
        for (int k = 0; k < FM_ROWS && top + k < n; k++) row(&p.row[k], dm_card_at(page, top + k), top + k == at);
    }
    if (page != PG_INFO && i >= 0) {
        p.pane.head = set_name(i); snprintf(p.pane.help, sizeof p.pane.help, "%s", set_at(i)->help);
        if (set_opens(i)) p.pane.push = "opens its page";
        else for (int k = 0; k < FM_CHIPS && name(i, k, t); k++) { snprintf(p.pane.chip[k].t, sizeof p.pane.chip[k].t, "%s", t); p.pane.chip[k].is = k == first(i) && !(set_at(i)->live) ? FM_USED_STOCK : FM_PLAIN; p.pane.chips = k + 1; }
    }
    decks(&p, now);
    if (fresh) was.page = 0;
    int title = was.page != p.page;
    full_draw(px, &p, &was);
    if (!title) return;
    ui_fill(&s, DM_W / 2, 0, DM_W / 2, 52, UI_BAR);      /* MENU closes the menu, not the demo: how to get here stands there */
    ui_text_right(&s, DM_W - 20, 26, &UI_R, says, UI_GREY, UI_BAR);
}

void dm_bar(uint16_t *px, int y, const char *name, const char *says)
{
    const ui_surface s = { px, DM_W, DM_H };
    ui_fill(&s, 0, y, DM_W, DM_BAR, UI_BLACK); ui_fill(&s, 0, y, DM_W, 2, UI_CYAN);
    ui_text_fit(&s, 14, y + 10, DM_W - 28, &UI_L, name, UI_WHITE, UI_BLACK);
    ui_text_fit(&s, 14, y + 39, DM_W - 28, &UI_M, says, UI_GREY, UI_BLACK);
}
void dm_foot(uint16_t *px, int at, int of, const char *name, const char *push, int permille)
{
    const ui_surface s = { px, DM_W, DM_H }; char t[16]; int top = DM_H - DM_FOOT, y = top + (DM_FOOT + 3 - UI_S.cap) / 2, x;
    ui_fill(&s, 0, top, DM_W, DM_FOOT, UI_BLACK); ui_fill(&s, 0, top, DM_W, 2, UI_LINE); ui_fill(&s, 0, top, DM_W * permille / 1000, 2, UI_CYAN);
    ui_block(&s, 8, top + 4, ui_text_w(&UI_S, "DEMO") + 12, DM_FOOT - 5, UI_CYAN, UI_BLACK);
    x = ui_text(&s, 14, y, &UI_S, "DEMO", UI_BLACK, UI_CYAN) + 16;
    snprintf(t, sizeof t, "%d/%d", at, of);
    x = ui_text(&s, x, y, &UI_S, t, UI_GREY, UI_BLACK) + 10;
    int w = ui_hint_w(UI_I_TURN, NULL, "next") + ui_hint_w(UI_I_PUSH, NULL, push) + ui_hint_w(UI_I_N, "BACK", "back") + 4 * UI_GAP, r = DM_W - 10 - w;
    ui_text_fit(&s, x, y, r - x - 12, &UI_S, name, UI_WHITE, UI_BLACK);
    r = ui_hint(&s, r, y, UI_I_TURN, NULL, "next", UI_GREY) + 2 * UI_GAP;
    r = ui_hint(&s, r, y, UI_I_PUSH, NULL, push, UI_AMBER) + 2 * UI_GAP;
    ui_hint(&s, r, y, UI_I_N, "BACK", "exit", UI_GREY);
}
