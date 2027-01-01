/* radio_pick.c -- ExtendRR: which song comes next. See radio_pick.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdlib.h>
#include <string.h>
#include "../browse/best.h"
#include "radio_pick.h"
#include "radio_title.h"

/* The rules, in the order in which they are given up. A song breaks some of them; the last one it breaks is how far
 * one has to go for it, and the nearest song wins. The vibe opens first (SAME VIBE only), then the mix gets worse. */
static const struct { const char *name, *why; } RULE[RULES] = {
    [RULE_NONE]   = { "none",                  "" },
    [RULE_CLOSE]  = { "close to the last ones", "" },
    [RULE_LISTS]  = { "a playlist beside them", "" },
    [RULE_ROUND]  = { "keys that move on",     "" },
    [RULE_NEAR]   = { "2.5 % of tempo",        "" },
    [RULE_GENRE]  = { "their genre",           "" },
    [RULE_ARTIST] = { "another artist",        "same artist again" },
    [RULE_STAY]   = { "the same key",          "key next to it" },
    [RULE_KEY]    = { "a key that mixes",      "another key" },
    [RULE_SONG]   = { "not a remix of it",     "a remix of one before" },
    [RULE_FAR]    = { "4 % of tempo",          "another tempo" },
    [RULE_WAY]    = { "faster / slower",       "" },
    [RULE_REACH]  = { "within the slider",     "another tempo" },
    [RULE_SONGS]  = { "SONGS",                 "from all songs" },
    [RULE_PLACE]  = { "PLAY",                  "more like it" },
    [RULE_FRESH]  = { "not twice",             "played before" },
};
#define BIT(r) (1u << (r))
const char *pick_rule(int r) { return RULE[r].name; }

#define NEAR      250                    /* close to the tempo: 2.5 % */
#define FAR       400                    /* a mix nobody minds: 4 % */
#define STEP      6                      /* faster / slower: 0.6 % with every song */
#define VIBE      3                      /* what counts beside the DJ's own last song: the last three */
#define CLOSE(most) ((most) / 8)         /* a link above it is close */
/* what counts for and against a song, in the points of mixes.h MIX_WEIGHTS: 10 = 1 % of tempo */
#define W_VIBE    60                     /* sharing nothing */
#define W_LIST(since) (1 + 16 / (4 + (since)))       /* the list the DJ came from: at first five times as much as another, then less with every song */
#define W_LINE    5                      /* each 1 % away from the tempo of the evening (pick_past.home), beside the 10 for the step itself; FASTER and SLOWER the other way round */
#define W_AGAIN   20                     /* the same key a third time; 40 the fourth */
#define W_ROUND   20                     /* each step on the wheel beyond two from the key three songs ago; half of it beyond three from six songs ago */
#define W_BOOST   60                     /* two of those within six songs */
#define W_CLASH   60                     /* keys that do not mix, and 5 for each step between them */
#define W_NOKEY   45                     /* less sure than a good fit, better than a poor one (best.c) */
enum { W_STARS = 6, W_PLAYED = 3, W_COLOUR = 5, W_AFTER = 40 };         /* for it: starred, played before, the colour of the one that is on; the most that HISTORY gives */
#define W_PLUS    (W_STARS + W_PLAYED + W_COLOUR + W_AFTER)
#define W_JUMP    2000                   /* a jump, and then the key does not fit either */
#define W_LONE    300                    /* a jump to a tempo where the evening cannot stay */
#define LONE      16                     /* and that is one with less than a 16th of the songs that are around the best filled one */
#define SIT_OUT   7                      /* of 8 songs so many sit out each time, by chance: it is one of the best, not always the same */
#define W_OUT     200
#define W_LUCK    20                     /* and up to 2 % of tempo more or less do not count: all of it is close enough (NEAR) */
#define UNFIT     40000u                 /* no BPM, or one that the slider does not reach */

/* ---------------------------------- genres --------------------------------- */
/* Words in a tag, the first line that has one counts. A '*' ends the start of a word. A tag with none of them is a
 * genre of its own. */
