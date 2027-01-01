/* host_fullcheck_test.c -- ExtendRR: Full check, the table of all keys, who gets each of them, and the text for the stick
 * (src/mods/fullcheck/fc_keys.c, fc_result.c). Also as a race check: the player's key thread against the poll thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define _GNU_SOURCE
#include "../src/core/xrr.h"
#include "../src/platform/input.h"
#include "../src/mods/fullcheck/fullcheck.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); } } while (0)
static char t_log[32768];
void xrr_log(const char *f, ...) { size_t n = strlen(t_log); va_list a; va_start(a, f); if (n < sizeof t_log - 2) { vsnprintf(t_log + n, sizeof t_log - n - 1, f, a); strcat(t_log, "\n"); } va_end(a); }
#include "../src/mods/arcade/arc_keys.c"
#include "../src/mods/fullcheck/fc_keys.c"
#undef DECK_
#include "../src/mods/fullcheck/fc_result.c"

static union { uint8_t b[40]; int32_t w[10]; float f[10]; } K;
static int key(int on, unsigned id, unsigned ch, unsigned op, int v) { memset(&K, 0, sizeof K); K.w[3] = v; return fk_event(on, id, ch, op, K.b); }
static int32_t pl_count[3], wh_count[3];         /* what the player believes of the wheel, and what the wheel counts */
static int spin(int on, unsigned ch, int by, float speed)
{
    memset(&K, 0, sizeof K); wh_count[ch] = (uint16_t)(wh_count[ch] + by); K.w[3] = by; K.f[4] = speed; K.w[5] = wh_count[ch];
    int kept = fk_event(on, RRP_KEY_JOG, ch, RRP_OP_TURN, K.b);
    if (!kept) pl_count[ch] = K.w[5];
    return kept;
}
static int item(const char *name, int ch) { for (int i = 0; i < fk_count(); i++) if (!strcmp(fk_at(i)->name, name) && (!ch || fk_at(i)->ch == ch)) return i; return -1; }

static void table(void)
{
    int n[FKP_N] = { 0 };
    for (int i = 0; i < fk_count(); i++) {
        const struct fk_item *a = fk_at(i);
        n[a->page]++;
        CHECK(a->name[0] && strlen(a->name) <= 13, "a name that fits its place");
        for (int j = 0; j < i; j++) {
            const struct fk_item *b = fk_at(j);
            CHECK(!(a->id == b->id && a->ch == b->ch && (a->how == FK_TURN) == (b->how == FK_TURN)), "no key twice");
            CHECK(!(a->page == b->page && !strcmp(a->name, b->name)), "no name twice on a page");
        }
        CHECK(a->id != RRP_KEY_USBSTOP, "USB STOP is never asked for");
    }
    CHECK(n[0] == 30 && n[1] == 30 && n[2] == 24 && n[3] == 29 && fk_count() == 113, "the pages");
    CHECK(fk_at(fk_count() - 1)->id == RRP_KEY_BACK, "BACK is the last one");
}

