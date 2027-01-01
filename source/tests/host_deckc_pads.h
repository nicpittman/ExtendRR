/* host_deckc_pads.h -- ExtendRR: deck 3's pads and loop buttons (dc_pads.c), for tests/host_deckc_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static struct dc_cmd pad_cmd(int key, int shift)          /* pressed on the left side: kept, and the one command that came of it */
{
    struct dc_cmd c = { 99, 0 }, more; H.n = 0;
    if (!dc_press(&H, &I, key, 0, shift)) return c;
    c.op = DC_C_NONE; if (dc_take(&H, &c) && dc_take(&H, &more)) c.op = 98;
    return c;
}
static void pads(void)
{
    struct dc_cmd c; int ok = 1; char t[72];
    at_three(DC_X_PLAYS); I.hop = 0;
    for (int k = DC_K_HOTCUE; k < DC_K_PAD + 4; k++) { c = pad_cmd(k, 0); ok &= c.op == DC_C_NONE && SAYS("NOT ON DECK 3 YET"); }
    CHECK(ok, "P1 an engine without them: every pad and loop button says NOT ON DECK 3 YET, does nothing, and deck 1 gets none of it");
    I.hop = 1; I.follow = DC_FW_IN; ok = 1;
    for (int p = 0; p < 4; p++) { c = pad_cmd(DC_K_PAD + p, 0); ok &= c.op == DC_C_HOT && c.v == p; }
    pad_cmd(DC_K_HOTCUE, 0); int said = SAYS("PADS: HOT CUE E TO H, AGAIN: A TO D");
    for (int p = 0; p < 4; p++) { c = pad_cmd(DC_K_PAD + p, 0); ok &= c.op == DC_C_HOT && c.v == p + 4; }
    CHECK(ok && said, "P2 the pads are hot cues A to D, HOT CUE again: E to H");
    static const int LOOPS[2][4] = { { 64, 128, 256, 512 }, { 4, 8, 16, 32 } }, JUMPS[2][4] = { { -1, 1, -2, 2 }, { -4, 4, -8, 8 } }; ok = 1;
    for (int again = 0; again < 2; again++) { pad_cmd(DC_K_BEATLOOP, 0); for (int p = 0; p < 4; p++) { c = pad_cmd(DC_K_PAD + p, 0); ok &= c.op == DC_C_LOOP && c.v == LOOPS[again][p]; } }
    CHECK(ok, "P3 BEAT LOOP: 2, 4, 8, 16 beats, again 1/8, 1/4, 1/2, 1, as on decks 1 and 2"); ok = 1;
    for (int again = 0; again < 2; again++) { pad_cmd(DC_K_BEATJUMP, 0); for (int p = 0; p < 4; p++) { c = pad_cmd(DC_K_PAD + p, 0); ok &= c.op == DC_C_JUMP && c.v == JUMPS[again][p]; } }
    CHECK(ok, "P3 BEAT JUMP: 1 and 2 beats back and on, again 4 and 8");
    pad_cmd(DC_K_BEATLOOP, 0); c = pad_cmd(DC_K_PAD, 0); CHECK(c.op == DC_C_LOOP && c.v == 4, "P3 back at BEAT LOOP: the page it had");
    /* SLIP LOOP: as long as a pad is held */
    static const int SLIPS[2][4] = { { 2, 4, 8, 16 }, { 32, 64, DC_THIRD, 24 } }; I.hop = 1; ok = !pad_cmd(DC_K_SLIPLOOP, 0).op && SAYS("NOT ON DECK 3 YET") && H.pads.mode == DC_PADS_LOOP; CHECK(ok, "P9 an engine without SLIP LOOP: it says so, the pads stay what they are"); I.hop = 2; ok = 1;
    for (int again = 0; again < 2; again++) { pad_cmd(DC_K_SLIPLOOP, 0); for (int p = 0; p < 4; p++) { c = pad_cmd(DC_K_PAD + p, 0); ok &= c.op == DC_C_SLIP && c.v == SLIPS[again][p] && H.pads.n == 1; H.n = 0; dc_pads_up(&H, p); ok &= dc_take(&H, &c) && c.op == DC_C_SLIP && !c.v && !H.pads.n; } }
    CHECK(ok, "P9 SLIP LOOP: 1/16, 1/8, 1/4, 1/2, again 1, 2, 1/3, 3/4 of a beat; let go: out of it"); pad_cmd(DC_K_SLIPLOOP, 0);
    pad_cmd(DC_K_PAD, 0); I.loop = 2; I.n32 = 2; c = pad_cmd(DC_K_PAD + 3, 0); ok = c.op == DC_C_SLIP && c.v == 16; H.n = 0; dc_pads_up(&H, 3); ok &= dc_take(&H, &c) && c.op == DC_C_SLIP && c.v == 2; CHECK(ok, "P9 two pads: the latest counts, let go: the one that is held still");
    ok = SAYS("SLIP LOOP 1/16 BEAT, WHILE YOU HOLD THE PAD") && !pad_cmd(DC_K_CALLNEXT, 0).op && !pad_cmd(DC_K_RELOOP, 0).op; pad_cmd(DC_K_PAD + 1, 0); H.n = 0; dc_pads_up(&H, 0); ok &= !dc_take(&H, &c); dc_pads_up(&H, 1); ok &= dc_take(&H, &c) && !c.v; CHECK(ok, "P9 the first pad is let go: nothing changes, then the other: out; the loop's own buttons rest meanwhile");
    ok = !pad_cmd(DC_K_PAD, 0).op && SAYS("FIRST END THE LOOP: RELOOP/EXIT") && !H.pads.n; I.loop = 0; I.n32 = 0; CHECK(ok, "P9 in another loop: first out of that"); pad_cmd(DC_K_BEATLOOP, 0);
    CHECK(pad_cmd(DC_K_LOOPIN, 0).op == DC_C_IN && pad_cmd(DC_K_LOOPOUT, 0).op == DC_C_OUT && pad_cmd(DC_K_RELOOP, 0).op == DC_C_EXIT, "P4 LOOP IN, LOOP OUT, RELOOP/EXIT");
    I.loop = 0; ok = !pad_cmd(DC_K_CALLNEXT, 0).op && SAYS("FOR MEMORY CUES FIRST STOP DECK 3"); I.x = DC_X_STANDS; c = pad_cmd(DC_K_CALLNEXT, 0); ok &= c.op == DC_C_CALL && c.v == 1; c = pad_cmd(DC_K_CALLPREV, 0); ok &= c.op == DC_C_CALL && !c.v; I.x = DC_X_PLAYS; I.loop = 2; c = pad_cmd(DC_K_CALLNEXT, 0); ok &= c.op == DC_C_SIZE && c.v == 1; c = pad_cmd(DC_K_CALLPREV, 0); CHECK(ok && c.op == DC_C_SIZE && !c.v, "P4 the CALL buttons double and halve a loop; without one, while it stands, they go to the memory cues");
    H.pads.mode = DC_PADS_LOOP; ok = 1; for (int k = DC_K_HOTCUE; k < DC_K_PAD + 4; k++) { c = pad_cmd(k, 1); ok &= !c.op && SAYS("NOT ON DECK 3 YET"); } CHECK(ok, "P5 with SHIFT: nothing, and it says so");
    H.pads.mode = DC_PADS_HOT; H.pads.page[0] = 1; c = pad_cmd(DC_K_PAD + 2, 1); ok = c.op == DC_C_UNCUE && c.v == 6; I.x = DC_X_STANDS; ok &= pad_cmd(DC_K_PAD, 1).op == DC_C_UNCUE; I.x = DC_X_PLAYS; CHECK(ok, "P5 but SHIFT + a pad of HOT CUE deletes that one, also while it stands"); H.pads.page[0] = 0;
    dc_say_why(&H, &I, DC_W_H_SET, 1); ok = SAYS("HOT CUE B SET, UNTIL THE NEXT SONG"); dc_say_why(&H, &I, DC_W_H_GONE, 7); CHECK(ok && SAYS("HOT CUE H DELETED ON DECK 3 ONLY"), "P5 the words say that nothing goes to the stick"); H.why = 0;
    /* when it cannot be */
    I.loop = 0; I.x = DC_X_STANDS; I.follow = DC_FW_WILL; pad_cmd(DC_K_BEATLOOP, 0); ok = !pad_cmd(DC_K_PAD, 0).op && SAYS("FIRST: PLAY DECK 3") && !pad_cmd(DC_K_LOOPIN, 0).op; H.pads.mode = DC_PADS_HOT; H.pads.page[0] = 0; c = pad_cmd(DC_K_PAD + 1, 0); CHECK(ok && c.op == DC_C_HOT && c.v == 1, "P6 it stands: a hot cue starts it, a loop or a jump says what comes first");
    I.x = DC_X_LOADS; ok = !pad_cmd(DC_K_PAD, 0).op && SAYS("THE SONG IS STILL LOADING"); I.x = DC_X_NONE; ok &= !pad_cmd(DC_K_PAD, 0).op && SAYS("NO SONG ON DECK 3: SHIFT + LOAD"); CHECK(ok, "P6 no song, or one that is loading");
    I.x = DC_X_PLAYS; I.follow = DC_FW_WILL; CHECK(!pad_cmd(DC_K_PAD, 0).op && SAYS("WAIT: DECK 3 STARTS ON THE BAR"), "P6 it waits for its bar");
    I.follow = DC_FW_IN; I.give = GV_THERE; I.give_to = 1; ok = 1; for (int k = DC_K_LOOPIN; k < DC_K_PAD + 4; k++) ok &= !pad_cmd(k, 0).op && SAYS("NOT NOW: SONG MOVES TO DECK 2"); CHECK(ok, "P6 while deck 2 takes the song its place does not jump"); I.give = 0;
    /* the right side, and the hands on deck 1 */
    H.why = 0; ok = 1; for (int k = DC_K_HOTCUE; k < DC_K_PAD + 4; k++) ok &= !dc_press(&H, &I, k, 1, 0); H.side = -1; for (int k = DC_K_HOTCUE; k < DC_K_PAD + 4; k++) ok &= !dc_press(&H, &I, k, 0, 0); CHECK(ok && !H.n, "P7 deck 2's pads, and deck 1's with the hands there, are the player's");
    H.side = 0; I.loop = 2; I.n32 = 128; H.why = 0; ok = SAYS("LOOP 4 BEATS. RELOOP/EXIT: END THE LOOP"); I.n32 = 16; ok &= SAYS("LOOP 1/2 BEAT. RELOOP/EXIT: END THE LOOP"); dc_loop_text(100, t, sizeof t); CHECK(ok && !strcmp(t, "LOOP"), "P8 a loop that runs says its size and the way out"); I.loop = 0; I.hop = 0;
}
