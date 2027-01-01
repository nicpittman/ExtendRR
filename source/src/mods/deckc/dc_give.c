/* dc_give.c -- ExtendRR, deck C: when to load, place, start and tune the real deck that takes its song over. See dc_give.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "dc_give.h"

#define MS          1000LL
#define LOAD_MS     15000        /* a long song from a slow stick */
#define SETTLE_MS   400          /* after the load, a place, a start: until the player says where it really is */
#define AHEAD_MS    1200         /* so far on it starts; with every try more */
#define LEAD_US     6000         /* from the call to the first sound, as launch.c. A little off is tuned away, more is learned */
#define TRIES       4
#define NEAR        18           /* 0.4 ms: there. Two of the same song a ms apart sound hollow while the room has both */
#define ENOUGH      132          /* 3 ms: good enough if it does not get nearer */
#define KEEP        44           /* 1 ms: from here on it is tuned again, as long as nobody hears it */
#define FAR         11025        /* a quarter of a second: tuning would take too long, another start */
#define ROUNDS      14
#define BEND        2000         /* 2 %, for the tuning */
#define SOON        2205         /* 50 ms: near enough to go on with, for the moment the fader moves */
#define UP          250          /* of 256: the fader is up */
#define QUIET_MS    500          /* so long the room hears nothing of deck C */

