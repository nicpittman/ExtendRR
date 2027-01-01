/* jump.c -- ExtendRR: beat jump pages 3 and 4 (build d35, d36).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Stock beat jump mode (pad mode 4) has two pages on the BEAT JUMP button: page 1 = -1 / +1 / -2 / +2
 * beats, page 2 = -4 / +4 / -8 / +8 (page byte PlayerInnards +0x7b). This module adds page 3 on the same
 * button: -16 / +16 / -32 / +32. The cycle is page 1 -> 2 -> 3 -> 1:
 *   - BEAT JUMP pressed in mode 4 on page 2, bank 3 off: the press is kept (the player never sees it),
 *     bank 3 goes on. The player's page byte stays 1 (page 2), so its LEDs look like page 2.
 *   - BEAT JUMP pressed with bank 3 on: bank 3 off, the press goes to the player, which flips its page
 *     byte 1 -> 0: page 1.
 *   - Pads in mode 4 with bank 3 on: press, hold and release are kept; the press calls the same engine
 *     call the player's pad code makes (DjEngineIF::playBeatJump, onKey_Pad 0x279a04) on the same thread
 *     (the key thread), with -16 / +16 / -32 / +32. The engine refuses a jump past the track's ends, as
 *     for any stock jump.
 * Bank 3 goes off on another pad-mode key, a load on that deck, SHIFT + pad (the pad goes to the
 * player: its loop move), a pad press when the deck is no longer in mode 4, or when the stems controls
 * own the deck (stems mode). The stock beat jump indicator draws only 1 / 2 / 4 / 8 (a 16 would show
 * as "1"), so each jump and the page change show on the MODS menu readout ("JUMP -16", "JUMP 16/32"; it
 * has room for 8 characters, so 128 is "JMP -128").
 * With jump_remember = on (on by default; off is v1.1.0's behaviour: another pad mode leaves the page)
 * the page is remembered per deck while the pads are HOT CUE, BEAT LOOP, SLIP LOOP or stems, as the
 * player remembers page 1 / 2: BEAT JUMP then goes to the player as always (it sets mode 4 again), and
 * the page comes back on that key's release, or on a pad press if the mode was not set yet by then. A
 * load on that deck, or a page the player changed itself, forgets it (issue #4).
 *
 * d36: page 4 = -64 / +64 / -128 / +128, after page 3 on the same button: page 1 -> 2 -> 3 -> 4 -> 1
 * (the press on page 3 is kept too; the press on page 4 goes to the player, which flips to page 1).
 * The BEAT JUMP LED shows the page: stock on pages 1 and 2, an even blink (500 ms on, 500 ms off) on
 * page 3, two short flashes and a pause every second on page 4 (issue #4: d38's 1000 ms blink was hard
 * to tell from page 3's; ui::Player::checkLedStat after stock: through the stems module's hook
 * when it is in, else our own stock-checked patch of that slot, made from the poll thread after
 * every module's init). A refused jump is logged with the time since the last one (the engine gives
 * no room while its refusal flags are set, Player::getJumpableNumOfBeats, CODE; +0xf35's meaning *unconfirmed*).
 *
 * d37: page 4 jumps directly. playBeatJump only reaches what the deck's PcmReader holds
 * decoded (about 20 s each way, unconfirmed), so it refused every +-64 / +-128 in d36 run 1. Page 4 now
 * moves the position itself, the way the factory console's `jump` command does (setPlayingTime ->
 * Player::setPlayingPosition(pos, false)), in samples: target = now + the grid's time from the current
 * beat to the beat n away (as Loop::calcBeatJumpPoint steps the grid), or n x the beat width when the
 * track has no grid. Past the track's start or end: refused, as stock. Each jump logs the position
 * before, the target, right after, and once more about 0.5 s later (with play / loop / slip flags), so
 * a gap, the beat phase and loops can be judged from the log. Pages 1-3 stay on playBeatJump. The
 * calls are stock-checked at install; any mismatch leaves page 4 out (page 3 -> page 1 as in d35).
 *
 * d38: page 4 goes through stock Player::playBeatJump without its buffer limit (like
 * stock pages 1-3 in a loop (the loop moves) and when paused (both directions)). A small thunk makes the
 * stock frame and enters Player::playBeatJump after its getJumpableNumOfBeats check; the state checks of
 * that call (its +0xf35 / +0xf36 / ... flags, reservations) are read by us first. The d37 direct jump stays
 * as the fallback when those words are not stock. A sampler thread reads the deck's position every
 * 20 ms while a deck is on page 4: the rate before a far jump, the landing, the stall and the lag after
 * it (JUMP_FAR_T); with `jump_phase = on` (default) a lag of 5-500 ms is corrected once, as soon as
 * the deck plays on at its rate (one forward / back move by the lag, through setPlayingPosition).
 * Far jumps and refusals are all logged, rate-limited.
 *
 * Safety: the engine call is stock-checked at install (two words) and the player's DjEngineIF must be
 * the one getInstance returns (else the pad goes to the player); every press re-reads the deck's ui::Player and PlayerInnards through
 * rrp_deck_innards (identity-checked). Anything unexpected: the key goes to the player as stock.
 * Nothing is written to the player's state except, on page 4, the position (through the player's own
 * setPlayingPosition).
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../platform/decks.h"
#include "../../ui/say.h"
#include "../stems/stemctl.h"
#include "../../ask/padlights.h"
#include "../../ask/busy.h"
#include "jump_in.h"

XRR_MAY_LACK(xrr_fxpage_takes);       /* beatx/fx_pads.h */

