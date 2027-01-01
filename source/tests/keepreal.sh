#!/bin/sh
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
# keepreal.sh TREE [part ...]   src/mods/keep of TREE inside the player's own program, in the emulator: see keepreal/keepreal.c. Nothing in TREE
# is changed; no network, no sound, no stick. Parts (all of them if none is named): 8 16 32 = a stick that is pulled before the copy is there, and
# a loop of so many beats, at 0, +16 and -16 %, with and without Master Tempo, on a WAV and an MP3; memory = the other cases;
# saved = the player's own saved loop; layout = keep_layout.h against what the player's load writes; far = a long loop of keep's, also of two FLACs; back = the stick is in again;
# kinds = both decks with an MP3, then a WAV, then a FLAC: copied whole, then pulled;
# refuse = the engine takes no loop when ours is asked for: is it asked again until one runs? mix = pulled in the middle of a mix, then what Automix does;
# restart = TRACK SEARCH back inside memory: both decks set back to the beginning while they play, an MP3, a WAV, a FLAC;
# stop = USB STOP by the player's own request, with both decks standing or one playing: whole songs stay, the stick is free, then they play on; a part goes the stock way;
# pull = two FLACs on a stick of 4 MB/s that is pulled 17 s and 7 s after they were loaded, as on the player with test14, in real time.
# four = the same with only MEMORY MB free (77: decks 3 and 4 have a FLAC of 50 MB each), once more with the stick in again and pulled again 5 s later; twice = that with enough memory;
# Needs the unpacked program (FIRMWARE, default _bench/firmware-xdj-rr-1.08), which never gets into a tree. KEEP=off: the player without keep.
# One part after the other, SIDE=2 = side by side: each is a container of up to 1500 MB. READY=folder: what is built is kept there and taken from there the next time, for the same TREE only. LOGS=1: with the module's own log lines.
set -eu
here=$(cd "$(dirname "$0")" && pwd); tree=$(cd "$1/source" && pwd); shift; fw=${FIRMWARE:-$here/../../../../_bench/firmware-xdj-rr-1.08}
[ -d "$fw/rootfs" ] || fw=$here/../../../_bench/firmware-xdj-rr-1.08
[ -d "$fw/rootfs" ] || { echo "KEEPREAL: no program to run, set FIRMWARE"; exit 2; }
fw=$(cd "$fw" && pwd); name=keepreal-$$; out=$(mktemp -d "${TMPDIR:-/tmp}/keepreal.XXXXXX"); trap 'rm -rf "$out"' EXIT
img=${BENCH_IMAGE:-extendrr-bench}; docker image inspect "$img" > /dev/null 2>&1 || img=rrmods-bench
box="docker run --pull never --rm --network none --memory 1500m --memory-swap 1500m --pids-limit 4096 --shm-size 512m -v $fw/rootfs:/rr:ro -v $out:/out"
if [ -n "${READY:-}" ] && [ -f "$READY/keep.so" ]; then cp -R "$READY/keep.so" "$READY/songs" "$out/"; else
$box --name $name-lib --cpus 2 -v "$tree":/in:ro "$img" sh -c '
  mkdir /libs /w; for f in libc.so.6 libpthread.so.0 libm.so.6 ld-linux.so.3; do cp -L /rr/lib/$f /libs/; done
  cd /in && tar cf - --exclude=./build --exclude=./work . | tar xf - -C /w && cd /w
  sed -i -e "s|^# 2a\. Color FX DSP tests.*|exit 0|" build.sh; grep -q "^exit 0" build.sh || exit 1
  awk "/&xrr_mod_/ && !/xrr_mod_(flac|keep)/ {next} {print}" src/core/modules.c > m; cp m src/core/modules.c
  BENCH_ONLY=1 RR_RUNTIME=/libs sh build.sh > /out/build.log 2>&1 || { tail -5 /out/build.log; exit 1; }; set -- build/*.so; [ $# = 1 ] && [ -f "$1" ] || { echo "KEEPREAL: which of them is the module: $*"; exit 1; }; cp "$1" /out/keep.so
  mkdir /out/songs; cd /out/songs; for l in 100 40; do ffmpeg -loglevel error -f lavfi -i "anoisesrc=d=$l:c=pink:a=0.5:seed=$l:r=44100" -ac 2 -c:a pcm_s16le n$l.wav; lame --quiet --cbr -b 320 n$l.wav n$l.mp3; done
  for l in 325 310 100 40; do ffmpeg -loglevel error -f lavfi -i "anoisesrc=d=$l:c=pink:a=0.5:seed=$l:r=44100" -ac 2 -sample_fmt s16 -c:a flac n$l.flac; done; for l in 325 310; do ffmpeg -loglevel error -f lavfi -i "anoisesrc=d=$l:c=pink:a=0.5:seed=$l:r=44100" -ac 2 -c:a pcm_s16le n$l.wav; lame --quiet --cbr -b 320 n$l.wav n$l.mp3; done' || { echo "KEEPREAL: did not build"; exit 1; }
[ -z "${READY:-}" ] || { mkdir -p "$READY"; cp -R "$out/keep.so" "$out/songs" "$READY/"; }; fi
one() {                                          # part, songs (one name: its .wav and its .mp3), cases
  case "$2" in *" "*) s1=${2% *}; s2=${2#* };; *) s1=$2.wav; s2=$2.mp3;; esac
  $box --name "$name-$1" --cpus 2 -v "$fw/pdj/pdj":/app:ro -v "$here":/p:ro "$img" sh -c '
    mkdir -p /tmp/l /dev/shm/extendrr /media/usb1/sdb1; for f in libc.so.6 libm.so.6 libpthread.so.0 libdl.so.2 ld-linux.so.3; do ln -s /rr/lib/$f /tmp/l/; done; cp /out/songs/'"$s1"' /out/songs/'"$s2"' /media/usb1/sdb1/
    arm-linux-gnueabi-gcc -shared -fPIC -O2 -marm -march=armv7-a -mfloat-abi=softfp -mfpu=neon -fno-stack-protector -fno-builtin -w -nostdlib -o /tmp/pr.so /p/keepreal/keepreal.c -L/tmp/l -l:libc.so.6 -l:libpthread.so.0 -l:libdl.so.2 -lgcc -Wl,-rpath-link,/rr/lib || exit 1
    printf "rrfx = on\nflac = on\nbrowse = off\nsplash = off\nkeep_songs = '"${KEEP:-on}"'\n#bare\n" > /dev/shm/extendrr/config
    cd /tmp; timeout 1500 qemu-arm-static -L /rr -E LD_PRELOAD=/tmp/pr.so -E LD_LIBRARY_PATH=/rr/lib:/rr/usr/lib -E LIB=keep.so -E MEMORY='"${MEMORY:-0}"' -E PACE='"${PACE:-15}"' -E SONG1='"$s1"' -E SONG2='"$s2"' -E CASES='"$3"' /app/rbp 2>&1 | grep -a "^PASS\|^FAIL\|^==\|^  \|KEEPREAL\|ault"
    grep -a "KEEP\|CRASH\|REFUSED" /dev/shm/extendrr/extendrr.log | cut -c1-230 > /out/'"$1"'.log' > "$out/$1.txt" 2>&1
}
[ $# -gt 0 ] || set -- 8 16 32 memory
go() { if [ "${SIDE:-1}" -gt 1 ]; then "$@" & else "$@" || true; fi; }      # one container after the other: seven at once took all the memory Docker had (26 December)
pull() ( PACE=10; one pull "n325.flac n310.flac" pulled:17:7:4 )            # real time, this part only
four() ( PACE=10; MEMORY=${MEMORY:-77}; k=${3:-flac}; one "four$1" "n325.$k n310.$k" "pulled:${4:-17:7:4}$2" )      # what is free with a FLAC of 50 MB each on decks 3 and 4 (keepload.c)
again() ( PACE=10; one "again-$1" "n40.$1 n100.$1" restart )       # real time too: how fast the decoder is there again
for p in "$@"; do case $p in
  layout) go one layout n40 layout ;;
  saved) go one saved n100 saved:64/saved:128 ;;
  far) go one far n100 far:50; go one farflac "n325.flac n310.flac" far:250 ;;
  back) go one back n100 back:50 ;;
  pull) go pull ;;
  four) go four "" "" ;; fourback) go four back :25 ;;
  twice) (PACE=10; go one twice "n325.flac n310.flac" pulled:17:7:4:25) ;;
  refuse) go one refuse n100 refuse:30 ;;
  mix) go one mix n100 mix ;;
  stop) for k in mp3 wav flac; do go one "stop-$k" "n40.$k n100.$k" stop:part/stop:both/stop:one; done ;;
  stop-*) k=${p#stop-}; go one "stop-$k" "n40.$k n100.$k" stop:part/stop:both/stop:one ;;
  restart) for k in mp3 wav flac; do go again "$k"; done ;;
  restart-*) go again "${p#restart-}" ;;
  kinds) for k in mp3 wav flac; do go one "$k" "n40.$k n100.$k" whole; done ;;
  memory) go one memory n40 once/whole; go one early n100 early; go one dying n100 dying ;;
  *) go one "$p" n100 "loop:$p:0:0:16:1/loop:$p:16:0:-16:1/loop:$p:-16:0:0:1/loop:$p:0:1:16:0/loop:$p:16:1:-16:0/loop:$p:-16:1:0:0" ;;
esac; done; wait
rc=0; for f in "$out"/*.txt; do cat "$f"; [ -z "${LOGS:-}" ] || grep "KEEP" "${f%.txt}.log" 2>/dev/null | cut -c1-230 | sed "s/^/    | /"; grep -q "^KEEPREAL: .* 0 failures" "$f" || { rc=1; echo "--- log"; cat "${f%.txt}.log" 2>/dev/null; }; done
[ $rc = 0 ] && echo "KEEPREAL: ALL PASS" || echo "KEEPREAL: FAILED"; exit $rc
