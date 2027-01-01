/* xd_stems.c -- ExtendRR: the extra-deck playback-reader adapter for opt-in stems.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Only xd_hop_read and its song pieces come here. xd_dec_read44, landing fills,
 * xd_first_sound and the stock PcmReader are untouched: AUTO CUE and decoding
 * always see the full song. Work-ahead and Master Tempo get separate reader
 * identities while xd_hop's line lock excludes the other caller. A short read
 * uses one bounded call. A longer read is backed up once and split: any missing
 * page restores its complete source PCM, never a mixed prefix followed by stock.
 * The provider is weak and lock-free: no allocation, I/O, syscall or logging.
 */
#include "xd_int.h"
#include "../stems/stemmix.h"
#include "../stems/stmdeck.h"

XRR_MAY_LACK(xrr_stems4_read);
XRR_MAY_LACK(xrr_stems4_read_long);

enum { STM_BACKUP_FRAMES = 16384 };
static _Thread_local struct xd_deck *g_stm_line;
static _Thread_local int g_stm_slot;

int xd_stems_reader(int x) { return x >= 0 && x < XD_MAX && g_stm_line == &xd_deck[x] ? g_stm_slot : 0; }

void xd_stems_begin(struct xd_deck *k)
{
    g_stm_line = k;
    /* ahead_thread and the Master Tempo worker alternate. Do not infer the
     * caller from a field set by an earlier read: the slot belongs to this
     * thread, and the plain read may drop the line lock before processing. */
    g_stm_slot = !pthread_equal(pthread_self(), k->t.owner) ? 2 : 1;
}
void xd_stems_end(void) { g_stm_line = NULL; }

static void process(struct xd_deck *k, int32_t from, const float *source, xd_f2 *out, int n)
{
    const int x = (int)(k - xd_deck);
    if (g_stm_line != k || !xrr_stems4_read || from < 0 || !out || n <= 0) return;
    if (n <= (int)SMX_MAXN) { xrr_stems4_read(x, from, &out->l, (uint32_t)n); return; }
    if (source && n <= STM_BACKUP_FRAMES && xrr_stems4_read_long) xrr_stems4_read_long(x, from, source, &out->l, (uint32_t)n);
}

/* A piece already assembled by xd_hop.c: window or predecoded landing.
 * The deck's line lock protects this scratch from the other reader. A long
 * provider call keeps its own source while it transforms the output. */
void xd_stems_segment(struct xd_deck *k, int32_t from, xd_f2 *out, int n)
{
    static _Thread_local int which;
    which ^= 1;
    xd_f2 *source = k->h.stm_source[which];
    if (n > (int)SMX_MAXN) {
        if (n > STM_BACKUP_FRAMES || !out) return;
        memcpy(source, out, (size_t)n * sizeof *out);
    }
    process(k, from, source, out, n);
}

/* The ordinary line, after its validated nonblocking window read. */
int xd_stems_plain(struct xd_deck *k, int32_t from, xd_f2 *out, int n)
{
    xd_f2 *source = k->h.stm_source[0];          /* Master Tempo's rig: 8,000 + 16 * 64 * 2 + 1 = 10,049; bounded below */
    int rc = xd_win_read(k, from, out, n);
    if (rc > 0 && from >= 0 && out) {
        if (n > (int)SMX_MAXN) {
            if (n <= STM_BACKUP_FRAMES) memcpy(source, out, (size_t)n * sizeof *out);
            else { xd_stems_end(); return rc; }       /* no unbounded scratch: fail closed, whole block */
        }
        process(k, from, n > (int)SMX_MAXN ? source : NULL, out, n);
    }
    xd_stems_end();
    return rc;
}
