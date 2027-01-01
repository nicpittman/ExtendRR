/* OverCue-compatible bank writer for ExtendRR's experimental CDJ-2000 profiles.
 * Only writes below <root>/CDJMODS. Never changes the music or PIONEER. */
import { PAGE_BYTES, PAGE_FRAMES, RATE, ROLE_FILES, ROLE_KEYS } from "./models.js";

const encoder = new TextEncoder();
const decoder = new TextDecoder();
let flacApi;

export class BankError extends Error {}

export function bytesOf(text) { return encoder.encode(text); }
export function hex(bytes) { return [...new Uint8Array(bytes)].map((b) => b.toString(16).padStart(2, "0")).join(""); }
export async function sha256(bytes) {
  const digest = await crypto.subtle.digest("SHA-256", bytes);
  return new Uint8Array(digest);
}
export function concat(parts) {
  const n = parts.reduce((sum, p) => sum + p.length, 0);
  const out = new Uint8Array(n);
  let at = 0;
  for (const p of parts) { out.set(p, at); at += p.length; }
  return out;
}
function u16(n) { return new Uint8Array([n & 255, (n >>> 8) & 255]); }
function u32(n) { return new Uint8Array([n & 255, (n >>> 8) & 255, (n >>> 16) & 255, (n >>> 24) & 255]); }
function be32(n) { return new Uint8Array([(n >>> 24) & 255, (n >>> 16) & 255, (n >>> 8) & 255, n & 255]); }
function be64(n) { const hi = Math.floor(n / 0x100000000), lo = n >>> 0; return concat([be32(hi), be32(lo)]); }

export function wavHeader(frames) {
  const data = frames * 4;
  return concat([
    bytesOf("RIFF"), u32(data + 36), bytesOf("WAVEfmt "), u32(16), u16(1), u16(2),
    u32(RATE), u32(RATE * 4), u16(4), u16(16), bytesOf("data"), u32(data),
  ]);
}

/** Float32 stereo channels -> interleaved signed 16-bit PCM, clipped, not scaled by headroom. */
export function pcm16(role, frames) {
  const [left, right] = role;
  const out = new Int16Array(frames * 2);
  for (let i = 0, p = 0; i < frames; i++) {
    for (const ch of [left, right]) {
      const v = Math.max(-1, Math.min(1, Number(ch?.[i]) || 0));
      out[p++] = Math.round(v < 0 ? v * 32768 : v * 32767);
    }
  }
  return out;
}

function flac() {
  if (flacApi) return flacApi;
  const factory = globalThis.Flac;
  if (!factory) throw new BankError("The FLAC encoder did not load. Reload Studio and try again.");
  flacApi = typeof factory === "function" ? factory() : factory;
  if (!flacApi?.create_libflac_encoder) throw new BankError("The FLAC encoder is not ready.");
  return flacApi;
}

/** Encode one page of interleaved s16 stereo as a native FLAC stream. */
export function flacPage(pcm) {
  const F = flac();
  const samples = new Int32Array(pcm.length);
  for (let i = 0; i < pcm.length; i++) samples[i] = pcm[i];
  const chunks = [];
  const enc = F.create_libflac_encoder(RATE, 2, 16, 5, 0, false, 0);
  if (!enc) throw new BankError("Could not create the FLAC encoder.");
  try {
    const status = F.init_encoder_stream(enc, (data) => chunks.push(new Uint8Array(data)), () => {});
    if (status !== 0) throw new BankError(`FLAC encoder init failed (${status}).`);
    if (!F.FLAC__stream_encoder_process_interleaved(enc, samples, pcm.length / 2)) throw new BankError("FLAC encoding failed.");
    if (!F.FLAC__stream_encoder_finish(enc)) throw new BankError("FLAC finalisation failed.");
  } finally {
    F.FLAC__stream_encoder_delete?.(enc);
  }
  const out = concat(chunks);
  if (out.length < 42 || String.fromCharCode(...out.slice(0, 4)) !== "fLaC" ||
      (out[4] & 127) !== 0 || out[5] !== 0 || out[6] !== 0 || out[7] !== 34) {
    throw new BankError("The FLAC encoder produced an invalid stream.");
  }
  // The streaming encoder cannot seek back to fill STREAMINFO. The 36-bit total
  // shares its first byte with the sample format. Each page fits in 32 bits.
  out[21] &= 0xf0;
  new DataView(out.buffer, out.byteOffset, out.byteLength).setUint32(22, pcm.length / 2);
  return out;
}

