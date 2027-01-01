/* taglist_file.c -- ExtendRR: TAG LIST (taglist.h): its file on the stick with the mods.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the stick that has ExtendRR.txt in its root (menu/savelog.c finds it), in ExtendRR_LOG: taglist.txt, and the same once more in
 * taglist-copy.txt. Nothing else is touched, and nothing in the player's library.
 *
 * A second after the last change they are written, by this thread alone: no key, picture or sound waits for the stick. One after the other,
 * and never one while the other is not whole: so the power may go at any moment, there is always a whole one, the list or the one from before
 * the last change. Nothing is renamed: on FAT a file that just got its name may have no length after a power cut (platform/settle.h), and
 * two cuts in a row would be the end of a list that lives by its names. host_taglist_test.c cuts the power at every step, and once more at
 * every step of putting it right.
 *
 * The files are read when a stick comes in, and every 5 s the first and the last line of one, which costs nothing as long as they are the same.
 * So a list that was tagged while no stick was in is saved when it comes, and what another stick has is not written over (taglist.c brw_tag_meet).
 */
#include "taglist.h"
#include "../../ask/savelog.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *const NAME[2] = { TAG_FILE ".txt", TAG_FILE "-copy.txt" };
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
enum { CALM_MS = 1000, LATEST_MS = 6000, LOOK_MS = 5000, FIRST_MS = 1000, BUSY_MS = 12000, REST_MS = 60000 };

static int g_state, g_why, g_going;              /* for others */
int brw_tag_state(void) { return __atomic_load_n(&g_state, __ATOMIC_ACQUIRE); }
int brw_tag_why(void) { return __atomic_load_n(&g_why, __ATOMIC_ACQUIRE); }

static struct {                                  /* the thread's */
    int met;                                     /* the lists of the stick that is in are known .. */
    struct tag_state on; size_t len;             /* .. and this is its taglist.txt and how long it is, rev 0 = it has none */
    struct tag_state try[8]; unsigned cut;       /* what was being written when a stick failed, the last ones: a file that was cut off then is ours. The next free one, % 8 */
    int whole[2];                                /* which of the two are whole and as they should be */
    unsigned seen; long since, first;            /* the changes here: how many, when the last one came, and the first one that is not saved; 0 = none */
    long next, busy; int tries;                  /* when to look again; the player reads since then; so often in a row it did not work */
} S;

static void state(int st, int e, const char *what)       /* the same trouble is told once */
{
    static int was = -1, was_e;
    if (st == was && e == was_e) return;
    if (st == TAGS_OUT) xrr_log("TAGLIST waits: no stick with ExtendRR.txt");
    else if (st == TAGS_STUCK) xrr_log("TAGLIST not saved, %s: %s", what, strerror(e));
    else if (st == TAGS_LATER) xrr_log("TAGLIST not saved: a later version wrote the file on the stick, it is left alone");
    else if (st == TAGS_MANY) xrr_log("TAGLIST not saved: the stick has another list, and both together are more than %d songs", TAG_MAX);
    was = st; was_e = e;
    __atomic_store_n(&g_why, e == ENOSPC ? TAGW_FULL : e == EROFS ? TAGW_LOCKED : TAGW_ERROR, __ATOMIC_RELEASE); __atomic_store_n(&g_state, st, __ATOMIC_RELEASE);
}

/* so many bytes of it, at most cap; -1 = there is none, -2 = it cannot be read now */
static int look_into(int dir, const char *name)
{
    int fd = -1;
#ifdef O_NOATIME
    fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC | O_NOATIME);          /* a look must not become a write: "last read at" */
