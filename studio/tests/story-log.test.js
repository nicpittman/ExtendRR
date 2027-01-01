/* Diagnose, the story of a log: odd logs, logs in parts, what becomes one line, the first look, the session beside it, the folder, and
 * that nothing from the stick gets into the report. All logs are made up.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { groupParts, joinParts, partOf } from "../js/log-parts.js";
import { parseDiagnostics } from "../js/diagnostics-parse.js";
import { exportBugReport } from "../js/diagnostics-report.js";
import { createLines } from "../js/story/lines.js";
import { compare, figures, lookHere, screenAt, verdict } from "../js/story/look.js";
import { MadeUpLog, demoLog, random } from "../js/story/made-up.js";
import { crashAsLog, logsIn, readChoice, textOf } from "../js/story/open-files.js";
import { pair, sessionOf } from "../js/story/pair.js";
import { nameless, storyReport, withoutNames } from "../js/story/report.js";
import { readNow, readStory, understood } from "../js/story/story.js";
import { describe } from "../js/story/words.js";
import { MadeUpSession } from "../js/telemetry/made-up.js";

const S = 1000, BAD = /undefined|NaN|\[object|null/;
const one = (...lines) => readNow(["1000 tid=1 extendrr v1.2.0 (v1.2.0-test11) loaded pid=9 is_msg_thread=0", ...lines].join("\n")).runs[0];
const told = (run, most = 2) => run.events.filter((e) => e.rank <= most && !/was loaded\.$/.test(e.text)).map((e) => e.text);
const all = (text) => { const l = createLines(text), out = []; for (let x = l.next(); x; x = l.next()) out.push(x); return { out, raw: l.raw }; };

test("lines: any line end, a mark at the start, no end, a wrong time, another power-on", () => {
  const { out, raw } = all("﻿10 tid=1 a\r\n\r\n20 tid=1 b\r\nno time here\r\n30 tid=2 c");
  assert.deepEqual(out.map((l) => [l.nr, l.t, l.text, l.whole]), [[1, 10, "a", true], [3, 20, "b", true], [4, 20, "no time here", true], [5, 30, "c", false]]); assert.equal(raw(3), "20 tid=1 b");
  const odd = all("9000000 tid=1 a\n99999999999999 tid=1 b\n9000100 tid=1 c\n12 tid=1 d\n9000200 tid=1 e").out; assert.deepEqual(odd.map((l) => [l.t, l.odd, l.run]), [[9000000, false, 1], [9000000, true, 1], [9000100, false, 1], [9000100, true, 1], [9000200, false, 1]]);
  const two = readNow("5000 tid=1 extendrr v1 (v1) loaded pid=1\n9000 tid=1 CORE_READY\n4000 tid=1 extendrr v2 (v2) loaded pid=1\n4100 tid=1 CORE_READY").runs; assert.deepEqual(two.map((r) => [r.began, r.to, r.lines, r.version]), [[5000, 9000, 2, "1"], [4000, 4100, 2, "2"]]);
  for (const text of ["", "\n\n", "﻿", " "]) assert.equal(readNow(text).runs.length, 0);
});

test("a long log that was written in parts is one log again", () => {
  const head = "900 tid=1 extendrr v1.2.0 (v1.2.0) loaded pid=9\n950 tid=1 CORE_READY\n", first = `${head}2000 tid=1 MODULE wave ON\n`, second = `${head}0 tid=0 LOGUSB_PART 2\n3000 tid=1 MODULE stems ON\n`, third = `${head}0 tid=0 LOGUSB_PART 3\r\n4000 tid=1 MODULE slip ON\n`;
  const whole = joinParts([first, second, third]); assert.equal(whole, `${head}2000 tid=1 MODULE wave ON\n3000 tid=1 MODULE stems ON\n4000 tid=1 MODULE slip ON\n`); assert.equal(readNow(whole).runs.length, 1);
  assert.equal(joinParts([second]), `${head}3000 tid=1 MODULE stems ON\n`, "a part alone keeps its first lines"); assert.equal(joinParts([]), "");
  assert.deepEqual([partOf("ExtendRR_LOG/log-9-part12.txt"), partOf("log-9.txt"), partOf("saved_log-9.txt"), partOf("a/crash.txt")], [{ of: "ExtendRR_LOG/log-9", nr: 9, part: 12 }, { of: "log-9", nr: 9, part: 1 }, null, null]);
  assert.deepEqual(groupParts(["log-2-part10.txt", "x.txt", "log-2.txt", "log-1.txt", "log-2-part2.txt"], (x) => x), [["log-2.txt", "log-2-part2.txt", "log-2-part10.txt"], ["x.txt"], ["log-1.txt"]]);
});

test("the made-up evening: nothing is left without words but the line that is meant to be", () => {
  const { runs, raw } = readNow(demoLog()), run = runs[0]; assert.equal(runs.length, 1); assert.equal(run.unknown, 1); assert.ok(understood(run) > 0.999);
  assert.ok(run.events.every((e) => e.lines.length && !BAD.test(e.text)), "every event has its lines and whole words"); assert.ok(run.events.every((e, i) => !i || e.t >= run.events[i - 1].t), "in order");
  const seen = new Set(run.events.flatMap((e) => e.lines)); assert.equal(seen.size, run.lines, "every line of the log is behind an event"); assert.match(raw(run.first), /loaded pid=655/);
  const v = verdict(run); assert.equal(v.level, "warning"); assert.match(v.text, /^Ran 27 minutes\. Sound: no gap in the measured time\. One ExtendRR screen stopped at 12:11 in the arcade \(RACERR, SONG RACE\)\. \d+ modules loaded, none refused\.$/);
  assert.equal(screenAt(run, 11.5 * 60 * S).what, "arcade"); assert.deepEqual([run.songs[1].length, run.songs[2].length], [5, 4]); assert.equal(run.falls[0].caught, true); assert.equal(run.tests.length, 2);
  const good = readNow(demoLog({ crash: false })).runs[0]; assert.equal(verdict(good).level, "good"); assert.deepEqual(lookHere(good), []); assert.match(verdict(good).text, /No crash/);
  assert.equal(compare(good, run).find((x) => x.name === "Crashes").better, "a");
});

test("the same message again is one line with its count; END and SYNC are no messages", () => {
  const no = (t) => `${t} tid=7 WARN the player says 105 on deck 1: E-8306 NO FILE`, run = one(no(20000), "20500 tid=7 DECK 2 stops at 5 ms of 402000, 120.00 BPM, SYNC, heard", no(21000), no(49000), no(90000), "91000 tid=7 WARN the player says 106 on deck 1: END", "92000 tid=7 WARN the player says 119 on deck 2: SYNC ON");
  assert.deepEqual(told(run).filter((x) => /^Player message/.test(x)), ["Player message on deck 1: E-8306 NO FILE, 3 times.", "Player message on deck 1: E-8306 NO FILE."]); assert.equal(figures(run).find((f) => f.id === "warnings").number, 2);
});

test("one switch for everything is one line, and what it changed is there on demand; the start is quiet", () => {
  const run = one("1100 tid=1 WHEEL_FEEL stock", "30000 tid=7 SETTING all_mods = off (menu, until power off)", "30010 tid=7 WAVE_MODE STOCK", "30020 tid=7 BOTH_SHIFT held 1000 ms: all mods OFF rc=0 (own)", "30100 tid=7 SCREEN_SET playhead CENTRE", "60000 tid=7 SCREEN_SET playhead LEFT");
  const late = told(run).filter((x) => x); assert.equal(late.filter((x) => /^All mods/.test(x)).length, 1); assert.match(late.find((x) => /^All mods/.test(x)), /both SHIFT/); assert.equal(late.filter((x) => /CENTRE/.test(x)).length, 0); assert.ok(late.some((x) => /LEFT/.test(x)));
  assert.equal(told(run, 3).filter((x) => /CENTRE/.test(x)).length, 1);
});

test("the newer parts have words: groovebox, sections, the log on the stick, deck 3, Rickroll", () => {
  const say = (text) => { const d = describe(text); assert.equal(d.known, "own", text); assert.ok(!BAD.test(d.text), d.text); return d; };
  assert.equal(say("GROOVE on, deck 2's button held: headphones, 50 %").text, "Groovebox on with SLIP LOOP of deck 2: only in the headphones."); assert.equal(say("GROOVE out: THE ROOM, over the next bar").text, "Groovebox: the room hears it.");
  assert.equal(say("SECTIONS deck=1 9 from 24 edges, bars: 0 32 | to the bass 7").rank, 3); assert.equal(say("LOGUSB not written: no stick with ExtendRR.txt").level, "note"); assert.equal(say("LOGUSB not written: Input/output error").level, "warning");
  assert.match(say("BRW_LOAD deck=1 id 60 by hand: the deck is loading (state 7), kept until it can take it").text, /deck 1 was still loading\. The song loads next/); assert.match(say("BRW_LOAD deck=2 the kept press for id 60 is over after 2100 ms: taken back").text, /deck 2 was cancelled after .*: taken back\.$/);
  assert.match(say("AUTOMIX deck 2: SYNC is on again, as it was").text, /^SYNC is on again on deck 2/);
  assert.equal(say("DECKC STOPPED: DECK 3 COULD NOT KEEP UP. It stays on, PLAY starts it again").text, "Deck 3 stopped: DECK 3 COULD NOT KEEP UP."); assert.equal(say("ROLL deck 1: PLAY is the player's: the song is loading; still armed").level, "note"); assert.match(say("KEY_RULE MENU, BROWSE, TAG LIST, INFO: alone ExtendRR, with SHIFT stock").text, /with SHIFT the stock screens/);
  for (const ms of ["2600", "-89"]) assert.match(say(`CDJVIEW_STALLED no time for a look at the player's screen for ${ms} ms: its own screen is back`).text, /^CDJ View had no time to draw/);
  for (const line of ["SETTING view = off (MODS menu, until power off)", "SETTING view = off (menu, until power off)"]) assert.equal(say(line).go.setting.key, "view", "logs of every version");
});

test("screenshots, and what a full or a busy log leaves out, have words", () => {
  const say = (text) => { const d = describe(text); assert.equal(d.known, "own", text); assert.ok(!BAD.test(d.text), d.text); return d; };
  assert.match(say("SHOT_SAVED /media/usb1/sda1/ExtendRR_LOG/screenshots/shot-12.png: 81976 bytes in 210 ms").text, /on the stick: ExtendRR_LOG\/screenshots\/shot-12\.png/);
  assert.match(say("SHOT_WAITS 2 in memory: the player records to that stick").text, /waiting in memory: the player records to that stick/);
  assert.match(say("BROWSE_SHOT limit of 9 reached: they wait in memory for the stick").text, /nine are already waiting/); assert.match(say("SHOT_LOST /dev/shm/extendrr/shot-2.raw cannot be read").text, /could not be saved/);
  assert.match(say("KEYLOG_LESS 31 lines left out: more than 20 keys in a second").text, /^31 button entries/); assert.match(say("LOG_KEYS 1 MB of keys: from here on they are no longer written down one by one, everything else is").text, /no single button entries/);
  assert.equal(say("LOG_SHORT 6 MB are full: no more keys and statistics (_STAT, CPU, MEM) from here on").level, say("LOG_SHORT 7 MB are full: only starts, refusals and errors from here on").level);
});

/** A session and the log of the same evening: the song names and the playing times come from the session. */
function evening() {
  const s = new MadeUpSession({ id: 3 }), a = s.song({ title: "Paper Boat", artist: "Nobody", file: "a.mp3", bpm: 120 }), start = 40000;
  s.load(10 * S, 1, a).fader(11 * S, 1, 1).play(20 * S, 1, 0).stop(80 * S, 1); const bytes = s.run(100 * S).bytes(), n = Number(/(\d+)/.exec(String(s.records.length))[1]);
  const text = (last) => [`${start - 500} tid=1 extendrr v1.2.0 (v1.2.0-test11) loaded pid=9 is_msg_thread=0`, `${start} tid=1 TELEMETRY records, 3213 KB set aside; Save in the menu writes it to the stick`, `${start + 10 * S} tid=5 BROWSE_ID deck=1 device kind 2 track id 401 -> 1 MATCH (library '/Contents/Nobody/a.mp3', deck plays '/media/usb1/sda1/Contents/Nobody/a.mp3')`, ...last(n, start)].join("\n");
  return { bytes, text, start };
}
test("a sound output that stopped by itself is the first thing the report says", () => {
  const say = (text) => { const d = describe(text); assert.equal(d.known, "own", text); assert.ok(!BAD.test(d.text), d.text); return d; };
  assert.deepEqual([say("SOUND_STOOD the output took no sound for 612 ms: 1 of its devices stopped, to start again (no. 1)")].map((d) => [d.level, d.text, d.go.gap]), [["error", "The sound output had stopped. After 0.6 s ExtendRR restarted it.", 1]]);
  assert.equal(say("SOUND_BACK after 740 ms").text, "The sound was back after 0.7 s."); assert.equal(say("SOUND_STOOD 200 times so far, last answer 0").level, "error");
  assert.equal(say("SOUND_GUARD on: an output that stands for 500 ms is started again").rank, 3); assert.equal(say("SOUND_GUARD not there: snd_pcm_prepare is not where it was").level, "warning");
  const run = one("900000 tid=7 SOUND_STOOD the output took no sound for 612 ms: 1 of its devices stopped, to start again (no. 1)", "900130 tid=7 SOUND_BACK after 740 ms"), sound = figures(run).find((f) => f.id === "sound");
  assert.deepEqual([sound.value, sound.level], ["1 gap", "error"]); assert.ok(sound.t > 0, "it leads to the line");
});

