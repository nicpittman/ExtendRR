/* host_groovepanel_test.c -- ExtendRR: the groovebox's panel (src/mods/groove/gro_draw.c): do all words fit, at each of its three heights?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "../src/mods/groove/gro_draw.c"
#include "../src/mods/groove/gro_chord.c"
#define R rhythms_                         /* both files have an R of their own */
#include "../src/mods/groove/gro_rhythm.c"
#undef R

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) fails++; printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); } while (0)
struct gro_dj gro_dj; static const char *t_open = "SLIP LOOP";
const char *gro_opener(void) { return t_open; }
const char *gro_kit_name(int k) { return (const char *const[]){ "HOUSE", "808", "GARAGE", "DUB" }[k & 3]; }
const char *phr_name(int k) { return (const char *const[]){ "", "INTRO", "BREAK", "BUILD", "FULL", "OUTRO" }[(unsigned)k % 6]; }
const char *xrr_panel_hint(int up) { return up ? "TRACK MARK: hide" : "TRACK MARK: show"; }
int xrr_cdjview_foot_fx(char *o, size_t n) { (void)o; (void)n; return 0; }
static uint16_t px[DOCK_W * DOCK_H + 64];

int main(void)
{
    static const int H[] = { DOCK_H, GRO_OVER1_H, GRO_OVER2_H }; int least = 999, drawn = 0, over = 0, rows = 1; char worst[96] = "", t[64];
    for (int o = 0; o < 2; o++) for (int room = 0; room < 4; room++) for (int air = 0; air < 2; air++) for (int beat = 0; beat < GRO_BEATS; beat++) for (int deck = -1; deck < 2; deck++)
        for (int field = 0; field < GRO_FIELDS; field++) for (int pads = 0; pads < 2; pads++) for (int demo = 0; demo < 2; demo++) {
            if (demo && (room || air || !pads)) continue;                   /* the demo is only in the headphones, and any key of the groovebox ends it */
            struct gro_face f; memset(&f, 0, sizeof f); t_open = o ? "BEAT JUMP" : "SLIP LOOP";
            f.dj.runs = 1; f.dj.panel = 1; f.dj.room = f.dj.pick = room; f.dj.beat = beat; f.dj.field = field; f.dj.pads[0] = 1; f.dj.pads[1] = pads; f.dj.key = -1; f.dj.energy = 2; f.dj.volume = 50;
            f.room.deck = deck; f.room.free = -1; f.room.key = 8; f.now.open = air; f.now.room = air ? 100 : room == 1 ? 0 : air; f.now.step = -1; f.demo = demo ? "DEMO" : NULL;
            const ui_surface s = { px, DOCK_W, DOCK_H }; int free = head(&s, &f); drawn++;
            if (free < least) { least = free; snprintf(worst, sizeof worst, "%s | HOLD %s: %s | beat %d, field %d", where(&f), gro_opener(), opener(&f), beat, field); }
        }
    printf("     the first line: %d ways, least room %d: %s\n", drawn, least, worst);
    CHECK(least >= UI_PAD, "GP1 the button that hides it stands in the first line, whoever hears it and whose beat it has");
    /* the marked value is whole between its arrows, or its small letters are; a field is no wider than it has to be, and all nine are on the panel */
    int wide = 8 - 7; for (int i = 0; i < ROW; i++) wide += FLD_W[i] + 7;
    CHECK(wide + 8 - 1 <= DOCK_W, "GP2a nine fields stand beside each other on the panel");
#define FITS(field, word) do { const char *w_ = (word); if (ui_text_w(&UI_S, w_) > FLD_W[field] - 16) { over++; printf("     too wide: %s\n", w_); } } while (0)
    for (int i = 0; i < GRO_CSETS; i++) FITS(GRO_F_CHORDS, gro_cset_name((unsigned)i));
    for (int i = 0; i < GRO_RHYTHMS; i++) FITS(GRO_F_RHYTHM, gro_rhythm_name(i));
    for (int i = 0; i < GRO_KEYS; i++) { gro_key_text(i, t, sizeof t); FITS(GRO_F_KEY, t); }
    for (int i = GRO_AUTO; i < GRO_SYNTHS; i++) FITS(GRO_F_SYNTH, gro_synth_name(i));
    for (int i = 0; i < GRO_KITS; i++) FITS(GRO_F_KIT, gro_kit_name(i));
    for (int i = 0; i < 6; i++) FITS(GRO_F_OUT, ((const char *const[]){ "STOP", "PHONES", "ROOM", "FADER", "FADER 1", "FADER 2" })[i]);
    FITS(GRO_F_CHORDS, "YOURS"); FITS(GRO_F_KEY, "AUTO"); FITS(GRO_F_SONG, "DRUMS"); FITS(GRO_F_SONG, "OFF"); FITS(GRO_F_VOLUME, "100 %"); FITS(GRO_F_ENERGY, "4, now 2"); FITS(GRO_F_ENERGY, "4 of 4");
    CHECK(!over, "GP2 every value fits between its two arrows");
    /* TURN, PUSH and the way back in the last line, for every field; each height ends where it should */
    for (int h = 0; h < 3; h++) for (int field = 0; field < GRO_FIELDS; field++) for (int pick = GRO_STOP; pick <= GRO_FADER; pick++) for (int y = GRO_AUTO; y <= (field == GRO_F_SYNTH || field == GRO_F_KIT ? GRO_SYNTHS : GRO_AUTO); y++) {      /* the last one: it is still being made */
        struct gro_face f; memset(&f, 0, sizeof f); f.dj.runs = f.dj.panel = f.dj.pads[0] = f.dj.pads[1] = 1; f.dj.key = -1; f.dj.energy = 2; f.dj.field = field; f.dj.pick = pick; f.room.free = 1; f.now.step = -1; f.now.runs = 1; f.dj.synth = y == GRO_SYNTHS ? GRO_Y_PAD : y; f.comes = y == GRO_SYNTHS;
        for (int i = 0; i < 64; i++) px[DOCK_W * H[h] + i < DOCK_W * DOCK_H + 64 ? DOCK_W * H[h] + i : 0] = 0x1234;
        gro_draw_panel(px, &f, H[h]); char u[80];
        int x = DOCK_EDGE + ui_text_w(&UI_B, "TURN:") + 6 + ui_text_w(&UI_S, help(&f)) + 2 * UI_PAD + ui_text_w(&UI_B, "PUSH:") + 6 + ui_text_w(&UI_S, next(&f, t, sizeof t)) + 2 * UI_PAD, w = ui_text_w(&UI_S, ways(u, sizeof u, DOCK_W - DOCK_EDGE - x));
        if (x + w > DOCK_W - DOCK_EDGE) { rows = 0; printf("     field %d: %s, %s, %s\n", field, help(&f), t, u); }
        if (px[DOCK_W * H[h]] != 0x1234 || R->h != H[h] || R->foot + 5 + UI_S.cap > H[h]) { rows = 0; printf("     height %d\n", H[h]); }
    }
    CHECK(rows, "GP3 what TURN does, where PUSH goes and the way back fit in the last line, at all three heights");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
