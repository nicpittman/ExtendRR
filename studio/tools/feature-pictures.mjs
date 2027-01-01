/*
 * ExtendRR Studio: the pictures of Discover, Learn and Configure. Every one is the player's whole screen, 800 x 480, drawn by the
 * player's C code in the emulator with the emulator's made-up songs: no photograph, no real song.
 *   node studio/tools/feature-pictures.mjs [--only "cdj view"]
 * SCENES says how to get there. A feature (source/src/core/features.c) without a scene gets its own row in the menu, so that none is
 * without a picture. Run it again when a screen looks different. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import fs from "node:fs";
import { parseArgs } from "node:util";
import { parseConfig, serializeConfig } from "../js/config.js";
import { parseFeatures, parseMenuRows } from "../js/feature-table.js";
import { KEY, OP, boot, menuRow, press, shift, source, turn } from "../tests/fixtures/sim.mjs";
import { SAMPLE_LIBRARY } from "../sim/library.js";
import { png, screenPixels } from "./png.mjs";

const { values } = parseArgs({ options: { only: { type: "string" } } });
const OUT = new URL("../assets/features/", import.meta.url);
const DELIVERED = fs.readFileSync(new URL("../../source/config/defaults.txt", import.meta.url), "utf8");

/* ---- hands ---- */
const wait = (e, seconds) => { for (let ms = seconds * 1000; ms > 0; ms -= 40) e.step(40); };
const push = (e, seconds = .6) => { press(e, KEY.KNOB); wait(e, seconds); };
const hold = (e, key, channel = 0, seconds = .9) => { e.key(key, channel, OP.DOWN); wait(e, seconds); e.key(key, channel, OP.UP); wait(e, .5); };
const withShift = (e, key, channel = 1) => { shift(e, true, channel); press(e, key, channel); shift(e, false, channel); wait(e, .6); };
const pad = (e, deck, n) => { press(e, KEY.PAD1 + n - 1, deck); wait(e, .3); };
const one = (e, seconds = 92) => { const [d] = e.decks; d.positionMs = seconds * 1000; if (!d.playing) e.player("play", 0); wait(e, 1); };
/** Both decks play, deck 2 on deck 1's beat. */
const both = (e, seconds = 92, more = 2) => {
  const [a, b] = e.decks;
  a.positionMs = seconds * 1000; b.positionMs = 61000;
  for (const [i, d] of [a, b].entries()) if (!d.playing) e.player("play", i);
  e.player("sync", 1, "held"); e.player("release", 1, "sync"); wait(e, .2);
  const phase = ((a.positionMs - a.analysis.firstBeatMs) / a.analysis.beatMs) % 4, bar = Math.round((b.positionMs - b.analysis.firstBeatMs) / b.analysis.beatMs / 4) * 4;
  b.positionMs = b.analysis.firstBeatMs + (bar + phase) * b.analysis.beatMs;
  wait(e, more);
};
const songs = (e, row = 4) => { press(e, KEY.BROWSE); wait(e, .6); push(e); push(e); turn(e, row); wait(e, .8); };
const best = (e) => { press(e, KEY.BROWSE); wait(e, .6); push(e); turn(e, 3); push(e, 2); };
/** The menu, on that row. */
const rowOf = (...labels) => (e) => { one(e); press(e, KEY.MENU); wait(e, .4); if (!labels.some((label) => menuRow(e, label))) throw new Error(`no menu row ${labels.join(" or ")}`); wait(e, .5); };
const into = (labels, seconds = .8, then) => (e) => { rowOf(...[labels].flat())(e); push(e, seconds); then?.(e); };
const fx = (e, turns = 0, on = false) => { both(e); withShift(e, KEY.COLOR_ECHO); for (let i = 0; i < turns; i += 1) turn(e, 1); wait(e, .3); if (on) push(e, .9); };
/** The FX page's other rows: hold SHIFT and turn. */
const fxRow = (rows, turns = 0, on = false) => (e) => { fx(e); shift(e, true); for (let i = 0; i < rows; i += 1) turn(e, 1); shift(e, false); wait(e, .4); for (let i = 0; i < turns; i += 1) turn(e, 1); if (on) push(e, .9); wait(e, .3); };
const third = (e) => { both(e, 92, 1); songs(e, 2); shift(e, true); press(e, KEY.LOAD, 1); shift(e, false); wait(e, 1); press(e, KEY.BROWSE); wait(e, .6); e.player("play", 0); wait(e, 3); };
const fader = (e, n, to) => { const from = e.panel[`fader-${n}`]; for (let i = 1; i <= 20; i += 1) { e.player(`fader-${n}`, 0, from + (to - from) * i / 20); wait(e, .04); } wait(e, .3); };
/** Down and up again: Deck 3 or 4 has the fader of its side. Then the stock decks are past their quiet part. */
const inTheMix = (e, sides) => { for (const n of sides) { fader(e, n, 0); fader(e, n, 1023); } };
const onwards = (e) => { wait(e, 1); for (const d of e.decks) d.positionMs += 128 * d.analysis.beatMs; wait(e, 44); };
const three = (e) => { third(e); inTheMix(e, [1]); e.player("play", 0); onwards(e); };
/** Two songs in memory, and then their stick goes. */
const pulled = (e) => { both(e, 92, 61); e.player("stick", 0, 0); wait(e, 3); };
const FLACS = { ...SAMPLE_LIBRARY, tracks: SAMPLE_LIBRARY.tracks.map((track) => ({ ...track, path: `/Contents/${track.title}.flac` })) };
/** Two songs that have stems, and the STEMS page. */
const parts = (e) => { e.load(0, 101); e.load(1, 103); wait(e, 1.5); both(e); press(e, KEY.BEAT_LOOP, 1); wait(e, 1.5); };
const fourth = (e) => { both(e, 92, 1); songs(e, 2); for (const side of [1, 2]) { shift(e, true); press(e, KEY.LOAD, side); shift(e, false); wait(e, 2.5); turn(e, 1); wait(e, .2); } press(e, KEY.BROWSE); wait(e, .6); e.player("play", 0); e.player("play", 1); wait(e, 3); };
const VJ = (picture) => ({ lines: `view = vj view\nvisualiser = on\nvj_picture = ${picture}`, run: (e) => both(e, 92, 9.6) });
const LAYOUT = (layout, more = "") => ({ lines: `cdjview_layout = ${layout}\n${more}`, run: (e) => both(e) });

