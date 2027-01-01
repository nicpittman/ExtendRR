/* Telemetry, one mix step by step: the axis in beats, the moves of the hands in order, every number and what is different between two mixes.
 * The right answers are in the scripts of the made-up sessions. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { demoSessions } from "../js/telemetry/demo.js";
import { MadeUpSession } from "../js/telemetry/made-up.js";
import { analyse } from "../js/telemetry/mixes.js";
import { allMixes, axisOf, besides, difference, fade, mixId, movesOf, nearPhrase, numbersOf, sideBySide, sideOf, stepsOf, tempoWay } from "../js/telemetry/review.js";
import { KNOB, readSession } from "../js/telemetry/session-file.js";

const S = 1000, BAD = /undefined|NaN|null|Infinity|\[object/, near = (a, b, by) => assert.ok(Math.abs(a - b) <= by, `${a} is not within ${by} of ${b}`);
const PARTS = [[0, 1], [32, 6], [96, 7]];
/** 120 BPM, so a beat is half a second. The mix: deck 2 opens over 4 s from 60 s on, LOW changes hands at 76 s, deck 1 closes from 88 s to 92 s. */
function script({ id = 1, titles = ["Paper Boat", "Glass Hill"], bpm = [120, 120], late = 0, parts = PARTS, more = () => {} } = {}) {
  const s = new MadeUpSession({ id }), [a, b] = titles.map((title, i) => s.song({ title, artist: "Nobody", file: `${i}.mp3`, bpm: bpm[i], key: i ? 9 : 8, phrases: bpm[i] ? parts : [] }));
  s.load(1 * S, 1, a).fader(2 * S, 1, 1).play(12 * S, 1, 0).load(30 * S, 2, b).low(35 * S, 2, 0).play(60 * S, 2, 0).fader(60 * S, 2, 1, 4 * S).low((76 + late) * S, 2, 0.5, S).low((76 + late) * S, 1, 0, S).fader((88 + late) * S, 1, 0, 4 * S).stop((100 + late) * S, 1);
  more(s); return { ...analyse(readSession(s.run(140 * S).bytes())), name: `session-${id}.rrt`, number: id };
}
const first = (r) => r.changes.find((m) => m.kind === "mix"), get = (list, id) => list.find((x) => x.id === id);

test("the axis counts beats from where both can be heard, there and back, also before and after the mix", () => {
  const r = script(), m = first(r), axis = axisOf(r, m); assert.equal(axis.unit, "beats"); near(axis.length, (m.ms / 1000) * 2, 0.1); near(axis.length, m.beats, 0.1);
  assert.equal(axis.of(m.at), 0); near(axis.of(m.at + 8000), 16, 0.05); near(axis.of(m.at - 8000), -16, 0.05); near(axis.of(m.end + 4000), axis.length + 8, 0.05); near(axis.from, -32, 0.01); near(axis.to, axis.length + 32, 0.1);
  for (let t = m.at - 15000; t < m.end + 15000; t += 777) near(axis.ms(axis.of(t)), t, 0.01);
  const seconds = axisOf(r, m, false); assert.equal(seconds.unit, "seconds"); near(seconds.of(m.at + 3000), 3, 1e-9); near(seconds.length, m.ms / 1000, 1e-9);
});

test("the axis follows a tempo that changes in the mix, and is in seconds without a beat grid", () => {
  const r = script({ more: (s) => s.rate(70 * S, 1, 10) }), m = first(r), axis = axisOf(r, m); near(axis.of(70 * S), (70 * S - m.at) / 500, 0.2); near(axis.of(80 * S) - axis.of(70 * S), 22, 0.2);
  const none = script({ bpm: [0, 0] }), x = first(none), plain = axisOf(none, x); assert.equal(plain.unit, "seconds"); const n = numbersOf(none, x); assert.equal(get(n, "length").unit, "seconds"); assert.equal(get(n, "length").note, "a song without a beat grid"); assert.equal(get(n, "tempo").value, "not known"); assert.equal(get(n, "phrases"), undefined); assert.ok(!BAD.test(JSON.stringify(n.map((q) => [q.value, q.note, q.how]))));
});

test("moves: a rest ends one, small ones are none, there and back is told by its farthest place", () => {
  const s = { t: [100, 300, 500, 5000, 9000, 9400, 9900, 20000], v: [0.8, 0.4, 0, 0.05, 0.6, 0.9, 0.06, 1] };
  assert.deepEqual(movesOf(s, 0, 15000, 1), [{ from: 100, to: 500, was: 1, now: 0 }, { from: 9000, to: 9900, was: 0.05, now: 0.06, far: 0.9 }]); assert.deepEqual(movesOf(s, 100, 200, 1), []); assert.deepEqual(movesOf({ t: [], v: [] }, 0, 1e6), []);
});

