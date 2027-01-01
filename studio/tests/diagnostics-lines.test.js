/* Diagnose: what single log lines mean, exact source text, telemetry formats and
 * RESULT meanings. Each fixture line follows a format string in source/src. */
import { manualText } from "./fixtures/manual.mjs";
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { classifyLine, groupIssues, describeResult, readmeResults, resultKind } from "../js/diagnostics-rules.js";
import { parseDiagnostics } from "../js/diagnostics-parse.js";
import { exportBugReport } from "../js/diagnostics-report.js";

const README = manualText();
const LOADER = fs.readFileSync(new URL("../../source/src/loader/autoexec.in.sh", import.meta.url), "utf8");
const level = (line) => classifyLine(line)?.level ?? null;
const START = "1000 tid=2 extendrr v1.1.0 (v1.1.0) loaded pid=2 is_msg_thread=0\n1001 tid=2 MODULE rrfx ON\n1002 tid=2 CORE_READY\n";
const withLines = (...lines) => parseDiagnostics({ extendrrLog: `${START}${lines.map((line) => `2000 tid=7 ${line}\n`).join("")}` });

test("E05: healthy lines are not problems", () => {
  for (const line of [
    "FLAC_STAT loads 4 (FLAC ok 4, failed 0), FLAC files listed in folders 12 (info read 12, not FLAC 0), reads 900, seeks 3", // flac.c:440
    "STEMS_CPU worker: SCHED_IDLE refused (1): stays as it was (core mask 0x3, nice 10)", // stems.c:279
    "BROWSE_CPU worker: SCHED_IDLE refused (1): stays as it was (core mask 0x3)", // xrr_cpu.c:94
    "SPLASH shown 384x172 at 208,96: RRMODS v1.1.0, 16 modules loaded, 0 refused", // menu.c:871
    "PROF_AUDIO 30 s: 5168 writes, 44100 frames/s, underruns 0, other errors 0, gap avg 5.8 ms max 7.1 ms", // prof.c:144
    "JUMP deck 1 +16 beats: done, 812 ms after the last jump (4 jumps, 0 refused so far)", // jump.c:117
    "STEMS_MIX deck 1 done (new track): 900 calls mixed (12.4 s read), 0 calls stock while a page was not ready, 3 while the timing was not confirmed; all; calls by thread: 1", // stems.c:96
    "STEMS_CACHE deck 1 done (new track): 90 pages (4 for cues), 14 ms max, 6 ms avg per page, 3 replaced, 0 failed; 1 jumps, 0 pages played backwards; 0 reads elsewhere held back, 0 moves after a hold", // stemcache.c:229
    "LOAD FLAC source 2 rc=0 reader vptr 0x1: /media/usb0/Contents/Some Artist/Error Failed Refused.flac", // flac.c:294: a track title is not a fault
    "KEYS_DECK deck 1 'Failed' -> '8A' (camelot, export 'Error')", // keys.c:314
    "SETTING error = refused",
  ]) assert.equal(classifyLine(line), null, line);
  assert.equal(withLines("FLAC_STAT loads 4 (FLAC ok 4, failed 0), FLAC files listed in folders 0 (info read 0, not FLAC 0), reads 9, seeks 3").summary.severity, "ok");
});

