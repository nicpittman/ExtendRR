/* Telemetry: numbers over many sessions, against answers worked out by hand and against chance.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { readSession } from "../js/telemetry/session-file.js";
import { MadeUpSession, random } from "../js/telemetry/made-up.js";
import { analyse } from "../js/telemetry/mixes.js";
import { TREND, keySteps, lengths, overTime, pairs, places, quantile, spread, trend, unique } from "../js/telemetry/numbers.js";

const near = (is, want, by, what) => assert.ok(Math.abs(is - want) <= by, `${what}: ${is}, should be ${want}`);
const mix = (o = {}) => ({ kind: "mix", begun: false, unfinished: false, beats: 64, apart: { typical: 10 }, bass: { swapped: true, took: 2 }, tempo: { percent: -1 }, key: { steps: 1 }, from: { song: 1, phraseFrom: 7 }, to: { song: 2 }, ...o });
const songs = new Map([[1, { title: "Song 31", artist: "Nobody", file: "x.mp3" }], [2, { title: "", artist: "", file: "Song 08.wav" }]]);
const session = (id, changes, more = {}) => ({ id, changes, line: { end: 1000 }, session: { songs, n: 10 }, ...more });

test("middle value and middle half; what is not known is counted and left out", () => {
  assert.deepEqual(spread([5, 1, null, 3, 2, 4]), { n: 5, missing: 1, middle: 3, low: 2, high: 4 });
  assert.deepEqual(spread([10, 20]), { n: 2, missing: 0, middle: 15, low: 12.5, high: 17.5 });
  assert.deepEqual(spread([null]), { n: 0, missing: 1, middle: null, low: null, high: null }); assert.equal(quantile([], 0.5), null);
});

test("lengths: bars around every 8 beats, cuts and halves of a mix are left out and counted", () => {
  const l = lengths([session(1, [mix(), mix({ beats: 61 }), mix({ beats: 59.9 }), mix({ beats: 500 }), mix({ beats: 9, unfinished: true }), mix({ beats: 9, begun: true }), mix({ beats: null }), { kind: "cut" }])]);
  assert.deepEqual([l.n, l.missing, l.cuts, l.cutOff, l.longest], [4, 3, 1, 2, 500]);
  assert.deepEqual(l.bars.filter((b) => b.n).map((b) => [b.beats, b.n]), [[56, 1], [64, 2], [136, 1]]);
});

test("places, keys and pairs, with what is missing", () => {
  const all = [1, 2, 3].map((id) => session(id, [mix(), mix({ from: { song: 1, phraseFrom: 0 }, key: null }), mix({ from: { song: 2, phraseFrom: 6 }, to: { song: 1 }, key: { steps: 5 } })]));
  assert.deepEqual(places(all), { n: 6, missing: 3, rows: [{ name: "Chorus", n: 3 }, { name: "Outro", n: 3 }] });
  assert.deepEqual(keySteps(all), { n: 6, missing: 3, rows: [{ name: "Same key", n: 0 }, { name: "One step or relative", n: 3 }, { name: "Two steps", n: 0 }, { name: "Further", n: 3 }] });
  assert.deepEqual(pairs(all).map((p) => [p.from, p.to, p.sessions, p.length.n]), [["Song 08.wav", "Song 31", 3, 3], ["Song 31", "Song 08.wav", 3, 6]]);
  assert.deepEqual(pairs(all.slice(0, 2)), [], "twice is not a habit");
});

test("the same session saved twice counts once, the longer one", () => {
  const a = session(5, [mix()]), b = session(5, [mix(), mix()], { line: { end: 2000 } }), c = session(6, []);
  assert.deepEqual(unique([a, b, c]), { sessions: [b, c], dropped: 1 });
});

test("no change is told from a few sessions, nor from sessions with a few mixes", () => {
  assert.equal(trend([1, 2, 3, 4, 5]), null);
  const few = overTime(Array.from({ length: 9 }, (_, i) => session(i, Array.from({ length: i < 5 ? 5 : 4 }, () => mix()))), "apart");
  assert.equal(few.enough, 5); assert.equal(few.trend, null); assert.equal(few.points.length, 9, "they are shown all the same");
  assert.equal(TREND.sessions, 6);
});

test("a line by hand: 10 sessions, one step each", () => {
  const t = trend([0, 1, 2, 3, 4, 5, 6, 7, 8, 9]); near(t.change, 9, 1e-9, "change"); near(t.high - t.low, 0, 1e-9, "no scatter, no doubt"); assert.ok(t.clear);
  /* y = 1 3 2 5 4 6: slope 0.8857, rest 3.771, so +- 2.776 * sqrt(3.771 / 4 / 17.5) = 0.6443 for each step */
  const u = trend([1, 3, 2, 5, 4, 6]); near(u.change, 5 * 0.8857, 0.001, "change"); near(u.high - u.low, 2 * 5 * 0.6443, 0.002, "from low to high"); assert.ok(u.clear);
});

