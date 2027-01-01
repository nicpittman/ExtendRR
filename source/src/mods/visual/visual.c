/* visual.c -- ExtendRR: the visualiser, the module around the pictures of visual_draw.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * VJ View. view = vj view switches it on (cdjview_which.c, which also knows the older visualiser = <picture>). Followed live:
 *   vj_picture = aurora (default) / auto / any other name of visual_draw.c's list, kept while it is off;
 *   clip: a film from the stick, if there is one (mods/clip).
 * The knob turns through the pictures while they show, auto included; PARTY comes right after LASERS, and LIZARD after AURORA once vj_lizard is on. INFO opens a small
 * panel with the settings on the picture (cdjview_quick.c). SHIFT + BACK leaves, as for CDJ View, and SHIFT +
 * BROWSE goes to the player's own screen and back (cdjview.c); a line along the top says so for the first seconds.
 *   vj_tracks  = on (default) / off: both waveforms, time left and BPM along the bottom.
 *   vj_decks   = off (default) / on: both decks under the picture, to mix by. The menu has the two as one row: FULL, MINI, OFF.
 *   vj_lizard  = off (default) / on: LIZARD is one of the pictures. Switched on in Fun.
 *   vj_sense   = low / normal (default) / high / max: how strongly the music moves every picture (visual_music.c).
 *   vj_pads    = playing (default) / deck1 / deck2 / off: whose pads are effects while the picture is on the screen.
 *
 * The whole screen moves with what the decks play, in place of the PLAY screen. It is a guest on
 * CDJ View's thread (cdjview.h), the only one that may own the whole screen, and takes that view's data about
 * the decks. So the same rules hold: a browse list, another screen, the player's menu, a warning
 * over the whole screen puts it away at once, and it is back when that is gone. An error of one deck is said on a red
 * band along the top. The MODS menu and the readouts appear over it. While it is on, CDJ View waits; while it is off, it has no memory and does nothing.
 * It reads, and draws on the second screen plane: nothing here touches the sound or a deck.
 *
 *   vj_favorites = eight names: what SHIFT + pad picks (visual_pace.h, which also says how it slows down when time is short).
 *
 * VJ View: the picture follows the mixer. A deck whose faders are down leaves it, and what the EQ takes out of the
 * sound goes out of the picture too (cdjfeed.c reads both). Pads, held: 1 mirror, 2 colours, 3 freeze, 4 burst. SHIFT +
 * a pad picks a picture: deck 1 has the first four, deck 2 the others; held, that pad takes the picture from before. `playing`: the hot cue pads of a deck that plays are
 * effects; those of a deck that stands still cue the next song, and loops, beat jumps and stems stay on their pads.
 * Whose a press is, is decided when it goes down: only on a view that shows is it ours, and then neither the player nor
 * another module sees it, so no hot cue is played, set or deleted.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ask/menu.h"
#include "../cdjview/cdjview.h"
#include "../cdjview/cdjview_draw.h"
#include "../../ask/visual_draw.h"
#include "../clip/clip.h"
#include "visual_pace.h"
#include "../automix/automix_keys.h"
#include "../deckc/dc_vj.h"
#include "../../ask/busy.h"
#include "../../platform/panel.h"
#include "../../platform/display.h"
#include "../decks/decks.h"
#include "../beatx/beatx.h"

_Static_assert(VIS_W == CDJV_W && VIS_H == CDJV_H, "both fill the screen");
_Static_assert(VIS_RING - VIS_AURORA == 7, "the eight pads start with the first eight pictures; the others by the knob and the menu, or put on a pad");
_Static_assert(sizeof(struct vis_beat) == sizeof(struct cdjv_beat) && offsetof(struct vis_beat, ms) == offsetof(struct cdjv_beat, ms), "the beats are handed on as they are");

XRR_MAY_LACK(xrr_samples_pads);             /* samples/samples.h: this deck's pads are samples now */
XRR_MAY_LACK(xrr_groove_pads);              /* groove/groove.h: the same for the groovebox */
XRR_MAY_LACK(xrr_cdjview_quick_open);        /* the panel of quick settings (cdjview_quick.c) is on the picture */
XRR_MAY_LACK(xrr_automix_knob);          /* automix/automix_keys.h: while its window offers a choice, too */

