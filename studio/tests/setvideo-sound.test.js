/* Set video: recordings read in pieces, the bands, the beat, and a session laid over a recording. All sound is made up here. */
import assert from "node:assert/strict";
import test from "node:test";
import { bySound, findBeginning } from "../js/setvideo/align.js";
import { Bands, PER_SECOND, overview } from "../js/setvideo/bands.js";
import { findBeat } from "../js/setvideo/beat.js";
import { Mp3Frames, factsIn, frameAt, tagBytes } from "../js/setvideo/mp3.js";
import { deckLines, fromSession, isSession } from "../js/setvideo/session.js";
import { openSound } from "../js/setvideo/sound.js";
import { readHead, toPlanes } from "../js/setvideo/wav.js";
import { demoSessions } from "../js/telemetry/demo.js";
import { MadeUpSession, random } from "../js/telemetry/made-up.js";
import { KIND } from "../js/telemetry/session-file.js";
import { at, phraseAt, placeAt } from "../js/telemetry/timeline.js";

/* ---- files ---- */
const text = (s) => [...s].map((c) => c.charCodeAt(0)), le = (n, v) => Array.from({ length: n }, (_, i) => Math.floor(v / 2 ** (8 * i)) & 255);
function wav({ bits = 16, channels = 2, rate = 44100, code = 1, frames, sample, junk = 0, says = null, kind = "RIFF" }) {
  const step = bits / 8, size = frames * channels * step, head = [...text(kind), ...le(4, 0xffffffff), ...text("WAVE")];
  if (kind === "RF64") head.push(...text("ds64"), ...le(4, 28), ...le(8, 0), ...le(8, size), ...le(8, frames), ...le(4, 0));
  if (junk) head.push(...text("LIST"), ...le(4, junk), ...new Array(junk + (junk & 1)).fill(1));
  head.push(...text("fmt "), ...le(4, 16), ...le(2, code), ...le(2, channels), ...le(4, rate), ...le(4, rate * channels * step), ...le(2, channels * step), ...le(2, bits), ...text("data"), ...le(4, says ?? size));
  const b = new Uint8Array(head.length + size), v = new DataView(b.buffer); b.set(head);
  for (let i = 0, p = head.length; i < frames; i++) for (let c = 0; c < channels; c++, p += step) { const x = sample(i, c); if (code === 3) v.setFloat32(p, x, true); else if (bits === 16) v.setInt16(p, Math.round(x * 32767), true); else { const n = Math.round(x * (2 ** (bits - 1) - 1)); for (let k = 0; k < step; k++) b[p + k] = (n >> (8 * k)) & 255; } }
  return b;
}
const reader = (b) => (from, to) => b.subarray(from, to), saw = (i, c) => ((i % 100) / 100 - 0.5) * (c ? -1 : 1);

test("WAV in every depth, cut off, over 4 GB, with other parts in front", async () => {
  for (const more of [{}, { bits: 24 }, { bits: 32 }, { bits: 32, code: 3 }, { channels: 1 }, { junk: 101 }, { says: 0 }, { says: 9e8 }, { kind: "RF64", says: 0xffffffff }]) {
    const b = wav({ frames: 1000, sample: saw, ...more }), head = await readHead(reader(b), b.length), [l, r] = toPlanes(b.subarray(head.from), head);
    assert.deepEqual([head.rate, head.frames, l.length], [44100, 1000, 1000], JSON.stringify(more));
    for (const i of [0, 7, 999]) { assert.ok(Math.abs(l[i] - saw(i, 0)) < 1e-3); assert.ok(Math.abs(r[i] - saw(i, more.channels === 1 ? 0 : 1)) < 1e-3); }
  }
  assert.equal(await readHead(reader(new Uint8Array(100)), 100), null);
  const packed = wav({ frames: 10, sample: saw, code: 2 }); await assert.rejects(readHead(reader(packed), packed.length), /compressed/);
  const empty = wav({ frames: 0, sample: saw }); await assert.rejects(readHead(reader(empty), empty.length), /no sound|cannot be read/);
});

test("a WAV gives its sound in pieces, from any place", async () => {
  const frames = 700000, sound = await openSound(new Blob([wav({ frames, sample: saw })])); let n = 0, pieces = 0;
  for await (const { at: from, planes } of sound.pieces()) { assert.equal(from, n); n += planes[0].length; pieces++; }
  assert.equal(n, frames); assert.ok(pieces > 2);
  const { value } = await sound.pieces(123456).next(); assert.equal(value.at, 123456); assert.ok(Math.abs(value.planes[0][0] - saw(123456, 0)) < 1e-3);
  await assert.rejects(openSound(new Blob([new Uint8Array(5000)])), /WAV, AIFF and MP3/);
});

