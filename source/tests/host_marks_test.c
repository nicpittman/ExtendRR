/* host_marks_test.c -- ExtendRR: host test of rrp_unmark (src/platform/decks.c), the player's "cannot be played" marks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * At the end: what became of a load that was asked for (rrp_load_tick), above all state 19, taken but no such file.
 *
 * The player's memory is a table here: the code that is checked first, the eight pointers, and two of its tables of marks.
 */
#include "host.h"
#undef uint32_t
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
static void t_and(uint32_t a, uint8_t m);
#define RRP_BYTE_AND(a, m) t_and((a), (m))
#include "../src/platform/decks.c"

#define SONGS 0x5000000u                            /* the library's table: 50000 songs */
#define FILES 0x6000000u                            /* files from folders: 2000 */
static uint8_t g_song[50000], g_file[2000];
static uint32_t g_code[5] = { 0xe59f3018u, 0xe2800060u, 0xe7930100u, 0x01e703b8u, 0 }, g_obj[8], g_hs[7], g_hf[7], g_end = DBS_MARK_SONGS;
static uint8_t g_rec[2][LOAD_STRIDE];              /* the two load records */
static int g_writes, g_gone = -1;                   /* the stick goes out after so many reads of its first word */
static int in(uint32_t a, size_t n, uint32_t at, const void *p, size_t size, void *o)
{
    if (a < at || a + n > at + size) return 0;
    memcpy(o, (const uint8_t *)p + (a - at), n);
    return 1;
}
int rrp_peek(uint32_t a, void *o, size_t n)
{
    if (a == SONGS && n == 4 && !g_gone--) g_hs[0] = 0;
    return in(a, n, 0x0010b060u, g_code, 12, o) || in(a, n, 0x0010b080u, g_code + 3, 4, o) || in(a, n, DBS_MARKS, g_obj, sizeof g_obj, o)
        || in(a, n, TOTAL_WK + LOAD_REC, g_rec, sizeof g_rec, o) || in(a, n, SONGS, g_hs, sizeof g_hs, o) || in(a, n, FILES, g_hf, sizeof g_hf, o) || in(a, n, SONGS + 0x100000, g_song, sizeof g_song, o)
        || in(a, n, FILES + 0x100000, g_file, sizeof g_file, o) || in(a, n, SONGS + 0x200000, &g_end, 4, o) || in(a, n, FILES + 0x200000, &(uint32_t){ DBS_MARK_FILES }, 4, o) ? 0 : -1;
}
static void t_and(uint32_t a, uint8_t m)
{
    g_writes++;
    if (a - (SONGS + 0x100000) < sizeof g_song) g_song[a - (SONGS + 0x100000)] &= m; else if (a - (FILES + 0x100000) < sizeof g_file) g_file[a - (FILES + 0x100000)] &= m; else CHECK(0, "a byte outside the tables is written");
}
static void rec(int d, unsigned state, int kind, unsigned id) { memset(g_rec[d], 0, LOAD_STRIDE); memcpy(g_rec[d], &state, 4); g_rec[d][9] = (uint8_t)kind; memcpy(g_rec[d] + 12, &id, 4); }
static void said_yes(int d, int kind, unsigned id) { asked(d, kind, id, 0); }     /* what rrp_load_id notes when the player said yes; not a press by hand */
static int came(int d, unsigned *id) { uint32_t x = 0; rrp_load_tick(); int r = rrp_load_result(d, &x); *id = (unsigned)x; return r; }
static void again(void)
{
    memset(g_song, 0, sizeof g_song); memset(g_file, 0, sizeof g_file); memset(g_obj, 0, sizeof g_obj); g_writes = 0; g_gone = -1;
    memcpy(g_hs, (uint32_t[]){ DBS_MARK_SONGS, SONGS + 0x200000, 50032, 50000, 0, 0, SONGS + 0x100000 }, sizeof g_hs);
    memcpy(g_hf, (uint32_t[]){ DBS_MARK_FILES, FILES + 0x200000, 10032, 2000, 0, FILES + 0x180000, FILES + 0x100000 }, sizeof g_hf);
    g_obj[2] = SONGS; g_obj[6] = FILES;
    g_song[591] = 1; g_song[593] = 3; g_song[592] = 2; g_song[49999] = 1; g_file[0] = 1; g_file[1999] = 1;
}

