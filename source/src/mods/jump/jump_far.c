/* jump_far.c -- ExtendRR: page 4, a jump of 64 or 128 beats: where it lands, may it be done now, and the two ways to do it (jump.c, d37 and d38).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../platform/decks.h"
#include "../../ui/say.h"
#include "../stems/stemctl.h"
#include "../padlights/padlights.h"
#include "../beatx/fx_pads.h"
#include "jump_in.h"

static long ff(double x) { long i = (long)x; return (double)i > x ? i - 1 : i; }   /* floor, no libm */
int jp_phase_on;                                     /* jump_phase: correct the lag after a far jump */
static struct far_chk { int d, beats; long target, at_ms; volatile int pending; } g_fc;
volatile unsigned jp_far_jumps, jp_far_refused;

static int words(uint32_t a, uint32_t w0, uint32_t w1)
{
    uint32_t w[2];
    return !rrp_peek(a, w, 8) && w[0] == w0 && w[1] == w1;
}
int jp_far_check(void)
{
    static const struct { uint32_t a, w0, w1; const char *n; } C[] = {
        { A_PE_GETPOS, PE_GET_W0, PE_GET_W1, "PlayEngine::getPlayingPosition" },
        { A_PE_ISLOOP, PE_GET_W0, PE_GET_W1, "PlayEngine::isLooping" },
        { A_PE_ISPLAY, PE_GET_W0, PE_GET_W1, "PlayEngine::isPlaying" },
        { A_PE_ISSLIPON, PE_GET_W0, PE_GET_W1, "PlayEngine::isSlipModeOn" },
        { A_PL_SETPOS, PL_SETPOS_W0, PL_SETPOS_W1, "Player::setPlayingPosition" },
        { A_PL_BEATPOS, PL_BEATPOS_W0, PL_BEATPOS_W1, "Player::getBeatPosInfo" },
        { A_PL_QBPM, PL_QBPM_W0, PL_QBPM_W1, "Player::getQuantizedBpm" },
        { A_PL_TOTLEN, PL_TOTLEN_W0, PL_TOTLEN_W1, "Player::getTotalLength" },
    };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++)
        if (!words(C[i].a, C[i].w0, C[i].w1)) {
            uint32_t w[2] = { 0, 0 };
            rrp_peek(C[i].a, w, 8);
            xrr_log("JUMP page 4 refused: %s not stock (0x%x 0x%x) -- page 3 goes back to page 1", C[i].n, w[0], w[1]);
            return 0;
        }
    return 1;
}

/* the engine's PlayEngine and the deck's playengine::Player (identity-checked), or NULL */
void *jp_far_player(int d, void **pe)
{
    uint32_t e = 0, b = 0, en = 0, pl = 0, vt = 0;
    *pe = NULL;
    if (rrp_peek_word(PE_CELL, &e) || !e) return NULL;
    if (rrp_peek_word(e + PE_PLAYERS, &b) || rrp_peek_word(e + PE_PLAYERS + 4, &en) || !b || en < b) return NULL;
    if ((uint32_t)d >= (en - b) / 4 || rrp_peek_word(b + 4 * d, &pl) || !pl) return NULL;
    if (rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return NULL;
    *pe = (void *)(uintptr_t)e;
    return (void *)(uintptr_t)pl;
}

/* samples from the current beat to the beat n away on the grid; 0 = done (*delta), else why not */
static const char *grid_delta(void *pl, long pos, int n, long *delta, int *grid)
{
    uint32_t bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)(pl), has = 0, off = 0, b = 0, e = 0;
    *grid = 0;
    if (bp && !rrp_peek_word(bp, &has) && has && !rrp_peek_word(bp + BP_OFFSET, &off)
        && !rrp_peek_word(bp + BP_BEATS, &b) && !rrp_peek_word(bp + BP_BEATS + 4, &e) && b && e > b && (e - b) % 8 == 0
        && (e - b) / 8 < 200000) {
        long cnt = (long)((e - b) / 8), lo = 0, hi = cnt - 1;
        long cur = (long)((double)pos / 44.1) - (long)(int32_t)off;
        uint32_t ms = 0, m2 = 0;
        if (rrp_peek_word(b + BEAT_MS, &ms)) return "grid read failed";
        if (cur < (long)ms) lo = hi = 0;                   /* before the first beat: count from it */
        else while (lo < hi) {                             /* last beat at or before the position */
            long mid = (lo + hi + 1) / 2;
            if (rrp_peek_word(b + 8 * mid + BEAT_MS, &ms)) return "grid read failed";
            if ((long)ms <= cur) lo = mid; else hi = mid - 1;
        }
        long j = lo + n;
        if (j < 0) return "past the track's start (grid)";
        if (j >= cnt) return "past the track's end (grid)";
        if (rrp_peek_word(b + 8 * lo + BEAT_MS, &ms) || rrp_peek_word(b + 8 * j + BEAT_MS, &m2)) return "grid read failed";
        *grid = 1;
        *delta = ff(((double)(int32_t)m2 - (double)(int32_t)ms) * 44.1);
        return NULL;
    }
    long q = CALL(fn_pl_long, A_PL_QBPM)(pl) & 0xffff;       /* no grid: bpm x 100, as Bpm::getBeatWidthSample */
    if (q < 2000 || q > 99900) return "no beat grid and no BPM";
    *delta = ff(n * 264600000.0 / (double)q + 0.5);
    return NULL;
}

