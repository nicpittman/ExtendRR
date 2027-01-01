/* host_infocpu_test.c -- ExtendRR: how busy the player is on the Info page: the figure, its words and its bar.
 * 25 December: "player CPU 99 % on 2 cores". It was the time of all threads against one processor.
 *
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/core/xrr.h"
#include "../src/ui/ui.h"
#include "../src/ask/full.h"
#include "../src/mods/menu/cpu_words.h"
static int fails, checks;
#define CHECK(c, w) do { int ok_ = (c); checks++; printf("%s %s\n", ok_ ? "PASS" : "FAIL", w); if (!ok_) fails++; } while (0)
static uint16_t a[FM_W * FM_H], b[FM_W * FM_H];
static fm_page p, was;
static void page(int busy, long cores)
{
    memset(&p, 0, sizeof p); p.page = 9; p.kind = FM_INFO; strcpy(p.title.name, "Info"); strcpy(p.info[2][0], "Player CPU"); strcpy(p.info[2][1], "...");
    if (busy >= 0) { p.busy = 1 + busy; cpu_long(p.info[2][1], sizeof p.info[2][1], busy, cores); }
}
/* the line's row with the bar: its first and last pixel that is not black right of x, and how many are white in the middle of it */
static int row_y(void) { return FM_ROW_Y + 8 + 2 * 28; }
static int white(const uint16_t *px, int *from, int *to)
{
    int n = 0, y = row_y() + UI_M.cap / 2; *from = *to = -1;
    for (int x = 580; x < FM_W; x++) { uint16_t c = px[y * FM_W + x]; if (c == UI_BLACK) continue; if (*from < 0) *from = x; *to = x; n += c == UI_WHITE; }
    return n;
}
int main(void)
{
    char t[48];
    CHECK(cpu_part(99, 100, 1000, 2) == 50, "C1 99 ticks in a second on two processors: 50 %, not 99 %");
    CHECK(cpu_part(200, 100, 1000, 2) == 100 && cpu_part(230, 100, 1000, 2) == 100 && cpu_part(0, 100, 1000, 2) == 0, "C2 both of them full is 100 %, and never more");
    CHECK(cpu_part(49, 100, 1000, 1) == 49 && cpu_part(5, 0, 0, 0) == 0, "C3 one processor; no time gone by: no division by nothing");
    cpu_short(t, sizeof t, 49, 2); CHECK(!strcmp(t, "Player CPU 49% of 2 processors"), "C4 the small menus: Player CPU 49% of 2 processors");
    cpu_long(t, sizeof t, 49, 2); CHECK(!strcmp(t, "49% of the player's two processors"), "C5 the full screen: 49% of the player's two processors");
    cpu_long(t, sizeof t, 7, 1); CHECK(!strcmp(t, "7% of the player's one processor"), "C6 one processor is one");
    int ok = 1, from, to, last = -1;
    for (int k = 0; k <= 100; k++) {
        page(k, 2); full_draw(a, &p, k ? &was : NULL); if (!k) was = p;
        page(k, 2); full_draw(b, &p, NULL); if (memcmp(a, b, sizeof a)) { printf("     %d %%: drawn over the last one it is another picture\n", k); ok = 0; }
        int n = white(b, &from, &to); if (n < last || abs(n - 196 * k / 100) > 1 || from != 580 || to != 779) { printf("     %d %%: %d white, the box is %d to %d\n", k, n, from, to); ok = 0; } last = n;
        if (190 + ui_text_w(&UI_M, p.info[2][1]) > 568) { printf("     %d %%: the words run into the bar\n", k); ok = 0; }
    }
    CHECK(ok, "C7 the bar: as long as the figure says at 0 to 100 %, beside the words, and only it is drawn again");
    page(-1, 2); full_draw(b, &p, NULL); white(b, &from, &to); CHECK(from < 0, "C8 nothing measured yet: no bar");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAILED" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
