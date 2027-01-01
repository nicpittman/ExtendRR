/* Someone who presses everything: thousands of keys with a fixed seed, and after them the screen is sane, no module fell over, the
 * decks do what they were told, and BACK gets out. PLAYTEST_SEED, PLAYTEST_KEYS, PLAYTEST_WITH (shipped, exp, groove, four). GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { dj, watch, KEY, OP, EXPERIMENTAL } from "./dj.mjs";

const SEED = Number(process.env.PLAYTEST_SEED ?? 20261231), KEYS = Number(process.env.PLAYTEST_KEYS ?? 4000), ONLY = process.env.PLAYTEST_WITH;
const WITH = { shipped: [], four: ["deckc_decks = 4 decks"], exp: EXPERIMENTAL, groove: [...EXPERIMENTAL, "groove = on"] };
const random = (seed) => () => { seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const SIDE = ["VINYL", "LOAD", "HOT_CUE", "BEAT_LOOP", "BEAT_JUMP", "SLIP_LOOP", "CALL_NEXT", "CALL_PREV", "TRACK_FWD", "TRACK_REV", "SEARCH_FWD", "SEARCH_REV", "PHONES_CUE", "MASTER_TEMPO", "TEMPO_RANGE", "CUE_MEMORY", "USB_STOP"];
const ONE = ["BACK", "BROWSE", "MENU", "INFO", "TAG_LIST", "TAG_TRACK", "DECK_SELECT", "FXON", "BEAT_LEFT", "BEAT_RIGHT", "COLOR_FILTER", "COLOR_PITCH", "COLOR_ECHO", "COLOR_NOISE"];
const PLAYER = ["play", "sync", "master", "loop-in", "loop-out", "reloop", "cue-down", "quantize"];

for (const [name, lines] of Object.entries(WITH)) if (!ONLY || ONLY === name) test(`monkey, ${name}: ${KEYS} keys, seed ${SEED}`, async (t) => {
  const d = await dj({ lines, tips: true }), { e } = d; watch(e);
  const r = random(SEED), pick = (list) => list[Math.floor(r() * list.length)], did = [], seen = {}, blocked = () => e.menu.blocked.size, first = [...e.menu.blocked];
  const tell = () => `\nlast keys: ${did.slice(-14).join(", ")}\n${d.state()}`;
  const said = []; e.on((event) => { if (event.type === "explain" && /simulate this yet|STOCK mode/.test(event.text)) said.push(event.text); });
  const sane = () => {
    assert.equal(e.stopped, null, `ExtendRR stopped: ${e.stopped}${tell()}`); assert.deepEqual([...e.menu.blocked], first, `a module fell over: ${said.join("; ")}${tell()}`);
    const o = d.view(); if (o) assert.ok(o.w > 0 && o.h > 0 && o.x >= 0 && o.y >= 0 && o.x + o.w <= 800 && o.y + o.h <= 480, `overlay ${o.w}x${o.h}+${o.x}+${o.y}${tell()}`);
    seen[d.top()] = (seen[d.top()] ?? 0) + 1;
  };
  let told = 0, gone = 0; const QUIET = /^(TURN|BACK|BROWSE|MENU|INFO|TAG_LIST|TAG_TRACK|DECK_SELECT|BEAT_LEFT|BEAT_RIGHT)/, runs = () => e.decks.map((k) => Boolean(k.playing)), left = (i) => (e.decks[i].analysis?.durationMs ?? e.decks[i].track?.durationMs ?? 0) - e.decks[i].positionMs;
  for (let n = 0; n < KEYS; n += 1) {
    gone = ["none", null, "mods off"].includes(d.top()) ? gone + 1 : 0;       /* the player's own screen: some keys there, and back to ours */
    if (gone === 12) { did.push("SHIFT + TURN"); d.down("SHIFT", 1); d.t(1); d.up("SHIFT", 1); } else if (gone === 16) { did.push("both SHIFT"); d.both(); gone = 0; }
    const before = runs(), rest = [left(0), left(1)];
    const what = r(), side = r() < .5 ? 1 : 2, ms = r() < .08 ? 1100 : r() < .3 ? 250 : 30; let key;
    if (what < .16) { const by = pick([-3, -1, 1, 2, 5]); did.push(`TURN ${by}`); d.t(by); }
    else if (what < .30) { did.push(`PUSH ${ms}`); d.k("KNOB", 0, ms, 60); }
    else if (what < .50) { key = pick(ONE); did.push(`${key} ${ms}`); d.k(key, 0, ms, 60); }
    else if (what < .66) { key = pick(SIDE); did.push(`${key} ${side} ${ms}`); d.k(key, side, ms, 60); }
    else if (what < .76) { const pad = 1 + Math.floor(r() * 4); did.push(`PAD ${pad} side ${side} ${ms}`); d.pad(pad, side, ms); }
    else if (what < .86) { key = pick([...ONE, "KNOB", "LOAD", "SYNC", "PAD1", "PAD4", "VINYL"]); did.push(`SHIFT + ${key} ${side} ${ms}`); d.sh(key, ONE.includes(key) || key === "KNOB" ? 0 : side, side, ms); }
    else if (what < .92) { key = pick(PLAYER); did.push(`${key} ${side}`); d.p(key, side); if (key === "cue-down") d.p("cue-up", side); }
    else if (what < .95) { const a = pick(ONE), b = pick(ONE); did.push(`${a} and ${b} together`); d.down(a).down(b, 0, 60).up(a).up(b); }
    else if (what < .97) { const id = pick(["fader-1", "fader-2", "eq-low-1", "eq-high-2"]), to = pick([0, 400, 900]); did.push(`${id} ${to}`); d.knob(id, to, 200); }
    else if (what < .985) { did.push(`both SHIFT`); d.both(); }
    else { const on = r() < .3 ? 0 : 1; did.push(`stick ${side} ${on ? "in" : "out"}`); d.p("stick", side, on); }
    if (QUIET.test(did.at(-1))) for (const i of [0, 1]) if (before[i] && !e.decks[i].playing && rest[i] > 4000) assert.fail(`Deck ${i + 1} stopped by ${did.at(-1)}${tell()}`);
    if (r() < .02) d.w(8000);
    sane(); for (; told < e.flashes.length; told += 1) e.flashes[told].did = did.slice(-5).join(", ");
  }
  /* the way out: from wherever it is now, ten BACK and at most two SHIFT + BACK are the decks, ours or the player's */
  for (const side of [1, 2]) d.p("stick", side, 1);
  let backs = 0; const decks = () => ["cdjview", "vjview", "deck 3", "deck 4", "none", "song rescue sign", null].includes(d.top()) || (d.top() === "warning line" && d.state().includes("menu=-"));      /* a warning may stand over the decks */
  for (; backs < 15 && !decks(); backs += 1) d.back();
  t.diagnostic(`${backs} x BACK, then ${d.top()}; screens seen: ${JSON.stringify(seen)}; flashes: ${e.flashes.length}`);
  for (const f of e.flashes.slice(0, 12)) t.diagnostic(`flash ${Math.round(f.ms)} ms: ${f.from} > ${f.by} > ${f.to}, at ${Math.round(f.at)}, after ${f.did}`);
  if (process.env.PLAYTEST_LOOK) d.one(`monkey-${name}-${SEED}`);
  assert.ok(backs < 15, `BACK does not get out${tell()}`);
  sane();
});
