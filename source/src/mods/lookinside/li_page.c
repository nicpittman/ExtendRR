/* li_page.c -- ExtendRR: MODS menu > More > Logs and tests > Look inside: the page (see li.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h. TURN moves, or goes through a text; PUSH opens; BACK goes up, from the first list back to the
 * row in the menu; SHIFT + BACK leaves the menu, as everywhere in it. What is a text is shown as one at once, whatever its name is
 * (li_text.c), anything else as what it is (li_what.c) and which parts it has (li_parts.c). PUSH in a file is the other view of it: every
 * byte (li_raw.c), and the text again; of a file that is none, what can be read in it. What the cursor rests on shows what is
 * in it (li_peek.c), beside the list or under it; of a stick how large and how full it is. Processor and Memory are li_busy.c. Beside a file stands its size, on top what all files here have together. The reader's answers come when they come: until then the page says that it waits, and BACK works.
 * Nothing runs while the page is closed. It opens again where it was left.
 *
 * The same page once more is the File browser (Logs and tests, above the Terminal): it begins with the two sticks and goes straight into
 * the one that is chosen. Each of the two stays where it was left.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "../../platform/meminfo.h"
#include "li_what.h"
#include "../../ui/ui.h"
#include "../../ask/page.h"
#include "li_view.h"
#include "../../ask/tips.h"
XRR_MAY_LACK(xrr_tips_empty);

#define ROW_H   21
#define TOP     20                               /* under the line that says where we are */
#define BIG_H   46                               /* a start place */
#define TEXT_Y  40                               /* a file's own two lines, then what it is */
#define SIZE_W  84                               /* the sizes stand in this much */
#define LEFT    376                              /* of a wide ground (page.h) the list has this much, and what the cursor is on the rest */
#define UNDER   40                               /* of a small one it has two lines below the list */

enum { START, LIST, FILE_, CPU, MEM, BYTES };
enum { AT_CPU, AT_MEM, AT_STICKS, AT_PLAYER, AT_OWN, AT_USB1, AT_USB2 };
static const struct place { const char *name, *help; int view; } PLACE[] = {
    { "Processor",     "How busy each core is, and the temperature", CPU },
    { "Memory",        "What uses it, and how much is free", MEM },
    { "Sticks",        "What is on USB 1 and USB 2", LIST },
    { "The player",    "The files of its system", LIST },
    { "ExtendRR files",  "ExtendRR files in memory, and the log", LIST },
    { "USB 1",         "The folders and files on this stick", LIST },
    { "USB 2",         "The folders and files on this stick", LIST },
};
static const uint8_t ORDER[2][5] = { { AT_CPU, AT_MEM, AT_STICKS, AT_PLAYER, AT_OWN }, { AT_USB1, AT_USB2, AT_PLAYER, AT_OWN } };
static int g_files;                              /* 1: this is the File browser */
static struct browsed {
    int view, place, cur, top;                   /* place: AT_, the row of the start list; cur, top: in the folder, -1 = the row ".." */
    int raw, any, tag, parts;                    /* FILE_: 1 = no text; 1 = and all the same what can be read in it; the second look, behind a long tag, is asked for; how many parts it has */
    char facts[200];                             /* what the file is, "" = nobody knows */
    struct li_part part[LI_PARTS];
    int64_t size; uint32_t mtime;
    int have, dead;                              /* the answer is here; no reader is left */
    size_t base;                                 /* this much of path is the start place: BACK does not go above it */
    char path[LI_PATH], find[256];               /* where we are or want to be; the name the cursor should be on */
    struct li_text text;                         /* FILE_: where we are in it */
    long live;                                   /* the last LIVE question */
    int through;                                 /* a stick is one folder in its socket's: straight on into that */
    int lost;                                    /* the other page was open since: L is not this one's folder any more */
} PP[2] = { { 0 }, { .place = AT_USB1 } };
#define P (PP[g_files])
static struct li_answer L, F;                    /* the folder, and the file or the numbers; while the folder is shown, what the cursor is on */

/* ---- the player's side of the reader ---- */
int li_deck_loads(void)
{
    uint32_t st, id; int kind;
    for (int d = 0; d < 2; d++) if (!rrp_deck_rec(d, &st, &kind, &id) && st == RRP_DECK_LOADING) return 1;
    return 0;
}
void li_thread_begins(void) { xrr_thread_tag("look", "xrr-look"); xrr_thread_background("LOOKINSIDE"); xrr_thread_io_low(); }

