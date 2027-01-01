/* look_professional.c -- ExtendRR: the MODS menu drawn with src/ui (menu_style = professional).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Picture, 400 x 316: title, nine rows of one height (the first page never scrolls, a longer one does), a
 * panel about the row under the cursor, what the controls do now. The panel:
 *   - what the row does, or why it can't be used here;
 *   - while it is being changed: every choice, the one in use on a solid block, the one offered outlined;
 *   - Color FX: the four buttons with the effect each has in that bank (read from the live table).
 * States (theme.h): ON on a solid light block, green while it does something, OFF in an outline, STOCK plain; never by colour alone.
 *
 * Every part keeps what it last drew and draws again only when that changed: a turn costs two rows,
 * not the whole picture.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/look.h"
#include "../splash/splash.h"
#include "buttons.h"
#include "filled.h"
#include "../../ask/live.h"
#include "../../ask/settings.h"
#include "../../ask/dc_sign.h"
#include "../../ask/tree.h"
#include "../browse/brw_look.h"

#define MW      MENU_W
#define MH      MENU_H
#define TITLE_H 26                               /* y 2..27, the line under it at 28..29 */
#define ROWS    9
#define ROW_H   23
#define ROW_Y   31
#define ROW_X   6
#define PANEL_Y 239                              /* a line, then the panel to FOOT_Y */
#define PANEL_H 51
#define PAGE_Y  34                               /* a page another file fills: from here to 4 above the keys */
#define FOOT_Y  290
#define FOOT_H  24
#define PX      UI_PAD                           /* the panel's text */
#define PW      (MW - 2 * UI_PAD)

/* -------------------------- what is drawn already ------------------------ */
typedef struct { const char *label; char v[24], btn[28]; uint8_t st, cur, ok, kind; } rowpic;      /* kind HEAD: a sub-heading, only its label */
#define HEAD 99
typedef struct { const char *page; int at, n, guide, left, state; const char *parent; } titlepic;        /* n: 0 = all of its rows are in view; guide: menu_now; state: set_page_state */
typedef struct { const char *turn, *push, *back; int c; } footpic;
/* one piece of the panel: text at a place, on a ground by what it is */
enum { B_NONE, B_WORD, B_WHY, B_NOTE, B_CHOICE, B_USED, B_USED_STOCK, B_ASK };       /* up to NOTE: words; WHY: PUSH does nothing here, and this is why;  USED_STOCK: the one in use, light; USED: and it does something now, green */
typedef struct { int16_t x, y, w, h; uint8_t is, small, offer, key_w; char key[8], t[60]; } box;   /* offer: under the knob now */
#define N_BOX 14
typedef struct { int n; box b[N_BOX]; } panelpic;
static struct {
    int page;                                    /* m->page + 1; 0 = draw everything */
    titlepic title; footpic foot;
    rowpic row[ROWS];
    int w, top, n;                               /* rows as wide as this; the scroll bar */
    panelpic panel;
    char info[N_INFO][48]; menu_mod mod[XRR_MAX_MODULES]; int nmod, info_at;
} g_was;
static int g_top[PG_ALL];                        /* first row shown, per page: the list is where it was after a page */
static ui_surface M;

