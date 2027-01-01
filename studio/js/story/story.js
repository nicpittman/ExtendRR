/*
 * ExtendRR Studio, the story of a log: a whole log -> one story for each power-on. A story has the events in order (sentences, each
 * with the numbers of its raw lines), and what the lanes of the time line show: screens, songs, hands, effects, the processor.
 * Repeated things become one. Nothing is left out: what has no words stands there as its raw line. Pure, no page needed.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 *   for await / readStory(text, { onProgress }) -> { runs, raw(nr), lines }        readNow(text) the same at once (tests)
 *
 * A run: { from, to, began, build, version, opened, events, screens, songs, plays, exact, hands, effects, cpu, memory, frames, sound,
 *          gaps, tests, modules, sticks, session, lines, keys, own, common, unknown, short, cut, odd }
 * An event: { id, t, to, kind, rank, level, text, count, lines, screen, deck, by }: count = so many times or lines.
 */
import { readFall } from "../diagnostics-words.js";
import { SETTINGS_SCHEMA } from "../config.js";
import { createDecks } from "./decks.js";
import { actionName, createFingers, handsText, KNOB, LOAD, readKey, SHIFT } from "./keys.js";
import { createLines } from "./lines.js";
import { createScreens } from "./screens.js";
import { createTrials } from "./trials.js";
import { describe } from "./words.js";
import { settingName } from "./words-screens.js";

const KEY_LINE = /^(?:OBS_KEY|OBS_KEY_REPEATS|KEYLOG) /, OBSERVES = /^MODULE observe ON|^OBS_KEY /;
/** So long between two keys: still one thing for the list. Between a key and what it did. Between two lines of one group. */
const HANDS_MS = 4000, ANSWER_MS = 1500, GROUP_MS = 10000, SAME_MS = 30000, CHOSEN_MS = 1200, LOADS_MS = 6000, HELD_BEFORE_MS = 12000;
/** The first seconds are the player's, not a hand's. The same message again within so long is one. What one switch changes comes this close to it. */
const STARTS_MS = 3000, AGAIN_MS = 30000, SWITCH_MS = 1200, SWITCH = /^All (?:mods|screens)\b/, FOLLOWS = new Set(["settings", "effects", "songs", "screens"]);
const VIEW_KEYS = new Set(["view", "cdjview_layout"]);
const sentence = (s) => s.charAt(0).toUpperCase() + s.slice(1);

/** "cdjview_layout", row "Style", "STACKED" -> "CDJ View: STACKED." */
function chosenText(key, row, value) {
  const thing = (key && (settingName(key) ?? SETTINGS_SCHEMA[key]?.label)) || row || String(key).replace(/_/g, " "), word = String(value).length < 16 ? String(value).toUpperCase() : value;
  return `${sentence(thing)}: ${word}.`;
}

