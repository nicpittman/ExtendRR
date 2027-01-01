/* cdjview_phase.c -- ExtendRR: CDJ View, the beat grid and the phase meter.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The meter is a CDJ's: two rows of four beats, the other deck's above, this deck's below. In each the beat that plays is
 * lit, amber for the tempo master. The lower one stands as far beside the upper one as the beats are apart, right = this
 * deck is ahead; a whole beat apart is a whole cell. In time = one exactly under the other. With CDJV_X_STEP nothing slides: each row
 * lights its own beat, block by block, and out of time one row steps before the other.
 * VERTICAL has it upright between the two waveforms (meter_upright), deck 1's column at the left, and it moves as they do: down. So
 * ahead is lower there, as with the red lines beside it.
 * A stopped deck's beat is dark, and nothing is compared with it. Without a grid or a position the row has no beat.
 *
 * With three decks or four (meters_*) there is a row for each, 1 2 3 4 from the top, all beside the tempo master, or the first that plays: amber the
 * master, white the deck in hand, the others grey. A deck that plays out of time is red: from a step away its colour is seen, not a few columns.
 *
 * What the player has to say about the deck (E-8302, say) takes the row while it is up; a low meter has no room
 * for words (STACKED: the title's line says it).
 */
#include "cdjview_int.h"

#define EDGE_BEATS 4                       /* the grid is continued this far past its ends, not further */

/* where smp is in the deck's grid: beat index and fraction (q16), and the beat of the bar. 0 = no grid, or too far outside it */
int grid_at(const struct cdjv_deck *k, uint32_t smp, int64_t *beat_q16, uint8_t *in_bar)
{
    *in_bar = 0;
    if (!(k->have & CDJV_GRID) || !k->beats || k->nbeats < 2) return 0;
    uint32_t lo = 0, hi = k->nbeats - 1;
    int64_t pos = (int64_t)smp * 10;                     /* 1/441 ms: 44.1 kHz samples and ms are both whole */
    while (lo < hi) {                                           /* the last beat at or before pos, or the first */
        uint32_t mid = lo + (hi - lo + 1) / 2;
        if ((int64_t)k->beats[mid].ms * 441 <= pos) lo = mid; else hi = mid - 1;
    }
    if (lo > k->nbeats - 2) lo = k->nbeats - 2;                 /* past the last beat: the last beat's length */
    int64_t at = (int64_t)k->beats[lo].ms * 441, len = (int64_t)k->beats[lo + 1].ms * 441 - at;
    if (len < 100 * 441 || len > 3000 * 441) return 0;           /* 20..600 BPM, as jump.c */
    int64_t d = pos - at;
    if (d < -EDGE_BEATS * len || d > (EDGE_BEATS + 1) * len) return 0;
    int64_t q = d * 65536 / len;
    if (q * len > d * 65536) q--;                               /* towards minus infinity */
    *beat_q16 = (int64_t)lo * 65536 + q;
    if (k->beats[lo].in_bar >= 1 && k->beats[lo].in_bar <= 4) *in_bar = (uint8_t)(((k->beats[lo].in_bar - 1 + (int)(q >> 16)) & 3) + 1);
    return 1;
}

static uint32_t bpm_of(const struct cdjv_deck *k) { return k->have & CDJV_BPM && k->bpm_x100 < 100000 ? k->bpm_x100 : 0; }

