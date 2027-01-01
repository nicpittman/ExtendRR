/* browser_chips.c -- ExtendRR: the filters one can see, a row on top of a song list.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   FOR [ DECK 2 ]  ONLY  [ FITS 8A ] [ BPM 121-127 ] [ Techno ] [ NOT PLAYED ]
 *
 * They go by the song that plays (that of BEST MATCHES), and their words say what they let through. A filled box is on. One more turn up at the
 * first song goes there, or TRACK MARK, which is the settings line of CDJ View too; the knob goes along them and past the last one back to
 * the songs, PUSH switches, BACK goes back to the songs. BACK in the songs takes all of them off, as it does with Fewer songs.
 *
 * BEST MATCHES has the deck it is for before them ("what if I want best matches for deck 1 or deck 3 or deck 4? I think it should be in the
 * top scroll up menu"): PUSH goes on to the next deck that has a song.
 *
 * Every list of a stick that can be put in order has them, a search too. They are of that list (brw_v.chips): another one starts without. When another
 * song counts they follow it, but never under a turning knob. A chip that has nothing to go by lets everything through and says so.
 */
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "browser_in.h"
#include "best.h"
#include "chips.h"
#include "../keys/keys.h"
#include "../setlist/history.h"
#include "../../ui/ui.h"

#define WALL_MS 300                              /* the knob rested so long at the first song: the next turn is meant for the row above */
#define STILL_MS 900                             /* the other song has counted for so long .. */
#define QUIET_MS 1500                            /* .. and nobody touches the list */
#define NEAR_BPM 3

static struct { struct brw_ref r, next; long last, since, hand, turned; int rested, cur, pro; int cat, src; uint32_t ctx; } C = { .cur = -1 };

static int first(void) { return brw_v.lvl == L_TRK && brw_v.cat == C_MIX && !brw_mix_head()->song ? -1 : 0; }           /* where the knob ends at the left: -1 is the deck, then come the filters */
/* the list in view has the row */
static int has_row(void) { return C.pro && brw_order_now() && !brw_find_types(); }
static int in_row(void)
{
    if (C.cur >= 0 && (!has_row() || C.cat != brw_v.cat || C.src != brw_v.src || C.ctx != brw_v.ctx)) C.cur = -1;           /* that list was left */
    return C.cur >= 0;
}
static void enter(void) { C.cur = first() ? CHIP_DECK : 0; C.cat = brw_v.cat; C.src = brw_v.src; C.ctx = brw_v.ctx; brw_dirty(); }
static int whole(uint32_t bpm) { return (int)(bpm + 50) / 100; }
static int can(int i)
{
    return i == 0 ? C.r.key >= 0 : i == 1 ? C.r.bpm != 0 : i == 2 ? C.r.genre[0] != 0 : 1;
}
const struct brw_ref *brw_chips_ref(void) { return &C.r; }
int brw_rested(void) { return C.rested; }
void brw_chips_look(int pro) { C.pro = pro; }

/* the song of the filters as numbers, for song after song */
struct sieve { uint32_t lo, hi; uint8_t fits[25], *was; };       /* fits: by trk.keyn, the ones that are green in the list; was: bit ti, played tonight */
static int sieve(struct sieve *v, const struct lib *l, unsigned on)              /* 0 = no memory */
{
    v->was = on & CHIP_NEW ? calloc((size_t)l->n / 8 + 1, 1) : NULL;
    for (int i = 0; v->was && i < brw_hist_count(); i++) {
        int ti = -1;
        if (brw_hist_where(brw_hist(i), &ti) == l && ti >= 0) v->was[ti / 8] |= (uint8_t)(1u << ti % 8);
    }
    v->lo = (uint32_t)(whole(C.r.bpm) - NEAR_BPM) * 100; v->hi = (uint32_t)(whole(C.r.bpm) + NEAR_BPM) * 100;
    memset(v->fits, 0, sizeof v->fits);
    for (int k = 0; k < 24 && on & CHIP_KEY; k++) { const int rel = mix_relation(C.r.key, k, 0); v->fits[k + 1] = rel >= 0 && rel <= MIX_DOWN; }
    return v->was || !(on & CHIP_NEW);
}
static int stays(const struct sieve *v, const struct lib *l, uint32_t ti, unsigned bit)      /* does this one filter leave the song? */
{
    const struct trk *s = &l->t[ti];
    return bit == CHIP_KEY ? v->fits[s->keyn <= 24 ? s->keyn : 0] : bit == CHIP_BPM ? s->bpm_x100 >= v->lo && s->bpm_x100 <= v->hi
         : bit == CHIP_GENRE ? !strcasecmp(l->pool + s->genre, C.r.genre) : !(v->was[ti / 8] >> ti % 8 & 1);
}
static unsigned usable(void) { unsigned u = 0; for (int i = 0; i < CHIPS; i++) u |= (unsigned)(can(i) != 0) << i; return u; }

