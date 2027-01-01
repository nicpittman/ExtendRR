#!/usr/bin/env python3
"""make_clip_test.py -- ExtendRR tests: tools/clip/make_clip.py with videos that ffmpeg draws itself (test pictures, beeps).

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 tests/make_clip_test.py          here, on a computer with ffmpeg and cc; about a minute
"""
import array
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools", "clip"))
sys.dont_write_bytecode = True
import make_clip as mc  # noqa: E402

fails = checks = 0


def check(good, what):
    global fails, checks
    checks += 1
    fails += not good
    print(("PASS " if good else "FAIL ") + what, flush=True)


def ff(*a):
    subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-y", *a], check=True, stdin=subprocess.DEVNULL)


def run(*a):
    r = subprocess.run([sys.executable, os.path.join(HERE, "..", "tools", "clip", "make_clip.py"), *a], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    return r.returncode, r.stdout + r.stderr


def out(tool, *a):
    return subprocess.run([tool, *a], capture_output=True, check=True).stdout


def main():
    with tempfile.TemporaryDirectory(prefix="rrclip-test-") as t:
        tool = mc.build(t)
        p = lambda *n: os.path.join(t, *n)          # noqa: E731
        beep = "aevalsrc='if(lt(mod(t,1),0.1),0.1*sin(2*PI*1000*t),0)':s=48000:d=4"
        flash = "color=black:s=1280x720:r=30:d=4,drawbox=c=white:t=fill:enable='lt(mod(t,1),0.1)'"
        ff("-f", "lavfi", "-i", flash, "-f", "lavfi", "-i", beep, "-pix_fmt", "yuv420p", "-c:v", "mpeg4", "-q:v", "3", "-c:a", "aac", p("flash.mp4"))
        ff("-f", "lavfi", "-i", "testsrc2=s=640x360:r=25:d=2", "-c:v", "mpeg4", p("silent.mp4"))
        ff("-f", "lavfi", "-i", "testsrc2=s=360x640:r=25:d=1", "-f", "lavfi", "-i", "sine=d=1", "-c:v", "mpeg4", p("it's \"tall\" - #1.mov"))
        ff("-f", "lavfi", "-i", "sine=d=1", p("sound only.wav"))
        ff("-itsoffset", "0.7", "-f", "lavfi", "-i", beep.replace("d=4", "d=2"), "-f", "lavfi", "-i", "testsrc2=s=640x360:r=25:d=3", "-map", "1:v", "-map", "0:a", "-c:v", "mpeg4", "-c:a", "pcm_s16le", p("late sound.mkv"))
        open(p("no video.mp4"), "w").write("hello " * 100)
        open(p("list.mp4"), "w").write("ffconcat version 1.0\nfile /etc/hosts\n")
        os.mkdir(p("stick")), os.mkdir(p("folder"))
        open(p("stick", "ExtendRR.txt"), "w").write("rrfx = on\n")

        rc, say = run(p("flash.mp4"), "--name", "Rickroll", "--to", p("stick"))
        clip = p("stick", "CLIPS", "Rickroll.rrclip")
        check(rc == 0 and os.path.isfile(clip) and os.listdir(p("stick", "CLIPS")) == ["Rickroll.rrclip"] and not os.path.exists(p("flash.rrclip")), "a video with sound, to a stick: in its CLIPS, and nothing else is left there")
        f = mc.check(tool, clip)
        check(f["pictures"] == "80" and f["rate"] == "2000" and f["channels"] == "2" and abs(int(f["frames"]) - 4 * 44100) < 3000, "4 seconds: 80 pictures and as much sound")
        raw, snd = out(tool, "raw", clip), array.array("h", out(tool, "sound", clip))
        size = mc.W * mc.H * 3
        light = [n for n in range(80) if raw[n * size + size // 2] > 128]
        firsts = [n for n in light if n - 1 not in light]
        loud = [i // 2 for i in range(0, len(snd), 2) if abs(snd[i]) > 3000]
        starts = [a for a, b in zip(loud, [-99999] + loud) if a - b > 20000]
        apart = [abs(n / 20 - s / 44100) * 1000 for n, s in zip(firsts, starts)]
        check(len(firsts) == 4 and len(starts) == 4 and max(apart) < 30, f"each flash comes with its beep, at most {max(apart or [999]):.0f} ms apart")
        check(12000 < max(abs(x) for x in snd) < 17000, f"quiet beeps (0.10 of full scale) are brought to the loudness all clips have: {max(abs(x) for x in snd) / 32768:.2f} of full scale")
        rc, say = run("--check", clip)
        check(rc == 0 and "is whole: 80 pictures, 4.00 seconds, with sound" in say, "--check says what is in it")

        rc, say = run(p("silent.mp4"), "--start", "0.5", "--length", "1", "--rate", "15")
        check(rc == 0 and "silent" in say and mc.check(tool, p("silent.rrclip"))["pictures"] == "15", "without sound, a second of it, 15 a second, next to the video")
        rc, say = run(p("silent.mp4"))
        check(rc == 1 and "is there already" in say and mc.check(tool, p("silent.rrclip"))["pictures"] == "15", "a clip that is there is not replaced")
        rc, say = run(p("silent.mp4"), "--replace")
        check(rc == 0 and mc.check(tool, p("silent.rrclip"))["pictures"] == "40", "but with --replace it is")
        rc, say = run(p("it's \"tall\" - #1.mov"), "--to", p("folder"))
        tall = p("folder", "it s tall - 1.rrclip")
        check(rc == 0 and "black bars" in say and os.path.isfile(tall), "a tall video with a hard name: black bars, a plain name")
        if os.path.isfile(tall):
            raw = out(tool, "picture", tall, "5")[-size:]
            check(max(raw[120 * 1200:120 * 1200 + 300]) < 20 and max(raw[120 * 1200 + 500:120 * 1200 + 700]) > 60, "the bars are black, the middle is not")
        rc, say = run(p("late sound.mkv"), "--to", p("folder"))
        snd = array.array("h", out(tool, "sound", p("folder", "late sound.rrclip")))
        first = next((i // 2 / 44.1 for i in range(0, len(snd), 2) if abs(snd[i]) > 3000), 0)
        check(rc == 0 and abs(first - 700) < 30, f"sound that begins 700 ms after the picture: at {first:.0f} ms")

        for name, words in (("sound only.wav", "is no video"), ("no video.mp4", "is no video"), ("list.mp4", "is no video"), ("not there.mp4", "There is no file"), ("concat:x|y", "There is no file"), ("http://127.0.0.1:9/x.mp4", "There is no file")):
            rc, say = run(p(name) if "x" not in name else name)
            check(rc == 1 and "ERROR" in say and words in say and "Traceback" not in say, f"{name}: refused in words")
        rc, say = run(p("silent.mp4"), "--start", "9")
        check(rc == 1 and "behind its end" in say, "a start behind the end: refused in words")
        rc, say = run(p("silent.mp4"), "--to", p("nowhere"))
        check(rc == 1 and "There is no folder" in say, "a folder that is not there: refused in words")

        whole = open(clip, "rb").read()
        for name, data in (("half", whole[: len(whole) // 2]), ("bit", whole[:5000] + bytes([whole[5000] ^ 4]) + whole[5001:]), ("empty", b"")):
            open(p(name + ".rrclip"), "wb").write(data)
            rc, say = run(p(name + ".rrclip"), "--to", p("folder"))
            check(rc == 1 and "can not be used" in say and not os.path.exists(p("folder", name + ".rrclip")), f"a clip that is damaged ({name}) is not copied")
        rc, say = run(clip, "--to", p("folder"))
        check(rc == 0 and open(p("folder", "Rickroll.rrclip"), "rb").read() == whole, "a finished clip is copied as it is")

        # while a copy is on its way
        seen, real = [], mc.check
        mc.check = lambda tool_, path: (seen.append((sorted(os.listdir(p("folder2"))), path)), real(tool_, path))[1]
        os.mkdir(p("folder2"))
        mc.place(tool, clip, p("folder2", "x.rrclip"), False)
        check(seen == [([".x.rrclip.part"], p("folder2", ".x.rrclip.part"))] and os.listdir(p("folder2")) == ["x.rrclip"], "until it is checked the copy has a name the player does not look at")

        def broken(tool_, path):
            raise mc.Bad("x")
        mc.check = broken
        try:
            mc.place(tool, clip, p("folder2", "y.rrclip"), False)
            bad = False
        except mc.Bad:
            bad = True
        mc.check = real
        check(bad and os.listdir(p("folder2")) == ["x.rrclip"], "a copy that is not well is taken away again")
        if os.getuid():
            os.chmod(p("folder2"), 0o500)
            rc, say = run(clip, "--to", p("folder2"))
            os.chmod(p("folder2"), 0o700)
            check(rc == 1 and "can not be written" in say and "Traceback" not in say, "a folder that is locked: refused in words")
        check(mc.plain_name("  a/b\\..:*?  é\x00 ") == "a b" and mc.plain_name("...") == "clip" and len(mc.plain_name("x" * 99)) == 23, "names are plain ones")
    print(f"\nRESULT {'FAIL' if fails else 'ALL_PASS'} ({checks} checks, {fails} failures)")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
