/* host_setlist_test.c -- ExtendRR: host test of src/mods/setlist: which tracks a recording gets and
 * when, the text file, and how the recorder is followed. The player's memory is a list of words here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#undef uint32_t                          /* no pointers of this machine in here: addresses stay 32 bit */
#include <sys/stat.h>
#include "../src/platform/decks.h"

/* ---- stand-ins ---- */
static struct { uint32_t a, v; } t_mem[256]; static int t_nmem;
static void t_put(uint32_t a, uint32_t v) { for (int i = 0; i < t_nmem; i++) if (t_mem[i].a == a) { t_mem[i].v = v; return; } t_mem[t_nmem].a = a; t_mem[t_nmem++].v = v; }
int rrp_peek(uint32_t a, void *out, size_t n)
{
    for (size_t k = 0; k < n; k += 4) {
        int i = 0; while (i < t_nmem && t_mem[i].a != a + k) i++;
        if (i == t_nmem) return -1;
        memcpy((char *)out + k, &t_mem[i].v, n - k < 4 ? n - k : 4);
    }
    return 0;
}
static char t_list[8] = "on", t_timer[8] = "off"; static long t_now = 1000;
int xrr_cfg(const char *k, char *o, size_t n) { snprintf(o, n, "%s", !strcmp(k, "set_timer") ? t_timer : t_list); return 1; }
int xrr_cfg_on(const char *k, int def) { char v[8]; (void)def; xrr_cfg(k, v, sizeof v); return !strcmp(v, "on"); }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_mods_on(void) { return 1; }
#define xrr_now_ms() t_now
static struct { int there, playing, level; uint32_t id, file; } t_d[2]; static int t_nomix, t_moving;
int rrp_deck_rec(int d, uint32_t *s, int *k, uint32_t *id) { *s = t_d[d].there ? 18 : 1; *k = 2; *id = t_d[d].id; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *t, uint32_t *s) { *s = 0; t->playing = t_d[d].playing; return t_moving ? RRP_TR_MOVING : 0; }
int rrp_deck_mix(int d, struct rrp_mix *m) { memset(m, 0, sizeof *m); m->level = (uint16_t)t_d[d].level; return t_nomix; }
int rrp_deck_path(int d, char *p, size_t n) { snprintf(p, n, "/media/usb1/My Folder/file.%u.mp3", (unsigned)(t_d[d].id ? t_d[d].id : t_d[d].file)); return t_d[d].file == 1 ? -1 : 0; }
float rrp_deck_bpm(int d, unsigned *r, int *u) { *r = 0; *u = 100; return t_d[d].id % 2 ? 125.5f : 126.0f; }
int xrr_browse_track(int k, uint32_t id, char *t, char *a, size_t n) { (void)k; if (!id || id >= 900) return -1; snprintf(t, n, "Title %u", (unsigned)id); snprintf(a, n, "Artist %u", (unsigned)id); return 0; }
int xrr_keys_deck(int d, char *o, size_t n) { if (t_d[d].id == 5) return -1; snprintf(o, n, "%dA", d + 8); return 0; }
static char t_ro_[16]; static int t_ros_; static pthread_mutex_t t_ro_mx = PTHREAD_MUTEX_INITIALIZER;      /* the writer's thread calls it too */
void xrr_say(const char *t) { pthread_mutex_lock(&t_ro_mx); snprintf(t_ro_, sizeof t_ro_, "%s", t); t_ros_++; pthread_mutex_unlock(&t_ro_mx); }
static int t_said(const char *t) { pthread_mutex_lock(&t_ro_mx); int y = !strcmp(t_ro_, t); pthread_mutex_unlock(&t_ro_mx); return y; }
static int t_ros(int to) { pthread_mutex_lock(&t_ro_mx); int n = t_ros_; if (to >= 0) t_ros_ = to; pthread_mutex_unlock(&t_ro_mx); return n; }      /* how often; to: from here on */
void xrr_thread_background(const char *w) { (void)w; }
static int t_mods = 1; int t_mods_on(void) { return t_mods; }
#define xrr_mods_on t_mods_on             /* All mods, which not every version has */
#include "../src/mods/setlist/setlist.c"

