/*
 * ExtendRR Studio, the story of a log: words for the parts that came after test 10: the groovebox, the tests of the menu, the log that
 * writes itself, deck 3, pads that wait for PLAY. A rule: [pattern, words], see words.js; the rules here are asked first. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const make = (kind, rank) => (text, more) => ({ kind, rank, text, ...more });
const set = make("settings", 1), key = make("keys", 1), song = make("songs", 1), screen = make("screens", 1), start = make("start", 3), test = make("tests", 2);
const tech = (text, group) => ({ kind: "technical", rank: 3, text, group });
const warn = (text, level = "warning") => ({ kind: "messages", rank: 1, level, text }), note = (text) => warn(text, "note");
const plural = (n, one) => `${Number(n).toLocaleString("en")} ${one}${Number(n) === 1 ? "" : "s"}`, big = (s) => s.charAt(0).toUpperCase() + s.slice(1), ours = (v) => /^(?:ExtendRR|RRMOD)/.test(v);

export const NEWER = {
  GROOVE: [
    [/^ready/, () => start("The groovebox is ready: hold SLIP LOOP.")], [/^on, deck (\d)/, ([, d]) => key(`Groovebox on with SLIP LOOP of deck ${d}: only in the headphones.`)], [/^on,/, () => key("Groovebox on: only in the headphones.")],
    [/^out: deck (\d)'s fader/, ([, d]) => key(`Groovebox: on the fader of deck ${d}.`)], [/^can be on a deck/, () => tech("The groovebox can use the fader of a deck.", "groove")],
    [/^out: (\S+)/, ([, to]) => key(to === "headphones" ? "Groovebox: only in the headphones again." : "Groovebox: the room hears it.")], [/^goes along with deck (\d): (\d+)/, ([, d, n]) => key(`Groovebox: it follows the ${n} sections of the song on deck ${d}.`)],
    [/^deck (\d): no phrases/, ([, d]) => note(`Groovebox: the song on deck ${d} has no phrases, so it plays the selected pattern.`)], [/^off \((.*)\)/, ([, why]) => key(`Groovebox off: ${why}.`)], [/^away \((.*)\)/, ([, why]) => screen(`The groovebox screen closed: ${why}.`, { rank: 2 })], [/^goes out/, () => key("Groovebox: SHIFT + BACK, fading out.")],
    [/^deck (\d): the pads are/, ([, d]) => key(`Deck ${d}: the pads are stock again.`, { rank: 2 })], [/^says: (.+)$/, ([, what]) => note(`Groovebox message: ${what}`)], [/^no lights/, () => note("The groovebox runs without pad lights.")], [/^no /, () => note("The groovebox runs without one of its extra functions.")],
  ],
  GROOVE_DEMO: [[/^begins/, () => screen("The groovebox demo started, only in the headphones.")], [/^ends after (\d+) bars?: (.+)$/, ([, n, why]) => screen(`The groovebox demo ended after ${plural(n, "bar")}: ${why}.`, { rank: 2 })]],
  GROOVE_COST: [[/^too slow/, () => warn("The groovebox was too slow for the sound, so it was switched off.")], [/^/, () => tech("Processing time of the groovebox.", "groove")]],
  SECTIONS: [[/none/, () => tech("A song without sections: too short, or no beat grid.", "sections")], [/^deck=(\d) (\d+) from/, ([, d, n]) => ({ kind: "songs", rank: 3, text: `Deck ${d}: ${plural(n, "section")} found from the sound of the song.` })]],
  MASTER_TEMPO: [[/^deck (\d): (on|off)(, not by its button)?/, ([, d, how, other]) => key(`Deck ${d}: MASTER TEMPO ${how}${other ? ", not by its button" : ""}.`, other ? undefined : { uses: [0x4108] })]],
  LOGUSB: [[/^goes to (?:ExtendRR|RRMOD[SX])_LOG\/(\S+)/, ([, file]) => set(`The log is saved on the stick automatically: ${file}.`, { rank: 2 })], [/^goes on/, () => note("The log continues: the stick is inserted again.")], [/^not written: no stick/, () => note("The log was not saved: the ExtendRR stick was not inserted. It will be saved later.")], [/^not written: (.+)$/, ([, why]) => warn(`The log could not be saved on the stick: ${why}.`)], [/^no thread/, () => warn("Log to USB could not start.")]],
  LOGUSB_PART: [[/^(\d+)/, ([, n]) => tech(`Part ${n} of the log starts here.`, "logusb")]],
  KEY_RULE: [[/alone (\S+), with SHIFT/, ([, v]) => ({ kind: "start", rank: 3, text: `MENU, BROWSE, TAG LIST and INFO alone open the ${ours(v) ? "ExtendRR" : "stock"} screens, with SHIFT the ${ours(v) ? "stock" : "ExtendRR"} screens.` })]],
  MENU: [[/^Song list from ExtendRR\.txt -> (\w+)/, ([, v]) => ({ kind: "start", rank: 3, text: `BROWSE opens ${ours(v) ? "the ExtendRR song list" : "the stock list"}, as set in ExtendRR.txt.` })]],
  MENU_LOCKED: [[/^(.+): Club lock is on/, ([, what]) => note(`${what} did not change: the settings are locked.`)]],
  VISIT: [[/^over: (.+)$/, ([, why]) => screen(`Back from the stock page${why.startsWith("left") ? "" : `: ${why}`}.`, { rank: 2 })]],
  VJ_DECKS: [[/^(on|off)/, ([, v]) => set(`VJ View, decks shown: ${v}.`)]],
  CDJVIEW_STOCKWAVE: [[/^/, () => tech("A song's waveform was read for the stock screen.", "stockwave")]], CDJVIEW_GRID: [[/^/, () => key("Grid adjust with HOLD PUSH.")]], CDJVIEW_LOOP: [[/^/, () => tech("Loops are read from the stock loop data.", "loops")]],
  CDJVIEW_STALLED: [[/for (-?\d+) ms/, ([, ms]) => warn(`CDJ View had no time to draw${ms > 0 ? ` for ${(ms / 1000).toFixed(1)} s` : ""}, so the stock screen returned.`)]],
  BOTH_SHIFT: [[/^a picture/, () => ({ kind: "screens", rank: 3, text: "An ExtendRR screen closed for the stock screen." })]],
  ROLL: [
    [/^armed/, () => key("Rickroll is ready for the next PLAY.")], [/^not armed/, () => key("Rickroll is cancelled.")], [/still armed$/, () => note("Rickroll: this PLAY was stock. Rickroll is ready for the next one.")],
    [/^deck (\d): its PLAY waited (\d+) ms/, ([, d, ms]) => ({ kind: "keys", rank: 3, text: `Deck ${d}: PLAY waited ${ms} ms for the clip.` })], [/^deck (\d): .*?; (.+)$/, ([, d, what]) => key(`Rickroll on deck ${d}: ${what}.`)],
  ],
  DECKC: [
    [/^show me how: begins/, () => screen("Deck 3, show me how: started, only in the headphones.")], [/^show me how: (.+) at step (\d+)/, ([, how, n]) => screen(`Deck 3, show me how: ${how} at step ${n}.`, { rank: 2 })], [/^switched on by SHIFT \+ LOAD/, () => key("Deck 3 on with SHIFT + LOAD: only in the headphones.")],
    [/^the emergency loop of deck (\d) is over after (\d+) ms, (\d+) rounds? of (\d+) beats, (.+?)\. It began/, ([, d, ms, n, beats, how]) => note(`Deck ${d} looped ${Number(beats) >= 4 ? plural(Number(beats) / 4, "bar") : `${beats} beats`} for ${Math.round(ms / 1000)} s because the player was too busy. The loop ended ${how.replace(/^the song was changed$/, "with a new song")}.`)],
    [/^(?:too much at once|close to a gap|the processor is full|all is well): .*?Deck (\d): (a warning|the emergency loop|it is paused|Master Tempo off|it continues)/, ([, d, what]) => ({ "a warning": note(`The player got busy: a warning for Deck ${d}.`), "the emergency loop": warn(`The player was too busy: Deck ${d} went into the emergency loop.`), "it is paused": warn(`The player was still too busy: Deck ${d} was paused.`), "Master Tempo off": note(`The player got busy: Master Tempo of Deck ${d} is off.`), "it continues": song(`Deck ${d} leaves the emergency loop at the end of the round.`, { rank: 2 }) })[what]],
    [/^STOPPED: (.+?)(?:\. It stays on.*)?$/, ([, why]) => warn(`Deck 3 stopped: ${why}.`)], [/^the song failed: (.+)$/, ([, why]) => warn(`Deck 3 could not load the song: ${why}.`)], [/^the MASTER is deck (\d) now: (.+)$/, ([, d, how]) => song(`Deck 3: the MASTER is deck ${d} now, ${how}.`, { rank: 2 })],
    [/^SYNC: (.+?) deck (\d)/, ([, how, d]) => key(`Deck 3, SYNC: ${how} deck ${d}.`)], [/^headphones CUE (on|off)/, ([, how]) => key(`Deck 3: its headphones CUE ${how}.`)], [/^the left side is deck (\d)'s/, ([, d]) => key(d === "3" ? "The left side controls Deck 3." : "The left side controls deck 1 again.")], [/^start: (\d+) blocks not there before it was heard \(no fault\), (\d+) after/, ([, , late]) => (Number(late) ? warn(`Deck 3 had ${plural(late, "gap")} at its start.`) : tech("Deck 3 started without a gap.", "deckc"))],
  ],
  PROFILE: [
    [/^(.+) set: (\d+) settings? changed, (\d+) could not/, ([, what, n, bad]) => set(`${big(what)}: ${plural(n, "setting")} changed${Number(bad) ? `, ${bad} could not be changed` : ""}.`)], [/^(.+) taken back: (\d+)/, ([, what, n]) => set(`${big(what)} undone: ${plural(n, "setting")} restored.`)],
    [/^asks/, () => test("The measurement of sound and screens asked before the start.")], [/^not started/, () => note("The measurement of sound and screens did not start.")], [/^(?:not saved|could not|of the stick not read)/, () => warn("Your profile could not be saved or read completely.")], [/^saved/, () => set("Your profile was saved.")], [/^/, () => tech("A measurement or a profile is running.", "profile")],
  ],
  TEST_END: [[/^(.+?): (.+)$/, ([, what, how]) => test(`${what}: ${how}`)]],
};
