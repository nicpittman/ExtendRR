/* mine_file.c -- ExtendRR: playlists of the DJ's own (mine.h): their files on the stick with the mods.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * ExtendRR_LOG/playlists.txt and playlists-copy.txt are what the player reads: taglist_file.c, once more. For the computer there is one file for each
 * playlist beside them, ExtendRR_LOG/playlists/WARM UP.m3u8, with the way from there to each song: ../../Contents/... A way like that only leads to
 * songs of the same stick; those of the other one are named in a line that a computer reads over. These files are never read back. They are written
 * when what is in them would be another text, and one of a playlist that is gone goes too: known by its first two lines, or as much of them as was
 * written when the stick was pulled (it may be empty). No other file is touched.
 */
#include "mine_as_tags.h"
#include "taglist_file.c"
#include <dirent.h>
#include <stdlib.h>

#define MARK "#EXTM3U\n#ExtendRR PLAYLIST "
#define LINE 900                                 /* the most that one song needs */
static size_t clean(char *to, const char *t) { size_t n = 0; for (; t[n]; n++) to[n] = (unsigned char)t[n] < 0x20 || t[n] == 0x7f ? ' ' : t[n]; return n; }

/* playlist id of f as text; l: the library of the stick it is for. Under g_lib_mx */
static size_t as_text(char *to, const tag_set *f, const struct xrr_played *name, const struct lib *l)
{
    size_t at = (size_t)sprintf(to, MARK "%04x\n#PLAYLIST:", (unsigned)MY_LIST(name));
    at += clean(to + at, name->title); to[at++] = '\n';
    for (int i = 0; i < f->n; i++) {
        const struct xrr_played *s = &f->song[i];
        if (MY_LIST(s) != MY_LIST(name) || MY_NAME(s)) continue;
        const int ti = brw_lib_find(l, s->id); const char *path = ti >= 0 && xrr_history_file(l->pool + l->t[ti].path) == s->file ? l->pool + l->t[ti].path : "";
        const size_t len = strlen(path); const int ok = path[0] == '/' && len < 512 && strcspn(path, "\r\n") == len;
        at += ok ? (size_t)sprintf(to + at, "#EXTINF:%u,", l->t[ti].secs) : (size_t)sprintf(to + at, "# on the other stick: ");
        at += clean(to + at, s->artist); memcpy(to + at, " - ", 3); at += 3; at += clean(to + at, s->title); to[at++] = '\n';
        if (ok) at += (size_t)sprintf(to + at, "../..%s\n", path);
    }
    return at;
}
/* a name for any file system; the second one of the same name has its number behind it */
static void file_name(char o[48], const struct xrr_played *name, char (*had)[48], int n)
{
    char t[32]; int k = 0;
    for (const char *c = name->title; *c && k < 24; c++, k++) t[k] = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-' || (*c == ' ' && k) ? *c : '_';
    while (k && t[k - 1] == ' ') k--;
    t[k] = 0;
    snprintf(o, 48, "%s.m3u8", k ? t : "PLAYLIST");
    for (int i = 0; i < n; i++) if (!strcasecmp(had[i], o)) { snprintf(o, 48, "%s %04x.m3u8", k ? t : "PLAYLIST", (unsigned)MY_LIST(name)); break; }
}
static int one_file(int dir, const char *name, const char *text, size_t n, char *was)            /* 1 = written, 0 = it was so, -1 = no */
{
    size_t at = 0; int bad = 0;
    if (slurp(dir, name, was, n + 1) == (int)n && !memcmp(was, text, n)) return 0;
    const int fd = openat(dir, name, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0644);
    if (fd < 0) return -1;
    while (at < n && !bad) { const ssize_t k = write(fd, text + at, n - at); if (k > 0) at += (size_t)k; else if (!k) { errno = EIO; bad = 1; } else bad = errno != EINTR; }
    if (!bad && fsync(fd)) bad = 1;
    int e = errno;
    if (close(fd) && !bad) { bad = 1; e = errno; }
    if (bad) { unlinkat(dir, name, 0); errno = e; return -1; }
    return 1;
}
static void tidy(int dir, char (*now)[48], int n)
{
    const int fd = dup(dir); DIR *d = fd < 0 ? NULL : fdopendir(fd); char gone[8][48]; int m = 0;
    if (!d) { if (fd >= 0) close(fd); return; }
    rewinddir(d);
    for (struct dirent *e; m < 8 && (e = readdir(d)); ) {
        const size_t len = strlen(e->d_name); char b[sizeof MARK]; int live = 0;
        if (len < 6 || len >= sizeof gone[0] || strcasecmp(e->d_name + len - 5, ".m3u8")) continue;
        for (int i = 0; i < n; i++) live |= !strcasecmp(now[i], e->d_name);
        const int k = live ? -1 : slurp(dir, e->d_name, b, sizeof MARK - 1);
        if (k >= 0 && !memcmp(b, MARK, (size_t)k)) memcpy(gone[m++], e->d_name, len + 1);
    }
    closedir(d);
    for (int i = 0; i < m; i++) unlinkat(dir, gone[i], 0);
}
/* all of them. 0 = done, else the errno */
static int for_computer(int root, const char *where)
{
    static char name[64][48]; int e = 0, n = 0, put_n = 0, most = 0, lib = 0;
    tag_set f = { .song = malloc(TAG_MAX * sizeof *f.song) };
    if (!f.song) return ENOMEM;
    brw_tag_get(&f);
    for (int i = 0; i < f.n; i++) { int k = 0; for (int j = 0; MY_NAME(&f.song[i]) && j < f.n; j++) k += MY_LIST(&f.song[j]) == MY_LIST(&f.song[i]); if (k > most) most = k; }
    const size_t room = 256 + (size_t)most * LINE;
    char *text = malloc(room), *was = malloc(room + 1);
    const int log = openat(root, "ExtendRR_LOG", DIR_FLAGS);
    if (log >= 0 && most) mkdirat(log, "playlists", 0755);
    const int dir = log < 0 ? -1 : openat(log, "playlists", DIR_FLAGS);
    if (!text || !was) e = ENOMEM; else if (dir < 0) e = most || errno != ENOENT ? errno : 0;
    for (int i = 0; dir >= 0 && !e && i < f.n && n < 64; i++) {
        size_t len = 0;
        if (!MY_NAME(&f.song[i])) continue;
        pthread_mutex_lock(&g_lib_mx);
        for (int k = 0; k < MAX_LIBS && !len; k++) if (g_lib[k] && !strcmp(g_lib[k]->dir, where)) len = as_text(text, &f, &f.song[i], g_lib[k]);
        pthread_mutex_unlock(&g_lib_mx);
        file_name(name[n], &f.song[i], name, n); n++;
        if (!len) continue;                      /* this stick has no songs, or they are not read yet: g_lib_gen says when */
        lib = 1;
        const int r = one_file(dir, name[n - 1], text, len, was);
        if (r < 0) e = errno ? errno : EIO; else put_n += r;
    }
    if (dir >= 0 && !e) tidy(dir, name, n);
    if (dir >= 0) { if (put_n) fsync(dir); close(dir); }
    if (log >= 0) close(log);
    free(text); free(was); free(f.song);
    if (lib && put_n) xrr_log(" for the computer: %d of %d files written", put_n, n);
    return e;
}

