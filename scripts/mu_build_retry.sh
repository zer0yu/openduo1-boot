#!/bin/bash
# Run scripts/mu_test_build_vm.sh inside the mu-build VM with a hang watchdog:
# the stuart build occasionally deadlocks (idle python, no progress); kill and retry.
# usage: scripts/mu_build_retry.sh [tries] [seconds]
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"; TRIES="${1:-3}"; LIMIT="${2:-180}"
for t in $(seq 1 "$TRIES"); do
  orb -m mu-build -u root bash -c 'pkill -9 -f PlatformBuild.py; pkill -9 -f "BaseTools/Source/Python/build"; rm -f /tmp/mu_test_build.log' >/dev/null 2>&1
  orb -m mu-build -u root bash -c "(nohup bash $HERE/mu_test_build_vm.sh > /tmp/mu_test_build.log 2>&1 &)"
  for i in $(seq 1 $((LIMIT/5))); do
    sleep 5
    if orb -m mu-build -u root grep -q BUILD-DONE /tmp/mu_test_build.log 2>/dev/null; then
      orb -m mu-build -u root cat /tmp/mu_test_build.log | tail -4
      if orb -m mu-build -u root grep -q "fd rc=0" /tmp/mu_test_build.log; then exit 0; fi
      echo "BUILD FAILED:"; orb -m mu-build -u root bash -c 'grep -E "error:" /tmp/fd.log | grep -v Werror | head -5'; exit 2
    fi
  done
  echo "attempt $t: no result after ${LIMIT}s, retrying"
done
exit 1
