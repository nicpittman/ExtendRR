/* host_xdstems_test.c -- ExtendRR: extra-deck stems adapter, real xd_stems/xd_hop code.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The source window and landings are fixed samples. The provider records song
 * positions and adds a reader/deck marker. Checks cover plain reads, landing
 * reads, a joint's two pieces before its crossfade, bounded failures and two
 * concurrent reader identities. No firmware, decoder or stems bank is needed.
 */
#include "host.h"
#include "../src/mods/decks/xd_int.h"

struct xd_deck xd_deck[XD_MAX];
static int t_calls, t_fail, t_long_calls, t_long_fail_at, t_long_return;
static int t_long_seen[8], t_long_pos[8], t_long_n[8];
static _Thread_local int t_reader_tag;
static int t_tag[64], t_x[64], t_pos[64], t_n[64];
static float t_before[64];

int xrr_stems4_read_long(int x, int32_t pos, const float *source, float *out, uint32_t n)
{
    int at = t_long_calls++;
    if (at < 8) { t_long_seen[at] = 1; t_long_pos[at] = pos; t_long_n[at] = (int)n; }
    if (t_long_fail_at >= 0 && at >= t_long_fail_at) { memcpy(out, source, (size_t)n * 2 * sizeof *out); return t_long_return; }
    for (uint32_t i = 0; i < 2 * n; i++) out[i] += (float)(t_reader_tag + 10 * x);
    return 1;
}

int xrr_stems4_read(int x, int32_t pos, float *out, uint32_t n)
{
    int at = __atomic_fetch_add(&t_calls, 1, __ATOMIC_RELAXED);
    if (at < 64) { t_tag[at] = xd_stems_reader(x); t_x[at] = x; t_pos[at] = pos; t_n[at] = (int)n; t_before[at] = out[0]; }
    if (t_fail) return 0;
    if (!out || !n) return 0;
    float mark = (float)(xd_stems_reader(x) + 10 * x);
    for (uint32_t i = 0; i < 2 * n; i++) out[i] += mark;
    return 1;
}


int xd_win_read(void *deck, int32_t from, xd_f2 *out, int n)
{
    struct xd_deck *k = deck;
    if (from < 0 || n < 0) return -1;
    for (int i = 0; i < n; i++) out[i] = k->win ? k->win[from + i] : (xd_f2){ (float)(from + i), (float)(from + i) };
    return n;
}
int xd_win_has(const struct xd_deck *k, int32_t from, int32_t to) { (void)k; (void)from; (void)to; return 1; }
int64_t xd_clock(void) { return (int64_t)h_now() * 1000; }
long xd_us(void) { return xd_clock(); }
int xd_dec_read44(struct xd_dec *d, uint32_t from, xd_f2 *out, int n) { (void)d; (void)from; (void)out; (void)n; return n; }
int xd_first_sound(int x, int32_t from, int n, float level, int32_t *at) { (void)x; (void)from; (void)n; (void)level; (void)at; return 0; }

static int t_pthread_equal(pthread_t a, pthread_t b) { return a == b; }
#define pthread_equal t_pthread_equal
#include "../src/mods/decks/xd_stems.c"
#include "../src/mods/decks/xd_hop.c"
#undef pthread_equal

