"""telemetry_reader_test.py -- ExtendRR: tools/telemetry/read_session.py against a file the recorder wrote.

Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).

usage: telemetry_reader_test.py <file.rrt> <want.csv> <songs> <damage 0|1>   Exit 0 = all right. Started by
tests/host_telemetry_test.c, whose own list of the records is want.csv: ms, kind, deck, value.
damage 1: also cut at every length and with one byte changed everywhere. The rule: what the reader then still gives
was in the file, in order, and it says that something is wrong.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "telemetry"))
from read_session import load, parse, meaning


def fail(text):
    print("     reader:", text)
    sys.exit(1)


path, want, songs, damage = sys.argv[1], [tuple(map(int, l.split(","))) for l in open(sys.argv[2])], int(sys.argv[3]), sys.argv[4] == "1"
s = load(path)
if s.records != want:
    fail(f"{len(s.records)} records, expected {len(want)}")
if s.damage or not s.complete or len(s.songs) != songs:
    fail(f"damage {s.damage}, {len(s.songs)} songs of {songs}")
for x in s.songs.values():
    if x.title != f"S\u00f6ng {x.id}" or x.artist != "Nobody" or len(x.phrases) != 6 or x.phrases[1] != (32000, 2) or x.bpm != 120:
        fail(f"song {x}")
for r in s.records:
    meaning(r[1], r[3], s.songs)
if damage:
    data, tried = open(path, "rb").read(), 0
    whole = {r: i for i, r in enumerate(s.records)}

    def check(d, what):
        try:
            t = parse(d)
        except ValueError:
            return                               # the first part itself: it says so and stops
        at = -1
        for r in t.records:
            if whole.get(r, -1) < at or r not in whole:
                fail(f"{what}: a record that was not there")
            at = whole[r]
        if not t.damage:
            fail(f"{what}: not noticed")
        for n, x in t.songs.items():
            if s.songs.get(n) is None or x[:7] != s.songs[n][:7]:
                fail(f"{what}: another song")
    for n in range(0, len(data)):
        check(data[:n], f"cut at {n}"); tried += 1
    for n in range(len(data)):
        for bit in (1, 128):
            d = bytearray(data); d[n] ^= bit; check(bytes(d), f"byte {n} changed"); tried += 1
    if len(whole) != len(s.records):
        print("     reader: some records are the same twice")
    print(f"     reader: {tried} damaged files of {len(data)} bytes, none told a wrong record")
