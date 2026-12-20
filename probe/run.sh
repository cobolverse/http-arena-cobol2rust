#!/bin/bash
# Probe: epoll against io_uring on this runner's kernel. Server on CPU 0, load on 1-3.
set -u
cd "$(dirname "$0")"
uname -a
cc -O2 -o lg2 lg2.c -lpthread && cc -O2 -o ep ep.c 2>/dev/null && cc -O2 -o iu3 iu3.c && cc -O2 -DQD=32 -DCQ=128 -DNB=256 -o iu_small iu5.c
run() { # label conns cmd...
  local label=$1 conns=$2; shift 2
  UF=12288 taskset -c 0 "$@" >/dev/null 2>&1 & local pid=$!; sleep 0.6
  local t0=$(awk '{print $14+$15}' /proc/$pid/stat)
  local out=$(taskset -c 1-3 ./lg2 3 $conns 4)
  local t1=$(awk '{print $14+$15}' /proc/$pid/stat)
  pkill -P $pid 2>/dev/null; kill $pid; wait $pid 2>/dev/null; sleep 0.4
  local rps=$(echo $out | awk '{print $1}')
  echo "| $label | $((conns*3)) | $rps | $(python3 -c "print(round(($t1-$t0)*10000/(max($rps,1)*4),2))") |" | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"
}
echo "| server | conns | responses/s | CPU us per response |" | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"
echo "|---|---|---|---|" >> "${GITHUB_STEP_SUMMARY:-/dev/null}"
for r in 1 2 3; do for c in 40 128; do
  run "C epoll" $c ./ep
  run "C io_uring big rings" $c ./iu3
  run "C io_uring small rings" $c ./iu_small
  run "pot epoll (cobol2rust)" $c ./pot-epoll
  run "pot io_uring (cobol2rust)" $c ./pot-uring
done; done