/* ---- where to ---- */
static const char *place_path(int i)
{
    static char root[256];
    const char *base = i == AT_PLAYER ? "/" : i == AT_OWN ? "/dev/shm/extendrr" : rrp_media_root();
    if (i != AT_PLAYER || !xrr_cfg("look_root", root, sizeof root) || root[0] != '/') snprintf(root, sizeof root, "%.240s%s", base, i == AT_USB1 ? "/usb1" : i == AT_USB2 ? "/usb2" : "");      /* look_root: bench */
    return root;
}
static int usb(void) { return P.place == AT_USB1 ? 1 : P.place == AT_USB2 ? 2 : 0; }
static int no_stick(void)                        /* its folder is not there, or empty: 1, 2 */
{ return P.view == LIST && usb() && (!P.base || strlen(P.path) == P.base) && P.have && (L.word == LI_GONE || (!L.word && !L.n)) ? usb() : 0; }
static int at_sticks(void) { return P.view == LIST && P.place == AT_STICKS && (!P.base || strlen(P.path) == P.base); }      /* the first list of Sticks */
static int first(void) { return at_sticks() ? 0 : -1; }          /* the first row of a folder: ".." */
static int text(void) { return P.view == FILE_ && (!P.raw || P.any); }      /* a file is shown as text */
static void ask(void)
{
    uint32_t at = P.view != LIST ? 0 : (uint32_t)!P.base | (at_sticks() ? LI_STICKS : LI_SIZES);
    P.have = P.tag = 0; li_text_again(&P.text);
    if (P.view == LIST) { li_peek_off(1); P.lost = 0; }
    P.dead = li_ask(P.view == LIST ? LI_LIST : P.view != FILE_ ? LI_LIVE : LI_FIRST, P.path, at) != 0;
}
static void to_folder(const char *find) { P.view = LIST; P.cur = P.top = 0; if (find != P.find) snprintf(P.find, sizeof P.find, "%s", find); ask(); }
static void up(void)                             /* from a folder */
{
    char name[256]; char *s = strrchr(P.path, '/');
    if (!P.base || strlen(P.path) <= P.base || !s || (usb() && P.have && L.word == LI_GONE)) { P.view = START; P.base = 0; li_forget(); return; }
    snprintf(name, sizeof name, "%s", s + 1);
    if (s == P.path) s[1] = 0; else *s = 0;
    to_folder(name);
}
static int step(const char *name)                /* path + name; 0 = it is too long */
{
    size_t n = strlen(P.path), m = strlen(name);
    if (n + m + 2 > sizeof P.path) return 0;
    if (n && P.path[n - 1] != '/') P.path[n++] = '/';
    memcpy(P.path + n, name, m + 1);
    return 1;
}
static int name_len(void) { const char *s = strrchr(P.path, '/'); return s ? (int)strlen(s + 1) : 0; }

/* ---- a file ---- */
static ui_surface S;
static int X, Y, W = 376, H = 252;
static int wide(void) { return W >= 700; }
static int rows(void) { return (H - TOP - (wide() ? 0 : UNDER)) / ROW_H; }      /* of a folder */
static int is_picture(void) { return !strncmp(P.facts, "a picture", 9) || !strncmp(P.facts, "a screenshot", 12); }
static int about(void) { return P.facts[0] && (P.parts > 1 || is_picture()); }     /* what it is has a page of its own: a song, an analysis, a picture. Of the others the panel beside the list has said it, and the line over them says it again */
static const char *kind(void)                    /* what it is, in one line; "" = nobody knows */
{
    static char b[sizeof P.facts + 8]; size_t n = 0;
    for (const char *f = P.raw ? P.facts : ""; *f; f++) { if (*f == '\n') b[n++] = ','; b[n++] = *f == '\n' ? ' ' : *f; if (n > sizeof b - 3) break; }
    b[n] = 0;
    return b;
}
static void to_raw(uint32_t at) { li_raw_open(P.path, P.part, P.raw ? P.parts : 0, kind(), at); P.view = BYTES; li_raw_answer(&F); }
static int what(void)                            /* the answer of a file that is no text. 0 = it is not all yet */
{
    uint32_t more;
    if (!P.tag) {
        P.size = F.size; P.mtime = F.mtime; P.facts[0] = 0; P.parts = F.parts; memcpy(P.part, F.part, sizeof P.part);
        more = li_what(P.path, F.text, F.got, 0, F.size, P.facts, sizeof P.facts);
        P.raw = 1;
        if (li_is_wide(F.text, F.got)) { P.any = 1; li_text_open(&P.text, P.path, 1, 0); return 1; }
        if (!about() && !P.any) { to_raw(0); return 1; }      /* a program, or nobody knows it: its bytes at once */
        if (more && !li_ask(LI_FILE, P.path, more)) { P.tag = 1; return 0; }
        return 1;
    }
    if (!F.word) li_what(P.path, F.text, F.got, F.at, F.size, P.facts, sizeof P.facts);      /* else what the first look said */
    F.word = LI_OK; F.size = P.size; F.mtime = P.mtime; P.tag = 0;
    return 1;
}

