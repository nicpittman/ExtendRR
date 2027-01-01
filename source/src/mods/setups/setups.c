/* setups.c -- ExtendRR: profiles: many settings with one push, and back (see setups.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A profile is a list of names and values, as in ExtendRR.txt. Two are here as text, the DJ's own are files on the stick; all of these go
 * through the same reader, so a name or a value that is not known, or is of another version, is passed over and nothing else happens.
 * Two have no text. DEFAULT is how everything was when the unit was switched on (ExtendRR.txt, or as delivered), taken down once.
 * STOCK is each row on what the menu itself calls STOCK or OFF (set_state), so a new feature is in it without a line here.
 * Setting one does for each line what the menu does for its row (set_apply): it counts until power off, and ExtendRR.txt is not written.
 *
 * What is never in a profile, so that a push cannot start or stop anything:
 *   - what begins something: Radio, Automix, Beatmatching, the demos, the tests (NEVER);
 *   - what the player itself keeps after power off (the UTILITY settings), and what a switch on the unit says (Beat FX and its channel);
 *   - Deck 3 and the Groovebox while they sound, or are about to: then they stay as they are.
 * Lock settings (club_lock) goes last when it closes and first when it opens, else it would keep out the rest (set_locked).
 *
 * All on the menu thread, so the lists here have no lock.
 */
#include "../../core/xrr.h"
#include "../../core/features.h"
#include "../../platform/decks.h"
#include "../deckc/deckc.h"
#include "../../ask/live.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"
#include "setups.h"
#include "../../ask/busy.h"
#include "../samples/samples.h"

XRR_MAY_LACK(xrr_left_out_key);
XRR_MAY_LACK(xrr_deckc_now);
XRR_MAY_LACK(xrr_groove_on);
XRR_MAY_LACK(smp_options);    /* samples.c: read its settings again */

static const char *const NAME[SU_OWN] = { "DEFAULT", "STOCK", "CLUB", "MINIMAL" };
static const char *const FOR[SU_OWN] = {
    "Your settings from power-on.",
    "Stock screens and buttons. Song library, FLAC, Song rescue and logs stay on. SHIFT + MENU opens this menu.",
    "For a set in a club: warnings on, hot cues protected, demo and fun features off, settings locked.",
    "Both waveforms and little else. Two warnings stay on: Master in the red and Other deck empty.",
};
const char *su_name(int who) { return who < 0 ? "" : who < SU_OWN ? NAME[who] : su_own_name(who - SU_OWN); }
const char *su_for(int who)
{
    static char t[128];
    if (who < SU_OWN) return who < 0 ? "" : FOR[who];
    if (!su_own_is(who - SU_OWN)) return "Your own profile. Not made yet: use Save current settings.";
    snprintf(t, sizeof t, "Your own profile: the file %.60s in " SU_DIR " on the stick.", su_own_file(who - SU_OWN));
    return t;
}
static const char *const READY[SU_OWN] = {
    [SU_CLUB] =     "view = cdj view\ncdjview_air = on\ncdjview_key = on\nhotcue_protect = on\ntempo_guard = 30\nsafety_net = on\n"
                    "warn_next = on\nwarn_room = on\nwarn_red = on\nwarn_stick = on\n"
                    "demo = off\ninstant_sample = off\nrickroll_key = off\nvj_clip_sound = off\nclub_lock = locked\n",
    [SU_MINIMAL] =  "cdjview_look = waveforms\ncdjview_other = off\ncdjview_meter = step\ncdjview_phrase = off\ncdjview_bars = off\ncdjview_key = off\ncdjview_air = off\ncdjview_file = off\nbar_numbers = off\n"
                    "set_timer = off\npad_lights = off\nshift_help = off\nfx_chains = off\nfx_more = off\ninstant_sample = off\nrickroll_key = off\n"
                    "warn_next = on\nwarn_room = off\nwarn_red = on\nwarn_stick = off\nwarn_busy = off\n",
};
const char *su_ready(int who) { return who >= 0 && who < SU_OWN && READY[who] ? READY[who] : ""; }

