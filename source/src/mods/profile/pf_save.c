/* pf_save.c -- ExtendRR: "Find savings". What makes the player lighter, and is the sound as good as with the player alone? (see pf_save.h)
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   switches   each saving of rest/savings.c on, off, off, on, 20 s each, from the same place in the same songs
 *   load       more and more work for the sound, 60 s each: the player alone first and last, and the full load just before the end
 *   sound      in steps of 25 us, and what ran in the ten longest blocks. In all other parts it is counted as well; alone it takes two minutes
 *   facts      small questions, each once, that need no hands
 *   graphics   the player's screen and its graphics chip (mods/gfxtest), if that is in the build and switched on
 *
 * A saving counts only when it brings more than two equal quarters lay apart: else it is "not proven" (pf_rank.c). Songs that end, a menu
 * that is opened: only the piece in which that happened is measured again, and the result says why. A quarter is one piece and goes back to its place in
 * the songs; the load and the sound are measured in pieces of 5 s that are added up. Four quarters all begin again only with other songs. If no more
 * than one on and one off could be measured, they are shown as "one pair". When the sound gets tight in the load test, the load is gone with the next block, the rest of the
 * steps is left out, and the player alone is measured once more.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/meminfo.h"
#include "../gfxtest/gfxtest.h"
#include "../../ask/busy.h"
#include "../rrfx/rrfx.h"
#include "../rest/savings.h"
#include "../tests/songs.h"
#include "../../ask/rows.h"
#include "pf_save.h"

#define QUARTER_MS 20000
#define LOAD_MS    60000
#define SOUND_MS   120000
#define SETTLE_MS  1500
#define VIEW_MS    3000                          /* another screen, or another load */
#define READ_MS    10000
#define SPARE_MS   3000
#define SAVING_S   95                            /* four quarters, with what comes between them */
#define STEP_S     65
#define FACTS_S    18
#define PIECE_MS   5000                          /* of a long stretch: what is lost when something comes between */
#define TRIES      4                             /* four quarters from the start: other songs, or no way back to the place */
#define LOST       8                             /* pieces of one step that were disturbed: then it is left out */
#define MOST       8                             /* rows of the result */
#define GUARD_US   1300                          /* of the 1,451 us a block has: a longer one ends the load */

extern __typeof__(xrr_groove_on) xrr_groove_on __attribute__((weak));
XRR_MAY_LACK(xrr_beatfx_name);

static struct pf_saved g_r[MOST]; static int g_rs;
static struct { struct xrr_prof_long b; char in[24]; } g_long[XRR_PROF_LONG]; static int g_longs;
static struct { int s, step, tight, low, high, why, again[PN_N]; uint32_t clocks, blocks, waited; char waited_in[24]; } G;      /* why: the last piece that was thrown away; again: how many, for each reason */
static char g_buf[16384];

/* ---- how long it takes, how far it is ---- */
static int savings_n(void) { int n = 0; while (xrr_saving[n].key) n++; return n; }
int pf_graphics(void) { return !xrr_gx_start || !xrr_gx_state ? 0 : xrr_gx_offered && xrr_gx_offered() ? 2 : 1; }
static int gx_takes(int part) { return xrr_gx_takes ? xrr_gx_takes(part) : 0; }
struct load { const char *nr, *name, *shows; int alone, deck3, what; };
/* One line a step. The first and the last are the player alone: what the others are compared with. C1, C3, C6, C7, C9, C11 and C12 are
 * left out: they lie between these, need hands, or change what the room hears */
static const struct load LOAD[] = {
    { "C0",    "the player alone",                      "THE PLAYER ALONE",          1, 0, 0 },
    { "C2",    "CDJ View",                              "CDJ VIEW",                  0, 0, 0 },
    { "C4",    "CDJ View, SWEEP, FILTER ECHO",          "CDJ VIEW, TWO COLOR FX",    0, 0, LD_SWEEP | LD_ECHO },
    { "C5",    "CDJ View, SPACE, NOISE RISER",          "CDJ VIEW, TWO PAGE FX",     0, 0, LD_SPACE | LD_RISER },
    { "C8",    "CDJ View, Deck 3",                      "CDJ VIEW, DECK 3",          0, 1, 0 },
    { "C10",   "CDJ View, Deck 3, SWEEP, SPACE, Groovebox", "ALL OF IT TOGETHER",    0, 1, LD_SWEEP | LD_SPACE | LD_GROOVE },
    { "C0end", "the player alone",                      "THE PLAYER ALONE, AGAIN",   1, 0, 0 },
};
#define LOADS ((int)(sizeof LOAD / sizeof *LOAD))
static struct pf_step g_step[LOADS];
int pf_saves_takes(int parts, int *steps)
{
    int s = 0, n = 0;
    if (parts & PA_FACTS) { s += FACTS_S; n++; }
    if (parts & PA_GRAPHICS && pf_graphics() == 2) { s += gx_takes(GX_CHIP) + gx_takes(GX_SCREEN) + gx_takes(GX_SONGS); n += 3; }
    if (parts & PA_SWITCHES) { s += SAVING_S * savings_n(); n += savings_n(); }
    if (parts & PA_LOAD) { s += STEP_S * LOADS; n += LOADS; }
    if (parts & PA_SOUND && !(parts & (PA_SWITCHES | PA_LOAD))) { s += SOUND_MS / 1000 + 3; n++; }
    if (steps) *steps = n;
    return s;
}
static void item(const char *what) { pf_shows(++G.step, what); }
static void item_done(int s) { G.s += s; pf_at(G.s); }

