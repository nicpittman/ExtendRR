/* store.c -- ExtendRR kept in a folder of plain files, so that a stop at ANY step leaves the old one whole or the new one whole.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * <root>/ExtendRR/   current            a short text: version, build, and name, size and SHA-1 of the two files that belong to it; its own SHA-1 last
 *                    lib-a or lib-b     the packed library          set-a or set-b     the settings
 *
 * What is in use is never written to. A new file gets the name that is free (a or b), is written, synced, read back and compared; then the folder
 * is synced; then a new "current" is made the same way; and then ONE rename switches. Before it everything is the old one, after it the new one.
 * Only when that switch is on the flash for certain are the old files deleted. Taking out goes the other way: "current" goes first, for without it
 * nothing is installed, whatever else still lies there.
 *
 * NOT IN USE. No menu row, no caller but the test, and the player's own folder (/root) is refused here. Nothing is ever started by this file. */
#ifndef STORE_TEST                               /* the test brings a file system of its own, whose power can be cut */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#endif
#include "../sha1.h"
#include "store.h"

#define CUR_MAX 512
struct place { char dir[256]; int dfd; };        /* our folder, open and locked */

/* ---- checksums of memory ---- */
static void sum_of(const void *data, long n, char out[41])
{
    uint32_t h[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u };
    const unsigned char *p = data; unsigned char end[128]; long i = 0;
    for (; i + 64 <= n; i += 64) sha1_block(h, p + i);
    const size_t left = (size_t)(n - i), len = left < 56 ? 64 : 128;
    memset(end, 0, sizeof end);
    if (left) memcpy(end, p + i, left);
    end[left] = 0x80;
    for (int k = 0; k < 8; k++) end[len - 1 - (size_t)k] = (unsigned char)((uint64_t)n * 8 >> (8 * k));
    for (size_t k = 0; k < len; k += 64) sha1_block(h, end + k);
    for (int k = 0; k < 5; k++) snprintf(out + k * 8, 9, "%08x", (unsigned)h[k]);
}
static int word_ok(const char *s, size_t room)   /* a version or build: what can stand in the text and nothing else */
{
    size_t n = 0;
    for (; s[n]; n++) if (!((s[n] >= '0' && s[n] <= '9') || (s[n] >= 'a' && s[n] <= 'z') || (s[n] >= 'A' && s[n] <= 'Z') || strchr("._-", s[n]))) return 0;
    return n > 0 && n < room;
}

/* ---- one file ---- */
static int name_of(const struct place *p, char out[300], const char *name) { int n = snprintf(out, 300, "%s/%s", p->dir, name); return n > 0 && n < 300; }
/* The whole file, which must be exactly n bytes, a plain file, no link. -1 not there, -2 something else, 0 read */
static int take(const struct place *p, const char *name, void *to, long n, long *size)
{
    char f[300]; struct stat st; long got = 0;
    if (!name_of(p, f, name)) return -2;
    int fd = open(f, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return errno == ENOENT ? -1 : -2;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size > n || (!size && st.st_size != n)) { close(fd); return -2; }
    n = (long)st.st_size;
    while (got < n) { ssize_t r = read(fd, (char *)to + got, (size_t)(n - got)); if (r < 0 && errno == EINTR) continue; if (r <= 0) break; got += r; }
    close(fd);
    if (size) *size = got;
    return got == n ? 0 : -2;
}
static int drop(const struct place *p, const char *name) { char f[300]; return name_of(p, f, name) && (!unlink(f) || errno == ENOENT) ? 0 : -1; }
/* A new file, on the flash, and read back from there. back = room for n bytes */
static int give(const struct place *p, const char *name, const void *data, long n, void *back)
{
    char f[300]; long put = 0; int bad = 0;
    if (drop(p, name) || !name_of(p, f, name)) return -1;
    int fd = open(f, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) return -1;
    while (put < n) { ssize_t w = write(fd, (const char *)data + put, (size_t)(n - put)); if (w < 0 && errno == EINTR) continue; if (w <= 0) break; put += w; }
    if (put != n || fsync(fd)) bad = 1;
#ifdef POSIX_FADV_DONTNEED
    if (!bad) (void)posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);      /* so that reading it back asks the flash and not the RAM. Where that is not done, the next look still finds out */
