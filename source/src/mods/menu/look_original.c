/* look_original.c -- ExtendRR: the MODS menu as first released (menu_style = original).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The drawing of d06 to d42: Info, the small boxes and the browser have the first release's own pixels
 * (tests/look_test.c compares them). The pages of rows are v1.2.0's, in the same hand: the same rows as in
 * the other look. Every picture is drawn whole each time.
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "../../ask/look.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"
#include "../browse/brw_look.h"
#include "../slip/slip.h"
#include "ui/pixel_font.h"              /* XZ Mods, build/xz (third_party/xz) */

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
#define C_BG     RGB565(10, 14, 26)
#define C_EDGE   RGB565(0, 150, 230)
#define C_TITLE  RGB565(255, 255, 255)
#define C_TEXT   RGB565(220, 228, 240)
#define C_DIM    RGB565(110, 120, 140)
#define C_SEL    RGB565(0, 80, 150)
#define C_EDIT   RGB565(120, 70, 0)
#define C_VAL    RGB565(120, 210, 255)
#define C_EDVAL  RGB565(255, 205, 60)
#define C_ON     RGB565(90, 230, 120)
#define C_OFF    RGB565(240, 110, 90)
#define C_STEMMARK  RGB565(63, 208, 176)

#define MW MENU_W
#define MH MENU_H
static struct { uint16_t *px; int w, h; } P;       /* the picture being drawn */

static void rect(int x, int y, int w, int h, uint16_t c)
{
    for (int j = y < 0 ? 0 : y; j < y + h && j < P.h; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < P.w; i++) P.px[j * P.w + i] = c;
}
static int text(int x, int y, const char *t, int sc, uint16_t c)
{
    for (; *t; t++, x += 6 * sc)
        for (unsigned r = 0; r < 7; r++) {
            uint8_t bits = xz_pixel_font_row((unsigned char)*t, r);
            for (int k = 0; k < 5; k++) if (bits & (16 >> k)) rect(x + k * sc, y + (int)r * sc, sc, sc, c);
        }
    return x;
}
static int text_w(const char *t, int sc) { return (int)strlen(t) * 6 * sc - sc; }
static void center(int y, const char *t, int sc, uint16_t c) { text((P.w - text_w(t, sc)) / 2, y, t, sc, c); }
static void frame(uint16_t *px, int w, int h, int t, uint16_t c)
{
    P.px = px; P.w = w; P.h = h;
    rect(0, 0, w, h, C_BG);
    rect(0, 0, w, t, c); rect(0, h - t, w, t, c);
    rect(0, 0, t, h, c); rect(w - t, 0, t, h, c);
}

/* a brake time in the readout */
static void vsa_str(int v, char *o, size_t n)
{
    if (v >= 0 && xrr_vsa_ms(v) == 0) snprintf(o, n, "instant"); else menu_vsa_text(v, o, n);
}