static void draw_title(const titlepic *t)
{
    if (g_was.title.parent == t->parent && g_was.title.page == t->page && g_was.title.at == t->at && g_was.title.n == t->n && g_was.title.guide == t->guide && g_was.title.left == t->left && g_was.title.state == t->state) return;
    g_was.title = *t;
    int y = 2 + (TITLE_H - UI_B.cap) / 2, small = y + UI_B.cap - UI_S.cap, x = UI_PAD, way = t->page != NULL, few = 0;
    char s[24], p[40], parent[40];
    ui_caps(parent, sizeof parent, t->parent ? t->parent : "MENU");
    ui_caps(p, sizeof p, t->page ? t->page : "MENU");
    if (t->state) snprintf(s, sizeof s, t->state > 1 ? "ON" : "OFF"); else if (!t->page) snprintf(s, sizeof s, "v%s", XRR_VERSION); else if (t->n) snprintf(s, sizeof s, "%d/%d", t->at, t->n); else s[0] = 0;      /* the first page names its release, from the one version constant */
    int r = MW - UI_PAD - ui_hint_w(0, "MENU", "close"), e = r;             /* the way out: on every page, here. e: what is before it ends there */
    const ui_font *f = &UI_B, *name = &UI_B;
    const int arrow = 2 * UI_GAP + 2 + ui_icon_w(UI_I_MORE);
    const int room = r - UI_PAD - UI_GAP - (t->left ? UI_GAP + deck_sign_as(NULL, 0, 0, 0, t->left, 1) : 0);
    int all = ui_text_w(f, parent) + arrow;
    if (way && all + ui_text_w(name, p) > room) {
        f = &UI_S;
        all = ui_text_w(f, parent) + arrow;
    }
    if (way && all + ui_text_w(name, p) > room) {
        name = &UI_S;
        snprintf(p, sizeof p, "%s", t->page);
        way = all + ui_text_w(name, p) <= room;
    }
    if (t->left) {
        int spare = r - 2 * UI_GAP - UI_PAD - ui_text_w(name, p) - (way ? all : 0);
        few = spare < deck_sign_as(NULL, 0, 0, 0, t->left, 0);
        e = r - UI_GAP - deck_sign_as(NULL, 0, 0, 0, t->left, few);
    }
    ui_fill(&M, 2, 2, MW - 4, TITLE_H, UI_BAR);
    if (way) x = ui_icon(&M, ui_text(&M, x, y + UI_B.cap - f->cap, f, parent, UI_GREY, UI_BAR) + UI_GAP, y - 1, UI_I_MORE, UI_GREY) + UI_GAP + 2;
    x = ui_text(&M, x, y + UI_B.cap - name->cap, name, p, UI_WHITE, UI_BAR);
    const int g = e - UI_PAD - ui_hint_w(0, "INFO", "guide");
    if (t->guide && !t->state && g >= x + UI_GAP && g < x + 3 * UI_GAP + ui_text_w(&UI_S, s)) s[0] = 0;      /* one of the two: the scroll bar says where the row is, nothing else says what INFO does */
    if (x + 3 * UI_GAP + ui_text_w(&UI_S, s) > e) s[0] = 0;      /* a long title: the way out stays */
    x = ui_text(&M, x + 2 * UI_GAP, small, &UI_S, s, t->state > 1 ? UI_GREEN : UI_GREY, UI_BAR) + UI_GAP;
    ui_hint_on(&M, r, small, 0, "MENU", "close", UI_WHITE, UI_BAR);
    if (t->guide && g >= x - 2 * UI_GAP) ui_hint_on(&M, g, small, 0, "INFO", "guide", UI_GREY, UI_BAR);
    if (t->left) deck_sign_as(&M, e, 5, TITLE_H - 6, t->left, few);
}

static void draw_foot(const footpic *f)
{
    if (!memcmp(&g_was.foot, f, sizeof *f)) return;
    g_was.foot = *f;
    int y = FOOT_Y + (FOOT_H - UI_S.cap) / 2;
    ui_fill(&M, 2, FOOT_Y, MW - 4, FOOT_H, UI_BLACK);
    int right = MW - UI_PAD, turn = f->turn ? UI_PAD + ui_hint_w(UI_I_TURN, NULL, f->turn) + 12 : 0;
    if (f->back) {
        right -= ui_hint_w(0, "BACK", f->back);
        ui_hint(&M, right, y, 0, "BACK", f->back, (uint16_t)f->c);
    }
    if (f->push) {
        int w = ui_hint_w(UI_I_PUSH, NULL, f->push), x = (MW - w) / 2;
        if (x + w + 12 > right) x = right - w - 12;
        if (x < turn) turn = 0;                  /* "BACK: setup and help" leaves no room for all three: everybody knows that TURN moves */
        ui_hint(&M, x, y, UI_I_PUSH, NULL, f->push, (uint16_t)f->c);
    }
    if (turn) ui_hint(&M, UI_PAD, y, UI_I_TURN, NULL, f->turn, (uint16_t)f->c);
}

