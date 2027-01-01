#!/usr/bin/env python3
"""make_clip.py -- ExtendRR tools: a video becomes a clip for VJ View and Rickroll (NAME.rrclip).

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 tools/clip/make_clip.py VIDEO                      VIDEO.rrclip next to it
  python3 tools/clip/make_clip.py VIDEO --to FOLDER          and a checked copy in FOLDER (with an ExtendRR.txt in it: in its CLIPS)
  python3 tools/clip/make_clip.py VIDEO --start 12 --length 30 --name rickroll
  python3 tools/clip/make_clip.py --check NAME.rrclip        is it whole, and what is in it
  python3 tools/clip/make_clip.py NAME.rrclip --to FOLDER    only the copy
  python3 tools/clip/make_clip.py --movie VIDEO --to FOLDER  a whole film for the menu's Movie list (NAME.rrmovie): make_movie.py

Needs ffmpeg and a C compiler (cc), nothing else. The player shows 400 x 240 dots; a clip is at most 24 MB, about two minutes. Use
videos that are yours or that you may use.

A clip gets its name last: until it was read back and found whole it is called .NAME.rrclip.part, which the player does not look at.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "..", "src", "mods", "clip")
W, H = 400, 240
MOST = 24 << 20                       # CLIP_MOST in clip_file.h
FILMS = 16                            # clip.c reads so many names
NAME = 23                             # letters of a name


class Bad(Exception):
    """What went wrong, in words for the person."""


def say(text):
    print(text, flush=True)


def found(program):
    path = shutil.which(program)
    if not path:
        raise Bad(f"{program} is missing. On a Mac: brew install ffmpeg" if program.startswith("ff") else "No C compiler (cc). On a Mac: xcode-select --install")
    return path


def build(folder):
    """The part that is too slow for Python. Two seconds, so it is made new each time and always fits its source."""
    tool = os.path.join(folder, "clip_tool")
    r = subprocess.run([found("cc"), "-std=gnu17", "-O2", "-o", tool, os.path.join(HERE, "clip_tool.c"), os.path.join(HERE, "clip_enc.c"), os.path.join(SRC, "clip_dec.c"), "-lm"], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode:
        raise Bad("clip_tool.c could not be compiled:\n" + r.stderr[-800:])
    return tool


def facts(line):
    return dict(p.split("=", 1) for p in line.split("name=")[0].split()[1:] if "=" in p)


def check(tool, path):
    """Reads a clip as the player does, every picture and all of its sound."""
    r = subprocess.run([tool, "check", os.path.abspath(path)], capture_output=True, text=True, errors="replace", stdin=subprocess.DEVNULL)
    last = (r.stderr.strip().splitlines() or ["ERROR no answer"])[-1]
    if r.returncode or not last.startswith("DONE"):
        raise Bad(f"{os.path.basename(path)} can not be used: {last.removeprefix('ERROR ')}")
    return facts(last)


def probe(path):
    if not os.path.isfile(path):
        raise Bad(f"There is no file {path}")
    r = subprocess.run([found("ffprobe"), "-v", "error", "-protocol_whitelist", "file", "-show_entries", "format=duration:stream=index,codec_type,width,height,duration,sample_aspect_ratio:stream_disposition=attached_pic:stream_side_data=rotation",
                        "-of", "json", "-i", "file:" + os.path.abspath(path)], capture_output=True, text=True, errors="replace", stdin=subprocess.DEVNULL, timeout=60)
    try:
        d = json.loads(r.stdout or "{}")
    except ValueError:
        d = {}
    streams = d.get("streams") or []
    film = next((s for s in streams if s.get("codec_type") == "video" and not (s.get("disposition") or {}).get("attached_pic") and s.get("width")), None)
    if r.returncode or not film:
        raise Bad(f"{os.path.basename(path)} is no video that ffmpeg can read" + (": " + r.stderr.strip().splitlines()[-1].split(": ")[-1][-160:] if r.stderr.strip() else ""))
    sound = next((s for s in streams if s.get("codec_type") == "audio"), None)
    seconds = 0.0
    for t in (film.get("duration"), (d.get("format") or {}).get("duration")):
        try:
            seconds = seconds or float(t)
        except (TypeError, ValueError):
            pass
    w, h = film["width"], film["height"]
    try:
        a, b = (film.get("sample_aspect_ratio") or "1:1").split(":")
        w = w * int(a) / int(b) if int(a) and int(b) else w
    except ValueError:
        pass
    if any(abs(int(x.get("rotation") or 0)) % 180 == 90 for x in film.get("side_data_list") or []):
        w, h = h, w
    return {"film": film["index"], "sound": sound["index"] if sound else None, "seconds": seconds, "shape": w / h}


def picture_filter(shape, fit, rate):
    """fill: the whole screen, the edges are cut; bars: all of the picture. auto: fill, as long as at most 15 % is lost."""
    lost = 1 - min(shape / (W / H), (W / H) / shape)
    fill = fit == "fill" or (fit == "auto" and lost <= 0.15)
    size = f"scale={W}:{H}:force_original_aspect_ratio={'increase' if fill else 'decrease'}:flags=area,"
    size += f"crop={W}:{H}" if fill else f"pad={W}:{H}:(ow-iw)/2:(oh-ih)/2:black"
    return f"yadif=deint=interlaced,fps={rate}:start_time=0,scale=iw*sar:ih,setsar=1,{size},format=rgb24", fill, lost


def plain_name(text):
    """What a stick's file system and the player's menu can take."""
    t = "".join(c if c.isascii() and (c.isalnum() or c in " -_") else " " for c in text)
    t = " ".join(t.split())[:NAME].strip()
    return t or "clip"


def louder(video, sound, start, length):
    """How many dB bring it to -14 LUFS without a peak over -1.5 dB. One gain for all of it: nothing is pressed together."""
    r = subprocess.run([found("ffmpeg"), "-hide_banner", "-nostdin", "-protocol_whitelist", "file,pipe", "-ss", f"{start:.3f}", "-t", f"{length:.3f}", "-i", "file:" + os.path.abspath(video),
                        "-map", f"0:{sound}", "-af", "loudnorm=print_format=json", "-f", "null", "-"], capture_output=True, text=True, errors="replace", stdin=subprocess.DEVNULL)
    try:
        d = json.loads(r.stderr[r.stderr.rindex("{"):r.stderr.rindex("}") + 1])
        db = min(-14 - float(d["input_i"]), -1.5 - float(d["input_tp"]))
    except (ValueError, KeyError):
        return 0.0
    return max(-30.0, min(20.0, db)) if abs(db) < 200 else 0.0


def make(tool, folder, video, out, a):
    v = probe(video)
    sound = v["sound"] is not None and not a.silent
    second = a.rate * a.size + (45500 if sound else 0)
    most = (MOST - 100000) / second
    length = v["seconds"] - a.start if v["seconds"] else most
    if v["seconds"] and length <= 0.1:
        raise Bad(f"The video is only {v['seconds']:.1f} seconds long, --start {a.start:g} is behind its end")
    if a.length:
        length = min(length, a.length)
    if length > most:
        say(f"A clip of this size holds {most:.0f} seconds: only so much is taken. --start and --length choose the part, a smaller --size takes more. --movie makes a long film of all of it, for the Movie list.")
        length = most
    vf, fill, lost = picture_filter(v["shape"], a.fit, a.rate)
    say(f"{length:.1f} seconds, {a.rate} pictures a second, " + ("with sound" if sound else "silent") + (f", {lost * 100:.0f} % of the picture is cut off at its edges" if fill and lost > 0.01 else "" if fill else ", with black bars"))
    pcm = os.path.join(folder, "sound.pcm")
    cmd = [found("ffmpeg"), "-v", "error", "-nostdin", "-y", "-protocol_whitelist", "file,pipe", "-ss", f"{a.start:.3f}", "-i", "file:" + os.path.abspath(video),
           "-map", f"0:{v['film']}", "-t", f"{length:.3f}", "-vf", vf, "-f", "rawvideo", "pipe:1"]
    if sound:
        db = 0.0 if a.keep_level else louder(video, v["sound"], a.start, length)
        cmd += ["-map", f"0:{v['sound']}", "-t", f"{length:.3f}", "-af", f"aresample=async=1:first_pts=0,volume={db:.2f}dB,aresample=44100", "-ac", "2", "-f", "s16le", "file:" + pcm]
    log = open(os.path.join(folder, "ffmpeg.log"), "w+", errors="replace")
    ff = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=log)
    enc = subprocess.Popen([tool, "make", out, plain_name(a.name or os.path.splitext(os.path.basename(video))[0]), str(a.rate * 100), str(a.size), "2" if sound else "0", pcm if sound else "-"],
                           stdin=ff.stdout, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
    ff.stdout.close()
    last, shown = "", -1
    try:
        for line in enc.stderr:
            last = line.strip()
            if last.startswith("PICTURE"):
                p = min(99, int(int(last.split()[1]) * 100 / max(1, length * a.rate)))
                if p // 10 != shown:
                    shown = p // 10
                    say(f"  {p} %")
        enc.wait()
        ff.wait(timeout=30)
    finally:
        for p in (ff, enc):
            if p.poll() is None:
                p.kill()
                p.wait()
    log.seek(0)
    words = [x for x in log.read().splitlines() if x.strip()]
    log.close()
    if ff.returncode and (enc.returncode == 0 or "no pictures" in last):
        raise Bad("ffmpeg stopped: " + (words[-1][-200:] if words else f"exit {ff.returncode}"))
    if enc.returncode or not last.startswith("DONE"):
        raise Bad("No clip was made: " + (last.removeprefix("ERROR ") or "the encoder stopped"))
    return facts(last)


def settle(f):
    """What was written is on the disk, not only on its way there."""
    f.flush()
    os.fsync(f.fileno())
    if sys.platform == "darwin":
        import fcntl
        try:
            fcntl.fcntl(f.fileno(), 51)       # F_FULLFSYNC: the drive has written it
        except OSError:
            pass                              # some sticks do not know it


def place(tool, clip, target, replace):
    """A copy under a temporary name, read back from the disk, checked (tool None: it was checked before), and only then its name."""
    folder, name = os.path.split(target)
    if os.path.lexists(target) and not replace:
        raise Bad(f"{target} is there already. --replace puts the new one in its place")
    size = os.path.getsize(clip)
    if shutil.disk_usage(folder).free < size + (1 << 20):
        raise Bad(f"{folder} has no room for {size / 1e6:.1f} MB")
    part = os.path.join(folder, "." + name + ".part")
    try:
        with open(clip, "rb") as i, open(part, "wb") as o:
            shutil.copyfileobj(i, o, 1 << 20)
            settle(o)
        with open(clip, "rb") as i, open(part, "rb") as o:
            if sys.platform == "darwin":
                import fcntl
                fcntl.fcntl(o.fileno(), 48, 1)          # F_NOCACHE: from the stick, not from memory
            while True:
                x = i.read(1 << 20)
                if x != o.read(1 << 20):
                    raise Bad("The copy is not the same: the disk or the stick is not well")
                if not x:
                    break
        if tool:
            check(tool, part)
        os.replace(part, target)
    except OSError as e:
        raise Bad(f"It can not be written to {folder}: {e.strerror}") from e
    finally:
        try:
            os.unlink(part)
        except OSError:
            pass
    try:
        fd = os.open(folder, os.O_RDONLY)
        os.fsync(fd)
        os.close(fd)
    except OSError:
        pass
    return target


def stick_folder(folder, sub="CLIPS", ends=".rrclip", most=FILMS):
    """A folder with ExtendRR.txt in it is a stick: clips go into CLIPS there, long films into MOVIES."""
    if not os.path.isdir(folder):
        raise Bad(f"There is no folder {folder}")
    if any(os.path.isfile(os.path.join(folder, name)) for name in ("ExtendRR.txt", "RRMODS.txt")):
        folder = os.path.join(folder, sub)
        os.makedirs(folder, exist_ok=True)
    others = [n for n in os.listdir(folder) if n.lower().endswith(ends) and not n.startswith(".")]
    if len(others) >= most:
        say(f"There are {len(others)} of them in {folder}: the player lists the first {most} it finds")
    return folder


def arguments(argv):
    p = argparse.ArgumentParser(prog="make_clip.py", description="A video becomes a clip for VJ View and Rickroll. Use videos that are yours or that you may use.")
    p.add_argument("video", nargs="?", help="a video, or a finished .rrclip to copy")
    p.add_argument("-o", "--out", metavar="FILE", help="the clip; without it NAME.rrclip next to the video")
    p.add_argument("--to", metavar="FOLDER", help="a checked copy there too: a stick with ExtendRR.txt, or any folder")
    p.add_argument("--name", help="its name in the menu, up to 23 letters. rickroll: Rickroll takes this one first, 30 seconds of it at most")
    p.add_argument("--start", type=float, default=0, metavar="S", help="begin so many seconds into the video")
    p.add_argument("--length", type=float, default=0, metavar="S", help="so many seconds of it")
    p.add_argument("--fit", choices=["auto", "fill", "bars"], default="auto", help="fill the screen and cut the edges, or black bars")
    p.add_argument("--silent", action="store_true", help="without its sound")
    p.add_argument("--keep-level", action="store_true", help="its sound as loud as it is; without this all clips are about equally loud")
    p.add_argument("--rate", type=int, default=20, help="pictures a second, 5 to 25. The player's screen makes about 20")
    p.add_argument("--size", type=int, default=8500, help="bytes a picture, 2000 to 20000: larger looks better and lasts shorter")
    p.add_argument("--replace", action="store_true", help="a clip of that name may be replaced")
    p.add_argument("--check", metavar="FILE", help="only look whether a clip is whole")
    a = p.parse_args(argv)
    if bool(a.video) == bool(a.check):
        p.error("a video, or --check and a clip")
    if not (5 <= a.rate <= 25 and 2000 <= a.size <= 20000 and 0 <= a.start < 1e6 and 0 <= a.length < 1e6):
        p.error("--rate is 5 to 25, --size 2000 to 20000, --start and --length are seconds")
    return a


def main(argv):
    if "--movie" in argv or any(x.lower().endswith(".rrmovie") for x in argv):
        import make_movie
        return make_movie.run([x for x in argv if x != "--movie"])
    a = arguments(argv)
    with tempfile.TemporaryDirectory(prefix="rrclip-") as folder:
        tool = build(folder)
        if a.check:
            f = check(tool, a.check)
            say(f"{a.check} is whole: {f['pictures']} pictures, {f['seconds']} seconds, " + ("with sound" if f["channels"] != "0" else "silent"))
            return 0
        if a.video.lower().endswith(".rrclip"):
            check(tool, a.video)
            clip = a.video
            name = os.path.basename(clip)
            if not a.to:
                raise Bad("This is a clip already. --to FOLDER copies it")
        else:
            clip = os.path.join(folder, "made.rrclip")
            name = plain_name(a.name or os.path.splitext(os.path.basename(a.video))[0]) + ".rrclip"
            made = make(tool, folder, a.video, clip, a)
            back = check(tool, clip)
            if back["pictures"] != made["pictures"] or back["frames"] != made["sound"]:
                raise Bad("What was written is not what was made")
            db = float(made["psnr"])
            say(f"{int(made['bytes']) / 1e6:.1f} MB, {made['pictures']} pictures. " + ("It looks very close to the video" if db >= 34 else "It looks good" if db >= 29 else "A hard picture: blocks may show. A larger --size helps"))
            out = os.path.abspath(a.out) if a.out else os.path.join(os.path.dirname(os.path.abspath(a.video)), name) if not a.to else None
            if out:
                if not out.lower().endswith(".rrclip"):
                    raise Bad("The name of a clip ends in .rrclip")
                if not os.path.isdir(os.path.dirname(out)):
                    raise Bad(f"There is no folder {os.path.dirname(out)}")
                say("DONE " + place(tool, clip, out, a.replace))
        if a.to:
            say("DONE " + place(tool, clip, os.path.join(stick_folder(a.to), name), a.replace))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Bad as e:
        print("ERROR " + str(e), file=sys.stderr)
        sys.exit(1)
    except subprocess.TimeoutExpired:
        print("ERROR ffmpeg does not answer", file=sys.stderr)
        sys.exit(1)
    except KeyboardInterrupt:
        sys.exit(130)
