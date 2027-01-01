/* display.h -- ExtendRR platform: fb1, the only screen plane we draw on.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * fb1 is "DISP3 FG", the i.MX foreground plane rbp leaves unused (d05). One
 * client view at a time: a w x h RGB565 picture at x,y with a global alpha.
 *
 * Who owns fb1, and when. There is one plane, and two threads that want it:
 *   - the menu thread: one view at a time (menu, MODS browser, splash, readouts, stems
 *     badge), as before, through rrp_fb1_show / present / hide;
 *   - CDJ View's thread: the base, an 800 x 480 opaque picture that stays up for minutes,
 *     through rrp_fb1_base_show / rects / hide.
 * Without a base nothing changes: the view has the plane to itself. With a base the plane is
 * 800 x 480 and a view is painted into it (blended by its alpha), so the menu and the
 * readouts appear over CDJ View; hiding the view paints the base back. A view as wide as the
 * screen (the MODS browser) goes over the stock screen instead, whose deck strip it leaves
 * visible: it takes the whole plane, and the base returns when it hides. The menu never asks
 * whether a base is there, and the base never asks for a view. Every call takes one lock,
 * held for one mode set or one copy, so neither thread draws into a plane the other changed.
 * A third one, the start animation's, draws over both for some seconds: the curtain, below.
 *
 * Memory rule (d18b): fb1 boots with smem 460,800 bytes; the driver
 * grows smem when a bigger mode is set. So show() sets the mode first and only
 * then checks line_length x h against smem. Never pre-check the boot smem.
 *
 * Settings (bench only): menu_fb = <device> (fake fb1, default /dev/fb1);
 * menu_dump = <file> (draw into a file instead of fb1).
 */
#ifndef RRP_DISPLAY_H
#define RRP_DISPLAY_H
#include <stddef.h>
#include <stdint.h>

typedef struct { int16_t x, y, w, h; } rrp_rect;
typedef struct {
    int w, h, x, y;                      /* picture size and position on the 800 x 480 screen */
    int alpha;                           /* plane global alpha 0..255 (255 = opaque) */
    const uint16_t *px;                  /* w * h RGB565, owned by the client; NULL = one soft grey, RRP_VEIL (the flash after a screenshot) */
    void (*render)(void);                /* fills px; called before every copy */
    const char *name;                    /* for logs and Screenshot ("menu", "browser") */
    int quiet;                           /* d28: no MENU_FB1 lines on success (short, frequent views) */
    int see;                             /* 1 = its pixels that are 0 are see-through: the player's own screen shows there, which goes on drawing. Only if rrp_fb1_sees() */
    int (*parts)(rrp_rect *r, int most); /* after render(): only these places have changed, -> how many. NULL = copy all of it. Not for one 800 wide that is not see-through */
} rrp_view;
#define RRP_VEIL 0x9d17                   /* 152, 164, 184 */
int rrp_fb1_sees(void);                  /* any thread but not under its lock: 1 = the driver takes a see-through colour. Asked once */

void rrp_fb1_set_device(const char *dev);    /* bench: menu_fb */
/* Show the view: mode set, memory check, position, alpha, map, first frame,
 * unblank. 0 = shown (or drawn to the bench file), -1 = not shown (plane left as it was). */
int  rrp_fb1_show(const rrp_view *v);        /* live plane: already rendered, do not present immediately just to draw it again */
/* render + copy the shown view (call on change only; also the call that writes a new menu_dump image) */
void rrp_fb1_present(void);
/* blank, unmap, back to 0,0 and the old mode */
void rrp_fb1_hide(void);
/* ExtendRR sleep (mods/sleep): 1 = the player sleeps. show() then only remembers the view and present() does nothing, until 0. Any thread, no lock */
void rrp_fb1_sleep(int on);
int  rrp_fb1_asleep(void);
/* The base (800 x 480 at 0,0, opaque; render unused). 0 = it has the plane, 1 = it is waiting for
 * the MODS browser to close, -1 = the plane is not available. One thread. */