#endif
    if (close(fd)) bad = 1;
    if (!bad && (take(p, name, back, n, NULL) || memcmp(back, data, (size_t)n))) bad = 1;
    if (bad) drop(p, name);
    return bad ? -1 : 0;
}

/* ---- the text ---- */
static int text_of(const struct store_info *i, char out[CUR_MAX])
{
    char sum[41];
    int n = snprintf(out, CUR_MAX, "ExtendRR 1\nversion %s\nbuild %s\nlib-%c %ld %s\nset-%c %ld %s\n", i->version, i->build, i->lib_name, i->lib_size, i->lib_sum, i->set_name, i->set_size, i->set_sum);
    if (n <= 0 || n >= CUR_MAX - 50) return -1;
    sum_of(out, n, sum);
    return n + snprintf(out + n, (size_t)(CUR_MAX - n), "sum %s\n", sum);
}
/* Read, then written again: only a text that comes out the same, letter for letter, is one of ours */
static int text_read(const char *t, long n, struct store_info *i)
{
    char again[CUR_MAX]; struct store_info is;
    memset(&is, 0, sizeof is);
    if (sscanf(t, "ExtendRR 1\nversion %23s\nbuild %39s\nlib-%c %ld %40s\nset-%c %ld %40s\n", is.version, is.build, &is.lib_name, &is.lib_size, is.lib_sum, &is.set_name, &is.set_size, is.set_sum) != 8) return -1;
    if (text_of(&is, again) != n || memcmp(again, t, (size_t)n)) return -1;
    if ((is.lib_name != 'a' && is.lib_name != 'b') || (is.set_name != 'a' && is.set_name != 'b') || is.lib_size <= 0 || is.lib_size > STORE_LIB_MAX || is.set_size <= 0 || is.set_size > STORE_SET_MAX) return -1;
    if (!word_ok(is.version, sizeof is.version) || !word_ok(is.build, sizeof is.build)) return -1;
    *i = is;
    return 0;
}
static const char *lib_file(char c) { return c == 'a' ? "lib-a" : "lib-b"; }
static const char *set_file(char c) { return c == 'a' ? "set-a" : "set-b"; }
static enum store_result head(const struct place *p, struct store_info *i)      /* the text alone */
{
    char t[CUR_MAX]; long n = 0;
    int r = take(p, "current", t, CUR_MAX - 1, &n);
    if (r == -1) return STORE_NONE;
    if (r) return STORE_DAMAGED;
    t[n] = 0;
    return text_read(t, n, i) ? STORE_DAMAGED : STORE_OK;
}
static enum store_result whole(const struct place *p, struct store_info *i, void *lib, long lib_room, void *set, long set_room)
{
    char s[41];
    enum store_result r = head(p, i);
    if (r) return r;
    if (i->lib_size > lib_room || i->set_size > set_room) return STORE_BAD_INPUT;
    if (take(p, lib_file(i->lib_name), lib, i->lib_size, NULL) || take(p, set_file(i->set_name), set, i->set_size, NULL)) return STORE_DAMAGED;
    sum_of(lib, i->lib_size, s); if (strcmp(s, i->lib_sum)) return STORE_DAMAGED;
    sum_of(set, i->set_size, s); if (strcmp(s, i->set_sum)) return STORE_DAMAGED;
    return STORE_OK;
}

/* ---- the folder ---- */
static int root_ok(const char *root)
{
    struct stat st; const size_t n = root ? strlen(root) : 0;
    if (n < 2 || n > 200 || root[0] != '/' || root[n - 1] == '/' || strstr(root, "//") || strstr(root, "/.")) return 0;
    if (!strcmp(root, "/root") || !strncmp(root, "/root/", 6)) return 0;      /* the player's own: not from this version. Taking this line out is a decision of its own */
    return !lstat(root, &st) && S_ISDIR(st.st_mode);
}
static int sync_dir(const char *d) { int fd = open(d, O_RDONLY | O_DIRECTORY | O_CLOEXEC); if (fd < 0) return -1; int r = fsync(fd); close(fd); return r; }
enum why { LOOK, CHANGE, MAKE };                 /* LOOK writes nothing at all and takes no lock, so that a power-on never finds it taken */
static enum store_result enter(const char *root, struct place *p, enum why why)
{
    struct stat st;
    p->dfd = -1;
    if (!root_ok(root)) return STORE_BAD_ROOT;
    snprintf(p->dir, sizeof p->dir, "%s/" STORE_FOLDER, root);
    if (lstat(p->dir, &st)) {
        if (errno != ENOENT) return STORE_FAILED;
        if (why != MAKE) return STORE_NONE;
        if (mkdir(p->dir, 0700) && errno != EEXIST) return STORE_FAILED;
        if (sync_dir(root)) { rmdir(p->dir); return STORE_FAILED; }
        if (lstat(p->dir, &st)) return STORE_FAILED;
    }
    if (!S_ISDIR(st.st_mode)) return STORE_BAD_ROOT;      /* a link or a file with our name: not ours */
    if ((p->dfd = open(p->dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)) < 0) return STORE_FAILED;
    if (why != LOOK && flock(p->dfd, LOCK_EX | LOCK_NB)) { close(p->dfd); p->dfd = -1; return STORE_BUSY; }      /* the kernel lets go of it when its owner dies */
    return STORE_OK;
}
static void leave(struct place *p) { if (p->dfd >= 0) close(p->dfd); p->dfd = -1; }

