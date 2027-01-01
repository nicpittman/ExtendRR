/* catch.c -- ExtendRR: CATCH: an empty pad of the sample pad catches what its deck just played, and plays it as a loop.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Setting: catch = on (default) / off, catch_lows = auto (default) / cut / full. Part of the sample pad (samples.c): without sample_pad = on
 * nothing of this runs. A pad with a sound of the stick on it does what it always did; only pads that are EMPTY catch.
 *
 * WHAT A PAD DOES, and why:
 *   empty        the last 4 whole bars its deck played are caught, cut on the bar. Afterwards the pad is READY and SILENT: that song is still
 *                running, and the same bars on top of it would only be twice as loud. So the first press never changes the sound: one can catch
 *                whatever might be good, and decide later. Pressed less than half a beat before a bar's end, that bar is in it too.
 *   ready        the loop sounds, in its place in the bar: at once if the press was just after a beat, else on the next beat. Pressed again it
 *                ends the same way. Whatever song is loaded, it goes on.
 *   SHIFT        empties it, without a question. SHIFT and the same pad within 10 s: it is back.
 *   held, with BEAT < >      1, 2, 4 or 8 bars, for this pad (the same end, also while it plays) and the next ones. Without a pad held those
 *                two buttons are the Beat FX's, as always.
 * SHIFT + HOT CUE ends all that sound; they stay ready. With no loop sounding that press is the player's.
 *
 * Threads: a press only leaves a word. The sample pad's small thread (every 25 ms) cuts, copies (about 1 MB) and frees; the sound thread
 * (ctc_sound.c) never waits for it. A loop is not changed any more once it is out; it goes when the sound thread has let go of it.
 */
#define CTC_HOME
#include <stdlib.h>
#include <fcntl.h>
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/meminfo.h"
#include "smp_int.h"
#include "catch.h"
#include "ctc_int.h"

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_SEQ_CST)
#define UNDO_MS   10000
#define SAY_MS    2500
#define FLOOR_MB  64                      /* so much memory stays for the player, as with the sounds of the stick */
#define COST_MS   60000
#define OLD       12

struct ctc_loop *ctc_loops[CTC_PADS];
static int g_known, g_on, g_lows, g_in;                       /* 0 not looked at, 1, -1; the settings; it listens */
static int g_bars = 4, g_len = 4;                             /* what the next one gets; the pad that is held */
enum { FREE, ASKED, WAITS };                                  /* a pad without a loop; it was pressed; the bar is not over yet */
static struct { int st, out, again, eager, fresh; uint32_t due; const char *why; long why_at; } g_pad[CTC_PADS];
static int g_held = -1;                                       /* the pad that is down. Key thread; read by the others */
static struct { struct ctc_loop *l; int pad; long at; } g_undo = { NULL, -1, 0 };          /* small thread; pad: for all */
static struct { struct ctc_loop *l; uint32_t n; } g_old[OLD];

int ctc_known(void)
{
    if (!g_known) g_known = ctc_room_known() && ctc_sound_known() ? 1 : -1;
    return g_known > 0;
}
void ctc_options(void)
{
    char v[8];
    SET(g_on, xrr_cfg_on("catch", 1));
    SET(g_lows, !xrr_cfg("catch_lows", v, sizeof v) ? 0 : !strcmp(v, "cut") ? 1 : !strcmp(v, "full") ? 2 : 0);
}
int ctc_on(void) { return GET(g_on) && ctc_known() && GET(g_in) >= 0; }
int ctc_lows_mode(void) { return GET(g_lows); }
int ctc_bars(void) { return GET(g_bars); }
int ctc_len(void) { return GET(g_len); }
int ctc_undo(int p) { return GET(g_undo.pad) == p; }
int ctc_fresh(int p) { return GET(g_pad[p].fresh); }
int ctc_held(void) { return GET(g_held); }
static int g_read;                                            /* the stick was looked at: until then nobody knows which pads are empty */
/* The two pages. CATCH: all eight pads are loops and nothing else. SAMPLES: a sound where there is one, and the other pads catch as ever. A loop
 * belongs to its pad, not to a page: pad 3 without a sound shows the same one on both. */