/* ---- one stretch of time ---- */
#define T10(x) (int)((x) / 10), (int)((x) % 10)
static void keep_longest(const struct xrr_prof_near *s, const char *in)
{
    G.clocks += s->clocks; G.blocks += s->blocks;
    if (s->waited_us > G.waited) { G.waited = s->waited_us; snprintf(G.waited_in, sizeof G.waited_in, "%.23s", in); }
    for (int i = 0; i < s->n; i++) {
        int at = g_longs;
        if (g_longs < XRR_PROF_LONG) g_longs++;
        else if (s->top[i].us > g_long[at - 1].b.us) at--;
        else break;
        for (; at > 0 && g_long[at - 1].b.us < s->top[i].us; at--) g_long[at] = g_long[at - 1];
        g_long[at].b = s->top[i]; snprintf(g_long[at].in, sizeof g_long[at].in, "%.23s", in);
    }
}
static int cores(struct pf_cores *c) { memset(c, 0, sizeof *c); return pf_read("/proc/stat", g_buf, sizeof g_buf) > 0 && pf_stat(g_buf, c); }
enum { GOOD, ENDS, AGAIN, TIGHT };
static int disturbed(const char *in, int ms, int why, const char *detail)      /* this piece does not count. AGAIN */
{
    G.why = why; if (why > 0 && why < PN_N) G.again[why]++;
    pf_say("PROFILE_AGAIN in=\"%s\" after_ms=%d why=%d said=\"%s\" saw=\"%s\"", in, ms, why, pf_why(why), detail);
    return AGAIN;
}
/* One piece, `ms` long. p->done: so much of this step was before it, for the clock on the screen. Not GOOD: nothing of it is to be used, but with TIGHT */
static int pass(struct pf_pass *p, int ms, const char *in, int guarded)
{
    struct pf_cores a, b; int mhz = 0, clocks = 0, before = p->done / 1000; long from; char saw[72] = "";
    memset(p, 0, sizeof *p);
    if (xrr_prof_near) { xrr_prof_near(&p->s); keep_longest(&p->s, "between two steps"); }
    cores(&a); from = xrr_now_ms();
    int rc = GOOD;
    for (int i = 0; i < ms / 100 && rc == GOOD; i++) {
        if (pf_wait(100)) return ENDS;
        pf_at(G.s + before + i / 10);
        const int no = pf_not_now(saw, sizeof saw);
        if (no) rc = disturbed(in, (i + 1) * 100, no, saw);
        if (i % 5 == 2) { int m = pf_mhz(); if (m) { mhz += m; clocks++; } }
        if (guarded && (pf_soft(1) || (xrr_prof_guarded && xrr_prof_guarded()))) rc = TIGHT;
    }
    cores(&b);
    p->ms = (int32_t)(xrr_now_ms() - from); p->done = ms;
    for (int c = 0; c < 2; c++) { p->of[c] = b.all[c] - a.all[c]; p->idle[c] = b.idle[c] - a.idle[c]; p->busy[c] = p->of[c] && p->idle[c] <= p->of[c] ? (int)((uint64_t)(p->of[c] - p->idle[c]) * 1000 / p->of[c]) : 0; }
    p->mhz = clocks ? mhz / clocks : 0;
    if (p->mhz) { if (!G.low || p->mhz < G.low) G.low = p->mhz; if (p->mhz > G.high) G.high = p->mhz; }
    p->mb = pf_read("/proc/meminfo", g_buf, sizeof g_buf) > 0 ? (int32_t)rrp_mem_left_mb(g_buf, NULL) : 0;
    if (xrr_prof_near) { xrr_prof_near(&p->s); keep_longest(&p->s, in); }
    return rc;
}
/* A long stretch goes on from what `p` has until it has `ms`, piece by piece. AGAIN: one was disturbed. Whoever asks waits until it can go on, and calls again */
static int pass_on(struct pf_pass *p, int ms, const char *in, int guarded)
{
    static struct pf_pass x;
    while (p->done < ms) {
        x.done = p->done;
        const int rc = pass(&x, ms - p->done < PIECE_MS ? ms - p->done : PIECE_MS, in, guarded);
        if (rc == ENDS || rc == AGAIN) return rc;
        pf_and(p, &x);
        if (rc) return rc;
    }
    return GOOD;
}
static void say_sound(char *o, size_t n, const struct pf_pass *p)
{
    struct pf_snd s; pf_snd_of(&s, p);
    snprintf(o, n, "busy0=%d.%d busy1=%d.%d blocks=%u mean_us=%d most999_us=%d longest_us=%d close=%d late=%d gap_us=%d mhz=%d memory_mb=%d s=%d", T10(p->busy[0]), T10(p->busy[1]), (unsigned)p->s.blocks,
             (int)s.mean, (int)s.most999, (int)s.longest, (int)s.close, (int)s.late, (int)s.gap, (int)p->mhz, (int)p->mb, (int)((p->ms + 500) / 1000));
}
static void after_off(const struct pf_pass *p)    /* what the player's Beat FX still costs when it is off */
{
    static long since; static char last[16];
    int on = xrr_beatfx_on(); long now = xrr_now_ms();
    const char *name = xrr_beatfx_name ? xrr_beatfx_name() : "?";
    if (on || strcmp(last, name)) { since = on ? 0 : now; snprintf(last, sizeof last, "%s", name); }
    else if (!since) since = now;
    if (p->s.blocks) pf_say("PROFILE_AFTER effect=\"%s\" on=%d off_for_s=%ld us=%d.%d", name, on, on ? 0L : (now - since) / 1000, T10((uint64_t)p->s.part[PT_BEATFX] * 10 / p->s.blocks));
}

