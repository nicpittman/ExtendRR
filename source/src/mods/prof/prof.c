/* prof.c -- ExtendRR: watch-only probe of the GUI frame and the audio output (d34).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two questions it answers:
 *
 * 1. Is the sound clean? The player's audio thread (juce::ALSAThread::run, cpu1) writes every
 *    block with snd_pcm_writei from two call sites. Both are pointed at aw() (call-site hooks with
 *    a jump-only stub, so the arguments are untouched); aw() calls the PLT entry itself and counts:
 *    writes, frames, negative returns (-32 = EPIPE = an underrun, an audible dropout; others by
 *    value), and the gaps between writes (average and longest).
 *    It adds one clock read and a few counters to each write.
 *
 * 2. Where does a GUI frame's time go? (d31 run 1: ~29 ms of CPU in a 40-46 ms frame.)
 *    - the PLAY screen's Set (ui_PLAYMODE_Set): its pointer in the screen table (data word
 *      0x4c4388) points at w_set(), which times the stock function;
 *    - the screen update (DS_GR_UpdateScreen: the blits and the Flip that waits for the display's
 *      vertical sync): call-site hook in ui_com_draw;
 *    - the waveform columns: the 3-band hook (wave.c) counts the player's and ours, and times one in 64.
 *    The whole frame is timed by the screen module (SCREEN_STAT); the rest of the frame = other
 *    screens' work, the message queue and the event timers.
 *
 * Nothing the player does changes: every hook calls the stock code with the same arguments.
 * The headroom test (src/mods/headroom) uses the same hooks and counts (prof.h), also with prof = off.
 * Guards: each call site and the table word hold their stock values (each part all or nothing,
 * logged). Setting prof = on (default off; test build); prof_stat_ms (bench). Log: PROF_READY, every 30 s PROF_AUDIO
 * and PROF_SCREEN (one line each), PROF_XRUN at most once per 5 s while underruns happen.
 */
#include "../../core/xrr.h"
#include "../../platform/stockrest.h"
#include "../../platform/screenrest.h"
#include "../wave/wave.h"
#include "../sound/sound.h"
#include "../../ask/prof.h"
#include "../../platform/peek.h"

#define logmsg xrr_log

static long now_us(void) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263, 1, &t); return (long)t.s * 1000000L + t.ns / 1000; }

/* ------------------------------- audio ------------------------------------ */
/* What the PROF_* lines and prof.h tell. The sound and the screen only add to it and never wait; the numbers only grow, and
 * who reads takes the difference (they may wrap: a line stands for 1000 s at the most). Set back to 0 from another thread, an
 * addition that was under way would bring the old number back. */
static struct sums { uint32_t writes, frames, underruns, errors, gap_us, set_n, set_us, upd_n, upd_us; } g_sum;
static uint32_t g_err_last, g_gap_most, g_set_most, g_upd_most;       /* the last error; the longest since the last line */
static uint32_t g_late;                                               /* writes that came later than XRR_PROF_GAP */
static uint32_t g_gap_count;                                          /* and since the last xrr_prof_count() */
static long a_prev_us;                                                /* the sound thread's */