static int g_page = -1;                                       /* 0 SAMPLES, 1 CATCH: the one that was there last; -1 = never opened */
int ctc_page(void) { return ctc_on() && GET(g_page) == 1; }
void ctc_page_opens(int sounds) { if (GET(g_page) < 0) SET(g_page, !sounds); }
void ctc_page_turn(void) { int to = GET(g_page) != 1; SET(g_page, to); xrr_log("SAMPLES page: %s", to ? "CATCH" : "SAMPLES"); }
int ctc_hidden(int d) { return ctc_page() ? 0 : ctc_sounding(d) & ((smp_st(4 * d) != SMP_NONE) | (smp_st(4 * d + 1) != SMP_NONE) << 1 | (smp_st(4 * d + 2) != SMP_NONE) << 2 | (smp_st(4 * d + 3) != SMP_NONE) << 3); }
static int shows(int p) { return ctc_on() && (ctc_page() || smp_st(p) == SMP_NONE); }      /* on this page the pad is a loop's */
static int empty(int p) { return shows(p) && (ctc_page() || GET(g_read)); }
int ctc_pad(int p, const struct ctc_loop **l)
{
    struct ctc_loop *is = shows(p) ? GET(ctc_loops[p]) : NULL;      /* catch = off: they are kept, but the pads are as without it */
    if (l) *l = is;
    return is ? CTC_P_LOOP : !empty(p) ? CTC_P_NOT : GET(g_pad[p].st) != FREE ? CTC_P_WORKS : CTC_P_FREE;
}
const char *ctc_pad_says(int p) { const char *w = GET(g_pad[p].why); return w && xrr_now_ms() - GET(g_pad[p].why_at) < SAY_MS ? w : NULL; }
int ctc_sounding(int d)
{
    int some = 0;
    for (int n = 0; n < 4; n++) some |= (ctc_sound_is(4 * d + n, NULL) != CTC_SILENT) << n;
    return some;
}

/* ---- key thread ---- */
int ctc_press(int p, int shifted)
{
    const struct ctc_loop *l; int is = ctc_pad(p, &l);
    if (is == CTC_P_NOT) return 0;
    SET(g_len, l ? l->bars : GET(g_bars)); SET(g_held, p);
    if (shifted) SET(g_pad[p].out, 1);
    else if (is == CTC_P_LOOP) { ctc_sound_want(p, !ctc_sound_wants(p), 0); SET(g_pad[p].fresh, 0); }
    else if (is == CTC_P_WORKS) SET(g_pad[p].eager, !GET(g_pad[p].eager));               /* pressed again already: it sounds as soon as it is there */
    else { SET(g_pad[p].eager, 0); SET(g_pad[p].why, NULL); SET(g_pad[p].st, ASKED); }
    return 1;
}
void ctc_let_go(int p) { if (GET(g_held) == p) SET(g_held, -1); }
int ctc_beat_key(int up, unsigned op)
{
    static volatile int own[2]; int p = GET(g_held), b = GET(g_len), to = up ? b < 8 ? 2 * b : 8 : b > 1 ? b / 2 : 1;
    if (!rrp_press(&own[up], op, op == RRP_OP_DOWN && p >= 0)) return 0;
    if (op == RRP_OP_DOWN && to != b) { SET(g_len, to); SET(g_bars, to); if (GET(ctc_loops[p])) SET(g_pad[p].again, 1); }
    return 1;
}
int ctc_end_all(void)
{
    int some = 0;
    for (int p = 0; p < CTC_PADS; p++) {
        SET(g_pad[p].eager, 0);
        if (ctc_sound_wants(p) || ctc_sound_is(p, NULL) != CTC_SILENT) { some = 1; ctc_sound_want(p, 0, 1); }
    }
    if (some) xrr_log("CATCH all loops end");
    return some;
}

/* ---- the small thread ---- */
static int memory(void)                                       /* MB left; -1 = cannot tell */
{
    char t[2048]; int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC); ssize_t n = fd < 0 ? 0 : read(fd, t, sizeof t - 1);
    if (fd >= 0) close(fd);
    if (n <= 0) return -1;
    t[n] = 0;
    n = (ssize_t)rrp_mem_left_mb(t, NULL);
    return n ? (int)n : -1;
}
static void drop(struct ctc_loop *l) { if (l) { free(l->mem); free(l); } }
static void let_go_of(struct ctc_loop *l)                         /* it goes when nobody has it any more: the sound thread, the panel's picture */
{
    if (!l) return;
    for (int i = 0; i < OLD; i++) if (!g_old[i].l) { g_old[i].l = l; g_old[i].n = (uint32_t)xrr_now_ms(); return; }
    xrr_log("CATCH kept %u KB for good: too many at once", (unsigned)(l->bytes / 1024));
}
static void sweep(void)
{
    for (int i = 0; i < OLD; i++) if (g_old[i].l && (uint32_t)xrr_now_ms() - g_old[i].n > 1000 && !ctc_sound_holds(g_old[i].l)) { drop(g_old[i].l); g_old[i].l = NULL; }
    if (g_undo.l && xrr_now_ms() - g_undo.at > UNDO_MS) { SET(g_undo.pad, -1); let_go_of(g_undo.l); g_undo.l = NULL; }
}
static void say(int p, const char *why) { SET(g_pad[p].why_at, xrr_now_ms()); SET(g_pad[p].why, why); SET(g_pad[p].st, FREE); }
static void put(int p, struct ctc_loop *l) { __atomic_store_n(&ctc_loops[p], l, __ATOMIC_SEQ_CST); ctc_sound_loop(p, l); }