/* ---- keys ---- */
static void to_bytes(void) { F.word = LI_OK; F.size = P.size; to_raw(text() ? li_text_at(&P.text) : 0); }
static void to_text(void)                        /* from its bytes, at the same place; where nobody has moved, exactly where it was */
{
    uint32_t at; const int went = li_raw_at(&at);
    li_forget(); P.view = FILE_; F.size = P.size; F.mtime = P.mtime;
    if (P.raw && !P.any) { P.any = 1; li_text_open(&P.text, P.path, 1, at); } else if (went) li_text_open(&P.text, P.path, P.any, at);
    li_text_again(&P.text); li_text_room(&P.text, &F, W, H); li_text_answer(&P.text, &F);
}
static void window(int top) { int low = first(); P.top = ui_window(top - low, P.cur - low, rows(), L.n - low) + low; }
static int places(void) { return g_files ? 4 : 5; }
static int place_at(void) { int n = places(), i = 0; while (i < n - 1 && ORDER[g_files][i] != P.place) i++; return i; }
static int page_turn(int d, int fast)
{
    if (P.view == START) { int to = place_at() + d; if (to < 0 || to >= places()) return 0; P.place = ORDER[g_files][to]; return 1; }
    if (P.view == BYTES) return P.have && !F.word && li_raw_turn(d, fast);
    if (P.view == LIST) {
        int to = P.cur + (fast ? 10 * d : d), low = first();
        if (!P.have || L.word || !L.n) return 0;
        to = to < low ? low : to >= L.n ? L.n - 1 : to;
        if (to == P.cur) return 0;
        P.cur = to; window(P.top); li_peek_off(0);
        return 1;
    }
    return P.have && !F.word && text() && li_text_turn(&P.text, &F, d, fast);
}
static int page_shift_turn(int d) { return P.view == BYTES ? P.have && !F.word && li_raw_part(d) : text() ? P.have && !F.word && li_text_jump(&P.text, &F, d) : page_turn(d, 0); }
static int page_push(void)
{
    if (P.view == START) {
        P.through = usb() != 0;
        P.view = PLACE[P.place].view; P.base = 0; P.have = 0; P.live = 0;
        if (P.view == CPU || P.view == MEM) li_busy_open();
        if (P.view == LIST) { snprintf(P.path, sizeof P.path, "%s", place_path(P.place)); to_folder(""); }
        return 1;
    }
    if (P.view == FILE_ && P.have && !F.word) { if (P.any && about()) { P.any = 0; li_forget(); } else to_bytes(); return 1; }
    if (P.view == BYTES && P.have && !F.word) { to_text(); return 1; }
    if (P.view != LIST || !P.have || L.word || P.cur >= L.n) return 0;
    if (P.cur < 0) { if (no_stick()) return 0; up(); return 1; }
    const char *name = li_name(&L, P.cur);
    if (!step(name)) { L.word = LI_TOO_DEEP; return 1; }
    if (li_type(&L, P.cur) == LT_DIR) {
        if (!li_peek_folder() || F.what != LI_LIST || F.word || strcmp(F.path, P.path)) { to_folder(""); return 1; }
        L = F; P.cur = L.n ? 0 : first(); P.top = first(); P.find[0] = 0; P.live = xrr_now_ms(); li_peek_off(1);      /* the cursor stood on it: it is read already */
        return 1;
    }
    if (li_peek_asked()) li_peek_off(0);
    P.view = FILE_; P.raw = P.any = P.parts = 0; F.word = LI_OK; F.got = 0; li_text_open(&P.text, P.path, 0, 0);
    ask();
    return 1;
}
static int page_back(void)
{
    if (P.view == START) return 0;
    if (P.view == LIST) { up(); return 1; }
    if (P.view == FILE_ || P.view == BYTES) {    /* the folder is still here, as it was */
        char *s = P.path + strlen(P.path) - name_len() - 1;
        size_t n = strnlen(s + 1, sizeof P.find - 1);
        memmove(P.find, s + 1, n);
        P.find[n] = 0;
        if (s <= P.path) P.path[1] = 0; else *s = 0;
        if (P.lost) { to_folder(P.find); return 1; }
        P.view = LIST; P.have = 1; li_forget(); li_peek_off(1);
        return 1;
    }
    if (P.view == CPU || P.view == MEM) li_busy_close();
    P.view = START; li_forget();
    return 1;
}
static void page_open(void) { P.live = 0; if (P.view == CPU || P.view == MEM) { P.have = 0; li_busy_open(); } if (P.view == LIST) to_folder(P.find); else if (P.view == FILE_ || P.view == BYTES) { if (P.view == BYTES) P.any = 0; P.view = FILE_; ask(); } }
static void page_close(void) { if (P.view == CPU || P.view == MEM) li_busy_close(); if (P.view == LIST && P.have && !L.word && P.cur >= 0 && P.cur < L.n) snprintf(P.find, sizeof P.find, "%s", li_name(&L, P.cur)); li_peek_off(1); li_leave(); }      /* L is the other one's then */
static void now_is(int files) { if (g_files != files) { PP[0].lost = PP[1].lost = 1; g_files = files; } page_open(); }
static void look_open(void) { now_is(0); }
static void files_open(void) { now_is(1); }
static void page_keys(const char *w[3])
{
    int list = P.view == LIST && P.have && !L.word && L.n, file = P.view == FILE_ && P.have && !F.word;
    int bytes = P.view == BYTES && P.have && !F.word, no = P.view == LIST && P.have && !L.word && P.cur < 0 && !no_stick();
    w[0] = P.view == START || list ? "choose" : file && text() && li_text_more(&P.text, &F) ? "scroll" : bytes ? "page" : NULL;
    w[1] = no ? "one up" : P.view == START || list ? "open" : file ? P.any && about() ? "what it is" : "its bytes" : bytes ? P.raw ? "as text" : "the text" : NULL;
    w[2] = P.view == START ? "back" : P.view == LIST ? "up" : P.view == FILE_ || P.view == BYTES ? "folder" : "places";
}
static int late(long now)                        /* the words for a wait change after a while */
{
    static int waits; int deck, w = P.view == START || P.view == CPU || P.view == MEM ? 0 : (int)(li_waits(&deck) / 500), is = w != waits;
    (void)now; waits = w;
    return is;
}
static int page_tick(long now)
{
    int changed = 0;
    if ((P.view == CPU || P.view == MEM) && (!P.live || now - P.live >= 1000)) { P.live = now; P.dead = li_ask(LI_LIVE, "", 0) != 0; }
    struct li_answer *to = P.view == LIST && !li_peek_asked() ? &L : &F;
    if (P.view == BYTES) {
        if (P.have && li_raw_asked()) { if (li_take(&F)) { li_raw_answer(&F); changed = 1; } }
        else if (P.have) changed = li_raw_tick(now, &F);
    } else if (text() && P.have && !F.word) {
        if (!li_text_asked(&P.text)) return li_text_tick(&P.text, now, &F) | late(now);
        if (!li_take(&F)) return late(now);
        li_text_answer(&P.text, &F);
        return 1;
    } else if (P.view == LIST && li_peek_asked()) { if (li_take(&F)) { li_peek_answer(&F); changed = 1; } }
    else if (P.view == LIST && P.have && !L.word) li_peek_tick(now, P.path, &L, P.cur);
    if (P.view == BYTES || li_peek_asked()) return changed | late(now);
    if (at_sticks() && P.have && !L.word && L.n && P.cur >= 0) snprintf(P.find, sizeof P.find, "%s", li_name(&L, P.cur));      /* looked at again by itself: the cursor stays */
    if (P.view != START && li_take(to)) {
        if (to->what != (P.view == LIST ? LI_LIST : P.view == FILE_ ? LI_FILE : LI_LIVE)) return 0;
        if (P.view == FILE_ && (P.tag || (!F.word && F.binary)) && !what()) return changed;
        if (P.view == FILE_ && !F.binary && !P.tag && !F.word) { if (P.raw) li_text_open(&P.text, P.path, 0, 0); P.raw = P.any = 0; }
        if (P.view == FILE_ && !P.raw && !F.word) { P.size = F.size; P.mtime = F.mtime; }      /* for its bytes, and back */
        if (text() && !F.word) { li_text_room(&P.text, &F, W, H); li_text_answer(&P.text, &F); }
        P.have = 1; changed = 1; if (P.view == LIST) P.live = now;
        if (at_sticks()) { static int64_t in; int64_t is = L.n; for (int i = 0; i < L.nst && i < 8; i++) is = is * 3 + L.st[i].size; if (is != in) li_peek_off(1); in = is; }      /* a stick came or went */
        if (P.view == LIST) {
            if (!P.base && !L.word) { snprintf(P.path, sizeof P.path, "%s", L.path); P.base = strlen(P.path); }
            if (P.through && !L.word && L.n == 1 && li_type(&L, 0) == LT_DIR && step(li_name(&L, 0))) { P.through = 0; P.base = strlen(P.path); ask(); return changed; }
            for (int i = 0; P.find[0] && i < L.n; i++) if (!strcmp(li_name(&L, i), P.find)) { P.cur = i; break; }
            if (P.cur >= L.n || P.cur < first()) P.cur = L.n ? L.n - 1 : first();
            window(P.cur > rows() / 2 ? P.cur - rows() / 2 : first());
        } else if (P.view == CPU || P.view == MEM) li_busy_sample(&F, now);
    }
    if (no_stick() && now - P.live >= 2000) { P.live = now; P.through = 1; P.base = 0; P.cur = 0; snprintf(P.path, sizeof P.path, "%s", place_path(P.place)); li_ask(LI_LIST, P.path, 1 | LI_SIZES); }      /* the same here */
    if (at_sticks() && P.have && now - P.live >= 2000) { P.live = now; li_ask(LI_LIST, P.path, LI_STICKS); }      /* one that is put in now comes by itself */
    return changed | late(now);
}

