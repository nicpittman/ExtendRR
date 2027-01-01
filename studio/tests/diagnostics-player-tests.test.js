/* Diagnose: the player's own tests (Full check, headroom, decks 3 and 4, keys in watch mode). Each line follows a format
 * string in source/src, and the last test here compares the words with that source. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { classifyLine } from "../js/diagnostics-rules.js";
import { parseDiagnostics } from "../js/diagnostics-parse.js";
import { exportBugReport } from "../js/diagnostics-report.js";
import { testRows } from "../js/diagnostics-tests.js";

const source = (file) => fs.readFileSync(new URL(`../../source/src/mods/${file}`, import.meta.url), "utf8");
const START = "1000 tid=2 extendrr v1.1.0 (v1.1.0) loaded pid=2 is_msg_thread=0\n1001 tid=2 MODULE rrfx ON\n1002 tid=2 CORE_READY\n";
const read = (...lines) => parseDiagnostics({ extendrrLog: `${START}${lines.map((line) => `2000 tid=7 ${line}\n`).join("")}` });
const HEADROOM = "HEADROOM_RESULT left at the busiest second: cpu0 31 % (cdj view = single), cpu1 44 % (as set); memory 118 MB left (22 MB free, the rest is file cache); dropouts 0";
const CHECK = [
  "FULLCHECK_START RRMODS v1.1.0, All mods on",
  "FULLCHECK_RESULT Mods: GOOD. 61 started, none refused",
  "FULLCHECK_RESULT Memory: GOOD. 120 MB left",
  "FULLCHECK_RESULT Stick: LOOK AT THIS. USB 1 is slow: 2.1 MB/s",
  "FULLCHECK_RESULT Sound: GOOD. no dropouts, 31 % of the processor left at worst",
  "FULLCHECK_RESULT 3 decks: GOOD. yes, 1.1 ms left at worst, 2 blocks came close",
  "FULLCHECK_RESULT 4 decks: NOT TESTED. skipped",
  "FULLCHECK_RESULT Keys: LOOK AT THIS. 109 of 111 answered",
  "FULLCHECK_KEYS_OPEN 2 skipped, 0 not reached: DECK 2: LOOP IN, LOOP OUT",
  "FULLCHECK_SEEN DECK 1, numbers not seen before on a player (key/channel/op): PLAY 4101/1/0, CUE 4102/1/0",
  "FULLCHECK_NEW a key nobody knows: id=0x0999 ch=0 op=0",
  "FULLCHECK_END done: 4 good, 2 to look at, 1 not tested",
];

test("a whole Full check is read row by row, with the line each answer comes from", () => {
  const { tests } = read(...CHECK);
  const check = tests.fullCheck;
  assert.deepEqual([check.build, check.end, check.good, check.look, check.untested], ["v1.1.0", "done", 4, 2, 1]);
  assert.deepEqual(check.rows.map(({ name, word }) => `${name}=${word}`), ["Mods=GOOD", "Memory=GOOD", "Stick=LOOK AT THIS", "Sound=GOOD", "3 decks=GOOD", "4 decks=NOT TESTED", "Keys=LOOK AT THIS"]);
  assert.equal(check.rows[2].evidence.line, 7);
  assert.deepEqual([check.open.skipped, check.open.notReached, check.open.keys], [2, 0, "DECK 2: LOOP IN, LOOP OUT"]);
  assert.deepEqual(check.unknown.map(({ id, channel, op }) => [id, channel, op]), [["0x0999", 0, 0]]);
  const rows = testRows(tests);
  assert.equal(rows[0].text, "done: 4 good, 2 to check, 1 not tested.");
  assert.ok(rows.some((row) => row.title === "New button numbers, DECK 1" && row.text.includes("PLAY 4101/1/0")));
});

test("the newest check counts; one that was cut off claims no end", () => {
  const again = read(...CHECK, "FULLCHECK_START RRMODS v1.1.0, All mods on", "FULLCHECK_RESULT Mods: LOOK AT THIS. 2 refused: wave, keys").tests.fullCheck;
  assert.deepEqual([again.end, again.rows.length, again.open], [null, 1, null]);
  assert.match(testRows({ fullCheck: again, headroom: null, moreDecks: [], watchedKeys: null })[0].text, /its end is not in this log/);
  const stopped = read(CHECK[0], "FULLCHECK_END stopped: USB STOP: 0 good, 0 to look at, 7 not tested").tests.fullCheck;
  assert.equal(stopped.end, "stopped: USB STOP");
});

test("no test in the log: no rows, and nothing is called good", () => {
  const report = read("MEM player rss 40 MB");
  assert.deepEqual(report.tests, { fullCheck: null, headroom: null, moreDecks: [], watchedKeys: null, profile: null, savings: null, small: [] });
  assert.deepEqual(testRows(report.tests), []);
  assert.ok(!exportBugReport(report).includes("Tests made on the player"));
});

test("the headroom test: what was left, and dropouts are something to check", () => {
  const good = read(HEADROOM);
  assert.deepEqual(good.tests.headroom.cores.map((c) => c.leftPercent), [31, 44]);
  assert.equal(good.tests.headroom.level, "good");
  assert.equal(good.summary.severity, "ok");
  const bad = read(HEADROOM.replace("dropouts 0", "dropouts 3"));
  assert.equal(bad.tests.headroom.dropouts, 3);
  assert.equal(bad.summary.severity, "warning");
  assert.match(testRows(bad.tests)[0].text, /3 dropouts/);
  assert.equal(read(HEADROOM.replace("dropouts 0", "dropouts -1")).tests.headroom.dropouts, null);
  assert.equal(read(HEADROOM.replace("cpu1 44", "cpu1 4")).tests.headroom.level, "warning");
});

test("decks 3 and 4, and the keys of watch mode", () => {
  const { tests } = read(
    "DECKTEST_RESULT 3 DECKS: YES. 1.1 ms left at worst, 2 blocks came close",
    "DECKTEST_RESULT 4 DECKS: ONLY JUST. Master Tempo was nearly late; 0.2 ms left at worst, 9 blocks came close",
    "OBS_KEY id=0x4101 ch=1 op=0 v12=0 v16=0 v20=0 v24=0 v28=0 v32=0 f32=0.000",
    "OBS_KEY id=0x4101 ch=1 op=2 v12=0 v16=0 v20=0 v24=0 v28=0 v32=0 f32=0.000",
    "OBS_KEY id=0x6016 ch=0 op=5 v12=512 v16=0 v20=0 v24=0 v28=0 v32=0 f32=0.000 (+repeats)",
    "OBS_KEY_REPEATS id=0x6016 ch=0 op=5 count=12 in the last burst",
  );
  assert.deepEqual(tests.moreDecks.map((d) => [d.decks, d.answer, d.level]), [[3, "YES", "good"], [4, "ONLY JUST", "warning"]]);
  assert.deepEqual(tests.watchedKeys.keys, [{ id: "0x4101", channel: 1, count: 2 }, { id: "0x6016", channel: 0, count: 1 }]);
  assert.match(testRows(tests).at(-1).text, /^2 different keys: 0x4101 channel 1 \(2\)/);
});

test("the tests' own lines are not mistaken for unknown failures", () => {
  for (const line of [...CHECK.filter((l) => !/Stick/.test(l)), HEADROOM, "FULLCHECK not started", "FULLCHECK_RESULT 4 decks: LOOK AT THIS. no: decks 1 and 2 had less decoded",
    "DECKTEST not started: a song was changed", "DECKTEST_RESULT 4 DECKS: NO. a gap in the sound", "HEADROOM stopped with BACK"]) assert.equal(classifyLine(line), null, line);
  assert.equal(classifyLine(CHECK[3]).level, "warning");
  assert.equal(classifyLine("FULLCHECK_REFUSED it could not hear the keys, so nobody could stop it").level, "warning");
});

test("the report holds the tests, with their lines", () => {
  const text = exportBugReport(read(...CHECK, HEADROOM));
  assert.match(text, /## Tests made on the player/);
  assert.match(text, /\*\*Full check, Stick\*\*: LOOK AT THIS\. USB 1 is slow: 2\.1 MB\/s \((?:extendrr|rrmod[sx])_log\.txt:7\)/);
  assert.match(text, /\*\*Headroom test\*\*/);
});

test("the C source still writes these words", () => {
  const check = source("fullcheck/fullcheck.c");
  for (const words of ["FULLCHECK_START ExtendRR %s, All mods on", "FULLCHECK_RESULT %s: %s. %s", "FULLCHECK_KEYS_OPEN %d skipped, %d not reached: %s", "FULLCHECK_END %s: %d good, %d to look at, %d not tested"]) assert.ok(check.includes(words), words);
  assert.ok(source("fullcheck/fc_keys.c").includes("numbers not seen before on a player (key/channel/op): %s"));
  assert.ok(source("fullcheck/fc_result.c").includes('"NOT TESTED", "GOOD", "LOOK AT THIS"'));
  assert.match(source("headroom/headroom.c"), /HEADROOM_RESULT left at the busiest second: cpu0 %u %% \(%s\), cpu1 %u %% \(%s\); memory %lu MB left \(%lu MB free, the rest is file cache\); dropouts %d/);
  assert.ok(source("decktest/dt_log.c").includes("DECKTEST_RESULT %d DECKS%s: %s. %s%s%s"));
  assert.ok(source("observe/observe.c").includes("OBS_KEY id=0x%04x ch=%u op=%u "));
});
