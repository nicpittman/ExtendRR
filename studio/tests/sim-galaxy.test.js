/* The song map in the looks from before (galaxy = stars | islands | names; the rows: sim-songmap.test.js): the stick as a map in the ExtendRR song list (source/src/mods/galaxy).
 * Through the production C, on a stick of 600 made-up songs (sim/library-made-up.js).
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, press, turn, withShift, KEY, OP, RELEASE } from "./fixtures/sim.mjs";
import { madeUpLibrary } from "../sim/library-made-up.js";

const TRACK_MARK = 0x0409, library = madeUpLibrary(600);
const config = (galaxy, more = "") => `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style|list_foot|galaxy) = .*$/gm, "")}\nbrowser = mods\nmenu_style = professional\nlist_foot = extendrr\n${galaxy ? `galaxy = ${galaxy}\n` : ""}${more}`;
const start = async (galaxy, more = "", songs = library) => {
  const engine = await boot("", { config: config(galaxy, more), library: songs });
  engine.step(3000); press(engine, KEY.BROWSE); engine.step(1200); return engine;
};
const row = (engine) => { turn(engine, -1); press(engine, KEY.KNOB); engine.step(1500); };      /* PUSH on the row GALAXY of the opening page: both sticks */
const enter = (engine) => { press(engine, TRACK_MARK, 0, 30); engine.step(1500); };             /* TRACK MARK on the row of USB1, where that page opens: its 600 songs */
/* all songs of the stick, the cursor so many rows down */
const tracks = (engine, down) => { press(engine, KEY.KNOB); engine.step(300); press(engine, KEY.KNOB); engine.step(300); for (let i = 0; i < down; i += 1) turn(engine, 1); engine.step(300); };
const here = (engine) => /cur=(\d+) '(.*)'$/.exec(logged(engine).filter((line) => /^BRW_(VIEW|GALAXY)/.test(line)).at(-1))?.[2];
/* a number for a part of the picture; the map ends above y = 356, where its foot has words */
const hash = (engine, y0 = 0, y1 = 480) => { const { pixels, w } = engine.screenState().overlay; let h = 2166136261; for (let i = y0 * w; i < y1 * w; i += 1) h = Math.imul(h ^ pixels[i], 16777619) >>> 0; return h; };
const map = (engine) => hash(engine, 30, 356), card = (engine) => hash(engine, 376, 430);
const words = (engine) => engine.menu.texts().filter((text) => text.wide === 800), texts = (engine) => words(engine).map((text) => text.text);
const title = (engine) => words(engine).find((text) => text.y === 384 && text.text !== "BEST" && !/^[\d.]+$/.test(text.text))?.text;
const maps = (engine) => logged(engine).filter((line) => /^GALAXY /.test(line)), last = (engine) => maps(engine).at(-1) ?? "";
const loads = (engine) => logged(engine).filter((line) => /^BRW_LOAD .*asked/.test(line));
const mark = (engine, ms = 30) => { press(engine, TRACK_MARK, 0, ms); engine.step(1500); };
const nearer = (engine) => { press(engine, KEY.KNOB, 0, 600); engine.step(400); };
const up = (engine, n) => { withShift(engine, () => turn(engine, n)); engine.step(300); };

test("off, as it ships: no row on the first page, no map is made, and TRACK MARK is the filters", async () => {
  for (const setting of ["", "off"]) {
    const engine = await start(setting); row(engine);
    assert.deepEqual(maps(engine), []);
    press(engine, KEY.BACK); engine.step(300); mark(engine);
    assert.deepEqual(maps(engine), []); assert.ok(!logged(engine).some((line) => /cat=19/.test(line)));
  }
});

test("on: the whole screen, one song chosen; TURN and SHIFT + TURN go to the star beside it, and back the same way", async () => {
  const engine = await start("stars"); enter(engine);
  const { w, h } = engine.screenState().overlay; assert.deepEqual([w, h], [800, 480]);
  assert.match(last(engine), /^GALAXY GENRE, colour FIT: 600 songs in \d+ groups of USB1/);
  const way = [title(engine)], undo = []; assert.ok(way[0]);
  for (const [go, d] of [[turn, 1], [up, -1], [turn, 1], [turn, -1], [up, -1], [turn, -1], [turn, -1], [up, 1], [turn, 1]]) {
    if (go === turn && d === (undo.at(-1)?.[1] ?? 0) && undo.at(-1)[0] === turn) { way.pop(); undo.pop(); go(engine, d); engine.step(300); assert.equal(title(engine), way.at(-1), "turned back: the song before"); continue; }
    go(engine, d); engine.step(300); if (title(engine) !== way.at(-1)) { way.push(title(engine)); undo.push([go, -d]); }
  }
  assert.ok(way.length > 4, `${way}`);
  while (undo.length) { const [go, d] = undo.pop(); way.pop(); go(engine, d); engine.step(300); assert.equal(title(engine), way.at(-1), "back the way it came"); }
  assert.equal(maps(engine).length, 1, "the knob makes no new map");
});

