/* Telemetry: the points of beat matching practice, from the player's log. The line is the one practice.c writes. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { PARTS, keepRounds, madeUpPractice, practiceNumbers, readPractice, roundsIn } from "../js/telemetry/practice.js";

const log = (lines, on = 39000) => [`${on} tid=10 extendrr v1.2.0 (made up) loaded pid=10 is_msg_thread=0`, ...lines.map(([t, line]) => `${on + t} tid=12 ${line}`)].join("\n");

test("every round of a log with its points, each once however often the log was saved", () => {
  const text = log(madeUpPractice(1000)), rounds = keepRounds([], readPractice(text));
  assert.equal(rounds.length, 7); assert.deepEqual(rounds.map((x) => x.level), [1, 1, 1, 2, 2, 2, 2]);
  assert.equal(rounds[0].points, 41); assert.equal(rounds[0].on, 39000); assert.equal(rounds[0].t, 61000);
  for (const x of rounds) assert.equal(PARTS.reduce((n, p) => n + x[p.key], 0), x.points, "the parts are the points");
  keepRounds(rounds, readPractice(text)); assert.equal(rounds.length, 7);
  keepRounds(rounds, readPractice(log(madeUpPractice(1000), 40000))); assert.equal(rounds.length, 14, "another evening");
  assert.deepEqual(readPractice("PRACTICE done: level 1, 900 points\n12 tid=1 PRACTICE done: level 1, 101 points (time 1, tempo 1, beats 1, corrections 1, one 1)"), []);
});

test("what the last rounds say: the level now, the best, and where most is to win", () => {
  const n = practiceNumbers(readPractice(log(madeUpPractice(1000))));
  assert.deepEqual([n.n, n.level, n.top, n.best, n.of], [7, 2, 2, 84, 4]);
  assert.equal(n.weak.key, "corrections"); assert.equal(n.before, null, "too few to compare");
});

test("a session shows the rounds in its own time only", () => {
  const rounds = readPractice(log(madeUpPractice(60000))), r = { line: { end: 120000 }, log: { start: 40000 } };
  assert.equal(roundsIn(r, rounds).length, 2); assert.equal(roundsIn({ line: { end: 1e6 }, log: null }, rounds).length, 0);
});

test("the line is still the one the player writes, and the parts have as many points", () => {
  const source = new URL("../../source/src/mods/practice/", import.meta.url);
  assert.match(fs.readFileSync(new URL("practice.c", source), "utf8"), /PRACTICE done: level %d, %d points \(time %d, tempo %d, beats %d, corrections %d, one %d\); lock %lu ms, tempo %\+ld ppm, worst %ld us/);
  assert.match(fs.readFileSync(new URL("bm_core.h", source), "utf8"), new RegExp(`time, tempo, hold, corr, one, total; \\};\\s+/\\* ${PARTS.map((p) => p.of).join(" ")},`));
});