typedef int (*fn_bj)(void *dj, int ch, int beats);

static const int STEP[2][4] = { { -16, 16, -32, 32 }, { -64, 64, -128, 128 } };   /* pages 3 and 4; pads 1-4, as stock: left back, right forward */

struct jp_deck jp_deck[2];
static volatile int g_shift[3];
static int g_on;
static volatile int g_off;                                     /* jump = off while running: no pages 3 and 4 */
int jp_far;                                              /* 0 no page 4, 1 stock path (d38), 2 direct jump (d37 fallback) */
static int g_remember;                                         /* jump_remember (on by default): page 3 / 4 comes back after another pad mode */
static volatile unsigned g_jumps, g_refused, g_pages, g_pages4, g_nojump;
static long g_last_jump_ms[2];

static void leave(int d, const char *why)
{
    int b = jp_deck[d].bank3;
    if (!b) return;
    jp_deck[d].bank3 = 0;
    xrr_log("JUMP deck %d page %d off (%s)", d + 1, b, why);
}

/* 0 = deck d is in beat jump mode (page byte in *page); else why not, for the log */
static const char *deck_mode(int d, uint32_t *inn, int *page)
{
    uint32_t pl, mode = 0;
    uint8_t pg = 0;
    if (rrp_deck_innards(d, &pl, inn)) return "player check failed";
    if (rrp_peek_word(*inn + PI_PADMODE, &mode) || rrp_peek(*inn + PI_PAGE_BEATJUMP, &pg, 1)) return "player check failed";
    *page = pg;
    return mode == 4 ? NULL : "not in beat jump mode";
}

/* the page another pad mode interrupted, once the player is in beat jump mode again on its page 2 */
static void resume(int d)
{
    struct jp_deck *k = &jp_deck[d];
    uint32_t inn;
    int page = 0, on, byp; unsigned muted;
    if (!g_remember || !k->ret || k->bank3) return;
    sct_state(d, &on, &muted, &byp);
    if (on || deck_mode(d, &inn, &page)) return;           /* stems still has the pads, or the mode is not set yet: at the next key */
    int b = k->back == 4 && !jp_far ? 3 : k->back;
    k->ret = 0; k->back = 0;
    if (page != 1 || !b) return;                           /* the player is on page 1: so are we */
    k->bank3 = b;
    xrr_say_deck(d, b == 4 ? "JUMP 64/128" : "JUMP 16/32");
    xrr_log("JUMP deck %d page %d on again (it was on before the other pad mode)", d + 1, b);
}

/* the readout draws 8 characters: "JUMP -128" would show as "JUMP -12" */
static void jump_text(char *t, size_t n, int beats) { snprintf(t, n, beats > 99 || beats < -99 ? "JMP %+d" : "JUMP %+d", beats); }

/* 1 = the player's engine (innards +0x30) is the DjEngineIF getInstance returns, as stock's pad code uses */
static int engine_ok(int d, uint32_t inn, uint32_t *dj)
{
    void *inst = xrr_dj();
    *dj = 0;
    if (!rrp_peek_word(inn + PI_DJ, dj) && *dj && (void *)(uintptr_t)*dj == inst) return 1;
    g_refused++;
    if (g_refused <= 5) xrr_log("JUMP deck %d refused: the player's engine 0x%x is not DjEngineIF 0x%x (pad to the player)", d + 1, *dj, (unsigned)(uintptr_t)inst);
    return 0;
}

