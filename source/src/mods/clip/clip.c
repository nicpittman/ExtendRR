/* clip.c -- CLIPS module of ExtendRR: films from the stick as one more picture of VJ View.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings, followed live: vj_picture = clip shows one; vj_clip = <its name>, without a line the first by name; vj_clip_sound = off
 * (default) / on; vj_clip_beat = off (default) / on. The films are not part of ExtendRR: CLIPS/NAME.rrclip beside ExtendRR.txt, made with
 * tools/clip or in ExtendRR Studio. Which there are is looked up once, at power-on. None: nothing of this shows and nothing runs.
 *
 * A film is read whole, into memory, when VJ View is on and its picture is CLIP, and stays until VJ View goes. So the stick is free
 * again after a few seconds, and may go. It is read in pieces, in the processor's idle time, and waits while a deck needs the stick.
 *
 * Threads: ours reads, checks and frees (it ends when no film is wanted); CDJ View's draws (xrr_clip_picture); the sound thread adds
 * the sound (clip_voice.h); the poll thread follows the settings. What is freed is taken from the others first: see let_go.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../cdjview/cdjview.h"
#include "../decks/xd_read.h"
#include "../decks/xd_look.h"
#include "../../ask/savelog.h"
#include "clip_int.h"
#include <dirent.h>
#include <sys/mman.h>

#define MOST_FILMS 16
#define WAIT_MOST  400                        /* ms a piece waits for the decks at the most: then one is read all the same, 160 KB a second */
#define DECODES    12                         /* pictures made for one that shows, at most: a jump back in the film takes a few of them */
XRR_MAY_LACK(xd_file_open);       /* the extra decks' reader; the Studio is without it */
XRR_MAY_LACK(xrr_cdjview_guest_on);

static struct { char file[100], name[24]; } g_list[MOST_FILMS];        /* written once, at power-on, before anybody asks */
static int g_n; static char g_dir[340];
static int g_sound, g_beat;                   /* the two options; from several threads, so always by __atomic_ */

struct place {
    int want, done, st;                       /* index in the list, -1 none; st and why are about film `done` */
    const char *why;
    struct film *film; int users; uint32_t gen;            /* gen: another number for each film read */
    struct clip_voice v;
    int have, open; struct xd_file io;        /* the reading thread's own */
};
static struct place g_p[CLIP_PLACES] = { { .want = -1, .done = -1, .have = -1 }, { .want = -1, .done = -1, .have = -1 } };
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static int g_thread;                          /* g_mx: it runs */

/* ---- sound thread ---- */
static int waits(struct clip_voice *v) { return CV_GET(v->want) && CV_GET(v->ask) != v->seen; }
static void mix(float *lr, int n)
{
    int more = 0;
    for (int i = 0; i < CLIP_PLACES; i++) more |= cv_run(&g_p[i].v, lr, n);
    if (more) return;
    xrr_master_run(XRR_MASTER_CLIP, 0);                     /* silent: from the next block on this is not called */
    if (waits(&g_p[0].v) || waits(&g_p[1].v)) xrr_master_run(XRR_MASTER_CLIP, 1);      /* a start came between the two */
}
void clip_sounds(void) { xrr_master_run(XRR_MASTER_CLIP, 1); }
struct clip_voice *clip_voice(int i) { return &g_p[i].v; }
int clip_sound_way(void)
{
    static int is;
    if (!is) { is = !xrr_master_install() && !xrr_master_set_mix(XRR_MASTER_CLIP, mix) ? 1 : -1; if (is < 0) xrr_log("CLIP_SILENT no way into the sound: the films are shown without"); }
    return is > 0;
}

/* ---- who uses a film ---- */
struct film *clip_take(int i)
{
    __atomic_fetch_add(&g_p[i].users, 1, __ATOMIC_SEQ_CST);
    struct film *m = __atomic_load_n(&g_p[i].film, __ATOMIC_SEQ_CST);
    if (!m) clip_give(i);
    return m;
}
void clip_give(int i) { __atomic_fetch_sub(&g_p[i].users, 1, __ATOMIC_SEQ_CST); }
int clip_state(int i, const char **why)
{
    int want = __atomic_load_n(&g_p[i].want, __ATOMIC_SEQ_CST);
    *why = NULL;
    if (want < 0) return CLIP_NONE;
    if (__atomic_load_n(&g_p[i].done, __ATOMIC_SEQ_CST) != want) return CLIP_LOADING;
    *why = __atomic_load_n(&g_p[i].why, __ATOMIC_SEQ_CST);
    return __atomic_load_n(&g_p[i].st, __ATOMIC_SEQ_CST);
}

