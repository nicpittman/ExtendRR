/* li_peek.c -- ExtendRR: Look inside, what the cursor stands on (see li_view.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A folder: how much is in it, and the first names. A file: what it is, which parts it has, or how its text begins. Nothing is read while
 * the knob turns: REST_MS after the last step one question goes to the reader, and the next step takes it back. When an answer takes long
 * (a stick that dies), it does not ask any more in this folder: PUSH still does. A socket of the player has one folder, the stick
 * itself: it looks through to that.
 */
#include "../../core/xrr.h"
#include "li_what.h"
#include "li_view.h"

#define REST_MS 180
#define SLOW_MS 2000
enum { OFF, ASKED, TAG, HERE, NOTHING };         /* TAG: the second look at an MP3, behind its long tag */

static struct {
    int state, slow, through, parts, text; long moved, since; uint32_t mtime;      /* mtime: of a folder, 0 = not known */
    char path[LI_PATH], facts[200];
    struct li_part part[LI_PARTS];
} K;

int li_peek_asked(void)  { return K.state == ASKED || K.state == TAG; }
int li_peek_folder(void) { return K.state == HERE && !K.through; }
void li_peek_off(int other)
{
    if (li_peek_asked()) { if (!other && xrr_now_ms() - K.since > SLOW_MS) K.slow = 1; if (!other) li_forget(); }
    if (other) K.slow = 0;
    K.state = OFF; K.moved = xrr_now_ms();
}
static void ask(int state, int what, uint32_t at) { K.state = li_ask(what, K.path, at) ? NOTHING : state; K.since = xrr_now_ms(); }
int li_peek_tick(long now, const char *dir, const struct li_answer *l, int cur)
{
    int deck, type; size_t n = strlen(dir);
    if (K.state != OFF || K.slow || cur < 0 || cur >= l->n || now - K.moved < REST_MS || li_waits(&deck)) return 0;
    K.through = K.parts = K.text = 0; K.facts[0] = 0; K.mtime = cur < l->nst ? l->st[cur].mtime : 0;
    if ((type = li_type(l, cur)) == LT_OTHER || snprintf(K.path, sizeof K.path, "%s%s%s", dir, n && dir[n - 1] == '/' ? "" : "/", li_name(l, cur)) >= (int)sizeof K.path) { K.state = NOTHING; return 0; }
    ask(ASKED, type == LT_DIR ? LI_LIST : LI_FIRST, type == LT_DIR ? LI_SIZES : 0);
    return 0;
}
void li_peek_answer(const struct li_answer *f)
{
    uint32_t more; const char *s = strrchr(K.path, '/'); size_t n = strlen(K.path);
    int was = K.state; K.state = HERE;
    if (f->word) return;
    if (f->what == LI_LIST) {
        if (K.through || f->n != 1 || li_type(f, 0) != LT_DIR || !s || strncmp(s, "/usb", 4) || !s[4] || s[5] || n + strlen(li_name(f, 0)) + 2 > sizeof K.path) return;
        K.path[n] = '/'; strcpy(K.path + n + 1, li_name(f, 0)); K.through = 1;
        ask(ASKED, LI_LIST, LI_SIZES);
        return;
    }
    if (was == ASKED) {
        if (!f->binary) { K.text = 1; return; }
        K.parts = f->parts; memcpy(K.part, f->part, sizeof K.part);
    }
    more = li_what(K.path, f->text, f->got, was == TAG ? f->at : 0, f->size, K.facts, sizeof K.facts);
    if (more && was == ASKED) ask(TAG, LI_FILE, more);
}

