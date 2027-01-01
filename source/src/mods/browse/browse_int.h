/* browse_int.h -- ExtendRR: library snapshot shared by browse.c (reader,
 * worker thread), probe.c (logger) and browser.c (the d18 on-screen browser,
 * menu thread).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A struct lib is built once by lib_load and never changed afterwards; it is
 * replaced as a whole (lib_put) and freed only under g_lib_mx. So a reader
 * holding g_lib_mx may use everything in it. Strings are UTF-8 offsets into
 * pool; track references inside a lib are indices into t[].
 */
#ifndef BROWSE_INT_H
#define BROWSE_INT_H
#include "../../core/xrr.h"
#include "../browse/browse.h"
#include "library.h"
#include "letters.h"
#include "../keys/keys.h"
#include "../../platform/media.h"
#include "../../platform/decks.h"

/* browser_sort.c: the places of title, artist, genre, album and label in the alphabet, l->rank. The reader, once, before others can
 * see l, which has at least one song. No memory for it: rank stays NULL, and those orders are left out */
void brw_ranks(struct lib *l);
void brw_counts(struct lib *l);          /* browser_counts.c: what is in each folder, and in all playlists. The reader, once, like brw_ranks */
/* the day a song was added, "2026-12-31", as a number that sorts, and back; 0 = no such day */
static inline uint16_t brw_day(const char *t, size_t n)
{
    unsigned v[3] = { 0, 0, 0 };
    if (n < 10 || t[4] != '-' || t[7] != '-') return 0;
    for (int i = 0; i < 10; i++) if (i != 4 && i != 7) { if (t[i] < '0' || t[i] > '9') return 0; v[i < 4 ? 0 : i < 7 ? 1 : 2] = v[i < 4 ? 0 : i < 7 ? 1 : 2] * 10 + (unsigned)(t[i] - '0'); }
    if (v[0] < 1980 || v[0] > 2099 || !v[1] || v[1] > 12 || !v[2] || v[2] > 31) return 0;
    return (uint16_t)((v[0] - 1980) * 512 + v[1] * 32 + v[2]);
}
static inline void brw_day_text(uint16_t d, char o[12]) { snprintf(o, 12, "%u-%02u-%02u", 1980u + d / 512, d / 32 % 16, d % 32); }

/* browser_mixes.c: the list BEST MATCHES. Menu thread, except the first two (browse worker, every 200 ms) */
struct brw_mix;
void brw_mix_watch(void);                /* notes which deck was loaded last */
void brw_mix_work(long now);             /* makes the list when it was asked for (takes g_lib_mx in short holds) */
int  brw_mix_open(int src, uint32_t song);       /* it comes on screen, with songs of stick src, for that song of it (0: for a deck's); 1 = for another track or stick than last time */
int  brw_mix_tick(long now);             /* 1 = the list was made again, 2 = and for another track */
int  brw_mix_other(void);                /* make it for the next deck that has a song: that deck, -1 = there is none */
const uint32_t *brw_mix_songs(const struct lib *l, uint32_t *n);         /* its songs, best first, as places in l->t; how each fits is in brw_mix_head()->fit (caller holds g_lib_mx) */
const struct brw_mix *brw_mix_head(void);        /* brw_look.h */

/* browser_history.c: HISTORY, the songs played since power on. Menu thread */
struct xrr_played; struct item; struct brw_play;
int  brw_hist_news(void);                /* 1 = the list changed since the last call; takes a copy. Not under g_lib_mx */
int  brw_hist_count(void);               /* songs on it, -1 = this build keeps none */
const struct xrr_played *brw_hist(int i);        /* newest first (setlist/history.h) */
const struct lib *brw_hist_where(const struct xrr_played *p, int *ti);   /* the library that has it now, t[*ti]; NULL = none (caller holds g_lib_mx) */
unsigned brw_hist_rows(const struct item *it, int n, int src, unsigned gen, const struct brw_play *mixed);     /* mixed: per-row source, or NULL for a single stick */

/* upnext.c: UP NEXT, the songs to play next (upnext.h for other modules) */
#define UP_MAX 99
enum { UP_NONE, UP_ADDED, UP_REMOVED, UP_FULL };
int  brw_up_tag(int kind, uint32_t id);  /* puts that song at the end, or takes it out again; UP_NONE: the stick's library does not have it. Takes g_lib_mx */
void brw_keys_init(void);                /* browser_keys.c, once */
int  brw_up_add(int kind, uint32_t id);  /* only puts it there; UP_REMOVED = it was there already, and still is */
int  brw_up_clear(void);                 /* all of them off; returns how many */
int  brw_up_move(unsigned nr, unsigned before);          /* 0 = one of them is gone since. before 0: to the end */
void brw_up_watch(void);                 /* takes off what counts as played; browse worker, every 200 ms */
int  brw_up_news(int again);             /* 1 = the queue changed since the last call (or again): takes a copy. The rest is that copy. Menu thread */
int  brw_up_count(void);
const struct xrr_played *brw_up(int i);  /* .at: its length in seconds */
int  brw_up_find(unsigned nr);           /* which one it is; -1 = none */
void brw_up_offer(unsigned nr, int to);  /* in the copy only: shows it at place to */

int  brw_up_title(int kind, uint32_t id, const char *utf8);      /* 1 = the stick's song with that number has this title, or none. Takes g_lib_mx */
/* a message in a box over the player's own list, in both looks (browser_*.c): how wide, and the picture, BRW_TOAST_H high */
#define BRW_TOAST_H 32
#define BRW_TOAST_W 304                  /* at most */
int  brw_toast_w_original(const char *t); int brw_toast_w_professional(const char *t);
void brw_toast_original(uint16_t *px, int w, const char *t, int kind); void brw_toast_professional(uint16_t *px, int w, const char *t, int kind);

/* browser_info.c: INFO in the browser, the row under the cursor in full. Menu thread */
int  brw_info_taken(void);               /* so many taps of INFO since the last call; three are none */
void brw_info_switch(void); int brw_info_shown(void); int brw_info_cover(void);      /* the panel, then all of it, then off; until power off */
int  brw_info_lists(long now);           /* once the cursor rests: looks up the playlists its song is in; 1 = the panel changed */

/* the player's texts; ends at a 0; -1 = no room */
static inline int brw_utf8(const uint16_t *u, unsigned n, char *o, size_t cap)
{
    size_t k = 0;
    for (unsigned i = 0; i < n; i++) {
        uint32_t c = u[i];
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < n && u[i + 1] >= 0xdc00 && u[i + 1] < 0xe000) c = 0x10000 + ((c - 0xd800) << 10) + (u[++i] - 0xdc00);
        else if (c >= 0xd800 && c < 0xe000) c = 0xfffd;
        if (!c) break;
        if (k + 4 >= cap) return -1;
        if (c < 0x80) o[k++] = (char)c;
        else if (c < 0x800) { o[k++] = (char)(0xc0 | c >> 6); o[k++] = (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o[k++] = (char)(0xe0 | c >> 12); o[k++] = (char)(0x80 | (c >> 6 & 63)); o[k++] = (char)(0x80 | (c & 63)); }
        else { o[k++] = (char)(0xf0 | c >> 18); o[k++] = (char)(0x80 | (c >> 12 & 63)); o[k++] = (char)(0x80 | (c >> 6 & 63)); o[k++] = (char)(0x80 | (c & 63)); }
    }
    o[k] = 0;
    return 0;
}

/* probe.c, called from the browse worker */
void probe_decks_tick(void);
void probe_ui_tick(void);
void probe_shot_tick(void);
void probe_keys(void);                       /* SHIFT + REC */

#endif
