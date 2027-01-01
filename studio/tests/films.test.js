/* Long films in the clip page's code (js/clip-film.js, wasm/clip/movie_web.c): pieces in, a film out, read back as the player does; what
 * is refused; sizes that are said before the work. source/tests/host_movie_test.c tests the reader by itself.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { HEIGHT, QUALITIES, RATE, SOUND_RATE, WIDTH, createClips } from "../js/clip-core.js";
import { COMMAND, FOUR_GB, PAGE_MOST, filmMost, filmSize, longText, sizeText } from "../js/clip-film.js";

const at = (name) => new URL(name, import.meta.url), read = (name) => fs.readFileSync(at(name), "utf8");
const bundled = new WebAssembly.Module(fs.readFileSync(at("../wasm/clip.wasm")));
const drawn = (n) => { const p = new Uint8ClampedArray(WIDTH * HEIGHT * 4); for (let i = 0; i < p.length; i += 4) { const x = (i / 4) % WIDTH; p[i] = x / 2; p[i + 1] = (x + n * 5) % 200; p[i + 2] = 60; p[i + 3] = 255; } return p; };
/** A film of so many pictures, with a tone as its sound that ends `early` frames before them. */
async function made(pictures, channels = 2, early = 0) {
  const clips = await createClips(bundled), frames = pictures * SOUND_RATE / RATE - early, pieces = [];
  const sound = Int16Array.from({ length: Math.max(0, frames) * 2 }, (_, i) => 9000 * Math.sin(2 * Math.PI * 330 * (i >> 1) / SOUND_RATE)); let from = 0;
  const take = (n) => { const got = sound.subarray(from, from + n * 2); from += n * 2; return got; };
  clips.filmBegin({ target: 6000, rate: RATE, channels });
  for (let n = 0; n < pictures; n += 1) if (clips.filmPicture(drawn(n)).full) pieces.push(clips.filmPiece(take));
  const rest = clips.filmPiece(take); if (rest) pieces.push(rest);
  const { head, list, quality } = clips.filmEnd("Räv & Bär 2");
  return { clips, pieces, quality, blob: new Blob([head, ...pieces, list]) };
}

test("a film is made in pieces and read back whole", async () => {
  const { clips, pieces, quality, blob } = await made(100), seen = [];
  const facts = await clips.filmOpen(blob, (done) => seen.push(done));
  assert.deepEqual(facts, { name: "R v B r 2", pictures: 100, rate: RATE, channels: 2, seconds: 5, pieces: 3, size: blob.size });
  assert.equal(pieces.length, 3); assert.deepEqual(seen.map((v) => Math.round(v * 3)), [1, 2, 3]); assert.ok(quality > 28, `${quality.toFixed(1)} dB`);
  for (const piece of pieces) assert.ok(clips.open(piece).pictures <= 40, "each piece is a clip by itself");
  clips.open(pieces[1]);
  const heard = clips.sound(), first = 2 * SOUND_RATE; let worst = 0;
  for (let i = 0; i < heard.length; i += 1) worst = Math.max(worst, Math.abs(heard[i] - 9000 * Math.sin(2 * Math.PI * 330 * (first + (i >> 1)) / SOUND_RATE)));
  assert.equal(heard.length, 2 * SOUND_RATE * 2); assert.ok(worst < 700, `the second piece begins without a step: at most ${worst.toFixed(0)} of 32767 off`);
});

test("sound that ends too early, and none at all", async () => {
  const short = await made(50, 2, 60000); assert.equal((await short.clips.filmOpen(short.blob)).seconds, 2.5);
  const silent = await made(41, 0); assert.deepEqual([(await silent.clips.filmOpen(silent.blob)).channels, silent.pieces.length], [0, 2]);
  const exact = await made(80); assert.equal((await exact.clips.filmOpen(exact.blob)).pieces, 2, "no empty piece at the end");
});

test("what the player would refuse is refused here", async () => {
  const { clips, blob } = await made(60), whole = new Uint8Array(await blob.arrayBuffer());
  const bad = (change) => { const copy = whole.slice(); change(copy); return clips.filmOpen(new Blob([copy])); };
  await assert.rejects(clips.filmOpen(blob.slice(0, blob.size - 1)), Error); await assert.rejects(clips.filmOpen(new Blob(["hello"])), Error); await assert.rejects(clips.filmOpen(new Blob([])), Error);
  for (const place of [3, 18, 70, 200, 40000, whole.length - 6]) await assert.rejects(bad((copy) => { copy[place] ^= 1; }), Error, `byte ${place}`);
  assert.equal((await clips.filmOpen(blob)).pictures, 60, "and the good one after them opens");
});

test("sizes and times that are said before the work", async () => {
  const { blob } = await made(100); assert.ok(blob.size <= filmSize(5, RATE, 6000, true) * 1.05, `${blob.size} of ${filmSize(5, RATE, 6000, true)}`);
  for (const [, , bytes] of QUALITIES) { const most = filmMost(RATE, bytes, true); assert.ok(filmSize(most, RATE, bytes, true) < FOUR_GB && filmSize(most * 1.03, RATE, bytes, true) > FOUR_GB); assert.ok(most > PAGE_MOST); }
  assert.deepEqual([sizeText(filmSize(3600, RATE, 8500, true)), sizeText(filmSize(7200, RATE, 8500, true)), sizeText(4)], ["773 MB", "1.55 GB", "1 MB"]);
  assert.deepEqual([7, 60, 600, 5400, 7170].map(longText), ["7 seconds", "1 minute", "10 minutes", "1 h 30 min", "2 h 00 min"]);
  const python = read("../../source/tools/clip/make_movie.py"), header = read("../../source/src/mods/movies/movie_file.h");
  assert.match(python, /pictures \* \(size \+ 8\) \+ \(pictures \/ rate \* 44500 if sound else 0\) \+ 200/, "make_movie.py says the same size");
  assert.match(header, /#define MOVIE_PIECE\s+40 /); assert.match(python, /^PIECE = 40 /m);
  assert.ok(fs.existsSync(at(`../../${COMMAND.split(" ")[1]}`))); assert.match(read("../../source/tools/clip/make_clip.py"), /"--movie" in argv/);
});