static void to(struct gv *g, int st, int64_t us, int wait_ms) { g->st = st; g->since = us; g->until = us + wait_ms * MS; g->n = 0; }
static void tempo(struct gv *g, struct gv_do *o, int32_t t) { if (t == g->set) return; o->tempo_set = 1; o->tempo = g->set = t; }
static void fail(struct gv *g, const struct gv_see *s, struct gv_do *o, int why)
{
    if (g->started && s->plays && s->level <= 1) { o->press = 1; o->on = 0; }                 /* nobody hears it: it does not run on by itself */
    to(g, GV_FAILED, s->us, 0); g->why = why; g->share = 1000; g->started = 0;
}
void gv_begin(struct gv *g, int64_t us) { memset(g, 0, sizeof *g); g->share = 1000; g->set = INT32_MIN; g->lead = LEAD_US; to(g, GV_LOADS, us, 0); g->n = -1; }
/* The middle twelve of 24 looks: how far it is ahead. Both places come in blocks, so one look is a ms off. 0 = not enough of them yet */
static int look(struct gv *g, const struct gv_see *s)
{
    int32_t v = s->pos - s->c; int i;
    if (g->n < 0) g->n = 0;
    for (i = g->n; i > 0 && g->d[i - 1] > v; i--) g->d[i] = g->d[i - 1];
    g->d[i] = v;
    if (++g->n < 24) return 0;
    int64_t sum = 0; for (i = 6; i < 18; i++) sum += g->d[i];
    g->off_by = (int32_t)(sum / 12); g->n = 0;
    return 1;
}
static int32_t far(int32_t v) { return v < 0 ? -v : v; }
/* 1 = Master Tempo is not as on deck C yet: asked for */
static int other_key(struct gv *g, const struct gv_see *s, struct gv_do *o)
{
    if (!s->mt == !s->mt_c) { g->mts = 0; return 0; }
    if (++g->mts > 5) { fail(g, s, o, GV_W_MT); return 1; }
    o->mt_set = 1; o->mt = s->mt_c != 0; g->until = s->us + SETTLE_MS * MS; g->n = 0;
    return 1;
}
void gv_step(struct gv *g, const struct gv_see *s, struct gv_do *o)
{
    int ready;
    memset(o, 0, sizeof *o);
    if (g->st == GV_OFF || g->st >= GV_DONE) return;
    if (s->off) { fail(g, s, o, GV_W_OFF); return; }
    if (!s->c_plays) { fail(g, s, o, GV_W_ENDED); return; }
    if (s->song < 0 || (g->st > GV_LOADS && !s->song)) { g->started = 0; fail(g, s, o, GV_W_TAKEN); return; }                  /* somebody loaded something else: it is that deck's again */
    if (g->st > GV_WAITS && !s->plays && s->us - g->since > 1000 * MS) { g->started = 0; fail(g, s, o, g->st == GV_ALIGNS ? GV_W_START : GV_W_TAKEN); return; }
    if (g->st < GV_THERE && s->level > 1) {      /* the fader comes too soon. If that deck is about there, that is how it goes; else it is stopped, or the room hears the song twice */
        if (g->st == GV_ALIGNS && s->plays && far(s->pos - s->c) <= SOON) { tempo(g, o, s->tempo); g->base = s->tempo; to(g, GV_GOES, s->us, 0); }
        else { int ours = g->started; fail(g, s, o, GV_W_SOON); if (ours && s->plays) { o->press = 1; o->on = 0; } return; }
    }
    ready = s->us >= g->until;
    switch (g->st) {
    case GV_LOADS:
        if (g->n < 0) { g->n = 0; o->load = s->song != 1; return; }                             /* it is on that deck already: fine */
        if (s->us - g->since > LOAD_MS * MS) { fail(g, s, o, GV_W_LOAD); return; }
        if (s->song != 1) { g->until = s->us + SETTLE_MS * MS; return; }
        if (!ready) return;
        g->base = s->tempo; tempo(g, o, g->base); to(g, GV_PLACES, s->us, 0); g->n = -1;
        return;
    case GV_PLACES:
        if (g->n == -2) { if (!ready || s->plays) return; g->n = -1; }                          /* it was just stopped for another try */
        if (s->plays) { fail(g, s, o, GV_W_TAKEN); return; }                                     /* the DJ was first */
        if (g->n < 0) {
            if (++g->tries > TRIES) { fail(g, s, o, GV_W_PLACE); return; }
            g->at = s->c + (int32_t)((AHEAD_MS + 600LL * (g->tries - 1)) * 441 / 10); g->n = 0;
            o->place_set = 1; o->place = g->at; g->until = s->us + SETTLE_MS * MS; return;
        }
        if (!ready) return;
        if (other_key(g, s, o)) return;
        if (far(s->pos - g->at) > FAR || s->pos - s->c < 4410) { g->n = -1; return; }           /* it did not go there, or not in time */
        g->at = s->pos; to(g, GV_WAITS, s->us, 0);
        return;
    case GV_WAITS:
        if (s->plays) { fail(g, s, o, GV_W_TAKEN); return; }
        if (s->c + (int32_t)(g->lead * 441LL / 10000) < g->at) return;
        o->press = 1; o->on = 1; g->started = 1; to(g, GV_ALIGNS, s->us, SETTLE_MS);
        return;
    case GV_ALIGNS: case GV_THERE:
        if (g->st == GV_THERE && s->level > 1) { tempo(g, o, g->base); to(g, GV_GOES, s->us, 0); break; }
        if (g->st == GV_THERE && !s->vol) {                      /* the room hears neither: it is that deck's without a fader */
            if (!g->quiet) g->quiet = s->us;
            if (s->us - g->quiet >= QUIET_MS * MS) { tempo(g, o, g->base); g->unheard = 1; to(g, GV_DONE, s->us, 0); g->started = 0; return; }
        } else g->quiet = 0;
        if (!ready || !s->plays) return;
        if (!s->mt != !s->mt_c) { if (g->st == GV_THERE) to(g, GV_ALIGNS, s->us, 0); other_key(g, s, o); return; }
        if (s->tempo != g->base) { g->base = s->tempo; g->n = 0; }                               /* deck C follows the other deck's slider: so does it */
        if (g->set != g->base) { tempo(g, o, g->base); g->until = s->us + 150 * MS; g->n = 0; return; }       /* a tuning is over */
        if (!look(g, s)) return;
        if (far(g->off_by) > FAR) {
            if (g->tries >= TRIES) { fail(g, s, o, GV_W_TIME); return; }
            g->lead -= (int32_t)((int64_t)g->off_by * 10000 / 441); g->lead = g->lead < 0 ? 0 : g->lead > 800000 ? 800000 : g->lead;           /* it takes longer than thought: pressed earlier */
            o->press = 1; o->on = 0; g->started = 0; to(g, GV_PLACES, s->us, 0); g->until = s->us + SETTLE_MS * MS; g->n = -2; return;
        }
        if (far(g->off_by) <= (g->st == GV_THERE ? KEEP : NEAR)) { if (g->st == GV_ALIGNS) { g->rounds = 0; to(g, GV_THERE, s->us, 0); } else g->until = s->us + 500 * MS; return; }
        if (++g->rounds > ROUNDS && g->st == GV_ALIGNS) {
            if (far(g->off_by) <= ENOUGH) { g->rounds = 0; to(g, GV_THERE, s->us, 0); } else fail(g, s, o, GV_W_TIME);
            return;
        }
        {   int32_t b = far(g->off_by) < 220 ? BEND / 4 : BEND;                                  /* behind: faster, for as long as it takes */
            tempo(g, o, g->base + (g->off_by > 0 ? -b : b)); g->until = s->us + (int64_t)far(g->off_by) * 10000 / 441 * 100000 / b; g->n = 0; }
        return;
    case GV_GOES: if (s->tempo != g->base) tempo(g, o, g->base = s->tempo); break;              /* the MASTER's slider moves: both go along */
    default: return;
    }
    /* the fader says how much is that deck's; the rest of what the room had of deck C is deck C's */
    int its = s->level >= UP ? 1000 : s->level * 1000 / 256;
    g->share = its >= s->vol ? 0 : (int)(((int64_t)(s->vol - its) * 1000 + s->vol / 2) / s->vol);
    if (s->level <= 1) { g->share = 1000; to(g, GV_THERE, s->us, 0); g->full = 0; return; }      /* down again: as before */
    if (g->share) { g->full = 0; return; }
    if (!g->full) g->full = s->us;
    if (s->us - g->full >= 300 * MS) { to(g, GV_DONE, s->us, 0); g->started = 0; }
}
