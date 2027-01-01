/*
 * ExtendRR Studio, Telemetry: the section. It reads session files on this computer only: nothing is uploaded, and nothing
 * is kept but the dates typed for them (the player's clock is wrong, so a file has none).
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { dropZone, droppedFiles, fileButton, takeDrops } from "../files.js";
import { recall, remember } from "../preferences.js";
import { readSession } from "./session-file.js";
import { analyse } from "./mixes.js";
import { groupParts, joinParts } from "../log-parts.js";
import { keepRun, readLog, runOf, withLog } from "./from-log.js";
import { demoSessions } from "./demo.js";
import { keepRounds, practiceCard, readPractice, roundsIn } from "./practice.js";
import { unique } from "./numbers.js";
import { clock, longDate, monthsText, plural } from "./words.js";
import { viewOne } from "./view-one.js";
import { viewAll } from "./view-all.js";
import { viewLearn } from "./view-learn.js";
import { mixId } from "./review.js";
import { viewReview } from "./view-review.js";

/** The tabs, each one a question. One mix step by step is below them: a mix leads there. */
const TABS = [["one", "Review"], ["learn", "How to improve"], ["all", "How I mix"]];
const DATES = "extendrr-studio-telemetry-dates";
const MAX_LOG = 16 << 20;
/** How it gets here, in the order in which it happens. */
const HOW = [
  ["What is recorded", "Every button, fader, knob and jog wheel movement, with the song, its position and its tempo. No sound."],
  ["Switch it on", "On the player: MENU > Advanced > DJ Telemetry: ON. Or set telemetry = on in ExtendRR.txt. The default is off."],
  ["Save it", "Save log in the menu writes ExtendRR_LOG/session-N.rrt to the ExtendRR stick. The player also saves the session automatically when no deck has played for 30 seconds."],
  ["Open it here", "Insert the stick in this computer and choose the folder ExtendRR_LOG. The logs in this folder show when a test or a game was running."],
  ["Privacy", "The data stays on your stick and in this page. Studio sends nothing and stores only the dates you type. The files contain the names of your songs. Remember this before you share them."],
];
const storedDates = () => { try { return JSON.parse(recall(DATES)) ?? {}; } catch { return {}; } };
const breathe = () => new Promise((done) => setTimeout(done));       // lets the page show how far it is

