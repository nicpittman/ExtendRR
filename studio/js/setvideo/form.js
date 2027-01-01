/*
 * ExtendRR Studio, set video: the fields of the page: recording, set list, picture, video, text. It knows nothing of how things are made; page.js
 * gives it what to call, and it says what stands in the fields with values().
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { dropZone, fileButton } from "../files.js";
import { LOOKS } from "./looks.js";
import { clock } from "./plan.js";
import { seconds } from "./setlist-text.js";

const ACCENT = "#dfe7ee", SLATE = "#2c3d5c";            // neutral, as the screens of the mod
const time = (s) => (s < 90 ? `${Math.max(1, Math.round(s))} s` : s < 5400 ? `${Math.round(s / 60)} min` : `${(s / 3600).toFixed(1)} h`);

/** act: { take(files), takeText(text), changed(songs too), place(), make(), cancel() }; the files themselves are chosen in zone, at the top of the page, and news under it says what became of them. */
export function mountForm(act) {
  const size = (bytes) => (bytes >= 1e9 ? `${(bytes / 1e9).toFixed(1)} GB` : `${Math.max(1, Math.round(bytes / 1e6))} MB`), count = (n) => `${n} ${n === 1 ? "song" : "songs"}`;
  const picker = (id, text, accept, kind = "primary", multiple = false) => fileButton(text, act.take, { id, accept, kind, multiple });
  const zone = dropZone("Drop the recording and its set list here", "Recording: WAV, AIFF or MP3, also of several hours. Set list: best the session file of the player, ExtendRR_LOG/session-N.rrt on your stick; a text file with times or a cue sheet also works.",
    picker("sv-recording", "Choose a recording", "audio/*,.wav,.mp3,.aif,.aiff"), picker("sv-list", "Choose a set list", ".rrt,.txt,.cue,.csv,.tsv,.m3u8,text/plain", "secondary", true));
  const says = { recording: h("p", { class: "tool-say", role: "status" }), list: h("p", { class: "tool-say", role: "status" }) };
  const say = (where, text, bad = false) => { says[where].textContent = text; says[where].classList.toggle("bad", bad); };
  const input = (props, songs = false) => h("input", { spellcheck: "false", autocomplete: "off", ...props, oninput: () => act.changed(songs) });
  const choice = (rows, on) => h("select", { onchange: on ?? (() => { fold(); act.changed(false); }) }, rows.map(([value, text]) => h("option", { value }, text)));

  /* the list */
  const paste = h("textarea", { "aria-label": "Set list as text", placeholder: "00:00 Artist - Title\n04:35 Artist - Title", spellcheck: "false" }), typed = h("details", {}, h("summary", {}, "Paste a list"), paste, h("div", { class: "button-row" }, h("button", { class: "button secondary", type: "button", onclick: () => { act.takeText(paste.value); } }, "Use this list")));
  const nudge = h("input", { type: "range", min: -60, max: 60, step: 0.1, value: 0, "aria-label": "Shift the names", oninput: () => { number.value = nudge.value; act.changed(true); } });
  const number = h("input", { type: "number", step: 0.1, value: 0, "aria-label": "Seconds later", onchange: () => { number.value = Number(number.value) || 0; nudge.value = number.value; act.changed(true); } });
  const lined = h("p", { class: "tool-quiet", role: "status" });

  /* the picture */
  const dj = input({ type: "text", maxlength: 60 }), name = input({ type: "text", maxlength: 80 }), date = input({ type: "text", maxlength: 60, placeholder: "for example the place and the date" });
  const look = choice(LOOKS);
  const ground = choice([["vj", "VJ View, moving with the sound"], ["colour", "A colour"], ["image", "Your own picture"]]), scene = choice([["0", "A different one for each song"]]);
  const colour = input({ type: "color", value: SLATE }), accent = input({ type: "color", value: ACCENT });
  const sceneRow = h("label", {}, "Picture of VJ View", scene), colourRow = h("label", {}, "Colour", colour), imageRow = h("div", { class: "button-row" }, picker("sv-image", "Choose a picture", "image/*", "secondary"));

  /* the video */
  const piece = choice([["whole", "The whole set, 1920 × 1080"], ["tall", "A short clip, portrait, 1080 × 1920"], ["wide", "A short clip, 1920 × 1080"]], () => { if (piece.value !== "whole" && !from.value) from.value = clock(act.place()); fold(); act.changed(false); });
  const from = h("input", { type: "text", onchange: () => { from.value = clock(seconds(from.value) ?? act.place()); act.changed(false); } }), length = h("input", { type: "number", min: 5, max: 600, step: 1, value: 60, onchange: () => act.changed(false) });
  const pieceRow = h("div", { class: "tool-pair" }, h("label", {}, "Starts at", from), h("label", {}, "Seconds", length));
  const quality = choice([["good", "For YouTube, 8 Mbit per second"], ["small", "Half the size"]]), about = h("p", { class: "tool-quiet" });
  const make = h("button", { class: "button primary", type: "button", disabled: true, onclick: act.make }, "Make video"), cancel = h("button", { class: "button secondary", type: "button", hidden: true, onclick: act.cancel }, "Cancel");
  const bar = h("progress", { max: 1, value: 0, hidden: true, "aria-label": "Making the video" }), state = h("p", { class: "tool-say", role: "status" });

  const text = h("textarea", { readonly: true, "aria-label": "Text for the description" });
  const copy = h("button", { class: "button secondary", type: "button", onclick: async () => { try { await navigator.clipboard.writeText(text.value); copy.textContent = "Copied"; } catch { text.select(); copy.textContent = "Press Ctrl or Cmd + C"; } setTimeout(() => { copy.textContent = "Copy the text"; }, 2000); } }, "Copy the text");

  const node = h("div", { class: "tool-form tool-side" },
    h("fieldset", {}, h("legend", {}, "1. Set list"), typed, lined,
      h("label", {}, "Show the names later (seconds)", h("div", { class: "tool-pair" }, nudge, number))),
    h("fieldset", {}, h("legend", {}, "2. Picture"), h("div", { class: "tool-pair" }, h("label", {}, "DJ", dj), h("label", {}, "Name of the set", name)), h("label", {}, "Line on the first card", date), h("label", {}, "Look", look),
      h("div", { class: "tool-pair" }, h("label", {}, "Background", ground), sceneRow, colourRow), imageRow, h("label", {}, "Colour of lines and marks", accent)),
    h("fieldset", {}, h("legend", {}, "3. Video"), h("label", {}, "What", piece), pieceRow, h("label", {}, "Size of the file", quality), about, h("div", { class: "button-row" }, make, cancel), bar, state),
    h("fieldset", {}, h("legend", {}, "4. Text for the description"), text, h("div", { class: "button-row" }, copy), h("p", { class: "tool-quiet" }, "YouTube makes chapters from these times if the first one is 00:00 and there are at least three.")));
  function fold() { sceneRow.hidden = ground.value !== "vj"; colourRow.hidden = ground.value !== "colour"; imageRow.hidden = ground.value !== "image"; pieceRow.hidden = piece.value === "whole"; }
  fold();

  return {
    node, zone, news: [says.recording, says.list], say, size, count, long: (s) => clock(s, s >= 3600),
    values: () => ({ dj: dj.value.trim(), name: name.value.trim(), date: date.value.trim(), look: look.value, ground: ground.value, scene: Number(scene.value), colour: colour.value, accent: accent.value, piece: piece.value, shape: piece.value === "tall" ? "tall" : "wide",
      quality: quality.value, from: seconds(from.value) ?? 0, seconds: Math.min(600, Math.max(5, Number(length.value) || 60)), nudge: Number(number.value) || 0 }),
    nudge(v) { nudge.value = number.value = v; },
    lined(words) { lined.textContent = words; }, linedText: () => lined.textContent,
    names(list) { if (list.name && !name.value) name.value = list.name; if (list.dj && !dj.value) dj.value = list.dj; },
    ground(v) { ground.value = v; fold(); },
    /** Names of the pictures as in VJ View, or null when they did not load. */
    scenes(names) {
      if (!names) { ground.querySelector('[value="vj"]').remove(); fold(); return; }
      scene.append(...names.map((x, i) => [x, i]).slice(1).map(([x, i]) => h("option", { value: String(i) }, x[0].toUpperCase() + x.slice(1))));
    },
    showText(words) { text.value = words; },
    showSize(is, lack) { make.disabled = !is || Boolean(lack); about.textContent = lack || (is ? `${clock(is.seconds, is.seconds >= 3600)} long, up to about ${size(is.bytes)}. Make video asks where to save it, then writes one MP4 file.` : "Choose a recording first."); },
    making(on) { make.hidden = on; cancel.hidden = bar.hidden = !on; if (on) { bar.value = 0; say2("Making the video. Keep Studio open. You can use its other pages and other windows."); } },
    progress({ done, of, seconds: s }) {
      bar.value = done / of; if (s < 1.5) return;
      const speed = done / 30 / s;
      say2(`${Math.floor((done / of) * 100)} %, ${speed.toFixed(1)} times playing speed, about ${time((of - done) / 30 / speed)} left.`);
    },
    made({ bytes, seconds: s, took }, file) { say2(`Ready: ${file ? `${file}, ` : ""}${size(bytes)}, made in ${time(took)} (${(s / took).toFixed(1)} times playing speed).`); },
    failed(words, bad) { say2(words, bad); },
  };
  function say2(words, bad = false) { state.textContent = words; state.classList.toggle("bad", bad); }
}