#endif
    return fd >= 0 ? fd : openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
}
static int slurp(int dir, const char *name, char *to, size_t cap)
{
    size_t n = 0; const int fd = look_into(dir, name);
    if (fd < 0) return errno == ENOENT ? -1 : -2;
    while (n < cap) {
        const ssize_t k = read(fd, to + n, cap - n);
        if (k > 0) n += (size_t)k; else if (!k) break; else if (errno != EINTR) { const int e = errno; close(fd); errno = e; return -2; }
    }
    close(fd);
    return (int)n;
}
/* the sum in the last line of a whole file, by hand: strtoul would become one that the player's C library does not have */
static uint32_t sum_of(const char *text, size_t n)
{
    uint32_t v = 0;
    for (size_t i = n > 9 ? n - 9 : n; i + 1 < n; i++) v = v << 4 | (uint32_t)(text[i] <= '9' ? text[i] - '0' : text[i] - 'a' + 10);
    return v;
}
/* taglist.txt is still what S says: its first line, its length, and the sum of all of it. The first line alone would be the same on a stick that
 * is a copy and was changed as often */
static int same_file(int dir)
{
    char b[64], want[64], sum[16]; const int fd = look_into(dir, NAME[0]);
    if (fd < 0) return 0;
    const int w = snprintf(want, sizeof want, TAG_FIRST "1 %08x %u\n", (unsigned)S.on.id, S.on.rev); snprintf(sum, sizeof sum, "%08x\n", (unsigned)S.on.sum);
    const int k = (int)read(fd, b, (size_t)w), was = k == w && !memcmp(b, "RRMODX", 6) ? 2 : 0;      /* OLD_NAME: such a file begins with that name, two letters shorter */
    const int same = k == w && !memcmp(b + (was ? 6 : 0), want + (was ? 8 : 0), (size_t)(w - (was ? 8 : 0))) && lseek(fd, -9, SEEK_END) == (off_t)S.len - 9 && read(fd, b, 9) == 9 && !memcmp(b, sum, 9);
    close(fd);
    return same;
}

static int tried(const tag_set *f) { for (int i = 0; i < 8; i++) if (S.try[i].rev && S.try[i].id == f->id && S.try[i].rev == f->rev) return 1; return 0; }
/* The list on the stick: the newer whole one of the two, and behind it what is left of one that is not whole. text: TAG_TEXT, spare: room for
 * TAG_MAX songs. 1 = there is one, 0 = there is none, -1 = not now (errno). whole: which of the two are, and are what to has. S.len: of that one */
static int get(int dir, tag_set *to, char *text, struct xrr_played *spare, int whole[2])
{
    tag_set f = { .song = spare }; int there = 0, bad = 0, best = -1, came = 0, late = 0, strange = 0;
    to->id = 0; to->rev = 0; to->sum = 0; to->n = to->whole = to->newer = to->known = 0; whole[0] = whole[1] = 0;
    for (int i = 0; i < 2; i++) {
        const int n = slurp(dir, NAME[i], text, TAG_TEXT);
        if (n == -2) return -1;
        if (n < 0) continue;
        there = 1;
        brw_tag_read(text, (size_t)n, &f);
        if (f.newer) { to->newer = 1; return 1; }
        if (!f.whole) { bad |= 1 << i; continue; }
        if (best >= 0 && f.id == to->id && f.rev == to->rev && f.sum == to->sum) { whole[i] = 1; continue; }
        if (best >= 0 && (f.id != to->id || f.rev == to->rev)) { bad |= 1 << i; continue; }              /* somebody put it there: its songs, too */
        if (best >= 0 && f.rev < to->rev) continue;
        struct xrr_played *const mine = to->song; *to = f; to->song = mine; memcpy(mine, spare, (size_t)f.n * sizeof *mine);
        whole[0] = whole[1] = 0; whole[i] = 1; best = i; S.len = (size_t)n;
    }
    const int good = to->n, ours = best < 0 || brw_tag_known(&(struct tag_state){ to->id, to->sum, to->rev });
    for (int i = 0; i < 2; i++) {                /* it was cut off while it was written, or it is damaged: its good lines may be songs that the other one has not yet */
        const int n = bad >> i & 1 ? slurp(dir, NAME[i], text, TAG_TEXT) : -1;
        if (n < 0) continue;
        brw_tag_read(text, (size_t)n, &f);
        strange |= f.n && (f.whole || !tried(&f));     /* not what is left of a try of ours */
        if (!to->id) to->id = f.id;
        if (f.id == to->id && f.rev > to->rev) { to->rev = f.rev; late = 1; }        /* the songs are still those from before that change */
        for (int k = 0; k < f.n && to->n < TAG_MAX; k++) {
            int have = 0;
            for (int j = 0; j < to->n && !have; j++) have = brw_tag_alike(&to->song[j], &spare[k]);
            if (!have) { to->song[to->n++] = spare[k]; came++; }
        }
    }
    to->known = ours && !strange;                /* also when there is nothing but what is left of our own try: the first save on this stick was cut off */
    if (came || late) to->whole = 0;             /* a list that nobody has written yet */
    if (bad) xrr_log("TAGLIST %s not whole: %d songs from the other one, %d more from what is left", bad == 3 ? "both files are" : bad == 1 ? TAG_FILE ".txt is" : TAG_FILE "-copy.txt is", good, came);
    return there;
}

