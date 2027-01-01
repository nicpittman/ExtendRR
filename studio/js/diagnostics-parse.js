/*
 * ExtendRR Studio: Diagnose's log parser. Reads the newest loader attempt and the
 * newest core start, decides whether they belong together
 * and sums up what they prove. Pure, so Node tests run
 * it. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * log.txt is written by the loader (source/src/loader/autoexec.in.sh) and
 * includes the injector's output (source/src/loader/rbp_inject.c).
 * extendrr_log.txt is written by the core (source/src/core/xrr_core.c, xrr_log).
 * Every pattern below matches a format those files emit; an absent line is
 * reported as unknown, never as success. Studio's simulator writes the same
 * extendrr_log.txt format. A simulated log (origin "simulator") has no loader,
 * injection, firmware, CPU or RAM lines; those read as "not part of a
 * simulated log", not as missing evidence.
 */
import { findIssues, resultKind } from "./diagnostics-rules.js";
import { UNKNOWN, omittedLines, proof, rawText, reachedCap, sourceLines, splitStarts } from "./diagnostics-lines.js";
import { readTelemetry } from "./diagnostics-telemetry.js";
import { readTests } from "./diagnostics-tests.js";

const CLOCK_SLACK_MS = 5_000;
/** The loader injects within this time of its UPTIME line, even on a slow stick. */
const INJECT_WINDOW_MS = 180_000;
/** The core writes a MEM line every 60 s, so its copy never ends long before the attempt (xrr_core.c, mem_report). */
const STALE_MS = 150_000;

const minutes = (ms) => `${Math.max(1, Math.round(ms / 60_000))} min`;

/**
 * { status, reason } for one attempt and one core start, or null when either
 * file is missing. "same": the times fit. "different": something contradicts
 * it. "unknown": nothing contradicts it, but nothing proves it either.
 */
function relateLogs(attempt, boot) {
  if (!attempt?.entries.length || !boot?.entries.length) return null;
  const different = (reason) => ({ status: "different", reason });
  const both = (a, b) => a !== null && b !== null && a !== undefined && b !== undefined;
  if (attempt.versionEvidence && boot.versionEvidence && (attempt.version !== boot.version || attempt.build !== boot.build)) {
    return different(`log.txt is from ExtendRR ${attempt.version} (${attempt.build}), extendrr_log.txt from ${boot.version} (${boot.build}).`);
  }
  if (both(attempt.pid, boot.pid) && attempt.pid !== boot.pid) {
    return different(`the player had process number ${attempt.pid} in log.txt and ${boot.pid} in extendrr_log.txt.`);
  }
  const began = boot.loadedMs ?? boot.readyMs;
  if (!both(attempt.uptimeMs, began)) return { status: "unknown", reason: "they have no times to compare." };
  const after = began - attempt.uptimeMs;
  if (attempt.injection.attempted) {
    if (after < -CLOCK_SLACK_MS) return different("the core in extendrr_log.txt started before this attempt.");
    if (after > INJECT_WINDOW_MS) return different(`the core in extendrr_log.txt started ${minutes(after)} after this attempt.`);
  } else {
    if (after > CLOCK_SLACK_MS) return different("the core in extendrr_log.txt started after this attempt.");
    const gap = attempt.uptimeMs - (boot.lastMs ?? attempt.uptimeMs);
    if (gap > STALE_MS && !boot.capped) return different(`extendrr_log.txt ends ${minutes(gap)} before this attempt.`);
  }
  return { status: "same", reason: "the times in both files fit one start." };
}

export { UNKNOWN };
/** What a simulated log cannot contain, in place of "unknown". */
export const NOT_SIMULATED = "not part of a simulated log";
export const SIMULATOR_LABEL = "From Studio's emulator (simulated player).";
export const MAX_LOG_BYTES = 10 * 1024 * 1024;

