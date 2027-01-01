/* mine_two.h -- ExtendRR: part of host_mine_test.c: two sticks that are copies of each other and were changed on different nights, the row
 * under the cursor when a library is read again, and a search in a list that is as long as a list can be.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
/* One power on, in a process of its own: MINE_DO = names of playlists to make, "|" between them; SWAP = stick A out and B in, without a gap */
static int night(const char *dir, char *what)
{
    snprintf(w_dir, sizeof w_dir, "%s", dir); T += 1000L * atoi(getenv("MINE_AT")); lib_swap(0, stick(2, big(2, 1500, 0))); steps(9000); xrr_brw_open(); tick();
    for (char *w = strtok(what, "|"); w; w = strtok(NULL, "|")) {
        T += 777;
        if (strcmp(w, "SWAP")) { list(2, 4); on(1); if (!menu("Make a playlist of it") || !press_(w)) return 2; tick(); steps(9000); continue; }
        sh("mv usb1/sda A && mv B usb1/sda"); lib_swap(0, stick(2, big(2, 1500, 0)));
        for (int i = 0; i < 80; i++) { steps(250); if (!sh("[ -f " LOGS "playlists/CLOSING.m3u8 ]")) { printf("     CLOSING.m3u8 was gone after %d ms\n", i * 250); return 3; } }
        steps(12000);
    }
    return brw_my_state() == TAGS_SAVED ? 0 : 4;
}
static int power_on(int at, const char *what) { char p[900]; snprintf(p, sizeof p, "MINE_AT=%d MINE_NIGHT='%s/two' MINE_DO='%s' '%s'", at, w_dir, what, t_self); return !system(p); }
static int both_have(const char *name)
{
    return sh("grep -q 'NAME\t%s' two/usb1/sda/ExtendRR_LOG/playlists.txt && grep -q 'NAME\t%s' two/usb1/sda/ExtendRR_LOG/playlists-copy.txt && [ $(grep -c '^../../Contents/' 'two/usb1/sda/ExtendRR_LOG/playlists/%s.m3u8') -gt 3 ]", name, name, name);
}
static void two_sticks(void)
{
    /* more changes on A than on B; as many; fewer */
    static const struct { const char *b, *a, *all[4]; } W[] = {
        { "CLOSING", "OPENING|PEAK TIME|SWAP", { "WARM UP", "CLOSING", "OPENING", "PEAK TIME" } },
        { "CLOSING", "OPENING|SWAP", { "WARM UP", "CLOSING", "OPENING", "OPENING" } },
        { "CLOSING|DEEP", "OPENING|SWAP", { "WARM UP", "CLOSING", "OPENING", "DEEP" } } };
    for (int i = 0; i < 3; i++) {
        int ok = sh("rm -rf two; mkdir -p two/usb1/sda two/usb2 && echo x > two/usb1/sda/ExtendRR.txt") && power_on(1, "WARM UP") && sh("cp -R two/usb1/sda two/B && mv two/usb1/sda two/A && mv two/B two/usb1/sda");
        ok = ok && power_on(2, W[i].b) && sh("mv two/usb1/sda two/B && mv two/A two/usb1/sda"); CHECK(ok, "D1 stick B is a copy of A; one night with B alone: %s", W[i].b);
        ok = power_on(3, W[i].a); for (int k = 0; k < 4; k++) ok = ok && both_have(W[i].all[k]);
        CHECK(ok, "D2 the next with A: %s, then B goes in: the playlists of both are on it, no file for the computer was gone in between", W[i].a);
    }
    sh("rm -rf two");
}
static void same_row(void)
{
    static const char *const ROW[] = { "Move this song", "Rename playlist", "Delete playlist", "To UP NEXT", "Whole list to TAG LIST", "Add to playlist", "Remove from the playlist", "Search", "Stock list" };
    int bad = 0, n = 0; open_mine("WARM UP");
    for (unsigned i = 0; i < sizeof ROW / sizeof *ROW; i++) {
        brw_more_off(); brw_menu_go(); if (!to(ROW[i])) continue;
        n++; lib_swap(0, stick(2, big(2, 1500, 0))); tick(); if (strcmp(under(), ROW[i])) { bad++; printf("     the cursor was on '%s' and is on '%s'\n", ROW[i], under()); }
    }
    brw_more_off(); CHECK(!bad && n >= 7, "D3 LIST MENU, the library is read again: the cursor stays on its row, on %d of them", n);
}
static int letter(void) { const brw_panel *p = brw_pan(); return p && p->kind == PAN_FIND ? p->at : -9; }
static void type(const char *w) { for (; *w; w++) { for (int n = 0; n < 60 && letter() != *w - 'A'; n++) { T += 400; xrr_brw_turn(letter() < *w - 'A' ? 1 : -1); } xrr_brw_push(); tick(); } }
static void searches(void)
{
    struct lib *l = big(2, 1500, 0); for (uint32_t i = 0; i < l->n; i++) l->t[i].comment = more_(l, "8A - Energy 6");
    lib_swap(0, stick(2, l)); tick(); int most = -1; for (int i = 0; i < brw_my_count(); i++) if (brw_my(i)->n == MY_MOST) most = i;
    CHECK(most >= 0, "D4 there is a playlist with %d songs", MY_MOST); if (most < 0) return;
    open_mine(brw_my(most)->name); const int all = (int)brl_nit; brw_find_here(); tick(); type("E"); brw_find_rest(); tick();
    CHECK(all == MY_MOST && (int)brl_nit == all + 1 && brl_it[brl_nit - 1].type == I_WIDE && (int)(sizeof brl_plays / sizeof *brl_plays) >= all + 1, "D4 a letter that all %d have: %u rows with the one for the whole stick, room for %d", all, brl_nit, (int)(sizeof brl_plays / sizeof *brl_plays)); draw(NULL);
    lib_swap(0, stick(2, big(2, 1500, 0))); tick();
    list(2, 4); for (int i = 0; i < 3; i++) { on(i); if (!brw_tag_count() || i >= brw_tag_count()) xrr_brw_tag(0); tick(); }
    top(); brw_find_go(); tick(); type("BR"); brw_find_rest(); tick(); const int first = (int)brl_nit; char was[64]; snprintf(was, sizeof was, "%s", name(0));
    brw_own_go(C_TAG); tick(); brw_find_here(); tick(); type("S"); brw_find_rest(); tick();
    int back = 0; for (int i = 0; i < 6 && !back; i++) { xrr_brw_back(); tick(); back = V.cat == C_FIND && V.lvl == L_TRK && !brw_here_name() && !strcmp(V.ctxname, "BR"); }
    CHECK(first > 1 && back && (int)brl_nit == first && !strcmp(name(0), was), "D5 a search in the stick, the TAG LIST, a search in that, and BACK: the first search has its %d songs again (%u)", first, brl_nit); top();
}