function createRun(line) {
  const run = { from: 0, to: line.t, began: line.t, version: "", build: "", opened: line.begins, events: [], hands: [], effects: [], cpu: [], memory: [], frames: [], sound: [], gaps: 0, idle: new Set(), modules: [], sticks: [], falls: [], sessions: [], session: null, counted: 0, recordsFrom: null, lines: 0, keys: 0, own: 0, common: 0, unknown: 0, omitted: 0, short: 0, cut: false, odd: 0, first: line.nr, last: line.nr };
  const fingers = createFingers(), screens = createScreens(0), decks = createDecks(), trials = createTrials(), groups = new Map(), libraries = new Map();
  let id = 0, observes = false, hand = null, last = null, setting = null, viewed = -Infinity, fx = null, page = null, asked = {};
  const told = new Map();

  function add(t, nr, words) {
    const e = { id: id++, t, to: t, kind: words.kind, rank: words.rank, level: words.level, text: words.text, count: 1, lines: nr === null ? [] : [nr], screen: "", names: words.names, group: words.group };
    run.events.push(e); if (e.rank < 3) { last = e; if (e.kind !== "keys") hand = null; }
    if (e.group) groups.set(e.group, e);
    return e;
  }
  const more = (e, t, nr) => { e.to = Math.max(e.to, t); e.count++; e.lines.push(nr); return e; };

  /* ---- hands: single actions for the lane, sentences for the list ---- */
  function key(t, nr, text) {
    const k = readKey(text); if (!k) return false;
    if (k.debug && observes) { run.keys++; const e = hand ?? last; if (e && e.kind === "keys") e.lines.push(nr); return true; }
    run.keys++; const a = fingers.feed(t, k, nr); decks.key(t, k, run.hands.at(-1)?.id === SHIFT && run.hands.at(-1).held === 0);
    if (a === undefined) { const e = groups.get("loose"); if (e && t - e.to < GROUP_MS) more(e, t, nr); else add(t, nr, { kind: "technical", rank: 3, group: "loose", text: "The end of a button press. Its start is not in this log." }); }
    if (!a) return true;
    a.nr = run.hands.length; run.hands.push(a);
    if (hand && t - hand.to < HANDS_MS) { hand.actions.push(a); hand.to = t; return true; }
    hand = { ...add(t, null, { kind: "keys", rank: 1, text: "" }), actions: [a] }; run.events[run.events.length - 1] = hand; last = hand;
    return true;
  }
  /** The press that a line answers is part of that line's event: "with SHIFT + MENU". */
  function answers(e, uses, within = ANSWER_MS) {
    for (let i = run.hands.length - 1; i >= 0 && e.t - run.hands[i].t < HELD_BEFORE_MS; i--) { const a = run.hands[i], held = a.kind === "button" && !a.up; if (uses.includes(a.id) && !a.steps && !a.used && (held || e.t - a.to < within)) { a.used = true; e.lines.unshift(...a.lines); if (a.id !== SHIFT) e.by ??= actionName(a); if (a.deck) e.deck = a.deck; } }
  }

  /* ---- a choice in the menu writes two or three lines: one thing ---- */
  function choice(t, nr, d) {
    const { setting: s, chosen: c } = d.go;
    if (s) { const e = add(t, nr, { ...d, text: chosenText(s.key, "", s.value) + (s.full ? " No more settings can be stored." : "") }); setting = { e, key: s.key, t }; answers(e, [KNOB]); if (!e.by) e.rank = trials.running(t) ? 3 : 2; last = e; return e; }
    if (setting && t - setting.t < CHOSEN_MS && c.ok) { setting.e.text = chosenText(setting.key, c.row, c.value); setting.e.lines.push(nr); setting.e.rank = 1; const e = setting.e; setting = VIEW_KEYS.has(setting.key) ? setting : null; return e; }
    const e = add(t, nr, d); answers(e, [KNOB]); return e;
  }

  function loaded(t, nr, d, song) { const e = add(t, nr, { ...d, kind: "songs", rank: 1, group: `song${song.deck}`, text: "" }); e.song = song; e.deck = song.deck; answers(e, [LOAD, KNOB], LOADS_MS); const a = asked[song.deck]; if (a && t - a.t < HELD_BEFORE_MS && !a.level) { a.rank = 3; if (a.by) e.by ??= a.by; } asked[song.deck] = null; }

  function effect(t, go) {
    if (go.beatFx) { if (go.beatFx.on) { if (fx) fx.to = t; run.effects.push(fx = { from: t, to: null, name: page ?? (go.beatFx.name ? go.beatFx.name.toUpperCase() : "Beat FX") }); } else if (go.beatFx.on === false && fx) { fx.to = t; fx = null; } }
    if (go.fxPage) page = go.fxPage.on ? go.fxPage.name : null;
  }

  function measure(t, go) {
    if (go.cpu) run.cpu.push({ from: Math.max(0, t - go.cpu.s * 1000), t, a: go.cpu.a, b: go.cpu.b, player: go.cpu.player, wait: go.cpu.wait, workers: [], test: trials.running(t) });
    if (go.worker) run.cpu.at(-1)?.workers.push(go.worker);
    if (go.mem) run.memory.push({ t, left: go.mem.left, cache: go.mem.cache });
    if (go.frames) run.frames.push({ t, ...go.frames });
    if (go.sound) { run.sound.push({ t, ...go.sound }); run.gaps += go.sound.gaps; }
    if (go.gap && !run.sound.length) run.gaps += go.gap;
    if (go.blocks) run.sound.push({ t, s: Math.round((go.blocks.all * 1.45) / 1000), gaps: 0, near: go.blocks.near, left: go.blocks.left });
    if (go.stick) run.sticks.push({ t, ...go.stick });
  }

  function feed(l) {
    const { nr, t, text } = l;
    run.lines++; run.last = nr; run.to = Math.max(run.to, t); if (l.odd) run.odd++; if (!l.whole) run.cut = true;
    if (l.omitted) { run.omitted += l.omitted; run.own++; add(t, nr, { kind: "technical", rank: 2, text: `The emulator left out ${l.omitted.toLocaleString("en")} lines here to keep its log short.` }); return; }
    screens.tick(t); if (!observes && OBSERVES.test(text)) observes = true;
    if (KEY_LINE.test(text) && key(t, nr, text)) return;
    const d = describe(text), go = d.go;
    if (d.known === "own") run.own++; else if (d.known) run.common++; else run.unknown++;
    if (go) {
      if (go.fall) { const f = readFall({ text, raw: `${t} tid=0 ${text}` }), e = add(t, nr, { kind: "messages", rank: 1, level: f?.level ?? "error", text: f ? `${f.title}. ${f.text}` : "The player stopped." }); e.fall = true; e.screen = screens.front(); run.falls.push({ t, event: e, caught: Boolean(f?.caught), title: f?.title ?? "The player stopped", where: screens.front() }); return; }
      if (go.setting || go.chosen) { const e = choice(t, nr, d); if (go.setting?.key === "vj_picture") screens.go(t, { picture: go.setting.value.toUpperCase() }); return void e; }
      if (go.beatFx?.on === false && fx?.event) { const e = fx.event, s = (t - fx.from) / 1000; more(e, t, nr); e.count = 1; e.text = `${fx.name === "Beat FX" ? fx.name : `Beat FX ${fx.name}`} on for ${s < 10 ? `${s.toFixed(1)} s` : s < 100 ? `${Math.round(s)} s` : `${Math.round(s / 60)} min`}.`; answers({ t, lines: e.lines }, d.uses); effect(t, go); return; }
      screens.go(t, go); effect(t, go); measure(t, go); trials.go(t, go, d.level);
      if (go.song) { const s = decks.song(t, go.song), e = s ? null : groups.get(`song${go.song.deck}`); if (s) loaded(t, nr, d, s); else e?.lines.push(nr); return; }
      if (go.asked) decks.asked(t, go.asked); if (go.record) { const r = decks.record(t, go.record); if (r) run.sticks.push({ t, load: r.ms, deck: go.record.deck }); if (r?.song) loaded(t, nr, d, r.song); } if (go.plays) decks.plays(t, go.plays);
      if (go.loaded) { run.version = go.loaded.version; run.build = go.loaded.build; } if (go.module) run.modules.push(go.module); if (go.idle) run.idle.add(go.idle === "browse" ? "brw" : go.idle); if (go.short) run.short = Math.max(run.short, go.short); if (go.session) run.sessions.push(run.session = go.session); if (go.counted) run.counted = go.counted; if (go.recording) run.recordsFrom = t;
      if (go.view && setting && VIEW_KEYS.has(setting.key) && t - setting.t < CHOSEN_MS) { setting.e.lines.push(nr); viewed = t; return; }
      if (go.shown && t - viewed < 3000) d.rank = 3; if (go.view) viewed = t;
    }
    /* the same again, or a measurement that belongs to the one before */
    if (d.kind === "messages" && !d.group) { const e = told.get(d.text); if (e && t - e.to < AGAIN_MS) { more(e, t, nr); return; } }
    if (d.rank === 2 && t - run.began < STARTS_MS && d.kind !== "keys" && d.kind !== "messages") d.rank = 3;
    const same = d.group ? groups.get(d.group) : last && last.text === d.text && last.kind === d.kind ? last : null;
    if (same && t - same.to < (d.group ? GROUP_MS : SAME_MS) && (d.rank === 3 || same === last)) { more(same, t, nr); if (d.group && d.rank < 3) same.text = d.text; if (d.level) same.level = d.level; return; }
    const e = add(t, nr, d); if (d.kind === "messages") told.set(d.text, e); if (d.text.endsWith("with a shortcut.")) { const was = run.events.at(-2); if (was?.kind === "settings" && t - was.t < 200 && !was.by) was.rank = 3; } if (go?.asked) asked[go.asked.deck] = e; if (go?.beatFx?.on && fx) fx.event = e;
    if (go?.stick?.tracks) { const known = libraries.get(go.stick.usb); if (known === go.stick.tracks) e.rank = 3; libraries.set(go.stick.usb, go.stick.tracks); }
    if (d.uses) answers(e, d.uses); if (go?.plays) e.deck = go.plays.deck;
  }

  function finish() {
    const end = run.to, played = decks.finish(end);
    Object.assign(run, played); run.screens = screens.finish(end); run.tests = trials.finish();
    for (const f of run.effects) f.to ??= end;
    for (const e of run.events) {
      if (e.actions) {
        const rest = e.actions.filter((a) => !a.used); e.lines = e.actions.flatMap((a) => a.lines).sort((a, b) => a - b); e.to = Math.max(e.t, ...e.actions.map((a) => a.to));
        e.count = 1; if (!rest.length || rest.every((a) => a.id === SHIFT && a.used)) { e.rank = 3; e.text = handsText(e.actions); } else e.text = handsText(rest); const d = new Set(rest.map((a) => a.deck).filter(Boolean)); if (d.size === 1) e.deck = [...d][0]; delete e.actions;
      } else if (e.song) e.text = `«${e.song.name}» was loaded on deck ${e.song.deck}${e.song.usb > 0 ? ` from USB ${e.song.usb}` : ""}.`;
      else if (e.count > 1 && e.rank < 3 && !e.group) e.text = e.text.replace(/\.$/, "") + `, ${e.count} times.`;
    }
    /* one switch for everything: its line is the one that says who, all that it changed is only shown on demand */
    for (let i = 0; i < run.events.length; i++) {
      const e = run.events[i]; if (e.rank > 2 || !SWITCH.test(e.text)) continue; const near = []; let k = i; while (k && e.t - run.events[k - 1].t < SWITCH_MS) k--;
      for (; k < run.events.length && run.events[k].t - e.t < SWITCH_MS; k++) near.push(run.events[k]);
      const best = near.filter((x) => x.rank < 3 && SWITCH.test(x.text)).reduce((a, b) => (b.text.length > a.text.length ? b : a)); best.rank = 1;
      for (const x of near) if (x !== best && x.rank < 3 && FOLLOWS.has(x.kind) && (SWITCH.test(x.text) || !x.by)) x.rank = 3;
    }
    /* a test is a card at its end; what the card has is not told twice */
    for (const c of run.tests) {
      const own = run.events.filter((e) => e.kind === "tests" && e.t >= c.from && e.t <= c.to); let at = own.findLast((e) => e.rank === 1) ?? own.at(-1);
      if (!at) continue; at.card = c.id; at.rank = 1; for (const e of own) if (e !== at && e.rank === 2) e.rank = 3;
    }
    return run;
  }
  return { feed, finish };
}

/** The work in steps: each step reads some lines and says how far it is. */
function* work(text, step) {
  const lines = createLines(text), runs = []; let run = null, n = 0;
  for (let l = lines.next(); l; l = lines.next()) {
    if (l.first) { if (run) runs.push(run.finish()); run = createRun(l); }
    run.feed(l);
    if (++n % step === 0) yield lines.share();
  }
  if (run) runs.push(run.finish());
  return { runs, raw: lines.raw, lines: lines.count() };
}
const drain = (it) => { for (;;) { const s = it.next(); if (s.done) return s.value; } };
export const readNow = (text) => drain(work(text, 1e9));
/** In pieces, so that the page stays alive with a log of any length. */
export async function readStory(text, { onProgress = () => {}, pause = () => new Promise((go) => setTimeout(go)), step = 8000 } = {}) {
  const it = work(text, step);
  for (let s = it.next(); ; s = it.next()) { if (s.done) return s.value; onProgress(s.value); await pause(); }
}
/** Lines with words of their own or by the common rule, of all lines: 0 to 1. */
export const understood = (run) => (run.lines ? (run.keys + run.own + run.common) / run.lines : 1);
