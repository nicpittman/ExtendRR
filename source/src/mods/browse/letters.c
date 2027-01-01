/* letters.c -- ExtendRR: names in other alphabets, with the letters our fonts have.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Our fonts have the letters of Western Europe. A name from elsewhere is spelled with them, so it can be read, put in order
 * and searched with the knob: Polish, Czech, Turkish and Vietnamese letters lose their marks, Cyrillic, Greek, Japanese kana and
 * Korean are written as they sound ("Noch", "Seoul"). An accent that is a character of its own (names from a Mac) goes, typeset
 * quotes, dashes and dots become the plain ones, emoji and the like go. What is left (Chinese characters, Hebrew, Arabic, Thai) shows
 * as '?': the player's own list has them.
 */
#include <stdint.h>
#include <string.h>
#include "letters.h"

/* U+0100 .. U+017F, one letter each */
static const char LATIN_A[] =
    "AaAaAa" "CcCcCcCc" "DdDd" "EeEeEeEeEe" "GgGgGgGg" "HhHh" "IiIiIiIiIi" "Ii" "Jj" "Kkk" "LlLlLlLlLl" "NnNnNnnNn" "OoOoOo" "Oo"
    "RrRrRr" "SsSsSsSs" "TtTtTt" "UuUuUuUuUuUu" "Ww" "YyY" "ZzZzZz" "s";
_Static_assert(sizeof LATIN_A == 128 + 1, "Latin Extended-A");

/* U+0410 .. U+042F; the small ones follow */
static const char CYR[32][4] = { "A", "B", "V", "G", "D", "E", "ZH", "Z", "I", "Y", "K", "L", "M", "N", "O", "P", "R", "S", "T", "U", "F", "KH", "TS", "CH", "SH", "SCH", "", "Y", "", "E", "YU", "YA" };
/* U+0400 .. U+040F: the other Cyrillic alphabets; the small ones are 0x50 further */
static const char CYR2[16][3] = { "E", "YO", "DJ", "G", "YE", "DZ", "I", "YI", "J", "LJ", "NJ", "C", "K", "I", "U", "DZ" };
/* U+0391 .. U+03A9; 0x20 further the small ones */
static const char GREEK[25][3] = { "A", "V", "G", "D", "E", "Z", "I", "TH", "I", "K", "L", "M", "N", "X", "O", "P", "R", "S", "S", "T", "Y", "F", "CH", "PS", "O" };
/* U+3041 .. U+3096, hiragana; katakana is 0x60 further. SMALL tsu says nothing here */
static const char KANA[86][4] = {
    "a", "a", "i", "i", "u", "u", "e", "e", "o", "o", "ka", "ga", "ki", "gi", "ku", "gu", "ke", "ge", "ko", "go", "sa", "za", "shi", "ji", "su", "zu", "se", "ze", "so", "zo",
    "ta", "da", "chi", "ji", "", "tsu", "zu", "te", "de", "to", "do", "na", "ni", "nu", "ne", "no", "ha", "ba", "pa", "hi", "bi", "pi", "fu", "bu", "pu", "he", "be", "pe", "ho", "bo", "po",
    "ma", "mi", "mu", "me", "mo", "ya", "ya", "yu", "yu", "yo", "yo", "ra", "ri", "ru", "re", "ro", "wa", "wa", "i", "e", "o", "n", "vu", "ka", "ke" };
/* Korean: a syllable is a number made of its three parts */
static const char HAN_L[19][3] = { "g", "kk", "n", "d", "tt", "r", "m", "b", "pp", "s", "ss", "", "j", "jj", "ch", "k", "t", "p", "h" };
static const char HAN_V[21][4] = { "a", "ae", "ya", "yae", "eo", "e", "yeo", "ye", "o", "wa", "wae", "oe", "yo", "u", "wo", "we", "wi", "yu", "eu", "ui", "i" };
static const char HAN_T[28][3] = { "", "k", "k", "k", "n", "n", "n", "t", "l", "k", "m", "p", "t", "t", "p", "l", "m", "p", "p", "t", "t", "ng", "t", "t", "k", "t", "p", "t" };