/* where the rows are high enough each has its deck's number before it */
#define MARK_W 12
static struct cdjv_rect bars(const struct cdjv_rect *r) { struct cdjv_rect b = *r; if (b.h >= 16) { b.x += MARK_W; b.w -= MARK_W; } return b; }
static void mark(struct cv *v, int x, int y, int d)              /* 6 x 7: no letter of the views is as small */
{
    static const uint8_t N[4][7] = { { 12, 28, 60, 12, 12, 12, 63 }, { 30, 51, 3, 6, 24, 48, 63 }, { 30, 51, 3, 14, 3, 51, 30 }, { 6, 14, 30, 54, 63, 6, 6 } };
    for (int j = 0; j < 7; j++) for (int i = 0; i < 6; i++) if (N[d & 3][j] >> (5 - i) & 1) cv_rect(v, x + i, y + j, 1, 1, T_TEXT);
}
void meter_resolve(const struct cdjv_state *s, int d, const struct cdjv_rect *r, struct meter_view *m)
{
    const struct cdjv_deck *k[2] = { &s->deck[1 - d], &s->deck[d] }; int64_t at[2];
    memset(m, 0, sizeof *m);
    if (r->h >= 20 && k[1]->have & CDJV_MSG && k[1]->msg[0]) { copy_text(m->msg, sizeof m->msg, k[1]->msg, sizeof k[1]->msg); m->bad = k[1]->msg_bad != 0; return; }
    for (int i = 0; i < 2 && k[1]->hide < 2; i++) {
        if (!k[i]->loaded || !(k[i]->have & CDJV_POS) || !grid_at(k[i], k[i]->pos_smp, &at[i], &m->beat[i])) m->beat[i] = 0;
        m->run[i] = m->beat[i] && k[i]->have & CDJV_PLAY && k[i]->playing;
        m->master[i] = k[i]->have & CDJV_MASTER && k[i]->master;
    }
    if (!m->run[0] || !m->run[1] || s->extra & CDJV_X_STEP) return;
    /* two to one within 6 %: the slow one is compared on every half beat, and each row keeps its own count */
    uint64_t t0 = bpm_of(k[0]), t1 = bpm_of(k[1]); int half = 1;
    if (t0 * 100 > t1 * 188 && t0 * 100 < t1 * 212) at[1] *= 2; else if (t1 * 100 > t0 * 188 && t1 * 100 < t0 * 212) at[0] *= 2; else half = 0;
    int64_t diff = at[1] - at[0], whole = (diff + 32768) >> 16;                 /* the nearest beats are the pair */
    if (!half) m->beat[1] = (uint8_t)(((m->beat[1] - 1 + (int)(((at[0] >> 16) + whole - (at[1] >> 16)) & 3)) & 3) + 1);        /* this deck's partner of the other's beat, so both rows step together */
    int64_t off = (diff - whole * 65536) * (bars(r).w / 4);
    m->off = (int16_t)((off + (off < 0 ? -32768 : 32768)) / 65536);
}

