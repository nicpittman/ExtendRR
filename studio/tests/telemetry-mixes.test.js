/* Telemetry: finding mixes. Every session here is made up by a script, so the right answer is known beforehand. Deck 1
 * plays from the start with its fader up; both songs have 120 BPM unless it says otherwise: 1 beat = 500 ms. With the
 * first fader curve 5 % comes through at 0.142 of the way.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { KNOB, NOTE, readSession } from "../js/telemetry/session-file.js";
import { through } from "../js/telemetry/curves.js";
import { MadeUpSession, random } from "../js/telemetry/made-up.js";
import { buildTimeline, placeAt } from "../js/telemetry/timeline.js";
import { RULES, analyse, keyStep, tempoStep } from "../js/telemetry/mixes.js";

const S = 1000;
const near = (is, want, by, what) => assert.ok(Math.abs(is - want) <= by, `${what}: ${is}, should be ${want} (at most ${by} off)`);
const PH = [[0, 1], [32, 2], [64, 6], [384, 7]];              // intro, up at 0:16, chorus at 0:32, outro at 3:12
function set(options = {}) {
  const s = new MadeUpSession({ id: 7, ...options.session });
  const a = s.song({ title: "Song A", artist: "Nobody", bpm: 120, key: 8, lengthMs: 260 * S, phrases: PH, ...options.a });
  const b = s.song({ title: "Song B", artist: "Nobody", bpm: 120, key: 9, lengthMs: 260 * S, phrases: PH, ...options.b });
  s.load(0, 1, a).fader(0, 1, 1).play(S, 1, 0);
  return Object.assign(s, { a, b });
}
const found = (s, end, file) => analyse(readSession(s.run(end).bytes(file)));
const kinds = (r) => r.changes.map((c) => c.kind).join(" ");

test("a plain blend: length, places, phrases, bass swap, tempo, key and timing", () => {
  const s = set();
  s.load(150 * S, 2, s.b).low(150 * S, 2, 0).play(201 * S, 2, 10).fader(201 * S, 2, 1, 4 * S);
  s.low(217 * S, 1, 0, 400).low(217 * S, 2, 0.5, 400).jog(209 * S, 2, 15).fader(231 * S, 1, 0, 4 * S).stop(240 * S, 1);
  const r = found(s, 300 * S), m = r.changes[0];
  assert.equal(kinds(r), "mix");
  near(m.at, 201 * S + 568, 110, "begins when 5 % of the new song come through");
  near(m.end, 231 * S + 3432, 110, "ends when less than 5 % of the old one is left");
  near(m.beats, 65.7, 0.5, "beats");
  near(m.from.from, 200.57 * S, 250, "place in the old song at the start"); near(m.to.to, 33.45 * S, 250, "place in the new song at the end");
  assert.deepEqual([m.from.phraseFrom, m.from.phraseTo, m.to.phraseFrom, m.to.phraseTo], [7, 7, 1, 6], "outro to outro, intro to chorus");
  assert.ok(m.bass.swapped); near(m.bass.beat, 31.2, 0.6, "bass swap at beat"); near(m.bass.took, 0.8, 0.4, "it took");
  assert.equal(m.key.steps, 1); near(m.tempo.percent, 0, 0.001, "tempo");
  near(m.apart.most, 25, 1.1, "most apart, after the nudge"); assert.ok(m.apart.typical >= 9 && m.apart.typical <= 26);
  assert.deepEqual(m.corrections.map((c) => c.by), [["jog"]]);
  assert.deepEqual([r.visits, r.doubles, r.fresh], [0, 0, 1]);
});

test("cuts: at once, with a little of both, with silence, and nothing after a long silence", () => {
  const cut = (gap) => { const s = set(); s.load(50 * S, 2, s.b).fader(50 * S, 2, 1).fader(100 * S, 1, 0).stop(100 * S, 1).play(100 * S + gap, 2, 0); return found(s, 150 * S); };
  for (const gap of [0, -500, -1900, 5 * S, 29 * S]) {
    const r = cut(gap), c = r.changes[0];
    assert.equal(kinds(r), gap >= RULES.restMs ? "next" : "cut", `gap ${gap} ms`); near(c.at, 100 * S + gap, 60, "when"); assert.equal(c.beats, null); assert.equal(c.bass, null); assert.equal(c.apart, null);
    near(c.silentMs, Math.max(0, gap), 60, "silence"); near(c.tempo.percent, 0, 0.001, "tempo"); assert.equal(c.key.steps, 1);
    near(c.from.from, 99 * S + Math.min(gap, 0), 300, "where the old song was left"); near(c.to.from, 0, 100, "where the new one began");
  }
  const mix = cut(-2100); assert.equal(kinds(mix), "mix", "2.1 seconds are 4.2 beats"); near(mix.changes[0].beats, 4.2, 0.2, "beats");
  const late = cut(31 * S); assert.equal(kinds(late), ""); assert.equal(late.fresh, 2, "two songs that followed on nothing");
});

test("one song after another on the same deck is no cut, however short the silence", () => {
  const s = set(); s.stop(60 * S, 1).load(60.2 * S, 1, s.b).play(60.5 * S, 1, 0);
  const r = found(s, 100 * S);
  assert.equal(kinds(r), "next"); near(r.changes[0].silentMs, 500, 100, "silence"); assert.equal(r.changes[0].beats, null);
});

test("a long blend is one mix, also when the song is paused in it for less than 4 beats", () => {
  const s = set({ a: { lengthMs: 900 * S }, b: { lengthMs: 900 * S } });
  s.load(50 * S, 2, s.b).fader(50 * S, 2, 1).play(101 * S, 2, 0).stop(200 * S, 1).play(201 * S, 1).fader(501 * S, 1, 0).stop(502 * S, 1);
  const r = found(s, 520 * S);
  assert.equal(kinds(r), "mix"); near(r.changes[0].beats, 800, 1, "beats");
});

test("one song played alone twice is no mix and no cut", () => {
  const s = set(); s.stop(50 * S, 1).play(55 * S, 1, 0).stop(100 * S, 1).load(101 * S, 1, s.a).play(103 * S, 1, 0);
  const r = found(s, 150 * S);
  assert.equal(kinds(r), ""); assert.equal(r.visits, 0);
});

test("a double is counted and is no mix; the song after it is a mix from the double", () => {
  const s = set(); const c = s.song({ title: "Song C", bpm: 126, key: 20 });
  s.load(20 * S, 2, s.a).fader(20 * S, 2, 1).play(41 * S, 2, 40 * S).fader(80 * S, 1, 0).stop(81 * S, 1);
  s.load(90 * S, 1, c).fader(120 * S, 1, 1).play(120 * S, 1, 0).fader(140 * S, 2, 0);
  const r = found(s, 170 * S), m = r.changes[0];
  assert.equal(kinds(r), "mix"); assert.equal(r.doubles, 1);
  assert.deepEqual([m.from.song, m.to.song, m.from.deck, m.to.deck], [s.a, c, 2, 1]); near(m.beats, 40, 0.3, "beats of the old song"); near(m.tempo.percent, 5, 0.001, "tempo"); assert.equal(m.key.steps, 1, "8A to 8B");
  assert.ok(m.key.relative);
});

test("a loop during the mix: the length counts on, the place stays in the loop, unreliable beats are left out", () => {
  const s = set(); s.load(50 * S, 2, s.b).fader(50 * S, 2, 1).loop(195 * S, 1, 4 * S).play(201 * S, 2, 0).fader(261 * S, 1, 0).stop(262 * S, 1);
  const m = found(s, 300 * S).changes[0];
  near(m.beats, 120, 0.3, "beats"); assert.ok(m.from.to >= 189 * S && m.from.to <= 199 * S, `the old song is still in its loop: ${m.from.to}`);
  assert.equal(m.apart.n, 0); assert.equal(m.apart.typical, null, "nothing is said about the timing"); assert.equal(m.from.phraseTo, 7);
});

test("a fader that trembles around the limit makes one mix, not many", () => {
  const s = set(); s.load(50 * S, 2, s.b).play(100 * S, 2, 0);
  for (let i = 0; i < 60; i++) s.fader(101 * S + i * 400, 2, i % 2 ? 0.12 : 0.17);
  s.fader(125 * S, 2, 1, S).fader(140 * S, 1, 0).stop(141 * S, 1);
  const r = found(s, 160 * S);
  assert.equal(kinds(r), "mix"); near(r.changes[0].at, 101 * S, 500, "begins"); near(r.changes[0].beats, 78, 1.2, "beats");
});

test("a short taste of the new song before is not the beginning of the mix", () => {
  const s = set(); s.load(50 * S, 2, s.b).play(90 * S, 2, 0).fader(100 * S, 2, 1).fader(100.5 * S, 2, 0).fader(110 * S, 2, 1).fader(130 * S, 1, 0).stop(131 * S, 1);
  const r = found(s, 150 * S);
  assert.equal(kinds(r), "mix"); near(r.changes[0].at, 110 * S, 110, "begins"); near(r.changes[0].beats, 40, 0.5, "beats");
});

test("a song that comes and goes while the other plays on is a visit; one beat of it is nothing", () => {
  const s = set(); s.load(50 * S, 2, s.b).play(60 * S, 2, 0).fader(70 * S, 2, 1).fader(90 * S, 2, 0).fader(150 * S, 2, 1).fader(150.5 * S, 2, 0);
  const r = found(s, 200 * S);
  assert.equal(kinds(r), ""); assert.equal(r.visits, 1); assert.deepEqual(r.songs.map((p) => !!p.visit), [false, true, true]);
});

test("cutting back and forth between two songs is one change", () => {
  const s = set(); s.load(50 * S, 2, s.b).play(60 * S, 2, 0);
  for (let i = 0; i < 7; i++) s.fader(100 * S + i * 2 * S, 1, i % 2).fader(100 * S + i * 2 * S, 2, 1 - (i % 2));
  s.stop(130 * S, 1);
  const r = found(s, 150 * S);
  assert.equal(kinds(r), "cut"); near(r.changes[0].at, 100 * S, 60, "when");
});

test("heard means fader, cross fader and TRIM together", () => {
  const trim = set(); trim.turn(0, 2, KNOB.TRIM, 0).load(50 * S, 2, trim.b).fader(50 * S, 2, 1).play(60 * S, 2, 0).turn(100 * S, 2, KNOB.TRIM, 0.5).fader(120 * S, 1, 0).stop(121 * S, 1);
  const r = found(trim, 150 * S); assert.equal(kinds(r), "mix"); near(r.changes[0].at, 100 * S, 110, "TRIM lets it in"); near(r.changes[0].beats, 40, 0.5, "beats");
  /* linear cross fader, deck 1 on side 1, deck 2 on side 2: from all the way left to all the way right in 20 s */
  const cross = set({ session: { curves: 0x2100 | 2 << 4 } }); cross.cross(0, 0).load(50 * S, 2, cross.b).fader(50 * S, 2, 1).play(60 * S, 2, 0).cross(100 * S, 1, 20 * S);
  const x = found(cross, 150 * S); assert.equal(kinds(x), "mix"); const step = 20 * S / 64 + 50;      // the recorder writes a slow hand in steps of 1/64 of the way
  near(x.changes[0].at, 101 * S, step, "5 % of the way"); near(x.changes[0].end, 119 * S, step, "95 %");
  assert.equal(x.changes[0].bass.swapped, false, "no hand on LOW");
});

