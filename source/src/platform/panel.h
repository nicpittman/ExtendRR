/* panel.h -- ExtendRR platform: our small windows over a view (the FX page, the Groovebox, the Auto window) behave alike: on which
 * half of the screen they are, and which keys take them off the screen and bring them back.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Call all of it weakly: `int xrr_panel_side(void) __attribute__((weak));`.
 */
#ifndef RRP_PANEL_H
#define RRP_PANEL_H
#define XRR_PANEL_FX     "FX page"               /* the names the CUE/LOOP CALL keys look for */
#define XRR_PANEL_GROOVE "Groovebox"

struct xrr_panel {
    const char *name;
    int  (*up)(void);                            /* 1 = on the screen; 0 = hidden, and it still runs (it sounds, it mixes); -1 = does not run. Any thread */
    void (*hide)(void);                          /* off the screen; what it plays goes on, and a thin line says how to get it back. Key thread: only tell your own thread */
    void (*show)(void);                          /* on the screen; opens it if it does not run; nothing while it is OFF in the menu. Key thread */
};
/* From your module's start, once; p stays. 0 = it is in; -1 = no place, or no name, up, hide or show */
int  xrr_panel_add(const struct xrr_panel *p);

/* The same key for something that is part of a view and no panel over it: the tracks in VJ View. One such thing; up() -1 = that view is not on the
 * screen. TRACK MARK is for it while no panel runs, on the screen or hidden: 1 -> hide(), 0 -> show(). It counts nowhere else: not for the
 * side, not for CUE/LOOP CALL, not for xrr_panel_any(). 0 = it is in, -1 = as above, or there is another one */
int  xrr_panel_under(const struct xrr_panel *p);

/* The deck half to cover: 0 = deck 1's (the upper one in STACKED), 1 = deck 2's. It is the deck that does not play; with both or none it is
 * the deck whose key opened the panel, else the one with the lower fader. The answer stays the same as long as a panel is on the screen, so
 * it does not jump when a song starts. Any thread */
int  xrr_panel_side(void);
/* A key of yours opens it now: 0 / 1 = a key of that deck, -1 = a key that belongs to no deck. Call it before up() says 1 */
void xrr_panel_from(int deck);

/* TRACK MARK. panels.c listens to the key itself, on every screen, as soon as there is a panel: a panel needs no code for it. For CDJ View,
 * which has its line on the same key: 1 = this press was for the panels, the one opened last is hidden, or, with none on the screen, the one
 * hidden last is back. One press counts once, whoever asks and how often. Key thread, while it goes down */
int  xrr_panel_mark(void);
/* 1 = TRACK MARK alone is ours and with SHIFT stock; 0 = the other way round: the keys for screens are the stock ones.
 * With ExtendRR keys, SHIFT + TRACK MARK splits a recording */
int  xrr_mark_alone(void);
int  xrr_panel_any(void);                        /* 1 = one is on the screen, 0 = none is, but one still runs, -1 = neither. Any thread */
/* CUE/LOOP CALL. Key thread. That panel at this deck's side, or off the screen if it is there. 0 = there is no such panel */
int  xrr_panel_call(const char *name, int deck);
/* A key of your own opens p at this deck's side: the others go off the screen first, for they share the place. Before your show(). Key thread */
void xrr_panel_alone(const struct xrr_panel *p, int deck);
/* What TRACK MARK does now, for your foot (up 1) or your thin line (up 0): "TRACK MARK: hide", "TRACK MARK: show", with SHIFT in front where
 * the keys are the stock ones */
const char *xrr_panel_hint(int up);
#endif