/* closer, for the performance profile: nothing of it runs while nobody measures */
static struct xrr_prof_fine f_sum;                        /* only grows, but for the longest of each */
static uint32_t f_guard_us;                               /* xrr_prof_gap's */
#define ADD(to, n) __atomic_fetch_add(&(to), (uint32_t)(n), __ATOMIC_RELAXED)
#define MOST(to, n) do { if ((uint32_t)(n) > __atomic_load_n(&(to), __ATOMIC_RELAXED)) __atomic_store_n(&(to), (uint32_t)(n), __ATOMIC_RELAXED); } while (0)
static int fine(void) { return __atomic_load_n(&xrr_span_users, __ATOMIC_RELAXED) > 0; }
static long own_us(void) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &t); return (long)t.s * 1000000L + t.ns / 1000; }
/* The same in steps of 25 us, with what ran in the longest blocks (prof.h). The sound thread is the only one that writes here */
static struct { uint32_t blocks, us, step[XRR_PROF_NEAR], close, late, gaps, part[PT_N], clocks, gap_us, waited_us; } n_sum;       /* only grows, but for the last two */
static struct { uint32_t seq, gen, n; struct xrr_prof_long t[XRR_PROF_LONG]; } n_top;        /* seq odd: being written */
static uint32_t n_gen, n_guard, n_over;                   /* gen: the reader has taken the longest, so they begin anew */
static uint32_t used(int part)
{
    static const uint8_t SPAN[PT_N] = { [PT_BEATFX] = SP_BFX, [PT_PAGE] = SP_PAGE, [PT_COLOR] = SP_CFX, [PT_DECKS] = SP_DECKS };
    uint32_t us = 0;
    if (part == PT_BEATFX || part == PT_PAGE || part == PT_COLOR || part == PT_DECKS) return __atomic_load_n(&xrr_span_sum[SPAN[part]].us, __ATOMIC_RELAXED);
    if (!xrr_master_used) return 0;
    if (part != PT_SAMPLES) return xrr_master_used(part == PT_GROOVE ? XRR_MASTER_GROOVE : XRR_MASTER_TEST);
    for (int who = 0; who < XRR_MASTER_N; who++) if (who != XRR_MASTER_GROOVE && who != XRR_MASTER_TEST) us += xrr_master_used(who);
    return us;
}
static uint32_t clocks(void)                              /* readings for the spans of the sound thread so far. Decks 3 and 4 always read theirs */
{
    uint32_t n = 0; static const uint8_t S[] = { SP_BFX, SP_CFX, SP_MASTER, SP_PAGE };
    for (unsigned i = 0; i < sizeof S; i++) n += 2 * __atomic_load_n(&xrr_span_sum[S[i]].n, __ATOMIC_RELAXED);
    return n;
}
static void one_of_the_longest(struct xrr_prof_long *b)
{
    uint32_t gen = __atomic_load_n(&n_gen, __ATOMIC_ACQUIRE), n = n_top.gen == gen ? n_top.n : 0, at = n;
    if (n == XRR_PROF_LONG) { at = 0; for (uint32_t i = 1; i < n; i++) if (n_top.t[i].us < n_top.t[at].us) at = i; if (b->us <= n_top.t[at].us) return; }
    b->at = (uint32_t)xrr_now_ms();
    const uint32_t *from = (const uint32_t *)b; uint32_t *to = (uint32_t *)&n_top.t[at], seq = n_top.seq;
    __atomic_store_n(&n_top.seq, seq + 1, __ATOMIC_RELAXED); __atomic_thread_fence(__ATOMIC_RELEASE);
    for (unsigned i = 0; i < sizeof *b / 4; i++) __atomic_store_n(&to[i], from[i], __ATOMIC_RELAXED);
    __atomic_store_n(&n_top.n, n < XRR_PROF_LONG ? n + 1 : n, __ATOMIC_RELAXED); __atomic_store_n(&n_top.gen, gen, __ATOMIC_RELAXED);
    __atomic_store_n(&n_top.seq, seq + 2, __ATOMIC_RELEASE);
}
static void near(uint32_t us, uint32_t gap, uint32_t waited)     /* a block is over */
{
    static uint32_t had[PT_N], had_clocks;
    struct xrr_prof_long b = { us, 0, gap, waited, { 0 } };
    for (int i = 0; i < PT_N; i++) { uint32_t v = used(i); b.part[i] = v - had[i]; had[i] = v; if (b.part[i] > 1000000) b.part[i] = 0; ADD(n_sum.part[i], b.part[i]); }
    uint32_t c = clocks(), limit = __atomic_load_n(&n_guard, __ATOMIC_RELAXED);
    ADD(n_sum.clocks, c - had_clocks > 1000 ? 0 : c - had_clocks); ADD(n_sum.clocks, 5); had_clocks = c;       /* two of aw's own, three of block and after */
    ADD(n_sum.blocks, 1); ADD(n_sum.us, us); ADD(n_sum.step[us / 25 < XRR_PROF_NEAR ? us / 25 : XRR_PROF_NEAR - 1], 1);
    if (us > XRR_PROF_CLOSE) ADD(n_sum.close, 1);
    if (us > XRR_PROF_LATE) ADD(n_sum.late, 1);
    MOST(n_sum.waited_us, waited);
    if (limit && us > limit) __atomic_store_n(&n_over, 1, __ATOMIC_RELAXED);
    one_of_the_longest(&b);
}
void xrr_prof_guard(uint32_t us) { __atomic_store_n(&n_over, 0, __ATOMIC_RELAXED); __atomic_store_n(&n_guard, us, __ATOMIC_RELEASE); }
int  xrr_prof_guarded(void) { return __atomic_load_n(&n_over, __ATOMIC_RELAXED) != 0; }

