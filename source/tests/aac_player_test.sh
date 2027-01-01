#!/bin/sh
# aac_player_test.sh -- ExtendRR: is the AAC sound of Preview and the extra decks right? With the decoder of your own player program, in the emulator.
#
#   sh tests/aac_player_test.sh /path/to/rbp        rbp: from your own firmware 1.08. It is only read, and nothing of it stays here
#
# Makes songs with ffmpeg, plays them through src/platform/mp4.c and aac.c, and compares with ffmpeg's own decoder. Needs Docker
# and the image of tools/docker_test.sh. No part of the ordinary tests: they have a stand-in (host_aac.h), as the firmware is not ours to give away.
# Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
set -eu
player=${1:?where your rbp is}; cd "$(dirname "$0")/.."
player=$(cd "$(dirname "$player")" && pwd)/$(basename "$player")
exec docker run --rm --network none --memory 700m --cpus 2 -v "$(pwd)":/in:ro -v "$player":/rbp:ro "${DOCKER_TEST_IMAGE:-extendrr-test}" sh -eu -c '
cd /in; arm-linux-gnueabi-gcc -O2 -Wall -Wextra -static -marm -Wno-int-to-pointer-cast -Wl,-Ttext-segment=0x1000000 -o /tmp/t tests/aac_player_test.c src/platform/mp4.c src/platform/aac.c
bad=0
for one in "44100 1 96k" "44100 2 256k" "48000 2 128k" "44100 2 320k -movflags +faststart"; do set -- $one; rate=$1 ch=$2 kbit=$3; shift 3
    ffmpeg -v error -y -f lavfi -i "sine=frequency=220:sample_rate=$rate:duration=20,volume=3,tremolo=f=3:d=0.9" -f lavfi -i "anoisesrc=sample_rate=$rate:duration=20:amplitude=0.3:seed=3" -filter_complex "[0][1]amix=inputs=2,aformat=channel_layouts=$([ $ch = 1 ] && echo mono || echo stereo)$([ $ch = 1 ] || echo ,aphaser)" -c:a aac -aac_pns 0 -b:a $kbit "$@" /tmp/s.m4a
    ffmpeg -v error -y -flags2 +skip_manual -i /tmp/s.m4a -ac 2 -af "$([ $ch = 1 ] && echo "pan=stereo|c0=c0|c1=c0" || echo anull)" -f s16le /tmp/ref.raw
    echo "== $rate Hz, $ch channels, $kbit $*"; qemu-arm-static -cpu cortex-a9 /tmp/t /rbp /tmp/s.m4a /tmp/out.raw || bad=1
    python3 - <<P || bad=1
import array,sys
a=array.array("h",open("/tmp/ref.raw","rb").read()); b=array.array("h",open("/tmp/out.raw","rb").read())
def off(lag):
    n=min(len(a),len(b)-lag); return max(abs(a[i]-b[i+lag]) for i in range(8192,n,1))
lag=min((0,2048,4096),key=lambda l:sum(abs(a[i]-b[i+l]) for i in range(8192,60000)))
w=off(lag); print("PASS" if w<=2 and lag==0 else "FAIL","against ffmpeg: the worst of %d samples is %d off, shift %d frames"%(min(len(a),len(b)),w,lag//2)); sys.exit(not(w<=2 and lag==0))
P
done
[ $bad = 0 ] && echo "RESULT ALL_PASS" || { echo "RESULT FAIL"; exit 1; }'
