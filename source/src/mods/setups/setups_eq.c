/* setups_eq.c -- ExtendRR: the channel EQ in a profile, where one word is not enough: two styles, and OWN with its borders.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The menu's row EQ style has one word for both decks. That is all as long as both have the same style and it is none of one's own:
 *     eq_style = sub
 * Else the line says each deck, deck 1 first, and OWN has its borders behind it in Hz:
 *     eq_style = wide / precise
 *     eq_style = own 180 2500
 *     eq_style = own 180 2500 / precise
 * Three numbers: the middle of MID as well, when it is not where the page puts it. A style behind the numbers is the one OWN was begun
 * with (its widths): "own 100 500 2200 sub". A border that is not in the list of the page becomes the nearest one (eqprof.c).
 *
 * Here a state is ten letters: for each deck the style and OWN's four places, as they count. Two that sound the same are the same letters.
 * A list of settings has only a number for each row, so each state gets one (setups_eq.h). There is room for more than anybody meets in
 * one night; after that a new one is not known, and stays as it is.
 */
#include <stdio.h>
#include <string.h>
#include "../mixer/eqset.h"
#include "../../ask/playerset.h"
#include "setups_eq.h"

#define HALF (1 + EQC_N)                         /* letters for a deck */
static const int BEGUN[] = { EQP_STOCK, EQP_WIDE_, EQP_PRECISE_, EQP_SUB_ };      /* EQC_FROM: eqset_from the other way */

static void pack(char *h, int style, const int *k)
{
    h[0] = (char)('a' + style);
    for (int w = 0; w < EQC_N; w++) h[1 + w] = (char)('a' + (style == EQP_CUSTOM ? k[w] : 0));
}
static int unpack(const char *h, int k[EQC_N]) { for (int w = 0; w < EQC_N; w++) k[w] = h[1 + w] - 'a'; return h[0] - 'a'; }
static int one_for_both(const char *raw) { return !memcmp(raw, raw + HALF, HALF); }

int su_eq_raw(char raw[SU_EQ_RAW])
{
    int a, b, p[2] = { xrr_mixer_eq(0), xrr_mixer_eq(1) };
    if (xrr_mixer_info(&a, &b) < 0 || a < 0 || a == 2 || a == 3) return 0;      /* only half of DJM600 is switched: nobody can bring that back */
    if (p[0] == p[1] && p[0] != EQP_CUSTOM) return 0;
    for (int d = 0; d < 2; d++) pack(raw + d * HALF, p[d], xrr_mixer_eq_custom(d));
    raw[2 * HALF] = 0;
    return 1;
}


/* ---- numbers ---- */
static char g_state[SU_EQ_MOST][SU_EQ_RAW]; static int g_states;
static int number(const char *raw)               /* -1 = no room */
{
    for (int i = 0; i < g_states; i++) if (!strcmp(g_state[i], raw)) return SU_EQ + i;
    if (g_states == SU_EQ_MOST) return -1;
    memcpy(g_state[g_states], raw, SU_EQ_RAW);
    return SU_EQ + g_states++;
}
static const char *state(int k) { return k >= SU_EQ && k < SU_EQ + g_states ? g_state[k - SU_EQ] : NULL; }
int su_eq_now(int k) { char raw[SU_EQ_RAW]; return su_eq_raw(raw) ? number(raw) : k; }

