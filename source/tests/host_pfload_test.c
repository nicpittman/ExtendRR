/* host_pfload_test.c -- ExtendRR: the load test hands the sound thread no memory that nobody has written to yet (src/mods/profile/pf_load.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The kernel gives such a page at the first write. In the sound thread that made a block of 1.4 ms out of effects that take 0.15. The stand-in
 * for calloc and malloc fills with 0x55: a page that still has only that is one the sound thread would be the first to touch.
 */
#include "host.h"
static struct { unsigned char *m; size_t n; } t_got[16]; static int t_n;
static void *t_mem(size_t n) { unsigned char *m = malloc(n); if (m) memset(m, 0x55, n); if (m && t_n < 16) { t_got[t_n].m = m; t_got[t_n++].n = n; } return m; }
static void *t_calloc(size_t n, size_t each) { return t_mem(n * each); }
#include "../src/core/xrr.h"
#include "../src/mods/beatx/fx_list.h"
#include "../src/mods/beatx/fx_unit.h"
#include "../src/mods/decktest/dt_songs.h"
#include "../src/mods/decks/decks.h"
#include "../src/mods/groove/groove.h"
#define calloc t_calloc
#define malloc t_mem
#include "../src/mods/profile/pf_load.c"
#undef calloc
#undef malloc
static int t_bare = -1, t_seen;                      /* pages nobody had written to at the moment the sound thread may begin */
static void count(void)
{
    t_bare = 0; t_seen = 0;
    for (int i = 0; i < t_n; i++) for (size_t at = 0; at + 4096 <= t_got[i].n; at += 4096, t_seen++) { size_t k = 0; while (k < 4096 && t_got[i].m[at + k] == 0x55) k++; t_bare += k == 4096; }
}
void fx_unit_init(struct fx_unit *u, float *mem) { (void)u; (void)mem; }
void fx_unit_run(struct fx_unit *u, const struct fx_want *w, const struct fx_beat *b, float rate, float *lr, int n) { (void)u; (void)w; (void)b; (void)rate; (void)lr; (void)n; }
const struct fx_def FX_LIST[FXL_N];
int  xrr_master_install(void) { return 0; }
int  xrr_master_set_mix(int k, void (*f)(float *, int)) { (void)k; (void)f; return 0; }
int  xrr_master_runs(int k) { (void)k; return 0; }
void xrr_master_run(int k, int on) { (void)k; if (on) count(); }
void xrr_prof_guard(uint32_t us) { (void)us; }
int  xrr_prof_guarded(void) { return 0; }

int main(void)
{
    char t[120]; const int rc = pf_load(LD_SWEEP | LD_ECHO | LD_SPACE | LD_RISER, 1000);
    snprintf(t, sizeof t, "every page was written to before the sound thread gets it: %d of %d were not", t_bare, t_seen); CHECK(!rc && t_seen > 50 && !t_bare, t);
    CHECK(!pf_load(0, 0), "and it is given back");
    RESULT();
}