/* Loader and core lines. */
const LOADER_VERSION = /^(?:EXTENDRR|RRMODS)=(\S+) BUILD=(\S+)/;      // OLD_NAME autoexec.in.sh:131, an attempt's first line
const CORE_VERSION = /^(?:extendrr|rrmod[sx]) v(\S+) \(([^)]+)\) loaded\b(?: pid=(\d+))?/; // xrr_core.c:336, a core start's first line
const UPTIME = /^UPTIME=(\d+(?:\.\d+)?)/;                          // autoexec.in.sh:133
const SETTING = /^SETTING\s+(.*)$/;                                // autoexec.in.sh:140
const REQUESTED_TYPE = /^REQUESTED_TYPE=(.+)$/;                    // autoexec.in.sh:158
const RBP_IDENTITY_OK = /^RBP_IDENTITY=OK$/;                       // autoexec.in.sh:162
const RBP_PID = /^RBP_PID=(\d+)\s*$/;                              // autoexec.in.sh:166
const ALREADY_LOADED = /^UILIB=ALREADY_LOADED$/;                   // autoexec.in.sh:179
const LOADER_STATE = /^LOADER_STATE=(FIRST_INJECTION|ALREADY_LOADED)$/; // autoexec.in.sh: loader state
const INJECTING = /^RBP_INJECT=|^INJECTING=|^INJECTOR_RC=/;               // rbp_inject.c, autoexec.in.sh: last line before the injector
const LOADER_CORE = /^CORE=(READY|UNKNOWN|NOT_CONFIRMED_SEE_(?:extendrr|rrmods)_log)$/ /* OLD_NAME */;
const LOADER_CORE_STATE = /^CORE_STATE=(READY|UNKNOWN|NOT_CONFIRMED)$/; // autoexec.in.sh: core state
const CORE_READY = /^CORE_READY$/;                                 // xrr_core.c: core log line, after its "<ms> tid=<tid> " prefix
const RESULT = /^RESULT=(\S+)/;                                    // autoexec.in.sh:94, rbp_inject.c
const MODULE_STATE = /^MODULE (\S+) (LEFT OUT|[A-Z]+)\b/; // xrr_core.c:344, 348
const MODULE_NOT_STARTED = /^MODULE (\S+) and later NOT STARTED\b/; // xrr_core.c:340
const SETTINGS_CHANGED = /^SETTINGS_CHANGED$/;                     // xrr_core.c:316

const EVIDENCE_GROUPS = Object.freeze({
  identity: /RBP_IDENTITY|LIBDL_IDENTITY|INJECTOR_IDENTITY|UILIB_IDENTITY/,
  core: /CORE_READY|CORE=|CORE_STATE=/,
  results: /^RESULT=/,
  modules: /^MODULE\s/,
  memory: /^MEM\s/,
  cpu: /^CPU(?:_T)?\s/,
  screen: /^(?:SCREEN_STAT|PROF_SCREEN)/,
  audio: /^PROF_(?:AUDIO|XRUN)/,
  cfx: /^CFX_(?:CPU|MEM|STATE)/,
  stems: /^STEMS_(?:CACHE|SYNC|MIX)/,
});

function evidenceGroups(entries) {
  const result = {};
  for (const entry of entries) {
    for (const [key, pattern] of Object.entries(EVIDENCE_GROUPS)) {
      if (pattern.test(entry.text)) (result[key] ||= []).push(proof(entry));
    }
  }
  return result;
}

/** A module line's state in words a reader can trust: REFUSED and NOT STARTED did not start; a new word is kept as written. */
export const moduleStarted = (module) => module.state === "ON" || module.state === "READY";
export const moduleRefused = (module) => module.state === "REFUSED" || module.state === "NOT STARTED";

