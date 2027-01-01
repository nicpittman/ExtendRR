/* full_draw.c -- ExtendRR: the picture of the MODS menu over the whole screen (see full.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 800 x 480: the title with the way out, the rows on the left, on the right what the row under the cursor does with all its choices,
 * below them all decks (song, time left, BPM, on air) and what the controls do now. Text, colours and states as everywhere
 * (ui/theme.h). A part is drawn again only when its words changed.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/dc_sign.h"
#include "buttons.h"
#include "../../ask/deckcol.h"
#include "../../ask/full.h"
#include "../../ask/settings.h"

#define TITLE_H 52                               /* a line of 2 under it */
#define ROW_X   12
#define ROW_W   FM_ROW_W
#define ROW_Y   FM_ROW_Y
#define ROW_H   FM_ROW_H
#define PANE_X  428
#define PANE_W  (FM_W - 16 - PANE_X)
#define LIST_H  (FM_ROWS * ROW_H)
#define DECK_Y  408
#define DECK_H  42
#define FOOT_Y  452
#define CARD    UI_RGB(28, 32, 42)
#define CHIP_H  30
#define CHIP_R  36

/* as many words as fit on a line, then the next; returns the y below. A box round it at y + h ends it */
static int words(const ui_surface *s, int x, int y, int w, const ui_font *f, const char *t, uint16_t c)
{
    char line[120]; size_t n = 0;
    while (*t) {
        size_t k = strcspn(t, " "), was = n;
        if (n && n + 1 < sizeof line) line[n++] = ' ';
        if (n + k >= sizeof line) k = sizeof line - 1 - n;
        memcpy(line + n, t, k); line[n + k] = 0;
        if (was && ui_text_w(f, line) > w) { line[was] = 0; ui_text(s, x, y, f, line, c, UI_BLACK); y += f->h + 6; n = 0; continue; }
        n += k; t += k; while (*t == ' ') t++;
    }
    if (n) { ui_text(s, x, y, f, line, c, UI_BLACK); y += f->h + 6; }
    return y;
}

static void title(const ui_surface *s, const fm_page *p)
{
    int y = (TITLE_H - UI_L.cap) / 2, low = y + UI_L.cap, x = 20; char t[24];
    ui_fill(s, 0, 0, FM_W, TITLE_H, UI_BAR);
    if (!p->title.first) {
        const char *parent = p->title.parent ? p->title.parent : "MENU";
        const ui_font *f = ui_text_w(&UI_M, parent) + ui_text_w(&UI_L, p->title.name) > 340 ? &UI_R : &UI_M;
        x = ui_text(s, x, low - f->cap, f, parent, UI_GREY, UI_BAR);
        x = ui_icon(s, x + UI_GAP, low - ui_icon_h(UI_I_MORE) - 3, UI_I_MORE, UI_GREY) + UI_GAP + 2;
    }
    x = ui_text(s, x, y, &UI_L, p->title.name, UI_WHITE, UI_BAR);
    if (p->title.state) {                        /* what this page is about runs, or not: the same switch as in a row */
        const ui_ink in = { UI_BAR, UI_WHITE, UI_GREY }; int w = ui_text_w(&UI_B, p->title.state > 1 ? "ON" : "OFF") + UI_GAP + 32;
        x += 2 * UI_PAD + w; ui_switch(s, x, low - UI_B.cap / 2 - 11, 22, p->title.state > 1 ? 2 : 0, in);
    }
    if (p->title.version) { snprintf(t, sizeof t, "v%s", XRR_VERSION); ui_text(s, x + 2 * UI_PAD, low - UI_R.cap, &UI_R, t, UI_GREY, UI_BAR); }
    else if (p->title.n) { snprintf(t, sizeof t, "%d / %d", p->title.at, p->title.n); ui_text(s, x + 2 * UI_PAD, low - UI_R.cap, &UI_R, t, UI_GREY, UI_BAR); }
    x = FM_W - 20 - ui_hint_w(UI_I_N, "MENU", "close"); ui_hint_on(s, x, low - UI_S.cap, UI_I_N, "MENU", "close", UI_WHITE, UI_BAR);      /* the way out, on every page */
    if (p->title.guide) ui_hint_on(s, x - 2 * UI_PAD - ui_hint_w(UI_I_N, "INFO", "guide"), low - UI_S.cap, UI_I_N, "INFO", "guide", UI_GREY, UI_BAR);
    x -= p->title.guide ? 2 * UI_PAD + ui_hint_w(UI_I_N, "INFO", "guide") : 0;
    deck_sign(s, x - 16 - deck_sign(NULL, 0, 0, 0, p->left), (TITLE_H - 20) / 2, 20, p->left);
    ui_fill(s, 0, TITLE_H, FM_W, 2, UI_CYAN);
}