static char t_dir[200];
static void t_name(int nr)                /* the name of the file it records, as the player keeps it */
{
    char s[260]; int n = snprintf(s, sizeof s, "%s/REC%03d.WAV", t_dir, nr);
    t_put(0x4000 + WAVW_NAME, 0x8000 + (uint32_t)(nr & 1) * 0x1000);
    for (int i = 0; i <= n; i++) t_put(0x8000 + (uint32_t)(nr & 1) * 0x1000 + 4 * (uint32_t)i, (uint8_t)s[i]);
}
static void t_rec(int on) { t_put(0x4000 + WAVW_ON, (uint32_t)on); }
static void t_wav(int nr) { char p[260]; snprintf(p, sizeof p, "%s/REC%03d.WAV", t_dir, nr); FILE *f = fopen(p, "w"); fputs("x", f); fclose(f); }
static void t_run(double s) { for (int i = 0; i < (int)(s * 4); i++) { t_now += 250; setlist_poll(); } }
static void t_deck(int d, uint32_t id, int playing, int level) { t_d[d].there = id != 0; t_d[d].id = id; t_d[d].playing = playing; t_d[d].level = level; }
static void t_folder(int d, uint32_t file, int playing) { t_deck(d, 0, playing, 256); t_d[d].there = file != 0; t_d[d].file = file; }
static char t_txt[70000];
static const char *t_read(const char *name)          /* waits for the writer: real time */
{
    char p[260]; snprintf(p, sizeof p, "%s/%s", t_dir, name); t_txt[0] = 0;
    for (int i = 0; i < 100; i++) { FILE *f = fopen(p, "r"); if (f) { usleep(30000); size_t n = fread(t_txt, 1, sizeof t_txt - 1, f); t_txt[n] = 0; fclose(f); break; } usleep(20000); }
    return t_txt;
}
static int t_none(const char *name) { char p[260]; usleep(300000); snprintf(p, sizeof p, "%s/%s", t_dir, name); return access(p, F_OK) != 0; }
#define IS(got, want, what) do { const char *g_ = (got); int ok_ = !strcmp(g_, want); CHECK(ok_, what); if (!ok_) printf("---- got\n%s---- want\n%s----\n", g_, want); } while (0)

