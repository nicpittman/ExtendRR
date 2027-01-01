/* doom_wad.c -- ExtendRR: Doom's game file, read once into memory. In place of Doom's own w_file.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stick is the songs': it is read in pieces of 64 KB with a pause after each, about 6 MB a second at most, and never again
 * after that. So the stick can be pulled out while the game runs. The kernel is told not to keep a second copy.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "doom_int.h"
#include "w_file.h"
#include "z_zone.h"

#define PIECE (64 * 1024)
#define PAUSE_MS 10
#define WAD_MOST (72u << 20)              /* doom_port.c does not start it with more */

static uint8_t *g_wad; static uint32_t g_bytes;

void doom_wad_read(int fd)
{
    struct stat st; uint32_t at = 0;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 1024 || st.st_size > (off_t)WAD_MOST) doom_fail("this is no game file");
    if (!(g_wad = malloc((size_t)st.st_size))) doom_fail("not enough memory for the game file");
    while (at < (uint32_t)st.st_size) {
        const size_t left = (size_t)st.st_size - at; const ssize_t n = read(fd, g_wad + at, left < PIECE ? left : PIECE);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) doom_fail("the game file could not be read");
        posix_fadvise(fd, at, n, POSIX_FADV_DONTNEED);
        at += (uint32_t)n; g_share->percent = (uint32_t)((uint64_t)at * 100 / (uint64_t)st.st_size);
        doom_look_after(); doom_nap(PAUSE_MS);
    }
    close(fd); g_bytes = at;
    if (memcmp(g_wad, "IWAD", 4)) doom_fail("this is no whole Doom game, only an addition to one");
}

wad_file_t *W_OpenFile(char *path)
{
    static wad_file_t file; (void)path;
    file.mapped = NULL;                   /* not told: Doom changes some of what it reads, and wants it at even places. It gets copies */
    file.length = g_bytes;
    return &file;
}
void W_CloseFile(wad_file_t *wad) { (void)wad; }
size_t W_Read(wad_file_t *wad, unsigned int offset, void *buffer, size_t n)
{
    (void)wad;
    if (offset > g_bytes) return 0;
    if (n > g_bytes - offset) n = g_bytes - offset;
    memcpy(buffer, g_wad + offset, n);
    return n;
}