/* ---- on, off, off, on ---- */
static int place(int what)                       /* 1 = done; it is asked again until the poll thread has answered */
{
    int rc = 0;
    for (long from = xrr_now_ms(); !rc && xrr_now_ms() - from < 2000; ) { if ((rc = so_place(what)) != 0) return rc; if (pf_wait(20)) break; }
    so_place(0);                                 /* nobody answered: it must not jump later, in the middle of a measurement */
    return -1;
}
static struct pf_saved *row(const char *name)
{
    struct pf_saved *r = &g_r[g_rs < MOST ? g_rs++ : MOST - 1];
    memset(r, 0, sizeof *r); snprintf(r->name, sizeof r->name, "%s", name);
    return r;
}
struct songs { uint32_t id[2]; int kind[2]; };
static int which(struct songs *o)                /* 1 = both were read */
{
    int ok = 1; memset(o, 0, sizeof *o);
    for (int d = 0; d < 2; d++) { uint32_t st = 0; if (rrp_deck_rec(d, &st, &o->kind[d], &o->id[d]) || st != RRP_DECK_LOADED) ok = 0; }
    return ok;
}
static int others(const struct songs *a) { struct songs b; return which(&b) && memcmp(a, &b, sizeof b) != 0; }
struct four { struct pf_pass q[4]; int same, no_way, lost, tries, pair, pair_same; struct pf_pass one[2]; };       /* one: the first on and off that could be measured, `pair` says they are there */
static int back_to_it(void) { for (int i = 0; i < 3; i++) { if (place(SO_BACK) == 1) return 1; if (pf_wait(300)) break; } return 0; }
/* GOOD, ENDS, or AGAIN: all four from the start, G.why says why. If the player did not go back to the place, the next try does without: four pieces one after
 * the other are worth more than none */
static int quarters(const struct xrr_saving *s, struct four *f, const char **why)
{
    static const char ON[4] = { 1, 0, 0, 1 };
    struct songs mine; int rc = pf_ready(QUARTER_MS + SETTLE_MS + SPARE_MS);
    if (rc) { if (rc < 0) pf_end_song(); return ENDS; }
    f->same = !f->no_way && place(SO_NOTE) == 1;
    if (!which(&mine)) memset(&mine, 0, sizeof mine);
    for (int i = 0; i < 4; ) {
        char in[24], t[250];
        snprintf(in, sizeof in, "%.18s %s", s->key, ON[i] ? "on" : "off");
        if (pf_set(s->key, ON[i] ? "on" : "off") || pf_wait(SETTLE_MS)) return ENDS;
        if (i == 0 && s->works && !s->works()) { *why = s->needs; return GOOD; }
        if (!f->same && (rc = pf_ready(QUARTER_MS + SPARE_MS)) != 0) { if (rc < 0) pf_end_song(); return ENDS; }
        if (mine.id[0] && others(&mine)) return disturbed(in, 0, PN_CHANGED, "");
        if (f->same && !back_to_it()) {
            if (pf_stopped()) return ENDS;
            if (mine.id[0] && others(&mine)) return disturbed(in, 0, PN_CHANGED, "");
            if (!pf_not_now(NULL, 0)) f->no_way = 1;             /* they play, and are the same: it is the way back that does not work */
            return disturbed(in, 0, f->no_way ? PN_NO_WAY : PN_STANDS, "");
        }
        if (pf_wait(500)) return ENDS;
        f->q[i].done = i * (SAVING_S * 1000 / 4);
        rc = pass(&f->q[i], QUARTER_MS, in, 0);
        if (rc == AGAIN && ++f->lost < LOST) {                   /* this quarter alone, as soon as it can be measured again */
            if ((rc = pf_ready(QUARTER_MS + SETTLE_MS + SPARE_MS)) != 0) { if (rc < 0) pf_end_song(); return ENDS; }
            continue;
        }
        if (rc) return rc;
        say_sound(t, sizeof t, &f->q[i]);
        pf_say("PROFILE_QUARTER key=%s nr=%d on=%d same_place=%d %s", s->key, i + 1, ON[i], f->same, t);
        after_off(&f->q[i]);
        if (++i == 2) { f->pair = 1; f->pair_same = f->same; f->one[0] = f->q[0]; f->one[1] = f->q[1]; }
    }
    return GOOD;
}
static int switches(void)
{
    static const char *const SOUND[] = { "not counted", "worse", "as good" };
    static struct four f;
    for (int i = 0; xrr_saving[i].key; i++) {
        const struct xrr_saving *s = &xrr_saving[i]; const char *why = NULL; int rc = GOOD;
        struct pf_saved *r = row(s->name);
        item(s->name); memset(&f, 0, sizeof f);
        if (!xrr_mods_on()) why = "Switch All mods on first";
        else if (!xrr_saving_there(i)) why = "It is not in this build";
        if (!why) {
            if (pf_set("view", s->view) || (s->more && pf_set(s->more, s->word)) || pf_wait(VIEW_MS)) return ENDS;
            do rc = quarters(s, &f, &why); while (rc == AGAIN && f.lost < LOST && ++f.tries < TRIES);
            if (rc == AGAIN) why = pf_why(G.why);
            else if (rc == ENDS) why = "It was stopped before";
            pf_set(s->key, NULL); if (s->more) pf_set(s->more, NULL);
        }
        if (why && f.pair) {                     /* one on and one off are an answer too, only without its spread */
            pf_gain_one(r, f.one);
            pf_say("PROFILE_SAVING key=%s name=\"%s\" how=\"one pair\" gain0=%.1f gain1=%.1f block_us=%d sound=\"%s\" same_place=%d why=\"%s\"", s->key, s->name, r->gain[0] / 10.0, r->gain[1] / 10.0, (int)r->us, SOUND[r->sound + 1], f.pair_same, why);
        } else if (why) { snprintf(r->why, sizeof r->why, "%s", why); if (rc != ENDS) pf_say("PROFILE_SAVING key=%s name=\"%s\" how=\"not measured\" why=\"%s\"", s->key, s->name, why); }
        else {
            pf_gain(r, f.q);
            pf_say("PROFILE_SAVING key=%s name=\"%s\" how=\"measured\" gain0=%.1f gain1=%.1f spread0=%.1f spread1=%.1f proven0=%d proven1=%d block_us=%d sound=\"%s\" same_place=%d", s->key, s->name, r->gain[0] / 10.0, r->gain[1] / 10.0,
                   r->spread[0] / 10.0, r->spread[1] / 10.0, r->proven[0], r->proven[1], (int)r->us, SOUND[r->sound + 1], f.same);
        }
        if (rc == ENDS) return ENDS;
        item_done(SAVING_S);
    }
    return GOOD;
}

