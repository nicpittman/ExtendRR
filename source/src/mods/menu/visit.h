/* visit.h -- ExtendRR: where somebody was in the menu and for how long, for the log.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MENU_VISIT says how long a visit took; MENU_PATH says where. One entry for each row the knob rested on for REST ms, was pushed on or
 * went back from: "page > row 2.1 s", then PUSH or BACK. It shows which rows are hard to find. Menu words only, never a song.
 * Included once, by menu.c. Its own thread only; a row that is only passed costs two comparisons.
 */
enum { REST = 1000, PATH_LINE = 200 };
static struct { int on, page, row; long at; unsigned n; char t[PATH_LINE + 80]; } g_path;

static void path_out(void) { if (g_path.n) xrr_log("MENU_PATH %s", g_path.t); g_path.n = 0; g_path.t[0] = 0; }
static void path_put(const char *key)            /* the row of now; key: what was pressed on it, NULL = the knob went on */
{
    const long ms = xrr_now_ms() - g_path.at;
    if (!g_path.on || (!key && ms < REST)) return;
    const char *row = filled(g_path.page) || g_path.row < 0 ? "" : set_at(g_path.row)->label;
    g_path.n += (unsigned)snprintf(g_path.t + g_path.n, sizeof g_path.t - g_path.n, "%s%.24s > %.28s %ld.%ld s%s%s", g_path.n ? ", " : "",
                                   g_path.page ? set_title(g_path.page) : "Menu", row, ms / 1000, ms % 1000 / 100, key ? " " : "", key ? key : "");
    if (g_path.n >= PATH_LINE) path_out();
}
static void path_now(int page, int row) { if (g_path.on && page == g_path.page && row == g_path.row) return; path_put(NULL); g_path.on = 1; g_path.page = page; g_path.row = row; g_path.at = xrr_now_ms(); }
static void path_key(const char *key) { path_put(key); g_path.at = xrr_now_ms(); }
static void path_end(void) { path_put(NULL); path_out(); g_path.on = 0; }
