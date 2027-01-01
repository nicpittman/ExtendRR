/* host_tree_test.c -- ExtendRR: host test of the menu's order and names (src/mods/menu/tree_order.h, tree_impl.h) on the real table.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing is lost: each row that the menu had before (menu_rows_was.h) is there, with every choice, and no more presses away. Then the
 * order itself: each row has a place, each page a way in and out, no name twice on a page, the sub-headings are where they belong.
 * T9 names the rows that have no line in tree_order.h yet (they stand at the end of their group) and the lines that no row answers to
 * (a part that is not in this build). `host_tree_test table` prints the table of old and new places. Run from the source folder.
 */
#include "host.h"
static int t_mods = 1, t_view = 1, t_stems, t_stems4, t_stems_page = 1, t_cfg_fail;
static int cfg_text(const char *key, char *out, size_t n)
{
    if (!strcmp(key, "test_profile")) { snprintf(out, n, "developer"); return 1; }
    if (!strcmp(key, "stems")) { snprintf(out, n, "%s", t_stems ? "on" : "off"); return 1; }
    if (!strcmp(key, "stems4")) { snprintf(out, n, "%s", t_stems4 ? "on" : "off"); return 1; }
    if (!strcmp(key, "stems_page")) { snprintf(out, n, "%s", t_stems_page ? "on" : "off"); return 1; }
    if (strcmp(key, "view")) return 0; snprintf(out, n, "%s", t_view == 1 ? "cdj view" : t_view ? "vj view" : "player"); return 1;
}
int xrr_cfg(const char *key, char *out, size_t n) { return cfg_text(key, out, n); }
int xrr_cfg_on(const char *key, int def) { char v[8]; return cfg_text(key, v, sizeof v) ? !strcmp(v, "on") : strcmp(key, "radio") && strcmp(key, "movies") ? def : !strcmp(key, "movies"); }
int xrr_cfg_set(const char *key, const char *val) { if (t_cfg_fail) return -1; if (!strcmp(key, "stems")) t_stems = !strcmp(val, "on"); else if (!strcmp(key, "stems4")) t_stems4 = !strcmp(val, "on"); else if (!strcmp(key, "stems_page")) t_stems_page = !strcmp(val, "on"); return 0; }
int xrr_mods_on(void) { return t_mods; }
#include "../src/core/features.c"
int xrr_module_switch(const char *name, int *on) { (void)name; *on = 1; return 1; }
int xrr_module_count(void) { return 1; }
const char *xrr_module_state(int i, int *st) { (void)i; *st = 1; return "cdjview"; }
int xrr_module_loaded(int i) { (void)i; return 1; }
const char *xrr_cdjview_why(int view) { (void)view; return NULL; }
int xrr_cfx_info(int *b, int *n, int *on) { *b = *on = 0; *n = 1; return 0; }
int xrr_cfx_bank_fx(int bank, const char **fx) { (void)bank; (void)fx; return 0; }
int xrr_movie_count(void) { return 2; }
#include "../src/ask/live.h"
static int t_live;                               /* 1 = RADIO, MIX and MY BANK, twice, are chosen */
int live_now(int l) { return !t_live ? 0 : l == LV_CFX ? 5 : l == LV_FXBANK ? 4 : l == LV_RADIO ? 1 : l == LV_RADIO + 5 ? 2 : l == LV_DECKS ? 1 : 0; }
int live_choices(int l) { return l == LV_CFX ? 6 : l == LV_FXBANK ? 5 : l == LV_RADIO + 5 ? 3 : 2; }
void live_text(int l, int k, char *out, size_t n) { (void)l; snprintf(out, n, "%s", k ? "ON" : "OFF"); }
int live_apply(int l, int k) { (void)l; (void)k; return 0; }
const char *live_help(int l) { (void)l; return NULL; }
const char *xrr_radio_help(int row) { (void)row; return NULL; }
int xrr_automix_brings(void) { return 0; }
int live_clips(void) { return 1; }
#include "../src/mods/menu/settings.c"
const menu_page *filled(int page) { static const menu_page P; uint16_t r[1]; return page != PG_INFO && !tree_all(page, r, 1) ? &P : NULL; }      /* a page that has no rows is one that its own file draws */