/* ---- the settings by name ---- */
#include "setups_eq.h"                          /* EQ style: two styles, and OWN with its borders */
/* Rows without a name in ExtendRR.txt: they ask a module (ask/live.h). Their value is the word the menu shows */
static const struct { int live; const char *name; } LIVE[] = {
    { LV_WAVE, "waveform" }, { LV_CFX, "color_fx" }, { LV_LIST, "song_list" }, { LV_EXTRA, "replace_beat_fx" }, { LV_KEYS, "key_names" }, { LV_KEEP, "slip_after_load" },
    { LV_MODE, "brake_mode" }, { LV_VSA1, "brake_deck_1" }, { LV_VSA2, "brake_deck_2" }, { LV_JOG, "jog_adjust" }, { LV_EQ, "eq_style" },
    { LV_DECKS, "number_of_decks" }, { LV_AUXKNOB, "aux_knob" }, { LV_MICKNOB, "mic_eq_knobs" }, { LV_LIZARD, "instant_sample" },
    { LV_MINE, "color_fx_my_echo" }, { LV_MINE + 1, "color_fx_my_pitch" }, { LV_MINE + 2, "color_fx_my_noise" }, { LV_MINE + 3, "color_fx_my_filter" },
};
#define N_LIVE ((int)(sizeof LIVE / sizeof *LIVE))
/* Settings of a page that another file fills, so the menu's table does not have them */
#define SU_MORE SET_MOST                      /* above every row of the menu, within one uint16_t row ID */
static const struct { const char *key, *label, *choices, *def; } MORE[] = {
    { "sample_pad", "Sample pad", "off|on", "off" }, { "sample_key", "Sample pad key", "hot cue|slip loop|beat jump", "hot cue" }, { "sample_volume", "Sample volume", "50|75|100|125|150", "100" },
    { "sample_load_ends", "New song ends samples", "off|on", "on" }, { "sample_1", "Pad 1", "one shot|hold|beat", "one shot" }, { "sample_2", "Pad 2", "one shot|hold|beat", "one shot" },
    { "sample_3", "Pad 3", "one shot|hold|beat", "one shot" }, { "sample_4", "Pad 4", "one shot|hold|beat", "one shot" }, { "sample_5", "Pad 5", "one shot|hold|beat", "one shot" },
    { "sample_6", "Pad 6", "one shot|hold|beat", "one shot" }, { "sample_7", "Pad 7", "one shot|hold|beat", "one shot" }, { "sample_8", "Pad 8", "one shot|hold|beat", "one shot" },
    { "catch", "Empty pads catch", "off|on", "on" }, { "catch_lows", "Lows of loops", "auto|cut|full", "auto" },
};
#define N_MORE ((int)(sizeof MORE / sizeof *MORE))
_Static_assert(SU_MORE + sizeof MORE / sizeof *MORE <= SU_ITEMS, "a profile has room for every setting");
static const char *const NEVER[] = { "automix", "practice", "deckdemo", "decktest", "fullcheck", "profile", "find_savings", "headroom", "gfxtest", "inject_audit", "test_profile" };

