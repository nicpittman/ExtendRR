/* telemetry.c -- ExtendRR: writes down what the DJ does, for the DJ Telemetry page of the Studio.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * telemetry = on: every key, knob and fader, and what the decks do, with times, in memory. Nothing goes to a stick by
 * itself: Save in the MODS menu writes ExtendRR_LOG/session-N.rrt (FORMAT.md says what is in it). Off: no memory, no
 * thread, and the key thread does not come here.
 *
 * Threads. The key thread runs on_key(): it puts a key into a queue, a knob into its cell, and never waits. The thread
 * xrr-tele, in cpu1's idle time, does the rest every 50 ms while something happens, else every 250 ms (step). The
 * thread that saves reads the records that are there when it begins; T->mx is only between these two.
 *
 * Which value counts: for faders, EQ, TRIM, COLOR and cross fader it is the one the sound engine has, once a second and
 * whenever one of them moved. The number in the key event is only compared with it (differ in the log line). The other
 * knobs have no known place in memory, so for them it is the key event's.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/settle.h"
#include "tele_read.h"
#include "telemetry.h"
#include "autosave.h"

#define REC_BYTES  (3u << 20)
#define SONG_BYTES (128u << 10)
#define N_SONGS    512
#define N_SEEN     64
#define FAST_US    50000
#define SLOW_MS    250
#define BUSY_MS    2000                    /* fast for this long after the last key */
#define PLACE_MS   5000
#define KEY_PLACE_MS 60                    /* after a key of a deck: where it is now */
#define SONG_MS    1000                    /* a song without phrases is asked again this often, for so long */
#define SONG_FOR_MS 30000
#define SAY_MS     600000
#define ROOM       (REC_BYTES / 8 / 50)    /* 2 %, 7,864 records: a save can take that long */

/* knobs: 0-5 deck 1, 6-11 deck 2, 12 cross fader, then the ones without a deck. In the file a deck's count from 1,
 * the others from 7 (cross fader) on */
enum { K_CROSS = 2 * KN_DECK, K_LEVEL, K_AUX, K_HPLEVEL, K_HPMIX, K_MASTER, K_MICHI, K_MICLOW, K_N };
static const struct { uint16_t id; uint8_t k; } KNOBS[] = {
    { RRP_KEY_CHFADER, KN_FADER }, { RRP_KEY_TRIM, KN_TRIM }, { RRP_KEY_EQHI, KN_HI }, { RRP_KEY_EQMID, KN_MID }, { RRP_KEY_EQLOW, KN_LOW },
    { RRP_KEY_COLOR, KN_COLOR }, { RRP_KEY_CROSSFADER, K_CROSS }, { RRP_KEY_LVDEPTH, K_LEVEL }, { RRP_KEY_AUXLV, K_AUX },
    { RRP_KEY_HPLEVEL, K_HPLEVEL }, { RRP_KEY_HPMIX, K_HPMIX }, { RRP_KEY_MASTERLV, K_MASTER }, { RRP_KEY_MICHI, K_MICHI }, { RRP_KEY_MICLOW, K_MICLOW } };

struct deck {
    struct tele_deck k;
    unsigned nr, state, loop, bpm; int rate;           /* as last written; nr 0 = no song */
    int play, pos, jumping, placed; unsigned pos_t, place_t, want_t;
    unsigned song_t, song_until;                       /* asked last; asked no more after */
};
struct tele {
    struct tc_ring q;
    unsigned cell[K_N];                                /* key thread's: ms % 2^21 << 11 | value + 1; 0 = taken */
    int turn[3][2], jog[2], jog_seen[2], touch[2];     /* pulses not yet taken: [deck][top touched], [2][0] browse knob */
    unsigned knob_keys;

    pthread_mutex_t mx;
    struct tc_store st;
    struct tc_songs so;
    struct tc_knob knob[K_N];
    int key_val[K_N], checked, differ;                 /* 1 + what the key events say, until it is compared */
    struct deck d[2];
    struct { unsigned id, file; uint8_t kind, had; } song[N_SONGS];              /* had: SH_* of what is written down */
    struct { uint16_t id; unsigned n; } seen[N_SEEN];
    unsigned songs, keys, lost, ended, session, cfx[2], bfx, curves, busy_t, mix_t, slow_t, beat_t, last_t, gap, steps, missed, said_n, cpu;
    int plays;
    long t0, said;
    uint8_t songs_b[SONG_BYTES];
    struct tc_rec rec[REC_BYTES / 8];
};
static struct tele *T;                                 /* taken once, when it is first switched on */
static int g_want, g_alive;
#define GET(x) __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_RELEASE)

