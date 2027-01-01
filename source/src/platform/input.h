/* input.h -- ExtendRR platform: the RR's keys as the central key stream
 * (uif::IKeyManager::onKey, core xrr_onkey_subscribe) reports them.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Key ids and ops from the d04/d05 key map (hardware), the d18c finding on
 * held keys, and the press-ownership rule the MODS menu has used since d06.
 * Device differences stay in tables like this one: the XZ shell
 * port (d20) maps these ids to its own key events.
 */
#ifndef RRP_INPUT_H
#define RRP_INPUT_H
#include <stdint.h>

/* ---- ops ---- */
#define RRP_OP_DOWN    0u
#define RRP_OP_HOLD    1u    /* sent by the player only for a press it saw: a press we keep gets
                                no HOLD, so a hold on a kept key needs our own timer (d18c) */
#define RRP_OP_UP      2u
#define RRP_OP_CANCEL  3u
#define RRP_OP_TURN    4u    /* browse knob: signed delta (int32) at byte 12 of the key data */

/* ---- key ids (XDJ-RR firmware 1.08) ---- */
#define RRP_KEY_PLAY       0x4101u
#define RRP_KEY_CUE        0x4102u
#define RRP_KEY_SHIFT      0x4103u   /* ch 1/2: the two SHIFT buttons */
#define RRP_KEY_VINYL      0x4104u   /* ch 1/2: VINYL (d24 step 6 logs it with SHIFT) */
#define RRP_KEY_CUEDELETE  0x4124u   /* ch 1/2: DELETE (memory cue), Player event 36 (d25 slip probe logs it) */
#define RRP_KEY_CUEMEMORY  0x4125u   /* ch 1/2: MEMORY, Player event 33 (d25 slip probe logs it) */
#define RRP_KEY_AUXLV      0x4408u   /* ch 0: AUX level knob, absolute (op 5), 10-bit at byte 12 */
#define RRP_KEY_LVDEPTH    0x448eu   /* ch 0: Beat FX LEVEL/DEPTH knob, absolute (op 5) */
#define RRP_KEY_FXON       0x448bu   /* ch 0: Beat FX ON/OFF */
#define RRP_KEY_BEATL      0x4491u   /* ch 0: BEAT < and > */
#define RRP_KEY_BEATR      0x4492u
#define RRP_KEY_CFX_FIRST  0x50a3u   /* COLOR FX: FILTER, PITCH, DUB ECHO, NOISE. Each press comes twice, for ch 1 and ch 2 */
#define RRP_KEY_CFX_LAST   0x50a6u
#define RRP_KEY_HOTCUE     0x4112u   /* ch 1/2: pad-mode keys HOT CUE, BEAT LOOP, BEAT JUMP, SLIP LOOP (d30 step 1) */
#define RRP_KEY_BEATLOOP   0x4113u
#define RRP_KEY_BEATJUMP   0x4114u
#define RRP_KEY_SLIPLOOP   0x4115u
#define RRP_KEY_PAD1       0x4117u   /* ch 1/2: the four performance pads 0x4117-0x411a */
#define RRP_KEY_PAD4       0x411au
#define RRP_KEY_JOG        0x4305u   /* ch 1/2: jog turn, op 4, running pulse counter (int32) at byte 20 (d28; a step = new - last) */
#define RRP_KEY_JOGTOUCH   0x4306u   /* ch 1/2: jog top touch, op 0 touch / 2 release (d28) */
#define RRP_KEY_KNOB       0x4206u   /* browse knob: TURN, DOWN/UP = push */
#define RRP_KEY_BACK       0x4207u
#define RRP_KEY_TAGTRACK   0x420bu   /* TAG TRACK, beside the browse knob */
#define RRP_KEY_DECKSELECT 0x420eu   /* ch 0: DECK 1/2, beside the browse knob (CODE; not seen in a log yet) */
#define RRP_KEY_LOAD       0x4310u   /* ch 1 = LOAD 1, ch 2 = LOAD 2 */
#define RRP_KEY_SRC_FIRST  0x0201u   /* MIDI ("Media PC"), rekordbox ("Media RB"), USB1, USB2: ui::KeyInput::keyCodeAsText 0x2f1a30 */
#define RRP_KEY_SRC_LAST   0x0204u
#define RRP_KEY_REKORDBOX  0x0202u   /* HW: its list came as source 5 (test15). Acts on the press, a hold and SHIFT change nothing (CODE) */
#define RRP_KEY_USB1       0x0203u
#define RRP_KEY_USB2       0x0204u
#define RRP_KEY_INFO       0x0205u   /* top row */
#define RRP_KEY_BROWSE     0x0208u   /* top row */
#define RRP_KEY_TAGLIST    0x0209u   /* top row */
#define RRP_KEY_MENU       0x020au   /* top row */
#define RRP_KEY_USBSTOP    0x8002u   /* USB1/2 STOP */

