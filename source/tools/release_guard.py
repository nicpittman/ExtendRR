#!/usr/bin/env python3
"""release_guard.py -- looks at every file that is about to be given to other people, and refuses what must stay at home.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 -I tools/release_guard.py <file or folder>...      exit 1 = refused, with the reason

make_release_zip.sh runs it over the files of the ZIP and over the library that is in autoexec.bin (which is encrypted, so nothing in
it can be seen from outside), check_no_secrets.sh over the whole project. Refused: a sound, a film or a clip (they are a
DJ's own), a recording or a log of a player, a key, the firmware and its files, and a path of somebody's computer.
What a file is called does not matter: its first bytes tell what it is.
"""
import os, re, sys

NAMES = re.compile(r"(?i)(^|/)(rbp|ld-linux[^/]*|lib[^/]*\.so\.\d[^/]*|XDJRR[^/]*|[^/]*\.(wav|mp3|flac|aiff?|m4a|mp4|mov|mkv|webm|gif|rrclip|rrmovie|rrt|key|upd|cramfs|iso|mot|pdb|dat|ext|2ex))$")
FIRST = [(b"RIFF", "a sound or a film"), (b"FORM", "a sound"), (b"ID3", "a sound (MP3)"), (b"\xff\xfb", "a sound (MP3)"), (b"\xff\xf3", "a sound (MP3)"), (b"fLaC", "a sound (FLAC)"),
         (b"OggS", "a sound"), (b"\x1a\x45\xdf\xa3", "a film"), (b"GIF8", "a film (GIF)"), (b"RRCLIP", "a clip for the player"), (b"RRMOVIE", "a movie for the player"), (b"PMAI", "a rekordbox analysis file"),
         (b"\x28\xcd\x3d\x45", "a firmware image"), (b"\x45\x3d\xcd\x28", "a firmware image")]
INSIDE = [(re.compile(rb"/(Users|home)/(?!runner/)[A-Za-z0-9._-]+/"), "a path of somebody's computer"),
          (re.compile(rb"(?i)\\(Users|Documents and Settings)\\+[^\\/\s\"']+\\"), "a path of somebody's computer (Windows)")]
MADE_UP = "tests/fixtures/telemetry-recorder.rrt"      # written by the recorder itself on a made-up player, with made-up songs
SKIP = {".git", "node_modules", "work", "build", "__pycache__"}
# These hold the search words themselves, or an example of the XZ project's in a pinned file. Everything else is searched, README and tests too
SPEAKS = re.compile(r"(^|/)(tools/release_guard\.py|third_party/xz/upstream/pdb/cross_check\.py)$")

def why(name, data):
    if NAMES.search(name) and not name.endswith(MADE_UP):
        return "its name: a private file, or one of the player's"
    for first, what in FIRST:
        if data.startswith(first):
            return what
    if data[4:8] == b"ftyp":
        return "a film or a sound (MP4)"
    if data[0x8001:0x8006] == b"CD001":
        return "a disc image that is not encrypted"
    if not SPEAKS.search(name):
        for pattern, what in INSIDE:
            if pattern.search(data):
                return what
    return None

def main(places):
    files = bad = 0
    for place in places:
        if os.path.isfile(place):
            every = [place]
        else:
            every = []
            for root, dirs, names in os.walk(place):
                dirs[:] = [d for d in dirs if d not in SKIP]
                every += [os.path.join(root, n) for n in names]
        for name in sorted(every):
            files += 1
            if os.path.islink(name):
                reason = "a link to somewhere else"
            else:
                reason = why(name, open(name, "rb").read())
            if reason:
                bad += 1
                print("REFUSED %s: %s" % (name, reason))
    print("release_guard: %d files, %d refused" % (files, bad))
    return 1 if bad or not files else 0

if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]) if len(sys.argv) > 1 else __doc__)
