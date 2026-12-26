#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
. Static/test-env.sh
# Use frame-indexed host events. Timing depends on animation progress.
export NFSPC_KEYS='F5:m:351:176:-1:0;F22:m:351:176:0:1;F30:m:351:176:0:0;F570:m:302:141:-1:0;F600:m:302:141:0:1;F615:m:302:141:0:0;F840:40:1;F927:40:0;F1085:m:257:234:-1:0;F1100:m:257:234:0:1;F1110:m:257:234:0:0;F1620:m:225:174:-1:0;F1670:m:225:174:0:1;F1680:m:225:174:0:0'
export NFSPC_HEADLESS=1 INPUT_TRACE=1 FRAMES=1950
pace
work/static/engine >work/static/hunt-test.log 2>&1 || { tail -10 work/static/hunt-test.log; exit 1; }
grep -E 'pick\]|\.hyp|snapshot\]' work/static/hunt-test.log
grep -qi 'Rifle1.hyp rb' work/static/hunt-test.log
grep -Ei '(Winter|Spring|Summer|Fall)\.hyp rb' work/static/hunt-test.log
png work/static/frame.ppm work/static/hunt-test.png
