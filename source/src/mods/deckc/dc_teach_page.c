/* dc_teach_page.c -- ExtendRR, deck 3: the page of "Show me how" (dc_teach.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "dc_teach.h"
#include "dc_face.h"
#include "dc_unit.h"
#include "../../ui/ui.h"

/* %s: left or right, the side whose buttons work deck 3; at the crossfader its silent end, then its loud one */
static const struct lesson { const char *say[2], *more[3]; uint8_t part, a, b; } STEP[TEACH_STEPS] = {
    [TEACH_LOAD]  = { { "Choose a song in the list. Hold SHIFT", "on the left side and press LOAD 1." }, { "The song loads on deck 3.", "Decks 1 and 2 play on", "unchanged." }, UNIT_SCREEN, UC_LOAD1, UC_KNOB },
    [TEACH_PLAY]  = { { "Press PLAY on the %s side.", "" }, { "Deck 3 starts on the next bar,", "in time with the MASTER, the", "deck that gives the tempo." }, UNIT_DECK, UC_PLAY, 0 },
    [TEACH_HEAR]  = { { "Put your headphones on. Turn MIXING", "to the left until you hear deck 3." }, { "Left: the song you prepare.", "Right: what the room hears.", "Too quiet? Turn LEVEL up." }, UNIT_FRONT, UC_MIXING, UC_PHLEVEL },
    [TEACH_TIME]  = { { "Listen: is deck 3 in time?", "If not, nudge the %s jog wheel a little." }, { "SYNC keeps it with the MASTER.", "Early: nudge it back.", "Late: nudge it forward." }, UNIT_DECK, UC_JOG, 0 },
    [TEACH_FADER] = { { "Push the CROSSFADER all the way %s,", "then slowly to the %s." }, { "It is the volume of deck 3.", "That end is silent, this end is loud.", "Decks 1 and 2 do not change." }, UNIT_MIXER, UC_XFADER, 0 },
    [TEACH_BASS]  = { { "Turn MIC EQ LOW all the way left,", "then up to the middle." }, { "Deck 3 starts without its bass,", "so two bass lines do not clash.", "MIC EQ HI controls its highs." }, UNIT_FRONT, UC_MICLOW, UC_MICHI },
    [TEACH_OUT]   = { { "Fade deck 3 out: CROSSFADER", "all the way %s." }, { "The room no longer hears it.", "CUE stops it.", "Next song: repeat these steps." }, UNIT_MIXER, UC_XFADER, 0 },
    [TEACH_BACK]  = { { "Press DECK 1/2 beside the screen", "until the %s side is deck 1." }, { "Each press: 1, 2, 3, then 1 again.", "The songs stay. Deck 3 plays on.", "VINYL, left: from 3 to 1 and back." }, UNIT_SCREEN, UC_DECK12, 0 },
};
/* the same with FADER 1, as delivered; empty = as above */
static const struct lesson ONE[TEACH_STEPS] = {
    [TEACH_FADER] = { { "Pull FADER 1 all the way down,", "then push it slowly up." }, { "While the left side works deck 3,", "this is its volume. Deck 1 keeps", "its own level and plays on." }, UNIT_MIXER, UC_FADER1, 0 },
    [TEACH_BASS]  = { { "Turn LOW 1 all the way left,", "then back to the middle." }, { "HI 1, MID 1, LOW 1 and TRIM 1", "now also work deck 3. A knob", "works once it reaches its value." }, UNIT_MIXER, UC_LOW1, 0 },
    [TEACH_OUT]   = { { "Fade deck 3 out: FADER 1", "all the way down." }, { "The room no longer hears it.", "CUE stops it.", "Next song: repeat these steps." }, UNIT_MIXER, UC_FADER1, 0 },
    [TEACH_BACK]  = { { "Press DECK 1/2 beside the screen", "until the %s side is deck 1." }, { "Deck 3 plays on unchanged.", "FADER 1 works again once it is at", "deck 1's level. No jump in volume." }, UNIT_SCREEN, UC_DECK12, 0 },
};
/* and with the knobs of the MIC EQ, as delivered (dc_own.h) */
static const struct lesson KNOBS[TEACH_STEPS] = {
    [TEACH_FADER] = { { "Turn MIC EQ HI all the way left,", "then slowly to the right." }, { "It is the volume of deck 3, while", "MIC is on OFF. Left is silent.", "Decks 1 and 2 do not change." }, UNIT_FRONT, UC_MICHI, 0 },
    [TEACH_BASS]  = { { "Turn MIC EQ LOW all the way left,", "then back to the middle." }, { "It is the bass of deck 3.", "Two basses at once get muddy:", "take one of them out." }, UNIT_FRONT, UC_MICLOW, 0 },
    [TEACH_OUT]   = { { "Fade deck 3 out: MIC EQ HI", "all the way left." }, { "The room no longer hears it.", "CUE stops it.", "Next song: repeat these steps." }, UNIT_FRONT, UC_MICHI, 0 },
    [TEACH_BACK]  = { { "Press DECK 1/2 beside the screen", "until the %s side is deck 1." }, { "Deck 3 plays on unchanged.", "MIC EQ HI stays its volume,", "whichever deck you work on." }, UNIT_SCREEN, UC_DECK12, 0 },
};
void teach_draw(uint16_t *px, const struct teach *t, const struct desk *k, const struct teach *was)
{
    struct cv v = { px, 0, 0, CDJV_W, CDJV_H, 0 }; const ui_surface s = { px, CDJV_W, CDJV_H }; int n = t->step < TEACH_STEPS ? t->step : TEACH_STEPS - 1; char b[80]; const struct desk_deck *d = &k->d[2]; const struct lesson *is = t->one == 2 && KNOBS[n].say[0] ? &KNOBS[n] : t->one && t->one != 2 && ONE[n].say[0] ? &ONE[n] : &STEP[n];
    if (was && !memcmp(was, t, sizeof *t)) goto deck;               /* only deck 3 moved */
    cv_rect(&v, 0, 0, CDJV_W, CDJV_H, T_BG); cv_rect(&v, 0, 0, CDJV_W, 30, F_NAVY);
    ui_text(&s, 14, 7, &UI_M, "DECK 3: SHOW ME HOW", T_TEXT, F_NAVY);
    snprintf(b, sizeof b, "%d of %d", n + 1, TEACH_STEPS); ui_text_right(&s, 786, 7, &UI_M, b, T_TEXT, F_NAVY);
    for (int i = 0; i < TEACH_STEPS; i++) cv_rect(&v, i * CDJV_W / TEACH_STEPS, 32, CDJV_W / TEACH_STEPS - 4, 4, i < n || (i == n && t->done) ? F_FRAME : i == n ? T_TEXT : F_REST);
    for (int i = 0; i < 2; i++) { snprintf(b, sizeof b, is->say[i], (n == TEACH_FADER ? t->right ^ i : n == TEACH_OUT ? t->right : t->side) ? "right" : "left"); ui_text(&s, 14, 56 + i * 36, &UI_L, b, T_TEXT, T_BG); }

    if (t->wait == TW_THRU) unit_draw(&v, 14, 132, 372, 296, UNIT_FRONT, 0, UC_CURVE, 0);          /* first the switch, and that is at the front */
    else unit_draw(&v, 14, 132, 372, 296, is->part, n == TEACH_OUT ? !t->right : t->right, is->a, is->b);
    for (int i = 0; i < 3; i++) { ui_text(&s, 410, 144 + i * 28, &UI_M, is->more[i], F_FRAME, T_BG); }

deck:
    face_cell(&v, 410, 240, 380, 92, T_BG); face_tab(&v, 411, 241, 40, 90, d);          /* deck 3 as it stands */
    face_title(&v, 452, 241, 337, 26, d);
    cv_text(&v, 462, 280, "STATE", T_CHIP, T_DIM); cv_text(&v, 462, 306, d->fader.pick || n >= TEACH_FADER ? "VOLUME" : "TIME", T_CHIP, T_DIM);
    face_state(&v, 540 + (540 - face_state(NULL, 540, 0, 0, d)), 276, 19, d);
    if (n < TEACH_FADER) face_time(&v, 540, 303, T_M, d);
    else { cv_rect(&v, 540, 307, 236, 8, F_REST); cv_rect(&v, 540, 307, 236 * d->fader.now / 1000, 8, F_FRAME); cv_rect(&v, 540 + 233 * d->fader.now / 1000, 302, 3, 18, T_TEXT); }

    static const char *const W[TW_WAITS] = { "WAITING FOR YOU", "THE SONG IS LOADING", "CHOOSE ANOTHER SONG", "DECK 3 STARTS ON THE NEXT BAR", "FIRST PRESS PLAY ON DECK 3", "FIRST: CURVE SWITCH ON THRU", "FIRST: SWITCH MIC TO OFF", "FIRST ALL THE WAY LEFT", "HEADPHONES LEVEL IS AT 0",
        "IN TIME. LISTEN A MOMENT", "TOO EARLY: TURN IT BACK", "TOO LATE: TURN IT FORWARD", "CUE IS OFF: SHIFT + TEMPO", "FIRST ALL THE WAY DOWN", "FIRST DECK 1/2 UNTIL IT IS DECK 3" };
    const int warns = t->wait != TW_YOU && t->wait != TW_LOADS && t->wait != TW_BAR && t->wait != TW_LISTEN;
    face_cell(&v, 410, 350, 380, 44, t->done ? F_REST : T_BG);
    if (t->done) cv_rect(&v, 424, 366, 12, 12, T_OK); else cv_frame(&v, 424, 366, 12, 12, F_FRAME);
    ui_text(&s, 448, 364, &UI_M, t->done ? "DONE" : t->wait == TW_CUE && t->one ? "PRESS CUE 1 FOR THE HEADPHONES" : W[t->wait < TW_WAITS ? t->wait : 0], warns && !t->done ? T_WARN : T_TEXT, t->done ? F_REST : T_BG);
    cv_rect(&v, 0, 440, CDJV_W, 1, F_LINE); face_phones(&v, 14, 453, T_OK);
    ui_text(&s, 40, 453, &UI_R, "Deck 3 is only in your headphones. The room does not hear it.", T_TEXT, T_BG); ui_text_right(&s, 786, 453, &UI_R, "BACK: end the lesson", F_FRAME, T_BG);
}
