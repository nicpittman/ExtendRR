/* trackmem.h -- ExtendRR: MODS menu > More > Track Memory: your own notes for a song, shown when it loads.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Ready words, a rating, a suggested trim, "great with" the song of the other deck, and where the vocal starts or where to mix out.
 * It only says it: no fader, trim, EQ or effect is ever moved by it. rekordbox's files are never touched.
 *
 * A song is known by its title and artist, so the note is there from every stick. Two songs with the same title and artist share it.
 */
#ifndef XRR_TRACKMEM_H
#define XRR_TRACKMEM_H
#include <stddef.h>
#include <stdint.h>

#define TM_NO_TRIM (-100)
#define TM_TRIM_MOST 9                           /* dB, up and down */
#define TM_WORDS 16
enum { TM_SONGS = 2000, TM_BYTES = 1024 * 1024 };
struct tm_rec {
    char title[96], artist[64];
    char with[128];                              /* "Title, Artist"; "" = none */
    char other[64];                              /* what a later version wrote here: kept as it is */
    uint32_t words;                              /* bits of tm_word */
    int vocal, out;                              /* seconds into the song, -1 = none */
    int8_t trim; uint8_t stars, changed;         /* TM_NO_TRIM; 0 = none .. 5; changed: not on the stick yet */
    uint8_t early;                               /* begun before the stick was read: what is empty here may be in its old note (tm_fill) */
};
struct tm_set { struct tm_rec *r; int n, room; unsigned number; };       /* number: of the save it came from */
extern const char *const tm_word[TM_WORDS];      /* as in the file, small letters */

/* ---- tm_note.c: in memory ---- */
void tm_clean(char *o, size_t n, const char *t);                         /* as it stands in the file */
void tm_blank(struct tm_rec *r, const char *title, const char *artist);
int  tm_is_blank(const struct tm_rec *r);
void tm_fill(struct tm_rec *r, const struct tm_rec *old);                /* an early one: what it has not is taken from the old note, NULL = there is none. It is a whole one then */
struct tm_rec *tm_find(const struct tm_set *s, const char *title, const char *artist);
int  tm_set_put(struct tm_set *s, const struct tm_rec *r);               /* 0, or TM_NO_MEMORY, TM_MANY */
void tm_free(struct tm_set *s);

/* ---- tm_file.c: the file. No thread, no player: tests/host_trackmem_test.c runs it over a made-up stick that loses its power ---- */
enum { TM_OK, TM_NO_FILE, TM_COPY, TM_PARTS,     /* read: whole; there is none; the last good copy; no whole one, only the lines that could be read */
       TM_BUSY_ERR = -1, TM_READ_ERR = -2, TM_NEWER = -3, TM_NO_MEMORY = -4, TM_FULL = -5, TM_LOCKED = -6, TM_WRITE_ERR = -7, TM_MANY = -8 };
int  tm_load(int dir, struct tm_set *s);         /* from the root folder of a stick */
int  tm_save(int dir, const struct tm_set *changes, struct tm_set *all); /* what is on the stick with the changed ones put in; all = that. TM_OK = it is there */

/* ---- tm_run.c: the thread, the decks, the line. Any thread ---- */
enum { TMS_NONE, TMS_READS, TMS_READY, TMS_SAVES, TMS_SAVED, TMS_NO_STICK, TMS_FAILED };
int  tm_on(void);
int  tm_state(int *why);                         /* why: TM_ of the last one */
int  tm_song(int deck, char *title, char *artist, size_t n);             /* deck 0 / 1: 1 = loaded and known, 0 = none, -1 = not in a library read so far */
int  tm_get(const char *title, const char *artist, struct tm_rec *o);    /* 1 = there is a note, 0 = o is a blank one */
int  tm_put(const struct tm_rec *r);             /* into memory only. 0, or TM_: TM_BUSY_ERR while it is saved */
int  tm_unsaved(void);
void tm_need(void);                              /* the page opens: the stick's notes are read, if they are not here yet */
int  tm_begin_save(void);                        /* the only thing that ever writes. 0 = begun */
void tm_says(const struct tm_rec *r, char *words, size_t nw, char *plain, size_t np);     /* the line: at most 28 and 62 letters */

#endif
