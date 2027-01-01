/* browser_own.h -- ExtendRR: what browser.c, browser_list.c and browser_press.c share, and nobody else: the other files of the song list have
 * browser_in.h. Menu thread only.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BROWSER_OWN_H
#define BROWSER_OWN_H
#include "browser_in.h"
#include "browse_more.h"
#include "places.h"
#include "find.h"
#include "upnext.h"
#include "taglist.h"
#include "../setlist/history.h"
#include "../../platform/media.h"
#ifdef BRW_NO_MIXES                      /* only to compare the Original look with the first release (tests/look_test.c) */
#define CAT_SHOWN(c, l, lists) ((c) < C_MIX)
#define UP_ROW 0
#else
#define UP_ROW 1
/* HISTORY: only where one is kept, or on the stick; a genre, a label ..: only where some song has one */
#define CAT_SHOWN(c, l, lists) ((c) == C_HIST ? brw_hist_count() >= 0 || (lists) : (c) == C_STEMS ? (l)->nstem_trk != 0 : !brw_place_by(c) || brw_place_count(l, c) != 0)
#endif
#define V brw_v
#define MIXES (V.lvl == L_TRK && V.cat == C_MIX)
#define HIST (V.lvl == L_TRK && V.cat == C_HIST && V.ctx == HIST_NOW)
#define KEPT (V.lvl == L_TRK && V.cat == C_HIST && V.ctx == HIST_KEPT)      /* kept.h */
#define UP (V.lvl == L_TRK && V.cat == C_UP)
#define TAGS (V.lvl == L_TRK && V.cat == C_TAG)
#define MY (V.lvl == L_TRK && V.cat == C_MY)             /* mine.h */
#define SKY (V.lvl == L_TRK && V.cat == C_GAL)           /* the map: a list of one song, and an order that is none of ours */
#define WHOLE (V.cat == C_TRACK || V.cat == C_MIX)       /* a filter has nothing to look for beyond it */
#define PLACE (brw_place_by(V.cat) != 0)
#define FOUND (V.lvl == L_TRK && brw_here_both())        /* found in one of those three */
#define BOTH (HIST || KEPT || UP || TAGS || MY || FOUND)       /* songs of both sticks */
#define ON_SONG (V.lvl == L_TRK && V.cur < (int)brl_nit && brl_it[V.cur].type == I_TRACK)
#define ROWS BRW_ROWS
/* A press that the deck could not take yet. How it went on; the list is open, or it is not: then on the line for messages, and only when it came to nothing */
#define KEPT_SAYS "YOUR SONG IS NEXT ON DECK %d"

/* ---- browser.c ---- */
extern const char *const brl_cat[];
int brl_stick_state(int kind);
extern struct item *brl_it;
extern uint32_t brl_nit, brl_itcap;
extern char *brl_sp;
extern size_t brl_spu, brl_spc;
extern unsigned brl_seen_gen;
extern int brl_seen_keys;
extern char brl_msg[48];
extern int brl_msg_k;
extern long brl_mark_ms;
extern int brl_dirty;
extern unsigned brl_list_nr, brl_say_nr;  /* count up when the list / the message changes (the drawing compares them) */
extern int brl_load;  /* look.h, brw_now.load */
extern int brl_goes, brl_closes;
extern uint32_t brl_close_id;  /* SHIFT: the load that comes closes the list; deck + 1 and song of that load */
extern int brl_keeps;  /* a bit for each deck: its last LOAD was kept, and nobody has heard yet what came of it */
extern int brl_sticks[2];  /* rrp_media_state, as the list of sticks shows it */
extern int brl_pro;  /* the look has a box for it, and shows the order in its headings */
extern brw_order brl_order;  /* of the list in view, if it has one of ours */
struct brl_sort {
    int step[2];                         /* what the DJ chose, brw_step[]; 0 = as each list comes. Until power off; [1]: of BEST MATCHES, until it is opened again */
    int own;                             /* the order the list in view comes in, BY_* */
    struct brw_only only;                /* the filter .. */
    uint32_t like, at; int src, cat; uint32_t ctx;       /* .. like this song, at this place of this list */
};
extern struct brl_sort brl_sort;
void brl_scroll(void);
void brl_say(int kind, const char *fmt, int a);
void brl_say_name(int kind, const char *fmt, const char *name);
void brl_msg_off(void);
uint32_t brl_cur_key(int *ok);
unsigned brl_up_below(void);  /* UP NEXT: the next song's, 0 = the last one is under the cursor */
int brl_load_decks(void);  /* PUSH on a song: so many decks are in the box */
int brl_load_off(void);  /* and one more, grey: Deck 4, which is off */
int brl_load_hear(void);  /* its first line: PREVIEW. The box begins there only while both decks play and Deck 3 or 4 was not used yet: browser_press.c */
int brl_load_other(void);  /* and its last line in BEST MATCHES */
int brl_up_news(int again);
int brl_only_on(void);
void brl_only_off(void);  /* one press: all songs */
int brl_at_trip(void);  /* we are where the last one went to */
void brl_was_back(void);
extern int brl_stay, brl_stemgo;  /* stemgo: the Stems page opened the list for this one: BACK closes it */
int brl_mix_other(void);

/* ---- browser_list.c ---- */
void brl_add_track(const struct lib *l, uint32_t ti);
extern unsigned brl_moving;  /* UP NEXT: the song being moved, 0 = none */
struct brl_was { struct brw_place v; int by, ok; uint32_t key; };      /* before UP NEXT was opened with its key; by: 0 = it was not, 1 = from another list, 2 = from the player's screen */
extern struct brl_was brl_was;
enum { PLAY_MAX = TAG_MAX > HIST_MAX ? TAG_MAX : HIST_MAX };
extern brw_play brl_plays[(PLAY_MAX > FIND_KEEP ? PLAY_MAX : FIND_KEEP) + 1];
int brl_shuffle(void);
extern brw_cols brl_cols;  /* as they are on the screen */
void brl_cols_now(int shown);
int brl_hist_on_stick(void);
extern int brl_stick_wait;  /* the songs of that stick were asked for before it was read (2, 3): in as soon as it is, while nobody has turned away */
extern int brl_waits;  /* our page says LOADING SONGS for that stick, instead of a list. The player's own list never comes for that */
struct brl_hand { int cat, from; uint32_t ctx; };      /* the list the song in the hand is of, and where it stood there */
extern struct brl_hand brl_hand;
void brl_rebuild(int have_want, uint32_t want);

/* ---- browser_press.c ---- */
void brl_load_says(int d, int r);

#endif