test("the recording begins or ends in the middle of a mix, or the file does", () => {
  const s = set(); s.load(50 * S, 2, s.b).play(100 * S, 2, 0).fader(100 * S, 2, 1);
  const r = found(s, 130 * S); assert.equal(kinds(r), "mix"); assert.ok(r.changes[0].unfinished); near(r.changes[0].ms, 30 * S, 110, "as long as it is known");
  const whole = s.run(130 * S).bytes(), half = analyse(readSession(whole.slice(0, whole.length - 700)));
  assert.ok(half.session.damage.length); assert.ok(half.changes.length === 0 || half.changes[0].unfinished, "a file without its end");
  const begun = new MadeUpSession(); const a = begun.song({ bpm: 120 }), b = begun.song({ bpm: 120 });
  begun.load(0, 1, a).load(0, 2, b).fader(0, 1, 1).fader(0, 2, 1).play(0, 1, 60 * S).play(0, 2, 0).fader(20 * S, 1, 0);
  const g = found(begun, 60 * S); assert.equal(kinds(g), "mix"); assert.ok(g.changes[0].begun && !g.changes[0].unfinished);
});

test("switched off in between, and the memory full: nothing is made up for the time that is not known", () => {
  const s = set(); s.note(60 * S, NOTE.OFF).load(65 * S, 2, s.b).fader(65 * S, 2, 1).play(66 * S, 2, 0).stop(70 * S, 1).note(75 * S, NOTE.ON);
  const r = found(s, 150 * S);
  assert.equal(kinds(r), "", "whatever happened there was not seen"); assert.deepEqual(r.line.known, [{ from: 0, to: 60 * S }, { from: 75 * S, to: 150 * S }]);
  const f = set(); f.load(50 * S, 2, f.b).play(100 * S, 2, 0).fader(100 * S, 2, 1).note(120 * S, NOTE.FULL);
  const e = found(f, 200 * S, { endedFull: true }); assert.ok(e.changes[0].unfinished); assert.equal(e.line.end, 120 * S);
});

