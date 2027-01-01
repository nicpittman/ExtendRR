/* meminfo.h -- ExtendRR: how much memory the player has left, one sum for all who say it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Free memory, and the file cache and buffers, which the player gives back when it needs them. Not the part of the
 * cache that is /dev/shm (this mod and its log): that cannot go. MemFree alone is always near 6 MB on this player and
 * says nothing, so it belongs in the log at most, never on the screen.
 */
#ifndef RRP_MEMINFO_H
#define RRP_MEMINFO_H
#include <string.h>

static inline unsigned long rrp_meminfo_kb(const char *text, const char *key)      /* key as "\nCached:"; 0 = not there */
{
    const char *p = strstr(text, key);
    unsigned long v = 0;
    if (!p) return 0;
    for (p += strlen(key); *p == ' '; p++) { }
    for (; *p >= '0' && *p <= '9'; p++) v = v * 10 + (unsigned long)(*p - '0');
    return v;
}
/* text = /proc/meminfo; free_mb (or NULL) = MemFree, for the log */
static inline unsigned long rrp_mem_left_mb(const char *text, unsigned long *free_mb)
{
    unsigned long fr = rrp_meminfo_kb(text, "MemFree:"), more = rrp_meminfo_kb(text, "\nCached:") + rrp_meminfo_kb(text, "\nBuffers:"), disk = rrp_meminfo_kb(text, "\nShmem:");
    if (free_mb) *free_mb = fr / 1024;
    return (fr + (more > disk ? more - disk : 0)) / 1024;
}

#endif