static void draw_row(int i, const rowpic *r, int w)
{
    if (!memcmp(&g_was.row[i], r, sizeof *r)) return;
    g_was.row[i] = *r;
    int y = ROW_Y + i * ROW_H, h = ROW_H - 1, x1 = ROW_X + w;
    if (!r->label || r->kind == HEAD) {
        ui_fill(&M, ROW_X, y, w, ROW_H, UI_BLACK);
        if (r->label) { ui_text(&M, ROW_X + UI_GAP, y + ROW_H - 6 - UI_S.cap, &UI_S, r->label, UI_CYAN, UI_BLACK); ui_fill(&M, ROW_X, y + ROW_H - 2, w, 1, UI_CYAN); }
        return;
    }
    ui_ink in = ui_row(&M, ROW_X, y, w, ROW_H, (ui_cursor)r->cur, r->ok);
    char s[24];
    snprintf(s, sizeof s, "%.*s", (int)(strstr(r->label, "...") ? strlen(r->label) - 3 : strlen(r->label)), r->label);      /* the arrow says it */
    ui_text(&M, ROW_X + UI_GAP, y + (h - UI_R.cap) / 2, &UI_R, s, in.text, in.bg);
    int left = x1 - UI_GAP;                      /* where the value begins */
    if (r->cur == UI_EDITING) ui_edit_value(&M, x1, y, h, r->v);
    else if (r->kind == ROW_OPEN) {
        int x = left - ui_icon_w(UI_I_MORE);
        ui_icon(&M, x, y + (h - ui_icon_h(UI_I_MORE)) / 2, UI_I_MORE, in.text);
        left = r->v[0] != '>' ? ui_pill(&M, r->st == UI_ON || r->st == UI_RUNS ? x - 6 : x - 2, y, h, r->v, (ui_state)r->st, in) : x;      /* a value with a page behind it */
    }
    else if (r->kind == ROW_SWITCH) left = ui_switch(&M, left, y, h, r->st == UI_RUNS ? 2 : r->st == UI_ON, in);
    else if (r->kind == ROW_DO) left = ui_button(&M, left, y, h, r->v, in);
    else if (r->kind == ROW_CHOOSE) {              /* the sign for "there is a choice", then what counts */
        int x = left - UI_CHOOSE_W;
        ui_choose(&M, x, y, h, in.sub);
        left = ui_pill(&M, r->st == UI_ON || r->st == UI_RUNS ? x - 6 : x - 2, y, h, r->v, r->st == UI_OFF ? UI_STOCK : (ui_state)r->st, in);
    } else if (r->v[0]) left = ui_text_right(&M, left, y + (h - UI_B.cap) / 2, &UI_B, r->v, in.sub, in.bg);      /* only shown: no box */
    int end = r->btn[0] && r->cur != UI_EDITING ? btn_end(x1 - BTN_X, left, ROW_X + UI_GAP + ui_text_w(&UI_R, s), ui_text_w(&UI_S, r->btn)) : 0;
    if (end) ui_text_right(&M, end, y + (h - UI_S.cap) / 2, &UI_S, r->btn, in.sub, in.bg);
}

/* -------------------------------- the panel ------------------------------ */
static panelpic g_p;
static box *add(int is, int x, int y, int w, int h, const char *t)
{
    static box spare;
    box *b = g_p.n < N_BOX ? &g_p.b[g_p.n++] : &spare;
    b->is = (uint8_t)is; b->x = (int16_t)x; b->y = (int16_t)(PANEL_Y + y); b->w = (int16_t)w; b->h = (int16_t)h;
    snprintf(b->t, sizeof b->t, "%s", t);
    return b;
}
#define KEY_W 66                                 /* "D.ECHO" and a gap; 74 for "FLANGER" */
static void draw_box(const box *b)
{
    uint16_t bg = b->is == B_USED ? UI_GREEN : b->is == B_USED_STOCK ? UI_SELECT : b->is == B_ASK ? UI_AMBER : UI_BLACK;
    uint16_t fg = bg != UI_BLACK ? UI_BLACK : b->is == B_WHY ? UI_AMBER : b->is == B_WORD || b->offer ? UI_WHITE : UI_GREY;
    const ui_font *f = b->small || (!b->key[0] && b->is <= B_NOTE) ? &UI_S : &UI_B;
    int y = b->y + (b->h - UI_B.cap) / 2 + UI_B.cap - f->cap, x = b->x;      /* one baseline, whatever the size */
    if (b->small) y = b->y + (b->h - f->cap) / 2;
    if (b->offer) ui_block(&M, b->x, b->y, b->w, b->h, UI_AMBER, UI_BLACK), ui_block(&M, b->x + 2, b->y + 2, b->w - 4, b->h - 4, bg, UI_AMBER);
    else if (bg != UI_BLACK) ui_block(&M, b->x, b->y, b->w, b->h, bg, UI_BLACK);
    else ui_fill(&M, b->x, b->y, b->w + (b->is <= B_NOTE), b->h, bg);      /* a last letter's ink can be a column over */
    if (b->is <= B_NOTE) ui_fill(&M, b->x, b->y + b->h, b->w + 1, y + f->h - b->y - b->h, bg);      /* what hangs below: g, y, a comma */
    if (b->key[0]) { ui_text(&M, x, y + f->cap - UI_S.cap, &UI_S, b->key, UI_GREY, bg); x += b->key_w; }
    if (b->is > B_NOTE) x += (b->w - ui_text_w(f, b->t)) / 2;      /* a block: centred */
    ui_text_fit(&M, x, y, b->x + b->w - x, f, b->t, fg, bg);
}
static void draw_panel(void)
{
    int same = g_was.panel.n == g_p.n;
    for (int i = 0; same && i < g_p.n; i++) same = !memcmp(&g_was.panel.b[i], &g_p.b[i], 4 * sizeof(int16_t));   /* the same places */
    if (!same) ui_fill(&M, 2, PANEL_Y + 1, MW - 4, PANEL_H - 1, UI_BLACK);
    for (int i = 0; i < g_p.n; i++) if (!same || memcmp(&g_was.panel.b[i], &g_p.b[i], sizeof(box))) draw_box(&g_p.b[i]);
    g_was.panel = g_p;
}

