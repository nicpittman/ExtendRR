/* host_stemmix_test.c -- ExtendRR: the stems mix (src/mods/stems/stemmix.c) while others change its settings: the worker brings in a track, the key
 * thread mutes, a test changes the way of mixing. Four sound threads mix meanwhile. The sound may never wait, and never mix with one track's shift and
 * another's level. ThreadSanitizer (tools/test_host.sh on Linux) sees whether two threads touch one word unprotected.
 * How a mixed-up pair is heard here: track A has shift 0 and level 1, its stems are 8000 where it is played; track B has shift 50000 and twice the level,
 * its stems are 4000. With two stems on, each gives the same loudness as the player's own sound; A's shift with B's level gives the double, the other way
 * round the half. Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#define HOST_U32
#include "host.h"
#include "../src/mods/stems/stemmix.c"
#define POS 100000u
#define LOUD (16000.0f / 32768.0f)
int stc_read(int d, int r, uint32_t f, uint32_t n, int16_t *out) { (void)d; (void)r; for (uint32_t i = 0; i < 2 * n; i++) out[i] = f >= 75000u ? 8000 : 4000; return 0; }

static int t_stop; static unsigned long t_bad, t_calls, t_mixed; static float t_worst = LOUD;
static float call(int d, int j)                                     /* one block of the player's sound through the mix: the sample farthest from it */
{
    float out[128], far = LOUD;
    for (int i = 0; i < 128; i++) out[i] = LOUD;
    int mixed = smx_process_at(d, j, POS, out, 64);
    if (mixed) __atomic_fetch_add(&t_mixed, 1, __ATOMIC_RELAXED);
    for (int i = 0; i < 128; i++) if (fabsf(out[i] - LOUD) > fabsf(far - LOUD)) far = out[i];
    return far;
}
static void track(int d, int b) { smx_attach(d, b ? 50000 : 0, b ? 0.5f : 1.0f); smx_confirm(d, b ? 50000 : 0); }
static void *sound(void *a)
{
    int d = (int)(intptr_t)a >> 1, j = (int)(intptr_t)a & 1;
    while (!__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE)) {
        float v = call(d, j) / LOUD;
        /* a fade goes from the player's sound with all three stems at 1 to two of them: at most 1.125; 1.3 with a second one on top */
        if (v < 0.8f || v > 1.45f) { if (!__atomic_fetch_add(&t_bad, 1, __ATOMIC_RELAXED)) t_worst = v; }
        __atomic_fetch_add(&t_calls, 1, __ATOMIC_RELAXED);
    }
    return NULL;
}
static void *worker(void *a) { (void)a; for (int i = 0; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); i++) { track(i & 1, i >> 1 & 1); if (i % 8 == 7) usleep(50); } return NULL; }
static void *keys(void *a) { (void)a; static const unsigned two[3] = { 6, 5, 3 }; for (int i = 0; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); i++) { smx_audible(i & 1, two[i % 3]); usleep(200); } return NULL; }

/* the levels: at full the player's own block bit for bit, also after they were down; else the square of the percent, and never a step */
static void levels(void)
{
    static const uint32_t L[] = { SMX_LEVELS(50, 100, 100), SMX_LEVELS(100, 5, 0), SMX_FULL, SMX_LEVELS(0, 0, 0), SMX_LEVELS(95, 100, 100), SMX_LEVELS(100, 0, 100), SMX_FULL };
    char t[200]; const float s = 8000.0f / 32768.0f;
    for (int mode = SMX_DIFF; ; mode = SMX_SUM) {
        float last = LOUD, most = 0, off = 0; int same = 1, blocks = 0; const char *nm = mode == SMX_SUM ? "sum" : "difference";
        smx_mode(mode); smx_levels(0, SMX_FULL); track(0, 0); for (int i = 0; i < 12; i++) call(0, 0);
        for (unsigned i = 0; i < sizeof L / sizeof *L; i++) {
            smx_levels(0, L[i]);
            if (i % 2) smx_levels(0, SMX_LEVELS(SMX_LEVEL(L[i], 0), 200, SMX_LEVEL(L[i], 2))), smx_levels(0, L[i]);      /* more than all of it is all of it, and the last word counts */
            float out[128], ref[128]; int rc = 0;
            for (int b = 0; b < 12; b++, blocks++) {
                for (int k = 0; k < 128; k++) out[k] = ref[k] = LOUD;
                rc = smx_process_at(0, 0, POS + 64u * (unsigned)b, out, 64);
                for (int k = 0; k < 64; k++) { float d = fabsf(out[2 * k] - last); if (d > most) most = d; last = out[2 * k]; }
            }
            float g[3], want; for (int r = 0; r < 3; r++) { float p = (float)SMX_LEVEL(L[i], r) / 100.0f; g[r] = p * p; }
            want = L[i] == SMX_FULL ? LOUD : mode == SMX_SUM ? s * (g[0] + g[1] + g[2]) : LOUD - s * (3 - g[0] - g[1] - g[2]);
            if (fabsf(last - want) > off) off = fabsf(last - want);
            if (L[i] == SMX_FULL && (rc || memcmp(out, ref, sizeof out))) same = 0;
        }
        snprintf(t, sizeof t, "X6 levels, by the %s: all at 100 is the player's own block bit for bit, also after they were down", nm); CHECK(same, t);
        snprintf(t, sizeof t, "X7 levels, by the %s: each part has the square of its percent (%.6f off at most)", nm, off); CHECK(off < 1e-5f, t);
        float bound = (fabsf(LOUD - 0) + 3 * s) / SMX_FADE;             /* the share of the stems and the three gains, all moving at once */
        snprintf(t, sizeof t, "X8 levels, by the %s: %d blocks, the largest step from one sample to the next %.5f of %.5f allowed", nm, blocks, most, bound); CHECK(most <= bound + 1e-6f, t);
        if (mode == SMX_SUM) break;
    }
    unsigned need; smx_mode(SMX_SUM); smx_levels(0, SMX_LEVELS(50, 0, 100)); need = smx_roles_needed(0); smx_mode(SMX_DIFF);
    CHECK(need == 5 && smx_roles_needed(0) == 3 && smx_get_audible(0) == 5, "X9 levels: what is heard at all is read for the sum, what is not at full for the difference");
    smx_levels(0, SMX_FULL); CHECK(!smx_roles_needed(0), "X9 levels: nothing is read when all are at full");
    smx_mode(SMX_SUM);
}

