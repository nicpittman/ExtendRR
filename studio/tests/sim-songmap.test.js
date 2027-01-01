/* The song map as rows (galaxy = on): source/src/mods/galaxy/gal_board.c, gal_page.c, and the buttons above the screen
 * (../browse/browser_keys.c). Through the production C, on a stick of 600 made-up songs. The looks from before: sim-galaxy.test.js.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, press, turn, withShift, KEY, OP, RELEASE } from "./fixtures/sim.mjs";
import { madeUpLibrary } from "../sim/library-made-up.js";

const TRACK_MARK = 0x0409, library = madeUpLibrary(600);
const folders = { ...library, playlists: [{ name: "Club", playlists: ["Warm Up", "Peak Time", { name: "Late", playlists: ["After Hours", "Opening Set", "Late and Low"] }] }, "Garage Party", "Rollers", { name: "Home", playlists: ["Sunrise", "Friends' Night", "Terrace"] }] };
const config = (more) => `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style|list_foot|galaxy|screen_keys|tag_list) = .*$/gm, "")}\nbrowser = mods\nmenu_style = professional\nlist_foot = extendrr\ngalaxy = on\nscreen_keys = extendrr\ntag_list = extendrr\n${more}\n`;
const start = async (songs = library, more = "") => { const engine = await boot("", { config: config(more), library: songs }); engine.step(3000); press(engine, KEY.BROWSE); engine.step(1200); return engine; };
const mark = (engine) => { press(engine, TRACK_MARK); engine.step(1500); };                    /* on the row of USB1, where the list opens */
const open = async (songs, more) => { const engine = await start(songs, more); mark(engine); return engine; };
const push = (engine) => { press(engine, KEY.KNOB); engine.step(1500); }, back = (engine) => { press(engine, KEY.BACK); engine.step(1500); };
const go = (engine, id, ms = 30) => { press(engine, id, 0, ms); engine.step(1500); };
const words = (engine) => engine.menu.texts().filter((text) => text.wide === 800), texts = (engine) => words(engine).map((text) => text.text);
const after = (engine, key) => { const all = words(engine), at = all.findIndex((text) => text.text === `${key}: ` && text.y === 34); return at < 0 ? undefined : all[at + 1].text; };       /* what the line at the top says of PUSH, of BACK */
const path = (engine) => words(engine).find((text) => text.y === 34 && / songs?$/.test(text.text))?.text;
const title = (engine) => words(engine).find((text) => text.y === 384 && !/^(NEXT \d+|\d+|[\d.]+|\d+[AB])$/.test(text.text))?.text;
const short = (text) => text.replace(/ \(Original Mix\)$/, "");                                  /* a row leaves that out */
const nth = (engine) => words(engine).find((text) => /^NEXT \d+$/.test(text.text))?.text;
const rows = (engine) => words(engine).filter((text) => text.y >= 52 && text.y < 350 && text.x < 100 && text.text !== "Tempo in BPM" && !/^\d+$/.test(text.text)).map((text) => text.text);
const names = (engine) => words(engine).filter((text) => text.y >= 52 && text.y < 335 && text.x >= 178 && !/^\d$/.test(text.text));
const maps = (engine) => logged(engine).filter((line) => /^GALAXY /.test(line)), last = (engine) => maps(engine).at(-1) ?? "";
const loads = (engine) => logged(engine).filter((line) => /^BRW_LOAD .*asked/.test(line));
const showing = (engine) => engine.screenState().overlay !== null;

test("it opens on the best next song: that one has the number 1, what plays has its deck's sign, and nothing was pressed", async () => {
  const engine = await open();
  assert.match(last(engine), /^GALAXY FOLDERS, colour FIT: 600 songs in 11 groups of USB1/); assert.equal(path(engine), "USB1, 600 songs"); assert.equal(nth(engine), "NEXT 1");
  const all = names(engine).map((text) => text.text), chosen = title(engine); assert.ok(all.includes(chosen), chosen);
  const plays = library.tracks.find((track) => track.title === "Electric Satellite"); assert.ok(plays); assert.ok(all.includes("Electric Satellite"));
  const numbers = words(engine).filter((text) => text.y >= 52 && text.y < 335 && text.x >= 178 && /^[1-5]$/.test(text.text)).map((text) => text.text); for (const n of "2345") assert.ok(numbers.includes(n), `${numbers}`);
  for (const field of ["FOLDERS", "KEY", "PLAYLISTS", "GENRE", "BROWSE", "TAG LIST", "INFO", "MENU"]) assert.ok(texts(engine).includes(field), field);
  for (const word of texts(engine)) assert.doesNotMatch(word, /galaxy|star|nebula|space/i);
});