int main(void)
{
    again();
    CHECK(rrp_unmark(592) == 1 && g_song[591] == 0 && g_song[593] == 3 && g_song[592] == 2 && g_file[0] == 1 && g_writes == 1, "one song: its own mark goes, no other");
    CHECK(rrp_unmark(592) == 0 && g_writes == 1, "a song without a mark: nothing is written");
    CHECK(rrp_unmark(594) == 1 && g_song[593] == 2, "the green one for \"was played\" stays");
    CHECK(rrp_unmark(50001) == 0 && rrp_unmark(0xffffffffu) == 0 && g_writes == 2, "a number past the table: nothing");
    again();
    CHECK(rrp_unmark(0) == 5 && !g_song[591] && g_song[593] == 2 && g_song[592] == 2 && !g_song[49999] && !g_file[0] && !g_file[1999], "all: the first and the last of both kinds, the played ones stay");
    again(); g_obj[2] = 0; g_obj[6] = 0;
    CHECK(rrp_unmark(0) == 0 && !g_writes, "no stick in: nothing");
    again(); g_hs[0] = 0x12345678u;
    CHECK(rrp_unmark(592) == 0 && !g_writes, "something else is there: nothing is written");
    again(); g_end = 0;
    CHECK(rrp_unmark(592) == 0 && !g_writes, "a table without its end: nothing is written");
    g_end = DBS_MARK_SONGS;
    again(); g_hs[3] = 0x7fffffff;
    CHECK(rrp_unmark(0) == 2 && g_writes == 2, "a length that cannot be: that table is left alone");
    again(); g_gone = 1;
    CHECK(rrp_unmark(0) == 3 && g_song[593] == 3 && g_song[49999] == 1, "the stick goes out in the middle: the rest of its table is not touched");
    again(); g_code[1]++;
    CHECK(rrp_unmark(592) == -1 && rrp_unmark(0) == -1 && !g_writes, "another firmware: says so, touches nothing");

    unsigned id; rec(0, 18, 2, 40); rec(1, 18, 3, 41);
    said_yes(0, 2, 50); CHECK(came(0, &id) == 0, "asked, the old song still there: no answer yet");
    rec(0, 7, 2, 50); later(1500); CHECK(came(0, &id) == 0, "it is loading: no answer yet");
    rec(0, 19, 2, 50); CHECK(came(0, &id) == 3 && id == 50 && log_has("FAILED: the player has no such file on USB1 now, id 50 (state 19)") == 1, "state 19: result 3, no such file, with its id");
    later(9000); CHECK(came(0, &id) == 0 && log_has("BRW_LOAD") == 1, "said once, and it is not looked at again");
    said_yes(1, 3, 60); rec(1, 19, 3, 61); CHECK(came(1, &id) == 0, "state 19 of another song: not the answer to ours"); later(1000); CHECK(came(1, &id) == 2 && id == 60, "and after a second: it was not loaded, result 2");
    said_yes(1, 3, 60); rec(1, 19, 2, 60); CHECK(came(1, &id) == 0, "nor the same number on the other stick"); rec(1, 18, 3, 60); CHECK(came(1, &id) == 1 && id == 60, "it is there: result 1");
    said_yes(0, 2, 70); rec(0, 19, 2, 70); said_yes(1, 3, 71); rec(1, 18, 3, 71); CHECK(came(0, &id) == 3 && id == 70 && rrp_load_result(1, &(uint32_t){ 0 }) == 1, "each deck has its own answer");
    RESULT();
}
