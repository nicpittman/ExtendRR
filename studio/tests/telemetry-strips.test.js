/* Telemetry: every song as its whole track, its shape, and what an evening says about the hands. Every session is made up by a script, so
 * the right answer is known beforehand. 120 BPM: 1 beat = 500 ms.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { KIND, KNOB, readSession } from "../js/telemetry/session-file.js";
import { MadeUpSession } from "../js/telemetry/made-up.js";
import { demoSessions } from "../js/telemetry/demo.js";
import { analyse } from "../js/telemetry/mixes.js";
import { HEIGHT, area, clipPaths, energyOf, heightAt, shapeOf, smooth, wholePaths } from "../js/telemetry/shape.js";
import { sectionsOf, storyOf, stripsOf, union } from "../js/telemetry/strips.js";
import { best, corrections, hands, keyRoad, phrases, ready, timing } from "../js/telemetry/learn.js";
import { hardSongs, matched, mostPlayed } from "../js/telemetry/many.js";

const S = 1000, near = (is, want, by, what) => assert.ok(Math.abs(is - want) <= by, `${what}: ${is}, should be ${want} (at most ${by} off)`);
const PLAN = [[0, 1], [64, 2], [128, 6], [256, 3], [320, 6], [512, 7]];      // intro, up 0:32, chorus 1:04, down 2:08, chorus 2:40, outro 4:16
const KEYS = { HOT_CUE: 0x4112, BEAT_JUMP: 0x4114, PAD: 0x4117, SEARCH: 0x4120 };
const made = (id = 5) => { const s = new MadeUpSession({ id }), song = (n, more = {}) => s.song({ title: `Song ${n}`, artist: "Nobody", file: `${n}.mp3`, bpm: 120, key: n, lengthMs: 300 * S, phrases: PLAN, ...more }); return { s, song }; };
const read = (s, end) => analyse(readSession(s.run(end).bytes()));

test("what the room heard of a song: from the place where it came in to the place where it went out", () => {
  const { s, song } = made(), a = song(1), b = song(2);
  s.load(0, 1, a).fader(0, 1, 1).play(S, 1, 0).load(100 * S, 2, b).play(150 * S, 2, 20 * S).fader(160 * S, 2, 1).fader(190 * S, 1, 0).stop(200 * S, 1).load(210 * S, 1, song(3)).play(220 * S, 1, 0);
  const r = read(s, 250 * S), [x, y, z] = stripsOf(r);
  assert.deepEqual([x.nr, y.nr, z.nr, x.deck, y.deck], [1, 2, undefined, 1, 2]);
  near(x.heard[0].from, 0, 200, "first place"); near(x.last, 189 * S, 400, "left at"); near(x.share, 0.63, 0.01, "share"); near(x.silent[0].from, 189 * S, 400, "then with its fader down");
  near(y.first, 30 * S, 400, "came in at"); near(y.from, 160 * S, 300, "when"); near(y.silent[0].from, 20 * S, 200, "it ran before, unheard");
  assert.equal(z.heard.length, 0); assert.deepEqual(storyOf(z, r.line.songs.get(z.song)), ["not in the room"]);
});

test("jumps say what made them: a hot cue, a beat jump, SEARCH held down; a loop is no jump", () => {
  const { s, song } = made(), a = song(1);
  s.load(0, 1, a).fader(0, 1, 1).play(S, 1, 0);
  s.key(20 * S, 1, KEYS.HOT_CUE).key(30 * S, 1, KEYS.PAD).jump(30 * S + 50, 1, 160 * S);
  s.key(50 * S, 1, KEYS.BEAT_JUMP).key(60 * S, 1, KEYS.PAD).jump(60 * S + 50, 1, 198 * S);
  s.key(80 * S, 1, KEYS.SEARCH); for (let i = 0; i < 4; i++) s.jump(80.1 * S + i * 600, 1, (225 + i * 8) * S);
  s.loop(90 * S, 1, 4 * S).loop(106 * S, 1, 0);
  const [x] = stripsOf(read(s, 120 * S));
  assert.deepEqual(x.jumps.map((j) => j.by), ["hot cue", "beat jump", "search"]); near(x.jumps[0].from, 29 * S, 200, "from"); near(x.jumps[0].to, 160 * S, 200, "to"); near(x.jumps[2].to, 249 * S, 300, "the whole search is one jump");
  assert.equal(x.loops.length, 1); assert.equal(x.loops[0].length, 4 * S); assert.equal(x.loops[0].rounds, 4); assert.ok(x.jumps.every((j) => j.heard));
});

test("the story of a song: what was left out and where it was left; phrases by the song's sound too", () => {
  const { s, song } = made(), a = song(1);
  s.load(0, 1, a).fader(0, 1, 1).play(S, 1, 0).jump(60 * S, 1, 161 * S).fader(130 * S, 1, 0);
  const r = read(s, 150 * S), [x] = stripsOf(r); assert.deepEqual(storyOf(x, r.line.songs.get(a)), ["skipped the first chorus and the down part", "left in the second chorus"]);
  const sound = { lengthMs: 100 * S, phrases: [{ ms: 0, kind: 1 }, { ms: 20 * S, kind: 8 }, { ms: 40 * S, kind: 9 }, { ms: 60 * S, kind: 10 }, { ms: 80 * S, kind: 8 }] };
  assert.deepEqual(sectionsOf(sound).map((q) => q.name), ["Intro", "Full", "Break", "Build", "Full"]); assert.equal(HEIGHT.length, 11, "a height for each");
  assert.deepEqual(storyOf({ heard: [{ from: 0, to: 90 * S }], first: 0, last: 90 * S, lengthMs: 100 * S }, sound), ["left in the second full part"]);
  assert.deepEqual(sectionsOf({ lengthMs: 100, phrases: [] }), []); assert.deepEqual(union([{ from: 5, to: 6 }, { from: 0, to: 3 }, { from: 2, to: 4 }]), [{ from: 0, to: 4 }, { from: 5, to: 6 }]);
});

test("where SYNC was on, as places in the song", () => {
  const { s, song } = made(), a = song(1); s.load(0, 1, a).fader(0, 1, 1).play(S, 1, 0).sync(31 * S, 1, true).sync(61 * S, 1, false).sync(100 * S, 1, true).sync(100.5 * S, 1, false);
  const [x] = stripsOf(read(s, 120 * S)); assert.equal(x.sync.length, 1, "half a second is left out"); near(x.sync[0].from, 30 * S, 200, "from"); near(x.sync[0].to, 60 * S, 200, "to");
});

test("the shape: a waveform when the file has one, else its sections as steps; what cannot be drawn is never in a path", () => {
  const { s, song } = made(), a = song(1, { wave: true }), b = song(2), c = song(3, { phrases: [], key: 0, bpm: 0 });
  s.load(0, 1, a).fader(0, 1, 1).play(S, 1, 0).load(50 * S, 2, b).play(60 * S, 2, 0).fader(60 * S, 2, 1).low(70 * S, 1, 0).stop(90 * S, 1).load(95 * S, 1, c).play(100 * S, 1, 0).fader(130 * S, 2, 0);
  const r = read(s, 160 * S), strips = stripsOf(r), shapes = new Map(strips.map((x) => [x.song, shapeOf(r.line.songs.get(x.song))]));
  const [wave, steps, plain] = [a, b, c].map((n) => shapes.get(n)); assert.deepEqual([wave.real, steps.real, plain.real, wave.n], [true, false, false, 400]);
  assert.ok(heightAt(steps, 0.3) > heightAt(steps, 0.02), "a chorus stands higher than an intro"); assert.equal(heightAt(plain, 0.5), HEIGHT[0]);
  for (let i = 0; i < wave.n; i++) assert.ok(wave.low[i] + wave.mid[i] + wave.high[i] <= 1.0001);
  for (const x of strips) for (const p of [...wholePaths(x, shapes.get(x.song), 100), ...clipPaths(r, x, shapes.get(x.song), 100).paths]) { assert.ok(!/NaN|undefined|Infinity/.test(p.d)); assert.match(p.class, /^w-(dim|lit) w-(low|mid|high|plain)$/); }
  const e = energyOf(r, strips, shapes); assert.ok(e.every((p) => p.v >= 0 && p.v <= 1)); assert.ok(e[15].v > 0.1);
  assert.equal(area([0, 1, 2], [0, 0], 0, 100), "", "nothing is drawn for nothing"); assert.match(area([0, 10], [0.5], 0, 100), /^M0 50L10 50L10 100L0 100Z$/); assert.match(smooth([0, 10, 20], [0.5, 1], 0, 100), /^M0 50/);
});

test("a waveform that is cut short is left out and said; a file without any is whole", () => {
  const { s, song } = made(); song(1, { wave: true }); s.load(0, 1, 1).fader(0, 1, 1).play(S, 1, 0); s.run(20 * S);
  const bytes = s.bytes(), good = readSession(bytes); assert.equal(good.songs.get(1).wave.n, 400); assert.equal(good.songs.get(1).wave.low.length, 400); assert.deepEqual(good.damage, []);
  const at = Buffer.from(bytes).indexOf("WAVE"), bad = bytes.slice(); bad[at + 30] ^= 255; const x = readSession(bad); assert.equal(x.songs.get(1).wave, undefined); assert.equal(x.damage.length, 1); assert.equal(x.n, good.n, "all else is read");
  assert.ok(KIND.RATE === 15 && KNOB.CROSS === 7);
});

/** Four songs with a mix by hand 8 ms apart, one with SYNC, and one by hand 40 ms apart with both basses. */
function evening(id = 9) {
  const { s, song } = made(id), nr = [1, 2, 3, 9].map((n) => song(n));
  s.load(0, 1, nr[0]).fader(0, 1, 1).play(S, 1, 0);
  const mix = (at, d, song, place, sync) => { s.load(at - 40 * S, d, song).low(at - 39 * S, d, 0).fader(at - 41 * S, d, 0); if (sync) s.sync(at - 30 * S, d, true); s.play(at, d, place).fader(at, d, 1); };
  mix(129 * S, 2, nr[1], 8); s.low(145 * S, 1, 0, 400).low(145 * S, 2, 0.5, 400).fader(161 * S, 1, 0).stop(162 * S, 1);
  mix(257 * S, 1, nr[2], 2, true); s.low(273 * S, 2, 0, 400).low(273 * S, 1, 0.5, 400).fader(289 * S, 2, 0).stop(290 * S, 2).sync(295 * S, 1, false);
  mix(385 * S, 2, nr[3], 42); s.low(386 * S, 2, 0.5).jog(395 * S, 2, -5).fader(417 * S, 1, 0).stop(418 * S, 1).turn(430 * S, 2, KNOB.COLOR, 0.9).turn(440 * S, 2, KNOB.COLOR, 0.5);
  return read(s, 500 * S);
}

