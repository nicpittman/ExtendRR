/* Stems (#stems): choose the stick, add songs from it or from this computer, estimate
 * space, and make OverCue-compatible banks. All work is local. No track names
 * are sent anywhere. Computer files need a real export.pdb library match. */
import { MODELS, MODEL_NOTES, estimateOutput, formatBytes, modelById } from "./models.js";
import { scanFileList, scanUsb } from "./usb.js";
import { addAudioFiles, autoAssign, localForTrack, manualAssign } from "./local.js";
import { localStemsZip, safeStemName } from "./local-export.js";
import { writeBank } from "./overcue.js";
import { decodeFile, separateChannels } from "./separate.js";
import { droppedFiles, takeDrops } from "../files.js";
import { stickProblem } from "../stick-access.js";

/* This file is bundled into dist/ (tools/build-stems.mjs): the addresses below are seen from there. */
const FLAC_ENCODER = new URL("../vendor/libflac.min.js", import.meta.url), WASM = new URL("./wasm/", import.meta.url).href;

const PAGE = `
<div class="tool">
  <div class="notice" id="stems-secure">Local processing.</div>
  <p class="tool-quiet">Only use music you are allowed to process. The separation model is downloaded from huggingface.co on first use. It is a converted copy that the makers of the separation library keep there, under the licence of its author.</p>

  <section class="tool-card" aria-labelledby="stems-step1">
    <h2 id="stems-step1">1. Choose the stick (optional)</h2>
    <p>Choose it to play the stems on the player. Studio then writes them to the stick. To get only the files, skip this step, add songs in step 3 and use <strong>Download stems</strong>.</p>
    <div id="stems-browser" class="notice warning" hidden></div>
    <p>Studio reads <code>PIONEER/rekordbox/export.pdb</code> and the music folder. It writes only new files under <code>CDJMODS</code>. It never changes the music or the rekordbox database.</p>
    <div class="button-row">
      <button id="stems-pick" type="button" class="button primary">Choose the stick</button>
      <button id="stems-pick-files" type="button" class="button secondary">Choose it read-only</button>
      <span id="stems-folder" class="tool-quiet">No folder chosen</span>
    </div>
    <p>If the first choice fails, choose it read-only. Studio then reads the library, but cannot write player banks.</p>
    <input id="stems-folder-input" type="file" webkitdirectory directory multiple hidden>
    <p id="stems-pdb-info" class="tool-say"></p>
    <p id="stems-no-pdb" class="notice warning" hidden>No <code>PIONEER/rekordbox/export.pdb</code> was found. Export this stick from rekordbox first: without its track ids the player cannot match these banks to songs.</p>
    <p id="stems-error" class="notice warning" hidden></p>
    <p id="stems-loose" class="tool-say"></p>
  </section>

  <section class="tool-card" aria-labelledby="stems-step2">
    <h2 id="stems-step2">2. Choose model and format</h2>
    <div class="stems-fields tool-form">
      <label>Separation model
        <select id="stems-model"></select>
      </label>
      <label>Bank format
        <select id="stems-format">
          <option value="flac">FLAC (smaller)</option>
          <option value="wav">WAV (simple, much larger)</option>
        </select>
      </label>
    </div>
    <p>The model download is separate from the space needed on the stick. Weights are cached after the first use.</p>
    <details>
      <summary>Model and licence notes</summary>
      <ul id="stems-model-notes"></ul>
      <p>Model source: <a href="https://github.com/starrytong/SCNet" target="_blank" rel="noopener noreferrer">SCNet</a>. Runtime: <a href="https://github.com/audiojs/neural" target="_blank" rel="noopener noreferrer">audiojs neural</a> (MIT).</p>
    </details>
  </section>

  <section class="tool-card" aria-labelledby="stems-step3">
    <h2 id="stems-step3">3. Select songs</h2>
    <h3>Audio files from this computer</h3>
    <div id="stems-drop" class="drop-zone">
      <div class="drop-words"><strong>Drop audio files or a folder here</strong><p>MP3, FLAC, WAV, AIFF, M4A or AAC. They stay on this computer. For a player bank, each file must be the same recording as a song in the library of the stick, and that song must also be on the stick.</p></div>
      <div class="button-row"><button id="stems-add-files" type="button" class="button secondary">Choose audio files</button></div>
      <input id="stems-file-input" type="file" accept=".mp3,.flac,.wav,.aif,.aiff,.m4a,.aac,audio/*" multiple hidden>
    </div>
    <p id="stems-local-summary" class="tool-quiet">No computer files added.</p>
    <div id="stems-local-wrap" class="tool-table stems-list" hidden>
      <table>
        <thead><tr><th scope="col">Computer file</th><th scope="col">Library song</th><th scope="col">State</th><th scope="col"><span class="visually-hidden">Remove</span></th></tr></thead>
        <tbody id="stems-local-rows"></tbody>
      </table>
    </div>
    <h3>Songs on the stick</h3>
    <div class="button-row">
      <button id="stems-select-all" type="button" class="button secondary">Select all ready</button>
      <button id="stems-select-none" type="button" class="button secondary">Select none</button>
      <span id="stems-selected-count" class="tool-quiet"></span>
    </div>
    <div id="stems-tracks-wrap" class="tool-table stems-list" hidden>
      <table>
        <thead><tr><th scope="col"><span class="visually-hidden">Select</span></th><th scope="col">Title</th><th scope="col">Artist</th><th scope="col">Time</th><th scope="col">State</th></tr></thead>
        <tbody id="stems-rows"></tbody>
      </table>
    </div>
    <p id="stems-space" class="stems-space">No songs selected.</p>
    <p>The browser can estimate the space needed but cannot read the free space of the stick. Keep a safety margin and start with a few songs.</p>
  </section>

  <section class="tool-card" aria-labelledby="stems-step4">
    <h2 id="stems-step4">4. Make the banks</h2>
    <p>Keep Studio open. You can use its other pages. Player banks are added to the stick one at a time; the index is updated after each completed song. Existing banks are left alone.</p>
    <div class="button-row">
      <button id="stems-convert" type="button" class="button primary" disabled>Make player banks</button>
      <button id="stems-download" type="button" class="button secondary" disabled>Download stems</button>
      <button id="stems-stop" type="button" class="button secondary" disabled>Stop after this song</button>
    </div>
    <p><strong>Download stems</strong> needs no stick. It makes one ZIP with normal FLAC or WAV files for listening or a DAW. It is not an OverCue player bank.</p>
    <progress id="stems-progress" max="1" value="0" aria-label="Songs converted" hidden></progress>
    <div id="stems-downloads" class="button-row" aria-live="polite"></div>
    <pre id="stems-log" class="stems-log" aria-live="polite"></pre>
  </section>
</div>`;

