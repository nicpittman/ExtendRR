/* tests_box.c -- ExtendRR: what a test of the Tests page shows while it runs and when it is done (see tests.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * In the middle over whatever is up, or as one line at the top. It is drawn again only when something in it changes, once a second
 * at most in a test: the box should not be what is measured. While it is up PUSH and BACK are its own, if it says what they do; every
 * other key is the player's.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "../../ui/ui.h"
#include "../../ui/say.h"
#include "../../ask/deck3.h"
#include "look.h"
#include "songs.h"
#include "tests.h"

static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct ts_box g_show;
static uint16_t g_px[TL_W * TL_H], g_line[TS_LINE_W * TS_LINE_H];
static int g_up, g_answer, g_who;                /* g_who: TB_, poll thread */
static void (*g_stop)(void);

static void draw_line(void)
{
    const ui_surface s = { g_line, TS_LINE_W, TS_LINE_H };
    int y = (TS_LINE_H - UI_S.cap) / 2, r;
    pthread_mutex_lock(&g_mx);
    const struct ts_box *b = &g_show;
    ui_fill(&s, 0, 0, s.w, s.h, UI_BLACK); ui_outline(&s, 0, 0, s.w, s.h, 1, UI_CYAN);
    if (b->of) ui_fill(&s, 1, s.h - 3, (s.w - 2) * (b->done < b->of ? b->done : b->of) / b->of, 2, UI_GREY);
    r = ts_line_end(&s, y, b->left, b->push, b->back);
    ui_text_fit(&s, 8, y, r - 8, &UI_S, b->head, tl_ink(b->head_look, UI_WHITE), UI_BLACK);
    pthread_mutex_unlock(&g_mx);
}
static int rows(const struct ts_box *b) { int n = 0; for (int i = 0; i < TB_LINES; i++) if (b->line[i].text[0]) n = i + 1; return n; }
static int is_low(const struct ts_box *b) { return rows(b) <= 2 && !b->of; }
static void draw_box(void)
{
    pthread_mutex_lock(&g_mx);
    const struct ts_box *b = &g_show;
    const ui_surface s = { g_px, TL_W, is_low(b) ? TL_LOW_H : TL_H }; char t[40]; int n = rows(b);
    ui_caps(t, sizeof t, b->title); tl_frame(&s, t);
    if (b->left[0]) ts_left_draw(&s, s.w - TL_PAD, 13, b->left);
    tl_head(&s, b->head, tl_ink(b->head_look, UI_WHITE));
    for (int i = 0; i < n; i++) if (b->line[i].text[0]) tl_row(&s, i, n, b->line[i].look, b->line[i].text, b->line[i].look == TG_LOOK ? UI_AMBER : UI_WHITE);
    if (b->of) tl_bar(&s, tl_foot(&s) - 16, b->done, b->of); else tl_saved(&s, b->foot);
    if (b->of && b->foot[0]) ui_text_fit(&s, TL_PAD, tl_foot(&s) - 36, TL_IN, &UI_S, b->foot, UI_GREY, UI_BLACK);
    tl_keys(&s, b->push, b->back);
    pthread_mutex_unlock(&g_mx);
}
static const rrp_view BOX = { TL_W, TL_H, TL_X, TL_Y, 255, g_px, draw_box, "tests box", 1 };
static const rrp_view LOW = { TL_W, TL_LOW_H, TL_X, TL_LOW_Y, 255, g_px, draw_box, "tests box", 1 };
static const rrp_view LINE = { TS_LINE_W, TS_LINE_H, TL_X, 0, 255, g_line, draw_line, "tests line", 1 };

