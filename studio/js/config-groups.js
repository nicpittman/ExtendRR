/* ExtendRR Studio: how Configure groups and explains settings. Pure data and
 * functions, no DOM, so Node tests can check that every key is shown once.
 * The schema itself (types, values, defaults) lives in config.js. */
import { SETTINGS_SCHEMA, COLOR_FX_BUTTONS, parseColorFxBank } from "./config.js";

/**
 * When a change reaches the player, in words a DJ uses. ExtendRR runs from RAM:
 * the mods load at the first insertion after the player is switched on, and a
 * power cycle returns the player to stock. Never present a restart as a step.
 */
export const TIMING = Object.freeze({
  restart: "Applies the next time you switch on the player and insert the stick.",
  live: "Applies when you reinsert the stick.",
  insertion: "Applies each time you insert the stick.",
  conditional: "Applies when you reinsert the stick with no ExtendRR screen open.",
  "on-open": "Applies the next time the menu opens.",
});

/** One plain sentence per setting, shown under its name. */
export const HELP = Object.freeze({
  rrfx: "All eight Beat FX, on the FX page (hold BEAT < and >) and in the menu.",
  fxtime: "Hold SHIFT and turn LEVEL/DEPTH to set any effect time.",
  colorfx: "Hold a Color FX button for 1 s to switch banks: DUB ECHO is bank 1, PITCH 2, NOISE 3, FILTER 4.",
  parameter: "With the AUX switch off, the AUX knob changes the character of each Color FX.",
  beatx: "Adds Backspin and Rev Roll to the menu. Choose which one is selected at the start.",
  rrfx_select: "Selects a Beat FX each time you insert the stick.",

  wave: "Bass, mids and highs each in a colour, from the rekordbox analysis. You can change it in the menu.",
  screen: "Moves the playhead left, so that you see more of the song ahead.",
  slip: "SHIFT + MEMORY for slip, SHIFT + DELETE for reverse, SHIFT + AUX for vinyl brake.",
  jump: "Press BEAT JUMP again on page 2 for jumps of up to 128 beats.",
  stems: "Plays stems from the stick. Hold BEAT LOOP, then switch the parts with the pads.",
  deckc_stream_flac: "Experimental. Start decoding a FLAC on Deck 3 or 4 while the file arrives.",
  rescue_screen: "Experimental. After USB STOP the stock screen keeps title and waveform of a deck that plays from memory.",
  rescue_share: "Experimental. Share a verified complete song copy between Decks 1 and 2.",
  stems4: "Experimental: also plays stems on Decks 3 and 4 through the extra-deck engine. Full song until timing is checked.",
  flac: "Plays FLAC files. If a FLAC file is missing in a folder, insert the music stick again.",
  wave_look: "The stock player has BLUE and RGB. ExtendRR adds 3-BAND (blue bass, amber mids, white highs), BASS (the kick and the bass stand out) and LOUDNESS (one colour, brighter where the song is louder). REKORDBOX, the default, shows BLUE, RGB or 3-BAND, as set in rekordbox for the stick. A stick without that setting gets 3-BAND.",
  wave_overview: "Shows the full waveform in 3 bands too. Needs Waveform: 3-BAND.",
  playhead: "The position of the playhead at the start. You can change it in the menu.",
  slipkeep: "Switches SLIP on again after you load a song. You can change it in the menu.",
  keys: "The notation of the keys. You can change it in the menu.",

  mixer: "Channel EQ, and Beat FX on the MIC and AUX channels.",
  eqcurve2: "A different style for deck 2.",
  eq_from: "For CUSTOM: how much the three bands overlap.",
  eq_low: "For CUSTOM: 60 to 400 Hz.",
  eq_mid: "For CUSTOM: 400 to 2500 Hz.",
  eq_high: "For CUSTOM: 1500 to 6000 Hz.",
  fxeq: "With MIC off, the MIC EQ knobs change only the sound of the effects.",
  eqcurve: "The style of the three EQ knobs. DJM600 boosts up to +12 dB: watch the master level. You can change it in the menu.",
  fxeq_low_hz: "40 to 2000 Hz. Must be below the high shelf.",
  fxeq_high_hz: "500 to 16000 Hz. Must be above the low shelf.",

  menu: "Open it with MENU. The power-on picture needs it.",
  screen_off: "After this time without a touch, a calm picture shows (Aurora). The screen goes black later, see Saver time. Also with songs loaded. It waits while something plays.",
  saver_time: "With Screen saver on a time: a VJ View picture shows for this long before the screen goes black.",
  saver_picture: "The picture of the screen saver. None only dims the screen. Aurora is calm. The others move to a demo song that is not heard.",
  saver_light: "The brightness of the screen saver, 1 to 5, never brighter than the stock Brightness.",
  custom_sleep: "With the screen saver, or later: all lights go out but REC / WAKE UP. The mods stay loaded.",
  stock_power_off: "BLOCK prevents stock power-down while ExtendRR is loaded. ALLOW restores the stock timer and can lose the mods at power-down.",
  splash: "Shown when ExtendRR has loaded. Explode: the screen breaks into points, and the points form the name. Transform: the screen folds into a waveform, then the name. Page turn: a beam of light shows the name. Load: a waveform on a black screen becomes the name. Simple: a small card. Instant: no picture.",
  splash_length: "The length of the picture. If a song plays, the picture follows its beat.",
  splash_playing: "The picture when a song already plays. It does not affect the sound.",
  splash_shift: "A short picture when both SHIFT buttons switch all mods on again. Off: a small box says so.",
  browse: "Reads your rekordbox library for the ExtendRR song list, song info and Screenshot. It never writes.",
  menu_alpha: "255 is solid. Lower is more transparent. Applies the next time the menu opens.",
  browser: "The song list that BROWSE opens. The ExtendRR list needs Read USB library.",
  list_middle: "What the ExtendRR song list shows after the title: artist, album, label, genre or comment. You can change it in the menu.",
  list_last: "What the ExtendRR song list shows after the key: time, rating, year, plays, date added or color. You can change it in the menu.",

  test_profile: "Which tests there are on the player, in Menu > Advanced > Tests. No test starts automatically.",
  log_usb: "Saves the log in ExtendRR_LOG on the stick automatically, also while you play.",
  cpu_log: "Adds the processor load to the log.",
  debug: "Adds every button press to the log.",
  stemprobe: "Captures data for stems research. Cannot run with stems playback on.",
  browse_fb0: "For the test bench only. Leave blank so screenshots use /dev/fb0.",
});

