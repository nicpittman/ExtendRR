/* gro_demo.c -- ExtendRR: the groovebox: DEMO. It opens by itself and plays its tour (gro_tour.c) over the song. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It only sets what the DJ's keys set, in the groove's own thread, so all that is heard is the groovebox itself. Never OUT: the room
 * hears nothing of it, and gro_open begins in the headphones. The bars are the ones that were heard, so it stands still when the song
 * does. The first key of the DJ's that is the groovebox's ends it (every one of them moves gro_dj.turn) and does what it always does.
 * Then the poll thread makes the setting ON, so that it does not begin again at the next power-on.
 */
#include "../../ui/say.h"
#include "gro_mod.h"

static int g_want, g_on, g_over;          /* wanted, from the poll thread; it plays; it is over, for the poll thread */
static int g_bar, g_last, g_asked, g_synth, g_its = GRO_AUTO;      /* the DJ's synth, the demo's */
static unsigned g_turn, g_held; static const char *g_text;

const char *gro_demo_text(void) { return g_text; }
int  gro_demo_on(void) { return GRO_GET(g_on); }
void gro_demo_want(int on) { GRO_SET(g_want, on); if (!on) GRO_SET(g_over, 0); }         /* in this order: it must not begin again */
int  gro_demo_over(void) { return GRO_GET(g_over); }
static void synth_back(void) { if (GRO_GET(gro_dj.synth) == g_its) GRO_SET(gro_dj.synth, g_synth); }        /* unless the DJ has just turned it */
void gro_demo_new(void) { if (GRO_GET(g_on)) synth_back(); GRO_SET(g_on, 0); g_held = 0; g_text = NULL; GRO_SET(g_over, 0); }

static void hold(unsigned bits)           /* the chords that it holds, and not the DJ's */
{
    if (g_held & ~bits) __atomic_fetch_and(&gro_dj.held, ~(g_held & ~bits), __ATOMIC_SEQ_CST);
    if (bits & ~g_held) __atomic_fetch_or(&gro_dj.held, bits, __ATOMIC_SEQ_CST);
    g_held = bits;
}
static void end(const char *why)
{
    hold(0); synth_back(); GRO_SET(g_on, 0); g_text = NULL; GRO_SET(g_over, 1);
    if (GRO_GET(gro_dj.follow) == GRO_FOLLOW_OFF) GRO_SET(gro_dj.follow, GRO_FOLLOW_DRUMS);       /* it was only off so that every step sounds as it says */
    xrr_log("GROOVE_DEMO ends after %d bars: %s", g_bar, why);
}
/* The parts, the rhythm, the kit and what the song may ask for are set a bar before, since they come with a bar's first beat; the hits at once */
static void ask(const struct gro_tour *now, const struct gro_tour *next)
{
    GRO_SET(gro_dj.energy, now->energy); GRO_SET(gro_dj.field, now->field); GRO_SET(gro_dj.which, now->which); g_its = now->synth - 1; GRO_SET(gro_dj.synth, g_its);
    GRO_SET(gro_dj.follow, next ? next->follow : now->follow);
    GRO_SET(gro_dj.parts, next ? next->parts : 0); GRO_SET(gro_dj.rhythm, next ? next->rhythm : 0); GRO_SET(gro_dj.kit, next ? next->kit : 0);
}
void gro_demo_look(const struct gro_room *r, const struct gro_now *o, int may)
{
    if (!g_on) {
        if (!GRO_GET(g_want) || GRO_GET(g_over) || !may || xrr_page_open()) return;
        if (GRO_GET(gro_dj.runs)) { gro_close("the demo begins"); return; }        /* it was in use, perhaps in the room: from the start, with the next look */
        gro_open(-1); g_turn = GRO_GET(gro_dj.turn); g_bar = 0; g_last = -1; g_asked = -1; g_held = 0; g_synth = GRO_GET(gro_dj.synth); GRO_SET(g_on, 1);
        ask(gro_tour_at(0), gro_tour_at(1)); GRO_SET(gro_dj.parts, 0);
        xrr_log("GROOVE_DEMO begins: headphones only");
        return;
    }
    if (GRO_GET(gro_dj.turn) != g_turn || !GRO_GET(gro_dj.runs)) { end("a key, or the groovebox went"); return; }
    if (!GRO_GET(g_want)) { end("switched"); GRO_SET(gro_dj.parts, 0); return; }
    const struct gro_tour *now = gro_tour_at(g_bar), *next = gro_tour_at(g_bar + 1);
    if (r->deck < 0 || !r->grid) { g_text = "PLAY A SONG WITH A BEAT GRID"; hold(0); return; }
    g_text = now->chords && r->key < 0 ? "CHORDS NEED A SONG WITH A KEY. THIS SONG HAS NONE" : now->follow == GRO_FOLLOW_ALL && !r->secs ? "FOLLOW NEEDS PHRASES FROM REKORDBOX. THIS SONG HAS NONE" : now->text;
    if (!o->runs || o->step < 0) return;
    if (g_last < 0) { g_last = (int)o->count; ask(now, next); }
    if ((int)o->count != g_last) {                                                 /* not the number of the bar: that begins again with a part of the song */
        g_last = (int)o->count; g_bar++;
        if (!next) { end("all of it was heard"); GRO_SET(gro_dj.parts, 0); return; }
        now = next; next = gro_tour_at(g_bar + 1); ask(now, next);
    }
    int last16 = o->step % 16 == 15, chord = (g_bar + 1) % 4;
    if (last16 && g_asked != g_bar && next && next->chords) {                      /* a sixteenth before the bar, or it comes late */
        g_asked = g_bar;
        if (next->chords == GRO_T_HOLD) hold(1u << chord);
        __atomic_fetch_or(&gro_dj.stabs, 1u << chord, __ATOMIC_SEQ_CST);
    }
    if (g_held && last16 && (!next || next->chords != GRO_T_HOLD)) hold(0);
}
