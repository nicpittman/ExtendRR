/* host_preflight_test.c -- ExtendRR: Set Preflight (src/mods/preflight) with a made-up library that has every fault in it, one a
 * song, and one without any. Then the thread: it waits for the player, stops at once, survives a stick that hangs, that gives read
 * errors or is pulled out, and never opens anything for writing. Also as a race check.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define HOST_U32
#include "host.h"
#include "preflight_files.h"
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/setlist/setlist.h"
#undef XRR_LOG

/* ---- the player as numbers, and a stick that can be nasty ---- */
static char t_dir[200];
static int t_state[2] = { 1, 1 }, t_kind[2], t_playing[2], t_rc, t_rec, t_flac = 1, t_writes, t_reads, t_stuck, t_eio, t_slow;
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *a) { (void)a; }
int xrr_thread_io_low(void) { return 0; }
int xrr_module_switch(const char *n, int *on) { *on = __atomic_load_n(&t_flac, __ATOMIC_ACQUIRE); return strcmp(n, "flac") ? -2 : 1; }
#include "../src/ask/dc_line.h"
static int t_decks = 2; static struct xdeck t_xdk;                /* deck 3: ../src/ask/dc_line.h */
int xrr_decks(void) { return __atomic_load_n(&t_decks, __ATOMIC_ACQUIRE); }
int xrr_xdeck(int d, struct xdeck *o) { if (d != 2 || xrr_decks() < 3) return 0; memset(o, 0, sizeof *o); o->loaded = 1; o->reads = __atomic_load_n(&t_xdk.reads, __ATOMIC_ACQUIRE); return 1; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = (uint32_t)__atomic_load_n(&t_state[d], __ATOMIC_ACQUIRE); *kind = __atomic_load_n(&t_kind[d], __ATOMIC_ACQUIRE); *id = 1; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)seen; o->playing = __atomic_load_n(&t_playing[d], __ATOMIC_ACQUIRE); return __atomic_load_n(&t_rc, __ATOMIC_ACQUIRE); }
int xrr_set_clock(uint32_t *a, uint32_t *b, uint32_t *c) { *a = *b = *c = 0; return __atomic_load_n(&t_rec, __ATOMIC_ACQUIRE) ? XRR_SET_REC : 0; }
int rrp_file_stat(const char *path, struct rrp_fst *o)
{
    struct stat s;
    if (stat(path, &s)) return -1;
    if (!S_ISREG(s.st_mode)) { errno = 0; return -1; }
    o->dev = (uint64_t)s.st_dev; o->ino = s.st_ino; o->size = s.st_size; o->mtime = 1; return 0;
}
static ssize_t t_pread(int fd, void *b, size_t n, off_t at)
{
    __atomic_add_fetch(&t_reads, 1, __ATOMIC_ACQ_REL);
    for (int i = 0; i < 30000 && __atomic_load_n(&t_stuck, __ATOMIC_ACQUIRE); i++) usleep(1000);      /* never for ever */
    if (__atomic_load_n(&t_eio, __ATOMIC_ACQUIRE)) { errno = EIO; return -1; }
    return pread(fd, b, n, at);
}
static long t_us;                                /* the clock of the speed test: 64 KB take t_slow microseconds */
static long t_clock(void) { return t_us += __atomic_load_n(&t_slow, __ATOMIC_ACQUIRE) / 2; }
static int t_open(const char *p, int flags)
{
    if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC | O_APPEND)) || !(flags & O_NOFOLLOW) || !(flags & O_NONBLOCK)) __atomic_add_fetch(&t_writes, 1, __ATOMIC_ACQ_REL);
    return open(p, flags & (O_ACCMODE | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
}
#ifndef __linux__
#define POSIX_FADV_DONTNEED 0
static int posix_fadvise(int fd, off_t a, off_t n, int w) { (void)fd; (void)a; (void)n; (void)w; return 0; }
#endif
#define REST_US 0
#define CALM_MS 60
#define SILENT_MS 100
#define DEAD_MS 400
#define PRE_CLOCK_US t_clock
static int t_files;                              /* open now */
static int t_open2(const char *p, int flags) { int fd = t_open(p, flags); if (fd >= 0) __atomic_add_fetch(&t_files, 1, __ATOMIC_ACQ_REL); return fd; }
static int t_close(int fd) { __atomic_sub_fetch(&t_files, 1, __ATOMIC_ACQ_REL); return close(fd); }
#define pread t_pread
#define open t_open2
#define close t_close
#include "../src/mods/preflight/pre_run.c"
#undef close
static int threads_(void) { pthread_mutex_lock(&g_mx); int n = g_threads; pthread_mutex_unlock(&g_mx); return n; }      /* as the mod reads it */
#undef pread
#undef open
#undef THREADS
#include "../src/mods/preflight/pre_rules.c"
#define be32 anlz_be32
#define be16 anlz_be16
#include "../src/mods/preflight/pre_anlz.c"
#undef be32
#undef be16
#undef CUES
#include "../src/mods/preflight/pre_audio.c"
#include "../src/mods/preflight/pre_text.c"
#undef SMALL
#undef LEVEL
#include "../src/mods/preflight/pre_page.c"
volatile unsigned g_lib_gen; static int t_on = 1, t_browse = 1, t_said; static char *t_saved;
int xrr_cfg_on(const char *k, int def) { return strcmp(k, "preflight") ? def : t_on; }
int xrr_cfg_set(const char *k, const char *v) { if (strcmp(k, "preflight")) return -1; t_on = !strcmp(v, "on"); return 0; }
int xrr_mods_on(void) { return 1; }
static xrr_onkey_fn t_key; int xrr_onkey_install(void) { return 0; } void xrr_onkey_subscribe(xrr_onkey_fn fn) { t_key = fn; }
int xrr_browse_running(void) { return t_browse; }
int savelog_put(const char *name, const char *text) { if (t_said == 9) return -1; free(t_saved); t_saved = strdup(text); return strcmp(name, "preflight"); }
const char *savelog_put_said(int *st) { *st = t_said; return t_said == 1 ? "preflight-1.txt" : ""; }

/* ---- the made-up library ---- */
pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER;
static struct lib L; static int t_in = 1;
static struct trk T_[6000]; static char P_[1 << 20]; static uint32_t title_[6000], list_[6000]; static struct pls pl_[4];
const struct lib *brw_lib_of(int kind) { return t_in && kind == 2 ? &L : NULL; }
int brw_lib_find(const struct lib *l, uint32_t id) { for (uint32_t i = 0; i < l->n; i++) if (l->t[i].id == id) return (int)i; return -1; }

static const char *in(const char *name) { static char p[4][400]; static int k; k = (k + 1) % 4; snprintf(p[k], sizeof p[k], "%s%s", t_dir, name); return p[k]; }
static void put(const char *name, size_t n) { FILE *f = fopen(in(name), "wb"); if (n) fwrite(B, 1, n, f); fclose(f); }
static uint32_t str(const char *s) { uint32_t at = (uint32_t)L.used; strcpy(P_ + L.used, s); L.used += strlen(s) + 1; return at; }
static int g_want[100]; static const char *g_name[100];      /* the rule each song has to break, PR_N = none */
/* The bytes at hand become the song's file, dat what rekordbox wrote about it */
static struct trk *song(const char *title, const char *file, int secs, int bpm, int want)
{
    char p[100]; struct trk *t = &T_[L.n]; static const struct mk_cue C[2] = { { 1000, 0, 0 }, { 3000, 5000, 1 } };
    if (file) { snprintf(p, sizeof p, "/Contents/%s", file); put(p, bn); } else p[0] = 0;
    *t = (struct trk){ .id = 100 + L.n * 3, .path = str(p), .title = str(title), .artist = str("Nobody"), .key = str("8A"), .keyn = 1, .secs = (uint16_t)secs, .bpm_x100 = (uint32_t)bpm };
    snprintf(p, sizeof p, "/PIONEER/USBANLZ/%u.DAT", t->id); t->anlz = str(p);
    mk_dat(secs * 2, 12800, C, 2); put(p, bn);
    g_name[L.n] = title; g_want[L.n] = want; title_[L.n] = L.n; L.n++;
    return t;
}
static void library(void)
{
    struct trk *t; char p[100];
    L.t = T_; L.pool = P_; L.by_title = title_; L.pl = pl_; L.pl_trk = list_; L.kind = 2; str("");
    snprintf(L.dir, sizeof L.dir, "%s", t_dir); snprintf(L.file, sizeof L.file, "%s/PIONEER/rekordbox/export.pdb", t_dir); bn = 0; b_pad(100); put("/PIONEER/rekordbox/export.pdb", bn);
    /* without a fault: each kind this player plays */
    mk_wav(1, 44100, 16, 10); song("Clean wav", "a.wav", 10, 12800, PR_N); mk_wav(1, 48000, 24, 6); song("Clean wav 24", "b.wav", 6, 12800, PR_N);
    mk_aiff(44100, 16, 6, NULL); song("Clean aiff", "c.aif", 6, 12800, PR_N); mk_aiff(48000, 16, 6, "sowt"); song("Clean aifc", "d.aif", 6, 12800, PR_N);
    mk_mp3(1148, 14, 0, 5000, 0); song("Clean mp3", "e.mp3", 30, 12800, PR_N); mk_mp3(1148, 11, 1, 0, 1); song("Clean mp3 vbr", "f.mp3", 30, 12800, PR_N);
    mk_adts(700, 4); song("Clean aac", "g.aac", 16, 12800, PR_N); mk_m4a("mp4a", 20, 1, 1); song("Clean m4a", "h.m4a", 20, 12800, PR_N); mk_m4a("mp4a", 20, 0, 1); song("Clean m4a 2", "i.m4a", 20, 12800, PR_N);
    mk_flac(700); song("Clean flac", "j.flac", 65, 12800, PR_N);
    /* one fault each */
    song("Missing", NULL, 10, 12800, PR_MISSING); t = song("Not there", "gone.mp3", 10, 12800, PR_MISSING); (void)t; unlink(in("/Contents/gone.mp3"));
    mkdir(in("/Contents/folder.mp3"), 0755); bn = 0; t = song("A folder", "x.mp3", 10, 12800, PR_NOT_OPENED); t->path = str("/Contents/folder.mp3");
    t = song("Out of the stick", "x.mp3", 10, 12800, PR_NOT_OPENED); t->path = str("/Contents/../../etc/passwd");
    bn = 0; song("Empty", "k.mp3", 10, 12800, PR_EMPTY); bn = 0; b_pad(5); song("Five bytes", "l.mp3", 10, 12800, PR_DAMAGED);
    bn = 0; b_pad(300000); song("Other bytes", "m.mp3", 10, 12800, PR_DAMAGED); memset(B, 0, 300000); bn = 300000; song("Zeros", "n.mp3", 10, 12800, PR_DAMAGED);
    mk_mp3(1148, 14, 1, 0, 0); memset(B + bn / 2 - 20000, 0, 60000); song("A hole", "o.mp3", 30, 12800, PR_DAMAGED);
    mk_flac(700); memset(B + bn / 2 - 1000, 0, 90000); song("A hole in flac", "p.flac", 65, 12800, PR_DAMAGED);
    mk_m4a("mp4a", 20, 1, 0); song("No contents", "q.m4a", 20, 12800, PR_DAMAGED);
    mk_wav(1, 44100, 16, 10); bn = bn * 6 / 10; song("Cut wav", "r.wav", 10, 12800, PR_CUT); mk_aiff(44100, 16, 8, NULL); bn /= 2; song("Cut aiff", "s.aif", 8, 12800, PR_CUT);
    mk_mp3(1148, 14, 1, 0, 0); bn /= 2; song("Cut mp3", "t.mp3", 30, 12800, PR_CUT); mk_mp3(1148, 14, 0, 0, 0); bn /= 2; song("Cut mp3, no head", "u.mp3", 30, 12800, PR_CUT);
    mk_m4a("mp4a", 20, 1, 1); bn /= 2; song("Cut m4a", "v.m4a", 20, 12800, PR_CUT); mk_m4a("mp4a", 20, 0, 1); bn /= 2; song("Cut m4a 2", "w.m4a", 20, 12800, PR_CUT);
    mk_flac(700); bn /= 2; song("Cut flac", "y.flac", 65, 12800, PR_CUT);
    mk_wav(3, 44100, 32, 4); song("Float", "za.wav", 4, 12800, PR_KIND); mk_wav(1, 96000, 24, 4); song("96", "zb.wav", 4, 12800, PR_KIND); mk_aiff(44100, 16, 4, "ima4"); song("Packed", "zc.aif", 4, 12800, PR_KIND);
    mk_m4a("alac", 5, 0, 1); song("Alac", "zd.m4a", 5, 12800, PR_KIND); mk_m4a("drms", 5, 1, 1); song("Protected", "ze.m4a", 5, 12800, PR_KIND);
    bn = 0; b_raw("OggS", 4); b_pad(9000); song("Ogg", "zf.ogg", 5, 12800, PR_KIND); bn = 0; b_raw("\x30\x26\xb2\x75", 4); b_pad(9000); song("Wma", "zg.wma", 5, 12800, PR_KIND);
    bn = 0; for (int i = 0; i < 900; i++) mp3_frame(9, 0, 0); song("11 kHz", "zh.mp3", 20, 12800, PR_KIND);
#define GOOD(name, file, bpm, want) (mk_wav(1, 44100, 16, 10), song(name, file, 10, bpm, want))
    GOOD("Not analysed", "aa.wav", 12800, PR_NOT_ANALYSED)->anlz = 0; t = GOOD("Analysis gone", "ab.wav", 12800, PR_NOT_ANALYSED); unlink(in(P_ + t->anlz));
    t = GOOD("Analysis cut", "ac.wav", 12800, PR_ANLZ_BAD); { struct mk_cue c = { 1, 0, 1 }; mk_dat(20, 12800, &c, 1); put(P_ + t->anlz, bn - 30); }
    t = GOOD("No grid", "ad.wav", 0, PR_NO_GRID); mk_dat(0, 1, NULL, 0); put(P_ + t->anlz, bn);
    GOOD("No bpm", "ae.wav", 0, PR_BPM); GOOD("Too fast", "af.wav", 31000, PR_BPM); GOOD("Half", "ag.wav", 6400, PR_BPM);
    t = GOOD("Cue behind", "ah.wav", 12800, PR_CUE_END); { struct mk_cue c[2] = { { 1000, 0, 1 }, { 14000, 0, 3 } }; mk_dat(20, 12800, c, 2); put(P_ + t->anlz, bn); }
    t = GOOD("New cue behind", "ai.wav", 12800, PR_CUE_END); { struct mk_cue c = { 400000, 0, 8 }; mk_ext(&c, 1); snprintf(p, sizeof p, "/PIONEER/USBANLZ/%u.EXT", t->id); put(p, bn); }
    t = GOOD("Loop past", "aj.wav", 12800, PR_LOOP_END); { struct mk_cue c = { 9000, 13000, 0 }; mk_dat(20, 12800, &c, 1); put(P_ + t->anlz, bn); }
    GOOD("No key", "ak.wav", 12800, PR_NO_KEY)->key = 0;
    t = GOOD("CLEAN wav", "al.wav", 12800, PR_TWICE); t->secs = 11;
    t = GOOD("Clean wav", "am.wav", 12800, PR_N); t->secs = 200; (void)t; /* same title, but another version */
    t = GOOD("Accent", "an.wav", 12800, PR_N); rename(in("/Contents/an.wav"), in("/Contents/caf? an.wav")); t->path = str("/Contents/caf\xc3\xa9 an.wav");
    /* playlists: the ten clean ones; two that are the same */
    for (int i = 0; i < 10; i++) list_[i] = (uint32_t)i;
    list_[10] = 0; list_[11] = 1; list_[12] = 0;
    pl_[0] = (struct pls){ .id = 7, .name = str("Clean set"), .cnt = 10 }; pl_[1] = (struct pls){ .id = 8, .name = str("One twice"), .first = 10, .cnt = 3 };
    pl_[2] = (struct pls){ .id = 9, .name = str("A folder"), .folder = 1 }; pl_[3] = (struct pls){ .id = 11, .name = str("Nothing"), .first = 13 }; L.np = 4;
}

static struct pre_state S_;
static int wait_(int st, int ms) { for (; ms > 0; ms -= 2) { if (pre_look(&S_) && S_.st == st) return 1; usleep(2000); } return 0; }
static int run_(uint32_t list) { return pre_start(2, list, list == PRE_STICK ? "" : "a list") ? 0 : wait_(PS_DONE, 20000); }
static const struct pre_hit *of(const char *title, int rule) { static struct pre_hit h; for (int i = 0; pre_hit(i, &h); i++) if (h.rule == rule && !strcmp(h.title, title)) return &h; return NULL; }
#define SET(v, to) __atomic_store_n(&(v), to, __ATOMIC_RELEASE)
#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)

/* a file in memory, and how often it was asked */
struct mem { const uint8_t *p; size_t n; int blocks; };
static int mem_block(void *u, int64_t at, uint8_t *b, int n) { struct mem *m = u; m->blocks++; if (at < 0 || at + n > (int64_t)m->n) return -1; memcpy(b, m->p + at, (size_t)n); return 0; }
static int most_blocks;
static void both(const uint8_t *p, size_t n)     /* as a song and as an analysis */
{
    static struct pre_src src; struct mem m = { p, n, 0 }; struct pre_sound s; struct pre_marks k = { 0 };
    uint8_t *own = malloc(n ? n : 1); memcpy(own, p, n); m.p = own;      /* its own piece of memory: the checker sees a byte too far */
    pre_src_new(&src, (int64_t)n, mem_block, &m); pre_audio(&src, 100, 1, &s);
    if (src.bad || s.rule < 0 || s.rule > PR_N || strlen(s.why) >= sizeof s.why) { fails++; printf("FAIL Z: asked for bytes that are not there\n"); }
    pre_src_new(&src, (int64_t)n, mem_block, &m); pre_anlz(&src, &k); if (src.bad) { fails++; printf("FAIL Z: the same, analysis\n"); }
    if (m.blocks > most_blocks) most_blocks = m.blocks;
    free(own);
}

/* ---- the page ---- */
static uint16_t PX[800 * 480];
static int look_(int big, const char *file)      /* draws it: how much ink, -1 = some of it is outside the page's ground */
{
    page_pen p = { .px = PX, .stride = 800, .x = 12, .y = big ? 70 : 60, .w = big ? 776 : 376, .h = big ? 336 : 252 }; int ink = 0, out = 0;
    memset(PX, 0, sizeof PX); xrr_pre_page.draw(&p);
    for (int i = 0; i < 800 * 480; i++) if (PX[i]) { ink++; int x = i % 800, y = i / 800; if (x < p.x - 6 || x >= p.x + p.w + 6 || y < p.y || y >= p.y + p.h) out = 1; }
    if (file && getenv("PRE_PICTURES")) {
        char n[300]; snprintf(n, sizeof n, "%s/%s-%d.ppm", getenv("PRE_PICTURES"), file, big); FILE *f = fopen(n, "wb"); fprintf(f, "P6\n%d %d\n255\n", p.w + 24, p.h + 20);
        for (int y = p.y - 10; y < p.y + p.h + 10; y++) for (int x = p.x - 12; x < p.x + p.w + 12; x++) { uint16_t c = PX[y * 800 + x]; uint8_t o[3] = { (uint8_t)(c >> 11 << 3), (uint8_t)((c >> 5 & 63) << 2), (uint8_t)(c << 3) }; fwrite(o, 1, 3, f); }
        fclose(f);
    }
    return out ? -1 : ink;
}
static int both_(const char *file) { int a = look_(0, file), b = look_(1, file); return a > 200 && b > 200; }
static int walk(const char *row) { xrr_pre_page.turn(-1, 1); xrr_pre_page.turn(-1, 1); xrr_pre_page.turn(-1, 1); xrr_pre_page.turn(-1, 1); for (int i = 0; i < 100; i++) { if (!strcmp(xrr_pre_page.row(), row)) return 1; if (!xrr_pre_page.turn(1, 0)) return 0; } return 0; }
static int ends(void) { for (int i = 0; i < 5000 && P.view == RUNS; i++) { xrr_pre_page.tick(xrr_now_ms()); usleep(1000); } return P.view == RESULT; }
static int says(const char *a, const char *b, const char *c) { const char *w[3]; xrr_pre_page.keys(w); return (a ? w[0] && !strcmp(w[0], a) : !w[0]) && (b ? w[1] && !strcmp(w[1], b) : !w[1]) && !strcmp(w[2], c); }
static void page_test(void)
{
    const menu_page *p = &xrr_pre_page;
    p->open(); CHECK(P.view == CHOOSE && !strcmp(p->row(), "USB 1, the whole stick") && P.n == 3 && says("choose", "check", "back") && both_("choose"), "G1 the stick and its playlists, without folders and empty ones");
    CHECK(walk("Clean set") && !threads_(), "G2 a playlist; until PUSH nothing runs");
    SET(t_state[0], 7); p->push(); usleep(20000); p->tick(xrr_now_ms()); CHECK(P.view == RUNS && says(NULL, NULL, "stop the check") && both_("waits") && Q.wait == PWAIT_LOAD, "G3 it runs, and says that it waits for a deck");
    p->close(); p->open(); CHECK(P.view == RUNS, "G4 the menu closed and opened again: it still runs"); SET(t_state[0], 1);
    CHECK(ends() && Q.word == PW_READY && !strcmp(p->row(), "Save as text") && says("choose", "save", "choose a list") && both_("ready") && !p->turn(1, 0), "G5 READY, and nothing to look at");
    p->back(); CHECK(P.view == CHOOSE && walk("The last result") && says("choose", "open", "back"), "G6 BACK: the first list, the result is still there"); p->push(); CHECK(P.view == RESULT, "G7 and opens again");
    p->back(); walk("USB 1, the whole stick"); p->push(); CHECK(P.view == RUNS && ends() && Q.word == PW_DO_NOT && Q.hits > 30 && both_("result"), "G8 the whole stick: DO NOT USE");
    CHECK(p->turn(1, 0) && !strcmp(p->row(), ": many") && walk("Cut wav: cut") && says("choose", "open", "choose a list") && both_("list"), "G9 the songs");
    p->push(); CHECK(P.view == SONG && says("next song", NULL, "results") && both_("song") && p->turn(1, 0) && !strcmp(p->row(), "Cut aiff: cut"), "G10 PUSH: what to do about it; TURN: the next one");
    { int all = 1; for (P.at = 1; P.at <= Q.hits; P.at++) all &= both_(NULL); CHECK(all, "G11 every one of them stays inside the page, in both sizes"); P.at = 3; }
    p->back(); CHECK(P.view == RESULT && P.at == 3, "G12 BACK: the list, where it was");
    p->close(); p->open(); CHECK(P.view == RESULT, "G13 closed and opened: the result"); walk("Save as text"); t_said = 0; p->push(); CHECK(P.saving && !strcmp(P.said, "Saving") && t_saved && strstr(t_saved, "DO NOT USE"), "G14 saved only on PUSH");
    t_said = 1; p->tick(xrr_now_ms()); CHECK(!strcmp(P.said, "Saved: ExtendRR_LOG/preflight-1.txt") && both_("saved"), "G15 where to"); t_said = 9; p->push(); CHECK(strstr(P.said, "Wait: ") != NULL, "G16 not twice at a time"); t_said = -1; P.saving = 1; p->tick(xrr_now_ms()); CHECK(strstr(P.said, "no stick with ExtendRR.txt") != NULL, "G17 no stick for it");
    { long now = xrr_now_ms(); P.key = now; P.alive = 0; int a = p->tick(now), b = p->tick(now + 1000), c = p->tick(now + 6000), d = p->tick(now + KEEP_MS + 6000); CHECK(a && !b && c && !d, "G18 the menu stays open for three minutes, then it may close"); }
    p->back(); walk("One twice"); SET(t_playing[0], 1); SET(t_kind[0], 2); SET(t_state[0], 18); p->push(); long t = xrr_now_ms(); p->back(); CHECK(P.view == CHOOSE && xrr_now_ms() - t < 50 && strcmp(p->row(), "The last result") && P.line[0].what != L_LAST, "G19 BACK while it runs: stopped at once, no result");
    SET(t_state[0], 1); SET(t_playing[0], 0); CHECK(!p->back(), "G20 BACK from the first list goes to the menu");
    SET(t_state[0], 7); walk("Clean set"); p->push(); xrr_mod_preflight.live(0); p->tick(xrr_now_ms()); CHECK(P.view == CHOOSE && P.line[0].what != L_LAST, "G26 All mods off while it runs: stopped"); SET(t_state[0], 1); for (int i = 0; i < 500 && threads_(); i++) usleep(1000); CHECK(!threads_(), "G27 and its thread has ended");
    t_in = 0; g_lib_gen++; p->tick(xrr_now_ms()); CHECK(!P.n && !p->push() && says("choose", NULL, "back") && both_("nothing"), "G21 no stick"); t_browse = 0; CHECK(both_(NULL), "G22 the library is switched off"); t_browse = 1; t_in = 1; g_lib_gen++; p->tick(xrr_now_ms()); CHECK(P.n == 3, "G23 it came");
    p->close(); t_on = 0; p->open(); CHECK(!strcmp(p->row(), "off") && says(NULL, "switch on", "back") && both_("PUSH: switch on") && !p->turn(1, 0) && !p->back() && !threads_(), "G24 as delivered it is off: the page says what it is and that PUSH switches it on");
    CHECK(p->push() && t_on && !strcmp(p->row(), "USB 1, the whole stick") && !threads_(), "G25 PUSH: on, and nothing has started yet"); p->close();
    { int fits = 1; for (int i = 0; i < PR_N; i++) { char t[200]; snprintf(t, sizeof t, "%s. %s", pre_rules[i].what, pre_rules[i].todo); if (ui_text_w(&UI_S, t) > 376 - 18 - UI_SCROLL - 5) { fits = 0; printf("     too long: %s\n", t); } } CHECK(fits, "G28 what is wrong and what to do: one line of the small menu, for every rule"); }
}

int main(void)
{
    char tmp[] = "/tmp/rrpre.XXXXXX", b[80]; struct pre_hit h;
    if (!mkdtemp(tmp)) return 2;
    snprintf(t_dir, sizeof t_dir, "%s", tmp);
    mkdir(in("/Contents"), 0755); mkdir(in("/PIONEER"), 0755); mkdir(in("/PIONEER/rekordbox"), 0755); mkdir(in("/PIONEER/USBANLZ"), 0755);
    library();
    SET(t_slow, 5000);                           /* 64 KB in 2.5 ms: 25 MB/s */

    /* the table */
    int texts = 1, ends = 1; for (int i = 0; i < PR_N; i++) { const pre_rule *r = &pre_rules[i]; if (!r->name || !r->what || !r->help || strlen(r->what) > 40 || strlen(r->help) > 100) texts = 0; if (r->help && (strchr(r->help, '\n') || strstr(r->help, "\xe2"))) ends = 0; }
    CHECK(texts && ends, "R1 every rule has its words, short ones, without dashes");
    { uint32_t by[PR_N] = { 0 }; int ok = pre_verdict(by) == PW_READY; by[PR_NO_KEY] = 900; ok &= pre_verdict(by) == PW_READY; by[PR_NO_GRID] = 1; ok &= pre_verdict(by) == PW_WARNINGS; by[PR_CUT] = 1; ok &= pre_verdict(by) == PW_WARNINGS; by[PR_VERY_SLOW] = 1; CHECK(ok && pre_verdict(by) == PW_DO_NOT, "R2 notes: READY. One warning or one dead song: WARNINGS. The stick itself: DO NOT USE"); }
    CHECK(!pre_many(0, 0) && !pre_many(1, 20) && !pre_many(2, 5) && pre_many(3, 30) && !pre_many(3, 31) && pre_many(1, 1) && pre_many(300, 3000), "R3 one in ten, and at least three, or all of them");
    CHECK(pre_speed(0, 9000) == PR_N && pre_speed(9, 0) == PR_VERY_SLOW && pre_speed(29, 0) == PR_SLOW && pre_speed(30, 700) == PR_N && pre_speed(200, 701) == PR_PAUSES, "R4 speeds");
    CHECK(!pre_bpm(12800, 12800, 12800, b, 80) && !pre_bpm(12850, 12700, 12700, b, 80) && !pre_bpm(17400, 0, 0, b, 80) && !pre_bpm(12000, 9000, 14000, b, 80) && pre_bpm(8700, 17400, 17400, b, 80) && !strcmp(b, "The list says 87.00, the grid 174.00") && !pre_bpm(0, 0, 0, b, 80), "R5 BPM");

    /* the stick with everything on it */
    CHECK(run_(PRE_STICK) && S_.looked == L.n && S_.n == L.n, "S1 it looks at every song");
    int wrong = 0, seen[PR_N] = { 0 };
    for (uint32_t i = 0; i < L.n; i++) {
        const struct pre_hit *x = g_want[i] == PR_N ? NULL : of(g_name[i], g_want[i]); int others = 0;
        for (int k = 0; pre_hit(k, &h); k++) if (h.nr && h.id == T_[i].id) { others += h.rule != g_want[i]; seen[h.rule] = 1; if (h.rule != g_want[i]) printf("     %s: also %s (%s)\n", g_name[i], pre_rules[h.rule].name, h.why); }
        if ((g_want[i] != PR_N && !x) || others) { wrong++; printf("     %s: %s expected\n", g_name[i], g_want[i] == PR_N ? "nothing" : pre_rules[g_want[i]].name); }
    }
    CHECK(!wrong, "S2 each song has its own fault and no other, the clean ones none");
    int all = 1; for (int i = PR_MISSING; i < PR_N; i++) if (!seen[i] && i != PR_FLAC_OFF) { all = 0; printf("     never met: %s\n", pre_rules[i].name); }
    CHECK(all, "S3 the library has every fault of a song in it");
    CHECK(S_.word == PW_DO_NOT && S_.by[PR_MANY] == 1 && pre_hit(0, &h) && h.rule == PR_MANY && !h.nr, "S4 that many dead songs: DO NOT USE, and that comes first");
    { int sorted = 1, last = -1; for (int i = 0; pre_hit(i, &h); i++) { int k = (PL_STOP - pre_rules[h.rule].level) * 64 + h.rule; sorted &= k >= last; last = k; } CHECK(sorted, "S5 worst first"); }
    { const struct pre_hit *x = of("Cut wav", PR_CUT); CHECK(x && !strcmp(x->why, "It ends at about 0:06 of 0:10") && !strcmp(x->file, "/Contents/r.wav"), "S6 where a song is cut off"); if (x) printf("     %s\n", x->why); }
    { const struct pre_hit *x = of("A hole", PR_DAMAGED); CHECK(x && !strcmp(x->why, "No sound data at about 0:15"), "S7 where a hole is"); if (x) printf("     %s\n", x->why); }
    { const struct pre_hit *x = of("Cue behind", PR_CUE_END); CHECK(x && !strcmp(x->why, "Hot cue C at 0:14, the song ends at 0:10"), "S8 which cue, and where"); if (x) printf("     %s\n", x->why); }
    CHECK(S_.mb10 == 250 && S_.worst_ms == 2, "S9 how fast the stick reads"); printf("     %d.%d MB/s, %d ms\n", S_.mb10 / 10, S_.mb10 % 10, S_.worst_ms);
    { char *t = pre_text(); CHECK(t && strstr(t, "DO NOT USE\n") && strstr(t, "Too many songs do not play") && strstr(t, "Cut wav, Nobody: The file is incomplete, it ends at about 0:06 of 0:10. Export it again\n     /Contents/r.wav\n") && !strstr(t, "Clean set"), "S10 the text"); if (t) CHECK(strlen(t) < 20000 && !strstr(t, "(null)"), "S11 of a sane length"); free(t); }

    /* playlists */
    CHECK(run_(7) && S_.word == PW_READY && !S_.hits && S_.looked == 10, "P1 the clean list: READY, nothing to say");
    CHECK(run_(8) && S_.word == PW_READY && S_.by[PR_TWICE] == 1 && of("Clean wav", PR_TWICE) && of("Clean wav", PR_TWICE)->nr == 3, "P2 a song twice on a list: a note, still READY");
    CHECK(pre_start(2, 9, "") == -1 && pre_start(2, 11, "") == -1 && pre_start(2, 77, "") == -1 && pre_start(3, PRE_STICK, "") == -1 && !pre_look(&S_), "P3 a folder, an empty list, none, no stick: said at once");
    SET(t_flac, 0); CHECK(run_(7) && S_.by[PR_FLAC_OFF] == 1 && S_.word == PW_WARNINGS, "P4 FLAC off: that song does not play"); SET(t_flac, 1);
    SET(t_slow, 65000); CHECK(run_(7) && S_.word == PW_WARNINGS && S_.by[PR_SLOW] == 1, "P5 a slow stick"); SET(t_slow, 200000); CHECK(run_(7) && S_.word == PW_DO_NOT && S_.by[PR_VERY_SLOW] == 1, "P6 a far too slow one");
    SET(t_slow, 5000);
    { int r = t_writes; CHECK(!r, "P7 nothing was ever opened but for reading, without following a link"); }

    /* it is never in the way */
    static const struct { int st, kind, plays, rec, wait; const char *what; } W[] = { { 7, 3, 0, 0, PWAIT_LOAD, "W1 a deck loads, from any stick" }, { 18, 2, 1, 0, PWAIT_DECK1, "W2 a deck plays from this stick" }, { 1, 0, 0, 1, PWAIT_REC, "W3 it records" } };
    for (int i = 0; i < 3; i++) {
        SET(t_state[0], W[i].st); SET(t_kind[0], W[i].kind); SET(t_playing[0], W[i].plays); SET(t_rec, W[i].rec);
        int before = GET(t_reads), ok = !pre_start(2, 7, "a list"); usleep(100000); ok &= pre_look(&S_) && S_.st == PS_RUNS && S_.wait == W[i].wait && !S_.looked && GET(t_reads) == before && S_.ms < 60;
        SET(t_state[0], 1); SET(t_playing[0], 0); SET(t_rec, 0); usleep(20000); ok &= GET(t_reads) == before;      /* and a little longer */
        CHECK(ok && wait_(PS_DONE, 10000) && S_.word == PW_READY && S_.wait == PWAIT_NO, W[i].what);
    }
    SET(t_state[1], 18); SET(t_kind[1], 3); SET(t_playing[1], 1); CHECK(run_(7), "W4 a deck that plays from the other stick: it goes on");
    SET(t_kind[1], 2); SET(t_playing[1], 0); CHECK(run_(7), "W5 loaded from this one and not playing: too");
    SET(t_rc, RRP_TR_CODE); CHECK(!pre_start(2, 7, "") && (usleep(80000), pre_look(&S_)) && S_.wait == PWAIT_DECK2, "W6 whether it plays cannot be told: it waits"); SET(t_rc, 0);
    t_xdk = (struct xdeck){ .loaded = 1, .reads = 1 }; SET(t_decks, 3); { int before = GET(t_reads); pre_stop(); SET(t_state[1], 1); CHECK(!pre_start(2, 7, "") && (usleep(80000), pre_look(&S_)) && S_.wait == PWAIT_LOAD && !S_.looked && GET(t_reads) == before, "W6b deck 3 still reads its song: it waits"); }
    SET(t_xdk.reads, 0); CHECK(wait_(PS_DONE, 10000) && S_.word == PW_READY, "W6c all of it is in memory: it goes on, also while deck 3 plays"); SET(t_xdk.reads, 1); SET(t_decks, 2); CHECK(run_(7), "W6d deck 3 is off: as before"); CHECK(!pre_start(2, 7, ""), "W7 once more");
    { long t = xrr_now_ms(); pre_stop(); CHECK(!pre_look(&S_) && xrr_now_ms() - t < 50, "W7 stopped at once, also while it waits"); }
    SET(t_state[1], 1); for (int i = 0; i < 500 && threads_(); i++) usleep(2000);
    { int before; CHECK(!pre_start(2, PRE_STICK, "") && (usleep(15000), 1), "W8"); pre_stop(); for (int i = 0; i < 500 && threads_(); i++) usleep(1000); before = GET(t_reads); usleep(50000); CHECK(!threads_() && GET(t_reads) == before, "W9 after a stop nothing is read any more"); }

    /* USB STOP: the player lets go of the stick, so no file of ours may be open */
    xrr_mod_preflight.init(); CHECK(t_key != NULL, "U1 it sees the player's keys");
    if (t_key) {
        int before = GET(t_reads); SET(t_stuck, 1); CHECK(!pre_start(2, PRE_STICK, ""), "U2 it runs"); for (int i = 0; i < 500 && GET(t_reads) == before; i++) usleep(1000);
        before = GET(t_reads); int other = t_key(RRP_KEY_USBSTOP, 1, RRP_OP_UP, NULL) || t_key(RRP_KEY_CALLNEXT, 1, RRP_OP_DOWN, NULL); pre_look(&S_); CHECK(!other && S_.st == PS_RUNS && GET(t_files) == 1, "U3 other keys: it goes on, one file is open");
        int took = t_key(RRP_KEY_USBSTOP, 1, RRP_OP_DOWN, NULL); SET(t_stuck, 0); for (int i = 0; i < 300 && threads_(); i++) usleep(1000);
        CHECK(!took && !threads_() && pre_look(&S_) && S_.st == PS_STOPPED && !GET(t_files) && GET(t_reads) == before, "U4 USB STOP: the key stays the player's, the read that was under way is the last one, and the file is closed"); pre_stop();
        CHECK(run_(7) && S_.word == PW_READY && !GET(t_files), "U5 a new check runs");
    }

    /* sticks that fail */
    SET(t_eio, 1); CHECK(run_(PRE_STICK) && S_.word == PW_DO_NOT && S_.by[PR_READ_ERROR] == 3 && S_.looked == 3 && S_.by[PR_DAMAGED] == 0, "F1 read errors: DO NOT USE, after three of them");
    rename(in("/PIONEER/rekordbox/export.pdb"), in("/x")); CHECK(!pre_start(2, PRE_STICK, "") && wait_(PS_GONE, 5000) && !S_.by[PR_READ_ERROR], "F2 the same because it was pulled out: no result"); SET(t_eio, 0);
    CHECK(!pre_start(2, PRE_STICK, "") && wait_(PS_GONE, 5000) && S_.looked == 11 && S_.by[PR_MISSING] == 1, "F3 it does not call songs missing that went with the stick, only the one without a file name"); rename(in("/x"), in("/PIONEER/rekordbox/export.pdb"));
    pre_start(2, PRE_STICK, ""); pthread_mutex_lock(&g_lib_mx); t_in = 0; pthread_mutex_unlock(&g_lib_mx); CHECK(wait_(PS_GONE, 5000), "F4 the library is gone"); pthread_mutex_lock(&g_lib_mx); t_in = 1; pthread_mutex_unlock(&g_lib_mx);
    SET(t_stuck, 1); pre_start(2, 7, ""); usleep(150000); CHECK(pre_look(&S_) && S_.silent && S_.st == PS_RUNS, "F5 no answer: the page can say so");
    CHECK(wait_(PS_DONE, 2000) && S_.word == PW_DO_NOT && S_.by[PR_NO_ANSWER] == 1 && pre_hit(0, &h) && h.rule == PR_NO_ANSWER, "F6 and then it is given up: DO NOT USE");
    CHECK(!pre_start(2, 7, "") && (usleep(20000), 1) && pre_start(2, 7, "") == -3, "F7 two that hang, no third");
    SET(t_stuck, 0); for (int i = 0; i < 2000 && threads_(); i++) usleep(1000);
    CHECK(!threads_() && run_(7) && S_.word == PW_READY, "F8 it answers again: they end, and a new check runs");
    pre_stop();

    /* bytes that make no sense, and files cut off anywhere: no crash, no endless search */
    srand(7);
    for (int kind = 0; kind < 8; kind++) {
        static uint8_t keep[600000]; struct mk_cue c[3] = { { 1, 0, 0 }, { 5, 9, 2 }, { 7, 0, 3 } }; size_t n;
        if (kind == 0) mk_wav(1, 44100, 16, 2); else if (kind == 1) mk_aiff(44100, 16, 2, NULL); else if (kind == 2) mk_mp3(300, 14, 1, 700, 0); else if (kind == 3) mk_adts(900, 4);
        else if (kind == 4) mk_m4a("mp4a", 10, 0, 1); else if (kind == 5) mk_flac(500); else if (kind == 6) mk_dat(200, 12800, c, 3); else mk_ext(c, 3);
        n = bn < sizeof keep ? bn : sizeof keep; memcpy(keep, B, n);
        for (int i = 0; i < 250; i++) {
            size_t cut = i % 3 ? n : i < 120 ? (size_t)i : (size_t)rand() % n;
            memcpy(B, keep, cut);
            for (int k = 0; i % 3 && k < 1 + i % 9; k++) B[(size_t)rand() % (k % 2 ? (n < 400 ? n : 400) : n)] = (uint8_t)(rand() % 3 ? rand() : 255);
            both(B, cut);
        }
    }
    CHECK(most_blocks < 160, "Z1 2000 files with wrong bytes, or cut off anywhere: nothing past their end, no long search"); printf("     at most %d pieces of 4 KB\n", most_blocks);

    /* the page */
    page_test();

    /* many songs, more faults than places */
    { uint32_t n0 = L.n; for (uint32_t i = n0; i < 3000; i++) { T_[i] = T_[0]; T_[i].id = 100000 + i; T_[i].key = 0; T_[i].title = T_[i].artist = 0; title_[i] = i; } L.n = 3000; g_want[0] = PR_N;
      T_[2999].path = str("/Contents/nope.wav"); long t = xrr_now_ms(); int ok = run_(PRE_STICK);
      CHECK(ok && S_.looked == 3000 && S_.hits == PRE_HITS && S_.by[PR_NO_KEY] > 2900 && of("", PR_MISSING), "B1 3000 songs: all counted, the 400 worst ones kept"); printf("     %ld ms\n", xrr_now_ms() - t); L.n = n0; }
    pre_stop(); usleep(20000);
    snprintf(b, sizeof b, "rm -rf %s", tmp); if (system(b)) fails++;
    RESULT();
}
