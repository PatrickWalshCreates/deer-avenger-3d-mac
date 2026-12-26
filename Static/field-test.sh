#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
. Static/test-env.sh
export NFSPC_HEADLESS=1 LONG_TEST=1 SOUND_TRACE=1 INPUT_TRACE=1 FRAMES=12500
export NFSPC_KEYS='F5:m:351:176:-1:0;F22:m:351:176:0:1;F30:m:351:176:0:0;F570:m:302:141:-1:0;F600:m:302:141:0:1;F615:m:302:141:0:0;F840:40:1;F927:40:0;F1085:m:257:234:-1:0;F1100:m:257:234:0:1;F1110:m:257:234:0:0;F1620:m:225:174:-1:0;F1670:m:225:174:0:1;F1680:m:225:174:0:0;F2030:38:1;F2180:38:0;F2250:49:1;F2265:49:0;F2450:50:1;F2465:50:0;F2780:51:1;F2795:51:0;F3200:32:1;F3215:32:0;F3700:67:1;F3715:67:0;F4050:66:1;F4065:66:0'
pace
work/static/engine >work/static/field-test.log 2>&1 || { tail -10 work/static/field-test.log;exit 1; }
grep -Ei '^\[wave\].*music_|^\[snapshot\]|sound error' work/static/field-test.log
grep -qi 'Winter.hyp rb' work/static/field-test.log
png work/static/frame.ppm work/static/field-test.png