test("E05: underruns, failed loads and stock fallbacks are shown as things to check", () => {
  for (const line of [
    "PROF_XRUN audio underruns so far 3 (+1)", // prof.c:133
    "SOUND_GUARD not there: snd_pcm_prepare is not where it was", // sound.c:116
    "PROF_AUDIO 30 s: 5168 writes, 44100 frames/s, underruns 2, other errors 0, gap avg 5.8 ms max 30.1 ms",
    "BRW_LOAD deck=1 NOT confirmed within 8 s (record kind 2 id 4 state 1; the loading window) -- deck playing?", // decks.c:180
    "BRW_LOAD deck=2 NOT loaded: after 1000 ms the record shows kind 2 id 4 state 1, not loading (XZ's 1 s rule) -- deck playing?",
    "BRW_LOAD deck=1 FAILED: the player has no such file on USB1 now, id 42 (state 19) after 1000 ms", // decks.c:286
    "MIX_FX_CHECK Beat FX select now 2 (asked 4) NOT TAKEN after 500 ms", // mixer.c:348
    "SPLASH fb1 not available -- not shown", // menu.c:873
    "MENU_FB1 open failed errno=16 -- menu not shown", // display.c:61
    "KEYS DsqlKey_GetName not hooked -- key names stay as exported", // keys.c:501
    "DECK_BPM getQBpmForDisplay not stock -- no deck BPM (Filter Echo at 128)", // decks.c:192
    "CFX_BANK_SKIPPED ch=1 slot=filter holds 0x1, not ours -- left alone", // colorfx.c:323
    "CFX_REVERT_SKIPPED ch=1 slot=filter holds 0x1, not ours -- left alone",
    "FLAC_STAT loads 4 (FLAC ok 3, failed 1), FLAC files listed in folders 0 (info read 0, not FLAC 0), reads 9, seeks 3",
    "PATCH_GROUP_REFUSED Mixer::asEventCode slot=0x1 has 0x2 expected 0x3 -- nothing patched", // xrr_core.c:130
    "BROWSE_SHOT /media/usb0/ExtendRR_LOG/attempt-1/shot-1.raw WRITE FAILED: 800x480 RGB565 (page yoffset 0, line 240, smem 768000), fb1: nothing on fb1", // probe.c:132
    "BROWSE_DB /media/usb0/PIONEER/rekordbox/export.pdb: 5242880 bytes, device kind 2, open rc=0, tracks 0 (rc=1 REFUSED), playlists 0 + folders 0 (rc=0), histories 0 (rc=0), corrupt pages 0, io errors 0, reader 0 bytes, our table 0 KB, read 0 ms, total 1 ms", // browse.c:553-555
  ]) assert.equal(level(line), "warning", line);
  assert.equal(level("MODULE wave REFUSED (player left stock for this module)"), "error");
  assert.equal(level("SPLASH shown 384x172 at 208,96: RRMODS v1.1.0, 15 modules loaded, 1 refused"), "warning");
  const shot = classifyLine("BROWSE_SHOT /media/usb0/ExtendRR_LOG/attempt-1/shot-1.raw WRITE FAILED: 800x480 RGB565 (page yoffset 0, line 240, smem 768000), fb1: nothing on fb1");
  assert.match(shot.meaning, /screenshot could not be saved/);
  const library = classifyLine("BROWSE_DB /media/usb0/PIONEER/rekordbox/export.pdb: 5242880 bytes, device kind 2, open rc=0, tracks 0 (rc=1 REFUSED), playlists 0 + folders 0 (rc=0), histories 0 (rc=0), corrupt pages 0, io errors 0, reader 0 bytes, our table 0 KB, read 0 ms, total 1 ms");
  assert.match(library.meaning, /could not use this rekordbox library/);
  const report = withLines("PROF_XRUN audio underruns so far 3 (+3)", "PROF_XRUN audio underruns so far 9 (+6)");
  assert.equal(report.summary.severity, "warning");
  assert.equal(report.audio.underrunsSoFar, 9);
  const [row] = groupIssues(report.issues);
  assert.deepEqual([row.count, row.last.text], [2, "PROF_XRUN audio underruns so far 9 (+6)"]);
});

test("a failure line from a module Studio has never heard of is shown as not recognised, not as an error", () => {
  const report = withLines("LOOPER phase check failed on deck 1 (drift 12 ms)");
  assert.deepEqual(report.issues.map((issue) => issue.level), ["unrecognised"]);
  assert.deepEqual([report.summary.severity, report.summary.status], ["info", "Loaded; core ready"]);
  assert.match(exportBugReport(report), /- not recognised, extendrr\\_log\.txt:4: 2000 tid=7 LOOPER phase check failed/);
});

test("D03: exact text keeps times, thread IDs, blank lines and spaces", () => {
  const extendrrLog = "﻿  1000 tid=2 extendrr v1.1.0 (v1.1.0) loaded pid=2 is_msg_thread=0\r\n\r\n1002 tid=-7   CORE_READY  \r\n";
  for (const input of [extendrrLog, new TextEncoder().encode(extendrrLog)]) {
    const { core } = parseDiagnostics({ extendrrLog: input });
    assert.equal(core.raw, extendrrLog);
    assert.deepEqual(core.lines.map(({ line, ms, tid, text }) => [line, ms, tid, text]), [
      [1, 1000, 2, "extendrr v1.1.0 (v1.1.0) loaded pid=2 is_msg_thread=0"], [3, 1002, -7, "CORE_READY"],
    ]);
    assert.equal(core.lines[1].raw, "1002 tid=-7   CORE_READY  ");
    assert.equal(core.coreEvidence.raw, "1002 tid=-7   CORE_READY  ", "evidence carries the source line");
  }
});