/* ---- d38: page 4 through stock Player::playBeatJump, without the buffer limit ---- */
int jf_bj_thunk(void *pl, int n) __attribute__((visibility("hidden")));
__asm__(".text\n.arm\n.align 2\n.global jf_bj_thunk\n.hidden jf_bj_thunk\n.type jf_bj_thunk, %function\n"
        "jf_bj_thunk:\n"
        "  push {r4, r5, lr}\n"                            /* Player::playBeatJump's own frame */
        "  sub sp, sp, #20\n"
        "  mov r4, r0\n"
        "  mov r5, r1\n"
        "  str r1, [sp, #12]\n"                            /* the count, where its body reads it */
        "  ldr ip, 1f\n"
        "  bx ip\n"                                         /* on at 0x815d0; returns through its epilogue */
        ".align 2\n1: .word " A_PLBJ_BODY_ASM "\n.size jf_bj_thunk, .-jf_bj_thunk\n");

typedef int (*fn_rsv)(void *pl, unsigned m);
_Static_assert(A_PLBJ_BODY == 0x000815d0u, "A_PLBJ_BODY_ASM must match A_PLBJ_BODY");
int jp_stock_path_check(void)
{
    static const struct { uint32_t a, w; } C[] = PLJ_CHECKS;
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(C[i].a, &w) || w != C[i].w) {
            xrr_log("JUMP page 4 stock path refused: 0x%x holds 0x%x, not 0x%x -- page 4 %s", C[i].a, w, C[i].w,
                    jp_far == 2 ? "jumps directly (d37)" : "off");
            return 0;
        }
    }
    return 1;
}
static int rd8(uint32_t a, uint8_t *b) { return rrp_peek(a, b, 1); }
/* getJumpableNumOfBeats's state checks (0x7f6e0-0x7f78c), read only: NULL = free, else why not */
static const char *bj_busy(uint32_t pl, int *q)
{
    uint32_t c = 0;
    uint8_t b = 0;
    *q = 0;
    if (rrp_peek_word(pl + PL_QCELL, &c) || !c || rd8(c + 8, &b)) return "player read failed";
    *q = b;
    if (b && (rd8(pl + PL_QWAIT, &b) || b)) return "stock refusal (+0xf35)";
    if (rd8(pl + PL_F36, &b) || b) return "engine busy (+0xf36)";
    if (rd8(pl + PL_E67, &b) || b) return "engine busy (+0xe67)";
    if (rrp_peek_word(pl + PL_F04, &c)) return "player read failed";
    if (c && (rd8(c + 12, &b) || b)) return "engine busy (+0xf04)";
    if (CALL(fn_rsv, A_PL_ISRESERVED)((void *)(uintptr_t)pl, ~8u) & 0xff) return "another reservation pending (stock)";
    if (rrp_peek_word(pl + PL_E9C, &c) || !c || rd8(c + 8, &b) || b) return "engine busy (+0xe9c)";
    if (rd8(pl + PL_F27, &b) || b) return "engine busy (+0xf27)";
    return NULL;
}

/* rate-limited far jump lines: at most 12 a second, 1,000 per power-on; the rest counted (d38b: 4 / 400
 * dropped 117 lines of d38 run 1). Called from the key thread and the follower: a lock keeps the count. */
unsigned jp_flog, jp_flog_drop;
static pthread_mutex_t g_flog_mx = PTHREAD_MUTEX_INITIALIZER;
int jp_far_log_ok(void)
{
    static long win;
    static int inwin;
    int ok;
    pthread_mutex_lock(&g_flog_mx);
    long now = xrr_now_ms();
    if (now - win >= 1000) { win = now; inwin = 0; }
    if (jp_flog >= 1000 || inwin >= 12) { jp_flog_drop++; ok = 0; }
    else { jp_flog++; inwin++; ok = 1; }
    pthread_mutex_unlock(&g_flog_mx);
    return ok;
}

