/* setups_file.c -- ExtendRR: the DJ's own profiles as small text files on the stick with the mods (see setups.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The folder ExtendRR_PROFILES on the stick that has ExtendRR.txt in its root: one file for each profile, its name is the name of the file.
 * A file somebody put there on a computer counts as much as one from here, so nothing in it is trusted: so many entries of the folder,
 * so many files and so much of each are looked at, and no link is followed.
 *
 * A profile is written into a new file first, which then gets its name in one step and is synced once more under it (platform/settle.h).
 * A stick that is pulled out leaves the old profile or the new one, never half of it. A new name never takes the place of a file that
 * is there. With two such sticks or none nothing is read or written. ExtendRR.txt itself is never touched.
 *
 * Each job has a thread that ends with it: the menu never waits for a stick. While a job runs (SUF_BUSY) everything below g_state is
 * the thread's, else the menu thread's. Whatever the job was, the folder is read at its end, so the list always is what is there.
 */
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../../platform/settle.h"
#include "../../platform/stick.h"
#include "setups.h"

#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
#define FILE_FLAGS (O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)
#define ENTRIES 1000                             /* more in that folder are not looked at */

static int g_state;
static struct { enum { J_READ, J_SAVE, J_RENAME, J_DELETE } what; int over; char from[SU_FILE], to[SU_FILE], text[SU_TEXT]; size_t n; } g_job;
static struct su_files *g_files;                 /* what is in the folder; NULL = taken, or not known */
static int g_did;
static const char *g_why = "";

static int stick(int *many)                      /* the root folder of the one stick with ExtendRR.txt; -1 = there is not one */
{
    const char *root = rrp_media_root(); int at = -1, n = 0, best = 1; char name[320]; DIR *m = opendir(root);
    for (struct dirent *u; m && (u = readdir(m));) {
        if (strncmp(u->d_name, "usb", 3)) continue;
        snprintf(name, sizeof name, "%.127s/%.64s", root, u->d_name);
        DIR *d = opendir(name); int up = d ? dirfd(d) : -1;
        for (struct dirent *v; d && (v = readdir(d));) {
            if (v->d_name[0] == '.' || !strcmp(v->d_name, "mfi") || !strcmp(v->d_name, "mtp")) continue;      /* as platform/media.c */
            int dir = openat(up, v->d_name, DIR_FLAGS), is = xrr_stick_is(dir);
            if (is > best) { best = is; n = 0; if (at >= 0) close(at); at = -1; }      /* ExtendRR.txt goes before an older stick */
            if (is == best && !n++) { at = dir; continue; }
            if (dir >= 0) close(dir);
        }
        if (d) closedir(d);
    }
    if (m) closedir(m);
    if (n > 1) { close(at); at = -1; }
    *many = n > 1;
    return at;
}