/** Build one role's OVPGZ004 FLAC-page file and the hash its index entry needs. */
export async function flacRole(pcm, frames) {
  const total = frames * 4;
  const pages = Math.ceil(total / PAGE_BYTES);
  const payloads = [], entries = [];
  let offset = 24 + pages * 48;
  for (let p = 0; p < pages; p++) {
    const start = p * PAGE_FRAMES * 2;
    const count = Math.min(PAGE_FRAMES, frames - p * PAGE_FRAMES);
    const part = pcm.slice(start, start + count * 2);
    const raw = new Uint8Array(part.buffer, part.byteOffset, part.length * 2);
    const payload = flacPage(part);
    const expanded = count * 4;
    entries.push(concat([be64(offset), be32(payload.length), be32(expanded), await sha256(raw)]));
    payloads.push(payload);
    offset += payload.length;
  }
  const header = concat([
    bytesOf("OVPGZ004"), be32(PAGE_BYTES), be32(pages), be64(total),
  ]);
  const table = concat([header, ...entries]);
  return { bytes: concat([table, ...payloads]), pageTableSha256: hex(await sha256(table)) };
}

export function bundleName(seed) {
  let h = 2166136261;
  for (let i = 0; i < seed.length; i++) { h ^= seed.charCodeAt(i); h = Math.imul(h, 16777619); }
  const a = (h >>> 0).toString(16).padStart(8, "0");
  let x = h ^ 0x9e3779b9;
  for (let i = seed.length - 1; i >= 0; i--) { x ^= seed.charCodeAt(i); x = Math.imul(x, 2246822507); }
  return (a + (x >>> 0).toString(16).padStart(8, "0")).slice(0, 16);
}

async function directory(root, path, create = false) {
  let at = root;
  for (const part of path.split("/").filter(Boolean)) at = await at.getDirectoryHandle(part, { create });
  return at;
}
async function writeFile(dir, name, bytes) {
  const handle = await dir.getFileHandle(name, { create: true });
  const stream = await handle.createWritable({ keepExistingData: false });
  try { await stream.write(bytes); await stream.close(); } catch (error) { await stream.abort?.().catch(() => {}); throw error; }
}
async function existsDirectory(root, path) {
  try { await directory(root, path, false); return true; } catch (error) { if (error?.name === "NotFoundError") return false; throw error; }
}
async function readText(root, path) {
  try {
    const parts = path.split("/");
    const dir = await directory(root, parts.slice(0, -1).join("/"), false);
    const file = await (await dir.getFileHandle(parts.at(-1), { create: false })).getFile();
    return decoder.decode(await file.arrayBuffer());
  } catch (error) { if (error?.name === "NotFoundError") return null; throw error; }
}

export function parseIndex(text) {
  if (text == null) return { schema: "overcue-index/1", keyed_by: "export.pdb", tracks: {} };
  let parsed;
  try { parsed = JSON.parse(text); } catch { throw new BankError("CDJMODS/index.json is damaged; nothing was written. Back it up and repair it first."); }
  if (parsed?.schema !== "overcue-index/1" || parsed.keyed_by !== "export.pdb" || typeof parsed.tracks !== "object") {
    throw new BankError("CDJMODS/index.json has an unknown format; nothing was written.");
  }
  return parsed;
}

export async function readIndex(root) {
  return parseIndex(await readText(root, "CDJMODS/index.json"));
}

