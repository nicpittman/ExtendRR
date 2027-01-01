/* mine_as_tags.h -- ExtendRR: the tag list's code a third time, for the DJ's own playlists (mine.h). Only for mine.c and mine_file.c, as
 * their first include. See favs_as_tags.h for why.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All playlists are one list here. The upper half of an entry's .bpm_x10 says which playlist it is in, and the same song in two of them is two
 * entries. A playlist itself is an entry too, with .key NAME, .title its name and .file its number: so an empty one is kept as well.
 */
#ifndef BRW_MINE_AS_TAGS_H
#define BRW_MINE_AS_TAGS_H
#define brw_tag_song    brw_myt_song
#define brw_tag_off     brw_myt_off
#define brw_tag_clear   brw_myt_clear
#define brw_tag_move    brw_myt_move
#define brw_tag_rev     brw_myt_rev
#define brw_tag_get     brw_myt_get
#define brw_tag_name_it brw_myt_name_it
#define brw_tag_meet    brw_myt_meet
#define brw_tag_kept    brw_myt_kept
#define brw_tag_known   brw_myt_known
#define brw_tag_news    brw_myt_news
#define brw_tag_count   brw_myt_count
#define brw_tag_at      brw_myt_at
#define brw_tag_here    brw_myt_here
#define brw_tag_rows    brw_myt_rows
#define brw_tag_write   brw_myt_write
#define brw_tag_read    brw_myt_read
#define brw_tag_alike   brw_myt_alike
#define brw_tag_start   brw_myt_start
#define brw_tag_state   brw_my_state
#define brw_tag_why     brw_my_why
#define TAG_FILE   "playlists"
#define TAG_FIRST  "ExtendRR PLAYLISTS "
#define TAG_ABOUT  "# Your own playlists. For the computer they are in the folder playlists, too."
#define TAG_NO_THREAD
#include "mine.h"
#include "taglist.h"
#undef TAG_MAX
#define TAG_MAX (MY_SONGS + 64)          /* and their names */
#undef TAG_TEXT
#define TAG_TEXT (768 * 1024)
#define SLOTS 4096
#define MY_LIST(s) ((uint32_t)(s)->bpm_x10 >> 16)
#define MY_NAME(s) (!(s)->id && !strcmp((s)->key, "NAME"))
#define TAG_OTHER(a, b) (MY_LIST(b) && MY_LIST(a) != MY_LIST(b))          /* two playlists; none: a song of a stick is asked for */
#include <stdarg.h>
static void my_log(const char *fmt, ...)
{
    char t[200]; va_list a;
    va_start(a, fmt); vsnprintf(t, sizeof t, !strncmp(fmt, "TAGLIST", 7) ? fmt + 7 : fmt, a); va_end(a);
    xrr_log("PLAYLISTS%s", t);
}
#define xrr_log my_log
#endif
