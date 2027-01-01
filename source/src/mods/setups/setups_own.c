/* setups_own.c -- ExtendRR: the DJ's own profiles, as they were read from the stick, and the names for new ones (see setups.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The name of a profile is the name of its file. On the player it is taken from a short list: the letters of the song search are
 * no input for any text, they go only where a song goes on. On a computer the file can get every name; what our letters do not have
 * is written with those they have, and what is too long is cut, on the screen only. All on the menu thread.
 */
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "../../ui/ui.h"
#include "../browse/letters.h"
#include "setups.h"

/* place 0 is MY OWN. Without a file it has no items and "" for its file */
static struct own { char file[SU_FILE], name[SU_NAME]; struct { uint16_t row; uint8_t k; } it[SU_ITEMS]; int n, strange; } g_own[SU_OWN_MOST + 1] = { { "", SU_FIRST, { { 0, 0 } }, 0, 0 } };
static int g_n = 1, g_more;

static const char *const NAMES[SU_NAMES] = {
    "HOUSE PARTY", "BAR", "FESTIVAL", "PRACTICE", "WARM UP", "RADIO", SU_FIRST, "MY OWN 2", "MY OWN 3", "MY OWN 4", "MY OWN 5", "MY OWN 6",
};

static void shown(char o[SU_NAME], const char *file)
{
    char t[LETTERS_ROOM(SU_FILE)]; size_t n = strlen(file), e = 0;
    n -= n > 4 ? 4 : 0;                          /* ".txt" */
    n = brw_font_text(t, sizeof t, file, n);
    for (size_t i = 0; i < n && e < SU_NAME - 1; i++) if (e || t[i] != ' ') o[e++] = t[i] >= 'a' && t[i] <= 'z' ? (char)(t[i] - 32) : t[i];
    while (e && o[e - 1] == ' ') e--;
    o[e] = 0;
    if (!e) strcpy(o, "?");
}
void su_own_fill(const struct su_files *f)
{
    static su_item it[SU_ITEMS];
    g_n = 0; g_more = f ? f->more : 0;
    if (!f || !f->n || strcasecmp(f->f[0].file, SU_FIRST ".txt")) { memset(&g_own[0], 0, sizeof g_own[0]); strcpy(g_own[0].name, SU_FIRST); g_n = 1; }
    for (int i = 0; f && i < f->n; i++) {
        struct own *o = &g_own[g_n++];
        snprintf(o->file, sizeof o->file, "%s", f->f[i].file);
        shown(o->name, o->file);
        o->n = su_parse(f->text[i], f->f[i].len, it, &o->strange);
        for (int k = 0; k < o->n; k++) { o->it[k].row = it[k].row; o->it[k].k = it[k].k; }
    }
}
int su_own_n(void) { return g_n; }
int su_own_more(void) { return g_more; }
int su_own_is(int i) { return i >= 0 && i < g_n && g_own[i].file[0]; }
int su_own_saved(void) { return g_n - !su_own_is(0); }
int su_own_items(int i, su_item *it)
{
    if (i < 0 || i >= g_n) return 0;
    for (int k = 0; k < g_own[i].n; k++) it[k] = (su_item){ g_own[i].it[k].row, g_own[i].it[k].k, "" };
    return g_own[i].n;
}
int su_own_strange(int i) { return i >= 0 && i < g_n ? g_own[i].strange : 0; }
const char *su_own_file(int i) { return i >= 0 && i < g_n ? g_own[i].file : ""; }
const char *su_own_name(int i) { return i >= 0 && i < g_n ? g_own[i].name : ""; }
int su_own_find(const char *file)                /* the stick does not tell BAR.TXT from bar.txt either */
{
    for (int i = 0; i < g_n && file[0]; i++) if (!strcasecmp(g_own[i].file, file)) return i;
    return -1;
}
const char *su_file_of(const char *name) { static char t[SU_NAME + 4]; snprintf(t, sizeof t, "%s.txt", name); return t; }
int su_free_names(const char *o[SU_NAMES])
{
    int n = 0;
    for (int i = 0; i < SU_NAMES; i++) if (su_own_find(su_file_of(NAMES[i])) < 0) o[n++] = NAMES[i];
    return n;
}