test("D04: stems lines parse in full, also the ready line and a negative correlation", () => {
  const { stems } = withLines(
    "STEMS_CACHE deck 1 ready: play page 3 in 41 ms, window (9 pages x 3 roles) in 210 ms, 14 ms max per page; 4 cues known", // stemcache.c:485
    "STEMS_SYNC deck 2 confirmed: shift -12 frames (predicted 0), corr 0.9981 (next best -0.02), capture at 0:31.4, 2100 ms after load, 3 captures (1 quiet, 0 unclear); full mix no longer cached", // stemsync.c:232
    "STEMS_SYNC deck 1 no match at 0:31.4: best corr -0.1000 at shift 3 (predicted 0), miss 1 of 5", // stemsync.c:241
  );
  const { evidence, ...ready } = stems.cache[0];
  assert.deepEqual(ready, { deck: 1, state: "ready", playPage: 3, readyMs: 41, windowPages: 9, roles: 3, windowMs: 210, maxMs: 14, cues: 4 });
  assert.equal(evidence.line, 4);
  assert.deepEqual(stems.sync.map((item) => [item.deck, item.state, item.correlation]), [[2, "confirmed", 0.9981], [1, "miss", -0.1]]);
  assert.equal(stems.sync[0].nextBestCorrelation, -0.02);
});

test("telemetry keeps the newest sample", () => {
  const report = withLines("MEM player rss 167 MB (peak 170 MB), free 234 MB, cache 65 MB, buffers 0 MB -> available about 299 MB");
  assert.equal(report.memory.value.availableMB, 299);
  assert.equal(report.cpu.value, "unknown");
});

const TABLE = [
  "| RESULT | Meaning |", "|---|---|", "| `LOADED` | Working. The `MODULE` lines show each part. |",
  "| `OTHER_BUILD_..._REBOOT_FIRST` | Another version was loaded. Power-cycle, then insert again. |",
  "| `SELECT_OK_<name>` | `rrfx_select` picked that Beat FX. |", "| anything else | Nothing was changed. |",
].join("\n");

test("E05: RESULT meanings come from the README's table, and a new row needs no edit", () => {
  const rows = readmeResults(`${TABLE}\n| \`LOOPER_WAIT\` | Waits for a beat. |\n\n| Other | Table |\n|---|---|\n| \`LOADED\` | no |`);
  assert.deepEqual(rows.map((row) => row.code), ["LOADED", "OTHER_BUILD_..._REBOOT_FIRST", "SELECT_OK_<name>", "LOOPER_WAIT"]);
  assert.equal(describeResult("LOADED", { rows }), "Working. The MODULE lines show each part.");
  assert.match(describeResult("OTHER_BUILD_LOADED_THIS_BOOT_REBOOT_FIRST", { rows }), /Power-cycle, then insert again/);
  assert.match(describeResult("SELECT_OK_Spiral", { rows }), /picked that Beat FX/);
  assert.equal(describeResult("LOOPER_WAIT", { rows }), "Waits for a beat.");
  if (/^\|\s*RESULT\s*\|/m.test(README)) assert.ok(readmeResults(README).some((row) => row.code === "LOADED"), "the real README's table is read");
});

