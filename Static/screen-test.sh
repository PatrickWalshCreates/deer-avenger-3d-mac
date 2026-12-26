#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
. Static/test-env.sh
# Esc shows "Would you like to quit?" over the game. N resumes and Y quits. The picture itself is
# one presented frame, so the answer is scripted for the frame after it.
log=work/static/screen-test.log
run(){ NFSPC_KEYS="F100:27:1;F101:$1:1;F102:27:0;F103:$1:0" NFSPC_HEADLESS=1 FRAMES=200 work/static/engine >$log 2>&1 || true; }
check(){ grep -q "$1" $log || { echo "FAIL: $2"; tail -3 $log; exit 1; }; }
run 78
check '^\[screen\] 3 after' 'no quit question'
check '^\[snapshot\] frame=200' 'N did not resume'
python3 - <<'PY'
d=[open(f'work/static/{n}.ppm','rb').read()[-640*480*3:] for n in ('screen-2','screen-3','frame')]
box=lambda f,x,y,w,h:b''.join(f[(j*640+x)*3:(j*640+x+w)*3] for j in range(y,y+h))
colors=lambda b:len({b[i:i+3] for i in range(0,len(b),3)})
assert colors(box(d[0],186,195,268,90))>200 and not any(box(d[0],0,0,640,190)),'loading picture'
assert colors(box(d[1],0,0,640,190))>500,'the game is not visible behind the question'
assert box(d[1],221,193,198,94)!=box(d[2],221,193,198,94),'question picture'
PY
run 89
check 'ExitProcess(1)' 'Y did not quit'
! grep -q '^\[snapshot\]' $log
echo 'PASS: loading picture, quit question, N resumes and Y quits'
