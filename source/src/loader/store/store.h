/* store.h -- ExtendRR kept in a folder: put it in, take the new one over, look whether it is whole, take it out. See store.c.
 * NOT IN USE: only tests/host_store_test.c calls it. It knows no folder of the player's; whoever calls it says which one, and /root is refused.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#ifndef EXTENDRR_STORE_H
#define EXTENDRR_STORE_H
#include <stddef.h>

#define STORE_FOLDER "ExtendRR"
#define STORE_KEEP   (1024L * 1024L)             /* so much room stays for the player's own settings, whatever we do */
#define STORE_LIB_MAX (4L * 1024L * 1024L)
#define STORE_SET_MAX (128L * 1024L)

enum store_result {
    STORE_OK, STORE_NONE,                        /* it is there and whole; it is not there */
    STORE_DAMAGED,                               /* something is there but not whole. That means: start as stock. Never: try what is left of it */
    STORE_BAD_ROOT, STORE_BAD_INPUT, STORE_NO_ROOM, STORE_BUSY,      /* refused, nothing was changed */
    STORE_FAILED,                                /* a step went wrong: what was there before is still there */
    STORE_NOT_SURE,                              /* it went wrong after the switch: the old one or the new one, and either is whole. store_look() says which */
    STORE_OTHER_FILES                            /* taken out, but the folder stays: somebody else's files are in it */
};
struct store_info { char version[24], build[40], lib_sum[41], set_sum[41]; long lib_size, set_size; char lib_name, set_name; };
enum store_offer { STORE_INSTALL, STORE_UPDATE, STORE_SAME, STORE_OLDER, STORE_UNREADABLE };

/* Reads everything and compares every checksum. info may be NULL. */
enum store_result store_look(const char *root, struct store_info *info);
/* The same, and what was read and found good is in lib and set afterwards: nothing is read a second time after it was checked. */
enum store_result store_read(const char *root, struct store_info *info, void *lib, long lib_room, void *set, long set_room);
/* Install, or put a new one beside the old one and switch. set NULL: the settings that are there stay. */
enum store_result store_put(const char *root, const char *version, const char *build, const void *lib, long lib_size, const void *set, long set_size);
enum store_result store_settings(const char *root, const void *set, long set_size);
enum store_result store_remove(const char *root);
/* What the menu would say to a stick with this version and library. have NULL: nothing whole is installed. */
enum store_offer store_offers(const struct store_info *have, const char *version, const char *lib_sum);
#endif
