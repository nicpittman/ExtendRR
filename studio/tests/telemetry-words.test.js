/* Telemetry: the sentences and short texts of the page, and the made-up evenings it can show.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { readSession } from "../js/telemetry/session-file.js";
import { analyse } from "../js/telemetry/mixes.js";
import { demoSessions } from "../js/telemetry/demo.js";
import { MEASURES, keySteps, lengths, overTime, pairs, places } from "../js/telemetry/numbers.js";
import { clock, countText, facts, keyText, keysText, lasted, lengthText, longDate, monthsText, place, placesText, plural, row, short, shortDate, signed, trendText } from "../js/telemetry/words.js";

test("times, numbers and dates", () => {
  assert.deepEqual([place(279000), place(-5), clock(6240000), clock(2570000, true), clock(59999)], ["4:39", "0:00", "1:44", "0:42:50", "0:00"]);
  assert.deepEqual([signed(0.04, 1), signed(-0.04, 1), signed(0.8, 1), signed(-3.6)], ["0.0", "0.0", "+0.8", "-4"], "never -0");
  assert.deepEqual([plural(1, "beat"), plural(2, "mix", "mixes"), plural(1200, "beat")], ["1 beat", "2 mixes", "1,200 beats"]);
  assert.deepEqual([lasted(35000), lasted(89000), lasted(2400000), lasted(4200000), lasted(3600000)], ["35 seconds", "89 seconds", "40 minutes", "1 hour 10 minutes", "1 hour"]);
  assert.deepEqual([longDate("2026-12-12"), shortDate("2026-12-12"), longDate(""), shortDate("2026-19-12")], ["12 December", "12 Dec", "no date", ""]);
  assert.deepEqual([monthsText(["2026-12-01", "", "2026-10-02"]), monthsText(["2026-10-02", "2026-10-30"]), monthsText(["2025-10-02", "2026-10-30"]), monthsText([""])], ["October to December", "October", "October 2025 to October 2026", "no dates"]);
});

const songs = new Map([[1, { title: "Song 09", key: 8, bpm: 125 }], [2, { title: "", file: "b.wav", key: 9, bpm: 126 }]]);
const mix = (o = {}) => ({ kind: "mix", at: 0, end: 61000, ms: 61000, beats: 128.2, from: { song: 1, from: 279000, to: 340000, phraseFrom: 7, phraseTo: 7 }, to: { song: 2, from: 5000, to: 66000, phraseFrom: 1, phraseTo: 6 },
  bass: { swapped: true, beat: 64, took: 2.7, togetherBeats: 0, silentBeats: 0 }, tempo: { before: 125, after: 126, percent: 0.8 }, heard: { before: 125, after: 125, percent: 0 }, key: { steps: 1, relative: false, up: true },
  apart: { typical: 12.4, most: 24 }, corrections: [{ by: ["jog"] }, { by: ["jog"] }], sync: { by: "hand", share: 0, decks: [], off: null, before: null }, off: 0, ...o });
const said = (m) => facts(m, songs).map((f) => [f.song, f.name, f.value, f.note].filter(Boolean).join(" | "));

test("the list beside a mix, as in the approved picture", () => {
  assert.deepEqual(said(mix()), ["Length | 128 beats | 61 seconds", "Song 09 | left | 4:39 to 5:40 | in its outro", "b.wav | came in | 0:05 to 1:06 | intro into the chorus", "Bass swap | beat 64 | took 3 beats",
    "Tempo | +0.8 % | 125.0 to 126.0", "Key | 8A to 9A | one step up", "Beats apart | 12 ms | 24 ms at most", "Corrected | 2 times | by jog", "Matched | by hand | SYNC was never on", "Phrases | aligned"]);
  assert.deepEqual(row(mix()), { length: "128 beats", bass: "3 beats", tempo: "+0.8 %", key: "1 step", apart: "12 ms", by: "by hand" });
});

test("what is not known is said, never shown as a number", () => {
  const bare = said(mix({ beats: null, bass: null, tempo: null, key: null, apart: { typical: null }, corrections: [], from: { song: 1, from: null, to: null }, to: { song: 2, from: 0, to: 1, phraseFrom: 0, phraseTo: 0 }, unfinished: true, off: null }));
  assert.deepEqual(bare, ["Length | 61 seconds | no beat grid, not finished when the session was saved", "Song 09 | left | not known", "b.wav | came in | 0:00 to 0:00", "Bass swap | not known", "Tempo | not known | a song without a beat grid", "Key | not known | a song without a key",
    "Beats apart | not known | not enough data: no beat grid, a loop or SLIP", "Corrected | never", "Matched | by hand | SYNC was never on"]);
  assert.deepEqual(row(mix({ beats: null, bass: null, tempo: null, key: null, apart: { typical: null } })), { length: "61 seconds", bass: "", tempo: "", key: "", apart: "", by: "by hand" });
  const loose = mix({ apart: { typical: null, most: null, loose: 11.52 } }); assert.ok(said(loose).includes("Beats apart | not matched | the tempos were 11.5 % apart, so the beats drifted apart")); assert.equal(row(loose).apart, "not matched");
});

test("cuts, basses together, SYNC, tempos and keys", () => {
  const cut = mix({ kind: "cut", ms: 0, beats: null, bass: null, apart: null, corrections: [], silentMs: 1500 });
  assert.deepEqual(said(cut).slice(0, 2), ["Length | cut | 1.5 seconds of silence", "Song 09 | left | at 4:39 | in its outro"]); assert.equal(said(cut).length, 5, "no timing and no bass swap of a cut");
  assert.deepEqual(row(cut), { length: "cut", bass: "", tempo: "+0.8 %", key: "1 step", apart: "", by: "" });
  assert.equal(row({ ...cut, kind: "next" }).length, "one after another");
  assert.ok(said(mix({ bass: { swapped: false, togetherBeats: 60.2 } })).includes("Bass swap | none | both basses for 60 beats"));
  const sync = (o) => said(mix({ sync: { by: "SYNC", share: 1, decks: [2], off: null, before: null, ...o } })).find((x) => x.startsWith("Matched"));
  assert.deepEqual([sync({}), sync({ share: 0.5, off: 30500 }), sync({ share: 0, before: 4000 }), sync({ share: 0, before: 300, decks: [1, 2] })], ["Matched | with SYNC | deck 2, all the way", "Matched | with SYNC | deck 2, for 50 % of it, off at beat 64", "Matched | with SYNC | deck 2, off 4 seconds before the mix", "Matched | with SYNC | deck 1 and 2, off just before the mix"]);
  assert.deepEqual([said(mix({ off: 16 })).at(-1), said(mix({ off: 5 })).at(-1)], ["Phrases | 16 beats | off: half a phrase", "Phrases | 5 beats | off"]);
  assert.ok(said(mix({ heard: { before: 127.5, after: 127.5, percent: 0 } })).includes("Tempo | +0.8 % | 125.0 to 126.0, both at 127.5")); assert.ok(said(mix({ heard: { before: 125, after: 126, percent: 0.8 } })).includes("Tempo | +0.8 % | 125.0 to 126.0")); assert.ok(said(mix({ heard: { before: 125, after: 128, percent: 2.4 } })).includes("Tempo | +0.8 % | 125.0 to 126.0, heard 125.0 to 128.0"));
  assert.deepEqual([short("A song", 6), short("A long song", 7)], ["A song", "A long…"]);
  assert.deepEqual([keyText(null), keyText({ steps: 0 }), keyText({ steps: 1, relative: true }), keyText({ steps: 2 }), keyText({ steps: 5 })], ["", "same", "relative", "2 steps", "far"]);
});

test("sentences over many sessions say what they rest on and what is missing", () => {
  assert.equal(lengthText({ n: 4, missing: 0, cuts: 0, cutOff: 0 }), "4 mixes: too few for a median.");
  assert.equal(lengthText({ n: 20, missing: 3, cuts: 1, cutOff: 1, middle: 63.4, low: 50, high: 70 }), "20 mixes. Median 63 beats, half of them between 50 and 70. 1 cut, 1 mix not completely recorded, 2 mixes without a beat grid left out.");
  assert.equal(placesText({ n: 1, missing: 1 }), "1 mix. The old song of the other one has no phrases."); assert.equal(keysText({ n: 3, missing: 0 }), "3 mixes.");
  assert.equal(countText({ changes: [{ kind: "mix" }, { kind: "mix" }], visits: 1, doubles: 0 }), "2 transitions: 2 mixes. Not counted: 1 time a song was audible for a short time while the other song continued.");
  assert.equal(countText({ changes: [{ kind: "mix" }, { kind: "cut" }, { kind: "next" }, { kind: "next", during: "Deck test" }] }), "4 transitions: 1 mix, 1 cut and 2 without overlap. Only a mix has a length, a bass swap and a timing. Not counted: 1 transition during a test or practice.");
  assert.match(trendText("apart", { trend: null, enough: 3 }).change, /^Too few sessions to show a trend: 3 with at least 5 such mixes, 6 are needed\.$/);
  assert.match(trendText("apart", { trend: { low: -4.2, high: 5.1, clear: false } }).change, /^No clear change from first to last session: somewhere between -4 and \+5 ms\.$/);
  assert.match(trendText("length", { trend: { low: 4, high: 12, clear: true } }).change, /^Clear change from first to last session: somewhere between \+4 and \+12 beats\.$/);
});

test("the made-up evenings are read like real files, and give every drawing something to show", () => {
  const all = demoSessions().map((x) => ({ ...analyse(readSession(x.bytes)), date: x.date })); assert.equal(all.length, 12); assert.equal(new Set(all.map((r) => r.id)).size, 12);
  for (const r of all) { assert.deepEqual(r.session.damage, []); assert.ok(r.changes.length > 8); for (const m of r.changes) for (const f of facts(m, r.line.songs)) assert.ok(!/NaN|undefined|null|Infinity/.test(`${f.name}${f.value}${f.note}${f.song ?? ""}`), JSON.stringify(f)); }
  assert.ok(lengths(all).n > 100 && places(all).rows.length > 3 && pairs(all).length > 0 && keySteps(all).rows.every((r) => r.n > 0));
  for (const m of Object.keys(MEASURES)) assert.ok(overTime(all, m).trend, m);
});
