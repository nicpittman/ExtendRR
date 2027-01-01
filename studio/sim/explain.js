/* What a press did when nothing on screen changes: the stock screens Studio
 * does not draw, and what Studio leaves out. The engine emits these as
 * "explain" events; the toolbar status line shows them.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { deck3Now, deck3Tags } from "./now-tags.js";
import { KEY, OP } from "./input.js";

const SOURCE_CLOSES = (e) => (e.stock || !e.menu.modsOn() ? "" : " It also closes the ExtendRR screens.");
const on = (e, name) => !e.stock && e.menu.moduleStates()[name] === 1;

/* The key rule (menu.screenKeys, source/src/mods/menu/keyrule.c): MENU, BROWSE, TAG LIST, INFO and TAG TRACK alone are ours and with
 * SHIFT stock, or with Screen buttons on STOCK the other way round. A stock screen that was opened with SHIFT keeps all its keys
 * stock until it is left. So a press the player got says what it was, and how ours is reached from here. */
const NOT_DRAWN = "(not drawn here)";
const ours = (e) => !e.stock && e.menu.screenKeys() === "extendrr";
/* that key's screen is on STOCK in Menu > Screens: alone it is the player's, and SHIFT brings ours */
const turned = (e, key, shifted, was) => !shifted && was.screen === "play" && !was.menu && ours(e) && !e.menu.keyAlone(key);
const menuOn = (e) => on(e, "menu") && e.menu.modsOn();
const listOn = (e) => menuOn(e) && on(e, "browse");
const listOurs = (e) => listOn(e) && e.menu.get("browserMods") > 0;
/* tag_list = extendrr: TAG LIST is the tagged songs, held Up Next. up next, stock: it is Up Next */
const tagsOn = (e) => e.menu.get("tagList") > 0;
const tagList = (e) => (tagsOn(e) ? "your tagged songs. Hold: Up Next" : "Up Next");
/* the key's name, as it was pressed; SHIFT is named only where it counts */
const pressed = (e, shifted, name) => (shifted && ours(e) ? `SHIFT + ${name}` : name);
const SET_LIST = " For the ExtendRR song list, set Menu > Browse and songs > Song list to ExtendRR.";

function source(name, key) {
  return (e, shifted, was) => (turned(e, key, shifted, was) ? `${name} opens the stock list of that stick ${NOT_DRAWN}. SHIFT + ${name} opens it in the ExtendRR song list.${SOURCE_CLOSES(e)}` : `${pressed(e, shifted, name)} opens the stock list of that stick ${NOT_DRAWN}.${shifted && ours(e) && listOurs(e) ? ` On the deck screens ${name} alone opens it in the ExtendRR song list.` : ""}${SOURCE_CLOSES(e)}`);
}

