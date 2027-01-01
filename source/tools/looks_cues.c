/* looks_cues.c -- stills of the cues on the whole song, in every layout with two and three decks, and what a picture costs there. Not part of the mod.
 * sh tools/looks.sh cues <folder>. Songs, names and numbers are invented.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "looks_kit.h"
#include "../src/mods/deckc/dc_three.h"
#include "../src/mods/deckc/dc_face.h"

static struct cdjv_state s; static struct cdjv_canvas c; static struct desk k;
static void numbers(int i, struct desk_deck *o)
{
    const struct cdjv_deck *d = &lk[i].k; uint32_t left = d->total_ms - d->elapsed_ms; int p = d->pitch_x100, a = p < 0 ? -p : p;
    memset(o, 0, sizeof *o); o->n = (uint8_t)(i + 1); o->play = d->playing ? 2 : 1; o->master = d->master; o->level = (int16_t)(d->level * 1000 / 256);
    snprintf(o->title, sizeof o->title, "%s", d->title); snprintf(o->artist, sizeof o->artist, "%s", d->artist); snprintf(o->key, sizeof o->key, "%s", d->key);
    snprintf(o->time, sizeof o->time, "%02u:%02u", left / 60000, left / 1000 % 60); o->tenth = (char)('0' + left / 100 % 10);
    snprintf(o->bpm, sizeof o->bpm, "%u.%u", d->bpm_x100 / 100, d->bpm_x100 / 10 % 10); snprintf(o->pitch, sizeof o->pitch, "%c%d.%02d%%", p < 0 ? '-' : '+', a / 100, a % 100);
    for (int e = 0; e < 3; e++) o->eq[e] = (struct desk_ctl){ 1, 0, 500, 500 };
    o->fader = (struct desk_ctl){ 1, 0, o->level, o->level };
}
static void hot(int n, int i, double beat) { lk_cue(n, CDJV_CUE_HOT, i, beat); }
static void scene(int layout)
{
    lk_make(0, 0, 12600, 12800, 372, "Night Ferry (Extended Mix)", "Salt Harbour", "8A"); lk_make(1, 1, 12800, 12800, 334, "Glass Signal", "Mira Okonedo", "9A"); lk_make(2, 2, 12700, 12800, 351, "Slow Harbour", "The Long Wave", "8A");
    lk_at(0, 420.3); lk_at(1, 164.3); lk_at(2, 68.36); lk[0].k.master = 1; lk[1].k.sync = lk[2].k.sync = 1; lk[2].k.level = 0;
    /* deck 1: all eight, well apart, and memory cues; deck 2: a loop that runs, two cues in it; deck 3: four close together at the beginning, as many set them */
    for (int i = 0; i < 8; i++) hot(0, i, (double[]){ 0, 64, 128, 288, 432, 512, 544, 672 }[i]);
    lk_cue(0, CDJV_CUE_MEMORY, 0, 96); lk_cue(0, CDJV_CUE_MEMORY, 0, 384); lk_cue(0, CDJV_CUE_POINT, 0, 64);
    hot(1, 0, 0); hot(1, 1, 160); hot(1, 2, 256); hot(1, 3, 448); lk_cue(1, CDJV_CUE_MEMORY, 0, 320); lk_cue(1, CDJV_CUE_POINT, 0, 0); lk[1].k.loop_active = 1; lk[1].k.have |= CDJV_LOOP_PTS | CDJV_LOOP_BEATS; lk[1].k.loop_in_smp = lk_smp(&lk[1], 160); lk[1].k.loop_out_smp = lk_smp(&lk[1], 176); lk[1].k.loop_beats_x32 = 16 * 32;
    hot(2, 0, 0); hot(2, 1, 16); hot(2, 2, 32); hot(2, 3, 48); hot(2, 4, 320); lk_cue(2, CDJV_CUE_MEMORY, 0, 192); lk_cue(2, CDJV_CUE_POINT, 0, 48);
    memset(&s, 0, sizeof s); s.deck[0] = lk[0].k; s.deck[1] = lk[1].k; s.playhead_q8 = 84; s.extra = CDJV_X_AIR | CDJV_X_METER; s.active = 1; s.layout = (uint8_t)layout;
    s.have = CDJV_FX_NAME | CDJV_FX_CH | CDJV_FX_VALUE | CDJV_CFX; strcpy(s.fx_name, "ECHO"); strcpy(s.fx_ch, "MASTER"); strcpy(s.fx_value, "1/2");
    memset(&k, 0, sizeof k); for (int i = 0; i < 3; i++) { numbers(i, &k.d[i]); k.d[i].state = i < 2 ? DS_AIR : DS_PHONES; k.d[i].fits = 1; }
    k.d[2].hand = k.d[2].chosen = 1; k.d[2].cue = 1; k.left = 3; k.act = 1; snprintf(k.next, sizeof k.next, "%s", "Push the CROSSFADER right: mix in deck 3");
    lk_zoom(&s, layout == CDJV_VERTICAL ? 300 : (unsigned)cdjv_lane_length(layout), layout == CDJV_DOUBLE || layout == CDJV_VERTICAL ? 4 : 8, 12800);
}
static void draw(int decks) { if (decks == 3) three_draw(&s, &lk[2].k, &k, 0, &c); else cdjv_draw(&s, &c); }
/* the player's own way, laid over SMALL without its marks: a box of 10 x 10 in the cue's colour with its letter, half of it above the waveform and no line (READ in its code: ui_Counter_DrawHotCueLetter) */
static void own_way(int decks, int layout)
{
    struct cv v = { c.px, 0, 0, CDJV_W, CDJV_H, 0 };
    for (int d = 0; d < decks; d++) {
        if (layout != CDJV_STACKED || decks != 3) return;
        const int x = 52, w = 544, top = d * 145 + 110; const struct cdjv_deck *k = d < 2 ? &s.deck[d] : &lk[2].k; const uint64_t len = (uint64_t)k->total_ms * 441 / 10;
        for (uint32_t i = k->ncues; i-- > 0;) if (k->cues[i].kind == CDJV_CUE_HOT) { const char t[2] = { (char)('A' + k->cues[i].index), 0 }; int m = x + (int)((uint64_t)k->cues[i].smp * (unsigned)w / len) - 5; if (m < x) m = x;
            cv_rect(&v, m - 1, top - 8, 12, 11, T_BG); cv_rect(&v, m, top - 8, 10, 10, cue_color(k, &k->cues[i])); cv_text_mid(&v, m, top - 8, 10, 10, t, T_CHIP, T_INK); }
    }
}
int main(int argc, char **a)
{
    static const char *const N[] = { "double", "single", "stacked", "vertical" }; static const int L[] = { CDJV_DOUBLE, CDJV_SINGLE, CDJV_STACKED, CDJV_VERTICAL };
    if (argc < 2) return 1;
    for (int m = 0; m < 4; m++) for (int decks = 2; decks < 4; decks++) for (int l = 0; l < 4; l++) {          /* the setting: LARGE, SMALL, OFF; 3 = the player's own way */
        static const char *const M[] = { "large", "small", "off", "as-the-player" }; char f[64]; if (m == 3 && (decks != 3 || l != 2)) continue;
        scene(L[l]); s.cue_marks = (uint8_t)(m == 3 ? 2 : m); memset(c.priv, 0, sizeof c.priv); draw(decks); if (m == 3) own_way(decks, L[l]); snprintf(f, sizeof f, "marks-%s-%d-%s", M[m], decks, N[l]); lk_save(a[1], f, c.px);
    }
    for (int classic = 0; classic < 2; classic++) for (int decks = 2; decks < 4; decks++) for (int l = 0; l < 4; l++) {
        char f[64]; uint64_t drawn = 0, sent = 0; uint32_t first, most = 0; scene(L[l]); if (classic) s.extra |= CDJV_X_CLASSIC;
        memset(c.priv, 0, sizeof c.priv); memset(c.px, 0, sizeof c.px); draw(decks); first = c.px_drawn;
        snprintf(f, sizeof f, "%d-%s%s", decks, N[l], classic ? "-classic" : ""); lk_save(a[1], f, c.px);
        for (int p = 0; p < 1200; p++) {                                  /* a minute at 20 pictures a second */
            for (int i = 0; i < 3; i++) { struct cdjv_deck *d = i < 2 ? &s.deck[i] : &lk[2].k; d->loop_active = 0; d->pos_smp += (uint32_t)(2205ull * d->bpm_x100 / d->bpm_own_x100); d->elapsed_ms = (uint32_t)((uint64_t)d->pos_smp * 10 / 441); }
            s.share = lane_share(&s, 0); draw(decks); drawn += c.px_drawn; if (c.px_drawn > most) most = c.px_drawn;
            for (uint32_t r = 0; r < c.nrects; r++) sent += (uint32_t)c.rect[r].w * (uint32_t)c.rect[r].h * 2;
        }
        printf("%-18s first %7u  a picture %7llu pixels drawn (most %7u), %7llu bytes to the screen\n", f, first, (unsigned long long)(drawn / 1200), most, (unsigned long long)(sent / 1200));
    }
    return 0;
}