/** Facts in one start: an attempt from log.txt, or one boot from extendrr_log.txt. */
function readStart({ opened = false, entries = [] } = {}) {
  const start = {
    opened, entries, version: UNKNOWN, build: UNKNOWN, versionEvidence: null, firmware: UNKNOWN, identityEvidence: null,
    uptimeMs: null, pid: null, loadedMs: null, readyMs: null, lastMs: null, capped: false,
    injection: { attempted: false, ok: false, evidence: null }, alreadyLoaded: false,
    loaderCore: null, coreReady: false, coreEvidence: null,
    result: UNKNOWN, results: [], settings: [], requestedType: null, settingsChanged: 0, modules: [], latestModules: {},
  };
  let injectorTalking = false; // the injector prints its own RESULT= lines between RBP_INJECT= and INJECTOR_RC=
  for (const entry of entries) {
    const s = entry.text;
    const find = (pattern) => s.match(pattern);
    const version = find(LOADER_VERSION) || find(CORE_VERSION);
    if (entry.ms !== null) start.lastMs = entry.ms;
    if (version) {
      Object.assign(start, { version: version[1].replace(/^v/, ""), build: version[2], versionEvidence: proof(entry) });
      if (entry.ms !== null) start.loadedMs = entry.ms;
      if (version[3]) start.pid = Number(version[3]);
    }
    if (find(UPTIME)) start.uptimeMs = Number(find(UPTIME)[1]) * 1000;
    if (find(RBP_PID)) start.pid = Number(find(RBP_PID)[1]);
    if (find(RBP_IDENTITY_OK)) Object.assign(start, { firmware: "1.08", identityEvidence: proof(entry) });
    if (find(ALREADY_LOADED)) start.alreadyLoaded = true;
    const loaderState = find(LOADER_STATE);
    if (loaderState) start.alreadyLoaded = loaderState[1] === "ALREADY_LOADED";
    if (find(SETTING)) start.settings.push({ setting: find(SETTING)[1].trim(), ...proof(entry) });
    if (find(REQUESTED_TYPE)) start.requestedType = { value: find(REQUESTED_TYPE)[1], ...proof(entry) };
    if (find(SETTINGS_CHANGED)) start.settingsChanged += 1;
    if (find(INJECTING)) { start.injection.attempted = true; injectorTalking = !s.startsWith("INJECTOR_RC="); }
    const result = find(RESULT);
    if (result) {
      const own = injectorTalking || result[1] === "INJECT_OK";
      start.results.push({ value: result[1], injector: own, ...proof(entry) });
      if (result[1] === "INJECT_OK") start.injection = { attempted: true, ok: true, evidence: proof(entry) };
      else if (own) start.injection.code ??= result[1];      // why the injector gave up: the loader only says INJECT_FAILED
      if (!own) start.result = result[1];
    }
    const core = find(LOADER_CORE);
    if (core) Object.assign(start, { loaderCore: core[1] === "READY" ? "ready" : core[1] === "UNKNOWN" ? "unknown" : "not confirmed", coreReady: core[1] === "READY", coreEvidence: proof(entry) });
    const coreState = find(LOADER_CORE_STATE);
    if (coreState) Object.assign(start, { loaderCore: coreState[1] === "READY" ? "ready" : coreState[1] === "UNKNOWN" ? "unknown" : "not confirmed", coreReady: coreState[1] === "READY", coreEvidence: proof(entry) });
    // The core's marker is only real in extendrr_log.txt, where xrr_log prefixes
    // every line with "<ms> tid=<tid> ". A bare CORE_READY in the loader log is
    // not a format the loader emits and never proves readiness.
    if (entry.source === "extendrr_log.txt" && entry.ms !== null && find(CORE_READY)) {
      Object.assign(start, { coreReady: true, readyMs: entry.ms, coreEvidence: proof(entry) });
    }
    const notStarted = find(MODULE_NOT_STARTED);
    const module = !notStarted && find(MODULE_STATE);
    if (module) start.modules.push({ name: module[1], state: module[2], ...proof(entry) });
    if (notStarted) start.modules.push({ name: notStarted[1], state: "NOT STARTED", andLater: true, ...proof(entry) });
  }
  for (const module of start.modules) start.latestModules[module.name] = module;
  return start;
}

