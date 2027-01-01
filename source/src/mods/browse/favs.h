/* favs.h -- ExtendRR: favourite playlists, the first rows of the opening page (home.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A playlist or a folder is marked with Favourite in the LIST MENU. It is kept as its stick's slot, its number and its name, on the stick with
 * the mods beside the tag list and in the same way (favs_as_tags.h). A stick that was made anew may give it another number: then the name counts.
 * One that is on no stick now is not shown, and not forgotten.
 */
#ifndef BRW_FAVS_H
#define BRW_FAVS_H
#include "browse_int.h"
#include "../setlist/history.h"

#define FAV_MAX 24
enum { FAV_NONE, FAV_ADDED, FAV_REMOVED, FAV_FULL };
int  brw_fav_mark(const struct lib *l, const struct pls *p);     /* on or off. Under g_lib_mx */
void brw_fav_off(unsigned nr);                                   /* the one with that xrr_played.nr */
int  brw_fav_is(const struct lib *l, const struct pls *p);       /* the same; menu thread */
/* the copy for the song list: menu thread */
int  brw_fav_news(void);                 /* 1 = it changed since the last call */
int  brw_fav_count(void);
const struct xrr_played *brw_fav_at(int i);      /* .kind, .id and .title: its slot, its number, its name */
const struct pls *brw_fav_where(int i, const struct lib **l);    /* number i on the sticks that are in; NULL = on none. Under g_lib_mx */
/* its file: favs_file.c. Nobody waits for it: brw_fav_step is called by the tag list's thread; TAGS_* of taglist.h */
void brw_fav_step(long now);
int  brw_fav_state(void);
#endif