enum store_result store_read(const char *root, struct store_info *info, void *lib, long lib_room, void *set, long set_room)
{
    struct place p; struct store_info i;
    enum store_result r = enter(root, &p, LOOK);
    memset(&i, 0, sizeof i);
    if (!r) r = whole(&p, &i, lib, lib_room, set, set_room);
    leave(&p);
    if (info) *info = i;
    return r;
}
enum store_result store_look(const char *root, struct store_info *info)
{
    void *b = malloc(STORE_LIB_MAX + STORE_SET_MAX);
    if (!b) return STORE_FAILED;
    enum store_result r = store_read(root, info, b, STORE_LIB_MAX, (char *)b + STORE_LIB_MAX, STORE_SET_MAX);
    free(b);
    return r;
}

/* The one way in, for all three: a whole new one, a new library with the old settings, new settings with the old library (lib NULL) */
static enum store_result change(const char *root, const char *version, const char *build, const void *lib, long lib_size, const void *set, long set_size)
{
    struct place p; struct store_info was, now; struct statvfs v; char t[CUR_MAX], *b; int n;
    enum store_result r = enter(root, &p, lib ? MAKE : CHANGE);
    if (r) return r;
    if (!(b = malloc(STORE_LIB_MAX + STORE_SET_MAX))) { leave(&p); return STORE_FAILED; }
    r = whole(&p, &was, b, STORE_LIB_MAX, b + STORE_LIB_MAX, STORE_SET_MAX);
    if (r && (!lib || !set)) { if (r == STORE_NONE && lib) r = STORE_BAD_INPUT; goto out; }      /* there is nothing whole whose other half could stay */
    const int had = r == STORE_OK;
    if (!had) memset(&was, 0, sizeof was);
    now = was;
    /* what a stop left behind goes first: it is not in use, and its room is needed. After a damaged one nothing is in use */
    static const char *const ALL[] = { "current.new", "lib-a", "lib-b", "set-a", "set-b" };
    r = STORE_FAILED;
    for (int k = 0; k < 5; k++) if (!had || (strcmp(ALL[k], lib_file(was.lib_name)) && strcmp(ALL[k], set_file(was.set_name)))) if (drop(&p, ALL[k])) goto out;
    if (fsync(p.dfd)) goto out;
    if (fstatvfs(p.dfd, &v)) goto out;
    if ((unsigned long long)v.f_bavail * v.f_frsize < (unsigned long long)((lib ? lib_size : 0) + (set ? set_size : 0) + 16384 + STORE_KEEP)) { r = STORE_NO_ROOM; goto out; }