/* ---- the sound, closely ---- */
static void say_steps(const char *of, const struct xrr_prof_near *s)       /* in steps of 25 us, 20 of them a line */
{
    static const char *const PART[PT_N] = XRR_PROF_PARTS;
    for (int from = 0; from < XRR_PROF_NEAR; from += 20) {
        char t[250]; size_t at = 0; uint32_t any = 0;
        for (int i = from; i < from + 20 && i < XRR_PROF_NEAR; i++) { any |= s->step[i]; at += (size_t)snprintf(t + at, sizeof t - at, "%s%u", i > from ? "," : "", (unsigned)s->step[i]); }
        if (any) pf_say("PROFILE_NEAR of=\"%s\" from_us=%d step_us=25 blocks=%s", of, from * 25, t);
    }
    for (int i = 0; i < PT_N && s->blocks; i++) if (s->part[i] / s->blocks) pf_say("PROFILE_PART of=\"%s\" name=\"%s\" us=%u", of, PART[i], (unsigned)(s->part[i] / s->blocks));
}
static uint32_t rest_of(const struct xrr_prof_long *b) { uint32_t ours = 0; for (int i = 0; i < PT_N; i++) ours += b->part[i]; return b->us > ours ? b->us - ours : 0; }
static void say_longest(void)
{
    static const char *const PART[PT_N] = XRR_PROF_PARTS;
    for (int k = 0; k < g_longs; k++) {
        const struct xrr_prof_long *b = &g_long[k].b; char t[200] = ""; size_t at = 0;
        for (int i = 0; i < PT_N; i++) if (b->part[i]) at += (size_t)snprintf(t + at, sizeof t - at, "%s %u, ", PART[i], (unsigned)b->part[i]);
        pf_say("PROFILE_LONG nr=%d us=%u in=\"%s\" gap_us=%u waited_us=%u ran=\"%sthe player and what interrupted it %u\"", k + 1, (unsigned)b->us, g_long[k].in, (unsigned)b->gap_us, (unsigned)b->waited_us, t, (unsigned)rest_of(b));
    }
}
static void longest_line(void)
{
    static const char *const PART[PT_N] = XRR_PROF_PARTS;
    if (!g_longs) return;
    const struct xrr_prof_long *b = &g_long[0].b; int top = 0;
    for (int i = 1; i < PT_N; i++) if (b->part[i] > b->part[top]) top = i;
    if (b->part[top]) pf_line(b->us > XRR_PROF_CLOSE, "Longest block: %u us of 1,451. %s %u, stock %u", (unsigned)b->us, PART[top], (unsigned)b->part[top], (unsigned)rest_of(b));
    else pf_line(b->us > XRR_PROF_CLOSE, "Longest block: %u us of 1,451, all of it stock", (unsigned)b->us);
}
static int sound(void)
{
    static struct pf_pass p; char t[250]; int rc, n = 0;
    item("THE SOUND, AS YOU HAVE IT NOW"); memset(&p, 0, sizeof p);
    do {
        rc = pf_ready(PIECE_MS + SPARE_MS);
        if (rc) { if (rc < 0) pf_end_song(); return ENDS; }
        rc = pass_on(&p, SOUND_MS, "as you have it", 0);
    } while (rc == AGAIN && ++n < 2 * LOST);
    if (rc == ENDS) return ENDS;
    say_sound(t, sizeof t, &p); pf_say("PROFILE_LOAD nr=\"now\" name=\"as you have it\" is=%d %s", rc == GOOD, t);
    say_steps("now", &p.s); after_off(&p);
    item_done(SOUND_MS / 1000 + 3);
    return GOOD;
}