/* ---- text ---- */
static int style_of(const char *w)               /* a word in small letters; -1 = no style */
{
    for (int p = 0; p < EQP_N; p++) {
        const char *n = xrr_eq_word(p), *c = w;
        while (*n && *c && (*n >= 'A' && *n <= 'Z' ? *n + 32 : *n) == *c) { n++; c++; }
        if (!*n && !*c) return p;
    }
    return -1;
}
_Static_assert(SU_EQ_RAW == 2 * HALF + 1, "ten letters");
static int half(const char *v, size_t n, int d, char *h)       /* what one deck has. 0 = not to be read */
{
    char t[SU_EQ_TEXT]; int hz[3], nhz = 0, k[EQC_N] = { 0 }, style, from = 0; char *s = t, *e;
    while (n && *v == ' ') { v++; n--; }
    while (n && v[n - 1] == ' ') n--;
    if (!n || n >= sizeof t) return 0;
    for (size_t i = 0; i < n; i++) { if (!v[i]) return 0; t[i] = (char)(v[i] == '\t' ? ' ' : v[i] >= 'A' && v[i] <= 'Z' ? v[i] + 32 : v[i]); }
    t[n] = 0;
    if (strncmp(t, "own", 3) || (t[3] && t[3] != ' ')) { if ((style = style_of(t)) < 0) return 0; pack(h, style, k); return 1; }
    for (s += 3; *s; s = e) {
        while (*s == ' ') s++;
        for (e = s; *e && *e != ' '; ) e++;
        if (*s < '0' || *s > '9') {              /* the style it was begun with: the last word */
            for (from = 3; from >= 0 && BEGUN[from] != style_of(s); ) from--;
            if (from < 0) return 0;
            break;
        }
        if (nhz == 3) return 0;
        for (hz[nhz] = 0; s < e; s++) { if (*s < '0' || *s > '9' || hz[nhz] > 99999) return 0; hz[nhz] = hz[nhz] * 10 + *s - '0'; }
        if (!hz[nhz++]) return 0;
    }
    if (nhz == 1) return 0;
    if (!nhz) memcpy(k, xrr_mixer_eq_custom(d), sizeof k);      /* only "own": with the borders it has now */
    else {
        k[EQC_FROM] = from; k[EQC_LOW] = eqc_nearest(EQC_LOW, hz[0]); k[EQC_HIGH] = eqc_nearest(EQC_HIGH, hz[nhz - 1]);
        if (nhz == 3) k[EQC_MID] = eqc_nearest(EQC_MID, hz[1]); else eqc_middle(k);
    }
    pack(h, EQP_CUSTOM, k);
    return 1;
}
int su_eq_parse(const char *v, char raw[SU_EQ_RAW])
{
    char r[SU_EQ_RAW]; size_t a = 0, n = strlen(v);
    while (a < n && v[a] != '/') a++;
    if (!half(v, a, 0, r)) return 0;
    if (a == n) { if (r[0] - 'a' != EQP_CUSTOM || !half(v, a, 1, r + HALF)) return 0; }
    else if (!half(v + a + 1, n - a - 1, 1, r + HALF) || (one_for_both(r) && r[0] - 'a' != EQP_CUSTOM)) return 0;
    r[2 * HALF] = 0; memcpy(raw, r, sizeof r);
    return 1;
}
int su_eq_read(const char *v) { char raw[SU_EQ_RAW]; return su_eq_parse(v, raw) ? number(raw) : -1; }
static void words(const char *h, char *o, size_t n, int file)
{
    int k[EQC_N], mid[EQC_N], style = unpack(h, k), low = eqc_value(EQC_LOW, k[EQC_LOW]), high = eqc_value(EQC_HIGH, k[EQC_HIGH]); char m[8] = "";
    if (style != EQP_CUSTOM) { snprintf(o, n, "%s", xrr_eq_word(style)); return; }
    if (!file) { snprintf(o, n, "OWN %d-%d", low, high); return; }
    memcpy(mid, k, sizeof mid); eqc_middle(mid);
    if (mid[EQC_MID] != k[EQC_MID]) snprintf(m, sizeof m, " %d", eqc_value(EQC_MID, k[EQC_MID]));
    snprintf(o, n, "own %d%s %d%s%s", low, m, high, k[EQC_FROM] ? " " : "", k[EQC_FROM] ? xrr_eq_word(BEGUN[k[EQC_FROM] & 3]) : "");
}
static void both(const char *raw, char *o, size_t n, int file)
{
    char t[2][32];
    for (int d = 0; d < 2; d++) words(raw + d * HALF, t[d], sizeof t[d], file);
    snprintf(o, n, one_for_both(raw) ? "%s" : "%s / %s", t[0], t[1]);
}
void su_eq_words(const char *raw, char *o, size_t n) { both(raw, o, n, 1); for (; *o; o++) if (*o >= 'A' && *o <= 'Z') *o += 32; }
int su_eq_text(int k, char *o, size_t n) { if (!state(k)) return 0; su_eq_words(state(k), o, n); return 1; }
void su_eq_say(int k, char *o, size_t n) { if (state(k)) both(state(k), o, n, 0); else snprintf(o, n, "?"); }

/* ---- setting it ---- */
int su_eq_may(int nr)
{
    int have[EQP_N], n = xrr_mixer_eq_styles(have), k[EQC_N]; const char *raw = state(nr);
    if (!raw) return 0;
    if (!one_for_both(raw) && !eqset_two()) return 0;
    for (int d = 0; d < 2; d++) {
        int style = unpack(raw + d * HALF, k), i = 0;
        while (i < n && have[i] != style) i++;
        if (i == n) return 0;
        if (style != EQP_STOCK && style != EQP_DJM600 && playerset_now(PS_EQCURVE) == 1) return 0;      /* nothing is heard of it on the player's ISOLATOR */
    }
    return 1;
}
int su_eq_put(int nr)
{
    int k[2][EQC_N], p[2], was[EQC_N], old = xrr_mixer_eq(0); const char *raw = state(nr);
    if (!su_eq_may(nr)) return -1;
    for (int d = 0; d < 2; d++) p[d] = unpack(raw + d * HALF, k[d]);
    if (one_for_both(raw)) return xrr_mixer_set_eq_deck(EQ_BOTH, p[0], p[0] == EQP_CUSTOM ? k[0] : NULL);
    memcpy(was, xrr_mixer_eq_custom(0), sizeof was);
    if (xrr_mixer_set_eq_deck(1, p[0], p[0] == EQP_CUSTOM ? k[0] : NULL)) return -1;
    if (!xrr_mixer_set_eq_deck(2, p[1], p[1] == EQP_CUSTOM ? k[1] : NULL)) return 0;
    xrr_mixer_set_eq_deck(1, old, old == EQP_CUSTOM ? was : NULL);      /* all of it or nothing */
    return -1;
}
