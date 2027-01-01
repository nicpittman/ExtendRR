/*
 * ExtendRR Studio: the Diagnose section. Drop the folder ExtendRR_LOG or any one log, and it opens as a story on a time line: what was on
 * the screen, the songs, every key, what was changed, messages, tests, the processor (js/story/). Studio's emulator hands its
 * log over in the same way. The part for support (diagnostics-loading.js, diagnostics-report.js) is at the end of the page.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { anonymisedCopy } from "./diagnostics-anonymise.js";
import { download, h } from "./dom.js";
import { dropZone, droppedFiles, fileButton, takeDrops } from "./files.js";
import { sourceLines } from "./diagnostics-lines.js";
import { showLoading } from "./diagnostics-loading.js";
import { MAX_LOG_BYTES, parseDiagnostics } from "./diagnostics-parse.js";
import { exportBugReport } from "./diagnostics-report.js";
import { describeResult, readmeResults } from "./diagnostics-rules.js";
import { readFalls, since } from "./diagnostics-words.js";
import { loadReadme } from "./repo-files.js";
import { lasted } from "./story/look.js";
import { demoLog } from "./story/made-up.js";
import { logsIn, readChoice, textOf } from "./story/open-files.js";
import { pair, sessionOf } from "./story/pair.js";
import { storyReport } from "./story/report.js";
import { readStory } from "./story/story.js";
import { runView } from "./story/view-run.js";
import { compareView } from "./story/view-top.js";

const NO_LOG = "No ExtendRR log found. Choose the folder ExtendRR_LOG on the stick, or one .txt file from it.", MAX_SESSION = 16 << 20, HEAD = 64 << 10, MOST_SHOWN = 1 << 20;
const option = (value, text) => h("option", { value: String(value), text });
/** The part for support reads so much: the first lines (version, modules) and the end. */
const enough = (text) => (text.length <= MAX_LOG_BYTES ? text : `${text.slice(0, HEAD)}\n${text.slice(HEAD - MAX_LOG_BYTES + 1)}`);

/**
 * Mount Diagnose. openSession({ name, at, files }) shows a Telemetry session at a time of the log's clock.
 * Returns { element, getReport, getStory, loadLog, openFiles, destroy }. loadLog(text, { source: "simulator" | "player" | "example", name,
 * at, session }) shows a log handed over by Studio: at = ms on the log's own clock, session: Telemetry has its session open.
 */
