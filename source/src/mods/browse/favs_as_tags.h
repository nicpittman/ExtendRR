/* favs_as_tags.h -- ExtendRR: the tag list's code once more, for the favourites (favs.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Favourites have to survive the same things as the tag list: a power cut at any moment, a stick that comes and goes, two sticks with two
 * lists, a full stick. That code exists and is tested for every one of them (host_taglist_test.c), so it is built a second time with names, a
 * file and a size of its own instead of being written again. Only for favs.c and favs_file.c, as their first include.
 */
#ifndef BRW_FAVS_AS_TAGS_H
#define BRW_FAVS_AS_TAGS_H
#define brw_tag_song    brw_favt_song
#define brw_tag_off     brw_favt_off
#define brw_tag_clear   brw_favt_clear
#define brw_tag_move    brw_favt_move
#define brw_tag_rev     brw_favt_rev
#define brw_tag_get     brw_favt_get
#define brw_tag_name_it brw_favt_name_it
#define brw_tag_meet    brw_favt_meet
#define brw_tag_kept    brw_favt_kept
#define brw_tag_known   brw_favt_known
#define brw_tag_news    brw_fav_news
#define brw_tag_count   brw_fav_count
#define brw_tag_at      brw_fav_at
#define brw_tag_here    brw_favt_here
#define brw_tag_rows    brw_favt_rows
#define brw_tag_write   brw_favt_write
#define brw_tag_read    brw_favt_read
#define brw_tag_alike   brw_favt_alike
#define brw_tag_start   brw_favt_start
#define brw_tag_state   brw_fav_state
#define brw_tag_why     brw_fav_why
#define TAG_FILE   "favourites"
#define TAG_FIRST  "ExtendRR FAVOURITES "
#define TAG_ABOUT  "# The playlists and folders on top of your opening page."
#define TAG_NO_THREAD
#include "taglist.h"
#undef TAG_MAX
#define TAG_MAX FAV_MAX
#include "favs.h"
#include <stdarg.h>
static void fav_log(const char *fmt, ...)
{
    char t[200]; va_list a;
    va_start(a, fmt); vsnprintf(t, sizeof t, !strncmp(fmt, "TAGLIST", 7) ? fmt + 7 : fmt, a); va_end(a);
    xrr_log("FAVOURITES%s", t);
}
#define xrr_log fav_log                  /* "TAGLIST saved" is "FAVOURITES saved" here */
#endif
