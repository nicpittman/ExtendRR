/* ol_side.c -- ExtendRR, Open Library: our analysis file for a song, on the ExtendRR stick. See ol_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * ExtendRR_ANALYSIS/<32 hex letters>.xol. The song is known by its content: SHA-256 of its size and of eight pieces of 8 KB from its beginning to its end.
 * No name, path or title is in it. All numbers low byte first:
 *   0 "ExtRROL1"   8 u32 length of all   12 u32 parts   16 the fingerprint, 32 bytes   48 u32 the song's length, ms   52 zeros   64 the parts
 *   a part: name[4], u8 version, u8 source, u8 how sure (0 to 100), u8 0, u32 length, its bytes.   at the end SHA-256 of everything before it
 *   BAND, version 1: u32 columns a second, u32 count, count x (low, mid, high)
 *   GRID, its version is the method's (GN_VERSION): u32 the first beat in 1/1000 ms, u32 a beat and u32 the best other tempo's beat (0 = none) in
 *      1/1000000 ms, u8 one, u8 of, u8 strong (255 = no difference), u8 0. As struct grid_new. How sure: 100, 50, or 0 = looked for, and there is none.
 *      The tempo is kept as 100.00 to 199.99 BPM, whatever the setting is
 * Source: 1 = ExtendRR on the player, 2 = Studio, 3 = the song's own tags, 4 = Traktor, 5 = the DJ. Parts that are not known are passed over.
 * Written under another name, read back, then renamed: a file is whole or not there. One wrong byte: as if there were none.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include "../../core/xrr.h"
#include "../../platform/settle.h"
#include "../stems/sha256.h"
#include "ol_int.h"

#define HEAD 64u
#define PART 12u
#define SUM 32u
#define GRID_LEN 16u
#define ALL_MOST (HEAD + PART + 8u + 3u * OL_MOST_S * OL_PER_S + 65536u + SUM)
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
static const char MAGIC[8] = { 'E', 'x', 't', 'R', 'R', 'O', 'L', '1' };
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static void name_of(char o[40], const uint8_t *print, const char *end)
{
    for (int i = 0; i < 16; i++) snprintf(o + 2 * i, 3, "%02x", print[i]);
    snprintf(o + 32, 8, "%s", end);
}
int ol_print(struct ls_file *f, uint8_t print[OL_PRINT])
{
    enum { PIECES = 8, PIECE = 8192 };
    stm_sha256 s; uint8_t size[8] = { 0 }; const uint32_t last = f->size > PIECE ? f->size - PIECE : 0;
    stm_sha_init(&s); p32(size, f->size); stm_sha_add(&s, size, sizeof size);
    for (uint32_t i = 0; i < PIECES; i++) {
        uint32_t have; const uint8_t *p = ls_file_get(f, (uint32_t)((uint64_t)last * i / (PIECES - 1)), PIECE, &have);
        if (!p) return -1;
        stm_sha_add(&s, p, have < PIECE ? have : PIECE);
    }
    stm_sha_end(&s, print);
    return 0;
}

static uint8_t *whole(int dir, const char *name, uint32_t *n)            /* a file in memory, for free(); NULL = none, or not one of ours */
{
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC); uint8_t *b = NULL; size_t got = 0;
    if (fd < 0) return NULL;
    const off_t size = lseek(fd, 0, SEEK_END);
    if (size >= (off_t)(HEAD + SUM) && size <= (off_t)ALL_MOST && !lseek(fd, 0, SEEK_SET)) b = malloc((size_t)size);
    while (b && got < (size_t)size) {
        const ssize_t k = read(fd, b + got, (size_t)size - got > 32768 ? 32768 : (size_t)size - got);
        if (k > 0) got += (size_t)k; else if (!k || errno != EINTR) { free(b); b = NULL; }
    }
    close(fd);
    *n = (uint32_t)got;
    return b;
}
/* everything is checked before anything is believed */
static const uint8_t *part_in(const uint8_t *b, uint32_t n, const uint8_t *print, const char *name, int version, uint32_t *len, uint8_t *sure)
{
    uint8_t sum[SUM]; const uint8_t *found = NULL; uint32_t at = HEAD;
    if (n < HEAD + SUM || memcmp(b, MAGIC, 8) || g32(b + 8) != n || memcmp(b + 16, print, OL_PRINT)) return NULL;
    const uint32_t parts = g32(b + 12), end = n - SUM;
    stm_sha(b, end, sum);
    if (memcmp(sum, b + end, SUM) || !parts || parts > 32) return NULL;
    for (uint32_t i = 0; i < parts; i++) {
        if (end - at < PART || g32(b + at + 8) > end - at - PART) return NULL;
        if (!found && !memcmp(b + at, name, 4) && b[at + 4] == version) { found = b + at + PART; *len = g32(b + at + 8); if (sure) *sure = b[at + 6]; }
        at += PART + g32(b + at + 8);
    }
    return at == end ? found : NULL;
}
static int grid_of(const uint8_t *p, uint32_t len, int sure, struct grid_new *g)         /* 1 = one that makes sense, or NONE */
{
    memset(g, 0, sizeof *g); g->strong = -1;
    if (!p || len != GRID_LEN || (sure != 0 && sure != 50 && sure != 100)) return 0;
    g->next = g32(p + 8) / 1e6;
    if (!sure) return 1;
    const struct grid_new r = { sure / 50, g32(p) / 1e3, g32(p + 4) / 1e6, g->next, p[12], p[13], p[14] == 255 ? -1 : p[14] };
    if (r.beat < 299.9 || r.beat > 600.1 || r.first > OL_MOST_S * 1e3 || (r.of != 0 && r.of != 4 && r.of != 8) || (r.one && r.one >= r.of) || r.strong > 1) return 0;
    *g = r;
    return 1;
}
int ol_side_read(int root, const uint8_t print[OL_PRINT], struct ol_song *o)
{
    char name[40]; uint32_t n, len = 0, glen = 0; uint8_t sure = 0; int dir = openat(root, OL_FOLDER, DIR_FLAGS);
    memset(o, 0, sizeof *o);
    if (dir < 0) return -1;
    name_of(name, print, ".xol");
    uint8_t *b = whole(dir, name, &n);
    close(dir);
    if (!b) return -1;
    const uint8_t *p = part_in(b, n, print, "BAND", 1, &len, NULL);
    if (p && len > 8 && g32(p) == OL_PER_S && g32(p + 4) <= OL_MOST_S * OL_PER_S && len == 8 + 3 * g32(p + 4)) {
        const uint8_t *g = part_in(b, n, print, "GRID", GN_VERSION, &glen, &sure);
        o->has_grid = grid_of(g, glen, sure, &o->grid); o->ms = g32(b + 48);
        o->count = g32(p + 4); memmove(b, p + 8, len - 8); o->bands = b;
        return 0;
    }
    free(b);
    return -1;
}

