#!/usr/bin/env python3
"""player_text.py -- no sentence of the player's own may stand in this project: looks for them without holding them.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 -I tools/player_text.py check <file or folder>...      source, built files, web pages: any file; exit 1 = found
  python3 -I tools/player_text.py make <the player's program>    writes tools/player_text.sums anew (rbp of firmware 1.08)

player_text.sums has one line for each text of the program with four words or more, and for each sentence in it, and only checksums:
how many words, then the first 8 bytes of SHA-256 over the first four of them and over all, in small letters with one space between. So a
sentence is found however it is broken into lines, capitals or C strings. A name of three words or less (SYNC ON, AUTO CUE LEVEL) is no
sentence, nor are those in NAMES.
"""
import hashlib, os, re, sys

SUMS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "player_text.sums")
SKIP = {".git", "node_modules", "work", "build", "__pycache__"}
LEAST = 4
# names of the player's settings, with a value: a DJ has to find them again on its own UTILITY page
NAMES = {(b"hot", b"cue", b"auto", b"load"), (b"auto", b"cue", b"level", b"memory")}
WORD = re.compile(rb"[a-z0-9]+")

def words(data):
    return WORD.findall(data.lower())

def key(ws):
    return hashlib.sha256(b" ".join(ws)).hexdigest()[:16]

def make(program):
    data = open(program, "rb").read()
    found = set()
    def take(text):                                         # the whole text, and each sentence and each line in it
        for part in [text] + re.split(rb"[.!?\n]", text):
            found.add(tuple(words(part)))
    for m in re.finditer(rb"(?:[\x09\x0a\x20-\x7e]\x00){8,}\x00\x00", data):
        take(m.group()[::2])
    for m in re.finditer(rb"[\x09\x0a\x20-\x7e]{8,}\x00", data):
        if len(m.group().split()) >= LEAST:             # not the long names of its functions
            take(m.group())
    # a sentence has words in it: not a format, a path or a name of the program's insides
    good = sorted({(len(w), key(w[:LEAST]), key(w)) for w in found - NAMES if len(w) >= LEAST and sum(len(x) > 2 and not x.isdigit() for x in w) >= 3})
    with open(SUMS, "w") as out:
        out.writelines("%d %s %s\n" % g for g in good)
    print("%d sentences" % len(good))

def look(name, data, sums):
    hits = 0
    # as it is, and as text of two bytes a letter; quotes and escapes between parts of a C string are no words
    for kind, text in (("", re.sub(rb"\\[nrt]", b" ", data)), (" (two bytes a letter)", b" ".join(m.group()[::2] for m in re.finditer(rb"(?:[\x09\x0a\x20-\x7e]\x00){8,}", data)))):
        ws = words(text)
        for i in range(len(ws) - LEAST + 1):
            for n, whole in sums.get(key(ws[i:i + LEAST]), ()):
                if len(ws) - i >= n and key(ws[i:i + n]) == whole:
                    print("%s%s: a sentence of the player's, %d words, begins with '%s'" % (name, kind, n, ws[i].decode()))
                    hits += 1
    return hits

def check(places):
    sums = {}
    for line in open(SUMS):
        n, first, whole = line.split()
        sums.setdefault(first, []).append((int(n), whole))
    files = hits = 0
    for place in places:
        every = [place] if os.path.isfile(place) else [os.path.join(r, f) for r, d, fs in os.walk(place) if not d.__setitem__(slice(None), [x for x in d if x not in SKIP]) for f in fs]
        for name in sorted(every):
            if os.path.islink(name):
                continue
            files += 1
            hits += look(name, open(name, "rb").read(), sums)
    print("%d files, %d sentences known, %d found" % (files, sum(map(len, sums.values())), hits))
    return 1 if hits or not files else 0

if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "make":
        make(sys.argv[2])
    elif len(sys.argv) > 2 and sys.argv[1] == "check":
        sys.exit(check(sys.argv[2:]))
    else:
        sys.exit(__doc__)
