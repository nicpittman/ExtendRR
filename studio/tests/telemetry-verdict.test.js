/* Telemetry: the verdict of a mix is a limit that a measured number has passed, a set has at most three points, and habits need enough mixes. */
import test from "node:test";
import assert from "node:assert/strict";
import { demoSessions } from "../js/telemetry/demo.js";
import { AGAIN, goOver } from "../js/telemetry/evening.js";
import { habitAnswer, habitsOf } from "../js/telemetry/habits.js";
import { BEST } from "../js/telemetry/learn.js";
import { analyse } from "../js/telemetry/mixes.js";
import { readSession } from "../js/telemetry/session-file.js";
import { answerOf, faults, points, tally, verdict } from "../js/telemetry/verdict.js";

/** A clean mix of 64 beats by hand, with something else in it. */
const mix = (more = {}) => ({ kind: "mix", at: 0, end: 30000, ms: 30000, beats: 64, begun: false, unfinished: false, during: null, silentMs: 0, from: { from: 200000 }, to: { from: 15000 }, off: 0,
  apart: { typical: 6, most: 9, loose: null }, bass: { togetherBeats: 1, swapped: true, took: 2 }, key: { steps: 1 }, sync: { by: "hand" }, ...more });
const says = (more) => { const v = verdict(mix(more)); return [v.word, v.number, v.tone].join("|"); };
const set = (...changes) => ({ changes });
const apart = (typical) => ({ apart: { typical, most: typical, loose: null } });

test("one short verdict, and it carries its number", () => {
  assert.equal(says(), "Clean||clean"); assert.match(verdict(mix()).why, /6 ms apart, by hand/);
  assert.equal(says(apart(BEST.apart)), "Clean||clean"); assert.equal(says(apart(BEST.apart + 1)), "Nearly clean|16 ms|fair"); assert.equal(says(apart(AGAIN.apart)), "Beats apart|25 ms|again");
  assert.equal(says({ apart: { typical: null, most: null, loose: 2.14 } }), "Tempos not matched|2.1 %|again");
  assert.equal(says({ bass: { togetherBeats: 12 } }), "Two basses|12 beats|again"); assert.equal(says({ bass: null, key: null }), "Clean||clean", "what is not known is no fault");
  assert.equal(says({ key: { steps: 4 } }), "Keys far apart|4 steps|again"); assert.equal(says({ key: { steps: 4 }, beats: 16 }), "Clean||clean", "a far key for 16 beats is short enough");
  assert.deepEqual(faults(mix({ ...apart(40), key: { steps: 5 }, bass: { togetherBeats: 20 } })).map((x) => x.kind), ["beats", "bass", "key"], "all of them, the one heard most first");
  assert.match(verdict(mix({ ...apart(30), sync: { by: "SYNC" } })).why, /SYNC was on, so check the beat grids/);
});

test("where nothing was measured there is no judgement", () => {
  for (const [more, word] of [[apart(null), "Not enough data"], [{ kind: "cut" }, "Cut"], [{ kind: "next", silentMs: 2300 }, "No overlap"], [{ during: "Headroom test", ...apart(90) }, "Not counted"], [{ begun: true, ...apart(90) }, "Not completely recorded"], [{ unfinished: true }, "Not completely recorded"]]) {
    const v = verdict(mix(more)); assert.deepEqual([v.word, v.tone], [word, "none"]); assert.ok(v.why.length > 10, word);
  }
  assert.match(verdict(mix({ kind: "next", silentMs: 2300 })).why, /2\.3 seconds of silence/);
});

test("the first line of a set, in plain words", () => {
  const good = mix(), fair = mix(apart(20)), bad = mix(apart(40)), dark = mix(apart(null));
  assert.equal(answerOf(set()), "No mix in this set: the songs did not overlap");
  assert.equal(answerOf(set(dark, dark)), "2 mixes, not enough data to measure the beats");
  assert.equal(answerOf(set(good)), "The one mix that was measured was clean"); assert.equal(answerOf(set(bad, dark)), "The one mix that was measured is worth another try");
  assert.equal(answerOf(set(good, good)), "Both mixes were clean"); assert.equal(answerOf(set(fair, fair, fair)), "All 3 mixes were nearly clean");
  assert.equal(answerOf(set(good, good, bad, fair, dark)), "2 of 4 mixes were clean, 1 is worth another try"); assert.equal(answerOf(set(good, fair, fair)), "1 of 3 mixes was clean, the others nearly");
  assert.equal(answerOf(set(bad, bad, fair)), "None of 3 mixes were clean, 2 are worth another try");
  assert.deepEqual(tally(set(good, fair, bad, dark, mix({ during: "Practice" }))), { all: 4, known: 3, clean: 1, fair: 1, again: 1 });
});

test("at most three points, the one that happened most often first, each with its mixes, the worst first", () => {
  assert.deepEqual(points(set(mix(), mix())), []); assert.deepEqual(points(set(mix({ off: 16 }), mix())), [], "one start off the phrase may be meant so");
  const r = set(mix(apart(30)), mix({ ...apart(55), bass: { togetherBeats: 9 } }), mix({ off: 16 }), mix({ off: 8 }), mix({ off: 16 }), mix({ key: { steps: 6 } }), mix({ ...apart(90), during: "Practice" }), mix({ ...apart(90), unfinished: true })), found = points(r);
  assert.deepEqual(found.map((x) => [x.kind, x.places.length]), [["phrase", 3], ["beats", 2], ["bass", 1]]);
  assert.deepEqual(found[1].places.map((x) => [x.index, x.value]), [[1, "55 ms apart"], [0, "30 ms apart"]]); assert.equal(found[1].say, `In 2 of 6 mixes the beats were ${AGAIN.apart} ms or more apart: you hear two separate kicks.`);
  assert.equal(found[1].places[0].where, "Old song at 3:20, new one at 0:15"); for (const x of found) assert.ok(x.tip && x.title && x.say.startsWith("In "));
  assert.equal(points(set(mix({ ...apart(30), sync: { by: "SYNC" } })))[0].places[0].value, "30 ms apart, with SYNC: check the beat grids");
});

test("made-up evenings: the verdicts agree with the mixes to go over again, and habits rest on enough mixes", () => {
  const sessions = demoSessions().map((x) => ({ ...analyse(readSession(x.bytes)), name: x.name }));
  for (const r of sessions) {
    for (const { index } of goOver(r)) assert.equal(verdict(r.changes[index]).tone, "again", `${r.name}, change ${index + 1}`);
    assert.ok(points(r).length <= AGAIN.most); assert.ok(!/undefined|NaN|null/.test(JSON.stringify([points(r).map(({ places, ...x }) => x), answerOf(r)])));
  }
  const rows = habitsOf(sessions), text = JSON.stringify(rows.map(({ name, value, note }) => [name, value, note]));
  assert.ok(rows.length >= 9); assert.ok(!/undefined|NaN|null/.test(text), text); assert.match(habitAnswer(rows), /^You usually mix for \d+ beats, your beats are \d+ ms apart by hand, and \d+ of \d+ keys match$/);
  assert.equal(habitAnswer(habitsOf([{ ...sessions[0], changes: [] }])), "Not enough mixes yet to speak of habits");
});