const $ = (s) => document.querySelector(s);
/** Tells Studio that songs are being converted: js/app.js then asks before the page is closed. */
let working = () => {};
const state = { root: null, scan: null, busy: false, stop: false, selected: new Set(), local: [] };

function log(line) {
  const at = new Date().toLocaleTimeString();
  $("#stems-log").textContent += `[${at}] ${line}\n`;
  $("#stems-log").scrollTop = $("#stems-log").scrollHeight;
}
function option(value, text) {
  const o = document.createElement("option"); o.value = value; o.textContent = text; return o;
}
function cell(row, text, className) {
  const td = document.createElement("td"); td.textContent = text; if (className) td.className = className; row.append(td); return td;
}
function selectedTracks() {
  if (!state.scan) return [];
  return state.scan.tracks
    .filter((track) => state.selected.has(track.id) && track.hasFile && !track.hasStems)
    .map((track) => {
      const local = localForTrack(state.local, track.id);
      return local ? { ...track, file: local.file, localSource: true } : track;
    });
}
function selectedLocal() {
  return state.local.filter((entry) => entry.download !== false);
}
function selectedDownloads() {
  const local = selectedLocal();
  const library = selectedTracks()
    .filter((track) => !local.some((entry) => entry.trackId === track.id))
    .map((track) => ({ key: `library-${track.id}`, file: track.file }));
  return [...local, ...library];
}
function usbAvailable() {
  return !stickProblem();
}
function updateEstimate() {
  const format = $("#stems-format").value;
  const model = modelById($("#stems-model").value);
  const tracks = selectedTracks();
  const downloads = selectedDownloads().length;
  let bytes = 0, low = 0, high = 0, seconds = 0;
  for (const t of tracks) {
    const e = estimateOutput(t.duration, format);
    bytes += e.bytes; low += e.low; high += e.high; seconds += t.duration || 0;
  }
  $("#stems-space").textContent = tracks.length
    ? `${tracks.length} song${tracks.length === 1 ? "" : "s"}, ${Math.round(seconds / 60)} min: about ${formatBytes(bytes)} on the stick (${formatBytes(low)}-${formatBytes(high)}). Model download: about ${model.downloadMB} MB once.`
    : downloads
      ? `${downloads} computer file${downloads === 1 ? "" : "s"} ready for Download stems.`
      : "No songs selected.";
  $("#stems-convert").disabled = state.busy || !tracks.length;
  $("#stems-download").disabled = state.busy || !downloads;
  $("#stems-selected-count").textContent = tracks.length ? `${tracks.length} selected` : downloads ? `${downloads} for download` : "";
}