test("the row on the opening page: the stick of the song that plays, by folder; both sticks are one BACK away", async () => {
  const engine = await start(); turn(engine, -1); engine.step(200); press(engine, KEY.KNOB); engine.step(1500);
  assert.equal(path(engine), "USB1, 600 songs"); assert.equal(after(engine, "BACK"), "all of USB1 + USB2"); assert.ok(rows(engine).includes("Warm Up")); assert.equal(nth(engine), "NEXT 1");
  back(engine); assert.equal(path(engine), "USB1 + USB2, 640 songs"); push(engine); assert.equal(path(engine), "USB1, 600 songs"); back(engine); back(engine); assert.match(logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /level=0 .*'SONG MAP'/);
});

test("the first time a line says the two things that nothing else on the map says, and then never again", async () => {
  const engine = await open(), line = "Buttons above: arrange"; assert.ok(texts(engine).includes(line)); assert.ok(texts(engine).includes("PUSH: closer   BACK: wider"));
  assert.ok(!texts(engine).some((text) => /TURN: .*SHIFT \+ TURN:/.test(text)), "TURN stands in the last line, once is enough"); assert.ok(texts(engine).some((text) => /^TURN/.test(text)), "and there it is"); engine.step(4000); assert.ok(texts(engine).includes(line), "it stays while the map is open");
  mark(engine); mark(engine); assert.ok(!texts(engine).includes(line)); push(engine); assert.ok(!texts(engine).includes(line));
});

test("the four buttons above the screen arrange the songs, and the best next songs stay the same ones", async () => {
  const engine = await open(), best = title(engine);
  for (const [id, name, first] of [[KEY.TAG_LIST, "HARMONIC", /^1A {2}1B$/], [KEY.INFO, "SETS", /./], [KEY.MENU, "GENRE", /^DOWNTEMPO$/], [KEY.BROWSE, "FOLDERS", /./]]) {
    go(engine, id); assert.match(last(engine), new RegExp(`^GALAXY ${name}, colour FIT: 600 songs`)); assert.match(rows(engine)[0], first); assert.equal(title(engine), best); assert.equal(nth(engine), "NEXT 1"); assert.ok(showing(engine));
  }
});

test("the button of the field that is lit does what it always does: list menu, song info, tag list, and BROWSE closes", async () => {
  const engine = await open(); go(engine, KEY.MENU); assert.ok(texts(engine).includes("MENU: list menu")); const made = maps(engine).length;
  go(engine, KEY.MENU); assert.ok(texts(engine).includes("LIST MENU")); assert.ok(texts(engine).includes("Only this playlist")); go(engine, KEY.MENU); assert.ok(!texts(engine).includes("LIST MENU"), "and once more: it closes");
  go(engine, KEY.INFO); assert.match(last(engine), /^GALAXY SETS/); go(engine, KEY.INFO); assert.match(logged(engine).filter((line) => /^BRW_INFO/.test(line)).at(-1), /on$/); go(engine, KEY.INFO); assert.match(logged(engine).filter((line) => /^BRW_INFO/.test(line)).at(-1), /off/, "once more: it closes");
  assert.equal(maps(engine).length, made + 1); go(engine, KEY.BROWSE); assert.match(last(engine), /^GALAXY FOLDERS/); go(engine, KEY.BROWSE); assert.ok(!showing(engine), "BROWSE closes the list, as ever");
  const other = await open(); go(other, KEY.TAG_LIST); go(other, KEY.TAG_LIST); assert.match(logged(other).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /cat=17/); go(other, KEY.TAG_LIST); assert.ok(texts(other).includes("PLAYLISTS"), "TAG LIST again: back on the map");
});

test("held they do what they always do, on every field: search, main menu, Up Next", async () => {
  const find = await open(); go(find, KEY.TAG_LIST); const made = maps(find).length; go(find, KEY.BROWSE, 600); assert.match(logged(find).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /cat=5/); assert.equal(maps(find).length, made);
  const menu = await open(); go(menu, KEY.MENU, 600); assert.ok(menu.snapshot().menu); assert.equal(maps(menu).length, 1);
  const next = await open(); go(next, KEY.TAG_LIST, 1200); assert.match(logged(next).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /cat=16/);
});