static long g_ret, g_ret_own; static int g_two;           /* when the last write of a block came back, and the thread's own time then. The sound thread's */
static void back(void *pcm);
static void block(void *pcm, uint32_t gap)                /* two outputs are written in turn: a block goes from one write of the first to its next */
{
    static void *first; static int others; static long was;
    static uint32_t far;                                  /* the longest gap of this block */
    if (!fine()) { was = 0; g_ret = 0; return; }
    MOST(f_sum.gap_us, gap); MOST(f_guard_us, gap); MOST(n_sum.gap_us, gap);
    if (gap > far) far = gap;
    if (gap > XRR_PROF_GAP) { ADD(n_sum.gaps, 1); if (__atomic_load_n(&n_guard, __ATOMIC_RELAXED)) __atomic_store_n(&n_over, 1, __ATOMIC_RELAXED); }
    g_two = pcm != first;
    if (pcm != first && first && ++others < 8) return;
    if (pcm != first) was = 0;                            /* that output is gone: this one from now on */
    first = pcm; others = 0;
    long now = own_us(), us = now - was;
    if (was && us >= 0) {
        ADD(f_sum.blocks, 1); ADD(f_sum.us, us); ADD(f_sum.step[us / 100 < XRR_PROF_STEPS ? us / 100 : XRR_PROF_STEPS - 1], 1);
        if ((uint32_t)us > __atomic_load_n(&f_sum.longest_us, __ATOMIC_RELAXED)) { __atomic_store_n(&f_sum.longest_us, (uint32_t)us, __ATOMIC_RELAXED); __atomic_store_n(&f_sum.longest_at, (uint32_t)xrr_now_ms(), __ATOMIC_RELAXED); }
        long wall = a_prev_us - g_ret, own = now - g_ret_own;      /* from the last write's return to now: so long it took, and so much of it the thread worked */
        near((uint32_t)us, far, g_ret && wall > own && wall - own < 1000000 ? (uint32_t)(wall - own) : 0);
    }
    far = 0; g_ret = 0;
    was = now ? now : 1;
}
static void back(void *pcm)                               /* a write came back: with two outputs only the second one counts, the block's work begins after it */
{
    static void *last; static int both;
    if (!fine()) { last = NULL; both = 0; return; }
    if (pcm != last && last) both = 8; else if (both) both--;
    last = pcm;
    if (both && !g_two) return;
    g_ret = now_us(); g_ret_own = own_us();
}
uint32_t xrr_prof_gap(void) { return __atomic_exchange_n(&f_guard_us, 0, __ATOMIC_RELAXED); }

static long aw(void *pcm, const void *buf, unsigned long frames)
{
    long t = now_us();
    long prev = a_prev_us;
    a_prev_us = t;
    uint32_t gap = prev ? (uint32_t)(t - prev) : 0;      /* d35: no "late" count (the two outputs' writes alternate) */
    block(pcm, gap);
    if (gap > XRR_PROF_GAP) ADD(g_late, 1);
    ADD(g_sum.gap_us, gap); MOST(g_gap_most, gap); MOST(g_gap_count, gap);
    long r = xrr_sound_write(pcm, buf, frames);          /* snd_pcm_writei; it also gets an output that stands going again */
    back(pcm);
    ADD(g_sum.writes, 1);
    if (r > 0) ADD(g_sum.frames, r);
    else if (r == -32) ADD(g_sum.underruns, 1);
    else if (r < 0) { ADD(g_sum.errors, 1); __atomic_store_n(&g_err_last, (uint32_t)-r, __ATOMIC_RELAXED); }
    return r;
}
/* The player's loop: read, read, make the block, first write, second write. After the output was prepared for the first one no write may come before a read (../sound/sound.c) */
static long aw_first(void *pcm, const void *buf, unsigned long frames) { xrr_sound_skip(); return aw(pcm, buf, frames); }
static long aw_second(void *pcm, const void *buf, unsigned long frames) { return xrr_sound_skip() ? (long)frames : aw(pcm, buf, frames); }

/* ------------------------------- screen ----------------------------------- */
typedef void (*fn4)(uint32_t, uint32_t, uint32_t, uint32_t);

