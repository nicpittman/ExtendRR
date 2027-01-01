/*
 * ExtendRR Studio, set video: asks a worker (worker.js) and gives its answers back as promises.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
export class Work {
  constructor() { this.id = 0; this.open = new Map(); this.worker = null; }
  #start() {
    this.worker = new Worker(new URL("./worker.js", import.meta.url), { type: "module" });
    this.worker.onmessage = ({ data }) => {
      const w = this.open.get(data.id); if (!w) return;
      if (data.news) { w.tell?.(data.news); return; }
      this.open.delete(data.id);
      if (data.fault) w.no(new Error(data.fault)); else w.yes(data.answer);
    };
    this.worker.onerror = (event) => { event.preventDefault(); this.end(event.message || "The background task of this page did not start."); };
  }
  /** tell(news): what comes before the answer. */
  ask(what, more = {}, tell = null) {
    if (!this.worker) this.#start();
    const id = ++this.id;
    return new Promise((yes, no) => { this.open.set(id, { yes, no, tell }); this.worker.postMessage({ id, what, ...more }); });
  }
  /** It ends by itself, cleanly: an unfinished file is taken away. */
  stop() { this.worker?.postMessage({ what: "stop" }); }
  /** At once, whatever it does. */
  end(why = "stopped") { this.worker?.terminate(); this.worker = null; const all = [...this.open.values()]; this.open.clear(); for (const w of all) w.no(new Error(why)); }
}