static unsigned since(void) { return (unsigned)(xrr_now_ms() - T->t0); }

/* ------------------------------ the key thread ------------------------------ */
static void on_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    unsigned ms = since(), d = ch - 1;
    if (op < 4) {
        xrr_autosave_halt();
        if (id == RRP_KEY_JOGTOUCH && d < 2) __atomic_store_n(&T->touch[d], op < RRP_OP_UP, __ATOMIC_RELAXED);
        tc_key_put(&T->q, ms, id, ch, op);
    } else if (op == RRP_OP_TURN) {
        int by = 0, *to = &T->turn[2][0];
        if (id == RRP_KEY_JOG && d < 2) {              /* a running counter */
            int at; memcpy(&at, b + 20, 4);
            by = T->jog_seen[d] ? (int)((unsigned)at - (unsigned)T->jog[d]) : 0;
            T->jog[d] = at; T->jog_seen[d] = 1;
            to = &T->turn[d][__atomic_load_n(&T->touch[d], __ATOMIC_RELAXED) != 0];
        } else if (id == RRP_KEY_KNOB) memcpy(&by, b + 12, 4);
        __atomic_fetch_add(to, by, __ATOMIC_RELAXED);
    } else if (op == RRP_OP_ANALOG) {
        for (unsigned i = 0; i < sizeof KNOBS / sizeof *KNOBS; i++) if (KNOBS[i].id == id) {
            unsigned k = KNOBS[i].k; int v; memcpy(&v, b + 12, 4);
            if (k < KN_DECK && d > 1) return;
            __atomic_store_n(&T->cell[k < KN_DECK ? k + d * KN_DECK : k], (ms & 0x1fffff) << 11 | (((unsigned)v & 1023) + 1), __ATOMIC_RELAXED);
            __atomic_fetch_add(&T->knob_keys, 1, __ATOMIC_RELAXED);
            return;
        }
    }
}

/* ----------------------------- the recorder's thread ------------------------ */
static void rec(unsigned ms, unsigned kind, unsigned deck, unsigned val) { tc_put(&T->st, ms, kind, deck, val); }

static void keys(unsigned now)
{
    struct tc_rec k;
    while (tc_key_get(&T->q, now, &k)) {
        unsigned id = tc_val(k) & 0xffff, ch = tc_val(k) >> 20, i = 0;
        rec(k.ms, TK_KEY, tc_deck(k), tc_val(k));
        T->keys++; T->busy_t = now;
        if ((ch == 1 || ch == 2) && id != RRP_KEY_SHIFT && !T->d[ch - 1].want_t) T->d[ch - 1].want_t = k.ms + KEY_PLACE_MS;
        while (i < N_SEEN && T->seen[i].n && T->seen[i].id != id) i++;
        if (i < N_SEEN) { T->seen[i].id = (uint16_t)id; T->seen[i].n++; }
    }
    unsigned lost = __atomic_load_n(&T->q.lost, __ATOMIC_RELAXED);
    if (lost != T->lost) { tc_note(&T->st, now, TN_LOST, lost - T->lost); T->lost = lost; }
}