/* n of the `all` choices of row i, from choice `from` on: in one line, else in smaller letters, else in two lines; 0 = they do not fit.
 * An arrow where there are more. The one in use on a block, the one under the knob outlined */
static int p_choices(int i, int from, int n, int all, int used, int offer)
{
    int w[N_BOX], small = 0, lines = 1, cols = n, sum, left = PX + (n < all ? 12 : 0), room = PW - 2 * (left - PX);
    char t[24];
    for (;; ) {
        cols = (n + lines - 1) / lines; sum = 0;
        for (int c = 0; c < cols; c++) w[c] = 0;
        for (int k = 0; k < n; k++) { set_text(i, from + k, t, sizeof t); int tw = ui_text_w(small ? &UI_S : &UI_B, t) + 12; if (tw > w[k % cols]) w[k % cols] = tw; }
        for (int c = 0; c < cols; c++) sum += w[c] + (c ? 4 : 0);
        if (sum <= room || lines == 2) break;
        if (small) lines = 2; else small = 1;
    }
    if (sum > room && n > 1) return 0;
    int h = lines > 1 ? 21 : 28, y = (PANEL_H - lines * (h + 3) + 3) / 2, rest = sum < room ? (room - sum) / cols : 0;      /* columns as wide as their longest word, the rest shared out */
    if (from) add(B_NOTE, PX, (PANEL_H - 20) / 2, 10, 20, "<");
    if (from + n < all) add(B_NOTE, PX + PW - 8, (PANEL_H - 20) / 2, 10, 20, ">");
    for (int k = 0, x = left; k < n; k++) {
        int c = k % cols;
        if (!c && k) { x = left; y += h + 3; }
        set_text(i, from + k, t, sizeof t);
        box *b = add(from + k != used ? B_CHOICE : set_shown(i) != SET_RUN ? B_USED_STOCK : B_USED, x, y, w[c] + rest, h, t);
        b->offer = from + k == offer; b->small = (uint8_t)small;
        x += w[c] + rest + 4;
    }
    return 1;
}
/* what is in a bank: each key of the unit, and the effect it plays */
static void p_bank(const struct menu_bank *b)
{
    for (int k = 0; k < b->n; k++) {
        box *c = add(b->at[k].ours ? B_WORD : B_NOTE, PX - 2 + k % 2 * 201, 4 + k / 2 * 22, k % 2 ? 182 : 195, 20, b->at[k].fx);
        snprintf(c->key, sizeof c->key, "%s", b->at[k].key); c->key_w = b->n < 4 ? KEY_W + 8 : KEY_W;
    }
}
/* two lines of words, broken after a sentence if both parts fit, else at a space */
static void p_help(int y, const char *t)
{
    char a[60];
    size_t n = strlen(t);
    if (ui_text_w(&UI_S, t) > PW) {
        const char *dot = strstr(t, ". ");
        if (dot && dot - t < (int)sizeof a - 1 && ui_text_w(&UI_S, dot + 2) <= PW) { snprintf(a, sizeof a, "%.*s", (int)(dot + 1 - t), t); if (ui_text_w(&UI_S, a) <= PW) n = (size_t)(dot + 2 - t); }
        do {
            while (n && t[n - 1] != ' ') n--;
            if (!n) break;
            snprintf(a, sizeof a, "%.*s", (int)(--n), t);
        } while (ui_text_w(&UI_S, a) > PW || n >= sizeof a);
        add(B_WORD, PX, y, PW, 20, a);
        if (n) add(B_WORD, PX, y + 22, PW, 20, t + n + 1);
    } else add(B_WORD, PX, y + 11, PW, 20, t);
}
static void panel_of(const menu_now *m)
{
    int i = m->cur, k = m->edit ? m->cand : set_now(i), n = set_choices(i);
    char t[96]; struct menu_bank b;
    memset(&g_p, 0, sizeof g_p);                 /* compared as bytes */
    if (set_max(i) && m->edit) {                 /* a number: how far along it is */
        int w = PW - 6;
        add(B_CHOICE, PX, 17, PW, 16, "")->offer = 1;
        if (k > 0) add(B_ASK, PX + 3, 20, w * k / set_max(i), 10, "");
    } else if ((k > 0 || m->edit) && !m->no && set_bank(i, k, &b)) p_bank(&b);      /* at rest and STOCK: the row's own help */
    else if (m->edit)
        for (int some = n < N_BOX - 2 ? n : N_BOX - 2, from; ; some--) {
            from = m->cand - some / 2; from = from > n - some ? n - some : from; from = from < 0 ? 0 : from;
            if (p_choices(i, from, some, n, set_now(i), m->cand)) break;
        }
    else { p_help(4, set_help(i, t, sizeof t)); if (m->no) for (int b = 0; b < g_p.n; b++) g_p.b[b].is = B_WHY; }
}

