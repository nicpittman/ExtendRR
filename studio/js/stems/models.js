/* Stems model catalogue. Only models with an explicit weight licence, and with a hosted
 * address in @audio/neural-separate, are offered (tests/stems/models.test.js).
 * Code and weights are different grants; the source links are part of the product. */
export const MODELS = [
  {
    id: "scnet",
    name: "SCNet",
    detail: "Fast, four stems, about 13 MB",
    downloadMB: 13,
    stems: ["vocals", "drums", "bass", "other"],
    license: "MIT",
    author: "starrytong / SCNet",
    source: "https://github.com/starrytong/SCNet",
    weightEvidence: "https://github.com/starrytong/SCNet/issues/35",
    quality: "Good general-purpose four-stem separation",
    memoryMB: 3000,
    recommended: true,
  },
  {
    id: "scnet-large",
    name: "SCNet Large",
    detail: "Better quality, four stems, about 45 MB",
    downloadMB: 45,
    stems: ["vocals", "drums", "bass", "other"],
    license: "MIT",
    author: "starrytong / SCNet",
    source: "https://github.com/starrytong/SCNet",
    weightEvidence: "https://github.com/starrytong/SCNet/issues/35",
    quality: "Higher quality; slower and uses more memory",
    memoryMB: 4600,
  },
];

export const MODEL_NOTES = [
  "The model is downloaded from huggingface.co on first use: a converted copy that the makers of the separation library (audiojs) keep there. Studio does not bundle it.",
  "Code and weights have separate licences. The author of SCNet put the weights under the MIT licence and allows converted copies.",
  "HTDemucs/Demucs weights are not in this catalogue: the author restricted them to scientific/research use.",
  "These models were trained on the MUSDB18-HQ songs. The licence of the weights says nothing about the rights to those songs.",
];

export const RATE = 44100;
export const PAGE_BYTES = 131072;
export const PAGE_FRAMES = PAGE_BYTES / 4;
export const ROLE_FILES = ["vocal", "drums", "harmonics", "full-mix"];
export const ROLE_KEYS = ["vocal", "drums", "harmonics", "full_mix"];

/** A conservative planning estimate. WAV is exact; FLAC depends on the music. */
export function estimateOutput(seconds, format) {
  const frames = Math.max(0, Math.round(Number(seconds) || 0) * RATE);
  const raw = frames * 4 * 4; // four roles, stereo s16
  if (format === "wav") return { bytes: raw + ROLE_FILES.length * 44, low: raw + 176, high: raw + 176, frames };
  const pages = Math.ceil(frames / PAGE_FRAMES);
  const overhead = ROLE_FILES.length * (24 + 48 * pages);
  const bytes = Math.round(raw * 0.52 + overhead);
  return { bytes, low: Math.round(raw * 0.35 + overhead), high: Math.round(raw * 0.65 + overhead), frames };
}

export function formatBytes(n) {
  if (!Number.isFinite(n) || n < 0) return "-";
  const units = ["B", "KB", "MB", "GB", "TB"];
  let v = n, i = 0;
  while (v >= 1000 && i < units.length - 1) { v /= 1000; i++; }
  return `${v >= 10 || i === 0 ? v.toFixed(0) : v.toFixed(1)} ${units[i]}`;
}

export function modelById(id) { return MODELS.find((m) => m.id === id); }