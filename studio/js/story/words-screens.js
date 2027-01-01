/*
 * ExtendRR Studio, the story of a log: words for what was on the screen, what was chosen there, the songs and the player's own
 * messages. A rule: [pattern, words]. words(match) returns { kind, rank, text, ... }, see words.js. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const lower = (s) => String(s).toLowerCase(), upper = (s) => String(s).toUpperCase(), plural = (n, one, many = `${one}s`) => `${Number(n).toLocaleString("en")} ${Number(n) === 1 ? one : many}`;
const seconds = (ms) => { const s = ms / 1000; return s < 10 ? `${s.toFixed(1)} s` : s < 90 ? `${Math.round(s)} s` : `${Math.round(s / 60)} min`; };
const screen = (text, more) => ({ kind: "screens", rank: 1, text, ...more });
const quiet = (kind, text, more) => ({ kind, rank: 3, text, ...more });

/** What the log calls a picture of CDJ View's place -> what stands on the time line: [id, name, detail]. */
const VIEW = {
  double: ["cdj", "CDJ View", "DOUBLE"], single: ["cdj", "CDJ View", "SINGLE"], stacked: ["cdj", "CDJ View", "STACKED"], vertical: ["cdj", "CDJ View", "VERTICAL"], visualiser: ["vj", "VJ View", ""],
  arcade: ["arcade", "RR Arcade", ""], demo: ["demo", "Demo", ""], off: ["stock", "Player's screen", ""], clip: ["vj", "Film", ""], deckdemo: ["demo", "3 and 4 deck demo", ""], lookinside: ["tests", "Look inside", ""], terminal: ["tests", "Terminal", ""], tests: ["tests", "Tests", ""],
};
export const viewOf = (name) => VIEW[lower(name).trim()] ?? ["other", String(name).trim() || "Another picture", ""];
/** The player's own screens: uiBrowse's mode (rr108.h, stockui.c). */
const STOCK = { 1: "", 2: "song list", 3: "tag list", 4: "INFO screen" };

const OPENED = { "INFO hold": "holding INFO", "SHIFT + MENU": "SHIFT + MENU", MENU: "MENU" };
const CLOSED = { "to see it": "to show what was chosen", "a view is on": "a view was chosen", "SHIFT + BACK": "SHIFT + BACK", "top-row button": "a button of the top row", LOAD: "LOAD", "source button": "a USB button" };
const BY = { "SHIFT + BROWSE": "SHIFT + BROWSE", "SHIFT + BACK": "SHIFT + BACK" };
/** Settings whose own name says too little: what they belong to. */
const THING = {
  view: "View", cdjview_layout: "CDJ View", cdjview_look: "CDJ View, deck look", cdjview_other: "CDJ View, other deck", cdjview_phrase: "CDJ View, sections", cdjview_bars: "CDJ View, bars", cdjview_key: "CDJ View, key", cdjview_hide: "CDJ View, hide", cdjview_air: "CDJ View, fader and ON AIR", cdjview_zoom: "CDJ View, zoom", cdjview_fps: "CDJ View, frame rate", smooth_wave: "CDJ View, smooth waveform",
  vj_picture: "VJ View", vj_tracks: "VJ View, song names", vj_pads: "VJ View, pads", radio_play: "Radio plays", radio_order: "Radio, order", radio_key: "Radio, key", radio_songs: "Radio, songs", menu_alpha: "Menu, transparency", menu_style: "Menu, style",
  jog_adjust: "Wheel feel", debug: "Debug log", decktest: "Deck test", headroom: "Headroom test", demo: "Demo", practice: "Beatmatching", radio: "Radio", telemetry: "DJ Telemetry", browser: "Song list", autoplay: "Autoplay", automix: "Automix", mods: "All mods", tempo_ranges: "Own tempo range",
};
export const settingName = (key) => THING[key] ?? null;

