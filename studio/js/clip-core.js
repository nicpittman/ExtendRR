/*
 * ExtendRR Studio, clip page: the film code of ExtendRR (wasm/clip.wasm: the encoder of source/tools/clip and the player's own reader)
 * behind plain functions, and what goes with it: names, how much fits, loudness. No DOM; Node tests run it, js/clip-worker.js uses it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { filmCode } from "./clip-film.js";
export const WIDTH = 400, HEIGHT = 240, RATE = 20, SOUND_RATE = 44100;
export const MOST_BYTES = 24 * 1024 * 1024;               /* CLIP_MOST in clip_file.h; a test compares them */
/** Bytes a picture. The first number is what the encoder aims for on average. */
export const QUALITIES = [["normal", "Normal", 8500], ["better", "Better", 14000], ["small", "Small file", 5000]];

/** The longest clip of this quality, in whole seconds. Easy pictures take fewer bytes, so it may come out smaller. */
export const longest = (bytes, sound) => Math.floor((MOST_BYTES - 100000) / (RATE * bytes + (sound ? 45500 : 0)));

/** Seconds to begin with. Rickroll plays 30 of a clip with that name (CLIP_ROLL_MS in clip_int.h; a test compares them), others go round. */
export const suggested = (name) => (/^rickroll/i.test(name) ? 30 : 10);

/** A name that a stick's file system and the player's menu can take: as tools/clip/make_clip.py. */
export function plainName(text) {
  return String(text).replace(/[^A-Za-z0-9 _-]/g, " ").replace(/\s+/g, " ").trim().slice(0, 23).trim() || "clip";
}

/** What of a picture w x h is drawn where on the 400 x 240 of the player. fit: auto (fill while at most 15 % is lost), fill, bars. */
export function place(w, h, fit) {
  const lost = 1 - Math.min((w / h) / (WIDTH / HEIGHT), (WIDTH / HEIGHT) / (w / h));
  const fill = fit === "fill" || (fit === "auto" && lost <= .15);
  const scale = (fill ? Math.max : Math.min)(WIDTH / w, HEIGHT / h);
  return { x: (WIDTH - w * scale) / 2, y: (HEIGHT - h * scale) / 2, w: w * scale, h: h * scale, fill, lost: fill ? lost : 0 };
}

/** What became of the edges, in words: also when Automatic took the black bars, and what to choose then. */
export function framed(w, h, fit) {
  const p = place(w, h, fit), cut = `${Math.round(place(w, h, "fill").lost * 100)} %`;
  if (place(w, h, "fill").lost <= .01) return "";
  if (p.fill) return `${cut} is cropped at the edges`;
  return `The whole picture, with black bars ${p.x > 1 ? "at the sides" : "above and below"}${fit === "auto" ? `: to fill the screen, ${cut} would be cropped. Choose Shape: Fill the screen for that` : ""}`;
}

/** One gain for the whole sound: about -14 dB on average where it is loud, and no peak over -1.5 dB. left, right: Float32Array */
export function gainFor(left, right) {
  const block = Math.round(SOUND_RATE * .4), powers = [];
  let peak = 0;
  for (let at = 0; at < left.length; at += block) {
    let sum = 0;
    const end = Math.min(left.length, at + block);
    for (let i = at; i < end; i += 1) { sum += left[i] ** 2 + right[i] ** 2; peak = Math.max(peak, Math.abs(left[i]), Math.abs(right[i])); }
    powers.push(sum / (end - at));
  }
  const mean = (list) => list.reduce((a, b) => a + b, 0) / Math.max(1, list.length);
  const heard = powers.filter((p) => p > 1e-7), loud = mean(heard.filter((p) => p > mean(heard) / 10));
  if (!loud || !peak) return 1;
  return Math.max(.03, Math.min(10, 10 ** ((-14 + .7 - 10 * Math.log10(loud)) / 20), 10 ** (-1.5 / 20) / peak));
}
/** Two channels as the encoder takes them. */
export function toInt16(left, right, gain = 1) {
  const out = new Int16Array(left.length * 2);
  for (let i = 0; i < left.length; i += 1) {
    out[2 * i] = Math.max(-32768, Math.min(32767, Math.round(left[i] * gain * 32767)));
    out[2 * i + 1] = Math.max(-32768, Math.min(32767, Math.round(right[i] * gain * 32767)));
  }
  return out;
}

/** The film code. module: a WebAssembly.Module of wasm/clip.wasm */
export async function createClips(module) {
  const wasm = (await WebAssembly.instantiate(module, {})).exports;
  const bytes = (at, n) => new Uint8Array(wasm.memory.buffer, at, n);
  const text = () => { const all = bytes(wasm.text_at(), 96); return new TextDecoder().decode(all.slice(0, Math.max(0, all.indexOf(0)))); };
  const rgba = () => bytes(wasm.rgba_at(), WIDTH * HEIGHT * 4);
  const label = (name) => { const all = bytes(wasm.text_at(), 96); all.fill(0); all.set(new TextEncoder().encode(plainName(name)).slice(0, 95)); };
  return {
    ...filmCode({ wasm, bytes, text, rgba, label }),
    most: wasm.most(0),
    begin(target) { if (wasm.make_begin(target)) throw new Error("Not enough memory for a clip"); },
    /** pixels: 400 x 240 RGBA. Returns how it will look on the player, and the bytes so far */
    picture(pixels) {
      rgba().set(pixels);
      const size = wasm.make_picture();
      if (!size) throw new Error("The clip would be larger than 24 MB, the limit of the player. Choose a shorter part or Small file");
      return { size, pixels: rgba().slice() };
    },
    /** sound: Int16Array, left and right in turn, or null */
    end({ name = "clip", rate = RATE, sound = null }) {
      label(name);
      const frames = Math.min(sound ? sound.length >> 1 : 0, wasm.most(1));
      if (frames) new Int16Array(wasm.memory.buffer, wasm.pcm_at(), frames * 2).set(sound.subarray(0, frames * 2));
      const size = wasm.make_end(Math.round(rate * 100), frames);
      if (!size) throw new Error("The clip would be larger than 24 MB, the limit of the player. Choose a shorter part or Small file");
      return { file: bytes(wasm.file_at(), size).slice(), quality: wasm.make_quality() };
    },
    /** A finished file, read as the player reads it: every picture. Throws with the reason when the player would refuse it */
    open(file) {
      if (file.length > wasm.most(0)) throw new Error("it is larger than 24 MB, the limit of the player");
      bytes(wasm.file_at(), file.length).set(file);
      if (wasm.look_open(file.length)) throw new Error(text());
      return { name: text(), pictures: wasm.look_what(0), rate: wasm.look_what(1) / 100, channels: wasm.look_what(2), frames: wasm.look_what(3) };
    },
    show(n) { return wasm.look_picture(n) ? null : rgba().slice(); },
    sound() {
      const frames = wasm.look_sound(0, Math.min(wasm.look_what(3), wasm.most(1)));
      return new Int16Array(wasm.memory.buffer, wasm.pcm_at(), frames * 2).slice();
    },
  };
}