/* films from the stick (mods/clip): one more picture, after the last one, if there is one */
#pragma weak xrr_clip_count
#pragma weak xrr_clip_picture
#pragma weak xrr_clip_drawn
#pragma weak xrr_clip_quiet
static int clips(void) { return xrr_clip_count && xrr_clip_count() > 0; }

#if __has_include("../deckc/deckc.h")
#include "../deckc/deckc.h"
#pragma weak xrr_deckc_now
static int deck3(void) { struct xrr_deckc_now o = { 0 }; if (xrr_deckc_now) xrr_deckc_now(&o); return o.state == XRR_DC_COMES || o.state == XRR_DC_STARTS || o.state == XRR_DC_PLAYS; }
#else
static int deck3(void) { return 0; }
#endif

static struct vis_canvas *g_c;                  /* 3 MB, only while it is on */
static struct cdjv_canvas *g_dk;                /* the decks under the picture (vj_decks), 1.1 MB, only while they are there */
static uint32_t g_dk_rows;                      /* cdjview.h, rows(): what changed on them */
static int g_decks = 2;                         /* how many the last picture was made of */
static long g_dj_since;
static struct vis_pace g_pace; static int g_new;         /* the last call made a new picture. Both CDJ View's thread */
static volatile int g_scene;                    /* VIS_AUTO .. */
enum { PADS_OFF, PADS_DECK1, PADS_DECK2, PADS_PLAYING };
static volatile int g_sense = 256;              /* vj_sense, x 256 */
static volatile int g_lizard;                   /* vj_lizard: the knob finds that picture too */
static volatile int g_strip = 1, g_pads = PADS_PLAYING, g_play[2];      /* vj_tracks; vj_pads; which decks play, from the last picture */
static volatile unsigned g_fx, g_tap;           /* VIS_FX_ bits: pads held now, and pressed since the last picture */
static volatile int g_picked;                   /* the knob or SHIFT + pad chose g_scene: the setting follows */
static uint8_t g_fav[VIS_FAVS] = { 1, 2, 3, 4, 5, 6, 7, 8 };      /* the first eight, AURORA to RING */
static volatile int g_shown;                    /* the picture on the screen, also while AUTO chooses */
static volatile int g_fav_held = -1, g_fav_was, g_fav_back, g_fav_new;      /* the pad that is down with SHIFT; the picture and the choice from before; a pad took one: the setting follows */
static volatile long g_fav_since;