/* ---- drawing ---- */
#define PUT(x, y, font, t, c) ui_text(&S, x, y, &font, t, c, UI_BLACK)
/* A name as it can be shown: what is no letter of UTF-8 becomes a question mark */
const char *li_clean(const char *t)
{
    static char o[260]; size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)t; *p && n + 5 < sizeof o;) {
        int more = *p < 0x80 ? 0 : *p >= 0xc2 && *p < 0xe0 ? 1 : *p >= 0xe0 && *p < 0xf0 ? 2 : *p >= 0xf0 && *p < 0xf5 ? 3 : -1, k = 1;
        while (k <= more && (p[k] & 0xc0) == 0x80) k++;
        if (more < 0 || k <= more || *p < 32 || *p == 127) { o[n++] = '?'; p++; continue; }
        while (k-- > 0) o[n++] = (char)*p++;
    }
    o[n] = 0;
    return o;
}
#define clean li_clean
static void where(const char *t, const char *right)          /* the line on top. A long place loses its beginning */
{
    int r = X + W, w; char b[LI_PATH + 4];
    if (right[0]) r = ui_text_right(&S, r, Y + 2, &UI_S, right, UI_GREY, UI_BLACK) - UI_GAP;
    w = r - X; snprintf(b, sizeof b, "%s", t);
    const char *s = b;
    while (ui_text_w(&UI_S, s) > w && s[0]) { const char *n = strchr(s + 1, '/'); if (!n) break; s = n; }
    if (s != b) { int x = PUT(X, Y + 2, UI_S, "...", UI_GREY); ui_text_fit(&S, x, Y + 2, r - x, &UI_S, clean(s), UI_WHITE, UI_BLACK); }
    else ui_text_fit(&S, X, Y + 2, w, &UI_S, clean(s), UI_WHITE, UI_BLACK);
    ui_fill(&S, X, Y + TOP - 3, W, 1, UI_LINE);
}
static void message(const char *a, const char *b, uint16_t c)
{
    ui_text_fit(&S, X, Y + 92, W, &UI_B, a, c, UI_BLACK);
    ui_text_fit(&S, X, Y + 116, W, &UI_S, b, UI_GREY, UI_BLACK);
}
static int waiting(int have)                     /* 1 = said so */
{
    int deck; long ms = li_waits(&deck);
    if (P.dead || (text() && P.text.dead)) { message("Nothing answers", "Three reads are still stuck. Take the stick out, or power off and on.", UI_AMBER); return 1; }
    if (have) return 0;
    if (deck) message("A deck is loading", "The deck has priority. This opens after it.", UI_GREY);
    else if (ms > 3000) message("No answer yet", "You can go up and open something else.", UI_AMBER);
    else if (ms > 400) message("Reading", "", UI_GREY);
    return 1;
}
static int trouble(const struct li_answer *a)    /* 1 = there is nothing to show but this */
{
    static const char *const SAY[][2] = { { "", "" },
        { "Not found", "The stick was removed, or the file was deleted." }, { "Cannot be read", "The system refuses access." }, { "A link to another place", "" },
        { "Not a file", "A device or a pipe. These are never opened here." }, { "Not opened", "A system file. Reading it can change something." },
        { "Not opened", "Another kind of disk. Reading it can slow down the player." }, { "The file has just changed", "Go up and open it again." }, { "Too deep", "The path is too long." } };
    char t[300];
    if (!a->word) return 0;
    if (a->word == LI_IS_LINK) { snprintf(t, sizeof t, "It points to %.200s. Links are not followed here.", a->what == LI_FILE && a->text[0] ? clean(a->text) : "somewhere else"); message(SAY[LI_IS_LINK][0], t, UI_AMBER); }
    else message(SAY[a->word][0], SAY[a->word][1], UI_AMBER);
    return 1;
}
static void draw_start(void)
{
    int big = wide(), h = big ? 58 : BIG_H, top = Y + (big ? 0 : 6);      /* over the whole screen a size larger */
    for (int i = 0, at = place_at(); i < places(); i++) {
        const struct place *o = &PLACE[ORDER[g_files][i]];
        int y = top + i * h; ui_ink in = ui_row(&S, X - 6, y, W + 12, h, i == at ? UI_SELECTED : UI_IDLE, 1);
        ui_text(&S, X + 4, y + (big ? 11 : 8), big ? &UI_M : &UI_B, o->name, in.text, in.bg);
        ui_text(&S, X + 4, y + (big ? 34 : 27), big ? &UI_R : &UI_S, o->help, in.sub, in.bg);
        ui_icon(&S, X + W - 4 - ui_icon_w(UI_I_MORE), y + (h - ui_icon_h(UI_I_MORE)) / 2, UI_I_MORE, in.text);
    }
}
const char *li_size_text(int64_t n)
{
    static char t[24]; uint32_t kb = (uint32_t)(n / 1024);
    if (n < 1024) snprintf(t, sizeof t, "%d bytes", (int)n);
    else if (kb < 1024) snprintf(t, sizeof t, "%u KB", (unsigned)kb);
    else if (kb < 1024 * 1024) snprintf(t, sizeof t, "%u.%u MB", (unsigned)(kb / 1024), (unsigned)(kb % 1024 * 10 / 1024));
    else snprintf(t, sizeof t, "%u.%u GB", (unsigned)(kb / 1024 / 1024), (unsigned)(kb / 1024 % 1024 * 10 / 1024));
    return t;
}
#define size_text li_size_text
static void list_up(int w)                       /* the first row */
{
    ui_ink in = ui_row(&S, X - 6, Y + TOP, w + 6, ROW_H, P.cur < 0 ? UI_SELECTED : UI_IDLE, 1);
    ui_icon(&S, X, Y + TOP + (ROW_H - 1 - ui_icon_h(UI_I_FOLDER)) / 2, UI_I_FOLDER, in.sub);
    ui_text(&S, X + 22, Y + TOP + (ROW_H - 1 - UI_R.cap) / 2, &UI_R, "..", in.text, in.bg);
}
static void list_rows(int ROWS, int over)
{
    static const char *const KIND[] = { "", "", "link", "no file" };
    char t[48] = "", in[LI_PATH + 8]; const int nr = usb();
    if (P.have && !L.word) { if (P.cur < 0) snprintf(t, sizeof t, "%d%s", L.n, L.more ? " and more" : ""); else if (L.more || L.all > L.n) snprintf(t, sizeof t, "%d of %d%s", P.cur + 1, L.n, L.more ? ", many more" : ""); else snprintf(t, sizeof t, "%d of %d", P.cur + 1, L.n); }
    int sticks = at_sticks(), socket = no_stick() ? usb() : P.place == AT_STICKS && P.base && strlen(P.path) == P.base + 5 && !strncmp(P.path + P.base, "/usb", 4) ? P.path[P.base + 4] - '0' : 0;      /* 1: in USB 1 */
    int real = strncmp(P.path, "/proc", 5) && strncmp(P.path, "/sys", 4);      /* the system makes those as they are read: no size */
    if (P.have && !L.word && !sticks && real) {  /* how much the files right here have: only when every one of them was asked */
        int64_t sum = 0; int files = 0; size_t n = strlen(t);
        for (int i = 0; i < L.nst; i++) if (li_type(&L, i) == LT_FILE && L.st[i].size > 0) { sum += L.st[i].size; files++; }
        if (files && L.nst == L.n && L.all == L.n) snprintf(t + n, sizeof t - n, ", %s", size_text(sum));
    }
    if (nr) snprintf(in, sizeof in, "USB %d%s", nr, P.base && strlen(P.path) > P.base ? P.path + P.base : "");      /* the stick's own folders, not where the player keeps them */
    { int w = W; W = over; where(sticks ? "Sticks" : nr ? in : P.path, socket && nr ? "" : t); W = w; }
    if (P.have && socket && (nr || (!L.word && !L.n))) { snprintf(t, sizeof t, nr ? "Nothing in USB %d" : "No stick in USB %d", socket); message(t, nr ? "Insert a stick. It opens automatically." : "Insert one, then go up and open this again.", UI_GREY); return; }
    if (waiting(P.have) || trouble(&L)) return;
    const int low = first(), n = L.n - low;      /* ".." is a row, too */
    if (!L.n) { list_up(W); message("Nothing in here", xrr_tips_empty ? xrr_tips_empty(TE_FOLDER_HOW, "") : "", UI_GREY); return; }
    int bar = n > ROWS, w = W - (bar ? UI_SCROLL + 5 : 0);
    for (int i = 0; i < ROWS && P.top + i < L.n; i++) {
        if (P.top + i < 0) { list_up(w); continue; }
        int k = P.top + i, y = Y + TOP + i * ROW_H, type = li_type(&L, k);
        ui_ink in = ui_row(&S, X - 6, y, w + 6, ROW_H, k == P.cur ? UI_SELECTED : UI_IDLE, 1);
        int r = X + w - 6; const char *to = "";
        if (type == LT_DIR) { ui_icon(&S, X, y + (ROW_H - 1 - ui_icon_h(UI_I_FOLDER)) / 2, UI_I_FOLDER, in.text); r -= ui_icon_w(UI_I_MORE); ui_icon(&S, r, y + (ROW_H - 1 - ui_icon_h(UI_I_MORE)) / 2, UI_I_MORE, in.text); }
        else if (li_leads(&L, k)[0]) to = li_leads(&L, k);
        else if (KIND[type][0]) r = ui_text_right(&S, r, y + (ROW_H - 1 - UI_S.cap) / 2, &UI_S, KIND[type], in.sub, in.bg);
        else if (type == LT_FILE && k < L.nst && !sticks && real && L.st[k].size >= 0) r = ui_text_right(&S, r, y + (ROW_H - 1 - UI_S.cap) / 2, &UI_S, size_text(L.st[k].size), in.sub, in.bg);
        const char *name = clean(li_name(&L, k)); char usb[8];
        if (sticks && !strncmp(name, "usb", 3) && name[3] && !name[4]) {
            snprintf(usb, sizeof usb, "USB %c", name[3]); name = usb;
            if (k < L.nst && !L.st[k].size) r = ui_text_right(&S, r - 8, y + (ROW_H - 1 - UI_S.cap) / 2, &UI_S, "no stick in", in.sub, in.bg);
        }
        if (to[0]) { char b[320]; int x = ui_text_fit(&S, X + 22, y + (ROW_H - 1 - UI_R.cap) / 2, (r - X - 22) * 3 / 5, &UI_R, name, in.text, in.bg); snprintf(b, sizeof b, "-> %.300s", clean(to)); ui_text_fit(&S, x + UI_GAP, y + (ROW_H - 1 - UI_S.cap) / 2, r - x - UI_GAP, &UI_S, b, in.sub, in.bg); continue; }
        if (type == LT_FILE && over > W && k < L.nst && real && L.st[k].mtime) {      /* the day, where the name leaves room for it */
            char day[40]; li_date(L.st[k].mtime, day, sizeof day); day[10] = 0;
            const int x = X + w - 6 - SIZE_W - ui_text_w(&UI_S, day);
            if (x < r - UI_GAP && X + 22 + ui_text_w(&UI_R, name) + UI_GAP <= x) { ui_text(&S, x, y + (ROW_H - 1 - UI_S.cap) / 2, &UI_S, day, in.sub, in.bg); r = x; }
        }
        ui_text_fit(&S, X + 22, y + (ROW_H - 1 - UI_R.cap) / 2, r - UI_GAP - X - 22, &UI_R, name, in.text, in.bg);
    }
    if (bar) ui_scroll(&S, X + W - UI_SCROLL, Y + TOP, ROWS * ROW_H - 2, P.top - low, ROWS, n);
    if (L.all > L.n && P.cur == L.n - 1) ui_text_right(&S, X + w - 40, Y + TOP + (P.cur - P.top) * ROW_H + (ROW_H - 1 - UI_S.cap) / 2, &UI_S, "the last one shown", UI_BLACK, UI_SELECT);
}
static void draw_list(void)
{
    struct li_ground g = { &S, X, Y + TOP + rows() * ROW_H + 2, W, UNDER - 2 };
    int full = W, n = rows();
    if (wide()) { W = LEFT; g = (struct li_ground){ &S, X + LEFT + 28, Y + TOP + 4, full - LEFT - 28, H - TOP - 4 }; ui_fill(&S, X + LEFT + 13, Y + TOP, 1, H - TOP - 4, UI_LINE); }
    list_rows(n, full); W = full;
    if (!P.have || L.word || no_stick()) return;
    if (P.cur < 0) { li_peek_up(&g, &L); return; }
    if (!L.n) return;
    char usb[8] = ""; const char *name = li_name(&L, P.cur);
    if (at_sticks() && !strncmp(name, "usb", 3)) snprintf(usb, sizeof usb, "USB %.1s", name + 3);
    li_peek_draw(&g, &F, usb[0] ? usb : li_clean(name), li_type(&L, P.cur));
}
static void draw_file(void)
{
    char t[80], date[60] = "";
    ui_text_fit(&S, X, Y + 2, W, &UI_B, clean(P.path + strlen(P.path) - name_len()), UI_WHITE, UI_BLACK);
    ui_fill(&S, X, Y + TEXT_Y - 6, W, 1, UI_LINE);
    if (waiting(P.have && (!text() || F.word || li_text_here(&P.text, &F))) || trouble(&F)) return;
    if (P.view == BYTES) { li_raw_draw(&(struct li_ground){ &S, X, Y, W, H }, &F); return; }
    if (F.mtime) li_date(F.mtime, date, sizeof date);
    if (F.size < 0) snprintf(t, sizeof t, "Made by the system as it is read"); else snprintf(t, sizeof t, "%s%s%s", size_text(F.size), date[0] ? ", " : "", date);
    { int x = PUT(X, Y + 20, UI_S, t, UI_GREY); if (P.any && kind()[0]) { x = PUT(x, Y + 20, UI_S, ", ", UI_GREY); ui_text_fit(&S, x, Y + 20, X + W - 60 - x, &UI_S, kind(), UI_GREY, UI_BLACK); } }
    if (!F.got && F.end && !F.at) { message("An empty file", "", UI_GREY); return; }
    if (P.raw && !P.any) {                                 /* the kind first, then what else it says */
        char b[sizeof P.facts], *e; int y = Y + TEXT_Y + 14, first = 1;
        memcpy(b, P.facts, sizeof b);
        for (char *p = b; *p; p = e, first = 0, y += 24) { e = p + strcspn(p, "\n"); if (*e) *e++ = 0; ui_text_fit(&S, X, y, W, first ? &UI_B : &UI_R, p, first ? UI_WHITE : UI_GREY, UI_BLACK); }
        if (P.parts > 1) { if (wide()) li_parts_draw(&S, X + LEFT + 24, Y + TEXT_Y + 14, W - LEFT - 24, H - TEXT_Y - 14, P.part, P.parts); else li_parts_draw(&S, X, y + 4, W, Y + H - y - 4, P.part, P.parts); }
        return;
    }
    li_text_draw(&P.text, &(struct li_ground){ &S, X, Y, W, H }, &F);
}
static void draw(const page_pen *p)
{
    S = (ui_surface){ p->px, p->stride, p->y + p->h }; X = p->x; Y = p->y; W = p->w; H = p->h;
    if (P.view == START) draw_start(); else if (P.view == LIST) draw_list(); else if (P.view == FILE_ || P.view == BYTES) draw_file(); else if (!waiting(P.have)) { const struct li_ground g = { &S, X, Y, W, H }; if (P.view == CPU) li_busy_cpu(&g, &F); else li_busy_mem(&g, &F); }
}
static const char *page_row(void) { return P.view == START ? PLACE[ORDER[g_files][place_at()]].name : P.view == LIST ? "a folder" : "a file"; }      /* for the bench. Never a name of somebody's file */
const menu_page xrr_files_page = { "File browser", files_open, page_close, page_turn, page_push, page_back, page_tick, page_keys, draw, page_shift_turn, NULL, NULL, NULL, page_row };
const menu_page xrr_look_page = { "Look inside", look_open, page_close, page_turn, page_push, page_back, page_tick, page_keys, draw, page_shift_turn, NULL };