/* A press (DOWN) the player got: (engine, shifted, was) => text, or "". was: the stock screen it found. */
const PRESS = {
  [KEY.MENU]: (e, shifted, was) => {
    if (e.stock) return "MENU opens the stock menu. Studio does not draw it.";
    if (was.menu || was.screen === "UTILITY") return `MENU closes ${was.menu ? "the stock menu" : "UTILITY"}.`;
    if (!on(e, "menu")) return `MENU opens the stock menu ${NOT_DRAWN}. The menu is off in this ExtendRR.txt (menu = off).`;
    if (!ours(e) || turned(e, KEY.MENU, shifted, was)) return `MENU opens the stock menu ${NOT_DRAWN}. For the ExtendRR menu, press SHIFT + MENU.`;
    return shifted ? `SHIFT + MENU opens the stock menu ${NOT_DRAWN}. On the deck screens MENU alone opens the ExtendRR menu.`
      : `On a stock screen MENU opens the stock menu ${NOT_DRAWN}. SHIFT + BACK returns to the decks.`;
  },
  [KEY.INFO]: (e, shifted, was) => {
    if (was.screen === "INFO") return "INFO closes the stock track details.";
    const text = `${pressed(e, shifted, "INFO")} shows the stock track details ${NOT_DRAWN}.`;
    if (turned(e, KEY.INFO, shifted, was)) return `${text} SHIFT + INFO shows the loaded songs in CDJ View.`;
    if (ours(e)) return shifted ? `${text} In CDJ View INFO alone shows the loaded songs.` : text;
    return `${text}${on(e, "menu") ? " Hold INFO for half a second to open the menu." : ""}`;
  },
  [KEY.BROWSE]: (e, shifted, was) => {
    if (was.screen === "BROWSE") return "BROWSE closes the stock list.";
    if (turned(e, KEY.BROWSE, shifted, was) && listOn(e)) return `BROWSE opens the stock list ${NOT_DRAWN}. SHIFT + BROWSE opens the ExtendRR song list.`;
    const alone = shifted && ours(e) && listOurs(e) ? " On the deck screens BROWSE alone opens the ExtendRR song list." : "";
    return `${pressed(e, shifted, "BROWSE")} opens the stock list ${NOT_DRAWN}.${alone || (listOn(e) && !listOurs(e) ? SET_LIST : "")}`;
  },
  [KEY.TAG_LIST]: (e, shifted, was) => {
    if (was.screen === "TAG LIST") return "TAG LIST closes the stock tag list.";
    const text = `${pressed(e, shifted, "TAG LIST")} opens the stock tag list ${NOT_DRAWN}.`;
    if (!listOn(e)) return `${text}${menuOn(e) ? " Up Next needs browse = on in ExtendRR.txt." : ""}`;
    if (turned(e, KEY.TAG_LIST, shifted, was)) return `${text} SHIFT + TAG LIST opens ${tagList(e)}.`;
    if (ours(e)) return `${text}${shifted ? ` On the decks TAG LIST alone opens ${tagList(e)}.` : ""}`;
    return `${text} SHIFT + TAG LIST opens ${tagList(e)}.`;
  },
  [KEY.TAG_TRACK]: (e, shifted) => `${pressed(e, shifted, "TAG TRACK")} puts the highlighted song on the stock tag list ${NOT_DRAWN}.${!listOn(e) ? "" : ours(e) ? tagsOn(e) ? " In the ExtendRR song list, TAG TRACK alone tags the song. Hold: Up Next." : " In the ExtendRR song list TAG TRACK alone adds it to Up Next."
    : tagsOn(e) ? " TAG TRACK in the ExtendRR song list, or SHIFT + TAG TRACK in the stock list, tags the song in ExtendRR. Hold: Up Next." : " TAG TRACK in the ExtendRR song list, or SHIFT + TAG TRACK in the stock list, adds it to Up Next."}`,
  [KEY.BACK]: (e, _shifted, was) => {
    const text = was.menu ? "BACK closes the stock menu." : was.screen === "play" ? `On the PLAY screen BACK opens the stock list ${NOT_DRAWN}.`
      : ["BROWSE", "TAG LIST"].includes(was.screen) ? "BACK goes up one level in the stock list. Hold it 1 s for the top." : "BACK is stock on this screen.";
    return `${text}${menuOn(e) ? " SHIFT + BACK goes back to the decks." : ""}`;
  },
  [KEY.KNOB]: () => "On the PLAY screen TURN zooms both waveforms. Hold it 1 s to switch ZOOM and GRID ADJUST.",
  [KEY.LOAD]: (e) => `LOAD loads the highlighted song on a deck.${on(e, "browse") ? " Open the ExtendRR song list first." : " Studio does not draw the stock browser. Use TRACK SEARCH to change songs."}`,
  [KEY.SOURCE_FIRST + 1]: (e) => `rekordbox shows the library of a computer over PRO DJ LINK (not simulated).${SOURCE_CLOSES(e)}`,
  [KEY.SOURCE_FIRST]: (e) => `MIDI lets DJ software use the player as a controller (not simulated).${SOURCE_CLOSES(e)}`,
  [KEY.SOURCE_FIRST + 2]: source("USB 1", KEY.SOURCE_FIRST + 2),
  [KEY.SOURCE_LAST]: source("USB 2", KEY.SOURCE_LAST),
  [KEY.USB_STOP]: (e) => `USB STOP: hold it for over 2 s before you remove a stick. In Studio, press Remove USB 1 or 2 below it.${SOURCE_CLOSES(e)}`,
  [KEY.BEAT_LEFT]: (_engine, shifted) => (shifted ? "AUTO: the Beat FX use the BPM of the song." : ""),
  [KEY.BEAT_RIGHT]: (_engine, shifted) => (shifted ? "TAP: tap in time to set the Beat FX BPM by hand. SHIFT + BEAT ◀ returns to AUTO." : ""),
};

/* Presses ExtendRR kept, or values it may take: after a key, whoever had it. */
export function explainKey(id, { engine, shifted, op, channel, held, kept, was }) {
  if (id === KEY.INFO && (held || kept)) return op === OP.UP && engine.menu.stockScreen() !== was.screen ? PRESS[id](engine, shifted, was) : "";      /* ExtendRR waits for the release: a tap goes to the player then */
  if (id === KEY.AUX_LEVEL && op === OP.ABSOLUTE) {
    if (shifted && on(engine, "slip")) return "";                         /* the BRAKE readout says it */
    if (engine.panel["aux-select"] === 0 && on(engine, "parameter")) return `PARAMETER: changes the active Color FX on both channels. No sound here. AUX TRIM is at ${Math.round(engine.panel.aux / 10.23)} %.`;
    return "AUX TRIM sets the level of the AUX input. Studio plays no sound.";
  }
  if (op !== OP.DOWN || held) return "";                                  /* ours has it, and shows what it did */
  if (id === KEY.BEAT_LOOP && on(engine, "stems") && channel) return "Hold BEAT LOOP for half a second for the STEMS page and its pads. The song needs stems: the ExtendRR song list marks these songs.";
  return PRESS[id]?.(engine, shifted, was) ?? "";
}