static void knob(unsigned now, unsigned moved, unsigned k, int val)        /* moved: when, if a key event said so */
{
    if (tc_knob_feed(&T->knob[k], moved ? moved : now, val)) {
        unsigned deck = k < K_CROSS ? 1 + k / KN_DECK : 0;
        rec(moved ? moved : now, TK_KNOB, deck, (deck ? 1 + k % KN_DECK : 7 + k - K_CROSS) | (unsigned)val << 8);
    }
}
static void mixer(unsigned now)
{
    unsigned moved[K_N], any = 0;
    struct tele_mix m;
    for (unsigned k = 0; k < K_N; k++) {
        unsigned c = __atomic_exchange_n(&T->cell[k], 0, __ATOMIC_RELAXED);
        moved[k] = 0;
        if (c) {
            unsigned ago = (now - (c >> 11)) & 0x1fffff;
            moved[k] = ago > 10000 || ago >= now ? now : now - ago;         /* ahead of now: it came while we ran */
            T->key_val[k] = 1 + (int)((((c & 2047) - 1) * 1000 + 511) / 1023);
            T->busy_t = now; any |= k <= K_CROSS;
        }
        if (k > K_CROSS && (c || T->knob[k].have)) knob(now, moved[k], k, c ? T->key_val[k] - 1 : T->knob[k].last);
    }
    int still = 0;                                     /* one that moved a moment ago has not been written where it rests */
    for (unsigned k = 0; k <= K_CROSS; k++) still |= T->knob[k].have && T->knob[k].last != T->knob[k].val && now - T->knob[k].moved < 1000;
    if (!any && !still && T->mix_t && now - T->mix_t < 1000) return;
    if (tele_mix(&m)) { T->missed++; return; }
    T->mix_t = now ? now : 1;
    for (unsigned k = 0; k <= K_CROSS; k++) {
        int v = k == K_CROSS ? m.cross : m.knob[k / KN_DECK][k % KN_DECK], by = v + 1 - T->key_val[k];
        knob(now, moved[k], k, v);
        if (T->key_val[k] && !moved[k] && now - T->knob[k].moved > TC_REST_MS) {
            T->checked++; T->differ += by > 20 || by < -20; T->key_val[k] = 0;
        }
    }
    for (unsigned d = 0; d < 2; d++) if (m.cfx[d] != T->cfx[d]) rec(now, TK_CFX, d + 1, T->cfx[d] = m.cfx[d]);
    if (m.curves != T->curves) rec(now, TK_CURVES, 0, T->curves = m.curves);
}

static void place(unsigned now, unsigned d, int pos)
{
    struct deck *k = &T->d[d];
    k->place_t = now ? now : 1; k->want_t = 0;
    if (!k->play && k->placed == pos + 1) return;      /* stands where it stood */
    k->placed = pos + 1;
    rec(now, TK_PLACE, d + 1, (unsigned)(pos < 0 ? 0 : pos));
}
static void places(unsigned now, const struct tele_pos *p)
{
    for (unsigned d = 0; d < 2; d++) {
        struct deck *k = &T->d[d];
        int pos = p->ms[d], play = p->play[d], dt = (int)(now - k->pos_t), off = pos - k->pos - (k->play ? dt : 0);
        if (!k->nr) { k->play = 0; k->pos = pos; k->pos_t = now; continue; }
        /* more than four times the speed of the song, or as fast backwards: nobody turns a platter like that */
        int far = off > 150 + 3 * dt || off < -150 - 4 * dt;
        if (far && k->k.loop_in != 0xffffffffu && k->k.loop_out != 0xffffffffu && pos + 100 >= (int)k->k.loop_in && pos <= (int)k->k.loop_out + 100) far = 0;      /* round the loop */
        if (far && !k->jumping) rec(now, TK_JUMP, d + 1, (unsigned)(k->pos < 0 ? 0 : k->pos));
        if (play != k->play) {
            k->play = play; k->state = (k->state & ~(unsigned)TB_PLAY) | (play ? TB_PLAY : 0);
            rec(now, TK_STATE, d + 1, k->state);
            if (!far) place(now, d, pos);
        } else if (!far && (k->jumping || (k->want_t && now >= k->want_t) || (play && now - k->place_t >= PLACE_MS))) place(now, d, pos);
        k->jumping = far; k->pos = pos; k->pos_t = now;
    }
}

