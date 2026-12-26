#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
. Static/test-env.sh
export FRAMES=120
build
NFSPC_HEADLESS=1 work/static/engine >work/static/log 2>&1 || { tail -10 work/static/log; exit 1; }
python3 - <<'PY'
from pathlib import Path
import re
p=Path('work/static')
log=(p/'log').read_text(errors='replace')
for dll in ('CK2','VxMath','Vx3D_D3DR','Da3','NemoLoaderR','Characters','Controllers','Collisions'):
 assert f'[attached] {dll}.dll -> 1' in log,dll
assert '[open] data/Menu.hyp rb' in log
m=re.search(r'\[snapshot\] frame=120 draws=(\d+) triangles=(\d+) pixels=(\d+)',log)
assert m and all(int(a)>b for a,b in zip(m.groups(),[30,500,100000]))
frame=(p/'frame.ppm').read_bytes().split(b'\n',3)[3]
assert len(frame)==640*480*3
assert len(set(frame[i:i+3] for i in range(0,len(frame),3)))>500
print('PASS: translated cabin startup and 120 rendered frames')
PY
png work/static/frame.ppm work/static/frame.png
NFSPC_KEYS='F12:87:1;F60:87:0;F62:38:1;F110:38:0' NFSPC_HEADLESS=1 INPUT_TRACE=1 work/static/engine >work/static/keys.log 2>&1
grep -q 'code=11 value=80 stateW=1' work/static/keys.log
grep -q 'stateUp=1' work/static/keys.log
grep -q 'stateW=0 stateUp=0' <(grep 'input\] 120 ' work/static/keys.log)
png work/static/frame.ppm work/static/move.png
echo 'PASS: W and Up key presses and releases reached the original CK2 input manager'
NFSPC_KEYS='F5:m:130:180:-1:0;F22:m:130:180:0:1;F30:m:130:180:0:0;F40:m:230:205:0:1;F55:m:230:205:0:0' NFSPC_HEADLESS=1 INPUT_TRACE=1 FRAMES=65 work/static/engine >work/static/pick.log 2>&1
grep -q '130,180 -> .* calendar' work/static/pick.log
grep -q '230,205 -> .* Door Hunt' work/static/pick.log
echo 'PASS: original CK2 picked calendar and Hunt door'