static void owners(void)
{
    /* every item: what is kept, what goes through, and that it answers */
    fk_begin();
    for (int i = 0; i < fk_count(); i++) {
        const struct fk_item *a = fk_at(i);
        int ch = a->ch ? a->ch : 0, kept;
        switch (a->how) {
        case FK_BUTTON: kept = key(1, a->id, ch, RRP_OP_DOWN, 0) && key(1, a->id, ch, RRP_OP_HOLD, 1) && key(1, a->id, ch, RRP_OP_UP, 0); break;
        case FK_TOUCH:  kept = key(1, a->id, ch, RRP_OP_DOWN, 0) && key(1, a->id, ch, RRP_OP_UP, 0); break;
        case FK_WHEEL:  kept = 1; for (int k = 0; k < 10; k++) kept &= spin(1, ch, 5, 1.f); spin(1, ch, 0, 0); break;
        case FK_TURN:   kept = key(1, a->id, ch, RRP_OP_TURN, 1); break;
        case FK_SWITCH: kept = !key(1, a->id, ch, RRP_OP_DOWN, 1); break;
        default:        kept = !key(1, a->id, ch, RRP_OP_ANALOG, 100) && !key(1, a->id, ch, RRP_OP_ANALOG, 110); CHECK(fk_state(i) == FK_WAITS, "a knob that trembles did not answer"); kept &= !key(1, a->id, ch, RRP_OP_ANALOG, 130); break;
        }
        if (!kept) printf("  %s %04x/%u\n", a->name, a->id, ch);
        CHECK(kept, "kept or let through as fc_keys.h says");
        CHECK(fk_state(i) == FK_ANSWERED, "and it answered");
    }
    struct fk_sum s = fk_sum(-1);
    CHECK(s.answered == s.all && !s.waits && !s.skipped && fk_asked(0) == -1, "all of them");
    char t[700]; fk_missing(t, sizeof t); CHECK(!t[0], "none missing");
    t_log[0] = 0; fk_log(); CHECK(strstr(t_log, "PLAY 4101/1/0") && strstr(t_log, "CROSSFADER 6016/0/5") && strstr(t_log, "FULLCHECK_SEEN") && !strstr(strstr(t_log, "FULLCHECK_SEEN"), "BROWSE 0208") && !strstr(t_log, "FULLCHECK_NEW"), "only the numbers nobody had seen are named as such");
    CHECK(strstr(t_log, "FULLCHECK_MAP MIDDLE (key/channel/op): ") && strstr(strstr(t_log, "FULLCHECK_MAP MIDDLE"), "BROWSE 0208/"), "and the map has all of them");

    /* a press belongs to who saw it go down */
    CHECK(key(1, RRP_KEY_PLAY, 1, RRP_OP_DOWN, 0) == 1 && key(0, RRP_KEY_PLAY, 1, RRP_OP_HOLD, 1) == 1 && !fk_clean() && key(0, RRP_KEY_PLAY, 1, RRP_OP_UP, 0) == 1, "ours when it ended: its release too");
    CHECK(key(0, RRP_KEY_PLAY, 1, RRP_OP_DOWN, 0) == 0 && key(1, RRP_KEY_PLAY, 1, RRP_OP_UP, 0) == 0, "the player's when it began: its release too");
    CHECK(key(1, RRP_KEY_CUE, 1, RRP_OP_DOWN, 0) == 1 && key(0, RRP_KEY_CUE, 2, RRP_OP_DOWN, 0) == 0 && key(0, RRP_KEY_CUE, 2, RRP_OP_UP, 0) == 0 && key(0, RRP_KEY_CUE, 1, RRP_OP_UP, 0) == 1, "the other deck's is another key");
    CHECK(key(1, RRP_KEY_CUE, 1, RRP_OP_DOWN, 0) == 1 && key(0, RRP_KEY_CUE, 1, RRP_OP_DOWN, 0) == 0 && key(0, RRP_KEY_CUE, 1, RRP_OP_UP, 0) == 0, "a release that was lost: the next press counts anew");
    CHECK(key(1, RRP_KEY_USBSTOP, 0, RRP_OP_DOWN, 0) == 0 && key(1, RRP_KEY_USBSTOP, 0, RRP_OP_UP, 0) == 0, "USB STOP is always the player's");
    for (int i = 0; i < 40; i++) CHECK(key(1, 0x0700 + i, 0, RRP_OP_DOWN, 0) == 1, "more keys than places: still kept");
    for (int i = 0; i < 40; i++) key(0, 0x0700 + i, 0, RRP_OP_UP, 0);
    t_log[0] = 0; fk_log(); int nw = 0; for (const char *p = t_log; (p = strstr(p, "FULLCHECK_NEW")); p++) nw++;
    CHECK(nw == N_NEW, "new numbers are written down, not for ever");
    CHECK(key(1, 0x0799, 0, RRP_OP_ANALOG, 3) == 0, "a knob nobody knows goes through");
    spin(0, 1, 0, 0); spin(0, 2, 0, 0);
    CHECK(!g_nheld && arc_keys_idle(&g_wheels), "nothing is held any more");
}

static void wheels(void)
{
    memset(&g_wheels, 0, sizeof g_wheels); memset(wh_count, 0, sizeof wh_count); fk_begin();
    for (unsigned ch = 1; ch < 3; ch++) {
        spin(0, ch, 4, 1.f); spin(0, ch, 0, 0);
        int32_t was = pl_count[ch];
        spin(1, ch, 0, 0);                       /* at rest: from here on it is ours */
        for (int i = 0; i < 700; i++) spin(1, ch, i % 3 ? 90 : -40, 2.f);
        spin(1, ch, 0, 0);
        CHECK(fk_state(item("WHEEL", (int)ch)) == FK_ANSWERED, "the wheel answered");
        for (int i = 0; i < 50; i++) { int32_t b = pl_count[ch]; CHECK(spin(0, ch, 3, 1.f) == 0 && (uint16_t)(pl_count[ch] - b) == 3, "the player's count goes on without a jump"); }
        CHECK((uint16_t)(pl_count[ch] - was) == 150, "as if nothing had been");
    }
    fk_begin(); spin(1, 1, 0, 0); for (int i = 0; i < 5; i++) spin(1, 1, 5, 1.f);
    CHECK(fk_state(item("WHEEL", 1)) == FK_WAITS, "a wheel that was only knocked did not answer");
}

