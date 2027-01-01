/* What Studio reads from the menu: where it is, its rows, and Info's lines.
 * Rows are read from settings.c's table in the order of ../../../source/src/mods/menu/tree_order.h, so a new row needs nothing here. */
#include "../rrfx/rrfx.h"
#include "../colorfx/colorfx.h"
#include "../wave/wave.h"
#include "../cdjview/cdjview.h"
#include "../beatx/beatx.h"
#include "../keys/keys.h"
#include "../slip/slip.h"
#include "../mixer/mixer.h"
#include "../screen/screen.h"
EXPORT(studio_menu_open) int studio_menu_open(void) { return mn_shown; }
EXPORT(studio_menu_mode) int studio_menu_mode(void) { return mn_shown_mode; }
EXPORT(studio_menu_page) int studio_menu_page(void) { return mn_page; }
EXPORT(studio_menu_editing) int studio_menu_editing(void) { return g_edit; }
EXPORT(studio_menu_choice) int studio_menu_choice(void) { return g_cand; }
#ifdef XRR_LOOK_H                         /* the menu with two looks: its own lists, the look's words */
/* A row is its place on the page, from the top. The list is made when somebody asks how many there are, or where the cursor is */
static struct { int page, n; uint16_t row[TREE_LINES]; } g_rows = { .page = -1 };
EXPORT(studio_menu_rows) int studio_menu_rows(int page)
{
    g_rows.page = page;
    return g_rows.n = page < 0 || page >= PG_ALL || page == PG_INFO || filled(page) ? 0 : set_rows(page, g_rows.row, TREE_LINES);      /* a page that another file fills has its own */
}
static int row_at(int page, int k) { if (page != g_rows.page) studio_menu_rows(page); return k >= 0 && k < g_rows.n ? g_rows.row[k] : -1; }
EXPORT(studio_menu_row) int studio_menu_row(void) { int n = studio_menu_rows(mn_page), k = 0; while (k < n - 1 && g_rows.row[k] != mn_row[mn_page]) k++; return k; }
static const char *row_label(int page, int k) { int i = row_at(page, k); return i < 0 ? "" : set_name(i); }
/* What settings.c calls it, which is what the log and the tests say. Two of a page with the same word there: as it is written */
EXPORT(studio_menu_id) const char *studio_menu_id(int page, int k)
{
    int i = page == mn_page && filled(page) ? -1 : row_at(page, k);
    for (int o = 0; i >= 0 && o < g_rows.n; o++) if (o != k && !strcmp(set_at(g_rows.row[o])->label, set_at(i)->label)) return set_name(i);
    return i < 0 ? "" : set_at(i)->label;
}
static void row_value(int page, int k, char *v, size_t n)
{
    int row = row_at(page, k), edit = page == mn_page && g_edit && row == mn_row[page];
    if (row < 0) return;
    set_text(row, edit ? g_cand : -1, v, n);
    if (set_usable(row) < 0) snprintf(v, n, "N/A");
}
/* Save log (savelog.c writes to a stick; Studio has none to write to) */
static int g_no_stick;
int savelog_start(void) { g_no_stick = 1; xrr_log("SAVELOG not in Studio"); return 0; }
const char *savelog_text(void) { return g_no_stick ? "NOT IN STUDIO" : "SAVE"; }
long savelog_read(const char *file, void *to, size_t most, char *where, size_t n) { (void)file; (void)to; (void)most; (void)where; (void)n; return -1; }
void savelog_rest(void) { g_no_stick = 0; }
static int g_put_st = -1;                        /* the terminal's text becomes a download, the others have no stick */
int savelog_put(const char *name, const char *text) { if (strcmp(name, "terminal") || sim_save_text(name, text)) return -1; g_put_st = 1; return 0; }
const char *savelog_put_said(int *state) { *state = g_put_st; return g_put_st > 0 ? "terminal.txt (a download)" : "NOT IN STUDIO"; }
static int g_asked_to_save;
int xrr_save_now(const char *who) { g_asked_to_save = 1; xrr_log("SAVE_NOW %s: not in Studio", who); return 0; }
int xrr_save_state(void) { return g_asked_to_save ? -1 : 0; }
const char *xrr_save_said(void) { return g_asked_to_save ? "NOT SAVED: NOT IN STUDIO" : ""; }
int arcade_file_read(char *text, size_t cap) { (void)text; (void)cap; return 0; }
int arcade_file_save(const char *text, size_t n) { (void)text; (void)n; xrr_log("ARCADE scores not saved: not in Studio"); return -1; }
EXPORT(studio_menu_style) const char *studio_menu_style(void) { return mn_look->name; }
#else
EXPORT(studio_menu_row) int studio_menu_row(void) { return mn_page == 2 ? g_dcur : mn_page == 3 ? g_xcur : g_cur; }
EXPORT(studio_menu_rows) int studio_menu_rows(int page) { return page == 2 ? (int)(sizeof DLABEL / sizeof *DLABEL) : page == 3 ? (int)(sizeof XLABEL / sizeof *XLABEL) : page == 0 ? IT_N : 0; }
static const char *row_label(int page, int row) { return page == 2 ? DLABEL[row] : page == 3 ? XLABEL[row] : LABEL[row]; }
static void row_value(int page, int row, char *v, size_t n)
{
    static snap s;
    uint16_t color;
    snap_take(&s);
    if (page == 2) dvalue_str(&s, row, v, n, &color);
    else if (page == 3) xvalue_str(&s, row, v, n, &color);
    else value_str(&s, row, v, n, &color);
}
EXPORT(studio_menu_style) const char *studio_menu_style(void) { return ""; }
#endif
EXPORT(studio_menu_label) const char *studio_menu_label(int page, int row)
{
#ifdef XRR_FILLED_H
    if (page == mn_page && filled(page)) return filled_row();
#endif
    const char *s = row_label(page, row);
    return s ? s : "";
}
/* A row's value, in the menu's own words */
EXPORT(studio_menu_page_value) const char *studio_menu_page_value(int page, int row)
{
    static char v[48];
    v[0] = 0;
    if (row >= 0) row_value(page, row, v, sizeof v);
    return v;
}
EXPORT(studio_menu_value) const char *studio_menu_value(int row) { return studio_menu_page_value(0, row); }
EXPORT(studio_info_count) int studio_info_count(void) { return (int)(sizeof mn_info / sizeof mn_info[0]); }
EXPORT(studio_info_line) const char *studio_info_line(int i)
{
    if (i < 0 || i >= studio_info_count()) return "";
#ifdef XRR_LOOK_H                         /* the two lines each look words for itself */
    static char l[48];
    int on = 0;
    for (int k = 0; k < mn_nimod; k++) on += mn_imod[k].st > 0;
    if (i == 1) { snprintf(l, sizeof l, "Mods %d on", on); return l; }
    if (i == 5) { snprintf(l, sizeof l, "See-through %d/255", g_alpha); return l; }
#endif
    return mn_info[i];
}