/* --------------------------------- pages --------------------------------- */
static void draw_list(const menu_now *m)
{
    tree_line line[TREE_LINES]; int at, n = tree_lines(m, line, &at), top = g_top[m->page] = ui_window(g_top[m->page], at, ROWS, n);
    int scrolls = n > ROWS, w = MW - 2 * ROW_X - (scrolls ? UI_SCROLL + 3 : 0);
    if (g_was.w != w) {                          /* the rows and what is right of them */
        g_was.w = w; g_was.n = -1;
        memset(g_was.row, 0xff, sizeof g_was.row);
        ui_fill(&M, ROW_X + w, ROW_Y, MW - 2 - ROW_X - w, ROWS * ROW_H, UI_BLACK);
    }
    for (int i = 0; i < ROWS; i++) {
        rowpic r;
        memset(&r, 0, sizeof r);                  /* compared as bytes */
        if (top + i < n && line[top + i].head) { r.label = line[top + i].head; r.kind = HEAD; }
        else if (top + i < n) {
            int it = line[top + i].item;
            static const uint8_t LOOK[] = { [SET_PLAIN] = UI_PLAIN, [SET_ON] = UI_ON, [SET_OFF] = UI_OFF, [SET_STOCK] = UI_STOCK, [SET_NA] = UI_NA, [SET_RUN] = UI_RUNS };      /* never by colour alone */
            r.label = set_name(it);
            r.st = LOOK[set_shown(it)];
            if (r.st == UI_NA) snprintf(r.v, sizeof r.v, "N/A"); else set_text(it, m->edit && it == m->cur ? m->cand : -1, r.v, sizeof r.v);
            r.kind = (uint8_t)set_kind(it);
            r.ok = r.kind != ROW_SHOWN;
            const btn *b = btn_of_row ? btn_of_row(it) : NULL; if (b) btn_hint(b, r.btn, sizeof r.btn);
            r.cur = it != m->cur ? UI_IDLE : m->edit ? UI_EDITING : UI_SELECTED;
        }
        draw_row(i, &r, w);
    }
    if (scrolls && (g_was.top != top || g_was.n != n)) ui_scroll(&M, ROW_X + w + 3, ROW_Y, ROWS * ROW_H - 1, top, ROWS, n);
    g_was.top = top; g_was.n = n;
    if (filled_under(m->page) && m->n < ROWS - 3) {
        int y = ROW_Y + m->n * ROW_H + 4;
        ui_fill(&M, 2, y, MW - 4, PANEL_Y - y, UI_BLACK);
        filled_draw(M.px, MW, PX, y, PW, PANEL_Y - 3 - y, m->edit ? set_offer(m->cur, m->cand) : -1);
    }
    panel_of(m);
    draw_panel();
    draw_title(&(titlepic){ m->page ? set_heading(m->page) : set_club() ? "locked" : NULL, scrolls ? m->at + 1 : 0, scrolls ? m->n : 0, m->guide, m->left, set_page_state(m->page), m->parent });
    footpic f;
    memset(&f, 0, sizeof f);
    f.turn = m->edit ? "change" : "move"; f.push = m->edit ? set_takes(m->cur, 0) : set_push(m->cur); f.back = m->back;
    f.c = m->edit ? UI_AMBER : UI_GREY;
    draw_foot(&f);
}