static void order(void)
{
    fk_begin();
    CHECK(fk_asked(0) == 0 && fk_asked(5) == 5 && fk_asked(fk_count() - 1) == 0, "the next one, round the end, BACK only when it is alone");
    fk_skip_page(FKP_DECK1); CHECK(fk_asked(0) == 30 && fk_sum(FKP_DECK1).skipped == 30 && fk_sum(-1).waits == 83, "a page skipped");
    for (int i = 30; i < fk_count() - 1; i++) fk_skip(i);
    CHECK(fk_asked(0) == fk_count() - 1, "BACK comes last"); fk_skip(-1); fk_skip(999);
    key(1, RRP_KEY_PLAY, 1, RRP_OP_DOWN, 0); key(1, RRP_KEY_PLAY, 1, RRP_OP_UP, 0);
    CHECK(fk_state(item("PLAY", 1)) == FK_ANSWERED && fk_sum(-1).answered == 1, "a skipped one that does answer has answered");
    char t[700], s[40]; fk_missing(t, sizeof t); CHECK(!strncmp(t, "DECK 1: LOOP IN, LOOP OUT", 25) && !strstr(t, "PLAY, PLAY") && strstr(t, ". MIXER: TRIM 1"), "the missing ones by page");
    for (size_t n = 1; n <= sizeof s; n++) { memset(s, 'x', sizeof s); fk_missing(s, n); CHECK(strlen(s) < n, "a short place is not overrun"); }
    fk_begin(); key(1, RRP_KEY_PLAY, 0, RRP_OP_DOWN, 0); key(1, RRP_KEY_PLAY, 0, RRP_OP_UP, 0); key(1, RRP_KEY_PLAY, 0, RRP_OP_DOWN, 0); key(1, RRP_KEY_PLAY, 0, RRP_OP_UP, 0);
    t_log[0] = 0; fk_log(); CHECK(fk_sum(-1).answered == 2 && strstr(t_log, "PLAY 4101/0/0"), "a channel other than the table's: taken in turn, and written down");
}

static void text(void)
{
    struct fc_answer a[FR_N]; char out[4096], small[64];
    for (int i = 0; i < FR_N; i++) fc_grade(&a[i], i % 3, "%d MB free", i * 1000);
    int n = fc_text(out, sizeof out, a, "done", "DECK 1: SYNC", "A note.\n");
    static const char HEAD[] = XRR_PRODUCT " " XRR_BUILD ": Full check, done\n";
    CHECK(n == (int)strlen(out) && !strncmp(out, HEAD, sizeof HEAD - 1), "the head");
    CHECK(strstr(out, "Mods      NOT TESTED    0 MB free\n") && strstr(out, "Memory    GOOD          1000 MB free\n") && strstr(out, "Stick     LOOK AT THIS  2000 MB free\n"), "three words");
    CHECK(strstr(out, "Not answered or skipped:\nDECK 1: SYNC\n") && strstr(out, "\nA note.\n"), "what is missing");
    for (const unsigned char *p = (const unsigned char *)out; *p; p++) CHECK(*p == '\n' || (*p >= 32 && *p < 127), "plain letters only");
    fc_text(small, sizeof small, a, "done", "", ""); CHECK(strlen(small) < sizeof small, "a short place is not overrun");
    fc_grade(&a[0], FC_LOOK, "%0300d", 1); CHECK(strlen(a[0].text) < sizeof a[0].text, "nor a long answer");
}

/* ---- both threads at once ---- */
static volatile int stop;
static void *key_thread(void *arg)
{
    unsigned r = 7; int on = 1;
    (void)arg;
    for (int i = 0; i < 200000; i++) {
        r = r * 1103515245u + 12345u;
        const struct fk_item *a = fk_at((int)((r >> 16) % (unsigned)fk_count()));
        int op = (r >> 8) % 6; union { uint8_t b[40]; int32_t w[10]; } k = { { 0 } };
        if (i % 977 == 0) on = !on;
        k.w[3] = (int)(r >> 12) % 1024; if (a->id == RRP_KEY_JOG) { op = 4; k.w[3] %= 50; }
        fk_event(on, i % 50 ? a->id : r & 0xffff, a->ch ? a->ch : (r >> 4) % 3, (unsigned)op, k.b);
    }
    __atomic_store_n(&stop, 1, __ATOMIC_RELEASE);
    return NULL;
}
static void both(void)
{
    pthread_t th; char t[700]; long n = 0;
    fk_begin(); pthread_create(&th, NULL, key_thread, NULL);
    while (!__atomic_load_n(&stop, __ATOMIC_ACQUIRE)) {      /* what the poll thread does while the guided half is on */
        int i = fk_asked((int)(n % fk_count())); struct fk_sum s = fk_sum((int)(n % 5) - 1);
        if (n % 7 == 0) fk_skip(i);
        fk_missing(t, sizeof t); (void)fk_clean(); t_log[0] = 0; fk_log();
        if (s.answered + s.skipped + s.waits != s.all) { CHECK(0, "the sum is always whole"); break; }
        n++;
    }
    pthread_join(th, NULL); CHECK(n > 0, "both ran");
}

int main(void)
{
    table(); owners(); wheels(); order(); text(); both();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
