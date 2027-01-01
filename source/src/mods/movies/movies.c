/* movies.c -- MOVIES module of ExtendRR: films and clips from the stick over the whole screen.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Setting movies = off / on, followed live. The films are not part of ExtendRR: MOVIES/NAME.rrmovie beside ExtendRR.txt, made
 * with tools/clip/make_clip.py --movie or in ExtendRR Studio. The clips of VJ View, CLIPS/NAME.rrclip, are there too, unless clips are left
 * out. Folders in the two count, one level deep. Which there are is looked up once, at power-on, 96 bytes of each. None:
 * nothing of this shows and nothing runs. OFF: no key, no sound, no screen is asked for; that comes with the first film (movie_play.c).
 */
#include "../../core/xrr.h"
#include "../../ask/savelog.h"
#include "movie_int.h"
#include "../../ask/rows.h"
#include "../../core/features.h"
#include <dirent.h>

struct movie_entry movie_list_of[2 * MOVIES_MOST];
static struct movie_folder g_dir[2 * (1 + MOVIE_SUBS)];
static int g_n, g_dirs, g_most, g_over; static char g_stick[320];       /* g_most: no more than so many now; g_over: left out for that */
XRR_MAY_LACK(xrr_clip_count);                          /* ../clip/clip.c: not in every build */
XRR_MAY_LACK(xrr_left_out);              /* core/features.h: leave_out in ExtendRR.txt */

int xrr_movie_count(void) { return g_n; }
static const struct movie_entry *entry(int i) { static const struct movie_entry none; return i >= 0 && i < g_n ? &movie_list_of[i] : &none; }
const char *xrr_movie_name(int i) { return entry(i)->name; }
const char *xrr_movie_bad(int i) { return __atomic_load_n(&entry(i)->bad, __ATOMIC_SEQ_CST); }
uint32_t xrr_movie_seconds(int i) { return entry(i)->frames / CLIP_RATE; }
uint32_t xrr_movie_goes_on(int i) { return __atomic_load_n(&entry(i)->place, __ATOMIC_SEQ_CST) / CLIP_RATE; }
int xrr_movie_folders(void) { return g_dirs; }
const struct movie_folder *xrr_movie_folder(int k) { static const struct movie_folder none; return k >= 0 && k < g_dirs ? &g_dir[k] : &none; }
static void path_of(const struct movie_folder *k, const char *file, char *o, size_t n) { snprintf(o, n, "%s/%s%s%s/%s", g_stick, k->in ? k->in->file : "", k->in ? "/" : "", k->file, file); }
void movie_path(int i, char *o, size_t n) { path_of(xrr_movie_folder(entry(i)->dir), entry(i)->file, o, n); }

static void sort_in(struct movie_folder *k, struct movie_entry *e)      /* films first, by name; then the others */
{
    int at;
    if (e->bad && !e->name[0]) snprintf(e->name, sizeof e->name, "%.23s", e->file);
    if (g_n == g_most && !e->bad && k->n && movie_list_of[g_n - 1].bad) { g_n--; k->n--; g_over++; }
    if (g_n == g_most) { g_over++; return; }
    e->dir = (int)(k - g_dir); k->n++;
    for (at = g_n++; at > k->first; at--) {
        const struct movie_entry *o = &movie_list_of[at - 1];
        if (!o->bad != !e->bad ? !o->bad : strcasecmp(o->name, e->name) <= 0) break;
        movie_list_of[at] = *o;
    }
    movie_list_of[at] = *e;
}
static int ends_in(const char *file, const char *end) { size_t l = strlen(file), k = strlen(end); return l > k && !strcasecmp(file + l - k, end); }
/* What is no film but was meant as one stays in the list and says what helps, in a line of the small menu. NULL = nobody meant that */
static const char *not_a_film(const char *file, int clips)
{
    static const char *const VIDEO[] = { ".mp4", ".m4v", ".mov", ".mkv", ".avi", ".webm", ".wmv", ".mpg", ".mpeg", ".ts", ".flv" };
    for (unsigned i = 0; i < sizeof VIDEO / sizeof *VIDEO; i++) if (ends_in(file, VIDEO[i])) return clips ? "A video: convert it to a clip on a computer first" : "A video: convert it to a film on a computer first";
    if (clips) return ends_in(file, ".rrmovie") ? "A film: move it to the folder MOVIES" : NULL;
    return ends_in(file, ".rrclip") ? "A clip for VJ View: move it to the folder CLIPS" : NULL;
}
static const char *what_helps(const char *bad)      /* bad: movie_head's or movie_clip's words, for the log */
{
    return strstr(bad, "incomplete") || strstr(bad, "cannot be read") ? "Copy is incomplete: copy the file again"
         : strstr(bad, "no movie") ? "Not a film: convert the video again on a computer" : strstr(bad, "no clip") ? "Not a clip: convert the video again on a computer"
         : strstr(bad, "24 MB") ? "Over 24 MB: make a shorter clip, or a film" : strstr(bad, "another version") ? "Made for another version: convert it again" : MOVIE_DAMAGED;
}
static void add(struct movie_folder *k, const char *file)
{
    const char *end = k->clips ? ".rrclip" : ".rrmovie"; size_t l = strlen(file), stem = l - strlen(end); struct movie_entry e; struct movie_file m; uint8_t head[MOVIE_HEAD]; char path[560];
    memset(&e, 0, sizeof e);
    if (!ends_in(file, end) && !(e.bad = not_a_film(file, k->clips))) return;
    if (l >= sizeof e.file) e.bad = "The file name is too long: rename the file";
    snprintf(e.file, sizeof e.file, "%.99s", file);
    if (e.bad) { sort_in(k, &e); return; }
    path_of(k, file, path, sizeof path);
    int fd = open64(path, O_RDONLY | O_CLOEXEC); off64_t size = fd < 0 ? -1 : lseek64(fd, 0, SEEK_END);
    const char *bad = size < MOVIE_HEAD || pread64(fd, head, sizeof head, 0) != (ssize_t)sizeof head ? "it cannot be read" : k->clips ? movie_clip(&m, head, (uint64_t)size) : movie_head(&m, head, (uint64_t)size);
    if (fd >= 0) close(fd);
    if (bad) { if (g_n < g_most) xrr_log("MOVIE one in %s does not play: %s", k->clips ? "CLIPS" : "MOVIES", bad); e.bad = what_helps(bad); sort_in(k, &e); return; }
    e.frames = m.frames; e.whole = m.clip ? m.size : 0;
    if (!m.clip) memcpy(e.name, m.name, sizeof e.name);
    if (!e.name[0]) snprintf(e.name, sizeof e.name, "%.*s", (int)(stem < 23 ? stem : 23), file);
    sort_in(k, &e);
}

