/* The clip page's film code (js/clip-core.js, wasm/clip.wasm): pictures in, a file out, and back; what is refused; names, sizes and
 * loudness. The file is ExtendRR' own (source/src/mods/clip/clip_file.h); source/tests/host_clip_test.c tests the reader by itself.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { HEIGHT, MOST_BYTES, RATE, SOUND_RATE, WIDTH, QUALITIES, createClips, gainFor, longest, framed, place, plainName, suggested, toInt16 } from "../js/clip-core.js";

const at = (name) => new URL(name, import.meta.url);
const bundled = new WebAssembly.Module(fs.readFileSync(at("../wasm/clip.wasm")));
/** Bars that move to the right, on a slope of colour. */
function drawn(n) {
  const p = new Uint8ClampedArray(WIDTH * HEIGHT * 4);
  for (let y = 0; y < HEIGHT; y += 1) for (let x = 0; x < WIDTH; x += 1) {
    const i = 4 * (y * WIDTH + x), bar = ((x + WIDTH * 4 - n * 6) % 100) < 30 && y > 60 && y < 180;
    p[i] = bar ? 230 : x / 4; p[i + 1] = bar ? 200 : y / 3; p[i + 2] = bar ? 40 : 90; p[i + 3] = 255;
  }
  return p;
}
const tone = (seconds, level = .5) => Float32Array.from({ length: Math.round(seconds * SOUND_RATE) }, (_, i) => level * Math.sin(2 * Math.PI * 440 * i / SOUND_RATE));
const near = (a, b) => { let sum = 0; for (let i = 0; i < a.length; i += 1) if (i % 4 !== 3) sum += (a[i] - b[i]) ** 2; return 10 * Math.log10(255 ** 2 / (sum / (a.length * .75))); };

test("a clip is made and read back: the same pictures, its sound, its name", async () => {
  const clips = await createClips(bundled), left = tone(1.5), shown = [];
  clips.begin(8500);
  for (let n = 0; n < 30; n += 1) shown.push(clips.picture(drawn(n)).pixels);
  const { file, quality } = clips.end({ name: "Räv & Bär 2", sound: toInt16(left, left) });
  const facts = clips.open(file.slice());
  assert.deepEqual(facts, { name: "R v B r 2", pictures: 30, rate: RATE, channels: 2, frames: 1.5 * SOUND_RATE });
  for (const n of [0, 1, 29, 12, 13, 3]) assert.deepEqual(clips.show(n), shown[n], `picture ${n}, in any order`);
  assert.equal(clips.show(30), null);
  assert.ok(quality > 30 && near(shown[20], drawn(20)) > 30, `it looks like the picture that went in: ${quality.toFixed(1)} dB`);
  const back = clips.sound(), want = toInt16(left, left);
  let worst = 0; for (let i = 2000; i < back.length; i += 1) worst = Math.max(worst, Math.abs(back[i] - want[i]));
  assert.equal(back.length, want.length); assert.ok(worst < 1200, `the sound comes back: at most ${worst} of 32767 off`);
});

test("what the player would refuse is refused here, in its words", async () => {
  const clips = await createClips(bundled);
  clips.begin(8500); for (let n = 0; n < 5; n += 1) clips.picture(drawn(n));
  const { file } = clips.end({ name: "x" });
  assert.equal(clips.open(file.slice()).channels, 0);
  assert.throws(() => clips.open(file.slice(0, file.length / 2)), /incomplete/);
  const bit = file.slice(); bit[file.length - 50] ^= 16; assert.throws(() => clips.open(bit), /damaged/);
  assert.throws(() => clips.open(new Uint8Array(500)), Error); assert.throws(() => clips.open(new Uint8Array(0)), Error);
  assert.throws(() => clips.open(new Uint8Array(MOST_BYTES + 1)), /24 MB/);
  assert.equal(clips.open(file.slice()).pictures, 5, "and a good one after them opens");
});