test("a stick without beat grids, keys, phrases or names still gives mixes, in seconds", () => {
  const plain = { title: "", artist: "", bpm: 0, key: 0, phrases: [] };
  const s = set({ a: plain, b: plain }); s.load(50 * S, 2, s.b).play(100 * S, 2, 0).fader(100 * S, 2, 1).fader(130 * S, 1, 0).stop(131 * S, 1);
  const m = found(s, 150 * S).changes[0];
  assert.equal(m.kind, "mix"); near(m.ms, 30 * S, 110, "seconds"); assert.deepEqual([m.beats, m.key, m.tempo, m.apart.typical, m.from.phraseFrom, m.to.phraseTo], [null, null, null, null, 0, 0]);
  const half = set({ b: { ...plain, bpm: 124 } }); half.load(50 * S, 2, half.b).play(100 * S, 2, 0).fader(100 * S, 2, 1).fader(130 * S, 1, 0).stop(131 * S, 1);
  const h = found(half, 150 * S).changes[0]; near(h.beats, 60, 0.3, "one of the two has a tempo"); near(h.tempo.percent, 3.333, 0.01, "tempo");
});

test("the bass: swapped at once, one after the other, not at all, and by the fader alone", () => {
  const bass = (script) => { const s = set(); s.load(50 * S, 2, s.b).low(50 * S, 2, 0).play(101 * S, 2, 0).fader(101 * S, 2, 1); script(s); s.fader(165 * S, 1, 0).stop(166 * S, 1); return found(s, 190 * S).changes[0].bass; };
  const quick = bass((s) => s.low(133 * S, 1, 0).low(133 * S, 2, 0.5)); assert.ok(quick.swapped); near(quick.beat, 64, 0.4, "at beat"); assert.ok(quick.took < 0.5);
  const slow = bass((s) => s.low(133 * S, 1, 0, 8 * S).low(133 * S, 2, 0.5, 8 * S)); near(slow.took, 13, 1.6, "16 beats of turning, 10 to 90 % of it"); assert.ok(slow.togetherBeats > 5);
  const apart = bass((s) => s.low(117 * S, 1, 0).low(133 * S, 2, 0.5)); near(apart.beat, 64, 0.4, "the new bass"); near(apart.took, 32, 0.5, "from the first hand to the last"); near(apart.silentBeats, 32, 0.5, "no bass");
  const after = bass((s) => s.low(167 * S, 2, 0.5)); assert.ok(after.swapped, "the new bass right after the old song is gone"); near(after.beat, 132, 1, "at beat");
  const alone = bass((s) => s.low(103 * S, 2, 0.5)); assert.equal(alone.swapped, false, "only the new LOW came up, the old bass ran on for 60 beats until its fader went"); assert.ok(alone.togetherBeats > 55);
  const later = bass((s) => s.low(148 * S, 2, 0.5)); assert.equal(later.swapped, false, "34 beats before the fader is not the same movement");
  const near16 = bass((s) => s.low(160 * S, 2, 0.5)); assert.ok(near16.swapped, "one hand, and the fader took the old bass soon after");
  const dip = bass((s) => s.low(133 * S, 1, 0).low(133 * S, 2, 0.5).low(167 * S, 2, 0).low(170 * S, 2, 0.5)); near(dip.beat, 64, 0.4, "a dip after the mix is not the swap");
  const s = set(); s.load(50 * S, 2, s.b).play(101 * S, 2, 0).fader(101 * S, 2, 1).fader(121 * S, 1, 0).stop(122 * S, 1);
  const none = found(s, 150 * S).changes[0].bass; assert.equal(none.swapped, false); near(none.togetherBeats, 40, 0.5, "both basses together");
});

