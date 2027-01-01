/*
 * ExtendRR Studio: under which heading Configure lists a feature: the group of the player's menu that it is in, in the menu's order
 * (js/menu-tree.js). A version without that order gets the older headings below. A new feature needs nothing here. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const AREAS = [
  ["screens", "Screens"], ["songs", "Songs"], ["effects", "Effects and mixer"], ["decks", "Decks and tempo"], ["fun", "Practice and fun"], ["tests", "Logs and tests"],
];
const BY_PAGE = {
  "CDJ View": "screens", "VJ View": "screens", Display: "screens", Auto: "songs", Effects: "effects", "Channel EQ": "effects",
  Decks: "decks", "Jog adjust": "decks", "Tempo and practice": "decks", "Logs and tests": "tests",
};
const BY_NAME = {
  waveform: "screens", "song list": "songs", radio: "songs", automix: "songs", flac: "songs", stems: "songs", "set list": "songs",
  "beat fx": "effects", "color fx": "effects", samples: "songs", beatmatching: "fun", arcade: "fun", demo: "fun", "instant sample": "songs",
};

/** [{ id, title, features }] in page order; without the core, and without empty headings. groups: the menu's, as loadFeatureTable gives them. */
export function featureAreas(features, rows, groups = []) {
  if (groups.length) {
    const groupOf = (feature) => rows.filter((row) => feature.modules.includes(row.module) || feature.keys.includes(row.key)).map((row) => row.group).find((group) => groups.includes(group)) ?? "Everything else";
    return [...groups, "Everything else"].map((title) => ({ id: title.toLowerCase().replaceAll(" ", "-"), title, features: features.filter((feature) => feature.name && groupOf(feature) === title) })).filter((area) => area.features.length);
  }
  const areaOf = (feature) => BY_NAME[feature.name]
    ?? rows.filter((row) => feature.modules.includes(row.module) || feature.keys.includes(row.key)).map((row) => BY_PAGE[row.page]).find(Boolean)
    ?? (feature.modules.some((name) => /probe|test|check|log/.test(name)) ? "tests" : "more");
  return [...AREAS, ["more", "More"]].map(([id, title]) => ({ id, title, features: features.filter((feature) => feature.name && areaOf(feature) === id) }))
    .filter((area) => area.features.length);
}
