/* host_terminal_files.h -- ExtendRR: part of host_terminal_test.c: the terminal's explorer, the file that is open in it, the rules of
 * the keys, and what a sound file says about itself. The sounds are only headers made here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/lookinside/li_what.c"
#define FX (&tt->fx)
#define USB "/tmp/tt_media/usb1"
#define LEFT_ 38                                 /* columns of the left side */
static tt_cell t_seen[TT_ROWS + 1][TT_COLS];
static int sees(const char *t)                   /* in the explorer's own picture */
{
    char row[TT_COLS + 1];
    for (int r = 0; r <= TT_ROWS; r++) for (int c = 0; c < TT_COLS; c++) t_seen[r][c] = (tt_cell){ ' ', 0 };
    tt_files_draw(t_seen);
    for (int r = 0; r <= TT_ROWS; r++) { for (int c = 0; c < TT_COLS; c++) row[c] = (char)t_seen[r][c].ch; row[TT_COLS] = 0; if (strstr(row, t)) return 1; }
    return 0;
}
static void t_picture(void) { sees("\1"); for (int r = 0; r <= TT_ROWS; r++) { for (int c = 0; c < TT_COLS; c++) putchar(t_seen[r][c].ch ? t_seen[r][c].ch : ' '); putchar('\n'); } printf("---- said: %s\n", tt->said); }
static int bar(const char *key, const char *does) { const char *w[12]; int n = tt_words(w); for (int i = 0; i < n; i += 2) if (!strcmp(w[i], key)) return !strcmp(w[i + 1], does); return !does[0]; }
static int still(void)                           /* nothing is asked for any more, and the right side is there */
{
    for (long t = xrr_now_ms(); xrr_now_ms() - t < 4000;) { if (P.tick(xrr_now_ms())) P.whole(px); if (tt->run && !FX->ask && (FX->open || !FX->moved)) return 1; usleep(2000); }
    return 0;
}
static int on(const char *name)                  /* the knob, until the cursor is on it */
{
    if (!still()) return 0;
    int to = strcmp(name, "..") ? -1 : 0;
    for (int i = 0; to < 0 && i < tt->names.n; i++) if (!strcmp(li_name(&tt->names, i), name)) to = i + (strcmp(FX->dir, "/") != 0);
    if (to < 0) { printf("     no %s in here\n", name); return 0; }
    for (int i = 0; i < 9000 && FX->cur != to; i++) P.turn(FX->cur < to ? 1 : -1, 0);
    return still() && FX->cur == to;
}
static int size_of(const char *name, const char *size)      /* the row on the left has both */
{
    char row[LEFT_ + 1]; int ok = 0;
    sees("\1");
    for (int r = 2; r <= TT_ROWS; r++) { for (int c = 0; c < LEFT_; c++) row[c] = (char)t_seen[r][c].ch; row[LEFT_] = 0; const char *s = strstr(row, size); ok |= !strncmp(row + 1, name, strlen(name)) && s && s[-1] == ' ' && !s[strlen(size) + strspn(s + strlen(size), " ")]; }
    return ok;
}
static int into(const char *name) { if (!on(name)) return 0; P.push(); return still(); }
static int files_(void) { leave(); take("files"); return still(); }
static void step_back(void) { P.back(); still(); }
static void hold(long ms) { uint8_t b[16] = { 0 }; t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, b); ticks((int)ms); t_key(RRP_KEY_BACK, 0, RRP_OP_UP, b); }

