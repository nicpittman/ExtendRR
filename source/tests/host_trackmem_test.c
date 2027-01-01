/* host_trackmem_test.c -- ExtendRR: Track Memory (src/mods/trackmem). The file: what is in it, what damages it, and the power that
 * goes before every single step of a save, with everything a stick may have kept of it (trackmem_stick.h). All songs are made up.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define HOST_U32
#include "host.h"
#include "trackmem_stick.h"
#define openat sk_openat
#define read sk_read
#define write sk_write
#define fsync sk_fsync
#define close sk_close
#define renameat sk_renameat
#define unlinkat sk_unlinkat
#include "../src/mods/trackmem/tm_note.c"
#include "../src/mods/trackmem/tm_file.c"
#undef openat
#undef read
#undef write
#undef fsync
#undef close
#undef renameat
#undef unlinkat

static struct tm_rec rec(const char *t, const char *a, int stars) { struct tm_rec r; tm_blank(&r, t, a); r.stars = (uint8_t)stars; r.changed = 1; return r; }
static int stars(const struct tm_set *s, const char *t) { const struct tm_rec *r = tm_find(s, t, "Made Up"); return r ? r->stars : -1; }
static int save1(const char *t, int st)          /* one song changed, saved */
{
    struct tm_set c = { 0 }, all; struct tm_rec r = rec(t, "Made Up", st);
    tm_set_put(&c, &r); int rc = tm_save(SK_DIR, &c, &all); tm_free(&all); tm_free(&c); return rc;
}
static int now(const char *t, int *how) { struct tm_set s; int rc = tm_load(SK_DIR, &s), v = rc < 0 ? -9 : stars(&s, t); if (how) *how = rc; tm_free(&s); return v; }