/* -------------------------------- the menu ------------------------------- */
#define ROW_H    22
#define ROWS     9                               /* the first page never scrolls */
#define ROW_Y    40
static void row(const menu_now *m, int it, int y)
{
    static const uint16_t STATE[] = { [SET_PLAIN] = C_VAL, [SET_ON] = C_ON, [SET_OFF] = C_OFF, [SET_STOCK] = C_VAL, [SET_NA] = C_DIM, [SET_RUN] = C_ON };
    int cur = it == m->cur, ed = cur && m->edit, can = set_usable(it) > 0;
    char t[24], v[32];
    if (cur) rect(6, y, MW - 12, ROW_H - 2, ed ? C_EDIT : C_SEL);
    text(16, y + 3, set_name(it), 2, can ? C_TEXT : C_DIM);
    set_text(it, ed ? m->cand : -1, t, sizeof t);
    snprintf(v, sizeof v, ed ? "< %s >" : "%s", set_usable(it) < 0 ? "n/a" : t);
    int x = MW - 16, kind = set_kind(it);          /* a small arrow: there is a choice. In brackets: something to do. ON and OFF alone: a switch */
    if (kind == ROW_DO) snprintf(v, sizeof v, "[%s]", t);
    if (kind == ROW_CHOOSE && !ed) { for (int i = 0; i < 4; i++) rect(x - 9 + i, y + 9 + i, 8 - 2 * i, 1, C_DIM); x -= 14; }
    if (v[0]) text(x - text_w(v, 2), y + 3, v, 2, ed ? C_EDVAL : can ? STATE[set_state(it, -1)] : C_DIM);
}
/* two lines of small words, broken at a space */
static void help_text(int y, const char *t, uint16_t c)
{
    char a[64];
    size_t n = strlen(t), most = (MW - 32) / 6;
    if (n > most) { n = most; while (n && t[n] != ' ') n--; }
    snprintf(a, sizeof a, "%.*s", (int)n, t);
    text(16, y, a, 1, c);
    if (t[n]) { snprintf(a, sizeof a, "%.61s", t + n + 1); text(16, y + 12, a, 1, c); }
}
/* what is in a bank: each key of the unit, and the effect it plays, in the place of the help */
static void bank_text(int y, const struct menu_bank *b)
{
    for (int k = 0; k < b->n; k++) {
        char t[12]; const int x = 16 + k % 2 * (MW - 32) / 2;
        snprintf(t, sizeof t, "%s:", b->at[k].key);
        text(text(x, y + k / 2 * 12, t, 1, C_DIM) + 6, y + k / 2 * 12, b->at[k].fx, 1, C_VAL);
    }
}
/* the modules from number at on, whole names only, on two small lines; -> the first that has no room */
#define MODS_W 61
static int info_mods(const menu_now *m, int at, char o[2][MODS_W + 1])
{
    size_t k = 0;
    int l = 0, i = at;
    o[0][0] = o[1][0] = 0;
    for (; i < m->nmod; i++) {
        char t[40];
        int st = m->mod[i].st, n = snprintf(t, sizeof t, "%s%s%s", st < 0 ? "REFUSED: " : "", m->mod[i].name, st > 0 ? " on" : st < 0 ? "" : " off");
        if (k && k + 3 + (size_t)n > MODS_W) { if (l++) break; k = 0; }
        k += (size_t)snprintf(o[l] + k, MODS_W + 1 - k, "%s%s", k ? "   " : "", t);
    }
    return i;
}
static int info_last(const menu_now *m) { char o[2][MODS_W + 1]; int at = 0; while (info_mods(m, at, o) < m->nmod) at++; return at; }
static void draw_menu(uint16_t *px, const menu_now *m)
{
    static int top[PG_ALL];
    char t[96];
    if (m->keys) { look_professional.reset(); look_professional.menu(px, m); return; }      /* a page another file fills has one look */
    frame(px, MW, MH, 2, C_EDGE);
    text(16, 12, "MENU", 2, C_TITLE);
    const int sy = m->left ? 25 : 18;            /* the small words beside the title make room for whose the left side's buttons are */
    if (m->left) {
        const char *is = m->left == 3 ? "LEFT SIDE = DECK 3" : "LEFT SIDE = DECK 1"; int w = text_w(is, 2) + 8, x = MW - 14 - w;
        rect(x, 4, w, 18, m->left == 3 ? C_TITLE : C_DIM); if (m->left != 3) rect(x + 1, 5, w - 2, 16, C_BG);
        text(x + 4, 6, is, 2, m->left == 3 ? C_BG : C_TITLE);
    }
    rect(12, 36, MW - 24, 1, C_EDGE);
    const char *push = m->page == PG_INFO ? "the splash" : m->edit ? "set" : set_push(m->cur);
    const char *turn = m->page == PG_INFO ? info_last(m) ? "TURN: more modules   " : "" : m->edit ? "TURN: change   " : "TURN: move   ";
    char keys[96];
    if (push) snprintf(keys, sizeof keys, "%sPUSH: %s   BACK: %s", turn, push, m->back);
    else snprintf(keys, sizeof keys, "%sBACK: %s", turn, m->back);
    const char *hint = text_w(keys, 1) > MW - 24 ? keys + strlen(turn) : keys;
    if (m->page == PG_INFO) {
        text(MW - 14 - text_w(XRR_BUILD, 1), sy, XRR_BUILD, 1, C_DIM);
        snprintf(t, sizeof t, "%s > Info", m->parent);
        text(16, 48, t, 2, C_TITLE);
        for (int i = 0; i < N_INFO; i++) {
            char l[48], o[2][MODS_W + 1];
            if (i == 1) { info_mods(m, m->info_at, o); text(16, 98, o[0], 1, C_VAL); text(16, 110, o[1], 1, C_VAL); continue; }
            if (i == 5) snprintf(l, sizeof l, "See-through: alpha %d/255", m->alpha);
            else snprintf(l, sizeof l, "%s", m->info[i]);
            text(16, 76 + 26 * i, l, 2, C_TEXT);
        }
    } else {
        int y = ROW_Y, *from = &top[m->page];
        if (m->page) {
            const char *name = set_heading(m->page);
            snprintf(t, sizeof t, "%s > %s", m->parent, name);
            if (text_w(t, 1) > MW - 92) snprintf(t, sizeof t, "%s", name);
            if (m->n > ROWS && text_w(t, 1) + 36 <= MW - 92)
                snprintf(t + strlen(t), sizeof t - strlen(t), " %d/%d", m->at + 1, m->n);
        } else snprintf(t, sizeof t, "v%s, until power off", XRR_VERSION);
        text(MW - 14 - text_w(t, 1), sy, t, 1, m->page ? C_VAL : C_DIM);
        if (m->at < *from) *from = m->at;
        if (m->at >= *from + ROWS) *from = m->at - ROWS + 1;
        for (int i = *from; i < m->n && i < *from + ROWS; i++, y += ROW_H) row(m, m->item[i], y);
        struct menu_bank b; const int k = m->edit ? m->cand : set_now(m->cur);
        if ((k > 0 || m->edit) && !m->no && set_bank(m->cur, k, &b)) bank_text(244, &b);
        else help_text(244, set_help(m->cur, t, sizeof t), m->no ? C_EDVAL : C_VAL);
    }
    rect(12, MH - 26, MW - 24, 1, C_EDGE);
    center(MH - 17, hint, 1, C_DIM);
}