/* ---- the folders ---- */
static int is_folder(const struct movie_folder *k, const struct dirent *e)
{
    char path[780]; DIR *d;                                    /* any name there is fits */
#ifdef DT_DIR                                                  /* the Studio has no folders, and does not know the word */
    if (e->d_type != DT_UNKNOWN) return e->d_type == DT_DIR;
#endif
    path_of(k, e->d_name, path, sizeof path);
    if ((d = opendir(path))) closedir(d);
    return d != NULL;
}
static void add_folder(struct movie_folder *root, const char *file)      /* behind its root, by name */
{
    struct movie_folder *at = g_dir + g_dirs;
    if (root->in) return;                                      /* one level is enough */
    if (at - root > MOVIE_SUBS || strlen(file) >= sizeof at->file) { xrr_log("MOVIE a folder in %s is left out: %s", root->file, at - root > MOVIE_SUBS ? "there are 6 already" : "its name is too long"); return; }
    for (g_dirs++; at > root + 1 && strcasecmp(at[-1].file, file) > 0; at--) *at = at[-1];
    memset(at, 0, sizeof *at); at->in = root; at->clips = root->clips;
    snprintf(at->file, sizeof at->file, "%s", file); snprintf(at->name, sizeof at->name, "%.23s", file);
}
static void look_into(struct movie_folder *k)
{
    char path[560]; DIR *d;
    path_of(k, "", path, sizeof path); k->first = g_n;
    d = opendir(path);
    for (struct dirent *e; d && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;                     /* "._name": what a Mac leaves */
        if (is_folder(k, e)) add_folder(k, e->d_name); else add(k, e->d_name);
    }
    if (d) closedir(d);
}
static void look_through(const char *name, int clips)          /* also when it is not there: the page says how to fill it */
{
    struct movie_folder *root = &g_dir[g_dirs++];
    memset(root, 0, sizeof *root); root->clips = clips; g_most = g_n + MOVIES_MOST;
    snprintf(root->file, sizeof root->file, "%s", name); snprintf(root->name, sizeof root->name, "%s", name);
    look_into(root);
    for (struct movie_folder *k = root + 1; k < g_dir + g_dirs; k++) look_into(k);
}
static int movies_init(void)
{
    char b[1]; int films = 0, clips = 0;
    g_n = g_dirs = g_over = 0;
    if (savelog_read("ExtendRR.txt", b, 1, g_stick, sizeof g_stick) < 0) return 0;
    look_through("MOVIES", 0);
    if (xrr_clip_count && !(xrr_left_out && xrr_left_out("clips"))) look_through("CLIPS", 1);
    for (int i = 0; i < g_n; i++) if (!movie_list_of[i].bad) { if (movie_list_of[i].whole) clips++; else films++; }
    if (g_n) xrr_log("MOVIE %d films and %d clips, %d more do not play, %d are too many", films, clips, g_n - films - clips, g_over);
    return 0;
}
static void movies_poll(void) { if (g_n) movie_play_poll(); }
static void movies_live(int on) { if (!on) movies_poll(); }      /* that ends a film. Without a live() the menu could not switch it */
const xrr_module xrr_mod_movies = { .name = "movies", .init = movies_init, .poll = movies_poll, .dynamic = 1, .live = movies_live };
