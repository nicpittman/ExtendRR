/* mon_sum.c -- ExtendRR: what the numbers of the Performance page mean, in words (see mon.h). Pure: no player, no clock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every percentage is the mean of the last five seconds. A thread that moves between the two processors is counted where it was seen.
 * The verdict looks at what a DJ would hear or see, the worst first: the sound broke off; the sound has little time left; memory is
 * short; a processor is full. It does not flicker: each of them ends later than it begins. What to switch off is what was measured to
 * take the most there, by its name in the menu, and only if it is ours: else it says that the stock player needs it.
 * Of the memory only what is ours for sure is called ours (lookinside/li_size.h): ExtendRR lives inside the player's program.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "mon.h"

#define FULL_FROM 92                             /* percent of a processor */
#define FULL_TO   86
#define TIGHT_FROM 75                            /* percent of the time the sound has */
#define TIGHT_TO   65
#define LOW_FROM  40                             /* MB, as Full check and the FX page have it */
#define LOW_TO    48
#define DROP_S    60
#define WORTH     30                             /* tenths of a percent: less than this is not worth switching off */

static const struct { const char *begins, *name; int keep; } WHO[] = {      /* keep: nobody can switch it off, or should */
    { "xrr-brw", "Song list", 0 }, { "xrr-cover", "Song list", 0 }, { "xrr-wave", "Waveform", 0 }, { "xrr-stem", "Stems", 0 }, { "xrr-deckc", "Deck 3", 0 }, { "xrr_xd", "Deck 3", 0 },
    { "xrr-dd", "Deck demo", 0 }, { "xrr-deckdemo", "Deck demo", 0 }, { "xrr-groove", "Groovebox", 0 }, { "xrr-samples", "Sample pad", 0 }, { "xrr-smp", "Sample pad", 0 }, { "xrr-clip", "Clip", 0 }, { "xrr-roll", "Rickroll", 0 },
    { "xrr-automix", "Automix", 0 }, { "xrr-radio", "Radio", 0 }, { "xrr-pads", "Pad lights", 0 }, { "xrr-fx", "FX page", 0 }, { "xrr-eq", "EQ style", 0 }, { "xrr-tele", "DJ Telemetry", 0 }, { "xrr-logusb", "Log to USB", 0 },
    { "xrr-practice", "Beatmatching", 0 }, { "xrr-warn", "Warnings", 0 }, { "xrr-setlist", "Set list", 0 }, { "xrr-launch", "Launch on bar", 0 }, { "xrr-glide", "Tempo glide", 0 }, { "xrr-jump", "Beat jump 3 + 4", 0 }, { "xrr-save", "Save log", 1 }, { "xrr-autosave", "Save log", 1 }, { "xrr-decktest", "the test", 0 }, { "xrr-profile", "the test", 0 }, { "xrr-fullcheck", "the test", 0 },
    { "xrr-menu", "Menu", 1 }, { "xrr-look", "Terminal", 1 }, { "xrr_keep", "SONG RESCUE", 0 },
};
static const char *who(const char *thread, int vj, int *keep)
{
    *keep = 0;
    if (!strncmp(thread, "xrr-cdjview", 11)) return vj ? "VJ View" : "CDJ View";
    for (unsigned i = 0; i < sizeof WHO / sizeof *WHO; i++) if (!strncmp(thread, WHO[i].begins, strlen(WHO[i].begins))) { *keep = WHO[i].keep; return WHO[i].name; }
    *keep = 1;
    return XRR_PRODUCT " core";
}
struct part { const char *name; int keep; unsigned long t[2], spare[2]; };      /* hundredths of a second, by processor */
static struct part *part(struct part *p, int *n, const char *name, int keep)
{
    int i = 0;
    while (i < *n && strcmp(p[i].name, name)) i++;
    if (i == *n) { memset(&p[i], 0, sizeof *p); p[i].name = name; p[i].keep = keep; ++*n; }
    return &p[i];
}
/* Of our threads, what each used between two readings. One that is not in both begins to count with the next */
static void threads(const struct mon_raw *a, const struct mon_raw *b, struct part *p, int *n, int vj)
{
    for (int i = 0; i < b->n; i++) for (int k = 0; k < a->n; k++) if (a->th[k].tid == b->th[i].tid && b->th[i].t >= a->th[k].t) {
        int keep; const char *name = who(b->th[i].name, vj, &keep); struct part *to = part(p, n, name, keep);
        (b->th[i].spare ? to->spare : to->t)[b->th[i].core & 1] += b->th[i].t - a->th[k].t;
    }
}
static int percent(unsigned long part, unsigned long of) { return !of ? -1 : part >= of ? 100 : (int)((part * 100 + of / 2) / of); }
static int tenths(unsigned long part, unsigned long of) { return !of ? 0 : part >= of ? 1000 : (int)((part * 1000 + of / 2) / of); }