/* ---- the reading thread ---- */
static void say(struct place *p, int st, const char *why)
{
    __atomic_store_n(&p->st, st, __ATOMIC_SEQ_CST); __atomic_store_n(&p->why, why, __ATOMIC_SEQ_CST); __atomic_store_n(&p->done, p->have, __ATOMIC_SEQ_CST);
}
static void close_file(struct place *p) { if (p->open) xd_file_close(&p->io); p->open = 0; }
static void let_go(struct place *p)           /* first nobody new, then nobody at all, then the sound thread, then its memory */
{
    struct film *m = p->film;
    __atomic_store_n(&p->done, -1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&p->film, NULL, __ATOMIC_SEQ_CST);
    while (__atomic_load_n(&p->users, __ATOMIC_SEQ_CST)) usleep(2000);
    cv_let_go(&p->v);
    while (!cv_free(&p->v)) usleep(1000);
    free(m);
    close_file(p);
}
static void refuse(struct place *p, const char *why, const char *more)
{
    xrr_log("CLIP %s is not used: %s", g_list[p->have].file, more);
    close_file(p);
    say(p, CLIP_BAD, why);
}
static void begin(struct place *p)
{
    char path[460];
    snprintf(path, sizeof path, "%s/%s", g_dir, g_list[p->have].file);
    int rc = xd_file_open(&p->io, path);
    p->open = rc == XD_OK;
    if (rc == XD_W_MEMORY) refuse(p, "NO MEMORY FOR THE CLIP", "the player needs its memory itself");
    else if (rc == XD_W_TOO_BIG || (p->open && p->io.size > CLIP_MOST)) refuse(p, "THE CLIP IS TOO LARGE", "it has more than 24 MB");
    else if (rc != XD_OK) refuse(p, "THE CLIP CANNOT BE READ", "it is not there, or empty");
}
static int decks_need_it(void)
{
    struct xd_real r;
    for (int d = 0; d < 2; d++) { xd_real_deck(d, &r); if (r.needs) return 1; }
    return 0;
}
/* Rickroll shows the beginning only. The whole file is read, as that is how damage is seen; then the memory of the rest goes back */
static void beginning(const struct place *p, const struct clip_file *f)
{
#ifdef MADV_DONTNEED                                        /* the Studio has nobody to give it back to */
    uint32_t frames = CLIP_ROLL_MS / 100 * (CLIP_RATE / 10) + CLIP_RATE, n = clip_picture_at(f, frames) + 1;      /* a second more, for the picture that runs ahead */
    uint32_t sound = f->sound ? (uint32_t)(f->sound - f->p) : f->size, heard = frames < f->frames ? clip_sound_bytes(frames, f->ch) : f->size - sound;
    const uint32_t part[2][2] = { { clip_u32(f->at + 4 * n) & 0x7fffffff, sound }, { sound + heard, f->size } };
    for (int i = 0; i < 2; i++) {
        uint32_t a = (part[i][0] + 4095) & ~4095u, b = part[i][1] & ~4095u;
        if (b > a) madvise(p->io.p + a, b - a, MADV_DONTNEED);
    }
#else
    (void)p; (void)f;
#endif
}
static void piece(struct place *p)
{
    int rc = xd_file_piece(&p->io); const char *bad;
    if (rc == 1 || rc == -2) return;                        /* -2: the stick is slow. Nothing waits for us */
    if (rc) { refuse(p, "THE CLIP CANNOT BE READ", "the stick stopped in the middle of it"); return; }
    struct film *m = calloc(1, sizeof *m);
    if (!m) { refuse(p, "NO MEMORY FOR THE CLIP", "no memory for its pictures"); return; }
    if ((bad = clip_open(&m->f, p->io.p, p->io.size))) { free(m); refuse(p, "THIS CLIP IS DAMAGED", bad); return; }
    clip_dec_reset(&m->d);
    if (p == &g_p[CLIP_ROLL]) beginning(p, &m->f);
    xrr_log("CLIP %s: %u pictures, %u a second, %s, %u KB, read in %u ms", g_list[p->have].file, (unsigned)m->f.pictures, (unsigned)m->f.rate_x100 / 100,
            m->f.ch ? "with sound" : "silent", (unsigned)(m->f.size / 1024), (unsigned)p->io.read_ms);
    __atomic_fetch_add(&p->gen, 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&p->film, m, __ATOMIC_SEQ_CST);
    say(p, CLIP_READY, NULL);
}
static void *read_thread(void *arg)
{
    long since = 0;
    (void)arg;
    xrr_thread_tag("CLIP", "xrr-clip");
    xrr_thread_background("CLIP");
    xrr_thread_io_low();
    for (;;) {
        int idle = 1, busy = 0;
        for (int i = 0; i < CLIP_PLACES; i++) {
            struct place *p = &g_p[i];
            int want = __atomic_load_n(&p->want, __ATOMIC_SEQ_CST);
            if (p->have != want) { let_go(p); p->have = want; if (want >= 0) begin(p); since = xrr_now_ms(); }
            if (p->have >= 0) idle = 0;
            if (!p->open || p->film) continue;
            busy = 1;
            if (decks_need_it() && xrr_now_ms() - since < WAIT_MOST) continue;
            piece(p); since = xrr_now_ms();
        }
        if (idle) {
            pthread_mutex_lock(&g_mx);
            for (int i = 0; i < CLIP_PLACES; i++) if (__atomic_load_n(&g_p[i].want, __ATOMIC_SEQ_CST) >= 0) idle = 0;
            if (idle) __atomic_store_n(&g_thread, 0, __ATOMIC_SEQ_CST);
            pthread_mutex_unlock(&g_mx);
            if (idle) return NULL;
        }
        usleep(busy ? 8000 : 60000);
    }
}
void clip_want(int i, int film)
{
    pthread_t th; pthread_attr_t at;
    pthread_mutex_lock(&g_mx);
    __atomic_store_n(&g_p[i].want, film < g_n ? film : -1, __ATOMIC_SEQ_CST);
    if (film >= 0 && !g_thread) {
        pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        int runs = !pthread_create(&th, &at, read_thread, NULL);      /* it cannot end before g_mx is free */
        __atomic_store_n(&g_thread, runs, __ATOMIC_SEQ_CST);
        pthread_attr_destroy(&at);
        if (!runs) { __atomic_store_n(&g_p[i].want, -1, __ATOMIC_SEQ_CST); xrr_log("CLIP no thread to read it"); }
    }
    pthread_mutex_unlock(&g_mx);
}

