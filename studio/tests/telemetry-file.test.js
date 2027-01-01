/* Telemetry: reading session files. fixtures/telemetry-recorder.rrt was written by the recorder itself, on a made-up player
 * (source/tests/host_telemetry_test.c with TELE_KEEP=<file>). Its mix: both faders up from 1:00 to 1:40, 120 BPM.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { KIND, crc32, deckOf, keyName, kindOf, readSession, valueOf } from "../js/telemetry/session-file.js";
import { MadeUpSession } from "../js/telemetry/made-up.js";
import { analyse } from "../js/telemetry/mixes.js";

const file = new Uint8Array(fs.readFileSync(new URL("./fixtures/telemetry-recorder.rrt", import.meta.url)));
const records = (s) => Array.from({ length: s.n }, (_, i) => `${s.ms[i]} ${s.v[i]}`);

test("a file from the recorder itself: every part, the songs, and its one mix", () => {
  const s = readSession(file);
  assert.deepEqual(s.damage, []); assert.ok(s.complete && !s.endedFull); assert.match(s.versions, /firmware 1\.08$/); assert.equal(s.songs.size, 2);
  const song = s.songs.get(1);
  assert.deepEqual([song.title, song.artist, song.file, keyName(song.key), song.bpm, song.phrases.length, song.phrases[1]], ["Söng 1", "Nobody", "1.mp3", "2A", 120, 6, { ms: 32000, kind: 2 }]);
  assert.ok(records(s).length > 100 && s.ms.every((t, i) => !i || t >= s.ms[i - 1]), "in order of time");
  assert.equal([...s.v].filter((v) => kindOf(v) === KIND.LOAD && deckOf(v) === 2 && valueOf(v) === 2).length, 1);
  const r = analyse(s), m = r.changes[0];
  assert.equal(r.changes.length, 1); assert.equal(m.kind, "mix"); assert.ok(Math.abs(m.beats - 80) < 0.5, `${m.beats} beats`); assert.ok(Math.abs(m.at - 60100) < 150, `at ${m.at}`);
});

test("damaged in 5,000 ways: it says so and never tells a record that was not there", () => {
  const good = new Set(records(readSession(file)));
  let whole = 0, refused = 0;
  const look = (bytes, what) => {
    let s;
    try { s = readSession(bytes); } catch (error) { assert.match(error.message, /^This (is not|session has version)/, what); refused++; return; }
    assert.ok(records(s).every((r) => good.has(r)), `${what}: a record that was not there`);
    if (!s.damage.length) whole++;
  };
  for (let i = 0; i < file.length; i++) {
    look(file.slice(0, i), `cut after ${i} bytes`);
    for (const bit of [1, 128, 255]) { const b = file.slice(); b[i] ^= bit; look(b, `byte ${i} changed`); }
    const less = new Uint8Array(file.length - 1); less.set(file.subarray(0, i)); less.set(file.subarray(i + 1), i); look(less, `byte ${i} missing`);
  }
  assert.equal(whole, 0, "no damage goes unnoticed"); assert.ok(refused > 0);
});

test("other files, an empty one, a later version: a sentence that helps", () => {
  assert.throws(() => readSession(new Uint8Array(0)), /not a DJ Telemetry session/);
  assert.throws(() => readSession(new TextEncoder().encode("SAVELOG to somewhere\n".repeat(50))), /not a DJ Telemetry session/);
  const later = file.slice(), v = new DataView(later.buffer), n = v.getUint32(4, true); v.setUint16(8, 2, true); v.setUint32(8 + n, crc32(later.subarray(0, 8 + n)), true);
  assert.throws(() => readSession(later), /version 2 .* reads version 1/);
  assert.throws(() => readSession(new Uint8Array((8 << 20) + 1)), /too large/);
});

test("the made-up player writes the same kind of file: read again, record by record", () => {
  const s = new MadeUpSession({ id: 0xfedcba98 }), a = s.song({ title: "Ünï 雪", artist: "Nobody", bpm: 174.02, key: 24, phrases: [[0, 1], [64, 6]] });
  s.load(0, 1, a).play(1000, 1).fader(1000, 1, 1, 4000).run(20 * 60000);
  const r = readSession(s.bytes());
  assert.deepEqual(r.damage, []); assert.equal(r.id, 0xfedcba98); assert.equal(r.n, s.records.length); assert.deepEqual(records(r), s.records.map(([t, v]) => `${t} ${v}`));
  assert.deepEqual([r.songs.get(1).title, r.songs.get(1).bpm, keyName(r.songs.get(1).key)], ["Ünï 雪", 174.02, "12B"]);
  assert.equal(crc32(new TextEncoder().encode("123456789")), 0xcbf43926);
});
