/* host_stocktext_test.c -- ExtendRR: host test of src/platform/stocktext.c and stocktext_read.c, the player's words read at start.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's memory is made up here, and so are its texts: another list takes the place of rr108.h's. What it has to show: a text
 * that is not exactly the known one is left out by itself, whatever is wrong with it, and nothing is read once the start is over.
 * The real list is held against the table of messages (warn_text.c). See tests/host.h.
 */
#define HOST_U32
#include "host.h"
#include "../src/abi/rr108.h"
#define REAL_ENTRY(WHAT, NUMBER, AT, CHARS, SUM, HOW) { #WHAT, NUMBER, AT, CHARS, SUM, HOW },
#define X(...) REAL_ENTRY(__VA_ARGS__)
static const struct { const char *what; int number; uint32_t at; int chars; uint32_t sum; int how; } REAL[] = { STX_LIST(X) };
#undef X
enum { N_REAL = sizeof REAL / sizeof *REAL };
#undef STX_LIST
#undef WV_BLUE_TABLES
#define STX_LIST(X) X(LINE, 1, 0x10000u, 12, 0x4b1d22edu, 0) X(LINE, 2, 0x10100u, 16, 0x72188d24u, 0) X(LINE, 4, 0x10400u, 10, 0xc40b8470u, 8) X(LINE, 3, 0x10200u, 12, 0x04080754u, 1) \
    X(BOX, 1, 0x10300u, 23, 0xf4690ec7u, 2) X(BOX, 2, 0x11000u, 13, 0x1013e6f4u, 4) X(BOX, 3, 0x11100u, 11, 0xebc34b69u, 0) \
    X(DECK, 1, 0x11200u, 12, 0x1ca273bau, 0) X(DECK, 2, 0x12ff0u, 8, 0x702f62c3u, 0)
#define WV_BLUE_TABLES { { 0x13040u, 0x881f4315u }, { 0x13100u, 0x87cb836du }, { 0x13200u, 0xadf73addu } }
#include "../src/platform/stocktext.c"
#include "../src/platform/stocktext_read.c"
#include "../src/mods/warn/warn_text.c"