/* ---- on CDJ View's thread ---- */
static uint16_t *vis_open(void) { g_c = calloc(1, sizeof *g_c); g_pace.last = 0; return g_c ? g_c->px : NULL; }      /* the first one is never left out */
static int vis_step(void) { return g_dk || !g_pace.down ? 0 : g_pace.ms > 100 ? 100 : g_pace.ms; }      /* fewer pictures: fewer looks, too, and even ones. The decks under it go on with all of theirs */
static uint32_t vis_rows(void) { return g_new ? ~0u : g_dk_rows; }     /* parts of a picture hardly ever stand still here: all of it, or what moved on the decks under it */
static void vis_close(void) { if (clips()) xrr_clip_quiet(); rrp_fb1_far_end(); free(g_c); g_c = NULL; free(g_dk); g_dk = NULL; }
static const char *vis_fell(void) { rrp_fb1_far_end(); g_c = NULL; g_dk = NULL; g_play[0] = g_play[1] = 0; g_fx = 0; return "VJ VIEW"; }
/* What CDJ View's thread knows of a deck, as these pictures take it */
static void deck_take(const struct cdjv_deck *k, struct vis_deck *o, struct vis_cue *cue)
{
    static const struct { uint32_t theirs, ours; } BIT[] = {
        { CDJV_PLAY, VIS_PLAY }, { CDJV_POS, VIS_POS }, { CDJV_WAVE, VIS_WAVE }, { CDJV_GRID, VIS_GRID },
        { CDJV_BPM, VIS_BPM }, { CDJV_TITLE, VIS_TITLE }, { CDJV_ARTIST, VIS_ARTIST }, { CDJV_KEY, VIS_KEY },
        { CDJV_MIX, VIS_LEVEL | VIS_EQ }, { CDJV_PITCH, VIS_PITCH },
    };
    for (unsigned i = 0; i < sizeof BIT / sizeof *BIT; i++) if (k->have & BIT[i].theirs) o->have |= BIT[i].ours;
    o->load_gen = k->load_gen; o->playing = k->playing; o->pos_smp = k->pos_smp; o->bpm_x100 = k->bpm_x100;
    o->file_type = k->file_type; o->flac = (uint8_t)(k->loaded && (k->have & CDJV_FLAC) && k->file_type == RRP_FILE_FLAC);
    o->level = k->level; o->low = k->low; o->mid = k->mid; o->high = k->high; o->pitch_x100 = k->pitch_x100;
    if (k->have & CDJV_ELAPSED && k->have & CDJV_TOTAL && k->total_ms >= k->elapsed_ms) { o->left_ms = k->total_ms - k->elapsed_ms; o->have |= VIS_LEFT; }
    if (k->loading) o->have |= VIS_LOADS;
    if (k->have & CDJV_SYNC && k->sync) o->have |= VIS_SYNC;
    if (k->have & CDJV_MASTER && k->master) o->have |= VIS_MASTER;
    if (k->have & CDJV_LOOP && k->loop_active && k->have & CDJV_LOOP_PTS) {
        unsigned b = k->have & CDJV_LOOP_BEATS ? k->loop_beats_x32 : 0;
        o->loop_in = k->loop_in_smp; o->loop_out = k->loop_out_smp; o->have |= VIS_LOOP;
        snprintf(o->loop_name, sizeof o->loop_name, b >= 32 ? "LOOP %u" : b ? "LOOP 1/%u" : "LOOP", b >= 32 ? b / 32 % 1000 : b ? 32 / b : 0);
    }
    memcpy(o->key, k->key, sizeof o->key);
    o->title = k->title; o->artist = k->artist;
    o->alarm = k->have & CDJV_MSG && k->msg_bad && !(xrr_warn_tells && xrr_warn_tells(2, 0)) ? k->msg : NULL;
    o->bands = k->bands; o->band_count = k->band_count;
    o->beats = (const struct vis_beat *)(const void *)k->beats; o->nbeats = k->nbeats;
    if (!(k->have & CDJV_GRID) && k->ours.beat > 0) { o->own_first = k->ours.first; o->own_beat = k->ours.beat; o->own_end = k->ours.end; o->own_one = k->ours.one; o->own_sure = k->ours.sure; }
    o->cues = cue; o->have |= VIS_CUES;
    for (uint32_t i = 0; k->cues && i < k->ncues && o->ncues < VIS_MAX_CUES; i++) {
        static const uint32_t KIND[] = { CDJV_HOT, CDJV_CUE, CDJV_MEM }; static const uint8_t INK[][3] = { { 40, 226, 60 }, { 255, 160, 0 }, { 255, 60, 60 } };
        const struct cdjv_cue *u = &k->cues[i];
        if (u->kind > CDJV_CUE_MEMORY || !(k->have & KIND[u->kind])) continue;
        struct vis_cue *q = &cue[o->ncues++]; q->smp = u->smp; q->hot = u->kind == CDJV_CUE_HOT;
        memcpy(q->rgb, q->hot && k->have & CDJV_HOT_COLOR && (u->rgb[0] | u->rgb[1] | u->rgb[2]) ? u->rgb : INK[u->kind], 3);
    }
    if (k->plan[0] && o->ncues < VIS_MAX_CUES) cue[o->ncues++] = (struct vis_cue){ k->plan_smp, { 255, 255, 255 }, VIS_CUE_PLAN };       /* cdjview_plan.c */
}
/* Decks 1 and 2. Demo mode, the clips and the films ask too */
void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue cue[2][VIS_MAX_CUES])
{
    memset(v, 0, sizeof *v);
    for (int d = 0; d < 2; d++) deck_take(&s->deck[d], &v->deck[d], cue[d]);
}
/* ../deckc/dc_scene.c: the decks after deck 2 for the picture and its strip, and all of them under it, as in CDJ View. 0 and -1 = deck 3 is off */
XRR_MAY_LACK(xrr_deck3_vj);
XRR_MAY_LACK(xrr_deck3_vj_done);
XRR_MAY_LACK(xrr_deck3_draw);
static void pick(int scene);
XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_mark_alone); XRR_MAY_LACK(xrr_panel_any);       /* ../../platform/panel.h */
/* DJing in VJ View: CDJ View's own decks, low (CDJV_DJ), in the lower half; the picture's middle stands above them. One push of the
 * knob puts them there and takes them away. While they are there the hands are the DJ's: the knob zooms, INFO is the songs, and every pad is the player's */
