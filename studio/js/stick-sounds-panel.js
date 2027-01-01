/*
 * ExtendRR Studio: Install's part "Other files for the stick": up to eight sounds for the sample pad (folder SAMPLES), one
 * for Instant Sample, and where each file goes. The browser reads and converts them; nothing leaves this computer, and
 * Studio does not write them to the stick itself: it saves a ZIP to unpack there. Shown only for what this version has.
 * The rules are in stick-sounds.js. Browser only. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { MAX_SOUND_BYTES, MOST_SECONDS, NAME_BYTES, PADS, RATE, padPlace, soundFile, soundKind, soundName, storedZip, wavFile, wavProblem } from "./stick-sounds.js";
import { el, download, routeLink } from "./dom.js";

const has = (text, key) => new RegExp(`^#?\\s*${key}\\s*=`, "m").test(text);
const clock = (seconds) => `${seconds < 10 ? seconds.toFixed(1) : Math.round(seconds)} s`;

/** One file, read and decoded by the browser at the player's rate: { kind, channels, seconds }. Throws what is wrong in plain words. */
async function readSound(file) {
  if (file.size > MAX_SOUND_BYTES) throw new Error("larger than 200 MB");
  const data = await file.arrayBuffer(), kind = soundKind(new Uint8Array(data));
  if (!kind) throw new Error("not a sound file: WAV, AIFF, FLAC, MP3, M4A or OGG");
  let audio;
  try { audio = await new OfflineAudioContext(2, 1, RATE).decodeAudioData(data); } catch { throw new Error(`this browser cannot read this ${kind} file`); }
  return { kind, channels: Array.from({ length: Math.min(2, audio.numberOfChannels) }, (_, i) => audio.getChannelData(i)), seconds: audio.duration };
}

let speaker = null, playing = null;
export function stopSound() { try { playing?.stop(); } catch { /* it has ended */ } playing = null; }
function listen(wav) {
  stopSound();
  speaker ??= new AudioContext();
  speaker.decodeAudioData(wav.slice().buffer).then((buffer) => {
    playing = speaker.createBufferSource();
    playing.buffer = buffer; playing.connect(speaker.destination); playing.start();
  }, () => {});
}

/** Mount below the Install steps. settings: the text of this version's ExtendRR.txt, which says what it has. */
export function mountStickFiles(container, settings, version) {
  const pads = has(settings, "sample_pad"), instant = has(settings, "instant_sample");
  if (!pads && !instant) return null;
  const root = el("section", { class: "panel stick-files", "aria-labelledby": "stick-files-title" }, [
    el("h2", { id: "stick-files-title", text: "Other files for the stick" }),
    el("p", { text: `Optional${version ? `, and for ExtendRR ${version} or later` : ""}. Your sounds stay on this computer: the browser reads them here and saves the finished files.` }),
    pads ? padsPart() : null,
    instant ? instantPart() : null,
    stickPlan(pads, instant, has(settings, "vj_clip")),
  ]);
  container.append(root);
  return root;
}

