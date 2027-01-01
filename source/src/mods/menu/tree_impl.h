/* tree_impl.h -- ExtendRR: the menu as the DJ sees it, the code of tree.h. One unit with settings.c, which includes it at its end:
 * whoever has the table, a test too, has the order and the names with it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
enum { T_AT, T_HEAD, T_ROW, T_ALSO, T_REST };
#define AT(page, door)       { T_AT,   page, door,  NULL, NULL },
#define HEAD(words)          { T_HEAD, 0,    words, NULL, NULL },
#define ROW(id, name, help)  { T_ROW,  0,    id,    name, help },
#define ALSO(id)             { T_ALSO, 0,    id,    NULL, NULL },
#define REST(group)          { T_REST, 0,    group, NULL, NULL },
static const struct { uint8_t what, page; const char *id, *name, *help; } TREE[] = {
#include "tree_order.h"
};
#undef AT
#undef HEAD
#undef ROW
#undef ALSO
#undef REST
#define N_TREE ((int)(sizeof TREE / sizeof *TREE))

static const char *const PAGE2[] = {             /* tree.h, from PG_SONGS on */
    "Songs", "Pads and cues", "Fun", "Safety", "Help", "Screens", "Speed", "Start picture", "Song rescue", "Loading",
    "Extra decks", "FX page settings", "This menu", "Screen off and sleep", "List columns", "Waveforms and colours" };
_Static_assert(sizeof PAGE2 / sizeof *PAGE2 == PG_ALL - PG_N, "a name for each page of the tree");
_Static_assert(PG_ALL <= 64 && N_SET < SET_MOST, "a bit for each page, profile-only rows start at SET_MOST");
static const char *page_name(int p) { return p < PG_N ? PAGE[p] : PAGE2[p - PG_N]; }

/* These doors have no place any more: their rows are one step nearer. studio/js/menu-tree.js has the same list */
static const struct { const char *id; int page; } GONE[] = {
    { "MODS/More...", PG_MAIN },
};
#define N_GONE ((int)(sizeof GONE / sizeof *GONE))

/* ---------------------- the order, put together once ---------------------- */
#define NOBODY 0xffff
#define NO_LINE 0xfffe                           /* no line of TREE has it, or it is one of GONE (one less) */
static struct { uint16_t at, row; uint8_t page, also; } TR_PLACE[N_SET + N_TREE];      /* at: its line of TREE */
static uint64_t tr_on[N_SET];                     /* bit p: it has a place on page p */
static uint16_t tr_home[N_SET], tr_line_of[N_SET]; /* its place in TR_PLACE; its ROW line of TREE */
static int tr_places, tr_claim, tr_ready;

