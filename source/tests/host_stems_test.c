/* host_stems_test.c -- ExtendRR: host test of the stems start-up and long press (src/mods/stems/stems.c, stemctl.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A refused start leaves no hook and no thread; a long press that reaches the message thread late
 * does not apply to a newer press or another track. The bank, cache and mix files are stand-ins
 * that do nothing. See tests/host.h.
 */
#include "host.h"
#undef A_MM_INSTANCE
#undef A_MM_CALLONMSG
static void *t_mm = &t_mm;
static void *t_callonmsg(void *mm, void *(*fn)(void *), void *a);
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_MM_CALLONMSG ((uintptr_t)t_callonmsg)
#include "host_core.h"
static int t_four;
static int t_cfg_set(const char *key, const char *value)
{
    int rc = xrr_cfg_set(key, value); t_four = xrr_cfg_on("stems4", 0); return rc;
}
#define xrr_cfg_set t_cfg_set

static void t_led(void *p, void *l) { (void)p; (void)l; }
static uintptr_t t_stream(void *s, uintptr_t p, float *o, uintptr_t n) { (void)s; (void)p; (void)o; return n; }
#undef UIP_SLOT_LED
#undef UIP_ORIG_LED
#undef PCMR_SLOT_STREAMAT
#undef PCMR_STREAMAT
#undef UIP_VTBL
#undef PI_VTBL
#define UIP_SLOT_LED ((uintptr_t)&t_slot[2])
#define UIP_ORIG_LED ((uintptr_t)t_led)
#define PCMR_SLOT_STREAMAT ((uintptr_t)&t_slot[3])
#define PCMR_STREAMAT ((uintptr_t)t_stream)
#define UIP_VTBL 0x11
#define PI_VTBL 0x22
static void stock(void) { t_stock_core(); t_slot[2] = UIP_ORIG_LED; t_slot[3] = PCMR_STREAMAT; g_onkey_on = 0; g_nonkeyfn = 0; t_mp_n = t_mp_fail = 0; }
static int is_stock(void) { return t_slot[2] == UIP_ORIG_LED && t_slot[3] == PCMR_STREAMAT; }

/* threads: count the live ones, refuse creation number t_th_fail */
static int t_th_n, t_th_fail, t_th_live;
typedef struct { void *(*f)(void *); void *a; } th_arg;
static void *t_th_run(void *p) { th_arg a = *(th_arg *)p; free(p); void *r = a.f(a.a); __atomic_sub_fetch(&t_th_live, 1, __ATOMIC_SEQ_CST); return r; }
static int t_create(pthread_t *t, const pthread_attr_t *at, void *(*f)(void *), void *a)
{
    if (++t_th_n == t_th_fail) return EAGAIN;
    th_arg *p = malloc(sizeof *p); p->f = f; p->a = a; __atomic_add_fetch(&t_th_live, 1, __ATOMIC_SEQ_CST);
    return pthread_create(t, at, t_th_run, p);
}
static int live_after(int ms, int want) { for (int i = 0; i < ms / 10 && __atomic_load_n(&t_th_live, __ATOMIC_SEQ_CST) != want; i++) usleep(10000); return __atomic_load_n(&t_th_live, __ATOMIC_SEQ_CST); }
#define pthread_create t_create
static int t_sleeps; static int t_usleep(unsigned us) { __atomic_add_fetch(&t_sleeps, 1, __ATOMIC_SEQ_CST); return usleep(us); }      /* how often our two threads look around */
#undef syscall
#include "../src/platform/nap.h"       /* with the kernel's own futex */
#define syscall(...) (-1L)
#define usleep t_usleep
#include "ask_here.h"
#include "../src/mods/stems/stemctl.c"
#undef usleep
#undef led
static char *(*const t_rec)(void *, unsigned, unsigned, int) = rec;
static const uint8_t *t_dir; static long t_dirn; static int t_diru;        /* what the kernel's thread folder reads as */
static long t_syscall(long nr, int fd, void *buf, size_t cap, ...)
{
    (void)fd;
    if (nr != SYS_getdents64 || !t_dir) return -1;
    if (t_diru++) return 0;
    memcpy(buf, t_dir, (size_t)t_dirn < cap ? (size_t)t_dirn : cap); return t_dirn;
}
#undef syscall
#define syscall(...) t_syscall(__VA_ARGS__, 0, 0, 0)
#define g_go g_go_worker
#define rec stems_rec
#define usleep t_usleep
#include "../src/mods/stems/stems.c"
#undef usleep
#undef g_go
#undef pthread_create
#undef xrr_cfg_set

