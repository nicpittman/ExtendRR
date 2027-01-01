/* Set video: the pictures of VJ View behind the film, and what the page may do: no other address, no old address of the project. */
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import test from "node:test";
import { PER_SECOND } from "../js/setvideo/bands.js";
import { Vj, changes, stretches } from "../js/setvideo/vj.js";
import { isPublicSiteFile } from "../tools/site-files.mjs";

const at = (name) => new URL(name, import.meta.url), bundled = new Uint8Array(fs.readFileSync(at("../wasm/vj.wasm"))), SECONDS = 60;
/** A minute with a kick twice a second; the second half is quiet. */
const bands = Uint8Array.from({ length: SECONDS * PER_SECOND * 3 }, (_, i) => { const e = Math.floor(i / 3), loud = e < 30 * PER_SECOND ? 1 : 0.15; return loud * [110 * Math.exp(-(e % 75) / 14), 60, 35 * Math.exp(-((e + 37) % 75) / 6)][i % 3]; });
const film = { songs: [{ at: 0, over: 0, bpm: 120 }, { at: 28, over: 31, bpm: 120 }], mixes: [{ from: 28, to: 34 }], length: SECONDS };
const beats = [{ bpm: 120, first: 0, sure: true }, { bpm: 120, first: 0, sure: true }];
const load = async (bytes = bundled) => { const vj = await Vj.load(bytes); vj.hear(film, bands, beats); return vj; };
const light = (pixels) => { let sum = 0; for (let i = 0; i < pixels.length; i += 40) sum += pixels[i] + pixels[i + 1] + pixels[i + 2]; return sum / (pixels.length / 40) / 3; };

test("the same place gives the same picture, wherever one came from; it moves, and is dark when it is quiet", async () => {
  const vj = await load(); assert.equal(vj.names()[0], "auto"); assert.ok(vj.names().includes("tunnel") && vj.names().length > 15);
  assert.deepEqual(stretches(film, bands.length / 3).map((p) => [p.from, p.to]), [[0, 43 * PER_SECOND], [28 * PER_SECOND, SECONDS * PER_SECOND]]);
  const tunnel = vj.names().indexOf("tunnel"), first = vj.picture(film, 12, tunnel).slice(), next = vj.picture(film, 12.4, tunnel).slice(); vj.picture(film, 50, tunnel);
  assert.deepEqual(vj.picture(film, 12, tunnel).slice(), first, "after a jump back"); assert.notDeepEqual(next, first);
  for (const t of [0, 20, 29, 31, 40, 59.9]) for (const scene of [0, 1, tunnel]) { const shown = vj.picture(film, t, scene); assert.equal(shown.length, 800 * 480 * 4); assert.equal(shown[3], 255); }
  let loud = 0, quiet = 0; for (let k = 0; k < 60; k++) loud += light(vj.picture(film, 15 + k / 30, tunnel)); for (let k = 0; k < 60; k++) quiet += light(vj.picture(film, 55 + k / 30, tunnel));
  assert.ok(loud > 0 && loud > quiet * 0.8, `${loud} and ${quiet}`);
});

test("another picture for every song, and in long ones between two phrases", async () => {
  assert.deepEqual(changes({ songs: [], length: 100 }), [0]); assert.deepEqual(changes(film, beats), [0, 31]);
  const long = { songs: [{ at: 0, over: 0 }, { at: 290, over: 300 }, { at: 700, over: 700 }], length: 1000 }, beat = { bpm: 128, first: 0.5, sure: true };
  assert.deepEqual(changes(long), [0, 100, 200, 300, 400, 500, 600, 700, 800, 900]);
  for (const t of changes(long, [beat, null, beat])) if (t && t < 300) assert.ok(Math.abs(((t - 0.5) / 15) % 1) < 1e-9 && Math.abs(t - Math.round(t / 100) * 100) <= 8, `${t}`);
  const vj = await load(), names = vj.names(); vj.picture(film, 10); assert.equal(names[vj.shown], "terrain"); vj.picture(film, 45); assert.equal(names[vj.shown], "tunnel"); vj.picture(film, 10); assert.equal(names[vj.shown], "terrain", "a preview shows what the film will");
});

test("a set without a list, a place after the end, and four hours", async () => {
  const vj = await Vj.load(bundled), empty = { songs: [], mixes: [], length: SECONDS }; vj.hear(empty, bands); assert.ok(vj.picture(empty, 10, 0).length); assert.ok(vj.picture(empty, 100, 0).length);
  const long = new Uint8Array(4 * 3600 * PER_SECOND * 3); vj.hear({ ...film, length: 4 * 3600 }, long, beats); assert.ok(vj.picture(film, 4 * 3600 - 1, 0).length);
});

test("the bundled vj.wasm is the C in this checkout", async (t) => {
  const file = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-vj-")), "vj.wasm");
  try {
    try { execFileSync("sh", [at("../wasm/build-vj.sh").pathname], { env: { ...process.env, STUDIO_VJ_OUTPUT: file }, stdio: "pipe" }); } catch (error) {
      if (/Studio needs/.test(String(error.stderr))) return t.skip("Clang with wasm32 or wasm-ld is missing"); throw error;
    }
    const fresh = await load(new Uint8Array(fs.readFileSync(file))), old = await load();
    for (let scene = 1; scene < old.names().length; scene++) assert.deepEqual(fresh.picture(film, 10 + scene, scene).slice(), old.picture(film, 10 + scene, scene).slice(), "vj.wasm is older than its C: run `sh wasm/build-vj.sh` in studio/ and keep the new wasm/vj.wasm with the change");
  } finally { fs.rmSync(path.dirname(file), { recursive: true, force: true }); }
});

test("Set video goes with the site and names no other address", () => {
  const files = ["studio/css/setvideo.css", "studio/wasm/vj.wasm", ...fs.readdirSync(at("../js/setvideo/")).map((name) => `studio/js/setvideo/${name}`)];
  for (const name of files) assert.ok(isPublicSiteFile(name), name);
  for (const name of files.filter((x) => /\.(?:js|html|css)$/.test(x))) { const text = fs.readFileSync(new URL(`../../${name}`, import.meta.url), "utf8"); assert.doesNotMatch(text, /https?:\/\//, name); assert.doesNotMatch(text, /\u2014/, `${name}: no em dash`); assert.match(text, /GPL-3\.0-or-later/, name); }
});
