/* Minimal in-memory File System Access stand-in for writer tests. */
export class MemFile {
  constructor(name, bytes = new Uint8Array()) { this.name = name; this.bytes = bytes; this.kind = "file"; }
  async getFile() { const bytes = this.bytes; return { name: this.name, size: bytes.length, arrayBuffer: async () => bytes.slice().buffer }; }
  async createWritable({ keepExistingData = false } = {}) {
    let chunks = keepExistingData ? [this.bytes] : [];
    return {
      write: async (data) => { chunks.push(data instanceof Uint8Array ? data : new Uint8Array(data)); },
      close: async () => { this.bytes = chunks.length === 1 ? chunks[0] : new Uint8Array(chunks.reduce((n, c) => n + c.length, 0)); if (chunks.length > 1) { let at = 0; for (const c of chunks) { this.bytes.set(c, at); at += c.length; } } },
      abort: async () => {},
    };
  }
  async move(name) {
    if (this._parent) {
      this._parent.entries.delete(this._key);
      this._parent.entries.set(name, this);
      this._key = name;
    }
    this.name = name;
  }
}
export class MemDir {
  constructor(name = "") { this.name = name; this.entries = new Map(); this.kind = "directory"; }
  async getDirectoryHandle(name, { create = false } = {}) {
    let e = this.entries.get(name);
    if (!e && create) { e = new MemDir(name); this.entries.set(name, e); }
    if (!e || e.kind !== "directory") { const err = new Error(`no directory ${name}`); err.name = "NotFoundError"; throw err; }
    return e;
  }
  async getFileHandle(name, { create = false } = {}) {
    let e = this.entries.get(name);
    if (!e && create) { e = new MemFile(name); this.entries.set(name, e); }
    if (!e || e.kind !== "file") { const err = new Error(`no file ${name}`); err.name = "NotFoundError"; throw err; }
    e._parent = this; e._key = name;
    return e;
  }
  async removeEntry(name, { recursive = false } = {}) {
    if (!this.entries.delete(name)) { const err = new Error(`no entry ${name}`); err.name = "NotFoundError"; throw err; }
  }
  async *values() { yield* this.entries.values(); }
}
export function find(root, path) {
  let at = root;
  for (const part of path.split("/").filter(Boolean)) {
    at = at.entries.get(part);
    if (!at) return null;
  }
  return at;
}
export function textOf(file) { return new TextDecoder().decode(file.bytes); }
export function bytesOf(file) { return file.bytes; }