#define DJ_HINT_MS 4000
static int decks_there(long now)               /* 1 = they are; *changed: since this picture */
{
    int want = xrr_cdjview_dj();
    if (want == (g_dk != NULL)) return want;
    if (!want) { free(g_dk); g_dk = NULL; g_dj_since = 0; g_fx = 0; xrr_log("VJ_DECKS off"); return 0; }
    if (!(g_dk = calloc(1, sizeof *g_dk))) { xrr_cfg_set("vj_decks", "off"); xrr_say("NO MEMORY"); return 0; }
    g_dj_since = now | 1; g_fx = 0; g_tap = 0; xrr_log("VJ_DECKS on");
    return 1;
}
static void decks_draw(const struct cdjv_state *s)
{
    static struct cdjv_state k; k = *s; k.layout = CDJV_DJ; k.quick.n = 0;         /* that line is a box on the picture */
    int n = xrr_deck3_draw ? xrr_deck3_draw(&k, g_dk) : -1, top = n < 0 || g_decks < 3 ? CDJV_DJ_Y : CDJV_DJ_TOP(g_decks); g_dk_rows = 0;
    if (n < 0) n = cdjv_draw(&k, g_dk);
    for (int i = 0; i < n; i++) for (int y = g_dk->rect[i].y / 15; y <= (g_dk->rect[i].y + g_dk->rect[i].h - 1) / 15; y++) g_dk_rows |= 1u << y;
    if (g_new) g_dk_rows = ~0u << top / 15;                     /* the picture is there anew, with nothing in the lower half */
    for (int y = top / 15; y < CDJV_H / 15; y++) if (g_dk_rows >> y & 1) memcpy(g_c->px + y * 15 * CDJV_W, g_dk->px + y * 15 * CDJV_W, 15 * CDJV_W * 2);
}
_Static_assert(CDJV_DJ_Y == 240 && CDJV_H == 32 * 15 && CDJV_DJ_TOP(3) == 210 && CDJV_DJ_TOP(VIS_DECKS) % 2 == 0 && VIS_H - CDJV_DJ_TOP(VIS_DECKS) <= 400, "the screen has 32 parts of 15 rows; vis_state.under takes no more");
XRR_MAY_LACK(xrr_vj_four_playing);
XRR_MAY_LACK(xrr_xd_in_use); XRR_MAY_LACK(xrr_xd_short);              /* ../decks/decks.h */
static void vis_picture(const struct cdjv_state *s, long now)
{
    static int four; int no = xrr_vj_four_playing && xrr_vj_four_playing();
    if (no) { g_new = !four; four = 1; if (g_new) vis_says(g_c->px, VIS_FOUR_BIG, VIS_FOUR_SMALL); return; }
    int resumed = four;
    four = 0;
    static struct vis_state v; static struct vis_cue cue[VIS_DECKS][VIS_MAX_CUES]; static struct vis_still still; int n = __atomic_load_n(&g_fav_held, __ATOMIC_ACQUIRE), plays[2], three = deck3(); uint32_t pos[2];
    int was = g_dk != NULL, dj = decks_there(now);
    if (n >= 0 && now - g_fav_since >= VIS_FAV_HOLD && __atomic_compare_exchange_n(&g_fav_held, &n, -1, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED) && g_fav_was > VIS_AUTO && g_fav_was < VIS_SCENES) {
        char t[16]; __atomic_store_n(&g_fav[n], (uint8_t)g_fav_was, __ATOMIC_RELAXED); __atomic_store_n(&g_fav_new, 1, __ATOMIC_RELEASE); pick(g_fav_back); snprintf(t, sizeof t, "PAD %d SET", n + 1); xrr_say(t);
    }
    for (int d = 0; d < 2; d++) { plays[d] = g_play[d] = s->deck[d].have & CDJV_PLAY && s->deck[d].playing; pos[d] = s->deck[d].pos_smp; }
    int calm = vis_stands(&still, plays, pos, now) && !g_fx && !g_tap;
    int full = 50; xrr_cdjview_asks(&full);
    g_new = resumed || vis_pace_due(&g_pace, now, full, calm ? 100 : 0) || dj != was || (xrr_cdjview_quick_open && xrr_cdjview_quick_open());
    if (!g_new) { if (dj) decks_draw(s); return; }        /* left out, before a tap is taken. That line is drawn onto the picture: it needs a new one */
    xrr_visual_take(s, &v, cue);
    v.now_ms = (uint32_t)now; v.seed = (uint32_t)now; v.scene = (uint8_t)g_scene; v.strip = (uint8_t)g_strip; v.fx = (uint8_t)(g_fx | __atomic_exchange_n(&g_tap, 0, __ATOMIC_RELAXED));      /* the seed counts for the first picture only */
    v.sense = (uint16_t)g_sense;
    /* Beatmatching: what it takes from the player's screen goes from the strip too. Its own line is over the foot of the picture */
    for (int d = 0; d < 2; d++) { if (s->deck[d].hide & 2) v.strip = 0; if (s->deck[d].hide) { v.deck[d].have &= ~(uint32_t)VIS_BPM; v.no_text = 1; } }
    v.shout = 0;                                 /* the sound of SHIFT + INFO changes no picture */
    int learns = xrr_practice_on && xrr_practice_on();
    const struct cdjv_deck *extra[VIS_DECKS - 2]; int line = 0, more = xrr_deck3_vj ? xrr_deck3_vj(s, extra, VIS_DECKS - 2, &line) : 0;         /* the picture hears those too */
    for (int i = 0; i < more; i++) deck_take(extra[i], &v.deck[2 + i], cue[2 + i]);
    g_decks = v.decks = (uint8_t)(2 + more);
    if (learns || dj || !v.strip) line = 0;
    v.foot = (uint8_t)(learns ? 22 : line);
    long left = learns ? 0 : xrr_cdjview_hint(now);      /* the keys are Beatmatching's then, and its line says so */
    int mark = xrr_mark_alone && xrr_mark_alone() && !(xrr_panel_any && xrr_panel_any() >= 0);       /* else TRACK MARK is somebody else's now; PUSH does the same, always */
    v.hint = (uint8_t)(left <= 0 ? 0 : left < 512 ? left / 2 : 255); v.hint_text = mark ? "TURN: picture   TRACK MARK: tracks   INFO: settings   SHIFT + BACK: out" : NULL;
    if (dj) {                                    /* title, time, tempo and what the player says are on the decks */
        long since = now - g_dj_since; if (!learns && since < DJ_HINT_MS && DJ_HINT_MS - since > left) left = DJ_HINT_MS - since;
        v.under = VIS_H - (more ? CDJV_DJ_TOP(g_decks) : CDJV_DJ_Y); v.strip = 0; v.no_text = 1; v.foot = 0; v.deck[0].alarm = v.deck[1].alarm = NULL;
        v.hint = (uint8_t)(left <= 0 ? 0 : left < 512 ? left / 2 : 255); v.hint_text = mark ? "TURN: zoom   TRACK MARK: small tracks   INFO: songs   SHIFT + BACK: out" : "TURN: zoom   PUSH: small tracks   INFO: songs   SHIFT + BACK: out";
    }
    if (clips()) { if (v.scene == VIS_CLIP) v.clip = xrr_clip_picture(s, now, &v.clip_says); else xrr_clip_quiet(); }
    v.tight = g_pace.down > 0 || three;
    v.rate = (uint8_t)(g_pace.ms > xrr_cdjview_asks(NULL) + 5 ? (1000 + g_pace.ms / 2) / g_pace.ms : 0);
    const int may = !s->quick.n && !(xrr_xd_in_use && xrr_xd_in_use() && (!xrr_xd_short || xrr_xd_short()));      /* the core that makes the sound is short: the chip rests */
    g_c->far = rrp_fb1_far(g_c->px, may);
    g_shown = vis_draw(&v, g_c);
    if (g_c->far_to) rrp_fb1_far_drew(g_c->far_from, g_c->far_to);
    g_c->far = NULL;
    if (v.scene == VIS_CLIP && clips()) xrr_clip_drawn();
    if (more) xrr_deck3_vj_done(v.strip ? g_c->px : NULL, line);
    if (dj) decks_draw(s);
    if (vis_pace_took(&g_pace, xrr_now_ms() - now, now, full)) xrr_log("VJ_PACE %d pictures a second (%s, busy %d %%)", 1000 / vis_pace_step(full, g_pace.down), vis_scene_name(g_c->scene), (int)(g_pace.busy * 100));
}
static const struct cdjv_guest GUEST = { "visualiser", vis_open, vis_picture, vis_close, vis_fell, vis_rows, vis_step };

