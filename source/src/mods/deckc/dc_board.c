/* dc_board.c -- ExtendRR, deck 3: the three decks as numbers, and the next step in words (dc_board.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../platform/bpm.h"
#include "../keep/keep.h"
#include "../keys/keys.h"
#include "dc_board.h"
#include "../../ask/dc_line.h"
#include "dc_own.h"
#include "dc_sync.h"

static void text(char *o, size_t n, const char *t) { size_t i = 0; for (; t && t[i] && i + 1 < n; i++) o[i] = t[i]; while (i && t[i] && ((unsigned char)t[i] & 0xc0) == 0x80) i--; o[i] = 0; }          /* never half a letter */
void board_clock(struct desk_deck *o, const struct cdjv_deck *k, int up)
{
    const uint32_t left = k->total_ms > k->elapsed_ms ? k->total_ms - k->elapsed_ms : 0; uint32_t ms = up ? k->elapsed_ms : left;
    if (ms > 5999000) ms = 5999000;
    o->tenth = 0; o->red = o->left = o->last = 0;
    if (!k->loaded || !k->total_ms || !(k->have & CDJV_ELAPSED)) { snprintf(o->time, sizeof o->time, "--:--"); return; }
    snprintf(o->time, sizeof o->time, "%02u:%02u", (unsigned)(ms / 60000 % 100), (unsigned)(ms / 1000 % 60)); o->tenth = (char)('0' + ms / 100 % 10);
    o->left = !up; o->last = left < 30000;
    o->red = (uint8_t)(k->playing && o->last && (left / (left < 15000 ? 250 : 500) & 1));          /* as CDJ View's own title */
}
static void song(struct desk_deck *o, const struct cdjv_deck *k)
{
    o->play = (uint8_t)(!k->loaded ? 0 : k->playing ? 2 : 1); o->kept = (int16_t)(k->loaded && xrr_keep_sign ? xrr_keep_sign(o->n - 1) : 0);
    o->flac = (uint8_t)(k->loaded && (k->have & CDJV_FLAC) && k->file_type == RRP_FILE_FLAC);
    const int named = k->have & CDJV_TITLE && k->title && k->title[0];
    text(o->title, sizeof o->title, k->loaded ? named ? k->title : "NO TITLE" : k->loading ? named ? k->title : "LOADING" : "NO SONG");
    if ((k->loaded || k->loading) && k->have & CDJV_ARTIST) text(o->artist, sizeof o->artist, k->artist);
    if (k->loaded && k->have & CDJV_KEY) text(o->key, sizeof o->key, k->key);
    if (k->loaded && k->have & CDJV_BPM && !k->no_bpm) snprintf(o->bpm, sizeof o->bpm, BPM1_F, BPM1(k->bpm_x100));
    if (k->loaded && k->have & CDJV_PITCH) { int p = k->pitch_x100, a = p < 0 ? -p : p; snprintf(o->pitch, sizeof o->pitch, "%c%d.%02d%%", p < 0 ? '-' : '+', a / 100 % 100, a % 100); }
    board_clock(o, k, 0);
}
void board_real(struct desk_deck *o, int d, const struct cdjv_deck *k, int fader, int cue)
{
    const uint8_t e[3] = { k->high, k->mid, k->low }; int mix = (k->have & CDJV_MIX) != 0;
    memset(o, 0, sizeof *o);
    o->n = (uint8_t)(d + 1); o->cue = (uint8_t)cue; song(o, k);
    o->flac = (uint8_t)(o->flac && xrr_cfg_on("cdjview_file", 0));
    o->master = (uint8_t)(k->loaded && k->have & CDJV_MASTER && k->master);
    o->level = (int16_t)(k->loaded && mix ? k->level * 1000 / 256 : 0);
    for (int i = 0; i < 3; i++) { int16_t v = (int16_t)(e[i] < 128 ? e[i] * 500 / 128 : 500 + (e[i] - 128) * 500 / 127); o->eq[i] = (struct desk_ctl){ (uint8_t)mix, 0, mix ? v : 500, mix ? v : 500 }; }
    int16_t f = (int16_t)(fader < 0 ? 0 : fader * 1000 / 256); o->fader = (struct desk_ctl){ (uint8_t)(fader >= 0), 0, f, f };
    o->state = (uint8_t)(!k->loaded ? k->loading ? DS_LOADS : DS_EMPTY : !k->playing ? DS_READY : o->level > 0 || !mix ? DS_AIR : cue == 1 ? DS_PHONES : DS_SILENT);
}
void board_three(struct desk_deck *o, const struct dc *h, const struct dc_in *in, const struct dc_words *w, const struct board_three *t)
{
    const struct cdjv_deck *k = t->k; int there = in->x >= DC_X_LOADS;
    memset(o, 0, sizeof *o);
    o->n = 3; o->way = in->mode == DC_MIX ? 2 : 1; o->hand = h->side >= 0; o->right = in->right; o->at = (uint8_t)(!in->own && in->seat >= 0 ? in->seat + 1 : 0); song(o, k);
    if (there && !k->loaded && k->title && k->title[0]) text(o->title, sizeof o->title, k->title);
    if (in->x == DC_X_LOADS) o->load = (uint8_t)(t->load < 0 ? 0 : t->load / 10);
    o->soon = (uint8_t)(t->starts_in > 99 ? 99 : t->starts_in < 0 ? 0 : t->starts_in);
    o->level = (int16_t)(!w->air || in->x != DC_X_PLAYS ? 0 : in->own ? in->pct * 10 : in->d[in->seat & 1].level * 1000 / 256);
    o->cue = (uint8_t)(there && in->cue);
    o->state = (uint8_t)(!there ? DS_EMPTY : in->x == DC_X_LOADS ? DS_LOADS : in->x != DC_X_PLAYS ? t->cued ? DS_CUED : DS_READY : t->starts_in > 0 ? DS_SOON : w->air ? DS_AIR : w->phones ? DS_PHONES : DS_SILENT);
    o->flac = (uint8_t)(there && xrr_cfg_on("cdjview_file", 0) && o->flac);
    o->one = (uint8_t)(in->one && t->can); o->knob = (uint8_t)(!in->knob ? 0 : in->decks > 3 ? 2 : 1); o->mine = (uint8_t)(t->st && t->st->on);
    /* while the hands are on deck 1 there is no knob for its mids; the two others are MIC EQ's */
    const int8_t gain[3] = { in->high, 0, in->low };
    for (int i = 0; i < 3; i++) {
        int g = gain[i], v = g <= -100 ? 0 : g < 0 ? 0 : 500 + g * 5; struct desk_ctl *c = &o->eq[i];
        if (g < 0 && g > -100) { for (v = 0; v < 500 && v * v * 100 < (100 + g) * 480 * 480; v += 10) { } }             /* dc_eq_gain() the other way round */
        if (v > 1000) v = 1000;
        *c = (struct desk_ctl){ (uint8_t)(i != DESK_MID && t->picks >= 0 && !(o->knob && (i == DESK_HI || o->knob > 1))), 0, (int16_t)v, (int16_t)v };
        int hand = t->knob[i == DESK_HI], bit = i == DESK_HI ? DC_EQ_HIGH : DC_EQ_LOW;
        if (c->there && t->picks & bit && there) { c->pick = hand >= 0 ? 1 : 2; if (hand >= 0) c->real = (int16_t)hand; }
    }
    for (int i = 0; t->st && i < 4; i++) {       /* the left side's: TRIM, HI, MID, LOW */
        const struct lh_ctl *e = &t->st->c[i]; int16_t v = (int16_t)(e->val * 1000.f + .5f); struct desk_ctl *c = i ? &o->eq[i - 1] : &o->trim;
        if (o->mine) *c = (struct desk_ctl){ 1, (uint8_t)(there && lh_waits(t->st, i)), v, (int16_t)(e->hand > 0 ? e->hand * 1000.f + .5f : 0) };
        else if (o->one || i == LH_TRIM || i == LH_MID) *c = (struct desk_ctl){ (uint8_t)t->can, 0, v, v };          /* the side is the real deck's now: ours keeps what it had, and says it */
    }
    /* its fader: FADER 1, or the crossfader, as far as it is from its silent end */
    if (o->one) o->fader = (struct desk_ctl){ 1, (uint8_t)(there && lh_waits(t->st, LH_FADER)), in->fval, in->at };
    else if (o->knob) o->fader = (struct desk_ctl){ 1, (uint8_t)(there && in->own && in->xf == DC_XF_LOCKED), in->fval, in->at };
    else if (in->own) {
        int locked = in->xf != DC_XF_OPEN;
        o->fader = (struct desk_ctl){ (uint8_t)(in->xf != DC_XF_NOT_THRU), (uint8_t)(in->xf == DC_XF_LOCKED), (int16_t)(locked ? 0 : in->pct * 10), (int16_t)(locked ? in->at : in->pct * 10) };
    } else if (in->seat >= 0) { int16_t f = (int16_t)(in->d[in->seat].level * 1000 / 256); o->fader = (struct desk_ctl){ 1, 0, f, f }; }
}
void board_fourth(struct desk_deck *o, const struct xdeck *x, const struct own_vol *v)
{
    const int left = x->total_ms > x->elapsed_ms ? (x->total_ms - x->elapsed_ms) / 1000 : 0, there = x->loads || x->loaded;
    memset(o, 0, sizeof *o);
    o->n = 4; o->knob = 2; o->way = (uint8_t)(v ? 2 : 1); o->play = (uint8_t)(x->playing ? 2 : there != 0);
    o->state = (uint8_t)(x->loads ? DS_LOADS : !x->loaded ? DS_EMPTY : !x->playing ? DS_READY : x->level > 0 ? DS_AIR : DS_SILENT);
    o->level = (int16_t)(x->playing ? x->level * 1000 / 256 : 0); for (int i = 0; i < 3; i++) o->eq[i] = (struct desk_ctl){ 0, 0, 500, 500 };
    if (v) o->fader = (struct desk_ctl){ 1, (uint8_t)(there && own_waits(v)), (int16_t)(v->val * 1000.f + .5f), (int16_t)(v->hand > 0 ? v->hand * 1000.f + .5f : 0) };
    text(o->title, sizeof o->title, there ? x->title : "NO SONG"); text(o->key, sizeof o->key, there ? x->key : "");
    o->kept = (int16_t)(x->loaded && xrr_keep_sign ? xrr_keep_sign(3) : 0);
    o->flac = (uint8_t)(there && x->file_type == RRP_FILE_FLAC && xrr_cfg_on("cdjview_file", 0));
    o->left = there && x->total_ms; o->last = o->left && left < 30;
    if (o->left) snprintf(o->time, sizeof o->time, "%02d:%02d", left / 60 % 100, left % 60); else text(o->time, sizeof o->time, "--:--");
    if (there && x->bpm_x100) snprintf(o->bpm, sizeof o->bpm, BPM1_F, BPM1(x->bpm_x100));
}
void board_keys(struct desk *k)
{
    int n[DESK_MOST], lead = k->d[1].level > k->d[0].level;
    for (int i = 0; i < DESK_MOST; i++) { char t[9]; n[i] = k->d[i].key[0] ? xrr_keys_index(k->d[i].key) : -1; if (n[i] >= 0) { xrr_keys_text(k->d[i].key, t, 8); text(k->d[i].key, 8, t); } }
    for (int i = 0; i < DESK_MOST; i++) {        /* the same, its neighbours, or the other letter */
        int a = n[i], b = n[i == lead ? !lead : lead], s = a < 0 || b < 0 ? 99 : ((a >> 1) - (b >> 1) + 12) % 12;
        k->d[i].fits = (uint8_t)(a >= 0 && b >= 0 && (a == b || s == 0 || ((a & 1) == (b & 1) && (s == 1 || s == 11))));
    }
}

