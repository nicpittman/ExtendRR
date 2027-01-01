/* host_codelock_test.c -- ExtendRR: patches and hooks that several threads put in at the same moment (src/core/xrr_core.c, xrr_hook.c, xrr_leds.c, xrr_master.c, and
 * two modules that write words of the player's code by themselves: screen.c, wave_quick.c). Until December 2026 nothing kept them apart:
 *  - two threads with a hook each could take the same place in our hook page: one player function then ran the other one's hook;
 *  - one thread could close a page between another's mprotect() and its store. On the player that store is a SIGSEGV, and the player is gone.
 * The stand-in for mprotect knows who has which page open, and gives the processor away after each call, as a thread can lose it there.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include "host.h"
#define THREADS 8
#define ROUNDS 60
static struct { uintptr_t page; int by; } t_open[64];      /* the pages that are or were open, and who has them open now */
static int t_shut, t_two;                           /* a page was closed under somebody else; two had one open at once */
static __thread int t_me;
static int t_fail_write;
static int t_map(void *a, size_t n, int prot)
{
    if ((prot & PROT_WRITE) && t_fail_write && !--t_fail_write) return -1;
    const uintptr_t page = (uintptr_t)a; int k = -1; (void)n;
    for (int i = 0; i < 64 && k < 0; i++) {
        uintptr_t none = 0;
        if (__atomic_compare_exchange_n(&t_open[i].page, &none, page, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED) || none == page) k = i;
    }
    const int was = __atomic_exchange_n(&t_open[k].by, prot & PROT_WRITE ? t_me : 0, __ATOMIC_RELAXED);
    if (was && was != t_me) __atomic_add_fetch(prot & PROT_WRITE ? &t_two : &t_shut, 1, __ATOMIC_RELAXED);
    usleep(20);
    return 0;
}
#define HOST_MPROTECT t_map
#include "host_core.h"

/* the player's mixer lights, its waveform's call, and two pages full of its code */
static void t_lights(void *m, void *ls) { (void)m; (void)ls; }
#undef MX_SLOT_LED
#undef MX_ORIG_LED
#define MX_SLOT_LED ((uintptr_t)&t_slot[2])
#define MX_ORIG_LED ((uintptr_t)t_lights)
static uintptr_t t_code[1024] __attribute__((aligned(16384)));      /* 8 bytes each here: two pages of 4 KB, as our code counts them */
#undef WQ_SITE
#define WQ_SITE ((uintptr_t)&t_code[40])
int rrp_peek(uintptr_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
#undef TALKOVER_CALL
#undef A_TALKOVER_ATT
#define TALKOVER_CALL ((uintptr_t)&t_code[600])
#define A_TALKOVER_ATT ((uintptr_t)&t_code[610])
#define mprotect t_map
#include "../src/core/xrr_hook.c"
#include "../src/core/xrr_leds.c"
#define g_orig m_orig                             /* xrr_leds.c and xrr_hook.c have some of these names too */
#define g_used m_used
#include "../src/core/xrr_master.c"
#undef g_orig
#undef g_used
#include "../src/mods/wave/wave_quick.c"
#include "../src/mods/screen/screen.c"
#undef mprotect

/* all threads at once, ROUNDS times: before() alone, then each thread its part, then after() alone */
static int t_gate, t_round; static void (*t_part)(int who);
static void meet(int all) { const int r = __atomic_load_n(&t_round, __ATOMIC_ACQUIRE); if (__atomic_add_fetch(&t_gate, 1, __ATOMIC_ACQ_REL) == all) { __atomic_store_n(&t_gate, 0, __ATOMIC_RELAXED); __atomic_add_fetch(&t_round, 1, __ATOMIC_RELEASE); } else while (__atomic_load_n(&t_round, __ATOMIC_ACQUIRE) == r) usleep(1); }
static void *one(void *a) { t_me = 1 + (int)(intptr_t)a; meet(THREADS); t_part(t_me - 1); return NULL; }
static void together(void (*part)(int))
{
    pthread_t t[THREADS]; t_part = part;
    for (int i = 0; i < THREADS; i++) pthread_create(&t[i], NULL, one, (void *)(intptr_t)i);
    for (int i = 0; i < THREADS; i++) pthread_join(t[i], NULL);
}

static uintptr_t t_hooks[1024] __attribute__((aligned(16384)));     /* our hook page */
static int t_rc[THREADS]; static void *t_orig[THREADS];
#define FN(who) ((void *)(uintptr_t)(0x10000 + 16 * (who)))        /* never called: each its own number */
#define CALLEE ((uintptr_t)&t_code[1000])
#define FIRST 0xe92d4010u                         /* push {r4, lr} */
static uintptr_t *site(int who) { return &t_code[64 + 8 * who]; }
static uintptr_t *leads_to(const uintptr_t *at) { return (uintptr_t *)((uintptr_t)(at + 0) + 8 + (uintptr_t)(((long)(int32_t)((unsigned)*at << 8) >> 8) * 4)); }
static void fresh(void)
{
    memset(t_code, 0, sizeof t_code); memset(t_hooks, 0, sizeof t_hooks);
    for (int w = 0; w < THREADS; w++) { t_rc[w] = -9; t_orig[w] = NULL; *site(w) = w & 1 ? bl_word((uintptr_t)site(w), CALLEE) : FIRST; site(w)[1] = 0x1111; }
    g_page = t_hooks; g_used = 0;
}
static void hook_one(int w) { t_rc[w] = w & 1 ? xrr_call_hook_plain((uintptr_t)site(w), CALLEE, FN(w)) : xrr_inline_hook((uintptr_t)site(w), FIRST, 0x1111, FN(w), &t_orig[w]); }
static int mixer_key(void *m, unsigned id, const uint8_t *key, int r, int *handled) { return 0; }
static int route_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key) { return 0; }
static void register_keys(int w)
{
    xrr_key_subscribe(mixer_key);
    xrr_onkey_subscribe(route_key);
    t_rc[w] = xrr_onkey_claim(route_key);
}

