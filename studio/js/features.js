/*
 * ExtendRR Studio: Learn's feature directory.
 * FEATURES is hand-written: short words, lessons (#emulate/<id>) and
 * tools, each tied to README headings by id. The directory's cards are derived from
 * README.md (js/readme.js), so a new README feature shows up with no edit here.
 */
import { el, routeLink } from "./dom.js";
import { screenPicture } from "./picture.js";
import { bestHeading, learnIndex } from "./readme.js";
import { fetchText, loadReadme } from "./repo-files.js";

export const FEATURES = [
  {
    id: "mods", title: "Open the menu", after: "Full screen, or a small box", controls: ["MENU"],
    summary: "You can change everything while you play. PUSH changes a row, and each row has a short explanation.",
    heading: ["menu"], interactive: true, picture: "menu",
  },
  {
    id: "screens", title: "CDJ View and VJ View", before: "1 screen", after: "3 screens", controls: ["SHIFT + TURN"],
    summary: "CDJ View fills the screen with both decks, one above the other. VJ View shows moving pictures of the music. TURN once more for the stock screen.",
    heading: ["cdj-view", "vj-view"], destination: "configure/cdj-view", picture: "cdj view",
  },
  {
    id: "extra-decks", title: "Three or four decks (experimental)", before: "2 decks", after: "4 decks", controls: ["BROWSE", "PUSH > LOAD DECK 3", "Number of decks"],
    summary: "Load a third and a fourth song beside the two that play. Each has its own waveform, tempo, cues and place in the mix.",
    heading: ["deck-3-a-third-song-experimental", "deck-4-a-fourth-song-experimental"], picture: "deck-4-a-fourth-song",
  },
  {
    id: "rescue", title: "Song rescue", before: "EMERGENCY LOOP", after: "The song plays to its end", controls: ["On by default", "Menu > Safety"],
    summary: "The song that plays is copied into memory. If its stick comes out, it plays on, and the screen says how much is safe.",
    heading: ["song-rescue"], picture: "keep songs",
  },
  {
    id: "radio", title: "Radio and Automix", after: "Automatic next song", controls: ["Menu > Radio and Automix"],
    summary: "Radio or your own list chooses the next song. You start it, it starts when the current song ends, or Automix mixes it in.",
    heading: ["radio-and-automix-experimental"], destination: "configure/radio", picture: "radio",
  },
  {
    id: "fx-page", title: "FX page", after: "All effects on one page", controls: ["SHIFT + a Color FX button"],
    summary: "Both decks stay on the screen, and the 8 pads play the 8 effects below them.",
    heading: ["fx-page"], destination: "configure/fx-page", picture: "fx page",
  },
  {
    id: "beat-fx", title: "Beat FX", before: "3 effects", after: "8 effects", controls: ["Hold BEAT ◀ + ▶", "SHIFT + LEVEL/DEPTH"],
    summary: "Eight effects, including Delay, Roll and Pitch, on the FX page. In the menu, banks put them on the ECHO, REVERB and FLANGER positions of the switch. SHIFT and LEVEL/DEPTH set a free effect time.",
    heading: ["all-8-beat-fx"], interactive: true, picture: "beat fx",
  },
  {
    id: "color-fx", title: "Color FX banks", before: "4 effects", after: "16 effects", controls: ["Hold a Color FX button"],
    summary: "Switch between four banks with the same four buttons.",
    heading: ["color-fx-12-new-effects-in-4-banks"], interactive: true, picture: "color fx",
  },
  {
    id: "aux", title: "AUX as PARAMETER", after: "Shared PARAMETER", controls: ["AUX switch OFF", "AUX TRIM"],
    summary: "Adjust the character of the selected Color FX on both channels.",
    heading: ["parameter-the-aux-knob"], picture: "aux knob",
  },
  {
    id: "slip", title: "Slip and reverse", after: "Slip and reverse shortcuts", controls: ["SHIFT", "MEMORY / DELETE"],
    summary: "Reverse briefly in Slip mode and return to where the song would be.",
    heading: ["slip-mode-reverse-and-vinyl-brake"], interactive: true, picture: "slip",
  },
  {
    id: "jump", title: "Extended Beat Jump", before: "2 pages", after: "4 pages", controls: ["BEAT JUMP", "Performance pads"],
    summary: "Reach up to 128 beats forward or backward on pages 3 and 4.",
    heading: ["beat-jump-pages-3-and-4"], interactive: true, picture: "beat jump",
  },
  {
    id: "mixer", title: "Mixer", after: "Channel EQ · Beat FX on MIC / AUX", controls: ["Menu > FX and EQ", "SHIFT + Beat FX channel switch"],
    summary: "Change the curve of the three EQ knobs, or use the Beat FX on MIC or AUX.",
    heading: ["channel-eq-like-a-djm-600", "beat-fx-on-mic-or-aux"], interactive: true, picture: "eq style",
  },
  {
    id: "waveform", title: "Waveforms and playhead", after: "3-band waveform", controls: ["SHIFT", "MENU", "Waveform / Playhead"],
    summary: "See lows, mids and highs in separate colours, and more of the song ahead of the playhead.",
    heading: ["3-band-waveforms", "playhead-to-the-left"], interactive: true, picture: "waveform",
  },
  {
    id: "browser", title: "ExtendRR song list", after: "Search · Sort · Best matches", controls: ["BROWSE", "MENU", "LOAD 1 / 2"],
    summary: "Search with the knob, sort, jump by letters and find songs that match the current song.",
    heading: ["extendrr-song-list"], interactive: true, picture: "song list",
  },
  {
    id: "keys", title: "Key notation", after: "Camelot · Classic · Open Key", controls: ["SHIFT", "MENU", "Keys"],
    summary: "Change the key notation for harmonic mixing, also for loaded songs.",
    heading: ["key-notation"], interactive: true, picture: "keys",
  },
  {
    id: "stems", title: "Stems", after: "Voice · Melody · Drums", controls: ["BEAT LOOP", "Performance pads"],
    summary: "Switch the voice, the melody or the drums off and on with the pads, and set how loud they are.",
    heading: ["stems"], interactive: true, picture: "stems",
  },
  {
    id: "own-stems", title: "Stems for your own songs", controls: ["Stems, in Studio"],
    summary: "Make stems for your songs in Studio. The song list on the player marks the songs that have them, and can show only those.",
    heading: ["stems"], destination: "stems", picture: "songs-with-stems",
  },
  {
    id: "flac", title: "FLAC playback", after: "FLAC support", controls: ["BROWSE", "LOAD 1 / 2"],
    summary: "Load FLAC files from a rekordbox stick or from folders.",
    heading: ["flac"], picture: "flac",
  },
  {
    id: "config", title: "Settings and presets", controls: ["ExtendRR.txt"],
    summary: "Choose the features. Settings apply when you insert the stick, some only after you switch the player off and on.",
    heading: ["settings-extendrrtxt"], destination: "configure",
  },
  {
    id: "stock", title: "Return to stock", controls: ["Power off", "Power on"],
    summary: "Switch the player off and on. ExtendRR runs in memory only. To start it again, insert the stick when the player is ready.",
    heading: ["install-each-time-you-power-on"],
  },
  {
    id: "install", title: "Prepare a USB stick", controls: ["FAT32 USB", "autoexec.bin", "ExtendRR.txt"],
    summary: "Check the release ZIP and copy the two files to the stick.",
    heading: ["install-each-time-you-power-on"], destination: "install",
  },
  {
    id: "logs", title: "Check a failed load", controls: ["USB stick", "ExtendRR_LOG"],
    summary: "See which modules started, from the log files on the stick.",
    heading: ["troubleshooting"], destination: "diagnose",
  },
];