test("TURN goes along the line, SHIFT + TURN to the line above and below, and a click back is the song before; the page stands still", async () => {
  const engine = await open(); engine.step(4000); for (let i = 0; i < 12; i += 1) { turn(engine, -1); engine.step(150); }      /* the knob moved: from here on the song that is chosen is the DJ's */
  const place = () => { const chosen = short(title(engine)), at = names(engine).filter((text) => text.text === chosen); return at.length === 1 ? at[0] : undefined; };
  const before = names(engine).map((text) => text.text).sort(), way = [title(engine)], rows_ = (d) => { withShift(engine, () => turn(engine, d)); engine.step(200); }; let was = place(), same = 0;
  for (let i = 0; i < 8; i += 1) { turn(engine, 1); engine.step(200); const now = place(); if (was && now) assert.ok(now.y === was.y ? now.x > was.x : now.y > was.y && now.x < was.x, `${way.at(-1)} -> ${title(engine)}`); same += was && now && now.y === was.y ? 1 : 0; was = now; way.push(title(engine)); }
  assert.deepEqual(names(engine).map((text) => text.text).sort(), before); assert.ok(same >= 3, "along the line"); assert.equal(maps(engine).length, 1, "the knob makes no new map");
  for (let i = 0; i < 8; i += 1) { way.pop(); turn(engine, -1); engine.step(200); assert.equal(title(engine), way.at(-1)); }
  for (const d of [1, -1]) {                                                             /* to the end that way, and as many clicks back */
    const there = [title(engine)]; was = place();
    for (let i = 0; i < 20; i += 1) { rows_(d); if (title(engine) === there.at(-1)) break; const now = place(); if (was && now) { assert.ok((now.y - was.y) * d > 0, "a line on"); } was = now; there.push(title(engine)); }
    assert.ok(there.length > 1 && there.length < 20, `${there.length} lines`);
    while (there.length > 1) { there.pop(); rows_(-d); assert.equal(title(engine), there.at(-1), "back the way it came"); }
  }
});

test("both looks: the keys say which way the knob goes; LIST MENU, Knob swaps the two, and Look changes the look with the same groups and song", async () => {
  const engine = await open(), said = () => { const all = texts(engine); return [all.includes("TURN: left, right") && all.includes("SHIFT + TURN: up, down"), all.includes("TURN: up, down") && all.includes("SHIFT + TURN: left, right")]; };
  const list = (what) => {                                                               /* MENU, down to that row, PUSH */
    press(engine, KEY.MENU); engine.step(600); const rows_ = new Map(words(engine).filter((text) => /^(Only this|One level up|Look$|Knob$)/.test(text.text)).map((text) => [text.y, text.text]));
    const at = [...rows_].sort((a, b) => a[0] - b[0]).findIndex(([, text]) => text === what); assert.ok(at >= 0, texts(engine).join("|")); for (let i = 0; i < at; i += 1) { turn(engine, 1); engine.step(120); } push(engine);
  };
  go(engine, KEY.MENU); turn(engine, -1); engine.step(200);                              /* by genre: from here on MENU is the LIST MENU in both looks */
  assert.deepEqual(said(), [true, false]); const song = title(engine);
  list("Look"); assert.match(last(engine), /^GALAXY GENRE/); assert.ok(!texts(engine).includes("BROWSE: close"), "the stars"); assert.equal(title(engine), song); assert.deepEqual(said(), [true, false]);
  for (const look of ["stars", "rows"]) {
    const from = title(engine); turn(engine, 1); engine.step(400); const right = title(engine); turn(engine, -1); engine.step(400); assert.equal(title(engine), from);
    withShift(engine, () => turn(engine, 1)); engine.step(400); const below = title(engine); withShift(engine, () => turn(engine, -1)); engine.step(400); assert.equal(title(engine), from);
    list("Knob"); assert.deepEqual(said(), [false, true], look); assert.equal(title(engine), from, "the song stays chosen");
    turn(engine, 1); engine.step(400); assert.equal(title(engine), below, `${look}: TURN is up and down now`); turn(engine, -1); engine.step(400); withShift(engine, () => turn(engine, 1)); engine.step(400); assert.equal(title(engine), right); withShift(engine, () => turn(engine, -1)); engine.step(400);
    list("Knob"); assert.deepEqual(said(), [true, false]); list("Look"); assert.equal(title(engine), from);
  }
  assert.match(last(engine), /^GALAXY GENRE/, "the groups are the same ones");
});