/* key thread: page 4 pad press through the stock path. 1 = jumped */
int jp_far_stock(int d, int n)
{
    void *pe, *pl = jp_far_player(d, &pe);
    const char *no = NULL;
    long pos = 0, after = 0, len = 0, delta = 0, t = xrr_now_ms();
    int play = 0, loop = 0, slip = 0, q = 0, grid = 0, r = 0;
    if (!pl) no = "engine player check failed";
    else {
        pos = CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
        play = CALL(fn_pe_ch, A_PE_ISPLAY)(pe, d) & 0xff;
        loop = CALL(fn_pe_ch, A_PE_ISLOOP)(pe, d) & 0xff;
        slip = CALL(fn_pe_ch, A_PE_ISSLIPON)(pe, d) & 0xff;
        len = CALL(fn_pl_long, A_PL_TOTLEN)(pl);
        if (len <= 0) no = "no track";
        else if (!(no = bj_busy((uint32_t)(uintptr_t)pl, &q))) {
            r = jf_bj_thunk(pl, n) & 0xff;
            after = CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
            if (!r) no = "the engine refused (past the track's start or end, or no BPM)";
        }
    }
    if (no) {
        jp_far_refused++;
        if (jp_far_log_ok()) xrr_log("JUMP_FAR deck %d %+d beats: not jumped (%s); position %ld of %ld; play %d loop %d slip %d",
                                  d + 1, n, no, pos, len, play, loop, slip);
        return 0;
    }
    jp_far_jumps++;
    int immediate = after - pos > 88200 || pos - after > 88200;
    if (grid_delta(pl, pos, n, &delta, &grid)) delta = immediate ? after - pos : 0;
    unsigned k = jp_np[d];                                  /* hand it to the follower before the log line (d39b: the follower */
    struct jp_press *e = &jp_press[d][k % FS_NP];             /* could see a landing at once before its press and drop it) */
    e->n = n; e->t = t; e->delta = delta;
    __sync_synchronize();
    jp_np[d] = k + 1;
    if (jp_far_log_ok())
        xrr_log("JUMP_FAR deck %d %+d beats: %ld -> %ld (%s, %+.3f s), play %d loop %d slip %d (stock path)", d + 1, n, pos, after,
                immediate ? "at once" : "waits for the engine", (after - pos) / 44100.0, play, loop, slip);
    return 1;
}

/* key thread: page 4 pad press. 1 = jumped */
int jp_far_jump(int d, int n)
{
    void *pe, *pl = jp_far_player(d, &pe);
    const char *no = NULL;
    long pos = 0, delta = 0, target = 0, len = 0, after = 0;
    int grid = 0, play = 0, loop = 0, slip = 0;
    if (!pl) no = "engine player check failed";
    else {
        pos = CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
        play = CALL(fn_pe_ch, A_PE_ISPLAY)(pe, d) & 0xff;
        loop = CALL(fn_pe_ch, A_PE_ISLOOP)(pe, d) & 0xff;
        slip = CALL(fn_pe_ch, A_PE_ISSLIPON)(pe, d) & 0xff;
        len = CALL(fn_pl_long, A_PL_TOTLEN)(pl);
        if (len <= 0) no = "no track";
        else if (!(no = grid_delta(pl, pos, n, &delta, &grid))) {
            target = pos + delta;
            if (target < 0) no = "past the track's start";
            else if (target > len - 1) no = "past the track's end";
        }
    }
    if (no) {
        jp_far_refused++;
        if (jp_far_refused <= 30) xrr_log("JUMP_FAR deck %d %+d beats: not jumped (%s)", d + 1, n, no);
        return 0;
    }
    CALL(fn_pl_setpos, A_PL_SETPOS)(pl, target, 0);
    after = CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
    jp_far_jumps++;
    if (jp_far_jumps <= 30 || jp_far_jumps % 50 == 0)
        xrr_log("JUMP_FAR deck %d %+d beats: %ld -> %ld (%+.3f s, %s), now %ld; play %d loop %d slip %d", d + 1, n, pos, target,
                delta / 44100.0, grid ? "grid" : "BPM", after, play, loop, slip);
    if (jp_far_jumps <= 30) { g_fc.d = d; g_fc.beats = n; g_fc.target = target; g_fc.at_ms = xrr_now_ms(); g_fc.pending = 1; }
    return 1;
}

/* poll thread: the position about 0.5 s after a page 4 jump (read only) */
void jp_far_followup(void)
{
    if (!g_fc.pending) return;
    long el = xrr_now_ms() - g_fc.at_ms;
    if (el < 450) return;
    g_fc.pending = 0;
    void *pe, *pl = jp_far_player(g_fc.d, &pe);
    if (!pl) return;
    long p = CALL(fn_pe_ch, A_PE_GETPOS)(pe, g_fc.d);
    int play = CALL(fn_pe_ch, A_PE_ISPLAY)(pe, g_fc.d) & 0xff, loop = CALL(fn_pe_ch, A_PE_ISLOOP)(pe, g_fc.d) & 0xff;
    xrr_log("JUMP_FAR deck %d %+d after %ld ms: position %ld = target %+ld samples (%+.0f ms; %ld ms of play at x1 = %ld); play %d loop %d",
            g_fc.d + 1, g_fc.beats, el, p, p - g_fc.target, (p - g_fc.target) / 44.1, el, (long)(el * 44.1), play, loop);
}