static void row(const ui_surface *s, int i, const fm_row *r, int w)
{
    int y = ROW_Y + i * ROW_H, h = ROW_H - 1, x = ROW_X + w - UI_GAP; char t[28]; size_t l;
    if (!r->label || r->kind == FM_HEAD) {
        ui_fill(s, ROW_X, y, w, ROW_H, UI_BLACK);
        if (r->label) { ui_text(s, ROW_X + UI_GAP + 2, y + ROW_H - 9 - UI_S.cap, &UI_S, r->label, UI_CYAN, UI_BLACK); ui_fill(s, ROW_X, y + ROW_H - 2, w, 1, UI_CYAN); }
        return;
    }
    ui_ink in = ui_row(s, ROW_X, y, w, ROW_H, (ui_cursor)r->cur, r->ok);
    if (r->cur == UI_EDITING) x = ui_edit_value(s, ROW_X + w, y, h, r->v);
    else if (r->kind == ROW_OPEN) {
        x -= ui_icon_w(UI_I_MORE);
        ui_icon(s, x, y + (h - ui_icon_h(UI_I_MORE)) / 2, UI_I_MORE, in.text);
        if (r->v[0] && r->v[0] != '>') x = ui_pill(s, x - 6, y, h, r->v, (ui_state)r->st, in);
    } else if (r->kind == ROW_SWITCH) x = ui_switch(s, x, y, h, r->st == UI_RUNS ? 2 : r->st == UI_ON, in);
    else if (r->kind == ROW_DO) x = ui_button(s, x, y, h, r->v, in);
    else if (r->kind == ROW_CHOOSE) {
        x -= UI_CHOOSE_W;
        ui_choose(s, x, y, h, in.sub);
        x = ui_pill(s, x - 6, y, h, r->v, r->st == UI_OFF ? UI_STOCK : (ui_state)r->st, in);
    } else if (r->v[0]) x = ui_text_right(s, x, y + (h - UI_B.cap) / 2, &UI_B, r->v, in.sub, in.bg);      /* only shown: no box */
    l = strlen(r->label); if (l > 3 && !strcmp(r->label + l - 3, "...")) l -= 3;      /* the arrow says it */
    snprintf(t, sizeof t, "%.*s", (int)l, r->label);
    const int name = ui_text_w(&UI_M, t);
    int end = r->btn[0] && r->cur != UI_EDITING ? btn_end(ROW_X + w - BTN_X, x, ROW_X + UI_GAP + 2 + name, ui_text_w(&UI_S, r->btn)) : 0;
    if (end) ui_text_right(s, end, y + (h - UI_S.cap) / 2, &UI_S, r->btn, in.sub, in.bg);
    ui_text_fit(s, ROW_X + UI_GAP + 2, y + (h - UI_M.cap) / 2, end ? name : x - ROW_X - 2 * UI_GAP - 2, &UI_M, t, in.text, in.bg);      /* btn_end() found room for both: then the name is never cut */
}