int  rrp_fb1_base_show(const rrp_view *v);
/* These parts of the base's px changed: copy them (n 0: none, only ask). 0 or 1, as above.
 * px may be freed after hide. */
int  rrp_fb1_base_rects(const rrp_rect *r, int n);
int  rrp_fb1_base_hide_try(void);      /* the same for a watchdog: 0 = done, -1 = a thread is at the plane now */
void rrp_fb1_base_hide(void);
/* The base and the graphics chip (chip.h). For a base that is drawn whole, each time, and which has many rows that are only written, one after the other.
 * The base's thread, all three.
 * far: before it draws a new picture into px. Memory for a whole picture, 800 to a row, for some of its rows instead of px: do not read it. NULL = everything into px, as ever: the chip is off
 * or not ready, something lies over the base, may is 0, or it is one of the pictures (each RRP_FAR_OWN th) that the processor makes, for the numbers in the log.
 * far_drew: rows from .. to - 1 went there, whole pieces of 15. Then rrp_fb1_base_rects with the whole picture: the chip copies those rows,
 * and when it does not, the processor does. Nothing to be asked.
 * far_end: the base is over. Before px is freed */
#define RRP_FAR_OWN 32
uint16_t *rrp_fb1_far(const uint16_t *px, int may);
void rrp_fb1_far_drew(int from, int to);
void rrp_fb1_far_end(void);
void rrp_fb1_landed(void);             /* chip.c only: an order that was late has been carried out */
/* The last way out of a picture whose thread hangs: the plane goes dark, and the player's own screen under it is there. Takes no
 * lock, so any thread can do it whatever the others are at. The next picture lights it again, but not while all mods are off. */
void rrp_fb1_dark(void);
const char *rrp_fb1_lit(void);         /* what is on the plane, NULL = nothing; a look without the lock */
/* Each picture that is put up gets a number, one higher than the last. So who wants the plane dark can tell a picture that was there already
 * from one that a key has opened since. lit_nr: of what rrp_fb1_lit names; last_nr: the last one given. Without the lock */
unsigned rrp_fb1_lit_nr(void);
unsigned rrp_fb1_last_nr(void);
int  rrp_fb1_covers(void);             /* 1 = nothing of the player's screen can be seen now; a look without the lock */
int  rrp_fb1_curtain_up(void);         /* 1 = the start animation has the plane (rrp_fb1_curtain below); the same kind of look */
/* A sign over all of that: a strip as wide as the screen, opaque, over the base or over a view that has the whole plane (the song
 * list), whatever comes and goes under it. One at a time (src/mods/warn). Over the player's own screen there is no room for it.
 * px, 800 x h, stays valid and as it is until the next call has returned. NULL = none. Returns, as rrp_fb1_sign_room, where it
 * is seen now. Any thread. */
typedef struct { int h, y_base, y_view; const uint16_t *px; const char *name; int yields; } rrp_sign;      /* name: what it says, for the log. yields: only good to know, the curtain stays and lies over it; without it the curtain goes */
enum { RRP_SIGN_NOWHERE, RRP_SIGN_BASE, RRP_SIGN_VIEW };
int  rrp_fb1_sign(const rrp_sign *s);
int  rrp_fb1_sign_room(void);         /* never waits: a key asks it */
/* A small picture with soft edges over all of that but a sign, at the places where a sign is seen. Nobody has one now. One at a
 * time, inside the screen. cover: for each pixel, 0 = nothing of it .. 32 = all. Both stay as they are until the next call has returned. NULL = none */