/* 16 KB from 0x10000, in pages of 4 KB */
static uint8_t m[0x4000]; static int gone = -1, peeks;
int rrp_peek(uint32_t a, void *o, size_t n)
{
    peeks++;
    if (n > 4096 || a < 0x10000 || a + n > 0x10000 + sizeof m) return -1;
    if (gone >= 0 && (a - 0x10000) >> 12 <= (unsigned)gone && (a + n - 1 - 0x10000) >> 12 >= (unsigned)gone) return -1;
    memcpy(o, m + (a - 0x10000), n); return 0;
}
static void put(uint32_t a, const char *t) { uint16_t *p = (uint16_t *)(m + (a - 0x10000)); while (*t) *p++ = *t == '~' ? 0x2026 : (uint8_t)*t, t++; *p = 0; }
static void fresh(void)
{
    static uint16_t ours[3][8]; static int kept; if (!kept) memcpy(ours, rrp_stock_blue, sizeof ours); kept = 1;
    memcpy(rrp_stock_blue, ours, sizeof ours); memset(stx_where, 0, sizeof stx_where); memset(m, 0xff, sizeof m); gone = -1;
    put(0x10000, "RED LAMP: ON"); put(0x10100, "TWO  LINES\n HERE"); put(0x10200, "STICK (USB*)"); put(0x10300, "FIRST LINE\nSECOND: LINE"); put(0x10400, "Too Small.");
    put(0x11000, "E-1: ONE: TWO"); put(0x11100, "NO END HERE"); put(0x11200, "ODD ~ LETTER"); put(0x12ff0, "LAST ONE");
    for (int k = 0; k < 3; k++) for (int i = 0; i < 8; i++) ((uint16_t *)(m + (k ? 0x3000 + k * 0x100 : 0x3040)))[i] = (uint16_t)((k + 1) * 0x1111 + i);
}
static int is(int what, int n, const char *want) { const char *t = rrp_stock_words(what, n); if (want ? !t || strcmp(t, want) : t != NULL) { printf("     %d %d: %s\n", what, n, t ? t : "none"); return 0; } return 1; }
static int rest(void) { return is(STX_LINE, 1, "RED LAMP: ON") && is(STX_LINE, 4, "TOO SMALL") && is(STX_LINE, 3, "STICK (USB)") && is(STX_BOX, 1, "FIRST LINE"); }
static int all(void) { return rest() && is(STX_LINE, 2, "TWO LINES HERE") && is(STX_BOX, 2, "E-1 ONE: TWO") && is(STX_BOX, 3, "NO END HERE"); }
int main(void)
{
    fresh(); CHECK(is(STX_LINE, 1, NULL) && is(STX_LINE, 77, NULL) && rrp_stock_blue[0][0] == 0x0a12, "SX1 before it is read: none, so our own words, and our own blues");
    rrp_stocktext_read(); CHECK(all(), "SX2 as the strip shows it: one line, one space, without the stick's number, the first line only, or in capitals");
    CHECK(is(STX_DECK, 1, NULL), "SX3 a letter we cannot draw: not taken");
    int p = peeks; for (int i = 0; i < 1000; i++) (void)rrp_stock_words(i % 3, i % 5); CHECK(peeks == p && p == stx_n + 3, "SX4 one read for each text and each blue at start, none later");
    CHECK(rrp_stock_blue[0][0] == 0x1111 && rrp_stock_blue[1][7] == 0x2229 && rrp_stock_blue[2][3] == 0x3336, "SX5 the three tables of blues are the player's");
    CHECK(log_has("STOCKTEXT 8 of 9 messages and 3 of 3 blues") == 1, "SX6 one line in the log");
    fresh(); m[0x102] ^= 1; rrp_stocktext_read(); CHECK(rest() && is(STX_LINE, 2, NULL) && is(STX_BOX, 3, "NO END HERE"), "SX7 one letter is another: that text is left out, the others stay");
    fresh(); m[0x1100 + 22] = 'S'; rrp_stocktext_read(); CHECK(rest() && is(STX_BOX, 3, NULL) && is(STX_BOX, 2, "E-1 ONE: TWO"), "SX8 a text without an end: left out");
    fresh(); m[0x1100 + 10] = m[0x1100 + 11] = 0; rrp_stocktext_read(); CHECK(rest() && is(STX_BOX, 3, NULL), "SX9 a text that ends too early: left out");
    fresh(); gone = 1; rrp_stocktext_read(); CHECK(rest() && is(STX_BOX, 2, NULL) && is(STX_BOX, 3, NULL) && is(STX_DECK, 2, "LAST ONE"), "SX10 a page is missing: only the texts on it are left out");
    fresh(); gone = 3; rrp_stocktext_read(); CHECK(rest() && is(STX_DECK, 2, NULL) && rrp_stock_blue[0][0] == 0x0a12 && rrp_stock_blue[2][7] == 0xd77f, "SX11 a text that runs into a missing page, and the blues on it: ours");
    fresh(); m[0x3100] ^= 1; rrp_stocktext_read(); CHECK(all() && rrp_stock_blue[0][0] == 0x1111 && rrp_stock_blue[1][0] == 0x0a4f && rrp_stock_blue[2][0] == 0x3333, "SX12 one blue is another: that table is ours, the others are the player's");
    fresh(); gone = 0; p = peeks; for (int i = 1; i < 4; i++) memset(m + i * 0x1000, 0, 0x1000); rrp_stocktext_read(); CHECK(is(STX_LINE, 1, NULL) && is(STX_BOX, 2, NULL) && is(STX_DECK, 2, NULL), "SX13 nothing is there: every word is ours, and it goes on");
    /* the real list and the table of messages */
    int bad = 0, shown = 0, chars = 1; const struct warn_text *t;
    for (int i = 0; (t = warn_text_at(i)); i++) {
        const char *w = t->what == WT_LINE ? "LINE" : t->what == WT_BOX ? "BOX" : "DECK"; int n = 0;
        for (int k = 0; k < N_REAL; k++) n += REAL[k].number == t->number && !strcmp(REAL[k].what, w);
        if (t->what == WT_DECK) { shown += n; bad += n > 1; continue; }
        shown += n; if (n != (t->ours ? 1 : 0) || !t->words) { bad++; printf("     %s %d is %d times in the list\n", w, t->number, n); }
    }
    for (int k = 0; k < N_REAL; k++) { chars += REAL[k].chars + 1; bad += REAL[k].chars > STX_CHARS || REAL[k].at < 0x8000 || REAL[k].at & 1; for (int i = 0; i < k; i++) bad += REAL[i].at == REAL[k].at; }
    printf("     %d texts, %d bytes for them, %d for the list\n", N_REAL, chars, (int)(N_REAL * sizeof(struct stx)));
    CHECK(!bad && shown == N_REAL && chars < 65536, "SX14 the real list: every message of the bar and the box that our strip shows, once each, none too long");
    RESULT();
}