/* ---- more and more load ---- */
static int deck3(int on, const char **why)       /* 0 = it plays; 1 = all ends; else why is set */
{
    static const char *const WHY[] = { "", "Its song did not load", "", "Not enough memory for Deck 3", "No song for Deck 3 on the stick", "This build has no Deck 3" };
    if (!on) { for (int i = 0; i < 100 && pf_deck3(0) != D3_OFF; i++) if (pf_wait(50)) return 1; return 0; }
    int is = D3_LOADS;
    for (int i = 0; i < 600; i++) { is = pf_deck3(1); if (is >= D3_PLAYS) break; if (pf_wait(50)) return 1; }
    if (is == D3_PLAYS) return 0;
    pf_deck3(0); *why = WHY[is == D3_OFF ? D3_LOADS : is];
    return 2;
}
static int tight(const struct pf_pass *p)
{
    struct pf_snd s; pf_snd_of(&s, p);
    if (p->mb > 0 && p->mb < PF_LEAST_MB) return 1;
    return pf_quick() == 1000 && s.known && (s.late || (uint32_t)s.close * 1000 > p->s.blocks);         /* on a computer every block is late */
}
static int one_load(const struct load *l, struct pf_step *o)
{
    const char *why = NULL; int n = 0, rc; char t[250]; o->cut = 0;
    if (l->alone) {
        if (pf_set("view", "player") || pf_set("mods", "off")) return ENDS;
    } else if (pf_set("mods", NULL) || pf_wait(500) || pf_set("cdjview_layout", "stacked") || pf_set("view", "cdj view")) return ENDS;
    if ((rc = deck3(l->deck3, &why)) == 1) return ENDS;
    if (rc) { snprintf(o->why, sizeof o->why, "%s", why); return GOOD; }
    memset(&o->p, 0, sizeof o->p);
    pf_soft(1);                                  /* from here on a gap takes the load away and ends only this step */
    if (pf_load(l->what, pf_quick() < 1000 ? 0 : GUARD_US)) { snprintf(o->why, sizeof o->why, "The effects could not be added"); return GOOD; }
    do {
        if (pf_wait(VIEW_MS)) return ENDS;
        rc = pf_ready(LOAD_MS - o->p.done + SPARE_MS);
        if (rc) { if (rc < 0) pf_end_song(); return ENDS; }
        const int gap = pf_soft(1) && !l->alone;             /* there was one while the load came on: not a minute more of it */
        if (gap) { pf_load(0, 0); o->cut = 1; }              /* what is counted from here on is the player without it */
        rc = pass_on(&o->p, gap ? o->p.done + 1000 : LOAD_MS, l->nr, !l->alone);
        if (rc == GOOD && !l->alone && (gap || (xrr_prof_near && !o->p.s.blocks))) rc = TIGHT;      /* no block at all in that time: the sound stood still */
    } while (rc == AGAIN && ++n < 2 * LOST);
    if (rc == ENDS) return ENDS;
    pf_load(0, 0);
    if (rc == AGAIN) { snprintf(o->why, sizeof o->why, "%s", pf_why(G.why)); return GOOD; }
    pf_snd_of(&o->snd, &o->p);
    o->is = rc == TIGHT || (!l->alone && tight(&o->p)) ? 2 : 1;
    if (o->cut) { pf_say("PROFILE_LOAD nr=\"%s\" name=\"%s\" is=2 why=\"The sound got tight as the load came on: no figures\"", l->nr, l->name); o->is = 2; return TIGHT; }
    say_sound(t, sizeof t, &o->p);
    pf_say("PROFILE_LOAD nr=\"%s\" name=\"%s\" is=%d %s", l->nr, l->name, o->is, t);
    say_steps(l->nr, &o->p.s); after_off(&o->p);
    return o->is == 2 ? TIGHT : GOOD;
}
static int load(void)
{
    int rc = GOOD; const char *why = !xrr_mods_on() ? "Switch All mods on first" : xrr_groove_on && xrr_groove_on() ? "Switch the Groovebox off first" : NULL;
    for (int i = 0; i < LOADS; i++) { g_step[i].nr = LOAD[i].nr; g_step[i].name = LOAD[i].name; }
    if (why) { pf_say("PROFILE_MOST left_out=\"%s\"", why); pf_line(0, "Load test: not measured. %s", why); G.step += LOADS; item_done(STEP_S * LOADS); return GOOD; }
    for (int i = 0; i < LOADS && rc != ENDS; i++) {
        item(LOAD[i].shows);
        if (rc == TIGHT && i < LOADS - 1) snprintf(g_step[i].why, sizeof g_step[i].why, "The sound got tight before");
        else if ((rc = one_load(&LOAD[i], &g_step[i])) == ENDS) snprintf(g_step[i].why, sizeof g_step[i].why, "It was stopped before");
        if (!g_step[i].is) pf_say("PROFILE_LOAD nr=\"%s\" name=\"%s\" is=0 why=\"%s\"", LOAD[i].nr, LOAD[i].name, g_step[i].why);
        item_done(STEP_S);
    }
    pf_load(0, 0); pf_deck3(0); pf_soft(0);
    pf_set("mods", NULL); pf_set("cdjview_layout", NULL); pf_set("view", NULL);
    return rc == ENDS ? ENDS : GOOD;
}
static void load_lines(void)
{
    struct pf_snd alone; int last = -1, worse = -1, got_tight = -1; const char *nr = "none";
    const struct pf_step *a = &g_step[0], *z = &g_step[LOADS - 1];
    memset(&alone, 0, sizeof alone);
    if (a->is) alone = a->snd;
    if (z->is) { if (alone.known) { int32_t late = alone.late; pf_snd_and(&alone, &z->snd); alone.late = late > z->snd.late ? late : z->snd.late; } else alone = z->snd; }      /* late blocks of a minute, not of two */
    if (!alone.known) return;
    for (int i = 1; i < LOADS - 1; i++) {
        struct pf_step *s = &g_step[i];
        if (!s->is) continue;
        s->good = (int8_t)(s->is == 1 && pf_as_good(&s->snd, &alone) == 1);
        if (!s->cut) pf_say("PROFILE_GOOD nr=\"%s\" sound=\"%s\" longest_us=%d alone_us=%d late=%d alone_late=%d", s->nr, s->good ? "as good" : "worse", (int)s->snd.longest, (int)alone.longest, (int)s->snd.late, (int)alone.late);
        last = i;
        if (s->is == 2 && got_tight < 0) got_tight = i;
        if (!s->good && worse < 0) worse = i;
    }
    int holds = pf_holds(g_step, LOADS - 1);
    if (holds >= 0) nr = g_step[holds].nr;
    pf_say("PROFILE_MOST holds=\"%s\" tight=\"%s\" worse=\"%s\"", nr, got_tight < 0 ? "none" : g_step[got_tight].nr, worse < 0 ? "none" : g_step[worse].nr);
    if (got_tight > 0) pf_line(1, "Load test: the sound got tight at %s, %s", LOAD[got_tight].nr, LOAD[got_tight].shows);
    else if (worse > 0) pf_line(1, "Load test: the sound was worse than the player alone at %s", LOAD[worse].nr);
    else if (last > 0) pf_line(0, "Load test: sound as good as stock up to %s. %d us, stock %d us", LOAD[last].nr, (int)g_step[last].snd.longest, (int)alone.longest);
    if (a->is && z->is && a->snd.mean > 0) {
        int apart = (z->snd.mean - a->snd.mean) * 100 / a->snd.mean;
        pf_say("PROFILE_YARDSTICK first_us=%d last_us=%d apart_percent=%d", (int)a->snd.mean, (int)z->snd.mean, apart);
        if (apart > 5 || apart < -5) pf_line(1, "The player alone changed by %d %% meanwhile: run it again", apart < 0 ? -apart : apart);
    }
}