/** A key held over 1 s: the player's own long presses that Studio does not do. */
export function explainHold(id, engine) {
  if (id === KEY.MENU) return `${pressed(engine, engine.shift[1] || engine.shift[2], "MENU")} held opens UTILITY, the settings of the player. Studio does not draw it.`;
  if (id === KEY.HOT_CUE) return "HOT CUE held loads the stored hot cues of a song. The sample songs in Studio have none.";
  if (id === KEY.BACK && !engine.shift[1] && !engine.shift[2]) return "BACK held opens the top level of the stock browser (not drawn in Studio).";
  return "";
}

const FX_EQ = "FX EQ: with the MIC switch on OFF, the MIC knobs HI and LOW set the EQ of the Beat FX and Color FX. No sound here.";
/** A control without a key ID. */
export function explainAction(action, { engine, deck, value }) {
  switch (action) {
  case "phones-1": case "phones-2": case "phones-mixing": case "phones-level": return "Headphones. The mixer of Deck 3 shows which decks you hear in them. Studio plays no sound.";
  case "crossfader-curve": return Number(value) ? "The crossfader mixes decks 1 and 2." : `THRU: the crossfader has no effect on decks 1 and 2.${engine.menu.deck3()?.mode && !engine.menu.deck3().one && !engine.menu.deck3().knob ? " With Deck 3 on MIX it is the volume of Deck 3." : ""}`;
  case "loop-in": return deck.loop?.active ? "IN ADJUST: in a loop, LOOP IN adjusts the start of the loop with the jog wheel. Studio does not simulate that." : "";
  case "loop-out": return deck.loop?.active && deck.loop.outMs < deck.positionMs ? "OUT ADJUST: in a loop, LOOP OUT adjusts the end of the loop with the jog wheel. Studio does not simulate that." : "";
  case "mic-high": case "mic-low": if (engine.menu.deck3()?.knob) return engine.panel["mic-switch"] === 0 ? `${deck3Now(engine.menu.deck3())} Studio plays no sound.` : "The mic is on, so its knobs control the mic. Set MIC to OFF, and they are the volume and the bass of Deck 3 again. Studio plays no sound.";
    if (engine.menu.deck3()?.eq) return "While MIC is OFF, MIC EQ LOW and HI control the bass and highs of Deck 3. Each knob works after you move it to the current value. No sound here.";
    return engine.panel["mic-switch"] === 0 && on(engine, "fxeq") ? FX_EQ : "The EQ of the mic. Studio plays no sound.";
  case "mic-switch": return on(engine, "fxeq") ? (Number(value) === 0 ? FX_EQ : "The mic is on, so its HI and LOW knobs control the mic again. Studio plays no sound.") : "The mic input. Studio plays no sound.";
  case "aux-select": return on(engine, "parameter") ? (Number(value) === 0 ? "AUX is OFF, so AUX TRIM is the Color FX PARAMETER knob." : "AUX is on: AUX TRIM sets its level and PARAMETER is neutral.") : "The AUX input. Studio plays no sound.";
  case "fader-1": case "fader-2": case "crossfader": if (action === "fader-1" && engine.menu.deck3()?.one && (engine.menu.deck3().hands || engine.menu.deck3().wait)) return engine.menu.deck3().hands ? `${deck3Now(engine.menu.deck3())} Studio plays no sound.` : "FADER 1 works again when you move it to the volume of deck 1, so the sound does not jump. Studio plays no sound.";
    if (action === "crossfader" && deck3Tags(engine.menu.deck3()).volume) return `${deck3Now(engine.menu.deck3())} Studio plays no sound.`;
    return on(engine, "menu") ? "The faders: the red line in CDJ View shows the deck that is on air, VJ View reacts to them, and the set list only counts a song with its fader up. Studio plays no sound." : "Studio plays no sound.";
  case "eq-high-1": case "eq-mid-1": case "eq-low-1": case "eq-high-2": case "eq-mid-2": case "eq-low-2": if (action.endsWith("1") && engine.menu.deck3()?.one && engine.menu.deck3().hands) return "The EQ of Deck 3 while the left side controls Deck 3. Deck 1 keeps its EQ. Studio plays no sound.";
    return "Channel EQ. VJ View reacts to it. Studio plays no sound.";
  case "trim-1": case "trim-2": return on(engine, "trim_helper") ? "TRIM: Trim helper shows how far to turn it for the next song. Studio plays no sound." : "Channel TRIM. Studio plays no sound.";
  case "record": return engine.panel.record ? "Recording (Studio records no sound). With Set list on, a song counts after 20 seconds with its fader up." : "Recording stopped. With Set list on, the songs are saved as text.";
  default: return "";
  }
}