static void w_set(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    int close = fine();
    long t0 = now_us(), own = close ? own_us() : 0;
    CALL(fn4, PH_SET)(a, b, c, d);
    uint32_t e = (uint32_t)(now_us() - t0);
    if (close) { own = own_us() - own; ADD(f_sum.pics, 1); ADD(f_sum.wall_us, e); ADD(f_sum.own_us, own); MOST(f_sum.wall_longest, e); MOST(f_sum.own_longest, own); }
    ADD(g_sum.set_n, 1); ADD(g_sum.set_us, e); MOST(g_set_most, e);
}
static void w_upd(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    long t0 = now_us();
    CALL(fn4, PROF_UPD_FN)(a, b, c, d);
    uint32_t e = (uint32_t)(now_us() - t0);
    ADD(g_sum.upd_n, 1); ADD(g_sum.upd_us, e); MOST(g_upd_most, e);
    if (fine()) { ADD(f_sum.updates, 1); ADD(f_sum.update_us, e); }
}

/* ------------------------------- module ----------------------------------- */
static int g_audio, g_set, g_upd, g_cols;
static long g_last_ms, g_xrun_log_ms, g_every = 30000;
static uint32_t g_xrun_logged;

int xrr_prof_audio(int in)                   /* both call sites or none */
{
    if (g_audio || !in) return g_audio ? 0 : -1;
    volatile uint32_t *w1 = (volatile uint32_t *)(uintptr_t)PROF_WR_SITE1, *w2 = (volatile uint32_t *)(uintptr_t)PROF_WR_SITE2;
    uint32_t s1, s2;
    if (rrp_peek_word(PROF_WR_SITE1, &s1) || rrp_peek_word(PROF_WR_SITE2, &s2)) return -1;      /* whoever asks may not know what runs here */
    if (xrr_call_hook_plain(PROF_WR_SITE1, PROF_WR_PLT, (void *)aw_first) == 0) {
        if (xrr_call_hook_plain(PROF_WR_SITE2, PROF_WR_PLT, (void *)aw_second) == 0) g_audio = 1;
        else {                                                    /* put the first one back */
            uintptr_t pg = PROF_WR_SITE1 & ~0xfffu;
            xrr_code_lock();
            if (mprotect((void *)pg, 4096, PROT_READ | PROT_WRITE | PROT_EXEC) == 0) {
                __atomic_store_n(w1, s1, __ATOMIC_SEQ_CST); __builtin___clear_cache((char *)w1, (char *)(w1 + 1));
                mprotect((void *)pg, 4096, PROT_READ | PROT_EXEC);
            }
            xrr_code_unlock();
            logmsg("PROF_REFUSED audio: second write site 0x%x holds %08x -- no audio counts", PROF_WR_SITE2, s2);
        }
    } else logmsg("PROF_REFUSED audio: write site 0x%x holds %08x -- no audio counts", PROF_WR_SITE1, s1);
    return g_audio ? 0 : -1;
}
static int hooks(void)                       /* 0 = at least one of them is in */
{
    uint32_t want = 0;
    xrr_prof_audio(1);
    /* the PLAY screen's Set: the table word and its neighbour must be stock */
    volatile uint32_t *slot = (volatile uint32_t *)(uintptr_t)PROF_PLAY_SET_SLOT;
    if (slot[0] == PH_SET && slot[1] == PROF_PLAY_CLR) {
        uintptr_t pg = PROF_PLAY_SET_SLOT & ~0xfffu;
        want = (uint32_t)(uintptr_t)w_set;
        xrr_code_lock();
        const int shut = mprotect((void *)pg, 4096, PROT_READ | PROT_WRITE);
        if (!shut) { xrr_code_note(PROF_PLAY_SET_SLOT, "PLAY screen"); __atomic_store_n(slot, want, __ATOMIC_SEQ_CST); g_set = 1; }
        xrr_code_unlock();
        if (shut) logmsg("PROF_REFUSED play screen: mprotect errno %d", errno);
    } else logmsg("PROF_REFUSED play screen: table 0x%x holds %08x %08x, expected %08x %08x", PROF_PLAY_SET_SLOT, slot[0], slot[1], PH_SET, PROF_PLAY_CLR);
    /* the screen update */
    if (xrr_screen_watch(w_upd) == 0) g_upd = 1;
    else logmsg("PROF_REFUSED screen update: call site not stock -- not timed");
    xrr_wave_prof_enable(1);
    g_cols = 1;
    if (!g_audio && !g_set && !g_upd) { xrr_wave_prof_enable(0); logmsg("PROF_REFUSED nothing to watch"); return -1; }
    logmsg("PROF_READY watch only: audio writes %s, PLAY screen %s, screen update %s, waveform columns 1 in 64 (with wave)",
           g_audio ? "counted" : "refused", g_set ? "timed" : "refused", g_upd ? "timed" : "refused");
    return 0;
}
static int g_hooked;                         /* 1 in, -1 refused */
int xrr_prof_start(void)
{
    if (!g_hooked) g_hooked = hooks() ? -1 : 1;
    return g_hooked > 0 && g_audio ? 0 : -1;
}
#define GET(x) __atomic_load_n(&(x), __ATOMIC_RELAXED)
#define LONGEST_OF(x) __atomic_exchange_n(&(x), 0, __ATOMIC_RELAXED)
uint32_t xrr_prof_late(void) { return GET(g_late); }
uint32_t xrr_prof_drops(void) { return GET(g_sum.underruns); }
void xrr_prof_count(struct xrr_prof_count *o) { *o = (struct xrr_prof_count){ GET(g_sum.writes), GET(g_sum.underruns), GET(g_sum.set_n), LONGEST_OF(g_gap_count) }; }