/* The rest of the unit (telemetry, 2026-12-23). CODE: the player's own name for the number, from
 * ui::PcControlKeyData::keyCode2Text 0x2f82e4. Read from a handler: from uif::MixerSkeleton::onKeyEvent 0x2b881c and
 * what it calls. Since then all but four have been *seen* on a unit: MIC switch, Beat FX QUANTIZE, TIME MODE and rekordbox have
 * not (100 logs, December 2026). HARDWARE.md has the whole map, with how often each was seen; the repository check compares the two.
 * "SHIFT: same" = the player's handler never asks whether SHIFT is held (all 203 functions that take a key were
 * searched for it; in rekordbox and MIDI mode every key goes to the computer together with SHIFT instead). */
#define RRP_OP_ANALOG      5u        /* a knob or fader: where it stands, 0..1023 at byte 12 (hardware for AUX and LEVEL/DEPTH), and
                                        0..1 as a float at byte 16 (CODE) */
#define RRP_KEY_PLAY       0x4101u   /* ch 1/2: PLAY/PAUSE. CODE. SHIFT: same */
#define RRP_KEY_CUE        0x4102u   /* ch 1/2: CUE. CODE. SHIFT: same */
#define RRP_KEY_TEMPORANGE 0x4107u   /* ch 1/2: TEMPO RANGE. CODE. SHIFT: same */
#define RRP_KEY_MASTERTEMPO 0x4108u  /* ch 1/2: MASTER TEMPO. CODE. SHIFT: same */
#define RRP_KEY_TEMPO      0x4109u   /* ch 1/2: the tempo slider, op 5. CODE. SHIFT: same */
#define RRP_KEY_SYNC       0x410au   /* ch 1/2: SYNC, acts when a short press is let go; long (1 s) does nothing. CODE. SHIFT: same */
#define RRP_KEY_LOOPIN     0x410du   /* ch 1/2: LOOP IN, long after 0.7 s. CODE. SHIFT: same */
#define RRP_KEY_LOOPOUT    0x410eu   /* ch 1/2: LOOP OUT. CODE. SHIFT: same */
#define RRP_KEY_RELOOP     0x410fu   /* ch 1/2: RELOOP/EXIT, acts on the press. CODE. SHIFT: same */
#define RRP_KEY_MASTER     0x4111u   /* ch 1/2: MASTER (sync), acts on the press. CODE. SHIFT: same */
#define RRP_KEY_SEARCHFWD  0x411fu   /* ch 1/2: SEARCH >>, long after 0.33 s, acts on press, long and release. CODE. SHIFT: same */
#define RRP_KEY_SEARCHREV  0x4120u   /* ch 1/2: SEARCH << */
#define RRP_KEY_TAGTRACK   0x420bu   /* ch 0: TAG TRACK, long after 0.33 s. CODE. SHIFT: same */
#define RRP_KEY_DECKSELECT 0x420eu   /* ch 0: DECK SELECT. CODE. SHIFT: the player has a use of its own */
#define RRP_KEY_TRACKFWD   0x4211u   /* ch 1/2: TRACK SEARCH >|. CODE. SHIFT: same */
#define RRP_KEY_TRACKREV   0x4212u   /* ch 1/2: TRACK SEARCH |<. CODE. SHIFT: same */
#define RRP_KEY_TIMEMODE   0x430bu   /* ch 1/2: TIME MODE / AUTO CUE, long after 1 s. CODE. SHIFT: the player has a use of its own */
#define RRP_KEY_QUANTIZE   0xc30cu   /* ch 0: QUANTIZE, with the top bit. HW (telemetry of test10), and in the factory key test's list. SHIFT: the player has a use of its own */
#define RRP_KEY_CALLNEXT   0x4322u   /* ch 1/2: CUE/LOOP CALL >. HW (telemetry of test10, both decks). SHIFT: same, CODE */
#define RRP_KEY_CALLPREV   0x4323u   /* ch 1/2: CUE/LOOP CALL <. HW. SHIFT: same, CODE */
/* the mixer; ch 0 unless it says 1/2. SHIFT: same for all of them */
#define RRP_KEY_HPMIX      0x4402u   /* headphone MIX, op 5. CODE */
#define RRP_KEY_HPLEVEL    0x4403u   /* headphone LEVEL, op 5. CODE */
#define RRP_KEY_MASTERLV   0x4405u   /* MASTER LEVEL, op 5. CODE */
#define RRP_KEY_AUXSW      0x4407u   /* AUX switch, op 5: 0 off, 1 on, 2 on and + 6 dB. HW (logs of test11: the player's own switch follows it at once) */
#define RRP_KEY_BFXON      0x448bu   /* Beat FX ON/OFF. CODE */
#define RRP_KEY_BFXTYPE    0x448fu   /* Beat FX select switch. CODE */
#define RRP_KEY_BFXCH      0x4490u   /* Beat FX channel switch. CODE */
#define RRP_KEY_BEATPREV   0x4491u   /* BEAT <. CODE */
#define RRP_KEY_BEATNEXT   0x4492u   /* BEAT >. CODE */
#define RRP_KEY_TRIM       0x5018u   /* ch 1/2: TRIM, op 5. CODE */
#define RRP_KEY_EQHI       0x5019u   /* ch 1/2: EQ HI, op 5. CODE */
#define RRP_KEY_EQMID      0x501au   /* ch 1/2: EQ MID, op 5. CODE */
#define RRP_KEY_EQLOW      0x501bu   /* ch 1/2: EQ LOW, op 5. CODE */
#define RRP_KEY_CHFADER    0x501du   /* ch 1/2: channel fader, op 5. CODE */
#define RRP_KEY_HPCUE      0x5020u   /* headphone CUE, ch 1/2. HW (session files of test 10 and 11: down and up, both channels) */
#define RRP_KEY_COLOR      0x509cu   /* ch 1/2: COLOR, op 5. CODE */
#define RRP_KEY_CFXFILTER  0x50a3u   /* Color FX buttons: FILTER, PITCH, DUB ECHO, NOISE 0x50a3-0x50a6. CODE */
#define RRP_KEY_CFXNOISE   0x50a6u
#define RRP_KEY_CROSSFADER 0x6016u   /* cross fader, op 5. CODE */
#define RRP_KEY_XFCURVE    0x6017u   /* fader curve switch. CODE */
#define RRP_KEY_REC        0x0401u   /* REC. Read from a handler */
#define RRP_KEY_TRACKMARK  0x0409u   /* TRACK MARK. Read from a handler */
#define RRP_KEY_BFXQUANT   0x048cu   /* Beat FX QUANTIZE. Read from a handler */
#define RRP_KEY_MICSW      0x0813u   /* MIC switch. Read from a handler */
#define RRP_KEY_MICHI      0x0814u   /* MIC EQ HI, op 5. Read from a handler */
#define RRP_KEY_MICLOW     0x0815u   /* MIC EQ LOW, op 5. Read from a handler */