/* the rest of the stems files and the platform: nothing loaded, nothing to do */
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
unsigned long xrr_thread_affinity(void) { return 1; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
static int t_rec_state, t_alone;                 /* deck 1: 0 = no record; its stick is gone and it plays from memory (keep) */
int xrr_keep_state(int d) { return d == 0 && t_alone ? 3 : 0; }
int rrp_deck_rec(int d, uint32_t *st, int *k, uint32_t *id) { if (d || !t_rec_state) return -1; *st = (uint32_t)t_rec_state; *k = 2; *id = 7; return 0; }
int rrp_deck_path(int d, char *o, size_t n) { (void)d; (void)o; (void)n; return -1; }
int rrp_deck_slip(int d, int *s, int32_t *ms) { (void)d; (void)s; (void)ms; return -1; }
const char *rrp_media_root(void) { return "/nowhere"; }
int stm_bank_find(const char *r, int k, uint32_t i, const char *p, struct stm_bank *b, char *w, size_t n) { (void)r; (void)k; (void)i; (void)p; (void)b; (void)w; (void)n; return -1; }
void stm_bank_free(struct stm_bank *b) { (void)b; }
int stm_src_shift(const char *p, struct stm_src *s, char *w, size_t n) { (void)p; (void)s; (void)w; (void)n; return -1; }
int stc_attach(int d, const struct stm_bank *b, char *w, size_t n) { (void)d; (void)b; (void)w; (void)n; return -1; }
void stc_detach(int d, const char *w) { (void)d; (void)w; }
static int t_unloads; int stc_release(int d) { (void)d; __atomic_add_fetch(&t_unloads, 1, __ATOMIC_SEQ_CST); return 0; }
int stc_work(void) { return 0; }
static int t_live[STM_DECKS]; int stc_live(int d) { return d >= 0 && d < STM_DECKS && t_live[d]; }
void stc_roles(int d, unsigned m) { (void)d; (void)m; }
void stc_prio(int d, unsigned m) { (void)d; (void)m; }
static uint32_t t_cues[STM_DECKS][STC_CUES]; static int t_cues_set;
void stc_set_cues(int d, const uint32_t *f) { if (d >= 0 && d < STM_DECKS) { memcpy(t_cues[d], f, sizeof t_cues[d]); t_cues_set++; } }
void stc_hint_play(int d, uint32_t f, uint32_t n) { (void)d; (void)f; (void)n; }
static int t_hint_d, t_hint_j, t_hint_n, t_sync_d, t_sync_j, t_mix_d, t_mix_j, t_mix_n, t_order;
static uint32_t t_hint_f, t_sync_p, t_mix_p;
void stc_hint_play_at(int d, int j, uint32_t f, uint32_t n) { t_hint_d = d; t_hint_j = j; t_hint_f = f; t_hint_n = n; t_order = t_order * 10 + 1; }
int ssy_work(void) { return 0; }
void ssy_stop(int d) { (void)d; }
void ssy_arm(int d, int32_t s, uint32_t n) { (void)d; (void)s; (void)n; }
void ssy_feed(int d, uint32_t p, const float *o, uint32_t n) { (void)d; (void)p; (void)o; (void)n; }
void ssy_feed_at(int d, int j, uint32_t p, const float *o, uint32_t n) { (void)o; t_sync_d = d; t_sync_j = j; t_sync_p = p; t_order = t_order * 10 + 2; }
void ssy_get_stats(int d, struct ssy_stats *s) { (void)d; memset(s, 0, sizeof *s); }
static uint32_t t_level[4] = { SMX_FULL, SMX_FULL, SMX_FULL, SMX_FULL };
void smx_levels(int d, uint32_t l) { __atomic_store_n(&t_level[d], l, __ATOMIC_RELAXED); }
uint32_t smx_get_levels(int d) { return __atomic_load_n(&t_level[d], __ATOMIC_RELAXED); }
void smx_mode(int m) { (void)m; }
int smx_get_mode(void) { return SMX_SUM; }
static int t_conf; int smx_confirmed(int d) { (void)d; return t_conf; }
unsigned smx_roles_needed(int d) { (void)d; return 0; }
void smx_attach(int d, int32_t s, float h) { (void)d; (void)s; (void)h; }
void smx_clear_stats(int d) { (void)d; }
void smx_get_stats(int d, struct smx_stats *s) { (void)d; memset(s, 0, sizeof *s); }
static int t_side[2] = { 1, 2 }; int xrr_deckc_side(int s) { return s >= 0 && s < 2 ? t_side[s] : 0; }
static int t_smp[2], t_gro[2]; int xrr_samples_pads(int d) { return t_smp[d & 1]; } int xrr_groove_pads(int d) { return t_gro[d & 1]; }
static int t_padmode = DC_PADS_HOT; int xrr_deckc_padmode(int x) { (void)x; return t_padmode; }
struct xd_info t_xinfo[2];
int xd_get(int x, struct xd_info *o) { if ((unsigned)x > 1) return -1; *o = t_xinfo[x]; return 0; }
static char t_xpath[2][64]; static int t_snapshot_rc[2], t_snapshots;
int xd_song_snapshot(int x, struct xd_info *o, char *p, size_t n)
{
    t_snapshots++;
    if ((unsigned)x > 1) { memset(o, 0, sizeof *o); return -1; }
    *o = t_xinfo[x];
    if (t_snapshot_rc[x]) { p[0] = 0; return t_snapshot_rc[x]; }
    snprintf(p, n, "%s", t_xpath[x]); return 0;
}
static uint32_t t_raw_cues[STC_CUES]; static int t_cues_rc;
int xd_song_cues(int x, uint32_t f[STC_CUES]) { (void)x; for (int c = 0; c < STC_CUES; c++) f[c] = t_cues_rc ? STC_NOCUE : t_raw_cues[c]; return t_cues_rc; }
static int t_reader; int xd_stems_reader(int x) { (void)x; return t_reader; }
void smx_get_slot_stats(int d, int j, struct smx_stats *s) { (void)d; (void)j; memset(s, 0, sizeof *s); }
static int t_shift[STM_DECKS];
int64_t smx_frame(int d, uint32_t p) { return d >= 0 && d < STM_DECKS ? (int64_t)p - t_shift[d] : (int64_t)p; }
static int t_mix_result, t_miss_from = -1;
int smx_process_at(int d, int j, uint32_t p, float *o, uint32_t n) { (void)o; t_mix_d = d; t_mix_j = j; t_mix_p = p; t_mix_n = n; if (t_order < 0 || t_order > 1000000) t_order = 0; t_order = t_order * 10 + 3; return t_mix_result; }
int smx_process_at_status(int d, int j, uint32_t p, float *o, uint32_t n)
{
    if (t_miss_from >= 0 && (int64_t)p >= t_miss_from) return -1;
    return smx_process_at(d, j, p, o, n);
}
void smx_abort(int d, int j) { (void)d; (void)j; }

static void *t_callonmsg(void *mm, void *(*fn)(void *), void *a) { (void)mm; return fn(a); }

static char t_pl[2][0x200], t_inn[2][0x200];
static int key(unsigned id, unsigned ch, unsigned op)
{ uint8_t k[40] = { 0 }; k[8] = (uint8_t)id; k[9] = (uint8_t)(id >> 8); k[10] = (uint8_t)ch; k[11] = (uint8_t)op; return ((fn_onkey)t_slot[1])((void *)1, k); }
static int two_kept(void)                            /* two pad-mode presses kept while stems mode is on */
{
    __atomic_store_n((int32_t *)(t_inn[0] + PI_PADMODE), 0, __ATOMIC_RELAXED);
    int a = key(RRP_KEY_HOTCUE, 1, RRP_OP_DOWN);      /* leaves stems mode, keeps its release */
    AST(g_dk[0].on, 1);                               /* the next press opens stems again */
    __atomic_store_n((int32_t *)(t_inn[0] + PI_PADMODE), 3, __ATOMIC_RELAXED);
    int b = key(RRP_KEY_SLIPLOOP, 1, RRP_OP_DOWN);    /* leaves it too; both releases must stay ours */
    int ar = key(RRP_KEY_HOTCUE, 1, RRP_OP_UP), br = key(RRP_KEY_SLIPLOOP, 1, RRP_OP_UP);
    return a == 1 && b == 1 && ar == 1 && br == 1;
}

/* the pads of deck 1 in stems mode: what the mix gets, as VOICE DRUMS MELODY in percent (stemmix.h) */
static void ptap(int p) { key(RRP_KEY_PAD1 + (unsigned)p, 1, RRP_OP_DOWN); key(RRP_KEY_PAD1 + (unsigned)p, 1, RRP_OP_UP); }
static int is(int v, int d, int m) { return smx_get_levels(0) == SMX_LEVELS(v, d, m); }
static void pshift(int on) { key(RRP_KEY_SHIFT, 1, on ? RRP_OP_DOWN : RRP_OP_UP); }
static void pad_keys(void)
{
    struct sct_part p; int own = 1;
    sct_reset(0, "test"); sct_bank(0, 1); AST(g_dk[0].on, 1);
    key(RRP_KEY_PAD1, 1, RRP_OP_DOWN); CHECK(is(0, 100, 100) && sct_held(0) == 1, "P1 pad 1 down: the voice is off at the press");
    key(RRP_KEY_PAD1, 1, RRP_OP_UP); CHECK(is(0, 100, 100) && !sct_held(0), "P1 let go: it stays off");
    key(RRP_KEY_PAD1, 1, RRP_OP_DOWN); CHECK(is(100, 100, 100), "P1 pad 1 again: it is back at the press");
    key(RRP_KEY_PAD1, 1, RRP_OP_HOLD); key(RRP_KEY_PAD1, 1, RRP_OP_CANCEL); CHECK(is(100, 100, 100), "P1 and stays when a long press ends");
    ptap(1); CHECK(is(100, 100, 0), "P1 pad 2 is the melody"); ptap(2); CHECK(is(100, 0, 0) && sct_plays_only(0) == 1 << SCP_VOICE, "P1 pad 3 the drums: only the voice is left"); ptap(1); ptap(2);
    CHECK(is(100, 100, 100) && sct_all_on(0) && !sct_plays_only(0), "P1 both back: the full song");

    key(RRP_KEY_PAD1 + 2, 1, RRP_OP_DOWN); own = sct_turn(0, -10); CHECK(own && is(100, 50, 100), "P2 pad 3 held, ten steps down: the drums are back for the knob, at 50 percent");
    key(RRP_KEY_PAD1 + 2, 1, RRP_OP_UP); sct_part(0, SCP_DRUMS, &p); CHECK(is(100, 50, 100) && !p.off && p.level == 50 && !sct_all_on(0), "P2 let go: they stay on, at 50");
    CHECK(!sct_turn(0, 1) && is(100, 50, 100), "P2 no pad held: the knob is not the level's");
    ptap(2); CHECK(is(100, 0, 100), "P2 a tap: off"); ptap(2); CHECK(is(100, 50, 100), "P2 a tap: back, at 50 as before"); key(RRP_KEY_PAD1 + 2, 1, RRP_OP_DOWN); int off_ = is(100, 0, 100); sct_turn(0, 1); CHECK(off_ && is(100, 55, 100), "P2 held again, one step up: from its own level, not from nothing"); key(RRP_KEY_PAD1 + 2, 1, RRP_OP_UP); key(RRP_KEY_PAD1 + 2, 1, RRP_OP_DOWN); sct_turn(0, -1); key(RRP_KEY_PAD1 + 2, 1, RRP_OP_UP);
    key(RRP_KEY_PAD1 + 2, 1, RRP_OP_DOWN); sct_turn(0, -30); sct_part(0, SCP_DRUMS, &p); CHECK(is(100, 0, 100) && p.off, "P2 turned down to nothing: off");
    sct_turn(0, 1); CHECK(is(100, 5, 100), "P2 one step up: on again from there"); sct_turn(0, 40); CHECK(is(100, 100, 100), "P2 never above 100"); sct_turn(0, -40); key(RRP_KEY_PAD1 + 2, 1, RRP_OP_UP);
    ptap(2); CHECK(is(100, 100, 100), "P2 off by the knob, then a tap: back at full, not at nothing");

    pshift(1); ptap(0); CHECK(is(100, 0, 0), "P3 SHIFT + pad 1: only the voice"); ptap(2); CHECK(is(0, 100, 0), "P3 SHIFT + pad 3: only the drums"); ptap(2); CHECK(is(100, 100, 100), "P3 the same again: all back"); pshift(0);
    ptap(0); CHECK(is(0, 100, 100), "P3 SHIFT let go: a tap is a tap");

    ptap(3); CHECK(is(100, 100, 100) && !sct_all_on(0), "P4 pad 4: the full song"); ptap(3); CHECK(is(0, 100, 100), "P4 again: what was off is off again"); ptap(0);
    ptap(3); { int on, by; unsigned m; sct_state(0, &on, &m, &by); CHECK(!by && is(100, 100, 100), "P4 the full song plays already: pad 4 has nothing to do"); }

    key(RRP_KEY_PAD1, 1, RRP_OP_DOWN); sct_reset(0, "track load"); sct_bank(0, 1); AST(g_dk[0].on, 1); own = key(RRP_KEY_PAD1, 1, RRP_OP_UP);
    CHECK(is(100, 100, 100) && !sct_held(0) && own, "P5 a new song while a pad is held: nothing goes off in it, and the release is still ours");
    key(RRP_KEY_PAD1 + 1, 1, RRP_OP_DOWN); sct_turn(0, -4); sct_reset(0, "track load"); CHECK(is(100, 100, 100), "P5 a new song: every level at full");
    key(RRP_KEY_PAD1 + 1, 1, RRP_OP_UP); sct_bank(0, 1); AST(g_dk[0].on, 1);
    sct_only(0, 1u << SCP_MELODY | 1u << SCP_DRUMS, "NO VOICE"); CHECK(is(0, 100, 100), "P6 NO VOICE"); sct_only(0, 1u << SCP_MELODY | 1u << SCP_DRUMS, "NO VOICE"); CHECK(is(100, 100, 100), "P6 again: all back");
    ptap(0); sct_leave(0, "BACK"); CHECK(!ALD(g_dk[0].on) && is(0, 100, 100) && (ptap(0), is(0, 100, 100)) && !ALD(g_dk[0].own[0]), "P7 the pads given back: the player has them at once, the voice stays off");
    sct_reset(0, "test"); sct_bank(0, 0);
}

/* S09: a LED record number and a thread list that are not as expected */
static void bounds(void)
{
    uint16_t tbl[64 * 2] = { 0 }; uint8_t ls[32] = { 0 };       /* one word per field here: the records' address shares its upper half with rows (64) and stride (2) */
    U32(ls, 8) = 0x0002004000001000ul; U32(ls, 16) = (uintptr_t)tbl; *(uint16_t *)(ls + 4) = 200;
    tbl[2 * 5] = LEDSTAT_MAX_RECS; tbl[2 * 6] = LEDSTAT_MAX_RECS + 1;
    CHECK(t_rec(ls, 5, 1, 0) != NULL, "S09 LED record 100, the last there is room for, is used");
    CHECK(t_rec(ls, 6, 1, 0) == NULL, "S09 LED record 101 is refused, also when the count says 200");
#ifdef __linux__
    static uint8_t d[2048]; struct ld64 *e = (struct ld64 *)d;
    t_dir = d; t_dirn = sizeof d; alarm(20);                    /* a scan that never ends stops the test */
    for (int o = 0; o < 2048; o += 32) { e = (struct ld64 *)(d + o); e->reclen = 32; memset(e->name, '1', 13); }
    t_diru = 0; later(2000); scan_threads(); CHECK(t_diru == 2, "S09 thread names without an end, up to the edge of the buffer: read, and not past it");
    ((struct ld64 *)(d + 64))->reclen = 0;
    t_diru = 0; later(2000); scan_threads(); CHECK(t_diru == 2, "S09 an entry of length 0: the rest is left, the scan ends");
    ((struct ld64 *)(d + 64))->reclen = 5000;
    t_diru = 0; later(2000); scan_threads(); CHECK(t_diru == 2, "S09 an entry longer than what was read: the same");
    t_dir = NULL; alarm(0);
#endif
}

/* The key thread, the poll thread (sct_pause) and somebody who reads, all at once: for the race checker */
static int t_race_stop;
static void *race_keys(void *a)
{
    (void)a;
    while (!__atomic_load_n(&t_race_stop, __ATOMIC_ACQUIRE)) {
        key(RRP_KEY_PAD1, 1, RRP_OP_DOWN); sct_turn(0, -1); key(RRP_KEY_PAD1, 1, RRP_OP_UP);
        key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN); key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP);
        key(RRP_KEY_PAD4, 1, RRP_OP_DOWN); key(RRP_KEY_PAD4, 1, RRP_OP_UP);
    }
    return NULL;
}
static void *race_pause(void *a)
{
    (void)a;
    for (int i = 0; i < 3000 && !__atomic_load_n(&t_race_stop, __ATOMIC_ACQUIRE); i++) {
        sct_pause(i & 1);
        if (i % 3 == 0) sct_set_muted((unsigned)i & 1u, (unsigned)i & SMX_ALL, "race");
        if (i % 17 == 0) usleep(0);
    }
    return NULL;
}
static void *race_read(void *a)
{
    (void)a;
    while (!__atomic_load_n(&t_race_stop, __ATOMIC_ACQUIRE)) {
        int on, by; unsigned muted;
        sct_state(0, &on, &muted, &by); sct_state(1, &on, &muted, &by);
        (void)sct_busy(0, RRP_KEY_PAD1); (void)sct_busy(1, RRP_KEY_BEATLOOP);
    }
    return NULL;
}
static void race(void)
{
    pthread_t a, b, c;
    __atomic_store_n(&t_race_stop, 0, __ATOMIC_RELEASE);
    pthread_create(&a, NULL, race_keys, NULL);
    pthread_create(&b, NULL, race_pause, NULL);
    pthread_create(&c, NULL, race_read, NULL);
    pthread_join(b, NULL);
    __atomic_store_n(&t_race_stop, 1, __ATOMIC_RELEASE);
    pthread_join(a, NULL); pthread_join(c, NULL);
    sct_pause(0); sct_reset(0, "race"); sct_reset(1, "race"); sct_bank(0, 0); sct_bank(1, 0);
}