test("TURN with the knob held down is up and down too, and is then no PUSH", async () => {
  const engine = await start("stars"); enter(engine); const best = title(engine); up(engine, -1); const next = title(engine); assert.notEqual(next, best); up(engine, 1); assert.equal(title(engine), best);
  engine.key(KEY.KNOB, 0, OP.DOWN); engine.step(60); turn(engine, -1); engine.step(100); assert.equal(title(engine), next); engine.step(900); engine.key(KEY.KNOB, 0, OP.UP); engine.step(100);
  assert.ok(!texts(engine).includes("LOAD TO")); assert.equal(title(engine), next); turn(engine, 1); engine.step(100); assert.notEqual(title(engine), next, "let go: left and right again");
});

test("TRACK MARK: from the list to the map and back, and the song stays the chosen one", async () => {
  const engine = await start("stars"); tracks(engine, 37); assert.ok(texts(engine).includes("38/600"));
  assert.ok(texts(engine).includes("HOLD TRACK MARK")); const rows = texts(engine); mark(engine); const song = title(engine); assert.ok(rows.includes(song), `${song} was in the list`); assert.ok(texts(engine).some((text) => /^TRACK MARK: list/.test(text)));
  mark(engine); assert.equal(here(engine), song, "back on it, nothing was moved"); assert.ok(texts(engine).includes("38/600")); mark(engine);
  turn(engine, 1); engine.step(200); up(engine, 1); const other = title(engine); assert.notEqual(other, song);
  mark(engine); assert.equal(here(engine), other, "the list stands on the song that was chosen on the map");
  press(engine, KEY.BACK); engine.step(300); assert.match(logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /level=1/, "and it is the same list, not one on top of it");
});

test("a song that is not in that list: TRACK MARK opens all songs on it, and BACK leads to the list where it was", async () => {
  const engine = await start("stars"); press(engine, KEY.KNOB); engine.step(300); turn(engine, 1); press(engine, KEY.KNOB); engine.step(300); press(engine, KEY.KNOB); engine.step(400);      /* a playlist */
  const was = logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1); assert.match(was, /level=3 .*cat=1 /);
  mark(engine); for (let i = 0; i < 12; i += 1) { turn(engine, i % 2 ? 1 : -1); up(engine, i % 3 ? 1 : -1); turn(engine, 1); } engine.step(300); const song = title(engine);
  mark(engine); assert.equal(here(engine), song); const now = logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1);
  if (/cat=0 /.test(now)) { press(engine, KEY.BACK); engine.step(300); assert.equal(logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1), was); }
});

test("HOLD TRACK MARK: the four groupings in turn; the colours are in the LIST MENU", async () => {
  const engine = await start("islands"); enter(engine);
  mark(engine, 900); mark(engine, 900); engine.step(20000); mark(engine, 900); mark(engine, 900);      /* once around: SOUND has read the waveforms, and what is known of them counts in every grouping */
  const seen = new Set([map(engine)]);
  for (const name of ["HARMONIC", "SOUND", "SETS", "GENRE"]) { mark(engine, 900); assert.match(last(engine), new RegExp(`^GALAXY ${name}, colour FIT(, as it lay)?: 600 songs`)); seen.add(map(engine)); }
  assert.equal(seen.size, 4, "four maps, and the first one again after them");
  for (const name of ["KEY", "ENERGY", "GENRE", "FIT"]) { press(engine, KEY.MENU); engine.step(200); for (let i = 0; i < 40; i += 1) turn(engine, 1); press(engine, KEY.KNOB); engine.step(name === "ENERGY" ? 4500 : 1500); assert.match(last(engine), new RegExp(`^GALAXY GENRE, colour ${name}`)); }
  assert.ok(seen.has(map(engine)));
});

