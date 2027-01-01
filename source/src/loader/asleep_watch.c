/* asleep_watch.c -- ExtendRR asleep, the part inside the player: it waits for both SHIFT keys, says so once, and is gone.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It becomes extendrr_asleep.so, which rbp_inject brings into the running player. It changes ONE place there, in RAM: the slot that every
 * key goes through, and only when that holds the player's own value. Every key goes on to the player as it came. At the gesture
 * (asleep_keys.h) it first puts the player's value back, then writes one byte for the program that waits outside (asleep.c), and from then
 * on the player runs as if it had never been there: ExtendRR takes the same slot, and only from the player's own value.
 *
 * It has no thread, starts no program, writes no log, opens no file after the start, and takes nothing from a C library, so there is nothing
 * the player has to look up. What the key thread does besides counting: nothing on most keys; the clock, on a SHIFT and while both are held; and once, at the
 * gesture, some small reads, two mprotect() and one write into a pipe that never waits.
 *
 * Why the pipe is open for reading here too: with nobody left at the other end a write would send SIGPIPE, and that ends a program that
 * does not expect it, here the player in the middle of a set. With a reader of its own in the same program that cannot happen. */
#include "../abi/rr108.h"
#include "bare/svc.h"
#include "asleep_keys.h"

#ifndef ASLEEP_FIFO
#define ASLEEP_FIFO "/dev/shm/extendrr/asleep.fifo"
#endif
#define RD_WR_NOWAIT 0x80802                     /* O_RDWR | O_NONBLOCK | O_CLOEXEC, as this kernel has them */
#define WR_NOWAIT    0x80801
#define PAGE(a) ((a) & ~(uint32_t)0xfff)

typedef int (*onkey_fn)(void *km, void *key);
static struct asleep_keys g_keys;                /* the key thread's */
static int g_fifo = -1, g_look[2] = { -1, -1 };
static unsigned g_gone;

static uint32_t now_ms(void) { int32_t t[2] = { 0, 0 }; svc4(NR_clock_gettime, 1 /* CLOCK_MONOTONIC */, (long)t, 0, 0); return (uint32_t)t[0] * 1000u + (uint32_t)t[1] / 1000000u; }

/* A word of the player's memory, by way of a pipe: an address that is not there is an answer of the kernel, not a crash */
static int look(uint32_t at, uint32_t *w)
{
    if (at < 0x1000 || svc4(NR_write, g_look[1], (long)at, 4, 0) != 4) return -1;
    return svc4(NR_read, g_look[0], (long)w, 4, 0) == 4 ? 0 : -1;
}
/* Has a computer the player now (rekordbox, MIDI)? Then both SHIFT were meant for it. 1 = yes; whatever cannot be read counts as no.
 * The same byte that src/platform/computer.c reads, found the same way; the player's function is not called, only followed. */
static int computer(void)
{
    uint32_t w, pm, list, n, at, vt, fn;
    if (look(A_PM_GET, &w) || w != PMG_W0 || look(A_PM_GET + 4, &w) || w != PMG_W1) return 0;
    if (look(A_UIOBJMGR_HOLDER + 0x110, &w) || !w || look(w + 0x74, &pm) || look(pm, &w) || w != PM_VPTR || look(pm + PM_PERM, &list) || look(pm + PM_NPERM, &n)) return 0;
    for (uint32_t i = 0; i < n && i < 16; i++)
        if (!look(list + 4 * i, &at) && !look(at, &vt) && !look(vt + 8, &fn) && fn == AS_PCC_THK) return !look(at - AS_PCC_ADJ + AS_PCC_ON, &w) && (w >> 8 & 0xff);
    return 0;
}

/* from -> to in the key slot, and the page as it was afterwards. Only when from is there. */
static int slot(uint32_t from, uint32_t to)
{
    uint32_t *at = (uint32_t *)KM_SLOT_ONKEY;
    if (__atomic_load_n(at, __ATOMIC_RELAXED) != from || svc4(NR_mprotect, PAGE(KM_SLOT_ONKEY), 4096, 7, 0)) return -1;
    int ok = __atomic_compare_exchange_n(at, &from, to, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);
    svc4(NR_mprotect, PAGE(KM_SLOT_ONKEY), 4096, 5, 0);
    return ok ? 0 : -1;
}

static int h_onkey(void *km, void *key);
static __attribute__((noinline)) void gesture(void)
{
    if (computer() || __atomic_exchange_n(&g_gone, 1, __ATOMIC_SEQ_CST)) return;
    if (slot((uint32_t)h_onkey, KM_ORIG_ONKEY)) { __atomic_store_n(&g_gone, 0, __ATOMIC_SEQ_CST); return; }      /* it cannot be given back now: nothing is asked for, the keys go through, and the next gesture tries again */
    svc4(NR_write, g_fifo, (long)"w", 1, 0);
}
static int h_onkey(void *km, void *key)
{
    const uint8_t *b = key;
    if (b && !__atomic_load_n(&g_gone, __ATOMIC_RELAXED)) {
        const unsigned id = *(const uint16_t *)(b + 8);
        if (asleep_key(&g_keys, id, b[10], b[11] & 0x0fu, asleep_clock(&g_keys, id) ? now_ms() : 0)) gesture();
    }
    return ((onkey_fn)KM_ORIG_ONKEY)(km, key);
}

static int take_place(void)
{
    uint32_t w;
    if (look(KM_SLOT_ONKEY, &w) || w != KM_ORIG_ONKEY) return -1;
    long there = svc4(NR_open, (long)ASLEEP_FIFO, WR_NOWAIT, 0, 0);      /* this one only opens when somebody waits at the other end */
    if (there < 0) return -1;
    g_fifo = (int)svc4(NR_open, (long)ASLEEP_FIFO, RD_WR_NOWAIT, 0, 0);
    svc4(NR_close, there, 0, 0, 0);
    if (g_fifo < 0 || slot(KM_ORIG_ONKEY, (uint32_t)h_onkey)) return -1;
    if (svc4(NR_write, g_fifo, (long)"h", 1, 0) == 1) return 0;          /* "here" */
    slot((uint32_t)h_onkey, KM_ORIG_ONKEY);      /* nobody would know that it waits: rather not at all */
    return -1;
}
__attribute__((constructor)) static void start(void)
{
    if (svc4(NR_pipe2, (long)g_look, 0x80800 /* O_NONBLOCK | O_CLOEXEC */, 0, 0) || !take_place()) return;
    if (g_fifo >= 0) svc4(NR_close, g_fifo, 0, 0, 0);
    svc4(NR_close, g_look[0], 0, 0, 0); svc4(NR_close, g_look[1], 0, 0, 0);
}
