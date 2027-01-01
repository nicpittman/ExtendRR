/* Sounds for the stick: what the browser helper writes is what the player's own reader takes (mods/lizard/lizard_wav.h).
 * All sounds here are tones made in the test. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { MOST_SECONDS, NAME_BYTES, PADS, RATE, padPlace, soundFile, soundKind, soundName, storedZip, wavFile, wavProblem } from "../js/stick-sounds.js";
import { extractEntry, readEntries } from "../js/zip.js";

const tone = (seconds, level = .5, hz = 440) => Float32Array.from({ length: Math.round(seconds * RATE) }, (_, i) => level * Math.sin(2 * Math.PI * hz * i / RATE));
const view = (bytes) => new DataView(bytes.buffer);

test("a tone becomes a WAV the player plays without its decoder: 44.1 kHz, 16 bit, 10 seconds at most", () => {
  const short = wavFile([tone(1), tone(1)]);
  assert.equal(wavProblem(short), ""); assert.equal(soundKind(short), "WAV");
  assert.equal(short.length, 44 + RATE * 4);
  const long = wavFile([tone(14)]);
  assert.equal(wavProblem(long), ""); assert.equal(long.length, 44 + MOST_SECONDS * RATE * 2);
  assert.equal(Math.abs(view(long).getInt16(long.length - 2, true)) < 200, true, "a cut end fades out, no click");
  // From a later place on; what is there is what was asked for.
  const steps = Float32Array.from({ length: 12 * RATE }, (_, i) => Math.floor(i / RATE) / 20);
  assert.equal(view(wavFile([steps], { from: 5 })).getInt16(44, true), Math.round(5 / 20 * 32767));
  assert.throws(() => wavFile([tone(1)], { from: 1 }), /no sound at this position/);
  // Louder than full scale: all of it quieter, nothing cut off.
  const loud = wavFile([tone(1, 2)]), peak = Math.max(...Array.from({ length: 2000 }, (_, i) => view(loud).getInt16(44 + i * 2, true)));
  assert.ok(peak <= 32767 && peak > 32000);
  assert.match(wavProblem(new Uint8Array(100)), /not a WAV file/);
});

test("names: the pad's number in front, nothing a stick refuses, as many letters as the player shows", () => {
  assert.equal(soundFile(0, "03 - air_horn.WAV"), "SAMPLES/1 air horn.wav");
  assert.equal(soundFile(7, 'a/b:c*"d".mp3'), "SAMPLES/8 a b c d.wav");
  assert.equal(soundName("808.wav"), "808", "a name that is only a number stays");
  assert.equal(soundName(".wav"), "sound");
  const long = soundName("ééééééééééééééééééé.wav");
  assert.ok(new TextEncoder().encode(long).length <= NAME_BYTES && !long.includes("\ufffd"));
  assert.deepEqual([0, 3, 4, 7].map(padPlace), ["Deck 1, pad 1", "Deck 1, pad 4", "Deck 2, pad 1", "Deck 2, pad 4"]);
});

test("the kind of a file is what is in it, not its name", () => {
  const bytes = (...parts) => Uint8Array.from(parts.flatMap((part) => (typeof part === "string" ? [...part].map((c) => c.charCodeAt(0)) : part)).concat(Array(12).fill(0)));
  assert.deepEqual([bytes("fLaC"), bytes("ID3"), bytes([0xff, 0xfb]), bytes("FORM", [0, 0, 0, 0], "AIFF"), bytes([0, 0, 0, 32], "ftyp"), bytes("just some text")].map(soundKind), ["FLAC", "MP3", "MP3", "AIFF", "M4A", ""]);
});

test("the ZIP has the folder, each sound as it is, and no date of this computer", async () => {
  const files = Array.from({ length: PADS }, (_, pad) => ({ path: soundFile(pad, `tone ${pad}`), bytes: wavFile([tone(.2, .3, 200 + pad * 50)]) }));
  const zip = readEntries(storedZip(files));
  assert.deepEqual(zip.entries.map((entry) => entry.name), files.map(({ path }) => path));
  for (const [i, entry] of zip.entries.entries()) assert.deepEqual(await extractEntry(zip, entry), files[i].bytes);
});

test("the numbers are those of the player's source", { skip: !fs.existsSync(new URL("../../source/src/mods/samples/smp_int.h", import.meta.url)) && "this checkout has no sample pad" }, () => {
  const read = (path) => fs.readFileSync(new URL(`../../source/src/mods/${path}`, import.meta.url), "utf8");
  assert.equal(Number(/#define SMP_PADS\s+(\d+)/.exec(read("samples/smp_voice.h"))[1]), PADS);
  assert.equal(Number(/#define SMP_NAME\s+(\d+)/.exec(read("samples/smp_int.h"))[1]) - 1, NAME_BYTES);
  assert.equal(Number(/#define LIZ_MOST\s+\((\d+) \* LIZ_RATE\)/.exec(read("lizard/lizard_wav.h"))[1]), MOST_SECONDS);
});