/* ---- reading ---- */
static int ours(const char *name)                /* "NAME.txt". A computer's own files beside it begin with a dot */
{
    size_t l = strlen(name);
    return l > 4 && l < SU_FILE && name[0] != '.' && !strcasecmp(name + l - 4, ".txt");
}
static long one(int dir, const char *name, char *to)       /* -1 = it cannot be read, or is no file */
{
    int fd = openat(dir, name, FILE_FLAGS), bad = fd < 0; size_t n = 0;
    while (!bad && n < SU_TEXT) {
        ssize_t k = read(fd, to + n, SU_TEXT - n);
        if (k > 0) n += (size_t)k; else if (!k) break; else bad = errno != EINTR;
    }
    if (bad) xrr_log("PROFILE one of the stick not read: %s", strerror(errno));
    if (fd >= 0) close(fd);
    if (n == SU_TEXT) while (n && to[n - 1] != '\n') n--;      /* longer than any of ours: the line that is cut does not count */
    return bad ? -1 : (long)n;
}
static int before(const char *a, const char *b)  /* MY OWN goes first, so there is always room for it */
{
    int x = !strcasecmp(a, SU_FIRST ".txt"), y = !strcasecmp(b, SU_FIRST ".txt");
    return x != y ? x : strcasecmp(a, b) < 0;
}
static int read_all(int root)
{
    static char name[SU_OWN_MOST][SU_FILE]; int n = 0, more = 0, left = ENTRIES, e;
    struct su_files *f = malloc(sizeof *f);
    int fd = openat(root, SU_DIR, DIR_FLAGS); e = errno;
    DIR *d = f && fd >= 0 ? fdopendir(fd) : NULL;
    if (!f || (!d && (fd >= 0 || e != ENOENT))) { xrr_log("PROFILES folder not read: %s", strerror(e)); if (fd >= 0) close(fd); free(f); return SUF_BAD; }
    for (struct dirent *u; d && left-- && (u = readdir(d));) {
        int at = 0;
        if (!ours(u->d_name)) continue;
        while (at < n && !before(u->d_name, name[at])) at++;
        if (n == SU_OWN_MOST) { more++; if (at == n) continue; n--; }      /* the last one in the order of the names has no room */
        memmove(name[at + 1], name[at], sizeof name[0] * (size_t)(n - at)); n++;
        strcpy(name[at], u->d_name);
    }
    f->n = 0; f->more = more;
    for (int i = 0; i < n; i++) {
        long l = one(dirfd(d), name[i], f->text[f->n]);
        if (l < 0) continue;
        strcpy(f->f[f->n].file, name[i]); f->f[f->n++].len = (size_t)l;
    }
    if (d) closedir(d);
    xrr_log("PROFILES of the stick: %d read, %d more there", f->n, more);
    g_files = f;
    return SUF_HERE;
}

/* ---- changing ---- */
static const char *words(int e)
{
    switch (e) {
    case ENOSPC:                         return "the stick is full";
    case EROFS: case EACCES: case EPERM: return "the stick is write protected";
    case EIO: case ENODEV: case ENXIO:   return "the stick does not answer";
    case EEXIST:                         return "another profile has that name";
    case ENOENT:                         return "the profile is no longer on the stick";
    }
    return "the log says why";
}
static int taken(int dir, const char *name)      /* 1 = there is something with that name. Any other answer than "no" is no leave to write */
{
    int fd = openat(dir, name, FILE_FLAGS);
    if (fd >= 0) close(fd); else if (errno == ENOENT) return 0;
    errno = EEXIST;
    return 1;
}
static int save_it(int dir)                      /* these three: 0 = done, else errno says why */
{
    char tmp[24] = ""; size_t at = 0; int fd = -1, bad, e;
    if (!g_job.over && taken(dir, g_job.to)) return -1;
    for (int i = 1; i < 10 && fd < 0; i++) {     /* a name nobody has: a file that is there is never opened for writing */
        snprintf(tmp, sizeof tmp, "profile.new%d", i);
        fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
        if (fd < 0 && errno != EEXIST) break;
    }
    if (fd < 0 && errno == EEXIST && !unlinkat(dir, "profile.new1", 0)) {      /* nine halves of ours, from sticks pulled while they were written: the first makes room */
        strcpy(tmp, "profile.new1");
        fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    }
    if (fd < 0) { if (errno == EEXIST) errno = EINVAL; return -1; }
    while (at < g_job.n) { ssize_t k = write(fd, g_job.text + at, g_job.n - at); if (k > 0) at += (size_t)k; else if (k == 0 || errno != EINTR) break; }
    bad = at < g_job.n || fsync(fd); e = errno;
    if (close(fd) && !bad) { bad = 1; e = errno; }
    if (!bad && renameat(dir, tmp, dir, g_job.to)) { bad = 1; e = errno; }
    if (bad) unlinkat(dir, tmp, 0);              /* ours, and only half of it */
    else if (rrp_settle(dir, g_job.to)) { bad = 1; e = errno; }
    errno = e;
    return bad ? -1 : 0;
}
static int rename_it(int dir) { return taken(dir, g_job.to) || renameat(dir, g_job.from, dir, g_job.to) || rrp_settle(dir, g_job.to) ? -1 : 0; }
static int delete_it(int dir)
{
    if (unlinkat(dir, g_job.from, 0)) return -1;
    if (fsync(dir) && errno != EINVAL) return -1;
    return 0;
}
static int change(int root)
{
    static const char *const DID[] = { "", "saved", "renamed", "deleted" };
    int dir, bad, e;
    if (g_job.what == J_SAVE && mkdirat(root, SU_DIR, 0755) && errno != EEXIST) dir = -1;
    else dir = openat(root, SU_DIR, DIR_FLAGS);
    bad = dir < 0 || (g_job.what == J_SAVE ? save_it(dir) : g_job.what == J_RENAME ? rename_it(dir) : delete_it(dir));
    e = errno;
    if (dir >= 0) close(dir);
    if (bad) { g_why = words(e); xrr_log("PROFILE not %s: %s", DID[g_job.what], strerror(e)); return -1; }
    xrr_log("PROFILE %s%s", DID[g_job.what], g_job.what == J_SAVE && g_job.over ? " over the old one" : "");
    return 1;
}

