/* Read-only USB scan for the Stems page: the music folder and the rekordbox library.
 * It never writes. A stick without export.pdb can be scanned, but player banks need ids. */
import { parsePdb, tableRows, RekordboxPdb } from "rekordbox-parser";
import { readIndex, parseIndex } from "./overcue.js";

const AUDIO = /\.(mp3|flac|wav|aiff?|m4a|aac)$/i;
const decoder = new TextDecoder();

async function directory(root, path, create = false) {
  let at = root;
  for (const part of path.split("/").filter(Boolean)) at = await at.getDirectoryHandle(part, { create });
  return at;
}
async function readBytes(root, path) {
  const parts = path.split("/");
  const dir = await directory(root, parts.slice(0, -1).join("/"), false);
  const file = await (await dir.getFileHandle(parts.at(-1), { create: false })).getFile();
  return new Uint8Array(await file.arrayBuffer());
}
async function listAudio(root, path = "", out = [], depth = 0) {
  if (depth > 8) return out;
  let dir;
  try { dir = await directory(root, path, false); } catch (error) { if (error?.name === "NotFoundError") return out; throw error; }
  for await (const entry of dir.values()) {
    const child = path ? `${path}/${entry.name}` : entry.name;
    if (entry.kind === "directory") {
      if (!/^(\.|System Volume Information|PIONEER|ExtendRR_LOG|ExtendRR_PROFILES)$/i.test(entry.name)) await listAudio(root, child, out, depth + 1);
    } else if (AUDIO.test(entry.name) && !/^sample\d*\.wav$/i.test(entry.name)) {
      try {
        const file = await entry.getFile();
        out.push({ path: `/${child}`, name: entry.name, size: file.size, handle: entry });
      } catch { /* an unreadable file is shown as missing rather than hiding the whole library */ }
    }
  }
  return out;
}

function text(value) {
  if (value == null) return "";
  if (typeof value === "string") return value;
  if (typeof value.body?.text === "string") return value.body.text;
  if (typeof value.text === "string") return value.text;
  return "";
}
function artistsOf(db) {
  const out = new Map();
  const table = db.tables.find((t) => t.type === RekordboxPdb.PageType.ARTISTS);
  if (!table) return out;
  try {
    for (const row of tableRows(table)) out.set(row.id, text(row.name) || text(row.title));
  } catch { /* a damaged artist table must not hide the tracks */ }
  return out;
}
export function libraryFromPdb(bytes) {
  const db = parsePdb(bytes);
  const table = db.tables.find((t) => t.type === RekordboxPdb.PageType.TRACKS);
  if (!table) throw new Error("export.pdb has no tracks table.");
  const artists = artistsOf(db);
  const tracks = [];
  let unreadable = 0;
  const rows = tableRows(table);
  for (;;) {
    let row;
    try { const next = rows.next(); if (next.done) break; row = next.value; } catch { unreadable++; break; }
    try {
      if (!row?.id) continue;
      tracks.push({
        id: Number(row.id),
        title: text(row.title) || "Untitled",
        artist: artists.get(row.artistId) || "",
        duration: Number(row.duration) || 0,
        file_path: text(row.filePath),
        fileSize: Number(row.fileSize) || 0,
      });
    } catch { unreadable++; }
  }
  return { tracks, unreadable };
}