/** name: { lines: of ExtendRR.txt, run: keys until it is on the screen }. A feature's name (features.c), or the id of a heading in README.md. */
const SCENES = {
  menu: { run: rowOf("Screen") },
  "page-lights": { run: (e) => { one(e); press(e, KEY.MENU); wait(e, .5); } },
  "cdj view": LAYOUT("stacked"),
  "vj view": VJ("aurora"),
  tips: { lines: "tips = on", run: (e) => { one(e); best(e); } },
  "song list": { run: (e) => { one(e); songs(e); } },
  preview: { lines: "preview = on", run: (e) => { one(e); songs(e, 2); e.key(KEY.CALL_NEXT, 1, OP.DOWN); wait(e, 3); } },
  radio: { lines: "radio = on", run: (e) => { one(e, 20); wait(e, 4); } },
  automix: { lines: "automix = on", run: (e) => { one(e, 300); for (let i = 0; i < 400 && !e.decks[1].playing; i += 1) wait(e, .5); wait(e, 9); } },
  arcade: { run: into("RR Arcade", 2.5) },
  movies: { run: into("Guide", .6, (e) => {      /* no film is in the emulator: what the guide says about them */
    const says = () => e.menu.texts().map(({ text }) => text).join(" "), marked = "Your own full-screen films";
    turn(e, 1); for (let i = 0; i < 12 && !says().includes("Games and fun"); i += 1) turn(e, 1);
    for (let i = 0; i < 12; i += 1) {            /* the chapter it is in, then its page: each opened, until it is the one */
      push(e, .3); if (says().includes("Movies") && !says().includes("Start here")) break;
      press(e, KEY.BACK); wait(e, .2); turn(e, 1);
    }
    push(e, .4); for (let i = 0; i < 12 && !says().includes(marked); i += 1) push(e, .4);      /* PUSH: the next one */
    if (!says().includes(marked)) throw new Error("the guide's page about films is not there");
  }) },
  demo: { lines: "demo = start", run: (e) => wait(e, 24) },
  beatmatching: { lines: "practice = on", run: (e) => { one(e); wait(e, 4); } },
  "sample pad": { lines: "sample_pad = on", run: (e) => { e.menu.api.studio_samples_stick(0); one(e); hold(e, KEY.HOT_CUE, 2); pad(e, 2, 1); } },
  waveform: LAYOUT("single"),
  "bar numbers": LAYOUT("stacked", "cdjview_bars = on"),
  "beat fx": { run: (e) => fx(e, 2, true) },
  "beat fx extra": { run: fxRow(2) },
  "fx page": { lines: "fx_more = on", run: (e) => fx(e, 0, true) },
  "fx-page-full-screen": { lines: "fx_more = on\nfx_page_size = full screen", run: (e) => fx(e, 2, true) },
  "fx more": { lines: "fx_more = on", run: fxRow(3, 1, true) },
  "fx chains": { lines: "fx_more = on\nfx_chains = on", run: (e) => { fxRow(5)(e); pad(e, 1, 1); wait(e, 1); } },
  "snapshots-the-current-effects-on-a-pad": { run: (e) => {           /* four kept, the first one called back */
    const rows = (n) => { shift(e, true); for (let i = 0; i < Math.abs(n); i += 1) turn(e, Math.sign(n)); shift(e, false); wait(e, .3); };
    const keep = (from, tile, to) => { rows(-9); rows(from); pad(e, tile > 4 ? 2 : 1, ((tile - 1) & 3) + 1); wait(e, .5); rows(9); rows(-1); pad(e, 1, to); wait(e, .5); };
    fx(e); keep(0, 6, 1); keep(0, 8, 2); keep(1, 7, 3); keep(2, 7, 4); pad(e, 1, 1); wait(e, .9);
  } },
  "buttons-what-the-effect-buttons-play": { run: (e) => { fxRow(12, 12)(e); for (let i = 0; i < 5; i += 1) turn(e, -1); push(e, .3); turn(e, 1); turn(e, 1); push(e, .5); } },
  "track memory": { lines: "track_memory = on", run: into("Track Memory") },
  "set preflight": { lines: "preflight = on", run: into("Set Preflight", .6, (e) => { push(e); wait(e, 40); }) },
  terminal: { run: into("Terminal", 2) }, "file-browser": { run: into("File browser", 1.2) },
  performance: { run: into("Performance", 4) },
  "headroom test": { run: into("Headroom test") },
  tests: { run: into("Tests") },
  "deck test": { run: into("Deck test") },
  probes: { run: into("Look inside") },
  groovebox: { lines: "groove = on", run: (e) => { one(e); hold(e, KEY.SLIP_LOOP, 1); wait(e, .6); pad(e, 1, 1); pad(e, 1, 2); pad(e, 1, 4); wait(e, 2.5); pad(e, 2, 1); } },
  "deck 3": { lines: "cdjview_layout = stacked", run: three },
  stems: { lines: "stems = on\nstems_page = on", run: (e) => { parts(e); pad(e, 1, 1); pad(e, 2, 3); wait(e, 1.5); } },
  "songs-with-stems": { lines: "stems = on\nstems_page = on", run: (e) => { parts(e); for (let i = 0; i < 5; i += 1) turn(e, 1); push(e, 1.2); } },
  "deck-4-a-fourth-song": { lines: "deckc_decks = 4 decks\ncdjview_layout = stacked", run: (e) => { fourth(e); inTheMix(e, [1, 2]); onwards(e); } },
  "keep songs": { lines: "keep_songs = on", run: pulled },
  flac: { lines: "flac = on\ncdjview_file = on", library: FLACS, run: (e) => both(e) },
  /* parts of the manual that are no feature of their own */
  profiles: { run: into("Profiles") },
  "guide-on-the-player": { run: into("Guide", .6, (e) => turn(e, 2)) },
  "leaving-features-out": { run: into("Info") },
  shift: { run: (e) => { one(e); shift(e, true); wait(e, 1.4); } },
  "what-the-player-shows": LAYOUT("double"),
  "look-inside": { run: into("Look inside", .6) },
  "warnings": { lines: "warn_next = on", run: (e) => { Object.assign(e.decks[1], { track: null, playing: false }); e.menu.loadDeck(1, null); one(e, 374); wait(e, 4); } },
  "screen-saver": { run: rowOf("Screen saver") },
  "splash-screen": { splash: true, run: (e) => wait(e, 2.5) },
  screenshots: { run: rowOf("Screenshot") }, "live-log": { run: into("Tests", .6, (e) => { for (let i = 0; i < 5; i += 1) turn(e, 1); }) }, "safety-net": { run: rowOf("Safety net") }, rickroll: { run: rowOf("Rickroll") },
  "full-check": { run: into("Tests", .6, (e) => { for (let i = 0; i < 2; i += 1) turn(e, 1); }) }, "find-savings": { run: rowOf("Find savings") }, "performance-profile": { run: into("Tests", .6, (e) => { for (let i = 0; i < 4; i += 1) turn(e, 1); push(e); for (let i = 0; i < 7; i += 1) turn(e, 1); wait(e, .3); }) }, "beat-fx-on-mic-or-aux": { run: rowOf("Beat FX channel") }, "deck-demo": { run: rowOf("Deck demo") },
};