/** The lessons that Learn shows first: what a first mix needs. The others are in "More lessons". */
export const FIRST_LESSONS = ["browser", "beat-fx", "mods"];
const BANKS = [
  ["Dub Echo", "Pitch", "Noise", "Filter"],
  ["Filter Echo", "Pitch+", "Noise+", "Gate/Comp"],
  ["Space", "Crush", "Sweep", "Jet"],
  ["Tremolo", "Zip", "Classic Sweep", "Vowel"],
];
export const featureById = (id) => FEATURES.find((feature) => feature.id === id);

function bankDiagram() {
  const switches = el("div", { class: "feature-banks-switches", role: "group", "aria-label": "Color FX bank" });
  const assignments = el("div", { class: "feature-banks-pads", "aria-live": "polite" });
  const select = (bank) => {
    [...switches.children].forEach((button, index) => button.setAttribute("aria-pressed", String(index === bank)));
    assignments.replaceChildren(...BANKS[bank].map((name, index) => el("span", {}, [
      el("kbd", { text: BANKS[0][index] }),
      el("strong", { text: name }),
    ])));
  };
  BANKS.forEach((_, index) => {
    switches.append(el("button", { type: "button", text: `Bank ${index + 1}`, on: { click: () => select(index) } }));
  });
  select(0);
  return el("div", { class: "feature-banks" }, [switches, assignments]);
}

