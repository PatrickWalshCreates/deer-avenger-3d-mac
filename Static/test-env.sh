# Sourced by the *-test.sh scripts, from the folder that holds work/. The checks are the same on macOS and in Git Bash on
# Windows; this gives the few Mac tools they use another name there.
if [[ "$(uname)" == Darwin ]]; then
 export DA3_FPS=108                         # the speed the scripts were written at; the game can now draw much faster
 build(){ Static/optimize.sh; OBJECTS=work/optimized Static/run.sh --build; }
 png(){ sips -s format png "$1" --out "$2" >/dev/null; }
 size(){ stat -f %z "$1"; }
 share(){ ln -s "$1" "$2"; }                 # a folder seen from a second place
 pace(){ :; }
 run_(){ run "$@" & }                      # several games at once
else
 PATH="$(cygpath "$PWD")/work/static:$PATH"  # SDL3.dll
 export KIT="${KIT:-$PWD/../nfs-kit/build/win/kit}"  # tools/win_kit.py of the NFS Classics fork makes it
 mkdir -p work/player; export LOCALAPPDATA="$(cygpath -w "$PWD/work/player")"  # never the player's own saves
 export DA3_FPS=60
 python3(){ "$KIT/python/python.exe" -X utf8 "$@"; }
 build(){ python3 Static/win/build.py; }
 png(){ python3 Static/win/png.py "$1" "$2"; }
 size(){ stat -c %s "$1"; }
 share(){ MSYS_NO_PATHCONV=1 cmd /c mklink /J "$(cygpath -w "$2")" "$(cygpath -w "$1")" >/dev/null; }
 run_(){ run "$@"; }                       # one at a time: they would slow each other down
 # The scripts count frames, at 108 a second. The game is held at 60 here, and
 # this moves every step to the same moment. The camera stops a little further left here, so the door is clicked in its middle.
 pace(){
  export FRAMES=$((FRAMES*60/108))
  export NFSPC_KEYS=$(tr ';' '\n' <<<"${NFSPC_KEYS//m:257:234/m:268:234}" | awk -F: -v OFS=: '{$1="F" int(substr($1,2)*60/108);print}' | paste -sd';' -)
 }
fi