test("a RESULT says only what its attempt proves; an unknown one claims nothing", () => {
  for (const code of ["RBP_IDENTITY_REFUSED", "SETTINGS_COPY_FAILED", "RBP_PID_CHANGED_CHECK_LOG", "OTHER_BUILD_ACTIVE_THIS_BOOT_REBOOT_FIRST"]) assert.equal(resultKind(code), "failed", code);
  for (const code of ["REQUEST_NOT_PICKED_UP", "SELECT_SENT_CHECK_rrmods_log", "RRFX_SELECT_INVALID_USE_1_TO_8_OR_A_NAME"]) assert.equal(resultKind(code), "choice", code);
  for (const [, code] of LOADER.matchAll(/\bfinish "?([A-Z][A-Za-z0-9_]+)/g)) assert.ok(describeResult(code).length > 10, `${code} has a sentence`);
  assert.match(describeResult("UILIB_COPY_FAILED", { attempt: { injection: { attempted: false } } }), /before it loaded anything/);
  assert.match(describeResult("INJECT_FAILED_CHECK_LOG", { attempt: { injection: { attempted: true } } }), /after it began loading/);
  const unknown = parseDiagnostics({ log: "RRMODS=1.1.0 BUILD=v1.1.0\nRESULT=LOADED_WITH_LOOPER\n" });
  assert.deepEqual([unknown.summary.severity, unknown.coreReady], ["warning", false]);
  assert.match(unknown.summary.status, /^Result not recognised/);
});

test("a failed Beat FX request write is not a Beat FX choice, and injector binding failures are failures", () => {
  assert.equal(resultKind("REQUEST_WRITE_FAILED"), "request");
  assert.match(describeResult("REQUEST_WRITE_FAILED"), /value of rrfx_select itself is valid/);
  for (const code of ["PID_START_MISMATCH", "PID_EXE_MISMATCH", "PID_STAT_UNAVAILABLE", "PID_EXE_UNAVAILABLE"]) {
    assert.equal(resultKind(code), "failed", code);
    assert.match(describeResult(code), /Nothing was changed/, code);
  }
});

/** Every word that ends an attempt, as the loader and the injector next to this site write it. */
test("Studio knows every RESULT the loader and the injector can write", async () => {
  const read = (name) => fs.promises.readFile(new URL(`../../source/src/loader/${name}`, import.meta.url), "utf8");
  const [loader, ...injector] = await Promise.all(["autoexec.in.sh", "rbp_inject.c", "inject_call.h"].map(read));
  const codes = [...loader.matchAll(/(?:finish|early_refuse) "?([A-Z][A-Z_0-9]+)/g), ...injector.flatMap((text) => [...text.matchAll(/RESULT=([A-Z][A-Z_0-9]+)/g)])].map((m) => m[1].replace(/_$/, ""));
  assert.ok(codes.length > 45, String(codes.length));
  for (const code of new Set(codes)) if (!/^DRYRUN_/.test(code)) assert.notEqual(resultKind(code.replace(/_CORE$/, "_CORE_UNKNOWN")), "unrecognised", code);
});

test("a library that hangs or crashes while it loads: Studio says that part of it may be in, and what to do", () => {
  for (const [code, words] of [["CALL_TIMEOUT", /did not finish loading in time/], ["CALL_CRASH_CHECK_LOG", /failed while it was loading/], ["INJECTOR_TIMEOUT", /took too long/]]) {
    const log = ["EXTENDRR=1.2.0 BUILD=v1.2.0", "INJECTING=extendrr_v1.2.0.so", "RBP_INJECT=attached_and_stopped", `RESULT=${code}`, "INJECTOR_RC=5", "RESULT=INJECT_FAILED_CHECK_LOG"].join("\n");
    const { loader, result } = parseDiagnostics({ log });
    assert.equal(result, "INJECT_FAILED_CHECK_LOG");
    const text = describeResult(result, { attempt: loader });
    assert.match(text, words); assert.match(text, /off and on before you play/); assert.doesNotMatch(text, /not touched|nothing was/i);
  }
  assert.match(describeResult("SETTINGS_EMPTY_REFUSED"), /Nothing was changed/);
  assert.match(describeResult("OTHER_LOADER_AT_WORK"), /Another stick/);
});

test("a real re-insert Beat FX request says already loaded for sent, not-picked-up and write-failed", () => {
  const sequence = (result) => [
    "RRMODS=1.1.0 BUILD=v1.1.0", "USB=/media/usb0/XDJ", "UPTIME=412.08", "SETTING rrfx = on",
    "RBP_IDENTITY=OK", "RBP_PID=812", "UILIB=ALREADY_LOADED", "LOADER_STATE=ALREADY_LOADED",
    "CORE_STATE=READY", "CORE=READY", "MODULE rrfx ON", `RESULT=${result}`,
  ].join("\n");
  for (const [code, status] of [
    ["ALREADY_LOADED_SELECT_SENT_CHECK_extendrr_log", "Already loaded; the Beat FX choice is not confirmed"],
    ["REQUEST_NOT_PICKED_UP", "Already loaded; the Beat FX choice is not confirmed"],
    ["REQUEST_WRITE_FAILED", "Already loaded; the Beat FX request could not be written"],
  ]) {
    const report = parseDiagnostics({ log: sequence(code) });
    assert.deepEqual([report.alreadyLoaded, report.coreReady, report.summary.severity, report.summary.status], [true, true, "warning", status], code);
    assert.match(report.summary.status, /^Already loaded; /, code);
  }
});

test("the report redacts whole paths, spaces included, and emails", () => {
  const report = withLines("FLAC_LOAD failed rc=-3 (not a FLAC we can play, or unsupported rate): /media/usb0/Contents/Some Artist/Private Song.flac");
  const markdown = exportBugReport(report, { notes: "mail me at someone@example.com" });
  assert.match(markdown, /unsupported rate\): \\\[a song's file\\\]/);
  assert.doesNotMatch(markdown, /Some Artist|Private Song|someone@/);
});