static void do_jump(int d, uint32_t dj, int beats)
{
    int r = CALL(fn_bj, A_DJ_BEATJUMP)((void *)(uintptr_t)dj, d, beats);
    long now = xrr_now_ms(), since = g_last_jump_ms[d] ? now - g_last_jump_ms[d] : -1;
    g_jumps++;
    char t[12];
    jump_text(t, sizeof t, beats);
    if (r) { xrr_say_deck(d, t); g_last_jump_ms[d] = now; }
    else g_nojump++;
    if (g_jumps <= 20 || g_jumps % 50 == 0 || (!r && g_nojump <= 30))   /* light: the first 20, every 50th, the first 30 refusals */
        xrr_log("JUMP deck %d %+d beats: %s, %ld ms after the last jump (%u jumps, %u refused so far)", d + 1, beats,
                r ? "jumped" : "not jumped (the engine gave no room: not decoded that far yet, or past the track's start or end; R7)", since, g_jumps, g_nojump);
}
/* key thread (KeyManager::onKey, before stock): 1 = kept from the player */
static int jump_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    (void)b;
    if (ch != 1 && ch != 2) return 0;
    int d = (int)ch - 1;
    struct jp_deck *k = &jp_deck[d];
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(g_shift, ch, op); return 0; }
    if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) {
        int p = (int)(id - RRP_KEY_PAD1), take = 0;
        uint32_t inn = 0, dj = 0;
        if (op == RRP_OP_DOWN && xrr_fxpage_takes && xrr_fxpage_takes(d, id)) return 0;       /* it plays an effect, or chooses a bank of them */
if (op == RRP_OP_DOWN && !g_shift[ch]) resume(d);
        int bank = k->bank3;                               /* read once: a load seen by the poll thread can leave() meanwhile */
        if (op == RRP_OP_DOWN && bank && !g_off) {
            int page;
            const char *no = NULL;
            if (sct_busy(d, id)) no = "stems controls on this deck";
            else if (g_shift[ch]) no = "SHIFT + pad: passed to the player";
            else if (!(no = deck_mode(d, &inn, &page)) && !engine_ok(d, inn, &dj)) no = "engine check failed";
            if (no) leave(d, no); else take = 1;
        }
        if (!rrp_press(&k->own[p], op, take)) return 0;
        if (op == RRP_OP_DOWN) {
            if (bank == 4) { int n = STEP[1][p]; char t[12]; jump_text(t, sizeof t, n); if (jp_far == 1 ? jp_far_stock(d, n) : jp_far_jump(d, n)) xrr_say_deck(d, t); }
            else do_jump(d, dj, STEP[0][p]);
        }
        return 1;
    }
    if (id == RRP_KEY_BEATJUMP) {
        if (op == RRP_OP_DOWN && !(g_shift[1] || g_shift[2]) && xrr_fxpage_takes && xrr_fxpage_takes(d, id)) return 0;       /* it only gives the pads back: no page turned */
        if (k->own_key && op != RRP_OP_DOWN) {             /* the hold / release of the press we kept */
            if (op == RRP_OP_UP || op == RRP_OP_CANCEL) k->own_key = 0;
            return 1;
        }
if (op != RRP_OP_DOWN) { resume(d); return 0; }    /* the player has had the press by now */
        if (g_off) return 0;
        if (sct_busy(d, id)) { leave(d, "stems controls on this deck"); k->ret = k->back != 0; return 0; }
        int bank = k->bank3;                               /* read once, as for the pads */
        if (bank == 4) { leave(d, "BEAT JUMP: the player goes to page 1"); return 0; }
        if (bank == 3 && !jp_far) { leave(d, "BEAT JUMP: the player goes to page 1 (no page 4)"); return 0; }
        if (bank == 3) {                               /* page 3 -> page 4: kept as well */
            if (g_shift[ch]) { leave(d, "SHIFT + BEAT JUMP: passed to the player"); return 0; }
            k->own_key = 1;
            k->bank3 = 4;
            g_pages4++;
            xrr_say_deck(d, "JUMP 64/128");
            xrr_log("JUMP deck %d page 4 on: pads -64 / +64 / -128 / +128 (BEAT JUMP kept)", d + 1);
            return 1;
        }
        if (g_shift[ch]) return 0;
        uint32_t inn;
        int page = 0;
        if (deck_mode(d, &inn, &page)) { k->ret = k->back != 0; return 0; }    /* another mode: the player's press */
        k->ret = k->back = 0;                              /* in beat jump mode: this press turns the page */
        if (page != 1) return 0;                           /* page 1: the player's press */
        k->own_key = 1;
        k->bank3 = 3;
        g_pages++;
        xrr_say_deck(d, "JUMP 16/32");
        xrr_log("JUMP deck %d page 3 on: pads -16 / +16 / -32 / +32 (BEAT JUMP kept; the player stays on page 2)", d + 1);
        return 1;
    }
    if (op != RRP_OP_DOWN) return 0;
    if (id == RRP_KEY_HOTCUE || id == RRP_KEY_BEATLOOP || id == RRP_KEY_SLIPLOOP) {
        k->ret = 0;
        int bank = k->bank3;
        if (bank) { if (g_remember) k->back = bank; leave(d, "another pad mode"); }
    } else if (id == RRP_KEY_LOAD) { k->ret = k->back = 0; leave(d, "LOAD"); }
    return 0;
}

