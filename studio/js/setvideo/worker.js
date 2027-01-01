/*
 * ExtendRR Studio, set video: the work beside the page. "listen": reads the whole recording once and gives its bands, "beats": the beat of
 * each song, "begin": where the recording begins in a session, "make": the film. js/setvideo/page.js asks. Nothing goes over the network.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { findBeginning } from "./align.js";
import { Bands, PER_SECOND, overview } from "./bands.js";
import { findBeat } from "./beat.js";
import { makeFilm } from "./make.js";
import { fromSession } from "./session.js";
import { openSound } from "./sound.js";
import { Vj, stretches } from "./vj.js";

let bands = null, stop = false;

const DO = {
  async listen({ blob }, tell) {
    const sound = await openSound(blob), of = new Bands(sound.rate), parts = []; let made = 0, said = 0, waiting = [];
    tell({ kind: sound.kind, rate: sound.rate, channels: sound.channels, seconds: sound.frames / sound.rate });
    for await (const { at, planes } of sound.pieces()) {
      if (stop) throw new Error("stopped");
      const some = of.push(planes); parts.push(some); waiting.push(some); made += some.length;
      if (performance.now() - said > 300) { said = performance.now(); tell({ heard: (at + planes[0].length) / sound.rate, seconds: sound.frames / sound.rate, bands: joined(waiting) }); waiting = []; }
    }
    if (!made) throw new Error("There is no sound in this file.");
    bands = joined(parts);
    return { bands: bands.slice(), seconds: sound.frames / sound.rate };
  },
  /** songs as the film has them -> the beat of each, or null */
  beats({ film }) { return stretches(film, bands.length / 3).map((p, i) => findBeat(bands, p.from, Math.min(p.to, p.from + 1200 * PER_SECOND), film.songs[i].bpm)); },
  begin({ session, log, seconds, file }) { const { from, how, sure } = findBeginning(fromSession(session, log), bands, seconds, file); return { from, how, sure }; },
  async make({ blob, film, beats, given, handle, scenes, image }, tell) {
    const vj = film.ground === "vj" ? await Vj.load(scenes) : null;
    vj?.hear(film, given, beats);
    const to = await handle.createWritable(), parts = { vj, image, bands: given, wave: overview(given, 1200) };
    try {
      const made = await makeFilm({ blob, film, parts, write: (position, data) => to.write({ type: "write", position, data }), told: tell, stopped: () => stop });
      await to.close();
      return made;
    } catch (error) { await to.abort().catch(() => {}); throw error; }
  },
};
function joined(list) { const all = new Uint8Array(list.reduce((n, b) => n + b.length, 0)); let at = 0; for (const b of list) { all.set(b, at); at += b.length; } return all; }

self.onmessage = async ({ data: { id, what, ...rest } }) => {
  if (what === "stop") { stop = true; return; }
  stop = false;
  try { self.postMessage({ id, answer: await DO[what](rest, (news) => self.postMessage({ id, news })) }); }
  catch (error) { self.postMessage({ id, fault: error.name === "QuotaExceededError" ? "There is not enough space on the disk. No file was made." : error.message }); }
};