/* ---- what to set back ---- */
static void goal(char o[10], int what, int now, int right)
{
    int p = (now - 500) / 5;
    if (what == DM_CROSS) snprintf(o, 10, right ? "RIGHT" : "LEFT");
    else if (what == DM_TEMPO) { int a = now < 0 ? -now : now; snprintf(o, 10, "%s%d.%d %%", a < 10 ? "" : now < 0 ? "-" : "+", a / 100 % 100, a / 10 % 10); }
    else if (what == DM_FADER) { if (now <= 30) snprintf(o, 10, "DOWN"); else snprintf(o, 10, "%d %%", now >= 985 ? 100 : (now + 5) / 10); }
    else if (now <= 5) snprintf(o, 10, "OFF"); else if (p > -3 && p < 3) snprintf(o, 10, "0"); else snprintf(o, 10, "%+d", p);
}
static void to_edit(struct desk *k)              /* what the room hears first comes first. k->set: as it was a moment ago */
{
    static const uint8_t KNOB[] = { DM_TRIM, DM_HI, DM_MID, DM_LOW }, ORDER[] = { DM_FADER, DM_CROSS, DM_LOW, DM_MID, DM_HI, DM_TRIM, DM_TEMPO };
    const struct desk_moves was = k->set; struct desk_moves *s = &k->set; const int two = k->side == 2, hand = desk_of_side(k, two); const struct desk_deck *d = &k->d[two && k->d[3].n == 4 ? 3 : 2]; const struct desk_ctl *c[7] = { NULL };
    memset(s, 0, sizeof *s); s->deck = (uint8_t)hand;
    if (!k->left || (hand == d->n && d->state == DS_EMPTY)) return;          /* no song: nothing to set yet, the next step is a song */
    if (hand == d->n) {
        for (int i = 0; d->mine && i < 4; i++) c[KNOB[i]] = i ? &d->eq[i - 1] : &d->trim;
        if (d->one || (!d->at && !d->knob)) c[d->one ? DM_FADER : DM_CROSS] = &d->fader;
    } else { for (int i = 0; i < 5; i++) c[i] = &desk_back(k, two)[i]; c[DM_TEMPO] = &k->tempo; }
    for (int i = 0; i < 7; i++) {
        const int w = ORDER[i]; struct desk_move *m = &s->m[s->n];
        if (c[w] && c[w]->pick == 1) {
            m->what = (uint8_t)w; m->up = w == DM_CROSS ? d->right : w == DM_TEMPO ? c[w]->now < c[w]->real : c[w]->now > c[w]->real;          /* where the hand goes: that slider has its plus at the bottom */
             m->stir = k->stir == w + 1; goal(m->to, w, c[w]->now, d->right); s->n++; s->left++;
        } else for (int j = 0; was.deck == hand && j < was.n; j++) if (was.m[j].what == w) { *m = was.m[j]; m->done = 1; m->stir = 0; s->n++; }
    }
    if (!s->left) { s->n = 0; memset(s->m, 0, sizeof s->m); }
}
const char *board_move_name(int what) { static const char *const N[] = { "TRIM", "HI", "MID", "LOW", "FADER", "CROSSFADER", "TEMPO" }; return N[what < 7 ? what : 0]; }
/* the deck in hand has one mark, whichever it is; the other one is dimmed */
int desk_in_hand(const struct desk *k) { return k->decks > 3 && k->side && k->left ? desk_of_side(k, k->side == 2) : k->left > 2 ? k->left : k->act == 2 && k->right ? k->right : k->act; }          /* deck 3 is taken with VINYL whatever DECK 1/2 says; with 4 decks each side has its own, and it is the one touched last */
const struct desk_deck *desk_ours(const struct desk *k) { const int n = desk_in_hand(k); return &k->d[n > 2 ? n - 1 : 2]; }
void board_rest(struct desk *k)
{
    if (!k->decks) k->decks = 3;
    if (!k->right) k->right = 2;
    for (int i = 0; i < k->decks; i++) k->d[i].rest = k->left && i + 1 != (desk_side(i + 1) ? k->right : k->left);          /* its side's buttons work the other one of the two */
    k->d[0].hand = k->left == 1; if (k->decks > 3 && k->left) k->d[1].hand = k->right == 2;
    for (int i = 0; i < 2; i++) if (k->trims[i] >= 0 && k->trims[i] <= 1000 && k->left) k->d[i].trim = (struct desk_ctl){ 1, 0, k->trims[i], k->trims[i] };
    for (int s = 0; s < 2; s++) if (k->left && desk_back(k, s)[0].pick) k->d[s].trim = desk_back(k, s)[0];
    for (int i = 0; i < k->decks; i++) {
        struct desk_deck *d = &k->d[i]; const int rests = k->rest.deck == d->n && d->rest;
        d->chosen = k->left && i + 1 == desk_in_hand(k);
        d->known = k->left != 0;
        d->heard = rests ? k->rest.pct : 0; d->lies = rests && k->rest.lies;
    }
    to_edit(k);
}
void board_back(struct desk *k)
{
    for (int s = 0; s < 2; s++) for (int i = 1; i < 5; i++) if (desk_back(k, s)[i].pick) { struct desk_ctl *c = i == 4 ? &k->d[s].fader : &k->d[s].eq[i - 1]; if (c->there) *c = desk_back(k, s)[i]; }
}