test("the session beside the log gives names and playing times, also when the last one is empty or the log ends before its name", () => {
  const { bytes, text, start } = evening(), saved = (n, at) => [`${at + 100 * S} tid=1 TELEMETRY saved as session-7.rrt, ${n} records, 9 KB`, `${at + 101 * S} tid=1 TELEMETRY saved as session-8.rrt, 999 records, 9 KB`];
  const files = [{ name: "session-8.rrt", bytes: new Uint8Array(0) }, { name: "session-1.rrt", bytes: new Uint8Array([1, 2, 3]) }, { name: "session-7.rrt", bytes }];
  const run = readNow(text(saved)).runs[0], own = sessionOf(run, files); assert.equal(own?.name, "session-7.rrt"); pair(run, own);
  assert.equal(run.songs[1][0].name, "Paper Boat"); assert.ok(run.plays[1].some((p) => Math.abs(p.from - start - 20 * S) < 300 && Math.abs(p.to - start - 80 * S) < 300)); assert.ok(run.events.some((e) => e.text.startsWith("«Paper Boat» by «Nobody» was loaded on deck 1")));
  const early = readNow(text((n, at) => [`${at + 100 * S} tid=1 TELEMETRY 1.7 min: ${n} records, 9 KB of 3072`])).runs[0]; assert.equal(sessionOf(early, files)?.name, "session-7.rrt");
  assert.equal(sessionOf(readNow(text(() => [])).runs[0], files), null); assert.equal(sessionOf(one("5000 tid=1 CORE_READY"), files), null);
});

