/* songfile.h -- ExtendRR: the type of a loaded song, already known; no file is opened here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef RRP_SONGFILE_H
#define RRP_SONGFILE_H
#include <string.h>

enum rrp_file_type { RRP_FILE_UNKNOWN, RRP_FILE_FLAC, RRP_FILE_OTHER };

/* Only the last suffix of the file's whole path counts, in either letter case. A title is never inspected. */
static inline enum rrp_file_type rrp_file_type(const char *path)
{
    const char *base = strrchr(path, '/'), *dot;
    base = base ? base + 1 : path;
    dot = strrchr(base, '.');
    if (!dot) return RRP_FILE_OTHER;
    const char *const flac = ".flac";
    for (int i = 0; ; i++) {
        unsigned char a = (unsigned char)dot[i], b = (unsigned char)flac[i];
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
        if (a != b) return RRP_FILE_OTHER;
        if (!b) return RRP_FILE_FLAC;
    }
}
#endif