/* the list into one of the two. 0 = it is on the stick. Else what is left of the file goes: a full stick needs the room */
static int put_file(int dir, int i, const char *text, size_t n)
{
    size_t at = 0; int bad = 0, e;
    S.whole[i] = 0;
    const int fd = openat(dir, NAME[i], O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0644);
    if (fd < 0) return -1;
    while (at < n && !bad) { const ssize_t k = write(fd, text + at, n - at); if (k > 0) at += (size_t)k; else if (!k) { errno = EIO; bad = 1; } else bad = errno != EINTR; }
    if (!bad && fsync(fd)) bad = 1;
    e = errno;
    if (close(fd) && !bad) { bad = 1; e = errno; }
    if (!bad && fsync(dir)) { bad = 1; e = errno; }              /* it may be a new one */
    if (!bad) { S.whole[i] = 1; return 0; }
    unlinkat(dir, NAME[i], 0); errno = e;
    return -1;
}
/* both, and always one of them whole. 0 = the list is on the stick, at least once */
static int put_both(int dir, const char *text, size_t n)
{
    const int one = S.whole[0] && !S.whole[1];   /* the one that is not whole goes first */
    if (put_file(dir, one, text, n)) return -1;
    if (put_file(dir, !one, text, n)) xrr_log("TAGLIST saved, but not twice: %s", strerror(errno));
    return 0;
}

static uint32_t any_number(void)
{
    uint32_t v = 0; const int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) { if (read(fd, &v, sizeof v) != (ssize_t)sizeof v) v = 0; close(fd); }
    v ^= (uint32_t)xrr_now_ms() * 2654435761u;
    return v ? v : 1;
}

/* 1 = it is still the stick that was met, and nobody else changed its file */
static int as_met(int dir)
{
    char b[8];
    return dir < 0 ? !S.on.rev : S.on.rev ? same_file(dir) : slurp(dir, NAME[0], b, sizeof b) == -1;
}
/* the stick is in: its list is known, and ours is on it if that is the newer one. 0 = done, else the errno */
static int visit(int root, int dir, int due, tag_set *f, char *text, struct xrr_played *spare)
{
    uint32_t id;
    if (!S.met) {
        const int there = dir < 0 ? 0 : get(dir, f, text, spare, S.whole);
        if (dir < 0) S.whole[0] = S.whole[1] = 0;
        if (there < 0) return errno;
        if (f->newer) { state(TAGS_LATER, 0, NULL); return 0; }
        if (there && brw_tag_meet(f) == TAG_NOROOM) { state(TAGS_MANY, 0, NULL); return 0; }
        S.on = there && f->whole ? (struct tag_state){ f->id, f->sum, f->rev } : (struct tag_state){ 0 }; S.met = due = 1;
        brw_tag_kept(&S.on, 1);
    }
    const unsigned rev = brw_tag_rev(&id);
    S.seen = rev;
    if (due && rev && !(S.whole[0] && S.whole[1] && S.on.id == id && S.on.rev == rev)) {
        const int made = dir < 0 && !mkdirat(root, "ExtendRR_LOG", 0755), at = dir < 0 ? openat(root, "ExtendRR_LOG", DIR_FLAGS) : dir;
        if (at < 0) return errno;
        if (made) fsync(root);
        if (!id) brw_tag_name_it(any_number());
        brw_tag_get(f);
        const size_t n = brw_tag_write(text, TAG_TEXT, f); const struct tag_state now = { f->id, sum_of(text, n), f->rev };
        S.try[S.cut % 8] = now; if (n) brw_tag_kept(&now, 0);               /* before the first byte: the stick may go when a file is whole and nobody has heard of it yet */
        const int e = !n ? EFBIG : put_both(at, text, n) ? errno ? errno : EIO : 0;
        if (at != dir) close(at);
        if (!S.whole[0] || !S.whole[1]) S.cut++;                 /* what is left of it stays known, also when only the copy failed */
        if (e) return e;
        brw_tag_kept(&S.on, 0); brw_tag_kept(&now, 1); S.on = now; S.len = n; S.seen = f->rev;
        xrr_log("TAGLIST saved: %d songs, %u bytes", f->n, (unsigned)n);
    }
    S.first = 0;
    state(brw_tag_rev(NULL) == S.seen ? TAGS_SAVED : TAGS_WAIT, 0, NULL);
    return 0;
}

