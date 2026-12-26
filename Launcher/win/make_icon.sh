#!/bin/bash
# Draws launcher.ico from the page's own artwork (ui/index.html?icon), with Edge, FFmpeg and Python. Only needed when that changes.
set -euo pipefail
cd "$(dirname "$0")"; T=$(mktemp -d)
"/c/Program Files (x86)/Microsoft/Edge/Application/msedge.exe" --headless --disable-gpu --no-first-run --user-data-dir="$(cygpath -w "$T/edge")" \
  --hide-scrollbars --default-background-color=00000000 --window-size=512,512 --force-device-scale-factor=1 \
  --screenshot="$(cygpath -w "$T/icon.png")" "file:///$(cygpath -m "$PWD/ui/index.html")?icon" 2>/dev/null
for n in 16 20 24 32 40 48 64 128 256; do ffmpeg -v error -y -i "$T/icon.png" -vf "crop=512:512:0:0,scale=$n:$n:flags=area" -pix_fmt rgba "$T/$n.png"; done
python - "$(cygpath -w "$T")" <<'PY'
import struct, sys
from pathlib import Path
files = [(n, Path(sys.argv[1], f'{n}.png').read_bytes()) for n in (16, 20, 24, 32, 40, 48, 64, 128, 256)]
head, at = struct.pack('<HHH', 0, 1, len(files)), 6 + 16 * len(files)
for n, data in files:
    head += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(data), at); at += len(data)
Path('launcher.ico').write_bytes(head + b''.join(d for _, d in files))
PY
rm -rf "$T" 2>/dev/null || true