test("HOLD PUSH: nearer, held on nearer still; BACK further away, HOLD BACK the whole map; BACK there: out of it", async () => {
  const engine = await start("stars"); enter(engine); engine.step(7000); const whole = map(engine), song = title(engine), seen = new Set([whole]);
  for (let i = 0; i < 4; i += 1) { nearer(engine); assert.ok(!seen.has(map(engine)), `step ${i + 1}`); seen.add(map(engine)); assert.equal(title(engine), song, "the chosen song stays"); }
  const nearest = map(engine); nearer(engine); assert.equal(map(engine), nearest, "nearer than that it does not go"); assert.equal(texts(engine).filter((text) => /^HOLD PUSH|further$/.test(text)).at(-1), "BACK: further");
  for (let i = 0; i < 4; i += 1) { assert.notEqual(map(engine), whole); press(engine, KEY.BACK); engine.step(400); } assert.equal(map(engine), whole);
  press(engine, KEY.KNOB, 0, 2100); engine.step(400); press(engine, KEY.BACK, 0, 600); engine.step(400); assert.equal(map(engine), whole, "from three steps in one go, back in one");
  press(engine, KEY.KNOB, 0, 2100); engine.step(400); press(engine, KEY.BACK); engine.step(400); press(engine, KEY.BACK); engine.step(400); assert.notEqual(map(engine), whole); press(engine, KEY.BACK); engine.step(400); assert.equal(map(engine), whole, "it were three");
  press(engine, KEY.BACK); engine.step(500); assert.match(logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1), /level=0/);
});

test("BEAT > and <: the songs that fit, one after the other; after a walk back to the one it stood on", async () => {
  const engine = await start("stars"); enter(engine); const best = title(engine);
  press(engine, KEY.BEAT_RIGHT); engine.step(400); const second = title(engine); assert.notEqual(second, best); assert.ok(texts(engine).includes("2"));
  press(engine, KEY.BEAT_RIGHT); engine.step(400); assert.ok(texts(engine).includes("3")); press(engine, KEY.BEAT_LEFT); engine.step(400); assert.equal(title(engine), second);
  turn(engine, 1); turn(engine, 1); engine.step(300); assert.notEqual(title(engine), second); press(engine, KEY.BEAT_RIGHT); engine.step(400); assert.equal(title(engine), second);
});

test("PUSH asks which deck: the one that does not play is chosen, TURN takes another, BACK is the map, PUSH loads", async () => {
  const engine = await start("stars"); const [one, two] = engine.decks; one.playing = true; two.playing = false; enter(engine); turn(engine, 1); engine.step(300); const song = title(engine), was = map(engine);
  press(engine, KEY.KNOB); engine.step(100); assert.ok(texts(engine).includes("LOAD TO")); assert.ok(texts(engine).some((text) => /^plays, -/.test(text)));
  turn(engine, 1); withShift(engine, () => turn(engine, 1)); engine.step(100); press(engine, KEY.BACK); engine.step(200); assert.equal(map(engine), was); assert.equal(title(engine), song); assert.equal(loads(engine).length, 0);
  press(engine, KEY.KNOB); engine.step(100); press(engine, KEY.KNOB); engine.step(3000); assert.match(loads(engine)[0], /deck=2 /); assert.equal(title(engine), song, "the map stays, on that song");
  one.playing = false; two.playing = true; engine.step(600); press(engine, KEY.KNOB); engine.step(100); press(engine, KEY.KNOB); engine.step(3000); assert.match(loads(engine)[1], /deck=1 /);
});

test("LOAD puts the chosen song on that deck, without a question", async () => {
  for (const look of ["stars", "islands"]) {
    const engine = await start(look); enter(engine); turn(engine, 1); engine.step(200);
    engine.key(KEY.LOAD, 2, OP.DOWN); engine.key(KEY.LOAD, 2, OP.UP); engine.step(3000);
    assert.equal(loads(engine).length, 1); const [, deck, id] = /deck=(\d) USB1 track id (\d+)/.exec(loads(engine)[0]);
    assert.equal(deck, "2"); assert.equal(engine.decks[1].track.id, Number(id));
  }
});

test("left and opened again, at once and after its memory was given back: the same map", async () => {
  for (const look of ["islands", "stars"]) {
    const engine = await start(look); enter(engine); const whole = map(engine);
    for (const away of [300, 8000]) {
      press(engine, KEY.BACK); engine.step(away); enter(engine);
      assert.equal(map(engine), whole); assert.ok(!logged(engine).some((line) => /fell|SAFETY_NET .*hang/.test(line)));
    }
    assert.equal(logged(engine).filter((line) => /^GALAXY left/.test(line)).length, 1);
  }
});