/* ------------------------------ the words ------------------------------ */
void board_say(char *o, unsigned n, const char *c)
{
    static const char *const KEEP[] = { "CROSSFADER", "PLAY", "CUE", "SYNC", "SHIFT", "LOAD", "MIC", "EQ", "LOW", "HI", "MIXING", "LEVEL", "THRU", "VINYL", "FADER", "CURVE", "TAG", "TRACK", "CDJ", "VJ", "USB", "TEMPO", "MASTER", "RELOOP", "EXIT", "TRIM", "MID", "QUANTIZE" };
    static const char *const NAME[] = { "DECK 1/2", "LOOP OUT", "LOOP IN", "HOT CUE" };          /* buttons of two words */
    unsigned i = 0; int first = 1, memory = 0, abc = strstr(c, "HOT CUE") != NULL;           /* and the letters of the hot cues */
    while (*c && i + 1 < n) {
        unsigned l = 0; while (c[l] >= 'A' && c[l] <= 'Z') l++;
        if (!l) { o[i++] = *c++; continue; }
        int keep = abc && l == 1 && *c <= 'H';
        for (unsigned k = 0; k < sizeof NAME / sizeof *NAME; k++) if (!strncmp(c, NAME[k], strlen(NAME[k]))) { keep = 1; if (k) l = (unsigned)strlen(NAME[k]); }
        for (unsigned k = 0; k < sizeof KEEP / sizeof *KEEP; k++) keep |= strlen(KEEP[k]) == l && !strncmp(KEEP[k], c, l);
        if (memory && !strncmp(c, "CUE", 3)) keep = 0;
        memory = l == 6 && !strncmp(c, "MEMORY", 6);          /* a memory cue is no button */
        first |= i > 1 && o[i - 2] == '.' && o[i - 1] == ' ';    /* a new sentence */
        for (unsigned j = 0; j < l && i + 1 < n; j++) o[i++] = (char)(keep || (first && !j) ? c[j] : c[j] + 32);
        first = 0; c += l;
    }
    o[i] = 0;
}
void board_halted(char *o, unsigned n, const char *why, int side, int hand)
{
    char s[72];
    if (strstr(why, " UNLOADED ")) { board_say(o, n, why); return; }
    if (side >= 0) snprintf(s, sizeof s, "%.45s. PLAY %d restarts it", why, side + 1); else snprintf(s, sizeof s, "%.40s. %s, then PLAY", why, hand ? "DECK 1/2" : "VINYL");
    board_say(o, n, s);
}
static const char *side(int s) { return s ? "right" : "left"; }
/* One line, one thing, and only what helps at this moment: an answer to the key that was just pressed, then what is wrong, then the one step that is
 * still missing. A step that the DJ has done once since power-on is not explained again (in->known), and what a deck shows itself (its time, ON AIR,
 * SYNC, the loop's length) is not said a second time. So most of the time the line is empty. The hints are confusing */
