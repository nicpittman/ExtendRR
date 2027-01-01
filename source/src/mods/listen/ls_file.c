/* ls_file.c -- ExtendRR, LISTEN: a song's file, read in small pieces. See ls_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Never the whole file: a window of 64 KB goes along with what is being decoded. Before each read somebody else may go first (may),
 * and after it the stick is left alone for as long as the read took: so at least half of its time stays the decks'.
 */
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "ls_int.h"

#define REST_MOST 60                             /* ms */

int ls_file_open(struct ls_file *f, const char *path, int (*may)(void))
{
    struct rrp_fst st;
    memset(f, 0, sizeof *f);
    f->fd = -1; f->may = may;
    if (!may() || rrp_file_stat(path, &st) || st.size < 1024 || st.size > 0x7fffffff) return -1;
    f->size = (uint32_t)st.size;
    f->b = malloc(LS_WINDOW);
    f->fd = f->b ? open(path, O_RDONLY) : -1;
    if (f->fd >= 0) return 0;
    ls_file_close(f);
    return -1;
}
void ls_file_close(struct ls_file *f)
{
    if (f->fd >= 0) close(f->fd);
    free(f->b);
    f->fd = -1; f->b = NULL; f->n = 0;
}
const uint8_t *ls_file_get(struct ls_file *f, uint32_t at, uint32_t want, uint32_t *have)
{
    *have = 0;
    if (f->stop || at >= f->size || want > LS_PIECE) return NULL;
    if (want > f->size - at) want = f->size - at;
    int on = at >= f->at && at <= f->at + f->n;                          /* goes on in the window, or right behind it */
    if (!on) { f->at = at; f->n = 0; }
    while (f->at + f->n < at + want) {
        uint32_t piece = on ? 2 * LS_PIECE : LS_PIECE, end = f->at + f->n;
        if (f->n + piece > LS_WINDOW) { uint32_t off = at - f->at; memmove(f->b, f->b + off, f->n - off); f->at = at; f->n -= off; }
        if (piece > f->size - end) piece = f->size - end;
        if (!f->may()) { f->stop = 1; return NULL; }
        const long t0 = xrr_now_ms();
        const ssize_t k = pread(f->fd, f->b + f->n, piece, (off_t)end);
        long took = xrr_now_ms() - t0;
        if (k <= 0) { f->stop = 2; return NULL; }
        f->n += (uint32_t)k; f->reads++;
        if ((uint32_t)took > f->worst_ms) f->worst_ms = (uint32_t)took;
        if (took > 0) usleep((unsigned)(took > REST_MOST ? REST_MOST : took) * 1000);
    }
    *have = f->at + f->n - at;
    return f->b + (at - f->at);
}
