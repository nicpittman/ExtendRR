/* Telemetry: what the log adds to a session, and the three things to take home from an evening. All made up.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { readSession } from "../js/telemetry/session-file.js";
import { MadeUpSession } from "../js/telemetry/made-up.js";
import { analyse } from "../js/telemetry/mixes.js";
import { mixesOf } from "../js/telemetry/numbers.js";
import { keepRun, readLog, runOf, withLog } from "../js/telemetry/from-log.js";
import { AGAIN, goOver, setList, setText } from "../js/telemetry/evening.js";

const S = 1000, near = (is, want, by, what) => assert.ok(Math.abs(is - want) <= by, `${what}: ${is}, should be ${want}`);
const plan = [[0, 1], [64, 2], [128, 6], [512, 7]];

/** Four songs: a good mix, a mix with both basses and the beats 60 ms apart, and one song after another. */
function evening() {
  const s = new MadeUpSession({ id: 77 }), song = (n, key) => s.song({ title: `Song ${n}`, artist: "Nobody", file: `${n}.mp3`, bpm: 120, key, lengthMs: 400 * S, phrases: plan });
  const [a, b, c, d] = [song(1, 1), song(2, 2), song(3, 7), song(4, 7)];
  s.load(500, 1, a).fader(500, 1, 1).play(2 * S, 1, 0);
  s.load(100 * S, 2, b).low(100 * S, 2, 0).play(150 * S, 2, 0).fader(150 * S, 2, 1, 2 * S).low(166 * S, 1, 0, 500).low(166 * S, 2, 0.5, 500).fader(180 * S, 1, 0, 2 * S).stop(184 * S, 1);
  s.load(200 * S, 1, c).low(200 * S, 1, 0.5).play(300 * S, 1, 60).fader(300 * S, 1, 1, S).fader(330 * S, 2, 0, S).stop(332 * S, 2);
  s.stop(400 * S, 1).load(401 * S, 1, d).play(403 * S, 1, 0);
  return analyse(readSession(s.run(460 * S).bytes()));
}
/** The log of the player that saved it: it had been on for 40 s when recording began. */
const log = (r, more = [], records = r.session.n) => ["39000 tid=10 extendrr v1.2.0 (made up) loaded pid=10 is_msg_thread=0", "40000 tid=11 TELEMETRY records, 3213 KB set aside; Save in the menu writes it to the stick",
  ...more.map(([t, line]) => `${40000 + t} tid=12 ${line}`), `${40000 + r.session.lengthMs + 500} tid=13 TELEMETRY saved as session-4.rrt, ${records} records, 9 KB`].join("\n");

test("a log belongs to the session it saved: as many records, as long, whatever the file is called now", () => {
  const r = evening(), runs = readLog(log(r));
  assert.equal(runs.length, 1); assert.equal(runs[0].start, 40000);
  assert.equal(runOf(r.session, runs), runs[0]);
  assert.equal(runOf(r.session, readLog(log(r, [], r.session.n + 1))), null, "another number of records");
  assert.equal(runOf({ ...r.session, lengthMs: r.session.lengthMs - 60 * S }, runs), null, "another length");
  assert.deepEqual(readLog("some other text\n12 tid=1 nothing of ours"), []);
});

test("the log that is saved with a session ends before the line that names it: its last count says the same", () => {
  const r = evening(), n = r.session.n, first = log(r).split("\n").slice(0, 2), count = (t, records) => `${40000 + t} tid=13 TELEMETRY ${(t / 60000).toFixed(1)} min: ${records} records, 9 KB of 3072`;
  const early = [...first, count(100 * S, 200)].join("\n"), whole = [...first, count(100 * S, 200), count(r.session.lengthMs, n)].join("\n");
  assert.equal(runOf(r.session, readLog(early)), null); assert.ok(runOf(r.session, readLog(whole)));
  const kept = [early, whole, early].flatMap(readLog).reduce(keepRun, []); assert.equal(kept.length, 1, "copies of one power-on"); assert.equal(kept[0].counted.length, 2, "the longest copy stays");
  const other = readLog(whole.replace("200 records", "201 records")).reduce(keepRun, [...kept]); assert.equal(other.length, 2, "another power-on that began at the same moment");
});