export function mountDiagnostics(container, { openSession = null } = {}) {
  if (!container) throw new Error("mountDiagnostics requires a browser container.");
  let revision = 0, found = null, now = null, report = null, shown = null, markdown = "", copy = null;
  // The README's RESULT table; without it the log's own evidence still explains the code.
  const rows = loadReadme().then(readmeResults, () => []);

  /* ---- opening: a drop, the folder, or files ---- */
  const chosen = (files) => openFiles(files.map((file) => ({ path: file.webkitRelativePath || file.name, file })));
  const drop = dropZone("Drop the folder ExtendRR_LOG here, or any log file", "The log stays on this computer. The folder is on the ExtendRR stick (RRMODS_LOG on an older stick).",
    fileButton("Choose the folder ExtendRR_LOG", chosen, { kind: "primary", folder: true }), fileButton("Choose files", chosen, { accept: ".txt,.log,.rrt,text/plain", multiple: true }),
    h("button", { type: "button", class: "button secondary st-example", onclick: () => loadLog(demoLog(), { source: "example" }) }, "See an example"));
  const select = (label, onchange) => h("select", { "aria-label": label, onchange });
  const which = select("Log file", () => open(Number(which.value))), runs = select("Power-on", () => show(Number(runs.value))), other = select("Compare with another log", () => against(other.value));
  const pick = (name, node) => h("label", { class: "st-pick" }, h("span", { text: name }), node), pickLog = pick("Log", which), pickRun = pick("Power-on", runs), pickOther = pick("Compare with", other);
  const telemetry = h("button", { type: "button", class: "button secondary st-to-session", onclick: () => openSession({ name: now.run.session.file, at: shown?.at() ?? now.run.began, files: found.files }) }, "Your mixes");
  const bar = h("div", { class: "st-bar" }, pickLog, pickRun, pickOther, telemetry), status = h("p", { class: "status-line st-status", "aria-live": "polite" }), meter = h("progress", { max: 1, value: 0, "aria-label": "Reading the log" });
  const story = h("div", { class: "st-body" }), versus = h("div", { "aria-live": "polite" });

  /* ---- for support ---- */
  const summary = h("section", { class: "result-panel", "aria-label": "Result", "data-extendrr-summary": "" }), preview = h("pre", { "data-extendrr-bug-report-preview": "" });
  const save = h("button", { type: "button", class: "button secondary", onclick() { if (report) download(report.simulated ? "extendrr-emulator-report.md" : "extendrr-bug-report.md", markdown, "text/markdown;charset=utf-8"); } }, "Save the report");
  const loading = h("details", { class: "st-fold" }, h("summary", { text: "Start: modules, settings, lines to check" }), summary);
  const sending = h("details", { class: "st-fold" }, h("summary", { text: "Report to share" }), h("p", { text: "Studio removes the song names, lists and paths it finds. Read the report before you share it. Studio sends nothing." }), save, preview);
  const copyState = h("p", { class: "status-line", "aria-live": "polite" }), copyText = h("pre", { tabindex: "0", hidden: true, "aria-label": "The copy without names", "data-anonymised-preview": "" });
  const copySave = h("button", { type: "button", class: "button secondary", hidden: true, onclick() { if (copy) download("extendrr-logs-without-names.zip", copy.bytes, "application/zip"); } }, "Save the copy (.zip)");
  const copyMake = h("button", { type: "button", class: "button secondary", onclick: () => makeCopy() }, "Make the copy");
  const copying = h("details", { class: "st-fold", "data-anonymise-logs": "" }, h("summary", { text: "All logs without names, to share" }),
    h("p", { text: "A copy of every log that is open here. The texts that ExtendRR writes, times and numbers stay. Names of songs, lists and files become Song_1, Name_2, File_3. Telemetry sessions and pictures are left out." }),
    h("p", { text: "Read the copy before you share it. Studio sends nothing." }), h("div", { class: "button-row" }, copyMake, copySave), copyState, copyText);
  const support = h("div", { class: "st-support" }, loading, sending, copying);
  const root = h("section", { class: "st", "data-extendrr-diagnostics": "" }, drop, bar, status, meter, story, versus, support);

  const quiet = () => { for (const node of [bar, meter, support]) node.hidden = true; };
  function forget() { shown?.destroy(); shown = null; story.replaceChildren(); versus.replaceChildren(); }
  function dropCopy() { copy = null; copyMake.disabled = false; copySave.hidden = copyText.hidden = true; copyText.textContent = copyState.textContent = ""; }
  async function makeCopy() {
    const mine = revision, logs = []; dropCopy(); copyMake.disabled = true; copyState.textContent = "Reading the logs.";
    try {
      const own = new Set(found.choices.flatMap((c) => c.text === undefined ? [c.log, ...(c.parts ?? [c.core])] : []).filter(Boolean));
      for (const { path, file } of own) logs.push({ path, text: await textOf(file) });
      for (const c of found.choices) if (c.text !== undefined) logs.push({ path: "extendrr_log.txt", text: c.text });
      const made = anonymisedCopy(logs, await import("./diagnostics-texts.js"), { other: Math.max(0, (found.files?.length ?? own.size) - own.size) });
      if (mine !== revision) return;
      copy = made; copyText.textContent = made.preview.length > MOST_SHOWN ? `${made.preview.slice(0, MOST_SHOWN)}\n(The rest is in the ZIP.)` : made.preview;
      copySave.hidden = copyText.hidden = false; copyState.textContent = `${made.files.length} log${made.files.length === 1 ? "" : "s"}. Read the copy, then save it.`;
    } catch (error) { if (mine === revision) copyState.textContent = `The copy could not be made: ${error.message}`; }
    finally { if (mine === revision) copyMake.disabled = false; }
  }
  /** A result never stays on the page next to files it was not made from. */
  function clear() { revision++; now = null; report = null; quiet(); forget(); dropCopy(); status.textContent = ""; }
  function fail(text) { clear(); drop.classList.remove("is-small"); status.textContent = text; return null; }

  async function storyOf(core, mine) {
    meter.value = 0; const slow = setTimeout(() => { if (mine === revision) { meter.hidden = false; status.textContent = "Reading the log."; } }, 250);
    try { return await readStory(core, { onProgress: (share) => { if (mine !== revision) throw new DOMException("another log was opened", "AbortError"); meter.value = share; } }); }
    finally { clearTimeout(slow); if (mine === revision) { meter.hidden = true; status.textContent = found.said ?? ""; } }
  }

  async function open(nr, { at = null } = {}) {
    clear(); const mine = revision, choice = found.choices[nr], stale = () => mine !== revision;
    try {
      const { log, core } = await readChoice(choice); if (stale()) return null;
      const crash = found.crash && !choice.crash ? await textOf(found.crash.file).catch(() => "") : ""; if (stale()) return null;
      const read = core.trim() ? await storyOf(core, mine) : { runs: [], raw: () => "", lines: 0 }; if (stale()) return null;
      const parsed = parseDiagnostics({ log: enough(log), extendrrLog: enough(core), origin: found.origin === "simulator" ? "simulator" : "player" });
      const resultText = parsed.loader.lines.length ? describeResult(parsed.result, { attempt: parsed.loader, rows: await rows }) : ""; if (stale()) return null;
      report = parsed; now = { nr, choice, read, resultText, crash, run: null };
      showLoading(summary, report, resultText, crash); summary.hidden = support.hidden = bar.hidden = false; drop.classList.add("is-small"); status.textContent = found.said ?? "";
      which.replaceChildren(...found.choices.map((c, i) => option(i, c.label))); which.value = String(nr); pickLog.hidden = found.choices.length < 2;
      runs.replaceChildren(...read.runs.map((r, i) => option(i, `${i + 1} of ${read.runs.length}, ${lasted(r.to)}`))); pickRun.hidden = read.runs.length < 2;
      loading.open = parsed.summary.severity === "error" || !read.runs.length;
      const wanted = at === null ? -1 : read.runs.findLastIndex((r) => r.began <= at && r.to >= at);
      if (read.runs.length) await show(wanted >= 0 ? wanted : read.runs.length - 1, at);
      else { telemetry.hidden = pickOther.hidden = true; writeReport([]); }
      return report;
    } catch (error) { return stale() ? null : fail(error.message); }
  }
  function writeReport(lines) { markdown = exportBugReport(report, { resultText: now.resultText, story: lines }); preview.textContent = markdown; }

  /** Names and exact playing times, when the folder has the Telemetry session of this run. */
  async function names(run) {
    if (run.paired || !found.sessions.length) return;
    const sessions = []; for (const { name, file } of found.sessions) if (file.size && file.size < MAX_SESSION) sessions.push({ name, bytes: new Uint8Array(await file.arrayBuffer()) });
    const own = sessionOf(run, sessions); if (own) { pair(run, own); run.session = { file: own.name, records: own.read.n }; }
  }

  /* ---- one power-on on the page ---- */
  async function show(nr, at = null) {
    forget(); const run = now.run = now.read.runs[nr], mine = revision; runs.value = String(nr);
    try { await names(run); } catch { /* a file that went away: the log stands alone */ } if (mine !== revision || now.run !== run) return;
    writeReport(storyReport(run));
    telemetry.hidden = !openSession || !run.session || !(found.telemetry || run.paired);
    const others = [...now.read.runs.map((r, i) => [`r${i}`, `Power-on ${i + 1} of this log`, i !== nr]), ...found.choices.map((c, i) => [`c${i}`, c.label, i !== now.nr && !c.crash && Boolean(c.core)])].filter((x) => x[2]);
    other.replaceChildren(option("", "nothing"), ...others.map(([value, text]) => option(value, text))); pickOther.hidden = !others.length;
    shown = runView(story, run, { raw: now.read.raw, at, notice: crashNotice(run) });
  }
  /** crash.txt is one for all starts: it is only worth a word when this run does not have the crash itself. */
  function crashNotice(run) {
    const falls = now.crash ? readFalls([], sourceLines(now.crash, "crash.txt")).filter((f) => !run.falls.some((x) => x.t === f.t)) : []; if (!falls.length) return null;
    return h("p", { class: "st-notice" }, `The folder also has crash.txt: ${falls.map((f) => `${f.title.replace(/^The/, "the")} at ${since(f.t)}`).slice(0, 3).join(", ")}. It is not in this log, so it may be from another start. `, h("button", { type: "button", class: "text-link", onclick: () => open(found.choices.findIndex((c) => c.crash)) }, "Open it"));
  }

  async function against(value) {
    versus.replaceChildren(); if (!value) return;
    const mine = revision, nr = Number(value.slice(1)), name = other.selectedOptions[0].textContent;
    try {
      const run = value[0] === "r" ? now.read.runs[nr] : (await storyOf((await readChoice(found.choices[nr])).core, mine)).runs.at(-1); if (mine !== revision || other.value !== value) return;
      if (!run) { versus.replaceChildren(h("p", { class: "st-notice", text: `${name} has no log to compare with.` })); return; }
      versus.replaceChildren(compareView(now.run, run, [found.choices.length > 1 ? now.choice.label : "This log", name])); versus.scrollIntoView({ block: "nearest" });
    } catch (error) { if (mine === revision) status.textContent = error.message; }
  }

  /** files: [{ path, file }] */
  async function openFiles(files) {
    const logs = logsIn(files); if (!logs.choices.length) return fail(files.length ? NO_LOG : "This file is empty.");
    found = { ...logs, origin: "player", files: files.map(({ file }) => file) }; return open(0);
  }
  function loadLog(given, { source = "simulator", name = "", at = null, session = false } = {}) {
    const text = String(given ?? ""), lines = text.split("\n").filter((line) => line.trim()).length;
    const said = source === "simulator" ? `Using the log from Studio's emulator (${lines} lines). Choose a log to check a player instead.` : source === "example" ? "An example: a made-up evening with songs that do not exist." : name ? `${name}, opened from DJ Telemetry.` : "";
    found = { choices: [{ label: name || "The log", log: null, core: null, text }], crash: null, sessions: [], files: [], origin: source, telemetry: session, said };
    return open(0, { at });
  }

  /* ---- a drop anywhere on the page ---- */
  const undrop = takeDrops(drop, container.closest(".view") ?? root, async (transfer) => { try { await openFiles(await droppedFiles(transfer)); } catch (error) { fail(`The file could not be read: ${error.message}`); } });

  quiet(); container.append(root);
  return { element: root, getReport: () => report, getStory: () => now?.run ?? null, loadLog, openFiles, destroy() { clear(); undrop(); root.remove(); } };
}