static const char *const IN_SOUND[MS_N] = { [MS_COLOR] = "Color FX", [MS_BEAT] = "Beat FX", [MS_MASTER] = "Deck 3, Groovebox, samples" };
/* One of our parts to the list, the most first; what is under a tenth of a percent is left out, and so are the least when it is full */
static void add(struct mon_now *o, const char *name, int v, int where, int spare)
{
    int at = o->nparts;
    if (v < 1) return;
    while (at > 0 && o->part[at - 1].v < v) at--;
    if (at == MON_PARTS) return;
    if (o->nparts < MON_PARTS) o->nparts++;
    memmove(&o->part[at + 1], &o->part[at], (size_t)(o->nparts - 1 - at) * sizeof o->part[0]);
    snprintf(o->part[at].name, sizeof o->part[at].name, "%s", name); o->part[at].v = v; o->part[at].where = (uint8_t)where; o->part[at].spare = (uint8_t)spare;
}
/* readings a and b, and those between: what was used, out of what there was */
static void between(const struct mon_raw *r, int from, int to, int vj, struct mon_now *o, struct part *p, int *n, int fx[MS_N])
{
    unsigned long all[2] = { 0, 0 }, busy[2] = { 0, 0 }, ours[2] = { 0, 0 }, spare[2] = { 0, 0 }, sound = 0, sound_ms = 0, fine_ms = 0, us[MS_N] = { 0 };
    *n = 0;
    for (int i = from; i < to; i++) {
        const struct mon_raw *a = &r[i], *b = &r[i + 1]; unsigned long ms = b->ms > a->ms ? (unsigned long)(b->ms - a->ms) : 0;
        for (int c = 0; c < 2; c++) if (a->all[c] && b->all[c] > a->all[c]) { all[c] += b->all[c] - a->all[c]; if (b->busy[c] > a->busy[c]) busy[c] += b->busy[c] - a->busy[c]; }
        threads(a, b, p, n, vj);
        if (a->sound && b->sound && b->sound_t >= a->sound_t) { sound += (b->sound_t - a->sound_t) * 10; sound_ms += ms; }
        if (a->fine && b->fine) { fine_ms += ms; for (int k = 0; k < MS_N; k++) us[k] += (uint32_t)(b->fx_us[k] - a->fx_us[k]); }
    }
    for (int i = 0; i < *n; i++) for (int c = 0; c < 2; c++) { ours[c] += p[i].t[c]; spare[c] += p[i].spare[c]; }
    o->sound = sound_ms ? percent(sound, sound_ms) : -1; o->sound_ours = -1;
    for (int k = 0; k < MS_N; k++) fx[k] = fine_ms ? tenths(us[k] / 1000, fine_ms) : -1;
    if (fine_ms) { o->sound_ours = percent((us[0] + us[1] + us[2]) / 1000, fine_ms); if (o->sound >= 0 && o->sound_ours > o->sound) o->sound_ours = o->sound; }
    for (int c = 0; c < 2; c++) {
        unsigned long all_c = all[c], used = busy[c] > spare[c] ? busy[c] - spare[c] : 0;
        o->core[c] = percent(used, all_c); o->spare[c] = percent(spare[c], all_c);
        int in = percent(ours[c], all_c); if (c == 1 && o->sound_ours > 0) in += o->sound_ours;      /* the sound is on processor 1 */
        o->ours[c] = o->core[c] < 0 ? -1 : in > o->core[c] ? o->core[c] : in;
    }
    o->nparts = 0;
    for (int i = 0; i < *n; i++) {
        int a = tenths(p[i].t[0], all[0]), b = tenths(p[i].t[1], all[1]), s = tenths(p[i].spare[0], all[0]) + tenths(p[i].spare[1], all[1]);
        add(o, p[i].name, a + b, a && b ? MP_BOTH : b ? MP_CORE1 : MP_CORE0, 0); add(o, p[i].name, s, p[i].spare[1] > p[i].spare[0] ? MP_CORE1 : MP_CORE0, 1);
    }
    for (int k = 0; k < MS_N; k++) add(o, IN_SOUND[k], fx[k], MP_SOUND, 0);
}
static void most_of_core(const struct part *p, int n, int c, unsigned long all, char *out, size_t len)
{
    int best = -1, v = WORTH - 1;
    for (int i = 0; i < n; i++) if (!p[i].keep && tenths(p[i].t[c], all) > v) { v = tenths(p[i].t[c], all); best = i; }
    if (best < 0) snprintf(out, len, "This is the stock player, not " XRR_PRODUCT);
    else snprintf(out, len, "Switch off: %s, uses %d %% there", p[best].name, (v + 5) / 10);
}
static void most_of_sound(const int fx[MS_N], char *out, size_t len)
{
    static const char *const FX[MS_N] = { [MS_COLOR] = "the COLOR FX", [MS_BEAT] = "the BEAT FX", [MS_MASTER] = "Deck 3, Groovebox or samples" };
    int best = 0;
    for (int i = 1; i < MS_N; i++) if (fx[i] > fx[best]) best = i;
    if (fx[best] < 0) snprintf(out, len, "Finding the reason");
    else if (fx[best] < WORTH) snprintf(out, len, "This is the stock player, not " XRR_PRODUCT);
    else snprintf(out, len, "Switch off: %s, %d %% of its time", FX[best], (fx[best] + 5) / 10);
}
static void fine(struct mon_now *o)
{
    if (o->sound >= 0) snprintf(o->say, sizeof o->say, "All good. Sound: %d %% free", 100 - o->sound);
    else snprintf(o->say, sizeof o->say, "All good");
}
static void judge(struct mon_sum *s, const struct part *p, int n, const int fx[MS_N])
{
    struct mon_now *o = &s->now; const struct mon_raw *a = &s->r[0], *b = &s->r[s->n - 1];
    for (int c = 0; c < 2; c++) s->full[c] = o->core[c] >= (s->full[c] ? FULL_TO : FULL_FROM);
    s->tight = o->sound >= (s->tight ? TIGHT_TO : TIGHT_FROM);
    s->low = o->left_mb >= 0 && o->left_mb < (s->low ? LOW_TO : LOW_FROM);
    o->todo[0] = 0;
    if (o->drop_s >= 0 && o->drop_s < DROP_S) {
        o->grade = MG_BAD;
        char ago[32]; if (o->drop_s < 3) snprintf(ago, sizeof ago, "just now"); else snprintf(ago, sizeof ago, "%s%d s ago", o->drops > 1 ? "the last " : "", o->drop_s);
        if (o->drops == 1) snprintf(o->say, sizeof o->say, "Sound dropped out, %s", ago);
        else snprintf(o->say, sizeof o->say, "Sound dropped out %u times, %s", (unsigned)o->drops, ago);
        most_of_sound(fx, o->todo, sizeof o->todo);
    } else if (s->tight) {
        o->grade = MG_BAD;
        snprintf(o->say, sizeof o->say, "Sound is close to its limit: %d %% free", 100 - o->sound);
        most_of_sound(fx, o->todo, sizeof o->todo);
    } else if (s->low) {
        o->grade = MG_BUSY;
        snprintf(o->say, sizeof o->say, "Low memory: %d MB free", o->left_mb);
        snprintf(o->todo, sizeof o->todo, o->rescue[0] || o->rescue[1] ? "Switch off Stems, Deck 3, Clip or SONG RESCUE, whichever is on" : "Switch off Stems, Deck 3 or Clip, whichever is on");
    } else if (s->full[0] || s->full[1]) {
        int c = s->full[0] ? 0 : 1;
        o->grade = MG_BUSY;
        snprintf(o->say, sizeof o->say, "Processor %d is full: the screen can be slow", c);
        most_of_core(p, n, c, b->all[c] - a->all[c], o->todo, sizeof o->todo);
    } else {
        o->grade = MG_FINE; fine(o);
        snprintf(o->todo, sizeof o->todo, "You do not need to switch anything off");
    }
}
void mon_sum_begin(struct mon_sum *s)
{
    memset(s, 0, sizeof *s);
    s->now.core[0] = s->now.core[1] = s->now.ours[0] = s->now.ours[1] = s->now.sound = s->now.sound_ours = s->now.left_mb = s->now.drop_s = s->now.heat = -1;
    snprintf(s->now.say, sizeof s->now.say, "Measuring");
}
static void past(uint8_t *to, int n, int v) { if (n == MON_PAST) memmove(to, to + 1, MON_PAST - 1); to[n == MON_PAST ? n - 1 : n] = (uint8_t)(v < 0 ? 0 : v); }
void mon_sum_add(struct mon_sum *s, const struct mon_raw *r, int vj)
{
    struct part p[sizeof WHO / sizeof *WHO + 3]; int n, fx[MS_N], self = 0; struct mon_now *o = &s->now, one;
    if (s->n && (r->ms <= s->r[s->n - 1].ms || r->ms - s->r[s->n - 1].ms > 5000)) mon_sum_begin(s);      /* a gap: from the start */
    if (s->n == MON_MEAN + 1) { memmove(&s->r[0], &s->r[1], MON_MEAN * sizeof s->r[0]); s->n--; }
    s->r[s->n++] = *r;
    o->heat = r->heat; o->left_mb = r->left_mb; o->all_mb = r->all_mb; o->own_kb = r->own_kb; o->rescue[0] = r->rescue[0]; o->rescue[1] = r->rescue[1]; o->rescue_mb = r->rescue_mb; o->bare[0] = r->bare[0]; o->bare[1] = r->bare[1];
    if (r->counted && !o->counted) { o->counted = 1; s->drops0 = r->drops; }
    if (r->counted && r->drops - s->drops0 != o->drops) { o->drops = r->drops - s->drops0; s->drop_ms = r->ms; }
    o->drop_s = o->drops ? (int)((r->ms - s->drop_ms) / 1000) : -1;
    if (s->n < 2) return;
    memset(&one, 0, sizeof one);
    between(s->r, s->n - 2, s->n - 1, vj, &one, p, &n, fx);
    for (int i = 0; i < 2; i++) { past(o->past[i], o->npast, one.core[i]); past(o->past_ours[i], o->npast, one.ours[i]); }
    past(o->past[2], o->npast, one.sound); past(o->past_ours[2], o->npast, one.sound_ours);
    if (o->npast < MON_PAST) o->npast++;
    between(s->r, 0, s->n - 1, vj, o, p, &n, fx);
    for (int i = 1; i < s->n; i++) self += (int)s->r[i].cost_us;
    { long ms = s->r[s->n - 1].ms - s->r[0].ms; o->self = ms > 0 ? (int)((long)self * 10 / ms) : 0; }
    judge(s, p, n, fx);
}