static void setup(struct xd_deck *k)
{
    memset(k, 0, sizeof *k);
    k->t.owner = pthread_self();
    k->h.np = 1; k->h.p[0] = (struct xd_piece){ .to = -1, .back = -1 };
    k->h.read_to = -FAR;
}
static void plain_reads(void)
{
    setup(&xd_deck[0]); xd_f2 out[SMX_MAXN + 8], was[SMX_MAXN + 8];
    t_calls = 0; t_reader_tag = 1; t_fail = 0;
    CHECK(xd_hop_read(&xd_deck[0], 20, out, 64) == 64 && t_calls == 1 && t_pos[0] == 20 && t_n[0] == 64 && t_tag[0] == 1, "XA plain hop read maps the line to its song position and work-ahead identity");
    int same = 1; for (int i = 0; i < 64; i++) if (out[i].l != 21.f + i || out[i].r != 21.f + i) same = 0;
    CHECK(same, "XA the provider changes the validated window block once, by its marker");
    t_calls = 0; memset(out, 0x5a, sizeof out); memcpy(was, out, sizeof was);
    xd_stems_begin(&xd_deck[0]);
    CHECK(xd_stems_plain(&xd_deck[0], -1, out, 2) == -1 && t_calls == 0 && !memcmp(out, was, sizeof was), "XA a wholly negative plain read is refused without a provider call or changed prefix");
    CHECK(xd_stems_plain(&xd_deck[0], 0, out, 0) == 0 && t_calls == 0, "XA a zero-length read is inert");
    t_long_calls = 0; t_long_fail_at = -1; memset(out, 0x5a, sizeof out); memcpy(was, out, sizeof was);
    xd_stems_begin(&xd_deck[0]);
    t_calls = 0;
    CHECK(xd_stems_plain(&xd_deck[0], 0, out, SMX_MAXN + 1) == SMX_MAXN + 1 && t_calls == 0 && t_long_calls == 1 && t_long_n[0] == SMX_MAXN + 1, "XA a long read is offered transactionally, not mixed in unguarded 256-frame chunks");
    t_fail = 1; t_calls = 0; memset(out, 0x5a, sizeof out);
    t_long_calls = 0; t_long_fail_at = -1;
    xd_stems_begin(&xd_deck[0]);
    int rref = xd_stems_plain(&xd_deck[0], 0, out, SMX_MAXN);
    memcpy(was, out, sizeof was);
    CHECK(rref == SMX_MAXN && t_calls == 1 && t_long_calls == 0 && !memcmp(out, was, sizeof was), "XA a provider refusal leaves the entire bounded block at stock");
    xd_deck[0].h.p[0].to = 0; t_fail = 0; t_calls = 0; memset(out, 0, sizeof out);
    CHECK(xd_hop_read(&xd_deck[0], -1, out, 2) == 2 && out[0].l == 0 && out[1].l == 1 && t_calls == 1, "XA the negative prefix stays silent; only the following nonnegative frame reaches stems");
}
static void landing_and_joint(void)
{
    setup(&xd_deck[0]);
    static xd_f2 land[256];
    for (int i = 0; i < 256; i++) land[i] = (xd_f2){ 1000.f + i, 2000.f + i };
    xd_deck[0].h.land[8] = (struct xd_land){ .s = land, .at = 500, .n = 256, .st = READY };
    xd_f2 out[64]; t_calls = 0; t_reader_tag = 1; t_fail = 0;
    xd_stems_begin(&xd_deck[0]);
    xd_hop_lock(&xd_deck[0]); song(&xd_deck[0], 510, out, 4); xd_hop_unlock(&xd_deck[0]);
    CHECK(t_calls == 1 && t_pos[0] == 510 && t_n[0] == 4 && out[0].l == 1011.f && out[0].r == 2011.f, "XA a predecoded landing is processed during playback at its own position");
    t_calls = 0; xd_dec_read44(&xd_deck[0].d, 510, out, 4); xd_first_sound(0, 510, 4, .1f, NULL);
    CHECK(t_calls == 0, "XA decoder fills and AUTO CUE never pass through the stems adapter");

    /* One piece ends at line 256, the next starts at song 600. The landing
     * holds the incoming pre-roll 344..599. Its last frame is 599; the new
     * piece's frame 600 comes from the window. */
    setup(&xd_deck[0]); xd_deck[0].h.np = 2;
    xd_deck[0].h.p[0] = (struct xd_piece){ .v = 0, .r = 0, .to = 8, .back = -1, .cue = -1 };
    xd_deck[0].h.p[1] = (struct xd_piece){ .v = 256, .r = 600, .to = 8, .back = -1, .cue = -1 };
    xd_deck[0].h.land[8] = (struct xd_land){ .s = land, .at = 344, .n = 256, .st = READY };
    t_calls = 0; t_reader_tag = 1; t_fail = 0;
    struct run u0 = run_at(&xd_deck[0].h, 255);
    int32_t ff = u0.before < XD_FADE && u0.before + u0.n < XD_FADE ? u0.before + u0.n : XD_FADE;
    float w0 = ((float)(ff - 1) + .5f) / (float)ff;
    int jr = xd_hop_read(&xd_deck[0], 255, out, 2);
    CHECK(jr == 2 && t_calls == 3, "XA a joint processes its outgoing and incoming pieces independently");
    float a0 = 256.f + (float)(1256.f - 256.f) * w0;
    float a1 = 601.f;
    CHECK(fabsf(out[0].l - a0) < .001f && fabsf(out[1].l - a1) < .001f && t_pos[0] == 255 && t_pos[1] == 599 && t_pos[2] == 600, "XA joint crossfade arithmetic uses transformed old/incoming PCM in the right order");
}
struct race_arg { int x, tag; uint64_t bad, calls; };
static void *reader(void *p)
{
    struct race_arg *a = p; t_reader_tag = a->tag;
    g_stm_slot = a->tag;
    xd_stems_begin(&xd_deck[a->x]);
    for (int i = 0; i < 2000; i++) {
        xd_f2 out[64];
        if (xd_hop_read(&xd_deck[a->x], i * 64, out, 64) != 64) a->bad++;
        float want = (float)(i * 64 + g_stm_slot + 10 * a->x);
        for (int j = 0; j < 64; j++) if (out[j].l != want + j || out[j].r != want + j) a->bad++;
        a->calls++;
    }
    return NULL;
}
static volatile int t_other_live, t_other_stop;
static void *other_owner(void *arg) { (void)arg; __atomic_store_n(&t_other_live, 1, __ATOMIC_RELEASE); while (!__atomic_load_n(&t_other_stop, __ATOMIC_ACQUIRE)) usleep(1000); return NULL; }
static void reader_switch(void)
{
    setup(&xd_deck[0]); xd_f2 out[64]; t_calls = 0; t_fail = 0; t_reader_tag = 1; g_stm_line = NULL; g_stm_slot = 0;
    pthread_t other; pthread_create(&other, NULL, other_owner, NULL);
    while (!__atomic_load_n(&t_other_live, __ATOMIC_ACQUIRE)) usleep(1000);
    xd_deck[0].t.owner = pthread_self();
    CHECK(xd_stems_reader(0) == 0, "XA a decoder thread is not a playback reader before hop entry");
    xd_hop_read(&xd_deck[0], 0, out, 64);
    CHECK(t_calls == 1 && t_tag[0] == 1, "XA a plain read takes the work-ahead identity");
    xd_deck[0].t.owner = other;
    xd_deck[0].h.p[0].to = 8;                       /* segmented: registration stays through this read */
    xd_deck[0].h.np = 2; xd_deck[0].h.p[1] = (struct xd_piece){ .v = 128, .r = 128, .to = 8, .back = -1, .cue = -1 };
    xd_hop_read(&xd_deck[0], 64, out, 64);
    CHECK(t_calls == 2 && t_tag[1] == 2 && xd_stems_reader(0) == 2, "XA the next Master Tempo read cannot inherit the work-ahead identity");
    xd_deck[0].t.owner = pthread_self(); xd_hop_read(&xd_deck[0], 128, out, 64);
    CHECK(t_calls == 3 && t_tag[2] == 1 && xd_stems_reader(0) == 1, "XA returning to work-ahead restores its own identity");
    __atomic_store_n(&t_other_stop, 1, __ATOMIC_RELEASE); pthread_join(other, NULL);
}
static void concurrent(void)
{
    setup(&xd_deck[0]); setup(&xd_deck[1]); t_calls = 0; t_fail = 0; t_long_calls = 0; t_long_fail_at = -1;
    xd_deck[0].t.owner = xd_deck[1].t.owner = pthread_self();
    struct race_arg a[4] = { { 0, 1 }, { 0, 2 }, { 1, 1 }, { 1, 2 } }; pthread_t th[4];
    for (int i = 0; i < 4; i++) pthread_create(&th[i], NULL, reader, &a[i]);
    uint64_t bad = 0; for (int i = 0; i < 4; i++) { pthread_join(th[i], NULL); bad += a[i].bad; }
    (void)th;
    CHECK(!bad && t_calls == 8000, "XA two decks, work-ahead and Master Tempo concurrently: every block keeps its own deck/reader marker");
}
int main(void)
{
    plain_reads(); landing_and_joint(); reader_switch(); concurrent(); RESULT();
}