/* ---- three decks or four ---- */
#define OUT_ON  2731                       /* 1/24 of a beat, 20 ms at 128 BPM, as deck 3's own word for it (../deckc/dc_sync.c, NEAR); in time again below OUT_OFF: one that is just there does not flicker */
#define OUT_OFF 2048
enum { OUT_LOOKS = 3, OUT_MS = 250 };      /* so many pictures one after the other, and so long: a jump, a start or a place that was read late is not a deck out of time */
/* what a deck keeps time on, in 1/32 beat: 32 = the beat, and less in a loop that is not of whole beats, which is in time on each of its parts (1/4 and 3/4: on every quarter). A power of two */
static int part_of(const struct cdjv_deck *k)
{
    int64_t a, b; uint8_t bar; int n = 32, r = 32;
    if (!(k->have & CDJV_LOOP) || !k->loop_active) return 32;
    if (k->have & CDJV_LOOP_BEATS) n = (int)k->loop_beats_x32;
    else if (k->have & CDJV_LOOP_PTS && k->loop_in_smp < k->loop_out_smp && grid_at(k, k->loop_in_smp, &a, &bar) && grid_at(k, k->loop_out_smp, &b, &bar)) n = (int)((b - a + 1024) >> 11);
    while (n > 0 && r > 1 && n % r) r /= 2;
    return n > 0 ? r : 1;
}
void meters_resolve(const struct cdjv_deck *const k[], int n, int hand, int step, int w, uint32_t ms, struct meters_out *o, struct meters_view *m)
{
    int64_t at[METERS] = { 0 }; int lead = -1;
    memset(m, 0, sizeof *m); m->n = (uint8_t)n; m->hand = (int8_t)hand;
    for (int i = 0; i < n; i++) {
        if (k[i]->hide > 1 || !k[i]->loaded || !(k[i]->have & CDJV_POS) || !grid_at(k[i], k[i]->pos_smp, &at[i], &m->beat[i])) m->beat[i] = 0;
        m->run[i] = m->beat[i] && k[i]->have & CDJV_PLAY && k[i]->playing; m->master[i] = k[i]->have & CDJV_MASTER && k[i]->master;
        if (m->run[i] && (lead < 0 || (m->master[i] && !m->master[lead]))) lead = i;
    }
    for (int i = 0; i < n; i++) {
        if (!m->run[i] || i == lead) { o->is[i] = o->n[i] = 0; continue; }
        /* as above: two to one within 6 % on every half beat, and else the lead's beat and its nearest here are a pair and step together */
        const uint64_t t0 = bpm_of(k[lead]), t1 = bpm_of(k[i]); int64_t a = at[lead], b = at[i]; int half = 1, pa = part_of(k[lead]), pb = part_of(k[i]);
        if (t0 * 100 > t1 * 188 && t0 * 100 < t1 * 212) { b *= 2; pb *= 2; } else if (t1 * 100 > t0 * 188 && t1 * 100 < t0 * 212) { a *= 2; pa *= 2; } else half = 0;
        const int part = pa < pb ? pa < 32 ? pa : 32 : pb < 32 ? pb : 32; const int64_t one = part * 2048, diff = b - a, whole = (diff + 32768) >> 16, off = ((diff + one / 2) & (one - 1)) - one / 2, far = off < 0 ? -off : off;
        if (far > OUT_ON ? !o->is[i] : far < OUT_OFF && o->is[i]) {
            if (!o->n[i]) o->from[i] = ms;
            if (o->n[i] < OUT_LOOKS) o->n[i]++;
            if (o->n[i] >= OUT_LOOKS && (!ms || ms - o->from[i] >= OUT_MS)) { o->is[i] = !o->is[i]; o->n[i] = 0; }
        } else o->n[i] = 0;
        m->out[i] = o->is[i];
        if (step) continue;
        if (!half && part == 32) m->beat[i] = (uint8_t)(((m->beat[i] - 1 + (int)(((a >> 16) + whole - (b >> 16)) & 3)) & 3) + 1);
        m->off[i] = (int16_t)((off * (w / 4) + (off < 0 ? -32768 : 32768)) / 65536);
    }
}
static int row_same(const struct meters_view *a, const struct meters_view *b, int i)
{
    return a->n == b->n && a->beat[i] == b->beat[i] && a->run[i] == b->run[i] && a->master[i] == b->master[i] && a->out[i] == b->out[i] && a->off[i] == b->off[i] && (a->hand == i) == (b->hand == i);
}
/* was: what stands there, NULL = nothing: only the rows that differ are drawn. -> how many */
int meters_draw(struct cv *v, const struct cdjv_rect *r, const struct meters_view *m, const struct meters_view *was)
{
    const int gap = r->h >= m->n * 4 + (m->n - 1) * 2 ? 2 : 1, h = (r->h - (m->n - 1) * gap) / m->n, step = r->w / 4; int rows = 0;
    struct cv in = { v->px, r->x, r->y, r->x + r->w, r->y + r->h, 0 };         /* what leaves a row at its end is not to be seen beside it */
    if (!was) cv_rect(&in, r->x, r->y, r->w, r->h, T_BG);
    for (int i = 0; i < m->n; i++) {
        if (was && row_same(m, was, i)) continue;
        const int y = r->y + i * (h + gap), x = r->x + (m->beat[i] - 1) * step + m->off[i]; const uint16_t c = m->out[i] ? T_MEM : m->master[i] ? T_MASTER : m->hand == i ? T_TEXT : T_BEAT; rows++;
        if (was) cv_rect(&in, r->x, y, r->w, h, T_BG);
        for (int q = 0; q < 4; q++) cv_rect(&in, r->x + q * step, y, step - 2, h, T_PANEL);
        for (int q = -1; q <= 1 && m->beat[i]; q++) {
            const int a = x + q * 4 * step, e = a + step - 2, end = r->x + 4 * step - 2;          /* the gap behind the last cell stays dark */
            if (e > r->x && a < end) cv_rect(&in, a, y, (e < end ? e : end) - a, h, m->run[i] ? c : cv_mix(T_BG, c, 90));
        }
    }
    v->n += in.n; return rows;
}