/** openLog(text, { name, at }): shows a log at a moment of its own clock (Diagnose). makeVideo(files): a session and its log go to Set video. */
export function mountTelemetry(root, { openLog = null, makeVideo = null } = {}) {
  const state = { sessions: [], runs: [], rounds: [], practice: null, demo: false, view: "one", tab: "one", current: 0, review: { mix: null, beside: null }, problems: [], aside: [], shown: null, width: 0 };
  const body = h("div"), below = h("div", { class: "tele-below" }), top = h("div", { class: "tele-top" }), problems = h("div", { role: "status" });
  root.replaceChildren(top, problems, body, below);

  const nameOf = (x) => (x.number === null ? x.name : `Session ${x.number}${/^auto_/i.test(x.name) ? ", saved automatically" : ""}`);
  const mixesOf = (x) => x.changes.filter((c) => c.kind === "mix" && !c.during).length;
  /* By date where every one has a date, else in the order in which the player numbered them. */
  function order() {
    const chosen = state.sessions[state.current], dated = state.sessions.every((x) => x.date), by = (a, b) => (a.number ?? Infinity) - (b.number ?? Infinity) || a.name.localeCompare(b.name);
    state.sessions.sort((a, b) => (dated ? a.date.localeCompare(b.date) : 0) || by(a, b) || 0);
    state.current = Math.max(0, state.sessions.indexOf(chosen));
  }
  function take(list) {
    const { sessions, dropped } = unique([...state.sessions, ...list]);
    state.sessions = sessions; order();
    if (list.length) state.current = Math.max(0, state.sessions.indexOf(list.findLast((x) => sessions.includes(x)) ?? sessions.at(-1)));
    if (dropped) state.aside.push(`${plural(dropped, "file")} ${dropped === 1 ? "is an earlier save" : "are earlier saves"} of an open session. Only the longest one is shown.`);
  }
  const read = (name, bytes, date) => { const number = /(\d+)\.rrt$/i.exec(name); return { ...analyse(readSession(bytes)), name, number: number ? Number(number[1]) : null, date: date ?? "" }; };

  const pathOf = (file) => file.webkitRelativePath || file.name;
  async function open(files, path = pathOf) {
    if (state.demo) { state.sessions = []; state.runs = []; state.rounds = []; state.demo = false; }
    const found = [], dates = storedDates(), sessions = [...files].filter((f) => /\.rrt$/i.test(f.name)), logs = [...files].filter((f) => /log[^/]*\.txt$/i.test(f.name)); state.problems = []; state.aside = [];
    if (!sessions.length) state.problems.push(logs.length ? "The folder has logs, but no session: DJ Telemetry was off, or nothing was saved. Open the logs in Diagnose." : "Your selection has no session file (session-N.rrt).");
    for (const parts of groupParts(logs.filter((f) => f.size <= MAX_LOG), path)) {
      const text = async () => joinParts(await Promise.all(parts.map((f) => f.text())));
      keepRounds(state.rounds, readPractice(await text()));
      for (const run of readLog(await text())) keepRun(state.runs, { ...run, source: { name: parts[0].name, text } });
    }
    for (const [i, file] of sessions.entries()) {
      problems.replaceChildren(h("p", { class: "tele-note", text: `Reading ${i + 1} of ${sessions.length}` })); await breathe();
      if (!file.size) { state.problems.push(`${file.name} is empty: the player could not finish writing it.`); continue; }
      try { const x = read(file.name, new Uint8Array(await file.arrayBuffer())); x.date = dates[x.id] ?? ""; x.file = file; found.push(x); } catch (error) { state.problems.push(`${file.name}: ${error instanceof RangeError ? "it cannot be read." : error.message}`); }
    }
    take(found); join(); render();
  }
  /** Logs and sessions may come in any order, and in several goes. */
  function join() { state.sessions = state.sessions.map((x) => { const run = x.log ? null : runOf(x.session, state.runs); return run ? withLog(x, run) : x; }); }
  function demo() { state.sessions = []; state.rounds = []; state.problems = []; state.aside = []; state.demo = true; const made = demoSessions(); take(made.map((x) => read(x.name, x.bytes, x.date))); state.rounds = made.flatMap((x) => (x.log ? readPractice(x.log) : [])); state.runs = made.flatMap((x) => (x.log ? readLog(x.log).map((run) => ({ ...run, source: { name: "saved_log-1.txt", text: async () => x.log } })) : [])); join(); render(); }

  const chooser = (label, kind, folder = false) => fileButton(label, (files) => open(files), { kind, folder, multiple: true, accept: folder ? null : ".rrt,.txt" });
  const zone = dropZone("Drop the folder ExtendRR_LOG here, or session files", "The data stays on this computer. The folder is on the ExtendRR stick.",
    chooser("Choose the folder ExtendRR_LOG", "primary", true), chooser("Choose files", "secondary"), h("button", { type: "button", class: "button secondary", onclick: demo }, "See an example"));
  takeDrops(zone, root.closest(".view") ?? root, async (transfer) => {
    const all = await droppedFiles(transfer), paths = new Map(all.map(({ file, path }) => [file, path]));
    open([...paths.keys()], (file) => paths.get(file));
  });
  function dated(x, value) {
    x.date = value;
    if (!state.demo) { const dates = storedDates(); if (value) dates[x.id] = value; else delete dates[x.id]; remember(DATES, JSON.stringify(dates)); }
    order(); render(true);
  }
  function picker() {
    const x = state.sessions[state.current], all = state.tab === "all", mixes = state.sessions.reduce((n, s) => n + mixesOf(s), 0);
    const words = all ? [plural(state.sessions.length, "session"), monthsText(state.sessions.map((s) => s.date)), plural(mixes, "mix", "mixes")] : [nameOf(x), longDate(x.date), `${clock(x.line.end)} h`];
    const rows = state.sessions.map((s, i) => h("li", { class: !all && i === state.current ? "on" : null },
      h("button", { type: "button", class: "tele-name", "aria-current": !all && i === state.current ? "true" : null, onclick: () => { state.current = i; state.view = all ? "one" : state.tab; render(); } }, nameOf(s)),
      h("input", { type: "date", value: s.date, "aria-label": `Date of ${nameOf(s)}`, onchange: (event) => dated(s, event.target.value) }), h("span", { text: `${clock(s.line.end)} h` }), h("span", { text: plural(mixesOf(s), "mix", "mixes") })));
    const box = h("details", { class: "tele-pick" }, h("summary", {}, words.join("  ·  ")), h("div", { class: "tele-list" },
      h("ul", {}, rows), h("p", { class: "tele-sub", text: state.demo ? "Example sessions with invented songs." : "The clock of the player is not correct, so a session has no date. Dates that you type stay in this browser." }),
      h("div", { class: "button-row" }, chooser(state.demo ? "Choose your folder ExtendRR_LOG" : "Add a folder", "secondary", true), chooser(state.demo ? "Choose files" : "Add files", "secondary"), h("button", { type: "button", class: "button secondary", onclick: () => { state.sessions = []; state.runs = []; state.problems = []; state.aside = []; state.demo = false; render(); } }, "Close all")),
      h("details", { class: "tele-how" }, h("summary", { text: "How it works" }), how())));
    box.addEventListener("keydown", (event) => { if (event.key === "Escape" && box.open) { box.open = false; box.querySelector("summary").focus(); } });
    return box;
  }
  const segment = () => h("div", { class: "tele-seg", role: "group", "aria-label": "View" }, ...TABS.map(([view, label]) =>
    h("button", { type: "button", "aria-pressed": String(state.tab === view), onclick: () => { state.view = view; render(); top.querySelector('[aria-pressed="true"]').focus(); } }, label)));

  /** To the video of this set: the session file, and the log that belongs to it. */
  const video = (x) => h("p", { class: "next-step" }, "You recorded the sound of this set? ", h("button", { type: "button", class: "link-button", onclick: async () => {
    const files = [x.file]; try { if (x.log?.source) files.push(new File([await x.log.source.text()], x.log.source.name, { type: "text/plain" })); } catch { /* the log went away: the session alone is enough */ }
    makeVideo(files);
  } }, "Make a video of it"), ".");
  /* The way to the log of a session, at the same moment; null when its log is not here. */
  const toLog = ({ log }) => (openLog && log?.source ? async (ms) => { try { openLog(await log.source.text(), { name: log.source.name, at: Math.round(ms + log.start) }); } catch { problems.replaceChildren(h("p", { class: "tele-note", text: `${log.source.name} cannot be read now. Choose the folder again.` })); } } : null);
  /** From the log to its session: at is the log's own clock. -> true when that session is open here. */
  function showAt({ name, at }) {
    const i = state.sessions.findIndex((x) => x.name === name && x.log && at >= x.log.start - 1000 && at <= x.log.start + x.line.end + 10000); if (i < 0) return false;
    state.current = i; state.view = "one"; render(); state.shown.showAt(Math.max(0, Math.min(state.sessions[i].line.end, at - state.sessions[i].log.start))); return true;
  }
  const review = (index) => { state.review = { mix: mixId(state.sessions[state.current], index), beside: null }; state.view = "mix"; render(); body.querySelector(".rev-ways button").focus({ preventScroll: true }); scrollTo({ top: 0 }); };
  const inEvening = (session, index) => { state.current = session; state.view = "one"; render(); state.shown.showMix(index); };
  const how = () => h("ol", {}, HOW.map(([name, words]) => h("li", {}, h("b", { text: name }), h("span", { text: words }))));
  function render(keepOpen = false) {
    state.shown?.destroy(); state.shown = null; if (state.view !== "mix") state.tab = state.view;
    const some = state.sessions.length > 0;
    top.classList.toggle("is-start", !some);
    const title = h("h1", { id: "telemetry-title", text: "DJ Telemetry" });
    top.replaceChildren(...(some ? [title, segment(), state.demo ? h("span", { class: "tele-tag", text: "made-up data" }) : "", picker()] : [h("div", { class: "page-heading" }, title,
      h("p", { text: "Review your mixes. The player can record a set: the songs, your mixes, and how closely the beats matched. This page shows the set, what to practise, and your mixing over many sets." }))]));
    if (keepOpen && some) top.querySelector(".tele-pick").open = true;
    problems.replaceChildren(...(state.problems.length ? [h("div", { class: "tele-note" }, state.problems.map((sentence) => h("p", { text: sentence })))] : []), ...state.aside.map((sentence) => h("p", { class: "tele-aside-note", text: sentence })));
    /* Practice: all of it, or on "How to improve" what was in this session; also when there is only a log. */
    state.practice = practiceCard(!some || state.view === "all" ? state.rounds : state.view === "learn" ? roundsIn(state.sessions[state.current], state.rounds) : []);
    below.replaceChildren(...(state.practice ? [state.practice.node] : []), ...(makeVideo && state.view === "one" && state.sessions[state.current]?.file ? [video(state.sessions[state.current])] : [])); state.practice?.draw();
    if (!some) {
      body.replaceChildren(zone, h("div", { class: "tele-card tele-how" }, h("h2", { text: "How it works" }), how()));
      return;
    }
    state.shown = state.view === "all" ? viewAll(body, state.sessions, nameOf) : state.view === "mix" ? viewReview(body, state.sessions, nameOf, state.review, { toLog, onEvening: inEvening }) : state.view === "learn" ? viewLearn(body, state.sessions[state.current], { onMix: (i) => inEvening(state.current, i) }) : viewOne(body, state.sessions[state.current], { toLog: toLog(state.sessions[state.current]), onReview: review });
    state.width = body.clientWidth; state.shown.draw();
  }
  document.addEventListener("click", (event) => { const box = top.querySelector(".tele-pick[open]"); if (box && event.target.isConnected && !box.contains(event.target)) box.open = false; });
  new ResizeObserver(() => { const w = body.clientWidth; if (w && w !== state.width && state.shown) { state.width = w; state.shown.draw(); state.practice?.draw(); } }).observe(body);
  render();
  return { demo, showAt, openFiles: open };
}
