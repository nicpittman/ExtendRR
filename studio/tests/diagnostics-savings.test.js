/* Diagnose on the lines of "Find savings" (source/src/mods/profile/pf_save.c). The log is made up. */
import test from "node:test";
import assert from "node:assert/strict";
import { readProfile, readSavings, savingsRows } from "../js/diagnostics-profile.js";
import { parseDiagnostics } from "../js/diagnostics-parse.js";
import { classifyLine } from "../js/diagnostics-rules.js";

const SOUND = "blocks=41340 mean_us=640 most999_us=800 longest_us=910 close=0 late=0 gap_us=1580 mhz=996 memory_mb=214 s=60";
const RUN = [
  'PROFILE_BEGIN form=1 kind=savings build="v1.2.0-test16" mods=on parts=switches,load',
  `PROFILE_QUARTER key=screen_rest nr=1 on=1 same_place=1 busy0=30.0 busy1=62.0 ${SOUND}`,
  'PROFILE_SAVING key=reverb_rest name="Pause silent REVERB" how="not measured" why="Use the Beat FX REVERB once"',
  'PROFILE_SAVING key=wave_quick name="Quick waveform" how="measured" gain0=0.1 gain1=5.7 spread0=0.4 spread1=0.6 proven0=0 proven1=1 block_us=0 sound="as good" same_place=1',
  'PROFILE_SAVING key=screen_rest name="Pause hidden screen" how="measured" gain0=9.0 gain1=0.2 spread0=0.4 spread1=0.6 proven0=1 proven1=0 block_us=0 sound="as good" same_place=1',
  'PROFILE_SAVING key=other name="Another one" how="measured" gain0=0.3 gain1=0.2 spread0=0.4 spread1=0.6 proven0=0 proven1=0 block_us=0 sound="as good" same_place=1',
  `PROFILE_LOAD nr="C0" name="the player alone" is=1 busy0=30.0 busy1=52.0 ${SOUND}`,
  `PROFILE_LOAD nr="C10" name="CDJ View, Deck 3" is=2 busy0=30.0 busy1=92.0 ${SOUND}`,
  'PROFILE_LOAD nr="C0end" name="the player alone" is=0 why="It was stopped before"',
  'PROFILE_NEAR of="C10" from_us=500 step_us=25 blocks=0,0,1,2',
  'PROFILE_LONG nr=1 us=1310 in="C10" gap_us=1500 waited_us=40 ran="Decks 3 and 4 150, the player and what interrupted it 1160"',
  'PROFILE_GOOD nr="C10" sound="worse" longest_us=1310 alone_us=910 late=0 alone_late=0',
  "PROFILE_YARDSTICK first_us=640 last_us=640 apart_percent=0",
  'PROFILE_SUMMARY look=0 text="Pause hidden screen: 9.0 points, processor 1, sound as good"',
  'PROFILE_SUMMARY look=1 text="Load test: the sound got tight at C10, ALL OF IT TOGETHER"',
  'PROFILE_END how="done" steps=10 of=10 seconds=790',
];
const entries = (lines) => lines.map((text, i) => ({ text, line: i + 1, ms: i }));
const log = (lines) => lines.map((line, i) => `${1000 + i} tid=40 ${line}`).join("\n");

test("the savings, the largest first, with what is not proven and not measured after them", () => {
  const rows = savingsRows(readSavings(entries(RUN))), titles = rows.map(({ title }) => title);
  assert.deepEqual(titles, ["Find savings", "Saving, Pause hidden screen", "Saving, Quick waveform", "Saving, Another one", "Saving, Pause silent REVERB", "Load C0, the player alone", "Load C10, CDJ View, Deck 3", "Load C0end, the player alone", "Longest sound blocks"]);
  assert.equal(rows[0].level, "warning"); assert.equal(rows[0].text, "Load test: the sound got tight at C10, ALL OF IT TOGETHER.");
  assert.equal(rows[1].text, "9 points of core 1. The sound was as good."); assert.match(rows[3].text, /^Not proven\./); assert.equal(rows[4].text, "Not measured. Use the Beat FX REVERB once");
  assert.equal(rows[6].level, "warning"); assert.match(rows[6].text, /longest 910 of 1,451 us, 0 late.*took the load away/); assert.match(rows[7].text, /It was stopped before/); assert.match(rows[8].text, /1310 us in C10/);
});
test("a load that went before it was counted has no figures", () => {
  const cut = 'PROFILE_LOAD nr="C5" name="CDJ View, SPACE, NOISE RISER" is=2 why="The sound got tight as the load came on: no figures"';
  const row = savingsRows(readSavings(entries([RUN[0], cut, RUN.at(-1)]))).find(({ title }) => title.startsWith("Load C5"));
  assert.equal(row.level, "warning"); assert.match(row.text, /^Not measured\./); assert.doesNotMatch(row.text, /undefined/);
});
test("the profile and the savings do not mix, whichever came last", () => {
  const profile = ['PROFILE_BEGIN form=1 build="p" mods=on', 'PROFILE_STEP nr=1 name="THE PLAYER ALONE" s=8.0 busy0=66.1 busy1=31.5 mhz=996', 'PROFILE_END how="done" steps=1 of=1 seconds=9'];
  for (const lines of [[...profile, ...RUN], [...RUN, ...profile]]) {
    const p = readProfile(entries(lines)), s = readSavings(entries(lines));
    assert.equal(p.build, "p"); assert.equal(p.steps.length, 1); assert.deepEqual(p.summary, []); assert.equal(s.savings.length, 4); assert.equal(s.how, "done");
  }
  assert.equal(readSavings(entries(profile)), null); assert.deepEqual(savingsRows(null), []);
});
test("a run without an end says so, and no line of it is a fault", () => {
  assert.match(savingsRows(readSavings(entries(RUN.slice(0, 4))))[0].text, /its end is not in this log/);
  const { tests } = parseDiagnostics({ extendrrLog: log(RUN) }); assert.equal(tests.savings.loads.length, 3);
  for (const line of RUN) assert.ok(!["error", "warning"].includes(classifyLine(line)?.level), line);
});
