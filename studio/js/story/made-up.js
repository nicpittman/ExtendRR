/*
 * ExtendRR Studio, the story of a log: a made-up log, so that the page can be tried without a player, and for the tests. Every line
 * has the exact form that the C source writes; the songs do not exist. The same numbers come out each time.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const SONGS = [["Mirelle Okt", "Paper Harbour", 124], ["Halden Row", "Slow Weather (Dub)", 124.5], ["Ida Sorrel", "Copper Tide", 125], ["The Tin Ferry", "Lantern Signal", 126], ["Quarter Past Blue", "Borrowed Orchard (Extended Mix)", 126], ["Pavel Lindgarn", "North Window", 127.5], ["Nobody", "Salt Engine", 128], ["Mirelle Okt", "Hollow Meadow", 128], ["Halden Row", "Velvet Staircase (Made-Up Remix)", 127], ["Ida Sorrel", "Second Ferry", 126]];
const MODS = "rrfx colorfx practice menu launch_bar tempo_glide pad_lights fxtime mixer jump tempo_ranges set_list wave bar_numbers screen prof headroom fxeq parameter keys beatx flac browse cdjview visualiser slip stems observe telemetry decktest arcade automix radio up_next autoplay warnings covers hot_cue_protect gate_cue tempo_guard bfx_tail fx_page samples deckc".split(" ");
export function random(seed) { let s = seed >>> 0; return () => { s = (s + 0x6d2b79f5) >>> 0; let t = s; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; }; }
const bitsOf = (f) => { const v = new DataView(new ArrayBuffer(4)); v.setFloat32(0, f); return v.getInt32(0); };
const hex = (n) => `0x${n.toString(16).padStart(4, "0")}`;

/** Lines at times, written in any order. */
export class MadeUpLog {
  constructor(seed = 1) { this.rows = []; this.rnd = random(seed); this.turned = new Map(); this.n = 0; }
  say(t, text, tid = 900) { this.rows.push([Math.round(t), this.n++, tid, text]); return this; }
  key(t, id, ch, op, v12 = 0, v16 = 0) { return this.say(t, `OBS_KEY id=${hex(id)} ch=${ch} op=${op} v12=${v12} v16=${v16} v20=0 v24=0 v28=0 v32=0 f32=0.000`, 700); }
  press(t, id, ch = 0, ms = 120) { return this.key(t, id, ch, 0).key(t + ms, id, ch, 2); }
  /** The browse knob: one line a second, how many there were comes with the next. */
  turn(t, steps, ms = steps * 120) { let left = Math.abs(steps); const sign = Math.sign(steps); for (let at = 0; left > 0; at += 1000) { const n = Math.min(left, Math.max(1, Math.ceil((steps * sign * 1000) / Math.max(1000, ms)))); this.key(t + at, 0x4206, 0, 4, sign); if (n > 1) this.say(t + at + 1, `OBS_KEY_REPEATS id=0x4206 ch=0 op=4 count=${n - 1} in the last burst`, 700); left -= n; } return this; }
  /** A knob or fader goes from one place to another (0 to 1). */
  move(t, id, ch, a, b, ms = 1200) {
    const v = (x) => Math.round(x * 1023), name = `${id} ${ch}`, last = this.turned.get(name); this.key(t, id, ch, 5, v(a), bitsOf(a));
    if (last) this.say(t + 1, `OBS_KEY_REPEATS id=${hex(id)} ch=${ch} op=5 count=${last.n} in the last burst, ended at v12=${v(last.to)} v16=${bitsOf(last.to)}`, 700);
    for (let at = 1000; at < ms; at += 1000) this.key(t + at, id, ch, 5, v(a + ((b - a) * at) / ms), bitsOf(a + ((b - a) * at) / ms));
    this.turned.set(name, { to: b, n: Math.max(1, Math.round((ms % 1000) / 25)) }); return this;
  }
  menu(t, page, steps, row, value, key, set, ms = 3000) {
    this.key(t, 0x0205, 0, 0).say(t + 400, "MENU_KEY INFO held 400 ms: opens the menu").say(t + 410, "MENU_OPEN (INFO hold)").say(t + 412, `MENU_PAGE ${page}`).key(t + 600, 0x0205, 0, 2).turn(t + 900, steps);
    const at = t + 900 + Math.abs(steps) * 120 + 500; this.press(at, 0x4206); if (key) this.say(at + 20, `SETTING ${key} = ${set} (MODS menu, until power off)`); this.say(at + 25, `MENU_SET ${row} -> ${value} rc=0`);
    const view = key === "view" || key === "cdjview_layout", end = view ? at + 300 : Math.max(at + 300, t + ms); if (view) this.say(at + 40, `CDJVIEW_SET ${set.replace(/^cdj view$/, "stacked").replace(/^vj view$/, "visualiser")}`); this.say(end, `MENU_CLOSED (${view ? "a view is on" : "BACK"}) after ${end - t - 410} ms, 9 keys held back while open`).say(end + 1, `MENU_VISIT ${end - t - 410} ms, ${Math.abs(steps)} turns, 1 presses, 1 changes; opened by INFO hold, closed by BACK`); return end;
  }
  load(t, deck, nr, usb = 1) {
    const [who, name, bpm] = SONGS[nr % SONGS.length], id = 400 + nr, path = `/Contents/${who}/Made Up/${name}.mp3`;
    this.press(t, 0x4310, deck).say(t + 200, `BROWSE_REC deck=${deck} state=7 music_id node=0 kind=${usb + 1} browse=1 b3=0 id=${id}`).say(t + 210, `BROWSE_ID deck=${deck} device kind ${usb + 1} track id ${id} -> ${nr} MATCH (library '${path}', deck plays '/media/usb1/sda1${path}')`)
      .say(t + 1500, `LOAD .mp3 source 0 rc=0 reader vptr 0x3a7320: /media/usb1/sda1${path}`).say(t + 2600, `BROWSE_REC deck=${deck} state=18 music_id node=0 kind=${usb + 1} browse=1 b3=0 id=${id}`).say(t + 2700, `WAVE deck=${deck} 3-band loaded: 53000 entries, 41 ms`).say(t + 2710, `CFX_BPM ch=${deck - 1} player ${deck - 1}: ${bpm.toFixed(2)} BPM`).say(t + 2720, `PHRASES deck=${deck} 9 from rekordbox`); return bpm;
  }
  deck(t, deck, on, at, bpm, sync = false, heard = true) { this.press(t - 60, on ? 0x4101 : 0x4102, deck); return this.say(t, `DECK ${deck} ${on ? "plays" : "stops"} at ${Math.round(at)} ms of 402000, ${bpm.toFixed(2)} BPM, ${sync ? "SYNC" : "by hand"}, ${heard ? "heard" : "not heard"}`); }
  /** What the core writes every 10 s, and the statistics of each 30 s. */
  measure(from, to, { a = 38, b = 24, screen = "nothing of ours shown", view = false, left = 262 } = {}) {
    for (let t = from; t < to; t += 10000) {
      const x = Math.max(4, a + (this.rnd() - 0.5) * 9), y = Math.max(3, b + (this.rnd() - 0.5) * 8);
      this.say(t, `CPU 10.0 s: player ${(x + y).toFixed(1)} % (100 % = one core); cpu0 busy ${x.toFixed(1)} % iowait 1.8 %, cpu1 busy ${y.toFixed(1)} % iowait 0.0 %; threads 92 (0 ended); ${screen}, Waveform 3-BAND, Song list ExtendRR, Playhead LEFT; cost 8006 us`);
      this.say(t + 1, `CPU_T tid 701 'gui_task' ${(x * 0.6).toFixed(1)} % cpu0`).say(t + 2, `CPU_T tid 702 'JuceALSA' ${(y * 0.55).toFixed(1)} % cpu1`).say(t + 3, `CPU_T tid 703 'Ui_CycleTask' ${(x * 0.2).toFixed(1)} % cpu0`);
      if (view) this.say(t + 4, `CPU_T tid 904 'xrr-cdjview' ${(y * 0.35).toFixed(1)} % [cdjview] cpu1`);
      if (((t - from) / 10000) % 3 === 0) { this.say(t + 5, `SCREEN_STAT 30 s: ${view ? 590 : 600} frames = ${view ? "19.7" : "20.0"}/s, draw avg ${(16 + this.rnd() * 3).toFixed(1)} ms max ${(26 + this.rnd() * 12).toFixed(1)} ms, 0 over 50 ms; playhead LEFT`).say(t + 6, `WAVE_STAT columns asked 1200, ours 1200`).say(t + 7, `OVERVIEW_STAT filled 0`); if (view) this.say(t + 8, `CDJVIEW_STAT 30 s: ${Math.round(590 + this.rnd() * 20)} frames, 8 ms each (most ${Math.round(10 + this.rnd() * 6)}), 0 KB copied a second`); }
      if (((t - from) / 10000) % 6 === 0) this.say(t + 9, `MEM player rss 188 MB (peak 191 MB), free ${Math.round(left - 60)} MB, cache 60 MB, buffers 4 MB -> available about ${Math.round(left - this.rnd() * 6)} MB`);
    }
    return this;
  }
  start(t, build, { observe = true } = {}) {
    this.say(t, `extendrr v${build.replace(/^v|-.*$/g, "")} (${build}) loaded pid=655 is_msg_thread=0`).say(t + 5, "INSTALL_OK").say(t + 6, "HOOKED one place");
    MODS.forEach((m, i) => this.say(t + 20 + i, `MODULE ${m} ${m === "observe" && !observe ? "OFF" : ["colorfx", "practice", "automix", "radio", "samples", "deckc", "decktest", "headroom", "visualiser", "prof"].includes(m) ? "READY" : "ON"}`));
    return this.say(t + 80, "WAVE_CPU worker: SCHED_IDLE, on cpu1 (core mask 0x1 -> 0x2): it takes only idle time there").say(t + 81, "CDJVIEW_CPU worker: SCHED_IDLE, on cpu1 (core mask 0x1 -> 0x2): it takes only idle time there").say(t + 90, "CORE_READY").say(t + 400, `SPLASH shown 480x200 at 160,140: RRMODS ${build}, ${MODS.length} modules loaded, 0 refused`).say(t + 3400, "SPLASH hidden after 3000 ms (time)");
  }
  text() { return `${this.rows.sort((x, y) => x[0] - y[0] || x[1] - y[1]).map(([t, , tid, s]) => `${t} tid=${tid} ${s}`).join("\n")}\n`; }
}

