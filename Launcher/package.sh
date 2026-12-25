#!/bin/bash
# Builds the launcher app and its disk image into work/release. Nothing from the game goes in.
# KIT is the kit folder of "Need for Speed Classics PC Installer" 0.1.2 (GPL-3.0-or-later):
# https://github.com/sanyokkua/nfs-classics-pc-recompile/tree/v0.1.2
set -euo pipefail
cd "$(dirname "$0")/.."
KIT="${KIT:-/Applications/Need for Speed Classics PC Installer.app/Contents/Resources/kit}"
[[ "$(cat "$KIT/VERSION")" == 0.1.2 ]] || { echo "This needs kit 0.1.2 (set KIT)"; exit 1; }
out=work/release; name='Deer Avenger 3D'
mkdir -p "$out" work/modules
stage=$(mktemp -d "$out/stage.XXXXXX"); app="$stage/$name.app"; res="$app/Contents/Resources"
mkdir -p "$app/Contents/MacOS" "$res/kit" "$res/port"
swiftc -O -swift-version 5 -target arm64-apple-macos15 -module-cache-path "$PWD/work/modules" \
  Launcher/{main,Game,Art}.swift -o "$app/Contents/MacOS/DeerAvenger"
cp Launcher/Info.plist "$app/Contents/"
for part in recomp runtime overlay lib Frameworks licenses COPYING NOTICE SOURCE.txt THIRD_PARTY_NOTICES.md; do
  ditto --noextattr --noqtn "$KIT/$part" "$res/kit/$part"
done
cp Static/*.h Static/*.c Static/*.m Static/*.hooks Static/pack.py Launcher/disc.json Launcher/Game.plist "$res/port/"
cp Launcher/build_game.py "$res/"
cp "$KIT/COPYING" "$res/LICENSE.txt"
# A launcher whose build inputs differ from those of an installed game offers to update it.
build=$(cd "$res" && find port kit/recomp kit/lib build_game.py -type f | LC_ALL=C sort | xargs shasum -a 256 | shasum -a 256 | cut -c1-12)
sed -i '' "s/\"build\": \"[^\"]*\"/\"build\": \"$build\"/" "$res/port/disc.json"
icons="$stage/AppIcon.iconset"; mkdir "$icons"
"$app/Contents/MacOS/DeerAvenger" --icon "$stage/icon.png"
for n in 16 32 128 256 512; do
  sips -z $n $n "$stage/icon.png" --out "$icons/icon_${n}x$n.png" >/dev/null
  sips -z $((n*2)) $((n*2)) "$stage/icon.png" --out "$icons/icon_${n}x$n@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$res/AppIcon.icns"
# SIGN may name a Developer ID; without one the app is signed ad hoc and macOS asks before opening it.
codesign --force --options runtime --sign "${SIGN:--}" "$app"
codesign --verify --strict "$app"
# Fail if anything that looks like game data got in.
if find "$app" \( -iname '*.hyp' -o -iname '*.bik' -o -iname '*.smk' -o -iname '*.wav' -o -iname '*.dll' -o -iname '*.exe' -o -iname '*.bmp' -o -iname '*.img' \) | grep .; then
  echo 'Game files in the package'; exit 1
fi
mkdir "$stage/disk"; ditto "$app" "$stage/disk/$name.app"; ln -s /Applications "$stage/disk/Applications"
hdiutil create -quiet -ov -volname "$name" -srcfolder "$stage/disk" -format UDZO "$out/Deer-Avenger-3D-Mac.dmg"
rm -rf "$out/$name.app"; mv "$app" "$out/"; rm -rf "$stage"
(cd "$out" && shasum -a 256 Deer-Avenger-3D-Mac.dmg | tee Deer-Avenger-3D-Mac.dmg.sha256; du -h Deer-Avenger-3D-Mac.dmg)