test("what an evening says: timing apart for SYNC and by hand, the best mix, phrases, corrections, the way through the keys", () => {
  const r = evening(), strips = stripsOf(r), t = timing(r);
  assert.deepEqual(r.changes.map((m) => [m.kind, m.sync.by]), [["mix", "hand"], ["mix", "SYNC"], ["mix", "hand"]]);
  assert.deepEqual([t.all.hand, t.all.sync, t.hand.n, t.sync.n], [2, 1, 2, 1]); near(t.dots[0].ms, 8, 1.1, "by hand"); near(t.dots[1].ms, 2 - 8 + 8, 7, "with SYNC");
  const top = best(r); assert.equal(top.index, 0, top.why.join()); assert.ok(top.why.includes("phrases aligned") && top.why.some((x) => x.startsWith("bass swapped")), top.why.join());
  assert.deepEqual(phrases(r), { known: 3, all: 3, line: 3, half: 0, other: 0 });
  const c = corrections(r); assert.deepEqual([c.n, c.none, c.jog, c.tempo, c.early], [1, 2, 1, 0, 0]); near(ready(r).middle, 40 * S, 300, "loaded before");
  const road = keyRoad(r, strips); assert.deepEqual(road.list.map((x) => x.key), [1, 2, 3, 9]); assert.deepEqual([road.known, road.fit], [3, 2]);
  const did = hands(r, strips); assert.equal(did.songs.length, 4); assert.equal(did.loops, 0);
});