int main(void)
{
    char t[160]; struct smx_stats st;
    levels();
    smx_audible(2, 6); track(2, 0); for (int i = 0; i < 8; i++) call(2, 0);
    CHECK(fabsf(call(2, 0) - LOUD) < 1e-4f && smx_frame(2, POS) == POS, "X10 deck 3: its own shift, levels and confirmed mix");
    smx_audible(3, 6); track(3, 1); for (int i = 0; i < 8; i++) call(3, 0);
    CHECK(fabsf(call(3, 0) - LOUD) < 1e-4f && smx_frame(3, POS) == POS - 50000 && smx_frame(4, POS) == POS, "X11 deck 4 independent of deck 3; deck 5 refused");
    smx_audible(0, 6); track(0, 0); for (int i = 0; i < 8; i++) call(0, 0);
    CHECK(fabsf(call(0, 0) - LOUD) < 1e-4f && smx_frame(0, POS) == POS, "X1 track A: two stems, as loud as the player's sound");
    track(0, 1); smx_get_stats(0, &st); uint32_t w = st.waiting; for (int i = 0; i < 8; i++) call(0, 0);
    smx_get_stats(0, &st); CHECK(fabsf(call(0, 0) - LOUD) < 1e-4f && smx_frame(0, POS) == POS - 50000 && st.waiting == w, "X2 track B at once after it: its own shift and level");
    /* the worker stops in the middle of bringing in a track, for ever: the sound has the player's own, in the same time as always */
    __atomic_store_n(&g_md[0].live, 0, __ATOMIC_RELAXED); __atomic_store_n(&g_md[0].shift, 0, __ATOMIC_RELAXED);
    float out[128], ref[128]; for (int i = 0; i < 128; i++) out[i] = ref[i] = (float)i / 500.0f;
    CHECK(smx_process_at(0, 0, POS, out, 64) == 0 && !memcmp(out, ref, sizeof ref), "X3 a worker that is stopped half way: the player's own sound, untouched");
    smx_confirm(0, 0); smx_attach(0, 0, 1.0f); smx_confirm(0, 0);
    smx_mode(SMX_DIFF); smx_audible(0, SMX_ALL); for (int i = 0; i < 8; i++) call(0, 0);
    memcpy(out, ref, sizeof ref); CHECK(smx_process_at(0, 0, POS, out, 64) == 0 && !memcmp(out, ref, sizeof ref), "X4 the other way of mixing, all stems on: untouched");
    smx_mode(SMX_SUM); smx_audible(0, 6); smx_audible(1, 6); track(1, 1); smx_clear_stats(0); smx_clear_stats(1); t_mixed = 0;

    pthread_t s[4], a, b; for (intptr_t i = 0; i < 4; i++) pthread_create(&s[i], NULL, sound, (void *)i);
    pthread_create(&a, NULL, worker, NULL); pthread_create(&b, NULL, keys, NULL);
    for (int i = 0; i < 150; i++) { usleep(10000); smx_get_stats(i & 1, &st); if (i % 10 == 0) smx_clear_stats(i / 10 & 1); }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(a, NULL); pthread_join(b, NULL); for (int i = 0; i < 4; i++) pthread_join(s[i], NULL);
    snprintf(t, sizeof t, "X5 four sound threads, %lu blocks, %lu of them mixed, while tracks and mutes change: %lu wrong (the first %.2f times as loud)", t_calls, t_mixed, t_bad, t_bad ? t_worst : 1.0f);
    CHECK(t_calls > 1000 && t_mixed > 100 && !t_bad, t);
    RESULT();
}
