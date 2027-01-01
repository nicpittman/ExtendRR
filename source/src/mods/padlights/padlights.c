/* padlights.c -- ExtendRR: the pad light show. A playing deck's four pads light up to its beat.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * pad_lights = beat | chase | show | colour. A small thread reads where each deck is on its beat grid, 20 times a
 * second; the player's LED round (every 20 ms) works out from that which pads are lit now (padlights_core.c) and
 * writes it over the player's own lights. Those stay as they are:
 *   on a deck that stands still, or whose track has no beats;
 *   while SHIFT is held, and for 2.5 s after a pad or a pad mode button: which hot cues are there can be seen;
 *   while the player makes one of the four pads blink, and in stems mode, where the pads show the stems.
 * The hook sits on top of whatever is there (stems, beat jump pages). Off: it only passes the call on.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../ask/beatgrid.h"
#include "../stems/stemctl.h"
#include "../../ask/padlights.h"
#include "padlights_core.h"
#include "../../ask/busy.h"

#define TICK_US   50000
#define IDLE_US   200000
#define STALE_MS  300                            /* no reading for so long: the player's own lights */
#define HANDS_MS  2500
#define SETTLE    6                              /* polls: the other two users of the hook have had their turn */
#define RECORD    44u                            /* a LedStat record: state at +16, colour at +40 */
XRR_MAY_LACK(xrr_samples_pads);      /* samples/samples.h: this deck's pads are samples now */
XRR_MAY_LACK(xrr_fxpage_pads);       /* beatx/fx_pads.h: they are effects */
XRR_MAY_LACK(xrr_groove_pads);       /* groove/groove.h: the same for the groovebox */
typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);
typedef void  (*fn_led)(void *player, void *ls);
struct where { int64_t beat_q16; uint32_t bar, bpm_x100; long t; int on; };
static struct { struct where w[2]; volatile int use; } g_at[2];     /* the thread fills the one that is not in use */
static struct src { uint32_t beats; struct bm_grid g; } g_src[2];
static volatile int g_mode, g_shift[3];
static volatile long g_hands[2];
static volatile padl_lend_fn g_lent;             /* a game has the pads: padl_lend */
static volatile fn_led g_next, g_before;         /* what the slot held; the beat jump pages */
static int g_ready, g_refused;

static int mode_wanted(void)
{
    static const char *const NAME[] = { "beat", "chase", "show", "colour" };
    char v[12];
    if (!xrr_mods_on() || !xrr_cfg("pad_lights", v, sizeof v)) return PADL_OFF;
    for (int i = 0; i < 4; i++) if (!strcmp(v, NAME[i])) return PADL_BEAT + i;
    return PADL_OFF;
}

/* ------------------------------- where the decks are ------------------------ */
static int beat_read(void *ctx, uint32_t i, struct bm_beat *out) { return rrp_peek(((struct src *)ctx)->beats + 8 * i, out, 8); }
static void look(uint32_t pe, int d)
{
    struct src *s = &g_src[d]; int to = !g_at[d].use, unit = 0, kind = 0; unsigned raw = 0;
    struct where *o = &g_at[d].w[to];
    uint32_t st = 0, id = 0, list = 0, pl = 0, vt = 0, bp, w[6];
    o->on = 0; o->t = xrr_now_ms();
    if (!rrp_deck_rec(d, &st, &kind, &id) && st == 18 && (CALL(fn_pe_ch, A_PE_ISPLAY)((void *)(uintptr_t)pe, d) & 0xff)
        && !rrp_peek_word(pe + PE_PLAYERS, &list) && list && !rrp_peek_word(list + 4 * (uint32_t)d, &pl) && pl && !rrp_peek_word(pl, &vt) && vt == PLE_VTBL
        && (bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)((void *)(uintptr_t)pl)) && !rrp_peek(bp, w, sizeof w) && w[0]) {
        uint32_t a = w[BP_BEATS / 4], n = (w[BP_BEATS / 4 + 1] - a) / 8;
        if (s->beats != a || s->g.n != n || s->g.offset_ms != (int32_t)w[BP_OFFSET / 4]) { s->beats = a; s->g = (struct bm_grid){ .read = beat_read, .ctx = s, .n = n, .offset_ms = (int32_t)w[BP_OFFSET / 4] }; }
        o->bpm_x100 = rrp_deck_bpm(d, &raw, &unit) > 0 ? raw * (unit == 10 ? 10u : 1u) : 0;
        o->t = xrr_now_ms();
        o->on = a && n && o->bpm_x100 && !bm_grid_at(&s->g, (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)((void *)(uintptr_t)pe, d), &o->beat_q16, &o->bar);
    }
    __atomic_store_n(&g_at[d].use, to, __ATOMIC_RELEASE);
}
static int looks(void)                           /* 1 = something plays */
{
    uint32_t pe = 0;
    if (!g_mode || rrp_peek_word(PE_CELL, &pe) || !pe) return 0;
    look(pe, 0); look(pe, 1);
    return g_at[0].w[g_at[0].use].on || g_at[1].w[g_at[1].use].on;
}
static void *padl_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("PADLIGHTS", "xrr-pads");
    for (;;) {
        int on = looks();
        usleep(on ? TICK_US : IDLE_US);
    }
    return NULL;
}

