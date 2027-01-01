/* host_guide_test.c -- ExtendRR: host test of the guide on the player (src/mods/guide).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The text: every row of the menu (settings.c) and every feature (core/features.c) has an entry, nothing names what is not there, no line is too
 * wide in either size of the menu, only plain letters. The page: every entry can be reached, the place is kept, INFO on a row opens it there.
 * Left out: for each feature alone, and all of them, the guide does not name it. Run from the source folder (test_host.sh).
 * A NEW ROW without a text: write its entry in guide_text.c, or add the row to one that is there ("rows").
 */
#define HOST_U32
#include "host.h"
static char t_leave[1024], t_size[24];
static const char *t_mode = "developer";            /* everything is there; the three modes: host_testmode_test.c */
int xrr_cfg(const char *key, char *out, size_t n)
{
    const char *v = !strcmp(key, "leave_out") ? t_leave : !strcmp(key, "menu_size") ? t_size : !strcmp(key, "test_profile") ? t_mode : "";
    if (!v[0]) return 0;
    snprintf(out, n, "%s", v); return 1;
}
int xrr_cfg_on(const char *key, int def) { (void)key; return def; }
int xrr_cfg_set(const char *key, const char *val) { (void)key; (void)val; return 0; }
int xrr_mods_on(void) { return 1; }
#include "../src/core/features.c"
int xrr_module_switch(const char *name, int *on) { *on = 1; return xrr_left_out(name) ? -2 : 1; }
int xrr_module_count(void) { return 0; }
const char *xrr_module_state(int i, int *st) { (void)i; *st = 1; return NULL; }
int xrr_module_loaded(int i) { (void)i; return 1; }
const char *xrr_cdjview_why(int view) { (void)view; return NULL; }
int xrr_cfx_info(int *b, int *n, int *on) { *b = *on = 0; *n = 1; return 0; }
int xrr_cfx_bank_fx(int bank, const char **fx) { (void)bank; (void)fx; return 0; }
#include "../src/ask/live.h"
int live_now(int l) { (void)l; return 0; }
int live_choices(int l) { (void)l; return 2; }
void live_text(int l, int k, char *out, size_t n) { (void)l; snprintf(out, n, k > 0 ? "one" : "stock"); }
int live_apply(int l, int k) { (void)l; (void)k; return 0; }
const char *live_help(int l) { (void)l; return NULL; }
const char *xrr_radio_help(int row) { (void)row; return NULL; }
int live_clips(void) { return 1; }
const char *xrr_automix_help(int radio) { (void)radio; return NULL; }
int xrr_automix_deck(int d) { (void)d; return 0; }
int xrr_automix_brings(void) { return 0; }
int xrr_movie_count(void) { return 1; }
int xrr_monitor_there(void) { return 1; }
#include "../src/mods/menu/settings.c"
#include "../src/ui/ui.h"
#include "../src/ask/page.h"
const menu_under xrr_eq_under; const menu_page xrr_jog_page, xrr_samples_page, xrr_look_page, xrr_term_page, xrr_tests_page, xrr_live_page, xrr_credits_page, xrr_movies_page, xrr_pre_page, xrr_tm_page, xrr_monitor_page;      /* other files' */
int xrr_term_there(void) { return 1; }
int ts_live_there(void) { return 1; }
int xrr_brw_tags_on(void) { return 1; }
#define page_open bt_open
#define page_turn bt_turn
#define page_push bt_push
#define page_keys bt_keys
#define page_row bt_row
#define draw bt_draw
#define names bt_names
#define find bt_find
#define seen bt_seen
#define P bt_P
#include "../src/mods/menu/buttons.c"
#include "../src/mods/menu/btnnamed.c"
#undef page_open
#undef page_turn
#undef page_push
#undef page_keys
#undef page_row
#undef draw
#undef names
#undef find
#undef seen
#undef P
#define S filled_S
#include "../src/mods/menu/filled.c"
#undef S
const menu_page xrr_setups_page;
#include "../src/mods/guide/guide.c"
#include "../src/mods/guide/guide_text.c"
#include "../src/mods/guide/guide_page.c"