/* what the switches that are on leave of t[0..*n), NULL = all of it. malloced. Under g_lib_mx */
uint32_t *brw_chips_pick(const struct lib *l, const uint32_t *t, uint32_t *n)
{
    const unsigned on = brw_v.chips & usable(); struct sieve v;
    uint32_t *o = on ? malloc(((size_t)*n + 1) * sizeof *o) : NULL, m = 0;
    if (!o || !sieve(&v, l, on)) { free(o); return NULL; }
    for (uint32_t i = 0; i < *n; i++) {
        int ok = 1;
        for (unsigned b = 1; ok && b < 1u << CHIPS; b <<= 1) if (on & b) ok = stays(&v, l, t[i], b);
        if (ok) o[m++] = t[i];
    }
    free(v.was);
    *n = m;
    return o;
}

/* ---- which filters would leave nothing: of the songs in view, whatever cut them down so far. Some songs at each tick, and none while the knob turns ---- */
#define LOOK_SONGS 400
static struct { int busy, at; unsigned list, hist, lib, none, open; struct sieve v; } L = { .list = ~0u };
static void look_again(void) { free(L.v.was); L.v.was = NULL; L.busy = L.at = 0; L.list = ~0u; }
static int look(long now)                        /* 1 = another one is dim, or not any more */
{
    int n; const char *text; const struct item *it = brw_items(&n, &text); const unsigned was = L.none, lib = __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE);
    if (!has_row() || now - C.turned < WALL_MS / 2) return 0;
    if (L.list != brw_list_nr() || L.lib != lib || L.hist != (unsigned)brw_hist_count()) {
        look_again();
        L.list = brw_list_nr(); L.lib = lib; L.hist = (unsigned)brw_hist_count();
        L.open = usable() & ~brw_v.chips; L.none &= L.open; L.busy = 1;
        if (brw_order_now()->cut < n - (n && it[n - 1].type == I_WIDE)) { L.open = L.none = 0; }                   /* songs from elsewhere are in it: a filter takes those away first */
    }
    if (!L.busy) return L.none != was;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = lib == g_lib_gen ? brw_lib_of(brw_v.src) : NULL;
    if (l && !L.at && !sieve(&L.v, l, L.open)) L.open = 0;
    for (int k = 0; l && L.open && L.at < n && k < LOOK_SONGS; k++, L.at++) {
        const int ti = it[L.at].type == I_TRACK ? brw_lib_find(l, it[L.at].key) : -1;
        for (unsigned b = 1; ti >= 0 && b < 1u << CHIPS; b <<= 1) if (L.open & b && stays(&L.v, l, (uint32_t)ti, b)) { L.open &= ~b; L.none &= ~b; }
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (!L.open || L.at >= n) { L.none = L.open; L.busy = 0; free(L.v.was); L.v.was = NULL; }
    return L.none != was;
}