test("another song plays: the light moves, the land does not; who has just moved keeps the chosen song", async () => {
  const engine = await start("islands"); enter(engine); press(engine, KEY.MENU); engine.step(200); for (let i = 0; i < 40; i += 1) turn(engine, 1);
  press(engine, KEY.KNOB); engine.step(1500); assert.match(last(engine), /^GALAXY GENRE, colour KEY/, "nothing on the land depends on what plays");
  const coast = () => { const { pixels, w } = engine.screenState().overlay, out = []; for (let y = 34; y < 350; y += 2) for (let x = 0; x < 800; x += 2) out.push(pixels[y * w + x]); return out; };
  const was = coast(), nr = last(engine);
  engine.decks[0].playing = false; engine.decks[1].playing = true; engine.step(4000); const now = coast(); let other = 0; for (let i = 0; i < was.length; i += 1) other += was[i] !== now[i];
  assert.ok(other > 0, "the light has moved"); assert.ok(other < was.length / 6, `the land stands: ${other} of ${was.length} looked at are another colour`);
  assert.equal(/in (\d+) groups/.exec(last(engine))[1], /in (\d+) groups/.exec(nr)[1]);
  const space = await start("stars"); enter(space); space.step(12000); turn(space, 1); space.step(300); const song = title(space);
  space.decks[0].playing = false; space.decks[1].playing = true; space.step(4000); assert.equal(maps(space).length, 2); assert.equal(title(space), song);
  space.decks[0].playing = true; space.decks[1].playing = false; space.step(4000); assert.match(last(space), /, as it lay: /, "of the two maps in memory both lie by now");
});

test("names: it starts with SOUND, and every waveform is read in small pieces", async () => {
  const engine = await start("names"); enter(engine); assert.match(last(engine), /^GALAXY SOUND/);
  engine.step(25000); assert.match(last(engine), /, 600 waveforms known/);
  const names = map(engine); mark(engine, 900); assert.match(last(engine), /^GALAXY SETS/); assert.notEqual(map(engine), names);
});

test("the sample sticks of 12 songs, a song without BPM, and a stick that is pulled out while the map is on the screen", async () => {
  const small = { ...madeUpLibrary(12), tracks: madeUpLibrary(12).tracks.map((track, i) => (i === 3 ? { ...track, bpm: 0, exportedKey: "", genre: "", playlists: [] } : track)) };
  for (const look of ["islands", "stars"]) {
    const engine = await start(look, "", small); enter(engine); assert.match(last(engine), /: 12 songs in/);
    nearer(engine); engine.player("stick", 0, 0); engine.step(3000); turn(engine, 2); up(engine, 1); press(engine, KEY.BEAT_RIGHT); nearer(engine); press(engine, KEY.KNOB); engine.step(100); mark(engine); press(engine, KEY.BACK); engine.step(500); assert.equal(engine.stopped ?? null, null);
  }
});

test("RR Radio can stay in the group: loaded from near, THIS LIST is the group's songs, best first", async () => {
  const engine = await start("stars", "radio = on\nradio_play = this list\nautomix_style = quick\n"), [one, two] = engine.decks;
  one.playing = false; two.playing = false; enter(engine);
  nearer(engine); press(engine, KEY.BEAT_RIGHT); engine.step(400);
  engine.key(KEY.LOAD, 1, OP.DOWN); engine.key(KEY.LOAD, 1, OP.UP); engine.step(4000); assert.equal(loads(engine).length, 1);
  const first = one.track, until = (what) => { for (let i = 0; i < 600 && !what(); i += 1) engine.step(200); assert.ok(what()); };
  const nearly = (deck) => { deck.positionMs = deck.track.seconds * 1000 - 60000; };
  one.positionMs = 0; one.playing = true; engine.step(3000); nearly(one); until(() => two.playing && !one.playing);      /* what stood on deck 2 goes first */
  const chosen = () => logged(engine).map((line) => /^AUTOMIX next: USB1 id (\d+), from the list/.exec(line)).filter(Boolean).map((found) => Number(found[1]));
  until(() => chosen().length === 1 && one.track.id !== first.id); nearly(two); until(() => chosen().length === 2);
  const genres = [first.id, ...chosen()].map((id) => library.tracks.find((track) => track.id === id).genre);
  assert.equal(new Set(genres).size, 1, `both are from the group that the first one was loaded from: ${genres}`);
  assert.equal(new Set([first.id, ...chosen()]).size, 3);
});