enum { SH_ENTRY = 1, SH_TITLE = 2, SH_KEY = 4, SH_BPM = 8, SH_PHRASES = 16 };
static void song(unsigned now, unsigned d)             /* what is known about it, again until its phrases are there */
{
    struct deck *k = &T->d[d];
    struct tc_song s;
    if (k->nr > N_SONGS || (T->song[k->nr - 1].had & SH_PHRASES) || now > k->song_until || now - k->song_t < SONG_MS) return;
    k->song_t = now;
    tele_song((int)d, &k->k, &s);
    s.nr = k->nr;
    unsigned has = SH_ENTRY | (s.title[0] ? SH_TITLE : 0) | (s.key ? SH_KEY : 0) | (s.bpm_x100 ? SH_BPM : 0) | (s.phrases ? SH_PHRASES : 0);
    if (!(has & ~T->song[k->nr - 1].had)) return;
    tc_song_put(&T->so, &s);                           /* a second entry with the same number: the later one counts */
    T->song[k->nr - 1].had |= (uint8_t)has;
}
static void deck(unsigned now, unsigned d, const struct tele_pos *p)
{
    struct deck *k = &T->d[d];
    struct tele_deck n;
    if (tele_deck((int)d, &n)) { T->missed++; return; }
    if (n.there != k->k.there || n.id != k->k.id || n.file != k->k.file || n.kind != k->k.kind) {
        unsigned i = 0;
        if (n.there) while (i < T->songs && (T->song[i].id != n.id || T->song[i].file != n.file || T->song[i].kind != n.kind)) i++;
        int is_new = n.there && i == T->songs && i < N_SONGS;
        if (is_new) { T->song[i].id = n.id; T->song[i].file = n.file; T->song[i].kind = (uint8_t)n.kind; T->songs++; }
        *k = (struct deck){ .nr = !n.there ? 0 : i < N_SONGS ? i + 1 : 0xffff, .state = ~0u, .pos = p->ms[d], .pos_t = now, .song_until = now + SONG_FOR_MS, .song_t = now - SONG_MS };
        rec(now, TK_LOAD, d + 1, k->nr);
        if (n.there) place(now, d, p->ms[d]);
    }
    k->k = n;
    if (!k->nr) return;
    unsigned st = n.state | (k->play ? TB_PLAY : 0), loop = n.loop_in != 0xffffffffu && n.loop_out > n.loop_in && n.loop_out != 0xffffffffu ? n.loop_out - n.loop_in : 0;
    if (st != k->state) rec(now, TK_STATE, d + 1, k->state = st);
    if (loop && loop != k->loop) rec(now, TK_LOOP, d + 1, loop);
    k->loop = loop;
    if (n.bpm_x100 > k->bpm + 1 || n.bpm_x100 + 1 < k->bpm) rec(now, TK_TEMPO, d + 1, k->bpm = n.bpm_x100);
    if (n.rate_x100 > k->rate + 1 || n.rate_x100 + 1 < k->rate) { k->rate = n.rate_x100; rec(now, TK_RATE, d + 1, (unsigned)n.rate_x100 & 0xffff); }
    song(now, d);
}
static void slow(unsigned now, const struct tele_pos *p)
{
    T->slow_t = now;
    for (unsigned d = 0; d < 3; d++) for (unsigned touched = 0; touched < 2; touched++) {
        int by = __atomic_exchange_n(&T->turn[d][touched], 0, __ATOMIC_RELAXED);
        if (!by) continue;
        by = by < -32768 ? -32768 : by > 32767 ? 32767 : by;
        rec(now, TK_TURN, d < 2 ? d + 1 : 0, ((unsigned)by & 0xffff) | (d < 2 ? touched : 2) << 16);
        T->busy_t = now;
    }
    if (p->ok) for (unsigned d = 0; d < 2; d++) deck(now, d, p);
    unsigned fx = tele_bfx();
    if (fx != T->bfx) rec(now, TK_BFX, 0, T->bfx = fx);
}

/* One round. now = when it began; keys that come in while it runs wait for the next one. */
static void step(void)
{
    struct tele_pos p;
    unsigned now = since();
    int ahead;
    tele_pos(&p);
    if (T->st.cap - T->st.n < ROOM && !T->st.floor && !tc_thin(&T->st, now) && T->st.cap - T->st.n <= TC_SPARE + 16) {
        tc_note(&T->st, now, TN_FULL, 0); SET(T->ended, 1);
        xrr_log("TELEMETRY the memory is full: recording ended after %u min. Save still writes it", now / 60000);
        return;
    }
    if (T->steps++ && (T->d[0].play || T->d[1].play) && now - T->last_t > T->gap) T->gap = now - T->last_t;
    T->last_t = now;
    keys(now);
    mixer(now);
    if (p.ok) places(now, &p); else T->missed++;
    if (T->steps == 1 || now - T->slow_t >= SLOW_MS) slow(now, &p);
    SET(T->plays, T->d[0].play || T->d[1].play);
    if (p.ok && T->d[0].nr && T->d[1].nr && p.play[0] && p.play[1] && now - T->beat_t >= 1000) {
        T->beat_t = now;
        if (tele_ahead(&p, &ahead)) return;
        int sure = !((T->d[0].state | T->d[1].state) & (TB_LOOP | TB_SLIP)) && !T->d[0].jumping && !T->d[1].jumping;
        rec(now, TK_BEAT, 0, ((unsigned)ahead & 0xffff) | (unsigned)sure << 16);
    }
}

