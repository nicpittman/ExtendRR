/* fx_snap.c -- ExtendRR: see fx_snap.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * An empty pad keeps what is on. From then on it is a pad as every other of the page: pressed, all of it is on; pressed again, what was
 * before is back; held, it is on until the pad is let go. From one snapshot to the next the way back stays the same: to what was there
 * before the first of them.
 */
#include <stdio.h>
#include <string.h>
#include "fx_snap.h"
#include "fx_chain.h"

#define SETTLE_MS 1500                       /* the player's type and the loop follow on their own threads */
#define HOLD_MS   300                        /* as every pad of the page (fx_play.c) */
static struct fx_snap g_s[FXB_N], g_now, g_before, g_back;       /* g_before: where a second press goes; g_back: where letting go of a held one goes */
static uint8_t g_full[FXB_N];
static int g_on = -1, g_was = -1, g_began = -1;                  /* the one that is on; the one before a held one; the pad whose press has called one back */
static long g_since;

int fx_snap_any(const struct fx_snap *s) { return s->a >= 0 || s->color > 0 || s->loop[0]; }
static int same(const struct fx_snap *x, const struct fx_snap *y)        /* the same is on, wherever BEAT stands by now */
{
    if (x->a < 0 && !x->color) return y->loop[0] != 0;                   /* a loop and nothing else */
    return x->a == y->a && x->b == y->b && x->color == y->color;
}
static const char *beats(const uint16_t n[2], char *o, size_t cap)
{
    if (n[1] > 1) snprintf(o, cap, "%u/%u", n[0], n[1]); else snprintf(o, cap, "%u", n[0]);
    return o;
}
static int second(const struct fx_snap *s) { return s->b >= 0 && s->stand >= 0 ? s->stand : s->b; }      /* by the name it was chosen by */
static const char *short_of(int tile) { return tile >= 0 && tile < FXT_N ? FX_SHORT[tile] : "FX"; }
void fx_snap_name(const struct fx_snap *s, char *o, size_t cap)
{
    char part[4][12], len[12]; int n = 0;
    if (s->a >= 0) snprintf(part[n++], 12, "%s", short_of(s->a));
    if (s->b >= 0) snprintf(part[n++], 12, "%s", short_of(second(s)));
    if (s->color) snprintf(part[n++], 12, "%s", s->cname);
    if (s->loop[0]) snprintf(part[n++], 12, "LOOP %.6s", beats(s->loop, len, sizeof len));
    if (n > 1) for (char *c = part[0]; (c = strchr(c, ' ')); ) memmove(c, c + 1, strlen(c));      /* the tile cuts at the first space */
    if (n > 2) snprintf(o, cap, "%s +%d MORE", part[0], n - 1);
    else if (n == 2) snprintf(o, cap, "%s %s", part[0], part[1]);
    else snprintf(o, cap, "%s", n ? part[0] : "");
}
void fx_snap_words(const struct fx_snap *s, char *o, size_t cap)
{
    static const char *const BEAT[] = { "1/16", "1/8", "1/4", "1/2", "3/4", "1", "2", "4", "8", "16" };
    char len[12]; size_t at = 0; o[0] = 0;
#define ADD(...) do { int k = snprintf(o + at, cap - at, __VA_ARGS__); at += k > 0 ? (size_t)k : 0; if (at >= cap) return; } while (0)
    for (int i = 0; i < 2; i++) { int t = i ? second(s) : s->a; if (t >= 0) ADD("%s%s", at ? " + " : "", FX_TILE[t].name); }
    if (s->a >= 0 && s->percent != FXP_NO_PERCENT) ADD(" %d%%", s->percent);
    else if (s->a >= 0 && s->beat >= 0 && s->beat < FX_LENGTHS && s->pick[0] < 0) ADD(" %s BEAT%s", BEAT[s->beat], s->beat > 5 ? "S" : "");
    if (s->color) ADD("%sCOLOR %s", at ? " + " : "", s->cname);
    if (s->loop[0]) ADD("%sLOOP %s", at ? " + " : "", beats(s->loop, len, sizeof len));
#undef ADD
}