static int put(char *o, const char *t) { int n = (int)strlen(t); memcpy(o, t, (size_t)n); return n; }
static int one(char *o, int c) { o[0] = (char)c; return 1; }
/* t is in capitals; a small letter's are small, a capital's first one stays */
static int cased(char *o, const char *t, int small)
{
    int n = put(o, t);
    for (int i = !small; i < n; i++) if (o[i] >= 'A' && o[i] <= 'Z') o[i] = (char)(o[i] + 32);
    return n;
}

static int punctuation(unsigned cp, char *o)     /* U+2000 .. U+2BFF, and what stands alone below it */
{
    if (cp <= 0x200a || cp == 0x202f || cp == 0x205f) return one(o, ' ');
    if (cp <= 0x200f || (cp >= 0x2028 && cp <= 0x202e) || (cp >= 0x2060 && cp <= 0x206f)) return 0;      /* no width, and which way to write */
    if (cp <= 0x2015 || cp == 0x2022 || cp == 0x2212 || cp == 0x2500) return one(o, '-');
    if ((cp >= 0x2018 && cp <= 0x201b) || cp == 0x2032 || cp == 0x2039 || cp == 0x203a) return one(o, '\'');
    if ((cp >= 0x201c && cp <= 0x201f) || cp == 0x2033) return one(o, '"');
    if (cp == 0x2026) return put(o, "...");
    if (cp == 0x20ac) return put(o, "EUR");
    if (cp == 0x2044 || cp == 0x2215) return one(o, '/');
    if (cp == 0x2116) return put(o, "No");
    if (cp == 0x2605 || cp == 0x2606) return one(o, '*');
    if (cp >= 0x2190) return 0;                  /* arrows, signs, hearts: nothing to read */
    return cp == 0x2122 ? 0 : one(o, '?');
}

int brw_letters(unsigned cp, char o[LETTERS_MOST])
{
    if (cp < 0x20) return one(o, ' ');
    if (cp < 0x7f) return one(o, (int)cp);
    if (cp < 0xc0) {
        if (cp < 0xa0) return one(o, '?');
        if (cp == 0xad || cp == 0xa9 || cp == 0xae) return 0;    /* soft hyphen, (c), (r) */
        return one(o, cp == 0xa0 ? ' ' : cp == 0xab || cp == 0xbb ? '"' : cp == 0xb4 ? '\'' : cp == 0xb7 ? '-' : cp == 0xb2 ? '2' : cp == 0xb3 ? '3' : cp == 0xb9 ? '1' : '?');
    }
    if (cp <= 0xff) return one(o, cp == 0xd7 ? 'x' : (int)cp);
    if (cp < 0x180) return cp == 0x152 || cp == 0x132 ? put(o, cp == 0x152 ? "OE" : "IJ") : cp == 0x153 || cp == 0x133 ? put(o, cp == 0x153 ? "oe" : "ij") : one(o, LATIN_A[cp - 0x100]);
    if (cp >= 0x300 && cp < 0x370) return 0;     /* accents of their own */
    if (cp == 0x1a0 || cp == 0x1a1) return one(o, cp & 1 ? 'o' : 'O');
    if (cp == 0x1af || cp == 0x1b0) return one(o, cp & 1 ? 'U' : 'u');
    if (cp >= 0x218 && cp <= 0x21b) return one(o, "SsTt"[cp - 0x218]);
    if (cp >= 0x1ea0 && cp <= 0x1ef9) {          /* Vietnamese: a capital, then the small one */
        const int c = cp < 0x1eb8 ? 'A' : cp < 0x1ec8 ? 'E' : cp < 0x1ecc ? 'I' : cp < 0x1ee4 ? 'O' : cp < 0x1ef2 ? 'U' : 'Y';
        return one(o, cp & 1 ? c + 32 : c);
    }
    if (cp == 0x1e9e) return put(o, "SS");
    if (cp >= 0x410 && cp < 0x450) return cased(o, CYR[(cp - 0x410) & 31], cp >= 0x430);
    if ((cp >= 0x400 && cp < 0x410) || (cp >= 0x450 && cp < 0x460)) return cased(o, CYR2[cp & 15], cp >= 0x450);
    if (cp == 0x490 || cp == 0x491) return one(o, cp & 1 ? 'g' : 'G');
    if (cp >= 0x391 && cp <= 0x3a9 && cp != 0x3a2) return cased(o, GREEK[cp - 0x391], 0);
    if (cp >= 0x3b1 && cp <= 0x3c9) return cased(o, GREEK[cp - 0x3b1], 1);
    if ((cp >= 0x386 && cp <= 0x390) || (cp >= 0x3aa && cp <= 0x3b0) || (cp >= 0x3ca && cp <= 0x3ce)) {       /* with an accent */
        static const char CAP[] = "A?EII?O?YO", LOW[] = "IYaeiiy", END[] = "iyoyo";
        return one(o, cp == 0x390 ? 'i' : cp < 0x390 ? CAP[cp - 0x386] : cp < 0x3b1 ? LOW[cp - 0x3aa] : END[cp - 0x3ca]);
    }
    if (cp >= 0x30a1 && cp <= 0x30f6) cp -= 0x60;
    if (cp >= 0x3041 && cp <= 0x3096) return put(o, KANA[cp - 0x3041]);
    if (cp == 0x3000 || cp == 0x30fb) return one(o, ' ');
    if (cp == 0x30fc || cp == 0x3099 || cp == 0x309a) return 0;                  /* a long vowel; voice marks of their own */
    if (cp >= 0x3001 && cp <= 0x3011) return one(o, cp == 0x3001 ? ',' : cp == 0x3002 ? '.' : cp & 1 ? ')' : '(');        /* 3008 ( .. 3011 ) */
    if (cp >= 0xac00 && cp <= 0xd7a3) {
        const unsigned s = cp - 0xac00;
        int n = put(o, HAN_L[s / 588]);
        n += put(o + n, HAN_V[s % 588 / 28]);
        return n + put(o + n, HAN_T[s % 28]);
    }
    if (cp >= 0xff01 && cp <= 0xff5e) return one(o, (int)(cp - 0xff01 + 0x21));  /* ASCII as wide as a Japanese character */
    if (cp >= 0x2000 && cp < 0x2c00) return punctuation(cp, o);
    if (cp == 0xfeff || (cp >= 0xfe00 && cp <= 0xfe0f) || (cp >= 0x1f000 && cp < 0x1fb00) || (cp >= 0xe0000 && cp < 0xe0100)) return 0;     /* emoji and their parts */
    return one(o, '?');
}

