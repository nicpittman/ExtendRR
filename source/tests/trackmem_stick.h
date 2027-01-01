/* trackmem_stick.h -- ExtendRR: a made-up stick for host_trackmem_test.c: four files, and the power goes at any place.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What is written is only in memory until fsync. A name that comes or goes is only in memory until fsync of the folder, and a rename is
 * two changes on this kind of stick (the new name, the old name): when the power goes, ANY of those not yet made sure of may be there
 * or not. Of a file not made sure of nothing, a part, or zeros of the right length may be there.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
enum { SK_NODES = 64, SK_NAMES = 8, SK_BYTES = 200000, SK_PEND = 12 };
struct sk_node { char mem[SK_BYTES], sure[SK_BYTES]; int n, sure_n, is_sure; };
struct sk_dir { int node[SK_NAMES]; };           /* -1 = no such file */
static struct sk_node sk[SK_NODES]; static int sk_used;
static struct sk_dir sk_mem, sk_sure;
static struct { int name, node; } sk_pend[SK_PEND]; static int sk_np;       /* the changes of the folder since it was made sure of */
static const char *sk_name[SK_NAMES]; static int sk_names;
static struct { int node, at, wr; } sk_fd[8];
static int sk_step, sk_stop, sk_fail, sk_errno, sk_open, sk_off;            /* the power goes before step sk_stop; step sk_fail gives sk_errno. 0 = never */
#define SK_DIR 1000
static int sk_slot(const char *name) { for (int i = 0; i < sk_names; i++) if (!strcmp(sk_name[i], name)) return i; sk_name[sk_names] = strdup(name); sk_mem.node[sk_names] = sk_sure.node[sk_names] = -1; return sk_names++; }
static int sk_go(void)                           /* one step of the program. 0 = it is done */
{
    if (sk_off) { errno = EIO; return -1; }
    sk_step++;
    if (sk_stop && sk_step >= sk_stop) { sk_off = 1; errno = EIO; return -1; }
    if (sk_fail && sk_step == sk_fail) { errno = sk_errno; return -1; }
    return 0;
}
static void sk_change(int name, int node) { sk_mem.node[name] = node; if (sk_np < SK_PEND) { sk_pend[sk_np].name = name; sk_pend[sk_np++].node = node; } else abort(); }
static int sk_openat(int dir, const char *name, int flags, ...)
{
    int s = sk_slot(name), f = 0;
    if (dir != SK_DIR || !(flags & O_NOFOLLOW)) abort();
    if (sk_go()) return -1;
    if (flags & O_CREAT) {
        if (!(flags & O_EXCL)) abort();
        if (sk_mem.node[s] >= 0) { errno = EEXIST; return -1; }
        if (sk_used == SK_NODES) abort();
        memset(&sk[sk_used], 0, sizeof *sk); sk_change(s, sk_used++);
    } else if (sk_mem.node[s] < 0) { errno = ENOENT; return -1; }
    while (sk_fd[f].node) f++;
    sk_fd[f].node = sk_mem.node[s] + 1; sk_fd[f].at = 0; sk_fd[f].wr = (flags & O_ACCMODE) != O_RDONLY; sk_open++;
    return f + 100;
}
static ssize_t sk_read(int fd, void *b, size_t n)
{
    struct sk_node *k = &sk[sk_fd[fd - 100].node - 1]; int *at = &sk_fd[fd - 100].at;
    if (sk_go()) return -1;
    if ((int)n > k->n - *at) n = (size_t)(k->n - *at);
    memcpy(b, k->mem + *at, n); *at += (int)n; return (ssize_t)n;
}
static ssize_t sk_write(int fd, const void *b, size_t n)
{
    struct sk_node *k = &sk[sk_fd[fd - 100].node - 1]; int *at = &sk_fd[fd - 100].at;
    if (!sk_fd[fd - 100].wr) abort();
    if (sk_go()) return -1;
    if (n > 1000) n = 1000;                      /* never all at once */
    if (*at + (int)n > SK_BYTES) { errno = ENOSPC; return -1; }
    memcpy(k->mem + *at, b, n); *at += (int)n; if (*at > k->n) k->n = *at; k->is_sure = 0; return (ssize_t)n;
}
static int sk_fsync(int fd)
{
    if (sk_go()) return -1;
    if (fd == SK_DIR) { for (int i = 0; i < SK_NAMES; i++) sk_sure.node[i] = sk_mem.node[i]; sk_np = 0; return 0; }
    struct sk_node *k = &sk[sk_fd[fd - 100].node - 1]; memcpy(k->sure, k->mem, sizeof k->mem); k->sure_n = k->n; k->is_sure = 1; return 0;
}
static int sk_close(int fd) { sk_fd[fd - 100].node = 0; sk_open--; return sk_go(); }
static int sk_renameat(int a, const char *from, int b, const char *to)
{
    int f = sk_slot(from), t = sk_slot(to), n = sk_mem.node[f]; (void)a; (void)b;
    if (sk_go()) return -1;
    if (n < 0) { errno = ENOENT; return -1; }
    sk_change(t, n); sk_change(f, -1); return 0;
}
static int sk_unlinkat(int d, const char *name, int fl) { int s = sk_slot(name); (void)d; (void)fl; if (sk_go()) return -1; if (sk_mem.node[s] < 0) { errno = ENOENT; return -1; } sk_change(s, -1); return 0; }

static void sk_fresh(void) { sk_used = sk_np = sk_step = sk_stop = sk_fail = sk_off = sk_open = 0; memset(sk_fd, 0, sizeof sk_fd); for (int i = 0; i < SK_NAMES; i++) sk_mem.node[i] = sk_sure.node[i] = -1; }
static void sk_put(const char *name, const char *t, int n) { int s = sk_slot(name); struct sk_node *k = &sk[sk_used]; memset(k, 0, sizeof *k); memcpy(k->mem, t, (size_t)n); memcpy(k->sure, t, (size_t)n); k->n = k->sure_n = n; k->is_sure = 1; sk_mem.node[s] = sk_sure.node[s] = sk_used++; }
/* the stick after the power came back: which of the folder's changes are there (bits), and what of a file not made sure of */
static void sk_back(unsigned which, int rest)
{
    struct sk_dir d = sk_sure;
    for (int i = 0; i < sk_np; i++) if (which >> i & 1) d.node[sk_pend[i].name] = sk_pend[i].node;
    for (int i = 0; i < sk_used; i++) if (!sk[i].is_sure) {
        int n = rest == 0 ? 0 : rest == 1 ? sk[i].n / 2 : sk[i].n;
        if (rest == 2) memset(sk[i].mem, 0, (size_t)n);
        sk[i].n = n; memcpy(sk[i].sure, sk[i].mem, sizeof sk[i].mem); sk[i].sure_n = n; sk[i].is_sure = 1;
    }
    sk_sure = sk_mem = d; sk_np = sk_step = sk_stop = sk_fail = sk_off = sk_open = 0; memset(sk_fd, 0, sizeof sk_fd);
}