const MIN = 60000;
/** One evening of 27 minutes: views, songs, effects, a test, a game that falls over, and a little of everything else. */
export function demoLog({ build = "v0.9.2", seed = 7, crash = true, session = null } = {}) {
  const l = new MadeUpLog(seed), at = (m, s = 0) => m * MIN + s * 1000, r = () => l.rnd();
  l.start(37200, build).say(at(0, 41), "BROWSE_DB /media/usb1/sda1: 5242880 bytes, device kind 2; pages 1280; tracks 1204 of 1204; playlists 38; total 640 ms").say(at(0, 41) + 20, "TELEMETRY records, 3213 KB set aside; Save in the menu writes it to the stick");
  l.menu(at(0, 46), "Screen", 3, "Screen", "CDJ VIEW", "view", "cdj view"); l.say(at(0, 49) + 90, "CDJVIEW_SHOWN stacked");
  let deck = 1, nr = 0, bpm = 124; const mix = [];
  for (let t = at(1, 4); t < at(26); t += at(2, 20) + r() * 50000) {
    l.press(t, 0x0208).say(t + 150, "BRW_OPEN level 0, 9 items, cursor 0").turn(t + 700, 4 + Math.floor(r() * 9)).press(t + 2400, 0x4206).say(t + 2500, `BRW_VIEW level=1 src=1 cat=2 n=48 cur=0 'Made up evening'`).turn(t + 3000, 6 + Math.floor(r() * 26)).say(t + 6900, "BRW_CLOSED (LOAD) after 6750 ms, 12 keys held back while open");
    bpm = l.load(t + 6600, deck, nr++); const other = 3 - deck, start = t + 21000 + r() * 9000, sync = r() < 0.4;
    if (sync) l.press(start - 4000, 0x410a, deck); l.move(start - 9000, 0x501b, deck, 0.5, 0, 1400).deck(start, deck, true, 200, bpm, sync, false);
    for (let k = 0; k < 2 + r() * 4; k++) l.key(start + 2000 + k * 900, 0x4306, deck, 0).key(start + 2060 + k * 900, 0x4305, deck, 4, r() < 0.5 ? 2 : -2).key(start + 2300 + k * 900, 0x4306, deck, 2);
    l.move(start + 7000, 0x501d, deck, 0, 1, 5200);
    if (mix.length) { l.move(start + 22000, 0x501b, other, 0.5, 0, 800).move(start + 22300, 0x501b, deck, 0, 0.5, 900).move(start + 40000, 0x501d, other, 1, 0, 4200).deck(start + 47000, other, false, 320000, mix.at(-1).bpm); }
    mix.push({ t: start, deck, bpm }); deck = other;
  }
  for (const [m, s, name, sw] of [[4, 12, "Echo", 5], [6, 3, "Spiral", 7], [9, 41, "Reverb", 1], [17, 20, "Trans", 2], [22, 8, "Roll", 3], [22, 31, "Roll", 3], [24, 50, "Echo", 5]]) { const t = at(m, s); l.move(t - 3000, 0x448e, 0, 0.1, 0.7, 900).press(t, 0x448b).say(t + 10, `HOOK onEv_BeatEffectEnable sw=${sw} ON with override ${sw}(${name})`).press(t + 7400, 0x448b).say(t + 7410, `HOOK onEv_BeatEffectEnable sw=${sw} fxon_before=1`); }
  for (const [m, s, v, w] of [[5, 2, "DOUBLE", "double"], [7, 30, "VERTICAL", "vertical"]]) { const end = l.menu(at(m, s), "CDJ View", 2, "Layout", v, "cdjview_layout", w); l.say(end + 80, `CDJVIEW_SHOWN ${w}`); }
  l.menu(at(8, 40), "EQ and knobs", -5, "Channel EQ", "WIDE", "eqcurve", "wide", 6200); l.press(at(8, 58), 0x50a3, 1).press(at(8, 58) + 1, 0x50a3, 2).move(at(9), 0x509c, 2, 0.5, 0.8, 3000);
  const vj = l.menu(at(9, 58), "Screen", 4, "Screen", "VJ VIEW", "view", "vj view"); l.say(vj + 60, "CDJVIEW_SHOWN visualiser").say(vj + 80, "VISUALISER aurora");
  ["tunnel", "terrain", "swarm"].forEach((p, i) => l.turn(at(10, 12 + i * 13), 1).say(at(10, 12 + i * 13) + 60, `SETTING vj_picture = ${p} (MODS menu, until power off)`).say(at(10, 12 + i * 13) + 90, `VISUALISER ${p}`));
  const game = l.menu(at(11, 2), "Fun", 9, "RR Arcade", "OPEN", null, null, 4000); l.say(game + 30, "ARCADE open").say(game + 60, "CDJVIEW_SHOWN arcade").turn(game + 1200, 2).press(game + 2600, 0x4206).say(game + 2700, "ARCADE kart-song, 1 player, level 2: choose a song").press(game + 6000, 0x4206).say(game + 6100, "ARCADE kart-song, 1 player, level 2: count").say(game + 9200, "ARCADE kart-song, 1 player, level 2: first picture, 14 ms");
  for (let t = game + 9500; t < at(12, 10); t += 2300 + r() * 1500) l.key(t, 0x4305, 1, 4, r() < 0.5 ? 3 : -3).press(t + 700, 0x4102, 1, 380);
  if (crash) l.say(at(12, 11), "CRASH signal 8 (divided by zero), at extendrr.so+0x5b1a2 from extendrr.so+0x5a3b0, address 0x0; CAUGHT: ARCADE is over until power off, all else goes on; mods: kart, 1 player; CALLS extendrr.so+0x5a3b0").say(at(12, 11) + 400, "ARCADE closed: it stopped by itself").say(at(12, 11) + 460, "CDJVIEW_SHOWN visualiser");
  else l.press(at(12, 11), 0x4207).say(at(12, 11) + 20, "ARCADE closed: BACK").say(at(12, 11) + 60, "CDJVIEW_SHOWN visualiser");
  l.say(at(13, 5), "WARN the player says 1 on deck 2: THIS TRACK HAS NO BEAT GRID").press(at(14, 20), 0x020a).say(at(14, 20) + 200, "BROWSE_UI mode=1 device=2 menu=1 songinfo=0 depth=0").say(at(14, 26), "BROWSE_UI mode=1 device=2 menu=0 songinfo=0 depth=0");
  l.menu(at(15, 1), "Tests", 12, "Headroom test", "RUNNING", "headroom", "running"); l.say(at(15, 5), "HEADROOM asks: PUSH starts the test, BACK does not").press(at(15, 7), 0x4206).say(at(15, 7) + 60, "HEADROOM run: All mods on");
  [["as set", 41, 58], ["cdj view = stacked", 39, 66], ["cdj view = vertical", 38, 64], ["vj view = tunnel", 27, 37]].forEach(([what, a, b], i) => l.say(at(15, 24 + i * 17), `HEADROOM ${what}, 15 s: cpu0 idle ${a + 3} % (busiest second ${a} %), cpu1 idle ${b + 2} % (${b} %); memory 219 MB left (156 MB free, the rest is file cache); 0 dropouts in 20774 audio writes, longest gap 1.6 ms; PLAY screen 19.9 pictures a second`));
  l.say(at(16, 16), "HEADROOM_RESULT left at the busiest second: cpu0 27 % (vj view = tunnel), cpu1 37 % (vj view = tunnel); memory 219 MB left (156 MB free, the rest is file cache); dropouts 0");
  l.menu(at(18, 40), "Play", 7, "Beatmatching", "2", "practice", "2"); l.say(at(18, 44), "PRACTICE on, level 2").say(at(18, 47), "PRACTICE round: level 2, deck 2 against deck 1").say(at(20, 2), "PRACTICE done: level 2, 74 points (time 18, tempo 21, beats 19, corrections 9, one 7)").say(at(20, 20), "PRACTICE off after 96 s: 1 rounds, 74 points, best 74");
  l.measure(at(0, 48), at(9, 58), { view: true }).measure(at(9, 58), at(12, 12), { a: 47, b: 52, view: true, left: 251 }).measure(at(12, 12), at(15, 6), { view: true }).measure(at(15, 6), at(16, 16), { a: 71, b: 60, view: true, left: 221 }).measure(at(16, 16), at(26, 30), { view: true, left: 258 });
  l.menu(at(26, 34), "Save", 1, "Save log", "SAVING", "savelog", "saving"); if (session) l.say(at(26, 38), `TELEMETRY saved as ${session.name}, ${session.records} records, 26 KB`); l.say(at(26, 38) + 90, "SAVELOG to /media/usb1/sda1/ExtendRR_LOG");
  l.say(at(3, 33), "A_NEW_PART says something that Studio has no words for yet");
  return l.text();
}