/** Parse one log: its exact text, every line, how many starts it holds, and the facts of the newest one. */
function parseLog(input, source = "log.txt") {
  const raw = rawText(input);
  const lines = sourceLines(raw, source);
  const begins = source === "log.txt" ? (text) => LOADER_VERSION.test(text) : (text) => CORE_VERSION.test(text);
  const starts = splitStarts(lines, begins);
  const current = readStart(starts.at(-1));
  return { ...current, source, raw, lines, starts: starts.length, omitted: omittedLines(lines), issues: findIssues(current.entries) };
}

/**
 * Accept { log, extendrrLog } texts (either may be missing). origin is "player"
 * for files from a USB stick, or "simulator" for Studio's simulated extendrr_log.txt.
 */
export function parseDiagnostics({ log = "", extendrrLog = "", origin = "player" } = {}) {
  const simulated = origin === "simulator";
  const loader = parseLog(simulated ? "" : log, "log.txt");
  const core = parseLog(extendrrLog, "extendrr_log.txt");
  core.capped = !simulated && reachedCap(core.raw);
  const link = relateLogs(loader, core);
  // Evidence from a core log of another start never counts for this attempt. Its exact text can still be read.
  const used = link?.status === "different" ? [loader] : [loader, core];
  const merge = (key) => used.flatMap((source) => source[key]);
  const pick = (key) => used.map((source) => source[key]).findLast((value) => value !== UNKNOWN) ?? UNKNOWN;
  const entries = evidenceGroups(used.flatMap((source) => source.entries));
  const report = {
    origin: simulated ? "simulator" : "player", simulated, sources: [loader, core], loader, core, link, entries,
    version: pick("version"), build: pick("build"), firmware: pick("firmware"),
    versionEvidence: used.map((source) => source.versionEvidence).find(Boolean) ?? null,
    identity: { firmware: pick("firmware"), evidence: used.map((source) => source.identityEvidence).find(Boolean) ?? null },
    injection: loader.injection, alreadyLoaded: loader.alreadyLoaded,
    coreNotConfirmed: loader.loaderCore === "not confirmed", coreUnknown: loader.loaderCore === "unknown",
    result: loader.result, results: merge("results"),
    settings: loader.settings, requestedType: loader.requestedType, settingsChanged: used.includes(core) ? core.settingsChanged : 0,
    modules: merge("modules"), latestModules: Object.assign({}, ...used.map((source) => source.latestModules)),
    issues: merge("issues"), ...readTelemetry(entries), tests: readTests(used.flatMap((source) => source.entries)),
  };
  Object.assign(report, readiness(report, used.includes(core) ? core : null));
  report.notes = notes(report);
  report.summary = summarize(report);
  return report;
}

/** Did the core start in this attempt? Only the attempt's own lines, or a core log shown to be from the same start, say yes. */
function readiness({ loader, link }, core) {
  const kind = resultKind(loader.result);
  const coreLog = Boolean(core?.coreReady);
  if (!loader.entries.length) return { coreReady: coreLog, coreEvidence: core?.coreEvidence ?? null, unproven: false };
  if (kind === "failed" || kind === "unrecognised") return { coreReady: false, coreEvidence: loader.coreEvidence, unproven: false };
  const matched = coreLog && link?.status === "same";
  const coreReady = loader.loaderCore === "ready" || matched;
  return {
    coreReady, coreEvidence: (matched ? core.coreEvidence : null) ?? loader.coreEvidence ?? core?.coreEvidence ?? null,
    unproven: !coreReady && coreLog, // a CORE_READY exists, but nothing ties it to this attempt
  };
}

