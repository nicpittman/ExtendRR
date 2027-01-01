/* The two USB sticks, as a hand pulls them out and puts them back. Whether a
 * song plays on is ExtendRR's own answer (source/src/mods/keep on
 * wasm/keep_host.c). What the others do is the stock player's: a deck that
 * plays loops its last beats (EMERGENCY LOOP), one that stands is empty.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { loadTrack, startLoop } from "./deck.js";

const FIRST_KIND = 2;            /* the player's number for USB 1 */
const EMERGENCY_LOOP = 122;      /* the player's own words over a deck */
const place = (track) => track.source - FIRST_KIND;
const both = (list) => (list.length > 1 ? "both decks" : `deck ${list[0] + 1}`), verb = (list, one, more) => (list.length > 1 ? more : one);

/** That track's stick is out. */
export const stickIsOut = (engine, track) => engine.sticks[place(track)] === false;

/** Pull stick n (0 = USB 1) or put it in (there). Returns what happened, in words. */
export function moveStick(engine, n, there) {
  if (!(n in engine.sticks) || engine.sticks[n] === there) return "";
  const kept = engine.menu.stick(n + FIRST_KIND, there), beats = engine.menu.emergencyBeats(), name = `USB ${n + 1}`;
  engine.sticks[n] = there;
  if (there) return `${name} is inserted again. Its songs are in the list again.`;
  const stays = [], loops = [], empty = [];
  engine.decks.forEach((deck, index) => {
    if (!deck.track || place(deck.track) !== n) return;
    if (kept >> index & 1) { stays.push(index); return; }
    if (!deck.playing) { empty.push(index); loadTrack(deck, null); engine.menu.loadDeck(index, null); return; }
    loops.push(index);
    engine.looping[index] = true;
    startLoop(deck, beats);
    engine.menu.says(index + 1, EMERGENCY_LOOP);
  });
  const says = [                                                          /* one line above the player: the decks that play come first */
    stays.length && (stays.length > 1 ? "both songs are in memory and continue." : `the song on ${both(stays)} is in memory and continues.`),
    loops.length && `${both(loops)} ${verb(loops, "loops its last beats", "loop their last beats")}.${engine.stock ? "" : " With Song rescue on (Menu > Safety) the song plays on."}`,
    empty.length && !loops.length && `${both(empty)} ${verb(empty, "was not playing and is", "were not playing and are")} now empty.`].filter(Boolean);
  return `${name} was removed${says.length ? `: ${says.join(" ")}` : "."}`;
}

/** Another song came onto the deck: the emergency loop is over. */
export function endEmergency(engine, index) {
  if (!engine.looping[index]) return;
  engine.looping[index] = false;
  engine.menu.says(index + 1, 0);
}