test("three seconds of a mix are too few readings to say how far the beats were apart", () => {
  const s = set(); s.load(50 * S, 2, s.b).play(100 * S, 2, 9).fader(100 * S, 2, 1).fader(103 * S, 1, 0).stop(103 * S, 1);
  const m = found(s, 130 * S).changes[0]; assert.equal(m.kind, "mix"); assert.ok(m.apart.n > 0 && m.apart.n < 5); assert.equal(m.apart.typical, null);
});

test("the place in a song: on while it plays, standing while it does not, and round a loop", () => {
  const s = set(); s.stop(33 * S, 1).play(50 * S, 1).rate(60 * S, 1, 10).loop(80 * S, 1, 4 * S);
  const line = buildTimeline(readSession(s.run(100 * S).bytes())), load = line.decks[1].loads[0], place = (t) => placeAt(line.decks[1], load, t);
  near(place(31 * S), 30 * S, 100, "plays"); near(place(45 * S), 32 * S, 100, "stands"); near(place(55 * S), 37 * S, 100, "plays again"); near(place(69 * S), 42 * S + 9900, 150, "10 % faster");
  const loop = 42 * S + 22 * S; for (let t = 81 * S; t < 95 * S; t += 100) { const p = place(t); assert.ok(p > loop - 4200 && p < loop + 8200, `in the loop or one length off at ${t}: ${p}`); }
  for (const i of [16, 17, 18, 19]) { const t = line.decks[1].places.t[i], v = line.decks[1].places.v[i]; if (t > 84 * S) near(place(t - 200), v - 220, 150, "shortly before it is known again"); }
});