function renderLocal() {
  const body = $("#stems-local-rows");
  body.replaceChildren();
  const entries = state.local;
  $("#stems-local-wrap").hidden = !entries.length;
  const matched = entries.filter((entry) => entry.trackId).length;
  $("#stems-local-summary").textContent = entries.length
    ? `${entries.length} file${entries.length === 1 ? "" : "s"} added, ${matched} matched.`
    : "No computer files added.";
  const ready = state.scan?.tracks.filter((track) => track.hasFile && !track.hasStems) || [];
  for (const entry of entries) {
    const tr = document.createElement("tr");
    const fileCell = document.createElement("td");
    const download = document.createElement("input");
    download.type = "checkbox";
    download.checked = entry.download !== false;
    download.disabled = state.busy;
    download.setAttribute("aria-label", `Download stems for ${entry.file.name}`);
    download.addEventListener("change", () => { entry.download = download.checked; updateEstimate(); });
    fileCell.append(download, document.createTextNode(` ${entry.file.name} (${formatBytes(entry.file.size)})`));
    tr.append(fileCell);
    const select = document.createElement("select");
    select.setAttribute("aria-label", `Use ${entry.file.name} for a library song`);
    select.append(option("", "Choose a library song"));
    for (const track of ready) {
      select.append(option(String(track.id), `${track.title || "Untitled"}${track.artist ? ` - ${track.artist}` : ""}`));
    }
    if (entry.trackId && !ready.some((track) => track.id === entry.trackId)) {
      const current = state.scan?.tracks.find((track) => track.id === entry.trackId);
      if (current) select.append(option(String(current.id), current.title || "Untitled"));
    }
    select.value = entry.trackId ? String(entry.trackId) : "";
    select.disabled = state.busy || !ready.length;
    select.addEventListener("change", () => chooseLocalTrack(entry.key, select.value));
    const td = document.createElement("td"); td.append(select); tr.append(td);
    const track = state.scan?.tracks.find((item) => item.id === entry.trackId);
    const stateText = track ? "Matched" : state.scan ? "For download, or choose a song" : "Ready for download";
    cell(tr, stateText, track ? "ok" : "warn");
    const remove = document.createElement("button");
    remove.type = "button";
    remove.className = "button secondary";
    remove.textContent = "Remove";
    remove.setAttribute("aria-label", `Remove ${entry.file.name}`);
    remove.disabled = state.busy;
    remove.addEventListener("click", () => removeLocal(entry.key));
    const action = document.createElement("td"); action.append(remove); tr.append(action);
    body.append(tr);
  }
}

function renderTracks() {
  const body = $("#stems-rows");
  body.replaceChildren();
  if (!state.scan) return;
  for (const track of state.scan.tracks) {
    const tr = document.createElement("tr");
    const check = document.createElement("input");
    check.type = "checkbox";
    check.dataset.id = track.id;
    check.disabled = !track.hasFile || track.hasStems || state.busy;
    check.checked = state.selected.has(track.id) && !check.disabled;
    check.setAttribute("aria-label", `Select ${track.title || "Untitled"}`);
    check.addEventListener("change", () => {
      if (check.checked) state.selected.add(track.id); else state.selected.delete(track.id);
      updateEstimate();
    });
    const td = document.createElement("td"); td.append(check); tr.append(td);
    cell(tr, track.title || "Untitled");
    cell(tr, track.artist || "-");
    cell(tr, track.duration ? `${Math.floor(track.duration / 60)}:${String(Math.floor(track.duration) % 60).padStart(2, "0")}` : "-");
    const local = localForTrack(state.local, track.id);
    const stateText = track.hasStems ? "Has stems" : !track.hasFile ? "File missing" : local ? "Ready, from this computer" : "Ready";
    cell(tr, stateText, track.hasStems ? "ok" : !track.hasFile ? "warn" : "");
    body.append(tr);
  }
  $("#stems-tracks-wrap").hidden = !state.scan.tracks.length;
  $("#stems-no-pdb").hidden = state.scan.pdb;
  $("#stems-pdb-info").textContent = state.scan.pdb
    ? `${state.scan.tracks.length} library songs, ${state.scan.stemsCount} already have stems${state.scan.unreadable ? `, ${state.scan.unreadable} unreadable row(s)` : ""}.`
    : "No PIONEER/rekordbox/export.pdb found.";
  const errors = [];
  if (state.scan.pdbError) errors.push(`The rekordbox library could not be read: ${state.scan.pdbError}`);
  if (state.scan.indexError) errors.push(`The existing stems index cannot be used safely: ${state.scan.indexError} Nothing will be written.`);
  $("#stems-error").hidden = !errors.length;
  $("#stems-error").textContent = errors.join(" ");
  $("#stems-loose").textContent = state.scan.loose.length
    ? `${state.scan.loose.length} audio file(s) are not in the rekordbox export. Export this stick from rekordbox to give them player track ids; they will not be converted here.`
    : "";
  updateEstimate();
}