static const struct { const char *group, *label, *key, *choices; int presses; } HAD[] = {
#define WAS(group, label, key, choices, presses) { group, label, key, choices, presses },
#include "menu_rows_was.h"
};
#define N_HAD ((int)(sizeof HAD / sizeof *HAD))
static int row(const char *group, const char *label) { for (int i = 0; i < N_SET; i++) if (!strcmp(SET[i].group, group) && !strcmp(SET[i].label, label)) return i; return -1; }
static int gone_door(int i) { for (int k = 0; k < N_GONE; k++) if (tr_by_id(GONE[k].id) == i) return 1; return 0; }
static int doors(int page) { int n = 0; for (; page > 0 && n < 9; n++) page = tree_up(page); return page < 0 ? 9 : n; }
static int presses(int i) { return 2 + doors(tree_home(i)); }      /* MENU, the doors, PUSH */
static int has_choice(const char *list, const char *c, size_t l) { for (; *list; list += strcspn(list, "|"), list += *list == '|') if (strcspn(list, "|") == l && !strncmp(list, c, l)) return 1; return 0; }
static const char *way(int i) { static char w[120]; int page = tree_home(i), up = page > 0 ? tree_up(page) : 0; snprintf(w, sizeof w, "MENU%s%s%s%s", up > 0 ? " > " : "", up > 0 ? tree_title(up) : "", page > 0 ? " > " : "", page > 0 ? tree_title(page) : ""); return w; }

/* Rows that may be further away than menu_rows_was.h says, and how far. Only the owner adds one. 30 December 2026, "cleaner, more obvious": these
 * three left the first page for the group they belong to */
static const struct { const char *id; int presses; } MOVED[] = { { "MODS/All screens", 3 }, { "MODS/Waveform", 3 }, { "MODS/Song list", 3 } };

/* The rows that stand a second time (ALSO), and where. A setting has one home; a link is for a page where a DJ looked for it first. A new one
 * is a decision: write it here with its reason. PG_MAIN: changed during a set. PG_LOADING: "where does a song start, does it start by
 * itself?" on one page */
static const struct { const char *id; int page; } LINKS[] = {
    { "MODS/Number of decks", PG_XDECKS },
    { "MODS/Beat FX", PG_FX }, { "MODS/Color FX", PG_FX },
    { "Player settings/Load lock", PG_LOADING }, { "Player settings/Hot cue load", PG_LOADING },
    { "Player settings/Auto cue deck 1", PG_LOADING }, { "Player settings/Auto cue deck 2", PG_LOADING }, { "Player settings/Auto cue level", PG_LOADING },
    { "MODS/Waveform", PG_CDJ },      /* a DJ looked for it there twice */
    { "MODS/Song list", PG_SCREENS }, { "tag_list", PG_SCREENS },      /* that page has every screen */
    { "Player settings/Brightness", PG_DISPLAY }, { "Player settings/Stock screen saver", PG_OFF }, { "Player settings/Power off by itself", PG_OFF },
    { "Player settings/Hot cue load", PG_PADS }, { "Player settings/Hot cue colours", PG_PADS },
    { "Logs and tests/Save log", PG_HELP },
};
#define N_LINKS ((int)(sizeof LINKS / sizeof *LINKS))
#define TWICE_LINKED "Player settings/Hot cue load"      /* the only row that stands in three places */

