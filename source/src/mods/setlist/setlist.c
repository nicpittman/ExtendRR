/* setlist.c -- ExtendRR: a text file with the tracks of a recording, and a clock for the set.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   set_list  = off (default) / on      after a recording: REC001.txt beside REC001.WAV
 *   set_timer = off (default) / on / minutes      a clock from the first track heard; CDJ View shows it
 *
 * The recorder is only watched, by plain memory reads: does it record, and into which file. The one
 * write is the text file, by a thread of its own that ends with it, once the player has closed its
 * recording and given it its name. An existing file is never touched. Without the recording there is
 * no text file, but the list is always in the log.
 *
 * The songs played since power on are kept as well, recording or not, in memory only: history.h.
 */
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../browse/browse.h"
#include "../keys/keys.h"
#include "../../ui/say.h"
#include "history.h"
#include "setlist.h"
#include "setlist_log.h"

#define ON_AIR 6                          /* of 256: a fader just off its stop is not heard (as in CDJ View) */
#define NAME_MAX_ 160
#define SET_AFTER_MS 5000                 /* heard for so long: the set has begun, when that began */
#define OFF_MS 3000                       /* off for so long: the next one is a new set; not while turning through the choices */

/* ------------------------------- the recorder ------------------------------- */
static int rec_known(void)
{
    static const uint32_t C[][3] = { REC_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w[2];
        if (!rrp_peek(C[i][0], w, sizeof w) && w[0] == C[i][1] && w[1] == C[i][2]) continue;
        xrr_log("SETLIST_REFUSED the recorder's code at 0x%x is not the player's known code", C[i][0]);
        return 0;
    }
    return 1;
}
static uint32_t recorder(void)            /* the WavWriter, 0 = not there */
{
    uint32_t me, mo, w, vt;
    return !rrp_peek_word(A_ME_SINGLETON, &me) && me && !rrp_peek_word(me + ME_MASTER, &mo) && mo && !rrp_peek_word(mo + MO_WAVWRITER, &w) && w
        && !rrp_peek_word(w, &vt) && vt == WAVW_VPTR ? w : 0;
}
static int rec_name(uint32_t w, char *o, size_t cap)      /* the file's name when it is done; the player's text has 4 bytes a letter. 0 = read */
{
    uint32_t p, c; size_t n = 0;
    if (rrp_peek_word(w + WAVW_NAME, &p) || p < 0x1000 || (p & 3)) return -1;
    for (;; p += 4) {
        if (rrp_peek_word(p, &c)) return -1;
        if (!c) break;
        if (c < 32 || c > 126 || n + 1 >= cap) return -1;                                   /* the player only makes plain names */
        o[n++] = (char)c;
    }
    o[n] = 0;
    return o[0] == '/' && n > 5 && !strcmp(o + n - 4, ".WAV") ? 0 : -1;
}

/* ------------------------------- the text file ------------------------------ */
struct job { char wav[NAME_MAX_]; size_t n; char text[]; };
static int put(const char *path, const char *text, size_t n)      /* 0 = there, 1 = the name is taken, -1 = no */
{
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0) return errno == EEXIST ? 1 : -1;
    size_t at = 0;
    while (at < n) { ssize_t k = write(fd, text + at, n - at); if (k > 0) at += (size_t)k; else if (k == 0 || errno != EINTR) break; }
    int bad = at < n || fsync(fd), e = errno;
    if (close(fd)) bad = 1;
    if (bad) { unlink(path); errno = e; }                                                   /* ours, and only half of it */
    return bad ? -1 : 0;
}
static void *writer(void *arg)
{
    struct job *j = arg;
    char path[NAME_MAX_ + 8];
    int there = 0, rc = 1;
    xrr_thread_tag("setlist", "xrr-setlist");         /* not a background thread: the file is open for as short as can be, as USB STOP waits for it */
    for (int i = 0; i < 50 && !(there = !access(j->wav, R_OK)); i++) usleep(100000);
    if (!there) xrr_log("SETLIST no recording at %s: no text file", j->wav);
    for (int i = 1; there && rc == 1 && i < 10; i++) {
        int stem = (int)strlen(j->wav) - 4;
        if (i == 1) snprintf(path, sizeof path, "%.*s.txt", stem, j->wav); else snprintf(path, sizeof path, "%.*s-%d.txt", stem, j->wav, i);
        rc = put(path, j->text, j->n);
        if (rc < 0) xrr_log("SETLIST %s not written: %s", path, strerror(errno));
        if (!rc) { xrr_log("SETLIST wrote %s, %u bytes", path, (unsigned)j->n); xrr_say("SET LIST"); }
    }
    free(j);
    return NULL;
}
static void hand_over(const struct sl_log *l, const char *wav, long ms)
{
    size_t cap = 200 + (size_t)l->n * (SL_LINE + 1) + SL_LINE;
    struct job *j = malloc(sizeof *j + cap);
    pthread_t th; pthread_attr_t at;
    if (!j) return;
    snprintf(j->wav, sizeof j->wav, "%s", wav);
    j->n = sl_text(l, strrchr(wav, '/') + 1, ms, j->text, cap);
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, writer, j)) { xrr_log("SETLIST no thread for %s", wav); free(j); }
    pthread_attr_destroy(&at);
}