static void extra_reset(int d)
{
    memset(&g_seen[d], 0, sizeof g_seen[d]);
    t_xinfo[d - 2] = (struct xd_info){ .state = XD_READY, .kind = 2, .id = 71, .gen = 9 };
    snprintf(t_xpath[d - 2], sizeof t_xpath[d - 2], "/media/song.wav");
    t_snapshot_rc[d - 2] = 0;
    sct_reset(d, "test"); sct_bank(d, 0);
}
static void extra_lifecycle(void)
{
    t_cfg_set("stems4", "on"); extra_reset(2);
    poll_extra(2, 0); uint32_t q = g_req[2].seq;
    CHECK(q == 1 && !g_req[2].unload && g_req[2].id == 71 && g_req[2].kind == 2 && !strcmp(g_req[2].path, "/media/song.wav"), "S4 a ready extra deck supplies one joined path/generation request");
    poll_extra(2, 0); CHECK(g_req[2].seq == q, "S4 an unchanged song does not load its bank again");
    t_xinfo[0].state = XD_PLAYING; poll_extra(2, 0); t_xinfo[0].state = XD_ENDED; poll_extra(2, 0);
    CHECK(g_req[2].seq == q, "S4 READY to PLAYING to ENDED is still the same song");
    t_snapshot_rc[0] = -1; t_xinfo[0].state = XD_LOADING; poll_extra(2, 0);
    CHECK(g_req[2].seq == q + 1 && g_req[2].unload, "S4 a new load releases the old bank before a stable path exists");
    t_xinfo[0].state = XD_READY; poll_extra(2, 0);
    CHECK(g_req[2].unload && !g_req[2].path[0], "S4 a refused path snapshot never requests a pathless bank");
    t_snapshot_rc[0] = 0; poll_extra(2, 0);
    CHECK(!g_req[2].unload && g_req[2].seq > q + 1 && !strcmp(g_req[2].path, "/media/song.wav"), "S4 the same generation retries once its path is stable");
    q = g_req[2].seq; t_xinfo[0].stick_goes = 1; poll_extra(2, 0); CHECK(g_req[2].unload && g_req[2].seq == q + 1, "S4 USB STOP: the song plays on, and the stem files are let go of");
    poll_extra(2, 0); CHECK(g_req[2].seq == q + 1, "S4 once is enough"); t_xinfo[0].stick_goes = 0; poll_extra(2, 0); CHECK(!g_req[2].unload, "S4 a song of a stick that stays has them");
    t_xinfo[0].state = XD_EMPTY; poll_extra(2, 0);
    CHECK(g_req[2].unload && sct_why_now(2) == SCW_NO_SONG, "S4 eject releases it and returns the controls");
    extra_reset(2); t_xinfo[0].state = XD_FAILED; poll_extra(2, 0);
    CHECK(sct_why_now(2) == SCW_GONE, "S4 a failed extra-deck song says why");
    t_cfg_set("stems4", "off"); t_xinfo[0].state = XD_READY; poll_extra(2, 0);
    CHECK(!ALD(g_dk[2].on) && !g_seen[2].state && sct_why_now(2) == SCW_NO_SONG, "S4 stems4 off releases only the extra-deck bank and controls");
}
static uint32_t t_block(void *r, uint32_t p, float *o, uint32_t n) { (void)r; (void)p; (void)o; return n; }
/* All mods off with a part muted: it fades back in the next blocks, so the mix is still asked for deck 1 until the banks are let go */
static void going_off(void)
{
    static float o[128]; const fn_stream was = g_orig; const uint32_t r0 = g_reader[0], p0 = g_play[0]; int asked[4];
    g_orig = t_block; __atomic_store_n(&g_reader[0], 0x1000, __ATOMIC_RELAXED); g_play[0] = tls(); t_live[0] = 1; __atomic_store_n(&g_go, 1, __ATOMIC_RELEASE);
    for (int off = 0; off < 4; off++) { __atomic_store_n(&g_off, off, __ATOMIC_RELEASE); t_mix_n = 0; h_stream((void *)0x1000, 44100, o, 64); asked[off] = t_mix_n; }
    CHECK(asked[0] == 64 && asked[1] == 64 && asked[2] == 64 && !asked[3], "F19 stems go off: deck 1's muted parts fade back before the mix is left alone, no hard cut");
    __atomic_store_n(&g_off, 0, __ATOMIC_RELEASE); __atomic_store_n(&g_go, 0, __ATOMIC_RELEASE); g_orig = was; __atomic_store_n(&g_reader[0], r0, __ATOMIC_RELAXED); g_play[0] = p0; t_live[0] = 0;
}
static void extra_audio(void)
{
    t_cfg_set("stems4", "on"); __atomic_store_n(&g_go_worker, 1, __ATOMIC_RELEASE); __atomic_store_n(&g_off, 0, __ATOMIC_RELEASE);
    memset(t_live, 0, sizeof t_live); t_live[2] = t_live[3] = 1; t_shift[2] = t_shift[3] = 100;
    float pcm[2 * SMX_MAXN]; for (unsigned i = 0; i < sizeof pcm / sizeof *pcm; i++) pcm[i] = (float)i + .25f;
    float was[2 * SMX_MAXN]; memcpy(was, pcm, sizeof pcm);
    t_reader = 1; t_hint_d = t_sync_d = t_mix_d = t_hint_j = t_sync_j = t_mix_j = -1; t_order = 0; t_mix_result = 1;
    int rc = xrr_stems4_read(0, 1000, pcm, 64);
    CHECK(rc == 1 && t_hint_d == 2 && t_hint_j == SMX_XD_AHEAD && t_hint_f == 900 && t_hint_n == 64 && t_sync_d == 2 && t_sync_j == SMX_XD_AHEAD && t_sync_p == 1000 && t_mix_d == 2 && t_mix_j == SMX_XD_AHEAD && t_mix_p == 1000 && t_mix_n == 64 && t_order == 123, "S4 extra work-ahead: converted hint, then stock capture, then its own mix slot");
    t_reader = 2; t_order = 0; xrr_stems4_read(1, 2000, pcm, 64);
    CHECK(t_sync_d == 3 && t_sync_j == SMX_XD_MT && t_mix_d == 3 && t_mix_j == SMX_XD_MT && t_order == 123, "S4 the other deck's Master Tempo has its own capture and mix slot");
    int calls = t_mix_n; t_cfg_set("stems4", "off"); rc = xrr_stems4_read(0, 3000, pcm, 64);
    CHECK(!rc && t_mix_n == calls && !memcmp(pcm, was, sizeof pcm), "S4 stems4 off on the very next call leaves the full mix untouched");
    t_cfg_set("stems4", "on"); __atomic_store_n(&g_off, 1, __ATOMIC_RELEASE); rc = xrr_stems4_read(0, 3000, pcm, 64);
    CHECK(!rc && t_mix_n == calls && !memcmp(pcm, was, sizeof pcm), "S4 stems/all-mods-off also gates playback immediately");
    __atomic_store_n(&g_off, 0, __ATOMIC_RELEASE); t_mix_n = 0;
    CHECK(!xrr_stems4_read(-1, 0, pcm, 64) && !xrr_stems4_read(2, 0, pcm, 64) && !xrr_stems4_read(0, -1, pcm, 64) && !xrr_stems4_read(0, 0, NULL, 64) && !xrr_stems4_read(0, 0, pcm, 0), "S4 invalid deck, position and output are refused as a whole");
    t_reader = 1; t_live[2] = t_live[3] = 1; t_mix_result = 1; t_miss_from = -1; t_mix_n = 0;
    float long_pcm[2 * 1500], source[2 * 1500];
    for (unsigned i = 0; i < sizeof long_pcm / sizeof *long_pcm; i++) long_pcm[i] = source[i] = (float)i / 100.f;
    t_mix_result = 0; CHECK(xrr_stems4_read(0, 0, long_pcm, 1500) == 0 && !t_mix_n, "S4 an oversized short-read entry fails closed without a provider call");
    t_mix_result = 1; t_miss_from = SMX_MAXN; memcpy(long_pcm, source, sizeof source); t_mix_n = 0; t_order = 0;
    CHECK(xrr_stems4_read_long(0, 0, source, long_pcm, 1500) == 0 && !memcmp(long_pcm, source, sizeof source) && t_mix_n == SMX_MAXN, "S4 a second-chunk cache miss restores the complete source, with no mixed prefix");
    t_miss_from = -1; t_mix_n = 0; t_order = 0; memcpy(long_pcm, source, sizeof source);
    CHECK(xrr_stems4_read_long(0, 0, source, long_pcm, 1500) == 1 && t_mix_n == 476 && t_mix_j == SMX_XD_AHEAD, "S4 a complete long read processes both bounded chunks");
    t_cfg_set("stems4", "off"); memcpy(long_pcm, source, sizeof source);
    CHECK(xrr_stems4_read_long(0, 0, source, long_pcm, 1500) == 0 && !memcmp(long_pcm, source, sizeof source), "S4 stems4 off during a long read restores the whole source block");
    t_cfg_set("stems4", "on");
    t_mix_n = 0;
    t_mix_result = 0;
    t_reader = 0; CHECK(!xrr_stems4_read(0, 0, pcm, 64) && !t_mix_n, "S4 an unregistered reader cannot borrow another reader's state");
    t_reader = 1; t_live[2] = 0; CHECK(!xrr_stems4_read(0, 0, pcm, 64) && !t_mix_n && !memcmp(pcm, was, sizeof pcm), "S4 guards and a missing bank never modify an earlier chunk");
    t_mix_result = 0;
}
static void extra_cues(void)
{
    t_cfg_set("stems4", "on"); g_attached[2] = 1; t_live[2] = 1; g_bank[2].frames = 50000; t_shift[2] = 100;
    for (int c = 0; c < STC_CUES; c++) t_raw_cues[c] = (uint32_t)(1000 + c * 100);
    t_raw_cues[7] = 49900; t_raw_cues[8] = 50000; t_cues_rc = 0; t_cues_set = 0; cues_tick(2, xrr_now_ms());
    int ok = t_cues_set == 1;
    for (int c = 0; c < STC_CUES; c++) if (c != 8 && t_cues[2][c] != t_raw_cues[c] - 100) ok = 0;
    CHECK(ok && t_cues[2][8] == STC_NOCUE && t_cues[2][7] == 49800, "S4 CUE, hot A-H and slip are all converted independently; an end position is absent");
    g_attached[2] = 0; t_live[2] = 0;
}
static void extra_controls(void)
{
    t_cfg_set("stems4", "on"); t_side[0] = 3; t_side[1] = 2; AST(g_ready, 1); AST(g_ctl_off, 0);
    sct_reset(2, "test"); AST(g_dk[2].inn, (uintptr_t)t_inn[0]); AST(g_dk[2].player, (uintptr_t)t_pl[0]); sct_bank(2, 1);
    int opened = sct_extra_key(0, RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN, 0);
    CHECK(opened && ALD(g_dk[2].on) && !ALD(g_dk[0].on) && sct_busy(0, RRP_KEY_BEATLOOP), "S4 the lent left side opens Deck 3, not stock Deck 1");
    CHECK(sct_extra_key(0, RRP_KEY_BEATLOOP, 1, RRP_OP_UP, 0), "S4 its BEAT LOOP release stays ours");
    CHECK(sct_extra_key(0, RRP_KEY_PAD1, 1, RRP_OP_DOWN, 0) && sct_extra_key(0, RRP_KEY_PAD1, 1, RRP_OP_UP, 0) && smx_get_levels(2) == SMX_LEVELS(0, 100, 100) && smx_get_levels(0) == SMX_FULL, "S4 a lent pad mutes Deck 3's voice alone");
    CHECK(!sct_extra_key(0, RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN, 0) && !ALD(g_dk[2].on), "S4 the next BEAT LOOP leaves the pads and passes to deckc");
    CHECK(!sct_extra_key(0, RRP_KEY_BEATLOOP, 1, RRP_OP_UP, 0), "S4 its new press and release belong to deckc");
    sct_bank(2, 1); sct_extra_key(0, RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN, 0);
    t_padmode = DC_PADS_HOT; CHECK(sct_extra_key(0, RRP_KEY_HOTCUE, 1, RRP_OP_DOWN, 0) && !ALD(g_dk[2].on) && sct_extra_key(0, RRP_KEY_HOTCUE, 1, RRP_OP_UP, 0), "S4 HOT CUE already active leaves stems without changing its page, release kept");
    int on, by; unsigned muted; sct_state(-1, NULL, NULL, NULL); sct_state(STM_DECKS, &on, &muted, &by);
    struct sct_part part; sct_part(-1, -1, &part); sct_part(STM_DECKS, SCP_PARTS, &part);
    CHECK(!on && !muted && !by && !sct_held(-1) && !sct_turn(-1, 1) && !sct_plays_only(-1) && sct_all_on(-1) && part.level == 100 && !part.off, "S4 invalid public control indices have bounded, inert answers");
    sct_reset(2, "test"); sct_bank(2, 0); t_side[0] = 1;
}
int main(void)
{
    bounds();
    /* The first page or a later refill failed after the controls came up. */
    g_attached[0] = 1;
    sct_bank(0, 1);
    sct_why(0, SCW_THERE);
    AST(g_dk[0].on, 1);
    sct_set_muted(0, 1, "test");
    check_cache(0);
    CHECK(!g_attached[0] && !sct_busy(0, RRP_KEY_BEATLOOP) && sct_why_now(0) == SCW_REFUSED
          && smx_get_levels(0) == SMX_FULL && !sct_heard(0), "A refused page returns the pads and the full mix");
    g_attached[0] = 1;
    sct_why(0, SCW_LOOKING);
    g_req[0].seq = 1;
    check_cache(0);
    CHECK(sct_why_now(0) == SCW_LOOKING, "An older page failure leaves the next load alone");
    g_req[0].seq = 0;
    sct_why(0, SCW_NO_SONG);
    /* F18: each thing the start needs fails in turn */
    int base = 0, rc;
    for (int d = 0; d < 2; d++) {                              /* the player records, before any thread */
        U32(t_pl[d], 0) = UIP_VTBL; U32(t_pl[d], UIP_INNARDS) = (uintptr_t)t_inn[d]; U8(t_pl[d], UIP_CH) = (uint8_t)(d + 1);
        U32(t_inn[d], 0) = PI_VTBL; U8(t_inn[d], PI_DECK_BYTE) = (uint8_t)(d + 1); U32(t_inn[d], PI_PADLIST) = (uintptr_t)t_inn[d] + PI_PADLIST;
    }
    stock(); t_th_n = 0; t_th_fail = 1; rc = st_init(); t_th_fail = 0;
    CHECK(rc != 0 && is_stock() && live_after(500, base) == base, "F18 the first thread cannot be made: refused, no hook, no thread");
    base = live_after(0, base);
    stock(); t_slot[2] = 1; rc = st_init(); t_slot[2] = UIP_ORIG_LED;
    CHECK(rc != 0 && is_stock() && live_after(500, base) == base, "F18 the LED slot is not stock: refused, no stems hook, no thread left");
    base = live_after(0, base);
    stock(); t_slot[1] = 1; rc = st_init(); t_slot[1] = KM_ORIG_ONKEY;
    CHECK(rc != 0 && is_stock() && live_after(500, base) == base, "F18 the key slot is not stock: the same");
    base = live_after(0, base);
    stock(); t_th_n = 0; t_th_fail = 2; rc = st_init(); t_th_fail = 0;
    CHECK(rc != 0 && is_stock() && live_after(500, base) == base, "F18 the second thread cannot be made: the same");
    key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN); CHECK(g_nonkeyfn == 0 && !sct_busy(0, RRP_KEY_BEATLOOP), "F18 after a refusal the keys have no stems handler");
    base = live_after(0, base);
    /* The cue fixture owns the worker's bank and cue cache until the worker starts. */
    extra_cues();
    g_bank[2].frames = 0;
    t_cfg_set("stems4", "off");
    stock(); rc = st_init(); CHECK(rc == 0 && !is_stock() && g_nonkeyfn == 1 && live_after(100, base + 2) == base + 2, "F18 all stock: stems start, hooks in, two threads");

    /* no song has stems: both threads sleep, and wake up for a song and for a key */
    usleep(1300000); int s0 = __atomic_load_n(&t_sleeps, __ATOMIC_SEQ_CST); usleep(500000); s0 = __atomic_load_n(&t_sleeps, __ATOMIC_SEQ_CST) - s0;