static void table(void)
{
    printf("| row | old place | presses | new place | presses | new name |\n|---|---|---|---|---|---|\n");
    for (int k = 0; k < N_HAD; k++) {
        int i = row(HAD[k].group, HAD[k].label), out = i < 0 || gone_door(i), to = out ? tree_page(set_opens(i)) : 0;
        printf("| %s | %s%s | %d | ", HAD[k].label, strcmp(HAD[k].group, "MODS") ? strcmp(HAD[k].group, "More...") && strcmp(HAD[k].group, "CDJ View") && strcmp(HAD[k].group, "VJ View") ? "More > " : "" : "first page", strcmp(HAD[k].group, "MODS") ? HAD[k].group : "", HAD[k].presses);
        if (out) printf("(a door; its rows: %s%s) | - | |\n", to ? "MENU > " : "MENU", to ? tree_title(to) : "");
        else printf("%s | %d | %s |\n", way(i), presses(i), strcmp(set_name(i), HAD[k].label) ? set_name(i) : "");
    }
    for (int i = 0; i < N_SET; i++) { int old = 0; for (int k = 0; k < N_HAD; k++) old |= row(HAD[k].group, HAD[k].label) == i; if (!old) printf("| (new) | | | %s | %d | %s |\n", way(i), presses(i), set_name(i)); }
}

