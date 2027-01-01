/* stemctl.h -- ExtendRR: the stems controls (build d30 step 6).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Press BEAT LOOP on a deck with a live stems bank. Both decks with stems get their switches
 * and the STEMS page opens. Another press selects the player's BEAT LOOP on that side.
 * Pads: 1 vocal, 2 harmonics, 3 drums, 4 bypass (full mix; the mutes are kept).
 * As on the FX page (beatx/fx_taps.h) a part goes on or off at the press. Held and TURN: its level
 * (sct_turn); one that this press switched off is back with the first step. SHIFT + pad: only this part; again: all of them, at full level.
 * Any pad-mode key (HOT CUE, BEAT LOOP, BEAT JUMP, SLIP LOOP) or a track load leaves stems mode;
 * the key itself goes to the player. Mutes and levels stay until changed or a track load.
 * LEDs (ui::Player::checkLedStat, after stock): in stems mode the pads chase 1-2-3-4 and blink
 * twice on entry, then pads 1-3 lit green = that stem plays, amber and flashing = it is set off and
 * still heard, for the timing is not checked yet; pad 4 lit = nothing is off or turned down, blinking =
 * bypass on; BEAT LOOP lit, the other pad-mode LEDs off. BEAT LOOP beats like a heart (on, off, on,
 * pause; step 7) in or out of stems mode while a stem is muted or turned down, bypass is off and the
 * track's bank is live.
 */
#ifndef XRR_STEMCTL_H
#define XRR_STEMCTL_H
#include <stdint.h>
#include "../../core/xrr.h"
#include "../../ask/busy.h"          /* sct_state: for the others too */

#define SCT_HOLD_MS   500        /* hold for the song list when the deck has no stems */

/* patch entry for the stems module's patch group (ui::Player::checkLedStat) */
xrr_patch sct_led_patch(void);
/* init before the hooks: makes the control thread, which only waits. 0 = ok */
int  sct_init(void);
/* ok 1 (hooks in): key subscriber on, the control thread runs; 0 (refused): the thread ends */
void sct_start(int ok);
/* a thread made before the hooks waits here for *go: 1 = run (returns 1), -1 = end (returns 0) */
int  sct_wait_go(const volatile int *go);
/* stems worker: a bank is live on deck d (1) or gone (0) */
void sct_bank(int d, int live);
/* poll thread: a new track on deck d (mutes reset, stems mode left) */
void sct_load(int d);
/* poll thread: the same reset when deck d's track leaves (d30 step 7: unloaded, stick pulled, or
 * a new load starting); what = the reason for the log */
void sct_reset(int d, const char *what);
/* poll thread: stems = off (1) / on (0) while running: the full mix, stems mode left, BEAT LOOP stock */
void sct_pause(int off);
/* the test setting stems_mute (bit 0 vocal, 1 drums, 2 harmonics) */
void sct_set_muted(int d, unsigned muted, const char *why);
/* poll thread: one-off log lines (players found / refused) */
void sct_poll(void);

/* d35: 1 = the stems controls own this key on deck d (0/1) now: stems mode is on, or the key is a
 * press they kept. The beat jump bank 3 module leaves such keys alone, whatever the order. */
int  sct_busy(int d, unsigned id);
/* deckc runs its claim before stems' subscriber: while a physical side is lent,
 * these calls own the extra deck's stems press and keep its release. */
int  sct_extra_key(int x, unsigned id, unsigned ch, unsigned op, int shifted) __attribute__((weak));
void sct_extra_led(void *player, void *ls, unsigned ch) __attribute__((weak));

/* ---- for the STEMS page (stempage.c) ---- */
enum { SCP_VOICE, SCP_MELODY, SCP_DRUMS, SCP_PARTS };     /* the parts in the order of the pads */
/* what there is for the song of a deck. The worker and the poll thread say it, any thread asks */
enum { SCW_NO_SONG, SCW_LOOKING, SCW_NONE, SCW_REFUSED, SCW_GONE, SCW_THERE };       /* GONE: its stick is out; THERE: they can be set, and are heard once the timing is checked */
void sct_why(int d, int why);
int  sct_why_now(int d);
int  sct_heard(int d);                    /* 1 = the timing is checked: what is set is what sounds */
struct sct_part { int off, level; };      /* level: percent, also of one that is off */
void sct_part(int d, int p, struct sct_part *o);
int  sct_all_on(int d);                   /* nothing is off or turned down */
int  sct_held(int d);                     /* 1 + the part whose pad is held, 0 = none */
/* key thread: the knob while a pad is held, 5 percent a step. At 0 the part is off, and comes back at 100. 1 = there was one */
int  sct_turn(int d, int by);
/* only these parts, a bit for each SCP_, at full level; again: all of them */
void sct_only(int d, unsigned parts, const char *why);
int  sct_plays_only(int d);               /* the parts that play, where others are off; 0 = all, or the full mix */
void sct_drums(int d, int on, const char *why);
void sct_leave(int d, const char *why);   /* the pads are the player's again; what is off stays off */
void sct_wake(void);                      /* the control thread looks now (stp_tick) */

/* d36: set one LED record of deck ch on a ui::Player LedStat (state 0 off, 1 on, 2 blink with period ms;
 * rgb 1 = white pads, 0xRRGGBB = that colour); made as stock makes it, left alone when rbp forces it. */
void sct_led(void *ls, unsigned id, unsigned ch, int state, int period, int rgb);
/* d36: run fn(player, ls) after stock on every ui::Player LED refresh, through the stems module's own
 * hook on that slot. 0 = chained; -1 = the stems hook is not in (the caller may patch the slot itself). */
int  sct_led_chain(void (*fn)(void *player, void *ls));

#endif