/* LED thread: BEAT JUMP blinks evenly on page 3; on page 4 it flashes twice in every second, 120 ms at 0
 * and at 240 ms (drawn refresh by refresh, as the stems heartbeat is) */
typedef void (*fn_uiled)(void *player, void *ls);
static void jump_led(void *player, void *ls)
{
    if (*(volatile uint32_t *)player != UIP_VTBL) return;
    unsigned ch = *((volatile uint8_t *)player + UIP_CH);
    if (ch != 1 && ch != 2) return;
    int b = jp_deck[ch - 1].bank3;
    if (b == 3) sct_led(ls, LED_BEATJUMP, ch, 2, 500, 0);
    else if (b == 4) { long t = xrr_now_ms() % 1000; sct_led(ls, LED_BEATJUMP, ch, t < 120 || (t >= 240 && t < 360), 0, 0); }
}
static void h_led(void *player, void *ls)
{
    CALL(fn_uiled, UIP_ORIG_LED)(player, ls);
    if (player && ls) jump_led(player, ls);
}
static int g_led;                                          /* 0 not yet, 1 chained, 2 own patch, -1 none */
static void led_install(void)
{
    static int tries;
    if (g_led) return;
    if (sct_led_chain(jump_led) == 0) { g_led = 1; xrr_log("JUMP page LEDs: through the stems module's LED hook"); return; }
    if (padl_led_chain(jump_led) == 0) { g_led = 1; xrr_log("JUMP page LEDs: through the pad light show's LED hook"); return; }
    if (*(volatile uint32_t *)(uintptr_t)UIP_SLOT_LED == UIP_ORIG_LED) {     /* no stems hook (every init has run) */
        xrr_patch p = { UIP_SLOT_LED, UIP_ORIG_LED, (void *)h_led, "ui::Player::checkLedStat (jump)" };
        g_led = xrr_patch_all(&p, 1) == 0 ? 2 : -1;
        xrr_log(g_led == 2 ? "JUMP page LEDs: ui::Player::checkLedStat hooked" : "JUMP page LEDs refused: the LED slot could not be patched");
        return;
    }
    if (++tries >= 40) { g_led = -1; xrr_log("JUMP page LEDs refused: the LED slot holds 0x%x (not stock, not the stems hook)", *(volatile uint32_t *)(uintptr_t)UIP_SLOT_LED); }
}