/* ---- the knob and the pads, key thread ---- */
static void pick(int scene)
{
    char name[9];
    g_scene = scene; g_picked = 1;
    snprintf(name, sizeof name, "%s", vis_scene_title(g_scene));
    for (char *c = name; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
    xrr_say(name);
}
static int allowed(int scene) { return scene != VIS_LIZARD || xrr_cfg_on("vj_lizard", 0); }
static int beside(int scene, int by)            /* the knob's order, as in the menu: these, then the others, the film last */
{
    static const uint8_t FIRST[] = { VIS_AUTO, VIS_AURORA, VIS_LIZARD, VIS_LASERS, VIS_PARTY }; const int first = sizeof FIRST;
    int n = VIS_SCENES + clips(), at = scene == VIS_CLIP ? VIS_SCENES : scene + first - VIS_PULSAR;
    for (int i = 0; i < first; i++) if (FIRST[i] == scene) at = i;
    at = (at + by + n) % n;
    return at == VIS_SCENES ? VIS_CLIP : at < first ? FIRST[at] : at - first + VIS_PULSAR;
}
static int hot_cue_pads(int d)                  /* not known: 0, the press is the player's */
{
    uint32_t pl, inn, mode; int stems = 0, bypass; unsigned muted;
    if (rrp_deck_innards(d, &pl, &inn) || rrp_peek_word(inn + PI_PADMODE, &mode) || mode > 1) return 0;
    sct_state(d, &stems, &muted, &bypass);
    return !stems;
}
XRR_MAY_LACK(xrr_fxpage_decks);        /* ../beatx: the FX page is open and the picture rests */
static int pad_is_ours(int d, int shifted)
{
    if ((xrr_fxpage_decks && xrr_fxpage_decks()) || g_pads == PADS_OFF || xrr_cdjview_dj() || !xrr_cdjview_shows(&GUEST) || (xrr_samples_pads && xrr_samples_pads(d)) || (xrr_groove_pads && xrr_groove_pads(d))) return 0;
    return shifted || (g_pads == PADS_PLAYING ? g_play[d] && hot_cue_pads(d) : g_pads == d + 1);
}
static int view_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own[2][4];
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    if (id == RRP_KEY_KNOB && op == RRP_OP_TURN) {              /* the player's zoom is under the picture: nobody sees it */
        if (shift[1] || shift[2] || xrr_cdjview_dj() || !xrr_cdjview_shows(&GUEST) || xrr_page_open() || xrr_knob_taken() || (xrr_automix_knob && xrr_automix_knob(1)) || (xrr_cdjview_quick_open && xrr_cdjview_quick_open())) return 0;       /* the settings are open: TURN changes theirs */
        const int by = *(const int32_t *)(b + 12) > 0 ? 1 : -1; int to = beside(g_scene, by);
        pick(g_lizard || to != VIS_LIZARD ? to : beside(to, by));
        return 1;
    }
    if (id < RRP_KEY_PAD1 || id > RRP_KEY_PAD4 || ch < 1 || ch > 2) return 0;
    unsigned n = id - RRP_KEY_PAD1;
    int shifted = shift[1] || shift[2];
    if (!rrp_press(&own[ch - 1][n], op, op == RRP_OP_DOWN && pad_is_ours((int)ch - 1, shifted))) return 0;
    if (op == RRP_OP_UP || op == RRP_OP_CANCEL) { __atomic_fetch_and(&g_fx, ~(1u << n), __ATOMIC_RELAXED); g_fav_held = -1; }
    else if (op == RRP_OP_DOWN && shifted) { g_fav_was = g_shown; g_fav_back = g_scene; g_fav_since = xrr_now_ms(); __atomic_store_n(&g_fav_held, (int)(4 * (ch - 1) + n), __ATOMIC_RELEASE); pick(__atomic_load_n(&g_fav[4 * (ch - 1) + n], __ATOMIC_RELAXED)); }
    else if (op == RRP_OP_DOWN) { __atomic_fetch_or(&g_fx, 1u << n, __ATOMIC_RELAXED); __atomic_fetch_or(&g_tap, 1u << n, __ATOMIC_RELAXED); }
    return 1;
}