/* ------------------------------ the player's LED round ---------------------- */
static uint8_t *rec(void *ls, unsigned id, unsigned ch)      /* the record of a LED, if there is one */
{
    uint8_t *l = ls; unsigned rows = *(uint16_t *)(l + 12), per = *(uint16_t *)(l + 14), used = *(uint16_t *)(l + 4);
    uint8_t *recs = (uint8_t *)(uintptr_t)*(uint32_t *)(l + 8); uint16_t *table = (uint16_t *)(uintptr_t)*(uint32_t *)(l + 16);
    if (!recs || !table || id >= rows || ch > per) return NULL;
    unsigned i = table[per * id + ch - 1];
    return i && i <= used ? recs + RECORD * (i - 1) : NULL;
}
static void tint(uint8_t *r, uint32_t c) { r[40] = (uint8_t)(c >> 16); r[41] = (uint8_t)(c >> 8); r[42] = (uint8_t)c; }
static int lent(void *player, void *ls)          /* 1 = these four are lit as whoever borrowed them says */
{
    unsigned ch = *((volatile uint8_t *)player + UIP_CH); padl_lend_fn fn = g_lent; uint32_t colour[4] = { 0 }; int lit;
    if (!fn || *(volatile uint32_t *)player != UIP_VTBL || ch < 1 || ch > 2 || (lit = fn((int)ch - 1, colour)) < 0) return 0;
    for (unsigned p = 0; p < 4; p++) { sct_led(ls, LED_PAD1 + p, ch, lit >> p & 1, 0, 1); uint8_t *r = rec(ls, LED_PAD1 + p, ch); if (r && colour[p]) tint(r, colour[p]); }
    for (unsigned id = LED_HOTCUE; (lit & PADL_NO_MODE) && id <= LED_BEATJUMP; id++) sct_led(ls, id, ch, 0, 0, 0);
    return 1;
}
static void show(void *player, void *ls)
{
    unsigned ch = *((volatile uint8_t *)player + UIP_CH); long now = xrr_now_ms(); int mode = g_mode;
    if (!mode || *(volatile uint32_t *)player != UIP_VTBL || ch < 1 || ch > 2 || g_shift[1] || g_shift[2] || (g_hands[ch - 1] && now - g_hands[ch - 1] < HANDS_MS)) return;
    if (xrr_samples_pads && xrr_samples_pads((int)ch - 1)) return;      /* they show which samples there are */
    if ((xrr_groove_pads && xrr_groove_pads((int)ch - 1)) || (xrr_fxpage_pads && xrr_fxpage_pads((int)ch - 1))) return;
    int stems = 0, bypass = 0; unsigned muted = 0;
    sct_state((int)ch - 1, &stems, &muted, &bypass);
    if (stems) return;
    struct where w = g_at[ch - 1].w[__atomic_load_n(&g_at[ch - 1].use, __ATOMIC_ACQUIRE)];
    if (!w.on || now - w.t > STALE_MS) return;
    for (unsigned p = 0; p < 4; p++) { uint8_t *r = rec(ls, LED_PAD1 + p, ch); if (r && (*(int32_t *)(r + 16) == 2 || r[24])) return; }
    /* on from the reading: the beat it is in now, and that beat's place in the bar */
    int64_t beat = w.beat_q16 + (int64_t)(now - w.t) * 65536 * w.bpm_x100 / 6000000; uint32_t colour[4];
    unsigned bar = (w.bar - 1 + (unsigned)((beat >> 16) - (w.beat_q16 >> 16))) % 4 + 1, lit = padl_pattern(mode, beat, w.bar ? bar : 0, ch == 2, colour);
    for (unsigned p = 0; w.bar && p < 4; p++) {
        sct_led(ls, LED_PAD1 + p, ch, lit >> p & 1, 0, 1);
        uint8_t *r = rec(ls, LED_PAD1 + p, ch);
        if (r && mode == PADL_COLOUR) tint(r, colour[p]);
    }
}
static void h_padl(void *player, void *ls)
{
    g_next(player, ls);
    if (!player || !ls) return;
    fn_led before = g_before;
    if (before) before(player, ls);
    if (!lent(player, ls)) show(player, ls);
}
int padl_lend(padl_lend_fn fn) { g_lent = fn; return g_refused ? -1 : 0; }
int padl_led_chain(void (*fn)(void *player, void *ls))
{
    if (*(volatile uint32_t *)(uintptr_t)UIP_SLOT_LED != (uint32_t)(uintptr_t)h_padl) return -1;
    __atomic_store_n(&g_before, fn, __ATOMIC_RELEASE);
    return 0;
}