static int how_many(int dir)                     /* files in the folder */
{
    int n = 0, fd = openat(dir, ".", DIR_FLAGS); DIR *d = fd < 0 ? NULL : fdopendir(fd);
    if (!d) { if (fd >= 0) close(fd); return 0; }
    for (struct dirent *e; (e = readdir(d)); ) n += e->d_name[0] != '.';
    closedir(d);
    return n;
}
static int why(int e) { return e == ENOSPC ? OL_SAVE_FULL : e == EROFS || e == EACCES || e == EPERM ? OL_SAVE_LOCKED : OL_SAVE_FAILED; }
static int write_all(int dir, const char *name, const uint8_t *b, uint32_t n)  /* all of it, and it reads the same: 0 */
{
    int e = 0, fd = openat(dir, name, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0644); uint32_t got = 0;
    if (fd < 0) return why(errno);
    for (uint32_t at = 0; at < n && !e; ) {
        const ssize_t k = write(fd, b + at, n - at > 8192 ? 8192 : n - at);
        if (k > 0) at += (uint32_t)k; else if (!k) e = EIO; else if (errno != EINTR) e = errno;
        if (!e && !(at & 0xffff)) { if (fdatasync(fd)) e = errno; usleep(20000); }        /* a song may play from this stick: it gets time for it */
    }
    if (!e && fsync(fd)) e = errno;
    if (close(fd) && !e) e = errno;
    if (e) return why(e);
    uint8_t *back = whole(dir, name, &got); const int same = back && got == n && !memcmp(back, b, n);
    free(back);
    return same ? 0 : OL_SAVE_FAILED;
}
int ol_side_save(int root, const uint8_t print[OL_PRINT], const struct ol_song *o)
{
    const uint32_t len = 8 + 3 * o->count, n = HEAD + PART + len + (o->has_grid ? PART + GRID_LEN : 0) + SUM; char name[40], tmp[40]; int rc;
    if (mkdirat(root, OL_FOLDER, 0755) && errno != EEXIST) return why(errno);
    int dir = openat(root, OL_FOLDER, DIR_FLAGS);
    if (dir < 0) return why(errno);
    name_of(name, print, ".xol"); name_of(tmp, print, ".new");
    uint8_t *b = faccessat(dir, name, F_OK, 0) && how_many(dir) >= OL_FILES ? NULL : calloc(1, n);        /* one that is there already is replaced */
    if (!b) { close(dir); return OL_SAVE_MANY; }
    memcpy(b, MAGIC, 8); p32(b + 8, n); p32(b + 12, o->has_grid ? 2 : 1); memcpy(b + 16, print, OL_PRINT); p32(b + 48, o->ms);
    uint8_t *p = b + HEAD; memcpy(p, "BAND", 4); p[4] = 1; p[5] = 1; p[6] = 100; p32(p + 8, len);
    p32(p + PART, OL_PER_S); p32(p + PART + 4, o->count); memcpy(p + PART + 8, o->bands, (size_t)o->count * 3);
    if (o->has_grid) {
        const struct grid_new *g = &o->grid; p += PART + len;
        memcpy(p, "GRID", 4); p[4] = GN_VERSION; p[5] = 1; p[6] = (uint8_t)(50 * g->sure); p32(p + 8, GRID_LEN); p += PART;
        p32(p, (uint32_t)(g->first * 1e3 + .5)); p32(p + 4, (uint32_t)(g->beat * 1e6 + .5)); p32(p + 8, (uint32_t)(g->next * 1e6 + .5));
        p[12] = (uint8_t)g->one; p[13] = (uint8_t)g->of; p[14] = (uint8_t)(g->strong < 0 ? 255 : g->strong);
    }
    stm_sha(b, n - SUM, b + n - SUM);
    rc = write_all(dir, tmp, b, n);
    if (!rc && renameat(dir, tmp, dir, name)) rc = why(errno);
    if (rc) unlinkat(dir, tmp, 0); else rrp_settle(dir, name);
    free(b); close(dir);
    return rc;
}
