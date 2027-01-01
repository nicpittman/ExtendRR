/* term_files.c -- ExtendRR: the terminal's explorer, command `files`: two panes, as the good old file managers (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the left a folder, on the right what the cursor stands on as soon as the knob rests. TURN moves, PUSH goes into a folder or opens a
 * file (term_view.c), BACK goes one folder up with the cursor on the one we came from. Whoever leaves it is in that folder: it is cd done
 * by hand. Nothing is read here: Look inside's reader does it, one question at a time, and the newest one counts.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../lookinside/li_what.h"
#include "term.h"

#define ROWS 22                                  /* of names, under the path and the places */
#define LEFT 38                                  /* columns of the left side */
#define RIGHT 40                                 /* the right one begins here */
#define REST_MS 180                              /* the knob rests: now it looks */
#define F (&tt->fx)
enum { ASK_NONE, ASK_GO, ASK_LOOK, ASK_TAG, ASK_FILE };      /* tt->fx.ask */

static const char *const PLACE[8] = { "stick 1", "stick 2", "ExtendRR_LOG", "home", "system" };
const char *tt_files_place_name(int k) { return k >= 0 && k < 8 ? PLACE[k] : NULL; }

int tt_put(tt_cell *row, int at, int to, int col, const char *t)
{
    for (; *t && at < to; t++, at++) row[at] = (tt_cell){ (uint8_t)*t, (uint8_t)col };
    return at;
}
static int join(char out[LI_PATH], const char *dir, const char *name)
{
    size_t n = strlen(dir), k = strlen(name);
    if (n + k + 2 > LI_PATH) return 0;
    memmove(out, dir, n);
    if (n && out[n - 1] != '/') out[n++] = '/';
    memcpy(out + n, name, k + 1);
    return 1;
}
static const char *last_of(const char *path) { const char *s = strrchr(path, '/'); return s ? s + 1 : path; }
static int dots(void)  { return strcmp(F->dir, "/") != 0; }      /* there is a ".." */
static int names(void) { return F->there ? tt->names.n + dots() : 0; }
static int under(void) { return F->there && F->cur >= dots() && F->cur < names() ? F->cur - dots() : -1; }      /* the name the cursor is on */
const char *tt_reason(int word)
{
    static const char *const WHY[] = { "", "The file is gone", "The system refuses access", "A link to another place. Links are not followed", "A device or a pipe. These are never opened", "A system file. Not opened here",
                                       "Another kind of disk. Reading it can slow down the player", "The file has just changed. Try again", "The name of this place is too long" };
    return WHY[word > 0 && word < (int)(sizeof WHY / sizeof *WHY) ? word : LI_CANNOT];
}
static int ask(int why, int what, const char *path, uint32_t at)
{
    F->ask = why;
    if (!tt_ask(what, path, at)) return 1;
    F->ask = ASK_NONE; tt_note("no answer. Remove the stick, or switch the power off and on");
    return 0;
}
static void forget(void) { if (F->ask) { li_forget(); tt->asked = 0; F->ask = ASK_NONE; } }
static void go_to(const char *path, const char *find)
{
    memmove(F->to, path, strlen(path) + 1);
    if (find) snprintf(F->find, sizeof F->find, "%s", find); else F->find[0] = 0;
    ask(ASK_GO, LI_LIST, F->to, LI_SIZES | (uint32_t)tt_lists(F->to));
}
static void see(void)                            /* the cursor stays on the screen, and looks when the knob rests */
{
    int n = names();
    F->cur = F->cur >= n ? n - 1 : F->cur; if (F->cur < 0) F->cur = 0;
    if (F->cur < F->top) F->top = F->cur;
    if (F->cur >= F->top + ROWS) F->top = F->cur - ROWS + 1;
    F->look = 0; F->moved = xrr_now_ms();
}
static void nowhere(const char *why)             /* the place is not there: the left side stays as it is, or it is home */
{
    tt_note(why); F->through = F->hunt = 0; F->look = 0; F->moved = xrr_now_ms();
    if (F->there) return;
    if (strcmp(F->to, XRR_DIR) && strcmp(F->to, "/")) go_to(XRR_DIR, NULL); else if (strcmp(F->to, "/")) go_to("/", NULL);
}
static void stick(int k) { char p[LI_PATH]; F->through = k; snprintf(p, sizeof p, "%.900s/usb%d", rrp_media_root(), k); go_to(p, NULL); }
static void arrive(void)                         /* tt->a is the folder F->to */
{
    const struct li_answer *a = &tt->a; char no[48]; int log = 0;
    F->look = 0;
    if (F->through && !a->word && a->n == 1 && li_type(a, 0) == LT_DIR && join(F->to, F->to, li_name(a, 0))) { F->through = 0; go_to(F->to, NULL); return; }
    for (int i = 0; F->hunt && !a->word && i < a->n; i++) log |= li_type(a, i) == LT_DIR && !strcmp(li_name(a, i), "ExtendRR_LOG");
    if (F->hunt && !log) { if (F->hunt == 1) { F->hunt = 2; stick(2); } else nowhere("no ExtendRR_LOG on a stick yet. The first save creates it"); return; }
    if (F->hunt) { F->hunt = 0; F->through = 0; if (join(F->to, F->to, "ExtendRR_LOG")) go_to(F->to, NULL); return; }
    if (F->through && (a->word || !a->n)) { snprintf(no, sizeof no, "there is no stick in USB %d", F->through); nowhere(no); return; }
    F->through = 0;
    if (a->word) { nowhere(tt_reason(a->word)); return; }
    memcpy(&tt->names, a, sizeof tt->names);
    memcpy(F->dir, F->to, sizeof F->dir); F->there = 1;
    F->cur = dots(); F->top = 0;
    for (int i = 0; F->find[0] && i < a->n; i++) if (!strcmp(li_name(a, i), F->find)) { F->cur = i + dots(); F->top = F->cur - ROWS / 2 > 0 ? F->cur - ROWS / 2 : 0; }
    see();
}
static void up(void)
{
    char to[LI_PATH], was[256];
    memcpy(to, F->dir, sizeof to); snprintf(was, sizeof was, "%.255s", last_of(to));
    char *s = strrchr(to, '/');
    if (s) s[s == to] = 0;
    go_to(to[0] ? to : "/", was);
}
static void look(void)                           /* what does the cursor stand on? */
{
    char p[LI_PATH]; int i = under(), type;
    F->look = 0;
    if (i < 0 || (type = li_type(&tt->names, i)) == LT_OTHER || !join(p, F->dir, li_name(&tt->names, i))) return;
    ask(ASK_LOOK, type == LT_DIR ? LI_LIST : LI_FILE, p, type == LT_DIR ? LI_SIZES : 0);
}
static void push(void)
{
    int i = under(), type;
    if (F->there && !F->cur && dots()) { up(); return; }
    if (i < 0) return;
    type = li_type(&tt->names, i);
    if (type == LT_LINK || type == LT_OTHER) { tt_note(tt_reason(type == LT_LINK ? LI_IS_LINK : LI_SPECIAL)); return; }
    if (!join(type == LT_DIR ? F->to : F->file, F->dir, li_name(&tt->names, i))) { tt_note(tt_reason(LI_TOO_DEEP)); return; }
    F->through = F->hunt = 0;
    if (type != LT_DIR) { forget(); F->have = F->look && !tt->a.word && !tt->a.at; tt_view_open(); return; }
    F->find[0] = 0;
    if (F->look && !tt->a.word) arrive(); else go_to(F->to, NULL);      /* the right side has read it already */
}

