/*
 * ExtendRR Studio, clip page: runs js/clip-core.js beside the page, so that the page stays quick while a clip is made.
 * One message in, one answer out, in order: { id, act, ... } -> { id, ... } or { id, error }.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { createClips } from "./clip-core.js";

const ready = WebAssembly.compileStreaming(fetch(new URL("../wasm/clip.wasm", import.meta.url))).then(createClips);
ready.catch(() => {});                                     /* each message reports it */

let film = null;
const ACTS = {
  ready: () => ({}),
  begin: (clips, { target }) => { clips.begin(target); return {}; },
  picture: (clips, { pixels }) => clips.picture(pixels),
  end: (clips, wish) => clips.end(wish),
  open: (clips, { file }) => { const facts = clips.open(file); return { facts, sound: facts.channels ? clips.sound() : null }; },
  show: (clips, { n }) => ({ n, pixels: clips.show(n) }),
  /* long films: sound stays here, a piece takes what belongs to it */
  filmBegin: (clips, wish) => { film = { sound: wish.sound, at: 0 }; clips.filmBegin({ ...wish, channels: wish.sound ? 2 : 0 }); return {}; },
  filmPicture: (clips, { pixels, last }) => {
    const { full, pixels: shown } = clips.filmPicture(pixels);
    const file = full || last ? clips.filmPiece((frames) => { const from = film.at; film.at += frames * 2; return film.sound.subarray(from, film.at); }) : null;
    return { pixels: shown, file };
  },
  filmEnd: (clips, { name }) => { film = null; return clips.filmEnd(name); },
  filmOpen: async (clips, { blob }) => ({ facts: await clips.filmOpen(blob) }),
};
addEventListener("message", async ({ data }) => {
  try {
    const answer = await ACTS[data.act](await ready, data);
    postMessage({ id: data.id, ...answer }, [answer.pixels?.buffer, answer.file?.buffer, answer.sound?.buffer].filter(Boolean));
  } catch (error) {
    postMessage({ id: data.id, error: error.message || String(error) });
  }
});