/* ---------------------------------- the module ------------------------------ */
static int padl_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)      /* only looks */
{
    (void)key;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(g_shift, ch, op);
    else if (ch >= 1 && ch <= 2 && ((id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) || (id >= RRP_KEY_HOTCUE && id <= RRP_KEY_SLIPLOOP))) g_hands[ch - 1] = xrr_now_ms();
    return 0;
}
static int padl_init(void)
{
    static const uint32_t W[][2] = PADL_WORDS;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { xrr_log("PADLIGHTS_REFUSED 0x%x holds %08x, expected %08x", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); return -1; }
    }
    return 0;
}
static void padl_poll(void)                      /* the keys, the hook and the thread come with the first setting */
{
    static int polls; pthread_t th; pthread_attr_t at; uint32_t was;
    int mode = mode_wanted();
    if (mode != g_mode) { g_mode = mode; xrr_log("PADLIGHTS %s", mode ? "on" : "off"); }
    if (polls < SETTLE) { polls++; return; }         /* counted from the start on: whoever borrows the pads later has their lights at once */
    if (g_ready || g_refused || (!mode && !g_lent)) return;
    g_refused = 1;
    was = *(volatile uint32_t *)(uintptr_t)UIP_SLOT_LED; g_next = (fn_led)(uintptr_t)was;
    xrr_patch p = { UIP_SLOT_LED, was, (void *)h_padl, "ui::Player::checkLedStat (pad lights)" };
    if (!was || xrr_onkey_install()) { xrr_log("PADLIGHTS_REFUSED no keys, or an empty LED slot"); return; }
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, padl_thread, NULL)) xrr_log("PADLIGHTS_REFUSED no thread");
    else if (xrr_patch_all(&p, 1)) xrr_log("PADLIGHTS_REFUSED the LED slot could not be patched");
    else { g_ready = 1; g_refused = 0; xrr_onkey_subscribe(padl_key); xrr_log("PADLIGHTS ready, %s", was == UIP_ORIG_LED ? "over the player's own lights" : "over the lights of another module"); }
    pthread_attr_destroy(&at);
}
static void padl_live(int on) { (void)on; padl_poll(); }
const xrr_module xrr_mod_padlights = { .name = "pad_lights", .init = padl_init, .poll = padl_poll, .dynamic = 1, .live = padl_live };