function padsPart() {
  const sounds = [];                                     // { name, kind, channels, seconds, from, wav, problem }
  const input = el("input", { type: "file", multiple: true, accept: "audio/*,.wav,.mp3,.flac,.aif,.aiff,.m4a,.ogg", "aria-label": "Sounds for the sample pad" });
  const list = el("ol", { class: "stick-pads" });
  const status = el("p", { class: "stick-status", role: "status" });
  const save = el("button", { type: "button", class: "button primary", text: "Save SAMPLES.zip", disabled: true, on: { click: () => {
    download("SAMPLES.zip", storedZip(sounds.map((sound, pad) => ({ path: soundFile(pad, sound.name), bytes: sound.wav }))), "application/zip");
    status.textContent = "Saved SAMPLES.zip. Unpack it on the stick, so that the folder SAMPLES is next to ExtendRR.txt.";
  } } });
  const move = (at, by) => { sounds.splice(at + by, 0, ...sounds.splice(at, 1)); draw(); list.children[at + by]?.querySelector(by < 0 ? ".is-up" : ".is-down")?.focus(); };
  const make = (sound) => {
    try { sound.wav = wavFile(sound.channels, { from: sound.from }); sound.problem = wavProblem(sound.wav); } catch (error) { sound.wav = null; sound.problem = error.message; }
  };
  const row = (sound, pad) => {
    const note = el("small");
    const say = () => {
      note.textContent = sound.problem || (sound.seconds > MOST_SECONDS ? `${sound.kind}, ${clock(sound.seconds)}: ${clock(MOST_SECONDS)} from ${clock(sound.from)} on` : `${sound.kind}, ${clock(sound.seconds)}`);
      note.classList.toggle("is-bad", Boolean(sound.problem));
      save.disabled = !sounds.length || sounds.some((entry) => entry.problem);
    };
    const name = el("input", { type: "text", value: sound.name, "aria-label": `Name of the sound on ${padPlace(pad)}`, spellcheck: false, on: { change: () => { sound.name = soundName(name.value); name.value = sound.name; } } });
    const from = sound.seconds > MOST_SECONDS ? el("label", { class: "stick-from", text: "Start at" }, el("input", {
      type: "number", min: 0, max: Math.floor(sound.seconds - 1), step: .1, value: sound.from, "aria-label": `Start of ${sound.name} in seconds`,
      on: { change: (event) => { sound.from = Math.min(Math.max(0, Number(event.target.value) || 0), sound.seconds - .1); event.target.value = sound.from; make(sound); say(); } },
    })) : null;
    const button = (label, words, props) => el("button", { type: "button", class: "button secondary", text: label, "aria-label": `${words} ${sound.name}`, ...props });
    const line = el("li", {}, [
      el("span", { class: "stick-place", text: padPlace(pad) }), name, note, from,
      el("span", { class: "stick-buttons" }, [
        button("▶", "Listen to", { disabled: !sound.wav, on: { click: () => sound.wav && listen(sound.wav) } }),
        button("▲", "Move up", { class: "button secondary is-up", disabled: pad === 0, on: { click: () => move(pad, -1) } }),
        button("▼", "Move down", { class: "button secondary is-down", disabled: pad === sounds.length - 1, on: { click: () => move(pad, 1) } }),
        button("✕", "Remove", { on: { click: () => { sounds.splice(pad, 1); draw(); } } }),
      ]),
    ]);
    say();
    return line;
  };
  function draw() {
    list.replaceChildren(...sounds.map(row));
    list.hidden = !sounds.length;
    save.disabled = !sounds.length || sounds.some((sound) => sound.problem);
  }
  input.addEventListener("change", async () => {
    const files = [...input.files], bad = [];
    input.value = "";
    status.textContent = "Reading…";
    for (const file of files) {
      if (sounds.length === PADS) { bad.push(`${file.name}: all eight pads are in use. Remove a sound first`); continue; }
      try {
        const sound = { name: soundName(file.name), from: 0, wav: null, problem: "", ...await readSound(file) };
        make(sound);
        if (sound.problem) bad.push(`${file.name}: ${sound.problem}`); else sounds.push(sound);
      } catch (error) { bad.push(`${file.name}: ${error.message}`); }
    }
    draw();
    status.textContent = bad.length ? `Not used. ${bad.join(". ")}.` : `${sounds.length} of ${PADS} pads have a sound.`;
  });
  draw();
  return el("div", { class: "stick-part" }, [
    el("h3", { text: "Sounds for the sample pad" }),
    el("p", {}, ["Hold HOT CUE for half a second to play these sounds with the pads. Up to eight: four for deck 1, four for deck 2. Studio saves each sound as a WAV of up to 10 seconds, with the pad number at the start of its name. ",
      `The player shows the first ${NAME_BYTES} letters of the name. `, routeLink("Switch the sample pad on in Configure →", "configure/sample_pad")]),
    el("label", { text: "Choose sounds" }, input), list, el("div", { class: "button-row" }, [save]), status,
  ]);
}

function instantPart() {
  const status = el("p", { class: "stick-status", role: "status" });
  const input = el("input", { type: "file", accept: "audio/*,.wav,.mp3,.flac,.aif,.aiff,.m4a,.ogg", "aria-label": "Sound for Instant Sample", on: { change: async () => {
    const file = input.files?.[0];
    input.value = "";
    if (!file) return;
    try {
      const wav = wavFile((await readSound(file)).channels), problem = wavProblem(wav);
      if (problem) throw new Error(problem);
      download("sample1.wav", wav, "audio/wav");
      status.textContent = "Saved sample1.wav. Copy it to the stick, next to ExtendRR.txt.";
    } catch (error) { status.textContent = `${file.name}: ${error.message}.`; }
  } } });
  return el("details", { class: "stick-part" }, [
    el("summary", { text: "A sound for Instant Sample" }),
    el("p", {}, ["SHIFT + INFO plays it over the music. The room hears it. ", routeLink("Switch it on in Configure →", "configure/instant_sample")]),
    el("label", { text: "Choose a sound" }, input), status,
  ]);
}

/** Where everything goes, as a picture of the stick. */
function stickPlan(pads, instant, clips) {
  const lines = [["autoexec.bin", "the ExtendRR program"], ["ExtendRR.txt", "your settings"], pads ? ["SAMPLES/", "up to 8 sounds, in the order of their numbers"] : null, instant ? ["sample1.wav", "for SHIFT + INFO"] : null,
    clips ? ["CLIPS/", "your clips for VJ View"] : null, ["ExtendRR_LOG/", "the player writes its logs here"]].filter(Boolean);
  return el("details", { class: "stick-part" }, [
    el("summary", { text: "Files on the stick" }),
    el("dl", { class: "stick-plan" }, lines.flatMap(([file, what]) => [el("dt", { text: file }), el("dd", { text: what })])),
  ]);
}