static void explorer(void)
{
    char *big = malloc(400000); int n = 0;
    world(); mkdir(USB "/ExtendRR_LOG", 0700); puts_(USB "/ExtendRR_LOG/terminal-1.txt", "said before\n"); puts_(USB "/PIONEER/rekordbox/info.txt", "found it\nand more\n"); mkdir(USB "/PIONEER/USBANLZ", 0700);
    for (int i = 1; i <= 30000; i++) n += sprintf(big + n, "row %d\n", i); put(USB "/deep.txt", big, (size_t)n);
    for (int i = 0; i < 200000; i++) big[i] = (char)(i % 251); put(USB "/raw.bin", big, 200000);
    memset(big, 'z', 100000); put(USB "/wide.txt", big, 100000); free(big);
    snprintf(tt_cwd, sizeof tt_cwd, "%s", XRR_DIR);
    P.open(); if (tt->keys) P.turn(1, 0);
    CHECK(files_() && !strcmp(FX->dir, XRR_DIR) && sees("ExtendRR.txt") && sees("cache/") && sees("../"), "E1 files begins where the prompt is");
    CHECK(sees("SHIFT + pad  1 stick 1  2 stick 2  3 ExtendRR_LOG  4 home  1 system"), "E2 the places have their names on the screen");
    CHECK(on("ExtendRR.txt") && sees("rrfx = on") && sees("45 bytes"), "E3 a text: its first lines at once, without a push"); shot("b10-terminal-files-1");
    CHECK(on("..") && sees("One folder up") && sees("in here: 1 folders, "), "E4 the way up");
    /* places */
    uint8_t b[16] = { 0 }; ticks(20); t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); ticks(150); shot("b10-terminal-files-places");
    CHECK(press(RRP_KEY_PAD1, 1) == 3, "pad 1"); ticks(150); CHECK(still() && !strcmp(FX->dir, USB) && sees("PIONEER/"), "E5 SHIFT + pad 1: stick 1");
    press(RRP_KEY_PAD1 + 1, 1); ticks(150); CHECK(still() && !strcmp(FX->dir, USB) && !strcmp(tt->said, "there is no stick in USB 2"), "E6 no stick 2: said so, and we stay");
    press(RRP_KEY_PAD1 + 2, 1); ticks(150); CHECK(still() && !strcmp(FX->dir, USB "/ExtendRR_LOG") && on("terminal-1.txt") && sees("said before"), "E7 ExtendRR_LOG is found");
    press(RRP_KEY_PAD1, 2); ticks(150); CHECK(still() && !strcmp(FX->dir, "/") && !sees("../") && FX->cur == 0, "E8 the system: its top has no way up");
    press(RRP_KEY_PAD1 + 3, 2); ticks(60); CHECK(!strcmp(FX->dir, "/"), "E9 a pad without a place does nothing");
    int saves = t_puts; press(RRP_KEY_KNOB, 0); ticks(60); CHECK(t_puts == saves && strstr(tt->said, "only the text at the prompt"), "E10 SHIFT + PUSH in here saves nothing, and says how");
    press(RRP_KEY_PAD1, 1); ticks(150); still(); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b);
    /* a stick with one partition folder, as on the player */
    mkdir("/tmp/tt_media/usb2", 0700); mkdir("/tmp/tt_media/usb2/sda1", 0700); mkdir("/tmp/tt_media/usb2/sda1/Music", 0700); mkdir("/tmp/tt_media/usb2/sda1/two", 0700);
    tt_files_place(1); CHECK(still() && !strcmp(FX->dir, "/tmp/tt_media/usb2/sda1") && sees("Music/"), "E11 through the folder of its partition");
    rmdir(USB "/ExtendRR_LOG") || unlink(USB "/ExtendRR_LOG/terminal-1.txt") || rmdir(USB "/ExtendRR_LOG"); if (system("rm -rf " USB "/ExtendRR_LOG")) fails++;
    tt_files_place(2); CHECK(still() && !strcmp(FX->dir, "/tmp/tt_media/usb2/sda1") && strstr(tt->said, "no ExtendRR_LOG on a stick yet"), "E12 none on either: said so");
    mkdir("/tmp/tt_media/usb2/sda1/ExtendRR_LOG", 0700); tt_files_place(2); CHECK(still() && !strcmp(FX->dir, "/tmp/tt_media/usb2/sda1/ExtendRR_LOG") && sees("empty folder"), "E13 on the second one");
    /* down three folders and back */
    tt_files_place(0); still();
    CHECK(size_of("none.txt", "0") && size_of("notes.txt", "40") && size_of("oneline.txt", "292 KB") && size_of("song.bin", "13"), "E13b each size stands beside its own name, also after other folders");
    CHECK(on("PIONEER") && sees("2 folders, 0 files") && sees("rekordbox/"), "E14 a folder: what is in it, without a push"); shot("b10-terminal-files-2");
    P.push(); CHECK(!FX->ask && !strcmp(FX->dir, USB "/PIONEER"), "E15 PUSH: in it at once, for it has been read already");
    CHECK(still() && into("rekordbox") && on("info.txt") && sees("found it"), "E16 and on"); P.push(); CHECK(still() && FX->open && sees("and more") && sees("end"), "E17 PUSH on a file opens it over the whole screen"); shot("b10-terminal-files-3");
    CHECK(bar("BACK", "the folder") && bar("PUSH", "grep, tail ..") && bar("TURN", "scroll"), "E18 the last row has what the keys do now");
    step_back(); CHECK(!FX->open && !strcmp(li_name(&tt->names, FX->cur - 1), "info.txt"), "E19 BACK: the folder, on the same file");
    step_back(); CHECK(!strcmp(FX->dir, USB "/PIONEER") && !strcmp(li_name(&tt->names, FX->cur - 1), "rekordbox"), "E20 BACK: up, on the folder we were in");
    step_back(); CHECK(!strcmp(FX->dir, USB) && !strcmp(li_name(&tt->names, FX->cur - 1), "PIONEER"), "E21 and again");
    into("PIONEER"); CHECK(on("..") && (P.push(), still()) && !strcmp(FX->dir, USB), "E22 PUSH on .. is the same way up");
    /* out of it: it was cd */
    into("PIONEER"); into("rekordbox"); on("info.txt"); hold(700); CHECK(!tt->run && !strcmp(tt_cwd, USB "/PIONEER/rekordbox"), "E23 BACK held: the prompt, in that folder");
    CHECK(says("$ files\n") && !says("^C"), "E24 one line about it"); tt_clear();
    CHECK(run("ls [here]") && says("info.txt") && take("cat") && settle(2000) && (P.push(), settle(2000)) && says("found it"), "E25 ls and cat go on from there, and cat begins at that file");
    CHECK(files_() && FX->cur == 1 && on("info.txt"), "E26 files again: where we were");
    /* actions of a file */
    P.push(); still(); P.push(); CHECK(FX->acts && sees("[end]") && sees("grep") && sees("[start]") && bar("BACK", "the text"), "E27 PUSH in a file: a row of actions"); shot("b10-terminal-files-4"); P.back(); CHECK(FX->open && !FX->acts, "E28 BACK takes it away");
    P.push(); P.turn(1, 0); P.push(); CHECK(!tt->run && tt->n == 1 && !strcmp(tt->cmd->name, "grep") && !strcmp(tt->arg[2], USB "/PIONEER/rekordbox/info.txt"), "E29 grep: only the word is missing"); shot("b10-terminal-files-grep");
    P.back(); CHECK(still() && FX->open && sees("found it"), "E30 BACK: the file again");
    P.push(); P.turn(1, 0); P.push(); take("[abc...]"); take("m"); take("o"); take("[ok]"); CHECK(settle(3000) && says("and more") && says("1 line of 2"), "E31 its lines are on the prompt"); CHECK(bar("BACK", "the file"), "E32 the last row says so");
    P.back(); CHECK(still() && FX->open, "E33 BACK: the file again"); step_back(); CHECK(!FX->open && !strcmp(FX->dir, USB "/PIONEER/rekordbox"), "E34 and its folder");
    into("info.txt"); P.push(); P.turn(1, 0); P.turn(1, 0); P.push(); CHECK(settle(2000) && says("$ tail "), "E35 tail"); P.back(); still(); P.push(); for (int i = 0; i < 3; i++) P.turn(1, 0); P.push(); CHECK(settle(2000) && says("$ cat "), "E36 cat");
    take("clear"); CHECK(tt->came == 0 && P.back() == 0, "E37 another command: BACK is not the file any more");
    /* a long one */
    files_(); tt_files_place(0); still(); into("deep.txt"); CHECK(sees("row 23 ") && !sees("row 24 "), "E38 a long text"); P.turn(1, 0); CHECK(sees("row 24 ") && !sees("row 1 "), "E39 a detent: a row"); P.turn(1, 1); CHECK(sees("row 30 "), "E40 a quick turn: six");
    P.shift_turn(1); CHECK(sees("row 29 ") && sees("row 51 "), "E41 SHIFT + TURN: a page, one row of the last still there"); P.shift_turn(-1); P.turn(-1, 1); P.turn(-1, 0); P.turn(-1, 0); CHECK(sees("row 1 ") && FX->row == 0, "E42 and back to the first");
    { int bad = 0, at = 1; char w[40]; for (int i = 0; i < 1500; i++) { P.shift_turn(1); if (i % 3 == 0) ticks(8); still(); snprintf(w, sizeof w, "row %d ", at); (void)w; if (FX->row < tt->a.at || FX->row > tt->a.at + (uint32_t)tt->a.got) bad++; } CHECK(!bad && sees("row 30000 ") && sees("end"), "E43 through all of it, piece after piece, to its last row"); }
    for (int i = 0; i < 700; i++) { P.shift_turn(-1); still(); } CHECK(FX->row > 0 && tt->a.text[FX->row - tt->a.at] == 'r', "E44 on the way back a row still begins where it begins");
    for (int i = 0; i < 800; i++) { P.shift_turn(-1); still(); } CHECK(!FX->row && sees("row 1 "), "E45 and to the first one");
    P.push(); P.push(); CHECK(still() && sees("row 30000 ") && sees("end"), "E46 [end] at once"); P.push(); for (int i = 0; i < 4; i++) P.turn(1, 0); P.push(); CHECK(still() && sees("row 1 ") && !FX->row, "E47 [start]"); step_back();
    into("wide.txt"); P.shift_turn(1); P.turn(-1, 0); CHECK(FX->row == 20 * TT_COLS && sees("zzzz"), "E48 a line without an end: row by row"); P.push(); P.push(); still(); CHECK(sees("end") && FX->row > 90000, "E49 its end"); step_back();
    into("raw.bin"); CHECK(FX->hex && sees("00000000  00 01 02 03"), "E50 no text: its bytes"); shot("b10-terminal-files-bytes"); P.turn(1, 0); CHECK(FX->row == 16 && sees("00000010  10 11"), "E51 and on"); P.push(); P.push(); still(); CHECK(sees("00030d30") && sees("end"), "E52 to its last ones"); P.push(); P.turn(1, 0); P.push(); CHECK(FX->open && !strcmp(tt->said, "not a text file"), "E53 grep is not for this"); P.back(); step_back();
    into("none.txt"); CHECK(FX->open && sees("an empty file"), "E54 an empty one"); P.turn(1, 0); P.turn(-1, 1); P.push(); P.push(); still(); step_back();
    /* what is never opened */
    CHECK(on("pipe") && sees("a device or a pipe"), "E55 a pipe is not touched"); P.push(); CHECK(!FX->open && strstr(tt->said, "never opened"), "E56 not with PUSH either");
    CHECK(on("link") && sees("a link to") && sees("notes.txt"), "E57 a link: where it leads"); P.push(); CHECK(!FX->open && strstr(tt->said, "not followed"), "E58 and it is not followed");
    on("many"); CHECK(sees("0 folders, 3000 files, and more") && sees("and 2982 more"), "E59 five thousand names"); P.push(); CHECK(still() && tt->names.n == LI_NAMES, "in"); shot("b10-terminal-files-many"); for (int i = 0; i < 160; i++) P.shift_turn(1); CHECK(FX->cur == LI_NAMES && (still(), sees("3000 of 3000, and more")), "E60 SHIFT + TURN: page by page to the last"); step_back(); CHECK(FX->cur > 0 && !strcmp(li_name(&tt->names, FX->cur - 1), "many"), "E61 BACK: on it");
    into("odd"); for (int i = 0; i < tt->names.n; i++) { P.turn(1, 0); still(); shot(NULL); } CHECK(FX->cur == tt->names.n, "E62 odd names"); step_back();
    /* a bad day */
    on("notes.txt"); SET(t_loads, 1); P.turn(-1, 0); ticks(900); CHECK(FX->ask && !FX->look, "E63 a deck loads: the right side waits"); shot("b10-terminal-files-waits"); P.turn(-1, 0); CHECK(!FX->ask, "E64 and the knob goes on"); SET(t_loads, 0); CHECK(still(), "E65 then it is there");
    on("notes.txt"); FX->look = 0; SET(t_stuck, 1); P.push(); ticks(500); int asked = FX->ask; P.back(); CHECK(asked && !FX->open && tt->run, "E66 a stick that does not answer: BACK gives up on it"); hold(700); CHECK(!tt->run, "E67 and BACK held leaves"); SET(t_stuck, 0); ticks(100);
    files_(); tt_files_place(0); still(); mkdir(USB "/gone", 0700); tt_files_place(0); still(); on("gone"); FX->look = 0; rmdir(USB "/gone"); P.push(); CHECK(still() && !strcmp(FX->dir, USB) && !strcmp(tt->said, "The file is gone"), "E68 a folder that is gone: said so, and we stay");
    puts_(USB "/zz gone.txt", "x\n"); tt_files_place(0); still(); on("zz gone.txt"); unlink(USB "/zz gone.txt"); FX->look = 0; P.push(); CHECK(still() && FX->open && sees("The file is gone"), "E69 a file that is gone"); step_back();
    leave(); snprintf(tt_cwd, sizeof tt_cwd, "/tmp/nowhere/x"); CHECK(files_() && !strcmp(FX->dir, XRR_DIR), "E70 the folder of the prompt is gone: home");
    /* long names, deep folders */
    { char deep[900], w[260]; memset(w, 'd', 250); w[250] = 0; snprintf(deep, sizeof deep, USB); for (int i = 0; i < 3; i++) { strcat(deep, "/"); strcat(deep, w); mkdir(deep, 0700); } strcat(deep, "/f.txt"); puts_(deep, "deep\n"); }
    tt_files_place(0); still(); for (int i = 0; i < 3; i++) { P.turn(-1, 0); FX->cur = 1; for (int k = 0; k < tt->names.n; k++) if (li_name(&tt->names, k)[0] == 'd' && li_type(&tt->names, k) == LT_DIR) FX->cur = k + 1; FX->look = 0; P.push(); still(); } CHECK(sees("f.txt") && strlen(FX->dir) > 760, "E71 deep down"); shot("b10-terminal-files-deep"); into("f.txt"); CHECK(FX->open && sees("deep"), "E72 its file"); P.whole(px);
    P.close(); CHECK(!tt, "E73 closed in the middle of it");
}