export const SCREENS = {
  CDJVIEW_SET: [
    [/^visualiser: it does not run here/, () => ({ kind: "messages", rank: 1, level: "warning", text: "VJ View could not start.", go: { view: "off" } })],
    [/^(\w+)/, ([, v]) => { const [, name, detail] = viewOf(v); return screen(v === "off" ? "Back to the stock screen." : `${name}${detail ? ` ${detail}` : ""} was switched on.`, { go: { view: v } }); }],
  ],
  CDJVIEW_SHOWN: [[/^(.+)$/, ([, v]) => { const [, name, detail] = viewOf(v); return quiet("screens", `${name}${detail ? ` ${detail}` : ""} is on the screen.`, { go: { shown: v } }); }]],
  CDJVIEW_HIDDEN: [[/^(.*?); shown (\d+) times so far$/, ([, why]) => quiet("screens", why === "the other picture takes its place" ? "The picture changes." : `The stock screen opened: ${why}.`, { go: { hidden: why } })]],
  CDJVIEW_OFF: [
    [/^(.+); off until it is switched on again/, ([, why]) => ({ kind: "messages", rank: 1, level: "warning", text: `The view closed: ${why}.`, go: { view: "off" } })],
    [/^$/, () => quiet("screens", "The memory of the picture was released.")],
  ],
  CDJVIEW_KEY: [
    [/^not connected/, () => ({ kind: "messages", rank: 1, level: "warning", text: "SHIFT + BROWSE does not change the view: the button could not be used." })],
    [/^(.+?): (.+)$/, ([, key, view]) => screen(`${/player/.test(view) ? "Back to the stock screen" : view} with ${BY[key] ?? key}.`, { go: { view: /^CDJ/.test(view) ? "cdj" : /^VJ/.test(view) ? "visualiser" : "off" } })],
  ],
  CDJVIEW_STALLED: [[/for (\d+) ms/, ([, ms]) => ({ kind: "messages", rank: 1, level: "warning", text: `The view had no time for ${ms} ms, so the stock screen returned.`, go: { hidden: "no time" } })]],
  CDJVIEW_INFO: [[/^on/, () => quiet("screens", "Song details opened.", { rank: 2, uses: [0x0205] })], [/^off/, () => quiet("screens", "Song details closed.")], [/^no box/, () => quiet("screens", "There was no space for the song details.")]],
  CDJVIEW_QUICK: [[/^(.+?): (.+)$/, ([, what, to]) => ({ kind: "settings", rank: 1, text: `${what}: ${to}, with a shortcut.` })]],
  CDJVIEW_OLD: [[/^(.+)$/, () => quiet("start", "ExtendRR.txt still has the old settings cdjview or visualiser. The setting view is used.")]],
  CDJVIEW_REFUSED: [[/^(.+)$/, ([, why]) => ({ kind: "messages", rank: 1, level: "warning", text: `CDJ View and VJ View cannot run: ${why}.` })]],
  VISUALISER: [
    [/^off$/, () => quiet("screens", "VJ View has no picture now.", { go: { picture: "" } })],
    [/^pads: (.+)$/, ([, whose]) => quiet("screens", `The pads control: ${whose}.`)],
    [/^knob and pads not connected/, () => ({ kind: "messages", rank: 1, level: "warning", text: "VJ View cannot use the knob and the pads." })],
    [/^(.+)$/, ([, name]) => screen(`VJ View shows ${upper(name)}.`, { rank: 2, go: { picture: upper(name) } })],
  ],
  VJ_PICTURE: [[/^(.+)$/, ([, name]) => screen(`VJ View shows ${upper(name)}.`, { rank: 2, go: { picture: upper(name) } })]],
  VJ_PACE: [[/^(\d+) pictures a second \((.+?), busy (\d+) %\)/, ([, rate, , busy]) => ({ kind: "machine", rank: 2, text: `VJ View draws ${rate} frames per second from here on: a frame took ${busy} % of its time.` })],
    [/^draws (.+?) picture \((.+?), busy (\d+) %\)/, ([, which, , busy]) => ({ kind: "machine", rank: 2, text: which === "every" ? "VJ View draws every frame again." : `VJ View draws only ${which} frame: core 2 was ${busy} % busy.` })]],
  CLIP: [[/^picture \d+ is broken/, () => ({ kind: "messages", rank: 2, level: "note", text: "A frame of the film is damaged. The frame before it stayed." })], [/^(\S.*?) is not used: (.+)$/, ([, , why]) => ({ kind: "messages", rank: 1, level: "warning", text: `A film on the stick cannot be used: ${why}.` })], [/^(.+)$/, () => quiet("screens", "A film was read from the stick.", { rank: 2 })]],
  CLIP_SILENT: [[/^/, () => quiet("start", "Films play without sound: the sound output is not available.")]],

  MENU_OPEN: [[/^\((.+?)\)/, ([, by]) => screen(`You opened the menu ${by.startsWith("INFO") ? "by" : "with"} ${OPENED[by] ?? by}.`, { go: { over: "menu" }, uses: [0x0205, 0x020a, 0x4103] })]],
  MENU_CLOSED: [[/^\((.+?)\) after (\d+) ms/, ([, why, ms]) => screen(`The menu closed after ${seconds(ms)}: ${CLOSED[why] ?? why}.`, { rank: 2, go: { over: "menu", off: true } })]],
  MENU_VISIT: [[/^(\d+) ms, (\d+) turns, (\d+) presses, (\d+) changes/, ([, ms, turns, presses, changes]) => quiet("screens", `In the menu for ${seconds(ms)}: ${plural(turns, "step")} with the knob, ${plural(presses, "press", "presses")}, ${plural(changes, "change")}.`, { go: { visit: { ms: +ms, turns: +turns, presses: +presses, changes: +changes } } })]],
  MENU_PATH: [[/^(.+)$/, ([, path]) => quiet("screens", `Where you were in the menu: ${path}.`)]],
  MENU_PAGE: [[/^(.+)$/, ([, page]) => screen(`Menu: the page ${page}.`, { rank: 2, go: { page } })]],
  MENU_ROW: [[/^([^|]*)\|([^|]*)\|([^|]*)/, ([, page, row]) => quiet("screens", `Menu: ${page}${row ? `, on the row ${row}` : ""}.`, { go: { page } })]],
  MENU_KEY: [
    [/tap of (\d+) ms: (.+)$/, ([, , whose]) => quiet("keys", /player/.test(whose) ? "A short INFO press was stock." : "A short INFO press was for the ExtendRR screen.")],
    [/held (\d+) ms: opens|hold opened the menu|opens the menu|closes the menu|closes it/, () => quiet("keys", "The button that opens or closes the menu.")],
    [/box (\d+) is up/, ([, n]) => ({ kind: "messages", rank: 1, level: "note", text: `The menu did not open: a stock message was open (number ${n}).` })],
    [/could not open/, () => ({ kind: "messages", rank: 1, level: "warning", text: "The menu could not open." })],
    [/^(.+)$/, () => quiet("keys", "ExtendRR checked the button press.")],
  ],
  MENU_NOT_OPENED: [[/^(.*)$/, () => ({ kind: "messages", rank: 1, level: "warning", text: "The menu did not open. The knob and BACK are stock." })]],
  MENU_RELEASED: [[/thread (\d+) ms silent/, ([, ms]) => ({ kind: "messages", rank: 1, level: "warning", text: `The menu did not respond for ${seconds(ms)}, so its controls are stock again.` })]],
  MENU_WARNING: [[/message (\d+)/, ([, n]) => ({ kind: "messages", rank: 1, level: "note", text: `The menu closed for a stock message (number ${n}).` })]],
  MENU_PUSH: [[/^(.+): not available/, ([, row]) => ({ kind: "settings", rank: 2, text: `You pushed "${row}" in the menu: it is not available now.` })]],
  MENU_SET: [
    [/^(.+?) -> (.+?) rc=(-?\d+)$/, ([, row, value, rc]) => ({ kind: "settings", rank: 1, level: Number(rc) < 0 ? "warning" : undefined, text: `${row}: ${value}${Number(rc) < 0 ? " was refused" : ""}.`, go: { chosen: { row, value, ok: Number(rc) >= 0 } } })],
    [/^(.+?) -> (.+?) \(/, ([, row, value]) => ({ kind: "settings", rank: 1, text: `${row}: ${value}.`, go: { chosen: { row, value, ok: true } } })],
  ],
  MENU: [[/^Song list -> (\w+)/, ([, v]) => quiet("settings", `BROWSE opens ${/^(?:ExtendRR|RRMOD)/.test(v) ? "the ExtendRR song list" : "the stock list"} now.`)], [/^ready/, () => quiet("start", "The menu is ready.")], [/^thread failed/, () => ({ kind: "messages", rank: 1, level: "warning", text: "The menu could not start." })]],
  MENU_PANEL: [[/^(.+?) hidden \((.+?)\)/, ([, name]) => quiet("screens", `A box closed: ${name}.`)], [/^(.+?): fb1 not available/, ([, name]) => ({ kind: "messages", rank: 1, level: "warning", text: `The box "${name}" is not available.` })]],
  MENU_STYLE: [[/^(.+)$/, ([, v]) => ({ kind: "settings", rank: 1, text: `Menu, style: ${upper(v)}.` })]],
  MENU_SHOT: [[/^/, () => ({ kind: "settings", rank: 1, text: "You started a screenshot." })]],
  MENU_APPLY: [[/^/, () => quiet("settings", "The menu selection was applied.", { group: "apply" })]],
  MENU_SHOWN: [[/^/, () => quiet("technical", "The menu was drawn in a test.", { group: "plane" })]],
  MENU_WAVE: [[/^(.+)$/, ([, v]) => ({ kind: "settings", rank: 2, text: `Waveform: ${upper(v)}.` })]],
  MENU_VISIT_PLAYER: [[/^(.+?) rc=/, ([, what]) => screen(`From the menu to the stock ${what}.`)]],
  MENU_FB1: [[/not shown|failed|not available/, () => ({ kind: "messages", rank: 1, level: "warning", text: "A screen of the menu could not be shown." })], [/^(.*)$/, () => quiet("technical", "The second display layer was set for an ExtendRR screen.", { group: "plane" })]],
  MENU_FB1_PROBE: [[/^/, () => quiet("technical", "The second display layer was tested.", { group: "plane" })]],
  SPLASH: [[/^shown .*?(\d+) modules loaded, (\d+) refused/, ([, on, no]) => screen(`The power-on picture: ${plural(on, "part")} on, ${Number(no) ? `${no} refused` : "none refused"}.`, { rank: 2, go: { over: "splash" } })], [/^hidden/, () => quiet("screens", "The power-on picture closed.", { go: { over: "splash", off: true } })], [/^(.+)$/, ([, what]) => quiet("screens", `The power-on picture: ${what}.`)]],
  SHIFT_SHEET: [[/^not there/, () => ({ kind: "messages", rank: 1, level: "warning", text: "The SHIFT list cannot be shown: the buttons cannot be read." })], [/^(\d+) keys/, ([, n]) => screen(`SHIFT was held: the list of its ${n} functions was shown.`, { rank: 2, uses: [0x4103] })]],
  SHIFT_SCREEN: [[/^(.+?) rc=(-?\d+) \((.*)\)/, ([, v, , by]) => screen(`Screen: ${upper(v)}, with ${by}.`)]],
  SHIFT_NO_ROOM: [[/^(.+)$/, ([, k]) => quiet("start", `No space for a SHIFT function: ${k}.`)]],
  HOME: [[/still up/, () => ({ kind: "messages", rank: 2, level: "note", text: "The stock screen did not close at once. ExtendRR tried again." })], [/^(.+)$/, () => screen("Back to the PLAY screen.", { rank: 2 })]],
  SCREENS: [[/^(\w+)/, ([, v]) => ({ kind: "settings", rank: 1, text: `All screens: ${/^(?:ExtendRR|RRMOD)/.test(v) ? "ExtendRR" : "stock"}.` })]],
  BOTH_SHIFT: [[/held (\d+) ms: all mods (\w+)/, ([, , v]) => ({ kind: "settings", rank: 1, text: `All mods ${v}, with both SHIFT buttons held.` })], [/^(\S+) does not go/, () => ({ kind: "messages", rank: 1, level: "warning", text: "An ExtendRR picture did not close, so the display layer was switched off." })]],
  SLEEP: [[/^no stick is in/, () => quiet("machine", "No stick was in. The stock player would have switched itself off after 20 minutes; ExtendRR kept it on.")], [/^(.+)$/, ([, v]) => quiet("machine", `Auto screen off: ${v}.`)]],
  STOCK_REST: [[/^(.+?) \(/, ([, v]) => quiet("machine", `Hidden stock screen: ${v}.`)]],
  ASSISTANT: [[/^says: (.+)$/, ([, what]) => quiet("screens", `The Lizard Assistant said: "${what}"`, { rank: 2 })], [/^(?:off|helpful|sassy|unhinged)$/, ([what]) => quiet("screens", `The Lizard Assistant is ${what}.`, { rank: 2 })], [/^/, () => quiet("screens", "The Lizard Assistant left.", { rank: 3 })]],
  TIPS: [[/^(.+)$/, ([, what]) => quiet("screens", `Tips: ${what}.`, { rank: 2 })]],
  LOOKINSIDE: [[/^/, () => ({ kind: "messages", rank: 2, level: "note", text: "Look inside: one item did not respond and was skipped." })]],
  TERMINAL: [[/^/, () => quiet("start", "The terminal has no pads and no save: the buttons could not be used.")]],

  BRW_OPEN: [[/^level (\d+), (\d+) items/, ([, , n]) => screen(`The ExtendRR song list opened, ${plural(n, "row")}.`, { go: { over: "list" }, uses: [0x0208, 0x4103] })]],
  BRW_CLOSED: [[/^\((.+?)\) after (\d+) ms/, ([, why, ms]) => screen(`The song list closed after ${seconds(ms)}: ${CLOSED[why] ?? why}.`, { rank: 2, go: { over: "list", off: true } })]],
  BRW_VIEW: [[/^level=(\d+) src=(-?\d+) cat=(-?\d+) n=(\d+) cur=(-?\d+) '(.*?)'?$/, ([, level, , , n, , name]) => ({ kind: "screens", rank: 2, text: name ? `In the song list: «${name}», ${plural(n, "row")}.` : `In the song list: ${plural(n, "row")}.`, names: [name], group: "listview", go: { list: { level: +level, name } } })]],
  BRW_OPEN_KEY: [[/^(.+)$/, () => quiet("keys", "The button for the song list.")]],
  BRW_NOT_OPENED: [[/^/, () => ({ kind: "messages", rank: 1, level: "warning", text: "The ExtendRR song list could not open." })]],
  BRW_FALLBACK: [[/^/, () => ({ kind: "messages", rank: 1, level: "warning", text: "BROWSE opened the stock list instead of the ExtendRR song list." })]],
  BRW_INFO: [[/^on/, () => quiet("screens", "Song details opened in the list.", { rank: 2 })], [/^/, () => quiet("screens", "Song details closed in the list.")]],
  BRW_ORDER: [[/^(.+?), filter (.+?): (\d+) items/, ([, order, filter, n]) => ({ kind: "screens", rank: 2, text: `Song list by ${lower(order)}${/none|off|all/i.test(filter) ? "" : `, only ${filter}`}: ${plural(n, "song")}.` })]],
  BRW_FIND: [[/^(\d+) letters, (\d+) songs, (\d+) ms/, ([, a, n]) => ({ kind: "screens", rank: 2, text: `Search with ${plural(a, "letter")}: ${plural(n, "song")} found.`, group: "find" })]],
  BRW_MIX: [[/^(\d+) of (\d+) songs listed/, ([, a, b]) => screen(`Best matches: ${a} of ${plural(b, "song")}.`)], [/^for deck (\d)/, ([, d]) => quiet("screens", `Best matches for deck ${d}.`)]],
  BRW_RELOAD: [[/^/, () => quiet("screens", "The song list changed: a stick was inserted or removed.", { rank: 2 })]],
  BRW_STOCK: [[/^/, () => screen("You opened the stock list.")]],
  BRW_KEYS: [[/^/, () => ({ kind: "messages", rank: 1, level: "warning", text: "Some buttons of the song list are not available. They are stock." })]],
  BROWSE_UI: [[/^mode=(\d+) device=(\d+) menu=(\d+) songinfo=(\d+) depth=(\d+)/, ([, mode, , menu, info, depth]) => {
    const list = STOCK[mode] ?? `screen ${mode}`, what = Number(menu) ? "menu" : Number(info) ? "song details" : list;
    return quiet("screens", what ? `Stock ${what}${list && !Number(menu) && Number(depth) ? `, ${depth} deep` : ""}.` : "The stock PLAY screen.", { rank: 2, group: "stockui", uses: [0x0208, 0x0209, 0x020a, 0x0205, 0x4207, 0x4206], go: { ui: { mode: +mode, menu: +menu, info: +info, name: what } } });
  }]],
  UPNEXT: [[/^taken out: (\d+)/, ([, n]) => ({ kind: "songs", rank: 1, text: `A song was removed from Up Next: ${n} left.` })], [/^(\d+) played: (\d+)/, ([, , n]) => ({ kind: "songs", rank: 1, text: `Up Next: the next song was used, ${n} left.` })], [/^cleared: (\d+)/, ([, n]) => ({ kind: "songs", rank: 1, text: `Up Next was cleared: ${plural(n, "song")}.` })], [/not certain which song/, () => ({ kind: "messages", rank: 1, level: "note", text: "Up Next did not add a song: the selected song was not clear." })], [/^the player's list: USB(\d)/, ([, usb]) => ({ kind: "songs", rank: 1, text: `A song of USB ${usb} was added to UP NEXT from the stock list.` })], [/^(.+?): (\d+) in the queue/, ([, how, n]) => ({ kind: "songs", rank: 1, text: `Up Next (${how}): ${plural(n, "song")} waiting.` })]],

  BRW_LOAD: [
    [/^refused/, () => ({ kind: "messages", rank: 1, level: "warning", text: "The ExtendRR song list cannot load songs: the loading function of the player is not the expected one." })],
    [/^deck=(\d) USB(\d) track id (\d+) '(.*)': (.+?) \(rc=(-?\d+)\)/, ([, d, usb, , name, how, rc]) => ({ kind: Number(rc) === 1 ? "songs" : "messages", rank: Number(rc) === 1 ? 2 : 1, level: Number(rc) === 1 ? undefined : "warning", names: [name], text: Number(rc) === 1 ? `Load on deck ${d}: «${name}» from USB ${usb}.` : `Deck ${d} did not load «${name}»: ${how}.`, go: { asked: { deck: +d, name, usb: +usb } }, uses: [0x4310] })],
    [/^deck=(\d) confirmed: .*USB(\d) id (\d+) .*after (\d+) ms/, ([, d, , , ms]) => quiet("songs", `Deck ${d} has the song after ${seconds(ms)}.`, { go: { loadTook: { deck: +d, ms: +ms } } })],
    [/^deck=(\d) (NOT loaded|NOT confirmed)/, ([, d]) => ({ kind: "messages", rank: 1, level: "warning", text: `Deck ${d} did not load the song. A playing deck cannot load a song.` })],
    [/^deck=(\d) id \d+ by hand: the deck is loading/, ([, d]) => ({ kind: "songs", rank: 1, text: `LOAD was pressed while deck ${d} was still loading. The song loads next.` })],
    [/^deck=(\d) the kept press for id \d+ is over after (\d+) ms: (.+)$/, ([, d, ms, why]) => ({ kind: "messages", rank: 1, level: "note", text: `The waiting LOAD for deck ${d} was cancelled after ${seconds(ms)}: ${why}.` })],
    [/^deck=(\d) id \d+ not asked: a song loaded by hand/, ([, d]) => ({ kind: "songs", rank: 2, text: `Automix or AUTO PLAY did not use deck ${d}: a song you loaded has priority there.` })],
    [/^deck=(\d) is loading/, ([, d]) => ({ kind: "messages", rank: 2, level: "note", text: `Deck ${d} was still loading, so it could not load another song.` })],
  ],
  BROWSE_ID: [                                                         // while a song comes, the deck still names the one before: the library's name counts
    [/^deck=(\d) device kind (\d+) track id (\d+) -> \S+ (MATCH|same id, other file) \(library '(.*?)', deck plays '(.*)'\)/, ([, d, kind, id, , path]) => ({ kind: "songs", rank: 1, names: [path], text: "", go: { song: { deck: +d, usb: Number(kind) - 1, id: +id, path } } })],
    [/^deck=(\d) device kind (\d+) track id (\d+): not in any parsed library \(deck plays '(.*)'\)/, ([, d, kind, id, path]) => ({ kind: "songs", rank: 1, names: [path], text: "", go: { song: { deck: +d, usb: Number(kind) - 1, id: +id, path } } })],
  ],
  BROWSE_REC: [[/^deck=(\d) state=(\d+) .*?id=(\d+)/, ([, d, state, id]) => quiet("songs", { 1: `Deck ${d} is empty.`, 7: `Deck ${d} is loading.`, 18: `Deck ${d} is loaded.`, 6: `Deck ${d} was unloaded.` }[state] ?? `Deck ${d}: load state ${state}.`, { group: "record", go: { record: { deck: +d, state: +state, id: +id } } })]],
  LOAD: [[/^(\.\w+|\S+) source (\d+) rc=(-?\d+) .*?: (.*)$/, ([, type, , rc, path]) => (Number(rc) ? { kind: "messages", rank: 1, level: "warning", names: [path], text: `A ${type.replace(".", "").toUpperCase()} file could not be opened.` } : quiet("songs", `A ${type.replace(".", "").toUpperCase()} file was opened.`, { names: [path], go: { file: path } }))]],
  DECK: [
    [/^(\d) (plays|stops)(?: at (-?\d+) ms)?(?: of (\d+))?(?:, ([\d.]+) BPM)?(?:, (SYNC|by hand))?(?:, (heard|not heard))?/, ([, d, how, at, , bpm, sync, heard]) => ({ kind: "songs", rank: 1, text: `Deck ${d} ${how}${at && Number(at) >= 0 ? ` at ${Math.floor(at / 60000)}:${String(Math.floor(at / 1000) % 60).padStart(2, "0")} of its song` : ""}${bpm && how === "plays" ? `, ${bpm} BPM` : ""}${sync === "SYNC" ? ", SYNC on" : ""}${heard === "not heard" && how === "plays" ? ", fader closed" : ""}.`, go: { plays: { deck: +d, on: how === "plays", sync: sync === "SYNC" } }, uses: [0x4101, 0x4102] })],
  ],
  PHRASES: [[/^deck=(\d) none/, ([, d]) => quiet("songs", `The song on deck ${d} has no phrases.`)], [/^deck=(\d) (\d+) from rekordbox/, ([, d, n]) => quiet("songs", `The song on deck ${d} has ${plural(n, "phrase")}.`)]],
  AUTOPLAY: [[/^deck (\d): song (\d+) of (\d+) of our list is loaded/, ([, d, a, b]) => ({ kind: "songs", rank: 1, text: `Autoplay loaded song ${a} of ${b} of the list on deck ${d}.` })], [/^deck (\d): that was the last song/, ([, d]) => ({ kind: "songs", rank: 1, text: `Autoplay: deck ${d} had the last song of the list.` })], [/^deck (\d): song (\d+) was not loaded/, ([, d]) => ({ kind: "messages", rank: 1, level: "warning", text: `Autoplay could not load the next song on deck ${d}.` })]],
  AUTOPLAY_READY: [[/now (\w+)/, ([, v]) => quiet("start", `Stock AUTO PLAY is ${lower(v)}.`)]],
  AUTOPLAY_SET: [[/^(\S+) in the (?:MODS )?menu/, ([, v]) => ({ kind: "settings", rank: 2, text: `Autoplay: ${v}.` })]],
  AUTOPLAY_ACUE: [[/^/, () => quiet("songs", "Autoplay read the AUTO CUE setting.")]],
  SETLIST: [[/^recording (.+)$/, ([, what]) => ({ kind: "songs", rank: 1, text: `Recording: ${/start|begin/i.test(what) ? "started, with a list of its songs" : "the list of its songs continues"}.` })], [/^wrote .*?, (\d+) bytes/, () => ({ kind: "songs", rank: 1, text: "The set list of the recording is saved on the stick." })], [/^end of .*?: (\d+) tracks/, ([, n]) => ({ kind: "songs", rank: 1, text: `The recording ended with ${plural(n, "song")}.` })], [/not written: (.+)$/, ([, why]) => ({ kind: "messages", rank: 1, level: "warning", text: `The set list could not be saved: ${why}.` })], [/^(.+)$/, () => quiet("songs", "The set list of the recording.", { rank: 2 })]],
  SET_CLOCK: [[/^/, () => quiet("songs", "The timer is running.", { rank: 2 })]],

  WARN: [[/^the player says (\d+)(?: on deck (\d))?: ((?:BPM )?SYNC O(?:N|FF)|END)$/, ([, , d, words]) => ({ kind: "messages", rank: 3, text: `Player message${d ? ` on deck ${d}` : ""}: ${words}.` })], [/^the player says (\d+)(?: on deck (\d))?: (.+?)\.?$/, ([, , d, words]) => ({ kind: "messages", rank: 1, level: /CANNOT|ERROR|EMERGENCY|E-\d|FULL|NOT /i.test(words) ? "warning" : "note", text: `Player message${d ? ` on deck ${d}` : ""}: ${words}.` })], [/^(.+)$/, ([, what]) => quiet("start", `Messages: ${what}.`)]],
  WARN_ROOM: [[/^(\d+) MB free/, ([, mb]) => quiet("messages", `${Number(mb).toLocaleString("en")} MB are free for the recording.`)]],
  WARN_RED: [[/^/, () => quiet("start", "The master level light cannot be read.")]],
  WAVE_QUICK: [[/^/, () => quiet("start", "The hidden stock waveform is paused while an ExtendRR screen is open.")]],
  SAVELOG: [[/^to /, () => ({ kind: "settings", rank: 1, text: "You saved the log to the stick." })], [/^wrote .*\/(?:ExtendRR|RRMOD[SX])_LOG\/(\S+?)(?:, (\d+) KB)?$/, ([, file, kb]) => quiet("settings", `Written to the stick: ${file}${kb ? `, ${kb} KB` : ""}.`, { rank: 2, go: { saved: file } })], [/^no stick/, () => ({ kind: "messages", rank: 1, level: "warning", text: "The log could not be saved: the ExtendRR stick was not inserted." })], [/^(?:failed: )?(.+)$/, ([, why]) => ({ kind: "messages", rank: 1, level: "warning", text: `The log could not be saved: ${why}.` })]],
  AUTOSAVE: [[/^to .*number (\d+)/, ([, n]) => ({ kind: "settings", rank: 2, text: `The log was saved automatically, number ${n}.` })], [/^not done: (.+)$/, ([, why]) => ({ kind: "messages", rank: 2, level: "note", text: `The log was not saved automatically: ${why}.` })], [/^no thread/, () => quiet("start", "Automatic saving is off.")]],
  SAVE_NOW: [[/^no thread/, () => ({ kind: "messages", rank: 1, level: "warning", text: "It could not be saved." })], [/^(.+)$/, ([, what]) => ({ kind: "settings", rank: 2, text: `Save now: ${what}.` })]],
};
SCREENS.BRW_LIST = SCREENS.BRW_VIEW;