/* ---- the settings, poll thread ---- */
static int picture(void)
{
    char v[24];
    if (!xrr_cfg("vj_picture", v, sizeof v)) return VIS_AURORA;
    for (int i = VIS_AUTO; i < VIS_SCENES; i++) if (!strcmp(v, vis_scene_name(i)) && allowed(i)) return i;
    if (clips() && !strcmp(v, vis_scene_name(VIS_CLIP))) return VIS_CLIP;
    if (!strcmp(v, "skyline")) { xrr_cfg_set("vj_picture", vis_scene_name(VIS_PULSAR)); return VIS_PULSAR; }        /* until test9 it was there in its place */
    if (!strcmp(v, "fractal")) { xrr_cfg_set("vj_picture", vis_scene_name(VIS_JULIA)); return VIS_JULIA; }         /* as the menu writes it */
    xrr_cfg_set("vj_picture", vis_scene_name(VIS_AURORA));      /* a word or a picture of another version: the menu says what shows */
    return VIS_AURORA;
}
static void favs(void)
{
    static char last[96]; char v[96] = ""; uint8_t f[VIS_FAVS]; int took = __atomic_exchange_n(&g_fav_new, 0, __ATOMIC_ACQ_REL);
    for (int i = 0; i < VIS_FAVS; i++) f[i] = took ? __atomic_load_n(&g_fav[i], __ATOMIC_RELAXED) : (uint8_t)(VIS_AURORA + i);
    if (took) { vis_favs_text(f, v); xrr_cfg_set("vj_favorites", v); }
    else {
        xrr_cfg("vj_favorites", v, sizeof v); if (!strcmp(v, last)) return;
        vis_favs_read(v, f); for (int i = 0; i < VIS_FAVS; i++) __atomic_store_n(&g_fav[i], f[i], __ATOMIC_RELAXED);      /* no line: the first eight */
    }
    snprintf(last, sizeof last, "%s", v);
}
static void options(void)
{
    favs();
    char v[16];
    int strip = xrr_cfg_on("vj_tracks", 1), pads = !xrr_cfg("vj_pads", v, sizeof v) || !strcmp(v, "playing") ? PADS_PLAYING : !strcmp(v, "deck1") ? PADS_DECK1 : !strcmp(v, "deck2") ? PADS_DECK2 : PADS_OFF;
    static const struct { const char *w; int by; } SENSE[] = { { "low", 128 }, { "normal", 256 }, { "high", 400 }, { "max", 640 } };
    int sense = 256;
    if (xrr_cfg("vj_sense", v, sizeof v)) for (unsigned i = 0; i < sizeof SENSE / sizeof *SENSE; i++) if (!strcmp(v, SENSE[i].w)) sense = SENSE[i].by;
    static const char *const WHOSE[] = { "off", "deck 1", "deck 2", "the deck that plays" };
    if (pads != g_pads) xrr_log("VISUALISER pads: %s", WHOSE[pads]);
    g_lizard = allowed(VIS_LIZARD); g_strip = strip; g_pads = pads; g_sense = sense;
}
static void follow(void)
{
    static int said = -1;                       /* the picture the log named last, -1 = off */
    if (g_picked) { g_picked = 0; xrr_cfg_set("vj_picture", vis_scene_name(g_scene)); }
    options();
    int want = picture();
    if (!g_picked) g_scene = want;
    if (!xrr_cdjview_guest_on()) want = -1;
    if (want >= 0 && said < 0 && (xrr_onkey_install() || xrr_onkey_claim(view_key))) xrr_log("VISUALISER knob and pads not connected");
    if (want != said) xrr_log("VISUALISER %s", want >= 0 ? vis_scene_name(want) : "off");
    said = want;
}
static int visual_init(void)
{
    int rc = xrr_cdjview_guest(&GUEST);
    follow();
    return rc;
}
static void visual_poll(void) { follow(); }

const xrr_module xrr_mod_visualiser = { "visualiser", 0, visual_init, visual_poll, 1 };