/* ---- HISTORY: the songs since power on ---- */
static struct xrr_played H[HIST_MAX + 5];
static volatile int t_stop;
static void *t_reader(void *u)            /* another thread asks all the time, as the browser may */
{
    static struct xrr_played o[HIST_MAX]; long bad = 0; (void)u;
    while (!__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE)) {
        xrr_history_gen(); int n = xrr_history(o, HIST_MAX);
        for (int i = 1; i < n; i++) bad += o[i].at > o[i - 1].at || o[i].nr >= o[i - 1].nr;
        usleep(200);
    }
    return (void *)bad;
}
static int t_files(void) { DIR *d = opendir(t_dir); struct dirent *e; int n = 0; while ((e = readdir(d))) n += e->d_name[0] != '.'; closedir(d); return n; }
static void history(void)
{
    int n; unsigned g;
    CHECK(xrr_history_gen() == 0 && xrr_history(H, HIST_MAX) == 0, "H1 before the first look: nobody keeps a list");
    t_run(60); CHECK((g = xrr_history_gen()) != 0 && !xrr_history(H, HIST_MAX), "H2 nothing played: an empty one");
    t_deck(0, 1, 1, 256); t_run(19); CHECK(!xrr_history(H, HIST_MAX) && xrr_history_gen() == g, "H3 19 seconds do not count");
    t_run(3); n = xrr_history(H, HIST_MAX);
    CHECK(n == 1 && H[0].id == 1 && H[0].kind == 2 && H[0].at == 0 && !strcmp(H[0].title, "Title 1") && !strcmp(H[0].artist, "Artist 1") && !strcmp(H[0].key, "8A") && H[0].bpm_x10 == 1255 && xrr_history_gen() != g, "H4 20 do: title, artist, key and BPM; no recording, no text file");
    CHECK(H[0].file == xrr_history_file("/somewhere/else/file.1.mp3") && H[0].file != xrr_history_file("/somewhere/else/file.2.mp3"), "H5 and its file by name, wherever the stick is");
    g = xrr_history_gen(); t_run(30); CHECK(xrr_history_gen() == g, "H6 it plays on: the list does not change");
    t_deck(1, 2, 1, 200); t_run(25); t_deck(0, 1, 0, 0); t_run(5); t_deck(1, 2, 1, 0); t_deck(0, 1, 1, 256); t_run(30);
    n = xrr_history(H, HIST_MAX); CHECK(n == 2 && H[0].id == 2 && H[0].at >= 51 && H[0].at <= 53 && H[1].id == 1, "H7 both decks at once, then back to the first: two songs, the newest first, each when it was first heard");
    t_deck(0, 0, 0, 0); t_run(2); t_deck(0, 1, 1, 256); t_run(25); n = xrr_history(H, HIST_MAX);
    CHECK(n == 3 && H[0].id == 1 && H[2].id == 1 && H[0].nr != H[2].nr && H[0].at > H[2].at, "H8 the same song loaded again later: once more, with its own time");
    t_deck(0, 0, 0, 0); t_run(2); t_deck(0, 1, 1, 256); unsigned nr = H[0].nr; uint32_t at = H[0].at; g = xrr_history_gen(); t_run(15); CHECK(xrr_history_gen() == g, "H9 again right after itself, not heard for long: nothing"); t_run(10); CHECK(xrr_history(H, HIST_MAX) == 3 && H[0].at == at, "H9 then: still one, since the first time"); CHECK(H[0].nr > nr && H[0].nr > H[1].nr && xrr_history_gen() != g, "H9 but with another number, for UP NEXT");
    t_mods = 0; t_deck(1, 3, 1, 256); t_run(60); CHECK(xrr_history(H, HIST_MAX) == 3, "H10 All mods off: nothing is noted, what was there stays"); t_mods = 1; t_run(19); CHECK(xrr_history(H, HIST_MAX) == 3, "H10 on again: the 20 seconds begin then"); t_run(3); CHECK(xrr_history(H, HIST_MAX) == 4 && H[0].id == 3, "H10 and it counts");
    strcpy(t_list, "off"); t_deck(0, 0, 0, 0); t_deck(1, 0, 0, 0); t_run(2); t_deck(1, 4, 1, 256); t_run(25); CHECK(xrr_history(H, HIST_MAX) == 5 && H[0].id == 4, "H11 Set list off: the same"); strcpy(t_list, "on");
    t_deck(1, 0, 0, 0); t_run(2); t_deck(1, 901, 1, 256); t_run(25); xrr_history(H, HIST_MAX); CHECK(!strcmp(H[0].title, "file.901") && !H[0].artist[0], "H12 a song the library does not have: the file's name");
    t_deck(1, 0, 0, 0); t_run(2); t_folder(1, 40, 1); t_run(25); t_folder(1, 41, 1); t_run(25); n = xrr_history(H, HIST_MAX);
    CHECK(n == 8 && !H[0].id && !strcmp(H[0].title, "file.41") && !H[1].id && !strcmp(H[1].title, "file.40") && H[0].file != H[1].file, "H12 two of them in a row without a number: two songs");
    t_folder(1, 0, 0); t_run(2); t_folder(1, 41, 1); t_run(25); CHECK(xrr_history(H, HIST_MAX) == 8, "H12 the second one again: still one");
    t_folder(1, 0, 0); t_run(2); t_folder(1, 1, 1); t_run(25); CHECK(xrr_history(H, HIST_MAX) == 8, "H12 a file that cannot be read may be the same one: not counted, as before");
    t_folder(1, 0, 0); t_deck(1, 0, 0, 0); t_run(2); t_deck(1, 4, 1, 256); t_run(25); t_deck(1, 0, 0, 0); t_run(2); t_deck(1, 901, 1, 256); t_run(25);
    CHECK(xrr_history(H, 2) == 2 && H[0].id == 901 && H[1].id == 4, "H13 no more than there is room for");
    pthread_t th; void *bad; pthread_create(&th, NULL, t_reader, NULL);
    for (int i = 0; i < HIST_MAX + 7; i++) { t_deck(i & 1, 0, 0, 0); t_deck(!(i & 1), 100 + (uint32_t)i, 1, 256); t_run(22); }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(th, &bad);
    n = xrr_history(H, HIST_MAX + 5); CHECK(n == HIST_MAX && H[0].id == 100 + HIST_MAX + 6 && H[n - 1].id == 107 && H[0].at > H[n - 1].at + 4000 && !bad, "H14 207 more: the last 200 stay, the oldest go; read by another thread all the while");
    int ok = 1; for (int i = 0; i < n; i++) { char t[32]; snprintf(t, sizeof t, "Title %u", (unsigned)H[i].id); ok &= !strcmp(H[i].title, t); } CHECK(ok, "H14 each still with its own title");
    CHECK(!t_files(), "H15 and nothing was written, anywhere");
    t_deck(0, 0, 0, 0); t_deck(1, 0, 0, 0); t_now += 60000; t_run(1);
}