/* ---- the small questions ---- */
static void word_of(const char *key, char *o, size_t n) { pf_word(g_buf, key, o, n); if (!o[0]) snprintf(o, n, "not said"); }
static void chip(void)
{
    char part[24] = "", variant[24] = "", rev[24] = "", hw[48] = "", board[24] = ""; long kb = 0;
    if (pf_read("/proc/cpuinfo", g_buf, sizeof g_buf) > 0) { word_of("CPU part", part, sizeof part); word_of("CPU variant", variant, sizeof variant); word_of("CPU revision", rev, sizeof rev); word_of("Hardware", hw, sizeof hw); word_of("Revision", board, sizeof board); }
    pf_say("PROFILE_FACT name=\"processor\" part=\"%s\" variant=\"%s\" revision=\"%s\" hardware=\"%s\" board=\"%s\"", part, variant, rev, hw, board);
    /* What the system said about its second cache when it started, if it still stands there. Only that number is kept */
    long n = syscall(SYS_syslog, 3, g_buf, (int)sizeof g_buf - 1);
    if (n > 0 && n < (long)sizeof g_buf) {
        g_buf[n] = 0;
        const char *p = strstr(g_buf, "Cache size: ");
        for (p = p ? p + 12 : ""; *p >= '0' && *p <= '9' && kb < 1 << 26; p++) kb = kb * 10 + (*p - '0');
    }
    if (kb) pf_say("PROFILE_FACT name=\"second cache\" kb=%ld how=\"said by the system\"", kb / 1024); else pf_say("PROFILE_FACT name=\"second cache\" how=\"not said, see PROFILE_CACHE\"");
}
static void store(void)                          /* how much sound the player keeps ahead: the whole reserve before a gap is heard */
{
    for (int c = 0; c < 3; c++) for (int d = 0; d < 4; d++) {
        char path[64], rate[24], size[24], per[24]; long r = 0, s = 0;
        snprintf(path, sizeof path, "/proc/asound/card%d/pcm%dp/sub0/hw_params", c, d);
        if (pf_read(path, g_buf, sizeof g_buf) < 8) continue;
        word_of("rate", rate, sizeof rate); word_of("buffer_size", size, sizeof size); word_of("period_size", per, sizeof per);
        for (const char *p = rate; *p >= '0' && *p <= '9'; p++) r = r * 10 + *p - '0';
        for (const char *p = size; *p >= '0' && *p <= '9'; p++) s = s * 10 + *p - '0';
        if (r > 0 && r < 400000 && s > 0 && s < 1000000) pf_say("PROFILE_FACT name=\"sound store\" output=\"%d,%d\" rate=%ld frames=%ld period=%s ms=%ld.%ld", c, d, r, s, per, s * 1000 / r, s * 10000 / r % 10);
    }
}
static const char *kind_of(int deck)              /* the ending of its file and nothing else of it */
{
    static const char *const K[] = { "mp3", "m4a", "aac", "wav", "aif", "aiff", "flac" };
    char path[512]; const char *p;
    if (rrp_deck_path(deck, path, sizeof path) || !(p = strrchr(path, '.'))) return "not known";
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcasecmp(p + 1, K[i])) return K[i];
    return "other";
}
static int reading(void)                         /* how often the threads that read the songs wake up */
{
    static struct pf_task a[PF_TASKS], b[PF_TASKS]; int rc, k = 0, na, n = 0; long from; char saw[72];
again:
    if ((rc = pf_ready(READ_MS + SPARE_MS)) != 0) { if (rc < 0) pf_end_song(); return ENDS; }
    na = pf_tasks(a, PF_TASKS); from = xrr_now_ms();
    for (int i = 0; i < READ_MS / 100; i++) {
        if (pf_wait(100)) return ENDS;
        pf_at(G.s + 6 + i / 10);
        const int no = pf_not_now(saw, sizeof saw);
        if (!no) continue;
        disturbed("reading", (i + 1) * 100, no, saw);
        if (++n < TRIES) goto again;
        pf_say("PROFILE_FACT name=\"songs\" how=\"not measured\" why=\"%s\"", pf_why(no));
        return GOOD;
    }
    int nb = pf_tasks(b, PF_TASKS); long ms = xrr_now_ms() - from; if (ms < 1) ms = 1;
    pf_say("PROFILE_FACT name=\"songs\" deck1=\"%s\" deck2=\"%s\"", kind_of(0), kind_of(1));
    for (int i = 0; i < nb; i++) for (int j = 0; j < na; j++) {
        if (a[j].tid != b[i].tid || strncmp(b[i].name, "PcmReader", 9)) continue;
        uint32_t n = b[i].free_ - a[j].free_; uint64_t us = b[i].us && a[j].us ? b[i].us - a[j].us : 0;
        pf_say("PROFILE_READING nr=%d rounds_a_second=%u share=%d.%d", ++k, (unsigned)((uint64_t)n * 1000 / (unsigned long)ms), T10(us / (unsigned long)ms));
    }
    return GOOD;
}
static int facts(void)
{
    item("Small questions about the player");
    chip(); pf_cache(); store();
    pf_say("PROFILE_FACT name=\"temperature\" how=\"not measured\"");
    if (pf_go_on()) return ENDS;
    int rc = reading();
    item_done(FACTS_S);
    return rc;
}

