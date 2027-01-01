/* host_stemsettings_test.c -- ExtendRR: the single Stems row and its stems4 mapping.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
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
int xrr_module_switch(const char *name, int *on) { *on = !strcmp(name, "stems") ? t_stems : 1; return 1; }
int xrr_module_count(void) { return 1; }
const char *xrr_module_state(int i, int *st) { (void)i; *st = 1; return "stems"; }
int xrr_module_loaded(int i) { (void)i; return 1; }
const char *xrr_cdjview_why(int view) { (void)view; return NULL; }
int xrr_cfx_info(int *b, int *n, int *on) { *b = *on = 0; *n = 1; return 0; }
int xrr_cfx_bank_fx(int bank, const char **fx) { (void)bank; (void)fx; return 0; }
int xrr_movie_count(void) { return 2; }
#include "../src/ask/live.h"
int live_now(int l) { return 0; }
int live_choices(int l) { return l == LV_CFX ? 6 : l == LV_FXBANK ? 5 : l == LV_RADIO + 5 ? 3 : 2; }
void live_text(int l, int k, char *out, size_t n) { (void)l; snprintf(out, n, "%s", k ? "ON" : "OFF"); }
int live_apply(int l, int k) { (void)l; (void)k; return 0; }
const char *live_help(int l) { (void)l; return NULL; }
const char *xrr_radio_help(int row) { (void)row; return NULL; }
int xrr_automix_brings(void) { return 0; }
int live_clips(void) { return 1; }
#include "../src/mods/menu/settings.c"
const menu_page *filled(int page) { static const menu_page P; uint8_t r[1]; return page != PG_INFO && !tree_all(page, r, 1) ? &P : NULL; }

int main(void)
{
    xrr_features_read();
    int sr = tr_by_id("stems"), page = tr_by_id("stems_page"), extra = tr_by_id("stems4");
    t_stems = t_stems4 = 0; t_cfg_fail = 0;
    CHECK(sr >= 0 && set_choices(sr) == 3 && !strcmp(SET[sr].choices, "off|on|on + 3/4") && !set_now(sr) && !set_on_page(extra, PG_DECKS) && !set_on_page(-1, PG_DECKS), "S4 one Stems row has OFF, ON and ON + 3/4; a missing stems4 index is inert");
    CHECK(!set_apply(sr, 2) && t_stems && t_stems4 && set_now(sr) == 2, "S4 ON + 3/4 writes both switches and reads back together");
    CHECK(!set_apply(sr, 1) && t_stems && !t_stems4 && set_now(sr) == 1, "S4 ON leaves four-deck stems off");
    CHECK(!set_apply(sr, 0) && !t_stems && !t_stems4 && !set_now(sr), "S4 OFF clears both switches");
    t_cfg_fail = 1; t_stems = t_stems4 = 0; CHECK(set_apply(sr, 2) < 0 && !t_stems && !t_stems4, "S4 a refused pair write is not reported as applied");
    t_cfg_fail = 0; t_stems = 1; t_stems4 = 0; t_view = 1;
    CHECK(set_now(sr) == 1 && set_now(row_of("stems_page")) == 1 && set_on_page(page, PG_PADS) && set_kind(page) == ROW_SWITCH && !set_on_page(extra, PG_PADS), "S4 the page row stays visible and editable in either two-deck choice, while stems4 stays folded into its row");
    t_stems = t_stems4 = 1; CHECK(set_on_page(page, PG_PADS) && set_kind(page) == ROW_SWITCH && set_now(sr) == 2, "S4 ON + 3/4 keeps the page row editable too");
    t_stems = 0; CHECK(!set_on_page(page, PG_PADS), "S4 Stems OFF hides its dependent page");
    RESULT();
}
