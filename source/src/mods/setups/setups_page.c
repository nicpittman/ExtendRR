/* setups_page.c -- ExtendRR: MENU > More > Profiles, the page: its rows and its keys (see setups.h; its picture: setups_draw.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h: DEFAULT, STOCK, CLUB, MINIMAL, MY OWN and the DJ's others in the order of their names, "Save what is
 * set now" (into MY OWN), "Save as new" (under another name, a ready one or one that is written: ui/ui_write.c), "Change a saved one", "Back to what it was". Beside them (small menu: below) stands what the row under the cursor is for and what exactly it would
 * change now, before anything is pushed. Two of the rows open a list in the same place: the names nobody has yet, and the saved ones,
 * where one is saved into, renamed or deleted.
 *   TURN   the next row
 *   PUSH   sets it, saves, takes back, or opens the list. It asks first while a deck plays or if rescue or warnings change; before a
 *          saved one is written over, renamed or deleted; and for the two ways out while the settings are locked: taking back, and
 *          DEFAULT if they were open at the start
 *   BACK   no to the question; else one list back, at last to More
 * Nothing here happens by itself: a profile is set by PUSH and by nothing else.
 */
#include <strings.h>
#include "../../core/xrr.h"
#include "../../ask/page.h"
#include "../../ask/settings.h"
#include "setups.h"

struct su_page su_p;
#define P su_p
static su_item g_it[SU_ITEMS];
/* the job for the stick this page has sent: the file it is about, where the cursor goes when it is done, and what it says then */
static int g_sent; static char g_goal[SU_FILE], g_say[96];

/* ---- rows ---- */
int su_id(int place) { int n = SU_OWN + su_own_n(); return place < n ? place : SU_N + place - n; }
static int place_of(int id) { return id < SU_N ? id : SU_OWN + su_own_n() + id - SU_N; }
int su_rows(void)
{
    return P.level == SL_TOP ? place_of(SU_ROWS) : P.level == SL_PICK ? su_own_saved() : P.level == SL_ONE ? R1_ROWS : P.level == SL_WRITE ? 1 : P.nnames + 1;
}
static int pick(int place) { return place + !su_own_is(0); }        /* only the saved ones are in that list */
int su_row(void) { return P.level == SL_TOP ? place_of(P.cur[SL_TOP]) : P.cur[P.level]; }
const char *su_one(void) { return su_own_name(su_own_find(P.one)); }
const char *su_label(int i)
{
    static const char *const LAST[] = { "Save current settings", "Save as new profile", "Edit a profile", "Undo last profile" }, *const DO[] = { "Overwrite", "Rename", "Delete" };
    if (P.level == SL_TOP) { int id = su_id(i); return id < SU_N ? su_name(id) : LAST[id - SU_N]; }
    if (P.level == SL_PICK) return su_own_name(pick(i));
    if (P.level == SL_WRITE) return P.w.t;
    return P.level == SL_ONE ? DO[i] : !i ? "Write a name" : i <= P.nnames ? P.names[i - 1] : "";
}
int su_shut(int id) { return P.club && id != R_BACK && !(id == SU_DEFAULT && P.opens); }
static int locked(void) { return P.level == SL_TOP ? su_shut(P.cur[SL_TOP]) : P.club; }
static int full(void) { return su_own_saved() + su_own_more() >= SU_OWN_MOST; }