/* The time of each brake step (glue/slip_live.c); slip.c reads the player's table. */
EXPORT(studio_vsa_ms) int studio_vsa_ms(int v) { return xrr_vsa_ms(v); }

/* Settings through the modules' own getters and setters. get: -1 = the module is not running. */
enum { S_FX_TYPE, S_FX_ON, S_BANK, S_BANKS, S_COLOR_ON, S_WAVE, S_EXTRA, S_KEYS, S_LEFT, S_EQ, S_FX_CHANNEL, S_KEEP, S_BRAKE_MODE, S_BRAKE1, S_BRAKE2, S_NEEDLE, S_BROWSER, S_TAGLIST, S_N };
static const char *const S_NAME[S_N] = { "beatFxType", "beatFxOn", "colorFxBank", "colorFxBanks", "colorFxOn", "waveform", "beatFxExtra", "keyNotation", "playheadLeft",
    "eq600", "fxChannel", "slipAfterLoad", "brakeMode", "brake1", "brake2", "needleLock", "browserMods", "tagList" };
int xrr_brw_tags_on(void) __attribute__((weak));     /* tag_list = extendrr: TAG LIST is the tagged songs, held Up Next. Else it is Up Next (../mods/browse/taglist.h) */
EXPORT(studio_setting_count) int studio_setting_count(void) { return S_N; }
EXPORT(studio_setting_name) const char *studio_setting_name(int i) { return i >= 0 && i < S_N ? S_NAME[i] : ""; }
EXPORT(studio_get) int studio_get(int i)
{
    int a = 0, b = 0, c = 0, rc = 0;
    xrr_deckset d;
    memset(&d, 0, sizeof d);
    switch (i) {
    case S_FX_TYPE: case S_FX_ON: rc = xrr_rrfx_info(&a, &b); return rc < 0 ? -1 : i == S_FX_TYPE ? a : b;
    case S_BANK: case S_BANKS: case S_COLOR_ON: rc = xrr_cfx_info(&a, &b, &c); return rc < 0 ? -1 : i == S_BANK ? a : i == S_BANKS ? b : c;
    case S_WAVE: return xrr_wave_look();
    case S_EXTRA: return xrr_beatx_info(&a) < 0 ? -1 : a;
    case S_KEYS: return xrr_keys_info(&a) < 0 ? -1 : a;
    case S_LEFT: return xrr_screen_playhead_info(&a) < 0 ? -1 : a;
    case S_EQ: case S_FX_CHANNEL: rc = xrr_mixer_info(&a, &b); return rc < 0 ? -1 : i == S_EQ ? a : b;
    case S_BROWSER: return mn_brw_mods;
    case S_TAGLIST: return xrr_brw_tags_on ? xrr_brw_tags_on() : -1;
    }
    if (i < S_KEEP || i > S_NEEDLE || xrr_deck_info(&d) < 0) return -1;
    return i == S_KEEP ? d.keep : i == S_BRAKE_MODE ? d.mode : i == S_BRAKE1 ? d.vsa[0] : i == S_BRAKE2 ? d.vsa[1] : d.needlelock;
}
EXPORT(studio_set) int studio_set(int i, int v)
{
    switch (i) {
    case S_FX_TYPE: return xrr_rrfx_set_type(v);
    case S_FX_ON: return xrr_rrfx_set_on(v);
    case S_BANK: return xrr_cfx_set_bank(v);
    case S_COLOR_ON: return xrr_cfx_set_on(v);
    case S_WAVE: return xrr_wave_set(v);
    case S_EXTRA: return xrr_beatx_set(v);
    case S_KEYS: return xrr_keys_set(v);
    case S_LEFT: return xrr_screen_set_playhead(v);
    case S_EQ: return xrr_mixer_set_eq(v);
    case S_FX_CHANNEL: return xrr_mixer_set_fx(v);
    case S_KEEP: return xrr_deck_set_keep(v);
    case S_BRAKE_MODE: return xrr_deck_set_mode(v);
    case S_BRAKE1: return xrr_deck_set_vsa(0, v);
    case S_BRAKE2: return xrr_deck_set_vsa(1, v);
    case S_NEEDLE: return xrr_deck_set_needlelock(v);
    case S_BROWSER: mn_brw_mods = !!v; return 0;
    }
    return -1;
}
EXPORT(studio_rrfx_name) const char *studio_rrfx_name(int type) { return xrr_rrfx_name(type); }
