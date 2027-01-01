/* host_asleepwatch_test.c -- ExtendRR asleep: the watcher (src/loader/asleep_watch.c) in a player that is only played here. Each of its system calls
 * goes to a kernel of the test's own, which writes down what was asked in which order, and can refuse any of them.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define uint32_t uintptr_t                       /* it keeps addresses in it; here they have 64 bits */

/* ---- the player: the slot, the power manager with its list, and its own handler for a key ---- */
static uintptr_t SLOT[2], GETTER[2], HOLDER[0x110 + 1], MGR[0x74 / 1 + 1];
static struct { uintptr_t w[0x80]; } PM;
static uintptr_t LIST[4], VT_OTHER[3], VT_PCC[3], OTHER[2];
static unsigned char PCC[0x100] __attribute__((aligned(16)));
static int stock(void *km, void *key);
#include "../src/abi/rr108.h"
#undef KM_SLOT_ONKEY
#undef KM_ORIG_ONKEY
#undef A_PM_GET
#undef A_UIOBJMGR_HOLDER
#undef PM_VPTR
#undef AS_PCC_THK
#define KM_SLOT_ONKEY ((uintptr_t)SLOT)
#define KM_ORIG_ONKEY ((uintptr_t)stock)
#define A_PM_GET ((uintptr_t)GETTER)
#define A_UIOBJMGR_HOLDER ((uintptr_t)HOLDER)
#define PM_VPTR 0x777u
#define AS_PCC_THK 0x888u

/* ---- the kernel ---- */
#define EXTENDRR_SVC_H
enum { NR_read = 3, NR_write = 4, NR_open = 5, NR_close = 6, NR_mprotect = 125, NR_clock_gettime = 263, NR_pipe2 = 359 };
enum { FIFO = 7, LOOK_R = 8, LOOK_W = 9 };
static char did[256];                            /* what was asked, one letter each: p pipe, r peek, o open, c close, m mprotect, h w = a byte, t clock */
static int calls, fail_at, nobody, writable, n_open, wrong;
static char heard[8]; static int n_heard;
static uintptr_t in_pipe; static int pipe_full;
static uintptr_t now;
static void note(char c) { size_t n = strlen(did); if (n < sizeof did - 1) did[n] = c; }
static int there(uintptr_t a, uintptr_t *v)      /* memory the player has */
{
    #define IN(x) (a >= (uintptr_t)(x) && a < (uintptr_t)(x) + sizeof(x))
    if (a == (uintptr_t)GETTER + 4) { *v = GETTER[1]; return 1; }
    if (a == (uintptr_t)HOLDER + 0x110) { *v = HOLDER[0]; return 1; }
    if (a == (uintptr_t)MGR + 0x74) { *v = MGR[0]; return 1; }
    if (a >= (uintptr_t)&PM && a < (uintptr_t)&PM + 0x80) { *v = PM.w[a - (uintptr_t)&PM]; return 1; }
    if (a >= (uintptr_t)LIST && a < (uintptr_t)LIST + 16 && !((a - (uintptr_t)LIST) & 3)) { *v = LIST[(a - (uintptr_t)LIST) / 4]; return 1; }
    if (a == (uintptr_t)VT_OTHER + 8) { *v = VT_OTHER[1]; return 1; }
    if (a == (uintptr_t)VT_PCC + 8) { *v = VT_PCC[1]; return 1; }
    if (a == (uintptr_t)PCC + 0x68) { *v = (uintptr_t)PCC[0x68] | (uintptr_t)PCC[0x69] << 8; return 1; }
    if (IN(SLOT) || a == (uintptr_t)GETTER || IN(OTHER) || a == (uintptr_t)PCC + 0x44) { memcpy(v, (void *)a, sizeof *v); return 1; }
    return 0;
}
static long svc4(long nr, long a, long b, long c, long d)
{
    (void)d;
    int no = ++calls == fail_at;
    switch (nr) {
    case NR_pipe2: note('p'); if (no) return -EMFILE; ((int *)a)[0] = LOOK_R; ((int *)a)[1] = LOOK_W; n_open += 2; return 0;
    case NR_open: note('o'); if (no) return -EACCES; if (nobody && !(b & 2)) return -ENXIO; n_open++; if (!(b & 0x800) || !(b & 0x80000)) wrong++; return b & 2 ? FIFO : 6;
    case NR_close: note('c'); n_open--; return 0;
    case NR_mprotect: note('m'); if (no) return -ENOMEM; if ((uintptr_t)a != (KM_SLOT_ONKEY & ~(uintptr_t)0xfff) || b != 4096) wrong++; writable = (c & 2) != 0; return 0;
    case NR_clock_gettime: note('t'); if (no) return -EINVAL; { int32_t t[2] = { (int32_t)(now / 1000), (int32_t)(now % 1000 * 1000000) }; memcpy((void *)b, t, sizeof t); } return 0;
    case NR_write:
        if (a == LOOK_W) { note('r'); if (no || c != 4 || pipe_full || !there((uintptr_t)b, &in_pipe)) return -EFAULT; pipe_full = 1; return 4; }
        if (a != FIFO || c != 1) { wrong++; return -EBADF; }
        note(*(char *)b); if (no) return -EAGAIN;
        if (*(char *)b == 'w' && SLOT[0] != KM_ORIG_ONKEY) wrong++;      /* asked for the load, and the slot is not given back yet: ExtendRR would be refused (fault 2 of the demo) */
        heard[n_heard++ % 8] = *(char *)b; return 1;
    case NR_read: if (a != LOOK_R || !pipe_full) { wrong++; return -EAGAIN; } pipe_full = 0; if (no) return -EINTR; memcpy((void *)b, &in_pipe, sizeof in_pipe); return 4;
    }
    wrong++;
    return -ENOSYS;
}
#pragma GCC diagnostic ignored "-Wint-conversion"
#pragma GCC diagnostic ignored "-Wpointer-to-int-cast"
#define constructor unused
#include "../src/loader/asleep_watch.c"
#undef uint32_t

