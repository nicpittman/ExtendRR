import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { MemDir, MemFile } from "./helpers.js";
import { scanUsb, scanFileList } from "../../js/stems/usb.js";

function dir(root, path) {
  let at = root;
  for (const part of path.split("/").filter(Boolean)) {
    let next = at.entries.get(part);
    if (!next) { next = new MemDir(part); at.entries.set(part, next); }
    at = next;
  }
  return at;
}

test("no export.pdb: loose audio is reported, not given a made-up player id", async () => {
  const root = new MemDir();
  dir(root, "Contents/Artist").entries.set("song.mp3", new MemFile("song.mp3", new Uint8Array([1, 2, 3])));
  dir(root, "PIONEER/rekordbox");
  const scan = await scanUsb(root);
  assert.equal(scan.pdb, false);
  assert.equal(scan.tracks.length, 0);
  assert.equal(scan.loose.length, 1);
  assert.equal(scan.loose[0].id, 0);
  assert.equal(scan.loose[0].file_path, "/Contents/Artist/song.mp3");
});

test("a read-only folder choice strips the selected root and keeps loose audio", async () => {
  const scan = await scanFileList([
    { name: "song.mp3", size: 12, webkitRelativePath: "SUMPSYNTIST/Contents/Artist/song.mp3" },
    { name: "export.pdb", size: 3, webkitRelativePath: "SUMPSYNTIST/PIONEER/rekordbox/export.pdb", arrayBuffer: async () => new Uint8Array([1, 2, 3]).buffer },
  ]);
  assert.equal(scan.rootName, "SUMPSYNTIST");
  assert.equal(scan.pdb, true);
  assert.match(scan.pdbError, /./);
  assert.equal(scan.files, 1);
  assert.equal(scan.loose[0].file_path, "/Contents/Artist/song.mp3");
  assert.equal(scan.loose[0].file.name, "song.mp3");
});

test("a damaged index is reported and no bank is offered", async () => {
  const root = new MemDir();
  dir(root, "CDJMODS").entries.set("index.json", new MemFile("index.json", new TextEncoder().encode("{broken")));
  dir(root, "Contents").entries.set("song.mp3", new MemFile("song.mp3", new Uint8Array([1])));
  const scan = await scanUsb(root);
  assert.match(scan.indexError, /damaged/);
});

const fixture = process.env.STEMS_TEST_PDB;
test("real export.pdb: ids, paths and durations are read and matched to files", { skip: !fixture }, async () => {
  const bytes = new Uint8Array(fs.readFileSync(fixture));
  const root = new MemDir();
  dir(root, "PIONEER/rekordbox").entries.set("export.pdb", new MemFile("export.pdb", bytes));
  const { libraryFromPdb } = await import("../../js/stems/usb.js");
  const lib = libraryFromPdb(bytes);
  assert.ok(lib.tracks.length > 0);
  const first = lib.tracks[0];
  const parts = first.file_path.split("/").filter(Boolean);
  const name = parts.at(-1);
  dir(root, parts.slice(0, -1).join("/")).entries.set(name, new MemFile(name, new Uint8Array([1])));
  const scan = await scanUsb(root);
  assert.equal(scan.pdb, true);
  assert.equal(scan.unreadable, 0);
  assert.equal(scan.tracks.length, lib.tracks.length);
  assert.equal(scan.tracks.find((t) => t.id === first.id).hasFile, true);
  assert.ok(scan.tracks.every((t) => t.id > 0));

  const fileScan = await scanFileList([
    { name: "export.pdb", webkitRelativePath: "SUMPSYNTIST/PIONEER/rekordbox/export.pdb", arrayBuffer: async () => bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength) },
    { name, webkitRelativePath: `SUMPSYNTIST${first.file_path}`, size: first.fileSize },
  ]);
  assert.equal(fileScan.pdb, true);
  assert.equal(fileScan.rootName, "SUMPSYNTIST");
  assert.equal(fileScan.tracks.find((t) => t.id === first.id).hasFile, true);
});