test("over many sessions: the songs played most, how the mixes were matched, and songs whose beats always lie apart", () => {
  const all = [evening(1), evening(2), evening(3)], played = mostPlayed(all);
  assert.deepEqual(played.map((x) => [x.name, x.sessions, x.times]), [["Song 1", 3, 3], ["Song 2", 3, 3], ["Song 3", 3, 3], ["Song 9", 3, 3]].sort((a, b) => played.findIndex((x) => x.name === a[0]) - played.findIndex((x) => x.name === b[0])));
  assert.ok(played.every((x) => x.share > 0.2 && x.share <= 1)); const by = matched(all); assert.deepEqual([by.hand.mixes, by.sync.mixes], [6, 3]);
  const hard = hardSongs(all); assert.deepEqual(hard.songs.map((x) => x.name).sort(), ["Song 3", "Song 9"], "both songs of the mix that is 40 ms apart"); assert.ok(hard.songs.every((x) => x.n === 3 && x.middle > 30));
});

test("the made-up evenings: every strip has a place, a share and a story without holes", () => {
  for (const d of demoSessions().slice(-2)) {
    const r = analyse(readSession(d.bytes)), strips = stripsOf(r); assert.ok(strips.length > 8);
    for (const x of strips) { assert.ok(x.share >= 0 && x.share <= 1.001, `${x.share}`); for (const y of [...x.heard, ...x.silent, ...x.sync]) assert.ok(y.from >= 0 && y.to <= x.lengthMs + 1 && y.to > y.from); assert.ok(!/undefined|NaN|null/.test(storyOf(x, r.line.songs.get(x.song)).join())); }
  }
});