/**
 * Groups in page order. `main` rows are visible at a glance; `more` rows sit
 * behind a per-group "More options" disclosure. `advanced` groups are
 * collapsed as a whole. Color FX banks are drawn by the panel under colorfx.
 */
/**
 * What the MODS menu calls a setting whose row there has no line in its table (the row runs code). Every other setting
 * takes its name from the menu's own table; without an entry here it is named after its comment in ExtendRR.txt.
 */
export const MENU_NAMES = Object.freeze({
  view: "Screen", mods: "All mods", phrases: "Phrases", autoplay: "Song list continues with Autoplay", beatx: "Beat FX extra",
  riser: "Mic EQ knobs: RISER", jog_adjust: "Jog adjust", slipkeep: "SLIP after load",
  jump_remember: "Beat jump: remembers its page", radio: "Next song: RADIO", automix: "Next song: MANUAL", auto_change: "Transition", radio_play: "Choose from", radio_order: "Order", radio_key: "Key change", radio_songs: "Which songs",
});

export const CONFIG_GROUPS = Object.freeze([
  { id: "effects", title: "Effects", main: ["rrfx", "fxtime", "colorfx", "parameter"], more: ["beatx", "rrfx_select"] },
  {
    id: "decks", title: "Decks and waveforms",
    main: ["wave", "screen", "slip", "jump", "stems", "flac"],
    more: ["wave_look", "wave_colors", "wave_overview", "playhead", "slipkeep", "keys"],
  },
  { id: "mixer", title: "Mixer", main: ["mixer", "fxeq"], more: ["eqcurve", "eqcurve2", "eq_from", "eq_low", "eq_mid", "eq_high", "fxeq_low_hz", "fxeq_high_hz"] },
  { id: "browser", title: "Browser and menu", main: ["menu", "splash", "browse"], more: ["screen_off", "saver_time", "saver_picture", "saver_light", "custom_sleep", "stock_power_off", "splash_length", "splash_playing", "splash_shift", "menu_alpha", "browser", "list_middle", "list_last"] },
  { id: "tests", title: "Test mode", main: ["test_profile"], more: [] },
  {
    id: "advanced", title: "Advanced: diagnostics and research", advanced: true,
    note: "Leave these off unless you are collecting a bug report.",
    main: ["log_usb", "cpu_log", "debug", "stemprobe", "browse_fb0"], more: [],
  },
].map(Object.freeze));

