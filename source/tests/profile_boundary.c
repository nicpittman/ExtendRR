/* profile_boundary.c -- run in the real host profile test of a scaffolded tree.
 * The scaffolded public row and the private sample rows round-trip without sharing a 16-bit profile ID.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
static void profile_boundary(void)
{
    static char text[SU_TEXT];
    static su_item items[SU_ITEMS];
    int bad = 0, strange = 0, rows = 0;

    CHECK(set_count() > 0 && set_count() < SET_MOST, "PRB1 every public menu row has a public tree ID");
    fresh("say_hello = off\nsample_1 = hold\nsample_2 = beat\n");
    size_t bytes = su_write(text, sizeof text - 1, &rows); text[bytes] = 0;
    CHECK(strstr(text, "say_hello = off\n") && strstr(text, "sample_1 = hold\n") && strstr(text, "sample_2 = beat\n"), "PRB2 the scaffolded public row and both private rows are written");
    CHECK(mine(text, bytes, &strange) == rows && !strange && !su_changes(SU_MINE, items), "PRB3 reading the saved profile changes nothing");
    int n = su_parse("say_hello = on\nsample_1 = one shot\nsample_2 = one shot\n", 55, items, &strange);
    CHECK(n == 3 && !strange && items[0].row >= 0 && items[0].row < set_count() && items[1].row >= SET_MOST && items[2].row >= SET_MOST &&
          items[0].row != items[1].row && items[1].row != items[2].row && items[2].row != items[0].row, "PRB4 the public row and both private rows keep separate IDs from SET_MOST on");
    CHECK(mine(text, bytes, &strange) == rows && !strange, "PRB5 the original profile is still intact");
    /* Parse into the same list that su_own_fill() saves, then restore the saved values through its public API. */
    n = su_parse("say_hello = on\nsample_1 = one shot\nsample_2 = one shot\n", 55, items, &strange);
    CHECK(n == 3 && !strange && !set_apply((int)items[0].row, (int)items[0].k) && is("say_hello", "on"), "PRB6 the public row applies through the real menu table");
    fresh("say_hello = off\nsample_1 = hold\nsample_2 = beat\n");
    MINE("say_hello = on\nsample_1 = one shot\nsample_2 = one shot\n", NULL);
    int changes = su_changes(SU_MINE, items);
    int applied = su_set(SU_MINE, &bad);
    CHECK(changes == 3 && applied == 3 && !bad && is("say_hello", "on") && is("sample_1", "one shot") && is("sample_2", "one shot"), "PRB7 all three saved rows apply independently");
    CHECK(su_undo(&bad) == 3 && is("say_hello", "off") && is("sample_1", "hold") && is("sample_2", "beat"), "PRB8 undo restores all three without a collision");
}