/* ---- which songs it shows ---- */
const folders = { ...library, playlists: [{ name: "Club", playlists: ["Warm Up", "Peak Time", { name: "Late", playlists: ["After Hours", "Opening Set", "Late and Low"] }] }, "Garage Party", "Rollers", { name: "Home", playlists: ["Sunrise", "Friends' Night", "Terrace"] }] };
const CLUB = ["Warm Up", "Peak Time", "After Hours", "Opening Set", "Late and Low"];
const inLists = (names, source = 2, from = folders) => from.tracks.filter((track) => track.source === source && track.playlists.some((name) => names.includes(name))).length;
const path = (engine) => words(engine).filter((text) => text.y === 34 && / songs?$/.test(text.text)).at(-1)?.text;      /* the newest: the older ones are under the map */
const many = (engine) => Number(/: (\d+) songs in/.exec(last(engine))?.[1]);
const view = (engine) => logged(engine).filter((line) => /^BRW_VIEW/.test(line)).at(-1);
const push = (engine) => { press(engine, KEY.KNOB); engine.step(400); }, down = (engine, n) => { for (let i = 0; i < n; i += 1) turn(engine, 1); engine.step(200); };
const holdBack = (engine) => { press(engine, KEY.BACK, 0, 600); engine.step(1500); }, back = (engine) => { press(engine, KEY.BACK); engine.step(500); };
const menu = (engine, rows) => { press(engine, KEY.MENU); engine.step(200); down(engine, rows); press(engine, KEY.KNOB); engine.step(1500); };
/* USB1, PLAYLIST, and then these rows down, PUSH on each but the last */
const go = async (rows, from = folders) => { const engine = await start("stars", "", from); push(engine); down(engine, 1); push(engine); rows.forEach((n, i) => { if (i) push(engine); down(engine, n); }); return engine; };

test("reopening BROWSE from a small playlist map shows the whole library", async () => {
  const engine = await go([0, 1]);
  mark(engine);
  assert.match(path(engine), /^USB1 > Club > Warm Up/);
  press(engine, KEY.BROWSE); engine.step(800);
  press(engine, KEY.BROWSE); engine.step(1800);
  assert.equal(path(engine), "USB1 + USB2, 640 songs");
  assert.equal(many(engine), 640);
});

test("the map shows where you are: every row and every list, and BACK and TRACK MARK lead back to that very row", async () => {
  const engine = await start("stars", "", folders); const page = view(engine);
  for (const leave of [back, mark]) { mark(engine); assert.equal(path(engine), "USB1, 600 songs"); assert.equal(many(engine), 600); leave(engine); assert.equal(view(engine), page, "the opening page, on USB1"); }
  row(engine); assert.equal(path(engine), "USB1 + USB2, 640 songs"); assert.match(last(engine), /: 640 songs in \d+ groups of USB1 and USB2/); back(engine); assert.match(view(engine), /level=0 .*'SONG MAP'/);
  turn(engine, 1); turn(engine, 1); engine.step(200); mark(engine); assert.equal(path(engine), "USB2, 40 songs"); back(engine);
  const at = async (rows, says, songs) => { const list = await go(rows); for (const leave of [back, mark]) { mark(list); assert.equal(path(list), `${says}, ${songs} songs`); assert.equal(many(list), songs, says); leave(list); assert.ok(view(list).endsWith(`'${says.split(" > ").at(-1)}'`), view(list)); } };
  await at([0], "USB1 > Club", inLists(CLUB)); await at([2], "USB1 > Garage Party", inLists(["Garage Party"])); await at([0, 1], "USB1 > Club > Warm Up", inLists(["Warm Up"]));
  await at([0, 0], "USB1 > Club > Late", inLists(CLUB.slice(2))); await at([0, 0, 1], "USB1 > Club > Late > Opening Set", inLists(["Opening Set"]));
});

