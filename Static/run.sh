#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
export KIT='/Applications/Need for Speed Classics PC Installer.app/Contents/Resources/kit'
export NFSPC_HEADLESS=1
S=work/static
mkdir -p "$S/save"
if [[ ! -e "$S/tables.o" || Static/pack.py -nt "$S/tables.o" || work/recomp/coverage.txt -nt "$S/tables.o" ]]; then
 python3 -B Static/pack.py
 clang -O2 -I"$KIT/runtime/x86" -c "$S/tables.c" -o "$S/tables.o"
fi
clang -O2 -I"$KIT/overlay" -I"$KIT/runtime/win32" -I"$S" -g -c Static/main.c -o "$S/main.o"
clang -O2 -fobjc-arc -c Static/audio.m -o "$S/audio.o"
clang -O2 -c Static/text.c -o "$S/text.o"
clang++ "$S/audio.o" "$S/text.o" -framework AVFoundation "$S/main.o" "$S/tables.o" "${OBJECTS:-work/recomp}"/{game,mod_*}_[0-9][0-9].o "$KIT/lib/libpc_runtime.a" "$KIT"/Frameworks/*.dylib -Wl,-rpath,"$KIT/Frameworks" -framework Cocoa -framework Metal -framework QuartzCore -o "$S/engine"
if [[ "${1:-}" == --build ]]; then exit 0;fi
ulimit -c 0
"$S/engine" > "$S/log" 2>&1 || { tail -10 "$S/log"; exit 1; }
tail -10 "$S/log"
