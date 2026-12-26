#!/bin/bash
# End-to-end test of work/release/app in Git Bash: test.sh <disc.iso>. Uses a throwaway folder, opens windows briefly.
set -u
cd "$(dirname "$0")/../.."
iso=$(realpath "$1"); T=$(mktemp -d "$PWD/work/launcher/test.XXXXXX"); mkdir "$T/bad" "$T/Zoë’s PC"
fail=0; check(){ if eval "$2"; then echo "PASS: $1"; else echo "FAIL: $1"; fail=1; fi; }
app="$PWD/work/release/app"; L="$app/Deer Avenger 3D.exe"; support="$T/Zoë’s PC/Deer Avenger 3D"; G="$support/Game"; logs="$support/logs"
export LOCALAPPDATA="$(cygpath -w "$T/Zoë’s PC")"; mkdir -p "$logs"; printf '[launcher]\r\nsound=0\r\nplayer=Zed\r\n' >"$support/launcher.ini"
# Only this test's processes: programs under $T, and the launcher that is started here.
ps_(){ powershell -NoProfile -Command "Get-Process | Where-Object { \$_.Path -and ((\$_.Path.StartsWith('$(cygpath -w "$T")') -and \$_.Name -eq 'Bambo') -or (\$_.Path -eq '$(cygpath -w "$L")' -and '$1' -eq 'all')) } | $2"; }
playing(){ [[ -n "$(ps_ game 'ForEach-Object Id')" ]]; }
stop(){ ps_ all 'Stop-Process -Force'; }
until_(){ local n=$(($2*4)); for ((i=0;i<n;i++)); do grep -aq "$1" "$logs/launcher.log" 2>/dev/null && return 0; sleep .25; done; return 1; }
builder(){ "$app/kit/python/python.exe" -X utf8 -u "$app/build_win.py" "$app" "$1" "$T/bad/$2" "$T/bad/$2.game" "$T/bad/$2.bmp" >"$T/bad/$2.log" 2>&1; }

# Bad images, while the real build runs.
head -c 3000000 /dev/urandom >"$T/bad/noise.iso"; head -c 150000000 "$iso" >"$T/bad/short.iso"; ln "$iso" "$T/bad/Jäger ’01.iso" 2>/dev/null || cp "$iso" "$T/bad/Jäger ’01.iso"
(builder "$T/bad/noise.iso" noise; builder "$T/bad/short.iso" short) & bad=$!
SECONDS=0; "$L" --build "$(cygpath -w "$T/bad/Jäger ’01.iso")" & until_ '[0-9] ready' 300; took=$SECONDS
check "built from the disc image in ${took}s" '[[ -x "$G/Bambo.exe" && -f "$G/build.txt" ]]'
sleep 1; check 'the build folder is gone' '[[ ! -e "$support/Build" ]]'
wait $bad
check 'noise is refused with an explanation' 'grep -q "^E This isn" "$T/bad/noise.log" && [[ ! -e "$T/bad/noise.game" ]]'
check 'a cut-off image is refused with an explanation' 'grep -q "^E " "$T/bad/short.log" && ! grep -q Traceback "$T/bad/short.log" && [[ ! -e "$T/bad/short.game" ]]'
stop; sleep 1

# Skip both videos, then Esc and Y.
NFSPC_KEYS='F40:27:1;F45:27:0;F80:27:1;F85:27:0;F260:27:1;F261:89:1;F262:27:0;F263:89:0' "$L" --play & pid=$!
until_ closed 20 || stop; wait $pid
check 'the launcher closes and the game goes on' 'playing'
for ((i=0;i<40;i++)); do playing || break; sleep 1; done
check 'the game quits on its own, and nothing comes back' '! playing && [[ -z "$(ps_ all "ForEach-Object Id")" ]] && ! grep -aq problem "$logs/launcher.log"'
check 'videos and cabin ran, and the log is there' '[[ $(grep -ac "^\[video\]" "$logs/game.log") == 2 ]]'
check 'the save is the player’s' '[[ -n "$(find "$support/save" -name "Zed.da3")" ]]'
stop

# A crash at once, and one after the launcher has closed.
DA3_SELFTEST=crash "$L" --play & until_ problem 20
check 'a crash at the start is explained' 'grep -aq "stopped unexpectedly" "$logs/launcher.log" && [[ -s "$logs/last-crash.log" ]]'
stop; sleep 1; rm -f "$logs/launcher.log" "$logs/last-crash.log"
DA3_SELFTEST='late crash' NFSPC_KEYS='F40:27:1;F45:27:0;F80:27:1;F85:27:0' "$L" --play & pid=$!; until_ closed 20 || stop; wait $pid
until_ problem 40; check 'a later crash reopens the launcher' 'grep -aq "stopped unexpectedly" "$logs/launcher.log" && [[ -s "$logs/last-crash.log" ]]'
stop; sleep 1

# Cancelling a rebuild keeps the working game.
before=$(stat -c %i "$G/Bambo.exe"); rm -f "$logs/launcher.log"; "$L" --build "$(cygpath -w "$iso")" & until_ building 20; sleep 6; stop; sleep 2
check 'an interrupted rebuild keeps the game' '[[ $(stat -c %i "$G/Bambo.exe") == '"$before"' ]]'
"$L" & until_ 'page ready' 20; sleep 1; check 'and the next start clears up after it' '[[ ! -e "$support/Build" ]]'; stop
rm -rf "$T/bad"; echo "files kept in $T"; exit $fail
