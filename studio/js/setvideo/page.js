/*
 * ExtendRR Studio, Video > Set video (#video/set): the recording of a set and its list in, one video file out. This file owns what the page
 * knows and puts the parts together; form.js has the fields, preview.js the picture, table.js the songs, worker.js the long work.
 * window.extendrrSetVideo = { take(files), state(), make(handle) } for tests and for pages that sit around this one.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { download, h } from "../dom.js";
import { droppedFiles, takeDrops } from "../files.js";
import { PER_SECOND, overview } from "./bands.js";
import { mountForm } from "./form.js";
import { missing, sizeOf } from "./make.js";
import { description, lay } from "./plan.js";
import { preview } from "./preview.js";
import { deckLines, fromSession, isSession } from "./session.js";
import { readList, spread, textOf } from "./setlist-text.js";
import { songTable } from "./table.js";
import { Vj } from "./vj.js";
import { Work } from "./work.js";

const OWN = "set-video.mp4";              // where a browser without a save dialog keeps the film until it is downloaded
const SCENES = new URL("../../wasm/vj.wasm", import.meta.url), WAVE = 1200, EMPTY = 60;
const HOW = {
  log: "Matched to the recording with the log of the player.", rec: "Matched to the recording with the REC button.", sound: "Matched by sound: faders and quiet parts fit the recording.",
  maybe: "Probably matched, but the sound is not clear. Check a mix, and shift the names if they are too early or too late.",
  begin: "This session could not be matched to the recording. The first song is at the start: shift the names below.",
};

/** working(on): the video is being made. */
export async function mountSetVideo(root, { working = () => {} } = {}) {
  const lack = await missing();
  if (typeof OffscreenCanvas === "undefined") { root.replaceChildren(h("p", { class: "notice error", role: "alert" }, lack)); return null; }
  const listener = new Work(), maker = new Work();
  const set = { songs: [], mixes: [], lines: null, found: 0, session: null, log: "" }, sound = { blob: null, name: "", seconds: 0, bands: new Uint8Array(0), heard: 0, done: false };
  let vj = null, image = null, beats = [], cached = null, stale = true, wave = null, waves = 0, making = false, round = 0, songs = 0, later = 0;      // songs: another number for every change of the list

  /* ---- what the film is now ---- */
  function film() {
    if (cached) return cached;
    const f = form.values(), offset = set.found - f.nudge, length = sound.seconds || Math.max(EMPTY, (set.songs.at(-1)?.t ?? 0) - offset + 240), whole = f.piece === "whole";
    const begin = whole ? 0 : Math.min(f.from, Math.max(0, length - 5));
    return (cached = { ...f, ...lay(set.songs.filter((s) => s.title || s.artist), set.mixes, offset, length), lines: set.lines, offset, length, short: !whole, begin, until: whole ? length : Math.min(length, begin + f.seconds) });
  }
  function parts() {
    if (vj && stale) { vj.hear(film(), sound.bands, beats); stale = false; }
    return { vj, image, wave, bands: sound.bands };
  }
  function changed(list = true) {
    cached = null; stale ||= list; screen.again();
    const f = film();
    form.showText(description(f)); form.showSize(sound.seconds ? { bytes: sizeOf(f.until - f.begin, f.quality), seconds: f.until - f.begin } : null, lack);
    if (list) { songs++; beats = []; }
    if (list && sound.done) { clearTimeout(later); later = setTimeout(findBeats, 600); }
  }
  /** The beat of every song, for the pictures. It is right as long as nobody changes the list. */
  async function findBeats() {
    const { songs: all, mixes } = film(), mine = songs;
    if (!all.length) return;
    const found = await listener.ask("beats", { film: { songs: all, mixes } }).catch(() => []);
    if (mine === songs) { beats = found; stale = true; screen.soon(); }
  }

  /* ---- the recording ---- */
  function hear(from, more, seconds) {
    const n = 3 * Math.ceil(seconds * PER_SECOND);
    if (sound.bands.length < n || sound.done) { const room = new Uint8Array(Math.max(n, from + more.length)); room.set(sound.bands.subarray(0, room.length)); sound.bands = room; }
    sound.bands.set(more.subarray(0, sound.bands.length - from), from); sound.heard = from + more.length;
    wave = { ...overview(sound.bands, WAVE), id: ++waves }; stale = true;
  }
  async function takeRecording(blob, name) {
    const mine = ++round;
    listener.end(); beats = []; wave = null; Object.assign(sound, { blob, name, seconds: 0, bands: new Uint8Array(0), heard: 0, done: false });
    form.say("recording", "Opening the recording…"); screen.open(blob); changed();
    const length = (s) => { if (Math.abs(s - sound.seconds) > 0.5) { sound.seconds = s; screen.length(s); guess(); changed(); } };
    try {
      const last = await listener.ask("listen", { blob }, (news) => {
        if (mine !== round) return;
        length(news.seconds);
        if (news.bands) { hear(sound.heard, news.bands, news.seconds); form.say("recording", `${name}: reading the sound, ${Math.floor((news.heard / news.seconds) * 100)} %. You can already use the page.`); screen.soon(); }
      });
      if (mine !== round) return;
      sound.done = true; sound.bands = last.bands; wave = { ...overview(last.bands, WAVE), id: ++waves }; length(last.seconds); stale = true;
      form.say("recording", `${name}: ${form.long(last.seconds)}, ${form.size(blob.size)}.${set.songs.length ? "" : " Next: the set list."}`);
      if (set.session) await lineUp();
      changed();
    } catch (error) { if (mine === round) { screen.open(null); sound.blob = null; form.say("recording", error.message, true); changed(); } }
  }

  /* ---- the set list ---- */
  /** Songs without a time are spread over the recording as long as nobody has said more. */
  function guess() { if (set.untimed) { set.songs = spread(set.untimed, sound.seconds || set.untimed.length * 240); table.draw(); } }
  function takeSession() {
    const s = fromSession(set.session, set.log);
    Object.assign(set, { songs: s.songs, mixes: s.mixes, lines: deckLines(s.line), found: Math.max(0, s.songs[0].t - 1), untimed: null });
    form.nudge(0); form.say("list", `${form.count(s.songs.length)} from the session file, with ${s.mixes.length} ${s.mixes.length === 1 ? "mix" : "mixes"}.`); form.lined("");
  }
  async function lineUp() {
    const mine = round, { from, how, sure } = await listener.ask("begin", { session: set.session, log: set.log, seconds: sound.seconds, file: sound.name });
    if (mine !== round) return;
    set.found = from; form.lined(HOW[how === "sound" && !sure ? "maybe" : how]); table.draw();
  }
  function takeText(text, from) {
    const list = readList(text, sound.name), untimed = list.songs.some((s) => s.t === null);
    Object.assign(set, { songs: list.songs, mixes: [], lines: null, found: 0, session: null, untimed: untimed ? list.songs : null });
    form.nudge(0); form.lined(""); form.names(list); if (untimed) guess();
    form.say("list", `${form.count(list.songs.length)} from ${from}.${untimed ? " The list has no times, so these are estimates. Play the video and press Here at the start of each song." : ""}${list.left ? ` ${list.left} lines without a time were left out.` : ""}`);
  }
  async function takeList(blob, name) {
    try {
      const bytes = new Uint8Array(await blob.arrayBuffer());
      if (isSession(bytes)) { set.session = bytes; takeSession(); }
      else {
        const text = textOf(bytes);
        if (/^\s*\d+ tid=\d+ /m.test(text)) { set.log = text; if (set.session) takeSession(); else takeText(text, name); } else takeText(text, name);
      }
      if (set.session && sound.done) await lineUp();
      table.draw(); changed();
    } catch (error) { form.say("list", `${name}: ${error.message}`, true); }
  }

  async function takeImage(blob) {
    try { const whole = await createImageBitmap(blob), by = Math.min(1, 2560 / Math.max(whole.width, whole.height)); image = by < 1 ? await createImageBitmap(whole, { resizeWidth: Math.round(whole.width * by), resizeHeight: Math.round(whole.height * by), resizeQuality: "high" }) : whole; form.ground("image"); changed(false); }
    catch { form.say("list", "This picture cannot be read. Use PNG or JPEG.", true); }
  }
  /** Files in any order: each goes where it belongs. */
  async function take(files) {
    const all = [...files], sort = (f) => (/^image\//.test(f.type) || /\.(png|jpe?g|webp)$/i.test(f.name) ? 2 : /^audio\//.test(f.type) || /\.(wav|mp3|aiff?|flac|m4a|aac|ogg|opus)$/i.test(f.name) ? 0 : 1);
    for (const f of all.filter((x) => sort(x) === 2)) await takeImage(f);
    const heard = all.filter((x) => sort(x) === 0)[0], listening = heard && takeRecording(heard, heard.name);
    for (const f of all.filter((x) => sort(x) === 1)) await takeList(f, f.name);
    await listening;
  }

  /* ---- the file ---- */
  const fileName = (f) => `${([f.dj, f.name].filter(Boolean).join(" - ") || "Set video").replace(/[\\/:*?"<>|\u0000-\u001f]+/g, " ").trim().slice(0, 120)}${f.short ? " (short)" : ""}.mp4`;
  async function make(given = null) {
    if (making || !sound.done) return null;
    const f = film(), name = fileName(f); let handle = given, own = false;
    if (!handle && globalThis.showSaveFilePicker) { try { handle = await showSaveFilePicker({ suggestedName: name, types: [{ description: "MP4 video", accept: { "video/mp4": [".mp4"] } }] }); } catch (error) { if (error.name === "AbortError") return null; throw error; } }
    if (!handle) { handle = await (await navigator.storage.getDirectory()).getFileHandle(OWN, { create: true }); own = true; }
    making = true; working(true); screen.stop(); form.making(true);
    try {
      const made = await maker.ask("make", { blob: sound.blob, film: f, beats, given: sound.bands, handle, scenes: await scenes, image }, (news) => form.progress(news));
      if (own) download(name, await handle.getFile(), "video/mp4");
      form.made(made, given ? "" : name);
      return made;
    } catch (error) { form.failed(error.message === "stopped" ? "Stopped. No file was made." : error.message, error.message !== "stopped"); return null; } finally { making = false; working(false); form.making(false); }
  }

  const screen = preview({ film, parts }), table = songTable({ get: () => ({ songs: set.songs, offset: set.found - form.values().nudge }), now: screen.place, go: screen.show, changed: () => { set.untimed = null; changed(); } });
  const form = mountForm({ take, takeText: (text) => { try { takeText(text, "what you pasted"); table.draw(); changed(); } catch (error) { form.say("list", error.message, true); } }, changed: (songs) => { if (songs) table.draw(); changed(songs); }, place: screen.place, make: () => make().catch((error) => form.failed(error.message, true)), cancel: () => maker.stop() });
  root.replaceChildren(h("div", { class: "tool" }, form.zone, ...form.news, h("div", { class: "tool-columns" }, h("div", { class: "tool-side" }, screen.node, h("section", { class: "tool-card", "aria-label": "Songs" }, h("h2", {}, "Songs"), table.node)), form.node)));
  takeDrops(form.zone, root, async (transfer) => take((await droppedFiles(transfer)).map(({ file }) => file)));

  const scenes = fetch(SCENES).then((r) => (r.ok ? r.arrayBuffer() : Promise.reject(new Error("wasm/vj.wasm did not load")))).then((bytes) => WebAssembly.compile(bytes));
  scenes.then((module) => Vj.load(module)).then((ready) => { vj = ready; form.scenes(vj.names()); changed(); }).catch(() => { form.scenes(null); changed(false); });
  navigator.storage?.getDirectory?.().then((folder) => folder.removeEntry(OWN)).catch(() => {});      // the one of last time is downloaded by now
  changed();
  return { leave: screen.stop, take, make, show: screen.show, state: () => ({ film: film(), recording: { name: sound.name, seconds: sound.seconds, done: sound.done }, beats, making, how: form.linedText() }) };
}