/** The Color FX banks, with the button you hold to reach each one. */
export const COLOR_FX_BANKS = Object.freeze([
  { key: "colorfx", number: 1, button: "dubecho" },
  { key: "colorfx_bank2", number: 2, button: "pitch" },
  { key: "colorfx_bank3", number: 3, button: "noise" },
  { key: "colorfx_bank4", number: 4, button: "filter" },
].map(Object.freeze));
export const BANK_KEYS = Object.freeze(COLOR_FX_BANKS.map((bank) => bank.key));

const EFFECT_NAMES = Object.freeze({
  crush: "Crush", sweep: "Sweep", space: "Space", noiseplus: "Noise+", pitchplus: "Pitch+", jet: "Jet",
  gatecomp: "Gate comp", filterecho: "Filter echo", tremolo: "Tremolo", zip: "Zip",
  classicsweep: "Classic sweep", vowel: "Vowel",
});
const BUTTON_NAMES = Object.freeze({ dubecho: "Dub echo", pitch: "Pitch", noise: "Noise", filter: "Filter" });

export const effectName = (effect) => EFFECT_NAMES[effect] || effect;
export const buttonName = (button) => BUTTON_NAMES[button] || button;

/**
 * One line for a bank. Full banks list effects in button order (Dub echo,
 * Pitch, Noise, Filter); partial banks name the button for each effect.
 */
export function bankSummary(value, { primary = false } = {}) {
  const parsed = parseColorFxBank(value, { primary });
  if (!parsed.valid) return `Needs fixing: ${parsed.error}`;
  if (parsed.value === "off") return "Off";
  if (!parsed.entries.length) return "Stock";
  const names = COLOR_FX_BUTTONS.map((button) => parsed.assignments[button]);
  if (names.every((effect) => effect !== "stock")) return names.map(effectName).join(", ");
  return `${parsed.entries.map((entry) => `${effectName(entry.effect)} on ${buttonName(entry.button)}`).join(", ")}. Other buttons stock.`;
}

/** Text the Find box searches for one setting. */
export function searchText(key, groupTitle = "") {
  const spec = SETTINGS_SCHEMA[key];
  return [spec?.label, HELP[key], spec?.description, key, groupTitle].filter(Boolean).join(" ").toLowerCase();
}

/**
 * Optional hand-written extras for a setting's Details, used only where the
 * README and ExtendRR.txt say nothing derivable. Every field is optional:
 * manual (README heading text), about, live[], controls[], needs[].
 */
export const DETAIL_EXTRAS = Object.freeze({
  browser: { manual: "ExtendRR song list" },
  list_middle: { manual: "ExtendRR song list" },
  list_last: { manual: "ExtendRR song list" },
});

/** Group for a "# --- Section ---" header in ExtendRR.txt, or "other". */
export function groupForSection(section) {
  const name = String(section || "").toLowerCase();
  if (/beat fx|color fx|colour fx|effect/.test(name)) return "effects";
  if (/deck|wave/.test(name)) return "decks";
  if (/mixer|eq/.test(name)) return "mixer";
  if (/menu|brows/.test(name)) return "browser";
  if (/log|diagnos|debug|research/.test(name)) return "advanced";
  return "other";
}