void msg_draw(struct cv *v, int x, int y, int w, int h, const char *msg, int bad)
{
    char t[31]; int font = cv_text_w(msg, T_S) <= w - 6 ? T_S : T_CHIP;          /* the small one has no small letters: a word in them is not there */
    if (!cv_fit(t, sizeof t, msg, 29, font, w - 6)) t[0] = 0;      /* 28 characters, and the room it wants for ".." */
    cv_rect(v, x, y, w, h, bad ? T_MEM : CDJV_RGB(44, 50, 68));      /* an error is lit; news is not: this row can be as wide as the screen */
    cv_text(v, x + (w - cv_text_w(t, font)) / 2, y + (h - cv_text_h(font)) / 2, t, font, bad ? T_INK : T_TEXT);
}

void meter_draw(struct cv *v, const struct cdjv_rect *r, const struct meter_view *m, int d)
{
    const struct cdjv_rect b = bars(r); int step = b.w / 4, h = (b.h - 2) / 2;
    if (m->msg[0]) { msg_draw(v, r->x, r->y, r->w, r->h, m->msg, m->bad); return; }          /* the whole row: this has to be seen */
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    for (int i = 0; i < 2; i++) {
        if (b.x != r->x) mark(v, r->x + 1, r->y + i * (h + 2) + (h - 7) / 2, i ? d : 1 - d);
        int y = r->y + i * (h + 2), x = (m->beat[i] - 1) * step + (i ? m->off : 0);
        uint16_t c = m->master[i] ? T_MASTER : deck_color(i ? d : 1 - d);
        for (int q = 0; q < 4; q++) cv_rect(v, b.x + q * step, y, step - 2, h, T_PANEL);
        for (int q = -1; q <= 1 && m->beat[i]; q++) cv_rect(v, b.x + x + q * 4 * step, y, step - 2, h, m->run[i] ? c : cv_mix(T_BG, c, 90));      /* what leaves at one end comes in at the other */
    }
}
/* m of deck 2, with a lying r as long as this one is high. now: the row of the waveforms' white line, from the top. It goes on through the meter, and the
 * first beat of a bar is the cell that it is in: the light falls through the line when the red line does */
void meter_upright(struct cv *v, const struct cdjv_rect *r, const struct meter_view *m, int now)
{
    int step = r->h / 4, w = (r->w - 6) / 2;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    for (int i = 0; i < 2; i++) {
        int x = r->x + 2 + i * (w + 2), y = r->y + ((now / step + m->beat[i] - 1) & 3) * step + (i ? m->off : 0); uint16_t c = m->master[i] ? T_MASTER : deck_color(i);
        for (int q = 0; q < 4; q++) cv_rect(v, x, r->y + q * step, w, step - 2, T_PANEL);
        for (int q = -1; q <= 1 && m->beat[i]; q++) cv_rect(v, x, y + q * 4 * step, w, step - 2, m->run[i] ? c : cv_mix(T_BG, c, 90));
    }
    cv_rect(v, r->x, r->y + now - 2, r->w, 6, T_BG); cv_rect(v, r->x, r->y + now, r->w, 2, T_HEAD);
}
