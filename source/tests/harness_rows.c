/* harness_rows.c -- ExtendRR bench: the MODS menu used by the names of its pages and rows. Included by harness.c, for
 * every mode that opens the menu.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
/* The menu by name: it writes the row its cursor is on to the log (menu_rows = on), so a test finds its row in any version */
static struct { char page[32], row[32], val[32]; int edit, open; } mr;
static char *mr_field(char *q, char *o, size_t n) { char *e = strchr(q, '|'); if (!e) return q; snprintf(o, n, "%.*s", (int)(e - q), q); return e + 1; }
static int mr_read(int ms)                       /* the log read on, up to ms until the menu says something: 1 = it did */
{
    static long off;
    char l[4096]; int got = 0;      /* a line that does not fit would stop the reading for good (songs) */
    for (int t = 0; ; t += 10) {
        FILE *f = fopen("/dev/shm/extendrr/extendrr.log", "r");
        if (f) {
            fseek(f, 0, SEEK_END); if (ftell(f) < off) off = 0;
            fseek(f, off, SEEK_SET);
            while (fgets(l, sizeof l, f) && strchr(l, '\n')) {
                char *p = strstr(l, " MENU_ROW "); off = ftell(f);
                if (p) { p = mr_field(p + 10, mr.page, sizeof mr.page); p = mr_field(p, mr.row, sizeof mr.row); p = mr_field(p, mr.val, sizeof mr.val); mr.edit = *p == '1'; got = 1; }
                else if (strstr(l, " MENU_OPEN (")) mr.open = 1;
                else if (strstr(l, " MENU_CLOSED (") || strstr(l, " MENU_NOT_OPENED")) { mr.open = 0; got = 1; }
            }
            fclose(f);
        }
        if (got || t >= ms) return got;
        usleep(10000);
    }
}
static int mk_alone;                             /* 1 = the key rule holds: MENU alone is ours (harness_keyrule.c) */
static void mk_shift_menu(void) { if (!mk_alone) mk_key(0x4103, 1, 0, 0); mk_key(0x020a, 0, 0, 0); mk_key(0x020a, 0, 2, 0); if (!mk_alone) mk_key(0x4103, 1, 2, 0); }
static int mk_open(void) { mr_read(0); mk_shift_menu(); mr_read(700); return mr.open; }
static void mk_shut(void) { mr_read(0); if (mr.open) mk_shift_menu(); usleep(150000); mr_read(0); }
static void mk_press(unsigned id) { mr_read(0); mk_key(id, 0, 0, 0); mk_key(id, 0, 2, 0); mr_read(700); }
static int mk_walk(const char *label)            /* down, then up, on this page */
{
    for (int way = 1; way >= -1; way -= 2)
        for (int i = 0; i < 40 && strcmp(mr.row, label); i++) {
            char was[32]; snprintf(was, sizeof was, "%s", mr.row);
            mk_key(0x4206, 1, 4, way);
            for (int t = 0; t < 30 && !strcmp(was, mr.row); t++) mr_read(10);
            if (!strcmp(was, mr.row)) break;      /* the end */
        }
    return !strcmp(mr.row, label);
}
/* The doors to a row, from the first page: the menu writes them once (MENU_WAY group|label|door|door, tree.h). page and label are those of
 * settings.c's table, so a test goes on finding its row when it moves to another page. "More" is the group "More...". page NULL: the
 * row that opens a page of that name */
static int mk_way(const char *page, const char *label, char door[3][32])
{
    static char ways[256][132]; static int n_ways;      /* kept here: some tests empty the log on their way */
    char l[4096], group[32], name[32]; int got = 0, n = 0;
    FILE *f = fopen("/dev/shm/extendrr/extendrr.log", "r");
    while (f && n < 256 && fgets(l, sizeof l, f)) {
        char *p = strstr(l, " MENU_WAY ");
        if (p) { p[10 + strcspn(p + 10, "\n")] = 0; snprintf(ways[n++], sizeof ways[0], "%s", p + 10); }
    }
    if (n) n_ways = n;                           /* a new start with other features left out writes its own */
    for (int i = 0; i < n_ways && !got; i++) {
        char *p = mr_field(ways[i], group, sizeof group); p = mr_field(p, name, sizeof name); p = mr_field(p, door[0], 32); snprintf(door[1], 32, "%s", p);
        got = !strcmp(name, label) && (page ? !strcmp(group, strcmp(page, "More") ? page : "More...") : strcmp(group, "MODS") != 0) && strcmp(door[0], "-");
    }
    if (f) fclose(f);
    if (!got) door[0][0] = door[1][0] = 0;
    return got;
}
static int mk_row(const char *page, const char *label)      /* the open menu to that row */
{
    char door[3][32] = { "", "", "" };
    mr_read(0);                                  /* where the cursor is by now: somebody may have turned without looking */
    int ok = mk_way(page, label, door), n;
    if (!ok && (ok = mk_way(NULL, page, door))) snprintf(door[door[0][0] ? door[1][0] ? 2 : 1 : 0], 32, "%s", page);      /* a line of a page that draws itself (Tests, Profiles) */
    for (n = 0; n < 3 && door[n][0]; n++) { }
    const char *there = n ? door[n - 1] : "MODS";
    if (ok && strcmp(mr.page, there)) {
        for (int i = 0; i < 4 && strcmp(mr.page, "MODS"); i++) mk_press(0x4207);
        for (int i = 0; i < n && ok; i++) { ok = mk_walk(door[i]); if (ok) mk_press(0x4206); }
    }
    ok = ok && !strcmp(mr.page, there) && mk_walk(label);
    if (!ok) printf("     no row %s > %s\n", page, label);
    return ok;
}
/* a row of two to its other value: a switch takes one push; a chooser opens, offers the other, takes it */
static void mk_flip(void)
{
    char was[32]; snprintf(was, sizeof was, "%s", mr.val);
    mk_press(0x4206);
    if (!mr.edit) return;
    for (int way = 1; way >= -1 && !strcmp(was, mr.val); way -= 2) { mk_key(0x4206, 1, 4, way); for (int t = 0; t < 30 && !strcmp(was, mr.val); t++) mr_read(10); }
    mk_press(0x4206);
}
/* open, that row, push, turn if it has a chooser, push, and close, if it did not close itself. steps 0: mk_flip */
static int mk_choose(const char *page, const char *label, int steps)
{
    mk_open(); int ok = mk_row(page, label);
    if (ok && !steps) mk_flip();
    else if (ok) { mk_press(0x4206); if (mr.edit) { for (int i = 0; i < (steps < 0 ? -steps : steps); i++) mk_turn(steps < 0 ? -1 : 1); mk_press(0x4206); } }
    mk_shut();
    return ok;
}
