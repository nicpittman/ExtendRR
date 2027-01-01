/* Diagnose on the performance profile's lines (source/src/mods/profile). The log is made up. */
import test from "node:test";
import assert from "node:assert/strict";
import { profileLine, readProfile, profileRows } from "../js/diagnostics-profile.js";
import { parseDiagnostics } from "../js/diagnostics-parse.js";
import { classifyLine } from "../js/diagnostics-rules.js";

const RUN = [
  'PROFILE_BEGIN form=1 build="v1.2.0-test10" mods=on',
  'PROFILE_CLOCK mhz=996 low=792 high=994 how="measured" heat="not measured"',
  'PROFILE_STEP nr=1 name="THE PLAYER ALONE" s=8.0 busy0=66.1 user0=50.0 system0=12.0 irq0=3.1 soft0=1.0 busy1=31.5 user1=28.0 system1=3.0 irq1=0.0 soft1=0.5 mhz=996 switches=5210 interrupts=3022 wants=1.2 stuck=0.1',
  "PROFILE_SOUND nr=1 blocks=5512 mean_us=640 longest_us=1010 longest_at_ms=3100 gap_us=1580 per_100us=0,0,0,0,0,310,4800,402",
  "PROFILE_SCREEN nr=1 a_second=19.9 ms=17.4 own_ms=14.1 longest_ms=41.0 own_longest_ms=33.2 to_screen_ms=3.1",
  'PROFILE_STEP nr=2 name="CDJ VIEW STACKED" s=8.0 busy0=91.0 busy1=72.4 mhz=996',
  'PROFILE_SUMMARY look=0 text="The player\'s screen takes the most: 58 % of core 1"',
  'PROFILE_SUMMARY look=1 text="Tightest: core 1, 9 % free. CDJ VIEW STACKED"',
  'PROFILE_END how="done" steps=2 of=2 seconds=40',
];
const entries = (lines) => lines.map((text, i) => ({ text, line: i + 1, ms: i }));
const log = (lines) => lines.map((line, i) => `${1000 + i} tid=40 ${line}`).join("\n");

test("one line: names, numbers, words in quotes", () => {
  assert.deepEqual(profileLine('PROFILE_HOOK nr=3 name="our view, copying" a_second=19.9 mean_us=812 longest_us=2010 mb_s=300'), { what: "HOOK", nr: 3, name: "our view, copying", a_second: 19.9, mean_us: 812, longest_us: 2010, mb_s: 300 });
  assert.equal(profileLine("PROFILE_COPY what=copy mb_s=300").kind, "copy"); assert.equal(profileLine("PROFILE_INTERRUPT id=\"29\" what=\"GIC twd\" core0=1000 core1=1000").kind, "GIC twd");
  for (const odd of ["PROFILE", "PROFILE_ nr=1", "PROFILE asks: PUSH starts it", "PROFILER_STEP nr=1", "PROFILE_STOPPED 9000 us between two blocks of the sound", ""]) assert.equal(profileLine(odd), null, odd);
});

test("a whole run, the newest counts, one without an end says so", () => {
  const run = readProfile(entries(["PROFILE_BEGIN form=1 build=\"old\"", ...RUN]));
  assert.equal(run.build, "v1.2.0-test10"); assert.equal(run.how, "done"); assert.deepEqual(run.steps.map(({ name, busy }) => [name, ...busy]), [["THE PLAYER ALONE", 66.1, 31.5], ["CDJ VIEW STACKED", 91, 72.4]]);
  assert.deepEqual(run.steps[0].sound, { meanUs: 640, longestUs: 1010, gapUs: 1580 }); assert.equal(run.steps[1].screen, null); assert.deepEqual(run.clock, { mhz: 996, low: 792, high: 994 }); assert.equal(run.madeUp, false);
  const rows = profileRows(run); assert.equal(rows[0].level, "warning"); assert.match(rows[0].text, /^2 of 2 screens\. The player's screen takes the most: 58 % of core 1\. Tightest/); assert.match(rows[1].text, /THE PLAYER ALONE: core 1 66 %, core 2 32 %, 19\.9 frames per second, a block 640 us; CDJ VIEW STACKED/);
  const cut = readProfile(entries(RUN.slice(0, 4))); assert.equal(cut.how, null); assert.match(profileRows(cut)[0].text, /its end is not in this log/);
  assert.equal(readProfile(entries(["PROFILE_STEP nr=1 name=\"X\""])), null); assert.deepEqual(profileRows(null), []);
});

test("a run that was stopped says why, and none of its lines is a fault", () => {
  const why = (how) => profileRows(readProfile(entries([RUN[0], RUN[2], `PROFILE_END how="${how}" steps=1 of=15 seconds=12`])))[0];
  assert.match(why("stopped").text, /^It was stopped\. 1 of 15/); assert.equal(why("sound came late").level, "warning"); assert.match(why("nobody there").text, /^The PLAY screen was not open/); assert.match(why("other").text, /^other\. 1 of 15/);
  for (const line of [...RUN, "TESTS_RESULT Sound path: OK. no gap in 41940 blocks, 640 us of 1451 each", "TESTS_SAVED SAVED TO USB"]) assert.ok(!["error", "warning"].includes(classifyLine(line)?.level), line);
  assert.equal(classifyLine("TESTS_RESULT Stick speed: LOOK AT THIS. USB 1 2.1 MB/s").level, "warning");
});

test("in a log: the profile and the small tests are among the tests made on the player", () => {
  const { tests } = parseDiagnostics({ extendrrLog: log([...RUN, "TESTS_RESULT Stick speed: OK. USB 1 21.4 MB/s", "TESTS_RESULT Stick speed: LOOK AT THIS. USB 1 2.1 MB/s", "TESTS_RESULT Lights: not tested. stopped"]) });
  assert.equal(tests.profile.steps.length, 2); assert.deepEqual(tests.small.map(({ name, level, text }) => [name, level, text]), [["Stick speed", "warning", "LOOK AT THIS. USB 1 2.1 MB/s"], ["Lights", "note", "Not tested. stopped"]]);
});
