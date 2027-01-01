/* Diagnose: which start a log is about, what it proves, and what it may not claim.
 * Fixtures follow the formats in source/src/loader/autoexec.in.sh, rbp_inject.c and
 * core/xrr_core.c, with made-up paths. Line meanings are in diagnostics-lines.test.js. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { NOT_SIMULATED, SIMULATOR_LABEL, parseDiagnostics, shown } from "../js/diagnostics-parse.js";
import { exportBugReport } from "../js/diagnostics-report.js";
import { describeResult, resultKind } from "../js/diagnostics-rules.js";

const HEAD = ["RRMODS=1.1.0 BUILD=v1.1.0", "USB=/media/usb0/XDJ", "UPTIME=412.08", "SETTING rrfx = on", "SETTING menu = on", "RBP_IDENTITY=OK", "RBP_PID=812"];
const INJECTED = [
  "LIBDL_IDENTITY=OK", "RBP_STATE_BEFORE=S", "STAGED=OK", "RBP_INJECT=attaching pid=812", "RBP_INJECT=attached_and_stopped",
  "RBP_INJECT=dlopen_returned handle=00a1b2c3", "RBP_INJECT=detached", "RESULT=INJECT_OK handle=00a1b2c3", "INJECTOR_RC=0",
  "RBP_PID_AFTER=812", "RBP_STATE_AFTER=S", "UILIB=INJECTED", "LOADER_STATE=FIRST_INJECTION",
];
/** The loader writes CORE_STATE first, then its old CORE= summary (autoexec.in.sh). */
const coreStateLines = (coreLine) => {
  if (coreLine === "CORE=READY") return ["CORE_STATE=READY", "CORE=READY"];
  if (coreLine === "CORE=UNKNOWN") return ["CORE_STATE=UNKNOWN", "CORE=UNKNOWN"];
  if (/^CORE=NOT_CONFIRMED_SEE_/.test(coreLine)) return ["CORE_STATE=NOT_CONFIRMED", coreLine];
  return coreLine ? [coreLine] : [];
};
/** A first insert: the loader injects, then looks for CORE_READY. */
const firstInsert = (coreLine, modules = [], result = "LOADED") => [
  ...HEAD, ...INJECTED, ...coreStateLines(coreLine), ...modules, ...(result ? [`RESULT=${result}`] : []),
].join("\n");
/**
 * A later insert in the same power-on: the library is already in the player.
 * With no coreState it has only the old bare markers, which must not prove
 * readiness. With one, it follows the loader's real sequence.
 */
const reinsert = (uptime, { coreState = null, result, modules = [] } = {}) => {
  const actualResult = result === undefined
    ? coreState && coreState !== "READY" ? `ALREADY_LOADED_CORE_${coreState}` : "ALREADY_LOADED"
    : result;
  const coreLine = { READY: "CORE=READY", UNKNOWN: "CORE=UNKNOWN", NOT_CONFIRMED: "CORE=NOT_CONFIRMED_SEE_extendrr_log" }[coreState];
  return [
    ...HEAD, "UILIB=ALREADY_LOADED", "LOADER_STATE=ALREADY_LOADED",
    ...(coreState ? [`CORE_STATE=${coreState}`, coreLine] : []), ...modules,
    ...(actualResult ? [`RESULT=${actualResult}`] : []),
  ].join("\n").replace("412.08", uptime);
};
/** extendrr_log.txt of one power-on whose core started at ms. */
const coreLog = (ms, { ready = true, modules = ["MODULE rrfx ON"], pid = 812, version = "v1.1.0", last = null, more = [] } = {}) => [
  `${ms} tid=812 extendrr ${version} (${version}) loaded pid=${pid} is_msg_thread=0`,
  ...modules.map((line) => `${ms + 5} tid=812 ${line}`),
  ...(ready ? [`${ms + 90} tid=812 CORE_READY`] : []),
  ...more.map((line) => `${ms + 100} tid=830 ${line}`),
  ...(last === null ? [] : [`${last} tid=830 MEM player rss 167 MB (peak 170 MB), free 234 MB, cache 65 MB, buffers 0 MB -> available about 299 MB`]),
].join("\n");

