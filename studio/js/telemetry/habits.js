/*
 * ExtendRR Studio, Telemetry: how somebody mixes, over all sessions: length, place, keys, tempo, bass, corrections, effects. One row for each
 * habit with the number it rests on; one with too few mixes is left out. It says what is usual, not what is right. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { AGAIN } from "./evening.js";
import { corrections, hands, ready } from "./learn.js";
import { matched, stripsFor } from "./many.js";
import { MEASURES, TREND, keySteps, lengths, mixesOf, places, spread } from "./numbers.js";
import { keysText, lasted, lengthText, placesText, plural } from "./words.js";

const LEAST = TREND.mixes, whole = (v) => String(Math.round(v)), half = (x, unit, form = whole) => `Half of them are between ${form(x.low)} and ${form(x.high)} ${unit}.`;
const sum = (list) => list.reduce((a, b) => a + b, 0), beats = (n) => plural(Math.max(1, Math.round(n)), "beat");

/** -> [{ key, name, value, note, measure (of numbers.js, to follow it over time), chart }] */
export function habitsOf(sessions) {
  const mixes = mixesOf(sessions), out = [], add = (key, name, value, note, more = {}) => out.push({ key, name, value, note, ...more });
  const l = lengths(sessions), p = places(sessions), k = keySteps(sessions), by = matched(sessions), tempo = spread(mixes.map(MEASURES.tempo.of));
  if (l.n >= LEAST) add("length", "Length of a mix", `usually ${beats(l.middle)}`, lengthText(l), { measure: "length", chart: "length" });
  const part = p.rows[0]?.name === "Full" ? "full part" : p.rows[0]?.name.toLowerCase();
  if (p.n >= LEAST) add("start", "Start of the new song", `most often in the ${part} of the old one`, placesText(p), { chart: "start" });
  if (k.n >= LEAST) add("key", "Keys", `${k.rows[0].n + k.rows[1].n} of ${k.n} match`, `${keysText(k)} The same key, the relative key and one step on the key wheel match.`, { measure: "key", chart: "key" });
  if (tempo.n >= LEAST) add("tempo", "Tempo", `usually ${tempo.middle.toFixed(1)} % from song to song`, `${plural(tempo.n, "mix", "mixes")}. ${half(tempo, "%", (v) => v.toFixed(1))}`, { measure: "tempo" });
  if (by.hand.n >= LEAST) add("beats", "Beats, by hand", `${whole(by.hand.middle)} ms apart`, `${plural(by.hand.mixes, "mix", "mixes")} by hand. ${half(by.hand, "ms")} From about ${AGAIN.apart} ms you hear two separate kicks.`, { measure: "apart" });
  if (by.sync.mixes) add("sync", "SYNC", `in ${by.sync.mixes} of ${plural(mixes.length, "mix", "mixes")}`, by.sync.n >= LEAST ? `Here the beats are ${whole(by.sync.middle)} ms apart.` : "SYNC was on at least for a moment.", { measure: "synced" });
  const bass = mixes.filter((m) => m.bass), swapped = bass.filter((m) => m.bass.swapped), both = bass.filter((m) => m.bass.togetherBeats >= AGAIN.basses).length;
  if (bass.length >= LEAST) add("bass", "Bass", `swapped in ${swapped.length} of ${plural(bass.length, "mix", "mixes")}`, `${swapped.length ? `With LOW, usually in ${beats(spread(swapped.map((m) => m.bass.took)).middle)}. ` : ""}Both basses played together for ${AGAIN.basses} beats or more in ${both || "none"}.`, { measure: "bass" });
  const fixed = sessions.map(corrections), n = sum(fixed.map((x) => x.n)), none = sum(fixed.map((x) => x.none));
  if (mixes.length >= LEAST) add("corrections", "Corrections while mixing", n ? `${(n / mixes.length).toFixed(1)} in a mix` : "none", n ? `${none} of ${plural(mixes.length, "mix", "mixes")} without corrections. ${sum(fixed.map((x) => x.jog))} with the jog wheel, ${sum(fixed.map((x) => x.tempo))} with the TEMPO slider.` : "");
  const soon = spread(sessions.flatMap((r) => r.changes.filter((c) => !c.during).map((c) => c.ready)));
  if (soon.n >= LEAST) add("ready", "Next song loaded", `usually ${lasted(soon.middle)} before it starts`, lasted(soon.low) === lasted(soon.high) ? "" : `Half of the times between ${lasted(soon.low)} and ${lasted(soon.high)}.`);
  const did = sessions.map((r) => hands(r, stripsFor(r))), hours = sum(sessions.map((r) => r.line.end)) / 3600000, of = (pick) => sum(did.map(pick));
  const hour = (what, count) => (count ? `${what} ${count / hours >= 1.5 ? `${whole(count / hours)} times` : count / hours >= 0.5 ? "once" : "less than once"}` : ""), hourly = (...list) => `${list.filter(Boolean).join(", ")} an hour`;
  const colour = of((x) => x.colour.times), beatFx = of((x) => x.beatFx.times), loops = of((x) => x.loops), jumps = of((x) => x.cues + x.beatJumps);
  if (hours >= 0.5) {
    add("effects", "Effects", colour || beatFx ? hourly(hour("Color FX", colour), hour("Beat FX", beatFx)) : "none", colour || beatFx ? `Color FX ${plural(colour, "time")}, Beat FX ${plural(beatFx, "time")} in all sessions together.` : "");
    if (loops || jumps) add("loops", "Loops and jumps", hourly(hour("loops", loops), hour("jumps", jumps)), `${plural(loops, "loop")}, ${plural(of((x) => x.cues), "jump")} to a cue and ${plural(of((x) => x.beatJumps), "beat jump")} in all sessions together.`);
  }
  return out;
}
/** The first line over all sessions: the two or three habits that say most. */
export function habitAnswer(rows) {
  const has = (key) => rows.find((x) => x.key === key)?.value, length = has("length"), keys = has("key"), hand = has("beats");
  const words = [length ? `you usually mix for ${length.replace("usually ", "")}` : "", hand ? `your beats are ${hand} by hand` : "", keys ? `${keys.replace(" match", "")} keys match` : ""].filter(Boolean), last = words.pop();
  const line = words.length ? `${words.join(", ")}${words.length > 1 ? "," : ""} and ${last}` : last ?? "not enough mixes yet to speak of habits";
  return `${line[0].toUpperCase()}${line.slice(1)}`;
}