/** A heading of README.md whose picture is that of a feature with another name ("experimental" in a heading does not count). */
const ALSO = {
  "all-8-beat-fx": "beat fx", "free-beat-fx-time": "beat fx time", "backspin-and-rev-roll": "beat fx extra", "color-fx-12-new-effects-in-4-banks": "color fx",
  "song-rescue": "keep songs", "parameter-the-aux-knob": "aux knob",
  "fx-eq-eq-the-effects-not-the-music": "mic eq knobs", "noise-riser-on-mic-eq-hi": "mic eq knobs", "slip-mode-reverse-and-vinyl-brake": "slip",
  "3-band-waveforms": "waveform", "playhead-to-the-left": "playhead", "beat-jump-pages-3-and-4": "beat jump", "gate-cue-and-hot-cue-protect": "gate cue", "songs-start-at": "song start",
  "your-own-tempo-ranges": "tempo ranges", "tempo-slider-lock": "slider guard", "set-list-and-dj-set-timer": "set list", "channel-eq-like-a-djm-600": "eq style", "key-notation": "keys",
  "beatmatching-practice": "beatmatching", "deck-3-a-third-song": "deck 3", "decks-3-and-4": "deck 3", "deck-test-3-decks-or-4": "deck test",
  "pad-light-show": "pad lights", "rr-arcade": "arcade", "instant-sample": "instant sample", "extendrr-song-list": "song list", "launch-on-the-bar": "launch on bar", "radio-and-automix": "radio", "dj-telemetry": "telemetry",
};