/* The choices, as many on a line as fit; more lines than there is room: the part with the one under the knob, or in use */
static void chips(const ui_surface *s, int y, const fm_page *p)
{
    const fm_chip *c = p->pane.chip; int n = p->pane.chips, room = (ROW_Y + LIST_H - y) / CHIP_R, names = n && c[0].is == FM_NAME;
    int line[FM_CHIPS], at[FM_CHIPS], x = PANE_X, l = 0, look = 0, asked = 0, from, half = PANE_W / 2;
    if (names) {                                 /* what is behind the door: only read */
        const ui_font *f = &UI_R;                /* one name too wide for half of the pane: all of them in the small type, rather than one that is cut */
        for (int k = 0; k < n; k++) if (ui_text_w(&UI_R, c[k].t) > half - 12) f = &UI_S;
        room = (ROW_Y + LIST_H - y) / 24;
        for (int k = 0; k < n && k < 2 * room; k++) {
            const char *t = k == 2 * room - 1 && n > 2 * room ? "and more" : c[k].t;
            ui_text_fit(s, PANE_X + k % 2 * half, y + k / 2 * 24, half - (f == &UI_S ? 4 : 12), f, t, UI_GREY, UI_BLACK);
        }
        return;
    }
    if (room < 1) return;
    for (int k = 0; k < n; k++) {
        int w = ui_text_w(&UI_B, c[k].t) + 24;
        if (x > PANE_X && x + w > PANE_X + PANE_W - 12) { x = PANE_X; l++; }
        line[k] = l; at[k] = x; x += w + 8;
        if (c[k].offer) { look = l; asked = 1; } else if (!asked && c[k].is != FM_PLAIN) look = l;
    }
    from = l < room || look < room / 2 ? 0 : look - room / 2;
    if (l >= room && from > l + 1 - room) from = l + 1 - room;
    for (int k = 0; k < n; k++) {
        int cy = y + (line[k] - from) * CHIP_R, w = ui_text_w(&UI_B, c[k].t) + 24; uint16_t bg = c[k].is == FM_USED ? UI_GREEN : c[k].is == FM_USED_STOCK ? UI_SELECT : CARD;
        if (line[k] < from || line[k] >= from + room) continue;
        if (c[k].offer) { ui_block(s, at[k] - 1, cy - 1, w + 2, CHIP_H + 2, UI_AMBER, UI_BLACK); ui_block(s, at[k] + 2, cy + 2, w - 4, CHIP_H - 4, bg, UI_AMBER); }
        else ui_block(s, at[k], cy, w, CHIP_H, bg, UI_BLACK);
        ui_text(s, at[k] + 12, cy + (CHIP_H - UI_B.cap) / 2, &UI_B, c[k].t, bg != CARD ? UI_BLACK : p->foot.edit && !c[k].offer ? UI_GREY : UI_WHITE, bg);
    }
    if (l >= room) ui_scroll(s, FM_W - 12, y, room * CHIP_R - 6, from, room, l + 1);
}
static void pane(const ui_surface *s, const fm_page *p)
{
    char t[16]; int y;
    ui_fill(s, PANE_X - 8, ROW_Y, FM_W - PANE_X + 8, LIST_H + 4, UI_BLACK);
    if (!p->pane.head) return;
    ui_text_fit(s, PANE_X, ROW_Y + 8, PANE_W, &UI_L, p->pane.head, UI_WHITE, UI_BLACK);
    y = words(s, PANE_X, ROW_Y + 48, PANE_W, &UI_M, p->pane.help, p->pane.no ? UI_AMBER : UI_WHITE) + 12;
    if (p->pane.def[0]) { const int x = ui_text(s, PANE_X, y - 2, &UI_R, "Default: ", UI_GREY, UI_BLACK); ui_text_fit(s, x, y - 2, PANE_X + PANE_W - x, &UI_R, p->pane.def, UI_GREY, UI_BLACK); y += 26; }
    if (p->pane.more[0]) { ui_text_fit(s, PANE_X, y - 2, PANE_W, &UI_R, p->pane.more, UI_GREY, UI_BLACK); y += 26; }
    if (p->pane.whole) {
        int w = PANE_W - 100, now = p->pane.part > p->pane.whole ? p->pane.whole : p->pane.part;
        snprintf(t, sizeof t, p->pane.part ? "%d %%" : "OFF", p->pane.part);
        ui_text(s, PANE_X, y + 4, &UI_L, t, p->foot.edit ? UI_AMBER : UI_WHITE, UI_BLACK);
        ui_ring(s, PANE_X + 100, y + 4, w, 21, p->foot.edit ? UI_AMBER : UI_GREY, UI_BLACK);
        if (now > 0) ui_fill(s, PANE_X + 103, y + 7, (w - 6) * now / p->pane.whole, 15, p->foot.edit ? UI_AMBER : UI_GREEN);
        return;
    }
    for (int k = 0; k < p->pane.keys; k++, y += 30) {
        ui_text(s, PANE_X, y + UI_M.cap - UI_R.cap, &UI_R, p->pane.key[k], UI_GREY, UI_BLACK);
        ui_text_fit(s, PANE_X + 110, y, PANE_W - 110, &UI_M, p->pane.fx[k], p->pane.ours[k] ? UI_WHITE : UI_GREY, UI_BLACK);
    }
    if (p->pane.keys) y += 6;
    if (p->pane.push) { ui_hint(s, PANE_X, y + 4, UI_I_PUSH, NULL, p->pane.push, UI_CYAN); y += 32; }
    if (p->pane.chips) chips(s, y, p);
}