test("both looks: the knob spun goes further with every click, and the first slow click after that is a small one again", async () => {
  for (const look of ["on", "stars"]) {
    const engine = await open(library, `galaxy = ${look}`); engine.step(4000);
    const run = (d, gap) => { let clicks = 0; for (let was; clicks < 80 && was !== title(engine); clicks += 1) { was = title(engine); engine.key(KEY.KNOB, 0, OP.TURN, d); engine.step(gap); } engine.step(600); return clicks - 1; };      /* to the end */
    run(-1, 150); const slow = run(1, 150); run(-1, 150); const fast = run(1, 35);
    assert.ok(slow >= 12 && fast >= 5 && fast <= slow * 0.7, `${look}: ${slow} clicks slowly, ${fast} spun`); const there = title(engine);
    turn(engine, -1); engine.step(300); assert.notEqual(title(engine), there); turn(engine, 1); engine.step(300); assert.equal(title(engine), there, "one small step, and back");
  }
});

test("the jogs stay with their decks: the player gets every turn and touch while the map is open, and the map stands", async () => {
  for (const look of ["on", "stars"]) for (const plays of [[true, false], [false, false], [true, true]]) {
    const engine = await open(library, `galaxy = ${look}`); engine.decks.slice(0, 2).forEach((deck, i) => { deck.playing = plays[i]; }); engine.step(4000); turn(engine, 1); engine.step(400); const song = title(engine); let kept = 0;
    const event = (...what) => { kept += engine.key(...what) ? 1 : 0; engine.step(15); };
    for (const shift of [false, true]) {
      if (shift) engine.key(KEY.SHIFT, 1, OP.DOWN);
      for (const deck of [1, 2]) { event(KEY.JOG_TOUCH, deck, OP.DOWN); for (let i = 0; i < 40; i += 1) event(KEY.JOG, deck, OP.TURN, i % 2 ? -9 : 14); event(KEY.JOG_TOUCH, deck, OP.UP); for (let i = 0; i < 40; i += 1) event(KEY.JOG, deck, OP.TURN, 10); }
      if (shift) engine.key(KEY.SHIFT, 1, OP.UP);
    }
    engine.step(400); assert.equal(kept, 0, `${look}, ${plays}: nothing is kept from the player`); assert.equal(title(engine), song, "the chosen song stays");
    if (!plays[1]) assert.notEqual(engine.decks[1].positionMs, 0, "the song of the deck that rests moves with its jog");
    assert.ok(!texts(engine).some((text) => /jog/i.test(text)));
  }
});

test("PUSH closer, BACK wider: a stick, a folder, the folder in it, a playlist, and the same way back; the line says it before", async () => {
  const engine = await open(folders); assert.equal(after(engine, "BACK"), "all of USB1 + USB2"); const way = [];
  for (let i = 0; i < 6 && after(engine, "PUSH") !== "load it"; i += 1) {
    const says = after(engine, "PUSH"), song = title(engine); assert.match(says, /^only /); way.push(path(engine)); push(engine);
    assert.ok(path(engine).replace(/, [\d,]+ songs?$/, "").endsWith(` > ${says.slice(5)}`), `${says}: ${path(engine)}`); assert.equal(title(engine), song, "the song stays chosen"); assert.ok(names(engine).some((text) => text.text === song));
  }
  assert.ok(way.length >= 2, way.join(" | ")); assert.equal(after(engine, "PUSH"), "load it"); push(engine); assert.ok(texts(engine).includes("LOAD TO")); back(engine); assert.ok(!texts(engine).includes("LOAD TO"));
  while (way.length) { back(engine); assert.equal(path(engine), way.pop()); }
  back(engine); assert.equal(path(engine), "USB1 + USB2, 640 songs"); assert.equal(after(engine, "BACK"), "the list"); assert.deepEqual(rows(engine), ["USB1", "USB2"]);
  back(engine); assert.match(logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /level=0/);
});