/* ---- the player as numbers ---- */
#include "../src/core/xrr.h"
#include "../src/platform/decks.h"
#include "../src/ask/warn.h"
#undef XRR_LOG
static uint32_t t_id[2]; static int t_at[2], t_loads, t_nostick, t_said, t_lib = 1, t_gone, t_on = 1; static struct xrr_warn t_warn; static char t_w[64], t_p[80];
#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define SET(v, x) __atomic_store_n(&(v), x, __ATOMIC_RELEASE)
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *a) { (void)a; }
int xrr_thread_io_low(void) { return 0; }
int xrr_cfg_on(const char *k, int d) { return strcmp(k, "track_memory") ? d : t_on; }
int xrr_cfg_set(const char *k, const char *v) { if (strcmp(k, "track_memory")) return -1; t_on = !strcmp(v, "on"); return 0; }
int xrr_mods_on(void) { return 1; }
int xrr_browse_running(void) { return 1; }
int xrr_browse_loads(void) { return GET(t_loads); }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = t_id[d] ? 18 : 1; *kind = 2; *id = t_id[d]; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { *seen = 0; o->elapsed_ms = t_at[d]; o->total_ms = 300000; o->playing = 1; return 0; }
int xrr_browse_track(int kind, uint32_t id, char *t, char *a, size_t n) { (void)kind; if (!t_lib || id > 8) return -1; snprintf(t, n, "Song %u", id); snprintf(a, n, "Made Up"); return 0; }
int xrr_warn_say(const struct xrr_warn *w) { t_said++; t_warn = *w; snprintf(t_w, sizeof t_w, "%s", w->words); snprintf(t_p, sizeof t_p, "%s", w->plain ? w->plain : ""); return 1; }
void xrr_warn_done(const char *id) { (void)id; t_gone++; }
int savelog_stick(char *w, size_t n) { snprintf(w, n, "made up"); return GET(t_nostick) ? -1 : SK_DIR; }
#define TM_WAIT_MS 400
#define close(fd) ((void)(fd))                   /* the folder of the stick */
#include "../src/mods/trackmem/tm_run.c"
#undef close
#undef part
#include "../src/mods/trackmem/tm_page.c"
#undef KEEP_MS
static int t_wait(void) { for (int i = 0; i < 3000; i++) { pthread_mutex_lock(&g_mx); int b = g_busy; pthread_mutex_unlock(&g_mx); if (!b) return 1; usleep(1000); } return 0; }
static void poll2(void) { trackmem_poll(); t_wait(); trackmem_poll(); }
static void to(int row) { for (int i = 0; i < 99 && P.cur != row; i++) page_turn(P.cur < row ? 1 : -1, 0); }
static uint16_t t_px[800 * 480];
static void picture(const char *name, int whole)
{
    page_pen p = { .px = t_px, .stride = whole ? 800 : 400, .x = 12, .y = whole ? 70 : 34, .w = whole ? 776 : 376, .h = whole ? 336 : 252 }; const char *dir = getenv("TM_PICTURES"); char f[300]; int w = p.stride, h = whole ? 480 : 316;
    memset(t_px, 0, sizeof t_px); draw(&p);
    if (!dir) return;
    snprintf(f, sizeof f, "%s/%s.ppm", dir, name); FILE *o = fopen(f, "wb"); if (!o) return;
    fprintf(o, "P6 %d %d 255\n", w, h);
    for (int i = 0; i < w * h; i++) { uint16_t c = t_px[i]; uint8_t q[3] = { (uint8_t)(c >> 11 << 3), (uint8_t)((c >> 5 & 63) << 2), (uint8_t)((c & 31) << 3) }; fwrite(q, 1, 3, o); }
    fclose(o);
}
static void the_player(void)
{
    struct tm_rec r; char w[29], p[63]; int n;
    sk_fresh(); save1("Song 3", 4); sk_step = 0;
    /* ---- when it reads, and the line ---- */
    trackmem_poll(); CHECK(!sk_step && tm_state(NULL) == TMS_NONE, "P1 no song: the stick is not touched");
    t_id[0] = 1; poll2(); n = sk_step; CHECK(n > 0 && !sk_np && !t_said, "P2 the first song: read once, nothing written, a song without notes says nothing");
    t_id[1] = 3; poll2(); CHECK(t_said == 1 && t_warn.deck == 2 && t_warn.grade == XRR_WARN_INFO && t_warn.ms == SHOW_MS && !strcmp(t_w, "SONG NOTES, 4 OF 5") && sk_step == n, "P3 a song with notes: one line, and the stick is not read again");
    for (int i = 0; i < 20; i++) trackmem_poll(); CHECK(t_said == 1, "P4 said once");
    t_id[1] = 0; trackmem_poll(); t_lib = 0; t_id[1] = 3; trackmem_poll(); CHECK(t_said == 1, "P5 its library is not read yet: it waits"); t_lib = 1; trackmem_poll(); CHECK(t_said == 2, "P6 and says it then");
    /* ---- the page ---- */
    page_open(); CHECK(P.deck == 0 && P.song == 1 && !strcmp(P.r.title, "Song 1"), "P7 the page: the song of deck 1");
    to(R_STARS); page_push(); page_turn(1, 0); page_turn(1, 0); page_back(); CHECK(P.r.stars == 0 && !tm_unsaved(), "P8 BACK in a change: as it was");
    page_push(); for (int i = 0; i < 9; i++) page_turn(1, 0); page_push(); CHECK(P.r.stars == 5 && tm_unsaved() == 1, "P9 PUSH keeps it, 5 is the most");
    to(R_TRIM); page_push(); CHECK(P.r.trim == 0, "P10 trim: from none it begins at 0"); page_turn(-1, 0); page_turn(-1, 0); page_push();
    page_push(); for (int i = 0; i < 30; i++) page_turn(-1, 0); CHECK(P.r.trim == TM_NO_TRIM, "P11 below -9 is none"); page_back(); CHECK(P.r.trim == -2, "P12 BACK");
    t_at[0] = 64900; to(R_VOCAL); page_push(); CHECK(P.r.vocal == 64, "P13 the vocal starts where the deck stands"); page_push(); CHECK(P.r.vocal == -1, "P14 again: off"); page_push();
    to(R_WITH); page_push(); CHECK(!strcmp(P.r.with, "Song 3, Made Up"), "P15 great with the song of the other deck");
    to(R_WORD); page_push(); to(R_WORD + 4); page_push(); to(R_OFF - 1); page_push(); CHECK(P.r.words == (1u | 1u << 4 | 1u << 15), "P16 words on"); page_push(); CHECK(P.r.words == (1u | 1u << 4), "P17 and off");
    picture("list", 0); to(R_SONG); picture("top", 0); picture("whole", 1);
    CHECK(sk_step == n && !sk_np, "P18 all this wrote nothing");
    CHECK(page_back() && P.ask && !strcmp(page_row(), "ask: save"), "P19 BACK with something not saved: it asks"); picture("ask", 0);
    page_turn(1, 0); CHECK(page_push() == PAGE_LEAVE && tm_unsaved() == 1 && sk_step == n, "P20 later: nothing written, it stays in memory");
    page_open(); page_back(); page_push(); CHECK(t_wait() && tm_state(NULL) == TMS_SAVED && !tm_unsaved() && stars(&g_set, "Song 3") == 4, "P21 save: written, and the other song is still there");
    { struct tm_set s; CHECK(tm_load(SK_DIR, &s) == TM_OK && s.n == 2 && stars(&s, "Song 1") == 5, "P22 so it is on the stick"); tm_free(&s); }
    look(0); CHECK(!page_back(), "P23 all saved: BACK leaves"); n = sk_step; to(R_SAVE); page_push(); t_wait(); CHECK(sk_step == n, "P24 nothing new: Save writes nothing");
    /* ---- the line ---- */
    t_id[0] = 0; trackmem_poll(); t_id[0] = 1; trackmem_poll(); CHECK(!strcmp(t_w, "SONG NOTES, 5 OF 5, TRIM -2") && !strcmp(t_p, "Avoid long echo, vocal at 1:04, great with Song 3, long intro"), "P25 the line of a song with a lot"); printf("     %s / %s\n", t_w, t_p);
    tm_blank(&r, "x", "y"); r.words = 0xffff; r.vocal = r.out = 3599; r.stars = 5; r.trim = -9; snprintf(r.with, sizeof r.with, "%090d, Somebody", 0); tm_says(&r, w, sizeof w, p, sizeof p);
    CHECK(strlen(w) <= 28 && strlen(p) <= 62 && !strcmp(p + strlen(p) - 4, " ..."), "P26 everything at once: cut between two words, and it says so");
    tm_blank(&r, "x", "y"); snprintf(r.with, sizeof r.with, "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"); tm_says(&r, w, sizeof w, p, sizeof p);
    CHECK(!strncmp(p, "Great with \xc3\xa9", 13) && strlen(p) % 2 == 1 && !strcmp(w, "SONG NOTES"), "P27 a long title is cut between two letters");
    /* ---- the stick ---- */
    page_open(); to(R_STARS); page_push(); page_turn(-1, 0); page_push(); SET(t_loads, 1); n = sk_step; tm_begin_save(); usleep(150000); CHECK(tm_state(NULL) == TMS_SAVES && sk_step == n, "P28 a deck loads: Save waits");
    tm_get("Song 1", "Made Up", &r); CHECK(tm_put(&r) == TM_BUSY_ERR && tm_begin_save(), "P29 meanwhile nothing is changed and no second one begins"); SET(t_loads, 0); CHECK(t_wait() && tm_state(NULL) == TMS_SAVED, "P30 then it writes");
    look(0); page_push(); page_turn(-1, 0); page_push(); SET(t_nostick, 1); tm_begin_save(); t_wait(); look(0); CHECK(P.st == TMS_NO_STICK && tm_unsaved() == 1 && !strcmp(save_says(), "no stick with ExtendRR.txt"), "P31 no stick: said, and the change is not lost"); SET(t_nostick, 0);
    sk_step = 0; sk_fail = 9; sk_errno = ENOSPC; tm_begin_save(); t_wait(); sk_fail = 0; look(0); CHECK(P.st == TMS_FAILED && tm_unsaved() == 1 && stars(&g_set, "Song 1") == 3, "P32 the stick refuses: said, the notes stay"); printf("     it says: %s\n", save_says());
    tm_begin_save(); t_wait(); CHECK(!tm_unsaved() && now("Song 1", NULL) == 3, "P33 once more: saved");
    page_open(); to(R_STARS); page_push(); page_turn(1, 0); t_id[0] = 2; page_tick(xrr_now_ms()); CHECK(!P.edit && !strcmp(P.r.title, "Song 2") && !P.r.stars, "P34 another song comes in the middle of a change: that change is dropped, never on the wrong song");
    t_id[0] = 9; page_tick(xrr_now_ms()); CHECK(P.song == -1 && P.cur == 0, "P35 a song without a library: said"); picture("unknown", 0); t_id[0] = 0; page_open(); CHECK(P.deck == 1 && P.song == 1, "P36 deck 1 is empty: the page opens with deck 2");
    t_id[0] = 1; page_open(); for (int i = 0; i < 99 && P.cur != R_OFF; i++) page_turn(1, 0); CHECK(P.cur == R_OFF && !strncmp(page_row(), "Switch Track Memory off", 23), "P37 the last line"); page_push(); const char *k[3]; page_keys(k);
    CHECK(!t_on && !strcmp(page_row(), "off") && !k[0] && !strcmp(k[1], "switch on") && !page_turn(1, 0) && !page_back(), "P38 off, as delivered: the page says what it is, and PUSH switches it on"); picture("off", 0);
    n = sk_step; t_id[0] = 0; trackmem_poll(); t_id[0] = 3; t_said = 0; trackmem_poll(); page_open(); page_tick(xrr_now_ms()); CHECK(!t_said && sk_step == n, "P39 off: a song loads, nothing is said and the stick is not touched");
    CHECK(page_push() && t_on && P.song == 1 && !strncmp(page_row(), "Song", 4), "P40 PUSH: on");
}

