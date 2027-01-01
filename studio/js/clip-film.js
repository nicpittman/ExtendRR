/*
 * ExtendRR Studio, clip page: long films for the Movie list (NAME.rrmovie). The film code itself is C (wasm/clip/movie_web.c); this is what
 * the page and the worker need around it. A film comes in pieces of two seconds and is put together as a Blob, which the browser may
 * keep on the disk. No DOM; Node tests run it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
export const FOUR_GB = 2 ** 32 - 1;                        /* a stick with FAT32 holds no larger file */
/** The longest film this page makes, in seconds: it takes about 2.5 times as long. */
export const PAGE_MOST = 15 * 60;
/** A browser can only read all the sound of a video at once, 21 MB of memory a minute: from a longer video than this the film is silent. */
export const SOUND_VIDEO = 20 * 60;
export const COMMAND = "python3 source/tools/clip/make_clip.py --movie";

/** Bytes a film has at most, about: pictures and their places, the sound at 4 bits a sample, the heads. As make_movie.py. */
export const filmSize = (seconds, rate, bytes, sound) => Math.round(seconds * (rate * (bytes + 8) + (sound ? 44500 : 0)) + 200);
/** Whole seconds of film that fit in 4 GB. */
export const filmMost = (rate, bytes, sound) => Math.floor(FOUR_GB * .98 / filmSize(1, rate, bytes, sound));
export const sizeText = (bytes) => (bytes >= 1e9 ? `${(bytes / 1e9).toFixed(2)} GB` : `${Math.max(1, Math.round(bytes / 1e6))} MB`);
export function longText(seconds) {
  const s = Math.round(seconds), m = Math.round(s / 60);
  return s < 60 ? `${s} seconds` : m < 60 ? `${m} ${m === 1 ? "minute" : "minutes"}` : `${Math.floor(m / 60)} h ${String(m % 60).padStart(2, "0")} min`;
}

/** Part of createClips (js/clip-core.js). io: wasm, bytes(at, n), text(), rgba(), label(name) */
export function filmCode({ wasm, bytes, text, rgba, label }) {
  const refuse = (rc) => { if (rc) throw new Error(text()); };
  const head = () => bytes(wasm.film_head_at(), 96);
  const large = "The film would be larger than 4 GB, the largest file on a FAT32 stick. Choose a shorter part or Small file";
  return {
    filmBegin({ target, rate, channels }) { if (wasm.film_begin(target, Math.round(rate * 100), channels)) throw new Error("Not enough memory for a film"); },
    /** pixels: 400 x 240 RGBA. full: that piece has all its pictures, filmPiece now */
    filmPicture(pixels) { rgba().set(pixels); const full = wasm.film_picture() === 1; return { full, pixels: rgba().slice() }; },
    /** Ends the piece. sound(frames): Int16Array, left and right in turn, of the next frames; may be shorter. Returns its bytes */
    filmPiece(sound) {
      const frames = wasm.film_wants();
      if (frames < 0) return null;
      if (frames) { const to = new Int16Array(wasm.memory.buffer, wasm.pcm_at(), frames * 2); to.fill(0); to.set(sound(frames).subarray(0, frames * 2)); }
      const size = wasm.film_piece();
      if (!size) throw new Error(large);
      return bytes(wasm.film_at(), size).slice();
    },
    /** The film is head, all the pieces, list */
    filmEnd(name) {
      label(name);
      const size = wasm.film_end();
      if (!size) throw new Error(large);
      return { head: head().slice(), list: bytes(wasm.film_at(), size).slice(), quality: wasm.film_quality() };
    },
    /** Reads a finished film (a Blob) as the player does, every picture of it. Throws with the reason when the player would refuse it */
    async filmOpen(blob, each = () => {}) {
      const part = async (from, to) => new Uint8Array(await blob.slice(from, to).arrayBuffer()), what = (n) => wasm.film_what(n);
      const first = await part(0, 96);
      head().fill(0); head().set(first); refuse(wasm.film_look(blob.size));
      const list = await part(what(5), blob.size);
      bytes(wasm.file_at(), list.length).set(list); refuse(wasm.film_look_list());
      const facts = { name: text(), pictures: what(0), rate: what(1) / 100, channels: what(2), seconds: what(3) / 44100, pieces: what(4), size: blob.size };
      for (let i = 0; i < facts.pieces; i += 1) {
        const from = wasm.film_from(i), to = wasm.film_from(i + 1), piece = await part(from, to);
        bytes(wasm.file_at(), piece.length).set(piece); refuse(wasm.film_look_piece(i, piece.length));
        each((i + 1) / facts.pieces);
      }
      return facts;
    },
  };
}
