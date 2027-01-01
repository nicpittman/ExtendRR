import test from "node:test";
import assert from "node:assert/strict";
import { addAudioFiles, autoAssign, candidateTracks, localForTrack, manualAssign } from "../../js/stems/local.js";

const audio = (name, size = 100, lastModified = 1) => ({ name, size, lastModified });
const song = (id, path, fileSize, extra = {}) => ({
  id, file_path: path, fileSize, hasFile: true, hasStems: false, ...extra,
});

test("a batch accepts supported audio once and rejects other files", () => {
  const first = addAudioFiles([], [
    audio("one.mp3"), audio("two.flac"), audio("notes.txt"), audio("empty.wav", 0),
  ]);
  assert.equal(first.added, 2);
  assert.equal(first.rejected, 2);
  assert.deepEqual(first.entries.map((entry) => entry.file.name), ["one.mp3", "two.flac"]);
  const second = addAudioFiles(first.entries, [audio("one.mp3"), audio("three.aiff")]);
  assert.equal(second.added, 1);
  assert.equal(second.duplicates, 1);
  assert.equal(second.entries.length, 3);
});

test("a dropped file matches only its same-name, same-size library song", () => {
  const tracks = [
    song(1, "/Contents/Artist/one.mp3", 100),
    song(2, "/Contents/Artist/two.mp3", 200),
  ];
  const { entries } = addAudioFiles([], [audio("one.mp3", 100)]);
  const [matched] = autoAssign(entries, tracks);
  assert.equal(matched.trackId, 1);
  assert.equal(localForTrack([matched], 1).file.name, "one.mp3");
  assert.equal(candidateTracks(tracks, audio("one.mp3", 101)).length, 0, "a different size is not an automatic match");
});

test("an ambiguous file waits for a person instead of guessing", () => {
  const tracks = [
    song(1, "/Contents/A/same.mp3", 100),
    song(2, "/Contents/B/same.mp3", 100),
  ];
  const { entries } = addAudioFiles([], [audio("same.mp3", 100)]);
  assert.equal(autoAssign(entries, tracks)[0].trackId, 0);
  const chosen = manualAssign(entries, entries[0].key, 2);
  assert.equal(chosen[0].trackId, 2);
  assert.equal(chosen[0].manual, true);
  assert.equal(autoAssign(chosen, tracks)[0].trackId, 2, "an explicit choice survives a new scan");
});

test("choosing one library song for two files leaves only the latest match", () => {
  const tracks = [song(7, "/Contents/A/same.mp3", 100)];
  const first = addAudioFiles([], [audio("same.mp3", 100)]).entries;
  const both = addAudioFiles(first, [{ name: "other.mp3", size: 50, lastModified: 2 }]).entries;
  const one = manualAssign(both, both[0].key, 7);
  const two = manualAssign(one, both[1].key, 7);
  assert.equal(two[0].trackId, 0);
  assert.equal(two[1].trackId, 7);
});