static void *worker(void *arg)
{
    int many = 0, st;
    (void)arg;
    xrr_thread_tag("setups", "xrr-setups");
    int root = stick(&many);
    g_did = 0; g_why = "";
    if (root >= 0) {
        if (g_job.what != J_READ) g_did = change(root);
        st = read_all(root);
        close(root);
    } else {
        st = many ? SUF_TWO : SUF_NO_STICK;
        if (g_job.what != J_READ) { g_did = -1; g_why = many ? "two sticks with ExtendRR.txt are plugged in" : "no stick with ExtendRR.txt is plugged in"; xrr_log("PROFILE nothing written: %s", g_why); }
    }
    __atomic_store_n(&g_state, st, __ATOMIC_RELEASE);
    return NULL;
}
static int begin(int what, const char *from, const char *to)
{
    int was = su_file_state(), rc;
    pthread_t th; pthread_attr_t at;
    if (was == SUF_BUSY) return -1;
    g_job.what = what;
    snprintf(g_job.from, sizeof g_job.from, "%s", from); snprintf(g_job.to, sizeof g_job.to, "%s", to);
    free(g_files); g_files = NULL;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 64 * 1024);
    __atomic_store_n(&g_state, SUF_BUSY, __ATOMIC_RELEASE);
    rc = pthread_create(&th, &at, worker, NULL);
    pthread_attr_destroy(&at);
    if (rc) { __atomic_store_n(&g_state, was, __ATOMIC_RELEASE); xrr_log("PROFILE no thread for the stick (%d)", rc); }
    return rc ? -1 : 0;
}

int su_file_state(void) { return __atomic_load_n(&g_state, __ATOMIC_ACQUIRE); }
int su_file_ask(void) { return begin(J_READ, "", ""); }
int su_file_save(const char *file, int over, const char *t, size_t n)
{
    if (su_file_state() == SUF_BUSY || !n || n > sizeof g_job.text) return -1;
    memcpy(g_job.text, t, n); g_job.n = n; g_job.over = over;
    return begin(J_SAVE, "", file);
}
int su_file_rename(const char *from, const char *to) { return begin(J_RENAME, from, to); }
int su_file_delete(const char *file) { return begin(J_DELETE, file, ""); }
int su_file_did(void) { return su_file_state() == SUF_BUSY ? 0 : g_did; }
const char *su_file_why(void) { return su_file_state() == SUF_BUSY ? "" : g_why; }
struct su_files *su_file_take(void)
{
    struct su_files *f = NULL;
    if (su_file_state() != SUF_BUSY) { f = g_files; g_files = NULL; }
    return f;
}
