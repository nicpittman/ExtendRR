/* host_protect_test.c -- ExtendRR: host test of src/mods/hotcue/protect.c, a hot cue that is deleted only by a second press,
 * against a small stand-in player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in does what the player's code does with a pad (rr108.h "hot cue protection"): with its deck's SHIFT held it
 * deletes the hot cue under it, without it plays or stores one. The menu's box and readout are counted. See tests/host.h.
 */
#include "host.h"
#include <sys/wait.h>
#include "../src/abi/rr108.h"
static long g_ms = 100000;                        /* the clock stands still between the steps */
static long t_now(void) { return g_ms; }
#define xrr_now_ms t_now
#include "../src/mods/hotcue/cue.c"
#include "../src/mods/hotcue/protect.c"
#define P_NAME "hotcue_protect"
#define P_CODE PROTECT_CODE
#include "host_hotcue.h"

static const rrp_view *m_box; static int m_other, m_none, m_said, m_drawn; static char m_ro[16]; static int m_ro_deck;
static uint16_t m_px[BOX_W * BOX_H];
int xrr_box(const rrp_view *v, int changed)
{
    if (v && m_none) return 0;
    if (changed) m_said++;
    m_box = v; if (v) { v->render(); m_drawn++; memcpy(m_px, v->px, sizeof m_px); }
    return v != NULL;
}
int xrr_box_up(void) { return m_box != NULL || m_other; }
int xrr_box_is(const rrp_view *v) { return !m_other && m_box == v; }
void xrr_say_deck(int d, const char *t) { m_ro_deck = d; snprintf(m_ro, sizeof m_ro, "%s", t); }

static int g_del, g_played, g_saw, g_sh[2];
static int ev(unsigned id, int d, unsigned op)
{
    int kept = p_key ? p_key(id, (unsigned)d + 1, op, NULL) : 0, pad = (int)(id - RRP_KEY_PAD1), c = pad + 1 + (p[d].bank ? 4 : 0);
    if (id == RRP_KEY_SHIFT) g_sh[d] = op == RRP_OP_DOWN;
    if (kept) return 1;
    g_saw++;
    if (id < RRP_KEY_PAD1 || id > RRP_KEY_PAD4 || p[d].mode > 1 || op != RRP_OP_DOWN) return 0;
    if (g_sh[d]) { if (p[d].cue[c] >= 0) { p[d].cue[c] = -1; g_del++; } }
    else if (p[d].cue[c] < 0) p[d].cue[c] = p[d].pos; else g_played++;
    return 0;
}
static int tap(int i, int d) { int k = DN(PAD(i), d); k += UP(PAD(i), d); return k; }      /* 2 = both kept */
static void fresh(void)
{
    for (int d = 0; d < 2; d++) { memset(&p[d], 0, sizeof p[d]); p[d].track = 11 + (unsigned)d; p[d].pos = 5000000; for (int c = 0; c < 9; c++) p[d].cue[c] = 1000000 * (c + 1) + 77 + 1000 * d; p[d].cue[4] = -1; }
    p_on = p_mods = 1; m_other = m_none = 0; UP(RRP_KEY_SHIFT, 0); UP(RRP_KEY_SHIFT, 1);
    g_ms += 5000; protect_poll(); m_said = m_drawn = 0; m_ro[0] = 0; g_del = g_played = 0;
}