/* Info: a line is a name, then (from its first digit, or after a tab) what it is; what stands in brackets is
 * small. Under them every module with its state. */
#define INFO_Y  40
#define INFO_H  19
#define INFO_X  130                              /* the numbers */
#define MOD_Y   160
#define MOD_COLS 2
#define MOD_ROWS 7
#define MOD_H   18
#define MOD_W   186
static int info_last(const menu_now *m) { int n = (m->nmod + MOD_COLS - 1) / MOD_COLS - MOD_ROWS; return n > 0 ? n : 0; }
static void info_line(const menu_now *m, int i, char *l, size_t n)
{
    int on = 0, bad = 0;
    for (int k = 0; k < m->nmod; k++) { on += m->mod[k].st > 0; bad += m->mod[k].st < 0; }
    if (i == 1 && bad) snprintf(l, n, "Mods %d on, %d refused", on, bad);
    else if (i == 1) snprintf(l, n, "Mods %d on", on);
    else if (i == 3) snprintf(l, n, "See-through %d%%", (255 - m->alpha) * 100 / 255);      /* as in the menu's row */
    else if (i == 5) snprintf(l, n, "Your choices\tlast until power off");
    else snprintf(l, n, "%s", m->info[i]);
}
static void draw_info(const menu_now *m)
{
    for (int i = 0; i < N_INFO; i++) {
        char l[48], s[48];
        info_line(m, i, l, sizeof l);
        if (!strcmp(g_was.info[i], l)) continue;
        memcpy(g_was.info[i], l, sizeof l);
        int y = INFO_Y + i * INFO_H, k = 0, room = MW - UI_PAD - INFO_X;
        while (l[k] && l[k] != '\t' && l[k] != '.' && (l[k] < '0' || l[k] > '9')) k++;
        ui_fill(&M, 2, y, MW - 4, INFO_H, UI_BLACK);
        snprintf(s, sizeof s, "%.*s", k, l);
        ui_text(&M, UI_PAD, y + UI_B.cap - UI_S.cap, &UI_S, s, UI_GREY, UI_BLACK);
        k += l[k] == '\t';
        const char *small = strchr(l + k, '(');
        snprintf(s, sizeof s, "%s", l + k);
        if (small) s[small - l - k] = 0;
        int x = ui_text_fit(&M, INFO_X, y, room, &UI_B, s, UI_WHITE, UI_BLACK);
        if (small && x + ui_text_w(&UI_S, small) <= MW - UI_PAD) ui_text(&M, x, y + UI_B.cap - UI_S.cap, &UI_S, small, UI_GREY, UI_BLACK);
    }
    int last = info_last(m), at = m->info_at < last ? m->info_at : last;
    if (g_was.nmod != m->nmod || g_was.info_at != at || memcmp(g_was.mod, m->mod, sizeof g_was.mod)) {
        g_was.nmod = m->nmod; g_was.info_at = at; memcpy(g_was.mod, m->mod, sizeof g_was.mod);
        ui_fill(&M, 2, MOD_Y, MW - 4, FOOT_Y - MOD_Y, UI_BLACK);
        if (last) ui_scroll(&M, MW - 6 - UI_SCROLL, MOD_Y, MOD_ROWS * MOD_H - 2, at, MOD_ROWS, last + MOD_ROWS);
        for (int k = 0; k + at * MOD_COLS < m->nmod && k < MOD_COLS * MOD_ROWS; k++) {
            int i = k + at * MOD_COLS, x = UI_PAD + k % MOD_COLS * MOD_W, y = MOD_Y + k / MOD_COLS * MOD_H, st = m->mod[i].st;
            ui_ink in = { UI_BLACK, st > 0 ? UI_WHITE : UI_GREY, UI_GREY };
            ui_lamp(&M, x, y + UI_LAMP / 2, st > 0 ? UI_ON : st < 0 ? UI_REFUSED : UI_OFF, in);
            ui_text_fit(&M, x + UI_LAMP + 6, y + 1, MOD_W - UI_LAMP - 10, &UI_S, m->mod[i].name, st < 0 ? UI_RED : in.text, UI_BLACK);
        }
    }
    draw_title(&(titlepic){ set_title(PG_INFO), 0, 0, 0, m->left, 0, m->parent });
    draw_foot(&(footpic){ last ? "more" : NULL, "splash", m->back, UI_GREY });
}

