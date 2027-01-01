/* fast_load.c -- ExtendRR: Decks 1 and 2 load songs with hot cues faster.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's reader of a deck pauses 1 ms before every piece of at most 512 frames, whatever the file type (rr108.h FL_CODE). With HOT CUE AUTO LOAD it
 * decodes about 5 s of the song for each saved hot cue before the deck counts as loaded: about 440 pauses for each. While a deck loads, and only then, we
 * leave out three of four of these pauses. Everything is decoded, kept and waited for as before.
 *
 * Settings: fast_load = on | off (default). Followed while the player runs, from the next pause on.
 * Threads:  fl_pause() on the two reader threads (processor 0, real time): no lock, no memory, no log, plain reads of the player's own bytes. The rest: poll.
 * State:    g_player / g_reader: written by the poll thread, reader last; the player never deletes these objects. Counters: one writer, the deck's reader.
 * Failure:  every word is checked before the first change. A word that differs: nothing is changed. Off from the start: not one word is changed.
 *           Switched off later: the four calls only pass on.
 * Limits:   FL_ONE_IN pieces between two pauses. The other deck plays and has less than FL_LOW frames ahead: every pause as the player has it.
 * Evidence: host test, and modes fast_load and fast_load_refused on the bench. Not yet run on a player; the gain is worked out, not measured.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"

#define FL_ONE_IN 4u                             /* one pause in so many stays: threads below the reader still get their turn */
#define FL_LOW    220500u                        /* 5 s at 44100 Hz; a deck that plays stands at about 17 s (rr108.h) */
#ifndef FL_BYTE                                  /* the host test has its own */
#define FL_BYTE(a) (*(volatile uint8_t *)(uintptr_t)(a))
#define FL_WORD(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define FL_STOCK(ts, rem) CALL(int (*)(const void *, void *), FL_SLEEP_FN)(ts, rem)
#endif

static volatile uint32_t g_player[2], g_reader[2];
static volatile int g_on;
static struct { volatile uint32_t pieces, left_out, held; } g_n[2], g_said[2];
static int g_ready, g_refused;

/* Reader threads. In place of nanosleep(ts, rem) at the four places; reader: the PcmReader that is about to read */
__attribute__((visibility("hidden"), used)) int fl_pause(const void *ts, void *rem, uint32_t reader)
{
    if (g_on && reader) {
        const int d = reader == __atomic_load_n(&g_reader[0], __ATOMIC_ACQUIRE) ? 0 : reader == __atomic_load_n(&g_reader[1], __ATOMIC_ACQUIRE) ? 1 : -1;
        const uint32_t p = d < 0 ? 0 : g_player[d], q = d < 0 ? 0 : g_player[!d];
        if (p && FL_BYTE(p + SS_PL_LOADING) && !FL_BYTE(p + SS_PL_LOADED)) {
            const uint32_t n = ++g_n[d].pieces;
            if (q && FL_BYTE(q + SS_PL_LOADED) && FL_BYTE(q + SS_PL_PLAY) && FL_WORD(g_reader[!d] + PCMR_AHEAD) < FL_LOW) g_n[d].held++;
            else if (n % FL_ONE_IN) { g_n[d].left_out++; return 0; }
        }
    }
    return FL_STOCK(ts, rem);
}
#ifdef __arm__
/* the caller has its PcmReader in r4 (FL_CODE: "mov r4, r0" at its start, "mov r0, r4" after each of the four calls) */
int fl_pause_thunk(void) __attribute__((visibility("hidden")));
__asm__(".text\n.arm\n.align 2\n.global fl_pause_thunk\n.hidden fl_pause_thunk\n.type fl_pause_thunk, %function\n"
        "fl_pause_thunk:\n  mov r2, r4\n  b fl_pause\n.size fl_pause_thunk, .-fl_pause_thunk\n");
#else
static int fl_pause_thunk(void) { return 0; }
#endif

/* ---- poll thread ---- */
static void find(void)
{
    uint32_t pe, v[2], p, vt, r;
    for (uint32_t d = 0; d < 2; d++) {
        if (g_reader[d]) continue;               /* never deleted */
        if (rrp_peek_word(PE_CELL, &pe) || !pe || rrp_peek(pe + PE_PLAYERS, v, sizeof v) || v[1] < v[0] || (v[1] - v[0]) / 4 <= d) return;
        if (rrp_peek_word(v[0] + 4 * d, &p) || !p || rrp_peek_word(p, &vt) || vt != PLE_VTBL) return;
        if (rrp_peek_word(p + PLAYER_PCMREADER, &r) || !r || rrp_peek_word(r, &vt) || vt != PCMR_VPTR) return;
        g_player[d] = p; __atomic_store_n(&g_reader[d], r, __ATOMIC_RELEASE);
    }
}
static int words(void)
{
    static const uint32_t C[][2] = { FL_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w = 0;
        if (!rrp_peek_word(C[i][0], &w) && w == C[i][1]) continue;
        xrr_log("FASTLOAD_REFUSED 0x%x holds %08x, expected %08x", (unsigned)C[i][0], (unsigned)w, (unsigned)C[i][1]);
        return 0;
    }
    return 1;
}
static int hooks(void)                           /* each one alone passes on until g_on says otherwise */
{
    static const uint32_t AT[] = { FL_SITES };
    for (unsigned i = 0; i < sizeof AT / sizeof *AT; i++) if (xrr_call_hook_plain(AT[i], FL_SLEEP_FN, (void *)fl_pause_thunk)) return 0;
    return 1;
}
static void tell(void)                           /* one line for each load, once it is over */
{
    for (int d = 0; d < 2; d++) {
        const uint32_t n = g_n[d].pieces;
        if (n == g_said[d].pieces || !g_player[d] || FL_BYTE(g_player[d] + SS_PL_LOADING)) continue;
        xrr_log("FASTLOAD deck %d: %u pieces while it loaded, %u pauses left out, %u kept for the other deck", d + 1, (unsigned)(n - g_said[d].pieces),
                (unsigned)(g_n[d].left_out - g_said[d].left_out), (unsigned)(g_n[d].held - g_said[d].held));
        g_said[d].pieces = n; g_said[d].left_out = g_n[d].left_out; g_said[d].held = g_n[d].held;
    }
}
static int fast_load_init(void) { return words() ? 0 : -1; }
static void fast_load_poll(void)
{
    const int on = xrr_mods_on() && xrr_cfg_on("fast_load", 0);
    if (on && !g_ready && !g_refused) {
        if (hooks()) { g_ready = 1; xrr_log("FASTLOAD ready"); } else { g_refused = 1; xrr_log("FASTLOAD_REFUSED a call is not the known one"); }
    }
    if (g_ready && on) find();
    if (g_ready && on != g_on) { g_on = on; xrr_log("FASTLOAD %s", on ? "on: one pause in 4 while a deck loads" : "off: every pause as the player has it"); }
    if (g_ready) tell();
}
static void fast_load_live(int on) { (void)on; fast_load_poll(); }

const xrr_module xrr_mod_fast_load = { .name = "fast_load", .init = fast_load_init, .poll = fast_load_poll, .dynamic = 1, .live = fast_load_live };
