import test from "node:test";
import assert from "node:assert/strict";
import { models as library, REVISIONS } from "@audio/neural-separate";
import { estimateOutput, formatBytes, MODELS, PAGE_FRAMES } from "../../js/stems/models.js";

test("WAV estimate is exact for four roles", () => {
  const seconds = 60;
  const frames = 44100 * seconds;
  const e = estimateOutput(seconds, "wav");
  assert.equal(e.frames, frames);
  assert.equal(e.bytes, frames * 4 * 4 + 4 * 44);
  assert.equal(e.low, e.high);
});

test("FLAC estimate is smaller than WAV and grows with duration", () => {
  const a = estimateOutput(60, "flac"), b = estimateOutput(120, "flac");
  assert.ok(a.bytes < estimateOutput(60, "wav").bytes);
  assert.ok(b.bytes > a.bytes);
  assert.ok(a.low <= a.bytes && a.bytes <= a.high);
  assert.equal(Math.ceil(a.frames / PAGE_FRAMES), Math.ceil(44100 * 60 / PAGE_FRAMES));
});

test("model catalogue has explicit weight grants and no Demucs", () => {
  assert.ok(MODELS.length >= 2);
  for (const m of MODELS) {
    assert.ok(m.license);
    assert.ok(m.source.startsWith("https://"));
    assert.ok(m.weightEvidence.startsWith("https://"));
    assert.ok(m.stems.length === 4);
    assert.ok(!/demucs/i.test(m.id));
  }
});

test("every offered model has a hosted address in the library, so a browser can load it", () => {
  for (const { id } of MODELS) assert.ok(library[id]?.repo && library[id].file && REVISIONS[id], `${id} has no address: the library throws when a page asks for it`);
});

test("formatBytes is readable", () => {
  assert.equal(formatBytes(500), "500 B");
  assert.equal(formatBytes(12500), "13 KB");
  assert.equal(formatBytes(2_500_000), "2.5 MB");
});