function chooseLocalTrack(key, value) {
  state.local = manualAssign(state.local, key, value);
  const id = Number(value) || 0;
  if (id) state.selected.add(id);
  renderLocal();
  renderTracks();
  updateEstimate();
}
function removeLocal(key) {
  state.local = state.local.filter((entry) => entry.key !== key);
  renderLocal();
  renderTracks();
  updateEstimate();
}
function addLocalFiles(files) {
  if (state.busy) return;
  const result = addAudioFiles(state.local, files);
  const had = new Map(state.local.map((entry) => [entry.key, entry.trackId]));
  state.local = autoAssign(result.entries, state.scan?.tracks || []);
  let matched = 0;
  for (const entry of state.local) {
    if (entry.trackId && !had.get(entry.key)) {
      state.selected.add(entry.trackId);
      matched++;
    }
  }
  const notes = [];
  if (result.added) notes.push(`Added ${result.added} audio file${result.added === 1 ? "" : "s"}.`);
  if (result.duplicates) notes.push(`${result.duplicates} already in the list.`);
  if (result.rejected) notes.push(`${result.rejected} unsupported or empty file(s) skipped.`);
  if (!result.added && !notes.length) notes.push("No supported audio files found.");
  if (result.added && !state.scan) notes.push("They are ready for Download stems. Choose the stick only if you also want player banks.");
  else if (result.added && matched < result.added) notes.push("They are ready for Download stems. For player banks, choose the matching library song for each file.");
  log(notes.join(" "));
  renderLocal();
  renderTracks();
  updateEstimate();
}

async function chooseFolder() {
  if (!usbAvailable()) return;
  try {
    const root = await globalThis.showDirectoryPicker({ id: "extendrr-stems", mode: "read" });
    state.root = root;
    $("#stems-folder").textContent = root.name;
    log(`Reading ${root.name}…`);
    state.scan = await scanUsb(root);
    state.selected.clear();
    state.local = autoAssign(state.local, state.scan.tracks);
    for (const entry of state.local) if (entry.trackId) state.selected.add(entry.trackId);
    renderLocal();
    renderTracks();
    log(`Found ${state.scan.files} audio file(s); ${state.scan.tracks.length} in the library, ${state.scan.stemsCount} with stems.`);
  } catch (error) {
    if (error?.name !== "AbortError") log(`Could not read the stick: ${error.name || "Error"}: ${error.message}`);
  }
}