/* Rows that may be missing: of parts that are not joined yet, and names from before and after a part. Take out what is settled */
static const char *const COMING[] = { "Display/Keys for screens", "CDJ View/Section names", "Display/Deck colours", "Logs and tests/Log to USB",
    "Effects/ECHO plays", "Effects/REVERB plays", "Effects/FLANGER plays", "Effects/FX chains", "Effects/FX page: pairs", "Effects/FX more", "Effects/Beat FX extra", "Effects/Replace Beat FX",
    "Decks/Groovebox", "Decks/Groovebox synth", "More.../Auto", "Auto/Next song", "Auto/After Up Next", "Auto/Play", "Auto/Order", "Auto/Key", "Auto/Songs", "Auto/Change", "Auto/Mix", "Auto/SHIFT + SYNC",
    "More.../Radio", "Radio/Radio", "Radio/Play", "Radio/Order", "Radio/Key", "Radio/Songs", "Radio/Mix", "More.../Automix", "Automix/Automix", "Automix/Style", "Automix/Next song", "Automix/SHIFT + SYNC",      /* these go when Auto comes */
    "Effects/FX page size", "Display/Tips", "Logs and tests/Performance", "Logs and tests/Performance line", "Display/Deck 1 colour", "Display/Deck 2 colour", "Display/Deck 3 colour", "Warnings/Grid check", "More.../Lock settings", "VJ View/DJ decks", "Display/Song list foot", "More.../Set Preflight", "More.../Track Memory", "Decks/Deck 3: show me how", "More.../Movies", "More.../Movie list", "Effects/FX page: 7 more", "More.../Groovebox", "" };
/* what may stand in front of a line beside the rows of the menu and their choices */
static const char *const BUTTON[] = { "TURN", "PUSH", "HOLD PUSH", "MENU", "BROWSE", "TAG LIST", "INFO", "TAG TRACK", "BACK", "SHIFT", "USB 1", "USB 2", "LOAD 1", "LOAD 2", "DECK 1/2", "PLAY", "CUE", "SYNC", "MASTER", "MASTER TEMPO", "TEMPO RANGE", "TEMPO", "MEMORY", "DELETE",
    "TRACK >", "TRACK <", "HOT CUE", "BEAT LOOP", "BEAT JUMP", "PAD", "PADS", "AUX", "LEVEL/DEPTH", "BEAT <", "BEAT >", "FX ON/OFF", "FX SELECT", "HI", "MID", "LOW", "HI 1", "MID 1", "LOW 1", "TRIM 1", "FADER 1", "MIC EQ HI", "MIC EQ LOW", "COLOR FX", "CH SELECT", "VINYL", "LOAD", "SLIP LOOP", "REC", "CROSSFADER", "TRACK MARK", "CALL <", "CALL >", "SEARCH", "CALL", "" };
static int bad;
static void say(int e, const char *what, const char *w) { printf("     %s > %s: %s \"%s\"\n", xrr_guide_text[e].chapter, xrr_guide_text[e].title, what, w); bad++; }
static int coming(const char *n, size_t l) { for (int i = 0; COMING[i][0]; i++) if (strlen(COMING[i]) == l && !strncmp(COMING[i], n, l)) return 1; return 0; }
static int feature_named(const char *n, size_t l) { if ((l == 7 && !strncmp(n, "support", l)) || (l == 9 && !strncmp(n, "developer", l))) return 1; /* a test mode */ for (int i = 0; i < xrr_features_count(); i++) if (l && strlen(xrr_features[i].name) == l && !strncmp(xrr_features[i].name, n, l)) return 1; return 0; }
static void features_named(int e, const char *list) { while (*list) { size_t l = strcspn(list, "|"); char w[60]; snprintf(w, sizeof w, "%.*s", (int)l, list); if (!feature_named(list, l)) say(e, "no such feature", w); list += l + (list[l] == '|'); } }
static int has(const char *text, const char *word)      /* capitals do not count, whole words do */
{
    for (size_t l = strlen(word); *text; text++) if (!strncasecmp(text, word, l) && !((text[l] | 32) >= 'a' && (text[l] | 32) <= 'z')) return 1;
    return 0;
}
static const char *part_of(int e, int k) { return k == 0 ? xrr_guide_text[e].what : k == 1 ? xrr_guide_text[e].use : xrr_guide_text[e].out; }