function waveformDiagram() {
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  svg.setAttribute("viewBox", "0 0 340 42");
  svg.setAttribute("role", "img");
  svg.setAttribute("aria-label", "Example waveform with blue lows, amber mids and white highs");
  for (let band = 0; band < 3; band += 1) {
    const points = Array.from({ length: 57 }, (_, index) => {
      const power = (0.3 + 0.7 * Math.abs(Math.sin(index * 1.8) * Math.cos(index / 9))) * (19 - band * 5);
      const x = index * 6 + 2;
      return `M${x} ${21 - power}v${2 * power}`;
    });
    const line = document.createElementNS(svg.namespaceURI, "path");
    line.setAttribute("d", points.join(" "));
    line.setAttribute("stroke", ["#399ed1", "#eeb561", "#dbf3f4"][band]);
    line.setAttribute("stroke-width", "3");
    svg.append(line);
  }
  return svg;
}

/** What a part of the manual was called before, for a README that still says so. */
const FORMER = { "extendrr-song-list": "extendrr-song-list", menu: "mods-menu" };
/**
 * Feature id -> the README heading ids it belongs to, as far as they exist. A
 * renamed heading falls back to the closest title, so its lesson stays in Learn.
 */
export function placeFeatures(headings) {
  const ids = new Set(headings.map((heading) => heading.id));
  const closest = (id) => id && bestHeading(id.replace(/-/g, " "), headings)?.id;
  const place = (id) => (ids.has(id) ? id : closest(id) ?? closest(FORMER[id]));
  return new Map(FEATURES.map((feature) => [feature.id, [...new Set(feature.heading.map(place).filter(Boolean))]]));
}

const action = (feature, many) => routeLink(
  many ? `${feature.title} →` : feature.destination?.startsWith("configure/") ? "See its settings →" : feature.destination ? "Open tool →" : feature.interactive ? "Try it →" : "Walk through →",
  feature.destination || `simulate/${feature.id}`,
);

const PICTURES = new URL("../assets/features/", import.meta.url);
const pictureOf = (feature) => (feature.picture ? screenPicture(`${feature.picture.replace(/ /g, "-")}.png`, feature.title, feature.summary) : null);
/** Which part of the manual has a picture: { heading id without "-experimental", or a feature's name: file } */
const loadPictures = () => fetchText(new URL("pictures.json", PICTURES)).then(JSON.parse).catch(() => ({}));
const pictureFor = (id, pictures) => { const name = id.replace(/-experimental$/, ""); return pictures[name] ?? pictures[name.replaceAll("-", " ")]; };

/** What it was and what it is now: "3 effects → 8 effects". */
const comparison = (feature) => (feature.after ? el("div", { class: "feature-comparison" }, [
  feature.before ? el("span", { text: `${feature.before} → ` }) : null, el("strong", { text: feature.after }),
]) : null);
const diagram = (feature) => (feature.id === "color-fx" ? bankDiagram() : feature.id === "waveform" ? waveformDiagram() : null);
/** The card of Discover and Learn: words, then the picture, then what to do. ids: what #learn/<id> finds it by. */
const card = (dataset, words, picture, end) => el("article", { class: "picture-card", dataset }, [
  el("div", { class: "feature-copy" }, words), picture, el("div", { class: "feature-end" }, end),
]);

/** Extras that belong to a README section, from placeFeatures(). */
export const extrasFor = (headingId, places) => FEATURES.filter((feature) => places.get(feature.id).includes(headingId));