int main(int argc, char **argv)
{
    uint16_t r[TREE_LINES]; char w[120]; int bad;
    xrr_features_read();                         /* the test mode with every row */
    if (argc > 1 && !strcmp(argv[1], "table")) { table(); return 0; }

    bad = 0;
    for (int k = 0; k < N_HAD; k++) if (row(HAD[k].group, HAD[k].label) < 0) {      /* another name in the table is no loss while the key is there */
        int same = -1; for (int i = 0; i < N_SET && HAD[k].key[0]; i++) if (!strcmp(SET[i].key, HAD[k].key)) same = i;
        if (same < 0) { printf("     LOST: %s > %s\n", HAD[k].group, HAD[k].label); bad++; }
    }
    CHECK(!bad && N_HAD > 160, "T1 every row that the menu had is in the table");
    bad = 0;
    for (int k = 0; k < N_HAD; k++) { int i = HAD[k].key[0] ? tr_by_id(HAD[k].key) : row(HAD[k].group, HAD[k].label);
        for (const char *c = HAD[k].choices; i >= 0 && i < N_SET && *c; c += strcspn(c, "|"), c += *c == '|') if (!has_choice(SET[i].choices, c, strcspn(c, "|"))) { printf("     %s has lost a choice: %s\n", HAD[k].label, c); bad++; } }
    CHECK(!bad, "T2 ... with every choice it had");
    bad = 0;
    for (int i = 0; i < N_SET; i++) if (!gone_door(i) && tree_home(i) < 0) { printf("     no place: %s > %s\n", SET[i].group, SET[i].label); bad++; }
    for (int k = 0; k < N_GONE; k++) { int i = tr_by_id(GONE[k].id); if (i != NOBODY && (tree_home(i) >= 0 || tree_page(set_opens(i)) != GONE[k].page)) { printf("     %s\n", GONE[k].id); bad++; } }
    CHECK(!bad, "T3 every row has a place; a door that is gone leads to where their rows are now");
    bad = 0;
    for (int k = 0; k < N_HAD; k++) {
        int i = HAD[k].key[0] ? tr_by_id(HAD[k].key) : row(HAD[k].group, HAD[k].label), may = HAD[k].presses;
        for (unsigned m = 0; m < sizeof MOVED / sizeof *MOVED; m++) if (i >= 0 && tr_by_id(MOVED[m].id) == i) may = MOVED[m].presses;
        if (i >= 0 && i < N_SET && !gone_door(i) && presses(i) > may) { printf("     %s: %d presses, it had %d\n", HAD[k].label, presses(i), HAD[k].presses); bad++; }
    }
    for (unsigned m = 0; m < sizeof MOVED / sizeof *MOVED; m++) if (tr_by_id(MOVED[m].id) == NOBODY || presses(tr_by_id(MOVED[m].id)) != MOVED[m].presses) { printf("     MOVED is not true any more: %s\n", MOVED[m].id); bad++; }
    CHECK(!bad, "T4 no row is more presses away than before, but for the three that were moved on purpose");

    bad = 0;                                     /* everything on, each view, each page: what is there can be walked to */
    static uint8_t seen[N_SET];
    for (t_live = 0; t_live < 2; t_live++) for (t_view = 1; t_view <= 2; t_view++) for (int p = 0; p < PG_ALL; p++) for (int k = 0, n = set_rows(p, r, TREE_LINES); k < n; k++) { seen[r[k]] = 1; if (doors(p) > 2) bad++; }
    t_live = 0; t_mods = 0; for (int k = 0, n = set_rows(PG_MAIN, r, TREE_LINES); k < n; k++) seen[r[k]] = 1;
    CHECK(set_rows(PG_MAIN, r, TREE_LINES) == 3 && SET[r[0]].live == LV_ALL, "T5 with the mods off: All mods, Save log, Info");
    t_mods = 1; t_view = 1;
    static const char *const WHEN[] = { "deck_color_1", "deck_color_2", "deck_color_3", "deck_color_4", "menu_alpha", "rickroll_key", "saver_time", "saver_picture", "saver_light", "deckc_vinyl", "deckc", "tour_start" };      /* only with another setting: set_on_page */
    for (int i = 0; i < N_SET; i++) { int when = gone_door(i) || SET[i].live == LV_PROBE; for (unsigned k = 0; k < sizeof WHEN / sizeof *WHEN; k++) when |= !strcmp(SET[i].key, WHEN[k]); if (!seen[i] && !when) { printf("     never shown: %s > %s\n", SET[i].group, SET[i].label); bad++; } }
    CHECK(!bad, "T6 every row is shown on a page that has a way to it, two doors at most");
    bad = 0;
    for (t_view = 1; t_view <= 2; t_view++) for (int p = 0; p < PG_ALL; p++) for (int k = 0, n = set_rows(p, r, TREE_LINES); k < n; k++) for (int o = 0; o < k; o++) if (r[o] == r[k] || !strcmp(set_name(r[o]), set_name(r[k]))) { printf("     twice on %s: %s\n", tree_title(p), set_name(r[k])); bad++; }
    CHECK(!bad, "T7 no row and no name twice on a page");

    bad = 0; t_view = 1;
    for (int p = 0; p < PG_ALL; p++) {
        menu_now m; tree_line l[TREE_LINES]; int at; memset(&m, 0, sizeof m); m.page = p; m.n = set_rows(p, r, TREE_LINES); m.item = r; m.at = -1;
        for (m.at = 0; m.at < m.n; m.at++) {
            int n = tree_lines(&m, l, &at), items = 0, heads = 0;
            for (int k = 0; k < n; k++) { items += !l[k].head; heads += l[k].head != NULL; if (l[k].head && (k == n - 1 || l[k + 1].head)) bad++; }      /* a heading over nothing */
            bad += items != m.n || l[at].head || l[at].item != r[m.at] || heads == 1 && p != PG_MAIN || n > TREE_LINES - 8;
        }
    }
    CHECK(!bad, "T8 the lines of each page: every row once, no heading over nothing, the cursor on its row");
    int unnamed = 0, nobody = 0;
    for (int i = 0; i < N_SET; i++) if (tr_line_of[i] == NO_LINE) { printf("     no line in tree_order.h yet, at the end of its group: %s > %s\n", SET[i].group, SET[i].label); unnamed++; }
    for (int t = 0; t < N_TREE; t++) if (TREE[t].what == T_ROW && tr_by_id(TREE[t].id) == NOBODY) { printf("     no such row in this build: %s\n", TREE[t].id); nobody++; }
    for (int k = 0; tree_ways(k, w, sizeof w); k++) if (!strchr(w, '|')) bad++;
    char say[96]; snprintf(say, sizeof say, "T9 %d rows, %d before; %d new ones without a line, %d lines without a row", N_SET, N_HAD, unnamed, nobody);
    CHECK(!bad, say);
    bad = 0; int named = 0;
    for (unsigned s = 0; s < sizeof SHIPPED / sizeof *SHIPPED; s++) for (int i = 0; i < N_SET; i++) if (!strcmp(SET[i].key, SHIPPED[s].key)) {
        const int k = set_default(i); char t[24] = ""; if (k >= 0) set_text(i, k, t, sizeof t);
        if (k < 0 && strcmp(SHIPPED[s].key, "colorfx_bank2")) { bad++; printf("     %s = %s: the menu has no such choice\n", SHIPPED[s].key, SHIPPED[s].is); } else named += k >= 0;
    }
    snprintf(say, sizeof say, "T10 the default of %d settings is a choice the menu has", named); CHECK(!bad && named > 90, say);
    /* rows that rest: away, and the row that brings them says how many; there, and it says nothing */
    bad = 0; t_view = 1; int rows = 0;
    for (unsigned k = 0; k < sizeof ONLY / sizeof *ONLY; k++) {
        const struct only *o = &ONLY[k]; int row = -1, of = -1;
        for (int i = 0; i < N_SET; i++) { if (only_is(o->row ? o->row : "?", o->live, i)) row = i; if (only_is(o->of ? o->of : "?", o->of_live, i)) of = i; }
        if (row < 0 || of < 0) { bad++; printf("     no such row: %s, %s\n", o->row ? o->row : "live", o->of ? o->of : "live"); continue; }
        rows++; if (!o->of_live) continue;
        const int page = o->of_live == LV_CFX || o->of_live == LV_FXBANK ? PG_FX : o->of_live == LV_DECKS ? PG_XDECKS : PG_RADIO;
        for (t_live = 0; t_live < 2; t_live++) { int there = 0, n = set_brings(of, page, w, sizeof w); for (int p = 0; p < PG_ALL; p++) there |= set_on_page(row, p); if (there != t_live || !n != t_live || !*w != t_live) { bad++; printf("     %s with %s %d: there %d, says %s\n", set_name(row), set_name(of), t_live, there, w); } }
        t_live = 0;
    }
    snprintf(say, sizeof say, "T11 %d rows are there only while they do something, and the row that brings them says so", rows); CHECK(!bad && rows > 20, say);
    /* the menu stays tidy: one home for each row, a second place only where LINKS allows it */
    bad = 0;
    for (int t = 0; t < N_TREE; t++) for (int u = 0; TREE[t].what == T_ROW && u < t; u++) if (TREE[u].what == T_ROW && !strcmp(TREE[t].id, TREE[u].id)) { printf("     two homes: %s\n", TREE[t].id); bad++; }
    CHECK(!bad, "T12 a row has one home");
    bad = 0; int links = 0, page = 0;
    for (int t = 0; t < N_TREE; t++) {
        if (TREE[t].what == T_AT) page = TREE[t].page;
        if (TREE[t].what != T_ALSO) continue;
        int ok = 0, more = 0; links++;
        for (int k = 0; k < N_LINKS; k++) ok |= LINKS[k].page == page && !strcmp(LINKS[k].id, TREE[t].id);
        for (int u = 0; u < t; u++) more += TREE[u].what == T_ALSO && !strcmp(TREE[u].id, TREE[t].id);
        if (!ok || more > !strcmp(TREE[t].id, TWICE_LINKED)) { printf("     a link that is not in LINKS, or one too many: %s on %s\n", TREE[t].id, page_name(page)); bad++; }
    }
    CHECK(!bad && links == N_LINKS, "T13 a second place only where LINKS allows it, and every one of LINKS is there");
    bad = 0;
    for (int p = 1; p < PG_ALL; p++) { int up = tree_up(p); if (up >= 0 && !strcmp(tree_title(p), up ? tree_title(up) : "MENU")) { printf("     named as the page above it: %d %s\n", p, tree_title(p)); bad++; } }
    CHECK(!bad, "T14 no page is called as the page above it");
    RESULT();
}