/** What limits these logs, in plain sentences. Each one keeps the result from reading as a clean "ok". */
function notes({ loader, core, link, simulated }) {
  const out = [];
  if (loader.starts > 1) out.push(`log.txt holds ${loader.starts} attempts. This result is for the last one only.`);
  if (core.starts > 1) out.push(`extendrr_log.txt holds ${core.starts} starts. This result is for the last one only.`);
  if (link?.status === "different") out.push(`These two files are not from the same attempt: ${link.reason} Studio left extendrr_log.txt out of this result. Choose both files from one attempt folder.`);
  if (link?.status === "unknown") out.push("Studio cannot tell if these two files are from the same start, so one does not confirm the other.");
  if (core.entries.length && core.starts > 1 && !core.opened) out.push("The beginning of the last start is not in extendrr_log.txt, so what loaded then is unknown.");
  if (core.omitted) out.push(`This log is incomplete: ${simulated ? "the emulator" : "Studio"} left out ${core.omitted} lines to keep it short. Problems in that part do not show here.`);
  if (core.capped) out.push("This log is incomplete: extendrr_log.txt reached its limit, so ExtendRR stopped writing. Later problems do not show here.");
  return out;
}

function summarize(report) {
  const { loader, core, link, alreadyLoaded } = report;
  const refused = Object.values(report.latestModules).filter(moduleRefused);
  const kind = resultKind(loader.result);
  const hasLoader = loader.entries.length > 0;
  const choiceOnly = kind === "choice";
  const requestOnly = kind === "request";
  const limited = core.omitted > 0 || core.capped || (link && link.status !== "same") || (core.starts > 1 && !core.opened);
  const result = (severity, status) => {
    const caveat = report.simulated ? SIMULATOR_LABEL : "Injection alone does not establish readiness.";
    return { severity, status, ready: report.coreReady, message: `${status}. ${caveat}` };
  };
  if (!hasLoader && !core.entries.length) return result("error", "No log data");
  if (kind === "failed") return result("error", `Load failed: RESULT=${loader.result}`);
  if (kind === "unrecognised") return result("warning", `Result not recognised: RESULT=${loader.result}`);
  if (refused.length) return result("error", `${refused.length} module${refused.length === 1 ? "" : "s"} refused or not started`);
  if (report.coreReady) {
    if (hasLoader && kind === "none") return result("warning", "Core ready, but log.txt stops early");
    if (choiceOnly) {
      return result("warning", alreadyLoaded
        ? "Already loaded; the Beat FX choice is not confirmed"
        : "Loaded; the Beat FX choice is not confirmed");
    }
    if (requestOnly) {
      return result("warning", alreadyLoaded
        ? "Already loaded; the Beat FX request could not be written"
        : "Loaded; the Beat FX request could not be written");
    }
    const levels = new Set(report.issues.map((issue) => issue.level));
    const troubled = limited || levels.has("error") || levels.has("warning") || report.screen.value.over50Ms > 0;
    const severity = troubled ? "warning" : levels.has("unrecognised") ? "info" : "ok";
    if (report.simulated) return result(severity, "Simulated: core ready");
    return result(severity, alreadyLoaded ? "Already loaded; core ready" : "Loaded; core ready");
  }
  if (report.unproven && !alreadyLoaded) return result("warning", "Startup not confirmed: the logs do not prove they belong together");
  if (alreadyLoaded && report.coreUnknown) return result("warning", "Already loaded; core readiness is unknown");
  if (alreadyLoaded && report.coreNotConfirmed) return result("error", "Already loaded; the core did not report ready");
  if (alreadyLoaded && choiceOnly) return result("warning", "Already loaded; the Beat FX choice is not confirmed");
  if (alreadyLoaded && requestOnly) return result("warning", "Already loaded; the Beat FX request could not be written");
  if (alreadyLoaded && kind !== "none") {
    if (link?.status === "same" && core.opened) return result("warning", "Already loaded, but the core never reported ready");
    return result(link ? "warning" : "info", "Already loaded earlier this boot; settings copied");
  }
  if (choiceOnly) return result("error", `Load stopped: RESULT=${loader.result}`);
  if (report.coreNotConfirmed) return result("error", "Core startup not confirmed");
  if (hasLoader && loader.opened && kind === "none") return result("error", "This attempt did not finish");
  return result("error", "Core readiness not confirmed");
}

/** A value for display: "not part of a simulated log" where a simulated log cannot have it, else the value. */
export const shown = (report, value) => (report.simulated && (value === UNKNOWN || value == null) ? NOT_SIMULATED : value);