async function downloadLocal() {
  if (state.busy) return;
  const files = selectedDownloads();
  if (!files.length) return;
  const format = $("#stems-format").value;
  const model = modelById($("#stems-model").value);
  state.busy = true; state.stop = false;
  $("#stems-stop").disabled = false;
  $("#stems-add-files").disabled = true;
  $("#stems-pick-files").disabled = true;
  $("#stems-progress").max = files.length;
  $("#stems-progress").value = 0;
  working(true); $("#stems-progress").hidden = false;
  updateEstimate();
  renderLocal();
  try {
    const songs = [];
    for (let i = 0; i < files.length; i++) {
      if (state.stop) { log("Stopped before the next song."); break; }
      const entry = files[i];
      $("#stems-progress").value = i;
      log(`${i + 1}/${files.length}: ${entry.file.name}: decoding…`);
      const decoded = await decodeFile(entry.file);
      log(`${entry.file.name}: separating with ${model.name} (${decoded.duration.toFixed(1)} s)…`);
      const separated = await separateChannels(decoded.channels, model.id, {
        wasmPaths: WASM,
      });
      songs.push({ name: entry.file.name, separated });
      $("#stems-progress").value = i + 1;
    }
    if (!songs.length) { log("No songs were converted."); return; }
    log(`Packing ${songs.length} song${songs.length === 1 ? "" : "s"} as ${format.toUpperCase()}…`);
    const blob = localStemsZip(songs, { format, model: model.id });
    const name = songs.length === 1 ? `${safeStemName(songs[0].name)}-stems.zip` : "stems-batch.zip";
    showDownload(blob, name);
    log(`Ready: ${name} (${formatBytes(blob.size)}). It contains normal audio files, not an OverCue player bank.`);
  } catch (error) {
    log(`Stopped: ${error.message}`);
  } finally {
    state.busy = false; state.stop = false;
    $("#stems-stop").disabled = true;
    $("#stems-add-files").disabled = false;
    $("#stems-pick").disabled = !usbAvailable();
    $("#stems-pick-files").disabled = false;
    working(false); $("#stems-progress").hidden = true;
    renderLocal();
    updateEstimate();
  }
}

function showDownload(blob, name) {
  const url = URL.createObjectURL(blob);
  const link = document.createElement("a");
  link.href = url;
  link.download = name;
  link.className = "button secondary";
  link.textContent = `Download ${name} (${formatBytes(blob.size)})`;
  $("#stems-downloads").append(link);
  link.click();
  window.addEventListener("pagehide", () => URL.revokeObjectURL(url), { once: true });
}

async function chooseFolderFiles(fileList) {
  try {
    log("Reading the selected folder…");
    state.scan = await scanFileList(fileList);
    state.root = null;
    state.selected.clear();
    state.local = autoAssign(state.local, state.scan.tracks);
    for (const entry of state.local) if (entry.trackId) state.selected.add(entry.trackId);
    $("#stems-folder").textContent = `${state.scan.rootName || "Selected folder"} (read-only)`;
    renderLocal();
    renderTracks();
    log(`Found ${state.scan.files} audio file(s); ${state.scan.tracks.length} in the library, ${state.scan.stemsCount} with stems. Player-bank writing is disabled for this read-only folder.`);
  } catch (error) {
    log(`Could not read the selected folder: ${error.name || "Error"}: ${error.message}`);
  }
}

async function ensureWriteAccess() {
  const root = state.root;
  if (!root) return false;
  if (typeof root.queryPermission !== "function") return true;
  try {
    const options = { mode: "readwrite" };
    if (await root.queryPermission(options) === "granted") return true;
    if (typeof root.requestPermission !== "function") return false;
    return await root.requestPermission(options) === "granted";
  } catch {
    return false;
  }
}

