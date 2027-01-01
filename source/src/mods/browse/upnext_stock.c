/* upnext_stock.c -- ExtendRR: UP NEXT from the player's own browser: SHIFT + TAG TRACK there.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player keeps its list twice (abi/rr108.h): the rows as they are on the screen, with their texts and the cursor but
 * without the songs' numbers, and the rows as the browse server sent them last, with the numbers. While the list
 * scrolls the second is a moment ahead of the first. So a song is only taken when
 *   - all rows on the screen say the same as the server's, twice, STEADY ms apart, with the same number, and
 *   - the stick's library has a song with that number and that title.
 * With tag_list = extendrr a tap is for the tag list and UP NEXT is TAG TRACK held, as in our list (taglist.h).
 * If that is not so within GIVE_UP ms, nothing is queued and the box says TRY AGAIN: no song is better than the wrong one.
 * What counts is the screen at the moment of the press, wherever the cursor goes after it.
 *
 * The box is the menu's (xrr_box), at the top right, where our own browser says such things. In a build
 * without it there is none.
 */
#include "browse_int.h"
#include "taglist.h"
#include "brw_look.h"
#include "../../abi/rr108.h"
#include "../../platform/display.h"
#include "../../platform/peek.h"
#include "../../ui/say.h"

XRR_MAY_LACK(xrr_box);
XRR_MAY_LACK(xrr_box_up);

#define STEADY   100                             /* only a view of eight equal titles needs it */
#define GIVE_UP  500
#define SHOW     2000

struct screen { int kind; uint32_t cur; uint8_t line[UIB_ROWS * UIB_LINE_STRIDE]; };
static struct screen P; static long g_at;        /* at the press, and when that was; g_busy says whose they are: 0 the key thread's, 1 the menu thread's */
static volatile int g_busy;

static unsigned u16(const uint8_t *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | (uint32_t)u16(p + 2) << 16; }

/* rrp_peek reads 4096 bytes at most. The parts are not from one moment: number() finds that out */
static int peek_all(uint32_t a, uint8_t *o, size_t n)
{
    for (size_t k; n; a += (uint32_t)k, o += k, n -= k) if (rrp_peek(a, o, k = n < 4096 ? n : 4096)) return -1;
    return 0;
}
/* 0 = what is on the screen is not the player's list of songs, by its own rules for TAG TRACK */
static int look_at(struct screen *s)
{
    uint8_t h[UIB_CURSOR + 4], title[UIB_TITLE_ICON + 2];
    if (rrp_peek(UI_BROWSE, h, sizeof h) || rrp_peek(UIB_LINES, title, sizeof title)) return 0;
    uint32_t dev = u32(h + UIB_DEVICE);
    s->kind = dev == 3 ? 2 : dev == 2 ? 3 : 0; s->cur = u32(h + UIB_CURSOR);
    if (u32(h) != UIB_MODE_LIST || !s->kind || u32(h + UIB_ACTIVE_LIST) || u32(h + UIB_MENU) == 1 || s->cur >= UIB_ROWS) return 0;
    if (u16(title + UIB_TITLE_ICON) == 43 || title[UIB_LINE_FLAGS] & UIB_LINE_TRACK) return 0;
    if (peek_all(UIB_LINES + UIB_LINE_STRIDE, s->line, sizeof s->line)) return 0;
    return (s->line[s->cur * UIB_LINE_STRIDE + UIB_LINE_FLAGS] & UIB_LINE_TRACK) != 0;
}
static int same_code(void)                       /* key thread */
{
    static const uint32_t C[][3] = { DBS_CODE };
    static int known;                            /* 1 = yes, -1 = no */
    for (unsigned i = 0; !known && i < sizeof C / sizeof *C; i++) { uint32_t w[2]; if (rrp_peek(C[i][0], w, 8) || w[0] != C[i][1] || w[1] != C[i][2]) known = -1; }
    if (!known) known = 1;
    return known > 0;
}
/* the number of the song under the cursor, 0 = not certain (now): g_why, for the log: -1 the server's list is not there or being written, else the first row that differs */
static int g_why; static unsigned g_rows, g_len;
static uint32_t number(const struct screen *s)
{
    static uint8_t r[4 + UIB_ROWS * DBS_ROW_STRIDE];
    uint32_t at, h[2], n;
    g_why = -1; g_rows = g_len = 0;
    if (rrp_peek_word(DBS_STATE, &at) || !at || at & 3 || rrp_peek(at, h, sizeof h) || h[0] != UIB_MODE_LIST || h[1] >= DBS_LEVELS) return 0;
    if (peek_all(at + DBS_ROWS(h[1]), r, sizeof r) || rrp_peek_word(at + DBS_ROWS(h[1]), &n) || n != u32(r) || s->cur >= n || n > UIB_ROWS) return 0;
    g_rows = n;
    for (unsigned i = 0; i < UIB_ROWS; i++) {
        const uint8_t *l = s->line + i * UIB_LINE_STRIDE, *d = r + 4 + i * DBS_ROW_STRIDE;
        unsigned k = u16(l + UIB_LINE_LEN);
        g_why = (int)i; g_len = k;
        if (i >= n) { if (k) return 0; continue; }
        if (k > DBS_TEXT_MAX || memcmp(l + UIB_LINE_TEXT, d + DBS_ROW_TEXT, 2 * k) || (k < DBS_TEXT_MAX && u16(d + DBS_ROW_TEXT + 2 * k))) return 0;
    }
    return u32(r + 4 + s->cur * DBS_ROW_STRIDE);
}