static void words(int e)                         /* what one entry says, whether it can be so */
{
    const guide_entry *g = &xrr_guide_text[e]; char w[200];
    static const char *const NOT[] = { "player's own", "the player's own", "Pioneer", "XDJ", "module", "hook", "thread", "etc", "" };
    int c = 0; while (xrr_guide_chapters[c].name && strcmp(xrr_guide_chapters[c].name, g->chapter)) c++;
    if (!xrr_guide_chapters[c].name) say(e, "no such chapter", g->chapter);
    if (!g->title[0] || !(g->what[0] || g->use[0])) say(e, "says nothing", "");
    features_named(e, g->feature);
    for (const char *r = g->rows; *r; ) { size_t l = strcspn(r, "|"); snprintf(w, sizeof w, "%.*s", (int)l, r); if (row_find(r, l) < 0 && !coming(r, l)) say(e, "no such row", w); r += l + (r[l] == '|'); }
    for (int k = 0; k < 3; k++) {
        const char *t = part_of(e, k);
        for (const char *p = t; *p; p++) if (*p != '\n' && (*p < 32 || *p > 126)) { say(e, "not a plain letter in", p); break; }
        if (strstr(t, " - ") || strstr(t, "--")) say(e, "a dash in", t);
        if (*t && (t[strlen(t) - 1] == '\n' || strstr(t, "\n\n") || strstr(t, "  ") || !strchr(".:?!", t[strlen(t) - 1]))) say(e, "an empty line, two spaces or no full stop in", t);
        for (int i = 0; NOT[i][0]; i++) if (has(t, NOT[i])) say(e, "a word that is not for a DJ:", NOT[i]);
        for (const char *p = t; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) {
            const char *q = p; size_t l = strcspn(p, "\n");
            if (*q == '[') { size_t f = strcspn(q, "]"); snprintf(w, sizeof w, "%.*s", (int)f - 1, q + 1); features_named(e, w); if (q[f + 1] != ' ') say(e, "no space after", w); q += f + 2; }
            for (const char *r = q; (r = strchr(r, '{')) && r < p + l; r++) { size_t f = strcspn(r, "}"); snprintf(w, sizeof w, "%.*s", (int)f - 1, r + 1); if (w[0] == '>') memmove(w, w + 1, strlen(w)); if (w[0] == '=') { char b[32]; for (char *does = strtok(w + 1, "|"); does; does = strtok(NULL, "|")) if (btn_named(does, b, sizeof b) < 0) say(e, "no button does that (menu/buttons.c):", does); continue; } if (row_find(w, strlen(w)) < 0 && !coming(w, strlen(w))) say(e, "no such row", w); }
            const char *colon = strstr(q, ": ");
            if (*q == '*' && (q[1] != ' ' || !colon || colon > p + l)) { snprintf(w, sizeof w, "%.*s", (int)l, p); say(e, "a button without \": \"", w); }
        }
    }
}