test("chance: where nothing changes it says so in 95 of 100 cases, and it finds a real change", () => {
  const rnd = random(4711), one = () => Math.sqrt(-2 * Math.log(1 - rnd())) * Math.cos(2 * Math.PI * rnd());
  /* evenings as they are: 5 to 25 mixes, lopsided (most are close, some far off), and each evening has a day of its own */
  const run = (sessions, by, tries) => {
    let clear = 0, inside = 0;
    for (let k = 0; k < tries; k++) {
      const set = Array.from({ length: sessions }, (_, i) => { const day = 1.5 * one(); return session(i, Array.from({ length: 5 + Math.floor(rnd() * 21) }, () => mix({ apart: { typical: Math.max(0, 10 + by * i / (sessions - 1) + day + 4 * (Math.exp(0.6 * one()) - 1)) } }))); });
      const t = overTime(set, "apart").trend; clear += t.clear; inside += t.low <= by && by <= t.high;
    }
    return { clear: clear / tries, inside: inside / tries };
  };
  for (const n of [6, 12, 30]) { const r = run(n, 0, 2000); assert.ok(r.clear > 0.03 && r.clear < 0.07, `${n} sessions, no change: ${r.clear} called clear`); }
  const real = run(12, 8, 1000); assert.ok(real.clear > 0.9, `8 ms in 12 sessions: found in ${real.clear}`); assert.ok(real.inside > 0.93 && real.inside < 0.97, `the true change lies inside in ${real.inside}`);
});

test("from files to numbers: 8 evenings of 7 songs, all with the same habits", () => {
  const evenings = Array.from({ length: 8 }, (_, e) => {
    const s = new MadeUpSession({ id: 100 + e }), nr = Array.from({ length: 7 }, (_, i) => s.song({ title: `Song ${i}`, artist: "Nobody", bpm: 120, key: 8 + (i % 2), phrases: [[0, 1], [32, 2], [320, 7]] }));
    s.load(0, 1, nr[0]).fader(0, 1, 1).play(1000, 1, 0);
    for (let i = 1; i < 7; i++) { const t = 1000 + i * 160000, d = i % 2 ? 2 : 1; s.load(t - 9000, d, nr[i]).fader(t, d, 1).play(t, d, i * 20).fader(t + 32000, 3 - d, 0).stop(t + 32000, 3 - d); }
    return analyse(readSession(s.run(1150000).bytes()));
  });
  const l = lengths(evenings); assert.deepEqual([l.n, l.missing, l.cuts], [48, 0, 0]); near(l.middle, 64, 0.3, "beats");
  assert.deepEqual(places(evenings).rows, [{ name: "Outro", n: 48 }]); assert.deepEqual(keySteps(evenings).rows.map((r) => r.n), [0, 48, 0, 0]);
  const t = overTime(evenings, "apart"); assert.equal(t.trend.clear, false); near(t.points[0].middle, 20, 1, "ms apart");
  assert.equal(pairs(evenings).length, 6); assert.equal(pairs(evenings)[0].sessions, 8);
});
