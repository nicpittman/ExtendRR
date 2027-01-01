/* Diagnose: sound, screen, processor and memory in words, what a crash line says, and what a folder offers.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { sourceLines } from "../js/diagnostics-lines.js";
import { classifyLine } from "../js/diagnostics-rules.js";
import { doingRows, folderChoices, readFall, readFalls, since } from "../js/diagnostics-words.js";

const lines = (...text) => sourceLines(text.join("\n"), "extendrr_log.txt");
const row = (rows, title) => rows.find((x) => x.title === title);

test("the worst moment of the whole log counts, with its time and its line", () => {
  const rows = doingRows(lines(
    "60000 tid=1 MEM player rss 202 MB (peak 219 MB), free 122 MB, cache 122 MB, buffers 18 MB -> available about 263 MB",
    "120000 tid=1 MEM player rss 230 MB (peak 230 MB), free 9 MB, cache 20 MB, buffers 1 MB -> available about 31 MB",
    "180000 tid=1 MEM player rss 202 MB (peak 230 MB), free 122 MB, cache 122 MB, buffers 18 MB -> available about 263 MB",
    "70000 tid=1 CPU 10.1 s: player 122.6 % (100 % = one core); cpu0 busy 95.4 % iowait 0.0 %, cpu1 busy 42.9 % iowait 0.0 %; threads 98 (0 ended)",
    "80000 tid=1 CPU 10.0 s: player 22.6 % (100 % = one core); cpu0 busy 12.4 % iowait 0.0 %, cpu1 busy 12.9 % iowait 0.0 %; threads 98 (0 ended)",
    "90000 tid=1 SCREEN_STAT 30 s: 100 frames = 19.7/s, draw avg 20.0 ms max 63.7 ms, 40 over 50 ms; playhead LEFT; columns on the GUI thread 585, other 0",
    "99000 tid=1 SCREEN_STAT 30 s: 300 frames = 19.7/s, draw avg 40.0 ms max 50.0 ms, 0 over 50 ms; playhead LEFT; columns on the GUI thread 585, other 0",
    "99100 tid=1 CDJVIEW_STAT 30 s: 0 frames, 0 ms each (most 0), 0 KB copied a second", "99200 tid=1 CDJVIEW_STAT 30 s: 600 frames, 7 ms each (most 46), 12564 KB copied a second",
    "99300 tid=1 PROF_AUDIO 60 s: 10320 writes, 44100 frames/s, underruns 2, other errors 0"));
  assert.deepEqual(rows.map((x) => [x.title, x.level]), [["Sound", "warning"], ["Stock PLAY screen", "warning"], ["ExtendRR screens", "good"], ["Processor", "warning"], ["Memory", "warning"]]);
  assert.match(row(rows, "Sound").text, /^The sound dropped out 2 times/);
  assert.match(row(rows, "Stock PLAY screen").text, /^35 ms per frame, the longest 64 ms at 1:30\. 40 frames of 400 took more than 50 ms/);
  assert.match(row(rows, "Processor").text, /^In the busiest 10 seconds core 1 was 95 % and core 2 43 % busy at 1:10\. This is close to the limit/);
  assert.equal(row(rows, "Memory").text, "Never less than 31 MB free to use at 2:00."); assert.equal(row(rows, "Memory").evidence.line, 2);
});

test("PROF_SCREEN alone gives the screen too; what is not in the log is not said", () => {
  const rows = doingRows(lines("60000 tid=1 PROF_SCREEN 60 s: PLAY screen 1200 frames, avg 30.5 ms max 61.0 ms; update 1200, avg 1.0 ms max 3.0 ms; rest"));
  assert.deepEqual(rows.map((x) => [x.title, x.text]), [["Stock PLAY screen", "31 ms per frame, the longest 61 ms at 1:00."]]);
  assert.deepEqual(doingRows(lines("1 tid=1 CORE_READY")), []); assert.equal(since(3723000), "1:02:03");
});

const CAUGHT = "731000 tid=9 CRASH signal 11 (no memory there), at extendrr.so+0x1a2 from extendrr.so+0x3b0, address 0x0; CAUGHT: ARCADE is over until power off, all else goes on; mods: kart, 1 player; CALLS extendrr.so+0x1";
const LOST = "800000 tid=9 CRASH signal 6 (gave up by itself), sent, at libc.so+0x1 from rbp+0x2; NOT CAUGHT, the program gave up by itself, in ARCADE; mods: nothing special; CALLS";
const HANGS = "900000 tid=9 HANGS, sent, at extendrr.so+0x1 from extendrr.so+0x2; CAUGHT: CDJ VIEW is over until power off, all else goes on; mods: nothing special; CALLS";

test("a crash line in words: what ended, what went on, what ExtendRR was at", () => {
  const [caught, lost, hangs] = lines(CAUGHT, LOST, HANGS).map(readFall);
  assert.deepEqual([caught.title, caught.level, caught.caught], ["ARCADE stopped", "warning", true]);
  assert.match(caught.text, /^12:11 after power-on \(no memory there\)\. Only this screen closed\. .* ExtendRR was at: kart, 1 player\.$/);
  assert.deepEqual([lost.title, lost.level], ["The player stopped", "error"]); assert.match(lost.text, /could not prevent it: the program gave up by itself\. Please report it with crash\.txt\.$/);
  assert.match(hangs.text, /^15:00 after power-on \(it stopped responding\)/);
  assert.equal(classifyLine(CAUGHT.slice(13)).level, "warning"); assert.equal(classifyLine(LOST.slice(13)).level, "error");
  assert.equal(readFall(lines("5 tid=1 SAFETY_NET on: a fatal signal writes its last line here")[0]), null);
});

test("crash.txt and the log tell of the same fall once", () => {
  const note = sourceLines(`\n==== ${CAUGHT}\n700000 tid=1 the end of its log\n${CAUGHT}\n\n==== ${LOST}\n`, "crash.txt");
  assert.deepEqual(readFalls(lines(CAUGHT), note).map((x) => [x.title, x.inLog]), [["ARCADE stopped", true], ["The player stopped", false]]);
  assert.deepEqual(readFalls(lines("1 tid=1 CORE_READY"), note).map((x) => x.inLog), [false, false], "crash.txt names no start: never said of this one");
  assert.deepEqual(readFalls(lines("1 tid=1 CORE_READY")), []);
});

test("a folder: the evening's logs first, the newest number first, old and strange files left out", () => {
  const files = ["attempt-2/log.txt", "attempt-10/log.txt", "attempt-10/extendrr_log.txt", "saved_log-2.txt", "saved_log-11.txt", "auto_log-1.txt", "session-1.rrt", "old-1/attempt-3/log.txt", "crash.txt", "notes.txt"].map((path) => ({ path: `ExtendRR_LOG/${path}` }));
  const { choices, crash } = folderChoices(files);
  assert.deepEqual(choices.map((x) => x.label), ["Save log 11", "Save log 2", "Saved automatically 1", "Load attempt 10", "Load attempt 2"]);
  assert.equal(choices[3].core.path, "ExtendRR_LOG/attempt-10/extendrr_log.txt"); assert.equal(choices[4].core, null); assert.equal(crash.path, "ExtendRR_LOG/crash.txt");
  assert.deepEqual(folderChoices(["log-2.txt", "log-11-part2.txt", "log-11.txt", "saved_log-1.txt", "log-11.rrt", "mylog-3.txt"].map((path) => ({ path: `ExtendRR_LOG/${path}` }))).choices.map((x) => x.label),
    ["Log 11, part 2", "Log 11", "Log 2", "Save log 1"], "the log that writes itself comes first");
  assert.deepEqual(folderChoices([{ path: "photos/1.jpg" }]).choices, []);
  assert.deepEqual(folderChoices([{ path: "attempt-7/log.txt" }]).choices.map((x) => x.label), ["Load attempt 7"], "the folder of one attempt");
  assert.deepEqual(folderChoices([{ path: "my copy/saved_log-3.txt" }]).choices.map((x) => x.label), ["Save log 3"], "a copy with another name");
});