static void jump_poll(void)
{
    static long last;
    static unsigned said;
    static uint32_t seen_id[2]; static int seen_kind[2], seen_state[2], seen[2];
    for (int d = 0; d < 2; d++) {                              /* any load, also through the browser: stock pages again */
        uint32_t id = 0; int kind = 0; uint32_t st = 0;
        if (rrp_deck_rec(d, &st, &kind, &id)) continue;
        if (!seen[d]) { seen[d] = 1; seen_id[d] = id; seen_kind[d] = kind; seen_state[d] = (int)st; continue; }
        if (id == seen_id[d] && kind == seen_kind[d] && (int)st == seen_state[d]) continue;
        seen_id[d] = id; seen_kind[d] = kind; seen_state[d] = (int)st;
        jp_deck[d].ret = jp_deck[d].back = 0;
        if (jp_deck[d].bank3) leave(d, "track load");
    }
    if (g_on) { led_install(); jp_far_followup(); }
    if (g_off) for (int d = 0; d < 2; d++) leave(d, "jump = off");   /* a page opened at the moment it went off */
    long now = xrr_now_ms();
    if (!g_on || now - last < 600000) return;              /* a summary every 10 minutes, only when used */
    last = now;
    if (g_pages + g_pages4 + g_jumps + jp_far_jumps + jp_far_refused == said) return;
    said = g_pages + g_pages4 + g_jumps + jp_far_jumps + jp_far_refused;
    xrr_log("JUMP_STAT page 3 entered %u times, page 4 %u times, %u jumps, %u not jumped, %u refused (engine check); page 4 %u jumped, %u not; "
            "%u followed runs: %u corrected (%u against the other deck), %u not, %u on the last run's rate, other deck dropped mid-run %u times, line's rate off after the landing %u times; "
            "%u samples dropped (preempted), %u landings counted by size alone, %u kept phases restored, %u landings during the lag work; %u far lines dropped (rate limit)",
            g_pages, g_pages4, g_jumps, g_nojump, g_refused, jp_far_jumps, jp_far_refused, jp_far_runs, jp_far_corr, jp_far_d2, jp_far_corr_skip, jp_far_kept, jp_far_d2drop, jp_far_lineoff,
            jp_far_drop, jp_far_unm, jp_far_rest, jp_far_relag, jp_flog_drop);
}

#ifdef XRR_JUMP_BENCH
/* Drive the actual sampler and module poll from the timing harness. */
__attribute__((visibility("default"))) void xrr_jump_bench_step(int poll)
{
    if (poll) jump_poll();
    else if (jp_far && jp_follows()) jp_follow_step();
}
#endif

static int jump_init(void)
{
    const uint32_t *w = (const uint32_t *)(uintptr_t)A_DJ_BEATJUMP;
    if (w[0] != DJBJ_W0 || w[1] != DJBJ_W1) {
        xrr_log("JUMP refused: DjEngineIF::playBeatJump not stock (0x%x 0x%x) -- no page 3", w[0], w[1]);
        return -1;
    }
    if (!xrr_dj()) { xrr_log("JUMP refused: no DjEngineIF -- no page 3"); return -1; }
    if (xrr_onkey_install() != 0) { xrr_log("JUMP refused: KeyManager::onKey not stock -- no page 3"); return -1; }
    jp_far = jp_far_check() ? 2 : 0;
    if (jp_far && jp_stock_path_check()) jp_far = 1;
    jp_phase_on = xrr_cfg_on("jump_phase", 1);
    g_remember = xrr_cfg_on("jump_remember", 1);
#ifndef XRR_JUMP_BENCH
    if (jp_far) {
        pthread_t th;
        pthread_attr_t at;
        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, 64 * 1024);
        if (pthread_create(&th, &at, jp_follow_thread, NULL) != 0) xrr_log("JUMP sampler thread failed (no JUMP_FAR_T lines, no phase correction)");
        else pthread_detach(th);
        pthread_attr_destroy(&at);
    }
#endif
    xrr_onkey_subscribe(jump_key);
    g_on = 1;
    xrr_log("JUMP ready: beat jump page 3 (-16 / +16 / -32 / +32) and page 4 (-64 / +64 / -128 / +128, %s) after page 2 on the BEAT JUMP button; readout %s; jump_phase %s; jump_remember %s",
            jp_far == 1 ? "stock path" : jp_far == 2 ? "direct jump" : "off", xrr_say_ok() ? "on the MODS menu plane" : "off (menu not running)", jp_phase_on ? "on" : "off",
            g_remember ? "on" : "off");
    return 0;
}

/* Off: a deck on page 3 or 4 is on the player's page 2 again (its page byte never moved), the LED is
 * stock, and presses we kept still keep their release. A far jump still landing is the engine's own; the
 * follower ends its run ("left page 4"), so it may stay a stall behind. */
static void jump_live(int on)
{
    g_off = !on;
    if (g_off) for (int d = 0; d < 2; d++) leave(d, "jump = off");
}

const xrr_module xrr_mod_jump = { "jump", 0, jump_init, jump_poll, 0, jump_live };