/* One set of rules: BACK short and held, through the player's own key, and the fewer steps of cd */
static void by_hand(void)
{
    uint8_t b[16] = { 0 }; int r = 0;
    world(); snprintf(tt_cwd, sizeof tt_cwd, "%s", XRR_DIR); P.open(); ticks(60);
    take("cd"); settle(2000); char it[300]; int col; tt_item(0, it, sizeof it, &col); CHECK(!strcmp(it, "../"), "H1 cd: ../ is first"); tt_item(1, it, sizeof it, &col); CHECK(!strcmp(it, "[here]"), "H2 then [here]"); tt_item(tt->p.cur, it, sizeof it, &col); CHECK(!strcmp(it, "cache/"), "H3 and the cursor is on the first folder"); shot("b10-terminal-cd");
    CHECK(take("/tmp/tt_media/") && settle(2000), "H4"); tt_item(tt->p.cur, it, sizeof it, &col); CHECK(!strcmp(it, "usb1/"), "H5 PUSH goes in and stands on its first folder"); P.push(); settle(2000); CHECK(take("PIONEER/") && take("../") && settle(2000), "H6 ../"); tt_item(tt->p.cur, it, sizeof it, &col); CHECK(!strcmp(tt->arg[1], "/tmp/tt_media/usb1/") && !strcmp(it, "PIONEER/"), "H7 up, on the folder we came from");
    CHECK(take("[here]") && settle(2000) && !strcmp(tt_cwd, USB), "H8 [here]");
    CHECK(run("cd ../ ../ [here]") && !strcmp(tt_cwd, "/tmp"), "H9 ../ from the start"); CHECK(run("cd ~/ ../ [here]") && !strcmp(tt_cwd, "/tmp"), "H10 up from home"); CHECK(run("cd / [here]") && !strcmp(tt_cwd, "/"), "H11 the top"); take("cd"); settle(2000); tt_item(0, it, sizeof it, &col); CHECK(!strcmp(it, "[here]"), "H12 it has no way up"); leave();
    take("ls"); settle(2000); tt_item(tt->p.cur, it, sizeof it, &col); CHECK(!strcmp(it, "[here]"), "H13 ls: [here] first, PUSH twice is all"); leave();
    run("cd ~/ [here]");
    /* BACK through its key */
    ticks(50); CHECK(t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, b) == 1, "H14 BACK is ours"); r = P.tick(xrr_now_ms()); CHECK(r != 2, "H15 down: nothing yet"); CHECK(t_key(RRP_KEY_BACK, 0, RRP_OP_UP, b) == 1, "H16 its end too"); CHECK(P.tick(xrr_now_ms()) == 2, "H17 a short one on an empty line: out of the page");
    take("cat"); settle(2000); hold(60); ticks(60); CHECK(!tt->n, "H18 a short one takes one part away");
    take("cd"); settle(2000); take("/tmp/tt_media/"); take("usb1/"); settle(2000); hold(700); CHECK(!tt->n && !tt->run, "H19 held: the empty line, however much was typed"); ticks(200); CHECK(!tt->n, "H20 and nothing more when it is let go");
    t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, b); r = 0; for (int i = 0; i < 200 && r != 2; i++) { r = P.tick(xrr_now_ms()); usleep(5000); } CHECK(r == 2, "H21 held on an empty line: out"); t_key(RRP_KEY_BACK, 0, RRP_OP_UP, b); r = P.tick(xrr_now_ms()); CHECK(r != 2, "H22 once");
    take("top"); ticks(200); hold(700); CHECK(!tt->run, "H23 out of top"); take("log"); take("[Enter]"); ticks(200); for (int i = 0; i < 60; i++) tt_say(TC_TEXT, "row %d\n", i); P.turn(-1, 0); CHECK(tt->up == 1 && bar("TURN", "look back"), "H24 in the log TURN looks back"); P.turn(-1, 1); CHECK(tt->up == 1 + TT_FAST, "H25 quickly"); P.turn(1, 1); P.turn(1, 0); CHECK(!tt->up, "H26 and on again"); hold(700); CHECK(!tt->run, "H27 out of the log");
    t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); CHECK(t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, b) == 0 && t_key(RRP_KEY_BACK, 0, RRP_OP_UP, b) == 0, "H28 SHIFT + BACK is the menu's"); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b);
    CHECK(run("help keys") && tt->keys, "H29 help keys"); shot(NULL); ticks(50); hold(60); ticks(60); CHECK(!tt->keys && tt, "H30 any key takes it away, and only that");
    ticks(50); t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, b); P.close(); CHECK(t_key(RRP_KEY_BACK, 0, RRP_OP_UP, b) == 1 && t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, b) == 0, "H31 closed while it is held: its end is ours, the next is not"); t_key(RRP_KEY_BACK, 0, RRP_OP_UP, b);
    P.open(); for (int i = 0; i < 5; i++) { r = P.tick(xrr_now_ms()); CHECK(r != 2, "H32 and nothing is left of it"); } usleep(1700000); CHECK(t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, b) == 0, "H33 the menu hangs: BACK is not taken"); t_key(RRP_KEY_BACK, 0, RRP_OP_UP, b); P.close();
}