/* ---- an edit before the stick is read ---- */
static void early_edit(void)
{
    struct tm_rec old, now; struct tm_set c = { 0 }, all;
    sk_fresh(); t_wait();
    old = rec("Song 1", "Made Up", 4); old.trim = -3; old.vocal = 64; old.out = 288;
    old.words = 1u << 0 | 1u << 4 | 1u << 15; snprintf(old.with, sizeof old.with, "Song 3, Made Up");
    tm_set_put(&c, &old);
    CHECK(tm_save(SK_DIR, &c, &all) == TM_OK, "E1 the old note is on the stick"); tm_free(&all); tm_free(&c);
    pthread_mutex_lock(&g_mx);                    /* as just after power on */
    tm_free(&g_set); g_read = 0; g_st = TMS_NONE; g_why = 0; g_busy = 0;
    pthread_mutex_unlock(&g_mx);
    t_on = 1; t_nostick = 0; P.deck = 0; t_id[0] = 1; t_id[1] = 3; SET(t_loads, 1);       /* the read waits for a deck that loads */
    page_open();
    CHECK(P.st == TMS_READS && !P.r.stars, "E2 the page opens while the stick is being read");
    to(R_WORD + 1); page_push();
    CHECK(!P.no && P.r.words == 1u << 1 && tm_unsaved() == 1, "E3 an early edit is taken: one word on");
    to(R_STARS); page_push(); for (int i = 0; i < 5; i++) page_turn(1, 0); CHECK(P.edit && P.r.stars == 5, "E4 and a rating is begun, the PUSH is still to come");
    SET(t_loads, 0);
    CHECK(t_wait() && tm_state(NULL) == TMS_READY, "E5 the read finishes");
    tm_get("Song 1", "Made Up", &now); CHECK(now.stars == 4 && now.trim == -3 && now.words == (old.words | 1u << 1) && !now.early, "E6 the old note is whole, with that word");
    page_push(); CHECK(!P.no && P.r.stars == 5 && P.r.trim == -3 && P.r.vocal == 64 && P.r.out == 288 && P.r.words == (old.words | 1u << 1) && !strcmp(P.r.with, old.with), "E7 PUSH keeps the rating that was begun before, and nothing else changes");
    to(R_TRIM); page_push(); for (int i = 0; i < 30; i++) page_turn(-1, 0); page_push(); CHECK(P.r.trim == TM_NO_TRIM, "E7 and what is taken off now is off"); page_push(); for (int i = 0; i < 3; i++) page_turn(-1, 0); page_push();
    to(R_SAVE); page_push();
    CHECK(t_wait() && tm_state(NULL) == TMS_SAVED, "E8 saved");
    tm_get("Song 1", "Made Up", &now);
    CHECK(now.stars == 5 && now.trim == -3 && now.vocal == 64 && now.out == 288 && now.words == (old.words | 1u << 1) && !strcmp(now.with, old.with), "E9 every old field survives the early edit");
    { struct tm_set s; const struct tm_rec *r;
      CHECK(tm_load(SK_DIR, &s) == TM_OK && (r = tm_find(&s, "Song 1", "Made Up")) && r->stars == 5 && r->trim == -3 && r->vocal == 64 && r->out == 288 && r->words == (old.words | 1u << 1) && !strcmp(r->with, old.with), "E10 and so it is on the stick");
      tm_free(&s); }
    pthread_mutex_lock(&g_mx); tm_free(&g_set); g_read = 0; g_st = TMS_NONE; pthread_mutex_unlock(&g_mx); SET(t_nostick, 1);
    page_open(); t_wait(); look(0); to(R_STARS); page_push(); page_turn(1, 0); page_turn(1, 0); page_push(); CHECK(P.st == TMS_NO_STICK && !P.no && P.r.stars == 2 && tm_unsaved() == 1, "E11 no stick is in: a note can be made all the same");
    SET(t_nostick, 0); to(R_SAVE); page_push(); t_wait(); tm_get("Song 1", "Made Up", &now); CHECK(tm_state(NULL) == TMS_SAVED && now.stars == 2 && now.trim == -3 && now.vocal == 64 && !strcmp(now.with, old.with), "E12 the stick comes, Save: the new rating, and the rest of the old note");
    { struct tm_set s; const struct tm_rec *r; CHECK(tm_load(SK_DIR, &s) == TM_OK && (r = tm_find(&s, "Song 1", "Made Up")) && r->stars == 2 && r->out == 288 && r->words == (old.words | 1u << 1), "E13 so it is on the stick"); tm_free(&s); }
    SET(t_loads, 0);
}