static int row_words(int e, const char *key)     /* the names in front of "* NAME: " that look like a choice or a row are one */
{
    char t[24];
    for (int i = 0; BUTTON[i][0]; i++) if (!strcmp(BUTTON[i], key)) return 1;
    for (int i = 0; i < set_count(); i++) {
        if (!strcasecmp(set_at(i)->label, key)) return 1;
        for (int k = 0; !set_at(i)->live && !set_door(i) && k < set_choices(i); k++) { set_text(i, k, t, sizeof t); if (!strcasecmp(t, key)) return 1; }
    }
    for (int i = 0; COMING[i][0]; i++) if (!strcasecmp(strchr(COMING[i], '/') + 1, key)) return 1;
    (void)e; return 0;
}
/* choices that live.c or a part to come makes, and words of the screens */
static const char *const OTHER_WORDS[] = { "SYNTH", "KEY", "MY BANK", "BANK 2", "BANK 3", "BANK 4", "BEAT OF", "REKORDBOX", "SAME VIBE", "SONGS", "BEST MATCHES", "HISTORY", "WHY", "YOUR MIX", "MIX NOW", "WAIT", "OTHER SONG", "STEP", "SLIDE", "BPM", "SAME GENRE", "CLOSE IN A SET", "MIDI", "MY SETTINGS", "MANUAL", "RADIO", "MIX", "JUST START", "BEAT GRID 40 MS LATE", "BEAT GRID HALF A BEAT OFF", "GRID 60 MS OFF FROM 3:25", "BPM 128.06", "GRID SAYS 128.00", "LOCKED", "OPEN", "KIT", "ENERGY", "VOLUME", "BACKSPIN", "REV ROLL", "EQUALIZER", "ISOLATOR", "SUB", "12 DB", "FX EQ", "RISER", "MEDIUM", "CUSTOM", "ARM", "OUT", "IN 3", "" };
static void capitals(int e)                      /* "* WORD: " in capitals is a button, a row, a choice, or on the list */
{
    for (int k = 0; k < 3; k++) for (const char *p = part_of(e, k); p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) {
        const char *q = p; char w[120];
        if (*q == '[') q += strcspn(q, "]") + 2;
        if (*q != '*') continue;
        snprintf(w, sizeof w, "%.*s", (int)(strstr(q, ": ") - q) - 2, q + 2);
        for (char *t = strtok(w, ",+"); t; t = strtok(NULL, ",+")) {
            while (*t == ' ') t++;
            size_t l = strlen(t); while (l && t[l - 1] == ' ') t[--l] = 0;
            int low = 0; for (char *c = t; *c; c++) low |= *c >= 'a' && *c <= 'z';
            if (low || !l || row_words(e, t)) continue;
            int ok = 0; for (int i = 0; OTHER_WORDS[i][0]; i++) ok |= !strcmp(OTHER_WORDS[i], t);
            int digits = 1; for (char *c = t; *c; c++) digits &= *c >= '0' && *c <= '9';
            if (!ok && !digits) say(e, "neither a button nor a choice nor a row:", t);
        }
    }
}

/* ---- the page ---- */
static uint16_t *px;
static void show(int big)
{
    const int w = big ? 800 : MENU_W, h = big ? 480 : 272 + 40, gx = 12, gy = big ? 60 : 30, gw = big ? 776 : 376, gh = big ? 336 : 252;
    for (int i = 0; i < w * h; i++) px[i] = 0x1234;
    for (int y = gy; y < gy + gh; y++) for (int x = gx; x < gx + gw; x++) px[y * w + x] = UI_BLACK;
    g_on = &xrr_guide_page; filled_draw(px, w, gx, gy, gw, gh, -1);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if ((y < gy || y >= gy + gh + 2 || x < gx - 6 || x >= gx + gw + 2) && px[y * w + x] != 0x1234) { say(g_en[P->en], big ? "draws outside, large, line" : "draws outside, small, line", L[P->line].t); return; }
}
static void wide_all(int big)                    /* the lines of the text that is up, all of them */
{
    show(big);
    for (int k = 0; k < g_n; k++) {
        int w = L[k].kind == L_KEY ? wide(L_KEY, L[k].bold, L[k].t) : wide(L[k].kind, 0, L[k].t);
        if (w > Q->w - 8) say(g_en[P->en], big ? "too wide, large" : "too wide, small", L[k].t);
        if (strlen(L[k].t) >= WORDS - 1) say(g_en[P->en], "too long", L[k].t);
    }
    if (g_n >= LINES) say(g_en[P->en], "more lines than there is room for", "");
    if (Q->text_w(PEN_SMALL, xrr_guide_text[g_en[P->en]].chapter) + Q->text_w(PEN_SMALL, xrr_guide_text[g_en[P->en]].title) + 90 > Q->w) say(g_en[P->en], "title too wide", xrr_guide_text[g_en[P->en]].title);
}
static int count(void) { int n = 0; for (int e = 0; xrr_guide_text[e].chapter; e++) n += guide_there(e); return n; }

