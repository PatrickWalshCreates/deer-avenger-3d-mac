#!/bin/bash
# Builds the Windows launcher and its setup program into work/release, in Git Bash. Nothing from the game goes in.
# KIT is the kit that tools/win_kit.py of the NFS Classics fork makes, DEPS the folder with its build tools (ziglang, nsis),
# WEBVIEW Microsoft's WebView2Loader.dll.
set -euo pipefail
cd "$(dirname "$0")/../.."
VERSION=0.12.1; NAME='Deer Avenger 3D'
KIT="${KIT:-$PWD/../nfs-kit/build/win/kit}"; DEPS="${DEPS:-$KIT/../deps}"
WEBVIEW="${WEBVIEW:-$LOCALAPPDATA/Programs/Need for Speed Classics/WebView2Loader.dll}"
out=work/release; mkdir -p "$out"; app=$(mktemp -d "$out/app.XXXXXX")
export ZIG_GLOBAL_CACHE_DIR="$(cygpath -w "$PWD/work/zig-cache")"
mkdir "$app/kit" "$app/kit/win" "$app/kit/mac" "$app/port" "$app/port/win"
for part in bin cc lib licenses overlay python recomp runtime COPYING NOTICE SOURCE.txt THIRD_PARTY_NOTICES.md VERSION; do cp -r "$KIT/$part" "$app/kit/"; done
cp "$KIT"/win/{app.manifest,install.py,run.py} "$app/kit/win/"; cp "$KIT/mac/game_variant.py" "$app/kit/mac/"
find "$app/kit" -name __pycache__ -prune -exec rm -rf {} +
cp Static/*.h Static/*.c Static/*.hooks Static/pack.py Launcher/disc.json "$app/port/"; cp Static/win/*.c "$app/port/win/"
cp Launcher/build_game.py Launcher/win/build_win.py "$app/"
cp -r Launcher/win/ui "$app/"; cp "$WEBVIEW" "$app/"; cp "$KIT/COPYING" "$app/LICENSE.txt"; cp NOTICE "$app/NOTICE.txt"
# A launcher whose build inputs differ from those of an installed game offers to update it.
build=$(cd "$app" && find port kit/recomp kit/lib build_game.py build_win.py -type f | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -c1-12)
sed -i "s/\"build\": \"[^\"]*\"/\"build\": \"$build\"/" "$app/port/disc.json"
zig="$DEPS/ziglang/zig.exe"
MSYS2_ARG_CONV_EXCL='*' "$zig" rc /:auto-includes gnu "/dDA3_VERSION_NUMBERS=${VERSION//./,},0" "/dDA3_VERSION_TEXT=\"$VERSION\"" /fo "$app/launcher.res" -- Launcher/win/launcher.rc
"$zig" c++ -target x86_64-windows-gnu -std=c++17 -O2 -s -Wall -Wextra -municode -fno-sanitize=undefined -Wl,--subsystem,windows \
  -o "$app/$NAME.exe" Launcher/win/main.cpp "$app/launcher.res" -lole32 -lshell32 -luuid -ldwmapi -lgdi32 -luser32
rm -f "$app/launcher.res" "$app"/*.pdb
# Fail if anything that looks like game data, or a path of this PC, got in.
if find "$app" \( -iname '*.hyp' -o -iname '*.bik' -o -iname '*.smk' -o -iname '*.wav' -o -iname '*.bmp' -o -iname '*.img' -o -iname '*.iso' -o -iname 'mod_*.c' -o -iname 'game_*.c' \) | grep .; then
  echo 'Game files in the package'; exit 1
fi
programs=$(find "$app" -iname '*.exe' -printf '%f|' | tr '|' '\n' | LC_ALL=C sort | tr '\n' '|')
[[ "$programs" == "$NAME.exe|python.exe|pythonw.exe|zig.exe|" ]] || { echo "Programs in the package: $programs"; exit 1; }
if grep -rlaiF -e "Users\\$USERNAME" -e "Users/$USERNAME" "$app"; then echo 'A path of this PC in these'; exit 1; fi
rm -rf "$out/app"; mv "$app" "$out/app"
"$DEPS/nsis/makensis.exe" -V2 "-DVERSION=$VERSION" "-DAPP=$(cygpath -w "$PWD/$out/app")" "-DOUT=$(cygpath -w "$PWD/$out/Deer-Avenger-3D-Windows-Setup.exe")" Launcher/win/setup.nsi
(cd "$out" && sha256sum Deer-Avenger-3D-Windows-Setup.exe | tee Deer-Avenger-3D-Windows-Setup.exe.sha256; du -h Deer-Avenger-3D-Windows-Setup.exe)
