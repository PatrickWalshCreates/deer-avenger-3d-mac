#!/bin/bash
# The cheats, each in a hunt with an empty save: ./cheats-test.sh. Uses work/static/engine and a folder of its own.
set -u
cd "$(dirname "$0")/.."
. Static/test-env.sh
P=$PWD; T=$(mktemp -d "${TMPDIR:-/tmp}/da3cheats.XXXXXX"); fail=0
keys=$(grep -o "NFSPC_KEYS='[^']*'" Static/hunt-test.sh | cut -d"'" -f2)
run(){ # name cheats cabinet-x:y frames extra-keys
 local k=$(tr ';' '\n' <<<"${keys//302:141/$3}${5:+;$5}" | sort -t: -k1.2n -s | paste -sd';' -)
 mkdir -p "$T/$1/work/static/save"; share "$P/work/native-disc" "$T/$1/work/native-disc"; cp "$P"/work/static/*.img "$T/$1/work/static/"
 (cd "$T/$1" && FRAMES=$4 NFSPC_KEYS="$k" && export FRAMES NFSPC_KEYS && pace && DA3_CHEATS=$2 INPUT_TRACE=1 SOUND_TRACE=1 NFSPC_HEADLESS=1 LONG_TEST=1 "$P/work/static/engine" >log 2>&1) || echo "stopped" >>"$T/$1/log"
}
check(){ if eval "$2"; then echo "PASS: $1"; else echo "FAIL: $1"; fail=1; fi; }
picked(){ grep -a 'pick\] 403ab0' "$T/$1/log" | sed -n 2p | grep -q "$2\$"; }
farts='F2100:49:1;F2106:49:0'
run_ guns 1000 150:420 1950; run_ quit 1000 5:5 300 'F100:27:1;F101:89:1;F102:27:0;F103:89:0'; run_ off 0000 150:420 700; run_ farts 0001 302:141 2250 "$farts"; run_ nofarts 0000 302:141 2250 "$farts"; wait
check 'the bazooka is in the cabinet and goes hunting' 'picked guns bazooka && grep -aq "Bazooka.hyp rb" "$T/guns/log"'
check 'without the cheat it is not' '! picked off bazooka'
save=$T/quit/work/static/save/CDDATA/savegame/Bambo.da3
check 'the save, written on quitting, has no trophies' '[[ $(size "$save") == 112 && -z $(xxd -p "$save" | tr -d "0\n") ]]'
check 'farts without berries' 'grep -aq "^\[wave\].*Fart01" "$T/farts/log" && ! grep -aq "^\[wave\].*Fart01" "$T/nofarts/log"'
check 'every run reached its end' '! grep -aqx stopped "$T"/{guns,off,farts,nofarts}/log && grep -aq "ExitProcess(1)" "$T/quit/log"'
[[ $fail == 0 ]] && rm -rf "$T" || echo "logs in $T"
exit $fail