static int small_y(unsigned cp) { if (cp >= 0x30a1) cp -= 0x60; return cp == 0x3083 || cp == 0x3085 || cp == 0x3087; }

size_t brw_font_text(char *out, size_t cap, const char *u8, size_t n)
{
    size_t o = 0; char w[LETTERS_MOST];
    const unsigned char *s = (const unsigned char *)u8, *e = s + n;
    while (s < e && *s && o + 1 < cap) {
        unsigned cp; int k;
        if (*s < 0x80) { out[o++] = (char)(*s < 32 ? ' ' : *s < 0x7f ? *s : '?'); s++; continue; }
        if ((*s & 0xe0) == 0xc0) { cp = *s & 31; k = 2; }
        else if ((*s & 0xf0) == 0xe0) { cp = *s & 15; k = 3; }
        else if ((*s & 0xf8) == 0xf0) { cp = *s & 7; k = 4; }
        else { cp = '?'; k = 1; }
        for (int i = 1; i < k; i++) {
            if (s + i >= e || (s[i] & 0xc0) != 0x80) { cp = '?'; k = i; break; }
            cp = cp << 6 | (s[i] & 63);
        }
        s += k;
        int m = brw_letters(cp, w), from = 0;
        if (m == 2 && o >= 2 && out[o - 1] == 'i' && small_y(cp)) {              /* "ki" and a small "ya": kya; "shi": sha */
            const int soft = out[o - 2] == 'h' || out[o - 2] == 'j';
            o--; from = soft;
        }
        if (o + (size_t)(m - from) >= cap) break;
        memcpy(out + o, w + from, (size_t)(m - from)); o += (size_t)(m - from);
    }
    out[o] = 0;
    return o;
}

int brw_find_letter(unsigned char c)
{
    static const char BASE[] = "AAAAAAACEEEEIIIIDNOOOOO OUUUUYTSAAAAAAACEEEEIIIIDNOOOOO OUUUUYTY";      /* U+00C0 .. U+00FF */
    if (c >= 'a' && c <= 'z') return c - 32;
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return c;
    if (c >= 0xc0) return BASE[c - 0xc0];
    return c == '\'' || c == '`' || c == '?' ? 0 : ' ';
}