test("what happened is in order, by deck, with the beat of each hand", () => {
  const r = script({ more: (s) => s.jog(80 * S, 2, 12).turn(82 * S, 1, KNOB.COLOR, 0.2, 2 * S) }), m = first(r), axis = axisOf(r, m), steps = stepsOf(r, m, axis), find = (deck, text) => steps.find((x) => x.deck === deck && text.test(x.text));
  assert.ok(steps.every((x, i) => !i || x.t >= steps[i - 1].t)); assert.ok(steps.every((x) => !BAD.test(x.text) && x.x >= axis.from && x.x <= axis.to));
  assert.match(find(2, /^Fader/).text, /^Fader from 0 % to 100 %, over 8 beats$/); assert.match(find(1, /^LOW/).text, /^LOW to all the way down, over [12] beats?$/); assert.match(find(2, /^LOW/).text, /^LOW to 12 o'clock/); near(find(1, /^LOW/).x, axis.of(76 * S), 0.6);
  assert.match(find(1, /^Fader/).text, /^Fader from 100 % to 0 %, over 8 beats$/); assert.match(find(1, /^COLOR/).text, /^COLOR to -60 %, over 4 beats$/); assert.equal(find(2, /^Beats/).text, "Beats moved by the jog wheel"); assert.equal(find(2, /^Starts/).text, "Starts at 0:00"); assert.equal(find(1, /^Stops/).text, "Stops"); assert.ok(find(0, /^Deck 2 has the bass from here$/));
  assert.equal(steps.filter((x) => x.text === "Both songs are audible from here").length, 1);
});

test("every number has its value and says how it was measured", () => {
  const r = script(), m = first(r), n = numbersOf(r, m), ids = n.map((x) => x.id); assert.equal(new Set(ids).size, ids.length); assert.ok(n.every((x) => x.how?.length > 20 && x.name && x.value && !BAD.test(`${x.value} ${x.note} ${x.how}`)));
  near(get(n, "length").n, 63, 2); near(get(n, "up").n, 7, 1); near(get(n, "down").n, 7, 1); near(get(n, "bass").n, 32, 2.5); assert.equal(get(n, "both").n < 2, true); assert.equal(get(n, "tempo").value, "the same"); assert.equal(get(n, "heard").note, "BPM, no change"); assert.equal(get(n, "sync").value, "never on"); assert.equal(get(n, "corrected").value, "never");
  assert.match(get(n, "came").value, /^(on|\d beats? into) its Intro$/); assert.match(get(n, "left").value, /^(on|\d beats? (into|before)) its Outro$/); assert.equal(get(n, "moves").n, 4); assert.equal(get(n, "key").note, "1 step apart"); near(get(n, "ready").n, 30, 1);
  near(fade(r, m, m.to, true), 3400, 500); assert.equal(numbersOf(r, m).some((x) => /score|good|bad\b|best|wrong|mistake/i.test(`${x.value} ${x.note} ${x.how}`)), false, "no word that judges");
});

test("words found missing with real evenings: parts by the sound, bass that LOW did not hand over, a touch of SYNC, a crossfader that is off", () => {
  const say = (n, id) => `${get(n, id).value}. ${get(n, id).note}`, sound = script({ parts: [[0, 8], [48, 9], [64, 11], [200, 10]] }), n = numbersOf(sound, first(sound)); assert.ok(n.every((x) => !/its($|[.,])|its Full/.test(`${x.value} ${x.note}`)), "no sentence without its end");
  assert.match(say(n, "came"), /^(on|\d beats? into) its full part\. at 0:00$/); assert.match(say(n, "left"), /^\d+ beats? into its part|^in its Break\. at 0:48, \d+ beats into it$/);
  const loud = script({ more: (s) => s.low(35.5 * S, 2, 0.5) }), k = numbersOf(loud, first(loud)); assert.ok(get(k, "both").n > 20); assert.equal(get(k, "bass").n === null ? get(k, "bass").value : "not by LOW", "not by LOW"); assert.ok(!k.some((x) => /no hand on LOW/.test(x.note)));
  const touch = script({ more: (s) => s.sync(70 * S, 2, true).sync(70.2 * S, 2, false) }); assert.equal(get(numbersOf(touch, first(touch)), "sync").value, "for a moment"); const before = script({ more: (s) => s.sync(40 * S, 2, true).sync(50 * S, 2, false) }); assert.equal(say(numbersOf(before, first(before)), "sync"), "off. it was on before the mix");
  const cross = (curves) => { const s = new MadeUpSession({ id: 9, curves }), [a, b] = [1, 2].map((i) => s.song({ title: `T${i}`, bpm: 120, phrases: PARTS })); s.load(1 * S, 1, a).fader(2 * S, 1, 1).play(12 * S, 1, 0).load(20 * S, 2, b).play(30 * S, 2, 0).fader(30 * S, 2, 1, 2 * S).cross(40 * S, 0, S).cross(50 * S, 0.5, S).fader(70 * S, 1, 0, S); const r = analyse(readSession(s.run(100 * S).bytes())); return stepsOf(r, r.changes.find((m) => m.kind === "mix"), axisOf(r, r.changes.find((m) => m.kind === "mix"))).filter((x) => /^Crossfader/.test(x.text)).map((x) => x.text); };
  assert.deepEqual(cross(0), ["Crossfader to the left end, over 2 beats: no change in the sound", "Crossfader to the middle, over 2 beats: no change in the sound"]); assert.ok(cross(0x2100).length >= 1 && cross(0x2100).every((x) => !/no change/.test(x)));
});

test("two mixes side by side: what is different is said without judging, and nothing is said where it cannot be", () => {
  const one = script(), two = script({ id: 2, late: 8 }), rows = sideBySide(numbersOf(two, first(two)), numbersOf(one, first(one))), by = (id) => rows.find((x) => x.id === id).by;
  assert.equal(by("length"), "16 beats longer"); assert.equal(by("bass"), "16 beats later"); assert.equal(by("up"), "the same"); assert.equal(by("tempo"), ""); assert.equal(rows[0].id, "length"); assert.ok(rows.every((x) => x.one && x.two));
  const x = (n, unit, words = ["more", "less"]) => ({ n, unit, words }); assert.equal(difference(x(2, "times"), x(4, "times")), "2 fewer"); assert.equal(difference(x(69, "%"), x(0, "%")), "more of the mix"); assert.equal(difference(x(3, "ms", ["further", "closer"]), x(9, "ms")), "6 ms closer"); assert.equal(difference(x(1, "beats"), x(1, "seconds")), ""); assert.equal(difference(x(null, "ms"), x(1, "ms")), ""); assert.equal(difference(null, x(1, "ms")), ""); assert.equal(difference(x(2, "beats"), x(1, "beats")), "1 beat more");
  const alone = sideBySide(numbersOf(one, first(one)), []); assert.ok(alone.every((r) => r.one && r.two === null && r.by === ""));
});

test("which mix to put beside it: the same songs first, then into or out of the same one, then the neighbours", () => {
  const list = allMixes([script(), script({ id: 2 }), script({ id: 3, titles: ["Glass Hill", "Paper Boat"] }), script({ id: 4, titles: ["Long Road", "Glass Hill"] }), script({ id: 5, titles: ["Paper Boat", "Far Light"] }), script({ id: 6, titles: ["A", "B"] })]);
  assert.equal(list.length, 6); assert.equal(list[0].id, mixId(list[0].r, list[0].index)); assert.deepEqual(besides(list, list[0]).map((x) => [x.mix.r.number, x.why]), [[2, "the same two songs"], [3, "the same songs in the other order"], [4, "into the same song"], [5, "out of the same song"]]); assert.deepEqual(besides(list, list[5]), []);
  const demo = allMixes(demoSessions().map((x) => analyse(readSession(x.bytes)))); assert.ok(demo.length > 100); assert.equal(new Set(demo.map((x) => x.id)).size, demo.length); assert.deepEqual(besides(demo.filter((x) => x.session === 0), demo[1]).filter((x) => /before|after/.test(x.why)).map((x) => x.why), ["the one before", "the one after"]);
});

test("the parts of a song under the mix, and the tempo against the old song, half and double as the same", () => {
  const r = script({ bpm: [120, 61] }), m = first(r) ?? null; assert.ok(m); const axis = axisOf(r, m), old = sideOf(r, m, m.from, axis), fresh = sideOf(r, m, m.to, axis);
  assert.deepEqual(old.parts.map((x) => x.name), ["Chorus", "Outro"]); assert.ok(fresh.parts[0].from >= 59 * S); assert.equal(fresh.parts[0].name, "Intro"); assert.ok(old.parts.every((x, i) => x.to > x.from && (!i || x.from >= old.parts[i - 1].from)));
  const way = tempoWay(r, m, m.to, fresh.from, fresh.to); near(way.at(-1)[1], 1.67, 0.05); near(tempoWay(r, m, m.from, old.from, old.to)[0][1], 0, 0.01);
});

test("nearest part of a song: before, on and after it; none without parts or tempo", () => {
  const song = { bpm: 120, phrases: [{ ms: 0, kind: 1 }, { ms: 16000, kind: 6 }] }; assert.deepEqual(nearPhrase(song, 15000), { beats: -2, name: "Chorus" }); assert.deepEqual(nearPhrase(song, 16100), { beats: 0, name: "Chorus" }); assert.deepEqual(nearPhrase(song, 2000), { beats: 4, name: "Intro" }); assert.equal(nearPhrase({ bpm: 0, phrases: song.phrases }, 1), null); assert.equal(nearPhrase({ bpm: 120, phrases: [] }, 1), null); assert.equal(nearPhrase(song, null), null);
});

test("all made-up evenings: whole words, finite places, every mix quick", () => {
  for (const { r, m } of allMixes(demoSessions().map((x) => analyse(readSession(x.bytes))))) {
    const from = performance.now(), axis = axisOf(r, m), n = numbersOf(r, m, axis), steps = stepsOf(r, m, axis), took = performance.now() - from; assert.ok(took < 400, `${took} ms`); near(axis.length, m.beats ?? m.ms / 1000, 0.5);
    assert.ok(!BAD.test(JSON.stringify(n.map((x) => [x.value, x.note])) + steps.map((x) => x.text).join()), "whole words"); assert.ok(steps.length >= 2 && steps.every((x) => Number.isFinite(x.x)));
  }
});