static int own(int row) { return row >= SU_MORE; }
static int eq(int row) { return !own(row) && set_at(row)->live == LV_EQ; }
static const char *choices_of(int row) { return own(row) ? MORE[row - SU_MORE].choices : set_at(row)->choices; }
static const char *key_of(int row) { return own(row) ? MORE[row - SU_MORE].key : set_at(row)->key; }
static const char *live_name(int row)
{
    for (int i = 0; !own(row) && set_at(row)->live && i < N_LIVE; i++) if (LIVE[i].live == set_at(row)->live) return LIVE[i].name;
    return NULL;
}
static const char *name_of(int row)              /* its name in a profile; NULL = it is never in one */
{
    if (own(row)) return key_of(row);
    const setting *s = set_at(row);
    if (s->live) return live_name(row);
    if (!s->key[0] || s->fixed || !strcmp(s->choices, "off|run")) return NULL;
    for (unsigned i = 0; i < sizeof NEVER / sizeof *NEVER; i++) if (!strcmp(s->key, NEVER[i])) return NULL;
    return s->key;
}
static int row_of(const char *name)              /* -1 = no such setting */
{
    for (int i = 0; i < N_MORE; i++) if (!strcmp(MORE[i].key, name)) return SU_MORE + i;
    for (int i = 0; i < set_count(); i++) { const char *n = name_of(i); if (n && !strcmp(n, name)) return i; }      /* two rows with one key: the first */
    return -1;
}
/* choice k of "a|b|c", or of "off|1-100" */
static int word(const char *c, int k, char *o, size_t n)
{
    int most = 0;
    if (!strncmp(c, "off|1-", 6)) {
        for (const char *p = c + 6; *p >= '0' && *p <= '9'; p++) most = most * 10 + *p - '0';
        if (k) { snprintf(o, n, "%d", k); return k <= most; }
    }
    for (; k > 0 && c; k--) { c = strchr(c, '|'); if (c) c++; }
    if (!c) return 0;
    size_t l = strcspn(c, "|");
    snprintf(o, n, "%.*s", (int)l, c);
    return 1;
}
static int value(int row, int k, char *o, size_t n)       /* choice k as it stands in a profile; 0 = no such choice */
{
    if (!own(row) && !strcmp(set_at(row)->key, "log_names")) {
        if (k < 0 || k > 1) return 0;
        k = 1 - k;
    }
    if (own(row) || !set_at(row)->live) return word(choices_of(row), k, o, n);
    if (k >= set_choices(row)) return eq(row) && su_eq_text(k, o, n);
    set_text(row, k, o, n);
    for (char *p = o; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
    return o[0] != 0;
}
static int choice_of(int row, const char *v)     /* -1 = it has no such value */
{
    char t[24]; int e = eq(row) ? su_eq_read(v) : -1;
    if (e >= 0) return e;
    for (int k = 0; value(row, k, t, sizeof t); k++) if (!strcmp(t, v)) return k;
    return -1;
}

/* ---- how it is now, and what may change ---- */
/* The page asks for all profiles at once, each second: then each setting is looked up once and not once for each of them */
static struct { int on; uint8_t seen[SU_MORE + N_MORE], here[SU_MORE + N_MORE]; int16_t now[SU_MORE + N_MORE]; } g_once;
void su_look(int on) { if (on) memset(g_once.seen, 0, sizeof g_once.seen); g_once.on = on; }
static int now_(int row)
{
    char v[24];
    if (!own(row)) return eq(row) ? su_eq_now(set_now(row)) : set_now(row);
    if (!xrr_cfg(key_of(row), v, sizeof v)) snprintf(v, sizeof v, "%s", MORE[row - SU_MORE].def);
    return choice_of(row, v);
}
static int sounds(int row)                       /* Deck 3 and the Groovebox while they are heard, or are about to be */
{
    struct xrr_deckc_now d; const char *key = !own(row) && set_at(row)->live == LV_DECKS ? "deckc" : key_of(row);
    if (!strcmp(key, "groove") || !strcmp(key, "groove_synth")) return xrr_groove_on && xrr_groove_on();
    if (strncmp(key, "deckc", 5) || !xrr_deckc_now) return 0;      /* its fader and its buttons too */
    memset(&d, 0, sizeof d);
    xrr_deckc_now(&d);
    return d.state != XRR_DC_NONE && d.state != XRR_DC_ENDED;
}
static int keeps_stock(int row, int k)           /* an EQ style does nothing on the player's ISOLATOR: a profile leaves it out then */
{
    char t[24]; int live = own(row) ? 0 : set_at(row)->live;
    if (live == LV_EQ && k >= SU_EQ) return su_eq_may(k);
    if (live != LV_EQ || playerset_now(PS_EQCURVE) != 1) return 1;
    set_text(row, k, t, sizeof t);
    return !strcmp(t, "STOCK") || !strcmp(t, "+12 DB");
}
static int here_(int row)
{
    int on;
    if (own(row)) return xrr_module_switch("sample_pad", &on) == 1;
    return set_usable(row) > 0 && !(key_of(row)[0] && xrr_left_out_key && xrr_left_out_key(key_of(row)));
}
static void once(int row) { if (!g_once.seen[row]) { g_once.seen[row] = 1; g_once.here[row] = (uint8_t)here_(row); g_once.now[row] = (int16_t)(g_once.here[row] ? now_(row) : -1); } }
static int here(int row) { if (!g_once.on) return here_(row); once(row); return g_once.here[row]; }        /* it is in this build, runs, and can be set */
static int now(int row) { if (!g_once.on) return now_(row); once(row); return g_once.now[row]; }           /* the choice that counts, -1 = another value */
static int raw_of(int row, char *o)              /* the word ExtendRR.txt has for it, 24 bytes with its end; 0 = none, or too long to be kept whole */
{
    char v[64];
    if (!xrr_cfg(key_of(row), v, sizeof v) || strlen(v) >= sizeof ((su_item *)0)->raw) return 0;
    strcpy(o, v);
    return 1;
}
static int may(const su_item *it)                /* setting that changes something, and only that */
{
    int was, row = it->row, k = it->k; char v[24];
    if (!here(row)) return 0;
    if (k == SU_RAW) return !(raw_of(row, v) && !strcmp(v, it->raw)) && !sounds(row);
    was = now(row);
    if (was == k || (!own(row) && was < 0 && set_at(row)->live) || (!own(row) && k >= set_choices(row) && !(eq(row) && k >= SU_EQ))) return 0;      /* a live row with a value the menu has no name for: it could not be brought back */
    if ((!strcmp(key_of(row), "groove") && k > 1) || (!strcmp(key_of(row), "demo") && k == 1)) return 0;                /* their DEMO and START begin by themselves */
    return !sounds(row) && keeps_stock(row, k);
}

/* ---- reading ---- */
static int take(const char *line, size_t l, su_item *it, int n, int *more)      /* one line into the list: how many are in it now, -1 = nothing in it is known */
{
    char name[32], v[SU_EQ_TEXT]; size_t a = 0, e, at; int row, k;
    while (a < l && line[a] != '=') a++;
    for (e = a; e && (line[e - 1] == ' ' || line[e - 1] == '\t'); e--) { }
    if (a == l || !e || e >= sizeof name) return -1;
    for (size_t i = 0; i < e; i++) name[i] = (char)(line[i] >= 'A' && line[i] <= 'Z' ? line[i] + 32 : line[i]);
    name[e] = 0;
    for (at = a + 1; at < l && (line[at] == ' ' || line[at] == '\t'); at++) { }
    while (l > at && (line[l - 1] == ' ' || line[l - 1] == '\t' || line[l - 1] == '\r')) l--;
    if (l == at || l - at >= sizeof v) return -1;
    for (size_t i = at; i < l; i++) v[i - at] = (char)(line[i] >= 'A' && line[i] <= 'Z' ? line[i] + 32 : line[i]);
    v[l - at] = 0;
    if (strlen(name) != e || strlen(v) != l - at) return -1;
    for (int i = 0; i < SET_PAIRS; i++) if (!strcmp(name, SET_PAIR[i].more)) {
        if (strcmp(v, "on") && strcmp(v, "off")) return -1;
        more[i] = !strcmp(v, "on");
        return n;
    }
    if (!strcmp(name, "deckc")) return n;        /* in a profile from before 0.9.18d: the extra decks come by themselves now */
    if ((row = row_of(name)) < 0 || (k = choice_of(row, v)) < 0) return -1;      /* a zero byte in it: not text */
    for (int i = 0; i < n; i++) if (it[i].row == row) { it[i].k = (uint8_t)k; return n; }                              /* twice: the last one counts, as in ExtendRR.txt */
    if (n >= SU_ITEMS || k >= SU_RAW) return -1;
    it[n].row = (uint16_t)row; it[n].k = (uint8_t)k; it[n].raw[0] = 0;
    return n + 1;
}
int su_parse(const char *t, size_t n, su_item *it, int *strange)
{
    int have = 0, odd = 0, more[SET_PAIRS]; for (int i = 0; i < SET_PAIRS; i++) more[i] = -1;
    for (size_t at = 0; at < n;) {
        size_t l = 0, a = at;
        while (at + l < n && t[at + l] != '\n') l++;
        at += l + 1;
        while (l && (t[a] == ' ' || t[a] == '\t' || t[a] == '\r')) { a++; l--; }
        if (!l || t[a] == '#') continue;
        int got = take(t + a, l, it, have, more);
        if (got < 0) odd++; else have = got;
    }
    /* One menu choice, two configuration keys. Either order works and an old
     * two-deck profile still selects two decks. A lone stems4 never starts stems. */
    for (int p = 0; p < SET_PAIRS; p++) {
        const int row = row_of(SET_PAIR[p].row); int at = 0;
        if (more[p] < 0 || row < 0) continue;
        while (at < have && it[at].row != row) at++;
        if (at < have) { if (it[at].k || (SET_PAIR[p].alone && more[p])) it[at].k = (uint8_t)(1 + more[p]); }
        else if (SET_PAIR[p].alone && more[p] && have < SU_ITEMS) it[have++] = (su_item){ (uint16_t)row, 2, "" };
    }
    if (strange) *strange = odd;
    return have;
}

/* ---- what would change ---- */
static int rank(const su_item *i)                /* Lock settings: first when it opens, last when it closes */
{
    return strcmp(key_of(i->row), "club_lock") ? 1 : i->k == 1 ? 2 : 0;
}
static int changes(const su_item *in, int n, su_item *out)
{
    int m = 0;
    for (int r = 0; r < 3; r++) for (int i = 0; i < n; i++) if (rank(&in[i]) == r && may(&in[i])) out[m++] = in[i];
    return m;
}
int su_opens_lock(const su_item *it, int n) { return n > 0 && !rank(&it[0]); }

/* ---- DEFAULT ---- */
#define SETTLE_MS 2000                           /* by then the modules have put old words of ExtendRR.txt into the new ones (cdjview.c does it in its first round) */
#define AGAIN_MS  1000
static void rest(long t);
static su_item g_def[SU_ITEMS]; static int g_ndef, g_begun; static uint8_t g_seen[SU_MORE + N_MORE];
/* Every setting that is there and was not before. One that comes later (its file is still being read, say) could not be changed until
 * now either: what it says is from the start. A value nobody can put back (no name for it here, or too long) is left out */
static void take_down(void)
{
    int had = g_ndef, absent = 0;
    for (int i = 0; i < set_count() + N_MORE && g_ndef < SU_ITEMS; i++) {
        int row = i < set_count() ? i : SU_MORE + i - set_count(), k; const char *name; su_item it = { 0, 0, "" };
        if (g_seen[row] || !(name = name_of(row)) || row_of(name) != row) continue;
        if (!here(row)) { absent++; continue; }
        g_seen[row] = 1; it.row = (uint16_t)row; k = now(row);
        if (k >= 0 && k < SU_RAW) it.k = (uint8_t)k;
        else if ((own(row) || !set_at(row)->live) && raw_of(row, it.raw)) it.k = SU_RAW;
        else { xrr_log("PROFILES AT START leaves out %s: its value has no name here", name); continue; }
        g_def[g_ndef++] = it;
        if (g_begun) xrr_log("PROFILES AT START has %s too, it is there only now", name);
    }
    if (!g_begun) xrr_log("PROFILES AT START: %d settings as they are, %d more are not there", g_ndef - had, absent);
    g_begun = 1;
}
void xrr_setups_start(int menu)
{
    static long ready, at; long t;
    if (!xrr_core_ready()) return;
    t = xrr_now_ms();
    if (!ready) ready = t | 1;
    rest(t);
    if (g_begun ? t - at < AGAIN_MS : !menu && t - ready < SETTLE_MS) return;
    at = t;
    take_down();
}

/* ---- STOCK ---- */
/* Not in it. start: it turns the view on again by itself when it goes back (menu/screens.c), and the four rows it stands for are here.
 * The others show nothing and take no button: what they do is reading songs, keeping the music on, and writing logs */
static const char *const STAYS[] = { "start", "club_lock", "browse", "flac", "keep_songs", "rescue_says", "rescue_stock", "sound_guard", "safety_net", "log_usb", "set_list", "telemetry", "cpu_log", "debug" };
static int stays(const char *key) { for (unsigned i = 0; i < sizeof STAYS / sizeof *STAYS; i++) if (!strcmp(key, STAYS[i])) return 1; return 0; }
static int goes_with(int row)                    /* its feature has a switch of its own, and that one goes off: it needs nothing more, and is again as it was when that comes on */
{
    const char *m = set_at(row)->module;
    if (!m || !strcmp(m, key_of(row)) || stays(m)) return 0;
    int of = row_of(m);
    return of >= 0 && !own(of) && !strcmp(choices_of(of), "off|on") && set_at(of)->module && !strcmp(set_at(of)->module, m);
}
static int stock(su_item *it)
{
    int n = 0;
    for (int i = 0; i < set_count(); i++) {
        const char *name = name_of(i), *page = set_at(i)->group;
        if (!name || row_of(name) != i || stays(name) || goes_with(i) || !strcmp(page, "CDJ View") || !strcmp(page, "VJ View")) continue;      /* those two pages: only seen in the views, which are off */
        for (int k = 0; k < 2 && k < set_choices(i); k++) {
            int st = set_state(i, k);
            if (st == SET_OFF || st == SET_STOCK) { it[n++] = (su_item){ (uint16_t)i, (uint8_t)k, "" }; break; }
        }
    }
    it[n++] = (su_item){ SU_MORE, 0, "" };       /* the sample pad: off */
    return n;
}

static int wants(int who, su_item *it)           /* all that is in it */
{
    if (who == SU_STOCK) return stock(it);
    if (who == SU_DEFAULT) { memcpy(it, g_def, sizeof *it * (size_t)g_ndef); return g_ndef; }
    return who >= SU_OWN ? su_own_items(who - SU_OWN, it) : su_parse(READY[who], strlen(READY[who]), it, NULL);
}
int su_changes(int who, su_item *it)
{
    static su_item all[SU_ITEMS];
    return changes(all, wants(who, all), it);
}
void su_protection(int who, const su_item *it, int n, char *out, size_t size)
{
    static su_item pending[SU_ITEMS];
    int rescue = -1, warnings = 0, on = 0, messages = -1;
    out[0] = 0;
    if (n <= 0) return;
    /* su_set also retries rows that become available after the first PUSH. */
    int later = who == R_BACK ? 0 : wants(who, pending);
    for (int i = 0; i < n + later; i++) {
        const su_item *item = i < n ? &it[i] : &pending[i - n];
        if (i >= n && here(item->row)) continue;
        const char *key = key_of(item->row);
        int enabled = item->k == SU_RAW ? !strcmp(item->raw, "on") : item->k == 1;
        if (!strcmp(key, "keep_songs")) rescue = enabled;
        else if (!strcmp(key, "warnings")) messages = enabled;
        else if (!strncmp(key, "warn_", 5)) {
            warnings++;
            on += enabled;
        }
    }
    if (rescue >= 0) snprintf(out, size, "Song rescue %s", rescue ? "ON" : "OFF");
    if (warnings) {
        size_t used = strlen(out);
        snprintf(out + used, size - used, "%s%d warning%s %s", used ? ", " : "", warnings,
                 warnings == 1 ? "" : "s", !on ? "OFF" : on == warnings ? "ON" : "changed");
    } else if (messages >= 0) {
        size_t used = strlen(out);
        snprintf(out + used, size - used, "%sError messages %s", used ? ", " : "", messages ? "ON" : "OFF");
    }
}
void su_say(const su_item *it, char *o, size_t n)
{
    char v[40]; int row = it->row;
    if (it->k == SU_RAW) snprintf(v, sizeof v, "%s", it->raw);
    else if (own(row)) word(choices_of(row), it->k, v, sizeof v);
    else if (eq(row) && it->k >= SU_EQ) su_eq_say(it->k, v, sizeof v);
    else set_text(row, it->k, v, sizeof v);
    for (char *p = v; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    snprintf(o, n, "%s %s", own(row) ? MORE[row - SU_MORE].label : set_name(row), v);
}

/* ---- setting it, and back ---- */
#define BACKS 3                                  /* so many times back, one after the other */
static struct { char name[SU_NAME]; int n; su_item was[SU_ITEMS]; } g_back[BACKS];
static const char *logged(const char *name)      /* a name somebody thought of on a computer is not for the log, which goes into bug reports */
{
    for (int i = 0; i < SU_OWN; i++) if (!strcmp(name, NAME[i])) return name;
    return "OF YOUR OWN";
}
static int g_nback;
static int put(const su_item *it)                /* 0 = taken */
{
    char v[24];
    if (eq(it->row) && it->k >= SU_EQ) return set_locked(it->row) ? -1 : su_eq_put(it->k);
    if (it->k != SU_RAW && !own(it->row)) return set_apply(it->row, it->k);
    if (!own(it->row) && set_locked(it->row)) return -1;
    if (it->k == SU_RAW) snprintf(v, sizeof v, "%s", it->raw); else if (!word(choices_of(it->row), it->k, v, sizeof v)) return -1;
    int rc = xrr_cfg_set(key_of(it->row), v);
    if (own(it->row) && smp_options) smp_options();
    return rc;
}
static int put_all(const su_item *it, int n, su_item *was, int *bad)      /* was: how each one it changed was before, may be NULL */
{
    int done = 0;
    *bad = 0;
    for (int i = 0; i < n; i++) {
        su_item old = { it[i].row, 0, "" }; int k = now(it[i].row);
        if (k >= 0) old.k = (uint8_t)k;
        else { old.k = SU_RAW; if (!raw_of(old.row, old.raw)) { ++*bad; continue; } }
        if (put(&it[i])) { char t[64]; su_say(&it[i], t, sizeof t); xrr_log("PROFILE could not set %s", t); ++*bad; continue; }
        if (was) was[done] = old;
        done++;
    }
    return done;
}
/* A profile can switch a feature on and set something of it as well. That row is there only once the feature runs, a quarter of a
 * second later: it belongs to the same push, and goes back with it */
#define REST_MS 700
static su_item g_rest[SU_ITEMS]; static int g_nrest; static long g_rest_at;
static void rest(long t)
{
    static su_item it[SU_ITEMS]; int n, done, bad;
    if (!g_nrest || t < g_rest_at) return;
    n = changes(g_rest, g_nrest, it); g_nrest = 0;
    if (!n || !g_nback || g_back[g_nback - 1].n + n > SU_ITEMS) return;
    done = put_all(it, n, g_back[g_nback - 1].was + g_back[g_nback - 1].n, &bad);
    g_back[g_nback - 1].n += done;
    xrr_log("PROFILE %s: %d more settings, now that their feature runs, %d could not be", logged(g_back[g_nback - 1].name), done, bad);
}
int su_set(int who, int *bad)
{
    static su_item it[SU_ITEMS]; int n, done, all;
    if (xrr_core_ready()) take_down();           /* what is there since a moment: before this changes it */
    *bad = g_nrest = 0;
    if (!(n = su_changes(who, it))) return 0;
    all = wants(who, g_rest);
    for (int i = 0; i < all; i++) if (!here(g_rest[i].row)) g_rest[g_nrest++] = g_rest[i];
    g_rest_at = xrr_now_ms() + REST_MS;
    if (g_nback == BACKS) { memmove(&g_back[0], &g_back[1], sizeof g_back[0] * (BACKS - 1)); g_nback--; }
    done = put_all(it, n, g_back[g_nback].was, bad);
    if (done) { snprintf(g_back[g_nback].name, SU_NAME, "%s", su_name(who)); g_back[g_nback].n = done; g_nback++; } else g_nrest = 0;
    xrr_log("PROFILE %s set: %d settings changed, %d could not be", logged(su_name(who)), done, *bad);
    return done;
}
const char *su_back_name(void) { return g_nback ? g_back[g_nback - 1].name : ""; }
int su_back(su_item *it) { return g_nback ? changes(g_back[g_nback - 1].was, g_back[g_nback - 1].n, it) : -1; }
int su_undo(int *bad)
{
    static su_item it[SU_ITEMS];
    int n = su_back(it), done;
    *bad = g_nrest = 0;
    if (n < 0) return 0;
    done = put_all(it, n, NULL, bad);
    g_nback--;
    xrr_log("PROFILE %s taken back: %d settings as before, %d could not be", logged(g_back[g_nback].name), done, *bad);
    return done;
}

/* ---- writing ---- */
size_t su_write(char *o, size_t n, int *rows)
{
    static const char HEAD[] = "# A profile of " XRR_PRODUCT " for the XDJ-RR, written by " XRR_PRODUCT " " XRR_VERSION " " XRR_BUILD ".\n"
                               "# The name of this file is its name in the menu: MENU > Setup and help > Profiles.\n"
                               "# To share it, copy it into the folder " SU_DIR " of another stick, next to ExtendRR.txt.\n"
                               "# One setting in a line, as in ExtendRR.txt. A line that is not known is ignored.\n";
    size_t at = (size_t)snprintf(o, n, "%s", HEAD);
    *rows = 0;
    for (int i = 0; i < set_count() + N_MORE; i++) {
        int row = i < set_count() ? i : SU_MORE + i - set_count(), k; const char *name; char v[SU_EQ_TEXT], line[96]; int l;
        if (!(name = name_of(row)) || row_of(name) != row || !here(row)) continue;
        if ((k = now(row)) < 0 || !value(row, k, v, sizeof v) || choice_of(row, v) != k) continue;      /* a word the menu does not have, or one that two choices share */
        const set_pair *pair = own(row) ? NULL : set_pair_of(row);
        if (pair) l = snprintf(line, sizeof line, "%s = %s\n%s = %s\n", pair->row, k ? "on" : "off", pair->more, k == 2 ? "on" : "off");
        else l = snprintf(line, sizeof line, "%s = %s\n", name, v);
        if (at + (size_t)l >= n) break;
        memcpy(o + at, line, (size_t)l); at += (size_t)l; ++*rows;
    }
    return at;
}

int su_a_deck_plays(void)
{
    for (int d = 0; d < 2; d++) if (rrp_deck_may_play(d)) return 1;
    return 0;
}