const ON_OFF = new Set(["on", "off", "yes", "no", "1", "0", "true", "false"]);
/** True when a raw value reads as an on/off switch to the core. */
export const isOnOffValue = (value) => ON_OFF.has(String(value ?? "").trim().toLowerCase());
export const isOn = (value) => ["on", "yes", "1", "true"].includes(String(value ?? "").trim().toLowerCase());

/**
 * What ExtendRR.txt itself says about each key: the "# --- Section ---" it sits
 * under, the comment block above it, and whether that comment offers
 * "on / off". Commented-out examples such as "# keys = camelot" count as keys.
 * This lets a key added to the release file show up with its own help text
 * before Studio's overlay knows it. Returns Map(lowercase key -> note); value is
 * what the line sets, first is true for the key the comment sits right above.
 */
export function fileNotes(text) {
  const notes = new Map();
  let section = "";
  let block = [];
  let afterAssignment = false;
  let firstKey = "";
  for (const raw of String(text || "").split(/\r?\n/)) {
    const line = raw.trim();
    const header = /^#\s*-{2,}\s*(.*?)\s*-*$/.exec(line);
    if (header) {
      section = header[1];
      block = [];
      continue;
    }
    const live = /^([A-Za-z0-9_]+)\s*=\s*([^#]*)/.exec(line);
    // A commented-out example has a single-word value or a list: "# rrfx_select = spiral", "# tempo_ranges = 4,8,16,50".
    const example = /^#\s*([A-Za-z0-9_]+)\s*=\s*([A-Za-z0-9_.,]*(?:, [a-z0-9_ ]+)*)\s*$/.exec(line);
    const match = live || example;
    if (match) {
      const key = match[1].toLowerCase();
      const comment = block.join(" ").replace(/\s+/g, " ").trim();
      // A comment covers the first key under it, and later keys it names or that
      // share that key's prefix (screen + playhead, colorfx + colorfx_bank2).
      if (!afterAssignment) firstKey = key;
      const covered = key === firstKey || key.startsWith(`${firstKey.split("_")[0]}_`)
        || new RegExp(`\\b${key}\\b`).test(comment.toLowerCase());
      const help = covered ? comment : "";
      if (!notes.has(key) || live) notes.set(key, { section, help, value: match[2].trim(), first: key === firstKey, example: !live });
      afterAssignment = true;
      continue;
    }
    if (!line) {
      block = [];
      afterAssignment = false;
    } else if (line.startsWith("#")) {
      if (afterAssignment) block = [];
      afterAssignment = false;
      const comment = line.replace(/^#+\s?/, "");
      if (comment) block.push(comment);
    }
  }
  return notes;
}

/**
 * Bench, probe and research switches in the C source that Configure leaves out
 * on purpose. Optional: a key in neither this list nor SETTINGS_SCHEMA shows up
 * by itself under Advanced (config-derived.js), and a file that sets a listed
 * one still shows it. Add a key here only to hide it.
 */
export const SOURCE_ONLY_MODULES = Object.freeze(["prof", "pmwatch", "observe", "ledtest", "slipprobe", "gfxtest", "inject_audit"]);
export const SOURCE_ONLY_KEYS = Object.freeze([
  "bfx_tail_ms", "browse_media", "browse_settle_ms", "cdjview_unsafe", "cpu_log_ms", "cpu_proc", "jump_phase", "keys_live",
  "ledtest_speed", "menu_dump", "menu_fb", "mic_peaks", "needlelock", "playhead_column", "pmwatch_ms",
  "prof_stat_ms", "screen_stat_ms", "stemprobe_fast", "stemprobe_media", "stems_media", "stems_mix",
  "stems_mute", "stems_worker", "wave_media", "worker_cpu",
]);