void xrr_prof_fine(struct xrr_prof_fine *o)
{
    static struct xrr_prof_fine had;
    memset(o, 0, sizeof *o);
#define TAKE(x) do { uint32_t v = __atomic_load_n(&f_sum.x, __ATOMIC_RELAXED); o->x = v - had.x; had.x = v; } while (0)
#define LONGEST(x) o->x = __atomic_exchange_n(&f_sum.x, 0, __ATOMIC_RELAXED)
    TAKE(blocks); TAKE(us); TAKE(pics); TAKE(wall_us); TAKE(own_us); TAKE(updates); TAKE(update_us);
    for (int i = 0; i < XRR_PROF_STEPS; i++) TAKE(step[i]);
    o->longest_at = __atomic_load_n(&f_sum.longest_at, __ATOMIC_RELAXED);
    LONGEST(longest_us); LONGEST(gap_us); LONGEST(wall_longest); LONGEST(own_longest);
    struct xrr_wave_prof c;
    if (g_cols && xrr_wave_prof(&c) == 0) {      /* us / timed is what one column costs: the player's and ours are counted apart, so each sum is brought to all that were timed */
        o->columns = c.n[0] + c.n[1]; o->timed = c.timed[0] + c.timed[1];
        o->player_us = c.timed[0] ? (uint32_t)((uint64_t)c.us[0] * o->timed / c.timed[0]) : 0; o->ours_us = c.timed[1] ? (uint32_t)((uint64_t)c.us[1] * o->timed / c.timed[1]) : 0;
    }
}

void xrr_prof_near(struct xrr_prof_near *o)
{
    static struct { uint32_t blocks, us, step[XRR_PROF_NEAR], close, late, gaps, part[PT_N], clocks; } had;
    memset(o, 0, sizeof *o);
#define NEAR(x) do { uint32_t v = GET(n_sum.x); o->x = v - had.x; had.x = v; } while (0)
    NEAR(blocks); NEAR(us); NEAR(close); NEAR(late); NEAR(gaps); NEAR(clocks);
    for (int i = 0; i < XRR_PROF_NEAR; i++) NEAR(step[i]);
    for (int i = 0; i < PT_N; i++) NEAR(part[i]);
    o->gap_us = LONGEST_OF(n_sum.gap_us); o->waited_us = LONGEST_OF(n_sum.waited_us);
    for (int tries = 0; tries < 1000; tries++) {          /* the sound thread never waits for us: we read again */
        uint32_t seq = __atomic_load_n(&n_top.seq, __ATOMIC_ACQUIRE), n = GET(n_top.n);
        if (seq & 1) { usleep(50); continue; }
        o->n = GET(n_top.gen) == GET(n_gen) && n <= XRR_PROF_LONG ? (int32_t)n : 0;
        uint32_t *to = (uint32_t *)o->top; const uint32_t *from = (const uint32_t *)n_top.t;
        for (unsigned i = 0; i < (unsigned)o->n * sizeof o->top[0] / 4; i++) to[i] = GET(from[i]);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (GET(n_top.seq) == seq) break;
        o->n = 0;
    }
    __atomic_fetch_add(&n_gen, 1, __ATOMIC_RELEASE);
    for (int i = 1; i < o->n; i++) for (int k = i; k > 0 && o->top[k].us > o->top[k - 1].us; k--) { struct xrr_prof_long t = o->top[k]; o->top[k] = o->top[k - 1]; o->top[k - 1] = t; }
}