static const struct { const char *name, *words; } FAMILY[] = {
    { "ROCK",          "rock|metal|punk|indie|grunge" },
    { "DRUM & BASS",   "drum bass|drum n bass|drum and bass|dnb|d b|d n b|jungle|neuro*|liquid" },
    { "DUBSTEP",       "dubstep|brostep|riddim|140" },
    { "HARD DANCE",    "hardcore|hardstyle|hard dance|gabber|frenchcore|hardtek" },
    { "MELODIC",       "melodic|progressive" },
    { "TRANCE",        "trance|psy*|goa" },
    { "GARAGE & BASS", "garage|ukg|2 step|bassline|grime" },
    { "HOUSE",         "house|deep tech|jackin" },
    { "TECHNO",        "techno|industrial|minimal|hypnotic" },
    { "HIP HOP",       "hip hop|hiphop|rap|trap" },
    { "R&B",           "r b|rnb|r n b|rb" },
    { "GARAGE & BASS", "bass" },
    { "BREAKS",        "break*" },
    { "ELECTRO",       "electro" },
    { "DOWNTEMPO",     "ambient|downtempo|chill*|trip hop|lo fi|lofi|lounge|atmospheric" },
    { "DISCO & FUNK",  "disco|funk*|soul|boogie" },
    { "REGGAE & DUB",  "reggae|dub|dancehall|ska" },
    { "LATIN",         "latin*|salsa|reggaeton|bachata|cumbia|merengue|baile" },
    { "AFRO",          "afro*|amapiano" },
};
static unsigned char low(unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int letter(unsigned char c) { return c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
static int has_word(const char *text, const char *words)     /* text: " lower case and single spaces " */
{
    for (; *words; words += *words == '|') {
        size_t n = strcspn(words, "|"), k = n - (words[n - 1] == '*');
        for (const char *p = text; (p = strchr(p, ' ')); p++) if (!strncmp(p + 1, words, k) && (k < n || p[1 + k] == ' ')) return 1;
        words += n;
    }
    return 0;
}
void pick_genre(const char *tag, char name[PICK_NAME])
{
    char t[128]; size_t n = 1, k = 0; int letters = 0;
    t[0] = ' ';
    for (; *tag && n < sizeof t - 2; tag++) {
        unsigned char c = low((unsigned char)*tag);
        if (letter(c)) t[n++] = (char)c; else if (t[n - 1] != ' ') t[n++] = ' ';
    }
    if (t[n - 1] != ' ') t[n++] = ' ';
    t[n] = 0;
    memset(name, 0, PICK_NAME);
    for (unsigned i = 0; i < sizeof FAMILY / sizeof *FAMILY; i++) if (has_word(t, FAMILY[i].words)) { strcpy(name, FAMILY[i].name); return; }
    for (const char *p = t + 1; *p && k < PICK_NAME - 1; p++) {          /* its own name, as many whole letters as fit */
        if (((unsigned char)*p & 0xc0) != 0x80) {
            size_t more = (unsigned char)*p < 0xc0 ? 1 : (unsigned char)*p < 0xe0 ? 2 : (unsigned char)*p < 0xf0 ? 3 : 4;
            if (++letters > PICK_LETTERS || k + more > PICK_NAME - 1) break;
        }
        int small = (*p >= 'a' && *p <= 'z') || (k && (unsigned char)name[k - 1] == 0xc3 && (unsigned char)*p >= 0xa0 && (unsigned char)*p <= 0xbe);
        name[k++] = (char)(small ? *p - 32 : *p);
    }
    while (k && name[k - 1] == ' ') name[--k] = 0;
}

/* ---------------------------------- a stick -------------------------------- */
#define TAGS 512
struct pick_tags { struct { char name[PICK_NAME]; uint32_t songs; } t[TAGS]; int n; uint32_t seen[256]; uint16_t is[256]; uint16_t *of; };      /* seen: tags met last, by hash; of: each song's, from 1 */

#define H0 2166136261u
static uint32_t hash(uint32_t h, const char *s, size_t n)    /* letters and digits only, capitals or not */
{
    for (size_t i = 0; i < n && s[i]; i++) if (letter(low((unsigned char)s[i]))) h = (h ^ low((unsigned char)s[i])) * 16777619u;
    return h;
}
static uint32_t name_of(const char *s) { uint32_t h = hash(H0, s, (size_t)-1); return h == H0 ? 0 : h | 1u; }
uint32_t pick_what(const char *title, const char *artist) { uint32_t t = name_of(title); return t ? hash(t * 31u, artist, (size_t)-1) | 1u : 0; }

int pick_begin(pick_lib *l, uint32_t songs, uint32_t lists, uint32_t entries)
{
    memset(l, 0, sizeof *l);
    l->cap = songs; l->lcap = lists; l->ecap = entries;
    l->song = malloc((songs + 1) * sizeof *l->song); l->list = malloc((lists + 1) * sizeof *l->list); l->entry = malloc((entries + 1) * sizeof *l->entry);
    l->link = malloc((songs + 1) * sizeof *l->link); l->place = malloc((songs + 1) * sizeof *l->place);
    if ((l->tags = calloc(1, sizeof *l->tags))) l->tags->of = malloc((songs + 1) * sizeof *l->tags->of);
    return l->song && l->list && l->entry && l->link && l->place && l->tags && l->tags->of;
}
void pick_own(pick_lib *l, const uint32_t *id, uint32_t n)
{
    free(l->own); l->own = n ? malloc(n * sizeof *l->own) : NULL; l->owns = 0;
    for (uint32_t i = 0; l->own && i < n; i++) { int s = pick_find(l, id[i]); if (s >= 0) l->own[l->owns++] = (uint32_t)s; }
}
void pick_free(pick_lib *l)
{
    free(l->own); free(l->song); free(l->list); free(l->entry); free(l->link); free(l->place);
    if (l->tags) free(l->tags->of);
    free(l->tags);
    memset(l, 0, sizeof *l);
}
static uint16_t tag_of(struct pick_tags *t, const char *tag)
{
    uint32_t h = hash(H0, tag, (size_t)-1), at = (h ^ h >> 16) & 255;
    if (h == H0) return 0;
    if (t->seen[at] != h) {
        char name[PICK_NAME]; int i = 0;
        pick_genre(tag, name);
        while (i < t->n && strcmp(t->t[i].name, name)) i++;
        if (i == TAGS) return 0;                             /* more genres than anybody has: as if it had none */
        if (i == t->n) memcpy(t->t[t->n++].name, name, PICK_NAME);
        t->seen[at] = h; t->is[at] = (uint16_t)(i + 1);
    }
    t->t[t->is[at] - 1].songs++;
    return t->is[at];
}
void pick_add(pick_lib *l, uint32_t id, const char *path, const char *title, const char *artist, const char *genre, uint32_t bpm_x100, int key, int stars, int played)
{
    const char *dir = strrchr(path, '/');
    if (l->n == l->cap) return;
    pick_song *s = &l->song[l->n];
    *s = (pick_song){ .id = id, .what = pick_what(title, artist), .artist = name_of(artist), .bpm = bpm_x100 < 2000 || bpm_x100 > 65535 ? 0 : (uint16_t)bpm_x100,
                      .key = (int8_t)(key < 0 || key > 23 ? -1 : key), .stars = stars > 0, .played = played > 0 };
    if (!s->what) s->what = hash(H0, path, (size_t)-1) | 1u;
    s->tune = s->what;
    if (dir) s->folder = hash(H0, path, (size_t)(dir - path)) | 1u;
    l->tags->of[l->n++] = tag_of(l->tags, genre);
}
void pick_add_list(pick_lib *l, uint32_t id, const uint32_t *song, uint32_t n, int by_hand)
{
    if (l->lists == l->lcap || n > l->ecap - l->entries) return;
    pick_list *p = &l->list[l->lists++];
    *p = (pick_list){ id, l->entries, 0, by_hand != 0, LIST_NOTHING };
    for (uint32_t i = 0; i < n; i++) if (song[i] < l->n) { l->entry[l->entries++] = song[i]; p->n++; }
}
int pick_find(const pick_lib *l, uint32_t id)
{
    for (uint32_t i = 0; id && i < l->n; i++) if (l->song[i].id == id) return (int)i;
    return -1;
}

/* how much it says that n of the stick's songs have something in common: 16 for each time the stick has to be halved
 * to get there, 0 = all of them have it */
static uint32_t rare(const pick_lib *l, uint32_t n)
{
    uint32_t k = 0, x = n && n < l->n ? (l->n << 8) / n : 256;           /* a library holds at most 100000 (browse.c MAX_TRACKS) */
    for (; x >= 512; x >>= 1) k++;
    return 16 * k + (x - 256) / 16;
}
/* A song without a genre takes that of its playlists, if more than half of what they say is the same. The genres
 * beyond the ones to choose from count together: they can only say that it is none of those. */
static void missing_genres(pick_lib *l)
{
    struct { uint32_t now, best, all; } *v = calloc(l->n + 1, sizeof *v);
    if (!v) return;                                          /* then they stay unknown */
    memset(l->tags->of, 0, l->n * sizeof *l->tags->of);      /* from here on: the genre most of them say */
    for (int g = 0; g <= l->genres; g++) {
        for (uint32_t i = 0; i < l->lists; i++) {
            const uint32_t *e = l->entry + l->list[i].first; uint32_t n = l->list[i].n, same = 0, known = 0;
            for (uint32_t k = 0; k < n; k++) { int is = l->song[e[k]].genre; known += is != 0; same += g ? is == g : is > l->genres; }
            uint32_t says = same ? rare(l, n) * 16 * same / known : 0;
            for (uint32_t k = 0; says && k < n; k++) v[e[k]].now += says;
        }
        for (uint32_t s = 0; s < l->n; s++) {
            v[s].all += v[s].now;
            if (v[s].now > v[s].best) { v[s].best = v[s].now; l->tags->of[s] = (uint16_t)g; }
            v[s].now = 0;
        }
    }
    for (uint32_t s = 0; s < l->n; s++) {
        int g = l->tags->of[s];
        if (!l->song[s].genre && g && v[s].best * 2 > v[s].all) { l->song[s].genre = (uint8_t)g; l->in_genre[g]++; }
    }
    free(v);
}
static int shown(const char *name) { for (; *name; name++) if ((unsigned char)*name > 0xc3) return 0; return 1; }      /* our letters end with Latin-1 */
void pick_end(pick_lib *l)
{
    struct pick_tags *t = l->tags;
    uint32_t few = l->n / 50, keys = 0, stars = 0, played = 0;
    uint8_t is[TAGS + 1] = { 0 };
    int next = 1;
    few = l->few ? l->few : few < 12 ? 12 : few > 40 ? 40 : few;                         /* fewer songs than this are nothing to choose */
    for (int menu = 1; menu >= 0; menu--)                    /* those to choose from first, then the others; the biggest first */
        for (; next < 255 && (!menu || l->genres < PICK_GENRES); next++) {
            int k = -1;
            for (int i = 0; i < t->n; i++) if (!is[i + 1] && t->t[i].songs && (!menu || (t->t[i].songs >= few && shown(t->t[i].name))) && (k < 0 || t->t[i].songs > t->t[k].songs)) k = i;
            if (k < 0) break;
            is[k + 1] = (uint8_t)next; l->in_genre[next] = t->t[k].songs;
            if (menu) memcpy(l->genre[l->genres++], t->t[k].name, PICK_NAME);
        }
    for (uint32_t s = 0; s < l->n; s++) {
        pick_song *o = &l->song[s];
        o->genre = t->of[s] && !is[t->of[s]] ? 255 : is[t->of[s]];
        keys += o->key >= 0; stars += o->stars; played += o->played;
    }
    l->keys = keys && keys >= l->n / 4; l->stars = stars >= few; l->plays = played && l->n - played >= few;
    for (uint32_t i = 0; i < l->lists; i++) l->list[i].kind = (uint8_t)best_kind(l, &l->list[i]);
    if (l->genres) missing_genres(l);
    free(t->of); free(t); l->tags = NULL;
}

/* ------------------------------ more about songs --------------------------- */
void pick_more(pick_lib *l, uint32_t s, const char *title, const char *artist, int secs, int colour)
{
    if (s >= l->n) return;
    pick_song *o = &l->song[s];
    o->secs = (uint16_t)(secs < 0 || secs > 65535 ? 0 : secs); o->colour = (uint8_t)colour;
    read_title(title, artist, &o->tune, &o->pairs);
    if (!o->tune) o->tune = o->what = o->id * 2654435761u | 1u;          /* "Track 01": every one is a song of its own */
}
static int alike(const pick_song *a, const pick_song *b)     /* the same recording: as long, as fast, and nearly the same name */
{
    int both = __builtin_popcount(a->pairs & b->pairs), one = __builtin_popcount(a->pairs), two = __builtin_popcount(b->pairs), less = one < two ? one : two;
    if (abs(a->secs - b->secs) > 1 || abs(a->bpm - b->bpm) > 10) return 0;
    return a->artist && a->artist == b->artist ? less >= 3 && both * 20 >= less * 17 : less >= 6 && both * 10 >= less * 9 && one - two < 5 && two - one < 5;
}
static uint32_t drawer(const pick_lib *l, uint32_t secs, uint32_t bpm) { return (secs * 211u + (bpm + 50) / 100) % l->n; }
void pick_same(pick_lib *l)                      /* l->link and l->place: the first song of each drawer, and the next one in it; from 1 */
{
    if (!l->n) return;
    memset(l->link, 0, l->n * sizeof *l->link);
    for (uint32_t s = 0; s < l->n; s++) {
        pick_song *o = &l->song[s];
        if (!o->secs || !o->bpm) continue;
        for (uint32_t d = 0; d < 3; d++) for (uint32_t k = l->link[drawer(l, o->secs + d - 1, o->bpm)]; k; k = l->place[k - 1]) if (l->song[k - 1].tune != o->tune && alike(&l->song[k - 1], o)) o->tune = l->song[k - 1].tune;
        uint32_t *in = &l->link[drawer(l, o->secs, o->bpm)];
        l->place[s] = *in; *in = s + 1;
    }
}
void pick_after(pick_lib *l, uint32_t s, int points)
{
    int i = 0;
    while (i < l->afters && l->after[i].s != s) i++;
    if (i == l->afters) { if (i == PICK_AFTER || s >= l->n) return; l->after[l->afters++].s = s; l->after[i].points = 0; }
    l->after[i].points += (uint32_t)points;
}

/* ------------------------------ what was played ---------------------------- */
static void mark(pick_lib *l, uint32_t what, int at)         /* with all its versions */
{
    uint32_t tune = 0;
    for (uint32_t s = 0; s < l->n && !tune; s++) if (l->song[s].what == what) tune = l->song[s].tune;
    for (uint32_t s = 0; s < l->n; s++) if (l->song[s].what == what || (tune && l->song[s].tune == tune)) l->song[s].used = (uint16_t)at;
}
void pick_again(pick_lib *l, const pick_past *a)
{
    for (uint32_t s = 0; s < l->n; s++) l->song[s].used = 0;
    for (int i = 0; i < a->nheard; i++) mark(l, a->heard[i], i + 1);
}
void pick_heard(pick_lib *l, pick_past *a, uint32_t what)
{
    if (!what || (a->nheard && a->heard[a->nheard - 1] == what)) return;
    int full = a->nheard == PICK_HEARD;                      /* after about 60 hours: the first ones may come again */
    if (full) { a->nheard -= 100; memmove(a->heard, a->heard + 100, (size_t)a->nheard * sizeof *a->heard); }
    a->heard[a->nheard++] = what;
    if (full) pick_again(l, a); else mark(l, what, a->nheard);
}
static int off_by(uint32_t bpm, uint32_t home) { return home ? (int)((int64_t)bpm * 10000 / home) - 10000 : 0; }      /* 0.01 % */
void pick_plays(pick_lib *l, pick_past *a, const pick_want *w, uint32_t id, int by_hand)
{
    int s = pick_find(l, id), off;
    if (by_hand) { a->seed = id; a->since = 0; } else a->since++;
    if (a->last[0] != id) { memmove(a->last + 1, a->last, sizeof a->last - sizeof *a->last); a->last[0] = id; }
    if (s < 0) return;
    pick_heard(l, a, l->song[s].what);
    if (!l->song[s].bpm) return;
    off = off_by(l->song[s].bpm, a->home);
    if (by_hand || !a->home || off > NEAR || off < -NEAR) { a->home = l->song[s].bpm; return; }        /* from here on, then */
    if (w->order == ORDER_FASTER && a->home < a->hi) { a->home += a->home * STEP / 1000; if (a->home > a->hi) a->home = a->hi; }
    if (w->order == ORDER_SLOWER && a->home > a->lo) { a->home -= a->home * STEP / 1000; if (a->home < a->lo) a->home = a->lo; }
}

/* ------------------------------- the next song ----------------------------- */
struct span { uint32_t lo, hi; };                /* BPM x 100 */
struct ask {
    int cur, at[PICK_LAST], seed, vibes;         /* places, -1 = not known: the last songs, the DJ's own; vibes: the vibe opens step by step */
    uint32_t rules, vibe, most, want, line;      /* want: the tempo it has to match; line: that of the evening */
    struct span near, even, both, far, fits[6];  /* own tempos that need no more than NEAR, also from the line, and than FAR if the slider does the other thing (pick_want.stays); than FAR; that the slider brings to want or to what is heard, as it is, at half or at twice of it */
    uint8_t lone[256];                           /* by BPM: hardly any song of what PLAY offers is near it, so the evening cannot stay there */
    uint16_t key[25]; uint8_t rel[25], stray[25];            /* by key, 24 = not known: what it costs, and how it fits: MIX_, MIX_RELS = it does not; stray: RULE_ROUND */
};

/* what every song has in common with those the vibe is made of: l->link (l->place is used on the way), and how close that is: near. Returns the highest */
static uint32_t links(pick_lib *l, const pick_past *a, const struct ask *q)
{
    int of[VIBE + 1], n = 0; uint32_t most = 0, alone, mix[256] = { 0 }, all = 0; uint8_t kin[256] = { 0 };      /* mix: the genres of it, of `all`; kin: more than a sixth of it, or that of a song itself */
    for (int i = 0; i <= VIBE; i++) {
        int s = i ? q->at[i - 1] : q->seed, k = 0;
        while (k < n && of[k] != s) k++;
        if (s >= 0 && k == n) of[n++] = s;
    }
    alone = (1u << n) - 1;                                   /* those that are in no list */
    memset(l->link, 0, l->n * sizeof *l->link);
    for (uint32_t i = 0; i < l->lists; i++) {
        const uint32_t *e = l->entry + l->list[i].first; uint32_t in = 0, len = l->list[i].n;
        for (uint32_t k = 0; k < len; k++) for (int j = 0; j < n; j++) in |= (uint32_t)(e[k] == (uint32_t)of[j]) << j;
        uint32_t w = in ? rare(l, len) : 0;                  /* once, however many of them are in it: else it would never leave the list again */
        if (!w) continue;
        if (of[0] == q->seed && in & 1) w *= W_LIST(a->since);
        for (uint32_t k = 0; k < len; k++) { l->link[e[k]] += w; mix[l->song[e[k]].genre] += 256 / len + 1; }
        all += 256 + len; alone &= ~in;
    }
    for (int j = 0; j < n; j++) {
        const pick_song r = l->song[of[j]]; uint32_t artist = 0, folder = 0;
        for (uint32_t s = 0; s < l->n; s++) { artist += l->song[s].artist == r.artist; folder += l->song[s].folder == r.folder; }
        artist = r.artist ? rare(l, artist) / 2 : 0; folder = r.folder ? rare(l, folder) / 2 : 0;      /* half: a folder is often just the artist's */
        for (uint32_t s = 0; s < l->n; s++) l->link[s] += (l->song[s].artist == r.artist ? artist : 0) + (l->song[s].folder == r.folder ? folder : 0);
        if (alone >> j & 1) { mix[r.genre] += 256; all += 256; }
        kin[r.genre] = 1;
    }
    for (int g = 0; g < 256; g++) { kin[g] |= mix[g] * 6 > all; mix[g] = g && g < 255 && mix[g] ? rare(l, l->in_genre[g]) * (uint32_t)n * mix[g] / all : 0; }
    kin[0] = kin[255] = 0;                                   /* not known, and several: they say nothing */
    int any = 0; for (int g = 1; g < 255; g++) any |= kin[g];
    for (uint32_t s = 0; s < l->n; s++) l->link[s] += mix[l->song[s].genre];
    memset(l->place, 0, l->n * sizeof *l->place);            /* and a playlist is close when its songs are: that is the way from one to the next */
    for (uint32_t i = 0; i < l->lists; i++) {
        const uint32_t *e = l->entry + l->list[i].first; uint32_t len = l->list[i].n, sum = 0;
        for (uint32_t k = 0; k < len; k++) sum += l->link[e[k]];
        for (uint32_t k = 0; sum && rare(l, len) && k < len; k++) l->place[e[k]] += sum / len;
    }
    for (uint32_t s = 0; s < l->n; s++) l->link[s] += l->place[s] / 2;
    for (int j = 0; j < n; j++) l->link[of[j]] = 0;          /* they are what it is about, not the answer */
    for (uint32_t s = 0; s < l->n; s++) if (l->link[s] > most) most = l->link[s];
    for (uint32_t s = 0; s < l->n; s++) l->song[s].near = !most || l->link[s] > CLOSE(most) ? VIBE_CLOSE : !any || kin[l->song[s].genre] ? VIBE_GENRE : VIBE_ALL;
    for (uint32_t i = 0; i < l->lists; i++) {                /* beside them: one in eight of its songs is close */
        const uint32_t *e = l->entry + l->list[i].first; uint32_t len = l->list[i].n, close = 0;
        if (!rare(l, len)) continue;
        for (uint32_t k = 0; k < len; k++) close += l->song[e[k]].near == VIBE_CLOSE;
        for (uint32_t k = 0; close * 8 >= len && k < len; k++) if (l->song[e[k]].near > VIBE_LISTS) l->song[e[k]].near = VIBE_LISTS;
    }
    return most;
}
/* where a song stands in what PLAY offers, from 1; 0 = not in it: l->place. Returns 0 when it offers nothing */
static uint32_t places(pick_lib *l, const pick_want *w)
{
    uint32_t any = 0;
    memset(l->place, 0, l->n * sizeof *l->place);
    if (w->play == PLAY_LIST) { for (uint32_t k = l->owns; k-- > 0; ) l->place[l->own[k]] = k + 1; return l->owns; }
    for (uint32_t s = 0; s < l->n; s++) if (w->play != PLAY_GENRE || l->song[s].genre == w->genre) { l->place[s] = s + 1; any++; }
    return any;
}
static int wanted(const pick_song *s, const pick_want *w) { return w->songs == SONGS_STARRED ? s->stars : w->songs == SONGS_NEW ? !s->played : 1; }
static int by_bpm(uint32_t bpm) { return bpm < 25600 ? (int)(bpm / 100) : 255; }
/* The tempo of what PLAY offers, without the slowest and the fastest tenth: FASTER and SLOWER stay in there */
static void range(const pick_lib *l, pick_past *a, const pick_want *w, struct ask *q)
{
    uint32_t at[256] = { 0 }, n = 0, k = 0, crowd = 0;
    for (uint32_t s = 0; s < l->n; s++) if (l->place[s] && l->song[s].bpm && wanted(&l->song[s], w) && (w->play != PLAY_VIBE || l->song[s].near < VIBE_ALL)) { at[by_bpm(l->song[s].bpm)]++; n++; }
    for (int pass = 0; pass < 2 && w->play != PLAY_LIST; pass++) for (int i = 2; i < 254; i++) {
        const uint32_t near = at[i - 2] + at[i - 1] + at[i] + at[i + 1] + at[i + 2];
        if (!pass) { if (near > crowd) crowd = near; } else q->lone[i] = near * LONE < crowd;
    }
    a->lo = a->hi = a->home;
    for (uint32_t i = 0; n && i < 256; k += at[i++]) {
        if (k <= n / 10 && k + at[i] > n / 10) a->lo = i * 100;
        if (k <= n * 9 / 10 && k + at[i] > n * 9 / 10) a->hi = i * 100;
    }
}
static uint32_t chance(pick_past *a, uint32_t below)
{
    if (!a->rnd || !below) return 0;
    a->rnd ^= a->rnd << 13; a->rnd ^= a->rnd >> 17; a->rnd ^= a->rnd << 5;
    return a->rnd % below;
}
static struct span within(uint32_t want, int by)             /* own tempos that need at most `by`, 0.01 %, to become want */
{
    if (!want) return (struct span){ 1, 0 };
    return (struct span){ (want * 10000u + 9999 + (uint32_t)by) / (10000u + (uint32_t)by), by >= 10000 ? 0xffffffffu : want * 10000u / (10000u - (uint32_t)by) };
}
static int inside(const struct span *r, uint32_t bpm) { return bpm >= r->lo && bpm <= r->hi; }
static int steps(int a, int b) { int d = (b / 2 - a / 2 + 12) % 12; return d > 6 ? 12 - d : d; }         /* on the wheel */
/* Keys as a DJ moves them: the same, its relative, one step on; two up for energy now and then. Not the same one for ever, and not
 * away over the wheel in three songs. It is one table for the whole search */
static void keys(const pick_lib *l, const pick_want *w, struct ask *q)
{
    int last[PICK_LAST], run = 0, boosts = 0;
    for (int i = 0; i < PICK_LAST; i++) last[i] = q->at[i] < 0 ? -1 : l->song[q->at[i]].key;
    if (w->key == KEY_ANY) last[0] = -1;
    while (run < PICK_LAST && last[run] == last[0]) run++;
    for (int i = 1; i < PICK_LAST; i++) boosts += last[i - 1] >= 0 && last[i] >= 0 && mix_relation(last[i], last[i - 1], 0) == MIX_BOOST;
    for (int k = 0; k <= 24; k++) {
        int rel = last[0] < 0 ? MIX_SAME : k == 24 ? MIX_NOKEY : mix_relation(last[0], k, 0), cost;
        if (last[0] < 0) cost = 0;
        else if (rel < 0) cost = W_CLASH + 5 * steps(last[0], k);
        else if (rel == MIX_NOKEY) cost = W_NOKEY;
        else {
            cost = MIX_WEIGHTS.key[rel] + (rel == MIX_BOOST && boosts ? W_BOOST : 0);
            if (w->key == KEY_MOVE) {
                if (rel == MIX_SAME && run > 1) cost += W_AGAIN * (run - 1);
                if (last[2] >= 0 && steps(last[2], k) > 2) cost += W_ROUND * (steps(last[2], k) - 2);
                if (last[5] >= 0 && steps(last[5], k) > 3) cost += W_ROUND / 2 * (steps(last[5], k) - 3);
                q->stray[k] = (rel == MIX_SAME && run > 2) || (rel == MIX_BOOST && boosts) || (last[2] >= 0 && steps(last[2], k) > 3);
            }
        }
        q->key[k] = (uint16_t)cost; q->rel[k] = (uint8_t)(rel < 0 ? MIX_RELS : rel);
    }
    if (last[0] >= 0) q->rules |= BIT(RULE_KEY) | BIT(w->key == KEY_STAY ? RULE_STAY : RULE_ROUND);
}
/* the rules song s breaks, of those that count */
static uint32_t breaks(const pick_lib *l, const pick_want *w, const struct ask *q, uint32_t s)
{
    const pick_song *o = &l->song[s]; const int rel = q->rel[o->key < 0 ? 24 : o->key];
    uint32_t bad = (l->place[s] ? 0 : BIT(RULE_PLACE)) | (o->used ? BIT(RULE_FRESH) : 0) | (wanted(o, w) ? 0 : BIT(RULE_SONGS));
    if (o->near > VIBE_CLOSE) bad |= BIT(RULE_CLOSE) | (o->near > VIBE_LISTS ? BIT(RULE_LISTS) : 0) | (o->near > VIBE_GENRE ? BIT(RULE_GENRE) : 0);
    for (int i = 0; i < PICK_LAST; i++) {
        const pick_song *p = q->at[i] < 0 ? NULL : &l->song[q->at[i]];
        if (p && o->artist && o->artist == p->artist) bad |= BIT(RULE_ARTIST);
        if (p && o->pairs && o->pairs == p->pairs) bad |= BIT(RULE_SONG);
    }
    if (rel >= MIX_NOKEY) bad |= BIT(RULE_KEY);
    if (q->stray[o->key < 0 ? 24 : o->key]) bad |= BIT(RULE_ROUND);
    if (rel != MIX_SAME && rel != MIX_RELATIVE) bad |= BIT(RULE_STAY);
    if (!inside(&q->near, o->bpm) || !inside(&q->even, o->bpm) || !inside(&q->both, o->bpm)) bad |= BIT(RULE_NEAR);
    if (!inside(&q->far, o->bpm)) {
        int at = 0, heard = 3; bad |= BIT(RULE_FAR);
        while (at < 3 && !inside(&q->fits[at], o->bpm)) at++;
        while (heard < 6 && !inside(&q->fits[heard], o->bpm)) heard++;
        if (!o->bpm || at == 3 || (w->heard && heard == 6)) bad |= BIT(RULE_REACH);
    } else if (w->heard && !inside(&q->fits[3], o->bpm)) bad |= BIT(RULE_REACH);
    if (q->line && (w->order == ORDER_FASTER ? o->bpm * 100u < q->line * 99u : o->bpm * 100u > q->line * 101u)) bad |= BIT(RULE_WAY);
    /* A genre has a few songs far from its tempo. Those that mix are welcome, but better one jump to where it lives than from one stray to the next */
    if (w->play == PLAY_GENRE && bad & (BIT(RULE_KEY) | BIT(RULE_FAR)) & q->rules && q->lone[by_bpm(o->bpm)]) bad |= BIT(RULE_REACH);
    return bad & q->rules;
}
/* how far its own tempo has to be moved, 0.01 %: to the tempo, to half or to twice of it, whichever is nearest */
static int moved(uint32_t want, uint32_t bpm, int *twice)
{
    int best = 1 << 20; uint32_t to[3] = { want, want / 2, want * 2 };
    for (int i = 0; i < 3 && want && bpm; i++) { int by = off_by(to[i], bpm); if (abs(by) < abs(best)) { best = by; *twice = i; } }
    return best;
}
/* among songs that go equally far the lowest is next */
static uint32_t costs(const pick_lib *l, pick_past *a, const pick_want *w, const struct ask *q, uint32_t s)
{
    const pick_song *o = &l->song[s]; const uint32_t close = CLOSE(q->most);
    uint32_t cost = W_PLUS + ((uint32_t)o->used << 17), plus = 0;                 /* once everything was on: what is longest ago */
    if (q->vibe) cost += l->link[s] > close || !close ? q->vibe * (q->most - l->link[s]) / q->most : q->vibe + q->vibe / 2 * (close - l->link[s]) / close;      /* beyond what is close by its own measure: else all of it would be equally far */
    if (w->order == ORDER_ROW) return cost + (l->place[s] + l->n - (q->cur < 0 ? 0 : l->place[q->cur])) % (l->n + 1);
    if (w->order == ORDER_SHUFFLE) return cost + chance(a, 60000);
    if (chance(a, 8) >= 8 - SIT_OUT) cost += W_OUT;
    cost += q->key[o->key < 0 ? 24 : o->key] + chance(a, W_LUCK);
    if (o->stars) plus += W_STARS;
    if (o->played) plus += W_PLAYED;
    if (o->colour && q->cur >= 0 && l->song[q->cur].colour == o->colour) plus += W_COLOUR;
    for (int i = 0; i < l->afters; i++) if (l->after[i].s == s) plus += l->after[i].points < W_AFTER ? l->after[i].points : W_AFTER;
    if (q->want) {
        int twice = 0, by = abs(moved(q->want, o->bpm, &twice)), off = abs(off_by(o->bpm << (twice == 1) >> (twice == 2), q->line)), steady = w->order == ORDER_STEADY;
        const int clash = q->rel[o->key < 0 ? 24 : o->key] == MIX_RELS, lone = q->lone[by_bpm(o->bpm)];
        if (by > FAR) cost += (lone ? W_LONE : 0) + (clash ? W_JUMP : 0);
        if (lone && by <= 1600 && w->play == PLAY_GENRE && (clash || twice || by > FAR)) cost += UNFIT + W_JUMP;          /* breaks(): then rather the one jump */
        if (by > 1600) cost += UNFIT + (uint32_t)(by < 10000 ? by / 20 : 500);
        else cost += (uint32_t)(by * (steady ? 10 : W_LINE) + (off < 10000 ? off : 10000) * (steady ? W_LINE : 10)) / 100 + (twice ? MIX_WEIGHTS.octave : 0);
    }
    return cost - plus;
}
static int shares_list(const pick_lib *l, uint32_t s, int with)
{
    for (uint32_t i = 0; with >= 0 && i < l->lists; i++) {
        int me = 0, it = 0;
        for (uint32_t k = l->list[i].first; k < l->list[i].first + l->list[i].n; k++) { me |= l->entry[k] == s; it |= l->entry[k] == (uint32_t)with; }
        if (me && it && rare(l, l->list[i].n)) return 1;
    }
    return 0;
}
static const char *why(const pick_lib *l, const pick_want *w, const struct ask *q, uint32_t s, int gone, int tempo, int twice)
{
    static const char *const T[][2] = { { "after it in HISTORY", "after it in HISTORY" }, { "same playlist", "same playlist, key fits" }, { "same genre", "same genre, key fits" }, { "same tempo", "same tempo, key fits" }, { "near in tempo", "tempo and key fit" }, { "", "key fits" } };
    const uint8_t genre = q->cur < 0 ? 0 : l->song[q->cur].genre; const int fits = q->rules & BIT(RULE_KEY) && q->rel[l->song[s].key < 0 ? 24 : l->song[s].key] < MIX_NOKEY; int is = 5;
    if (gone == RULE_FAR && twice && abs(tempo) <= FAR) return twice == 1 ? "half the tempo" : "twice the tempo";
    if (gone == RULE_REACH && !twice && abs(tempo) <= FAR) gone = RULE_KEY;
    if (gone == RULE_WAY) return w->order == ORDER_FASTER ? "a little slower" : "a little faster";
    if (RULE[gone].why[0]) return RULE[gone].why;
    if (w->order >= ORDER_SHUFFLE) return w->order == ORDER_SHUFFLE ? "by chance" : "in order";
    for (int i = 0; i < l->afters; i++) if (l->after[i].s == s) is = 0;
    if (is && (shares_list(l, s, q->cur) || shares_list(l, s, q->seed))) is = 1;
    else if (is && genre && genre < 255 && genre == l->song[s].genre) is = 2;
    else if (is && q->want && abs(tempo) <= FAR) is = abs(tempo) <= 100 ? 3 : 4;
    return T[is][fits];
}
int pick_next(pick_lib *l, pick_past *a, const pick_want *want, pick_choice *c)
{
    struct ask q = { .seed = -1 }; pick_want ask = *want; const pick_want *w = &ask;
    int best = -1, far = RULES, mixes, out = 0; uint32_t least = 0, fit[VIBE_ALL + 1] = { 0 };
    if (!l->n) return 0;
    for (int i = 0; i < PICK_LAST; i++) q.at[i] = -1;
    for (uint32_t s = 0; s < l->n; s++) {
        const uint32_t id = l->song[s].id;
        for (int i = 0; i < PICK_LAST; i++) if (q.at[i] < 0 && a->last[i] == id) q.at[i] = (int)s;
        if (q.seed < 0 && a->seed == id) q.seed = (int)s;
    }
    q.cur = q.at[0];
    if (ask.play == PLAY_LIST) {                             /* the list has run out: on with songs like it, and mixed as they should be */
        for (uint32_t k = 0; k < l->owns; k++) out |= !l->song[l->own[k]].used;
        out = l->owns && !out;
        if (out && ask.order == ORDER_ROW) ask.order = ORDER_STEADY;
        if (out || !l->owns) ask.play = PLAY_VIBE;
    }
    if (ask.play == PLAY_GENRE && !(ask.genre && l->in_genre[ask.genre])) ask.play = PLAY_VIBE;
    mixes = w->order < ORDER_SHUFFLE;
    q.most = links(l, a, &q);
    q.rules = BIT(RULE_FRESH) | (places(l, w) ? BIT(RULE_PLACE) : 0) | (w->songs ? BIT(RULE_SONGS) : 0) | (w->order != ORDER_ROW ? BIT(RULE_ARTIST) | BIT(RULE_SONG) : 0);
    if (w->play == PLAY_VIBE) q.rules |= BIT(RULE_CLOSE) | BIT(RULE_LISTS) | BIT(RULE_GENRE);
    q.vibe = mixes && w->play != PLAY_ALL && q.most ? W_VIBE : 0;
    for (int k = 0; k <= 24; k++) q.rel[k] = MIX_SAME;
    /* What it has to match: the tempo that is heard, if it stays so; a song that Automix mixed in goes home to its own while the next one waits */
    const int reach = w->reach > 1600 ? 1600 : w->reach < 1 ? 1 : w->reach;
    q.want = w->heard && (w->stays || !a->since) ? w->heard : q.cur >= 0 && l->song[q.cur].bpm ? l->song[q.cur].bpm : a->home;
    if (mixes) {
        if (q.want && (!a->home || abs(off_by(q.want, a->home)) > NEAR)) a->home = q.want;        /* the evening goes on from here */
        q.line = a->home;
        range(l, a, w, &q);
        keys(l, w, &q);
        q.near = within(q.want, reach < NEAR ? reach : NEAR); q.even = within(q.line, NEAR); q.both = within(a->since && w->heard && q.cur >= 0 && l->song[q.cur].bpm ? w->stays ? l->song[q.cur].bpm : w->heard : q.want, FAR); q.far = within(q.want, reach < FAR ? reach : FAR);
        if (q.want) q.rules |= BIT(RULE_NEAR) | BIT(RULE_FAR) | BIT(RULE_REACH);
        if (a->home && ((w->order == ORDER_FASTER && a->home < a->hi) || (w->order == ORDER_SLOWER && a->home > a->lo))) q.rules |= BIT(RULE_WAY);
    } else {
        q.want = q.line = 0; q.near = q.even = q.both = q.far = (struct span){ 1, 0 };
        if (w->heard && w->order == ORDER_SHUFFLE) q.rules |= BIT(RULE_REACH);
    }
    for (int i = 0; i < 6; i++) { uint32_t to = i < 3 && q.want ? q.want : w->heard; q.fits[i] = within(i % 3 == 1 ? to / 2 : i % 3 == 2 ? to * 2 : to, reach); }
    for (uint32_t s = 0; s < l->n; s++) {
        const uint32_t bad = breaks(l, w, &q, s); const int gone = bad ? 31 - __builtin_clz(bad) : RULE_NONE;
        if (!(bad & ~(BIT(RULE_CLOSE) | BIT(RULE_LISTS) | BIT(RULE_ROUND) | BIT(RULE_GENRE)))) fit[l->song[s].near]++;
        if (gone > far) continue;
        const uint32_t cost = costs(l, a, w, &q, s);
        if (gone < far || cost < least) { far = gone; least = cost; best = (int)s; }
    }
    const pick_song *o = &l->song[best]; const uint32_t to = q.want ? q.want : w->heard; int twice = 0;
    *c = (pick_choice){ .id = o->id, .vibe = o->near, .tempo = to && o->bpm ? moved(to, o->bpm, &twice) : 0, .key = MIX_NOKEY };
    if (q.cur >= 0 && l->song[q.cur].key >= 0 && o->key >= 0) { int rel = mix_relation(l->song[q.cur].key, o->key, 0); c->key = (uint8_t)(rel < 0 ? MIX_RELS : rel); }
    for (int i = 0; i <= VIBE_ALL; i++) c->fit[i] = (uint16_t)(fit[i] < 65535 ? fit[i] : 65535);
    c->why = why(l, w, &q, (uint32_t)best, far, c->tempo, twice);
    c->given_up = (uint8_t)(out && far < RULE_PLACE ? RULE_PLACE : far);
    return 1;
}
