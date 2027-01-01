/*
 * ExtendRR Studio, set video: makes the file. Picture after picture is drawn and goes to the browser's own H.264 encoder, the sound of
 * the recording to its AAC encoder, and both to the disk at once. Runs in a worker, so that it goes on when the page is not in front.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { Mp4Writer, roomFor } from "./mp4.js";
import { SHAPES } from "./looks.js";
import { Painter } from "./paint.js";
import { planAt } from "./plan.js";
import { openSound } from "./sound.js";

export const FPS = 30, SOUND_BITS = [320000, 256000, 192000, 128000];
export const PICTURE_BITS = { good: 8e6, small: 4e6 };
const KEY_EVERY = 2 * FPS, HELD = 4 << 20, QUEUE = 12;

const videoConfig = (shape, bits) => ({ codec: "avc1.640028", width: SHAPES[shape].w, height: SHAPES[shape].h, bitrate: bits, framerate: FPS, latencyMode: "quality", bitrateMode: "variable", avc: { format: "avc" } });
/** The first of these this browser can do, or null. */
async function soundConfig(rate) {
  for (const bitrate of SOUND_BITS) { const config = { codec: "mp4a.40.2", sampleRate: rate, numberOfChannels: 2, bitrate }; if ((await AudioEncoder.isConfigSupported(config).catch(() => ({}))).supported) return config; }
  return null;
}
/**
 * How many samples later than it went in the sound comes out of this encoder: its run-up, which the file has to say (2112 on a Mac). A short
 * swell goes through it and through the browser's decoder. 0 when that cannot be measured.
 */
async function runUp(config) {
  const n = 16384, middle = 8192, data = new Float32Array(2 * n), out = []; let facts = null, fault = null;
  for (let i = 0; i < n; i++) data[i] = data[n + i] = 0.8 * Math.exp(-(((i - middle) / 60) ** 2)) * Math.cos((i - middle) / 9);
  try {
    const chunks = [], coder = new AudioEncoder({ error: (e) => { fault = e; }, output: (chunk, more) => { facts ??= more?.decoderConfig ?? null; chunks.push(chunk); } });
    coder.configure(config); const piece = new AudioData({ format: "f32-planar", sampleRate: config.sampleRate, numberOfFrames: n, numberOfChannels: 2, timestamp: 0, data }); coder.encode(piece); piece.close(); await coder.flush(); coder.close();
    const decoder = new AudioDecoder({ error: (e) => { fault = e; }, output: (d) => { const p = new Float32Array(d.numberOfFrames); d.copyTo(p, { planeIndex: 0, format: "f32-planar" }); out.push(...p); d.close(); } });
    decoder.configure(facts); for (const chunk of chunks) decoder.decode(chunk); await decoder.flush(); decoder.close();
  } catch (error) { fault = error; }
  let best = 0, at = middle;
  for (let i = 0; i < out.length; i++) if (out[i] > best) { best = out[i]; at = i; }
  return fault || best < 0.3 || at < middle || at > middle + 5000 ? 0 : at - middle;
}
/** What is missing in this browser, in words, or "" when all is there. */
export async function missing(shape = "wide", rate = 44100) {
  if (typeof VideoEncoder === "undefined" || typeof AudioEncoder === "undefined" || typeof OffscreenCanvas === "undefined") return "This browser cannot make video files (it has no WebCodecs). Use Chrome or Edge on a computer.";
  if (!(await VideoEncoder.isConfigSupported(videoConfig(shape, 8e6)).catch(() => ({}))).supported) return "This browser has no H.264 encoder for this size. Use Chrome or Edge on a computer.";
  if (!(await soundConfig(rate))) return "This browser has no AAC encoder. Use Chrome or Edge on a Mac or on Windows.";
  return "";
}
/** About how large the file will be, in bytes. */
export const sizeOf = (seconds, quality) => Math.round((seconds * (PICTURE_BITS[quality] + SOUND_BITS[0])) / 8 * 1.01);

const copyOf = (facts) => (ArrayBuffer.isView(facts) ? new Uint8Array(facts.buffer, facts.byteOffset, facts.byteLength) : new Uint8Array(facts)).slice();
/** A piece out of the middle of a set comes in and goes out softly: 0 to 1 at a sample of `of`. */
const soft = (i, of, rate) => Math.min(1, (i + 1) / (0.4 * rate), (of - i) / (1.8 * rate));

/** The colour facts of the encoder in numbers of the file format. */
const COLOUR = { bt709: 1, bt470bg: 5, smpte170m: 6, rgb: 0, "iec61966-2-1": 13, "bt2020-ncl": 9 };

/**
 * blob: the recording. film: as in plan.js, with shape, quality and from, until (seconds). parts: { vj (Vj that has heard), image, wave, bands }.
 * write(position, bytes). told({ done, of (pictures), seconds }) about four times a second; stopped() true ends it with an Error "stopped".
 */