static int fails, checks;
static void ok(int good, const char *what) { checks++; fails += !good; printf("%s %s\n", good ? "PASS" : "FAIL", what); }

/* what the player gets: every key, as it came, and its answer goes back */
static unsigned char key_buf[40], got[4096][40]; static int n_got; static void *got_km, *got_key;
static int stock(void *km, void *key) { got_km = km; got_key = key; if (key) memcpy(got[n_got % 4096], key, 40); n_got++; return 4711; }
static int lost;
static void press(unsigned id, unsigned ch, unsigned op, int v, unsigned after)
{
    unsigned char was[40]; int n = n_got;
    now += after;
    for (int i = 0; i < 40; i++) key_buf[i] = (unsigned char)(i * 7 + id);
    key_buf[8] = (unsigned char)id; key_buf[9] = (unsigned char)(id >> 8); key_buf[10] = (unsigned char)ch; key_buf[11] = (unsigned char)(op | 0x30); memcpy(key_buf + 12, &v, 4);
    memcpy(was, key_buf, 40);
    int r = ((int (*)(void *, void *))SLOT[0])((void *)0x1234, key_buf);
    if (r != 4711 || n_got != n + 1 || got_km != (void *)0x1234 || got_key != (void *)key_buf || memcmp(got[n % 4096], was, 40) || memcmp(key_buf, was, 40)) lost++;
}
static void gesture_keys(void) { press(0x4103, 1, 0, 0, 900); press(0x4103, 2, 0, 0, 20); press(0x4103, 1, 2, 0, 600); press(0x4103, 2, 2, 0, 20); }
static void player(void)                         /* a new one, as 1.08 is */
{
    memset(&g_keys, 0, sizeof g_keys); g_fifo = -1; g_look[0] = g_look[1] = -1; g_gone = 0;
    memset(did, 0, sizeof did); memset(heard, 0, sizeof heard); memset(PCC, 0, sizeof PCC); memset(&PM, 0, sizeof PM);
    calls = fail_at = nobody = writable = n_open = wrong = n_heard = pipe_full = n_got = lost = 0; now = 100000;
    SLOT[0] = KM_ORIG_ONKEY; SLOT[1] = 0x5555; GETTER[0] = PMG_W0; GETTER[1] = PMG_W1;
    HOLDER[0] = (uintptr_t)MGR; MGR[0] = (uintptr_t)&PM; PM.w[0] = PM_VPTR; PM.w[PM_PERM] = (uintptr_t)LIST; PM.w[PM_NPERM] = 2;
    VT_OTHER[1] = 0x999; VT_PCC[1] = AS_PCC_THK; OTHER[0] = (uintptr_t)VT_OTHER; { uintptr_t v = (uintptr_t)VT_PCC; memcpy(PCC + 0x44, &v, sizeof v); }
    LIST[0] = (uintptr_t)OTHER; LIST[1] = (uintptr_t)PCC + 0x44;
}
static int waits(void) { return SLOT[0] == (uintptr_t)h_onkey && !writable && SLOT[1] == 0x5555; }
static int stock_again(void) { return SLOT[0] == KM_ORIG_ONKEY && !writable && SLOT[1] == 0x5555; }

