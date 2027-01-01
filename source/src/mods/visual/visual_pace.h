/* visual_pace.h -- ExtendRR: the visualiser, how often it draws, and which pictures are on SHIFT + pad.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * PACE. The picture's thread only gets time that nobody else wants, so the sound cannot suffer from it; but a picture that
 * takes all that is left leaves nothing for the next thing. So: when drawing takes more than 70 % of the time between two
 * pictures (by the clock on the wall: it grows when the picture is heavy, and when others leave less of the core), it goes one step
 * down: 30, 20, 15, 10 a second, and 5 when even 10 are too many. It starts at what the view is asked for (`full` ms: 20 a second,
 * 10 while stems play or an extra deck leaves too little of that core, cdjview.c). One step up again after 5 s in which the faster one
 * would have taken less than half of its time; if that was too early, after 10, 20, 40, 80 s. While it is slower AUTO keeps to the
 * light ones, and a small sign says how many there are. Never more than 10 (`least` ms from one to the next) while both decks have stood
 * still for 3 s: that is no lack of time, and no sign. A picture that is left out is not copied to the screen either: 9 % of the core.
 *
 * PADS. SHIFT + a pad shows its picture at once. Held for 0.8 s the pad takes the picture that was there before instead.
 * vj_favorites in ExtendRR.txt has all eight, by name; what the pads take counts until power off, as every choice does.
 */
#ifndef VISUAL_PACE_H
#define VISUAL_PACE_H
#include <stdio.h>
#include <string.h>
#include "../../ask/visual_draw.h"

struct vis_pace { float busy; int down, ms, tried; uint32_t next; long last, good, wait; };       /* down: so many steps below full; ms: the step it is on */
static inline int vis_pace_step(int full, int down)
{
    static const uint8_t STEP[] = { 33, 50, 67, 100, 200 };
    for (unsigned i = 0; i < sizeof STEP && down > 0; i++) if (STEP[i] > full + full / 10) { full = STEP[i]; down--; }
    return full;
}
/* A look every so often: a new picture now? The looks need not fit the step: 15 a second out of 20 looks are three of four */
static inline int vis_pace_due(struct vis_pace *p, long now, int full, int least)
{
    p->ms = vis_pace_step(full, p->down);
    int ms = p->ms > least ? p->ms : least; int32_t late = (int32_t)((uint32_t)now - p->next);
    if (p->last && late < -8 && late >= -ms) return 0;
    p->next = !p->last || late < -8 || late > ms ? (uint32_t)now + (uint32_t)ms : p->next + (uint32_t)ms;       /* the first, the clock went back, or it was away: from here */
    return 1;
}
struct vis_still { uint32_t pos[2]; long since; };
/* do both decks stand, and nobody moved one by hand for 3 s? */
static inline int vis_stands(struct vis_still *q, const int plays[2], const uint32_t pos[2], long now)
{
    if (plays[0] || plays[1] || pos[0] != q->pos[0] || pos[1] != q->pos[1] || now < q->since) q->since = now;
    q->pos[0] = pos[0]; q->pos[1] = pos[1];
    return now - q->since >= 3000;
}
/* a picture was asked for at `now` and drawing it took `took` ms; -> 1 = the pace changed */
static inline int vis_pace_took(struct vis_pace *p, long took, long now, int full)
{
    long gap = now - p->last; p->last = now;
    if (gap <= 0 || gap > 1000 || p->ms < 1) { p->good = now; return 0; }             /* the first one, or it was away */
    float one = (float)took / (float)p->ms; if (one > 2) one = 2;
    p->busy += (one - p->busy) * 0.1f;
    const int slower = vis_pace_step(p->ms, 1);
    if (p->busy > 0.7f && slower > p->ms) {
        p->wait = p->wait < 5000 ? 5000 : p->tried && p->wait < 80000 ? p->wait * 2 : p->wait; p->tried = 0;
        p->busy *= (float)p->ms / (float)slower; p->down++; p->good = now;
        return 1;
    }
    /* what the next faster one would take. The view may have changed `full` since: then there are fewer steps than `down` */
    const int faster = p->down ? vis_pace_step(full, p->down - 1) : p->ms; const float then = p->busy * (float)p->ms / (float)faster;
    if (then > 0.5f) p->good = now;
    else if (p->down && now - p->good >= p->wait) { p->busy = then; p->down--; p->tried = 1; p->good = now; return 1; }
    else if (!p->down && now - p->good >= 60000) p->tried = 0, p->wait = 0;           /* a quiet minute with all of them: what was is forgotten */
    return 0;
}

#define VIS_FAVS 8
#define VIS_FAV_HOLD 800
/* "tunnel, vortex, 9": names, or the numbers vis_favs_text() writes. What is not a picture leaves that pad as it was */
static inline void vis_favs_read(const char *s, uint8_t fav[VIS_FAVS])
{
    for (int i = 0; i < VIS_FAVS && *s; i++) {
        size_t n; while (*s == ' ') s++;
        for (n = 0; s[n] && s[n] != ',' && s[n] != ' '; n++) { }
        int num = 0, digits = n > 0 && n < 3; for (size_t k = 0; k < n && digits; k++) if (s[k] < '0' || s[k] > '9') digits = 0; else num = num * 10 + s[k] - '0';
        if (digits && num > VIS_AUTO && num < VIS_SCENES) fav[i] = (uint8_t)num;
        for (int k = VIS_AUTO + 1; k < VIS_SCENES; k++) if (strlen(vis_scene_name(k)) == n && !strncmp(s, vis_scene_name(k), n)) fav[i] = (uint8_t)k;
        s += n; while (*s == ' ') s++;
        if (*s == ',') s++;
    }
}
static inline void vis_favs_text(const uint8_t fav[VIS_FAVS], char out[24])           /* a setting has room for 23 letters: numbers */
{
    size_t n = 0; for (int i = 0; i < VIS_FAVS; i++) n += (size_t)snprintf(out + n, 24 - n, i ? ",%d" : "%d", fav[i] % 100);
}
#endif