/* a page another file fills: the frame, the title and the keys are the menu's */
static void draw_filled(const menu_now *m)
{
    ui_fill(&M, 2, PAGE_Y, MW - 4, FOOT_Y - PAGE_Y, UI_BLACK);      /* a letter may hang over the ground by a pixel */
    filled_draw(M.px, MW, UI_PAD, PAGE_Y, MW - 2 * UI_PAD, FOOT_Y - 4 - PAGE_Y, -1);
    draw_title(&(titlepic){ set_heading(m->page), 0, 0, 0, m->left, 0, m->parent });
    draw_foot(&(footpic){ m->keys[0], m->keys[1], m->back, UI_GREY });
}

static void draw_menu(uint16_t *px, const menu_now *m)
{
    M = (ui_surface){ px, MW, MH };
    if (g_was.page != m->page + 1) {             /* another page: forget the old one's parts */
        int first = !g_was.page;
        memset(&g_was, 0xff, sizeof g_was);       /* matches nothing */
        for (int i = 0; i < N_INFO; i++) g_was.info[i][0] = 1, g_was.info[i][1] = 0;
        g_was.page = m->page + 1;
        if (first) {
            ui_outline(&M, 0, 0, MW, MH, UI_FRAME, UI_CYAN);
            ui_fill(&M, UI_FRAME, 2 + TITLE_H, MW - 2 * UI_FRAME, 2, UI_CYAN);
        }
        ui_fill(&M, 2, 4 + TITLE_H, MW - 4, ROW_Y - 4 - TITLE_H, UI_BLACK);   /* what no part covers */
        if (m->keys) ui_fill(&M, 2, ROW_Y, MW - 4, MH - 2 - ROW_Y, UI_BLACK);
        else if (m->page == PG_INFO) {
            ui_fill(&M, 2, ROW_Y, MW - 4, INFO_Y - ROW_Y, UI_BLACK);
            ui_fill(&M, 2, INFO_Y + N_INFO * INFO_H, MW - 4, MOD_Y - INFO_Y - N_INFO * INFO_H, UI_BLACK);
        } else {
            ui_fill(&M, 2, ROW_Y, ROW_X - 2, ROWS * ROW_H, UI_BLACK);
            ui_fill(&M, 2, ROW_Y + ROWS * ROW_H, MW - 4, PANEL_Y - ROW_Y - ROWS * ROW_H, UI_BLACK);
            ui_fill(&M, 2, PANEL_Y, MW - 4, 1, UI_GREY);
        }
    }
    if (m->keys) draw_filled(m); else if (m->page == PG_INFO) draw_info(m); else draw_list(m);
}

/* ---------------------------- the small boxes ---------------------------- */
static void draw_badge(uint16_t *px)
{
    const ui_surface b = { px, BD_W, BD_H };
    int y = (BD_H - UI_B.cap) / 2, x = (BD_W - ui_icon_w(UI_I_STEMS) - UI_GAP - ui_text_w(&UI_B, "STEMS")) / 2;
    ui_fill(&b, 0, 0, BD_W, BD_H, UI_BLACK);
    ui_outline(&b, 0, 0, BD_W, BD_H, UI_FRAME, UI_STEMS);
    ui_icon(&b, x, y + UI_B.cap - ui_icon_h(UI_I_STEMS), UI_I_STEMS, UI_STEMS);
    ui_text(&b, x + ui_icon_w(UI_I_STEMS) + UI_GAP, y, &UI_B, "STEMS", UI_STEMS, UI_BLACK);
}
/* The box is narrow. What is known to be too long for it has a short form here; CDJ View writes the long one */
const char *menu_ro_short(const char *t)
{
    static const char *const S[][2] = { { "ELAPSED TIME", "ELAPSED" }, { "AUTO CUE ON", "A.CUE ON" }, { "AUTO CUE OFF", "A.CUE OFF" }, { "SETTINGS LOCKED", "LOCKED" }, { "NO BEAT GRID", "NO GRID" },
                                        { "NOT AVAILABLE", "NOT HERE" }, { "NO WAVEFORM", "NO WAVE" }, { "TURN IS IN USE", "IN USE" }, { "SLIDER DOWN", "SLIDE DOWN" },
                                        { "SHIFT + INFO", "SHIFT+INFO" }, { "AUX TO CENTRE", "TO CENTRE" }, { "TURN AUX BACK", "TURN BACK" },
                                        { "NO COLOR FX", "NO FX" }, { "NOT FOR PITCH", "NO PARAM" }, { "NOT FOR NOISE", "NO PARAM" } };
    for (unsigned i = 0; i < sizeof S / sizeof *S; i++) if (!strcmp(t, S[i][0])) return S[i][1];
    return t;
}
/* One line, centred: first what it is (the decks, or a word: JUMP, PAGE, FX:), then the value in the
 * biggest type that fits beside it. Amber: it changes while a knob turns or a pad is hit. */