#define STANDS_MS 5000                           /* so long without a look by its test: that one stands, and its keys are the player's again */
static long g_said_at;
int ts_box(const struct ts_box *b)               /* g_up is what the key thread goes by */
{
    static int was;
    if (!b) { __atomic_store_n(&g_up, 0, __ATOMIC_RELEASE); if (was) xrr_box(NULL, 0); was = 0; return 0; }
    pthread_mutex_lock(&g_mx);
    int changed = !was || memcmp(&g_show, b, sizeof *b) != 0;
    g_show = *b;
    pthread_mutex_unlock(&g_mx);
    was = xrr_box(b->small ? &LINE : is_low(b) ? &LOW : &BOX, changed);
    __atomic_store_n(&g_said_at, xrr_now_ms(), __ATOMIC_RELEASE);
    __atomic_store_n(&g_up, was && (b->push[0] || b->back[0]), __ATOMIC_RELEASE);
    return was;
}
void ts_songs_lines(struct ts_box *b, int at, const struct so_say *s)
{
    b->line[at].look = s ? TG_LOOK : TG_OK; snprintf(b->line[at].text, sizeof b->line[at].text, "%s", s ? s->line : "Two songs play. Good.");
    snprintf(b->line[at + 1].text, sizeof b->line[at + 1].text, "%s", s ? s->head : "They play on until the test is done.");
    if (s && s->loud) snprintf(b->line[at + 2].text, sizeof b->line[at + 2].text, "The room hears them if the faders are up.");
}
void ts_still_lines(struct ts_box *b, int at, const struct so_say *s)
{
    b->line[at].look = s ? TG_LOOK : TG_OK; snprintf(b->line[at].text, sizeof b->line[at].text, "%s", !s ? "Both decks are stopped. Good." : s->push[0] ? "PUSH stops both decks." : s->head);
    snprintf(b->line[at + 1].text, sizeof b->line[at + 1].text, "Two songs start later, automatically. The room hears them if the faders are up.");
}
void ts_songs_box(struct ts_box *b, const struct so_say *s)
{
    b->head_look = TG_LOOK; snprintf(b->head, sizeof b->head, "%s", s->head);
    snprintf(b->line[0].text, sizeof b->line[0].text, "%s", s->line);
    snprintf(b->line[1].text, sizeof b->line[1].text, "%s", s->loud ? "The room hears it if the fader is up." : s->push[0] || strstr(s->line, "The test") || !strncmp(s->head, "Hands", 5) ? "" : "The test waits for you.");
    snprintf(b->push, sizeof b->push, "%s", s->push);
}
void ts_box_ends(struct ts_box *b, int deck3)
{
    int i = 0;
    while (i < TB_LINES && b->line[i].text[0]) i++;
    if (deck3 && i < TB_LINES && t3_says()[0]) snprintf(b->line[i].text, sizeof b->line[i].text, "%s", t3_says());
    snprintf(b->foot, sizeof b->foot, "%s", ts_save_says());
    snprintf(b->push, sizeof b->push, "close"); snprintf(b->back, sizeof b->back, "close");
}
int ts_box_answer(void) { return __atomic_exchange_n(&g_answer, TA_NONE, __ATOMIC_ACQ_REL); }
int ts_box_free(int who) { return g_who == TB_NOBODY || g_who == who; }
int ts_box_lost(int who)
{
    static const char *const OTHER[] = { "headroom", "fullcheck", "decktest", "deckdemo" };        /* they have boxes of their own */
    char v[16];
    if (g_who != who) return 1;
    for (int i = 0; i < 4; i++) if (xrr_cfg(OTHER[i], v, sizeof v) && strcmp(v, "off") && strcmp(v, "log")) return 1;
    return 0;
}
int ts_box_runs(void) { return __atomic_load_n(&g_stop, __ATOMIC_ACQUIRE) != NULL; }
void ts_box_begin(int who, void (*stop)(void)) { g_who = who; __atomic_store_n(&g_answer, TA_NONE, __ATOMIC_RELEASE); __atomic_store_n(&g_stop, stop, __ATOMIC_RELEASE); }
void ts_box_end(void) { g_who = TB_NOBODY; __atomic_store_n(&g_stop, NULL, __ATOMIC_RELEASE); ts_box(NULL); }
static void tell(int what)                       /* key thread. An end is never forgotten for a later PUSH */
{
    int was = __atomic_load_n(&g_answer, __ATOMIC_ACQUIRE);
    void (*stop)(void) = __atomic_load_n(&g_stop, __ATOMIC_ACQUIRE);
    if (what > was) __atomic_store_n(&g_answer, what, __ATOMIC_RELEASE);
    if (what >= TA_BACK && stop) stop();
}
static int ts_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int own[2];
    (void)ch; (void)key;
    int up = __atomic_load_n(&g_up, __ATOMIC_ACQUIRE) && !xrr_page_open() && xrr_now_ms() - __atomic_load_n(&g_said_at, __ATOMIC_ACQUIRE) < STANDS_MS, down = op == RRP_OP_DOWN;
    if (id == RRP_KEY_USBSTOP && down && __atomic_load_n(&g_stop, __ATOMIC_ACQUIRE)) { tell(TA_USB); return 0; }
    if ((id != RRP_KEY_KNOB && id != RRP_KEY_BACK) || op == RRP_OP_TURN) return 0;
    int back = id == RRP_KEY_BACK;
    if (down && up) tell(back ? TA_BACK : TA_PUSH);
    return rrp_press(&own[back], op, down && up);
}
int ts_box_init(void)
{
    static int rc = 1;
    if (rc > 0) { rc = xrr_onkey_install() ? -1 : 0; if (!rc) xrr_onkey_subscribe(ts_key); }
    return rc;
}
int ts_covered(void)                             /* as in fullcheck.c: if its main screen was never seen, only a message counts */
{
    static int known;
    int away = rrp_stock_elsewhere() != NULL;
    if (!away) known = 1;
    return rrp_stock_message() > 0 || (known && away);
}
