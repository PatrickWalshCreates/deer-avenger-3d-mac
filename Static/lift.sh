#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
K='/Applications/Need for Speed Classics PC Installer.app/Contents/Resources/kit'
R=work/recomp
tag=${1:-game}
if [[ "$tag" == game ]];then
 python3 -B "$K/recomp/x86lift.py" "$R/DA3.exe" "$R/game.c" --hooks Static/game.hooks
else
 python3 -B "$K/recomp/x86lift.py" "work/native-disc/CDDATA/$2" "$R/$tag.c" --base "$3" --table "$tag" --hooks "Static/$tag.hooks"
fi
for f in "$R"/"$tag"_[0-9]*.c;do
 clang -w -I"$K/runtime/x86" -c "$f" -o "${f%.c}.o"
done
# pack.py loads the modules listed here.
[[ "$tag" == game ]] || grep -q "^$2 " "$R/coverage.txt" || echo "$2 $3 added by lift.sh" >>"$R/coverage.txt"
touch "$R/coverage.txt"