static void draw_readout(uint16_t *px, const menu_ro *ro)
{
    const ui_surface r = { px, RO_W, RO_H };
    char t[20], word[12] = "";
    const char *v = t;
    if (ro->kind == RO_BRAKE) menu_vsa_text(ro->val, t, sizeof t);
    else if (ro->kind == RO_TEXT) snprintf(t, sizeof t, "%s", menu_ro_short(ro->txt));
    else snprintf(t, sizeof t, "%d %s", ro->val, ro->kind == RO_PCT ? "%" : "ms");
    if (ro->kind == RO_TEXT && strchr(t, ' ')) {  /* "JUMP +16": the word small, the rest big */
        size_t k = (size_t)(strchr(t, ' ') - t);
        if (k < sizeof word) { memcpy(word, t, k); word[k] = 0; v = t + k + 1; }
    }
    int decks = ro->kind == RO_BRAKE ? ro->decks : 0, n = (decks & 1) + (decks >> 1);
    int head = n ? n * UI_DECK_W + 5 : word[0] ? ui_text_w(&UI_S, word) + 5 : 0;
    const int most = RO_W - 2 * UI_FRAME - 4;
    if (head + ui_value_w(&UI_B, &UI_S, v) > most && (!strcmp(word, "JUMP") || !strcmp(word, "ZOOM"))) { word[0] = 0; head = 0; }          /* 64/128 and 16 BARS say enough */
    const ui_font *f = &UI_L;
    if (head + ui_value_w(f, &UI_S, v) > most) f = &UI_M;
    if (head + ui_value_w(f, &UI_S, v) > most) f = &UI_B;
    if (word[0] && head + ui_value_w(f, &UI_S, v) > most) { word[0] = 0; head = 0; v = t; f = &UI_S; }          /* all of it small */
    if (f == &UI_S) {
        const int w = ui_text_w(f, v); ui_fill(&r, 0, 0, RO_W, RO_H, UI_BLACK); ui_outline(&r, 0, 0, RO_W, RO_H, UI_FRAME, UI_CYAN);
        ui_text_fit(&r, w < most ? (RO_W - w) / 2 : (RO_W - most) / 2, (RO_H - f->cap) / 2, most, f, v, UI_AMBER, UI_BLACK); return;
    }
    int x = (RO_W - head - ui_value_w(f, &UI_S, v)) / 2, y = (RO_H - f->cap) / 2;
    ui_fill(&r, 0, 0, RO_W, RO_H, UI_BLACK);
    ui_outline(&r, 0, 0, RO_W, RO_H, UI_FRAME, UI_CYAN);
    if (word[0]) ui_text(&r, x, y + f->cap - UI_S.cap, &UI_S, word, UI_GREY, UI_BLACK);
    for (int d = 0, dx = x; d < 2; d++) if (decks >> d & 1) { ui_deck(&r, dx, (RO_H - 20) / 2, 20, d); dx += UI_DECK_W; }
    ui_value(&r, x + head, y, f, &UI_S, v, UI_AMBER, UI_AMBER, UI_BLACK);
}

static void reset(void) { g_was.page = 0; brw_reset_professional(); }
const menu_look look_professional = { "professional", reset, draw_menu, draw_readout, draw_badge, CARD_W, CARD_H, splash_card, brw_draw_professional, info_last, 1 };