const file = (path, content) => ({ path, file: { name: path.split("/").pop(), size: content.length, arrayBuffer: async () => (typeof content === "string" ? new TextEncoder().encode(content) : content).buffer } });
test("the folder: the newest evening first, its parts as one, attempts, a crash; other files are left alone", async () => {
  const files = [["log-1.txt", "1 tid=1 a\n"], ["log-2-part2.txt", "1 tid=1 b\n0 tid=0 LOGUSB_PART 2\n9 tid=1 c\n"], ["log-2.txt", "1 tid=1 b\n"], ["saved_log-3.txt", "x"], ["attempt-1/log.txt", "RESULT=LOADED"], ["attempt-1/extendrr_log.txt", "5 tid=1 CORE_READY"], ["crash.txt", "\n==== 9 tid=1 HANGS\n1 tid=1 b\n9 tid=1 HANGS\n"], ["session-1.rrt", "r"], [".DS_Store", "?"], ["profile-1.txt", "PROFILE_BEGIN"]].map(([name, text]) => file(`ExtendRR_LOG/${name}`, text));
  const { choices, crash, sessions } = logsIn(files); assert.deepEqual(choices.map((c) => c.label), ["Log 2, in 2 parts", "Log 1", "Save log 3", "Load attempt 1", "The last crash"]); assert.ok(crash); assert.equal(sessions.length, 1);
  assert.deepEqual(await readChoice(choices[0]), { log: "", core: "1 tid=1 b\n9 tid=1 c\n" }); assert.deepEqual(await readChoice(choices[3]), { log: "RESULT=LOADED", core: "5 tid=1 CORE_READY" }); assert.equal((await readChoice(choices[4])).core, "1 tid=1 b\n9 tid=1 HANGS");
  assert.deepEqual(logsIn([file("holiday.txt", "x")]).choices.map((c) => c.label), ["holiday.txt"]); assert.deepEqual(logsIn([file("ExtendRR.txt", "wave = on"), file("a.jpg", "")]).choices, []); assert.equal(crashAsLog(""), "");
  const wide = new Uint8Array([0xff, 0xfe, ...[..."7 tid=1 ä"].flatMap((c) => [c.charCodeAt(0) & 255, c.charCodeAt(0) >> 8])]); assert.equal(await textOf(file("x.txt", wide).file), "7 tid=1 ä");
  await assert.rejects(textOf({ name: "film.mov", size: 1e9 }), /not a log from the player/);
});

