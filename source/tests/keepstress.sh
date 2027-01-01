#!/bin/sh
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
# keepstress.sh TREE [SECONDS] [SEED]   The stress test of keepcheck against the keep of any tree.
# Nothing in TREE is changed. Two runs side by side in one container: small songs with the memory checker, and the real sizes without it.
# keepload.c after that: is any deck worse off with it than without? LOAD=0 leaves that out, LOAD=only runs nothing else, TABLE=1 with it only the memory.
# More: REAL=0 leaves out the second; TRACE=1 ROUNDS=n says all that happens (use the SEED and round of a FAULT line).
set -eu
here=$(cd "$(dirname "$0")" && pwd); tree=$(cd "$1/source" && pwd); secs=${2:-50}; seed=${3:-1}
name=keepcheck-stress-$$; img=${HOST_IMAGE:-extendrr-host}; docker image inspect "$img" > /dev/null 2>&1 || img=rrmods-host
docker run --rm --name "$name" --network none --cpus 2 --memory 1500m --memory-swap 1500m --pids-limit 4096 --security-opt seccomp=unconfined \
  -e SECONDS_="$secs" -e SEED="$seed" -e REAL="${REAL:-1}" -e LOAD="${LOAD:-1}" ${TABLE:+-e TABLE=1} ${TRACE:+-e TRACE=1} ${NOERR:+-e NOERR=1} ${ONLY:+-e ONLY="$ONLY"} ${ROUNDS:+-e ROUNDS="$ROUNDS"} \
  -v "$tree":/in:ro -v "$here":/mine:ro "$img" sh -c '
  set -u; mkdir -p /w/tests; cp -a /in/src /w/; cp /in/tests/host.h /w/tests/; cp /mine/host_keepstress_test.c /mine/keep_layout.h /mine/keepload.c /w/tests/; cd /w
  gcc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=undefined -o /tmp/small tests/host_keepstress_test.c -lm -lpthread || exit 2
  gcc -g -O2 -w -DST_REAL -o /tmp/real tests/host_keepstress_test.c -lm -lpthread || exit 2
  export SECONDS=$SECONDS_ ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0
  rc=0; r2=0; r3=0
  if [ "${LOAD:-1}" = 1 ]; then gcc -g -O2 -w -DST_REAL -o /tmp/load tests/keepload.c -lm -lpthread || exit 2; echo "== under full load, without and with"; /tmp/load || r3=$?; fi
  [ "${LOAD:-1}" = only ] && { gcc -g -O2 -w -DST_REAL -o /tmp/load tests/keepload.c -lm -lpthread && exec /tmp/load; }
  if [ "$REAL" = 1 ]; then /tmp/real > /tmp/real.txt 2>&1 & p=$!; fi
  echo "== small songs"; /tmp/small 2>&1 || rc=$?
  if [ "$REAL" = 1 ]; then wait $p || r2=$?; echo "== real sizes"; cat /tmp/real.txt; fi
  [ $rc = 0 ] && [ $r2 = 0 ] && [ $r3 = 0 ] && echo "KEEPSTRESS: ALL PASS" || { echo "KEEPSTRESS: FAILED ($rc $r2 $r3)"; exit 1; }'