static void (* volatile g_to)(int kind, uint32_t id);      /* who asked: NULL = UP NEXT, else deck C. As P */
static volatile int g_cancelled;                            /* a deck request withdrawn by OFF: still busy, but neither its answer nor UP NEXT follows */
static int ask(void (*to)(int, uint32_t))
{
    static struct screen now;
    if (!xrr_browse_running() || !same_code() || !look_at(&now)) return 0;
    if (__atomic_load_n(&g_busy, __ATOMIC_ACQUIRE)) return 1;    /* half a second at most: the last press is still being looked at */
    P = now; g_at = xrr_now_ms(); __atomic_store_n(&g_to, to, __ATOMIC_RELAXED); __atomic_store_n(&g_cancelled, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&g_busy, 1, __ATOMIC_RELEASE);
    return 1;
}
int xrr_upnext_stock_key(void) { return ask(NULL); }
int xrr_upnext_stock_pick(void (*to)(int kind, uint32_t id)) { return ask(to); }
/* Deck C's worker calls this on OFF. Withdrawing its callback is enough: the menu thread still owns the in-flight look and g_busy,
 * so it cannot become UP NEXT or be overwritten by another request. An UP NEXT press has no callback and is left alone. */
void xrr_deckc_stock_cancel(void)
{
    if (!__atomic_load_n(&g_to, __ATOMIC_ACQUIRE)) return;   /* UP NEXT is not ours to cancel */
    __atomic_store_n(&g_cancelled, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_to, NULL, __ATOMIC_RELEASE);
}

/* --------------------------------- the box --------------------------------- */
static uint16_t g_px[BRW_TOAST_W * BRW_TOAST_H];
static rrp_view g_v[2];                          /* two in turn: the menu takes another one for another size */
static int g_at_v, g_pro, g_kind, g_up; static const char *g_text; static long g_from;
static void render(void) { if (g_pro) brw_toast_professional(g_px, g_v[g_at_v].w, g_text, g_kind); else brw_toast_original(g_px, g_v[g_at_v].w, g_text, g_kind); }
static void box(int kind, const char *text)
{
    char look[24];
    if (!xrr_box || (!g_up && xrr_box_up && xrr_box_up())) return;    /* another mod's is there: that one stays */
    g_pro = !xrr_cfg("menu_style", look, sizeof look) || strcmp(look, "original");
    g_text = text; g_kind = kind; g_from = xrr_now_ms(); g_at_v ^= 1;
    int w = ((g_pro ? brw_toast_w_professional : brw_toast_w_original)(text) + 7) & ~7;    /* the plane's widths */
    if (w > BRW_TOAST_W) w = BRW_TOAST_W;
    g_v[g_at_v] = (rrp_view){ w, BRW_TOAST_H, 800 - w, 0, 255, g_px, render, "up next", 1 };
    g_up = xrr_box(&g_v[g_at_v], 1);
}