/* the feature's name is a choice of a row this text is about, like DEMO of the Groovebox: that is no word about the feature */
static int its_choice(int e, const char *label)
{
    char t[24], way[64];
    for (int i = 0; i < set_count(); i++) {
        snprintf(way, sizeof way, "%s/%s", set_at(i)->group, set_at(i)->label);
        if (!strstr(xrr_guide_text[e].rows, way) || set_at(i)->live || set_door(i)) continue;
        for (int k = 0; k < set_choices(i); k++) { set_text(i, k, t, sizeof t); if (!strcasecmp(t, label)) return 1; }
    }
    return 0;
}
/* with this left out: does what is shown name it? */
static int silent(int f)
{
    static const char *const COMMON[] = { "Menu", "Keys", "Waveform", "Song list", "Mixer", "Color FX", "Beat FX", "Bar numbers", "Radio", "FLAC", "Playhead", "Tests", "Stems", "DJ Telemetry", "Tour", "Listen", "" };      /* also said of the stock player, or a plain word */
    int n = 0; const char *label = xrr_features[f].label;
    for (int i = 0; COMMON[i][0]; i++) if (!strcmp(COMMON[i], label)) return 0;
    for (int e = 0; xrr_guide_text[e].chapter; e++) if (guide_there(e) && !its_choice(e, label)) for (int k = 0; k < 3; k++) {
        char t[480]; if (!part_of(e, k)[0]) continue;
        for (const char *p = part_of(e, k); p; ) if (guide_line(&p, t, sizeof t) && has(t, label) && (strcmp(label, "Performance") || !has(t, "Performance profile"))) {      /* a row of Tests, not the monitor */
            printf("     without %s: %s > %s says: %s\n", label, xrr_guide_text[e].chapter, xrr_guide_text[e].title, t); n++; }
    }
    return n;
}