int main(void)
{
    static const uint32_t C[][3] = { REC_CODE };
    snprintf(t_dir, sizeof t_dir, "%s/setlist.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (!mkdtemp(t_dir)) return 2;
    CHECK(setlist_init() == -1, "R1 the recorder's code is not there: refused");
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { t_put(C[i][0], C[i][1]); t_put(C[i][0] + 4, C[i][2]); }
    CHECK(setlist_init() == 0, "R2 the known code: taken");
    t_put(C[1][0] + 4, 1); CHECK(setlist_init() == -1, "R3 one other word: refused"); t_put(C[1][0] + 4, C[1][2]);
    CHECK(!g_sess_gen, "R3 refused: it looked at nothing");
    history(); CHECK(!g_rec_from, "R4 no recorder object: no recording");
    t_put(A_ME_SINGLETON, 0x2000); t_put(0x2000 + ME_MASTER, 0x3000); t_put(0x3000 + MO_WAVWRITER, 0x4000); t_put(0x4000, WAVW_VPTR); t_rec(0); t_name(1);

    /* a small set: 1 plays when REC is pressed, 2 is cued with the fader down, comes in at 60 s; 1 leaves at 90 s; 3 is teased for 5 s, then comes in at 150 s */
    t_deck(0, 1, 1, 256); t_run(30); t_rec(1); t_run(20); t_deck(1, 2, 1, 0); t_run(40); t_deck(1, 2, 1, 100); t_run(30); t_deck(0, 1, 1, 3); t_run(10);
    t_deck(0, 3, 0, 0); t_run(10); t_deck(0, 3, 1, 200); t_run(5); t_deck(0, 3, 1, 0); t_run(35); t_deck(0, 3, 1, 200); t_run(60);
    uint32_t a, b, c;
    CHECK(xrr_set_clock(&a, &b, &c) == XRR_SET_REC && c >= 209 && c <= 210, "C1 the recording's own time, no set clock");
    t_wav(1); t_rec(0); t_run(1);
    IS(t_read("REC001.txt"), "REC001.WAV, 3:30, 3 tracks\n\n0:00 Artist 1 - Title 1 [125.5 BPM, 8A]\n1:00 Artist 2 - Title 2 [126 BPM, 9A]\n2:30 Artist 3 - Title 3 [125.5 BPM, 8A]\n",
       "L1 tracks from the moment the fader came up; cueing and a 5 s tease don't count");
    for (int i = 0; i < 100 && !t_said("SET LIST"); i++) usleep(20000);
    CHECK(t_said("SET LIST"), "L2 the readout says when it is written");
    CHECK(!xrr_set_clock(&a, &b, &c), "C2 not recording: no clock at all");

    /* back and forth between two decks; the same track loaded again; a folder track; no key */
    t_name(2); t_deck(0, 4, 1, 256); t_deck(1, 5, 1, 0); t_rec(1); t_run(25);
    for (int i = 0; i < 4; i++) { t_deck(0, 4, 1, 0); t_deck(1, 5, 1, 256); t_run(25); t_deck(0, 4, 1, 256); t_deck(1, 5, 1, 0); t_run(25); }
    t_deck(1, 0, 0, 0); t_run(1); t_deck(1, 5, 1, 256); t_deck(0, 4, 1, 0); t_run(24); t_deck(0, 901, 1, 256); t_deck(1, 5, 1, 0); t_run(30);
    t_wav(2); t_rec(0); t_run(1);
    IS(t_read("REC002.txt"), "REC002.WAV, 4:40, 3 tracks\n\n0:00 Artist 4 - Title 4 [126 BPM, 8A]\n0:25 Artist 5 - Title 5 [125.5 BPM]\n4:10 file.901 [125.5 BPM, 8A]\n",
       "L3 one line per track when going back and forth or loading it again; a folder track by its file name");

    /* from folders: every track has the number 0 */
    t_name(20); t_deck(0, 0, 0, 0); t_deck(1, 0, 0, 0); t_run(1); t_folder(0, 31, 1); t_rec(1); t_run(25); t_folder(0, 32, 1); t_run(25); t_folder(0, 0, 0); t_run(1); t_folder(0, 32, 1); t_run(24);
    t_folder(1, 33, 1); t_run(25); t_folder(0, 0, 0); t_folder(1, 0, 0); t_run(1); t_wav(20); t_rec(0); t_run(1);
    IS(t_read("REC020.txt"), "REC020.WAV, 1:41, 3 tracks\n\n0:00 file.31 [126 BPM, 8A]\n0:25 file.32 [126 BPM, 8A]\n1:15 file.33 [126 BPM, 9A]\n",
       "L4 tracks from a folder, all with the number 0: one line for each file, loaded again right after itself still one, and each has its own deck's name");

    /* a track mark: the player closes the file and goes on with the next name */
    t_name(3); t_deck(0, 6, 1, 256); t_deck(1, 0, 0, 0); t_rec(1); t_run(100); t_wav(3); t_name(4); t_run(100); t_wav(4); t_rec(0); t_run(1);
    IS(t_read("REC003.txt"), "REC003.WAV, 1:40, 1 track\n\n0:00 Artist 6 - Title 6 [126 BPM, 8A]\n", "S1 a track mark: the first file has its list");
    IS(t_read("REC004.txt"), "REC004.WAV, 1:40, 1 track\n\n0:00 Artist 6 - Title 6 [126 BPM, 8A]\n", "S2 and the next one begins at 0:00 with what plays");

    /* the player says ON a moment before the new file has its name: the old name is still there at the first look */
    t_name(4); t_rec(1); t_run(0.25); t_name(5); t_run(60); t_wav(5); t_rec(0); t_run(1);
    IS(t_read("REC005.txt"), "REC005.WAV, 1:00, 1 track\n\n0:00 Artist 6 - Title 6 [126 BPM, 8A]\n", "S3 the name comes a moment after ON: the new file has the list"); CHECK(t_none("REC004-2.txt"), "S4 and nothing is written beside the old one");

    /* names that are taken, no recording, off, a short one */
    t_name(1); t_deck(0, 7, 1, 256); t_rec(1); t_run(8); t_rec(0); t_run(1);
    IS(t_read("REC001-2.txt"), "REC001.WAV, 0:08, 1 track\n\n0:00 Artist 7 - Title 7 [125.5 BPM, 8A]\n", "W1 the name is taken: REC001-2.txt; a short recording has the track that was heard");
    CHECK(!strncmp(t_read("REC001.txt"), "REC001.WAV, 3:30", 16), "W2 and the old one is as it was");
    t_name(9); t_rec(1); t_run(30); t_rec(0); t_run(1); CHECK(t_none("REC009.txt"), "W3 no recording there: no text file");
    strcpy(t_list, "off"); t_name(10); t_wav(10); t_rec(1); t_run(30); t_rec(0); t_run(1); CHECK(t_none("REC010.txt"), "W4 switched off: no text file"); strcpy(t_list, "on");
    usleep(5200000); CHECK(t_none("REC009.txt") && t_none("REC010.txt"), "W5 nor later");
    t_deck(0, 0, 0, 0); t_name(11); t_wav(11); t_rec(1); t_run(30); t_rec(0); t_run(1); CHECK(t_none("REC011.txt"), "W6 nothing heard: no text file");
    t_put(0x4000 + WAVW_NAME, 0x7001); t_deck(0, 8, 1, 256); t_rec(1); t_run(30); t_rec(0); t_run(1); CHECK(!g_rec_from, "W7 a name that cannot be read: nothing written, nothing broken");

    /* faders not known, and a deck in the middle of an update */
    t_name(12); t_wav(12); t_nomix = RRP_TR_CODE; t_deck(0, 10, 1, 0); t_rec(1); t_run(25); t_moving = 1; t_run(25); t_moving = 0; t_rec(0); t_run(1); t_nomix = 0;
    IS(t_read("REC012.txt"), "REC012.WAV, 0:50, 1 track\n\n0:00 Artist 10 - Title 10 [126 BPM, 8A]\n", "M1 faders unknown: a deck that plays counts");

    /* more tracks than there is room for */
    t_name(13); t_wav(13); t_rec(1); for (int i = 0; i < SL_MAX + 7; i++) { t_deck(0, 100 + (uint32_t)i, 1, 256); t_run(22); } t_rec(0); t_run(1);
    t_read("REC013.txt"); CHECK(strstr(t_txt, "REC013.WAV, 1:15:54, 200 tracks\n") == t_txt && strstr(t_txt, "\n1:12:58 Artist 299 - Title 299") && strstr(t_txt, "\nand 7 more\n"), "B1 207 tracks: 200 lines, hours, and the rest is counted");
    struct sl_track wild = { 0 }; memset(wild.title, 'x', sizeof wild.title - 1); memset(wild.artist, '\n', sizeof wild.artist - 1); memset(wild.key, 'k', sizeof wild.key); wild.at = 0x7fffffff; wild.bpm_x10 = 0xffffffffu;
    char line[SL_LINE]; sl_line(&wild, line, sizeof line); CHECK(strlen(line) < SL_LINE && !strchr(line, '\n'), "B2 the longest texts fit a line, and stay on it");

    /* the set clock */
    t_deck(0, 0, 0, 0); t_run(5); strcpy(t_timer, "60"); t_ros(0); t_run(20);
    CHECK(xrr_set_clock(&a, &b, &c) == XRR_SET_RUNS && a == 0 && b == 3600, "T1 60 minutes: waits for the first track");
    t_deck(0, 20, 1, 256); t_run(3); t_deck(0, 20, 0, 256); t_run(10); xrr_set_clock(&a, &b, &c); CHECK(a == 0, "T2 3 s of sound is not the start");
    t_deck(0, 20, 1, 256); t_run(100); xrr_set_clock(&a, &b, &c); CHECK(a >= 99 && a <= 100, "T3 it runs from the moment the track was heard");
    t_run(48 * 60); CHECK(!t_ros(-1), "T4 no word before the last 10 minutes"); t_run(2 * 60); CHECK(t_ros(-1) == 1 && t_said("10 MIN"), "T5 10 minutes left: said once");
    strcpy(t_timer, "90"); t_run(60); xrr_set_clock(&a, &b, &c); CHECK(b == 5400 && a > 3000, "T6 another length keeps the start");
    strcpy(t_timer, "off"); t_run(1); strcpy(t_timer, "60"); t_run(1); xrr_set_clock(&a, &b, &c); CHECK(a > 3000, "T7 turning past off keeps it too");
    t_run(10 * 60); CHECK(t_said("SET END"), "T8 the end is said"); int n = t_ros(-1); t_run(300); CHECK(t_ros(-1) == n, "T9 once");
    strcpy(t_timer, "off"); t_run(4); CHECK(!xrr_set_clock(&a, &b, &c), "T10 off: no clock"); strcpy(t_timer, "on"); t_run(6); xrr_set_clock(&a, &b, &c); CHECK(b == 0 && a >= 5 && a <= 6, "T11 off for a few seconds, then on: a new set, counting up");
    static const struct { const char *v; int len; } V[] = { { "0", -1 }, { "4", -1 }, { "5", 5 }, { "600", 600 }, { "601", -1 }, { "99999999", -1 }, { "x", -1 }, { "-5", -1 }, { "1", 0 } };
    int ok = 1; for (unsigned i = 0; i < sizeof V / sizeof *V; i++) { snprintf(t_timer, sizeof t_timer, "%s", V[i].v); if (set_length() != V[i].len) { ok = 0; printf("INFO set_timer %s gives %d\n", V[i].v, set_length()); } }
    CHECK(ok, "T12 numbers that make no sense are off");
    char cmd[260]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", t_dir); if (strstr(t_dir, "setlist.")) system(cmd);
    RESULT();
}
