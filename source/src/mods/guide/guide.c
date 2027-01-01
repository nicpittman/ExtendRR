/* guide.c -- ExtendRR: what of the guide is in this build, and the names in it (see guide.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A feature that was left out (core/features.h) is not in the guide either. The way to a row is made from the table of the menu, so it
 * is right when a row moves.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../core/features.h"
#include "../../ask/btnnamed.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"
#include "guide.h"

static int row_in(int i)
{
    int on; const setting *s = set_at(i);
    return !(s->module && (xrr_left_out(s->module) || xrr_module_switch(s->module, &on) == -2)) && !xrr_left_out_key(s->key);
}
static int row_find(const char *name, size_t n)          /* "Group/Label" */
{
    for (int i = 0; i < set_count(); i++) {
        const setting *s = set_at(i); size_t g = strlen(s->group);
        if (n == g + 1 + strlen(s->label) && !strncmp(name, s->group, g) && name[g] == '/' && !strncmp(name + g + 1, s->label, n - g - 1)) return i;
    }
    return -1;
}
int guide_row(const char *list, int n)
{
    for (; n > 0 && *list; n--) { list += strcspn(list, "|"); list += *list == '|'; }
    if (!*list) return -1;
    int i = row_find(list, strcspn(list, "|"));
    return i >= 0 && row_in(i) ? i : -2;
}

static int features_in(const char *names)                /* "a|b": all of them. "support" and "developer" are test modes: that one or more */
{
    while (*names) {
        size_t n = strcspn(names, "|"); char module[40];
        if (xrr_test_profile() < (n == 7 && !strncmp(names, "support", n) ? 1 : n == 9 && !strncmp(names, "developer", n) ? 2 : 0)) return 0;
        for (int i = 0; i < xrr_features_count(); i++) if (strlen(xrr_features[i].name) == n && !strncmp(xrr_features[i].name, names, n)) {
            snprintf(module, sizeof module, "%.*s", (int)strcspn(xrr_features[i].modules, "|"), xrr_features[i].modules);
            if (xrr_left_out(module)) return 0;
        }
        names += n + (names[n] == '|');
    }
    return 1;
}
int guide_there(int e)
{
    const guide_entry *g = &xrr_guide_text[e];
    if (!features_in(g->feature)) return 0;
    for (int k = 0, r; (r = guide_row(g->rows, k)) != -1; k++) if (r >= 0) return 1;
    return !g->rows[0];
}
int guide_for(int row)
{
    if (row < 0 || row >= set_count() || !row_in(row)) return -1;
    for (int e = 0; xrr_guide_text[e].chapter; e++) for (int k = 0, r; (r = guide_row(xrr_guide_text[e].rows, k)) != -1; k++) if (r == row) return guide_there(e) ? e : -1;
    return -1;
}

int guide_path(int row, char *out, size_t n)
{
    int page = tree_home(row), way[4], d = 0, w = snprintf(out, n, "MENU");
    for (int p = page; p > 0 && d < 4; p = tree_up_always(p)) way[d++] = p;      /* where the menu has it, under the names that stand there (ask/tree.h) */
    while (d-- > 0 && w < (int)n) w += snprintf(out + w, n - (size_t)w, " > %s", tree_title(way[d]));
    if (page >= 0 && w < (int)n) w += snprintf(out + w, n - (size_t)w, " > %s", set_name(row));
    return w;
}

static int button_of(const char *p, size_t f, char *out, size_t n)         /* "this|or that", f long: the button. 0 = none does that */
{
    char does[64], first[32] = ""; int had = 0;
    for (size_t at = 0; at < f; ) {
        size_t l = strcspn(p + at, "|}");
        snprintf(does, sizeof does, "%.*s", (int)l, p + at);
        int rc = btn_named(does, out, n);
        if (rc > 0) return 1;
        if (!rc && !had) { snprintf(first, sizeof first, "%s", out); had = 1; }      /* it is off, or not here now: its name all the same */
        at += l + 1;
    }
    snprintf(out, n, "%s", first);
    return had;
}
int guide_line(const char **t, char *out, size_t n)
{
    const char *p = *t; size_t l = strcspn(p, "\n"), w = 0; int in = 1; char feature[40];
    *t = p[l] ? p + l + 1 : NULL;
    if (*p == '[') {
        size_t f = strcspn(p, "]");
        snprintf(feature, sizeof feature, "%.*s", (int)f - 1, p + 1);
        in = features_in(feature);
        l -= f + 1; p += f + 1;
        if (*p == ' ') { p++; l--; }
    }
    for (const char *e = p + l; p < e && w + 1 < n; ) {
        if (*p != '{') { out[w++] = *p++; continue; }
        size_t f = strcspn(++p, "}"); int only = *p == '>', row = *p == '=' ? -1 : row_find(p + only, f - (size_t)only); char way[96] = "";      /* {>Row}: only its name */
        if (*p == '=') in &= button_of(p + 1, f - 1, way, sizeof way); else if (row < 0 || !row_in(row)) in = 0; else if (only) snprintf(way, sizeof way, "%s", set_name(row)); else guide_path(row, way, sizeof way);
        if (in) w += (size_t)snprintf(out + w, n - w, "%s", way);
        if (w >= n) w = n - 1;
        p += f + 1;
    }
    out[w] = 0;
    return in;
}
