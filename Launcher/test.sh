#!/bin/bash
# End-to-end test of work/release: ./test.sh <disc.iso>. Uses a throwaway home folder, opens windows briefly.
set -u
cd "$(dirname "$0")/.."
iso=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); T=$(cd "$(mktemp -d "${TMPDIR:-/tmp}/da3.XXXXXX")" && pwd); mkdir "$T/home" "$T/volume" "$T/bad"
fail=0; check(){ if eval "$2"; then echo "PASS: $1"; else echo "FAIL: $1"; fail=1; fi; }
cp work/release/Deer-Avenger-3D-Mac.dmg "$T/d.dmg"
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$T/volume" "$T/d.dmg" || { echo 'cannot mount'; exit 1; }
A="$T/volume/Deer Avenger 3D.app"; R="$A/Contents/Resources"; support="$T/home/Library/Application Support/Deer Avenger 3D"
G="$support/Game/Deer Avenger 3D.app"; L=("$A/Contents/MacOS/DeerAvenger")
run(){ env HOME="$T/home" CFFIXED_USER_HOME="$T/home" DA3_TRACE_LAUNCHER=1 NFSPC_MUTE=1 "$@" 2>>"$T/trace" & pid=$!; }
until_trace(){ for ((i=0;i<$2*4;i++)); do [[ $(grep -c "$1" "$T/trace") -ge ${3:-1} ]] && return 0; sleep .25; done; return 1; }
log="$support/logs/game.log"
playing(){ pgrep -f "$T/home/.*/MacOS/Bambo" >/dev/null; }
until_log(){ for ((i=0;i<$2*4;i++)); do grep -q "launcher\] $1" "$log" 2>/dev/null && return 0; sleep .25; done; return 1; }
builder(){ /usr/bin/python3 -E -s -B "$R/build_game.py" "$R" "$1" "$T/bad/$2" "$T/bad/$2.app" "$T/bad/$2.bmp" >"$T/bad/$2.log" 2>&1; }

# Bad images, while the real build runs.
head -c 3000000 /dev/urandom >"$T/bad/noise.iso"; head -c 150000000 "$iso" >"$T/bad/short.iso"
(builder "$T/bad/noise.iso" noise; builder "$T/bad/short.iso" short) &
bad=$!
: >"$T/trace"; SECONDS=0
run "${L[@]}" --build "$iso"
until_trace 'launcher\] ready' 240; took=$SECONDS
check "built from the disk image in ${took}s" '[[ -x "$G/Contents/MacOS/Bambo" ]]'
check 'the built app has a valid signature' 'codesign --verify "$G"'
check 'the build folder is gone' '[[ ! -e "$support/Build" ]]'
kill $pid; wait $pid 2>/dev/null; wait $bad
check 'noise is refused with an explanation' 'grep -q "^E This isn" "$T/bad/noise.log" && [[ ! -e "$T/bad/noise.app" ]]'
check 'a cut-off image is refused with an explanation' 'grep -q "^E " "$T/bad/short.log" && ! grep -q Traceback "$T/bad/short.log" && [[ ! -e "$T/bad/short.app" ]]'

# Skip both videos, then Esc and Y. No frames are counted while the question waits, so Y must follow at once.
: >"$T/trace"; run env NFSPC_KEYS='F40:27:1;F45:27:0;F80:27:1;F85:27:0;F260:27:1;F261:89:1;F262:27:0;F263:89:0' "${L[@]}" --play
until_trace 'launcher\] closed' 20; for ((i=0;i<20;i++)); do kill -0 $pid 2>/dev/null || break; sleep .25; done
check 'the launcher closes and the game goes on' '! kill -0 $pid 2>/dev/null && playing'
for ((i=0;i<160;i++)); do playing || break; sleep .25; done
check 'the game quits on its own, and nothing comes back' '! playing && ! pgrep -f "$A/Contents/MacOS" >/dev/null && ! grep -q problem "$T/trace" "$log"'
check 'videos and cabin ran' '[[ $(grep -c "^\[video\]" "$support/logs/game.log") == 2 ]]'
pkill -f "$T/home/.*/MacOS/Bambo"

# A crash, at once and after the launcher has closed. The game turns into the launcher, whose trace is then in the game's log.
: >"$T/trace"; run env DA3_SELFTEST=crash "${L[@]}" --play
until_log problem 20; check 'a crash at the start is explained' 'grep -A1 "stopped unexpectedly" "$log" | grep -q "crash message test" && [[ -s "$support/logs/last-crash.log" ]]'
wait $pid 2>/dev/null; pkill -f "$A/Contents/MacOS/.*--crashed"; sleep 1
: >"$T/trace"; run "${L[@]}" --play; wait $pid 2>/dev/null; pkill -SEGV -f "$T/home/.*/MacOS/Bambo"
until_log problem 20; check 'a later crash reopens the launcher' 'pgrep -f "$A/Contents/MacOS/.*--crashed" >/dev/null && grep -q "stopped unexpectedly" "$log"'
pkill -f "$A/Contents/MacOS/.*--crashed"

# Cancelling a rebuild keeps the working game.
before=$(stat -f %i "$G"); : >"$T/trace"; run "${L[@]}" --build "$iso"; until_trace building 20; sleep 6; kill $pid; wait $pid 2>/dev/null
check 'an interrupted rebuild keeps the game' '[[ $(stat -f %i "$G") == '"$before"' ]] && codesign --verify "$G"'
sleep 3; hdiutil detach -quiet "$T/volume" || hdiutil detach -quiet -force "$T/volume"
echo "files kept in $T"; exit $fail