void xrr_upnext_stock_tick(void)
{
    static uint32_t id; static long since;       /* the number seen last, and since when */
    long now = xrr_now_ms();
    if (g_up) g_up = xrr_box(now - g_from < SHOW ? &g_v[g_at_v] : NULL, 0);
    if (!__atomic_load_n(&g_busy, __ATOMIC_ACQUIRE)) return;
    if (__atomic_load_n(&g_cancelled, __ATOMIC_ACQUIRE)) {   /* finish the look silently; another press may not use its snapshot */
        id = 0; __atomic_store_n(&g_to, NULL, __ATOMIC_RELAXED); __atomic_store_n(&g_cancelled, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE);
        return;
    }
    uint32_t is = number(&P);
    if (is != id || !is) {
        static struct screen s;
        if (!is && look_at(&s) && s.cur == P.cur && s.kind == P.kind && !memcmp(s.line + s.cur * UIB_LINE_STRIDE + UIB_LINE_LEN, P.line + s.cur * UIB_LINE_STRIDE + UIB_LINE_LEN, UIB_LINE_STRIDE - UIB_LINE_LEN)) P = s;      /* the press came while the rows were being written: the same song, now all of them */
        id = is; since = now;
        if (now - g_at < GIVE_UP) return;
        void (*to)(int, uint32_t) = __atomic_load_n(&g_to, __ATOMIC_ACQUIRE);
        if (to) to(P.kind, 0); else box(M_WAIT, "TRY AGAIN");
        xrr_log("UPNEXT the player's list: not certain which song, nothing done (%u rows, cursor on %u; %s %d, %u letters)", g_rows, (unsigned)P.cur, g_why < 0 ? "no list to compare" : "differs in row", g_why, g_len);
    } else {
        char t[UIB_LINE_TEXT_MAX * 4];
        const uint8_t *l = P.line + P.cur * UIB_LINE_STRIDE;
        uint16_t u[UIB_LINE_TEXT_MAX]; unsigned n = u16(l + UIB_LINE_LEN);
        void (*to)(int, uint32_t) = __atomic_load_n(&g_to, __ATOMIC_ACQUIRE);   /* OFF may withdraw it before the answer is made */
        const int mine = to != NULL;                                            /* remember that it was Deck C even if OFF withdraws to below */
        const int held = to || !brw_tag_on() ? 1 : brw_tag_held();              /* 1: UP NEXT, 0: the tag list */
        if (now - since < STEADY || held < 0) return;
        for (unsigned i = 0; i < n; i++) u[i] = (uint16_t)u16(l + UIB_LINE_TEXT + 2 * i);
        int known = !brw_utf8(u, n, t, sizeof t) && brw_up_title(P.kind, id, t), r = !known || mine ? UP_NONE : held ? brw_up_tag(P.kind, id) : brw_tag_song(P.kind, id, 0);       /* the same numbers */
        if (to) to(known ? P.kind : -1, id); else box(r == UP_ADDED ? M_DONE : r == UP_REMOVED ? M_HINT : M_WAIT, r == UP_ADDED ? held ? "ADDED TO UP NEXT" : "+ TAGGED" : r == UP_REMOVED ? held ? "REMOVED FROM UP NEXT" : "REMOVED FROM TAG LIST" : r == UP_FULL ? held ? "UP NEXT IS FULL" : "TAG LIST IS FULL" : "NOT IN THE LIBRARY");
        xrr_log("UPNEXT the player's list: USB%d number %u after %ld ms%s%s", P.kind - 1, (unsigned)id, now - g_at, known ? "" : ": the library has no such song", to ? ", for deck C" : "");
    }
    id = 0;
    __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE);
}