/* Keys that take the screen away from an overlay (d06 "ways out").
 * 1 LOAD, 2 source button, 3 USB STOP, 4 top-row button, 0 none. */
static inline int rrp_close_key(unsigned id)
{
    if (id == RRP_KEY_LOAD) return 1;
    if (id >= RRP_KEY_SRC_FIRST && id <= RRP_KEY_SRC_LAST) return 2;
    if (id == RRP_KEY_USBSTOP) return 3;
    if (id == RRP_KEY_INFO || id == RRP_KEY_BROWSE || id == RRP_KEY_TAGLIST || id == RRP_KEY_MENU) return 4;
    return 0;
}

/* Press ownership: whose a press is, is decided when it goes down; the owner
 * keeps it until release, even if the overlay closes in between. Returns
 * whether this event belongs to the owner (take = owner on DOWN). */
static inline int rrp_press(volatile int *owned, unsigned op, int take)
{
    if (op == RRP_OP_DOWN) *owned = take;
    int mine = *owned;
    if (op == RRP_OP_UP || op == RRP_OP_CANCEL) *owned = 0;
    return mine;
}

/* SHIFT state per channel (1, 2), from the key thread */
static inline void rrp_shift_track(volatile int *shift3, unsigned ch, unsigned op)
{
    if (ch < 3) shift3[ch] = op == RRP_OP_DOWN || op == RRP_OP_HOLD;
}

/* Single producer (key thread) / single consumer (UI thread) event queue. */
#define RRP_EVQ 64
typedef struct {
    volatile uint8_t t[RRP_EVQ];
    volatile int8_t  d[RRP_EVQ];
    volatile unsigned w, r;
} rrp_evq;
static inline void rrp_ev_push(rrp_evq *q, int t, int d)
{
    unsigned w = q->w;
    if (w - __atomic_load_n(&q->r, __ATOMIC_ACQUIRE) >= RRP_EVQ) return;    /* full: drop */
    q->t[w % RRP_EVQ] = (uint8_t)t; q->d[w % RRP_EVQ] = (int8_t)d;
    __atomic_store_n(&q->w, w + 1, __ATOMIC_RELEASE);
}
static inline int rrp_ev_pending(rrp_evq *q)
{
    return q->r != __atomic_load_n(&q->w, __ATOMIC_ACQUIRE);
}
static inline int rrp_ev_pop(rrp_evq *q, int *t, int *d)
{
    unsigned r = q->r;
    if (r == __atomic_load_n(&q->w, __ATOMIC_ACQUIRE)) return 0;
    *t = q->t[r % RRP_EVQ]; *d = q->d[r % RRP_EVQ];
    __atomic_store_n(&q->r, r + 1, __ATOMIC_RELEASE);
    return 1;
}

#endif