test("any row can be opened: a key, a genre, a playlist, and in it every song has its name in the end", async () => {
  for (const [id, by] of [[KEY.TAG_LIST, "HARMONIC"], [KEY.MENU, "GENRE"], [KEY.INFO, "SETS"]]) {
    const engine = await open(); go(engine, id); const song = title(engine), whole = path(engine), key = parseInt(texts(engine).find((text) => /^\d+[AB]$/.test(text)), 10);
    for (let i = 0; i < 5 && after(engine, "PUSH") !== "load it"; i += 1) push(engine);
    assert.equal(after(engine, "PUSH"), "load it", by); assert.equal(title(engine), song); const many = Number(/, (\d+) songs?$/.exec(path(engine))[1]); assert.ok(many <= 52 && many > 1, path(engine));
    const all = names(engine).map((text) => text.text); assert.ok(all.length >= many, `${all.length} of ${many}`);
    if (by === "HARMONIC") for (const name of new Set(all)) assert.ok(library.tracks.some((one) => one.title.startsWith(name) && parseInt(one.exportedKey, 10) === key), `${name} is not in ${key}`);
    for (let i = 0; i < 6 && path(engine) !== whole; i += 1) back(engine); assert.equal(path(engine), whole); assert.match(last(engine), new RegExp(`^GALAXY ${by}`), "and it is still arranged like that");
  }
});

test("a playlist opened with TRACK MARK is a table, slowest first; BACK leads to its folder", async () => {
  const engine = await start(folders); push(engine); turn(engine, 1); push(engine); push(engine); turn(engine, 1); engine.step(200); mark(engine);
  assert.match(path(engine), /^USB1 > Club > Warm Up, \d+ songs$/); const bpm = rows(engine).map((text) => Number(/\d+/.exec(text)?.[0])); assert.ok(bpm.length > 5); assert.deepEqual(bpm, [...bpm].sort((a, b) => a - b));
  assert.equal(after(engine, "BACK"), "Club"); back(engine); assert.match(path(engine), /^USB1 > Club, /); mark(engine); assert.match(logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /'Warm Up'$/, "TRACK MARK: the row it was opened from");
});

test("LOAD 1 and 2 load at once at every step, BEAT < > goes through the best next songs", async () => {
  const engine = await open(); const [one, two] = engine.decks; one.playing = true; two.playing = false; const best = title(engine);
  for (const n of [2, 3, 4]) { press(engine, KEY.BEAT_RIGHT); engine.step(300); assert.equal(nth(engine), `NEXT ${n}`); } press(engine, KEY.BEAT_LEFT); engine.step(300); assert.equal(nth(engine), "NEXT 3"); assert.notEqual(title(engine), best);
  const song = title(engine); press(engine, KEY.LOAD, 2); engine.step(1500); assert.ok(loads(engine).at(-1).startsWith("BRW_LOAD deck=2 USB1") && loads(engine).at(-1).includes(`'${song}`), loads(engine).at(-1));
  push(engine); const other = title(engine); press(engine, KEY.LOAD, 2); engine.step(1500); assert.equal(loads(engine).length, 2); assert.ok(loads(engine).at(-1).includes(other));
});

test("the stick comes out while a row is open: the list is there, as with the looks from before; a stick of 12 songs has all names at once", async () => {
  const engine = await open(); go(engine, KEY.TAG_LIST); push(engine); assert.match(path(engine), / > /); engine.player("stick", 0, 0); engine.step(4000); assert.ok(showing(engine)); assert.equal(path(engine), undefined);
  engine.player("stick", 0, 1); engine.step(6000); turn(engine, -1); engine.step(200); mark(engine); assert.equal(path(engine), "USB1, 600 songs"); assert.equal(engine.stopped ?? null, null);
  const few = await open(madeUpLibrary(12)); assert.equal(after(few, "PUSH"), "load it"); assert.ok(names(few).length >= 12);
});

test("Song map = STARS: the look from before, with the keys from before; HOLD TRACK MARK arranges in both", async () => {
  const engine = await open(); press(engine, TRACK_MARK, 0, 900); engine.step(1500); assert.match(last(engine), /^GALAXY HARMONIC/);
  const old = await open(library, "galaxy = stars"); assert.match(last(old), /^GALAXY GENRE/); assert.ok(texts(old).includes("HARMONIC")); push(old); assert.ok(texts(old).includes("LOAD TO"), "there PUSH asks at once");
});
