#!/usr/bin/env python3
"""make_movie_test.py -- ExtendRR tests: tools/clip/make_movie.py with videos that ffmpeg draws itself (flashes, beeps).

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 tests/make_movie_test.py         here, on a computer with ffmpeg and cc; about a minute
"""
import array
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CLIP = os.path.join(HERE, "..", "tools", "clip")
sys.path.insert(0, CLIP)
sys.dont_write_bytecode = True
import make_movie as mm  # noqa: E402

fails = checks = 0


def check(good, what):
    global fails, checks
    checks += 1
    fails += not good
    print(("PASS " if good else "FAIL ") + what, flush=True)


def ff(*a):
    subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-y", *a], check=True, stdin=subprocess.DEVNULL)


def run(*a, tool="make_movie.py"):
    r = subprocess.run([sys.executable, os.path.join(CLIP, tool), *a], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    return r.returncode, r.stdout + r.stderr


def main():
    with tempfile.TemporaryDirectory(prefix="rrmovie-test-") as t:
        p = lambda *n: os.path.join(t, *n)          # noqa: E731
        tool = mm.build(t)
        # 70 seconds, a flash and a beep of 0.1 s at each full second: more than one part, so both sides of a joint are looked at
        ff("-f", "lavfi", "-i", "color=black:s=320x180:r=30:d=70,drawbox=c=white:t=fill:enable='lt(mod(t,1),0.1)'", "-f", "lavfi", "-i", "aevalsrc='if(lt(mod(t,1),0.1),0.1*sin(2*PI*1000*t),0)':s=48000:d=66",
           "-c:v", "mpeg4", "-q:v", "3", "-c:a", "aac", p("flash one.mp4"))
        ff("-f", "lavfi", "-i", "color=gray:s=64x36:r=1:d=21600", "-c:v", "mpeg4", p("long.mp4"))
        ff("-f", "lavfi", "-i", "color=gray:s=64x36:r=1:d=46800", "-c:v", "mpeg4", p("longer.mp4"))
        ff("-f", "lavfi", "-i", "sine=d=1", p("sound only.wav"))
        os.mkdir(p("stick"))
        open(p("stick", "ExtendRR.txt"), "w").write("rrfx = on\n")

        rc, say = run(p("flash one.mp4"), "--plan", "--jobs", "2")
        check(rc == 0 and re.search(r"SIZE about 1[45] MB\. TIME about \d+", say) and not os.path.exists(p("flash one.rrmovie")), "V1 --plan says size and time and makes nothing")
        rc, say = run("--movie", p("flash one.mp4"), "--to", p("stick"), "--jobs", "3", tool="make_clip.py")
        film = p("stick", "MOVIES", "flash one.rrmovie")
        check(rc == 0 and say.index("SIZE") < say.index("joining") and os.listdir(p("stick", "MOVIES")) == ["flash one.rrmovie"], "V2 make_clip.py --movie: the size first, then the film in MOVIES, nothing else there")
        rc, say = run("--check", film, tool="make_clip.py")
        check(rc == 0 and "1 min 10 s, 1400 pictures, with sound" in say, "V3 all of it is there: " + say.strip()[-60:])
        light = lambda n: subprocess.run([tool, "picture", film, str(n)], capture_output=True, check=True).stdout[20000]          # noqa: E731
        check([light(n) > 128 for n in (0, 1, 5, 19, 20, 1199, 1200, 1201, 1210, 1220, 1380, 1399)] == [True, True, False, False, True, False, True, True, False, True, True, False], "V4 each flash is at its second, also where two parts meet")
        pcm = array.array("h", subprocess.run([tool, "sound", film], capture_output=True, check=True).stdout)
        loud = lambda s: max(abs(v) for v in pcm[int(s * 88200) // 2 * 2:int((s + .05) * 88200) // 2 * 2])          # noqa: E731
        check(len(pcm) == 70 * 88200 and all(loud(s + .03) > 2000 and loud(s + .5) < 300 for s in (0, 1, 2, 31, 59, 60, 61, 65)), "V5 each beep is at its second")
        check(loud(67.03) < 50, "V6 the sound ends before the pictures: silent to the end")
        rc, say = run(p("flash one.mp4"), "--to", p("stick"))
        check(rc == 1 and "is there already" in say and "joining" not in say, "V7 it is there already: said before the work")

        rc, say = run(p("long.mp4"), "--plan", "--size", "12000")
        fits = re.search(r"--size (\d+) makes it fit", say)
        check(rc == 1 and "FAT32" in say and "more than 4 GB" in say and bool(fits), "V8 6 hours in this quality are over 4 GB: refused before the work, with what helps")
        check(bool(fits) and run(p("long.mp4"), "--plan", "--size", fits[1])[0] == 0, "V9 and that size fits")
        rc, say = run(p("longer.mp4"), "--plan")
        check(rc == 1 and "at most 12 hours" in say, "V10 13 hours: refused")
        for what, args, word in (("no video in it", [p("sound only.wav")], "is no video"), ("no such file", [p("none.mp4")], "There is no file"), ("no such folder", [p("flash one.mp4"), "--to", p("nowhere")], "There is no folder"),
                                 ("start behind the end", [p("flash one.mp4"), "--start", "99", "--plan"], "behind its end"), ("a wrong end of the name", [p("flash one.mp4"), "-o", p("x.mp4")], "ends in .rrmovie")):
            rc, say = run(*args)
            check(rc == 1 and word in say and "Traceback" not in say, "V11 " + what + ": said in words")

        rc, say = run(p("flash one.mp4"), "-o", p("part.rrmovie"), "--start", "3", "--length", "4", "--silent", "--name", "Three", "--jobs", "2")
        rc2, say2 = run("--check", p("part.rrmovie"))
        check(rc == 0 and rc2 == 0 and "4 s, 80 pictures, silent" in say2, "V12 a silent part of it")
        whole = bytearray(open(p("part.rrmovie"), "rb").read())
        for at in (20, 5000, len(whole) - 3):
            bad = bytearray(whole)
            bad[at] ^= 4
            open(p("bad.rrmovie"), "wb").write(bad)
            rc, say = run(p("bad.rrmovie"), "--to", p("stick"))
            check(rc == 1 and "can not be used" in say and not os.path.exists(p("stick", "MOVIES", "bad.rrmovie")), f"V13 one bit wrong at {at}: not copied")
        rc, say = run(p("part.rrmovie"), "--to", p("stick"), tool="make_clip.py")
        check(rc == 0 and open(p("stick", "MOVIES", "part.rrmovie"), "rb").read() == whole and not [n for n in os.listdir(p("stick", "MOVIES")) if n.startswith(".")], "V14 a finished film is copied, and nothing is left beside it")
    print(f"\n{'ALL_PASS' if not fails else 'FAIL'} ({checks} checks, {fails} failures)")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