test("in a list of songs: that list. An artist, a genre and what a filter leaves too", async () => {
  const engine = await go([0, 1]); push(engine); down(engine, 5); const song = here(engine) ?? ""; mark(engine); assert.equal(path(engine), `USB1 > Club > Warm Up, ${inLists(["Warm Up"])} songs`);
  const chosen = title(engine); mark(engine); assert.equal(here(engine), chosen, `on the song that was chosen in the list (${song})`);
  const artist = await start("stars", "", folders); push(artist); down(artist, 2); push(artist); mark(artist); const name = /^USB1 > ARTIST > (.*), (\d+) songs$/.exec(path(artist)); assert.ok(name, path(artist));
  assert.equal(Number(name[2]), folders.tracks.filter((track) => track.source === 2 && track.artist === name[1]).length); back(artist); assert.match(view(artist), new RegExp(`level=2 .*'${name[1]}'`));
  push(artist); mark(artist); assert.equal(path(artist), `USB1 > ARTIST > ${name[1]}, ${name[2]} songs`);
});

test("HOLD BACK on the whole map: one level up each time, to both sticks; the song stays chosen, and BACK leads back to the list", async () => {
  const engine = await go([0, 0, 1]); push(engine); down(engine, 3); mark(engine); const song = title(engine); assert.ok(song);
  nearer(engine); holdBack(engine); assert.match(path(engine), /^USB1 > Club > Late > Opening Set, /, "first the whole map, as ever");
  for (const says of ["USB1 > Club > Late", "USB1 > Club", "USB1", "USB1 + USB2"]) {
    holdBack(engine); assert.equal(path(engine)?.replace(/, [\d,]+ songs$/, ""), says); assert.equal(title(engine), song, says); assert.ok(texts(engine).includes(`ONE LEVEL UP: ${says.split(" > ").at(-1)}`), `it says so: ${says}`);
  }
  assert.ok(!texts(engine).some((text) => /^HOLD BACK/.test(text)), "nothing above it: no hint"); mark(engine); assert.match(view(engine), /level=3 src=2 cat=1 n=\d+ cur=3 /, "the playlist, on that song"); assert.equal(here(engine), song);
  mark(engine); for (let i = 0; i < 4; i += 1) holdBack(engine); holdBack(engine); assert.match(view(engine), /level=0/, "above both sticks: the first page, as before");
});

test("into a folder or a playlist: MENU, PUSH, or HOLD PUSH once more at the nearest step; FOLDERS is the first grouping there", async () => {
  const engine = await go([0]); mark(engine); assert.match(last(engine), /^GALAXY FOLDERS/); const song = title(engine);
  menu(engine, 0); const into = path(engine); assert.match(into, /^USB1 > Club > (Warm Up|Peak Time|Late), \d+ songs$/); assert.equal(title(engine), song); assert.ok(texts(engine).some((text) => /^ONLY /.test(text)));
  holdBack(engine); assert.match(path(engine), /^USB1 > Club, /); for (let i = 0; i < 4; i += 1) nearer(engine); assert.match(path(engine), /^USB1 > Club, /, "held on it does not go in");
  assert.ok(texts(engine).some((text) => /^HOLD PUSH: only this group/.test(text))); nearer(engine); assert.equal(path(engine), into); back(engine); if (/level=3 .*cat=19/.test(view(engine))) back(engine); assert.match(view(engine), /level=2 .*'Club'/);
  const all = await go([0]); mark(all); for (const name of ["HARMONIC", "SOUND", "SETS", "GENRE", "FOLDERS"]) { mark(all, 900); assert.match(last(all), new RegExp(`^GALAXY ${name}`)); }
});

test("names: a folder starts with SOUND too, and FOLDERS is one HOLD TRACK MARK away from the last grouping", async () => {
  const engine = await start("names", "", folders); push(engine); down(engine, 1); push(engine); mark(engine); assert.equal(path(engine), `USB1 > Club, ${inLists(CLUB)} songs`); assert.match(last(engine), /^GALAXY SOUND/);
  for (const name of ["SETS", "GENRE", "FOLDERS"]) { mark(engine, 900); assert.match(last(engine), new RegExp(`^GALAXY ${name}`)); }
});

