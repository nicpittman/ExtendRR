/*
 * ExtendRR Studio, Video > Clip or film (#video/clip): a video in, its picture as the player will show it, NAME.rrclip or a long NAME.rrmovie out. js/clip-make.js takes the
 * pictures and the sound out of the video, js/clip-worker.js holds ExtendRR' own film code. Nothing leaves the browser.
 * window.extendrrClips = { openVideo(blob, name), openClip(blob, name), state() } for tests and for pages that sit around this one.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { download, h } from "./dom.js";
import { dropZone, fileButton, takeDrops } from "./files.js";
import { HEIGHT, QUALITIES, RATE, SOUND_RATE, WIDTH, framed, longest, plainName, suggested } from "./clip-core.js";
import { Maker, openVideo as readVideo } from "./clip-make.js";
import { COMMAND, PAGE_MOST, SOUND_VIDEO, filmMost, filmSize, longText, sizeText } from "./clip-film.js";

const time = (s) => `${Math.floor(s / 60)}:${(s % 60).toFixed(1).padStart(4, "0")}`;
const size = (bytes) => `${(bytes / 1e6).toFixed(1)} MB`;

/** working(on): a clip or a film is being made. */
export function mountClips(root, { working = () => {} } = {}) {
  const maker = new Maker();
  let video = null, clip = null, film = null, playing = null, wanted = -1, busy = false, round = 0, typed = false;

  /* ---- what is on the page ---- */
  const screen = h("canvas", { class: "tool-screen clip-screen", width: WIDTH, height: HEIGHT, role: "img", "aria-label": "Player screen" });
  const pen = screen.getContext("2d");
  const play = h("button", { class: "button secondary", type: "button", disabled: true, onclick: () => (playing ? stop() : start()) }, "Play");
  const where = h("input", { type: "range", min: 0, max: 0, step: 1, value: 0, disabled: true, "aria-label": "Position in the clip", oninput: () => { stop(); show(Number(where.value)); } });
  const clock = h("output", { text: "" });
  const name = h("input", { type: "text", maxlength: 23, spellcheck: "false", autocomplete: "off", "aria-describedby": "clip-name-help", onchange: () => { suggest(); settle(); } });
  const kind = h("select", { onchange: () => { typed = false; suggest(); settle(); } }, h("option", { value: "clip" }, "A clip for VJ View and Rickroll"), h("option", { value: "film" }, "A long film for the Movie list"));
  const from = h("input", { type: "number", min: 0, step: .1, value: 0, onchange: () => settle(true) });
  const length = h("input", { type: "number", min: .5, step: .1, value: 10, "aria-describedby": "clip-length-help", onchange: () => { typed = true; settle(); } });
  const lengthHelp = h("small", { id: "clip-length-help" });
  const fit = h("select", { onchange: () => settle(true) }, h("option", { value: "auto" }, "Automatic"), h("option", { value: "fill" }, "Fill the screen, crop the edges"), h("option", { value: "bars" }, "Whole picture, black bars"));
  const quality = h("select", { onchange: () => settle() }, QUALITIES.map(([value, text]) => h("option", { value }, text)));
  const sound = h("input", { type: "checkbox", checked: true, onchange: () => settle() });
  const make = h("button", { class: "button primary", type: "button", onclick: () => run() }, "Make the clip");
  const cancel = h("button", { class: "button secondary", type: "button", hidden: true, onclick: () => { round += 1; } }, "Cancel");
  const save = h("button", { class: "button primary", type: "button", onclick: () => download(`${clip.name}.rrclip`, clip.file, "application/octet-stream") }, "Save the clip");
  const saveFilm = h("button", { class: "button primary", type: "button", onclick: () => download(`${film.name}.rrmovie`, film.blob) }, "Save the film");
  const bar = h("progress", { max: 1, value: 0, hidden: true, "aria-label": "Making the clip" });
  const word = h("p", { class: "tool-say", role: "status" });
  const next = h("ol", { class: "clip-next" },
    h("li", {}, "Make a folder ", h("code", {}, "CLIPS"), " on your stick, next to ", h("code", {}, "ExtendRR.txt"), ", and put the clip in it."),
    h("li", {}, "In VJ View, TURN until ", h("strong", {}, "CLIP"), " appears. The sound is off. To switch it on: menu > Screen > VJ View > Clip sound."),
    h("li", {}, "For Rickroll: menu > Fun > Rickroll. It uses the first clip whose name starts with ", h("code", {}, "rickroll"), " and plays up to 30 seconds of it."));
  const nextFilm = h("ol", { class: "clip-next" },
    h("li", {}, "Make a folder ", h("code", {}, "MOVIES"), " on your stick, next to ", h("code", {}, "ExtendRR.txt"), ", and put the film in it. Then insert the stick again."),
    h("li", {}, "Stop all decks. Menu > Fun > Movies: ON. Then open Movie list, TURN to a film and PUSH."),
    h("li", {}, "PUSH: pause. TURN: 10 seconds, with SHIFT one minute. On a deck without a song, PLAY, CUE and the jog wheel control the film. BACK ends it, and the next time it continues from there. PLAY on a deck with a song always ends it."));
  const wishes = h("fieldset", { hidden: true }, h("legend", {}, "Your clip"),
    h("label", {}, "Use", kind),
    h("label", {}, "Name in the menu of the player", name, h("small", { id: "clip-name-help" }, "Letters, digits, spaces, - and _")),
    h("div", { class: "tool-pair" }, h("label", {}, "Start (seconds)", from), h("label", {}, "Length (seconds)", length)), lengthHelp,
    h("div", { class: "tool-pair" }, h("label", {}, "Shape", fit), h("label", {}, "Quality", quality)),
    h("label", { class: "check-field" }, sound, "With its sound"),
    h("div", { class: "button-row" }, make, cancel), bar);
  const finished = h("fieldset", { hidden: true }, h("legend", {}, "Finished"), h("p", { class: "tool-say" }), h("div", { class: "button-row" }, save, saveFilm), next, nextFilm);
  const what = h("p", { class: "tool-quiet clip-what" });
  const zone = dropZone("Drop a video here, or a finished clip or film", "MP4 works in every browser.",
    fileButton("Choose a video", ([file]) => openVideo(file, file.name), { id: "clip-video", accept: "video/*,.mkv,.mov,.mp4,.webm", kind: "primary" }),
    fileButton("Choose a finished clip or film", ([file]) => openDone(file, file.name), { id: "clip-done", accept: ".rrclip,.rrmovie" }));
  const tool = h("div", { class: "tool-columns", hidden: true }, h("div", { class: "tool-card" }, screen, h("div", { class: "tool-play" }, play, where, clock), what), h("div", { class: "tool-form tool-side" }, wishes, finished));
  root.replaceChildren(h("div", { class: "tool" }, zone, word, tool));

  const say = (text, bad = false) => { word.textContent = text; word.classList.toggle("bad", bad); };
  const paint = (pixels) => pen.putImageData(pixels instanceof ImageData ? pixels : new ImageData(new Uint8ClampedArray(pixels.buffer), WIDTH, HEIGHT), 0, 0);
  const place = (seconds, of) => { clock.textContent = `${time(seconds)} / ${time(of)}`; };

  /* ---- a finished clip ---- */
  async function show(n) {
    if (!clip) return;
    where.value = n; place(n / clip.rate, clip.pictures / clip.rate); wanted = n;
    if (busy) return;
    busy = true;
    try { while (clip && wanted >= 0) { const now = wanted; wanted = -1; const got = await maker.ask("show", { n: now }); if (got.pixels && clip) paint(got.pixels); } } catch (error) { say(error.message, true); }
    busy = false;
  }
  function stop() {
    if (!playing) return;
    cancelAnimationFrame(playing.frame); playing.source?.stop(); playing.audio?.close(); playing = null; play.textContent = "Play";
  }
  function start() {
    if (!clip) return;
    const began = Number(where.value) >= clip.pictures - 1 ? 0 : Number(where.value) / clip.rate, whole = clip.pictures / clip.rate, mine = playing = {};
    let now = () => performance.now() / 1000;
    if (clip.sound?.length) {                              /* the sound is the clock, as on the player */
      const audio = mine.audio = new AudioContext(), buffer = audio.createBuffer(2, Math.round(whole * SOUND_RATE), SOUND_RATE);
      for (const side of [0, 1]) { const to = buffer.getChannelData(side); for (let i = 0; i < Math.min(to.length, clip.sound.length >> 1); i += 1) to[i] = clip.sound[2 * i + side] / 32768; }
      mine.source = new AudioBufferSourceNode(audio, { buffer, loop: true }); mine.source.connect(audio.destination); mine.source.start(0, began);
      now = () => audio.currentTime - (audio.outputLatency || 0);
    }
    const zero = now(), step = () => {
      if (playing !== mine) return;
      const n = Math.floor(((began + Math.max(0, now() - zero)) % whole) * clip.rate);
      if (n !== Number(where.value)) show(n);
      mine.frame = requestAnimationFrame(step);
    };
    play.textContent = "Stop"; step();
  }
  function ready(file, facts, heard, label, extra = "") {
    stop(); clip = { file, name: label, sound: heard, ...facts }; showWhich(false); some(true);
    finished.hidden = play.disabled = where.disabled = false; where.max = facts.pictures - 1; where.step = 1;
    finished.querySelector(".tool-say").textContent = `${label}.rrclip: ${time(facts.pictures / facts.rate)}, ${facts.rate} frames per second, ${facts.channels ? "with sound" : "silent"}, ${size(file.length)}. The player can read the whole file.${extra}`;
    what.textContent = "As shown on the player";
    show(0);
  }
  function showWhich(long) { save.hidden = next.hidden = long; saveFilm.hidden = nextFilm.hidden = !long; }
  function readyFilm(blob, facts, label, extra = "") {
    film = { blob, name: label, ...facts }; showWhich(true); some(true); finished.hidden = false;
    finished.querySelector(".tool-say").textContent = `${label}.rrmovie: ${longText(facts.seconds)}, ${facts.rate} frames per second, ${facts.channels ? "with sound" : "silent"}, ${sizeText(facts.size)}. The player can read the whole file.${extra}`;
  }
  async function openFilm(blob, label = "film") {
    round += 1; forget(); video?.close(); video = null; wishes.hidden = true; some(false); say("Checking the whole film…");
    try { const { facts } = await maker.ask("filmOpen", { blob }); readyFilm(blob, facts, plainName(label.replace(/\.rrmovie$/i, ""))); what.textContent = "A finished film has no preview here."; say("This film is complete."); } catch (error) { say(`${label} cannot be used: ${error.message}`, true); }
  }
  function openDone(blob, label) { return (/\.rrmovie$/i.test(label) ? openFilm : openClip)(blob, label); }
  /** The picture and the fields are there once a file is open. */
  function some(is) { tool.hidden = !is; zone.classList.toggle("is-small", is); if (!is) { what.textContent = ""; pen.fillRect(0, 0, WIDTH, HEIGHT); } }
  function forget() { stop(); clip = film = null; finished.hidden = play.disabled = where.disabled = true; where.value = 0; clock.textContent = ""; }
  async function openClip(blob, label = "clip") {
    round += 1; forget(); video?.close(); video = null; wishes.hidden = true; some(false);
    try {
      if (blob.size > maker.most) throw new Error("it is larger than 24 MB, the limit of the player");
      const file = new Uint8Array(await blob.arrayBuffer()), { facts, sound: heard } = await maker.ask("open", { file });
      ready(file, facts, heard, plainName(label.replace(/\.rrclip$/i, ""))); say("This clip is complete.");
    } catch (error) { say(`${label} cannot be used: ${error.message}`, true); }
  }

  /* ---- a video ---- */
  async function openVideo(blob, label = "video") {
    const mine = ++round;
    forget(); video?.close(); video = null; wishes.hidden = true; some(false); say("Reading the video…");
    try {
      const read = await readVideo(blob);
      if (mine !== round) { read.close(); return; }
      video = read; name.value = plainName(label.replace(/\.[^.]*$/, "")); from.value = 0; typed = false; suggest();
      wishes.hidden = false; some(true); say(`${label}: ${time(video.seconds)}, ${video.width} × ${video.height}`); await settle(true);
    } catch (error) { if (mine === round) say(error.message, true); }
  }
  const long = () => kind.value === "film";
  const wish = () => ({ from: Number(from.value), seconds: Number(length.value), fit: fit.value, bytes: QUALITIES.find(([value]) => value === quality.value)[2], sound: sound.checked });
  /** Rickroll plays 30 seconds, other clips go round and round. A length that was typed stays. */
  function suggest() { if (video && !typed) length.value = Math.min(long() ? PAGE_MOST : suggested(name.value), Math.floor(video.seconds * 10) / 10); }
  /** Size and time, before anything starts; and the way for all of a film that is too long for a browser. */
  function filmHelp() {
    const { seconds, bytes } = wish(), rest = video.seconds - Number(from.value), whole = filmSize(rest, RATE, bytes, sound.checked), fits = filmMost(RATE, bytes, sound.checked);
    return `${longText(seconds)} of film: about ${sizeText(filmSize(seconds, RATE, bytes, sound.checked))}. Making it takes about ${longText(Math.max(5, seconds * 2.5))}. Keep Studio open and visible.${!sound.checked || video.seconds <= SOUND_VIDEO ? "" : ` It will be silent: a browser can read the sound of up to ${SOUND_VIDEO / 60} minutes, and this video is longer.`}${rest <= PAGE_MOST ? "" : ` This page can make up to ${PAGE_MOST / 60} minutes. For the whole video (${longText(rest)}, about ${sizeText(whole)}) use ffmpeg on a computer, which is also faster: ${COMMAND} "YOUR VIDEO" --to "YOUR STICK"`}${rest <= fits ? "" : `. This is more than 4 GB, the largest file on a FAT32 stick. The limit in this quality is ${longText(fits)}: make two films.`}`;
  }
  /** Numbers that fit the video, and its picture at the start. */
  async function settle(look = false) {
    if (!video) return;
    const most = long() ? PAGE_MOST : longest(wish().bytes, sound.checked), inside = (value, low, high) => Math.round(Math.min(high, Math.max(low, Number(value) || low)) * 10) / 10;
    from.value = inside(from.value, 0, Math.max(0, video.seconds - .5));
    length.value = inside(length.value, Math.min(.5, video.seconds), Math.max(.1, Math.min(most, video.seconds - Number(from.value))));
    lengthHelp.textContent = long() ? filmHelp() : `Up to ${most} seconds in this quality. Making it takes about ${Math.max(1, Math.ceil(Number(length.value) * 2.5 / 5) * 5)} seconds.`;
    make.textContent = long() ? "Make the film" : "Make the clip";
    if (!look || make.disabled) return;
    const picture = await video.picture(Number(from.value), fit.value).catch(() => null);
    if (picture && !clip && !make.disabled) { const edges = framed(video.width, video.height, fit.value); paint(picture.image); what.textContent = `The video at ${time(Number(from.value))}, original${edges ? `. ${edges}` : ""}`; }
  }
  async function run() {
    const mine = ++round, label = plainName(name.value), form = [kind, name, from, length, fit, quality, sound, make];
    name.value = label; forget(); await settle();
    working(true); form.forEach((field) => { field.disabled = true; }); cancel.hidden = bar.hidden = false; bar.value = 0; what.textContent = "As shown on the player"; say(`Making the ${long() ? "film" : "clip"}. Keep Studio open and visible.`);
    const each = (done, pixels) => { if (mine !== round) throw new Error("stopped"); bar.value = done; paint(pixels); };
    const looks = (quality) => (quality >= 34 ? " The quality is close to the original." : quality >= 29 ? "" : " Difficult picture: you may see blocks. Choose Better.");
    try {
      if (long()) {
        const made = await maker.makeFilm(video, { ...wish(), name: label }, each);
        say("Checking the file…");
        const { facts } = await maker.ask("filmOpen", { blob: made.blob });
        if (mine !== round) throw new Error("stopped");
        readyFilm(made.blob, facts, label, looks(made.quality)); say(made.note || "The film is ready."); saveFilm.focus();
      } else {
      const made = await maker.make(video, { ...wish(), name: label }, each);
      const { facts, sound: heard } = await maker.ask("open", { file: made.file.slice() });
      ready(made.file, facts, heard, label, looks(made.quality));
      say(made.note || "The clip is ready.");
      play.focus();
      }
    } catch (error) { say(mine !== round ? "Stopped. No file was made." : error.message, mine === round); }
    working(false); form.forEach((field) => { field.disabled = false; }); cancel.hidden = bar.hidden = true;
  }

  takeDrops(zone, root, ({ files: [file] }) => { if (file) (/\.rr(clip|movie)$/i.test(file.name) ? openDone : openVideo)(file, file.name); });
  pen.fillRect(0, 0, WIDTH, HEIGHT);
  maker.ask("ready").catch(() => { root.replaceChildren(h("p", { class: "notice error", role: "alert" }, h("strong", {}, "This page needs WebAssembly"), "wasm/clip.wasm did not load. Update the browser, or use source/tools/clip/make_clip.py on a computer with ffmpeg.")); });
  return { leave: stop, openVideo, openClip, openFilm, state: () => ({ film: film && { name: film.name, bytes: film.size, seconds: film.seconds, pieces: film.pieces, channels: film.channels, pictures: film.pictures }, video: video && { seconds: video.seconds, width: video.width, height: video.height }, clip: clip && { name: clip.name, bytes: clip.file.length, pictures: clip.pictures, rate: clip.rate, channels: clip.channels, frames: clip.frames }, playing: Boolean(playing), says: word.textContent }) };
}