static void say(void)                                  /* two lines, at most every 10 minutes, at Save, and only when there is more */
{
    char ids[500] = ""; int n = 0;
    unsigned ms = since(), min10 = ms / 6000;
    if (T->st.n == T->said_n) return;
    T->said_n = T->st.n;
    xrr_log("TELEMETRY %u.%u min: %u records, %u KB of %u, %u in the fullest minute, %u songs in %u KB, %u keys, %u lost, queue at most %u of %u, "
            "%u knob events, %d values checked, %d differ, thread used %u ms, longest wait %u ms, %u readings missed, thinned %u, %u did not fit",
            min10 / 10, min10 % 10, T->st.n, T->st.n / 128, REC_BYTES >> 10, T->st.fullest, T->songs, T->so.used >> 10, T->keys, T->lost, T->q.most, TC_KEYS,
            __atomic_load_n(&T->knob_keys, __ATOMIC_RELAXED), T->checked, T->differ, T->cpu, T->gap, T->missed, T->st.thinned + T->st.turns, T->st.refused);
    for (int i = 0; i < N_SEEN && T->seen[i].n && n < (int)sizeof ids - 20; i++) n += snprintf(ids + n, sizeof ids - (size_t)n, " %04x:%u", T->seen[i].id, T->seen[i].n);
    xrr_log("TELEMETRY_KEYS seen (number:times):%s", ids);
}
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("tele", "xrr-tele");
    xrr_thread_background("TELEMETRY");
    for (int on = 1; on;) {
        pthread_mutex_lock(&T->mx);
        struct { int sec, nsec; } ts = { 0, 0 };
        on = GET(g_want) && !T->ended;
        if (on) step(); else if (!T->ended) { keys(since()); tc_note(&T->st, since(), TN_OFF, 0); }
        syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &ts);
        T->cpu = (unsigned)ts.sec * 1000u + (unsigned)(ts.nsec / 1000000);
        if (xrr_now_ms() - T->said >= SAY_MS || !on) { T->said = xrr_now_ms(); say(); }
        int fast = T->d[0].play || T->d[1].play || T->last_t - T->busy_t < BUSY_MS;
        pthread_mutex_unlock(&T->mx);
        if (on) usleep(fast ? FAST_US : SLOW_MS * 1000);
    }
    SET(g_alive, 0);
    return NULL;
}

/* ------------------------------------ Save ---------------------------------- */
struct file { int fd; unsigned bytes; const volatile int *halt; };      /* halt: given up as soon as it is 1 */
static int out(void *ctx, const void *p, size_t n)
{
    struct file *f = ctx;
    for (size_t at = 0; at < n;) {
        ssize_t k = write(f->fd, (const char *)p + at, n - at);
        if (k > 0) at += (size_t)k; else if (k == 0 || errno != EINTR) return -1;
    }
    f->bytes += (unsigned)n;
    if (f->halt && __atomic_load_n(f->halt, __ATOMIC_RELAXED)) { errno = ECANCELED; return -1; }
    if (f->bytes >> 17 == (f->bytes - (unsigned)n) >> 17) return 0;
    if (fdatasync(f->fd)) return -1;                   /* every 128 KB: the songs may be on this stick too, so it gets time for them */
    if (GET(T->plays)) usleep(50000);
    return 0;
}
static int is_free(int dir, const char *name)
{
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC), e = errno;
    if (fd >= 0) { close(fd); e = EEXIST; }
    errno = e;
    return e == ENOENT;
}
static int save_as(int dir, const char *fixed, const volatile int *halt)         /* fixed: that name, an older file of that name goes once this one is whole */
{
    char name[32], half[32]; int bad = 1, e = 0;
    struct file f = { -1, 0, halt };
    if (!GET(T)) return 0;
    pthread_mutex_lock(&T->mx);
    say();
    unsigned n = T->st.n, used = T->so.used;
    struct tc_head h = { T->session, since(), T->songs, T->lost, T->st.thinned + T->st.turns, T->ended, XRR_BUILD ", firmware 1.08" };
    int go = n && !T->st.floor;
    if (go) T->st.floor = n;
    pthread_mutex_unlock(&T->mx);
    if (!go) return 0;
    if (fixed) {
        snprintf(name, sizeof name, "%s.rrt", fixed); snprintf(half, sizeof half, "%s.tmp", fixed);
        unlinkat(dir, half, 0);                        /* the power went while it was written */
        f.fd = openat(dir, half, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644); e = errno;
    } else for (int i = 1; i <= 999 && f.fd < 0; i++) {
        snprintf(name, sizeof name, "session-%d.rrt", i); snprintf(half, sizeof half, "session-%d.tmp", i);
        if (!is_free(dir, name)) { if (errno == EIO || errno == ENODEV) { e = errno; break; } continue; }
        f.fd = openat(dir, half, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644); e = errno;
        if (f.fd < 0 && e != EEXIST) break;
    }
    if (f.fd >= 0) {
        bad = tc_file(out, &f, &T->st, n, &T->so, used, &h) || fsync(f.fd); e = errno;
        if (close(f.fd) && !bad) { bad = 1; e = errno; }
        if (!bad && renameat(dir, half, dir, name)) { bad = 1; e = errno; }      /* it has its name only when all of it is there */
        if (bad) unlinkat(dir, half, 0); else rrp_settle(dir, name);
    }
    pthread_mutex_lock(&T->mx);
    T->st.floor = 0;
    if (!bad) tc_note(&T->st, since(), TN_SAVED, 0);
    pthread_mutex_unlock(&T->mx);
    if (bad) xrr_log("TELEMETRY not saved: %s", strerror(e)); else xrr_log("TELEMETRY saved as %s, %u records, %u KB", name, n, f.bytes >> 10);
    errno = e;
    return bad ? -1 : 1;
}
int xrr_tele_save(int dir) { return save_as(dir, NULL, NULL); }
int xrr_tele_save_over(int dir, const char *name, const volatile int *halt) { return save_as(dir, name, halt); }