/* ---- what the terminal calls ---- */
int go_files(int why)
{
    if (why == TS_START) {
        char dir[LI_PATH];
        F->there = F->ask = F->look = F->open = F->acts = F->through = F->hunt = F->cur = F->top = 0;
        memcpy(dir, tt_cwd, sizeof dir); go_to(dir, F->find);
        return 1;
    }
    if (F->open) { if (why == TS_ANSWER) { F->ask = ASK_NONE; tt_view_answer(); } else if (why == TS_PUSH) tt_view_push(); return 1; }
    if (why == TS_PUSH) push();
    if (why == TS_ANSWER) {
        int was = F->ask; F->ask = ASK_NONE;
        if (was == ASK_GO) arrive();
        else {
            const struct li_answer *a = &tt->a; uint32_t more;
            F->look = 1; F->facts[0] = 0;
            if (a->what != LI_FILE || a->word || !(a->binary || a->at)) return 1;
            more = li_what(a->path, a->text, a->got, a->at, a->size, F->facts, sizeof F->facts);
            if (more && was == ASK_LOOK) ask(ASK_TAG, LI_FILE, a->path, more);      /* behind the tag, one piece more */
        }
    }
    if (why == TS_TICK && F->there && !F->ask && !F->look && F->moved && xrr_now_ms() - F->moved >= REST_MS) { F->moved = 0; look(); }
    return 1;
}
void tt_files_turn(int d)
{
    if (F->open) { tt_view_turn(d); return; }
    int n = names(), to = F->cur + d;
    to = to >= n ? n - 1 : to; if (to < 0) to = 0;
    if (to == F->cur) return;
    if (F->ask == ASK_LOOK || F->ask == ASK_TAG) forget();
    F->cur = to; see();
}
int tt_files_back(void)
{
    if (F->open) { if (F->acts) F->acts = 0; else { forget(); F->open = F->have = 0; see(); } return 1; }
    if (F->ask == ASK_GO && F->there) { forget(); F->through = F->hunt = 0; return 1; }
    if (!F->there || !dots()) return 0;
    up();
    return 1;
}
void tt_files_leave(void)                        /* the prompt is where we are */
{
    int i = under();
    if (F->there) memcpy(tt_cwd, F->dir, sizeof tt_cwd);
    snprintf(F->find, sizeof F->find, "%s", i < 0 ? "" : li_name(&tt->names, i));
    F->ask = ASK_NONE;
}
void tt_files_place(int k)
{
    if (!tt_files_place_name(k)) return;
    forget(); F->open = F->have = F->acts = F->through = F->hunt = 0;
    if (k < 2) stick(k + 1);
    else if (k == 2) { F->hunt = 1; stick(1); }
    else go_to(k == 3 ? XRR_DIR : "/", NULL);
}

