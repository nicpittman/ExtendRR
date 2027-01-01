// The numbers of several players side by side (js/bench-compare.js). Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { benchCompare, benchRead, benchTable } from "../js/bench-compare.js";
const A = `100 tid=1 FINGERPRINT player=~a1b2c3
101 tid=1 GFXTEST_CHIP revision="63515" hardware="x" so="y"
102 tid=1 PROFILE_COPY what=copy mb_s=400
103 tid=1 PROFILE_COPY what=copy mb_s=420
104 tid=1 PROFILE_SOUND nr=1 blocks=5713 mean_us=409 longest_us=603 longest_at_ms=2285 gap_us=1620 per_100us=0
105 tid=1 PROFILE_SOUND nr=1 blocks=5713 mean_us=401 longest_us=700 longest_at_ms=2285 gap_us=1630 per_100us=0
106 tid=1 CHIP_SUM speed kernel=one wait_after=1 sums_s=900 million_s=199 of_need=24% processor=3% longest_us=9
107 tid=1 CHIP_SUM speed kernel=four wait_after=16 sums_s=4000 million_s=884 of_need=108% processor=3% longest_us=9
`;
const B = "7 tid=1 GFXTEST_CHIP revision=\"61011\" hardware=\"x\" so=\"y\"\n8 tid=1 PROFILE_COPY what=copy mb_s=205\n9 tid=1 PROFILE_SOUND nr=1 blocks=1 mean_us=500 longest_us=900 longest_at_ms=1 gap_us=1700 per_100us=0\n";
const row = (r, name) => r.rows.find((x) => x.name === name);
test("each number is read, and of several the one that counts", () => {
  const r = benchCompare([{ name: "one", text: A }, { name: "two", text: B }]);
  assert.deepEqual(r.heads, ["~a1b2c3", "two"]);
  assert.deepEqual(row(r, "Chip revision").values, ["63515", "61011"]);
  assert.deepEqual(row(r, "Copying"), { group: "Memory", name: "Copying", unit: "MB/s", values: ["410", "205"], apart: 100 });
  assert.deepEqual(row(r, "One block, longest").values, ["700", "900"]);
  assert.deepEqual(row(r, "3D chip").values, ["884", "-"]);
  assert.equal(row(r, "3D chip").apart, null);
  assert.ok(r.missing.includes("Chip arithmetic") && r.missing.includes("Hardware check"));
});
test("before and after: the same screen with our savings off and on", () => {
  const step = (nr, name, a, b) => `9 tid=1 PROFILE_STEP nr=${nr} name="${name}" s=8.1 busy0=${a} user0=1 system0=1 busy1=${b} user1=1`;
  const text = [step(1, "THE PLAYER ALONE", 60.2, 47), step(2, "THE PLAYER ALONE, OUR SAVINGS OFF", 83.7, 57.3), step(8, "CDJ VIEW, PLAYER'S SCREEN RESTS", 37.2, 49.9), step(9, "CDJ VIEW, PLAYER'S SCREEN DRAWS ON", 62.8, 53.9)].join("\n");
  const r = benchCompare([{ name: "one", text }]); assert.deepEqual(r.rows.filter((x) => x.group === "Before and after").map((x) => x.values[0]), ["83.7", "60.2", "57.3", "47", "62.8", "37.2"]);
});
test("an empty log has no numbers and does not stop it", () => {
  assert.ok(benchRead("").values.every((v) => v === null));
  const t = benchTable(benchCompare([{ name: "one", text: A }, { name: "empty", text: "" }]));
  assert.match(t, /LIVE STEMS/); assert.match(t, /Run on the player: /); assert.doesNotMatch(t, /NaN|undefined|Infinity/);
});
test("no player folder yet: compare-players.mjs says so in a sentence", () => {
  const { status, stderr } = spawnSync(process.execPath, [fileURLToPath(new URL("../tools/compare-players.mjs", import.meta.url)), "no-such-folder/*/"], { encoding: "utf8" });
  assert.equal(status, 2); assert.match(stderr, /^There is no no-such-folder\/\*\/\. .*logs\/README\.md/); assert.doesNotMatch(stderr, /ENOENT|at .*\.mjs:/);
});