/** One Learn card: README title, summary and usage, its screen, plus any lesson or tool for it. */
function cardView(entry, places, pictures) {
  const extras = extrasFor(entry.id, places);
  const primary = extras.find((feature) => places.get(feature.id)[0] === entry.id);
  const file = pictureFor(entry.id, pictures), picture = file ? screenPicture(file, entry.title, entry.summary) : primary ? pictureOf(primary) : null;
  const ids = [...new Set([primary?.id ?? entry.id, entry.id, ...extras.map((feature) => feature.id)])];
  const search = [entry.search, ...extras.map((feature) => `${feature.title} ${feature.summary} ${feature.controls.join(" ")}`)].join(" ").toLowerCase();
  return card({ featureId: ids[0], featureIds: ids.join(" "), search }, [
    el("h3", { text: entry.title }),
    primary?.before ? comparison(primary) : null,
    entry.summary ? el("p", { text: entry.summary }) : null,
    entry.how.length ? el("dl", { class: "feature-how" }, entry.how.flatMap((row) => [
      el("dt", { text: entry.how.length > 1 ? row.name : "How" }), el("dd", { text: row.how }),
    ])) : null,
  ], picture, [primary ? diagram(primary) : null, ...extras.map((feature) => action(feature, extras.length > 1)), routeLink("Read in the manual", `learn/manual/${entry.id}`)]);
}

/**
 * Learn's feature directory, built from README.md at runtime.
 * Returns { ready, show(id) }; show() finds a card by README heading id or feature id.
 */
export function mountFeatureDirectory(container) {
  const input = el("input", { type: "search", placeholder: "Search effects, decks or settings" });
  const label = el("label", { class: "feature-search", text: "Find a feature" }, input);
  const empty = el("p", { text: "No matching features.", hidden: true });
  const lesson = (feature) => el("li", {}, routeLink(feature.title, `simulate/${feature.id}`, "button secondary"));
  const others = FEATURES.filter((feature) => feature.interactive && !FIRST_LESSONS.includes(feature.id));
  const lessons = el("section", { class: "learn-lessons", "aria-labelledby": "learn-lessons-title" }, [
    el("h2", { id: "learn-lessons-title", text: "Practise step by step" }),
    el("ul", {}, FIRST_LESSONS.map(featureById).map(lesson)),
    el("details", { class: "more-block" }, [el("summary", { text: "More lessons" }), el("ul", {}, others.map(lesson))]),
  ]);
  const list = el("div", { "aria-busy": "true" }, el("p", { class: "loading-panel", text: "Loading features from the manual…" }));
  /* Every feature with its picture: one step away, and open at once for a search or an address that names one. */
  const all = el("details", { class: "more-block" }, [el("summary", { text: "All features, with pictures" }), list]);
  container.replaceChildren(lessons, label, empty, all);
  let openedBySearch = false;
  let groups = [];
  let pending;

  const filter = () => {
    const terms = input.value.toLowerCase().trim().split(/\s+/), searching = terms[0] !== "";
    if (searching && !all.open) { all.open = true; openedBySearch = true; }
    if (!searching && openedBySearch) { all.open = false; openedBySearch = false; }
    for (const { section, entries } of groups) {
      for (const entry of entries) entry.hidden = !terms.every((term) => entry.dataset.search.includes(term));
      section.hidden = entries.every((entry) => entry.hidden);
    }
    empty.hidden = !groups.length || groups.some(({ section }) => !section.hidden);
  };
  const find = (id) => {
    const entry = id && groups.flatMap(({ entries }) => entries).find((row) => row.dataset.featureIds.split(" ").includes(id));
    if (entry?.hidden) {
      input.value = "";
      filter();
    }
    if (entry) all.open = true;
    return entry || null;
  };
  input.addEventListener("input", filter);

  const ready = Promise.all([loadReadme(), loadPictures()]).then(([source, pictures]) => {
    const index = learnIndex(source);
    const places = placeFeatures(index.flatMap((group) => group.cards).map((card) => ({ id: card.id, text: card.title })));
    groups = index.map((group) => {
      const entries = group.cards.map((card) => cardView(card, places, pictures));
      return { section: el("section", { class: "feature-group" }, [el("h2", { text: group.title }), el("div", { class: "picture-cards" }, entries)]), entries };
    });
    list.replaceChildren(...groups.map(({ section }) => section));
    filter();
    if (pending) find(pending)?.scrollIntoView({ block: "start" });
  }, (error) => {
    list.replaceChildren(el("div", { class: "notice warning" }, [
      el("strong", { text: "The feature list could not load." }),
      el("p", { text: `${error.message} Start Studio from the main folder of the repository, so that it can read README.md.` }),
    ]));
  }).finally(() => list.setAttribute("aria-busy", "false"));

  return {
    ready,
    /** The card for a feature or README heading id, or null. Before loading ends, it scrolls once ready. */
    show(id) {
      if (id === "features") { all.open = true; return all; }
      if (!groups.length) { pending = id; return null; }
      return find(id);
    },
  };
}