static int prof_init(void)
{
    xrr_prof_start();
    if (g_hooked < 0) return -1;
    char v[16];
    if (xrr_cfg("prof_stat_ms", v, sizeof v)) {                   /* bench; parsed by hand (glibc 2.13) */
        long m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 1000000; c++) m = m * 10 + (*c - '0');
        if (m >= 500) g_every = m < 1000000 ? m : 1000000;
    }
    g_last_ms = xrr_now_ms();
    return 0;
}

/* What came since the last take, and the longest of it */
static void take(struct sums *o, uint32_t most[3])
{
    static struct sums had;
#define SINCE(x) do { uint32_t v = GET(g_sum.x); o->x = v - had.x; had.x = v; } while (0)
    SINCE(writes); SINCE(frames); SINCE(underruns); SINCE(errors); SINCE(gap_us); SINCE(set_n); SINCE(set_us); SINCE(upd_n); SINCE(upd_us);
    most[0] = LONGEST_OF(g_gap_most); most[1] = LONGEST_OF(g_set_most); most[2] = LONGEST_OF(g_upd_most);
}
static void prof_poll(void)
{
    long now = xrr_now_ms();
    struct sums n; uint32_t most[3];
    uint32_t xr = GET(g_sum.underruns);
    if (xr != g_xrun_logged && now - g_xrun_log_ms >= 5000) {     /* an underrun is worth a line soon */
        logmsg("PROF_XRUN audio underruns so far %u (+%u)", xr, xr - g_xrun_logged);
        g_xrun_logged = xr; g_xrun_log_ms = now;
    }
    if (fine()) { take(&n, most); g_last_ms = now; return; }      /* a test measures: it takes the columns' sums, and nothing of its time comes into the next line */
    if (now - g_last_ms < g_every) return;
    long span = now - g_last_ms; g_last_ms = now;
    take(&n, most);
    if (g_audio) {
        char last[24] = "";
        if (n.errors) snprintf(last, sizeof last, " (last -%u)", GET(g_err_last));
        logmsg("PROF_AUDIO %ld s: %u writes, %u frames/s, underruns %u, other errors %u%s, gap avg %u.%u ms max %u.%u ms",
               span / 1000, n.writes, (unsigned)((uint64_t)n.frames * 1000 / (uint64_t)span), n.underruns, n.errors, last,
               n.writes ? n.gap_us / n.writes / 1000 : 0, n.writes ? n.gap_us / n.writes / 100 % 10 : 0, most[0] / 1000, most[0] / 100 % 10);
    }
    uint32_t sn = n.set_n, sm = most[1], un = n.upd_n, um = most[2], ss = n.set_us, us = n.upd_us;
    struct xrr_wave_prof c = { { 0 }, { 0 }, { 0 } };
    if (g_cols) xrr_wave_prof(&c);
    unsigned whole, rested;
    xrr_stock_rest_count(&whole, &rested);
    logmsg("PROF_SCREEN %ld s: PLAY screen %u frames, avg %u.%u ms max %u.%u ms; update %u, avg %u.%u ms max %u.%u ms; "
           "columns a second: stock %u of %u us, own %u of %u us; waveforms left out in %u of %u",
           span / 1000, sn, sn ? (unsigned)(ss / sn / 1000) : 0, sn ? (unsigned)(ss / sn / 100 % 10) : 0, sm / 1000, sm / 100 % 10,
           un, un ? (unsigned)(us / un / 1000) : 0, un ? (unsigned)(us / un / 100 % 10) : 0, um / 1000, um / 100 % 10,
           (unsigned)((uint64_t)c.n[0] * 1000 / (uint64_t)span), c.timed[0] ? c.us[0] / c.timed[0] : 0, (unsigned)((uint64_t)c.n[1] * 1000 / (uint64_t)span), c.timed[1] ? c.us[1] / c.timed[1] : 0, rested, rested + whole);
}

const xrr_module xrr_mod_prof = { "prof", 0, prof_init, prof_poll, 0 };