/* ---- the graphics chip: another part's, started from the poll thread ---- */
static struct { int want, is, waits, left; char what[48]; } X;       /* want: a part + 1; is: GX_, -1 = not answered yet */
static pthread_mutex_t g_xm = PTHREAD_MUTEX_INITIALIZER;
static void graphics_poll(int over)
{
    static int on; struct gx_show s;
    if (!xrr_gx_start || !xrr_gx_state) return;
    pthread_mutex_lock(&g_xm); int want = over ? 0 : X.want; pthread_mutex_unlock(&g_xm);
    int is = -1; memset(&s, 0, sizeof s);
    if (on && on != want) { if (xrr_gx_stop && xrr_gx_state(on - 1, NULL) == GX_RUNS) { xrr_gx_stop(); return; } on = 0; }
    if (want && !on) {
        int rc = xrr_gx_start(want - 1, pf_quick());
        if (rc == -1) return;                    /* one is at work: with the next look */
        if (rc) { is = xrr_gx_state(want - 1, NULL); if (is == GX_RUNS || is == GX_NOT_YET) is = GX_CANNOT; } else on = want;
    }
    if (on) is = xrr_gx_state(on - 1, &s);
    pthread_mutex_lock(&g_xm); X.is = is; X.waits = s.waits; X.left = s.left_s; snprintf(X.what, sizeof X.what, "%s", s.what); pthread_mutex_unlock(&g_xm);
}
static int graphics(int part)                    /* GX_, or -1 = all ends. The sound is that part's own business: two that ask for the longest gap would take it from each other */
{
    static const char *const NAME[] = { "The stock screen", "The graphics chip, off screen", "The graphics chip, songs play" };
    static const char *const WORD[] = { "not started", "runs", "done", "stopped", "sound came late", "not clean", "no answer", "not on this player" };
    static const int WAITS[] = { PN_NOW, PN_STOP, PN_STANDS, PN_AWAY };
    int is = -1, all = gx_takes(part); long from = xrr_now_ms();
    item(NAME[part]);
    pthread_mutex_lock(&g_xm); X.want = part + 1; X.is = -1; X.waits = 0; pthread_mutex_unlock(&g_xm);
    while (is <= GX_RUNS && !pf_stopped()) {
        int w, left;
        usleep(50 * 1000);
        pthread_mutex_lock(&g_xm); is = X.is; w = X.waits; left = X.left; pthread_mutex_unlock(&g_xm);
        pf_waits(w > 0 && w < 4 ? WAITS[w] : 0);
        if (is == GX_RUNS && left <= all) pf_at(G.s + all - left);
        if (xrr_now_ms() - from > (long)(all + 400) * pf_quick()) { is = GX_STOPPED; break; }
    }
    pf_waits(0);
    pthread_mutex_lock(&g_xm); X.want = 0; pthread_mutex_unlock(&g_xm);
    if (pf_stopped()) return -1;
    (void)xrr_prof_gap();                        /* its own is over: from here on it is ours again */
    pf_say("PROFILE_GRAPHICS part=\"%s\" is=\"%s\"", NAME[part], WORD[is >= 0 && is <= GX_CANNOT ? is : 0]);
    item_done(all);
    return is;
}
static void graphics_rows(void)
{
    static struct gx_screen s; static struct gx_chip c; const struct gx_page *p = NULL;
    if (xrr_gx_screen && xrr_gx_screen(&s)) { for (int i = 0; i < s.pages && i < GX_PAGES; i++) if (s.page[i].screen == 1) p = &s.page[i]; if (!p && s.pages > 0) p = &s.page[0]; }
    if (!p) return;
    struct pf_saved *r = row("Copy only what changed"); r->how = PF_COUNTED; r->sound = -1; r->gain[1] = p->save_known10; r->proven[1] = p->save_known10 > 0;
    if (xrr_gx_chip && xrr_gx_chip(&c) && c.clean && c.step[GX_WINDOWS].is == 1) {
        r = row("Graphics chip for the screen"); r->how = PF_COUNTED; r->sound = -1;
        r->gain[1] = (int32_t)((int64_t)(c.step[GX_WINDOWS].cpu_us - c.step[GX_WINDOWS].chip_own_us) * p->pictures10 / 10000); r->proven[1] = r->gain[1] > 0;
    }
}