static void patch_one(int w)                      /* two at a time want the same word */
{
    xrr_patch p = { (uintptr_t)&t_code[200 + w / 2], 5, FN(w), "one word, two threads" };
    t_rc[w] = xrr_patch_all(&p, 1);
}
static void lights_one(int w) { usleep(10u * (unsigned)w); t_rc[w] = xrr_leds_install(); }      /* the later ones come while the first is not done */
static void master_one(int w) { usleep(10u * (unsigned)w); t_rc[w] = xrr_master_install(); }
static void mixed_one(int w)                      /* the kinds that write by themselves, beside hooks in the same page */
{
    if (w == 0) wave_quick_apply();
    else if (w == 1) for (int i = 0; i < 21; i++) store_word((uintptr_t)&t_code[300 + i], 7);      /* the playhead: 21 words, the player's screen thread */
    else hook_one(w);
}

int main(void)
{
    int bad = 0, wrong = 0, both = 0, none = 0, no = 0, lost = 0;
    t_stock_core();
    for (int r = 0; r < ROUNDS; r++) {
        fresh(); together(hook_one);
        for (int w = 0; w < THREADS; w++) {
            const uintptr_t *s = leads_to(site(w));
            if (t_rc[w]) bad++;
            if (s < t_hooks || s >= t_hooks + 1024 || s[1] != (uintptr_t)FN(w)) { wrong++; continue; }
            if (!(w & 1) && (t_orig[w] != s + 2 || s[2] != FIRST || s[4] != (uintptr_t)site(w) + 4)) wrong++;
        }
        if (g_used != THREADS / 2 * (5 + 3)) wrong++;
    }
    printf("     %d threads, %d rounds: %d refused, %d wrong, a page closed under another thread %d times\n", THREADS, ROUNDS, bad, wrong, t_shut);
    CHECK(!bad && !wrong, "K1 a first hook from every thread at once: each function has its own place in our page and leads to its own hook");
    CHECK(!t_shut && !t_two, "K2 meanwhile nobody closed a page that another thread had open (on the player: SIGSEGV at the store)");

    t_shut = t_two = 0;
    for (int r = 0; r < ROUNDS; r++) {
        fresh(); for (int i = 0; i < THREADS / 2; i++) t_code[200 + i] = 5;
        together(patch_one);
        for (int i = 0; i < THREADS / 2; i++) { const int a = !t_rc[2 * i], b = !t_rc[2 * i + 1]; both += a && b; none += !a && !b; lost += (a || b) && t_code[200 + i] != (uintptr_t)FN(2 * i + (a ? 0 : 1)); }
    }
    CHECK(!both && !none && !lost, "K3 two threads want the same word: one has it, the other is told no and nothing is overwritten");
    CHECK(!t_shut && !t_two, "K4 and no page was closed under another thread");

    for (int r = 0; r < ROUNDS; r++) { t_slot[2] = MX_ORIG_LED; g_installed = 0; together(lights_one); for (int w = 0; w < THREADS; w++) no += t_rc[w] != 0; }
    CHECK(!no && t_slot[2] == (uintptr_t)h_led, "K5 the lights' hook asked for by all at once: it is in, and nobody is told that the lights are not stock");

    no = 0;
    for (int r = 0; r < ROUNDS; r++) {
        fresh(); t_code[600] = TALKOVER_CALL_W; t_code[610] = TALKOVER_ATT_W0; t_code[611] = TALKOVER_ATT_W1; g_in = 0;
        together(master_one); for (int w = 0; w < THREADS; w++) no += t_rc[w] != 0;
    }
    CHECK(!no, "K6 the way into the finished mix, the same: SAMPLES, GROOVE, movies and clips all get it");

    t_shut = t_two = 0; bad = wrong = 0;
    for (int r = 0; r < ROUNDS; r++) {
        fresh(); wave_quick_want = 1; wave_quick_have = 0; together(mixed_one);
        if (t_code[40] != WQ_QUICK) wrong++;
        for (int i = 0; i < 21; i++) if (t_code[300 + i] != 7) wrong++;
        for (int w = 2; w < THREADS; w++) if (t_rc[w] || leads_to(site(w))[1] != (uintptr_t)FN(w)) wrong++;
    }
    printf("     the playhead and the quick waveform beside hooks: closed under another thread %d times\n", t_shut);
    CHECK(!wrong && !t_shut && !t_two, "K7 the playhead, the quick waveform and hooks in the same page: every word is there, no page closed under another thread");

    /* whoever opens a page of the player's code by himself has to hold the lock */
    FILE *f = popen("grep -rl 'mprotect(' src --include='*.c' | grep -v '^src/loader/' | xargs grep -L 'xrr_code_lock()'", "r"); char line[200] = "?";
    const int asked = f != NULL, more = f && fgets(line, sizeof line, f) != NULL;
    if (f) pclose(f);
    if (more) printf("     %s", line);
    CHECK(asked && !more, "K8 every file in src that opens a page of the player's code takes the lock");
    f = popen("grep -rl 'mprotect(' src --include='*.c' | grep -v '^src/loader/' | xargs grep -L 'xrr_code_note('", "r"); int owned = f != NULL; const int silent = f && fgets(line, sizeof line, f) != NULL;
    if (f) pclose(f);
    if (silent) printf("     %s", line);
    const char *who = "", *what = ""; for (int w = 2; w < THREADS; w++) if (!xrr_code_owner((uintptr_t)site(w), &who, &what) || strcmp(what, w & 1 ? "call" : "function")) owned = 0;
    CHECK(owned && !silent && xrr_code_owner((uintptr_t)&t_code[40], &who, &what) && !strcmp(what, "waveform") && !xrr_code_owner((uintptr_t)&t_code[41], &who, &what), "K9 and notes whose word it is: the audit finds the hooks' and the waveform's, and nobody's is nobody's");
    ph_word words[NPH];
    uint32_t *page = (uint32_t *)(void *)&t_code[400];
    for (int i = 0; i < NPH; i++) {
        words[i] = PH[i];
        words[i].addr = (uintptr_t)&page[i];
        page[i] = words[i].stock;
    }
    g_ph_have = 0;
    t_fail_write = 3;
    ph_apply(words, 1);
    int restored = !g_ph_have;
    for (int i = 0; i < NPH; i++) restored &= page[i] == words[i].stock;
    CHECK(restored, "K10 a failed playhead write restores the earlier words and keeps the previous position");
    ph_apply(words, 1);
    int changed = g_ph_have;
    for (int i = 0; i < NPH; i++) changed &= page[i] == ph_word_for(&words[i], g_left_col);
    CHECK(changed, "K11 the next frame applies the complete playhead change");
    int missing = 0;
    for (int r = 0; r < ROUNDS; r++) {
        g_nkeyfn = g_nonkeyfn = g_nclaim = 0;
        together(register_keys);
        if (g_nkeyfn != THREADS || g_nonkeyfn != THREADS || g_nclaim != 1) missing++;
        for (int i = 0; i < THREADS; i++) if (t_rc[i] || g_keyfn[i] != mixer_key || g_onkeyfn[i] != route_key) missing++;
    }
    CHECK(!missing && g_claim[0] == route_key, "K12 concurrent registrations keep every subscriber and claim a handler once");
    RESULT();
}