test("numbers that stand in two places are the same", async () => {
  const header = fs.readFileSync(at("../../source/src/mods/clip/clip_file.h"), "utf8"), number = (name) => Number(new RegExp(`#define ${name}\\s+(\\d+)`).exec(header)[1]);
  assert.deepEqual([number("CLIP_W"), number("CLIP_H"), number("CLIP_RATE")], [WIDTH, HEIGHT, SOUND_RATE]);
  assert.equal((await createClips(bundled)).most, MOST_BYTES);
  for (const [, label, bytes] of QUALITIES) for (const sound of [true, false]) assert.ok(longest(bytes, sound) * (RATE * bytes + (sound ? 45158 : 0)) < MOST_BYTES, `${label}: the longest clip fits`);
});

test("names, shapes and loudness", () => {
  const [, roll] = fs.readFileSync(at("../../source/src/mods/clip/clip_int.h"), "utf8").match(/#define CLIP_ROLL_MS (\d+)/);
  assert.deepEqual(["rickroll", "Rickroll 2", "my rickroll", ""].map(suggested), [roll / 1000, roll / 1000, 10, 10], "as long as Rickroll plays it");
  assert.deepEqual(["Never.mp4", "  ../a:b\\c ", "", "日本", "x".repeat(40)].map(plainName), ["Never mp4", "a b c", "clip", "clip", "x".repeat(23)]);
  assert.deepEqual([place(1920, 1080, "auto").fill, place(1080, 1920, "auto").fill, place(640, 480, "auto").fill], [true, false, false]);
  const wide = place(1920, 1080, "auto"), tall = place(1080, 1920, "bars");
  assert.deepEqual([[1920, 1080, "auto"], [640, 480, "auto"], [640, 480, "fill"], [2560, 1080, "auto"], [1080, 1920, "bars"], [400, 240, "auto"]].map((v) => framed(...v)), [
    "6 % is cropped at the edges", "The whole picture, with black bars at the sides: to fill the screen, 20 % would be cropped. Choose Shape: Fill the screen for that", "20 % is cropped at the edges",
    "The whole picture, with black bars above and below: to fill the screen, 30 % would be cropped. Choose Shape: Fill the screen for that", "The whole picture, with black bars at the sides", ""], "the page says what Automatic took, and the way to the other");
  assert.ok(wide.h === HEIGHT && wide.x < 0 && wide.lost > .05 && wide.lost < .07); assert.ok(tall.h === HEIGHT && tall.x > 100 && tall.y === 0);
  const db = (gain) => 20 * Math.log10(gain), quiet = tone(2, .05), loud = tone(2, .9), rest = new Float32Array(2 * SOUND_RATE);
  assert.ok(Math.abs(db(gainFor(quiet, quiet)) - 12.7) < 1, "a quiet one is raised"); assert.ok(db(gainFor(loud, loud)) < -11, "a loud one is lowered");
  assert.equal(gainFor(rest, rest), 1); assert.equal(toInt16(loud, loud, 3).reduce((a, b) => Math.max(a, b)), 32767);
});

test("the bundled clip.wasm is the C in this checkout", async (t) => {
  const file = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-clip-")), "clip.wasm");
  try {
    try { execFileSync("sh", [new URL("../wasm/build-clip.sh", import.meta.url).pathname], { env: { ...process.env, STUDIO_CLIP_OUTPUT: file }, stdio: "pipe" }); } catch (error) {
      if (/Studio needs/.test(String(error.stderr))) return t.skip("Clang with wasm32 or wasm-ld is missing"); throw error;
    }
    const make = async (module) => { const clips = await createClips(module); clips.begin(6000); for (let n = 0; n < 12; n += 1) clips.picture(drawn(n)); return Buffer.from(clips.end({ name: "same" }).file); };
    assert.ok((await make(new WebAssembly.Module(fs.readFileSync(file)))).equals(await make(bundled)), "clip.wasm is older than its C: run `sh wasm/build-clip.sh` in studio/ and keep the new wasm/clip.wasm with the change");
  } finally { fs.rmSync(path.dirname(file), { recursive: true, force: true }); }
});

test("Clip or film names no other address", () => {
  for (const name of ["clip-page", "clip-make", "clip-worker", "clip-core", "clip-film"]) assert.doesNotMatch(fs.readFileSync(at(`../js/${name}.js`), "utf8"), /https?:\/\//, name);
});
