/* The playtester's hands and eyes: a player as shipped, keys by their names, sheets of pictures. For play-*.mjs and playtest-*.test.js. GPL-3.0-or-later. */
import fs from "node:fs";
import { boot, press, turn, KEY, OP, SHIPPED, logged } from "./fixtures/sim.mjs";
import { screenPixels, png } from "../tools/png.mjs";
import { compileMenu } from "../sim/menu-host.js";
const OTHER = process.env.WASM ? { module: await compileMenu(fs.readFileSync(process.env.WASM)) } : {};
import { madeUpLibrary } from "../sim/library-made-up.js";
export { KEY, OP, SHIPPED, logged, press, turn, madeUpLibrary };
export const SHOTS = process.env.SHOTS ?? new URL("../../shots/", import.meta.url).pathname;
export const EXPERIMENTAL = "fast_load=on deckc_stream_flac=on stems4=on mtlight=on rescue_share=on custom_sleep=10 min;deckc_decks=4 decks;automix_key=on;riser=on;smooth_wave=on;graphics_chip=on;list_inside=on;test_profile=developer;telemetry=on".replace(/ (?=[a-z0-9_]+=)/g, ";").split(";").map((x) => x.replace("=", " = "));
export const config = (lines = []) => { const names = lines.map((l) => l.split(" = ")[0]); return `${SHIPPED.split("\n").filter((l) => !names.some((n) => l.startsWith(`${n} = `))).join("\n")}\n${lines.join("\n")}\n`; };
/** empty: both decks empty, as after power-on. splash: with it. */
export async function dj({ lines = [], library, empty = true, splash = false, tips = true } = {}) {
  const e = await boot("", { config: config([...(splash ? [] : ["splash = instant"]), ...lines]), asIs: true, tips, ...OTHER, ...(library ? { library } : {}) });
  if (empty) for (const d of [0, 1]) { e.decks[d].playing = false; Object.assign(e.decks[d], { track: null, analysis: null, positionMs: 0, spin: 0, memoryCues: [], hotCues: Array(8).fill(null) }); e._deckLoaded(d, null); }
  e.step(splash ? 100 : 600);
  return hands(e);
}
export const SRC = { MIDI: 0x0201, REKORDBOX: 0x0202, USB1: 0x0203, USB2: 0x0204, REC: 0x0401, MARK: 0x0409, QUANT: 0xc30c, TIME: 0x430b };
/* The player's own screen for a moment between two of ours: e.flashes. A small sign is no screen */
export function watch(e) {
  const step = e.step.bind(e), full = (v) => Boolean(v && v.w === 800 && v.h > 300); let was = null, lost = 0;
  e.flashes = []; e.keys = []; const key = e.key.bind(e); e.key = (...a) => { e.keys.push(a.slice(0, 3).join(":")); if (e.keys.length > 40) e.keys.shift(); return key(...a); };
  e.step = (ms) => { let left = ms; while (left > 0) { const n = left > 2000 ? left - 1000 : Math.min(15, left); step(n); left -= n; const on = e.menu.api.studio_view_on(), v = on && { w: e.menu.api.studio_view_w(), h: e.menu.api.studio_view_h() }, name = on ? e.menu._string(e.menu.api.studio_view_name()) : "none";
    if (full(v)) { if (lost && was && e.time - lost < 1000) e.flashes.push({ at: e.time, from: was, by: e.gap, to: name, ms: e.time - lost, keys: e.keys.slice(-6).join(" ") }); lost = 0; was = name; } else if (was && !lost) { lost = e.time; e.gap = name; } } };
}
export function hands(e) {
  const d = { e, sheet: [] };
  const both = (name) => /^COLOR_/.test(name);      /* a COLOR FX button comes twice, once for each channel (HARDWARE.md) */
  d.k = (name, ch = 0, ms = 60, after = 400) => { if (both(name)) { for (const c of [1, 2]) e.key(KEY[name], c, OP.DOWN); e.step(ms); for (const c of [1, 2]) e.key(KEY[name], c, OP.UP); e.step(15 + after); return d; } press(e, KEY[name] ?? SRC[name], ch, ms); e.step(after); return d; };
  d.down = (name, ch = 0, ms = 30) => { e.key(KEY[name] ?? SRC[name], ch, OP.DOWN); e.step(ms); return d; };
  d.up = (name, ch = 0, ms = 30) => { e.key(KEY[name] ?? SRC[name], ch, OP.UP); e.step(ms); return d; };
  d.push = (after) => d.k("KNOB", 0, 60, after); d.back = () => d.k("BACK"); d.t = (n) => { for (let i = 0; i < Math.abs(n); i += 1) turn(e, Math.sign(n)); e.step(200); return d; };
  d.sh = (name, ch = 0, side = 1, ms = 60) => { d.down("SHIFT", side); d.k(name, ch, ms, 60); d.up("SHIFT", side); e.step(300); return d; };
  d.pad = (n, ch = 1, ms = 60) => { press(e, KEY.PAD1 + n - 1, ch, ms); e.step(200); return d; };
  d.p = (what, deck = 1, value) => { e.player(what, deck - 1, value); e.step(60); if (["sync", "loop-in", "time-mode"].includes(what)) e.player("release", deck - 1, what); if (what === "call") e.player("release", deck - 1, value < 0 ? "call-back" : "call"); e.step(200); return d; };      /* PLAY, CUE, SYNC ...: controls the player has itself */
  d.w = (ms) => { e.step(ms); return d; };
  d.knob = (id, to, ms = 600) => { const from = e.panel[id]; for (let i = 1; i <= 20; i += 1) { e.player(id, 0, from + (to - from) * i / 20); e.step(ms / 20); } e.step(200); return d; };
  d.both = (ms = 600) => { d.down("SHIFT", 1).down("SHIFT", 2, ms).up("SHIFT", 1).up("SHIFT", 2); e.step(800); return d; };
  d.top = () => e.snapshot().overlay; d.view = () => e.screenState().overlay;
  d.words = () => { const o = d.view(); return o ? [...new Set(e.menu.texts().map((x) => x.text))].filter((x) => x !== "WELCOME TO").join(" | ") : `(stock ${e.screenState().stockScreen}${e.menu.stockMenu() ? " + stock menu" : ""})`; };
  d.state = () => { const s = e.snapshot(), x = s.deck3; return `t=${(s.time / 1000).toFixed(1)} top=${s.overlay} menu=${s.menu.open ? `${s.menu.page}/${s.menu.label}=${s.menu.value}` : "-"} stock=${e.screenState().stockScreen} | ${s.decks.map((k, i) => `D${i + 1}:${k.title || "-"}${k.playing ? " PLAY" : ""}${k.sync ? " SYNC" : ""}${k.loop?.active ? ` LOOP${k.loop.beats}` : ""} ${k.bpm.toFixed(1)} ${k.padMode}`).join(" | ")} | D3 song${x.song} plays${x.plays} hands${x.hands} vol${x.volume} wait${x.wait}; D4 ${x.four} hands${x.fourHands} vol${x.fourVolume}; shown${x.shown} keep${s.keep}`; };
  d.say = (label = "") => { console.log(`[${label}] ${d.state()}`); return d; };
  d.read = (label = "") => { console.log(`[${label}] ${d.words()}`); return d; };
  /* What the eye sees: 800 x 480, the stock screen as grey with its name in the label */
  d.look = (label) => { const o = d.view(), rgb = Buffer.alloc(800 * 480 * 3, 60); if (o) { const px = screenPixels(o); for (let y = 0; y < o.h && o.y + y < 480; y += 1) px.copy(rgb, ((o.y + y) * 800 + o.x) * 3, y * o.w * 3, (y * o.w + Math.min(o.w, 800 - o.x)) * 3); } d.sheet.push({ label, rgb, seen: o ? `${o.name} ${o.w}x${o.h}+${o.x}+${o.y}` : `STOCK ${e.screenState().stockScreen}` }); return d; };
  d.one = (file) => { d.look(file); const { rgb } = d.sheet.pop(); fs.writeFileSync(`${SHOTS}${file}.png`, png(rgb, 800, 480)); return d; };
  /* All looks since the last sheet, two beside each other */
  d.save = (file, wide = 2) => { const n = d.sheet.length; if (!n) return d; const rows = Math.ceil(n / wide), W = 808 * wide, H = 488 * rows, out = Buffer.alloc(W * H * 3, 200);
    d.sheet.forEach(({ rgb, label, seen }, i) => { const X = (i % wide) * 808, Y = Math.floor(i / wide) * 488; for (let y = 0; y < 480; y += 1) rgb.copy(out, ((Y + y) * W + X) * 3, y * 2400, y * 2400 + 2400); console.log(`  ${file} #${i + 1} ${label}: ${seen}`); });
    fs.writeFileSync(`${SHOTS}${file}.png`, png(out, W, H)); d.sheet = []; return d; };
  d.log = (re) => { for (const l of logged(e).filter((x) => re.test(x))) console.log("   log:", l); return d; };
  return d;
}