/* --------------------------------- the decks -------------------------------- */
struct deck { uint32_t id, file, count; int kind, there, heard; long since, last; };              /* since 0 = not heard; count: loads so far */
static struct deck g_deck[2];
static void look(int d, long now)
{
    struct deck *k = &g_deck[d];
    uint32_t state, id, seen; int kind;
    struct rrp_transport tr; struct rrp_mix m;
    if (rrp_deck_rec(d, &state, &kind, &id) || state != RRP_DECK_LOADED) { k->there = k->heard = 0; k->since = 0; return; }
    if (!k->there || k->id != id || k->kind != kind) { k->there = 1; k->id = id; k->kind = kind; k->file = 0; k->count++; k->since = 0; }
    if (!k->file || !id) {                                                                  /* without a number only the file says that it is another track */
        char path[512]; uint32_t f = rrp_deck_path(d, path, sizeof path) ? 0 : xrr_history_file(path);
        if (f && k->file && f != k->file) { k->count++; k->since = 0; }
        if (f) k->file = f;
    }
    int rc = rrp_deck_transport(d, &tr, &seen);
    if (rc != RRP_TR_MOVING) k->heard = !rc && tr.playing && (rrp_deck_mix(d, &m) || m.level >= ON_AIR);      /* faders not known: a deck that plays is heard */
    if (k->heard) { if (!k->since) k->since = now; k->last = now; }
    else if (now - k->last > SL_STEP_MS) k->since = 0;
}
static void describe(struct sl_track *t)  /* while the track is still on a deck */
{
    for (int d = 0; d < 2 && !t->text; d++) {
        char path[512], *a, *z; unsigned raw; int unit;
        if (!g_deck[d].there || g_deck[d].id != t->id || g_deck[d].kind != t->kind || (t->file && g_deck[d].file != t->file)) continue;
        t->text = 1;
        if (xrr_browse_track(t->kind, t->id, t->title, t->artist, sizeof t->title)) {       /* not from the library: the file's name */
            t->title[0] = t->artist[0] = 0;
            if (!rrp_deck_path(d, path, sizeof path)) {
                a = strrchr(path, '/'); a = a ? a + 1 : path; z = strrchr(a, '.');
                if (z && z > a) *z = 0;
                snprintf(t->title, sizeof t->title, "%.119s", a);
            } else t->text = 0;
        }
        float bpm = rrp_deck_bpm(d, &raw, &unit);
        t->bpm_x10 = bpm > 0 ? (unsigned)(bpm * 10.0f + 0.5f) : 0;
        if (xrr_keys_deck(d, t->key, sizeof t->key)) t->key[0] = 0;
    }
}

