/* Standard FLAC/WAV files for local listening or a DAW. These are deliberately
 * not OverCue player banks: no export.pdb id or player index is invented. */
import { RATE, ROLE_FILES } from "./models.js";
import { flacPage, pcm16, wavHeader } from "./overcue.js";
import { zipEntries } from "./zip.js";

const encoder = new TextEncoder();

export function safeStemName(name) {
  const base = String(name || "song").replace(/\.[^.]+$/, "").replace(/[<>:"/\\|?*\u0000-\u001f]/g, "_")
    .replace(/\s+/g, " ").trim().replace(/^\.+/, "").slice(0, 90).trim();
  return base || "song";
}

function join(parts) {
  const out = new Uint8Array(parts.reduce((n, part) => n + part.length, 0));
  let at = 0;
  for (const part of parts) { out.set(part, at); at += part.length; }
  return out;
}

function roleBytes(pcm, format) {
  if (format === "wav") return join([wavHeader(pcm.length / 2), new Uint8Array(pcm.buffer, pcm.byteOffset, pcm.byteLength)]);
  return flacPage(pcm);
}

/** One song's roles as ordinary FLAC or WAV files plus a provenance manifest. */
export function localStemEntries(name, separated, { format = "flac", model = "" } = {}) {
  if (!["flac", "wav"].includes(format)) throw new Error("Choose FLAC or WAV for the download.");
  const frames = Math.min(...ROLE_FILES.map((role) => Math.min(separated[role]?.[0]?.length || 0, separated[role]?.[1]?.length || 0)));
  if (!frames || frames < RATE / 10) throw new Error("The separated audio is empty or too short.");
  const ext = format === "wav" ? "wav" : "flac";
  const files = [];
  for (const role of ROLE_FILES) {
    files.push({ path: `${role}.${ext}`, bytes: roleBytes(pcm16(separated[role], frames), format) });
  }
  const manifest = {
    schema: "extendrr-local-stems/1",
    source_name: name,
    model,
    format,
    sample_rate: RATE,
    frames,
    roles: ROLE_FILES,
    created_by: "ExtendRR Studio Stems",
    note: "Local audio files, not an OverCue player bank.",
  };
  files.push({ path: "manifest.json", bytes: encoder.encode(JSON.stringify(manifest, null, 2)) });
  return files;
}

/** songs: [{ name, separated }]. Folder names are made unique before zipping. */
export function localStemsZip(songs, { format = "flac", model = "" } = {}) {
  if (!Array.isArray(songs) || !songs.length) throw new Error("No songs to download.");
  const used = new Set(), entries = [];
  for (const song of songs) {
    const root = safeStemName(song.name);
    let folder = root, n = 2;
    while (used.has(folder.toLowerCase())) folder = `${root} (${n++})`;
    used.add(folder.toLowerCase());
    for (const file of localStemEntries(song.name, song.separated, { format, model })) {
      entries.push({ path: `${folder}/${file.path}`, bytes: file.bytes });
    }
  }
  return zipEntries(entries);
}