/* For the line, which nobody should have to look at: a number stays until it is off by three */
static void calm(int *shown, int is) { if (*shown < 0 || is < 0 || is - *shown > 2 || *shown - is > 2) *shown = is; }
void mon_calm(struct mon_now *shown, const struct mon_now *is)
{
    struct mon_now was = *shown;
    *shown = *is;
    if (was.grade != MG_FINE || is->grade != MG_FINE) return;
    for (int c = 0; c < 2; c++) { shown->core[c] = was.core[c]; calm(&shown->core[c], is->core[c]); shown->ours[c] = was.ours[c]; calm(&shown->ours[c], is->ours[c]); }
    shown->sound = was.sound; calm(&shown->sound, is->sound); shown->left_mb = was.left_mb; calm(&shown->left_mb, is->left_mb);
    fine(shown);
}
void mon_line(const struct mon_now *n, char *left, size_t nl, char *right, size_t nr)
{
    char m[40] = "", c[64] = "";
    if (n->grade == MG_WAIT) { snprintf(left, nl, "%s", n->say); right[0] = 0; return; }
    if (n->grade != MG_FINE) snprintf(left, nl, "%s. %s", n->say, n->todo); else snprintf(left, nl, "%s", n->say);
    if (n->core[0] >= 0 && n->core[1] >= 0) snprintf(c, sizeof c, "Processor %d and %d %%, of it " XRR_PRODUCT " %d and %d", n->core[0], n->core[1], n->ours[0], n->ours[1]);
    if (n->heat > 0) snprintf(m, sizeof m, "%s%d C", c[0] ? "   " : "", n->heat);
    if (n->left_mb >= 0) snprintf(m + strlen(m), sizeof m - strlen(m), "%s%d MB free", c[0] || m[0] ? "   " : "", n->left_mb);
    if (n->grade != MG_FINE) c[0] = m[0] = 0;    /* one thing at a time */
    snprintf(right, nr, "%s%s", c, m);
}
