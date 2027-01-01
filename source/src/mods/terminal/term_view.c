/* term_view.c -- ExtendRR: a file that is open in the terminal's explorer (term_files.c, term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All of the file can be read, however long it is: tt->a holds 64 KB of it round what is on the screen, and the reader brings the next
 * piece before the text gets there. TURN moves, PUSH brings a short row of actions, BACK is the folder again.
 */
#include "../../core/xrr.h"
#include "term.h"

#define F (&tt->fx)
#define A (&tt->a)
#define HIGH 23                                  /* rows of text, under the path */
#define EDGE 8192u                               /* less than this left on one side: the next piece */
#define ROUND 28672u                             /* so much of a new piece is before the text on the screen */
enum { GO_END, GO_GREP, GO_TAIL, GO_CAT, GO_START, GO_N };
static const char *const ACT[GO_N] = { "[end]", "grep", "tail", "cat", "[start]" };
static const char *const DOES[GO_N] = { "Go to the end", "Find a word: shows its lines at the prompt", "Shows the last 20 lines at the prompt. The ExtendRR log continues live",
                                        "Shows the whole text at the prompt. SHIFT + PUSH saves it there", "Go to the start" };
static int g_end;                                /* the piece that is asked for is the last one, and the text goes to its end */

static int high(void) { return F->acts ? HIGH - 3 : HIGH; }
static int row_at(uint32_t at, tt_cell *out)     /* the row that begins there. Returns its length, 0 = there is nothing */
{
    int n = A->got - (int)(at - A->at); const char *t = A->text + (at - A->at);
    if (at < A->at || n <= 0) return 0;
    if (!F->hex) return tt_line(t, n, TT_COLS, out, TC_TEXT);
    if (out) tt_view_hex(out, t, n, 16, at + 1);
    return n < 16 ? n : 16;
}
static uint32_t before(uint32_t at)              /* where the row above it begins */
{
    int k = (int)(at - A->at), s = k - 1, n;
    if (at <= A->at) return A->at;
    if (F->hex) return k >= 16 ? at - 16 : A->at;
    while (s > 0 && A->text[s - 1] != '\n') s--;
    while ((n = tt_line(A->text + s, A->got - s, TT_COLS, NULL, 0)) && s + n < k) s += n;
    return A->at + (uint32_t)s;
}
static void below(void) { int n; F->bottom = F->row; for (int r = 0; r < high() && (n = row_at(F->bottom, NULL)); r++) F->bottom += (uint32_t)n; }
static int ask(uint32_t at)
{
    F->ask = 1;
    if (!tt_ask(LI_LONG, F->file, at)) return 1;
    F->ask = 0; tt_note("no answer. Remove the stick, or switch the power off and on");
    return 0;
}
static void piece(void)                          /* is there enough of it on both sides? */
{
    uint32_t to = F->row > ROUND ? (F->row - ROUND) & ~15u : 0;
    if (F->ask || (A->what == LI_LONG && to == A->at)) return;
    if ((A->at && F->row - A->at < EDGE) || (!A->end && A->at + (uint32_t)A->got - F->row < EDGE)) ask(to);
}
static void to_end(void)
{
    uint32_t end = A->at + (uint32_t)A->got;
    F->row = F->hex && A->got ? (end - 1) & ~15u : end;
    if (F->row < A->at) F->row = A->at;
    for (int r = F->hex ? 1 : 0; r < high(); r++) F->row = before(F->row);
}
void tt_view_open(void)
{
    F->open = 1; F->acts = F->act = g_end = 0; F->row = F->bottom = 0; F->look = 0;
    if (F->have) { F->hex = A->binary; below(); piece(); } else ask(0);
}
void tt_view_answer(void)
{
    if (A->word) { F->have = 0; return; }        /* the picture says why */
    if (!F->have && !A->at) F->hex = A->binary;
    F->have = 1;
    if (g_end || F->row > A->at + (uint32_t)A->got || F->row < A->at) to_end();      /* asked for, or the file is shorter now */
    g_end = 0;
    below();
}
void tt_view_turn(int d)
{
    int n;
    if (F->acts) { F->act += d < 0 ? -1 : 1; F->act = F->act < 0 ? 0 : F->act >= GO_N ? GO_N - 1 : F->act; return; }
    if (!F->have) return;
    for (; d < 0; d++) F->row = before(F->row);
    for (; d > 0; d--) { below(); if (!row_at(F->bottom, NULL) || !(n = row_at(F->row, NULL))) break; F->row += (uint32_t)n; }
    below(); piece();
}
static void out(const char *cmd)                 /* on the prompt; BACK leads here again */
{
    char line[LI_PATH + 16];
    snprintf(line, sizeof line, "%s\x1f%s", cmd, F->file);
    F->acts = 0;
    tt_after(0);
    if (!strcmp(cmd, "grep")) tt_grep_in(line + 5); else tt_start(line);
    tt->came = 1;
}
void tt_view_push(void)
{
    if (!F->have) return;
    if (!F->acts) { F->acts = 1; F->act = 0; below(); return; }
    int a = F->act;
    if (F->hex && a != GO_END && a != GO_START) { tt_note("not a text file"); return; }
    F->acts = 0;
    if (a == GO_START) { F->row = 0; if (A->at) { F->have = 0; ask(0); } else { below(); piece(); } }
    else if (a == GO_END) { if (A->end) { to_end(); below(); } else { g_end = 1; if (!ask(LI_END)) g_end = 0; } }
    else out(ACT[a]);
}
void tt_files_again(void)
{
    const struct tt_cmd *c = tt_cmds;
    while (c->go != go_files) c++;
    tt_begin();
    tt->run = c; tt->came = 0; tt->up = 0; tt->began = xrr_now_ms();
    F->have = 0; g_end = 0;
    ask(F->row > ROUND ? (F->row - ROUND) & ~15u : 0);
}