/* ---- what there is ---- */
static int protection(void)
{
    int id = P.cur[SL_TOP];
    char previous[sizeof P.protection];
    memcpy(previous, P.protection, sizeof previous);
    P.protection[0] = 0;
    if (P.level == SL_TOP && P.n[id] > 0 && (id < SU_N || id == R_BACK)) {
        int n = id == R_BACK ? su_back(g_it) : su_changes(id, g_it);
        su_protection(id, g_it, n, P.protection, sizeof P.protection);
    }
    if (!strcmp(previous, P.protection)) return 0;
    P.armed = 0;
    return 1;
}
static int look(void)                            /* 1 = something is not as it was */
{
    int was[SU_ROWS + 2], is[SU_ROWS + 2];
    memcpy(was, P.n, sizeof P.n); was[SU_ROWS] = P.plays; was[SU_ROWS + 1] = P.club;
    su_look(1);
    for (int i = 0; i < SU_N; i++) { P.n[i] = i < SU_OWN + su_own_n() ? su_changes(i, g_it) : 0; if (i == SU_DEFAULT) P.opens = su_opens_lock(g_it, P.n[i]); }
    P.n[R_BACK] = su_back(g_it);
    su_look(0);
    P.plays = su_a_deck_plays(); P.club = set_club();
    memcpy(is, P.n, sizeof P.n); is[SU_ROWS] = P.plays; is[SU_ROWS + 1] = P.club;
    return protection() || memcmp(was, is, sizeof was) != 0;
}
static void go(int level)
{
    P.level = level; P.armed = 0;
    if (level == SL_NEW || level == SL_NAME) P.nnames = su_free_names(P.names);
    if (level != SL_TOP && P.cur[level] >= su_rows()) P.cur[level] = 0;
}
static void to(int level) { P.cur[level] = P.top[level] = 0; go(level); }
static int answer(void)                          /* the stick's, once it is there: 1 = draw again */
{
    int st = su_file_state(), did, at; char was[SU_FILE] = "";
    if (!P.wait || st == SUF_BUSY) return 0;
    P.wait = 0; P.file = st; did = su_file_did();
    if (P.cur[SL_TOP] >= SU_OWN && P.cur[SL_TOP] < SU_N) snprintf(was, sizeof was, "%s", su_own_file(P.cur[SL_TOP] - SU_OWN));
    struct su_files *f = su_file_take();
    su_own_fill(f);
    free(f);
    if (did > 0 && g_sent) {                     /* back on the page itself, on the one it was about */
        at = g_goal[0] ? su_own_find(g_goal) : -1;
        go(SL_TOP); P.cur[SL_TOP] = at >= 0 ? SU_OWN + at : R_CHANGE;
        snprintf(P.said, sizeof P.said, "%s", g_say);
        P.good = 1;
    } else {
        if (P.cur[SL_TOP] > SU_OWN && P.cur[SL_TOP] < SU_N) { at = su_own_find(was); P.cur[SL_TOP] = SU_OWN + (at > 0 ? at : 0); }      /* it is gone: MY OWN is always there */
        if (did < 0) { snprintf(P.said, sizeof P.said, "NOT DONE: %s", su_file_why()); P.good = 0; }
        go(((P.level == SL_ONE || P.level == SL_NAME || (P.level == SL_WRITE && P.from == SL_NAME)) && su_own_find(P.one) < 0) || (P.level == SL_PICK && !su_own_saved()) ? SL_TOP : P.level);
    }
    g_sent = 0;
    look();
    return 1;
}

