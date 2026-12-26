#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
. Static/test-env.sh
# Walk to the calendar, then change season faster than its sound finishes.
K='F5:m:130:180:-1:0;F22:m:130:180:0:1;F30:m:130:180:0:0'
for f in $(seq 500 40 940);do K="$K;F$f:m:382:173:0:1;F$((f+8)):m:382:173:0:0";done
export NFSPC_KEYS="$K" FRAMES=1100;pace
NFSPC_HEADLESS=1 INPUT_TRACE=1 SOUND_TRACE=1 work/static/engine >work/static/season-test.log 2>&1 || { tail -3 work/static/season-test.log; exit 1; }
n=$(grep -c 'play .*Season_select.wav' work/static/season-test.log || true)
[[ "$n" -ge 3 ]] || { echo "only $n season changes"; exit 1; }
echo "PASS: $n rapid season changes"