/* ---- drawing ---- */
static void counts(const struct li_answer *f, char *t, size_t max)
{
    int files = 0, all = f->all == f->n && f->nst == f->n && !f->more; int64_t sum = 0; size_t n;
    for (int i = 0; i < f->n; i++) { if (li_type(f, i) == LT_DIR) continue; files++; if (i < f->nst && li_type(f, i) == LT_FILE && f->st[i].size > 0) sum += f->st[i].size; }
    int dirs = f->n - files;
    if (!f->n) { snprintf(t, max, "Empty folder"); return; }
    n = (size_t)(dirs && files ? snprintf(t, max, "%d folder%s, %d file%s", dirs, dirs == 1 ? "" : "s", files, files == 1 ? "" : "s") : dirs ? snprintf(t, max, "%d folder%s", dirs, dirs == 1 ? "" : "s") : snprintf(t, max, "%d file%s", files, files == 1 ? "" : "s"));
    if (f->all > f->n || f->more) snprintf(t + n, max - n, ", and more"); else if (all && sum) snprintf(t + n, max - n, ", %s", li_size_text(sum));
}
static void two_lines(const struct li_ground *g, const char *a, const char *b)
{
    ui_text_fit(g->s, g->x, g->y + 4, g->w, &UI_S, a, UI_WHITE, UI_BLACK);
    ui_text_fit(g->s, g->x, g->y + 21, g->w, &UI_S, b, UI_GREY, UI_BLACK);
}
/* A stick, seen from its first folder: how large it is, what is free, how much of it is used; and in a bar. 0 = it is none, or nobody knows */
static int stick(const struct li_answer *f, char *t, size_t max)
{
    const char *s = strrchr(f->path, '/'); char all[24];
    if (f->what != LI_LIST || f->disk < 1024 * 1024 || f->room < 0 || f->room > f->disk || !s || s - f->path < 5 || strncmp(s - 5, "/usb", 4) || s[-1] < '1' || s[-1] > '9') return 0;
    snprintf(all, sizeof all, "%s", li_size_text(f->disk));
    snprintf(t, max, "%s, %s free, %d %% used", all, li_size_text(f->room), (int)((f->disk - f->room) / 1024 * 100 / (f->disk / 1024)));
    return 1;
}
static void small(const struct li_ground *g, const struct li_answer *f, int type)
{
    char a[120] = "", b[400] = ""; size_t n = 0;
    ui_fill(g->s, g->x, g->y, g->w, 1, UI_LINE);
    if (K.state != HERE || (f->word && f->word != LI_IS_LINK)) return;
    if (f->word) { snprintf(a, sizeof a, "A link to another place"); if (type == LT_LINK) snprintf(b, sizeof b, "%.300s", li_clean(f->text)); }
    else if (f->what == LI_LIST) { if (!stick(f, a, sizeof a)) counts(f, a, sizeof a); for (int i = 0; i < f->n && n < 200; i++) n += (size_t)snprintf(b + n, sizeof b - n, "%s%.90s", i ? ", " : "", li_clean(li_name(f, i))); }
    else if (K.text) { snprintf(a, sizeof a, f->got ? "A text file. It begins:" : "An empty file"); for (int i = 0; i < f->got && n < 200 && f->text[i] != '\n'; i++) b[n++] = f->text[i] == '\t' || f->text[i] == '\r' ? ' ' : f->text[i]; }
    else {
        char *e = b; snprintf(b, sizeof b, "%s", K.facts[0] ? K.facts : "Unknown file type\nPUSH shows its bytes");
        e += strcspn(e, "\n"); if (*e) *e++ = 0;
        snprintf(a, sizeof a, "%.110s", b); memmove(b, e, strlen(e) + 1);
        for (e = b; *e; e++) if (*e == '\n') *e = ' ';
    }
    two_lines(g, a, b);
}
static int stick_draw(const struct li_ground *g, int y, const struct li_answer *f)      /* -> where the next line goes */
{
    char t[80]; if (!stick(f, t, sizeof t)) return y;
    ui_text_fit(g->s, g->x, y, g->w, &UI_S, t, UI_WHITE, UI_BLACK);
    ui_fill(g->s, g->x, y + 16, g->w, 8, UI_LINE); ui_fill(g->s, g->x, y + 16, (int)((f->disk - f->room) / 1024 * g->w / (f->disk / 1024)), 8, UI_USED_STOCK);
    return y + 34;
}
void li_peek_up(const struct li_ground *g, const struct li_answer *l)
{
    char t[120]; counts(l, t, sizeof t);
    if (g->h < 100) { ui_fill(g->s, g->x, g->y, g->w, 1, UI_LINE); two_lines(g, "One folder up", l->n ? t : ""); return; }
    ui_text(g->s, g->x, g->y + 4, &UI_M, "One folder up", UI_WHITE, UI_BLACK);
    if (l->n) ui_text_fit(g->s, g->x, stick_draw(g, g->y + 30, l), g->w, &UI_S, t, UI_GREY, UI_BLACK);
}
void li_peek_draw(const struct li_ground *g, const struct li_answer *f, const char *name, int type)
{
    char t[120], date[40] = ""; int y = g->y, x = g->x, w = g->w, end = g->y + g->h, i, deck;
    if (g->h < 100) { small(g, f, type); return; }
    y += 4; ui_text_fit(g->s, x, y, w, &UI_M, name, UI_WHITE, UI_BLACK); y += 26;
    if (type == LT_OTHER) { ui_text_fit(g->s, x, y, w, &UI_S, "A device or a pipe. These are never opened here", UI_GREY, UI_BLACK); return; }
    if (li_peek_asked() && xrr_now_ms() - K.since > 400) { li_waits(&deck); ui_text(g->s, x, y, &UI_S, deck ? "A deck is loading and has priority" : "Reading", UI_GREY, UI_BLACK); }
    if (K.state != HERE) return;
    if (f->word) {
        if (f->word != LI_IS_LINK) { ui_text(g->s, x, y, &UI_S, "Cannot be read", UI_GREY, UI_BLACK); return; }
        ui_text(g->s, x, y, &UI_S, "A link to another place:", UI_GREY, UI_BLACK);
        ui_text_fit(g->s, x, y + 20, w, &UI_R, li_clean(f->text), UI_WHITE, UI_BLACK);
        return;
    }
    if (f->what == LI_LIST) {
        y = stick_draw(g, y, f);
        int rows = (end - y - 24 - (K.mtime ? 18 : 0)) / 20, n = f->n <= rows ? f->n : rows - 1;
        counts(f, t, sizeof t); ui_text_fit(g->s, x, y, w, &UI_S, t, UI_GREY, UI_BLACK); y += 24;
        if (K.mtime) { li_date(K.mtime, date, sizeof date); ui_text_fit(g->s, x, y - 6, w, &UI_S, date, UI_GREY, UI_BLACK); y += 18; }
        for (i = 0; i < n; i++, y += 20) {
            int dir = li_type(f, i) == LT_DIR, r = x + w;
            if (dir) ui_icon(g->s, x, y - 1 + (UI_S.cap - ui_icon_h(UI_I_FOLDER)) / 2 + 1, UI_I_FOLDER, UI_GREY);
            else if (li_type(f, i) == LT_LINK) r = ui_text_right(g->s, r, y, &UI_S, "link", UI_GREY, UI_BLACK) - UI_GAP;
            else if (i < f->nst && f->st[i].size > 0) r = ui_text_right(g->s, r, y, &UI_S, li_size_text(f->st[i].size), UI_GREY, UI_BLACK) - UI_GAP;
            ui_text_fit(g->s, x + 22, y, r - x - 22, &UI_S, li_clean(li_name(f, i)), UI_WHITE, UI_BLACK);
        }
        if (n < f->n) { snprintf(t, sizeof t, "and %d more", f->n - n); ui_text(g->s, x + 22, y, &UI_S, t, UI_GREY, UI_BLACK); }
        return;
    }
    if (f->mtime) li_date(f->mtime, date, sizeof date);
    if (f->size >= 0) snprintf(t, sizeof t, "%s%s%s", li_size_text(f->size), date[0] ? ", " : "", date); else snprintf(t, sizeof t, "Created by the system when it is read");
    ui_text_fit(g->s, x, y, w, &UI_S, t, UI_GREY, UI_BLACK); y += 26;
    if (K.text) { if (f->got) li_lay(g->s, x, y, w, (end - y) / 16, f->text, f->got); return; }
    if (!K.facts[0]) { ui_text(g->s, x, y, &UI_R, "Unknown file type. PUSH shows its bytes.", UI_WHITE, UI_BLACK); return; }
    { char b[sizeof K.facts], *e; memcpy(b, K.facts, sizeof b); for (char *p = b; *p; p = e, y += 20) { e = p + strcspn(p, "\n"); if (*e) *e++ = 0; ui_text_fit(g->s, x, y, w, &UI_R, p, UI_WHITE, UI_BLACK); } }
    if (K.parts < 2) return;
    li_parts_draw(g->s, x, y + 8, w, end - y - 8, K.part, K.parts);
}
void li_parts_draw(const ui_surface *s, int x, int y, int w, int h, const struct li_part *part, int parts)
{
    char t[40]; int rows = (h - 20) / 18, n = parts <= rows ? parts : rows - 1;
    if (rows < 2) return;
    snprintf(t, sizeof t, "%d%s parts:", parts, parts >= LI_PARTS ? " or more" : ""); ui_text(s, x, y, &UI_S, t, UI_GREY, UI_BLACK); y += 20;
    for (int i = 0; i < n; i++, y += 18) {
        int r = ui_text_right(s, x + w, y, &UI_S, li_size_text(part[i].len), UI_GREY, UI_BLACK) - UI_GAP;
        ui_text_fit(s, x, y, r - x, &UI_S, part[i].name, UI_WHITE, UI_BLACK);
    }
    if (n < parts) { snprintf(t, sizeof t, "and %d more", parts - n); ui_text(s, x, y, &UI_S, t, UI_GREY, UI_BLACK); }
}