static void deck(const ui_surface *s, int d, const fm_deck *k)
{
    int x = d * (FM_W / 2), y = DECK_Y + 2, mid = y + (DECK_H - 4) / 2, end = x + FM_W / 2 - (d ? 20 : 16), at = x + (d ? 12 : 20);
    ui_fill(s, x, y, FM_W / 2, DECK_H - 2, UI_BLACK);
    if (d) ui_fill(s, x, y + 4, 1, DECK_H - 10, UI_LINE);
    ui_deck(s, at, mid - 12, 24, d); at += UI_DECK_W + 10;
    if (k->loaded) {
        if (k->left[0]) end = ui_text_right(s, end, mid - UI_M.cap / 2, &UI_M, k->left, k->soon ? UI_RED : k->playing ? UI_WHITE : UI_GREY, UI_BLACK) - 12;
        if (k->bpm[0]) end = ui_text_right(s, end, mid + UI_M.cap / 2 - UI_R.cap, &UI_R, k->bpm, UI_GREY, UI_BLACK) - 10;
        if (k->air) {
            int w = ui_text_w(&UI_S, "ON AIR") + 10;
            ui_block(s, end - w, mid - 10, w, 20, UI_RGB(255, 40, 32), UI_BLACK); ui_text(s, end - w + 5, mid - UI_S.cap / 2, &UI_S, "ON AIR", UI_WHITE, UI_RGB(255, 40, 32)); end -= w + 8;
        }
    }
    const char *t = k->msg[0] ? k->msg : k->loaded ? k->title : "No song";
    if (k->flac) {
        const ui_ink in = { UI_BLACK, UI_WHITE, UI_GREY };
        end = ui_pill(s, end, y, DECK_H - 2, "[FLAC]", UI_PLAIN, in) - 6;
    }
    ui_text_fit(s, at, mid - UI_R.cap / 2, end - at, k->msg[0] ? &UI_B : &UI_R, t, k->msg[0] ? k->bad ? UI_RED : UI_AMBER : k->playing ? UI_WHITE : UI_GREY, UI_BLACK);
}

static void foot(const ui_surface *s, const fm_page *p)
{
    int y = FOOT_Y + 2 + (FM_H - FOOT_Y - 2 - UI_S.cap) / 2; uint16_t c = p->foot.edit ? UI_AMBER : UI_GREY;
    ui_fill(s, 0, FOOT_Y, FM_W, FM_H - FOOT_Y, UI_BLACK); ui_fill(s, 0, FOOT_Y, FM_W, 1, UI_LINE);
    if (p->foot.turn) ui_hint(s, 20, y, UI_I_TURN, NULL, p->foot.turn, c);
    if (p->foot.part) ui_hint(s, 40 + ui_hint_w(UI_I_TURN, NULL, p->foot.turn), y, UI_I_N, "SHIFT + TURN", p->foot.part, c);
    if (p->foot.push) ui_hint(s, (FM_W - ui_hint_w(UI_I_PUSH, NULL, p->foot.push)) / 2, y, UI_I_PUSH, NULL, p->foot.push, c);
    if (p->foot.back) ui_hint(s, FM_W - 20 - ui_hint_w(UI_I_N, "BACK", p->foot.back), y, UI_I_N, "BACK", p->foot.back, c);
}