async function convert() {
  if (state.busy || !state.scan) return;
  const tracks = selectedTracks();
  if (!tracks.length) return;
  if (!state.root) {
    log("This folder was opened read-only. Use Download stems, or choose the stick with write access for player banks.");
    return;
  }
  if (!await ensureWriteAccess()) {
    log("The stick is read-only in this browser. Choose a writable one, or use Download stems.");
    return;
  }
  const format = $("#stems-format").value;
  const model = modelById($("#stems-model").value);
  state.busy = true; state.stop = false;
  $("#stems-convert").disabled = true;
  $("#stems-download").disabled = true;
  $("#stems-stop").disabled = false;
  $("#stems-add-files").disabled = true;
  $("#stems-pick").disabled = true;
  $("#stems-pick-files").disabled = true;
  $("#stems-progress").max = tracks.length;
  $("#stems-progress").value = 0;
  working(true); $("#stems-progress").hidden = false;
  renderLocal();
  try {
    for (let i = 0; i < tracks.length; i++) {
      if (state.stop) { log("Stopped before the next song."); break; }
      const track = tracks[i];
      $("#stems-progress").value = i;
      log(`${i + 1}/${tracks.length}: ${track.title}: decoding…`);
      const decoded = await decodeFile(track.file);
      if (track.localSource && track.duration && Math.abs(decoded.duration - track.duration) > 2) {
        throw new Error(`${track.title}: the computer file is not the same length as the library song. Match the identical recording.`);
      }
      log(`${track.title}: separating with ${model.name} (${decoded.duration.toFixed(1)} s)…`);
      const separated = await separateChannels(decoded.channels, model.id, {
        wasmPaths: WASM,
      });
      log(`${track.title}: writing ${format.toUpperCase()} bank…`);
      const result = await writeBank(state.root, track, separated, { format, model: model.id });
      log(`${track.title}: saved ${result.bundle} (${formatBytes(result.bytes)}).`);
      track.hasStems = true; track.bundle = result.bundle;
      state.selected.delete(track.id);
      state.scan.stemsCount++;
      $("#stems-progress").value = i + 1;
    }
    log("Done. The new banks were added to CDJMODS/index.json. The music and PIONEER were not changed.");
    renderTracks();
  } catch (error) {
    log(`Stopped: ${error.message}`);
  } finally {
    state.busy = false; state.stop = false;
    $("#stems-convert").disabled = false;
    $("#stems-download").disabled = false;
    $("#stems-stop").disabled = true;
    $("#stems-add-files").disabled = false;
    $("#stems-pick").disabled = !usbAvailable();
    $("#stems-pick-files").disabled = false;
    working(false); $("#stems-progress").hidden = true;
    renderLocal();
    renderTracks();
  }
}
/** libFLAC is a plain script that sets globalThis.Flac. It also puts a wrapper around fetch; Studio keeps the browser's own, which Install needs. */
function loadFlac() {
  const own = globalThis.fetch, script = document.createElement("script");
  script.src = FLAC_ENCODER.href;
  script.onload = script.onerror = () => { globalThis.fetch = own; };      // without the encoder, overcue.js says so when it is needed
  document.head.append(script);
}

/** Mount the section. working(on): songs are being converted. */
export function mountStems(root, options = {}) {
  working = options.working ?? working;
  loadFlac();
  root.innerHTML = PAGE;
  const model = $("#stems-model");
  for (const m of MODELS) model.append(option(m.id, `${m.name}: ${m.detail} (${m.license})`));
  model.value = "scnet";
  model.addEventListener("change", updateEstimate);
  $("#stems-format").addEventListener("change", updateEstimate);
  $("#stems-pick").addEventListener("click", chooseFolder);
  $("#stems-convert").addEventListener("click", convert);
  $("#stems-download").addEventListener("click", downloadLocal);
  $("#stems-stop").addEventListener("click", () => { state.stop = true; log("Will stop after the current song."); });
  $("#stems-select-all").addEventListener("click", () => {
    if (!state.scan) return;
    for (const track of state.scan.tracks) if (track.hasFile && !track.hasStems) state.selected.add(track.id);
    renderTracks();
  });
  $("#stems-select-none").addEventListener("click", () => {
    state.selected.clear();
    renderTracks();
  });
  const fileInput = $("#stems-file-input");
  $("#stems-add-files").addEventListener("click", () => fileInput.click());
  fileInput.addEventListener("change", () => {
    addLocalFiles(fileInput.files);
    fileInput.value = "";
  });
  const folderInput = $("#stems-folder-input");
  $("#stems-pick-files").addEventListener("click", () => folderInput.click());
  folderInput.addEventListener("change", () => {
    const files = Array.from(folderInput.files || []);
    folderInput.value = "";
    chooseFolderFiles(files);
  });
  takeDrops($("#stems-drop"), root, async (transfer) => {
    if (state.busy) return;
    try { addLocalFiles((await droppedFiles(transfer, { most: Infinity, deep: 8 })).map(({ file }) => file)); }
    catch (error) { log(`Could not read the dropped files: ${error.message}`); }
  });
  const notes = $("#stems-model-notes");
  for (const note of MODEL_NOTES) { const li = document.createElement("li"); li.textContent = note; notes.append(li); }
  const canUsb = usbAvailable();
  if (!canUsb) {
    $("#stems-pick").disabled = true;
    const { title, text } = stickProblem(), strong = document.createElement("strong"), more = document.createElement("p");
    strong.textContent = title; more.textContent = `${text} Without that, Choose it read-only and Download stems still work here.`;
    $("#stems-browser").append(strong, more); $("#stems-browser").hidden = false;
  }
  $("#stems-secure").textContent = globalThis.isSecureContext
    ? "Local processing: songs are not uploaded."
    : "This page needs HTTPS or localhost to open the stick and to download the model.";
}
