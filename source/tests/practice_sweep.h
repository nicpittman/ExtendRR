/* practice_sweep.h -- ExtendRR: how much error in the position readings the lock test stands.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE). Part of host_practice_test.c.
 *
 * Three decks that are not a matter of opinion, each many times: OUT, steady at 1.5 x the tolerance
 * (a lock is false); IN, steady at half the tolerance (no lock within 16 beats is a miss, a lock that
 * breaks is a loss); and what the game then reports about IN: corrections nobody made and the error
 * of the furthest beat.
 */
struct sw { double f, miss, loss, phantom, err; };
static struct sw sweep_one(int level, double uni, double wander, double old, int n)
{
    struct sw r = { 0, 0, 0, 0, 0 };
    double tol = bm_levels[level].tol_us / 1000.0;
    for (int i = 0; i < n; i++) {
        struct sim s; double side = i & 1 ? 1 : -1;
        sim_new(&s, level, 128, 125, 1000 + i); s.noise = NOISE_UNIT; s.uni = uni; s.wander = wander; s.old = old;
        sim_start(&s, 0); match_tempo(&s, 0); s.beat[1] += (side * tol * 1.5 - true_off(&s)) / beat_ms(&s, 1);
        sim_until(&s, ENDS, 60000); r.f += s.n[2] > 0;
        sim_new(&s, level, 128, 125, 5000 + i); s.noise = NOISE_UNIT; s.uni = uni; s.wander = wander; s.old = old;
        sim_start(&s, 0); match_tempo(&s, 0); s.beat[1] += (side * tol * 0.5 - true_off(&s)) / beat_ms(&s, 1);
        unsigned e = sim_until(&s, BM_E_LOCKED, 16 * 469);
        r.miss += !(e & BM_E_LOCKED);
        if (e & BM_E_LOCKED) {
            sim_until(&s, ENDS | BM_E_LOST, 60000);
            r.loss += s.n[3] > 0; r.phantom += s.g.res.corr_hold > 0; r.err += s.g.res.worst_us / 1000.0 - tol * 0.5;
        }
    }
    r.f *= 100.0 / n; r.miss *= 100.0 / n; r.loss *= 100.0 / n; r.phantom *= 100.0 / n; r.err /= n;
    return r;
}
static int sw_ok(struct sw r) { return r.f <= 1 && r.miss <= 1 && r.loss <= 1 && r.phantom <= 1; }
static void sweep_print(void)
{
    static const double U[] = { 0, 5, 10, 15, 20, 25, 30, 40, 50 }, W[] = { 0, 1, 2, 3, 4, 5, 6, 8, 10 }, O[] = { 3, 10, 20, 30, 35, 40, 50, 60, 70 };
    static const char *const T[] = { "every reading +- ms", "wandering error +- ms", "share of readings from a late block, percent" };
    for (int k = 0; k < 3; k++) {
        printf("%s, on top of the unit model; percent of rounds: false lock / missed / lost / phantom correction, error of the worst beat in ms\n", T[k]);
        for (int l = 0; l < BM_LEVELS; l++) for (int i = 0; i < 9; i++) {
            struct sw r = k == 2 ? sweep_one(l, 0, 0, O[i] / 100, 300) : k ? sweep_one(l, 0, W[i], 0, 300) : sweep_one(l, U[i], 0, 0, 300);
            printf("level %d tol %2d  %2.0f  %5.1f %5.1f %5.1f %5.1f  %4.1f %s\n", l + 1, (int)bm_levels[l].tol_us / 1000, k == 2 ? O[i] : k ? W[i] : U[i], r.f, r.miss, r.loss, r.phantom, r.err, sw_ok(r) ? "ok" : "-");
        }
    }
}
static void t_sweep(void)
{
    for (int l = 0; l < BM_LEVELS; l++) {
        struct sw a = sweep_one(l, 0, 0, 0, 100), b = sweep_one(l, 5, 0, 0, 100), c = sweep_one(l, 0, 3, 0, 100), d = sweep_one(l, 0, 0, 0.2, 100);
        CHECKF(sw_ok(a) && a.err < 2, "level %d with the unit's own noise: false %.0f %%, missed %.0f %%, lost %.0f %%, phantom %.0f %%, worst beat read %.1f ms too far", l + 1, a.f, a.miss, a.loss, a.phantom, a.err);
        CHECKF(sw_ok(b) && b.err < 4, "level %d with +-5 ms more on every reading: at most 1 %% of rounds wrong, worst beat %.1f ms too far", l + 1, b.err);
        CHECKF(sw_ok(c) && c.err < 5, "level %d with an error that wanders +-3 ms: at most 1 %% of rounds wrong, worst beat %.1f ms too far", l + 1, c.err);
        CHECKF(sw_ok(d) && d.err < 4, "level %d with 20 %% late blocks instead of 3 %%: at most 1 %% of rounds wrong, worst beat %.1f ms too far", l + 1, d.err);
    }
}