typedef struct { int w, h, x, y; const uint16_t *px; const uint8_t *cover; } rrp_decal;
int  rrp_fb1_decal(const rrp_decal *d);
/* The curtain: one opaque 800 x 480 picture over the base and in place of every view, for the start animation (src/mods/splash). It is
 * there so that nothing blinks: the plane gets its mode once, with px = exactly what the screen shows, and what comes after is drawn into
 * the same plane. A base that opens or closes meanwhile does so under it, unseen, and has the plane at once when the curtain goes.
 * Any view and any sign ends it by itself, at that moment: they come first. A view that is up when it begins is over: it is in px, and
 * its owner hides it as always. 0 = the curtain is up (px, 800 x 480, is copied), -1 = there is one, or no plane.
 * px NULL: nothing is copied. 1 = a base was on the screen, and is still seen until something is drawn over it; 0 = the curtain is black
 * and its rrp_fb1_alpha 0, so that the player's own screen is seen until its owner makes it more */
int  rrp_fb1_curtain(const uint16_t *px);
/* Rows y .. y + h - 1 of it, at most RRP_ROWS: fn fills strip, 800 x h, and it is copied, unless fn returns something else than 0. next: the base
 * under it, 800 x 480, as it is now and only until fn returns; NULL = there is none, the player's own screen is next. marks: for each row a bit for
 * every four pixels, the first one bit 0. When fn gets them: what the base has changed in these rows since they were last drawn. When it returns:
 * what is to be copied, and nothing else is. 0, -1 = the curtain is gone, -2 = fn */
#define RRP_MARKS 7
#define RRP_ROWS  48
typedef int (*rrp_curtain_fn)(void *arg, const uint16_t *next, uint16_t *strip, int y, int h, uint32_t (*marks)[RRP_MARKS]);
int  rrp_fb1_curtain_draw(uint16_t *strip, int y, int h, rrp_curtain_fn fn, void *arg);
void rrp_fb1_curtain_needs(void);      /* what is under it will be seen soon. Until then rrp_fb1_base_rects says 1 and the base's owner rests, as under the menu */
int  rrp_fb1_curtain_next(void);       /* 1 = there is a base under it, 0 = none, -1 = no curtain */
int  rrp_fb1_curtain_end(void);        /* what is next is there. 1 = it was up. No lock may be held; never waits for more than one strip */
long rrp_fb1_curtain_since(void);      /* it began then (xrr_now_ms); 0 = there is none. Without the lock; set before rrp_fb1_sign_room can say that there is a place because of it */
void rrp_fb1_curtain_warned(const char *words);      /* a warning that has no place on this screen: the curtain goes, and the player's own picture says it */
void rrp_fb1_curtain_who(char *o, int n);      /* who took the last one away, in words for the log; "" = its owner */
/* The black picture of Auto screen off (src/mods/sleep): all of the screen, over everything, with nothing in it. As the curtain, but a view that
 * is up stays the one that is up, and comes back as it is by then. While it is there nothing is copied and the base rests. It goes with
 * rrp_fb1_black_end, or by itself as soon as somebody shows a view, the start animation, or a warning. 0 = it is there, -1 = not: the
 * start animation has the plane, or there is none, or somebody has made it dark. rrp_fb1_curtain_who says who took it away */
int  rrp_fb1_black(void);
int  rrp_fb1_black_end(void);          /* 1 = it was up */
int  rrp_fb1_black_up(void);           /* a look without the lock */
void rrp_fb1_hold(long until);         /* before it: a base that opens now waits until then (xrr_now_ms), so that the first thing seen is the curtain; 0 = no longer */
/* How much of what is up is seen, 0 .. 255, from now on: a view, or the curtain over the player's screen (with a base under it only more, never less). The next one starts with its own */
void rrp_fb1_alpha(int alpha);
/* d16 probe: how big can fb1 get (800x308, 800x480)? Only while hidden (with a base: skipped). */
void rrp_fb1_probe(void);
/* Screenshot: paint what fb1 shows now over an 800 x 480 picture of fb0.
 * 1 = painted (what = description), 0 = nothing shown. Any thread. */
int  rrp_fb1_overlay(uint16_t *img, char *what, size_t n);

#endif