/* frames without sound: 128 kbit, 44.1 kHz, 417 or 418 bytes */
const frame = (pad = 0, fill = 0) => { const b = new Uint8Array(417 + pad).fill(fill); b.set([0xff, 0xfb, 0x90 | (pad << 1), 0]); return b; };
const glue = (...parts) => Uint8Array.from(parts.flatMap((p) => [...p]));
test("MP3: frames in pieces of any size, tags, facts, damage", () => {
  assert.deepEqual(frameAt(frame(1), 0), { bytes: 418, samples: 1152, rate: 44100, channels: 2, kbits: 128 });
  assert.equal(frameAt(Uint8Array.of(0xff, 0xf3, 0x80, 0xc0), 0).samples, 576); assert.equal(frameAt(Uint8Array.of(0xff, 0xff, 0x90, 0), 0), null, "layer 1 is no MP3");
  const facts = frame(); facts.set([...text("Xing"), 0, 0, 0, 1, 0, 0, 0, 40], 36); assert.equal(factsIn(facts, 0, frameAt(facts, 0)), 40);
  const tag = Uint8Array.of(...text("ID3"), 4, 0, 0, 0, 0, 1, 5, ...new Array(133).fill(0xff)); assert.equal(tagBytes(tag), 143);
  const file = glue(facts, ...Array.from({ length: 40 }, (_, i) => frame(i % 3 === 0 ? 1 : 0, i)));
  for (const size of [1, 7, 416, 1000, 1e6]) {
    const cutter = new Mp3Frames(), out = [];
    for (let p = 0; p < file.length; p += size) out.push(...cutter.push(file.subarray(p, p + size), p + size >= file.length));
    assert.equal(out.length, 40, `pieces of ${size}`); assert.equal(cutter.total, 40); assert.equal(out[39].data[100], 39); assert.equal(out[1].at, 417 + 418);
  }
  const broken = glue(frame(0, 1), frame(0, 2), new Uint8Array(333).fill(0xff), frame(0, 3), frame(0, 4), frame(0, 5).subarray(0, 200)), left = new Mp3Frames().push(broken, true);
  assert.deepEqual(left.map((f) => f.data[50]), [1, 2, 3, 4], "it goes on after damage, and half a frame at the end is none");
});

/* ---- what is in the sound ---- */
const beatSound = (bpm, first, rate, seconds) => { const l = new Float32Array(rate * seconds); for (let i = 0; i < l.length; i++) { const b = ((i / rate - first) * bpm) / 60; if (b < 0) continue; const s = ((b % 1) * 60) / bpm; l[i] = 0.8 * Math.sin(2 * Math.PI * 55 * s) * Math.exp(-s * 9); } return l; };
test("bands: 150 a second at every rate, in pieces the same; the beat is found", () => {
  for (const rate of [44100, 48000]) {
    const l = beatSound(124, 0.3, rate, 30), whole = new Bands(rate).push([l, l]), some = new Bands(rate), out = [];
    for (let p = 0; p < l.length; p += 77777) out.push(...some.push([l.subarray(p, p + 77777), l.subarray(p, p + 77777)]));
    assert.equal(whole.length, 30 * PER_SECOND * 3); assert.deepEqual(out, [...whole]);
    for (const known of [0, 124]) { const beat = findBeat(whole, 0, 30 * PER_SECOND, known); assert.ok(beat.sure && Math.abs(beat.bpm - 124) < 0.15, `${known}: ${beat.bpm}`); assert.ok(Math.abs(beat.first - 0.3) < 0.03, `${beat.first}`); }
  }
  assert.equal(findBeat(new Uint8Array(3 * 9000), 0, 9000), null, "silence has no beat");
  const { all } = overview(Uint8Array.from({ length: 900 }, (_, i) => (i < 450 ? 100 : 50)), 10); assert.equal(all[0], 1); assert.ok(Math.abs(all[9] - 0.5) < 0.01);
});

