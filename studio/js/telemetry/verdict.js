/*
 * ExtendRR Studio, Telemetry: one short verdict for each mix, and the three things to work on in a set. Every verdict is a limit that a
 * measured number has passed, and carries that number; where nothing was measured it says so. The limits are the ones of evening.js and
 * learn.js: from about 25 ms on two kicks are heard as two. It judges the hands, not the taste. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { AGAIN } from "./evening.js";
import { BEST } from "./learn.js";
import { place, plural } from "./words.js";

export const FAR_KEY = 2;                  // steps on the wheel of keys: more than this is far apart
const beats = (n) => plural(Math.max(1, Math.round(n)), "beat"), ms = (n) => `${Math.round(n)} ms`;
const bySync = (m) => m.sync?.by === "SYNC";

/** The limits a mix has passed, the one heard most first: [{ kind, word, number, size, why }]. */
export function faults(m) {
  const out = [], both = m.bass?.togetherBeats ?? 0;
  if (m.apart.loose) out.push({ kind: "tempo", word: "Tempos not matched", number: `${m.apart.loose.toFixed(1)} %`, size: m.apart.loose, why: `The tempos were ${m.apart.loose.toFixed(1)} % apart, so the beats drifted apart.` });
  if ((m.apart.typical ?? 0) >= AGAIN.apart) out.push({ kind: "beats", word: "Beats apart", number: ms(m.apart.typical), size: m.apart.typical, why: `The beats were ${ms(m.apart.typical)} apart. From about ${AGAIN.apart} ms you hear two separate kicks.${bySync(m) ? " SYNC was on, so check the beat grids of both songs." : ""}` });
  if (both >= AGAIN.basses) out.push({ kind: "bass", word: "Two basses", number: beats(both), size: both, why: `Both basses played together for ${beats(both)}. ${AGAIN.basses} beats or more count here.` });
  if (m.key && m.key.steps > FAR_KEY && (m.beats ?? 0) >= AGAIN.farBeats) out.push({ kind: "key", word: "Keys far apart", number: `${m.key.steps} steps`, size: m.key.steps, why: `The keys are ${m.key.steps} steps apart, and both songs played together for ${beats(m.beats)}. More than ${FAR_KEY} steps for ${AGAIN.farBeats} beats or more count here.` });
  return out;
}

/** One change of song -> { word, number, why, tone }. tone: clean, fair, again (worth another try) or none (nothing to say). */
export function verdict(m) {
  const none = (word, why) => ({ word, number: "", why, tone: "none" });
  if (m.during) return none("Not counted", `It was during ${m.during}.`);
  if (m.kind === "cut") return none("Cut", "The new song took over in less than 4 beats. A cut has no timing to measure.");
  if (m.kind === "next") return none("No overlap", m.silentMs >= 500 ? `${(m.silentMs / 1000).toFixed(1)} seconds of silence between them.` : "The new song started after the old one had stopped.");
  if (m.begun || m.unfinished) return none("Not completely recorded", m.begun ? "The mix started before the recording." : "The mix was not finished when the recording ended.");
  const [worst] = faults(m); if (worst) return { ...worst, tone: "again" };
  if (m.apart.typical === null) return none("Not enough data", "The beats could not be measured: no beat grid, a loop or SLIP.");
  const apart = ms(m.apart.typical), rest = m.sync?.by === "SYNC" ? "with SYNC" : "by hand";
  if (m.apart.typical > BEST.apart) return { word: "Nearly clean", number: apart, why: `The beats were ${apart} apart, ${rest}. ${BEST.apart} ms or less is clean, ${AGAIN.apart} or more is worth another try.`, tone: "fair" };
  return { word: "Clean", number: "", why: `The beats were ${apart} apart, ${rest}. One bass at a time, no far keys for long.`, tone: "clean" };
}