/* ---- the picture, CDJ View's thread ---- */
static struct clip_show g_show; static uint32_t g_show_gen; static int g_held;
const uint32_t *clip_pixels(struct film *m, uint32_t frame)
{
    uint32_t n = clip_picture_at(&m->f, frame);
    for (int i = 0, k; i < DECODES && (k = clip_next(&m->d, &m->f, n)) >= 0; i++)
        if (clip_decode(&m->d, &m->f, (uint32_t)k) && !m->broken++) xrr_log("CLIP picture %d is broken, the one before stays", k);
    return m->d.pic[m->d.cur];
}
const uint32_t *xrr_clip_picture(const struct cdjv_state *s, long now, const char **says)
{
    const char *why; int st = clip_state(CLIP_VIEW, &why), start;
    struct film *m = st == CLIP_READY ? clip_take(CLIP_VIEW) : NULL;
    *says = m ? NULL : st == CLIP_BAD ? why : "LOADING";
    if (!m) return NULL;
    g_held = 1;
    uint32_t gen = __atomic_load_n(&g_p[CLIP_VIEW].gen, __ATOMIC_SEQ_CST);
    if (gen != g_show_gen) { memset(&g_show, 0, sizeof g_show); g_show_gen = gen; }
    int beat = __atomic_load_n(&g_beat, __ATOMIC_RELAXED), loud = __atomic_load_n(&g_sound, __ATOMIC_RELAXED) && !clip_roll_runs();
    uint32_t at = clip_show_now(&g_show, &m->f, &g_p[CLIP_VIEW].v, loud, beat ? s : NULL, now, &start);
    if (start) clip_sounds();
    return clip_pixels(m, at);
}
void xrr_clip_drawn(void) { if (g_held) clip_give(CLIP_VIEW); g_held = 0; }
void xrr_clip_quiet(void) { if (g_show.sounds) cv_stop(&g_p[CLIP_VIEW].v); g_show.sounds = 0; }