static void step(long now)
{
    char where[320]; const unsigned rev = brw_tag_rev(NULL);
    if (rev != S.seen) {
        S.seen = rev; S.since = now; if (!S.first) S.first = now ? now : 1;
        if (S.next > now + LOOK_MS) S.next = now + LOOK_MS;      /* it is worth another try */
        if (brw_tag_state() == TAGS_SAVED) state(TAGS_WAIT, 0, NULL);
    }
    const int due = S.met && S.first && (now - S.since >= CALM_MS || now - S.first >= LATEST_MS);
    if (!due && now < S.next) return;
    if (xrr_browse_loads()) { if (!S.busy) S.busy = now ? now : 1; if (now - S.busy < BUSY_MS) return; } else S.busy = 0;       /* the player reads a song from a stick: it goes first */
    S.next = now + (S.met ? LOOK_MS : FIRST_MS);
    const int root = savelog_stick(where, sizeof where);
    if (root < 0) { S.met = S.tries = 0; state(TAGS_OUT, 0, NULL); return; }
    const int dir = openat(root, "ExtendRR_LOG", DIR_FLAGS); int e = dir < 0 && errno != ENOENT ? errno : 0;
    if (S.met && !e && !as_met(dir)) S.met = 0;
    if (!e && (!S.met || due)) {
        tag_set f = { .song = malloc(TAG_MAX * sizeof *f.song) }; char *text = malloc(TAG_TEXT); struct xrr_played *spare = malloc(TAG_MAX * sizeof *spare);
        e = f.song && text && spare ? visit(root, dir, due, &f, text, spare) : ENOMEM;
        free(f.song); free(text); free(spare);
    }
    if (e) { S.met = 0; state(TAGS_STUCK, e, "the stick"); }
    const int wait = brw_tag_state() >= TAGS_STUCK || (S.met && S.on.rev && !(S.whole[0] && S.whole[1]));         /* or it is there once only */
    if (!wait) S.tries = 0;
    else { S.next = now + (S.tries < 4 ? LOOK_MS << S.tries : REST_MS); if (S.tries < 4) S.tries++; S.met = 0; }
    if (dir >= 0) close(dir);
    close(root);
}

#ifndef TAG_NO_THREAD                            /* favs_file.c: this one does its work too */
void brw_fav_step(long now);                     /* favs.h */
void brw_my_step(long now);                      /* mine.h */
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("tags", "xrr-tags");
    xrr_thread_io_low();
    for (;;) {
        if (brw_tag_on()) step(xrr_now_ms());
        brw_fav_step(xrr_now_ms());
        brw_my_step(xrr_now_ms());
        usleep(250 * 1000);
    }
    return NULL;
}
void brw_tag_start(void)
{
    pthread_t th; pthread_attr_t at;
    if (__atomic_exchange_n(&g_going, 1, __ATOMIC_ACQ_REL)) return;
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, worker, NULL)) { xrr_log("TAGLIST worker failed: the list is not saved"); state(TAGS_STUCK, EAGAIN, "the thread"); }
    pthread_attr_destroy(&at);
}
#endif