/* Its picture: the loudest of each part, and the loudest of all fills the height */
static void draw_shape(struct ctc_loop *l)
{
    int top = 1, most[CTC_COLS];
    for (int c = 0; c < CTC_COLS; c++) {
        int32_t a = (int32_t)((int64_t)l->len * c / CTC_COLS), b = (int32_t)((int64_t)l->len * (c + 1) / CTC_COLS); int m = 0;
        for (int32_t i = 2 * a; i < 2 * b; i += 3) { int v = l->pcm[i] < 0 ? -l->pcm[i] : l->pcm[i]; if (v > m) m = v; }
        most[c] = m; if (m > top) top = m;
    }
    for (int c = 0; c < CTC_COLS; c++) l->shape[c] = (uint8_t)(most[c] * 255 / top);
}
/* The loop c of deck d, whose log ended at block n: from its frames and those before them, or, from NULL, out of what was written down */
static struct ctc_loop *made(const struct ctc_cut *c, int d, uint32_t n, const int16_t *from, const int16_t *pre, const char **why)
{
    int left = memory(); uint32_t frames = (uint32_t)c->len + 2 * CTC_EDGE;
    *why = "NOT ENOUGH MEMORY";
    if (left >= 0 && left < FLOOR_MB + (int)(frames / 262144) + 1) return NULL;
    struct ctc_loop *l = calloc(1, sizeof *l); int16_t *m = malloc(frames * 4), seam[2 * CTC_SEAM];
    if (!l || !m) { free(l); free(m); return NULL; }
    l->mem = m; l->bytes = frames * 4; l->len = c->len; l->bars = c->bars; l->deck = d; l->beat = c->beat; l->end = n; l->gain = ctc_room_level(d);
    int16_t *pcm = m + 2 * CTC_EDGE; l->pcm = pcm;
    if (from) { memcpy(pcm, from, (size_t)c->len * 4); memcpy(seam, pre, sizeof seam); }
    else if (ctc_sound_copy(d, n, c->back, pcm, c->len) || ctc_sound_copy(d, n, c->back + CTC_SEAM, seam, CTC_SEAM)) { drop(l); *why = "TRY AGAIN"; return NULL; }
    for (int i = 0; i < CTC_SEAM; i++) for (int s = 0; s < 2; s++) {       /* its end goes over into what came before its beginning: no step, and beat 1 stays as it was */
        int16_t *at = pcm + 2 * (c->len - CTC_SEAM + i) + s; int k = 2 * i + 1;
        *at = (int16_t)((*at * (2 * CTC_SEAM - k) + seam[2 * i + s] * k) / (2 * CTC_SEAM));
    }
    memcpy(m, pcm + 2 * (c->len - CTC_EDGE), 4 * CTC_EDGE); memcpy(pcm + 2 * c->len, pcm, 4 * CTC_EDGE);
    draw_shape(l);
    return l;
}
static struct ctc_loop *copy(int d, uint32_t n, const struct ctc_cut *c, const char **why) { return made(c, d, n, NULL, NULL, why); }
static void catch_it(int p)
{
    static const char *const WHY[] = { [CTC_STANDS] = "DECK NOT PLAYING", [CTC_SHORT] = "PLAY ONE BAR FIRST", [CTC_UNEVEN] = "NOT IN TIME" };
    int d = p / 4, deck = ctc_room_deck(d), rc; uint32_t n; const int32_t *log = ctc_sound_log(d, &n); struct ctc_cut c; const char *why;
    if (GET(g_pad[p].st) == WAITS && (int32_t)(n - g_pad[p].due) < 0) return;
    if (deck != CTC_D_PLAYS) { say(p, deck == CTC_D_NO_GRID ? "NO BEAT GRID" : WHY[CTC_STANDS]); return; }
    /* how much of a beat a block is: only the steps between neighbours that make sense, over the last 64 blocks.
     * A deck loop writes its way back into the log: one step is then backwards or far too long. Leaving those out is what makes
     * the speed known on both sides of such a jump. Half a window of good steps is enough, else the deck stands. */
    int32_t step = 0;
    if (n > 65) {
        int32_t was = log[(n - 65) % CTC_LOG], count = 0;
        int64_t all = 0;
        for (uint32_t i = n - 64; i < n; i++) {
            int32_t at = log[i % CTC_LOG];
            if (was != CTC_NO && at != CTC_NO) {
                int32_t by = at - was;
                if (by > 0 && by < CTC_ONE / 8) { all += by; count++; }
            }
            was = at;
        }
        if (count >= 32) step = (int32_t)(all / count);
    }
    if (!step) { say(p, WHY[CTC_STANDS]); return; }
    rc = ctc_cut(log, n, step, GET(g_bars), &c);
    if (rc == CTC_WAIT) { g_pad[p].due = n + c.wait; SET(g_pad[p].st, WAITS); return; }
    if (rc) { say(p, WHY[rc]); return; }
    struct ctc_loop *l = copy(d, n, &c, &why);
    if (!l) { say(p, why); return; }
    SET(g_pad[p].fresh, 1); put(p, l); SET(g_pad[p].st, FREE);
    xrr_log("CATCH pad %d: %d bars of deck %d, %d frames, %d.%02d BPM, level %d", p + 1, c.bars, d + 1, (int)c.len, (int)(2646000 / c.beat), (int)(264600000 / c.beat) % 100, (int)(l->gain * 1000));
    if (GET(g_pad[p].eager)) { SET(g_pad[p].eager, 0); SET(g_pad[p].fresh, 0); ctc_sound_want(p, 1, 0); }
}
/* Another length, the pad still held: the same end. Longer: only as long as it is still in what was written down */
static void cut_again(int p)
{
    struct ctc_loop *l = GET(ctc_loops[p]), *is = NULL; struct ctc_cut c = { .bars = GET(g_len) }; const char *why; uint32_t now; const int32_t *log;
    if (!l || c.bars == l->bars) return;
    if (c.bars < l->bars) {
        c.beat = l->beat; c.len = (int32_t)(4 * c.bars * l->beat + 0.5);
        is = made(&c, l->deck, l->end, l->pcm + 2 * (l->len - c.len), l->pcm + 2 * (l->len - c.len - CTC_SEAM), &why);
    } else if (log = ctc_sound_log(l->deck, &now), now - l->end < 4096 && !ctc_cut(log, l->end, (int32_t)(CTC_BLOCK * CTC_ONE / l->beat), c.bars, &c) && c.bars > l->bars) is = copy(l->deck, l->end, &c, &why);
    if (!is) return;
    is->gain = l->gain; put(p, is); let_go_of(l);
    xrr_log("CATCH pad %d: %d bars now", p + 1, c.bars);
}
static void out(int p)                                        /* SHIFT + pad */
{
    struct ctc_loop *l = GET(ctc_loops[p]);
    if (l) {
        if (g_undo.l) let_go_of(g_undo.l);
        put(p, NULL); g_undo.l = l; g_undo.at = xrr_now_ms(); SET(g_undo.pad, p);
        xrr_log("CATCH pad %d is empty again", p + 1);
    } else if (g_undo.l && g_undo.pad == p && GET(g_pad[p].st) == FREE) {
        put(p, g_undo.l); g_undo.l = NULL; SET(g_undo.pad, -1);
        xrr_log("CATCH pad %d is back", p + 1);
    } else if (GET(g_pad[p].st) != FREE) SET(g_pad[p].st, FREE);
}
static void cost(void)
{
    static long at; long now = xrr_now_ms(); unsigned mean, most; int n;
    if (now - at < COST_MS) return;
    at = now; n = ctc_sound_cost(&mean, &most);
    int some = 0; for (int p = 0; p < CTC_PADS; p++) some += ctc_sound_is(p, NULL) == CTC_SOUNDS;
    if (some) xrr_log("CATCH costs %u.%u us of a block of 1451, at most %u (%d blocks, %d loops now)", mean / 10, mean % 10, most, n, some);
}
void ctc_turn(int on)
{
    on = on && ctc_on();
    if (on && !g_in) {
        int left = memory();
        SET(g_in, (left >= 0 && left < FLOOR_MB + 9) || ctc_sound_start() ? -1 : 1);
        if (g_in < 0) { xrr_log("CATCH off: no memory for it (%d MB left)", left); return; }
        xrr_log("CATCH ready: the last %u s of both decks, %u MB", (unsigned)(CTC_RING / 44100), (unsigned)(2 * CTC_RING * 4 / 1048576));
    }
    if (g_in <= 0) return;
    if (!g_read && smp_folder() != SMP_NOT_READ && smp_folder() != SMP_READING) SET(g_read, 1);
    ctc_sound_run(on);
    if (on) ctc_room_look();
    for (int p = 0; p < CTC_PADS; p++) {
        if (__atomic_exchange_n(&g_pad[p].out, 0, __ATOMIC_SEQ_CST)) out(p);
        if (__atomic_exchange_n(&g_pad[p].again, 0, __ATOMIC_SEQ_CST)) cut_again(p);
        if (GET(g_pad[p].st) != FREE) { if (on) catch_it(p); else SET(g_pad[p].st, FREE); }
    }
    sweep(); cost();
}

/* ---- the sound thread ---- */
void ctc_mix(float *lr, int n, float vol) { ctc_sound_mix(lr, n, vol); }
int  ctc_idle(void) { return ctc_sound_idle(); }