/* ------------------------------ the recording ------------------------------- */
static struct sl_log g_list;
static char g_name[NAME_MAX_];            /* "" = not known */
static volatile long g_rec_from;          /* 0 = no recording */
static void rec_begin(long now, const char *name)
{
    sl_reset(&g_list);
    snprintf(g_name, sizeof g_name, "%s", name);
    g_rec_from = now ? now : 1;
    xrr_log("SETLIST recording %s", name[0] ? name : "(name not known)");
}
static void rec_end(long now)
{
    char s[SL_LINE];
    sl_finish(&g_list);
    for (int i = 0; i < g_list.n; i++) { describe(&g_list.t[i]); sl_line(&g_list.t[i], s, sizeof s); xrr_log("SETLIST %s", s); }
    xrr_log("SETLIST end of %s: %d tracks", g_name[0] ? g_name : "the recording", g_list.n);
    if (g_list.n && g_name[0] && xrr_mods_on() && xrr_cfg_on("set_list", 0)) hand_over(&g_list, g_name, now - g_rec_from);
    g_rec_from = 0;
}
static void rec_poll(long now)
{
    static char seen[NAME_MAX_]; static long seen_at;
    char name[NAME_MAX_] = ""; uint8_t flag = 0;
    uint32_t w = recorder();
    int on = w && !rrp_peek(w + WAVW_ON, &flag, 1) && flag;
    if (on && rec_name(w, name, sizeof name)) name[0] = 0;
    if (strcmp(name, seen)) { snprintf(seen, sizeof seen, "%s", name); seen_at = now; name[0] = 0; }       /* the player says ON just before the new name is there: twice the same counts */
    if (on && g_rec_from && name[0] && !g_name[0]) { snprintf(g_name, sizeof g_name, "%s", name); xrr_log("SETLIST recording %s", g_name); }
    int next = on && g_rec_from && name[0] && strcmp(name, g_name);                         /* a track mark: the player went on with the next file, when its name first showed */
    if (g_rec_from && (!on || next)) rec_end(next ? seen_at : now);
    if (on && !g_rec_from) rec_begin(next ? seen_at : now, name);
    if (!g_rec_from) return;
    for (int d = 0; d < 2; d++) {
        struct deck *k = &g_deck[d];
        sl_feed(&g_list, d, now - g_rec_from, k->there ? (uint64_t)k->count << 32 | 1 : 0, k->kind, k->id, k->file, k->heard);
    }
    for (int i = 0; i < g_list.n; i++) if (!g_list.t[i].text) describe(&g_list.t[i]);
}

/* ------------------------------- this session ------------------------------- */
/* Only this thread changes it, so it reads without the lock. Nothing is locked while describe() asks the library:
 * the browser may hold that one when it wants this one. */
static struct sl_log g_sess = { .rolls = 1, .d = { { .since = -1 }, { .since = -1 } } };
static pthread_mutex_t g_sess_mx = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_sess_gen;
static long g_sess_from;                  /* the first song */
XRR_MAY_LACK(xrr_mods_on);                                         /* All mods: not in every version */
static void sess_poll(long now)
{
    static unsigned nr;
    int on = !xrr_mods_on || xrr_mods_on(), news = !g_sess_gen;
    pthread_mutex_lock(&g_sess_mx);
    for (int d = 0; d < 2; d++) {
        struct deck *k = &g_deck[d];
        sl_feed(&g_sess, d, now, k->there ? (uint64_t)k->count << 32 | 1 : 0, k->kind, k->id, k->file, on && k->heard);
    }
    for (int i = 0; i < g_sess.n; i++) if (!g_sess.t[i].nr) {
        g_sess.t[i].nr = ++nr; news = 1;
        if (nr == 1) g_sess_from = g_sess.t[i].at;
    }
    pthread_mutex_unlock(&g_sess_mx);
    for (int i = 0; i < g_sess.n; i++) if (!g_sess.t[i].text) {
        struct sl_track t = g_sess.t[i];
        describe(&t);
        if (!t.text) continue;
        pthread_mutex_lock(&g_sess_mx); g_sess.t[i] = t; pthread_mutex_unlock(&g_sess_mx);
        news = 1;
    }
    if (news) __atomic_add_fetch(&g_sess_gen, 1, __ATOMIC_RELEASE);
}
unsigned xrr_history_gen(void) { return __atomic_load_n(&g_sess_gen, __ATOMIC_ACQUIRE); }
int xrr_history(struct xrr_played *o, int cap)
{
    pthread_mutex_lock(&g_sess_mx);
    int n = g_sess.n < cap ? g_sess.n : cap;
    for (int i = 0; i < n; i++) {
        const struct sl_track *t = &g_sess.t[g_sess.n - 1 - i];
        o[i] = (struct xrr_played){ .nr = t->nr, .at = t->at > g_sess_from ? (uint32_t)(t->at - g_sess_from) / 1000 : 0, .id = t->id, .file = t->file, .bpm_x10 = t->bpm_x10, .kind = t->kind };
        memcpy(o[i].title, t->title, sizeof t->title); memcpy(o[i].artist, t->artist, sizeof t->artist); memcpy(o[i].key, t->key, sizeof t->key);
    }
    pthread_mutex_unlock(&g_sess_mx);
    return n;
}