async function writeIndex(root, index) {
  const dir = await directory(root, "CDJMODS", true);
  const text = JSON.stringify(index);
  const tmp = `index.json.tmp-${Date.now().toString(36)}`;
  await writeFile(dir, tmp, bytesOf(text));
  const tmpHandle = await dir.getFileHandle(tmp, { create: false });
  if (typeof tmpHandle.move === "function") await tmpHandle.move("index.json");
  else {
    await writeFile(dir, "index.json", bytesOf(text));
    await dir.removeEntry(tmp).catch(() => {});
  }
}

/**
 * Write one bank below <root>/CDJMODS and add it to index.json last.
 * roles: { vocal:[L,R], drums:[L,R], harmonics:[L,R], full-mix:[L,R] } as Float32Arrays.
 * track.id/file_path must come from export.pdb for the player to find it.
 */
export async function writeBank(root, track, roles, { format = "flac", model = "", signal } = {}) {
  if (!track?.id || !track.file_path) throw new BankError("This song has no rekordbox track id/path; export the stick from rekordbox first.");
  const frames = Math.min(...ROLE_FILES.map((r) => Math.min(roles[r]?.[0]?.length || 0, roles[r]?.[1]?.length || 0)));
  if (!frames || frames < RATE / 10) throw new BankError("The separated audio is empty or too short.");
  const bundle = bundleName(`${track.id}\0${track.file_path}\0${model}\0${format}`);
  const rel = `CDJMODS/stems/${bundle}`;
  if (await existsDirectory(root, rel)) throw new BankError(`A bank folder named ${bundle} already exists; it was left untouched.`);
  await readIndex(root);                     // one that cannot be read stops it here, before the long work
  const pcm = {}, files = {};
  for (const role of ROLE_FILES) pcm[role] = pcm16(roles[role], frames);
  for (const role of ROLE_FILES) {
    signal?.throwIfAborted?.();
    if (format === "wav") {
      const header = wavHeader(frames);
      files[role] = { bytes: concat([header, new Uint8Array(pcm[role].buffer)]), pageTableSha256: hex(await sha256(header)) };
    } else {
      files[role] = await flacRole(pcm[role], frames);
    }
  }
  const dir = await directory(root, rel, true);
  let bytes = 0;
  try {
    for (const role of ROLE_FILES) {
      signal?.throwIfAborted?.();
      const name = `stems-sidecar-${role}.s16le.${format === "wav" ? "wav" : "pgz"}`;
      await writeFile(dir, name, files[role].bytes);
      bytes += files[role].bytes.length;
    }
    const manifest = {
      schema: "overcue-manifest/2", bundle, headroom: 1,
      runtime: { sample_rate: RATE, frames, latency_pad_frames: 0, source_timing_policy: "native" },
      roles: Object.fromEntries(ROLE_FILES.map((r) => [r, { loudness_gain: 1 }])),
      extendrr: { model, format, created_by: "ExtendRR Studio Stems" },
    };
    const manifestBytes = bytesOf(JSON.stringify(manifest));
    await writeFile(dir, "overcue-manifest.json", manifestBytes);
    bytes += manifestBytes.length;
    const entry = {
      bundle, file_path: track.file_path, frames, three_part: 2, page_bytes: PAGE_BYTES,
      sample_rate: RATE, page_codec: format === "wav" ? "wav-44k1" : "flac-44k1",
    };
    ROLE_KEYS.forEach((key, i) => { entry[`${key}_page_table_sha256`] = files[ROLE_FILES[i]].pageTableSha256; });
    const index = await readIndex(root);     // again: another tab or program may have added a song meanwhile
    index.tracks[String(track.id)] = entry;
    await writeIndex(root, index);
    return { bundle, bytes, frames, entry };
  } catch (error) {
    await directory(root, "CDJMODS/stems", false).then((d) => d.removeEntry(bundle, { recursive: true })).catch(() => {});
    throw error;
  }
}

export const __test = { u16, u32, be32, be64, flacPage };
