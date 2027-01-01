#!/usr/bin/env python3
"""read_session.py -- opens a telemetry file (ExtendRR_LOG/session-N.rrt) of ExtendRR. Python 3.8 or later, nothing else.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

    python3 read_session.py session-1.rrt              what is in it, in a few lines
    python3 read_session.py session-1.rrt --songs      the songs, with key, BPM and phrases
    python3 read_session.py session-1.rrt --csv out    all records as a table: ms, kind, deck, value and what it means

    from read_session import load
    s = load("session-1.rrt")
    s.records    [(ms, kind, deck, value), ...] in order of time
    s.songs      {number: Song}
    s.damage     [] when every checksum was right, else one sentence for each thing that was not

The file is described in src/mods/telemetry/FORMAT.md. It holds the names of your songs. Nothing here sends anything
anywhere or changes the file.
"""
import collections, csv, struct, sys, zlib

KINDS = {1: "KEY", 2: "KNOB", 3: "LOAD", 4: "STATE", 5: "PLACE", 6: "JUMP", 7: "TEMPO", 8: "BEAT", 9: "LOOP", 10: "TURN",
         11: "COLOR FX", 12: "BEAT FX", 13: "CURVES", 14: "NOTE", 15: "RATE"}
KNOBS = {1: "fader", 2: "TRIM", 3: "HI", 4: "MID", 5: "LOW", 6: "COLOR", 7: "cross fader", 8: "LEVEL/DEPTH", 9: "AUX",
         10: "headphone level", 11: "headphone mix", 12: "master level", 13: "mic HI", 14: "mic LOW"}
NOTES = {1: "places thinned out up to here", 2: "memory full, recording ended", 3: "keys lost", 4: "saved", 5: "switched off", 6: "switched on"}
STATES = ("playing", "loop", "slip", "sync", "master", "master tempo", "quantize")
PHRASES = ("", "intro", "up", "down", "verse", "bridge", "chorus", "outro", "full", "break", "build")
KEYS = {0x4101: "PLAY", 0x4102: "CUE", 0x4103: "SHIFT", 0x4104: "VINYL", 0x4107: "TEMPO RANGE", 0x4108: "MASTER TEMPO", 0x410a: "SYNC",
        0x410d: "LOOP IN", 0x410e: "LOOP OUT", 0x410f: "RELOOP", 0x4111: "MASTER", 0x4112: "HOT CUE", 0x4113: "BEAT LOOP",
        0x4114: "BEAT JUMP", 0x4115: "SLIP LOOP", 0x4117: "PAD 1", 0x4118: "PAD 2", 0x4119: "PAD 3", 0x411a: "PAD 4",
        0x411f: "SEARCH >>", 0x4120: "SEARCH <<", 0x4124: "DELETE", 0x4125: "MEMORY", 0x4206: "BROWSE KNOB", 0x4207: "BACK",
        0x420b: "TAG TRACK", 0x420e: "DECK SELECT", 0x4211: "TRACK >", 0x4212: "TRACK <", 0x4306: "JOG TOUCH", 0x430b: "TIME MODE",
        0x430c: "QUANTIZE", 0xc30c: "QUANTIZE", 0x4310: "LOAD", 0x4322: "CALL >", 0x4323: "CALL <", 0x0201: "REKORDBOX", 0x0202: "MIDI", 0x0203: "USB 1",
        0x0204: "USB 2", 0x0205: "INFO", 0x0208: "BROWSE", 0x0209: "TAG LIST", 0x020a: "MENU", 0x0401: "REC", 0x0409: "TRACK MARK",
        0x4407: "AUX SWITCH", 0x448b: "BEAT FX ON", 0x048c: "BEAT FX QUANTIZE", 0x448f: "BEAT FX TYPE",
        0x4490: "BEAT FX CHANNEL", 0x4491: "BEAT <", 0x4492: "BEAT >", 0x5020: "HEADPHONE CUE", 0x50a3: "FILTER", 0x50a4: "PITCH",
        0x50a5: "DUB ECHO", 0x50a6: "NOISE", 0x6017: "FADER CURVE", 0x0813: "MIC SWITCH", 0x8001: "POWER", 0x8002: "USB STOP"}
ACTIONS = ("press", "long", "release", "release after long")
MAX_CHUNK = 1 << 20                      # no chunk of ours is longer: a larger number is damage

Song = collections.namedtuple("Song", "number stick key bpm length_ms id file_sum phrases title artist file")
Session = collections.namedtuple("Session", "format id length_ms versions complete ended_full keys_lost thinned records songs damage")


def key_name(number):
    """0 = not known, 1..12 = 1A..12A, 13..24 = 1B..12B"""
    return "" if not 1 <= number <= 24 else f"{(number - 1) % 12 + 1}{'AB'[number > 12]}"


def _song(b):
    number, stick, key, bpm, n, length, ident, file_sum = struct.unpack_from("<HBBHHIII", b)
    at = 20 + 4 * n
    if at > len(b):
        raise ValueError("more phrases than there is room for")
    phrases = [(v & 0xffffff, v >> 24) for v in struct.unpack_from(f"<{n}I", b, 20)]
    texts = []
    for _ in range(3):
        k = b[at]
        if at + 1 + k > len(b):
            raise ValueError("a text is cut short")
        texts.append(b[at + 1:at + 1 + k].decode("utf-8", "replace"))
        at += 1 + k
    return Song(number, stick, key_name(key), bpm / 100, length, ident, file_sum, phrases, *texts)


