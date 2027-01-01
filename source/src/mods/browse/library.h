/* library.h -- ExtendRR: the songs and lists of a stick, for any module that reads them. browse.c makes it.
 *
 * A struct lib is built once and never changed afterwards; it is replaced as a whole and freed only under g_lib_mx. So who holds g_lib_mx may use
 * everything in it; what is needed longer is copied. Hold it for a moment only, never while a file is read. Strings are UTF-8 offsets into pool;
 * songs inside a lib are places in t[]. Nobody but browse/ writes here.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_BROWSE_LIBRARY_H
#define XRR_BROWSE_LIBRARY_H
#include "../../core/xrr.h"
#include "../../platform/media.h"

#define MAX_LIBS    RRP_MEDIA_MAX
#define BRW_LIB_MORE 1                    /* comments, covers, HISTORY lists: see browse_more.h */

struct trk {
    uint32_t id;                         /* rekordbox track id (unique per stick only) */
    uint32_t path, title, artist, album, genre, key, label;   /* pool offsets ("" = 0-length string) */
    uint32_t anlz;                       /* d34: analysis file, /PIONEER/USBANLZ/.../ANLZ0000.DAT ("" if none) */
    uint32_t comment, cover;             /* offsets into more, not pool: use brw_comment, brw_cover */
    uint32_t bpm_x100;
    uint16_t secs;
    uint8_t  rating, color;
    uint16_t plays;                      /* how often, when the stick was made */
    uint8_t  keyn;                       /* xrr_keys_index of key + 1; 0 = no key */
    uint16_t year;                       /* it came out; 0 = not known */
    uint16_t added;                      /* the day it was added, brw_day; 0 = not known */
};
struct grp { uint32_t gid, name, first, cnt; };          /* artist: tracks art_trk[first..+cnt] */
struct pls {                                             /* playlist or folder */
    uint32_t id, parent, order, name, first, cnt;        /* tracks pl_trk[first..+cnt] (playlists) */
    uint32_t lists, songs;                               /* folders: all playlists below it, and the different songs in them (browser_counts.c) */
    uint8_t  folder, counted;                            /* counted: those two are known */
};

struct lib {
    char dir[512], file[512];
    struct rrp_fst st;
    int kind;                            /* music_id device kind: 2 = USB1, 3 = USB2, 0 = other */
    uint32_t n;                          /* tracks */
    struct trk *t;
    uint32_t *by_id;                     /* track indices sorted by id (lookup) */
    uint32_t *by_title;                  /* track indices in title order (TRACK) */
    uint32_t na; struct grp *art; uint32_t *art_trk;     /* ARTIST, by name; tracks by title */
    uint32_t np; struct pls *pl; uint32_t *pl_trk;       /* PLAYLIST tree, sorted (parent, order) */
    uint32_t lists, listed;                              /* all playlists, and the different songs in them; listed 0xffffffff = not known */
    char *pool; size_t used, cap;
    char *more; size_t more_used, more_cap;              /* comments, cover paths, history names (NULL = none) */
    uint32_t nh; struct grp *hist; uint32_t *hist_trk;   /* the player's HISTORY lists, highest number (gid) first; tracks as played */
    uint32_t *rank;                      /* browser_sort.c: five times n numbers, in by_title's memory; NULL = none */
    uint32_t *stems, nstems;             /* d30 step 10 (d): track ids with stems, by STEMS/ and CDJMODS/index.json (sorted; with stems = on);
                                            the only fields changed after lib_put (stems_follow, under g_lib_mx) */
    uint32_t *stem_trk, nstem_trk;       /* those of them that are in the library, track indices in title order: SONGS WITH STEMS. Changed with stems */
    int stems_read;
    int stems_tries; long stems_at;      /* stems_follow: failed reads of index.json so far, not before this time again */
};

extern struct lib *g_lib[MAX_LIBS];
extern pthread_mutex_t g_lib_mx;
extern volatile unsigned g_lib_gen;      /* +1 whenever a library is added, replaced or dropped */

/* index of track id in l, or -1 (caller holds g_lib_mx) */
int brw_lib_find(const struct lib *l, uint32_t id);
int brw_lib_has_stems(const struct lib *l, uint32_t id);   /* d30 step 10 (d): index.json lists it */

/* The track's comment (up to 255 bytes, line breaks and tabs are spaces) and cover (its path on the stick,
 * /PIONEER/Artwork/...: xrr_browse_cover makes a file name of it), "" = none. They point into l: hold
 * g_lib_mx while you use them, or copy them. */
static inline const char *brw_comment(const struct lib *l, const struct trk *t) { return l->more ? l->more + t->comment : ""; }
static inline const char *brw_cover(const struct lib *l, const struct trk *t) { return l->more ? l->more + t->cover : ""; }
/* the name of l->hist[i], as the player gave it; "" = none. The same rule */
static inline const char *brw_hist_name(const struct lib *l, const struct grp *h) { return l->more ? l->more + h->name : ""; }

/* browser.c: the library of a stick, 2 = USB1, 3 = USB2 (caller holds g_lib_mx) */
const struct lib *brw_lib_of(int kind);

#endif
