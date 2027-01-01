/* logs/ and tools/add-log.mjs: what lies there has no names in it, and a log that was copied by hand is found. All names are made up.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import test from "node:test";
import { clean, faults, MOST } from "../tools/add-log.mjs";

const RAW = ['0 tid=0 FINGERPRINT player=~a1b2c3 build=v1.2.0-test17', '0 tid=0 FINGERPRINT stick=1 part=sda1 kind=vfat mb=61440 free_mb=1200 ours=1 library_kb=10240 maker="SanDisk" model="Ultra Fit"',
  "1200 tid=45 BRW_LOAD deck=1 USB1 track id 42 'Quillfeather Blues': asked (rc=0)", "1300 tid=45 somebody wrote Quillfeather here", ""].join("\n");
const folder = (files) => { const root = fs.mkdtempSync(path.join(os.tmpdir(), "logs-")); for (const [name, text] of Object.entries(files)) { fs.mkdirSync(path.dirname(path.join(root, name)), { recursive: true }); fs.writeFileSync(path.join(root, name), text); } return root; };
const check = (files) => { const root = folder(files); try { return faults(root); } finally { fs.rmSync(root, { recursive: true, force: true }); } };

test("AL1: a log becomes a file of its player: no names, a code of four digits, the machine still described", () => {
  const [log] = clean([{ name: "/stick/ExtendRR_LOG/log-3.txt", text: RAW }]);
  assert.equal(log.player, "~b2c3"); assert.equal(log.name, "v1.2.0-test17-log-3.txt");
  assert.ok(!/quill/i.test(log.text) && !log.text.includes("a1b2c3"), log.text);
  assert.ok(log.text.includes('maker="SanDisk" model="Ultra Fit"') && log.text.includes("track id 42"));
  assert.deepEqual(check({ "README.md": "x", [`${log.player}/${log.name}`]: log.text }), []);
});

test("AL2: what does not belong there is found: a log copied by hand, another player's, another name, one that is too large", () => {
  const [log] = clean([{ name: "log-3.txt", text: RAW }]), one = (files, words) => { const bad = check(files); assert.equal(bad.length, 1, bad.join("\n")); assert.match(bad[0], words); };
  one({ "~b2c3/v1.2.0-test17-log-3.txt": RAW }, /line 1 is not clean/);
  one({ "~b2c3/v1.2.0-test17-log-3.txt": log.text.replace("Song_1", "Quillfeather Blues").replace("Name_1", "Quillfeather Blues") }, /line 3 is not clean/);
  one({ "~0000/v1.2.0-test17-log-3.txt": log.text }, /of the player ~b2c3/);
  one({ "~b2c3/holiday.jpg": "x" }, /not a file that add-log/); one({ "my-player/v1-log-1.txt": log.text }, /only README/);
  one({ "~b2c3/v1.2.0-test17-log-3.txt": log.text + "\n".repeat(MOST) }, /larger than/);
});

test("AL3: logs/ of this repository is clean", () => { assert.deepEqual(faults(), []); });