def chunks(data, damage):
    """(name, content) of every chunk whose checksum is right. After damage: on to the next place that is one."""
    at, names = 0, (b"RRT1", b"SONG", b"EVTS", b"DONE")
    while at < len(data):
        good = False
        if at + 12 <= len(data):
            name, n = struct.unpack_from("<4sI", data, at)
            end = at + 8 + n
            good = n <= MAX_CHUNK and end + 4 <= len(data) and zlib.crc32(data[at:end]) == struct.unpack_from("<I", data, end)[0]
        if good:
            yield name.decode("latin-1"), data[at + 8:end]
            at = end + 4
            continue
        later = [p for p in (data.find(x, at + 1) for x in names) if p >= 0]
        to = min(later) if later else len(data)
        damage.append(f"{to - at} bytes from {at} on cannot be read")
        at = to


def parse(data):
    damage, head, songs, records, done = [], None, {}, [], False
    for name, b in chunks(data, damage):
        if name == "RRT1" and head is None:
            if len(b) < 28:
                raise ValueError("the first part of the file is too short")
            head = struct.unpack_from("<HHIIIIIHH", b)
            if head[0] != 1 or head[1] != 8:
                raise ValueError(f"version {head[0]} of the format: this reader knows version 1")
            versions = b[28:].decode("utf-8", "replace")
        elif name == "SONG":
            try:
                s = _song(b)
                songs[s.number] = s              # a second one with the same number knows more
            except (ValueError, struct.error, IndexError) as e:
                damage.append(f"a song: {e}")
        elif name == "EVTS":
            if len(b) % 8:
                damage.append("a part with records has an odd length")
            for ms, v in struct.iter_unpack("<II", b[:len(b) // 8 * 8]):
                records.append((ms, v & 31, v >> 5 & 7, v >> 8))
        elif name == "DONE":
            done = True
    if head is None:
        raise ValueError("not a telemetry file, or its first part is damaged")
    if not done:
        damage.append("the end is missing: it was not written completely")
    if len(records) != head[4]:
        damage.append(f"{len(records)} of {head[4]} records are there")
    return Session(head[0], head[2], head[3], versions, done, bool(head[8]), head[6], head[7], records, songs, damage)


def load(path):
    with open(path, "rb") as f:
        return parse(f.read())


def signed(v):
    return v - 65536 if v > 32767 else v


def meaning(kind, value, songs):
    """one record in words"""
    ab, c, a, bc = value & 0xffff, value >> 16, value & 0xff, value >> 8
    if kind == 1:
        return f"{KEYS.get(ab, f'key 0x{ab:04x}')} {ACTIONS[c & 15] if c & 15 < 4 else c & 15}"
    if kind == 2:
        return f"{KNOBS.get(a, a)} {bc / 10:.1f} %"
    if kind == 3:
        return "empty" if not ab else songs[ab].title or songs[ab].file if ab in songs else f"song {ab}"
    if kind == 4:
        return ", ".join([s for i, s in enumerate(STATES) if value >> i & 1] + [f"range {(6, 10, 16, 'WIDE')[value >> 8 & 3]}"])
    if kind in (5, 6):
        return f"{value // 60000}:{value // 1000 % 60:02d}.{value % 1000:03d}"
    if kind == 7:
        return f"{value / 100:.2f} BPM"
    if kind == 8:
        return f"{signed(ab) / 1000:+.3f} beat" + ("" if c & 1 else " (loop or slip)")
    if kind == 9:
        return f"{value} ms"
    if kind == 10:
        return f"{signed(ab):+d} {('jog', 'jog touched', 'browse knob')[min(c, 2)]}"
    if kind == 11:
        return f"{('off', 'filter', 'noise', 'dub echo', 'pitch')[a] if a < 5 else a}" + (f", bank {value >> 8 & 0xff}" if value >> 8 else "")
    if kind == 12:
        return f"type {a}, {'on' if value >> 8 & 1 else 'off'}"
    if kind == 13:
        return f"fader curve {value & 15}, cross fader curve {value >> 4 & 15}, sides {value >> 8 & 3} and {value >> 12 & 3}"
    if kind == 14:
        return NOTES.get(a, f"note {a}") + (f": {bc}" if bc else "")
    if kind == 15:
        return f"{signed(ab) / 100:+.2f} %"
    return str(value)


def main(args):
    if not args or args[0] in ("-h", "--help"):
        print(__doc__)
        return 0
    try:
        s = load(args[0])
    except (OSError, ValueError) as e:
        print(f"{args[0]}: {e}")
        return 1
    if len(args) == 3 and args[1] == "--csv":
        with open(args[2], "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(("ms", "kind", "deck", "value", "meaning"))
            for ms, kind, deck, value in s.records:
                w.writerow((ms, KINDS.get(kind, kind), deck or "", value, meaning(kind, value, s.songs)))
    if args[1:] == ["--songs"]:
        for x in s.songs.values():
            parts = ", ".join(f"{PHRASES[k] if k < len(PHRASES) else k} {ms // 60000}:{ms // 1000 % 60:02d}" for ms, k in x.phrases)
            print(f"{x.number:4}  {x.artist} - {x.title or x.file}  {x.key} {x.bpm:.2f}  {parts}")
        return 0
    minutes = s.length_ms / 60000
    print(f"{minutes:.1f} minutes, {len(s.records)} records, {len(s.songs)} songs, {s.versions}, session {s.id:08x}")
    for kind, n in sorted(collections.Counter(r[1] for r in s.records).items()):
        print(f"  {KINDS.get(kind, f'kind {kind}'):9} {n:7}")
    if s.thinned:
        print(f"  places and turns were thinned out {s.thinned} times to make room")
    if s.ended_full:
        print("  recording ended before the session did: the memory was full")
    if s.keys_lost:
        print(f"  {s.keys_lost} keys came too fast and are missing")
    for d in s.damage:
        print("  damaged:", d)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
