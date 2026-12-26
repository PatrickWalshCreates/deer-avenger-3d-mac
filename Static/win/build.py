"""Builds the game on Windows for development, from "Deer Avenger 3.iso" next to the README:

    <kit>/python/python.exe Static/win/build.py [--full]

KIT is the kit folder that tools/win_kit.py of the NFS Classics fork makes (see README). Everything goes to work/, the program
to work/static/engine.exe; work/Play.cmd plays it. --full translates the disc again.
The launcher's build is Launcher/win/build_win.py, which has most of the code.
"""
import json, os, shutil, sys
from pathlib import Path

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'Launcher/win'))
from build_win import compile_and_link, load_kit, read_disc, translate     # noqa: E402

KIT, WORK, PORT = Path(os.environ['KIT']), ROOT / 'work', ROOT / 'Static'
manifest = json.loads((ROOT / 'Launcher/disc.json').read_text(encoding='utf-8'))
if '--full' in sys.argv or not (WORK / 'recomp/coverage.txt').exists():
    for name in ('native-disc', 'recomp', 'objects'):
        shutil.rmtree(WORK / name, ignore_errors=True)
    (WORK / 'recomp').mkdir(parents=True)
    program = read_disc(ROOT / 'Deer Avenger 3.iso', WORK / 'native-disc', manifest)
    for folder in (WORK / 'recomp', WORK / 'native-disc/CDDATA'):
        (folder / 'DA3.exe').write_bytes(program)
    translate(ROOT, KIT, PORT, manifest, load_kit(KIT).jobs())
for name in ('static/save', 'objects', 'player'):
    (WORK / name).mkdir(parents=True, exist_ok=True)
compile_and_link(ROOT, KIT, PORT, WORK / 'static/engine.exe', False, keep=True)
shutil.copy2(KIT / 'bin/SDL3.dll', WORK / 'static')
# To play it: settings in work/player, saves in work/static/save, the log in work/play.log.
(WORK / 'Play.cmd').write_text('@echo off\ncd /d "%~dp0.."\nset "LOCALAPPDATA=%~dp0player"\nset NFSPC_LOG_STDERR=1\n'
                               'title Deer Avenger 3D - keep this window open\necho The log goes to work\\play.log\n'
                               'work\\static\\engine.exe >work\\play.log 2>&1\n', newline='\r\n')