/* ---- sounds, only their first bytes ---- */
static void b4(unsigned char *p, uint32_t v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
static void l4(unsigned char *p, uint32_t v) { p[3] = (unsigned char)(v >> 24); p[2] = (unsigned char)(v >> 16); p[1] = (unsigned char)(v >> 8); p[0] = (unsigned char)v; }
static void songs(void)
{
    unsigned char p[4096]; char o[200]; unsigned s = 5;
#define SONG(n, at, size) (li_what("a.dat", (const char *)p, n, at, size, o, sizeof o))
    memset(p, 0, sizeof p); memcpy(p, "RIFF", 4); l4(p + 4, 36 + 44100 * 4 * 125); memcpy(p + 8, "WAVEfmt ", 8); l4(p + 16, 16); p[20] = 1; p[22] = 2; l4(p + 24, 44100); l4(p + 28, 44100 * 4); p[32] = 4; p[34] = 16; memcpy(p + 36, "data", 4); l4(p + 40, 44100 * 4 * 125);
    CHECK(!SONG(4096, 0, 44 + 44100 * 4 * 125) && !strcmp(o, "WAV\n44.1 kHz, 16 bit, stereo\n2:05 long"), "S1 a WAV"); SONG(4096, 0, 44 + 44100 * 4 * 60); CHECK(strstr(o, "1:00 long") != NULL, "S2 cut off: what is really there"); p[32] = 0; SONG(4096, 0, 1000); CHECK(!strstr(o, "long"), "S3 no division by nothing"); l4(p + 24, 0); SONG(4096, 0, 1000); CHECK(!strcmp(o, "WAV"), "S4 no rate");
    memset(p, 0, sizeof p); memcpy(p, "FORM", 4); memcpy(p + 8, "AIFFCOMM", 8); b4(p + 16, 18); p[21] = 2; b4(p + 22, 48000 * 61); p[27] = 24; p[28] = 0x40; p[29] = 0x0e; b4(p + 30, 0xbb800000u); SONG(4096, 0, 9000000); CHECK(!strcmp(o, "AIFF\n48.0 kHz, 24 bit, stereo\n1:01 long"), "S5 an AIFF");
    memset(p, 0, sizeof p); memcpy(p, "fLaC", 4); p[7] = 34; { uint64_t v = (uint64_t)96000 << 44 | (uint64_t)1 << 41 | (uint64_t)23 << 36 | (uint64_t)96000 * 3600; b4(p + 18, (uint32_t)(v >> 32)); b4(p + 22, (uint32_t)v); } SONG(4096, 0, 9000000); CHECK(!strcmp(o, "FLAC\n96.0 kHz, 24 bit, stereo\n60:00 long"), "S6 a FLAC");
    memset(p, 0, sizeof p); for (int i = 0; i < 4; i++) b4(p + i * 1044, 0xfffbe000u); CHECK(!SONG(4096, 0, 320 * 125 * 200) && !strcmp(o, "MP3, 320 kbit/s\n44.1 kHz, stereo\nabout 3:20 long"), "S7 an MP3");
    memcpy(p + 36, "Xing", 4); p[43] = 1; b4(p + 44, 44100 / 1152 * 100); SONG(4096, 0, 5000000); CHECK(strstr(o, "variable bit rate") && strstr(o, "\n1:39 long"), "S8 one that changes, by its own count"); { unsigned char q[4096]; memcpy(q, p, 4096); memset(p, 0, 4096); memcpy(p, "ID3\4\0\0", 6); p[7] = 8; CHECK(SONG(4096, 0, 9000000) == 10 + (8u << 14) && !strcmp(o, "MP3"), "S9 a tag first: it says where the sound is"); CHECK(!SONG(4096, 0, 5000) , "S10 a tag longer than the file"); memcpy(p, q, 4096); CHECK(!SONG(4096, 131082, 9000000) && strstr(o, "1:39"), "S11 and there it is"); }
    memset(p, 0, 4096); memcpy(p, "PMAI", 4); SONG(4096, 0, 5000); CHECK(strstr(o, "beat grid") != NULL, "S12 an analysis of rekordbox"); p[0] = 1; SONG(4096, 0, 5000); CHECK(!o[0], "S13 anything else: nothing");
    static const char *const HEAD[] = { "RIFF....WAVEfmt ", "FORM....AIFFCOMM", "fLaC", "ID3", "\xff\xfb", "PMAI", "RIFF....WAVEdata" };
    for (int i = 0; i < 300000; i++) { s = s * 1103515245u + 12345u; int n = (int)(s >> 16 & 63) + (i % 9 == 0 ? 2000 : 0); for (int k = 0; k < 80; k++) { s = s * 1103515245u + 12345u; p[k] = (unsigned char)(s >> 16); } const char *h = HEAD[i % 7]; memcpy(p, h, strlen(h)); char *q = malloc((size_t)n + 1); memcpy(q, p, (size_t)n); li_what("a", q, n, i % 13 == 0 ? s : 0, (int64_t)(s % 7 ? s : 0), o, sizeof o); if (strlen(o) >= sizeof o) { CHECK(0, "S14"); break; } free(q); }
    CHECK(1, "S14 300000 files that are cut or wrong");
    /* through the explorer: the second look, behind the tag */
    world(); { unsigned char *f = calloc(1, 60000); memcpy(f, "ID3\4\0\0", 6); f[7] = 1; for (int i = 16394; i + 4 < 60000; i += 1044) b4(f + i, 0xfffbe000u); put(USB "/a.mp3", f, 60000); free(f); }
    P.open(); ticks(30); files_(); tt_files_place(0); CHECK(on("a.mp3") && sees("MP3, 320 kbit/s") && sees("about 0:01 long"), "S15 on the right side"); shot("b10-terminal-files-song"); P.close();
}