/** A feature without a scene: its row in the menu, with the player's own words beside it. */
function rowScene(feature, rows) {
  const labels = rows.filter((row) => feature.modules.includes(row.module) || feature.keys.includes(row.key)).map((row) => row.label);
  return { run: rowOf(feature.label, ...labels) };
}

const rows = parseMenuRows(source("mods/menu/settings.c")), table = parseFeatures(source("core/features.c")).filter(({ name }) => name);
const scenes = { ...Object.fromEntries(table.filter(({ name }) => !SCENES[name]).map((feature) => [feature.name, rowScene(feature, rows)])), ...SCENES };
const LIST = new URL("pictures.json", OUT), list = {}, failed = [];
const before = fs.existsSync(LIST) ? JSON.parse(fs.readFileSync(LIST, "utf8")) : {};
for (const [name, { lines = "", run, splash, library }] of Object.entries(scenes)) {
  const file = `${name.replaceAll(" ", "-")}.png`;
  if (values.only && name !== values.only) { if (before[name]) list[name] = before[name]; continue; }
  try {
    const config = serializeConfig({ ...parseConfig(DELIVERED), test_profile: name === "leaving-features-out" ? "standard" : "developer", splash: splash ? "explode" : "instant", tour: "off", tips: "off", view: "cdj view", cdjview: "on", menu_size: "full screen", browser: "mods", leave_out: "none", ...parseConfig(lines) });
    const e = await boot("", { config, asIs: true, ...(library ? { library } : {}) });
    if (!splash) wait(e, 2.5);
    run(e);
    const view = e.screenState().overlay;
    if (!view || view.w !== 800 || view.h !== 480) throw new Error(`the screen is not ours: ${view ? `${view.w} x ${view.h}` : "stock"}`);
    fs.writeFileSync(new URL(file, OUT), png(screenPixels(view), view.w, view.h));
    list[name] = file;
  } catch (error) { failed.push(`${name}: ${error.message.split("\n")[0]}`); if (before[name]) list[name] = before[name]; }
}
for (const [heading, name] of Object.entries(ALSO)) if (list[name]) list[heading] = list[name];
fs.writeFileSync(LIST, `${JSON.stringify(list, null, 2)}\n`);
console.log(`${new Set(Object.values(list)).size} pictures${failed.length ? `, ${failed.length} not made:\n  ${failed.join("\n  ")}` : ""}`);
process.exitCode = failed.length ? 1 : 0;
