#!/bin/bash
# The CI check's way: pot unpinned (one process per CPU) in Docker, wrk -t2 -c256 on the same 4 CPUs.
set -u
here=$(cd "$(dirname "$0")" && pwd)
echo "| pot | seccomp | requests/s | loop |" | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"
echo "|---|---|---|---|" >> "${GITHUB_STEP_SUMMARY:-/dev/null}"
for r in 1 2 3; do for t in pot-epoll pot-off pot-uring; do for sec in default unconfined; do
  opts=""; [ $sec = unconfined ] && opts="--security-opt seccomp=unconfined --ulimit memlock=-1:-1"
  docker rm -f pb >/dev/null 2>&1 || true
  docker run -d --name pb --network host $opts $t >/dev/null; sleep 1
  wrk -t2 -c256 -d2s -s "$here/../tests/bench.lua" http://127.0.0.1:8080/ >/dev/null
  rps=$(wrk -t2 -c256 -d6s -s "$here/../tests/bench.lua" http://127.0.0.1:8080/ | awk '/Requests\/sec/ {print $2}')
  loop=$(docker logs pb 2>&1 | head -1)
  docker rm -f pb >/dev/null
  echo "| $t | $sec | $rps | $loop |" | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"
done; done; done