test("the report names no song, no list, no file of the stick", () => {
  const text = `${demoLog()}1700000 tid=9 WARN the player says 1: X\n1700100 tid=9 BRW_VIEW level=1 src=1 cat=2 n=48 cur=0 'Secret wedding'\n1700200 tid=9 LOAD .mp3 refused: '/media/usb1/sda1/Contents/Mirelle Okt/Secret song.mp3' failed\n`, run = readNow(text).runs[0], report = exportBugReport(parseDiagnostics({ extendrrLog: text }), { story: storyReport(run) });
  for (const name of ["Mirelle", "Paper Harbour", "Lantern Signal", "Made up evening", "Secret", "Contents/"]) assert.ok(!report.includes(name), name);
  assert.match(report, /## What happened\n\nRan 28 minutes/); assert.match(report, /### Worth a look/); assert.match(report, /ARCADE stopped at 12:11/);
  assert.equal(nameless("«A» by «B» was loaded, then «C»."), "a song was loaded, then a song."); assert.equal(withoutNames("5 tid=1 LOAD .mp3 rc=0 reader x: /media/usb1/sda1/Contents/Who/What.mp3"), "5 tid=1 LOAD .mp3 rc=0 reader x: [a song's file]");
});

test("hostile lines: every known first word with nonsense behind it, long lines, markup, no order", () => {
  const rnd = random(5), pick = (list) => list[Math.floor(rnd() * list.length)], words = ["deck=9", "-1", "0x", "999999999999999999999", "'", "\"", "<img src=x onerror=alert(1)>", "on", "OFF", "->", "ms", "%", "(", ")", ":", ";", "«x»", "é", "​", "1e999", "NaN", "/Contents/", "undefined_"];
  const tags = [...new Set(demoLog().split("\n").map((l) => l.replace(/^\d+ tid=\d+ /, "").split(/[ :]/)[0]).filter(Boolean)), "GROOVE", "DECKC", "ROLL", "PROFILE", "SECTIONS", "LOGUSB", "FULLCHECK_RESULT", "TESTS_RESULT", "HEADROOM", "CRASH", "HANGS", "WARN", "OBS_KEY", "constructor", "__proto__", "toString"], lines = [];
  for (let i = 0; i < 6000; i++) lines.push(`${rnd() < 0.02 ? Math.floor(rnd() * 1e9) : i * 40} tid=${pick(["1", "-1", "77"])} ${pick(tags)}${pick([" ", ": ", ""])}${Array.from({ length: Math.floor(rnd() * 8) }, () => pick(words)).join(" ")}`);
  lines.push(`240100 tid=1 WARN ${"long ".repeat(40000)}`); const { runs } = readNow(lines.join("\n"));
  for (const run of runs) { figures(run); lookHere(run); assert.ok(verdict(run).text.length); storyReport(run); for (const e of run.events) assert.ok(typeof e.text === "string" && e.t >= 0 && e.to >= e.t, e.text.slice(0, 80)); }
});

test("MASTER TEMPO in the log: which deck, on or off, one event for each press", () => {
  const say = (text) => { const d = describe(text); assert.equal(d.known, "own", text); assert.ok(!BAD.test(d.text), d.text); return d; };
  assert.equal(say("MASTER_TEMPO deck 1: off").text, "Deck 1: MASTER TEMPO off."); assert.equal(say("MASTER_TEMPO deck 3: on").text, "Deck 3: MASTER TEMPO on.");
  assert.equal(say("MASTER_TEMPO deck 2: on, not by its button").text, "Deck 2: MASTER TEMPO on, not by its button."); assert.equal(say("MASTER_TEMPO deck 2: on").kind, "keys");
  const run = one("5000 tid=1 CORE_READY", "9000 tid=7 OBS_KEY id=0x4108 ch=1 op=0 v12=0 v16=0", "9100 tid=9 MASTER_TEMPO deck 1: off", "9120 tid=7 OBS_KEY id=0x4108 ch=1 op=2 v12=0 v16=0");
  assert.deepEqual(run.events.filter((e) => e.rank < 3 && /MASTER TEMPO/.test(e.text)).map((e) => e.text), ["Deck 1: MASTER TEMPO off."], "one event: the press and its line are not told twice");
});

test("a log of 50,000 lines is read quickly, and in pieces", async () => {
  const l = new MadeUpLog(2); l.start(1000, "v1.2.0-test11"); for (let i = 0; i < 25000; i++) l.press(5000 + i * 200, 0x4101 + (i % 3), 1 + (i % 2)); const text = l.text(); let steps = 0; const from = performance.now();
  const { runs, lines } = await readStory(text, { onProgress: () => steps++, pause: async () => {} }), took = performance.now() - from; assert.ok(lines > 50000 && runs.length === 1 && steps >= 6); assert.ok(took < 5000, `${Math.round(took)} ms`);
});
