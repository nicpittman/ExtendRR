/*
 * ExtendRR Studio, the story of a log: which song was on each deck and when it played. The names are the files' names; the ExtendRR
 * song list and a Telemetry session know better ones. Playing: the log's own DECK lines say it (from test10 on), a session
 * file of the same evening says it, or it is guessed from PLAY, CUE and loading, and marked as a guess. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { CUE, OP, PLAY } from "./keys.js";

/** "/Contents/Someone/Album/03 - Some_Name.mp3" -> "Some Name" */
export function songName(path) {
  const file = String(path ?? "").split("/").pop().replace(/\.[A-Za-z0-9]{2,4}$/, "").replace(/_/g, " ").trim(), short = file.replace(/^\d{1,3}(?:\s*[-.]\s*|\s+)(?=\S{2})/, "");
  return short || file || "a song without a name";
}
/** The player's load record (decks.c): 7 loads, 18 is there, 1 and 6 empty. */
const EMPTY = new Set([1, 6]), LOADING = 7, READY = 18;
/** A name chosen in the ExtendRR song list belongs to a song that comes within this time. */
const ASKED_MS = 60000;
/** The player looks at the record twice while a song comes: the same file within this time is the same load. */
const SAME_MS = 15000;

export function createDecks() {
  const decks = { 1: { songs: [], plays: [], asked: null, loads: 0 }, 2: { songs: [], plays: [], asked: null, loads: 0 } };
  let exact = false;
  const now = (deck) => { const s = decks[deck]?.songs.at(-1); return s && s.to === null ? s : null; };
  const playing = (deck) => { const p = decks[deck]?.plays.at(-1); return p && p.to === null ? p : null; };
  const stop = (deck, t) => { const p = playing(deck); if (p) p.to = t; };
  const start = (deck, t, more) => { if (!playing(deck)) decks[deck].plays.push({ from: t, to: null, ...more }); };
  const end = (deck, t) => { const s = now(deck); if (s) s.to = t; };
  function come(t, deck, { path, usb, id, name = "" }) {
    const d = decks[deck], asked = d.asked && t - d.asked.t < ASKED_MS ? d.asked.name : ""; d.asked = null; end(deck, t); if (!exact) stop(deck, t);
    const song = { from: t, to: null, deck, name: asked || name || songName(path), path, usb, id }; d.songs.push(song); return song;
  }
  return {
    now, playing, exact: () => exact,
    /** -> the song that has just come, or null when the line says nothing new. The log names a song again and again; only a load counts. */
    song(t, { deck, path, usb, id }) {
      const d = decks[deck]; if (!d) return null;
      const old = now(deck); if (old && old.id === id && old.usb === usb && (!d.loads || t - old.from < SAME_MS)) { old.path ||= path; return null; }
      return come(t, deck, { path, usb, id });
    },
    asked(t, { deck, name }) { if (decks[deck]) decks[deck].asked = { t, name }; },
    /** -> { song, ms }: a song is in; song only when it is the same one loaded again, which no other line says. */
    record(t, { deck, state, id }) {
      const d = decks[deck]; if (!d) return null;
      if (EMPTY.has(state)) { end(deck, t); if (!exact) stop(deck, t); d.loads = 0; return null; }
      if (state === LOADING) { d.loads ||= t; if (!exact) stop(deck, t); return null; }
      if (state !== READY || !d.loads) return null;
      const old = now(deck), ms = t - d.loads, again = old && old.id === id && old.from < d.loads; d.loads = 0;
      return { ms, song: again ? come(t, deck, old) : null };
    },
    /** The log's own word. The first of them makes all guesses void. */
    plays(t, { deck, on, sync }) { if (!decks[deck]) return; if (!exact) { exact = true; for (const d of [1, 2]) decks[d].plays = []; } if (on) start(deck, t, { sync }); else stop(deck, t); },
    /** A key: only a guess of what it did. */
    key(t, key, shift) {
      const d = decks[key.channel]; if (exact || shift || !d || key.op !== OP.DOWN || key.repeats || !now(key.channel)) return;
      if (key.id === PLAY) { if (playing(key.channel)) stop(key.channel, t); else start(key.channel, t, { guess: true }); } else if (key.id === CUE) stop(key.channel, t);
    },
    finish(t) { for (const d of [1, 2]) { end(d, t); stop(d, t); } return { songs: { 1: decks[1].songs, 2: decks[2].songs }, plays: { 1: decks[1].plays, 2: decks[2].plays }, exact }; },
  };
}
