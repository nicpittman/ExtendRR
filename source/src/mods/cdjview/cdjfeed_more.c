/* cdjfeed_more.c -- ExtendRR: CDJ View, what the player's own PLAY screen says beside the numbers.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   memory cues             the player's own list for its overview, ten for each deck. It follows MEMORY and DELETE by itself. The
 *                           list also has the song's length: it counts only while that is the length of the song on the deck
 *   names of the hot cues   from rekordbox's analysis file, read with the phrases (phrases.h), for a cue that is still where
 *                           rekordbox put it. One that was set on the player has no name
 *   TIME MODE, AUTO CUE     entries of ui::Settings for each deck (autoplay.h). AUTO CUE has no lamp in this view: when it
 *                           changes while the view is up, the last line says so for a moment. The same for TIME MODE: STACKED
 *                           has no word beside the time
 *   AUTO PLAY               the same, one for both decks
 *   COLOR FX                which of the four buttons is lit, by its name in the bank that is on them (../beatx/fx_on.h)
 *   Beat FX channel         the engine's number for it. The player's own names (CODE): 0 PLAYER_0, 1 PLAYER_1, 2 MIC, 5 MASTER, 6 AUX;
 *                           5 is confirmed on the unit
 * Nothing is written and nothing hooked. What cannot be read is left out, and the rest goes on.
 */
#include <string.h>
#include "../autoplay/acue.h"
#include "../autoplay/autoplay.h"
#include "../beatx/fx_on.h"
#include "../phrases/phrases.h"
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ui/say.h"
#include "../keep/keep.h"
#include "cdjfeed.h"

#define SAME_CUE  882u                     /* 20 ms: the same point */
#define SAME_SONG 1500u                    /* ms */
#define LOOK_MS   250                      /* the settings; a button is answered within that */
#define NAMES_MS  500

int cdjv_stick_sign(char *o, size_t n, const struct cdjv_stick *s)
{
    int left = s->left > 599 ? 599 : s->left, usb = s->kind == 2 || s->kind == 3 ? s->kind - 1 : 0;
    o[0] = 0;
    if (s->alone) {
        if (s->loops) snprintf(o, n, "RESCUE");
        else if (left >= 0) snprintf(o, n, "STICK OUT %d:%02d LEFT", left / 60, left % 60);
        else if (left == -2) snprintf(o, n, "STICK OUT");
        else if (s->sign == KEEP_SIGN_BACK && usb) snprintf(o, n, "USB%d IS BACK", usb);
        else if (s->sign || !usb) snprintf(o, n, "FROM MEMORY");
        else snprintf(o, n, "USB%d", usb);       /* silent: it plays to its end, so there is nothing to say */
        return 1;
    }
    if (usb) snprintf(o, n, "USB%d", usb);
    size_t at = strlen(o);
    if (s->sign == KEEP_SIGN_BARE) snprintf(o + at, n - at, "%sNOT PROTECTED", at ? " " : "");
    else if (at && s->sign > 0 && s->sign < KEEP_SIGN_ALL) snprintf(o + at, n - at, " %d%%", s->sign);      /* a part, so that nobody takes it for all */
    return o[0] != 0;
}

typedef int (*fn_getsel)(void *dj);
typedef long (*fn_place)(void *engine, int ch);

/* Between the reads of deck 1 and those of deck 2 lie some hundred others, and this thread has only the time that nobody wants: one picture took
 * up to 0.9 s on the unit, and one deck was drawn that much behind the other. The sound thread goes before this one on the same core,
 * so if deck 1 still stands where it stood, or both stand, nothing came in between */
void cdjv_places(void *engine, struct cdjv_state *s)
{
    long a = CALL(fn_place, A_PE_GETPOS)(engine, 0), b = 0;
    for (int i = 0; i < 4; i++) {
        b = CALL(fn_place, A_PE_GETPOS)(engine, 1); long again = CALL(fn_place, A_PE_GETPOS)(engine, 0);
        if (again == a) break;
        a = again;
    }
    s->deck[0].pos_smp = a > 0 ? (uint32_t)a : 0; s->deck[1].pos_smp = b > 0 ? (uint32_t)b : 0;
}

static uint32_t smp_of(uint32_t ms) { return (uint32_t)((uint64_t)ms * 441 / 10); }
static uint32_t apart(uint32_t a, uint32_t b) { return a > b ? a - b : b - a; }

