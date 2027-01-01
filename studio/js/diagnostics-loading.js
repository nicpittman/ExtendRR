/*
 * ExtendRR Studio: Diagnose, the part for support: how ExtendRR was loaded, which modules and settings, the player's own tests, which
 * lines need a look, and the raw files. What happened afterwards is the story (js/story/). Built from parseDiagnostics().
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { el, routeLink } from "./dom.js";
import { FIRST_LIMITS, playerLimits } from "./player-limits.js";
import { sourceLines } from "./diagnostics-lines.js";
import { doingRows, readFalls } from "./diagnostics-words.js";
import { groupIssues } from "./diagnostics-rules.js";
import { NOT_SIMULATED, SIMULATOR_LABEL, UNKNOWN, moduleRefused, moduleStarted, shown } from "./diagnostics-parse.js";
import { testRows } from "./diagnostics-tests.js";

const MAX_EVIDENCE = 24;
const COLLECT = "A failed start saves its log on the stick at once, in the newest ExtendRR_LOG/attempt-N folder. "
  + "To collect the log of a good start, insert the stick again, wait 10 seconds, then remove it.";
const LEVELS = { error: "Failed", warning: "Check", unrecognised: "Not recognised", note: "Note" };

function reasonText(report, refused) {
  const look = report.summary.severity === "warning" && report.issues.some((issue) => issue.level === "warning" || issue.level === "error");
  const some = refused.length ? " Some modules did not start." : look ? " Check the lines listed below." : "";
  if (report.simulated) return report.coreReady ? `The simulated ExtendRR core started.${some}` : "This simulated log does not show the core starting.";
  if (report.coreReady) return `The logs show the ExtendRR core started.${some}`;
  if (report.alreadyLoaded) return "ExtendRR was already loaded this boot. The loader copied the settings again.";
  if (report.unproven) return "One log shows a core start, but not that it belongs to this attempt.";
  if (report.injection.ok) return "The loader reported injection, but core startup is not confirmed. Add extendrr_log.txt from the same attempt folder.";
  return "These logs do not confirm startup.";
}

function nextText(report, refused) {
  if (report.simulated) return "This shows what the ExtendRR C code did in the emulator. To check a player, open the logs from its USB stick.";
  if (refused.length) return "Check the module lines above before you use ExtendRR in a set.";
  if (report.link?.status === "different") return "Open log.txt and extendrr_log.txt from the same attempt folder, the one with the highest number.";
  if (report.coreReady || report.alreadyLoaded) return `If a feature misbehaved, save a report with the controls you used and when it happened. ${COLLECT}`;
  return `Check the firmware and the files on the stick in Install. ${COLLECT}`;
}

const place = (entry) => `${entry.source}:${entry.line}`;

/** Lines that need attention, one row per meaning, with the newest line as it stands in the log. */
function issueList(report) {
  const groups = groupIssues(report.issues);
  if (!groups.length) return el("p", { text: "No problem lines found in these logs. There can still be problems that the log does not show." });
  return el("ul", { class: "result-issues" }, groups.map(({ level, meaning, count, last }) => el("li", { dataset: { level } }, [
    el("strong", { text: LEVELS[level] }), ` ${meaning}${count > 1 ? ` ${count} lines, the last one:` : ""}`,
    el("code", { text: `${place(last)} ${last.raw.trim()}` }),
  ])));
}

/** Full check and the other tests of the player, as this log has them; nothing when none was run. */
function testsView(report) {
  const rows = testRows(report.tests);
  if (!rows.length) return [];
  return [
    el("h4", { text: "Tests made on the player" }),
    el("ul", { class: "result-issues result-tests" }, rows.map(({ level, title, text, evidence }) => el("li", { dataset: { level } }, [
      el("strong", { text: title }), ` ${text}`, el("code", { text: place(evidence) }),
    ]))),
  ];
}

/** Settings the loader wrote down: the only proof of which ExtendRR.txt the player received. */
function settingsView(report) {
  if (report.simulated || !report.loader.lines.length) return null;
  const { settings, requestedType, settingsChanged } = report;
  const lines = settings.map(({ setting }) => setting);
  return el("details", {}, [
    el("summary", { text: settings.length ? `Settings the player received (${settings.length} ${settings.length === 1 ? "line" : "lines"})` : "Settings the player received: none in this log" }),
    settings.length ? el("pre", { text: lines.join("\n") }) : el("p", { text: "The loader writes one SETTING line for each setting it copied. This log has none." }),
    [FIRST_LIMITS.lines, playerLimits().lines].includes(lines.length) ? el("p", { text: `Exactly ${lines.length} lines: some versions copy no more than that, so later lines in ExtendRR.txt may not have been used.` }) : null,
    requestedType ? el("p", { text: `Beat FX asked for on insertion: ${requestedType.value}.` }) : null,
    settingsChanged ? el("p", { text: `The running core picked up changed settings ${settingsChanged} time${settingsChanged === 1 ? "" : "s"}.` }) : null,
  ]);
}