/* ---------------------------- the small boxes ---------------------------- */
static void draw_badge(uint16_t *px)
{
    frame(px, BD_W, BD_H, 1, C_STEMMARK);
    static const int H[4] = { 6, 12, 8, 10 };
    int x = 10, base = (BD_H + 14) / 2;                   /* bars on the text's baseline */
    for (int b = 0; b < 4; b++) rect(x + b * 5, base - H[b], 3, H[b], C_STEMMARK);
    text(x + 4 * 5 + 6, base - 14, "STEMS", 2, C_STEMMARK);
}
static void draw_readout(uint16_t *px, const menu_ro *r)
{
    char t[20], l[16];
    if (r->kind == RO_BRAKE) vsa_str(r->val, t, sizeof t);
    else if (r->kind == RO_TEXT) snprintf(t, sizeof t, "%s", !strncmp(r->txt, "PARAM ", 6) ? r->txt + 6      /* as JUMP below: never half a number */
        : !strncmp(r->txt, "NOT FOR ", 8) ? menu_ro_short(r->txt) : r->txt);
    else snprintf(t, sizeof t, "%d %s", r->val, r->kind == RO_PCT ? "%" : "ms");
    if (r->kind == RO_TEXT && strchr(t, '/') && strchr(t, ' ')) memmove(t, strchr(t, ' ') + 1, strlen(strchr(t, ' ')));      /* JUMP 64/128: room for 8, so without the word */
    if (r->kind == RO_BRAKE || r->kind == RO_TEXT) t[8] = 0;
    frame(px, RO_W, RO_H, 1, C_EDGE);
    if (r->kind == RO_BRAKE) {                            /* label 7 px + 2 + value 14 px, inside the frame */
        snprintf(l, sizeof l, "BRAKE %s", r->decks == 3 ? "D1+D2" : r->decks & 1 ? "D1" : "D2");
        center(3, l, 1, C_EDVAL);
        center(12, t, 2, C_EDVAL);
    } else center((RO_H - 14) / 2, t, 2, C_EDVAL);
}

#define SP_LINK  RGB565(110, 180, 255)
#define SP_GREEN RGB565(90, 255, 140)
#define SP_TRACK RGB565(20, 60, 40)
#define SP_BLUE  RGB565(47, 107, 255)
#define SP_AMBER RGB565(255, 176, 32)
static void draw_splash(uint16_t *px, long el, long of, int loaded, int refused)
{
    char t[48];
    frame(px, SP_W, SP_H, 2, C_EDGE);
    snprintf(t, sizeof t, "ExtendRR v%s", XRR_VERSION);       /* RR white, MODS cyan, the rest white */
    int x = (SP_W - text_w(t, 4)) / 2;
    x = text(x, 18, "RR", 4, C_TITLE); x = text(x, 18, "MODX", 4, RGB565(0, 200, 255)); text(x, 18, t + 6, 4, C_TITLE);
    unsigned rnd = 5;                                        /* the 3-band stripe: blue lows, amber mids, white highs */
    for (int i = 28; i < SP_W - 28; i += 3) {
        rnd = rnd * 1103515245u + 12345u;
        int ph = (i * 16 / 11) & 63, tri = ph < 32 ? ph : 63 - ph;      /* |sin| stand-in, 0..31 */
        int v = (35 + 65 * tri / 31) * (55 + (int)((rnd >> 16) % 46)) * 8 / 10000;
        if (v < 1) v = 1;
        rect(i, 64 - v, 2, 2 * v, SP_BLUE);
        rect(i, 64 - v * 6 / 10, 2, 2 * (v * 6 / 10), SP_AMBER);
        if (v * 25 / 100 > 0) rect(i, 64 - v * 25 / 100, 2, 2 * (v * 25 / 100), C_TITLE);
    }
    center(78, "by Johan Li and contributors", 2, C_TITLE);
    const char *link = "github.com/DJJohanLi/RRMODS";
    center(104, link, 2, SP_LINK);
    rect((SP_W - text_w(link, 2)) / 2, 104 + 16, text_w(link, 2), 1, SP_LINK);
    if (refused) snprintf(t, sizeof t, "%d LOADED  %d REFUSED", loaded, refused);
    else snprintf(t, sizeof t, "%d MODS LOADED", loaded);
    center(130, t, 2, refused ? C_EDVAL : SP_GREEN);
    int bw = SP_W - 56;
    rect(28, 156, bw, 6, SP_TRACK);
    rect(28, 156, (int)((long)bw * el / of), 6, SP_GREEN);  /* d35: fills left to right */
}

static void reset(void) { }
const menu_look look_original = { "original", reset, draw_menu, draw_readout, draw_badge, SP_W, SP_H, draw_splash, brw_draw_original, info_last };
