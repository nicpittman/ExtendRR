#!/usr/bin/env python3
"""make_movie.py -- ExtendRR tools: a video becomes a long film for the menu's Movie list (NAME.rrmovie).

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 tools/clip/make_movie.py VIDEO --plan              only says how large it gets and how long it takes
  python3 tools/clip/make_movie.py VIDEO                     VIDEO.rrmovie next to it
  python3 tools/clip/make_movie.py VIDEO --to FOLDER         and a copy in FOLDER (with an ExtendRR.txt in it: in its MOVIES)
  python3 tools/clip/make_movie.py --check NAME.rrmovie      is it whole, and what is in it
  python3 tools/clip/make_movie.py NAME.rrmovie --to FOLDER  only the copy

Needs ffmpeg and a C compiler (cc), nothing else. 400 x 240 dots, 20 pictures a second, stereo: about 780 MB an hour. A stick with FAT32
holds no file over 4 GB, so that is the most a film may have. Use videos that are yours or that you may use.

The film is cut into parts of about a minute, which several programs make at the same time; then they are joined with the sound.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor, as_completed

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_clip as mc  # noqa: E402
from make_clip import Bad, say  # noqa: E402

PIECE = 40                            # MOVIE_PIECE in movie_file.h: pictures of a piece
PART = 30 * PIECE                     # pictures of a part, which one program makes
FOUR_GB = (1 << 32) - 1               # the largest file FAT32 can hold
FILMS = 32                            # movies.c reads so many names
HOURS = 12                            # MOVIE_FRAMES


def build(folder):
    tool = os.path.join(folder, "movie_tool")
    movies = os.path.join(mc.HERE, "..", "..", "src", "mods", "movies", "movie_file.c")
    r = subprocess.run([mc.found("cc"), "-std=gnu17", "-O2", "-o", tool] + [os.path.join(mc.HERE, n) for n in ("movie_tool.c", "movie_enc.c", "clip_enc.c")]
                       + [os.path.join(mc.SRC, "clip_dec.c"), movies, "-lm"], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode:
        raise Bad("movie_tool.c could not be compiled:\n" + r.stderr[-800:])
    return tool


def how_long(seconds):
    s = int(seconds + 0.5)
    return f"{s // 3600} h {s // 60 % 60:02d} min" if s >= 3600 else f"{(s + 30) // 60} min" if s >= 600 else f"{s // 60} min {s % 60} s" if s >= 60 else f"{s} s"


def how_large(size):
    return f"{size / 1e9:.2f} GB" if size >= 1e9 else f"{size / 1e6:.0f} MB"


def film_size(pictures, rate, size, sound):
    """What it will have at most, about: pictures, their places, the sound (4 bits a sample) and the heads."""
    return int(pictures * (size + 8) + (pictures / rate * 44500 if sound else 0) + 200)


def part(tool, video, v, vf, a, start, pictures, out):
    """One part. -> the encoder's facts, or None when the video has no picture there any more"""
    ff = subprocess.Popen([mc.found("ffmpeg"), "-v", "error", "-nostdin", "-protocol_whitelist", "file,pipe", "-ss", f"{start:.6f}", "-i", "file:" + os.path.abspath(video), "-map", f"0:{v['film']}",
                           "-t", f"{pictures / a.rate + 0.5:.6f}", "-vf", vf, "-frames:v", str(pictures), "-f", "rawvideo", "pipe:1"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    enc = None
    try:
        enc = subprocess.Popen([tool, "pictures", out, str(a.rate * 100), str(a.size), str(pictures), "1"], stdin=ff.stdout, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
        ff.stdout.close()
        last = (enc.communicate()[1].strip().splitlines() or ["ERROR the encoder stopped"])[-1]
        words = ff.stderr.read().decode(errors="replace").strip().splitlines()
        ff.wait(timeout=60)
    finally:
        for p in (ff, enc):
            if p and p.poll() is None:
                p.kill()
                p.wait()
    if "no pictures came" in last:
        if ff.returncode:
            raise Bad("ffmpeg stopped: " + (words[-1][-200:] if words else f"exit {ff.returncode}"))
        return None
    if enc.returncode or not last.startswith("DONE"):
        raise Bad("No film was made: " + last.removeprefix("ERROR "))
    return mc.facts(last)


def join(tool, video, v, a, sound, db, parts, length, out, name):
    """The parts and their sound become the film."""
    cmd = [tool, "join", out, name, str(a.rate * 100), "2" if sound else "0", *parts]
    if not sound:
        r = subprocess.run(cmd, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace")
        text, code, ff = r.stderr, r.returncode, None
    else:
        ff = subprocess.Popen([mc.found("ffmpeg"), "-v", "error", "-nostdin", "-protocol_whitelist", "file,pipe", "-ss", f"{a.start:.6f}", "-i", "file:" + os.path.abspath(video), "-map", f"0:{v['sound']}", "-t", f"{length:.6f}",
                               "-af", f"aresample=async=1:first_pts=0,volume={db:.2f}dB,aresample=44100", "-ac", "2", "-f", "s16le", "pipe:1"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        r = subprocess.Popen(cmd, stdin=ff.stdout, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
        ff.stdout.close()
        text = r.communicate()[1]
        code = r.returncode
        ff.wait()
    last = (text.strip().splitlines() or ["ERROR it stopped"])[-1]
    if code or not last.startswith("DONE"):
        raise Bad("No film was made: " + last.removeprefix("ERROR "))
    f = mc.facts(last)
    if sound and int(f["sound"]) == 0:
        raise Bad("The sound of the video can not be read. --silent makes the film without it")
    return f


def plan(tool, folder, video, a):
    """Everything that is known before the work starts, in words, and what speaks against it."""
    v = mc.probe(video)
    if not v["seconds"] and not a.length:
        raise Bad("The video does not say how long it is. Give --length in seconds")
    sound = v["sound"] is not None and not a.silent
    length = v["seconds"] - a.start if v["seconds"] else a.length
    if length <= 0.1:
        raise Bad(f"The video is only {v['seconds']:.1f} seconds long, --start {a.start:g} is behind its end")
    length = min(length, a.length) if a.length else length
    if length > HOURS * 3600 - 60:
        raise Bad(f"That is {how_long(length)}: a film has at most {HOURS} hours. --start and --length take a part of it")
    pictures = max(1, int(length * a.rate))
    size = film_size(pictures, a.rate, a.size, sound)
    vf, fill, lost = mc.picture_filter(v["shape"], a.fit, a.rate)
    begin = time.monotonic()
    part(tool, video, v, vf, a, a.start + length / 2, min(PIECE, pictures), os.path.join(folder, "trial"))
    each = (time.monotonic() - begin) / min(PIECE, pictures)
    say(f"{how_long(length)} of video, {a.rate} pictures a second, " + ("with sound" if sound else "silent") + (f", {lost * 100:.0f} % of the picture is cut off at its edges" if fill and lost > 0.01 else "" if fill else ", with black bars"))
    say(f"SIZE about {how_large(size)}. TIME about {how_long(each * pictures / a.jobs + length / 60)} on this computer")
    if size > FOUR_GB * 0.98:
        fits = int((FOUR_GB * 0.97 / (length * a.rate)) - (44500 / a.rate if sound else 0) - 8)
        raise Bad("That is more than 4 GB. The player's sticks have FAT32, which holds no larger file. " + (f"--size {fits // 100 * 100} makes it fit, " if fits >= 2000 else "") + "or make two films of it with --start and --length")
    free = shutil.disk_usage(folder).free
    if free < 2 * size + (200 << 20):
        raise Bad(f"The work needs {how_large(2 * size + (200 << 20))} on this computer's disk for a while, and {how_large(free)} are free")
    return v, vf, sound, pictures, size


def make(tool, folder, video, a, planned, out):
    v, vf, sound, pictures, _ = planned
    places = [(n, i) for n, i in enumerate(range(0, pictures, PART))]
    name = lambda n: os.path.join(folder, f"part{n:05d}")          # noqa: E731
    made, done, shown, begin, db = {}, 0, 0, time.monotonic(), 0.0
    with ThreadPoolExecutor(a.jobs) as pool, ThreadPoolExecutor(1) as other:
        level = other.submit(mc.louder, video, v["sound"], a.start, pictures / a.rate) if sound and not a.keep_level else None
        jobs = {pool.submit(part, tool, video, v, vf, a, a.start + i / a.rate, min(PART, pictures - i), name(n)): n for n, i in places}
        try:
            for j in as_completed(jobs):
                n = jobs[j]
                made[n] = j.result()
                done += min(PART, pictures - n * PART)
                if done * 20 // pictures > shown and done < pictures:
                    shown = done * 20 // pictures
                    say(f"  {done * 100 // pictures} %, {how_long((time.monotonic() - begin) * (pictures - done) / done)} to go")
        except BaseException:
            for j in jobs:
                j.cancel()
            raise
        db = level.result() if level else 0.0
    good = 0
    while good < len(places) and made[good]:
        good += 1
    if not good or any(made[n] for n in range(good, len(places))):
        raise Bad("There is a hole in the video: it can not be read from its beginning to its end")
    say("  joining it with its sound" if sound else "  joining it")
    f = join(tool, video, v, a, sound, db, [name(n) for n in range(good)], pictures / a.rate, out, mc.plain_name(a.name or os.path.splitext(os.path.basename(video))[0]))
    if good < len(places):
        say(f"The pictures of the video end after {how_long(int(f['pictures']) / a.rate)}: the film does too")
    for n in range(len(places)):
        if os.path.exists(name(n)):
            os.unlink(name(n))
    return f, sum(float(made[n]["psnr"]) * int(made[n]["pictures"]) for n in range(good)) / int(f["pictures"])


def arguments(argv):
    p = argparse.ArgumentParser(prog="make_movie.py", description="A video becomes a long film for the Movie list. Use videos that are yours or that you may use.")
    p.add_argument("video", nargs="?", help="a video, or a finished .rrmovie to copy")
    p.add_argument("-o", "--out", metavar="FILE", help="the film; without it NAME.rrmovie next to the video")
    p.add_argument("--to", metavar="FOLDER", help="a copy there: a stick with ExtendRR.txt, or any folder")
    p.add_argument("--plan", action="store_true", help="only say how large it gets and how long it takes")
    p.add_argument("--name", help="its name in the list, up to 23 letters")
    p.add_argument("--start", type=float, default=0, metavar="S", help="begin so many seconds into the video")
    p.add_argument("--length", type=float, default=0, metavar="S", help="so many seconds of it")
    p.add_argument("--fit", choices=["auto", "fill", "bars"], default="auto", help="fill the screen and cut the edges, or black bars")
    p.add_argument("--silent", action="store_true", help="without its sound")
    p.add_argument("--keep-level", action="store_true", help="its sound as loud as it is")
    p.add_argument("--rate", type=int, default=20, help="pictures a second, 5 to 25. The player's screen makes about 20")
    p.add_argument("--size", type=int, default=8500, help="bytes a picture, 2000 to 20000: larger looks better and needs more room")
    p.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 2), help="so many programs at the same time")
    p.add_argument("--replace", action="store_true", help="a film of that name may be replaced")
    p.add_argument("--check", metavar="FILE", help="only look whether a film is whole")
    a = p.parse_args(argv)
    if bool(a.video) == bool(a.check):
        p.error("a video, or --check and a film")
    if not (5 <= a.rate <= 25 and 2000 <= a.size <= 20000 and 0 <= a.start < 1e6 and 0 <= a.length < 1e6 and 1 <= a.jobs <= 64):
        p.error("--rate is 5 to 25, --size 2000 to 20000, --jobs 1 to 64, --start and --length are seconds")
    return a


def target_of(a):
    """Where it goes, looked at before the work and not after it."""
    name = mc.plain_name(a.name or os.path.splitext(os.path.basename(a.video))[0]) + ".rrmovie"
    out = os.path.abspath(a.out) if a.out else os.path.join(os.path.dirname(os.path.abspath(a.video)), name) if not a.to else None
    if out and not out.lower().endswith(".rrmovie"):
        raise Bad("The name of a film ends in .rrmovie")
    if out and not os.path.isdir(os.path.dirname(out)):
        raise Bad(f"There is no folder {os.path.dirname(out)}")
    if a.to and not os.path.isdir(a.to):
        raise Bad(f"There is no folder {a.to}")
    return name, out


def room(paths, size, replace):
    for p in paths:
        if os.path.lexists(p) and not replace:
            raise Bad(f"{p} is there already. --replace puts the new one in its place")
        if shutil.disk_usage(os.path.dirname(p)).free < size + (1 << 20):
            raise Bad(f"{os.path.dirname(p)} has no room for {how_large(size)}")


def main(argv):
    a = arguments(argv)
    with tempfile.TemporaryDirectory(prefix="rrmovie-") as folder:
        tool = build(folder)
        if a.check:
            f = mc.check(tool, a.check)
            say(f"{a.check} is whole: {how_long(float(f['seconds']))}, {f['pictures']} pictures, " + ("with sound" if f["channels"] != "0" else "silent"))
            return 0
        name, out = target_of(a)
        if a.video.lower().endswith(".rrmovie"):
            if not a.to:
                raise Bad("This is a film already. --to FOLDER copies it")
            mc.check(tool, a.video)
            film, name, out = a.video, os.path.basename(a.video), None
            targets = [os.path.join(mc.stick_folder(a.to, "MOVIES", ".rrmovie", FILMS), name)]
            room(targets, os.path.getsize(film), a.replace)
        else:
            planned = plan(tool, folder, a.video, a)
            if a.plan:
                return 0
            targets = [out] if out else []
            if a.to:
                targets.append(os.path.join(mc.stick_folder(a.to, "MOVIES", ".rrmovie", FILMS), name))
            room(targets, planned[4], a.replace)
            film = os.path.join(folder, "made.rrmovie")
            made, db = make(tool, folder, a.video, a, planned, film)
            back = mc.check(tool, film)
            if back["pictures"] != made["pictures"]:
                raise Bad("What was written is not what was made")
            say(f"{how_large(int(made['bytes']))}, {how_long(float(back['seconds']))}. " + ("It looks very close to the video" if db >= 34 else "It looks good" if db >= 29 else "Hard pictures: blocks may show. A larger --size helps"))
        for t in targets:
            say(f"Copying it to {os.path.dirname(t)} and reading it back")
            say("DONE " + mc.place(None, film, t, a.replace))
    return 0


def run(argv):
    try:
        return main(argv)
    except Bad as e:
        print("ERROR " + str(e), file=sys.stderr)
        return 1
    except subprocess.TimeoutExpired:
        print("ERROR ffmpeg does not answer", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(run(sys.argv[1:]))
