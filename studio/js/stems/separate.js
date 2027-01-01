/* Browser decode + separation. All inference is local; model weights are fetched by
 * @audio/neural-separate from huggingface.co/audiojs (converted copies) and cached by the browser. */
import separate from "@audio/neural-separate";
import { RATE } from "./models.js";

export async function decodeFile(file) {
  const Ctx = globalThis.AudioContext || globalThis.webkitAudioContext;
  if (!Ctx) throw new Error("This browser cannot decode audio files.");
  const ctx = new Ctx({ sampleRate: RATE });
  try {
    const data = await file.arrayBuffer();
    const buffer = await ctx.decodeAudioData(data.slice(0));
    const channels = [];
    for (let c = 0; c < Math.min(2, buffer.numberOfChannels); c++) channels.push(buffer.getChannelData(c).slice());
    if (channels.length === 1) channels.push(channels[0].slice());
    return { channels, frames: buffer.length, sampleRate: buffer.sampleRate, duration: buffer.duration };
  } finally {
    await ctx.close?.();
  }
}

/** -> { vocal, drums, harmonics, full-mix } as [left, right] Float32Arrays. */
export async function separateChannels(channels, model, { device, wasmPaths } = {}) {
  const useDevice = device ?? (globalThis.navigator?.gpu ? "webgpu" : "wasm");
  const out = await separate(channels, {
    sampleRate: RATE,
    model,
    device: useDevice,
    wasmPaths,
  });
  const stems = out?.stems;
  if (!stems?.vocals || !stems?.drums || !stems?.bass || !stems?.other) throw new Error("The model returned an incomplete set of stems.");
  const frames = Math.min(
    channels[0].length,
    stems.vocals[0].length, stems.drums[0].length, stems.bass[0].length, stems.other[0].length,
  );
  const take = (a) => a.slice(0, frames);
  const harmonics = [0, 1].map((c) => {
    const x = new Float32Array(frames);
    for (let i = 0; i < frames; i++) x[i] = (stems.bass[c][i] || 0) + (stems.other[c][i] || 0);
    return x;
  });
  return {
    vocal: [take(stems.vocals[0]), take(stems.vocals[1])],
    drums: [take(stems.drums[0]), take(stems.drums[1])],
    harmonics,
    "full-mix": [take(channels[0]), take(channels[1])],
    frames,
    device: useDevice,
    residual: out.residual,
  };
}

export const __test = { takeChannels: (channels, frames) => channels.map((c) => c.slice(0, frames)) };