static int tr_by_id(const char *id)                 /* a key, or "Group/Label" */
{
    const char *cut = strchr(id, '/');
    for (int i = 0; i < N_SET; i++) {
        if (!cut ? !strcmp(SET[i].key, id) : strlen(SET[i].group) == (size_t)(cut - id) && !strncmp(SET[i].group, id, (size_t)(cut - id)) && !strcmp(SET[i].label, cut + 1)) return (uint16_t)i;
    }
    return NOBODY;
}
/* Whoever asks first makes it, in well under a millisecond; somebody who asks meanwhile waits for it */
static void tree_made(void)
{
    static uint16_t found[N_TREE];
    int n = 0, page = 0, none = 0;
    if (__atomic_load_n(&tr_ready, __ATOMIC_ACQUIRE)) return;
    if (!__atomic_compare_exchange_n(&tr_claim, &none, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { while (!__atomic_load_n(&tr_ready, __ATOMIC_ACQUIRE)) usleep(1000); return; }
    for (int i = 0; i < N_SET; i++) tr_line_of[i] = tr_home[i] = NO_LINE;
    for (int t = 0; t < N_TREE; t++) {
        found[t] = TREE[t].what == T_ROW || TREE[t].what == T_ALSO ? (uint16_t)tr_by_id(TREE[t].id) : NOBODY;
        if (TREE[t].what == T_ROW && found[t] != NOBODY) tr_line_of[found[t]] = (uint16_t)t;
    }
    for (int k = 0; k < N_GONE; k++) { int i = tr_by_id(GONE[k].id); if (i != NOBODY) tr_line_of[i] = NO_LINE - 1; }
#define PUT(i, also_) do { TR_PLACE[n].row = (uint16_t)(i); TR_PLACE[n].page = (uint8_t)page; TR_PLACE[n].at = (uint16_t)t; TR_PLACE[n].also = also_; \
        if (tr_home[i] == NO_LINE || (!(also_) && TR_PLACE[tr_home[i]].also)) tr_home[i] = (uint16_t)n; tr_on[i] |= 1ull << page; n++; } while (0)
    for (int t = 0; t < N_TREE; t++) {
        if (TREE[t].what == T_AT) page = TREE[t].page;
        else if (found[t] != NOBODY) PUT(found[t], TREE[t].what == T_ALSO);
        else if (TREE[t].what == T_REST) for (int i = 0; i < N_SET; i++) if (tr_line_of[i] == NO_LINE && !strcmp(SET[i].group, TREE[t].id)) PUT(i, 0);
    }
#undef PUT
    tr_places = n;
    __atomic_store_n(&tr_ready, 1, __ATOMIC_RELEASE);
}

int tree_on(int i, int page) { tree_made(); return i >= 0 && i < N_SET && page >= 0 && page < PG_ALL && tr_on[i] >> page & 1; }
int tree_home(int i) { tree_made(); return i < 0 || i >= N_SET || tr_home[i] == NO_LINE ? -1 : TR_PLACE[tr_home[i]].page; }
int tree_page(int page) { return page == PG_MORE ? PG_MAIN : page; }
int tree_all(int page, uint16_t *out, int max)
{
    int n = 0;
    tree_made();
    for (int k = 0; k < tr_places && n < max; k++) if (TR_PLACE[k].page == page) out[n++] = TR_PLACE[k].row;
    return n;
}
int set_rows(int page, uint16_t *out, int max)
{
    int n = 0, all = tree_all(page, out, max);
    for (int k = 0; k < all; k++) if (set_on_page(out[k], page)) out[n++] = out[k];
    return n;
}
int tree_above(int page, int i)
{
    uint16_t row[TREE_LINES]; int n = tree_all(page, row, TREE_LINES), k = 0;
    while (k < n && row[k] != i) k++;
    if (k < n && SET[i].live == LV_STYLE && !set_usable(i)) {
        int screen = row_of("view");
        if (set_on_page(screen, page)) return screen;
    }
    for (k = k < n ? k : -1; k >= 0; k--) if (set_on_page(row[k], page) && (SET[row[k]].live != LV_STYLE || set_usable(row[k]))) return row[k];
    return -1;
}

/* --------------------------------- names ---------------------------------- */
static int door_row(int page)                    /* the row that opens it, by the tree's own word for it; NOBODY = none */
{
    for (int t = 0; t < N_TREE; t++) if (TREE[t].what == T_AT && TREE[t].page == page) return TREE[t].id[0] ? tr_by_id(TREE[t].id) : NOBODY;
    return NOBODY;
}
/* a name of tree_order.h that speaks of a part, and the same without it: a part that is left out is not named anywhere (core/features.c) */
static const char *less(const char *name)
{
    static const struct { const char *module, *with, *without; } L[] = { { "stems", "Pads, stems and cues", "Pads and cues" }, { "tips", "Menu and tips", "This menu" }, { "fx_page", "FX PAGE, EQ, MIXER", "EQ, MIXER" } };
    for (unsigned k = 0; name && k < sizeof L / sizeof *L; k++) if (!strcmp(name, L[k].with) && gone(L[k].module)) return L[k].without;
    return name;
}
const char *set_name(int i)
{
    if (i < 0 || i >= N_SET) return "";
    tree_made();
    if (SET[i].live == LV_STYLE && real(i) != i) return set_name(real(i));      /* Layout or Picture, as that view's page calls it */
    int t = tr_line_of[i];
    if (!strcmp(SET[i].key, "") && !strcmp(SET[i].label, "Auto") && (gone("radio") || gone("automix"))) return !gone("radio") ? "Radio" : !gone("automix") ? "Automix" : "Autoplay";      /* only what this build has */
    return t < N_TREE && TREE[t].name ? less(TREE[t].name) : SET[i].label;
}
static const char *set_says(int i)               /* its help line, before anything is asked */
{
    tree_made();
    int t = tr_line_of[i];
    return t < N_TREE && TREE[t].help ? TREE[t].help : SET[i].help;
}
const char *tree_title(int page)
{
    int door = page ? door_row(page) : NOBODY;
    return !page ? "MENU" : door != NOBODY ? set_name(door) : set_title(page);
}
int tree_up(int page)
{
    tree_made();
    if (page == PG_LIVE) return PG_TESTS;        /* a line of the page Tests, which has no row for it */
    for (int also = 0; also < 2; also++) for (int k = 0; k < tr_places; k++) {
        int i = TR_PLACE[k].row;
        if (TR_PLACE[k].also == also && (set_opens(i) == page || (page == PG_JOG && SET[i].live == LV_JOG))) return TR_PLACE[k].page;
    }
    return PG_MAIN;
}

/* The way as a text says it. The first page has a second door to CDJ View and to VJ View, each only while that view is on: the way that is
 * always there is the one that AT names. tree_up() is for BACK and for the shortest way */
int tree_up_always(int page) { int door = door_row(page), up = door != NOBODY ? tree_home(door) : -1; return up >= 0 ? up : tree_up(page); }

/* ------------------------------ sub-headings ------------------------------ */
static const char *head_of(int page, int i)
{
    const char *head = NULL; int at = -1;
    for (int k = 0; k < tr_places && at < 0; k++) if (TR_PLACE[k].page == page && TR_PLACE[k].row == i) at = TR_PLACE[k].at;
    for (int t = 0, on = 0; t <= at; t++) { if (TREE[t].what == T_AT) { on = TREE[t].page == page; head = NULL; } else if (on && TREE[t].what == T_HEAD) head = TREE[t].id; }
    return less(head);
}
int tree_lines(const menu_now *m, tree_line *out, int *at)
{
    const char *was = NULL, *head; int n = 0, more = 0;
    tree_made(); *at = 0;
    for (int k = 1; k < m->n && !more; k++) more = head_of(m->page, m->item[k]) != head_of(m->page, m->item[0]);      /* one part alone needs no name */
    for (int k = 0; k < m->n && n < TREE_LINES - 1; k++) {
        head = more ? head_of(m->page, m->item[k]) : NULL;
        if (head && head != was) { out[n].head = head; out[n++].item = 0; }
        was = head;
        if (k == m->at) *at = n;
        out[n].head = NULL; out[n++].item = m->item[k];
    }
    return n;
}

int tree_ways(int k, char *out, size_t n)
{
    if (k < 0 || k >= N_SET) return 0;
    int page = tree_home(k), up = page > 0 ? tree_up(page) : 0, a = page > 0 ? door_row(up > 0 ? up : page) : NOBODY, b = page > 0 && up > 0 ? door_row(page) : NOBODY;
    snprintf(out, n, "%s|%s|%s|%s", SET[k].group, SET[k].label, page < 0 ? "-" : a == NOBODY ? "" : SET[a].label, b == NOBODY ? "" : SET[b].label);
    return 1;
}

/* ------------------------------ what runs now ------------------------------
 * Green is for what sounds or runs at this moment, white for what is chosen. A row that is on only waits for a key
 * or a load most of the time: these are the ones that do something from the moment they are on */
int xrr_bfx_on(void) __attribute__((weak));
static int row_runs(int i)
{
    static const char *const KEY[] = { "groove", "practice", "monitor", "telemetry", "log_usb", "cpu_log", "debug" };
    int live = SET[i].live;
    if (live == LV_FX) return xrr_bfx_on && xrr_bfx_on();
    if (live == LV_RADIO || live == LV_RADIO + 5 || live == LV_AUTOPLAY || live == LV_ROLL || live == LV_SAMPLES) return 1;
    for (unsigned k = 0; k < sizeof KEY / sizeof *KEY; k++) if (!strcmp(SET[i].key, KEY[k])) return 1;
    return 0;
}