/** What fell, and how sound, screen, processor and memory were, in plain words; nothing when the log does not say. */
function wordsView(report, crashNote) {
  const list = (title, rows) => (rows.length ? [
    el("h4", { text: title }),
    el("ul", { class: "result-issues" }, rows.map((row) => el("li", { dataset: { level: row.level } }, [el("strong", { text: row.title }), ` ${row.text}`, el("code", { text: place(row.evidence) })]))),
  ] : []);
  const own = report.link?.status === "different" ? [] : report.core.entries;
  const falls = readFalls(own, sourceLines(crashNote, "crash.txt"));
  return [...list("Screens and programs that stopped", falls.filter(({ inLog }) => inLog)),
    ...list("Also in crash.txt, not in this log: it can be from another start", falls.filter(({ inLog }) => !inLog)),
    ...list("State of the player", report.simulated ? [] : doingRows(own))];
}

function rawView(report) {
  const raw = el("details", {}, el("summary", { text: report.simulated ? "View the simulated log" : "View the complete files" }));
  raw.addEventListener("toggle", () => {
    if (!raw.open || raw.childElementCount > 1) return;
    for (const source of report.sources) {
      if (source.lines.length) raw.append(el("h4", { text: source.source }), el("pre", { class: "raw-log", text: source.raw }));
    }
  });
  return raw;
}

/** Fills the panel `summary` from a report. crashNote: the text of crash.txt, when the folder has one. */
export function showLoading(summary, report, resultText, crashNote = "") {
  const modules = Object.values(report.latestModules);
  const active = modules.filter(moduleStarted);
  const refused = modules.filter(moduleRefused);
  const other = modules.filter((module) => !moduleStarted(module) && !moduleRefused(module) && !["OFF", "LEFT OUT"].includes(module.state));
  const leftOut = modules.filter(({ state }) => state === "LEFT OUT");
  const describe = ({ name, state, andLater }) => `${name} · ${state}${andLater ? " (and later modules)" : ""}`;
  const evidenceText = [
    `CORE_READY: ${report.coreReady ? "found" : report.unproven ? "found, but not tied to this attempt" : "not confirmed"}`,
    `INJECT_OK: ${report.injection.ok ? "found" : shown(report, "not confirmed")}`,
    `Version ${report.version} · build ${report.build} · firmware ${shown(report, report.firmware)}`,
    ...(report.link ? [`log.txt and extendrr_log.txt: ${report.link.status === "same" ? "same start" : report.link.status === "different" ? "different starts" : "cannot compare"} (${report.link.reason.replace(/\.$/, "")})`] : []),
    ...(report.simulated ? [`log.txt, CPU and RAM: ${NOT_SIMULATED}`] : []),
    ...report.results.map((entry) => `${place(entry)} RESULT=${entry.value}`),
    ...report.issues.slice(-MAX_EVIDENCE).map((entry) => `${place(entry)} ${entry.raw.trim()}`),
  ];
  summary.hidden = false;
  summary.dataset.severity = report.summary.severity;
  summary.dataset.origin = report.origin;
  summary.replaceChildren(...[
    el("h3", { text: report.summary.status }),
    report.simulated ? el("p", { class: "result-origin", text: SIMULATOR_LABEL }) : null,
    el("p", { text: reasonText(report, refused) }),
    resultText ? el("p", { class: "result-code" }, [el("code", { text: report.result === UNKNOWN ? "No RESULT" : `RESULT=${report.result}` }), ` ${resultText}`]) : null,
    ...report.notes.map((note) => el("p", { class: "result-limit", text: note })),
    ...wordsView(report, crashNote),
    el("h4", { text: "Modules" }),
    el("p", { text: active.length ? active.map(describe).join(", ") : "No loaded modules recorded." }),
    el("p", { text: refused.length ? refused.map(describe).join(", ") : "No module refusals recorded." }),
    leftOut.length ? el("p", { text: `Not included (leave_out): ${leftOut.map(({ name }) => name).join(", ")}.` }) : null,
    other.length ? el("p", { text: `Other states: ${other.map(describe).join(", ")}` }) : null,
    ...testsView(report),
    el("h4", { text: "Lines to check" }),
    issueList(report),
    el("h4", { text: "Next steps" }),
    el("p", { text: nextText(report, refused) }),
    el("p", {}, [routeLink("Prepare or repair the stick in Install →", "install"), " · ", routeLink("Read troubleshooting →", "learn/manual/troubleshooting")]),
    settingsView(report),
    el("details", {}, [el("summary", { text: "Evidence and result codes" }), el("pre", { text: evidenceText.join("\n") })]),
    rawView(report),
  ].filter(Boolean));
}
