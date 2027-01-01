import test from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import flacFactory from "libflacjs";
import { MemDir, bytesOf, find, textOf } from "./helpers.js";
import { writeBank, readIndex, hex } from "../../js/stems/overcue.js";
import { RATE } from "../../js/stems/models.js";

globalThis.Flac = flacFactory();
const hasFfmpeg = spawnSync("ffmpeg", ["-version"], { stdio: "ignore" }).status === 0;

function tone(frames, hz = 440) {
  const left = new Float32Array(frames), right = new Float32Array(frames);
  for (let i = 0; i < frames; i++) {
    left[i] = 0.25 * Math.sin(2 * Math.PI * hz * i / RATE);
    right[i] = 0.2 * Math.sin(2 * Math.PI * hz * 1.01 * i / RATE);
  }
  return [left, right];
}
function roles(frames) {
  return {
    vocal: tone(frames, 520),
    drums: tone(frames, 110),
    harmonics: tone(frames, 330),
    "full-mix": tone(frames, 440),
  };
}

function decodeFlac(bytes) {
  const p = spawnSync("ffmpeg", ["-loglevel", "error", "-i", "pipe:0", "-f", "s16le", "-ac", "2", "-ar", "44100", "pipe:1"], { input: bytes, maxBuffer: 20 * 1024 * 1024 });
  if (p.status !== 0) throw new Error(p.stderr?.toString() || "ffmpeg failed");
  return new Uint8Array(p.stdout);
}

test("WAV bank has canonical files and a merged index, and touches nothing else", async () => {
  const root = new MemDir();
  root.entries.set("PIONEER", new MemDir("PIONEER"));
  const frames = 5000;
  const r = roles(frames);
  const result = await writeBank(root, { id: 42, file_path: "/Contents/example.mp3" }, r, { format: "wav", model: "scnet" });
  assert.equal(result.frames, frames);
  const index = await readIndex(root);
  assert.equal(index.schema, "overcue-index/1");
  assert.equal(index.tracks[42].bundle, result.bundle);
  assert.equal(index.tracks[42].three_part, 2);
  const dir = find(root, `CDJMODS/stems/${result.bundle}`);
  assert.ok(dir);
  for (const role of ["vocal", "drums", "harmonics", "full-mix"]) {
    const f = find(root, `CDJMODS/stems/${result.bundle}/stems-sidecar-${role}.s16le.wav`);
    assert.ok(f);
    assert.equal(f.bytes.length, 44 + frames * 4);
    assert.equal(String.fromCharCode(...f.bytes.slice(0, 4)), "RIFF");
  }
  assert.ok(find(root, "PIONEER"));
  assert.ok(!find(root, "Contents"));
  assert.ok(textOf(find(root, `CDJMODS/stems/${result.bundle}/overcue-manifest.json`)).includes('"sample_rate":44100'));
});

test("a second bank preserves the first index entry", async () => {
  const root = new MemDir();
  const frames = 5000;
  const a = await writeBank(root, { id: 1, file_path: "/Contents/a.wav" }, roles(frames), { format: "wav", model: "scnet" });
  const b = await writeBank(root, { id: 2, file_path: "/Contents/b.wav" }, roles(frames), { format: "wav", model: "scnet-large" });
  const index = await readIndex(root);
  assert.deepEqual(Object.keys(index.tracks).sort(), ["1", "2"]);
  assert.notEqual(a.bundle, b.bundle);
});

test("an entry that another tab adds while this one works is kept", async () => {
  const root = new MemDir(), other = new MemDir(), frames = 5000;
  await writeBank(root, { id: 1, file_path: "/Contents/a.wav" }, roles(frames), { format: "wav", model: "scnet" });
  await writeBank(other, { id: 2, file_path: "/Contents/b.wav" }, roles(frames), { format: "wav", model: "scnet" });
  let came = false;
  const signal = { throwIfAborted() { if (!came) { came = true; root.entries.get("CDJMODS").entries.set("index.json", other.entries.get("CDJMODS").entries.get("index.json")); } } };
  await writeBank(root, { id: 3, file_path: "/Contents/c.wav" }, roles(frames), { format: "wav", model: "scnet", signal });
  assert.ok(came);
  assert.deepEqual(Object.keys((await readIndex(root)).tracks).sort(), ["2", "3"]);
});

test("FLAC page structure is valid and every page decodes to the original PCM", { skip: !hasFfmpeg }, async () => {
  const root = new MemDir();
  const frames = 70000; // three pages, with a short last page
  const r = roles(frames);
  const result = await writeBank(root, { id: 7, file_path: "/Contents/flac-source.mp3" }, r, { format: "flac", model: "scnet" });
  for (const role of ["vocal", "drums", "harmonics", "full-mix"]) {
    const f = find(root, `CDJMODS/stems/${result.bundle}/stems-sidecar-${role}.s16le.pgz`);
    const b = f.bytes;
    assert.equal(String.fromCharCode(...b.slice(0, 8)), "OVPGZ004");
    const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
    assert.equal(dv.getUint32(8), 131072);
    const pages = dv.getUint32(12);
    assert.equal(pages, 3);
    assert.equal(Number(dv.getBigUint64(16)), frames * 4);
    let offset = 24 + pages * 48;
    for (let p = 0; p < pages; p++) {
      const at = 24 + p * 48;
      assert.equal(Number(dv.getBigUint64(at)), offset);
      const compressed = dv.getUint32(at + 8), expanded = dv.getUint32(at + 12);
      assert.ok(compressed > 0 && compressed <= expanded + 65536);
      assert.equal(expanded, Math.min(131072, frames * 4 - p * 131072));
      const page = b.slice(offset, offset + compressed);
      const info = new DataView(page.buffer, page.byteOffset, page.byteLength);
      assert.equal(info.getUint32(18) & 15, 0);
      assert.equal(info.getUint32(22), expanded / 4, "STREAMINFO gives the page length in stereo frames");
      const decoded = decodeFlac(page);
      assert.equal(decoded.length, expanded);
      const planar = r[role];
      const expect16 = new Int16Array(expanded / 2);
      let w = 0;
      for (let i = p * 131072 / 4; i < p * 131072 / 4 + expanded / 4; i++) {
        for (let c = 0; c < 2; c++) {
          const v = Math.max(-1, Math.min(1, planar[c][i] || 0));
          expect16[w++] = Math.round(v < 0 ? v * 32768 : v * 32767);
        }
      }
      const got16 = new Int16Array(decoded.slice().buffer);
      assert.deepEqual(Array.from(got16), Array.from(expect16));
      offset += compressed;
    }
    assert.equal(offset, b.length);
  }
});