/* ------------------------------------ the knob and the keys ------------------------------------- */
int brw_chips_turn(int d)
{
    const long now = xrr_now_ms(), rest = now - C.turned;
    C.turned = C.hand = now; C.rested = rest >= WALL_MS;
    if (in_row()) {
        const int c = (C.cur == CHIP_DECK ? -1 : C.cur) + (d > 0 ? 1 : -1);
        if (c >= first()) C.cur = c < 0 ? CHIP_DECK : c < CHIPS ? c : -1;
        brw_dirty();
        return 1;
    }
    if (d >= 0 || brw_v.cur || !C.rested || !has_row()) return 0;
    enter();
    return 1;
}
int brw_chips_push(void)
{
    static const char *const WHY[2][3] = { { "LOAD A SONG FIRST", "LOAD A SONG FIRST", "LOAD A SONG FIRST" }, { "THAT SONG HAS NO KEY", "THAT SONG HAS NO BPM", "THAT SONG HAS NO GENRE" } };
    if (!in_row()) return 0;
    const unsigned bit = 1u << C.cur;
    C.hand = xrr_now_ms();
    if (C.cur == CHIP_DECK) { if (!brw_mix_turn()) brw_say(M_HINT, "NO OTHER DECK HAS A SONG"); else { brw_mix_ref(&C.r); look_again(); } brw_dirty(); return 1; }
    if (!(brw_v.chips & bit) && !can(C.cur)) { brw_say(M_WAIT, WHY[C.r.deck >= 0][C.cur]); return 1; }
    brw_v.chips ^= bit;
    brw_chips_news();
    return 1;
}
int brw_chips_back(void)
{
    if (!in_row()) return 0;
    C.cur = -1; brw_dirty();
    return 1;
}
void brw_chips_go(void)
{
    if (brw_chips_back()) return;
    if (has_row()) enter(); else brw_say(M_HINT, "OPEN A SONG LIST FIRST");
}
void brw_chips_rest(void) { C.cur = -1; }

static int other(const struct brw_ref *a, const struct brw_ref *b)
{
    const long d = (long)a->bpm - (long)b->bpm;
    return a->deck != b->deck || a->id != b->id || a->kind != b->kind || a->key != b->key || strcmp(a->genre, b->genre) || d > 60 || d < -60 || !a->bpm != !b->bpm;       /* a slider that hardly moves is no news */
}
/* half a second and more between two looks at the decks. 1 = the words or the songs changed */
int brw_chips_tick(long now)
{
    brw_keys_mark(brw_galaxy() ? 2 : has_row()); brw_keys_sky(brw_sky() ? 1 | brw_sky_tabs() : 0);
    const int dim = look(now);
    if (now - C.last < 500) return dim;
    C.last = now;
    struct brw_ref r;
    brw_mix_ref(&r);
    if (!other(&r, &C.r)) { C.since = 0; return dim; }
    if (!C.since || other(&r, &C.next)) { C.next = r; C.since = now; return dim; }
    if (now - C.since < STILL_MS || (brw_v.chips && now - C.hand < QUIET_MS)) return dim;
    C.r = r; C.since = 0; look_again();
    if (brw_v.chips && brw_v.lvl == L_TRK && brw_order_now()) brw_chips_news();
    return 1;
}
void brw_chips_open(void) { C.cur = -1; C.since = 0; C.last = C.turned = C.hand = xrr_now_ms(); brw_mix_ref(&C.r); look_again(); }      /* the list opens: what plays now */

/* --------------------------------------- the picture -------------------------------------------- */
const brw_chiprow *brw_chips_row(void)
{
    static brw_chiprow R;
    if (!has_row()) return NULL;
    memset(&R, 0, sizeof R);                     /* it is compared as a whole */
    R.cur = in_row() ? C.cur : -1; R.on = brw_v.chips; R.deck = C.r.deck; R.sky = brw_galaxy();
    R.can = usable(); R.none = L.none & ~brw_v.chips;
    snprintf(R.text[0], sizeof R.text[0], "FITS %s", can(0) ? C.r.keyt : "THE KEY");
    if (can(1)) snprintf(R.text[1], sizeof R.text[1], "BPM %d-%d", whole(C.r.bpm) - NEAR_BPM, whole(C.r.bpm) + NEAR_BPM); else snprintf(R.text[1], sizeof R.text[1], "NEAR ITS BPM");
    if (can(2)) brw_font_text(R.text[2], sizeof R.text[2], C.r.genre, strlen(C.r.genre)); else snprintf(R.text[2], sizeof R.text[2], "ITS GENRE");
    snprintf(R.text[3], sizeof R.text[3], "NOT PLAYED");
    if ((R.decks = first() < 0 && brw_mix_head()->deck >= 0) != 0) snprintf(R.text[CHIP_DECK], sizeof R.text[0], "DECK %d", brw_mix_head()->deck + 1);
    return &R;
}