    if (lib) {
        now.lib_name = was.lib_name == 'a' ? 'b' : 'a'; now.lib_size = lib_size; sum_of(lib, lib_size, now.lib_sum);
        snprintf(now.version, sizeof now.version, "%s", version); snprintf(now.build, sizeof now.build, "%s", build);
        if (give(&p, lib_file(now.lib_name), lib, lib_size, b)) goto out;
    }
    if (set) {
        now.set_name = was.set_name == 'a' ? 'b' : 'a'; now.set_size = set_size; sum_of(set, set_size, now.set_sum);
        if (give(&p, set_file(now.set_name), set, set_size, b)) goto undo;
    }
    if ((n = text_of(&now, t)) < 0 || give(&p, "current.new", t, n, b) || fsync(p.dfd)) goto undo;
    char from[300], to[300];
    if (!name_of(&p, from, "current.new") || !name_of(&p, to, "current") || rename(from, to)) goto undo;      /* the switch */
    r = STORE_NOT_SURE;
    if (fsync(p.dfd)) goto out;                  /* it may still fall back: so both stay */
    r = STORE_OK;
    if (had && lib) drop(&p, lib_file(was.lib_name));      /* what cannot be deleted now goes with the next change, or when it is taken out */
    if (had && set) drop(&p, set_file(was.set_name));
    fsync(p.dfd);
    goto out;
undo:
    if (lib) drop(&p, lib_file(now.lib_name));
    if (set) drop(&p, set_file(now.set_name));
    drop(&p, "current.new"); fsync(p.dfd);
out:
    free(b);
    leave(&p);
    if (r != STORE_OK && r != STORE_NOT_SURE && lib && rmdir(p.dir) == 0) sync_dir(root);      /* a folder that is still empty goes again; with a file in it this does nothing */
    return r;
}
enum store_result store_put(const char *root, const char *version, const char *build, const void *lib, long lib_size, const void *set, long set_size)
{
    if (!version || !build || !word_ok(version, 24) || !word_ok(build, 40) || !lib || lib_size <= 0 || lib_size > STORE_LIB_MAX || (set && (set_size <= 0 || set_size > STORE_SET_MAX))) return STORE_BAD_INPUT;
    return change(root, version, build, lib, lib_size, set, set_size);
}
enum store_result store_settings(const char *root, const void *set, long set_size)
{
    if (!set || set_size <= 0 || set_size > STORE_SET_MAX) return STORE_BAD_INPUT;
    return change(root, NULL, NULL, NULL, 0, set, set_size);
}
enum store_result store_remove(const char *root)
{
    struct place p;
    enum store_result r = enter(root, &p, CHANGE);
    if (r) return r;                             /* STORE_NONE: nothing there, and that is what was wanted */
    r = STORE_FAILED;
    if (drop(&p, "current")) goto out;
    r = STORE_NOT_SURE;
    if (fsync(p.dfd)) goto out;                  /* from here on nothing is installed */
    int left = drop(&p, "current.new") | drop(&p, "lib-a") | drop(&p, "lib-b") | drop(&p, "set-a") | drop(&p, "set-b");
    if (fsync(p.dfd) || left) goto out;
    r = rmdir(p.dir) ? (errno == ENOTEMPTY || errno == EEXIST ? STORE_OTHER_FILES : STORE_NOT_SURE) : sync_dir(root) ? STORE_NOT_SURE : STORE_OK;
out:
    leave(&p);
    return r;
}

/* ---- which one is newer: 1.2.0-test9 < 1.2.0-test16 < 1.2.0-rc1 < 1.2.0 < 1.2.1 ---- */
static int number(const char **s, long *v) { *v = 0; if (**s < '0' || **s > '9') return -1; for (; **s >= '0' && **s <= '9'; (*s)++) { if (*v > 99999) return -1; *v = *v * 10 + **s - '0'; } return 0; }
static int parts(const char *s, long v[5])
{
    static const char *const KIND[] = { "dev", "test", "rc" };
    v[3] = 3; v[4] = 0;                          /* no word behind it: the finished one, above all of these */
    if (number(&s, &v[0]) || *s++ != '.' || number(&s, &v[1]) || *s++ != '.' || number(&s, &v[2])) return -1;
    if (!*s) return 0;
    if (*s++ != '-') return -1;
    for (int k = 0; k < 3; k++) if (!strncmp(s, KIND[k], strlen(KIND[k]))) { s += strlen(KIND[k]); v[3] = k; return number(&s, &v[4]) || *s ? -1 : 0; }
    return -1;
}
enum store_offer store_offers(const struct store_info *have, const char *version, const char *lib_sum)
{
    long a[5], b[5];
    if (!version || !lib_sum || parts(version, b)) return STORE_UNREADABLE;
    if (!have) return STORE_INSTALL;
    if (parts(have->version, a)) return STORE_UPDATE;      /* what is there cannot be told: a known one is better */
    for (int i = 0; i < 5; i++) if (a[i] != b[i]) return a[i] < b[i] ? STORE_UPDATE : STORE_OLDER;
    return strcmp(have->lib_sum, lib_sum) ? STORE_UPDATE : STORE_SAME;      /* the same number, built again */
}