static int memory_cues(int d, struct cdjv_deck *k, struct cdjv_cue *cue)       /* 0 = they are in */
{
    static const uint32_t C[][2] = { VC_CODE };
    static int known;                      /* 1 yes, -1 no: the code does not change while it runs */
    uint32_t e[VC_CUES][4], length = 0;
    if (!known) known = xrr_autoplay_words(C, (int)(sizeof C / sizeof *C), "the memory cues of the player's screen") ? 1 : -1;
    if (known < 0 || !(k->have & CDJV_TOTAL) || rrp_peek(A_VC_LENGTH + 4u * (unsigned)d, &length, 4) || !length || apart(length, k->total_ms) > SAME_SONG) return -1;
    if (rrp_peek(A_VC_TABLE + (unsigned)d * VC_DECK + VC_MEMORY, e, sizeof e)) return -1;
    for (int i = 0; i < VC_CUES; i++) {
        if (!(e[i][1] & VC_SET) || e[i][2] > length) continue;
        cue[k->ncues++] = (struct cdjv_cue){ .smp = smp_of(e[i][2]), .kind = CDJV_CUE_MEMORY };
    }
    return 0;
}
void cdjv_more_cues(int d, struct cdjv_deck *k, struct cdjv_cue *cue, long now)
{
    static struct { uint32_t gen; int n; long at; struct xrr_filecue c[8]; } g_name[2] = { { 0, -1, 0, { { 0 } } }, { 0, -1, 0, { { 0 } } } };
    unsigned hot = 0;
    while (hot < k->ncues && cue[hot].kind == CDJV_CUE_HOT) hot++;
    if (!memory_cues(d, k, cue)) k->have |= CDJV_MEM;
    if (g_name[d].gen != k->load_gen) { g_name[d].gen = k->load_gen; g_name[d].n = -1; g_name[d].at = 0; }
    if (g_name[d].n < 0 && (!g_name[d].at || now - g_name[d].at >= NAMES_MS)) {        /* the file is read with the waveform */
        static struct xrr_filecue all[PHR_CUES]; char path[512];
        int n = rrp_deck_path(d, path, sizeof path) ? -1 : phr_cues(path, all, PHR_CUES);
        g_name[d].at = now;
        if (n >= 0) g_name[d].n = 0;
        for (int i = 0; i < n && g_name[d].n < 8; i++) if (all[i].hot && all[i].name[0]) g_name[d].c[g_name[d].n++] = all[i];
    }
    if (g_name[d].n < 0) return;
    for (int i = 0; i < g_name[d].n; i++) for (unsigned j = 0; j < hot; j++) {
        const struct xrr_filecue *f = &g_name[d].c[i];
        if (cue[j].index == f->hot - 1 && apart(cue[j].smp, smp_of(f->ms)) < SAME_CUE) memcpy(cue[j].name, f->name, sizeof cue[j].name);
    }
    k->have |= CDJV_HOT_NAME;
}

static const char *fx_channel(void)        /* "" = not known */
{
    static const char *const N[] = { "CH 1", "CH 2", "MIC", "", "", "MASTER", "AUX" };
    static int known;
    uint32_t w[2] = { 0, 0 };
    if (!known) known = !rrp_peek(A_DJ_GETBFXSEL + 8, w, 8) && w[0] == GETBFXSEL_W2 && w[1] == GETBFXSEL_W3 ? 1 : -1;
    void *dj = known > 0 ? xrr_dj() : NULL;
    int n = dj ? CALL(fn_getsel, A_DJ_GETBFXSEL)(dj) : -1;
    return n >= 0 && n < (int)(sizeof N / sizeof *N) ? N[n] : "";
}

static void news(int was, int is, const char *on, const char *off)              /* a bit for each deck */
{
    int which = was ^ is;
    const char *t = is & which ? on : off;
    if (which == 3) xrr_say(t); else if (which) xrr_say_deck(which - 1, t);
}
void cdjv_more(struct cdjv_state *s, long now)
{
    static long looked; static int acue = -1, autoplay, up = -1;
    if (!looked || now - looked >= LOOK_MS) {
        int was = acue, up0 = up, seen = looked && now - looked < 4 * LOOK_MS;       /* the view was away: what happened then is not news */
        looked = now;
        acue = xrr_acue_decks(); autoplay = xrr_autoplay_follows(); up = 0;
        for (int d = 0; d < 2; d++) { int v = 0, r = xrr_player_setting(VC_SET_TIME + d, &v); if (r >= 0 && !(r && v == VC_TIME_REMAIN)) up |= 1 << d; }
        if (seen && up0 >= 0) news(up0, up, "ELAPSED TIME", "TIME LEFT");
        if (seen && was >= 0 && acue >= 0) news(was, acue, "AUTO CUE ON", "AUTO CUE OFF");
    }
    s->show_elapsed = (uint8_t)up; s->autoplay = (uint8_t)autoplay;
    static int color; if (!color) color = fx_color_check() ? 1 : -1;
    if (color > 0) { fx_color_name(fx_color_on(), s->cfx_name, sizeof s->cfx_name); s->have |= CDJV_CFX; }
    const char *ch = fx_channel();
    if (ch[0]) { memcpy(s->fx_ch, ch, strlen(ch) + 1); s->have |= CDJV_FX_CH; }
}