/* Info: the player and ExtendRR in figures, and below them every module with its state */
#define INFO_BAR 200                             /* the player's CPU */
#define MOD_COLS 4
#define MOD_ROWS 7
#define MOD_H   21
#define MOD_W   190
#define MOD_Y   (ROW_Y + 188)
int full_info_last(int nmod) { int n = (nmod + MOD_COLS - 1) / MOD_COLS - MOD_ROWS; return n > 0 ? n : 0; }
static void info(const ui_surface *s, const fm_page *p)
{
    int last = full_info_last(p->nmod), at = p->info_at < last ? p->info_at : last;
    ui_fill(s, 0, ROW_Y - 4, FM_W, DECK_Y - ROW_Y + 4, UI_BLACK);
    for (int i = 0; i < N_INFO; i++) {
        int y = ROW_Y + 8 + i * 28;
        ui_text(s, 20, y + UI_M.cap - UI_R.cap, &UI_R, p->info[i][0], UI_GREY, UI_BLACK);
        ui_text_fit(s, 190, y, FM_W - 210, &UI_M, p->info[i][1], UI_WHITE, UI_BLACK);
        if (i == 2 && p->busy) {                 /* the same in one look: the box is all there is */
            const int x = FM_W - 20 - INFO_BAR, on = (INFO_BAR - 4) * (p->busy - 1) / 100;
            ui_ring(s, x, y, INFO_BAR, UI_M.cap, UI_GREY, UI_BLACK);
            if (on > 0) ui_fill(s, x + 2, y + 2, on, UI_M.cap - 4, UI_WHITE);
        }
    }
    ui_fill(s, 20, MOD_Y - 12, FM_W - 40, 1, UI_LINE);
    for (int k = 0; k + at * MOD_COLS < p->nmod && k < MOD_COLS * MOD_ROWS; k++) {
        const menu_mod *m = &p->mod[k + at * MOD_COLS]; int x = 20 + k % MOD_COLS * MOD_W, y = MOD_Y + k / MOD_COLS * MOD_H;
        ui_ink in = { UI_BLACK, m->st > 0 ? UI_WHITE : UI_GREY, UI_GREY };
        ui_lamp(s, x, y + UI_LAMP / 2, m->st > 0 ? UI_ON : m->st < 0 ? UI_REFUSED : UI_OFF, in);
        ui_text_fit(s, x + UI_LAMP + 6, y, MOD_W - UI_LAMP - 12, &UI_R, m->name, m->st < 0 ? UI_RED : in.text, UI_BLACK);
    }
    if (last) ui_scroll(s, FM_W - 16, MOD_Y, MOD_ROWS * MOD_H - 4, at, MOD_ROWS, last + MOD_ROWS);
}

#define SAME(part) (was && !memcmp(&was->part, &now->part, sizeof now->part))
void full_draw(uint16_t *px, const fm_page *now, fm_page *keep)
{
    const fm_page *was = keep;
    const ui_surface at = { px, FM_W, FM_H }, *s = &at;
    int scrolls = now->n > FM_ROWS, w = ROW_W - (scrolls ? UI_SCROLL + 4 : 0);
    if (was && (was->page != now->page || (was->n > FM_ROWS) != scrolls)) was = NULL;      /* another page: all of it */
    if (!SAME(title) || !SAME(left)) title(s, now);
    if (!was) ui_fill(s, 0, TITLE_H + 2, FM_W, FM_H - TITLE_H - 2, UI_BLACK);
    if (now->kind == FM_INFO) { if (!SAME(info) || !SAME(busy) || !SAME(mod) || !SAME(nmod) || !SAME(info_at)) info(s, now); }
    else if (now->kind == FM_LIST) {
        if (!was) ui_fill(s, ROW_X + ROW_W + 8, ROW_Y, 1, LIST_H, UI_LINE);
        for (int i = 0; i < FM_ROWS; i++) if (!SAME(row[i])) row(s, i, &now->row[i], w);
        if (scrolls && (!SAME(top) || !SAME(n))) ui_scroll(s, ROW_X + w + 4, ROW_Y, LIST_H - 1, now->top, FM_ROWS, now->n);
        if (!SAME(pane) || !SAME(foot.edit)) {
            /* The pane is incremental, but words() emits a transcript of each call. Clear its whole field first so
             * shorter help and more rows cannot leave the previous row's text beside the new one. */
            ui_fill(s, PANE_X - 8, ROW_Y, FM_W - PANE_X + 8, LIST_H + 4, UI_BLACK);
            pane(s, now);
        }
    }
    if (now->decks) {
        if (!was) ui_fill(s, 0, DECK_Y, FM_W, 1, UI_LINE);
        for (int d = 0; d < now->decks; d++) if (!SAME(deck[d]) || !SAME(decks)) {
            if (now->decks == 2) deck(s, d, &now->deck[d]); else deck_col(s, now->decks, d, DECK_Y + 2, DECK_H - 2, &now->deck[d], 0);
        }
    }
    if (!SAME(foot)) foot(s, now);
    if (keep) *keep = *now;
}