/* ----------------------------------- module --------------------------------- */
static int begin(void)                                 /* the memory; once */
{
    struct tele *t = mmap(NULL, sizeof *t, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (t == MAP_FAILED) { xrr_log("TELEMETRY no memory (%s)", strerror(errno)); return -1; }
    pthread_mutex_init(&t->mx, NULL);
    t->st.r = t->rec; t->st.cap = REC_BYTES / 8;
    t->so.b = t->songs_b; t->so.cap = SONG_BYTES;
    t->t0 = t->said = xrr_now_ms();
    int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (fd < 0 || read(fd, &t->session, 4) != 4) t->session = (unsigned)t->t0;
    if (fd >= 0) close(fd);
    SET(T, t);
    xrr_log("TELEMETRY records, %u KB set aside; Save in the MODS menu writes it to the stick", (unsigned)(sizeof *t >> 10));
    return 0;
}
static void start(void)
{
    pthread_t th; pthread_attr_t at;
    if (!T && begin()) { SET(g_want, 0); return; }
    if (T->st.n) {                                     /* on again: the decks are looked at as if they were new */
        pthread_mutex_lock(&T->mx);
        tc_note(&T->st, since(), TN_ON, 0); memset(T->d, 0, sizeof T->d); T->steps = 0;
        pthread_mutex_unlock(&T->mx);
    }
    SET(g_alive, 1);
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 64 * 1024);
    int rc = pthread_create(&th, &at, worker, NULL);
    pthread_attr_destroy(&at);
    if (rc) { SET(g_alive, 0); SET(g_want, 0); xrr_log("TELEMETRY no thread (%d)", rc); }
}
static int tele_init(void)
{
    if (!tele_known() || xrr_onkey_install()) return -1;
    SET(g_want, xrr_cfg_on("telemetry", 0));
    return 0;
}
static void tele_live(int on) { SET(g_want, on); if (!on) xrr_onkey_watch(NULL); }
static void tele_poll(void)
{
    int want = GET(g_want);
    if (!want && !T) return;                           /* off since power-on: this is all it does */
    int ended = T && GET(T->ended);
    if (want && !ended && !GET(g_alive)) start();
    xrr_onkey_watch(GET(g_want) && !ended ? on_key : NULL);
    if (want && T) {
        struct tele_pos p = { .ok = 1 };
        pthread_mutex_lock(&T->mx);
        unsigned n = T->st.n, act = T->keys + (T->d[0].nr << 20) + (T->d[1].nr << 26);
        if (GET(g_alive)) p.play[0] = T->d[0].play || T->d[1].play; else tele_pos(&p);      /* ended: nobody else looks at the decks any more */
        pthread_mutex_unlock(&T->mx);
        xrr_autosave_poll(xrr_now_ms(), !p.ok || p.play[0] || p.play[1], act, n);
    }
}
const xrr_module xrr_mod_telemetry = { .name = "telemetry", .init = tele_init, .poll = tele_poll, .dynamic = 1, .live = tele_live };
