/*
 * ExtendRR Studio, clip page: takes a piece of a video apart with the browser's own decoders (<video>, Web Audio) and hands it to
 * js/clip-worker.js, which makes the clip. Each picture is looked up by its time, so none is missed when the computer is slow.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { HEIGHT, MOST_BYTES, RATE, SOUND_RATE, WIDTH, gainFor, place, toInt16 } from "./clip-core.js";
import { SOUND_VIDEO } from "./clip-film.js";

const SOUND_FILE = 700e6;                                  /* the browser reads the whole file for its sound: larger ones stay silent */
const CANNOT = "This browser cannot play this video. MP4 with H.264 works in most browsers; source/tools/clip/make_clip.py reads every format that ffmpeg supports.";

/** Waits for one event of a media element, or for what goes wrong. */
const once = (element, good, ms = 15000) => new Promise((resolve, reject) => {
  const end = (act) => (value) => { clearTimeout(timer); element.removeEventListener(good, yes); element.removeEventListener("error", no); act(value); };
  const yes = end(resolve), no = end(() => reject(new Error(CANNOT))), timer = setTimeout(end(() => reject(new Error("The video does not load. Try another file"))), ms);
  element.addEventListener(good, yes); element.addEventListener("error", no);
});

/** A video that is open: .seconds .width .height .picture(at, fit) .sound(from, seconds) .close() */
export async function openVideo(blob) {
  const film = document.createElement("video"), url = URL.createObjectURL(blob);
  film.muted = true; film.playsInline = true; film.preload = "auto";
  const canvas = document.createElement("canvas"); canvas.width = WIDTH; canvas.height = HEIGHT;
  const pen = canvas.getContext("2d", { willReadFrequently: true });
  const close = () => { film.removeAttribute("src"); film.load(); URL.revokeObjectURL(url); };
  try {
    const loaded = once(film, "loadeddata"); film.src = url; await loaded;
    if (!film.videoWidth) throw new Error("This file has only sound, no picture");
    if (!Number.isFinite(film.duration)) { const found = once(film, "durationchange"); film.currentTime = 1e7; await found; }      /* a recording of a browser does not say how long it is */
    if (!(film.duration >= .1) || !Number.isFinite(film.duration)) throw new Error("This video has no length information. Save it as MP4 first");
  } catch (error) { close(); throw error; }
  let turn = Promise.resolve();
  const picture = async (at, fit) => {
    const to = Math.min(at + .001, film.duration - .001);
    if (Math.abs(film.currentTime - to) > .0005) { const there = once(film, "seeked"); film.currentTime = to; await there; }
    const p = place(film.videoWidth, film.videoHeight, fit);
    pen.imageSmoothingEnabled = true; pen.imageSmoothingQuality = "high";
    pen.fillStyle = "#000"; pen.fillRect(0, 0, WIDTH, HEIGHT); pen.drawImage(film, p.x, p.y, p.w, p.h);
    return { image: pen.getImageData(0, 0, WIDTH, HEIGHT), lost: p.lost };
  };
  return {
    seconds: film.duration, width: film.videoWidth, height: film.videoHeight, close,
    picture(at, fit) { const mine = turn.then(() => picture(at, fit)); turn = mine.catch(() => {}); return mine; },      /* one after the other: there is one <video> */
    /** Int16Array, left and right in turn; null = it has none, or the browser can not read it */
    async sound(from, seconds) {
      if (blob.size > SOUND_FILE) return null;
      try {
        const all = await new OfflineAudioContext(2, 1, SOUND_RATE).decodeAudioData(await blob.arrayBuffer());
        const first = Math.round(from * SOUND_RATE), last = Math.min(all.length, first + Math.round(seconds * SOUND_RATE));
        const side = (n) => all.getChannelData(Math.min(n, all.numberOfChannels - 1)).subarray(first, last), left = side(0), right = side(1);
        return left.length ? toInt16(left, right, gainFor(left, right)) : null;
      } catch { return null; }
    },
  };
}

/** The worker with the film code, one question at a time. */
export class Maker {
  constructor() {
    this.most = MOST_BYTES; this.asked = new Map(); this.count = 0;
    this.worker = new Worker(new URL("./clip-worker.js", import.meta.url), { type: "module" });
    this.worker.addEventListener("message", ({ data }) => { const { resolve, reject } = this.asked.get(data.id); this.asked.delete(data.id); if (data.error) reject(new Error(data.error)); else resolve(data); });
    this.worker.addEventListener("error", () => { for (const { reject } of this.asked.values()) reject(new Error("The clip tool stopped. Reload the page")); this.asked.clear(); });
  }
  ask(act, more = {}, give = []) {
    return new Promise((resolve, reject) => { const id = this.count += 1; this.asked.set(id, { resolve, reject }); this.worker.postMessage({ id, act, ...more }, give); });
  }
  /** wish: from, seconds, fit, bytes, sound, name. each(done 0..1, pixels as the player will show them) may throw to stop. */
  async make(video, wish, each) {
    const count = Math.max(1, Math.round(wish.seconds * RATE));
    const sound = wish.sound ? await video.sound(wish.from, wish.seconds) : null;
    await this.ask("begin", { target: wish.bytes });
    let next = video.picture(wish.from, wish.fit);
    for (let n = 0; n < count; n += 1) {
      const { image } = await next;
      if (n + 1 < count) { next = video.picture(wish.from + (n + 1) / RATE, wish.fit); next.catch(() => {}); }      /* looked up while this one is made */
      const { pixels } = await this.ask("picture", { pixels: image.data });
      each((n + 1) / count, pixels);
    }
    const made = await this.ask("end", { name: wish.name, rate: RATE, sound });
    return { ...made, note: wish.sound && !sound ? "The clip is ready, but silent: this browser cannot read the sound of the video." : "" };
  }
  /** The same for a long film. Its pieces go into Blobs as they come, so that memory does not grow with it. Returns { blob, quality, note } */
  async makeFilm(video, wish, each) {
    const count = Math.max(1, Math.round(wish.seconds * RATE)), parts = [];
    const sound = wish.sound && video.seconds <= SOUND_VIDEO ? await video.sound(wish.from, wish.seconds) : null;
    await this.ask("filmBegin", { target: wish.bytes, rate: RATE, sound }, sound ? [sound.buffer] : []);
    let next = video.picture(wish.from, wish.fit);
    for (let n = 0; n < count; n += 1) {
      const { image } = await next;
      if (n + 1 < count) { next = video.picture(wish.from + (n + 1) / RATE, wish.fit); next.catch(() => {}); }
      const { pixels, file } = await this.ask("filmPicture", { pixels: image.data, last: n + 1 === count });
      if (file) parts.push(new Blob([file]));
      each((n + 1) / count, pixels);
    }
    const { head, list, quality } = await this.ask("filmEnd", { name: wish.name });
    return { blob: new Blob([head, ...parts, list], { type: "application/octet-stream" }), quality, note: wish.sound && !sound ? "The film is ready, but silent: this browser cannot read the sound of the video. source/tools/clip/make_clip.py --movie can." : "" };
  }
}
