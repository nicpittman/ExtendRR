/* li_view.h -- ExtendRR: Look inside, what the page (li_page.c) and its three helpers share: li_text.c, a text; li_raw.c, a file byte by
 * byte; and li_peek.c, what the cursor stands on. All of it on the menu thread. They ask the reader by themselves (li_ask); its answers go through the page.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef LI_VIEW_H
#define LI_VIEW_H
#include "../../ui/ui.h"
#include "li.h"

struct li_ground { const ui_surface *s; int x, y, w, h; };

/* li_page.c */
const char *li_clean(const char *t);             /* a name as it can be shown: what is no letter of UTF-8 becomes a question mark */
const char *li_size_text(int64_t n);             /* "47 KB" */

/* li_text.c. f: the last answer of the page about this file. Which piece of it is there does not matter: it asks for the one it needs */
struct li_text {
    const char *path; int any;                   /* any: it is no text. What can be read of it, and dots */
    uint32_t row, bottom; int to;                /* the first byte on the screen, the first one below it */
    int line, all, known; uint32_t known_at;     /* the number of the line at row, how many there are; 0 = nobody knows. The last number that was known, and where */
    int asked, dead, w, rows; long moved;
};
/* A piece of text in rows of that width: draws them (s NULL: does not), and returns how many bytes it took */
int  li_row(const ui_surface *s, int x, int y, int w, const char *t, int n, int any);
int  li_lay(const ui_surface *s, int x, int y, int w, int rows, const char *t, int n);
void li_text_open(struct li_text *T, const char *path, int any, uint32_t at);      /* at the line this byte is in. path stays the page's */
void li_text_again(struct li_text *T);           /* the page was away: nothing is asked for any more, the place stays */
void li_text_room(struct li_text *T, const struct li_answer *f, int w, int h);
int  li_text_turn(struct li_text *T, const struct li_answer *f, int d, int fast);      /* a line; fast: a page. 1 = draw again */
int  li_text_jump(struct li_text *T, const struct li_answer *f, int d);      /* a page, in a long file a tenth of it */
int  li_text_tick(struct li_text *T, long now, const struct li_answer *f);       /* asks for the next piece before it is needed. 1 = draw again */
void li_text_answer(struct li_text *T, const struct li_answer *f);
int  li_text_asked(const struct li_text *T);
int  li_text_here(const struct li_text *T, const struct li_answer *f);           /* what is on the screen is in f */
int  li_text_more(const struct li_text *T, const struct li_answer *f);           /* there is something to scroll to */
uint32_t li_text_at(const struct li_text *T);
void li_text_draw(struct li_text *T, const struct li_ground *g, const struct li_answer *f);

/* li_busy.c: Processor and Memory. The page asks LIVE once a second and hands the answer on */
void li_busy_open(void);                         /* one of the two is on the screen ... */
void li_busy_close(void);                        /* ... and not any more. The last minute stays */
void li_busy_sample(const struct li_answer *f, long now);
void li_busy_cpu(const struct li_ground *g, const struct li_answer *f);
void li_busy_mem(const struct li_ground *g, const struct li_answer *f);

/* li_peek.c: the names of a file's parts, and how large each is */
void li_parts_draw(const ui_surface *s, int x, int y, int w, int h, const struct li_part *part, int parts);

/* li_raw.c. f: the last answer of the page about this file */
void li_raw_open(const char *path, const struct li_part *part, int parts, const char *is, uint32_t at);      /* from that byte on; the parts stay the page's. is: what the file is, "" = no name for it */
int  li_raw_at(uint32_t *at);                    /* its first byte on the screen; returns 1 = somebody went there by hand */
int  li_raw_turn(int d, int fast);               /* a page; fast: a hundredth of the file at least. 1 = draw again */
int  li_raw_part(int d);                         /* to the next part, or a tenth of the file if it has none */
int  li_raw_tick(long now, const struct li_answer *f);       /* asks for what is on the screen, when the knob rests. 1 = draw again */
void li_raw_answer(const struct li_answer *f);
int  li_raw_asked(void);
void li_raw_draw(const struct li_ground *g, const struct li_answer *f);

/* li_peek.c. The page lends it a place for the answer, f, which it uses only for this as long as a folder is shown */
void li_peek_off(int other);                     /* the cursor moved; other: it is another folder */
int  li_peek_tick(long now, const char *dir, const struct li_answer *l, int cur);      /* asks, when the knob rests */
int  li_peek_asked(void);
void li_peek_answer(const struct li_answer *f);
void li_peek_up(const struct li_ground *g, const struct li_answer *l);           /* the cursor is on "..": what is in this folder, l */
int  li_peek_folder(void);                       /* 1 = f is the folder under the cursor, all of it: PUSH need not read it again */
void li_peek_draw(const struct li_ground *g, const struct li_answer *f, const char *name, int type);      /* on the right of a wide ground, or in two lines */
#endif
