/* lizard.c -- INSTANT SAMPLE of ExtendRR: SHIFT + INFO plays one short recording over the music.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings: instant_sample = off (default) / on (until 25 December 2026: lizard, xrr_core.c still takes that). The menu switches it while the player runs.
 *
 * The recording is not part of ExtendRR: sample1.wav or .mp3 beside ExtendRR.txt on the stick (sample.wav or .mp3, if it is there, comes first); 44.1 or 48 kHz; of a longer one the first 10 s. A plain 16 bit WAV is taken as it is, all else goes through the decoder of the extra
 * decks (lizard_decode.c). It is read once, at power-on, into memory that then stays. Without a good one nothing in the player is changed, no key is
 * looked at, and the row in the menu is grey and says what is missing.
 *
 * SHIFT + INFO: to the player INFO is INFO, with SHIFT or without (CODE: IKeyInput::isShifted 0x262bcc says yes only for a key of
 * deck 1 or 2). In ExtendRR it was INFO for the player at once, without waiting whether it becomes a hold. With the button on, it is the button's; a
 * tap and a hold of INFO alone stay as they are. Not in RR Arcade, and not while a computer has the keys.
 *
 * Each press: the recording from its start, within one block (1.5 ms); while it sounds, it fades out in 3 ms and starts again. It goes in at the
 * master, before the MASTER knob (src/core/xrr_master.c). Threads: the key thread counts presses, the sound thread answers them
 * (lizard_voice.h), the poll thread switches and writes the log.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../platform/media.h"
#include "../../ask/savelog.h"
#include "lizard.h"
#include "lizard_decode.h"
#include "lizard_wav.h"
#include "../../ask/busy.h"

XRR_MAY_LACK(xrr_arcade_on);             /* a game is open: all keys are its own */

enum { NO_FILE, BAD_FILE, NOT_HERE, READY };
static int g_file;                             /* written once, at power-on, before anybody asks */
static int g_on;                                            /* these two: from several threads, so always by __atomic_ */
static uint32_t g_presses;
static struct liz_voice g_v;                                /* the sound thread's, once the hook has it */

/* ---- sound thread ---- */
static void mix(float *lr, int n)
{
    if (liz_run(&g_v, lr, n, __atomic_load_n(&g_presses, __ATOMIC_SEQ_CST), xrr_lizard_on())) return;
    xrr_master_run(XRR_MASTER_LIZARD, 0);                   /* silent: from the next block on this is not called */
    if (__atomic_load_n(&g_presses, __ATOMIC_SEQ_CST) != g_v.seen) xrr_master_run(XRR_MASTER_LIZARD, 1);      /* a press came between the two */
}

/* ---- key thread ---- */
static int liz_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own;
    (void)b;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    if (id != RRP_KEY_INFO) return 0;
    int take = op == RRP_OP_DOWN && xrr_lizard_on() && (shift[1] || shift[2]) && !(xrr_arcade_on && xrr_arcade_on()) && rrp_computer_mode() != 1;
    if (take) { __atomic_fetch_add(&g_presses, 1, __ATOMIC_SEQ_CST); xrr_master_run(XRR_MASTER_LIZARD, 1); }
    return rrp_press(&own, op, take);
}

/* ---- power-on ---- */
static int read_file(void)
{
    static const char *const NAME[] = {
        "sample.wav", "sample.mp3", "sample1.wav", "sample1.mp3" };
    char stick[320];
    struct liz_at at = { 0, 0, 0 };
    uint8_t *f = malloc(LIZ_FILE); long n = -2; unsigned i = 0;
    if (!f) { xrr_log("INSTANT_SAMPLE no memory for a sound"); return NOT_HERE; }
    while (i < sizeof NAME / sizeof *NAME && (n = savelog_read(NAME[i], f, LIZ_FILE, stick, sizeof stick)) == -2) i++;
    if (n == -1) xrr_log("INSTANT_SAMPLE no stick with ExtendRR.txt under %s", rrp_media_root());
    if (n == -2) xrr_log("INSTANT_SAMPLE no sample1.wav or sample1.mp3 in %s", stick);
    if (n == -1 || n == -2) { free(f); return NO_FILE; }
    const char *bad = n < 0 ? "it cannot be read" : liz_wav(f, (uint32_t)n, &at);
    int16_t *pcm = NULL;
    if (!bad) {
        memmove(f, f + at.from, at.frames * 2 * (uint32_t)at.ch);
        pcm = realloc(f, at.frames * 2 * (uint32_t)at.ch);
        if (!pcm) pcm = (int16_t *)(void *)f;
    } else if (n > 0) { pcm = liz_decode(f, (uint32_t)n, &at.frames, &bad); at.ch = 2; free(f); }
    else free(f);
    if (!pcm) { xrr_log("INSTANT_SAMPLE %s is not used: %s", NAME[i], bad); return BAD_FILE; }
    liz_begin(&g_v, pcm, at.frames, at.ch);
    xrr_log("INSTANT_SAMPLE %s: %u ms, %s, %u KB", NAME[i], (unsigned)(at.frames * 10 / 441), at.ch == 1 ? "mono" : "stereo", (unsigned)(at.frames * 2 * (uint32_t)at.ch / 1024));
    return READY;
}
static void liz_live(int on) { __atomic_store_n(&g_on, on && g_file == READY, __ATOMIC_RELAXED); }
static int liz_init(void)
{
    g_file = read_file();
    if (g_file == NO_FILE || g_file == BAD_FILE) return 0;
    if (g_file == READY && !xrr_onkey_install() && !xrr_master_install() && !xrr_master_set_mix(XRR_MASTER_LIZARD, mix) && !xrr_onkey_claim(liz_key)) { liz_live(xrr_cfg_on("instant_sample", 0) && xrr_mods_on()); return 0; }
    g_file = NOT_HERE;
    xrr_log("INSTANT_SAMPLE_REFUSED no way to its key or into the sound");
    return -1;
}
static void liz_poll(void)
{
    static uint32_t said;
    uint32_t n = __atomic_load_n(&g_presses, __ATOMIC_RELAXED);
    if (n != said && !xrr_master_runs(XRR_MASTER_LIZARD)) { said = n;                     /* one line for a burst of presses */
        xrr_log("INSTANT_SAMPLE pressed %u times so far", (unsigned)n); }
}

/* ---- the menu and VJ View ---- */
int xrr_lizard_ready(void) { return g_file == READY; }
int xrr_lizard_on(void) { return __atomic_load_n(&g_on, __ATOMIC_RELAXED); }
int xrr_lizard_sounds(void) { return g_file == READY && xrr_master_runs(XRR_MASTER_LIZARD); }
const char *xrr_lizard_help(void)
{
    return g_file == NO_FILE ? "Copy sample1.wav or sample1.mp3 next to ExtendRR.txt" : g_file == BAD_FILE ? "This sound file cannot play. Use WAV or MP3 with 44.1 or 48 kHz" : NULL;
}

const xrr_module xrr_mod_lizard = { .name = "instant_sample", .init = liz_init, .poll = liz_poll, .dynamic = 1, .live = liz_live };