test("SYNC and the tempo slider: who corrected", () => {
  const s = set({ b: { bpm: 122 } }); s.load(50 * S, 2, s.b).rate(60 * S, 2, -1.5).play(101 * S, 2, 0).fader(101 * S, 2, 1);
  s.rate(110 * S, 2, -1.6).rate(110.5 * S, 2, -1.64).rate(120 * S, 1, 0.1).jog(130 * S, 1, 5).jog(131 * S, 1, 5).fader(140 * S, 1, 0).stop(141 * S, 1).jog(145 * S, 2, 9);
  const m = found(s, 160 * S).changes[0]; assert.deepEqual(m.corrections.map((c) => c.by.join()), ["tempo", "tempo", "jog"]); assert.deepEqual([m.sync.by, m.sync.share, m.sync.decks], ["hand", 0, []]);
  const y = set(); y.load(50 * S, 2, y.b).sync(60 * S, 2, true).play(101 * S, 2, 0).fader(101 * S, 2, 1).rate(110 * S, 2, 1).fader(140 * S, 1, 0).stop(141 * S, 1);
  const n = found(y, 160 * S).changes[0]; assert.equal(n.corrections.length, 0, "the player moved the tempo, not a hand"); assert.deepEqual([n.sync.by, n.sync.share, n.sync.decks, n.sync.off, n.sync.before], ["SYNC", 1, [2], null, null]);
});

test("SYNC: for a part of the mix, only before it, and on the MASTER deck where it does nothing", () => {
  const sync = (script) => { const s = set(); s.load(50 * S, 2, s.b); script(s); s.play(101 * S, 2, 0).fader(101 * S, 2, 1).fader(141 * S, 1, 0).stop(142 * S, 1); return found(s, 160 * S).changes[0].sync; };
  const half = sync((s) => s.sync(90 * S, 2, true).sync(121 * S, 2, false)); assert.equal(half.by, "SYNC"); near(half.share, 0.5, 0.01, "share"); near(half.off, 121 * S, 60, "off at"); assert.equal(half.before, null);
  const before = sync((s) => s.sync(90 * S, 2, true).sync(97 * S, 2, false)); assert.equal(before.by, "SYNC", "one touch has set tempo and beats"); assert.equal(before.share, 0); near(before.before, 4 * S, 100, "before the mix"); assert.equal(before.off, null);
  assert.equal(sync((s) => s.sync(10 * S, 1, true).sync(40 * S, 1, false)).by, "hand", "before the new song was loaded it says nothing about this mix");
});