/* ---- the settings, poll thread ---- */
int xrr_clip_count(void) { return g_n; }
const char *xrr_clip_name(int i) { return i >= 0 && i < g_n ? g_list[i].name : ""; }
int xrr_clip_now(void)
{
    char v[24];
    if (xrr_cfg("vj_clip", v, sizeof v)) for (int i = 0; i < g_n; i++) if (!strcmp(v, g_list[i].name)) return i;
    return 0;
}
int xrr_clip_choose(int i) { return i >= 0 && i < g_n ? xrr_cfg_set("vj_clip", g_list[i].name) : -1; }
static void clip_poll(void)
{
    char v[16];
    if (!g_n) return;
    int shows = xrr_mods_on() && xrr_cdjview_guest_on && xrr_cdjview_guest_on(), clip = xrr_cfg("vj_picture", v, sizeof v) && !strcmp(v, "clip");
    int loud = shows && clip && xrr_cfg_on("vj_clip_sound", 0) && clip_sound_way();
    __atomic_store_n(&g_sound, loud, __ATOMIC_RELAXED);
    __atomic_store_n(&g_beat, xrr_cfg_on("vj_clip_beat", 0), __ATOMIC_RELAXED);
    int is = __atomic_load_n(&g_p[CLIP_VIEW].want, __ATOMIC_SEQ_CST), to = !shows ? -1 : clip ? xrr_clip_now() : is;       /* the knob only passes by: it stays */
    if (to != is) clip_want(CLIP_VIEW, to);
    clip_roll_poll();
}

/* ---- power-on ---- */
static void add(const char *file)
{
    char name[24]; int n = 0, at = g_n; size_t l = strlen(file);
    if (file[0] == '.' || l < 8 || l >= sizeof g_list[0].file || strcasecmp(file + l - 7, ".rrclip")) return;      /* "._name": what a Mac leaves */
    for (; n < 23 && file[n] && (size_t)n < l - 7; n++) {
        char c = file[n];
        name[n] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '.' ? c : '_';
    }
    while (n > 0 && name[n - 1] == ' ') n--;
    name[n] = 0;
    if (!n || g_n == MOST_FILMS) return;
    for (int i = 0; i < g_n; i++) if (!strcmp(g_list[i].name, name)) { xrr_log("CLIP %s is left out: %s has the same first 23 letters", file, g_list[i].file); return; }
    while (at > 0 && strcmp(g_list[at - 1].name, name) > 0) { g_list[at] = g_list[at - 1]; at--; }
    snprintf(g_list[at].file, sizeof g_list[at].file, "%s", file); snprintf(g_list[at].name, sizeof g_list[at].name, "%s", name);
    g_n++;
}
static int clip_init(void)
{
    char b[1], stick[320];
    if (!xd_file_open || !xrr_cdjview_guest_on || savelog_read("ExtendRR.txt", b, 1, stick, sizeof stick) < 0) return 0;
    snprintf(g_dir, sizeof g_dir, "%s/CLIPS", stick);
    DIR *d = opendir(g_dir);
    for (struct dirent *e; d && (e = readdir(d));) add(e->d_name);
    if (d) closedir(d);
    if (!g_n) return 0;
    xrr_log("CLIP %d in %s, the first is %s", g_n, g_dir, g_list[0].file);
    clip_roll_begin();
    return 0;
}
const xrr_module xrr_mod_clips = { .name = "clips", .init = clip_init, .poll = clip_poll, .dynamic = 1 };