/** Every mix that was measured: { all (mixes), known, clean, fair, again }. */
export function tally(r) {
  const mixes = r.changes.filter((m) => m.kind === "mix" && !m.during), tones = mixes.map((m) => verdict(m).tone), of = (tone) => tones.filter((x) => x === tone).length;
  return { all: mixes.length, known: mixes.length - of("none"), clean: of("clean"), fair: of("fair"), again: of("again") };
}
/** The first line of a set: how it went, in plain words. */
export function answerOf(r) {
  const t = tally(r), worth = t.again ? `, ${t.again} ${t.again === 1 ? "is" : "are"} worth another try` : "";
  if (!t.all) return "No mix in this set: the songs did not overlap";
  if (!t.known) return `${plural(t.all, "mix", "mixes")}, not enough data to measure the beats`;
  if (t.known === 1) return `The one mix that was measured ${t.clean ? "was clean" : t.fair ? "was nearly clean" : "is worth another try"}`;
  const every = t.known === 2 ? "Both mixes" : `All ${t.known} mixes`;
  if (t.fair === t.known) return `${every} were nearly clean`;
  if (t.clean === t.known) return `${every} were clean`;
  return `${t.clean || "None"} of ${t.known} mixes ${t.clean === 1 ? "was" : "were"} clean${worth || ", the others nearly"}`;
}

/* What to work on. of: the mixes it could happen in; least: so many before it is said. */
const POINTS = [
  { kind: "tempo", title: "Match the tempo before the fader opens", say: (n, of) => `In ${n} of ${of} the two tempos were more than 1 % apart, so the beats drifted apart.`, tip: "Listen in the headphones for some beats which song is ahead, then move the TEMPO slider a little." },
  { kind: "beats", title: "Bring the beats closer together", say: (n, of) => `In ${n} of ${of} the beats were ${AGAIN.apart} ms or more apart: you hear two separate kicks.`, tip: "Push the jog wheel once, then listen before the next push. If they drift again, correct the tempo, not the jog wheel." },
  { kind: "bass", title: "One bass at a time", say: (n, of) => `In ${n} of ${of} both basses played together for ${AGAIN.basses} beats or more.`, tip: "Turn LOW of the new song down before its fader opens. Then swap the two basses at the start of a phrase." },
  { kind: "phrase", title: "Start the new song on a phrase", say: (n, of) => `In ${n} of ${of} the phrases of the two songs did not start on the same beat.`, tip: "Press PLAY on the first beat of a new phrase of the current song. Most phrases start every 32 beats." },
  { kind: "key", title: "Keep far keys short", say: (n, of) => `In ${n} of ${of} the keys were more than ${FAR_KEY} steps apart for ${AGAIN.farBeats} beats or more.`, tip: "Mix such a pair in 16 beats, or choose a next song with a matching key." },
];
const PHRASES_LEAST = 2;                   // one start off the phrase may be meant so

/**
 * At most three points, the one that happened most often first: [{ kind, title, say, tip, places: [{ index (in r.changes), value, where }] }].
 * The places of a point: the worst first.
 */
export function points(r) {
  const whole = r.changes.map((m, index) => ({ m, index })).filter(({ m }) => m.kind === "mix" && !m.during && !m.begun && !m.unfinished), found = [];
  const where = (m) => (m.from.from === null || m.to.from === null ? "" : `Old song at ${place(m.from.from)}, new one at ${place(m.to.from)}`);
  const known = { tempo: ({ m }) => m.apart.loose || m.apart.typical !== null, beats: ({ m }) => m.apart.typical !== null, bass: ({ m }) => m.bass, phrase: ({ m }) => m.off !== null, key: ({ m }) => m.key };
  for (const point of POINTS) {
    const of = whole.filter(known[point.kind]).length;
    const places = whole.flatMap(({ m, index }) => {
      if (point.kind === "phrase") return m.off ? [{ index, value: `${beats(m.off)} off`, size: m.off, where: where(m) }] : [];
      const x = faults(m).find((y) => y.kind === point.kind); return x ? [{ index, value: `${x.number}${point.kind === "beats" ? ` apart${bySync(m) ? ", with SYNC: check the beat grids" : ""}` : point.kind === "bass" ? " together" : " apart"}`, size: x.size, where: where(m) }] : [];
    }).sort((a, b) => b.size - a.size || a.index - b.index);
    if (places.length >= (point.kind === "phrase" ? PHRASES_LEAST : 1)) found.push({ kind: point.kind, title: point.title, tip: point.tip, say: point.say(places.length, plural(of, "mix", "mixes")), places });
  }
  return found.sort((a, b) => b.places.length - a.places.length).slice(0, AGAIN.most);
}