/** Return tracks from the PDB with their file, plus loose files that have no library id. */
export async function scanUsb(root) {
  const [files, pdbBytes, indexResult] = await Promise.all([
    listAudio(root),
    readBytes(root, "PIONEER/rekordbox/export.pdb").catch((error) => { if (error?.name === "NotFoundError") return null; throw error; }),
    readIndex(root).then((index) => ({ index })).catch((error) => ({ error })),
  ]);
  let library = { tracks: [], unreadable: 0 }, pdb = false, pdbError = "";
  if (pdbBytes) {
    pdb = true;
    try { library = libraryFromPdb(pdbBytes); } catch (error) { pdbError = error.message; }
  }
  const index = indexResult.index || { tracks: {} };
  const indexError = indexResult.error?.message || "";
  const byPath = new Map(files.map((f) => [f.path.toLowerCase(), f]));
  const used = new Set();
  const tracks = library.tracks.map((track) => {
    const file = byPath.get(track.file_path.toLowerCase());
    if (file) used.add(file.path);
    const existing = index.tracks[String(track.id)];
    return { ...track, file, hasFile: !!file, hasStems: !!existing, bundle: existing?.bundle || "" };
  });
  const loose = files.filter((f) => !used.has(f.path)).map((f) => ({
    id: 0, title: f.name.replace(AUDIO, ""), artist: "", duration: 0, file_path: f.path,
    fileSize: f.size, file: f, hasFile: true, hasStems: false, bundle: "",
  }));
  return {
    pdb, pdbError, indexError, unreadable: library.unreadable, tracks,
    loose, files: files.length, indexed: Object.keys(index.tracks).length,
    stemsCount: tracks.filter((t) => t.hasStems).length,
  };
}

/** Read a folder chosen with <input type=file webkitdirectory>. This avoids the
 * directory-handle API when a browser can read the files but not open the volume
 * read/write. Paths are relative to the selected folder, like scanUsb. */
export async function scanFileList(fileList) {
  const files = [];
  let pdbBytes = null, indexText = null, rootName = "";
  for (const file of Array.from(fileList || [])) {
    const raw = String(file.webkitRelativePath || file.name || "").replace(/\\/g, "/");
    const parts = raw.split("/").filter(Boolean);
    const rooted = !!file.webkitRelativePath && parts.length > 1;
    if (!rootName && rooted) rootName = parts[0];
    const rel = `/${(rooted ? parts.slice(1) : parts).join("/")}`;
    if (/^\/PIONEER\/rekordbox\/export\.pdb$/i.test(rel)) {
      pdbBytes = new Uint8Array(await file.arrayBuffer());
    } else if (/^\/CDJMODS\/index\.json$/i.test(rel)) {
      indexText = new TextDecoder().decode(await file.arrayBuffer());
    } else if (AUDIO.test(file.name) && !/^sample\d*\.wav$/i.test(file.name)
      && !/^\/(?:\.|System Volume Information|PIONEER|ExtendRR_LOG|ExtendRR_PROFILES)(?:\/|$)/i.test(rel)) {
      files.push({ path: rel, name: file.name, size: file.size, file });
    }
  }
  let library = { tracks: [], unreadable: 0 }, pdb = false, pdbError = "";
  if (pdbBytes) {
    pdb = true;
    try { library = libraryFromPdb(pdbBytes); } catch (error) { pdbError = error.message; }
  }
  let index = { tracks: {} }, indexError = "";
  try { index = parseIndex(indexText); } catch (error) { indexError = error.message; }
  const byPath = new Map(files.map((f) => [f.path.toLowerCase(), f]));
  const used = new Set();
  const tracks = library.tracks.map((track) => {
    const file = byPath.get(track.file_path.toLowerCase());
    if (file) used.add(file.path);
    const existing = index.tracks[String(track.id)];
    return { ...track, file, hasFile: !!file, hasStems: !!existing, bundle: existing?.bundle || "" };
  });
  const loose = files.filter((f) => !used.has(f.path)).map((f) => ({
    id: 0, title: f.name.replace(AUDIO, ""), artist: "", duration: 0, file_path: f.path,
    fileSize: f.size, file: f, hasFile: true, hasStems: false, bundle: "",
  }));
  return {
    pdb, pdbError, indexError, unreadable: library.unreadable, tracks,
    loose, files: files.length, indexed: Object.keys(index.tracks).length,
    stemsCount: tracks.filter((t) => t.hasStems).length, rootName,
  };
}

export const __test = { listAudio, text, directory, readBytes };