test("tempos that do not match give no timing: the beats run past each other", () => {
  const apart = (bpm, rate = 0) => { const s = set({ b: { bpm } }); s.load(50 * S, 2, s.b).rate(55 * S, 2, rate).play(100 * S, 2, 0).fader(100 * S, 2, 1).fader(140 * S, 1, 0).stop(141 * S, 1); return found(s, 160 * S).changes[0].apart; };
  const far = apart(126); near(far.loose, 5, 0.01, "percent"); assert.deepEqual([far.typical, far.most], [null, null]); assert.ok(far.n > 30, "the readings stay for the drawing");
  const close = apart(120.6); assert.equal(close.loose, null, "half a percent is a hand that did not quite get there"); assert.ok(close.typical > 0);
  assert.equal(apart(126, -4.76).loose, null, "matched with the slider"); assert.equal(apart(60).loose, null, "half the tempo is the same tempo"); assert.equal(apart(0).loose, null, "no grid: nothing is claimed");
});

test("key and tempo steps", () => {
  const step = (a, b) => keyStep(a, b)?.steps;
  assert.deepEqual([step(8, 8), step(8, 9), step(12, 1), step(8, 20), step(8, 21), step(1, 7), step(8, 2), step(0, 5), step(5, 0)], [0, 1, 1, 1, 2, 6, 6, undefined, undefined]);
  assert.ok(keyStep(8, 9).up && !keyStep(9, 8).up && keyStep(12, 1).up);
  near(tempoStep(87, 175).percent, 0.575, 0.01, "double time"); near(tempoStep(140, 70).percent, 0, 0.001, "half time"); near(tempoStep(100, 126).percent, 26, 0.001, "a real jump"); assert.equal(tempoStep(0, 120), null);
});

test("the faders' curves: ends, middle, and the place where 5 % comes through", () => {
  for (const c of [0, 1, 2]) { assert.equal(through(0, 0.5, 0.5, c, 1), 0); near(through(1, 0.5, 0.5, c, 1), 1, 0.001, "all"); }
  [[0, 0.142], [1, 0.173], [2, 0.339]].forEach(([c, x]) => { assert.ok(through(x - 0.015, 0.5, 0.5, c, 1) < 0.05 && through(x + 0.015, 0.5, 0.5, c, 1) > 0.05, `curve ${c}`); });
  assert.equal(through(1, 0.5, 1, 0x2100, 1), 0); assert.equal(through(1, 0.5, 1, 0x2100, 2), 1); assert.equal(through(1, 0.5, 0.999, 0x2100, 1), 1); assert.equal(through(1, 0.5, 1, 0, 1), 1, "THRU: the cross fader does nothing");
});

/* The definition once more, in the simplest way there is: look every 50 ms at what the script did. */
test("300 random sets: every mix is one by the definition, and none is missing", () => {
  let mixes = 0, cuts = 0;
  for (let seed = 1; seed <= 300; seed++) {
    const rnd = random(seed * 7919), s = new MadeUpSession({ id: seed }), sound = [[], []];
    const songs = Array.from({ length: 6 }, (_, i) => s.song({ title: `Song ${i}`, bpm: 120, key: 1 + i }));
    let t = 0, d = 1, n = 0, before = null; const want = [];
    s.load(0, 1, songs[0]).fader(0, 1, 1).play(0, 1, 0); sound[0].push(0);
    for (let i = 1; i < 6; i++) {
      const e = 3 - d, both = Math.round(rnd() < 0.4 ? rnd() * 30 : 60 + rnd() * 600) * 50;      // 0 to 1.5 s, or 3 to 33 s
      t += 40 * S + Math.round(rnd() * 400) * 100;
      s.load(t - 20 * S, e, songs[i]).fader(t, e, 1).play(t, e, 0).fader(t + both, d, 0).stop(t + both, d);
      want.push({ at: t, end: t + both, kind: both >= RULES.mixBeats * 500 ? "mix" : "cut" });
      t += both; d = e; n++; before = i;
    }
    const r = found(s, t + 30 * S);
    assert.deepEqual(r.changes.map((c) => c.kind), want.map((w) => w.kind), `set ${seed}`);
    r.changes.forEach((c, i) => {
      near(c.at, want[i].at, 100, `set ${seed}, change ${i + 1}, begins`);
      if (c.kind === "mix") { near(c.end, want[i].end, 100, `set ${seed}, change ${i + 1}, ends`); mixes++; } else cuts++;
      assert.deepEqual([c.from.song, c.to.song], [i + 1, i + 2]);
    });
  }
  assert.ok(mixes > 700 && cuts > 400, `${mixes} mixes, ${cuts} cuts`);
});
