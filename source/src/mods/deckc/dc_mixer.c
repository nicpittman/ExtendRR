/* dc_mixer.c -- ExtendRR, decks 3 and 4: the mixer of all decks as a small panel (dc_mixer.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "dc_mixer.h"
#include "dc_face.h"
#include "../cdjview/cdjview_file.h"

/* a row, from the left: number, song, headphones, volume, what turns it */
enum { SONG_X = 48, SONG_W = 178, EAR_X = 236, BAR_X = 266, BAR_W = 300, BAR_H = 14, PCT_R = 628, BY_X = 640, BY_W = 146 };

static int off(const struct desk_ctl *k) { return k->there && k->now <= 5; }
static int turned(const struct desk_ctl *k) { return k->there && (k->now < 490 || k->now > 510); }
/* what the EQ does, in words: nothing while it does nothing. The bass first, for two of them at once are what goes wrong */
static void eq_says(char *o, unsigned n, const struct desk_deck *d)
{
    static const uint8_t IN[] = { DESK_LOW, DESK_MID, DESK_HI }; static const char *const N[] = { "HI", "MID", "LOW" }; unsigned at = 0;
    *o = 0;
    if (off(&d->eq[0]) && off(&d->eq[1]) && off(&d->eq[2])) { snprintf(o, n, "HI, MID, LOW OFF"); return; }
    for (int i = 0; i < 3 && at + 10 < n; i++) {
        const unsigned had = at;
        const struct desk_ctl *k = &d->eq[IN[i]]; if (!turned(k)) continue;
        at += (unsigned)(off(k) ? snprintf(o + at, n - at, "%s%s OFF", at ? "  " : "", N[IN[i]]) : snprintf(o + at, n - at, "%s%s %+d", at ? "  " : "", N[IN[i]], (k->now - 500) / 5));
        if (cv_text_w(o, T_CHIP) > BY_W) { o[had] = 0; return; }          /* two have room */
    }
}
static void volume(struct cv *v, int y, const struct desk_deck *d)
{
    const struct desk_ctl *f = &d->fader; const int by = y + (MIXER_ROW - BAR_H) / 2, heard = d->play == 2 && d->level > 0, at = f->there ? BAR_W * f->now / 1000 : 0; char t[24];
    cv_rect(v, BAR_X, by, BAR_W, BAR_H, F_REST);
    if (d->state == DS_EMPTY || d->state == DS_LOADS) { cv_text_mid(v, BAR_X, by, BAR_W, BAR_H, d->state == DS_LOADS ? "LOADING" : "NO SONG", T_CHIP, T_DIM); return; }
    if ((d->way & 3) == 1) { cv_text_mid(v, BAR_X, by, BAR_W, BAR_H, "HEADPHONES ONLY", T_CHIP, T_TEXT); return; }
    const int red = !heard ? 0 : d->n > 2 && !d->at ? at : BAR_W * d->level / 1000;        /* red: the room hears it. Grey: so far it is up, and the crossfader or PLAY keeps it from the room */
    if (at > 0) cv_rect(v, BAR_X, by, at, BAR_H, T_EDGE);
    if (red > 0) cv_rect(v, BAR_X, by, red < at || !f->there ? red : at, BAR_H, T_AIR);
    if (f->there) cv_rect(v, BAR_X + (at > BAR_W - 4 ? BAR_W - 4 : at), by - 4, 4, BAR_H + 8, f->pick ? T_EDGE : T_TEXT);
    if (f->pick == 1) for (int i = 0; i < 2; i++) cv_frame(v, BAR_X + (BAR_W - 10) * f->real / 1000 + i, by - 5 + i, 10 - 2 * i, BAR_H + 10 - 2 * i, T_WARN);          /* where the control on the unit stands */
    snprintf(t, sizeof t, "%d %%", (f->now + 5) / 10); cv_text(v, PCT_R - cv_text_w(t, T_S), y + (MIXER_ROW - cv_text_h(T_S)) / 2, t, T_S, heard ? T_TEXT : T_DIM);
}
static void row(struct cv *v, int i, const struct desk_deck *d, int mic)
{
    const int y = MIXER_HEAD + i * MIXER_ROW, h = MIXER_ROW - 2, ours = i > 1; char t[72], e[40];
    cv_rect(v, 0, y, MIXER_W, MIXER_ROW, T_BG); cv_rect(v, 0, y + MIXER_ROW - 1, MIXER_W, 1, F_LINE);
    face_tab(v, 2, y + 1, 38, h - 1, d);
    const int right = cdjv_file_chip(v, EAR_X - 6, y + (MIXER_ROW - 17) / 2, 17, d->flac);
    if (cv_fit(t, sizeof t, d->title, 200, T_S, cdjv_file_room(d->flac, SONG_W)) >= 0) cv_text(v, SONG_X, y + (MIXER_ROW - cv_text_h(T_S)) / 2, t, T_S, d->state == DS_EMPTY ? T_DIM : T_TEXT);
    (void)right;
    if (d->cue == 1) face_cue(v, EAR_X, y + (MIXER_ROW - 14) / 2, d);
    volume(v, y, d);
    eq_says(e, sizeof e, d);
    const int stolen = ours && d->knob && mic, two = e[0] || stolen, ny = y + (two ? 4 : (MIXER_ROW - cv_text_h(T_CHIP)) / 2);
    cv_text(v, BY_X, ny, desk_fader(d), T_CHIP, stolen ? T_DIM : ours ? T_TEXT : T_DIM);
    if (two) cv_text(v, BY_X, ny + 15, stolen ? "MIC IS ON" : e, T_CHIP, stolen ? T_WARN : T_TEXT);
}
/* a slider of the unit that still has to come to the value on the screen: the amber mark, and then the words for it */
static int ghost(const struct desk *k) { for (int i = 0; i < desk_decks(k); i++) if (k->d[i].fader.there && k->d[i].fader.pick == 1) return 1; return 0; }
int mixer_draw(uint16_t *px, const struct desk *k, const struct desk *was, struct cdjv_rect r[6])
{
    const int decks = desk_decks(k), h = mixer_h(decks), fy = h - MIXER_FOOT; struct cv v = { px, 0, 0, MIXER_W, h, 0 }; const struct desk_deck *o = desk_ours(k), *p = was ? desk_ours(was) : NULL; int n = 0;    
    if (was && (desk_decks(was) != decks || was->mic != k->mic || ghost(was) != ghost(k))) was = NULL;       /* whose the knobs are: all of it anew */
    if (!was) {
        const int y = (MIXER_HEAD - cv_text_h(T_S)) / 2;
        cv_rect(&v, 0, 0, MIXER_W, h, T_BG); cv_rect(&v, 0, 0, MIXER_W, MIXER_HEAD - 1, F_NAVY); cv_text(&v, 10, y, "Mixer", T_S, T_TEXT);
        if (ghost(k)) { cv_text(&v, 78, y, "WHITE: playing", T_S, T_DIM); cv_text(&v, 78 + cv_text_w("WHITE: playing   ", T_S), y, "AMBER: your knob", T_S, T_WARN); }
        static const char t[] = "BACK: decks"; cv_text(&v, MIXER_W - 10 - cv_text_w(t, T_S), y, t, T_S, T_TEXT);
        r[n++] = (struct cdjv_rect){ 0, 0, MIXER_W, (int16_t)h };
    }
    for (int i = 0; i < decks; i++) if (!was || memcmp(&was->d[i], &k->d[i], sizeof k->d[i])) { row(&v, i, &k->d[i], k->mic == 1); if (was) r[n++] = (struct cdjv_rect){ 0, (int16_t)(MIXER_HEAD + i * MIXER_ROW), MIXER_W, MIXER_ROW }; }
    if (!was || strcmp(was->next, k->next) || was->care != k->care || was->left != k->left || was->act != k->act || memcmp(&was->set, &k->set, sizeof k->set) || memcmp(&was->rest, &k->rest, sizeof k->rest)) {
        face_next(&v, 0, fy, MIXER_W, MIXER_FOOT, k);
        if (was) r[n++] = (struct cdjv_rect){ 0, (int16_t)fy, MIXER_W, MIXER_FOOT };
    }
    return n;
}