test("a good first insert reads as loaded, from log.txt alone and with its core log", () => {
  const modules = ["MODULE rrfx ON", "MODULE colorfx READY", "MODULE mixer OFF"];
  for (const extendrrLog of ["", coreLog(414_200, { modules })]) {
    const report = parseDiagnostics({ log: firstInsert("CORE=READY", modules), extendrrLog });
    assert.equal(report.coreReady, true);
    assert.equal(report.result, "LOADED");
    assert.equal(report.injection.ok, true);
    assert.deepEqual([report.version, report.build, report.firmware], ["1.1.0", "v1.1.0", "1.08"]);
    assert.equal(report.latestModules.colorfx.state, "READY");
    assert.deepEqual([report.summary.severity, report.summary.status], ["ok", "Loaded; core ready"]);
    assert.deepEqual(report.notes, []);
    assert.doesNotMatch(exportBugReport(report), /\/media\/usb0/, "paths are redacted");
  }
});

test("A02: an older core start never confirms a later failed attempt", () => {
  const log = firstInsert("CORE=NOT_CONFIRMED_SEE_rrmods_log");
  const alone = parseDiagnostics({ log });
  assert.deepEqual([alone.coreReady, alone.summary.severity, alone.summary.status], [false, "error", "Core startup not confirmed"]);
  // The same attempt's own core log does confirm it: the core was slower than the loader's 1 s look.
  const own = parseDiagnostics({ log, extendrrLog: coreLog(414_200) });
  assert.equal(own.link.status, "same");
  assert.equal(own.coreReady, true);
  // A core log that started long before this attempt is from another start.
  const old = parseDiagnostics({ log, extendrrLog: coreLog(90_000, { modules: ["MODULE stems ON"] }) });
  assert.equal(old.link.status, "different");
  assert.equal(old.coreReady, false);
  assert.equal(old.summary.status, "Core startup not confirmed");
  assert.deepEqual(old.modules, [], "its modules are not this attempt's");
  assert.match(old.notes.join(" "), /not from the same attempt.*started before this attempt/);
  // Without times nothing ties them together, so it is not a success either.
  const unproven = parseDiagnostics({ log: log.replace("UPTIME=412.08\n", ""), extendrrLog: coreLog(414_200) });
  assert.equal(unproven.link.status, "unknown");
  assert.deepEqual([unproven.coreReady, unproven.summary.severity], [false, "warning"]);
  assert.match(exportBugReport(unproven), /Core ready: \*\*not confirmed\*\*/);
});

test("A02: a different version, process or a stale copy is left out, and said so", () => {
  const log = firstInsert("CORE=READY");
  const version = parseDiagnostics({ log, extendrrLog: coreLog(414_200, { version: "v1.0.0" }) });
  assert.equal(version.version, "1.1.0");
  assert.match(version.notes[0], /ExtendRR 1\.1\.0 \(v1\.1\.0\), (?:extendrr|rrmod[sx])_log\.txt from 1\.0\.0/);
  assert.deepEqual([version.coreReady, version.summary.severity], [true, "warning"], "the loader's own CORE=READY stands, but not as a clean ok");
  assert.equal(parseDiagnostics({ log, extendrrLog: coreLog(414_200, { pid: 640 }) }).link.status, "different");
  const late = parseDiagnostics({ log: reinsert("5000.00"), extendrrLog: coreLog(414_200, { last: 900_000 }) });
  assert.match(late.link.reason, /ends 68 min before this attempt/);
});

test("A02: a re-insert is ready only with a core log from the same power-on", () => {
  const alone = parseDiagnostics({ log: reinsert("900.00") });
  assert.deepEqual([alone.summary.severity, alone.coreReady], ["info", false]);
  assert.match(alone.summary.status, /Already loaded/);
  const same = parseDiagnostics({ log: reinsert("900.00"), extendrrLog: coreLog(414_200, { last: 870_000 }) });
  assert.deepEqual([same.summary.severity, same.summary.status, same.coreReady], ["ok", "Already loaded; core ready", true]);
  const neverReady = parseDiagnostics({ log: reinsert("900.00"), extendrrLog: coreLog(414_200, { ready: false, last: 870_000 }) });
  assert.deepEqual([neverReady.summary.severity, neverReady.coreReady], ["warning", false]);
  const other = parseDiagnostics({ log: reinsert("900.00"), extendrrLog: coreLog(1_200_000) });
  assert.deepEqual([other.link.status, other.summary.severity, other.coreReady], ["different", "warning", false]);
});

