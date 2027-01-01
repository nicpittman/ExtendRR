/* wave_quick.c -- ExtendRR: the player's own waveform without its lock (wave_quick = on | off, default on).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For every column of its scrolling waveforms the player says "no task change now" and takes it back: one mutex for the whole program,
 * and its own thread's priority up and down again, six system calls. With two songs that is 128,000 a second. All it does in
 * between is to read one aligned word, which nobody can see half written; what it reads after that has no lock (rr108.h, WQ_SITE). So with
 * this setting one instruction gives the answer "I have it already". The picture is the same, pixel for pixel.
 *
 * Only for the columns the player draws itself: Waveform on STOCK, and songs without a 3-band analysis. The word is changed by the
 * screen task alone, before a column, when it cannot be in that function: another core may not find it changed under its feet.
 * It needs our hook on that function (wave = on). Menu: Tools, "Quick waveform". All mods off: the word is the player's again.
 */
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../../platform/peek.h"
#include "wave_quick.h"

volatile int wave_quick_want, wave_quick_have;
static int g_known;                              /* the words are the player's: 1, others: -1, not looked at yet: 0 */

void wave_quick_apply(void)
{
    volatile uint32_t *t = (volatile uint32_t *)(uintptr_t)WQ_SITE;
    int on = wave_quick_want;
    uintptr_t page = WQ_SITE & ~0xfffu;
    wave_quick_have = on;                        /* also if it fails: once, not for every column */
    xrr_code_lock();
    const int bad = mprotect((void *)page, 4096, PROT_READ | PROT_WRITE | PROT_EXEC) ? errno : 0;
    if (!bad) {
        xrr_code_note(WQ_SITE, "waveform");
        __atomic_store_n(t, on ? WQ_QUICK : WQ_STOCK, __ATOMIC_SEQ_CST);
        __builtin___clear_cache((char *)t, (char *)(t + 1));
        mprotect((void *)page, 4096, PROT_READ | PROT_EXEC);
    }
    xrr_code_unlock();
    if (bad) { xrr_log("WAVE_QUICK mprotect errno=%d: not changed", bad); return; }
    xrr_log("WAVE_QUICK %s: 0x%x holds %08x", on ? "on" : "off", WQ_SITE, (unsigned)*t);
}
static int known(void)
{
    static const uint32_t W[][2] = WQ_WORDS;
    uint32_t w = 0;
    if (g_known) return g_known;
    g_known = 1;
    if (rrp_peek_word(WQ_SITE, &w) || w != WQ_STOCK) g_known = -1;
    for (unsigned i = 0; i < sizeof W / sizeof *W && g_known > 0; i++) if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) g_known = -1;
    if (g_known < 0) xrr_log("WAVE_QUICK_REFUSED the code round 0x%x is not the player's known one (%08x): its waveform stays as it is", WQ_SITE, (unsigned)w);
    return g_known;
}
void wave_quick_poll(void)
{
    int on = xrr_mods_on() && xrr_cfg_on("wave_quick", 1);
    wave_quick_want = on && known() > 0;
}