/* ------------------------------- the set clock ------------------------------ */
static volatile long g_set_from;          /* 0 = has not begun */
static volatile int g_set_len = -1;       /* minutes; 0 = no planned length, -1 = no clock */
static int set_length(void)
{
    char v[16]; int n = 0;
    if (!xrr_mods_on() || !xrr_cfg("set_timer", v, sizeof v)) return -1;
    for (const char *p = v; *p; p++) { if (*p < '0' || *p > '9' || n > 600) return xrr_cfg_on("set_timer", 0) ? 0 : -1; n = n * 10 + (*p - '0'); }
    return v[0] && n >= 5 && n <= 600 ? n : v[0] == '1' && !v[1] ? 0 : -1;                  /* 1 = on */
}
static void set_poll(long now)
{
    static long off_at, on_at; static int said;
    int len = set_length();
    if (len < 0) {
        if (!off_at) off_at = now;
        if (now - off_at > OFF_MS) g_set_from = 0;
        g_set_len = -1;
        return;
    }
    if (!on_at || (off_at && !g_set_from)) on_at = now;                                    /* a set never begins before its clock was switched on */
    off_at = 0;
    if (len != g_set_len) { said = 0; g_set_len = len; }
    if (!g_set_from) {
        for (int d = 0; d < 2; d++) {
            long s = g_deck[d].since > on_at ? g_deck[d].since : on_at;
            if (g_deck[d].since && now - g_deck[d].since >= SET_AFTER_MS && (!g_set_from || s < g_set_from)) g_set_from = s;
        }
        if (g_set_from) xrr_log("SET_CLOCK runs%s", len ? "" : ", no planned length");
        return;
    }
    if (!len) return;
    long left = len * 60000L - (now - g_set_from);
    int part = left <= 0 ? 2 : left <= 600000 && len > 10;
    if (part <= said) return;
    said = part;
    if (left > -10000 && (part == 2 || left > 590000)) xrr_say(part == 2 ? "SET END" : "10 MIN");      /* for the player's own screen; not late, after another length was chosen */
}
int xrr_set_clock(uint32_t *set_s, uint32_t *len_s, uint32_t *rec_s)
{
    long now = xrr_now_ms(), set = g_set_from, rec = g_rec_from; int len = g_set_len, r = 0;
    *set_s = *len_s = *rec_s = 0;
    if (len >= 0) { r |= XRR_SET_RUNS; *len_s = (uint32_t)len * 60; if (set) *set_s = (uint32_t)((now - set) / 1000); }
    if (rec) { r |= XRR_SET_REC; *rec_s = (uint32_t)((now - rec) / 1000); }
    return r;
}

static int setlist_init(void) { return rec_known() ? 0 : -1; }
static void setlist_live(int on) { xrr_log("SETLIST %s", on ? "on" : "off"); }
static void setlist_poll(void)
{
    long now = xrr_now_ms();
    for (int d = 0; d < 2; d++) look(d, now);
    rec_poll(now);
    sess_poll(now);
    set_poll(now);
}

/* def_on 0, dynamic: always started, only reads; the settings count when there is something to write or to show */
const xrr_module xrr_mod_setlist = { "set_list", 0, setlist_init, setlist_poll, 1, setlist_live };