test("A02: several starts in one file: only the last one counts", () => {
  const extendrrLog = `${coreLog(400_000, { modules: ["MODULE wave ON"] })}\n${coreLog(90_000, { ready: false, modules: ["MODULE rrfx ON"] })}\n`;
  const report = parseDiagnostics({ extendrrLog });
  assert.equal(report.core.starts, 2);
  assert.equal(report.coreReady, false, "the first start's CORE_READY is not the second's");
  assert.deepEqual(Object.keys(report.latestModules), ["rrfx"]);
  assert.match(report.notes[0], /holds 2 starts/);
  // A clock that goes back is another boot, even when its first line is missing.
  const cut = parseDiagnostics({ extendrrLog: `${coreLog(400_000)}\n2000 tid=9 SETTINGS_CHANGED\n` });
  assert.deepEqual([cut.core.starts, cut.coreReady], [2, false]);
  assert.match(cut.notes.join(" "), /beginning of the last start is not in/);
  const attempts = parseDiagnostics({ log: `${firstInsert("CORE=READY")}\n${HEAD.slice(0, 3).join("\n")}\nRESULT=RBP_IDENTITY_REFUSED\n` });
  assert.deepEqual([attempts.summary.status, attempts.coreReady, attempts.injection.ok], ["Load failed: RESULT=RBP_IDENTITY_REFUSED", false, false]);
});

test("a log that stops early, or a load that failed after the core started, is never a clean success", () => {
  const cut = parseDiagnostics({ log: [...HEAD, ...INJECTED.slice(0, 8)].join("\n") });
  assert.deepEqual([cut.result, cut.summary.severity, cut.summary.status], ["unknown", "error", "This attempt did not finish"], "INJECT_OK is the injector's RESULT, not the loader's");
  const waiting = parseDiagnostics({ log: firstInsert("CORE=READY", [], null) });
  assert.deepEqual([waiting.summary.severity, waiting.summary.status], ["warning", "Core ready, but log.txt stops early"]);
  const crashed = parseDiagnostics({ log: firstInsert("", [], "RBP_PID_CHANGED_CHECK_LOG"), extendrrLog: coreLog(414_200) });
  assert.deepEqual([crashed.coreReady, crashed.summary.severity], [false, "error"]);
  assert.match(exportBugReport(crashed), /Core ready: \*\*not confirmed\*\*/);
});

test("a Beat FX choice that failed is not reported as a failed load", () => {
  const report = parseDiagnostics({ log: firstInsert("CORE=READY", ["MODULE rrfx ON"], "REQUEST_NOT_PICKED_UP") });
  assert.deepEqual([report.coreReady, report.summary.severity], [true, "warning"]);
  assert.match(report.summary.status, /^Loaded; the Beat FX choice/);
  assert.match(parseDiagnostics({ log: [...HEAD.slice(0, 5), "RESULT=RRFX_SELECT_INVALID_USE_1_TO_8_OR_A_NAME"].join("\n") }).summary.status, /^Load stopped/);
});

test("bug 3: MODULE <name> and later NOT STARTED is parsed as a failure", () => {
  const extendrrLog = coreLog(414_200, { modules: [
    "MODULE rrfx ON", "MODULE wave REFUSED (player left stock for this module)", "MODULE observe and later NOT STARTED: more than 16 modules",
  ] });
  const report = parseDiagnostics({ log: firstInsert("CORE=READY"), extendrrLog });
  assert.equal(report.latestModules.observe.state, "NOT STARTED");
  assert.equal(report.latestModules.observe.andLater, true);
  assert.equal(report.latestModules.wave.state, "REFUSED");
  assert.deepEqual([report.summary.severity, report.summary.status], ["error", "2 modules refused or not started"]);
  assert.match(exportBugReport(report), /observe.*NOT STARTED \(and later modules\)/);
});

test("injection alone is not readiness; only formats the source emits are parsed", () => {
  const injected = parseDiagnostics({ log: "RRMODS=1.1.0 BUILD=v1.1.0\nRESULT=INJECT_OK handle=1\nRESULT=LOADED\n" });
  assert.deepEqual([injected.injection.ok, injected.coreReady, injected.summary.severity], [true, false, "error"]);
  const report = parseDiagnostics({ log: "FIRMWARE=2.00\nHARDWARE=XDJ-XZ\nCORE=READY_OR_NOT\n" });
  assert.deepEqual([report.firmware, report.coreReady, "hardware" in report], ["unknown", false, false]);
});

