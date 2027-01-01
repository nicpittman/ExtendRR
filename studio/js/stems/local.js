/* Audio files chosen or dropped from this computer. They stay in the page.
 * A file is only a source for a player bank when it matches a song in the
 * USB's export.pdb library. Never invent a player id for a loose file. */
export const AUDIO_FILE = /\.(mp3|flac|wav|aiff?|m4a|aac)$/i;

const baseName = (path) => String(path || "").split("/").pop().toLowerCase();

export function localFileKey(file) {
  return [file.name, file.size, file.lastModified || 0].join("\u0000");
}

/** Add supported, non-empty files once. Returns the new list and a short tally. */
export function addAudioFiles(entries, files) {
  const known = new Set(entries.map((entry) => entry.key));
  const next = entries.slice();
  let added = 0, rejected = 0, duplicates = 0;
  for (const file of Array.from(files || [])) {
    if (!file || !AUDIO_FILE.test(file.name || "") || !(file.size > 0)) { rejected++; continue; }
    const key = localFileKey(file);
    if (known.has(key)) { duplicates++; continue; }
    known.add(key);
    next.push({ key, file, trackId: 0, manual: false, download: true });
    added++;
  }
  return { entries: next, added, rejected, duplicates };
}

/** Ready library songs with the same file name and, when known, byte size. */
export function candidateTracks(tracks, file) {
  const name = baseName(file?.name);
  return tracks.filter((track) =>
    track.hasFile && !track.hasStems
    && baseName(track.file_path) === name
    && (!(Number(track.fileSize) > 0) || Number(track.fileSize) === file.size));
}

/**
 * Keep explicit choices, then match unassigned files only when exactly one
 * ready library song has the same name and size. Ambiguous files stay open
 * for a person to choose rather than guessing. */
export function autoAssign(entries, tracks) {
  const out = entries.map((entry) => ({ ...entry }));
  const byId = new Map(tracks.map((track) => [track.id, track]));
  for (const entry of out) {
    if (entry.manual) {
      const track = byId.get(entry.trackId);
      if (!track?.hasFile || track.hasStems) { entry.trackId = 0; entry.manual = false; }
    } else {
      entry.trackId = 0;
    }
  }
  const used = new Set(out.filter((entry) => entry.trackId).map((entry) => entry.trackId));
  for (const entry of out) {
    if (entry.manual || entry.trackId) continue;
    const candidates = candidateTracks(tracks, entry.file).filter((track) => !used.has(track.id));
    if (candidates.length === 1) {
      entry.trackId = candidates[0].id;
      used.add(entry.trackId);
    }
  }
  return out;
}

/** Give one file to one library song. A later choice replaces an earlier one. */
export function manualAssign(entries, key, trackId) {
  const id = Number(trackId) || 0;
  const out = entries.map((entry) => ({ ...entry }));
  const chosen = out.find((entry) => entry.key === key);
  if (!chosen) return out;
  if (id) {
    for (const entry of out) {
      if (entry !== chosen && entry.trackId === id) { entry.trackId = 0; entry.manual = false; }
    }
  }
  chosen.trackId = id;
  chosen.manual = !!id;
  return out;
}

export function localForTrack(entries, trackId) {
  return entries.find((entry) => entry.trackId === trackId) || null;
}