/* ---- a session and a recording ---- */
/** Bands of a recording of this session from `from` s, `seconds` long: every song has its own loudness, and phrases as songs have them, not as align.js thinks. */
function recorded(line, from, seconds, seed = 5) {
  const rnd = random(seed), own = new Map([...line.songs.keys()].map((n) => [n, { low: 0.6 + 0.4 * rnd(), all: 0.6 + 0.4 * rnd(), kinds: Array.from({ length: 8 }, (_, k) => [0.7, 0.6, 0.6, 0.3, 0.7, 0.4, 0.9, 0.7][k] + 0.3 * (rnd() - 0.5)) }]));
  const n = seconds * PER_SECOND, out = new Uint8Array(3 * n); let low = 0, all = 0;
  for (let e = 0; e < n; e++) {
    if (e % 15 === 0) {
      const t = (from + e / PER_SECOND) * 1000; low = all = 0;
      for (const d of [1, 2]) { const k = line.decks[d], load = k.loads.findLast((l) => l.from <= t && (l.to === null || l.to > t)); if (!load || t < 0) continue; const o = own.get(load.song), kind = o.kinds[phraseAt(line.songs.get(load.song), placeAt(k, load, t))]; low += at(k.bass, t) * o.low * kind; all += at(k.level, t) * o.all * (0.5 + kind / 2); }
    }
    const kick = Math.exp(-((e % 72) / 72) * 4);
    out[3 * e] = Math.min(127, 110 * low * kick + 6 * rnd()); out[3 * e + 1] = Math.min(127, 70 * all * (0.7 + 0.6 * rnd())); out[3 * e + 2] = Math.min(127, 60 * all * rnd());
  }
  return out;
}

test("a session: songs, mixes and decks; where the recording begins is found by the sound alone", () => {
  const [{ bytes }, other] = demoSessions();
  assert.ok(isSession(bytes)); assert.equal(isSession(new Uint8Array(3)), false);
  const set = fromSession(bytes);
  assert.ok(set.songs.length > 8 && set.mixes.length > 5); assert.deepEqual(set.songs.map((s) => s.t), set.songs.map((s) => s.t).toSorted((a, b) => a - b));
  for (const s of set.songs) assert.ok(s.over >= s.t && s.title && s.artist && s.bpm > 60);
  const lines = structuredClone(deckLines(set.line)); assert.equal(lines.decks.length, 2); assert.ok(lines.songs.get(set.songs[0].song).title);
  for (const [from, seconds, seed] of [[37.4, 2400, 5], [-12.3, 1800, 6], [900.8, 1500, 7]]) {
    const found = findBeginning(set, recorded(set.line, from, seconds, seed), seconds, "x.wav");
    assert.ok(found.how === "sound" && Math.abs(found.from - from) < 1, `${from}: ${JSON.stringify(found)}`); assert.ok(found.sure, JSON.stringify(found));
  }
  const strange = findBeginning(fromSession(other.bytes), recorded(set.line, 100, 1500), 1500);
  assert.equal(strange.sure, false, `another evening is not taken for this one: ${JSON.stringify(strange)}`);
});

test("REC pressed for as long as the recording is, and the log, come first", () => {
  const press = (p) => { p.put(KIND.KEY, 0, 0x0401); }, s = new MadeUpSession(), a = s.song({ title: "One", artist: "A", bpm: 120, key: 8 }), b = s.song({ title: "Two", artist: "B", bpm: 120, key: 9 });
  s.load(500, 1, a).fader(500, 1, 1).play(20000, 1, 0).load(100000, 2, b).play(150000, 2, 0).fader(150000, 2, 1, 8000).low(165000, 1, 0).fader(180000, 1, 0, 4000).add(5000, press).add(12000, press).add(15000, press).add(255000, press).run(300000);
  const bytes = s.bytes(), set = fromSession(bytes), bands = recorded(set.line, 15.4, 240);
  assert.deepEqual(set.presses.map(Math.round), [5, 12, 15, 255]); assert.equal(set.songs.length, 2);
  const found = findBeginning(set, bands, 239.6); assert.equal(found.how, "rec"); assert.ok(Math.abs(found.from - 15) < 1.2, `${found.from}`);
  const lines = [[0, "TELEMETRY records, 3213 KB set aside"], [15300, "SETLIST recording REC007.WAV"], [255200, "SETLIST end of REC007.WAV: 2 tracks"], [300100, `TELEMETRY saved as session-1.rrt, ${s.records.length} records, 1 KB`]].map(([t, x]) => `${t + 4000} tid=1 ${x}`).join("\n");
  const told = fromSession(bytes, lines); assert.deepEqual(told.recordings, [{ from: 15.3, to: 255.2, file: "REC007.WAV" }]);
  assert.equal(findBeginning({ ...told, presses: [] }, bands, 239.9, "rec007.wav").how, "log");
  assert.ok(bySound(set.line, bands).score > 0.25);
});