void fx_snap_look(const struct fx_snap *is, long t)
{
    g_now = *is;
    if (g_on >= 0 && t - g_since > SETTLE_MS && !same(&g_s[g_on], is)) g_on = -1;      /* the DJ went on from there: this is no snapshot any more */
}
int fx_snap_press(int i, int down, int ms, long t, struct fx_snap *to, char *says, size_t cap)
{
    char w[64];
    if (cap) says[0] = 0;
    if (i < 0 || i >= FXB_N) return 0;
    if (!down) {
        int mine = g_began == i && ms >= HOLD_MS && g_on == i;
        if (g_began == i) g_began = -1;
        if (!mine) return 0;
        *to = g_back; g_on = g_was; g_since = t;
        return 1;
    }
    g_began = -1;
    if (!g_full[i]) {
        if (!fx_snap_any(&g_now)) { snprintf(says, cap, "Nothing is on: start an effect or a loop first"); return 0; }
        g_s[i] = g_now; if (!g_now.color) g_s[i].cbank = -1;
        g_full[i] = 1; g_on = i; g_since = t; g_before = FX_SNAP_NONE; g_before.cbank = g_now.cbank;
        fx_snap_words(&g_s[i], w, sizeof w); snprintf(says, cap, "Saved: %s", w);
        return 0;
    }
    if (g_on == i) { *to = g_before; g_on = -1; return 1; }
    g_back = g_now; g_was = g_on; g_began = i;
    if (g_on < 0) g_before = g_now;
    *to = g_s[i]; if (to->loop_ch) to->loop_deck = -1;              /* only here: on the way back a loop goes to the deck it was on */
    g_on = i; g_since = t;
    return 1;
}
int fx_snap_empty(int i, char *says, size_t cap)
{
    if (cap) says[0] = 0;
    if (i < 0 || i >= FXB_N || !g_full[i]) return 0;
    g_full[i] = 0; if (g_on == i) g_on = -1;
    snprintf(says, cap, "Emptied. The next press saves what is on");
    return 1;
}
static const char *push_does(int i) { return !g_full[i] ? fx_snap_any(&g_now) ? "save what is on" : "nothing is on to save" : g_on == i ? "return" : "switch it on"; }
void fx_snap_bank(struct fx_guest_bank *o, int cur)
{
    char w[64]; int any = fx_snap_any(&g_now); char names[FXB_N][19];
    memset(o, 0, sizeof *o);
    snprintf(o->name, sizeof o->name, "SNAPSHOTS");
    for (int i = 0; i < FXB_N; i++) if (g_full[i]) fx_snap_name(&g_s[i], names[i], sizeof names[i]);
    for (int i = 0; i < FXB_N; i++) {
        if (g_full[i]) snprintf(o->tile[i].name, sizeof o->tile[i].name, "%s", names[i]); else snprintf(o->tile[i].name, sizeof o->tile[i].name, "KEEP");
        o->tile[i].is = !g_full[i] ? any ? FXG_IDLE : FXG_CANNOT : g_on == i ? FXG_ON : FXG_IDLE;
    }
    for (int i = 0; i < FXB_N; i++) if (g_full[i]) {              /* two alike: the pad's number tells them apart */
        for (int j = i + 1; j < FXB_N; j++) if (g_full[j] && !strcmp(names[i], names[j])) {
            snprintf(o->tile[i].name, sizeof o->tile[i].name, "%d %.16s", i + 1, names[i]);
            snprintf(o->tile[j].name, sizeof o->tile[j].name, "%d %.16s", j + 1, names[j]);
        }
    }
    if (cur < 0 || cur >= FXB_N) return;
    snprintf(o->knob, sizeof o->knob, "%s", push_does(cur));
    if (!g_full[cur]) snprintf(o->help, sizeof o->help, any ? "Press KEEP: the pad saves what is on now" : "Start an effect or a loop, then press KEEP");
    else if (g_on == cur) snprintf(o->help, sizeof o->help, "Again: return   SHIFT + PUSH: empty it");
    else { fx_snap_words(&g_s[cur], w, sizeof w); snprintf(o->help, sizeof o->help, "%s", w); }
}