#define GAP 8
void brw_chips_draw(const ui_surface *s, int y, int w, const brw_chiprow *r)
{
    static const char *const SAY[] = { "TRACK MARK: filters", "BACK: all songs", "BACK: songs", "TRACK MARK: map, hold: filters", "HOLD TRACK MARK", "PUSH: next deck" };
    const int h = BRW_CHIPS_H, cy = y + 4, ch = h - 9; int x = UI_PAD, tw[CHIPS + 1], all = 0, in = 16; const int n = CHIPS + (r->decks != 0); const ui_font *f = &UI_M;
    ui_fill(s, 0, y, w, h, UI_BLACK); ui_fill(s, 0, y + h - 1, w, 1, UI_LINE);
    for (int again = 0; again < 3; again++) {        /* with the song map the last words are longer: a name is cut only where they would go */
        if (again == 2) { f = &UI_S; in = 12; }      /* beside the details */
        all = 2 * UI_PAD + ui_text_w(&UI_S, "ONLY");
        if (r->decks) all += ui_text_w(&UI_S, "FOR") + 2 * GAP;
        for (int i = 0; i < n; i++) {
            const int most = again == 2 ? 116 : again && r->sky && i == 2 ? 110 : 150; tw[i] = ui_text_w(f, r->text[i]); if (tw[i] > most) tw[i] = most;
            all += tw[i] + in + GAP;
        }
        if (all + (again || !r->sky || r->decks ? 0 : ui_text_w(&UI_S, SAY[4]) + GAP + GAP / 2) <= w) break;
    }
    if (r->decks) {                              /* the deck, always filled: one of them it is for */
        const int bw = tw[CHIP_DECK] + in;
        x = ui_text(s, x, cy + (ch - UI_S.cap) / 2, &UI_S, "FOR", UI_GREY, UI_BLACK) + GAP;
        ui_block(s, x, cy, bw, ch, UI_WHITE, UI_BLACK); ui_text(s, x + in / 2, cy + (ch - f->cap) / 2, f, r->text[CHIP_DECK], UI_BLACK, UI_WHITE);
        if (r->cur == CHIP_DECK) ui_outline(s, x - 3, cy - 3, bw + 6, ch + 6, 2, UI_SELECT);
        x += bw + 2 * GAP;
    }
    x = ui_text(s, x, cy + (ch - UI_S.cap) / 2, &UI_S, "ONLY", r->on ? UI_WHITE : UI_GREY, UI_BLACK) + GAP;
    for (int i = 0; i < CHIPS && x + 24 < w; i++) {
        const int on = r->on >> i & 1, may = r->can >> i & 1 && !(r->none >> i & 1), me = r->cur == i, bw = x + tw[i] + in > w - 4 ? w - 4 - x : tw[i] + in;
        const uint16_t bg = on ? may ? UI_CYAN : UI_GREY : UI_BLACK, fg = on ? UI_BLACK : may ? UI_WHITE : UI_GREY;
        if (on) ui_block(s, x, cy, bw, ch, bg, UI_BLACK); else ui_ring(s, x, cy, bw, ch, may ? UI_GREY : UI_LINE, UI_BLACK);
        ui_text_fit(s, x + in / 2, cy + (ch - f->cap) / 2, bw - in + 2, f, r->text[i], fg, bg);
        if (me) ui_outline(s, x - 3, cy - 3, bw + 6, ch + 6, 2, UI_SELECT);         /* the knob is on it: filled or not stays to be seen */
        x += bw + GAP;
    }
    int say = r->cur == CHIP_DECK ? 5 : r->cur >= 0 ? 2 : r->on ? 1 : r->sky ? 3 : 0; if (say == 3 && w - UI_PAD - ui_text_w(&UI_S, SAY[3]) < x + GAP / 2) say = 4;
    const char *t = SAY[say]; const int hx = w - UI_PAD - ui_text_w(&UI_S, t);
    if (hx >= x + GAP / 2) ui_text(s, hx, cy + (ch - UI_S.cap) / 2, &UI_S, t, r->cur >= 0 || r->on ? UI_WHITE : UI_GREY, UI_BLACK);
}