test("what the player says all evening is no message: END, SYNC ON and OFF", () => {
  const r = evening(), x = withLog(r, readLog(log(r, [[10 * S, "WARN the player says 106 on deck 1: END"], [11 * S, "WARN the player says 119 on deck 2: SYNC ON"], [12 * S, "WARN the player says 124: BPM SYNC ON"], [13 * S, "WARN the player says 105 on deck 2: E-8306 NO FILE"]]))[0]);
  assert.deepEqual(x.log.said.map((p) => p.what), ["E-8306 NO FILE"]);
});

test("a test in the evening is marked and its changes of song count nowhere; a game changes nothing", () => {
  const r = evening(); assert.deepEqual(r.changes.map((c) => c.kind), ["mix", "mix", "next"]);
  const lines = [[1 * S, "CDJVIEW_SHOWN arcade"], [60 * S, "CDJVIEW_HIDDEN the other picture takes its place; shown 2 times so far"],
    [290 * S, "HEADROOM run: All mods on"], [340 * S, "HEADROOM_RESULT left at the busiest second: cpu0 20 % (Stock), cpu1 30 % (Stock); memory 60 MB left (20 MB free, the rest is file cache); dropouts 0"],
    [350 * S, "WARN the player says 21 on deck 1: UNSUPPORTED FILE FORMAT"]];
  const x = withLog(r, runOf(r.session, readLog(log(r, lines))));
  assert.deepEqual(x.log.stretches, [{ from: 1 * S, to: 60 * S, what: "Game", out: false }, { from: 290 * S, to: 340 * S, what: "Headroom test", out: true }]);
  assert.deepEqual(x.log.said, [{ t: 350 * S, what: "UNSUPPORTED FILE FORMAT" }]);
  assert.deepEqual(x.changes.map((c) => c.during ?? ""), ["", "Headroom test", ""]);
  assert.equal(mixesOf([r]).length, 2); assert.equal(mixesOf([x]).length, 1);
  assert.equal(r.changes[1].during, undefined, "the session itself is not changed");
});

test("a test that never ended lasts until the log ends, and a crash is known", () => {
  const r = evening(), x = withLog(r, readLog(log(r, [[290 * S, "DECKTEST 3 decks: starts, All mods on"], [295 * S, "CRASH signal 11 (no memory there), at extendrr.so+0x1 from extendrr.so+0x2, address 0x0; CAUGHT: ARCADE is over until power off, all else goes on; mods: kart; CALLS"],
    [300 * S, "CRASH signal 11 (no memory there), at rbp+0x1 from rbp+0x2, address 0x0; NOT CAUGHT, not in our own code; mods: nothing special; CALLS"]]))[0]);
  assert.equal(x.log.crashed, true); assert.deepEqual(x.log.fell, [{ t: 295 * S, what: "ARCADE" }]); near(x.log.stretches[0].to, r.line.end, 1000, "to the end");
});

test("the set list: every song heard for 30 seconds, in order, as text to copy", () => {
  const r = evening(), list = setList(r);
  assert.deepEqual(list.map((x) => x.song), [1, 2, 3, 4]); assert.deepEqual(list.map((x) => x.key), ["1A", "2A", "7A", "7A"]); assert.ok(list.every((x) => x.bpm === 120));
  const lines = setText(r).split("\n");
  assert.equal(lines[0], "0:00:00 Nobody - Song 1"); assert.match(lines[1], /^0:02:2\d Nobody - Song 2$/); assert.equal(lines.length, 4);
  assert.equal(setList({ ...r, log: { stretches: [{ from: 290 * S, to: 402 * S, out: true }] } }).length, 3, "a song that only ran in a test is not in it");
});

test("mixes to go over again: with reasons and places, nothing where there is nothing to say", () => {
  const r = evening(), again = goOver(r);
  assert.deepEqual(again.map((x) => x.index), [1]);
  assert.equal(again[0].reasons.length, 3, again[0].reasons.join());
  assert.match(again[0].reasons[0], /^the beats were (5|6)\d ms apart$/); assert.match(again[0].reasons[1], /^both basses for \d+ beats$/); assert.match(again[0].reasons[2], /^keys 5 steps apart for 6\d beats$/);
  assert.match(again[0].where, /^Old song at 2:(29|30), new one at 0:00$/);
  assert.deepEqual(goOver({ ...r, changes: r.changes.map((c) => ({ ...c, during: "Deck test" })) }), []);
  assert.ok(AGAIN.most === 3);
});