#ifdef SYS_futex
    CHECK(s0 <= 2, "W1 no stems, no key: they do not look around 150 times a second");
#endif
    printf("     %d times in half a second\n", s0);
    int slow = 0; for (int i = 0; i < 5; i++) { int want = __atomic_load_n(&t_unloads, __ATOMIC_SEQ_CST) + 1; ask(1, 7, 2, 1, ""); int ms = 0; while (__atomic_load_n(&t_unloads, __ATOMIC_SEQ_CST) < want && ms < 900) { usleep(1000); ms++; } if (ms > slow) slow = ms; usleep(100000); }
    printf("     a song is seen after %d ms at most\n", slow); CHECK(slow < 150, "W2 a song comes: the worker has it at once");

    /* F05: the short press */
    for (int d = 0; d < 2; d++) { AST(g_dk[d].inn, (uintptr_t)t_inn[d]); AST(g_dk[d].player, (uintptr_t)t_pl[d]); }
    CHECK(!g_dk[0].on && !g_dk[1].on, "F05 no key pressed: no deck enters stems mode on its own");
    sct_bank(0, 1); sct_bank(1, 1);
    int down = key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN);
    CHECK(down && ALD(g_dk[0].on) && ALD(g_dk[1].on), "F05 one press opens stems on both decks");
    CHECK(key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP), "F05 the release stays ours");
    sct_reset(0, "test"); sct_reset(1, "test"); sct_bank(0, 1); sct_bank(1, 1);
    for (int who = 0; who < 3; who++) {
        t_side[1] = who == 0 ? 4 : 2; t_smp[1] = who == 1; t_gro[1] = who == 2;
        down = key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN); key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP);
        CHECK(down == 1 && ALD(g_dk[0].on) && !ALD(g_dk[1].on), who == 0 ? "F06 the right side works Deck 4: BEAT LOOP 1 opens stems on deck 1 alone" : who == 1 ? "F06 its pads are the sample pad's: the same" : "F06 its pads are the Groovebox's: the same");
        sct_reset(0, "test"); sct_reset(1, "test"); sct_bank(0, 1); sct_bank(1, 1);
    }
    t_side[1] = 2; t_smp[1] = t_gro[1] = 0; key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN); key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP);
    down = key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN);
    CHECK(down == 78 && !ALD(g_dk[0].on) && ALD(g_dk[1].on) && key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP) == 78, "F05 the next press and release are stock on that deck");
    sct_reset(1, "test"); sct_bank(1, 0);
    CHECK(key(RRP_KEY_BEATLOOP, 2, RRP_OP_DOWN) == 78 && key(RRP_KEY_BEATLOOP, 2, RRP_OP_UP) == 78 && !ALD(g_dk[0].on), "F05 no bank: the player keeps that press");
    key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN);
    sct_reset(0, "track load");
    CHECK(key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP) && !ALD(g_dk[0].on), "F05 a load gives the pads back and the release stays ours");
    key(RRP_KEY_BEATLOOP, 1, RRP_OP_DOWN); key(RRP_KEY_BEATLOOP, 1, RRP_OP_UP);
    CHECK(two_kept(), "F05 two kept pad-mode presses: both releases stay stems'");
    pad_keys();

    /* the stick goes and the song plays on from memory (src/mods/keep): the stems files must be closed, or they hold the stick */
    t_rec_state = 18; st_poll(); uint32_t q = g_req[0].seq; int loads = !g_req[0].unload; st_poll(); st_poll(); CHECK(loads && g_req[0].id == 7 && g_req[0].seq == q, "K1 a song is loaded: the worker is asked for its stems, once");
    t_alone = 1; st_poll(); CHECK(g_req[0].unload && g_req[0].seq == q + 1, "K2 its stick goes: for stems it is unloaded, although the deck keeps it"); st_poll(); st_poll(); CHECK(g_req[0].seq == q + 1, "K3 once");
    t_rec_state = 7; st_poll(); t_rec_state = 18; t_alone = 0; st_poll(); CHECK(!g_req[0].unload && g_req[0].seq == q + 2, "K4 the next song has its stems again"); t_rec_state = 0;
    extra_lifecycle(); extra_audio(); going_off(); extra_controls();
    race();
    CHECK(1, "R1 keys, stems = off and readers at the same moment (what counts here is the race checker)");
    RESULT();
}