int main(int argc, char **argv)
{
    px = malloc(800 * 480 * 2 + 64);
    int n = 0, miss = 0; char v[200];
    xrr_features_read();
    for (int e = 0; xrr_guide_text[e].chapter; e++) { words(e); n++; }
    CHECK(!bad && n > 20, "G1 every name in the text is there: chapters, rows, features; plain letters, no dashes");
    bad = 0; for (int e = 0; xrr_guide_text[e].chapter; e++) capitals(e); CHECK(!bad, "G2 what stands in front of a line is a button, a row or a choice");
    for (int i = 0; i < set_count(); i++) if (guide_for(i) < 0) { printf("     no text about the row %s/%s\n", SET[i].group, SET[i].label); miss++; }
#ifndef GUIDE_PART
    CHECK(!miss, "G3 every row of the menu has an entry");
#else
    printf("NOTE G3 %d rows have no text yet\n", miss);
#endif
    miss = 0;
    for (int f = 0; f < xrr_features_count(); f++) {
        int is = !xrr_features[f].name[0];
        for (int e = 0; !is && xrr_guide_text[e].chapter; e++) {
            for (const char *w = xrr_guide_text[e].feature; *w; ) { size_t l = strcspn(w, "|"); is |= strlen(xrr_features[f].name) == l && !strncmp(w, xrr_features[f].name, l); w += l + (w[l] == '|'); }
            for (int k = 0, r; (r = guide_row(xrr_guide_text[e].rows, k)) != -1; k++) is |= r >= 0 && SET[r].module && in_list(xrr_features[f].modules, SET[r].module);
        }
        if (!is) { printf("     no text about the feature %s\n", xrr_features[f].label); miss++; }
    }
#ifndef GUIDE_PART
    CHECK(!miss, "G4 every feature has an entry");
#else
    printf("NOTE G4 %d features have no text yet\n", miss);
#endif

    guide_path(row_find("CDJ View/Zoom", 13), v, sizeof v); CHECK(!strcmp(v, "MENU > Screen > CDJ View > Zoom"), v);
    guide_path(row_find("EQ and knobs/EQ curve", 21), v, sizeof v); CHECK(!strcmp(v, "MENU > FX and EQ > EQ and knobs > EQ curve"), v);
    guide_path(row_find("MODS/Screen", 11), v, sizeof v); CHECK(!strcmp(v, "MENU > View"), v);

    for (int big = 0; big < 2; big++) {          /* all of it, as somebody reads it */
        bad = 0; memset(&N, 0, sizeof N); page_open();
        int seen = 0, more; show(big); CHECK(g_nch >= 1 && P->view == CHAPTERS && !strcmp(page_row(), "I want to ..."), "G5 it begins with the chapters, and the first one is what a DJ wants to do");
        for (int c = 0; c < g_nch; c++) { if (side() + Q->text_w(PEN_SMALL, xrr_guide_chapters[g_ch[c]].what) > Q->w - 10) say(0, "words of a chapter too wide", xrr_guide_chapters[g_ch[c]].what); }
        while (page_turn(1, 0)) show(big);
        CHECK(P->ch == g_nch - 1 && !page_turn(1, 0), "G6 down to the last chapter");
        while (page_turn(-1, 0)) { }
        page_turn(1, 0); CHECK(!strcmp(page_row(), "Start here"), "G6 the chapters stand one turn below it"); page_turn(-1, 0);
        page_push(); show(big); CHECK(P->view == ENTRIES && P->en == 0 && g_nen >= 5 && !strcmp(page_row(), "Find a song"), "G7 PUSH: what the chapter has"); page_push(); show(big);
        CHECK(P->view == TEXT && page_back() && P->view == ENTRIES && page_back() && P->view == CHAPTERS && !strcmp(page_row(), "I want to ..."), "G7 and back, step by step"); page_push(); page_push();
        do { seen++; wide_all(big); more = 0; while (page_turn(1, 0)) { show(big); more++; } if (more != (g_n > g_see ? (g_n - g_see + 1) / 2 : 0)) say(g_en[P->en], "does not scroll to its end", ""); } while (page_push());
        CHECK(!bad, big ? "G8 over the whole screen: no line too wide, nothing drawn outside" : "G8 the small menu: no line too wide, nothing drawn outside");
        CHECK(seen == count(), "G9 PUSH goes through all of it"); printf("     %d entries, %d chapters\n", seen, g_nch);
    }
    memset(&N, 0, sizeof N); page_open(); while (strcmp(page_row(), "The keys")) page_turn(1, 0); page_push(); page_turn(1, 0); page_turn(1, 0); page_push(); show(1); page_turn(1, 0);
    struct place was = N; page_close(); page_open(); show(1);
    CHECK(!memcmp(&was, &N, sizeof N) && P->view == TEXT && P->ch == 2 && P->en == 2, "G10 opened again: where it was");
    bad = 0;
    for (int i = 0; i < set_count(); i++) {
        int e = guide_for(i); if (e < 0) { if (xrr_guide_at(i)) bad++; continue; }
        page_close(); if (!xrr_guide_at(i)) bad++; page_open(); show(i & 1);
        if (P != &D || g_en[P->en] != e || strcmp(page_row(), xrr_guide_text[e].title) || page_back()) say(e, "INFO on a row does not open it", SET[i].label);
    }
    CHECK(!bad, "G11 INFO on a row opens its text, and BACK leaves it");
    page_close(); page_open(); show(1); CHECK(!memcmp(&was, &N, sizeof N) && P == &N, "G12 and the place where one was reading is still there");
    CHECK(page_back() && P->view == ENTRIES && P->en == 2 && page_back() && P->view == CHAPTERS && P->ch == 2 && !page_back(), "G13 BACK: one step, and from the chapters back to the menu");
    CHECK(xrr_guide_at(-1) == 0 && xrr_guide_at(9999) == 0, "G14 no such row");
    CHECK(!xrr_guide_page.tick, "G15 nothing goes by itself, so the page has nothing to say to the menu");

    bad = 0;
    for (int f = 0; f <= xrr_features_count(); f++) {      /* each alone, then all */
        t_leave[0] = 0;
        for (int k = 0; k < xrr_features_count(); k++) if (xrr_features[k].name[0] && (k == f || f == xrr_features_count())) { size_t at = strlen(t_leave); snprintf(t_leave + at, sizeof t_leave - at, "%s%s", at ? ", " : "", xrr_features[k].name); }
        xrr_features_read();
        for (int k = 0; k < xrr_features_count(); k++) if (g_out[k]) bad += silent(k);
        memset(&N, 0, sizeof N); page_open(); if (!g_nch) bad++;
        show(1); page_push(); show(1); page_push(); int seen = 1; show(0); while (page_push()) { show(0); seen++; } if (seen != count()) { printf("     %d of %d\n", seen, count()); bad++; }
        for (int c = 0; c < g_nch; c++) { entries(xrr_guide_chapters[g_ch[c]].name); if (!g_nen) bad++; }
    }
    CHECK(!bad, "G16 what is left out of the build is not in the guide");

    t_leave[0] = 0; bad = 0;
    for (int m = 0; m < 2; m++) {                /* standard, support: no word about a test of the next one */
        static const char *const NO[] = { "Deck test", "Deck demo", "Graphics chip", "Screen work", "Slip probe", "Full check", "Headroom test", "Performance profile", "Find savings" };
        t_mode = m ? "support" : ""; xrr_features_read(); memset(&N, 0, sizeof N); page_open(); if (!g_nch) bad++;
        for (int w = 0; w < (m ? 5 : 9); w++) for (int e = 0; xrr_guide_text[e].chapter; e++) if (guide_there(e)) for (int k = 0; k < 3; k++) {
            char t[480]; if (part_of(e, k)[0]) for (const char *p = part_of(e, k); p; ) if (guide_line(&p, t, sizeof t) && has(t, NO[w])) { printf("     in %s: %s > %s says: %s\n", m ? "support" : "standard", xrr_guide_text[e].chapter, xrr_guide_text[e].title, t); bad++; } }
    }
    CHECK(!bad, "G17 the guide names no test that the test mode does not have");

    t_mode = "developer"; xrr_features_read();
    if (argc > 2) {                              /* a picture: FILE ENTRY(-1 = the chapters) [small] */
        int big = argc < 4; memset(&N, 0, sizeof N); page_open();
        for (int k = atoi(argv[2]); k >= 0; k--) page_push();
        show(big); FILE *f = fopen(argv[1], "wb"); int w = big ? 800 : MENU_W, h = big ? 480 : 312;
        fprintf(f, "P6 %d %d 255\n", w, h); for (int i = 0; i < w * h; i++) { fputc((px[i] >> 11) * 255 / 31, f); fputc((px[i] >> 5 & 63) * 255 / 63, f); fputc((px[i] & 31) * 255 / 31, f); } fclose(f);
    }
    free(px);
    RESULT();
}