int main(void)
{
    char w[160];
    player(); start(); ok(waits() && !strcmp(heard, "h") && !wrong && n_open == 3, "W1 it takes the one slot, the page is as it was, and it says it is here");
    did[0] = 0; memset(did, 0, sizeof did);
    for (int i = 0; i < 300; i++) { press(0x4305, 1 + (unsigned)i % 2, 4, i, 3); press(0x501d, 1, 5, i, 3); press(0x4101, 1, (unsigned)(i & 1) * 2, 0, 50); }
    ok(!lost && !did[0] && waits(), "W2 900 keys: each reaches the player as it came, and not one system call for them");
    gesture_keys(); ok(stock_again() && !strcmp(heard, "hw") && !wrong && !lost, "W3 both SHIFT: the player's value is back in the slot BEFORE the byte is written");
    { char *m = strchr(did, 'm'), *wr = strchr(did, 'w'); ok(m && wr && m < wr && !strchr(did, 'o') && !strchr(did, 'p') && !strchr(wr, 'm') && !wr[1], "W3b in this order: page open, slot, page closed, one byte, nothing after it"); }
    memset(did, 0, sizeof did); SLOT[0] = 0x4242; for (int i = 0; i < 3; i++) { ((int (*)(void *, void *))h_onkey)((void *)0x1234, key_buf); }
    ok(SLOT[0] == 0x4242 && !did[0], "W4 ExtendRR has the slot now: the watcher never touches it again");
    player(); start(); { int r = ((int (*)(void *, void *))SLOT[0])((void *)0x77, NULL); ok(r == 4711 && n_got == 1 && got_key == NULL, "W5 no key at all: handed on too"); }

    player(); SLOT[0] = 0xabc; start(); ok(SLOT[0] == 0xabc && !n_heard && !n_open && !strchr(did, 'm') && !strchr(did, 'o'), "W6 somebody else has the slot: nothing is changed, nothing stays open");
    player(); nobody = 1; start(); ok(stock_again() && !n_heard && !n_open && !strchr(did, 'm'), "W7 nobody waits at the other end: it does not take its place");
    player(); start(); int all = calls, held = 1, bad = 0;
    for (int k = 1; k <= all; k++) {             /* each system call of the start refused, one after the other */
        player(); fail_at = k; start();
        int in = SLOT[0] == (uintptr_t)h_onkey;
        if (SLOT[1] != 0x5555 || (in && strcmp(heard, "h")) || (!in && (SLOT[0] != KM_ORIG_ONKEY || (n_heard && heard[0] == 'h')))) bad++;
        if (!in && n_open) held = 0;
        fail_at = 0; gesture_keys(); if (lost || (in && strcmp(heard, "hw")) || (!in && n_heard) || SLOT[0] != KM_ORIG_ONKEY) bad++;
    }
    snprintf(w, sizeof w, "W8 each of the %d system calls of the start refused: either it waits and has said so, or the player is untouched", all); ok(!bad && all >= 8, w);
    ok(held, "W8b and then nothing stays open in the player");
    player(); start(); int c0 = calls; gesture_keys(); int n = calls - c0; bad = 0;
    for (int k = 1; k <= n; k++) {               /* and each one of the gesture */
        player(); start(); fail_at = calls + k; gesture_keys();
        int asked = n_heard > 1 && heard[1] == 'w';
        if (lost || wrong || (asked && SLOT[0] != KM_ORIG_ONKEY) || (SLOT[0] != KM_ORIG_ONKEY && SLOT[0] != (uintptr_t)h_onkey)) bad++;
        fail_at = 0; for (int i = 0; i < 50; i++) press(0x4101, 1, (unsigned)(i & 1) * 2, 0, 50);
        if (lost) bad++;
    }
    snprintf(w, sizeof w, "W9 each of the %d system calls of the gesture refused: every key still reaches the player, and the byte is never written while the slot is ours", n); ok(!bad && n >= 10, w);

    player(); start(); PCC[0x69] = 1; gesture_keys(); ok(waits() && n_heard == 1 && !lost, "W10 a computer has the player: both SHIFT were for it"); PCC[0x69] = 0; gesture_keys(); ok(stock_again() && !strcmp(heard, "hw"), "W10b the computer is gone: now it wakes");
    player(); start(); HOLDER[0] = 0; gesture_keys(); ok(stock_again() && !strcmp(heard, "hw") && !lost, "W11 the player's list is not made yet: that is no computer");
    player(); start(); LIST[0] = 0x31337000; PM.w[PM_NPERM] = 1; gesture_keys(); ok(stock_again() && !lost, "W12 an address in it that is not there: no crash, and no computer");
    player(); start(); PM.w[PM_NPERM] = 0x7fffffff; LIST[1] = 0; gesture_keys(); ok(stock_again() && calls < 200, "W13 a length that makes no sense: at most 16 are looked at");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