/* A stick in a state, by name */
static void state(int k)
{
    static char keep[SK_BYTES]; int n;
    sk_fresh();
    if (k == 0) return;                                  /* nothing there */
    save1("Keep", 5); save1("One", 1);                   /* 1: a file and its last good copy */
    n = sk[sk_mem.node[sk_slot(NAME[MAIN])]].n; memcpy(keep, sk[sk_mem.node[sk_slot(NAME[MAIN])]].mem, (size_t)n);
    if (k == 2) { sk_fresh(); sk_put(NAME[MAIN], keep, n); }                                      /* no copy */
    if (k == 3) { save1("One", 2); int m = sk[sk_mem.node[sk_slot(NAME[MAIN])]].n; static char b[SK_BYTES]; memcpy(b, sk[sk_mem.node[sk_slot(NAME[MAIN])]].mem, (size_t)m); sk_fresh(); sk_put(NAME[MAIN], b, m / 2); sk_put(NAME[OLD], keep, n); }    /* cut off, a good copy */
    if (k == 4) { sk_fresh(); sk_put(NAME[NEW1], keep, n); }                                      /* only the temporary one, and it is whole */
    if (k == 5) { sk_fresh(); sk_put(NAME[NEW2], keep, n); sk_put(NAME[NEW1], keep, n / 2); }     /* and the other one half */
    if (k == 6) { sk_fresh(); sk_put(NAME[MAIN], keep, n); sk_put(NAME[NEW1], keep, n / 3); }     /* half a temporary one */
    if (k == 7 || k == 8) {                                /* a stick from before the name ExtendRR, 8: cut off, and a good copy */
        static char b[SK_BYTES]; int o = sk_mem.node[sk_slot(NAME[OLD])], m = sk[o].n; memcpy(b, sk[o].mem, (size_t)m);
        sk_fresh(); sk_put(NAME[WAS + MAIN], keep, k == 7 ? n : n / 2); sk_put(NAME[WAS + OLD], k == 7 ? b : keep, k == 7 ? m : n);
    }
    sk_step = 0;
}
int main(void)
{
    struct tm_set s, all, c = { 0 }; struct tm_rec r; int how, rc; char t[400];

    /* ---- what is in it ---- */
    sk_fresh();
    CHECK(tm_load(SK_DIR, &s) == TM_NO_FILE && !s.n && sk_mem.node[sk_slot(NAME[MAIN])] < 0, "T1 a new stick: nothing, and nothing is written by reading");
    r = rec("Blue \xc3\x89t\xc3\xa9\tNight\n", "Made Up", 4); r.trim = -3; r.vocal = 64; r.out = 288; r.words = 1u << 0 | 1u << 4 | 1u << 15; snprintf(r.with, sizeof r.with, "Red Room, Somebody Else"); tm_set_put(&c, &r);
    CHECK(tm_save(SK_DIR, &c, &all) == TM_OK && all.n == 1 && !all.r[0].changed, "T2 saved"); tm_free(&all);
    CHECK(tm_load(SK_DIR, &s) == TM_OK && s.n == 1, "T3 and read again: whole");
    struct tm_rec *g = tm_find(&s, "Blue \xc3\x89t\xc3\xa9\tNight\n", "Made Up");
    CHECK(g && g->stars == 4 && g->trim == -3 && g->vocal == 64 && g->out == 288 && g->words == r.words && !strcmp(g->with, r.with) && !g->other[0], "T4 everything of it is there, a tab and a line end in a title too"); tm_free(&s);
    tm_blank(&c.r[0], "Blue \xc3\x89t\xc3\xa9\tNight\n", "Made Up"); c.r[0].changed = 1;
    CHECK(!tm_save(SK_DIR, &c, &all) && all.n == 0, "T5 all taken away again: the song goes out"); tm_free(&all); tm_free(&c);
    memset(t, 'x', 95); snprintf(t + 94, 20, "\xc3\xa9 more"); tm_blank(&r, t, ""); CHECK(strlen(r.title) == 94, "T6 a long title is cut before a letter, not in it");
    CHECK(!save1("One", 1) && !save1("Two", 2) && now("One", &how) == 1 && how == TM_OK && now("Two", NULL) == 2, "T7 two saves: the first song stays");
    { struct tm_set z = { 0 }; r = rec("Three", "Made Up", 3); r.changed = 0; tm_set_put(&z, &r); r = rec("Two", "Made Up", 5); tm_set_put(&z, &r);
      CHECK(!tm_save(SK_DIR, &z, &all) && stars(&all, "One") == 1 && stars(&all, "Two") == 5 && stars(&all, "Three") == -1, "T8 another stick: its own notes stay, only what was changed goes in"); tm_free(&all); tm_free(&z); }
    { char *x = strdup("Song\tMade Up\tstars 3\tcolour green\twords long intro, for the beach\ttrim 99\tvocal -4"); struct tm_set z = { 0 }; line_in(&z, x);
      CHECK(z.n == 1 && z.r[0].stars == 3 && z.r[0].words == 1u << 4 && z.r[0].trim == TM_NO_TRIM && z.r[0].vocal == -1, "T9 numbers out of range are not taken");
      line_out(t, sizeof t, &z.r[0]); CHECK(strstr(t, "colour green") && strstr(t, "words for the beach"), "T10 what a later version wrote stays in the file"); free(x); tm_free(&z); }
    { int n = snprintf(t, sizeof t, HEAD "2, save 7. x\nSong\tMade Up\tstars 3\n"); n += snprintf(t + n, sizeof t - (size_t)n, "end 1 %08x\n", sum(t, (size_t)n)); sk_fresh(); sk_put(NAME[MAIN], t, n); }
    CHECK(tm_load(SK_DIR, &s) == TM_NEWER && save1("One", 1) == TM_NEWER && sk_used == 1 && !sk_np, "T11 a file of a newer version is left alone");
    { struct tm_set z = { 0 }; int bad = 0; for (int i = 0; i < TM_SONGS && !bad; i++) { snprintf(t, sizeof t, "Song %d", i); r = rec(t, "Made Up", 1 + i % 5); bad = tm_set_put(&z, &r); }
      r = rec("One more", "Made Up", 1); CHECK(!bad && z.n == TM_SONGS && tm_set_put(&z, &r) == TM_MANY, "T12 2000 songs, and then no more");
      sk_fresh(); CHECK(!tm_save(SK_DIR, &z, &all) && all.n == TM_SONGS, "T13 all of them in one file"); printf("     2000 songs are %d KB\n", sk[sk_mem.node[sk_slot(NAME[MAIN])]].n / 1024); tm_free(&all); tm_free(&z); }

    /* ---- the notes of a stick from before the name ExtendRR ---- */
    state(7); { struct sk_node *o = &sk[sk_mem.node[sk_slot(NAME[WAS])]]; static char b[SK_BYTES]; int n = o->n; memcpy(b, o->mem, (size_t)n);
      CHECK(now("Keep", &how) == 5 && how == TM_OK && now("One", NULL) == 1 && !sk_np, "W1 RRMODS_NOTES.txt is read, and reading writes nothing");
      CHECK(!save1("One", 3) && now("One", &how) == 3 && how == TM_OK && now("Keep", NULL) == 5 && sk_mem.node[sk_slot(NAME[MAIN])] >= 0, "W2 a save: all of them are in ExtendRR_NOTES.txt now");
      CHECK(o->n == n && !memcmp(o->mem, b, (size_t)n) && sk_mem.node[sk_slot(NAME[WAS + OLD])] >= 0, "W3 and the older files are as they were");
      tm_blank(&r, "Keep", "Made Up"); r.changed = 1; tm_set_put(&c, &r); CHECK(!tm_save(SK_DIR, &c, &all) && now("Keep", NULL) == -1 && now("One", NULL) == 3, "W4 a note taken away does not come back from the older file"); tm_free(&all); tm_free(&c); }

    /* ---- damaged ---- */
    state(1); { struct sk_node *k = &sk[sk_mem.node[sk_slot(NAME[MAIN])]]; int n = k->n, bad = 0, lost = 0;
      for (int i = 0; i < n; i++) { char was = k->mem[i]; k->mem[i] ^= 4; int v = now("Keep", &how); bad += how == TM_OK; lost += v != 5; k->mem[i] = was; }
      CHECK(!bad && !lost, "D1 any letter of it changed: seen, and the last good copy is taken");
      bad = lost = 0; for (int i = 0; i < n; i++) { k->n = i; int v = now("Keep", &how); bad += how == TM_OK; lost += v != 5; } k->n = n;
      CHECK(!bad && !lost, "D2 cut off at any place: the same"); }
    state(2); sk[sk_mem.node[sk_slot(NAME[MAIN])]].n -= 9; CHECK(now("Keep", &how) == 5 && how == TM_PARTS && now("One", NULL) == 1, "D3 no copy either: the lines that can be read");
    CHECK(!save1("Two", 2) && now("Keep", &how) == 5 && how == TM_OK && sk_mem.node[sk_slot(NAME[OLD])] >= 0, "D4 the next save makes it whole; the damaged one is kept as the copy");
    state(1); sk_fail = 2; sk_errno = EIO; rc = save1("One", 3); CHECK(rc == TM_READ_ERR && !sk_np && now("One", NULL) == 1, "D5 it is there and cannot be read: nothing is written");

    /* ---- the power goes ---- */
    unsigned cases = 0, bad = 0, parts = 0, stay = 0, after = 0, early = 0, held = 0;
    for (int k = 0; k < 9; k++) for (int stop = 1; ; stop++) {
        int done = 0;
        for (unsigned which = 0, all_ = 1; which < all_; which++) for (int rest = 0; rest < 3; rest++) {
            state(k); int was = now("One", NULL), had = now("Keep", NULL); sk_step = 0; sk_stop = stop;
            rc = save1("One", 4); done = !sk_off; held += sk_open != 0; all_ = 1u << sk_np;
            sk_back(which, rest); cases++;
            int v = now("One", &how), keep = now("Keep", NULL);
            if (!rc && v != 4) early++;                  /* it said saved, and it is not */
            if (v != 4 && v != was) bad++;
            if (had == 5 && keep != 5) bad++;
            parts += how == TM_PARTS; stay += v == was; after += v == 4;
            if (save1("Two", 2) || now("Two", &how) != 2 || how != TM_OK || now("One", NULL) != v || (had == 5 && now("Keep", NULL) != 5)) bad++;      /* and it goes on from there */
        }
        if (done) break;
    }
    printf("     %u ways to lose the power: %u times the notes of before, %u times the new ones\n", cases, stay, after);
    CHECK(!bad, "L1 the power goes before any step of a save, in 9 states of the stick: the old notes or the new ones, never less, and the next save works");
    CHECK(!parts, "L2 a whole file is always there"); CHECK(!early, "L3 said saved: then it is there, whatever comes"); CHECK(!held && stay && after, "L4 no file stays open");
    /* twice in a row, the second time in the save after it */
    bad = cases = 0;
    for (int a = 1; a < 60; a++) for (int b = 1; b < 60; b++) for (int w = 0; w < 4; w++) {
        state(1); sk_stop = a; save1("One", 4); sk_back(w & 1 ? (1u << sk_np) - 1 : 0x5, 1); int v = now("One", NULL);
        sk_step = 0; sk_stop = b; save1("One", 5); sk_back(w & 2 ? (1u << sk_np) - 1 : 0xa, 2); int x = now("One", &how);
        cases++; bad += (x != v && x != 5) || (v != 1 && v != 4) || now("Keep", NULL) != 5 || how == TM_PARTS;
    }
    printf("     %u times twice in a row\n", cases); CHECK(!bad, "L5 the power goes in two saves in a row: still whole");

    /* ---- the stick says no ---- */
    static const int E[] = { ENOSPC, EIO, EROFS }; bad = cases = 0;
    for (int k = 0; k < 9; k++) for (int e = 0; e < 3; e++) for (int f = 1; ; f++) {
        state(k); int was = now("One", NULL); sk_step = 0; sk_fail = f; sk_errno = E[e]; rc = save1("One", 4); int ran = sk_step; sk_fail = 0;
        cases++; int v = now("One", &how); bad += sk_open != 0 || (v != 4 && v != was) || (!rc && v != 4) || how == TM_PARTS;
        if (save1("Two", 2) || now("Two", NULL) != 2) bad++;
        if (ran < f) break;
    }
    printf("     %u refusals\n", cases); CHECK(!bad, "E1 full, a write error or write protected at any step: whole, said, no file open, and the next save works");
    state(1); sk_fail = 0; int before = sk_used; for (int f = 1; f < 80; f++) { state(1); sk_step = 0; sk_fail = f; sk_errno = ENOSPC; rc = save1("One", 4); if (rc == TM_FULL) break; }
    CHECK(rc == TM_FULL && before, "E2 a full stick is called that");
    the_player(); early_edit();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