test("the loader's explicit states keep injection separate from core readiness", () => {
  const header = "EXTENDRR=1.2.0 BUILD=v1.2.0-test14\nRBP_IDENTITY=OK\n";
  const first = parseDiagnostics({ log: `${header}LOADER_STATE=FIRST_INJECTION\nINJECTOR_RC=0\nCORE_STATE=READY\nCORE=READY\nRESULT=LOADED\n` });
  assert.deepEqual([first.result, first.loader.loaderCore, first.coreReady, first.summary.status], ["LOADED", "ready", true, "Loaded; core ready"]);

  const notConfirmed = parseDiagnostics({ log: `${header}LOADER_STATE=FIRST_INJECTION\nINJECTOR_RC=0\nCORE_STATE=NOT_CONFIRMED\nRESULT=INJECTED_CORE_NOT_CONFIRMED\n` });
  assert.equal(resultKind(notConfirmed.result), "loaded");
  assert.deepEqual([notConfirmed.coreNotConfirmed, notConfirmed.coreReady, notConfirmed.summary.severity], [true, false, "error"]);
  assert.match(describeResult(notConfirmed.result), /did not report ready/);

  const unknown = parseDiagnostics({ log: `${header}LOADER_STATE=FIRST_INJECTION\nINJECTOR_RC=0\nCORE_STATE=UNKNOWN\nCORE=UNKNOWN\nRESULT=INJECTED_CORE_UNKNOWN\n` });
  assert.deepEqual([unknown.coreUnknown, unknown.coreReady, unknown.summary.severity], [true, false, "error"]);
  assert.match(unknown.summary.status, /Core readiness not confirmed/);

  const already = parseDiagnostics({ log: `${header}UILIB=ALREADY_LOADED\nLOADER_STATE=ALREADY_LOADED\nCORE_STATE=UNKNOWN\nRESULT=ALREADY_LOADED_CORE_UNKNOWN\n` });
  assert.deepEqual([already.alreadyLoaded, already.coreUnknown, already.summary.severity], [true, true, "warning"]);
  assert.equal(already.summary.status, "Already loaded; core readiness is unknown");

  const alreadyReady = parseDiagnostics({ log: `${header}UILIB=ALREADY_LOADED\nLOADER_STATE=ALREADY_LOADED\nCORE_STATE=READY\nCORE=READY\nRESULT=ALREADY_LOADED\n` });
  assert.deepEqual([alreadyReady.alreadyLoaded, alreadyReady.coreReady, alreadyReady.summary.status], [true, true, "Already loaded; core ready"]);
});

test("real re-insert sequences say already loaded, while INJECTED/ALREADY_LOADED markers alone do not", () => {
  // The loader logs these two only after a successful injector return; they
  // are not core evidence. A log ending here is an unfinished attempt.
  const injected = parseDiagnostics({ log: [...HEAD, ...INJECTED].join("\n") });
  assert.deepEqual([injected.injection.ok, injected.coreReady, injected.summary.status], [true, false, "This attempt did not finish"]);
  const bare = parseDiagnostics({ log: [...HEAD, "UILIB=ALREADY_LOADED", "LOADER_STATE=ALREADY_LOADED", "RESULT=ALREADY_LOADED"].join("\n") });
  assert.deepEqual([bare.alreadyLoaded, bare.coreReady, bare.summary.severity], [true, false, "info"]);
  assert.match(bare.summary.status, /^Already loaded earlier this boot/);

  // A real re-insert has LOADER_STATE and CORE_STATE (autoexec.in.sh), and
  // the core log's marker is a normal "<ms> tid=<tid> CORE_READY" line.
  for (const [coreState, severity, status] of [
    ["READY", "ok", "Already loaded; core ready"],
    ["UNKNOWN", "warning", "Already loaded; core readiness is unknown"],
    ["NOT_CONFIRMED", "error", "Already loaded; the core did not report ready"],
  ]) {
    const report = parseDiagnostics({ log: reinsert("900.00", { coreState }) });
    assert.deepEqual([report.alreadyLoaded, report.coreReady, report.summary.severity, report.summary.status], [true, coreState === "READY", severity, status]);
  }
  const withCore = parseDiagnostics({ log: reinsert("900.00"), extendrrLog: coreLog(414_200, { last: 870_000 }) });
  assert.equal(withCore.core.coreEvidence.raw, "414290 tid=812 CORE_READY");
  assert.deepEqual([withCore.coreReady, withCore.summary.status], [true, "Already loaded; core ready"]);
  // The marker without its real time/thread prefix is not a core log line.
  const bareMarker = parseDiagnostics({ extendrrLog: "1000 tid=1 extendrr v1 (v1) loaded pid=1\nCORE_READY\n" });
  assert.equal(bareMarker.coreReady, false);
});

test("a loader log that stops at INJECTING= records the attempt, not success", () => {
  const report = parseDiagnostics({ log: [...HEAD, "INJECTING=extendrr_v1.1.0.so"].join("\n") });
  assert.deepEqual([report.injection.attempted, report.injection.ok, report.result, report.coreReady], [true, false, "unknown", false]);
  assert.deepEqual([report.summary.severity, report.summary.status], ["error", "This attempt did not finish"]);
});