test("Choose lists: some of a folder's playlists, all again, and it is known when the folder is opened again", async () => {
  const engine = await go([0]); mark(engine); const all = inLists(CLUB); assert.equal(many(engine), all);
  press(engine, KEY.MENU); engine.step(200); down(engine, 4); push(engine); assert.ok(texts(engine).some((text) => text === "CHOOSE LISTS"), texts(engine).join("|")); down(engine, 1); push(engine); engine.step(1500);
  assert.equal(many(engine), inLists(CLUB.slice(2)), "the folder Late alone"); down(engine, 1); push(engine); engine.step(1500); assert.equal(many(engine), inLists(["Warm Up", ...CLUB.slice(2)]));
  back(engine); back(engine); assert.equal(path(engine), `USB1 > Club > 2 of 3 lists, ${inLists(["Warm Up", ...CLUB.slice(2)])} songs`);
  back(engine); assert.match(view(engine), /level=2 .*'Club'/); mark(engine); assert.match(path(engine), /2 of 3 lists/, "known until power off"); holdBack(engine); assert.equal(path(engine), `USB1 > Club, ${all} songs`); back(engine); mark(engine); assert.equal(path(engine), `USB1 > Club, ${all} songs`);
});

test("both sticks with the same numbers: each song is loaded from its own stick, and one stick may go", async () => {
  const twice = { ...library, tracks: [...library.tracks.filter((track) => track.source === 2).slice(0, 60), ...madeUpLibrary(50, 99).tracks.filter((track) => track.source === 2).map((track) => ({ ...track, source: 3 }))] };
  const engine = await start("stars", "", twice); row(engine); assert.equal(many(engine), 110); const seen = new Set();
  for (let i = 0; i < 14 && seen.size < 2; i += 1) {
    press(engine, KEY.BEAT_RIGHT); engine.step(300); const song = title(engine); engine.decks[1].playing = false; engine.key(KEY.LOAD, 2, OP.DOWN); engine.key(KEY.LOAD, 2, OP.UP); engine.step(3000);
    const [, usb, id] = /deck=2 USB(\d) track id (\d+)/.exec(loads(engine).at(-1)); seen.add(usb); const track = twice.tracks.find((one) => one.source === Number(usb) + 1 && one.id === Number(id));
    assert.equal(track.title.replace(" (Original Mix)", ""), song.replace(" (Original Mix)", ""), `USB${usb}, ${id}`);
  }
  assert.equal(seen.size, 2, "songs of both sticks were loaded");
  for (const [out, stays, songs] of [[0, "USB2", 50], [1, "USB1", 60]]) {
    const one = await start("stars", "", twice); row(one); turn(one, 1); one.player("stick", out, 0); one.step(4000); assert.equal(path(one), `${stays}, ${songs} songs`); assert.ok(title(one)); turn(one, 1); up(one, 1); press(one, KEY.BEAT_RIGHT); nearer(one); one.step(300);
    one.player("stick", out, 1); one.step(6000); assert.equal(path(one), "USB1 + USB2, 110 songs", "back in: both again"); mark(one); assert.equal(one.stopped ?? null, null);
  }
});

test("lists of one song and of none, and a map over a list over a map", async () => {
  const few = { ...library, playlists: ["One", "Three", "Many"], tracks: library.tracks.map((track, i) => ({ ...track, playlists: [...(i === 5 ? ["One"] : []), ...(i < 3 ? ["Three"] : []), "Many"] })) };
  const engine = await go([0], few); mark(engine); assert.equal(path(engine), "USB1 > One, 1 song"); assert.ok(title(engine)); turn(engine, 1); up(engine, 1); press(engine, KEY.BEAT_RIGHT); engine.step(300); nearer(engine); assert.ok(title(engine)); back(engine);
  down(engine, 1); mark(engine); assert.equal(path(engine), "USB1 > Three, 3 songs");
  const none = await start("stars", "", folders); down(none, 2);      /* USB2, UP NEXT */
  mark(none); assert.ok(texts(none).includes("UP NEXT is empty"), texts(none).join("|")); press(none, KEY.KNOB); turn(none, 1); engine.step(300); holdBack(none); assert.equal(path(none), "USB1 + USB2, 640 songs");
  const over = await go([0]); mark(over); const whole = path(over); menu(over, 6); assert.ok(texts(over).includes("MORE LIKE THIS SONG"), texts(over).join("|")); down(over, 1); push(over); assert.match(view(over), /level=3 .*cat=2 /, "its artist");
  mark(over); assert.match(path(over), /^USB1 > ARTIST > /); back(over); assert.match(view(over), /cat=2 /); back(over); over.step(1500); assert.equal(path(over), whole, "the map before that one, with its songs"); assert.equal(many(over), inLists(CLUB)); back(over); assert.match(view(over), /level=2 .*'Club'/);
});
