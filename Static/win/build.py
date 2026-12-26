"""Builds the game on Windows for development, from "Deer Avenger 3.iso" in the current folder:

    <kit>/python/python.exe -I Static/win/build.py [--full]

KIT is the kit folder of "Need for Speed Classics" for Windows; it has the translator, the runtime and the compiler.
Everything goes to work/, the program to work/static/engine.exe; work/Play.cmd plays it. --full translates the disc again.
The launcher uses Launcher/win/build_game.py.
"""
import hashlib, importlib.util, json, os, shutil, subprocess, sys, zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.dont_write_bytecode = True
KIT = Path(os.environ.get('KIT') or Path(os.environ['LOCALAPPDATA'], 'Programs/Need for Speed Classics/kit'))
ROOT = Path(__file__).resolve().parents[2]
DISC, RECOMP, STATIC = (ROOT / 'work' / d for d in ('native-disc', 'recomp', 'static'))
OBJECTS = ROOT / 'work/objects'
spec = importlib.util.spec_from_file_location('kit_install', KIT / 'win/install.py')
kit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(kit)

INCLUDES = [a for d in ('overlay', 'runtime/win32', 'runtime/x86', 'runtime/compat/include') for a in ('-I', str(KIT / d))]
HOST = ['-march=x86-64-v2', '-include', str(KIT / 'runtime/compat/win_compat.h'), '-D__USE_MINGW_ANSI_STDIO=1', '-D_FILE_OFFSET_BITS=64', '-D_CRT_RAND_S']
GAME = ['-fwrapv', '-fno-strict-aliasing']
SYSTEM = ('system.c', 'text.c', 'audio.c')      # Static/win: these take windows.h or SDL as they are


def script(path, *args, **options):
    subprocess.run([sys.executable, '-X', 'utf8', KIT / 'win/run.py', path, *args], check=True, **options)


def translate():
    iso = ROOT / 'Deer Avenger 3.iso'
    manifest = json.loads((ROOT / 'Launcher/disc.json').read_text(encoding='utf-8'))
    with iso.open('rb') as f:
        if hashlib.file_digest(f, 'sha256').hexdigest() != 'c7fc5df29cf20a15c13f0471f2c2d2a4f0bb75d38e44bdbf917aa98941c1f794':
            raise ValueError('Requires the verified English disc')
    for folder in (DISC, RECOMP, OBJECTS):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
    subprocess.run([Path(os.environ['SystemRoot'], 'System32/tar.exe'), 'xf', iso, '-C', DISC, 'CDDATA', 'Setup.EXE', 'DA3.id'], check=True)
    program = zlib.decompress((DISC / 'Setup.EXE').read_bytes()[manifest['program_offset']:], -15)
    assert hashlib.sha256(program).hexdigest() == manifest['program_sha256']
    for place in (RECOMP, DISC / 'CDDATA'):
        (place / 'DA3.exe').write_bytes(program)

    def lift(m):
        tag = m['tag']
        args = [RECOMP / 'DA3.exe' if tag == 'game' else DISC / 'CDDATA' / m['file'], RECOMP / (tag + '.c')]
        if tag != 'game':
            args += ['--base', m['base'], '--table', tag]
        hooks = ROOT / 'Static' / (tag + '.hooks')
        if hooks.exists():
            args += ['--hooks', hooks]
        script(KIT / 'recomp/x86lift.py', *args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    with ThreadPoolExecutor(kit.jobs()) as pool:
        list(pool.map(lift, manifest['modules']))
    (RECOMP / 'coverage.txt').write_text(''.join(f"{Path(m['file']).name} {m['base']}\n" for m in manifest['modules']))


def compile_all():
    todo = [(f, '-O2', GAME, True) for f in RECOMP.glob('*_[0-9][0-9].c')]
    todo += [(STATIC / 'tables.c', '-O2', [], False), (ROOT / 'Static/main.c', '-O2', ['-I', str(STATIC)], False)]
    todo += [(ROOT / 'Static/win' / name, '-O2', [], False) for name in SYSTEM]
    todo.sort(key=lambda t: -t[0].stat().st_size)

    def one(t):
        source, opt, extra, keep = t
        o = OBJECTS / (source.stem + '.obj')
        if not (keep and o.exists() and o.stat().st_mtime > source.stat().st_mtime):
            host = [] if source.parent.name == 'win' else INCLUDES + HOST
            kit.compile_c(str(source), str(o), opt, host + extra)
        return str(o)
    with ThreadPoolExecutor(kit.jobs()) as pool:
        return list(pool.map(one, todo))


def main():
    os.chdir(ROOT)
    (STATIC / 'save').mkdir(parents=True, exist_ok=True)
    OBJECTS.mkdir(parents=True, exist_ok=True)
    if '--full' in sys.argv or not (RECOMP / 'coverage.txt').exists():
        translate()
    subprocess.run([sys.executable, '-X', 'utf8', '-c', 'import runpy,sys;sys.path.insert(0,sys.argv[2]);runpy.run_path(sys.argv[1])',
                    ROOT / 'Static/pack.py', KIT / 'recomp'], check=True, env={**os.environ, 'KIT': str(KIT)})
    kit.link(str(STATIC / 'engine.exe'), compile_all(), [str(KIT / 'lib/libpc_runtime.a'), str(KIT / 'lib/libSDL3.dll.a')], False, str(OBJECTS))
    shutil.copy2(KIT / 'bin/SDL3.dll', STATIC)
    # To play it: settings in work/player, saves in work/static/save, the log in work/play.log.
    (ROOT / 'work/Play.cmd').write_text('@echo off\ncd /d "%~dp0.."\nset "LOCALAPPDATA=%~dp0player"\nset NFSPC_LOG_STDERR=1\n'
                                        'title Deer Avenger 3D - keep this window open\necho The log goes to work\\play.log\n'
                                        'work\\static\\engine.exe >work\\play.log 2>&1\n', newline='\r\n')
    (ROOT / 'work/player').mkdir(exist_ok=True)


if __name__ == '__main__':
    main()