test("E05: the settings the player received come from the loader's SETTING lines", () => {
  const report = parseDiagnostics({
    log: firstInsert("CORE=READY").replace("RBP_IDENTITY", "REQUESTED_TYPE=7(Spiral)\nRBP_IDENTITY"),
    extendrrLog: coreLog(414_200, { more: ["SETTINGS_CHANGED"] }),
  });
  assert.deepEqual(report.settings.map((item) => item.setting), ["rrfx = on", "menu = on"]);
  assert.equal(report.requestedType.value, "7(Spiral)");
  assert.equal(report.settingsChanged, 1);
  const markdown = exportBugReport(report);
  assert.match(markdown, /## Settings the loader copied\n\n- rrfx = on\n- menu = on\n- Beat FX asked for: 7\(Spiral\)/);
});

const SIMULATED = fs.readFileSync(new URL("./fixtures/simulator-rrmods_log.txt", import.meta.url), "utf8");

test("a simulated log reads as a normal start, labelled as the simulator", () => {
  const report = parseDiagnostics({ extendrrLog: SIMULATED, origin: "simulator" });
  assert.deepEqual([report.simulated, report.coreReady, report.summary.severity, report.summary.status], [true, true, "ok", "Simulated: core ready"]);
  assert.ok(report.summary.message.includes(SIMULATOR_LABEL));
  assert.deepEqual(Object.fromEntries(Object.values(report.latestModules).map((m) => [m.name, m.state])),
    { rrfx: "ON", colorfx: "ON", wave: "ON", menu: "ON", mixer: "OFF", stemprobe: "OFF" });
  assert.deepEqual(report.issues, [], "module states and CORE_READY are not issues");
});

test("a simulated log has no loader, injection, firmware, CPU or RAM lines, and says so", () => {
  const report = parseDiagnostics({ log: "RESULT=RBP_IDENTITY_REFUSED\n", extendrrLog: SIMULATED, origin: "simulator" });
  assert.equal(report.loader.lines.length, 0, "a loader log never mixes with a simulated one");
  assert.equal(shown(report, report.firmware), NOT_SIMULATED);
  assert.equal(shown(report, report.memory.value), NOT_SIMULATED);
  assert.equal(shown(report, report.version), "1.1.0", "what the log does say is kept");
  const markdown = exportBugReport(report);
  assert.match(markdown, /From Studio's emulator \(simulated player\)/);
  assert.match(markdown, /Injection succeeded: \*\*not part of a simulated log\*\*/);
  for (const title of ["Firmware identity", "CPU", "Memory"]) assert.match(markdown, new RegExp(`### ${title}\\n\\nnot part of a simulated log`));
  assert.match(markdown, /- log\.txt: not part of a simulated log/);
  assert.doesNotMatch(markdown, /RBP_IDENTITY=OK only matches/);
  const player = parseDiagnostics({ extendrrLog: SIMULATED });
  assert.equal(shown(player, player.firmware), "unknown", "the same lines from a player stay unknown where the log is silent");
  assert.match(exportBugReport(player), /Injection succeeded: \*\*unknown\*\*/);
});

test("C08: a shortened simulator log says it is incomplete and keeps its boot lines", () => {
  const lines = SIMULATED.trimEnd().split("\n");
  const extendrrLog = [...lines.slice(0, 8), "# studio: 1200 lines omitted", ...lines.slice(8)].join("\n");
  const report = parseDiagnostics({ extendrrLog, origin: "simulator" });
  assert.equal(report.core.omitted, 1200);
  assert.equal(report.coreReady, true);
  assert.equal(report.summary.severity, "warning", "an incomplete log is never a clean ok");
  assert.match(report.notes.join(" "), /incomplete: the emulator left out 1200 lines/);
  assert.match(exportBugReport(report), /Limit: This log is incomplete/);
  assert.equal(parseDiagnostics({ extendrrLog: "# studio: 1 line omitted\n", origin: "simulator" }).core.omitted, 1);
});

test("a player log that reached the core's 8 MB limit says later events are missing", () => {
  const filler = "500000 tid=9 DIAG select display on stat=0x1\n".repeat(190_000);
  const report = parseDiagnostics({ extendrrLog: `${coreLog(414_200)}\n${filler}` });
  assert.equal(report.summary.severity, "warning");
  assert.match(report.notes.join(" "), /reached its limit/);
});