void brw_my_step(long now)
{
    static struct { uint32_t id; unsigned rev, gen; long next, again; int bad; } X;
    uint32_t id; char where[320];
    step(now);
    if (brw_tag_state() != TAGS_SAVED) { X.id = 0; X.next = now + 1500; return; }            /* its stick is out, or what is on it is not known yet: nothing may go */
    const unsigned rev = brw_tag_rev(&id), gen = __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE);
    if (!id || now < X.next || (X.id == id && X.rev == rev && X.gen == gen && (!X.bad || now < X.again)) || xrr_browse_loads()) return;
    const int root = savelog_stick(where, sizeof where);
    X.next = now + 3000;
    if (root < 0) return;
    const int dir = openat(root, "ExtendRR_LOG", DIR_FLAGS), met = S.met && as_met(dir);
    if (dir >= 0) close(dir);
    if (!met) { if (S.met) S.next = now; close(root); return; }         /* another stick since step() looked: its playlists are read first, else they would count as gone and their files go */
    const int e = for_computer(root, where);
    if (e && e != X.bad) xrr_log(" not written for the computer: %s", strerror(e));
    X.bad = e; X.again = now + REST_MS; X.id = id; X.rev = rev; X.gen = gen;              /* with an error: again in a minute, or after the next change */
    close(root);
}
