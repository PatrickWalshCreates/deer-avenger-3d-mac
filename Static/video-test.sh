#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
. Static/test-env.sh
# The logo video plays, Esc skips it and the intro, and the credits play on the cabin TV.
S=work/static
colors(){ python3 - "$@" <<'PY'
import sys
f,x,y,w,h=sys.argv[1],*map(int,sys.argv[2:6])
d=open(f,'rb').read()[-921600:]
n=len({d[(j*640+i)*3:(j*640+i)*3+3] for j in range(y,y+h) for i in range(x,x+w)})
print(n)
PY
}
NFSPC_KEYS='F160:32:1;F165:32:0;F200:27:1;F205:27:0' DA3_VIDEO=150 NFSPC_HEADLESS=1 FRAMES=60 $S/engine >$S/video-test.log 2>&1 || { tail -3 $S/video-test.log; exit 1; }
[[ $(grep -c '^\[video\]' $S/video-test.log) == 2 ]]
grep -q '^\[snapshot\]' $S/video-test.log
[[ $(colors $S/video-150.ppm 0 0 640 480) -gt 50 ]] || { echo 'FAIL: logo picture'; exit 1; }
! grep -q '^\[screen\] 3' $S/video-test.log || { echo 'FAIL: skipping asked to quit'; exit 1; }
echo 'PASS: logo video, skipping, and the cabin afterwards'
NFSPC_KEYS='F5:m:24:190:-1:0;F22:m:24:190:0:1;F30:m:24:190:0:0' NFSPC_HEADLESS=1 INPUT_TRACE=1 FRAMES=1500 $S/engine >$S/video-test.log 2>&1 || { tail -3 $S/video-test.log; exit 1; }
grep -q '24,190 -> .* credits' $S/video-test.log
[[ $(colors $S/frame.ppm 70 100 360 270) -gt 20 ]] || { echo 'FAIL: the TV is blank'; exit 1; }
echo 'PASS: credits on the cabin TV'