int main(void)
{
    int ok = each_word_refused(protect_init, "PROTECT_REFUSED"), k;
    CHECK(ok, "R1 each word of the player, changed alone: refused, one line in the log");
    p_on = 0; CHECK(!protect_init(), "R2 all as known: ready");
    protect_poll(); CHECK(!p_key, "S1 switched off: it does not even listen to the keys");
    p_on = 1; protect_poll(); CHECK(p_key != NULL, "S2 switched on while the player runs: the keys are connected");

    fresh(); DN(RRP_KEY_SHIFT, 0); k = tap(1, 0);
    CHECK(k == 2 && !g_del && p[0].cue[2] >= 0 && m_box == &BOX && m_said == 1, "D1 SHIFT + pad once: kept, press and release, the hot cue is still there, one line says what to do");
    g_ms += 700; k = tap(1, 0); CHECK(!k && g_del == 1 && p[0].cue[2] == -1 && p[0].cue[1] >= 0 && p[0].cue[3] >= 0, "D2 again after 0.7 s: the player gets it and deletes that one");
    protect_poll(); CHECK(!m_box, "D3 the line goes with it");
    CHECK(log_has("hot cue B is kept") == 1 && log_has("again after 700 ms, the player deletes hot cue B") == 1, "D4 the log has both");
    k = tap(1, 0); CHECK(!k && g_del == 1 && !m_box, "D5 a third press, the pad is empty now: the player's, no line");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(1, 0); tap(1, 0); UP(RRP_KEY_SHIFT, 0); tap(1, 0); DN(RRP_KEY_SHIFT, 0); k = tap(1, 0);
    CHECK(k == 2 && g_del == 1 && p[0].cue[2] == p[0].pos, "D6 deleted, stored anew and SHIFT + pad again, all within 2 s: the new one is asked about");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); g_ms += 2000; tap(0, 0); CHECK(g_del == 1, "T1 after exactly 2 s: still counts");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); g_ms += 2001; k = tap(0, 0); CHECK(k == 2 && !g_del, "T2 a moment later: it is a first press again");
    g_ms += 100; tap(0, 0); CHECK(g_del == 1, "T3 and the one after that deletes");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); ok = 1; long over = 0;
    for (long t = 0; t < 3000; t += 250) { g_ms += 250; protect_poll(); if (m_box && t + 250 > 2000) ok = 0; if (!m_box && !over) over = t + 250; }
    CHECK(ok && over >= 1500 && over <= 2000, "T4 the line goes by itself, never later than the 2 s are over");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); g_ms += 1700; tap(1, 0); g_ms += 250; protect_poll(); CHECK(m_box && g_letter == 'B' && !g_del, "T5 another pad meanwhile: asked anew, for that one, with the whole time");
    g_ms += 100; k = tap(0, 0); CHECK(k == 2 && !g_del && g_letter == 'A', "T6 back to the first: asked anew too, two different pads never delete");
    fresh(); DN(RRP_KEY_SHIFT, 0); DN(RRP_KEY_SHIFT, 1); tap(0, 0); k = tap(0, 1); CHECK(k == 2 && !g_del, "T7 the same pad of the other deck is another hot cue");
    tap(0, 0); tap(0, 1); CHECK(g_del == 2 && p[0].cue[1] == -1 && p[1].cue[1] == -1, "T8 each deck counts for itself");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); p[0].track = 40; k = tap(0, 0); CHECK(k == 2 && !g_del, "T9 another track in between: asked anew");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); p[0].bank = 1; k = tap(0, 0); CHECK(k == 2 && !g_del && g_letter == 'E', "T10 the other four hot cues in between: E is not A");
    fresh(); DN(RRP_KEY_SHIFT, 0); DN(PAD(0), 0); ok = 1; for (int i = 0; i < 5; i++) { g_ms += 500; ok &= ev(PAD(0), 0, RRP_OP_HOLD); } ok &= ev(PAD(0), 0, RRP_OP_CANCEL);
    CHECK(ok && !g_del, "H1 held for long: that is still one press, all of it kept");
    fresh(); DN(RRP_KEY_SHIFT, 0); DN(PAD(0), 0); UP(RRP_KEY_SHIFT, 0); k = UP(PAD(0), 0); CHECK(k == 1 && !g_del && !g_played, "H2 SHIFT let go first: the pad's release is kept too");
    k = tap(0, 0); CHECK(!k && g_played == 1 && !g_del, "H3 the pad without SHIFT plays the hot cue at once, also within the 2 s");
    DN(RRP_KEY_SHIFT, 0); tap(0, 0); CHECK(g_del == 1, "H4 and with SHIFT, still within them, it is the second press");
    fresh(); DN(RRP_KEY_SHIFT, 0); DN(PAD(0), 0); UP(PAD(0), 0); DN(PAD(0), 0); k = UP(PAD(0), 0); CHECK(!k && g_del == 1, "H5 the second press: the player gets the release as well");
    fresh(); DN(RRP_KEY_SHIFT, 0); DN(PAD(0), 0); DN(PAD(3), 0); k = UP(PAD(3), 0); CHECK(!k && UP(PAD(0), 0) == 1, "H6 two pads at once, one kept and one the player's: each release goes where its press went");

    fresh(); DN(RRP_KEY_SHIFT, 1); k = tap(0, 0); CHECK(!k && g_played == 1 && !m_box, "N1 the other deck's SHIFT: the player does not count it, nor do we, the hot cue plays");
    fresh(); DN(RRP_KEY_SHIFT, 0); k = tap(3, 0); CHECK(!k && !m_box, "N2 SHIFT + a pad without a hot cue: the player's");
    fresh(); k = tap(3, 0); CHECK(!k && p[0].cue[4] == p[0].pos, "N3 storing a new hot cue: the player's");
    ok = 1; for (int m = 2; m < 6; m++) { fresh(); p[0].mode = m; DN(RRP_KEY_SHIFT, 0); ok &= !tap(0, 0) && !m_box; } CHECK(ok, "N4 beat loop, slip loop, beat jump: the player's");
    fresh(); p[0].stems = 1; DN(RRP_KEY_SHIFT, 0); CHECK(!tap(0, 0) && !m_box, "N5 the stems pads: theirs");
    fresh(); p[0].mode = 1; DN(RRP_KEY_SHIFT, 0); k = tap(0, 0); CHECK(k == 2 && !g_del, "N6 the player's second hot cue mode is protected as well");
    fresh(); p_on = 0; DN(RRP_KEY_SHIFT, 0); k = tap(0, 0); CHECK(!k && g_del == 1, "N7 switched off: one press deletes");
    fresh(); p_mods = 0; DN(RRP_KEY_SHIFT, 0); k = tap(0, 0); CHECK(!k && g_del == 1, "N8 all mods off: one press deletes");
    fresh(); DN(RRP_KEY_SHIFT, 0); DN(PAD(0), 0); p_on = 0; k = UP(PAD(0), 0); CHECK(k == 1 && !g_del, "N9 switched off while the kept pad is down: kept to its end");

    fresh(); m_other = 1; DN(RRP_KEY_SHIFT, 1); tap(2, 1); CHECK(!m_drawn && !strcmp(m_ro, "DEL C?") && m_ro_deck == 1, "L1 another mod's box is up: it stays, the small readout asks");
    fresh(); m_none = 1; DN(RRP_KEY_SHIFT, 0); k = tap(0, 0); CHECK(k == 2 && !strcmp(m_ro, "DEL A?") && !g_up, "L2 no box on this player: the readout too, and still protected");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); int amber = 0; for (int i = 0; i < BOX_W * BOX_H; i++) amber += m_px[i] == UI_AMBER;
    CHECK(amber > BOX_W * BOX_H * 7 / 10 && amber < BOX_W * BOX_H * 98 / 100 && ui_text_w(&UI_B, "SHIFT + PAD AGAIN: DELETE HOT CUE G") <= BOX_W - 16, "L3 the line is drawn and fits, with the widest letter");
    fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); m_other = 1; protect_poll(); CHECK(!g_up, "L4 another mod takes the place: we do not take it back");
    int n0 = log_has("is kept"); fresh(); for (int i = 0; i < 200; i++) { fresh(); DN(RRP_KEY_SHIFT, 0); tap(0, 0); } CHECK(log_has("is kept") - n0 <= 24, "L5 200 more: a few lines in the log, not 200");
    p_key = NULL; g_ready = 0; p_keys = -1; protect_poll(); protect_poll(); CHECK(!p_key && log_has("PROTECT_REFUSED no keys") == 1, "R3 no key list: refused once, one line");
    RESULT();
}