export async function makeFilm({ blob, film, parts, write, told = () => {}, stopped = () => false }) {
  const sound = await openSound(blob), begin = film.begin ?? 0, until = film.until ?? film.length, pictures = Math.max(1, Math.round((until - begin) * FPS)), samples = Math.round((pictures / FPS) * sound.rate);
  const { w, h } = SHAPES[film.shape], canvas = new OffscreenCanvas(w, h), painter = new Painter(canvas.getContext("2d", { alpha: false }), w, film.shape, film.look);
  const aac = await soundConfig(sound.rate), config = videoConfig(film.shape, PICTURE_BITS[film.quality]);
  const writer = new Mp4Writer(write, { title: [film.dj, film.name].filter(Boolean).join(" - "), room: roomFor({ pictures, sounds: Math.ceil(samples / 1024) + 8, seconds: pictures / FPS + 2 }),
    video: { codec: "avc", timescale: FPS * 1000, width: w, height: h, facts: null }, audio: { codec: "aac", timescale: sound.rate, rate: sound.rate, channels: 2, bits: aac.bitrate, facts: null, play: samples, skip: await runUp(aac) } });
  let fault = null, wake = null, lastStamp = -1;
  const failed = (what) => (error) => { fault ??= new Error(`${what}: ${error.message}`); wake?.(); };
  const pictureCoder = new VideoEncoder({ error: failed("The browser's video encoder stopped"), output: (chunk, more) => {
    const { decoderConfig: d } = more ?? {}, bytes = new Uint8Array(chunk.byteLength);
    if (d?.description) { writer.video.facts ??= copyOf(d.description); const c = d.colorSpace; if (c?.matrix) writer.video.colour = [COLOUR[c.primaries] ?? 1, COLOUR[c.transfer] ?? 1, COLOUR[c.matrix] ?? 1, c.fullRange === true]; }
    if (chunk.timestamp <= lastStamp) fault ??= new Error("The browser's video encoder changed the order of the pictures.");
    lastStamp = chunk.timestamp; chunk.copyTo(bytes); writer.add("video", bytes, { key: chunk.type === "key", ticks: 1000 }); wake?.();
  } });
  const soundCoder = new AudioEncoder({ error: failed("The browser's sound encoder stopped"), output: (chunk, more) => {
    const d = more?.decoderConfig, bytes = new Uint8Array(chunk.byteLength);
    if (d?.description) writer.audio.facts ??= copyOf(d.description);
    chunk.copyTo(bytes); writer.add("audio", bytes, { ticks: 1024 }); wake?.();
  } });
  const source = sound.pieces(Math.round(begin * sound.rate)), offset = Math.round(begin * sound.rate);
  let heard = 0, over = false;
  /** Sound up to this sample of the film. */
  const feed = async (to) => {
    while (heard < to && !over) {
      const { value, done } = await source.next();
      if (done) { over = true; break; }
      const n = Math.min(value.planes[0].length, samples - heard), step = sound.rate;
      for (let i = 0; i < n; i += step) {
        const some = Math.min(step, n - i), data = new Float32Array(some * 2);
        data.set(value.planes[0].subarray(i, i + some)); data.set(value.planes[1].subarray(i, i + some), some);
        if (film.short) for (let k = 0; k < some; k++) { const by = soft(value.at - offset + i + k, samples, sound.rate); if (by < 1) { data[k] *= by; data[some + k] *= by; } }
        const piece = new AudioData({ format: "f32-planar", sampleRate: sound.rate, numberOfFrames: some, numberOfChannels: 2, timestamp: Math.round(((value.at - offset + i) * 1e6) / sound.rate), data });
        soundCoder.encode(piece); piece.close();
      }
      heard = value.at - offset + n;
      if (heard >= samples) over = true;
    }
  };
  const check = () => { if (fault) throw fault; if (stopped()) throw new Error("stopped"); };
  try {
    pictureCoder.configure(config); soundCoder.configure(aac);
    await writer.begin();
    const began = performance.now(); let said = 0;
    for (let n = 0; n < pictures; n++) {
      if (n % FPS === 0) await feed(Math.min(samples, (n / FPS + 2) * sound.rate));
      const t = begin + n / FPS, pixels = film.ground === "vj" && parts.vj ? parts.vj.picture(film, t, film.scene) : null;
      painter.draw(film, planAt(film, t), { vj: pixels, image: parts.image, wave: parts.wave, bands: parts.bands });
      const frame = new VideoFrame(canvas, { timestamp: Math.round((n * 1e6) / FPS), duration: Math.round(1e6 / FPS), alpha: "discard" });
      pictureCoder.encode(frame, { keyFrame: n % KEY_EVERY === 0 }); frame.close();
      while (pictureCoder.encodeQueueSize > QUEUE && !fault) await new Promise((resolve) => { wake = resolve; pictureCoder.addEventListener("dequeue", resolve, { once: true }); });
      if (writer.held > HELD) await writer.flush();
      const now = performance.now();
      if (now - said > 250) { said = now; check(); told({ done: n + 1, of: pictures, seconds: (now - began) / 1000 }); await new Promise((resolve) => setTimeout(resolve)); }
    }
    await feed(samples);
    await Promise.all([pictureCoder.flush(), soundCoder.flush()]);
    check();
    if (writer.video.sizes.length !== pictures) throw new Error(`The browser's encoder left out ${pictures - writer.video.sizes.length} pictures.`);
    const bytes = await writer.end();
    return { bytes, pictures, seconds: pictures / FPS, took: (performance.now() - began) / 1000, sound: aac.bitrate, skip: writer.audio.skip };
  } finally {
    source.return?.();
    for (const coder of [pictureCoder, soundCoder]) if (coder.state !== "closed") coder.close();
  }
}