/* ---- the picture ---- */
void tt_view_hex(tt_cell *to, const char *t, int n, int per, uint32_t at)      /* at > 0: its place stands before it (one more than it is) */
{
    static const char HEX[] = "0123456789abcdef"; char b[12]; int x = 0;
    if (at) { snprintf(b, sizeof b, "%08x", (unsigned)(at - 1)); x = tt_put(to, 0, 10, TC_DIM, b) + 2; }
    for (int i = 0; i < per && i < n; i++) {
        unsigned char c = (unsigned char)t[i];
        to[x + i * 3] = (tt_cell){ (uint8_t)HEX[c >> 4], TC_TEXT }; to[x + i * 3 + 1] = (tt_cell){ (uint8_t)HEX[c & 15], TC_TEXT };
        to[x + per * 3 + 1 + i] = (tt_cell){ c >= 32 && c < 127 ? c : '.', TC_AMBER };
    }
}
void tt_view_draw(tt_cell (*to)[TT_COLS])
{
    char b[LI_PATH + 8], n[48] = ""; int at = 1, len, room, deck; uint32_t p = F->row; long ms = li_waits(&deck);
    for (int c = 0; c < TT_COLS; c++) to[0][c] = (tt_cell){ ' ', TC_BAR + TC_BLUE };
    tt_plain(tt_short(F->file), b, sizeof b); len = (int)strlen(b);
    for (int r = 0, k; F->have && r < high() && (k = row_at(p, to[1 + r])); r++) p += (uint32_t)k;
    if (F->have && A->size > 0) {
        int pc = (int)((uint64_t)p * 100 / (uint64_t)A->size); char s[20];
        if (A->size < 10000) snprintf(s, sizeof s, "%d bytes", (int)A->size); else snprintf(s, sizeof s, "%s", tt_kb((uint64_t)A->size / 1024));
        if (pc >= 100) snprintf(n, sizeof n, "%s   end", s); else snprintf(n, sizeof n, "%s   %d %%", s, pc);
    }
    room = TT_COLS - 4 - (int)strlen(n);
    if (len > room) at = tt_put(to[0], at, TT_COLS, TC_BAR + TC_BLUE, "...");
    tt_put(to[0], at, TT_COLS, TC_BAR + TC_BLUE, len > room ? b + len - room + 3 : b);
    tt_put(to[0], TT_COLS - 1 - (int)strlen(n), TT_COLS, TC_BAR + TC_BLUE, n);
    if (!F->have) {
        if (!F->ask && A->word) tt_put(to[2], 1, TT_COLS, TC_AMBER, tt_reason(A->word));
        else if (ms > 300) tt_put(to[2], 1, TT_COLS, TC_DIM, deck ? "a deck is loading and has priority" : "reading");
        return;
    }
    if (!A->got && !A->at) tt_put(to[2], 1, TT_COLS, TC_DIM, "an empty file");
    if (!F->acts) return;
    int r = 1 + high();
    for (int c = 0; c < TT_COLS; c++) to[r][c] = (tt_cell){ '-', TC_DIM };
    at = 1;
    for (int i = 0; i < GO_N; i++) { char w[16]; int no = F->hex && i != GO_END && i != GO_START; snprintf(w, sizeof w, " %s ", ACT[i]); at = tt_put(to[r + 1], at, TT_COLS, i == F->act ? TC_BAR + TC_GREEN : no ? TC_DIM : TC_TEXT, w) + 2; }
    tt_put(to[r + 2], 1, TT_COLS, TC_DIM, DOES[F->act]);
}