/* ---- keys ---- */
static void page_open(void)
{
    go(SL_TOP); P.said[0] = 0; g_sent = 0;
    if (!su_file_ask() || su_file_state() == SUF_BUSY) P.wait = 1;
    look();
}
static void page_close(void) { P.armed = 0; }
static int page_turn(int d, int fast)
{
    int at = su_row() + d;
    P.armed = 0; P.said[0] = 0;
    if (P.level == SL_WRITE) { ui_write_turn(&P.w, d, fast); return 1; }
    if (at >= 0 && at < su_rows()) P.cur[P.level] = P.level == SL_TOP ? su_id(at) : at;
    if (P.level == SL_TOP) protection();
    return 1;
}
static int page_jump(int d)                      /* SHIFT + TURN: among the letters it goes further */
{
    if (P.level != SL_WRITE) return page_turn(d, 0);
    P.said[0] = 0; ui_write_jump(&P.w, d);
    return 1;
}
static int first(int ask)                        /* 1 = this PUSH only asks */
{
    if (!ask || P.armed) { P.armed = 0; return 0; }
    P.armed = 1; P.said[0] = 0;
    return 1;
}
static void sent(int rc, const char *goal, const char *say)      /* a job for the stick is on its way, or could not begin */
{
    snprintf(g_goal, sizeof g_goal, "%s", goal); snprintf(g_say, sizeof g_say, "%s", say);
    P.wait = g_sent = !rc; P.good = 0; P.said[0] = 0;
    if (rc) snprintf(P.said, sizeof P.said, "NOT DONE: the log says why");
}
static void save(const char *file, const char *name, int over)
{
    static char t[SU_TEXT]; char f[SU_FILE], say[96]; int rows = 0; size_t n = su_write(t, sizeof t, &rows);
    snprintf(f, sizeof f, "%s", file);
    xrr_log("PROFILE saves %d settings, %u bytes", rows, (unsigned)n);
    snprintf(say, sizeof say, "SAVED: %d settings in %s", rows, name);
    sent(su_file_save(f, over, t, n), f, say);
}
const char *su_name_bad(void)
{
    const char *t = ui_write_name(&P.w);
    if (!t[0]) return "Enter at least one letter.";
    if (P.from == SL_NAME && !strcasecmp(su_file_of(t), P.one)) return "The profile already has this name.";
    for (int i = 0; i < SU_OWN; i++) if (!strcmp(t, su_name(i))) return "That name belongs to one of the four profiles at the top.";
    return su_own_find(su_file_of(t)) >= 0 ? "Another profile already has that name." : NULL;
}
static void rename_to(const char *name)
{
    char say[96], f[SU_FILE];
    snprintf(say, sizeof say, "%s RENAMED TO %s", su_one(), name);
    snprintf(f, sizeof f, "%s", su_file_of(name));
    sent(su_file_rename(P.one, f), f, say);
}
static void push_letter(void)
{
    char t[UI_WRITE_MOST + 1]; const int did = ui_write_push(&P.w); const char *bad = did > 0 ? su_name_bad() : NULL;
    P.said[0] = 0;
    if (did <= 0) return;
    if (bad) { snprintf(P.said, sizeof P.said, "%s", bad); P.good = 0; return; }
    snprintf(t, sizeof t, "%s", ui_write_name(&P.w));
    if (P.from == SL_NEW) save(su_file_of(t), t, 0); else rename_to(t);
}
static void push_one(void)                       /* one level down: the name for a new one; which one; what to do with it */
{
    char say[96]; int i = P.cur[P.level];
    if (P.level == SL_WRITE) { push_letter(); return; }
    if ((P.level == SL_NEW || P.level == SL_NAME) && !i) { P.from = P.level; ui_write_start(&P.w, P.level == SL_NAME ? su_one() : ""); go(SL_WRITE); return; }
    if (P.level == SL_NEW) { save(su_file_of(P.names[i - 1]), P.names[i - 1], 0); return; }
    if (P.level == SL_PICK) { snprintf(P.one, sizeof P.one, "%s", su_own_file(pick(i))); to(SL_ONE); return; }
    if (P.level == SL_ONE && i == R1_NAME) { to(SL_NAME); return; }
    if (first(1)) return;
    if (P.level == SL_ONE && i == R1_SAVE) { save(P.one, su_one(), 1); return; }
    if (P.level == SL_ONE) { snprintf(say, sizeof say, "%s DELETED", su_one()); sent(su_file_delete(P.one), "", say); return; }
    rename_to(P.names[i - 1]);
}
const char *su_does(void)
{
    int id = P.cur[SL_TOP];
    if (locked() || (P.wait && (P.level || id == R_SAVE || id == R_NEW || id == R_CHANGE))) return NULL;
    if (P.level == SL_WRITE) return P.w.at < 0 ? P.from == SL_NEW ? "save" : "rename" : strlen(P.w.t) < UI_WRITE_MOST ? "add" : NULL;
    if ((P.level == SL_NEW || P.level == SL_NAME) && !P.cur[P.level]) return "write it";
    if (P.level == SL_NEW) return "save";
    if (P.armed) return "yes";
    if (P.level == SL_PICK) return "choose";
    if (P.level == SL_ONE) return P.cur[SL_ONE] == R1_SAVE ? "save" : P.cur[SL_ONE] == R1_NAME ? "choose a name" : "delete";
    if (P.level == SL_NAME) return "rename";
    if (id == R_SAVE) return P.file == SUF_HERE && (su_own_is(0) || !full()) ? "save" : NULL;
    if (id == R_NEW) return P.file == SUF_HERE && !full() ? "choose a name" : NULL;
    if (id == R_CHANGE) return su_own_saved() ? "choose" : NULL;
    if (P.n[id] < 0 || (id < SU_N && !P.n[id])) return NULL;
    return id == R_BACK ? "undo" : "set";
}
static int page_push(void)
{
    int done, bad = 0, id = P.cur[SL_TOP]; char name[SU_NAME];
    look();
    if (locked()) { xrr_log("MENU_LOCKED Profiles: Club lock is on"); return 1; }
    if (!su_does()) return 1;
    if (P.level) { push_one(); return 1; }
    if (id == R_NEW || id == R_CHANGE) { P.said[0] = 0; to(id == R_NEW ? SL_NEW : SL_PICK); return 1; }
    if (id == R_SAVE) {
        if (!first(P.n[SU_OWN] > 0)) save(su_own_is(0) ? su_own_file(0) : SU_FIRST ".txt", SU_FIRST, su_own_is(0));      /* another one is there: it asks */
        return 1;
    }
    if (first(P.n[id] > 0 && (P.plays || P.club || P.protection[0]))) return 1;
    snprintf(name, sizeof name, "%s", id == R_BACK ? su_back_name() : su_name(id));
    done = id == R_BACK ? su_undo(&bad) : su_set(id, &bad);
    look();
    if (bad) snprintf(P.said, sizeof P.said, "%d changed, %d not possible: see the log", done, bad);
    else if (id == R_BACK) snprintf(P.said, sizeof P.said, "%s UNDONE", name);
    else if (id == SU_STOCK) snprintf(P.said, sizeof P.said, "STOCK IS SET. SHIFT + MENU opens this menu again");
    else snprintf(P.said, sizeof P.said, "%s IS SET. The last row undoes it", name);
    P.good = !bad;
    return 1;
}
static int page_back(void)
{
    static const int UP[] = { [SL_NEW] = SL_TOP, [SL_PICK] = SL_TOP, [SL_ONE] = SL_PICK, [SL_NAME] = SL_ONE };
    if (P.armed) { P.armed = 0; return 1; }
    if (P.level == SL_TOP) return 0;
    if (!P.wait) P.said[0] = 0;
    if (P.level == SL_WRITE && ui_write_back(&P.w)) return 1;
    go(P.level == SL_WRITE ? P.from : UP[P.level]);
    return 1;
}
static int page_tick(long now)
{
    static long at;
    int new = answer();
    if (!new && now - at < 1000) return 0;
    at = now;
    if (look()) {
        if (P.level == SL_TOP && P.cur[SL_TOP] != R_SAVE && !P.plays && !P.club && !P.protection[0]) P.armed = 0;
        return 1;
    }
    return new;
}
static void page_keys(const char *w[3])
{
    w[0] = "choose"; w[1] = su_does();
    if (P.armed) w[2] = "no";
    else if (P.level == SL_WRITE) w[2] = P.w.t[0] ? "delete" : "names";
    else if (P.level == SL_ONE) w[2] = "profiles";
    else if (P.level == SL_NAME) w[2] = "edit profile";
    else w[2] = P.level == SL_TOP ? "back" : "profiles";
}
static const char *page_row(void) { return su_label(su_row()); }
const menu_page xrr_setups_page = { "Profiles", page_open, page_close, page_turn, page_push, page_back, page_tick, page_keys, su_draw, page_jump, NULL, NULL, NULL, page_row };