int board_next(char *o, unsigned n, const struct dc *h, const struct dc_in *in, const struct dc_more *m, const struct dc_words *w)
{
    char t[96], own[96];
    const int mine = h->side >= 0, done = in->known;
    const char *hand = "VINYL";                  /* the key that brings a side's buttons to its extra deck. DECK 1/2 does it too, one deck after the other */
    const char *vol = in->knob ? in->n ? "MIC EQ LOW" : "MIC EQ HI" : in->one ? in->n ? "FADER 2" : "FADER 1" : "CROSSFADER";
#define SAY(...) return snprintf(t, sizeof t, __VA_ARGS__), snprintf(o, n, "%s", dc_words_of(in->n, t, own, sizeof own)), 0          /* written for deck 3. No number of a deck comes in here; w->say has its own words already */
    if (w->warn || (h->why && in->ms - h->why_at < DC_WHY_MS) || in->give) { board_say(o, n, w->say); return w->warn; }          /* an answer to a key, or what is wrong */
    if (in->x < DC_X_LOADS) SAY("SHIFT + LOAD 1: song to Deck 3");
    if (in->x == DC_X_LOADS) SAY("%s", "");
    if (in->x == DC_X_STANDS && mine && in->own && in->pct > 0) { snprintf(o, n, "%s is up: the room will hear PLAY", vol); return 1; }
    if (in->x == DC_X_STANDS && done & DC_KN_PLAY) SAY("%s", "");
    if (in->x == DC_X_STANDS && !mine) SAY("%s: left side to Deck 3", hand);
    if (in->x == DC_X_STANDS) SAY("PLAY 1: start Deck 3");
    if (m->starts_in > 0) SAY("Starts on the next bar");
    if (w->strong && m->listens && in->pct <= 0 && (!in->cue || m->mixing_at_master || m->level_zero)) { board_say(o, n, w->say); return 0; }
    if (m->time == DC_T_AHEAD || m->time == DC_T_BEHIND || m->time == DC_T_TEMPO) {      /* only after a hand on the wheel or the slider: by itself it stays in time */
        const char *is = m->time == DC_T_TEMPO ? "at another tempo" : m->time == DC_T_AHEAD ? "early" : "late";
        if (!mine) SAY("Deck 3 is %s", is);
        SAY(in->sy_player && in->sync != DC_SY_OFF ? "Deck 3 is %s. SYNC off and on" : "Deck 3 is %s. Tap SYNC", is);
    }
    if (in->loop_in) SAY("LOOP OUT: set the end");
    if (in->loop == 2 && !h->pads.n) SAY("RELOOP/EXIT: end the loop");
    if (in->mode != DC_MIX) SAY("%s", done & DC_KN_ROOM ? "" : "Headphones only for now");
    if (!in->own) { board_say(o, n, w->say); return 0; }        /* on the fader of an empty deck */
    if (in->pct > 0) SAY("%s", "");
    if (!in->one && !in->knob && in->xf == DC_XF_NOT_THRU) SAY("CROSSFADER CURVE (front) to THRU");
    if (in->knob && in->mic) SAY("MIC is on: it has the knobs of Deck 3");
    if (done & DC_KN_ROOM) SAY("%s", "");
    if (in->knob) SAY(in->xf == DC_XF_LOCKED ? "MIC EQ HI all the way left, then up" : "MIC EQ HI up: the room hears Deck 3");
    if (in->one && !mine) SAY("%s, then FADER 1 up", hand);
    if (in->one) SAY(in->xf == DC_XF_LOCKED ? "FADER 1 all the way down, then up" : "FADER 1 up: the room hears Deck 3");
    if (in->xf == DC_XF_LOCKED) SAY("CROSSFADER all the way %s, then %s", side(in->right), side(!in->right));
    SAY("CROSSFADER %s: the room hears Deck 3", side(!in->right));
#undef SAY
}
