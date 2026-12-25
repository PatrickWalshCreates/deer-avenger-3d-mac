#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
export KIT='/Applications/Need for Speed Classics PC Installer.app/Contents/Resources/kit'
mkdir -p work/optimized
printf '%s\n' work/recomp/{game,mod_*}_[0-9][0-9].c | xargs -n1 -P6 bash -c '
 file=${1##*/}
 target=work/optimized/${file%.c}.o
 if [[ ! -e "$target" || "$1" -nt "$target" ]];then
 clang -arch arm64 -O2 -fwrapv -fno-strict-aliasing -w -I"$KIT/runtime/x86" -c "$1" -o "$target"
 fi' _