/* ---- all of it ---- */
static int g_wants;
int pf_saves_wants(void) { return __atomic_load_n(&g_wants, __ATOMIC_ACQUIRE); }
static void wants(int w) { __atomic_store_n(&g_wants, w, __ATOMIC_RELEASE); }
void pf_saves_first(int parts) { wants(parts & PA_GRAPHICS && pf_graphics() == 2 ? SO_STILL | SO_LATER : SO_TWO | SO_MASTER); }
void pf_saves_poll(int over) { pf_deck3_poll(over); graphics_poll(over); }
static void summary(void)
{
    char t[80]; int best = -1;
    graphics_rows();
    pf_rank(g_r, g_rs);
    for (int i = 0; i < g_rs; i++) {
        pf_saved_line(&g_r[i], t, sizeof t); pf_line(g_r[i].how == PF_MEASURED && !g_r[i].sound, "%s", t);
        if (best < 0 && g_r[i].how && (g_r[i].proven[0] || g_r[i].proven[1])) best = i;
    }
    if (G.again[PN_AWAY]) pf_line(1, G.again[PN_AWAY] == 1 ? "You opened a menu or a list: one part was measured again" : "You opened a menu or a list: %d parts were measured again", G.again[PN_AWAY]);
    load_lines(); longest_line();
    if (G.high && G.high - G.low > G.high / 20) pf_line(1, "The clock fell to %d of %d MHz: let it cool and run it again", G.low, G.high);
    if (best >= 0) pf_in_one("Best: %s, %d.%d points", g_r[best].name, T10((g_r[best].proven[0] ? g_r[best].gain[0] : 0) + (g_r[best].proven[1] ? g_r[best].gain[1] : 0)));
    else if (g_rs && g_r[0].one && (g_r[0].gain[0] > 0 || g_r[0].gain[1] > 0)) pf_in_one("One pair only: %s, %d.%d points", g_r[0].name, T10(g_r[0].gain[0] > g_r[0].gain[1] ? g_r[0].gain[0] : g_r[0].gain[1]));
    else pf_in_one("%s", g_rs ? "No saving is proven" : "Done. The numbers are in the log");
}
static void own_cost(void)                       /* what the counting takes of a block itself */
{
    long ns = 0;
    for (int i = 0; i < 10; i++) { long a = pf_own_ns(); for (int k = 0; k < 100; k++) (void)xrr_span_clock(); a = pf_since_ns(a); if (!ns || a < ns) ns = a; }
    unsigned a_block = G.blocks ? G.clocks / G.blocks : 0;
    pf_say("PROFILE_COST clock_ns=%ld readings_a_block=%u us_a_block=%u.%u", ns / 100, a_block, (unsigned)(a_block * (ns / 100) / 1000), (unsigned)(a_block * (ns / 100) / 100 % 10));
    if (G.blocks) pf_say("PROFILE_WAITED longest_us=%u in=\"%s\" for=\"other threads, a lock or the memory\"", (unsigned)G.waited, G.waited_in);
}
void pf_saves(int parts)
{
    int rc = GOOD, chip_ok = 0, gx = parts & PA_GRAPHICS && pf_graphics() == 2;
    memset(&G, 0, sizeof G);
    memset(g_step, 0, sizeof g_step); g_rs = g_longs = 0;
    if (xrr_prof_near) { static struct xrr_prof_near n; xrr_prof_near(&n); }
    if (gx) { rc = graphics(GX_CHIP); chip_ok = rc == GX_DONE; rc = rc < 0 ? ENDS : GOOD; }       /* both decks stand still for it, so it comes first */
    wants(SO_TWO | SO_MASTER);
    if (rc != ENDS && parts & PA_FACTS) rc = facts();
    if (rc != ENDS && gx) rc = graphics(GX_SCREEN) < 0 ? ENDS : GOOD;
    if (rc != ENDS && gx && chip_ok) rc = graphics(GX_SONGS) < 0 ? ENDS : GOOD;
    if (rc != ENDS && parts & PA_SWITCHES) rc = switches();
    if (rc != ENDS && parts & PA_LOAD) { wants(SO_TWO | SO_MASTER | SO_EXTRA); rc = load(); }
    if (rc != ENDS && parts & PA_SOUND && !(parts & (PA_SWITCHES | PA_LOAD))) sound();
    pf_load(0, 0); pf_deck3(0); pf_soft(0); wants(0);
    say_longest(); own_cost();
    summary();
}
