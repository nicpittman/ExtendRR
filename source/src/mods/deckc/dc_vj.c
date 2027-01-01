/* dc_vj.c -- ExtendRR, deck 3: what the strip of VJ View says with three decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rows are the picture's own, the same as with two decks: number, waveform, time left, BPM (../visual/visual_strip.c). On them go, with the
 * parts of CDJ View's three decks (dc_face.h): the number's tile, which says whose the hands are; red beside it = the room hears it; the headphones
 * where CUE is on. A song's title lies on the part of its waveform that has been played, for a moment, when it was loaded or the hands came to it.
 * There, too, stands how loud a deck is that sounds without being in the hands, and the button that takes it (dc_heard.h), as long as it is so.
 * The line under the strip is there while the hands are asked for something: then the picture gives it its rows. Draws only.
 */
#include <stdio.h>
#include <string.h>
#include "dc_vj.h"
#include "dc_face.h"
#include "../../ask/visual_draw.h"

enum { ROOM = sizeof ((struct desk *)0)->d / sizeof(struct desk_deck) };
_Static_assert(ROOM <= VJ_MOST && VJ_MOST <= VIS_DECKS, "the strip has room for all of them");
static int of(int decks) { return decks < ROOM ? decks : ROOM; }

int vj_says(const struct desk *k)
{
    if (k->set.n) return 1;                  /* knobs and faders that stand elsewhere have their boxes in it */
    return k->care || k->row || k->next[0];          /* dc_board.c: empty = nothing to do */
}
int vj_look(struct vj_seen *w, const struct desk *k, int decks, long now)
{
    int chosen = 0;
    for (int i = 0; i < of(decks); i++) {
        const struct desk_deck *d = &k->d[i]; const int is = d->state != DS_EMPTY && d->state != DS_LOADS && d->title[0];
        if (d->chosen) chosen = i + 1;
        if (is && w->begun && (strcmp(w->song[i], d->title) || (d->chosen && w->chosen != i + 1))) w->title_at[i] = now | 1;
        if (!is) w->title_at[i] = 0;
        if (is) memcpy(w->song[i], d->title, sizeof w->song[i]); else w->song[i][0] = 0;
    }
    w->chosen = (uint8_t)chosen; w->begun = 1;
    if (vj_says(k)) w->line_at = now | 1;
    return w->line_at && now - w->line_at < VJ_LINE_MS ? VJ_LINE_H : 0;
}
static void rests(struct cv *v, int y, const struct desk_deck *d)
{
    char t[8]; snprintf(t, sizeof t, "%d %%", d->heard > 100 ? 100 : d->heard); const int w = cv_text_w(t, T_CHIP) + 12, x = 590 - w;
    cv_rect(v, x, y, w, 17, T_END); cv_frame(v, x, y, w, 17, T_AIR); cv_text_mid(v, x, y, w, 17, t, T_CHIP, T_TEXT);
    /* VINYL: TAKE IT covers only what has been played, and all of MASTER, SYNC and the loop there (../visual/visual_strip.c) */
    if (d->lies) { cv_rect(v, 36, y - 3, 194, 23, T_BG); cv_chip(v, 38, y, 17, FACE_TAKE, T_WARN, 1); }
}
void vj_strip_draw(uint16_t *px, const struct desk *k, int decks, const struct vj_seen *w, int line, long now)
{
    const int low = VIS_H - line, top = low - VIS_STRIP_OF(of(decks)) + 2; struct cv v = { px, 0, top, VIS_W, VIS_H, 0 };
    for (int i = 0; i < of(decks); i++) {
        const struct desk_deck *d = &k->d[i]; const int y = top + i * VIS_LANE_H, h = VIS_LANE_H - 2;
        face_tab(&v, 0, y, 28, h, d);
        face_level(&v, 28, y, 5, h, d);          /* every deck has it, and it goes with the volume: on 26 December deck 3 had none, for it was all or nothing */
        if (d->cue == 1) face_cue(&v, 596, y + (h - 14) / 2, d);
        if (d->heard) rests(&v, y + (h - 17) / 2, d);
        else if (w->title_at[i] && now - w->title_at[i] < VJ_TITLE_MS) face_title(&v, 36, y + 4, 194, h - 8, d);
    }
    if (line) face_next(&v, 0, low, VIS_W, line, k);
}