/* ---- the picture ---- */
static void name_row(tt_cell *row, int from, int to, const struct li_answer *a, int i, int on)
{
    char b[256], s[16] = ""; int type = li_type(a, i), n = tt_plain(li_name(a, i), b, sizeof b - 1);
    int col = type == LT_DIR ? TC_BLUE : type == LT_LINK ? TC_CYAN : type == LT_FILE ? TC_TEXT : TC_AMBER, at = from;
    if (type == LT_FILE && i < a->nst) snprintf(s, sizeof s, "%s", a->st[i].size < 1000 ? "" : tt_kb((uint64_t)a->st[i].size / 1024));
    if (type == LT_FILE && i < a->nst && a->st[i].size < 1000) snprintf(s, sizeof s, "%d", (int)a->st[i].size);
    if (type != LT_FILE) { b[n] = type == LT_DIR ? '/' : type == LT_LINK ? '@' : '='; b[n + 1] = 0; n++; }
    int room = to - from - (s[0] ? (int)strlen(s) + 1 : 0);
    if (n > room) { b[room - 1] = '~'; b[room] = 0; }
    if (on) for (int c = from - 1; c < to + 1; c++) row[c] = (tt_cell){ ' ', TC_BAR + TC_GREEN };
    at = tt_put(row, at, to, on ? TC_BAR + TC_GREEN : col, b);
    if (s[0]) tt_put(row, to - (int)strlen(s), to, on ? TC_BAR + TC_GREEN : TC_DIM, s);
}
static int counted(const struct li_answer *a, int type) { int n = 0; for (int i = 0; i < a->n; i++) n += li_type(a, i) == type; return n; }
static int head(tt_cell (*to)[TT_COLS], int r, const char *name)         /* on the right: a name, on two rows if it is long */
{
    char b[256]; int n = tt_plain(name, b, sizeof b), wide = TT_COLS - RIGHT;
    tt_put(to[r++], RIGHT, TT_COLS, TC_WHITE, b);
    if (n > wide) tt_put(to[r++], RIGHT, TT_COLS, TC_WHITE, b + wide);
    return r;
}
static void about(tt_cell (*to)[TT_COLS])        /* the right side, rows 2 .. 23 */
{
    const struct li_answer *a = &tt->a; char b[400], date[32]; int i = under(), r = 2, deck, type;
    if (!F->there) return;
    if (i < 0) {
        r = head(to, r, F->cur ? "" : dots() ? "One folder up" : "Empty folder");
        snprintf(b, sizeof b, "in here: %d folders, %d files%s", counted(&tt->names, LT_DIR), counted(&tt->names, LT_FILE), tt->names.more || tt->names.all > tt->names.n ? ", and more" : "");
        tt_put(to[r], RIGHT, TT_COLS, TC_DIM, b);
        return;
    }
    type = li_type(&tt->names, i);
    r = head(to, r, li_name(&tt->names, i));
    if (type == LT_OTHER) { tt_put(to[r], RIGHT, TT_COLS, TC_AMBER, "a device or a pipe"); return; }
    if (!F->look) { if (li_waits(&deck) > 400) tt_put(to[r], RIGHT, TT_COLS, TC_DIM, deck ? "a deck is loading and has priority" : "reading"); return; }
    if (a->word == LI_IS_LINK) { r = tt_put(to[r], RIGHT, TT_COLS, TC_CYAN, "a link to") ? r + 1 : r; tt_plain(a->what == LI_LIST ? "another place" : a->text, b, sizeof b); tt_put(to[r], RIGHT, TT_COLS, TC_CYAN, b); return; }
    if (a->word) { snprintf(b, sizeof b, "%s", tt_reason(a->word)); r += 1; for (char *p = b; *p && r < 6;) { int n = (int)strlen(p); if (n > TT_COLS - RIGHT) { n = TT_COLS - RIGHT; while (n > 1 && p[n] != ' ') n--; } char c = p[n]; p[n] = 0; tt_put(to[r++], RIGHT, TT_COLS, TC_AMBER, p); p += n + (c != 0); } return; }
    if (type == LT_DIR) {
        int rows = 2 + ROWS - r - 2, n = a->n <= rows ? a->n : rows - 1;
        snprintf(b, sizeof b, "%d folders, %d files%s", counted(a, LT_DIR), counted(a, LT_FILE), a->more || a->all > a->n ? ", and more" : "");
        tt_put(to[r], RIGHT, TT_COLS, TC_DIM, a->n ? b : "empty folder"); r += 2;
        for (int k = 0; k < n; k++) name_row(to[r++], RIGHT, TT_COLS, a, k, 0);
        if (n < a->n) { snprintf(b, sizeof b, "and %d more", a->n - n); tt_put(to[r], RIGHT, TT_COLS, TC_DIM, b); }
        return;
    }
    if (a->mtime) li_date(a->mtime, date, sizeof date); else date[0] = 0;
    if (a->size >= 10000) snprintf(b, sizeof b, "%s   %s", tt_kb((uint64_t)a->size / 1024), date); else snprintf(b, sizeof b, "%d bytes   %s", (int)(a->size > 0 ? a->size : a->got), date);
    tt_put(to[r], RIGHT, TT_COLS, TC_DIM, b); r += 2;
    if (!a->got) { tt_put(to[r], RIGHT, TT_COLS, TC_DIM, "an empty file"); return; }
    if (!a->binary && !a->at) { for (int k = 0; r < 2 + ROWS && k < a->got;) { k += tt_line(a->text + k, a->got - k, TT_COLS - RIGHT, to[r++] + RIGHT, TC_TEXT); while (k < a->got && a->text[k - 1] != '\n') k++; } return; }
    snprintf(b, sizeof b, "%s", F->facts);
    for (char *p = b, *e; *p; p = e) { e = p + strcspn(p, "\n"); if (*e) *e++ = 0; tt_put(to[r++], RIGHT, TT_COLS, TC_GREEN, p); }
    if (!F->facts[0]) { tt_put(to[r], RIGHT, TT_COLS, TC_AMBER, "not a text file. The first bytes:"); r += 2; for (int k = 0; k < 10 && k * 8 < a->got; k++) tt_view_hex(to[r++] + RIGHT, a->text + k * 8, a->got - k * 8, 8, 0); }
}
void tt_files_draw(tt_cell (*to)[TT_COLS])
{
    char b[LI_PATH + 8], n[40]; int at = 1, len, room;
    if (F->open) { tt_view_draw(to); return; }
    for (int c = 0; c < TT_COLS; c++) to[0][c] = (tt_cell){ ' ', TC_BAR + TC_BLUE };
    tt_plain(tt_short(F->there ? F->dir : F->to), b, sizeof b); len = (int)strlen(b);
    n[0] = 0; if (F->there) snprintf(n, sizeof n, "%d of %d%s", under() + 1, tt->names.n, tt->names.more || tt->names.all > tt->names.n ? ", and more" : "");
    room = TT_COLS - 4 - (int)strlen(n);
    if (len > room) at = tt_put(to[0], at, TT_COLS, TC_BAR + TC_BLUE, "...");
    tt_put(to[0], at, TT_COLS, TC_BAR + TC_BLUE, len > room ? b + len - room + 3 : b);
    tt_put(to[0], TT_COLS - 1 - (int)strlen(n), TT_COLS, TC_BAR + TC_BLUE, n);
    at = tt_put(to[1], 1, TT_COLS, TC_DIM, "SHIFT + pad ");
    for (int k = 0; k < 8; k++) if (PLACE[k]) { char d[2] = { (char)('1' + k % 4), 0 }; at = tt_put(to[1], at + 1, TT_COLS, TC_BAR + (k < 4 ? TC_GREEN : TC_AMBER), d); at = tt_put(to[1], at + 1, TT_COLS, k < 4 ? TC_GREEN : TC_AMBER, PLACE[k]) + 1; }
    for (int r = 0; r < ROWS; r++) {
        int i = F->top + r;
        to[2 + r][LEFT] = (tt_cell){ '|', TC_DIM };
        if (i >= names()) continue;
        if (i < dots()) { int on = !F->cur; for (int c = 0; on && c < LEFT; c++) to[2][c] = (tt_cell){ ' ', TC_BAR + TC_GREEN }; tt_put(to[2], 1, LEFT, on ? TC_BAR + TC_GREEN : TC_BLUE, "../"); }
        else name_row(to[2 + r], 1, LEFT - 1, &tt->names, i - dots(), i == F->cur);
    }
    if (F->there && !tt->names.n) tt_put(to[2 + dots()], 1, LEFT, TC_DIM, "empty folder");
    if (!F->there) tt_put(to[2], 1, LEFT, TC_DIM, "reading");
    about(to);
}
