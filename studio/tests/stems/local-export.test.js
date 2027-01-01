import test from "node:test";
import assert from "node:assert/strict";
import flacFactory from "libflacjs";
import { localStemEntries, localStemsZip, safeStemName } from "../../js/stems/local-export.js";
import { crc32, zipEntries } from "../../js/stems/zip.js";
import { RATE } from "../../js/stems/models.js";

globalThis.Flac = flacFactory();
const encoder = new TextEncoder();

function tone(frames, hz) {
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

test("a local download has four standard audio files and no player index", async () => {
  const frames = 5000;
  const wav = localStemEntries("Artist - Song.mp3", roles(frames), { format: "wav", model: "scnet" });
  assert.deepEqual(wav.map((file) => file.path), [
    "vocal.wav", "drums.wav", "harmonics.wav", "full-mix.wav", "manifest.json",
  ]);
  assert.equal(String.fromCharCode(...wav[0].bytes.slice(0, 4)), "RIFF");
  assert.equal(wav[0].bytes.length, 44 + frames * 4);
  const manifest = JSON.parse(new TextDecoder().decode(wav[4].bytes));
  assert.equal(manifest.schema, "extendrr-local-stems/1");
  assert.equal(manifest.source_name, "Artist - Song.mp3");
  assert.match(manifest.note, /not an OverCue player bank/);

  const flac = localStemEntries("song.mp3", roles(frames), { format: "flac" });
  assert.equal(String.fromCharCode(...flac[0].bytes.slice(0, 4)), "fLaC");
});

test("a local ZIP holds every song and is a valid stored archive", async () => {
  const songs = [
    { name: "one.mp3", separated: roles(5000) },
    { name: "one.mp3", separated: roles(5000) },
  ];
  const blob = localStemsZip(songs, { format: "wav", model: "scnet" });
  assert.equal(blob.type, "application/zip");
  const bytes = new Uint8Array(await blob.arrayBuffer());
  assert.equal(String.fromCharCode(...bytes.slice(0, 4)), "PK\u0003\u0004");
  const view = new DataView(bytes.buffer);
  const count = view.getUint16(bytes.length - 22 + 10, true);
  assert.equal(count, 10, "two songs, four roles and a manifest each");
  const text = new TextDecoder().decode(bytes);
  assert.ok(text.includes("one/vocal.wav"));
  assert.ok(text.includes("one (2)/full-mix.wav"));
  assert.ok(!text.includes("CDJMODS/index.json"));
});

test("ZIP CRC and safe file names are stable", () => {
  assert.equal(crc32(encoder.encode("123456789")), 0xcbf43926);
  assert.equal(safeStemName("  ../A:B*C?.mp3 "), "_A_B_C_");
  assert.equal(safeStemName(""), "song");
  const blob = zipEntries([{ path: "x.txt", bytes: encoder.encode("hello") }]);
  assert.equal(blob.size, 113);
});