"""Builds the game on the player's Mac from their own disc image.

  build_game.py <resources> <disc.iso> <build folder> <Game.app> <Title.bmp>

<resources> holds kit/ (the recompiler and its runtime) and port/ (this project's Static folder).
Progress goes to stdout as lines "P <percent> <text>", a failure as "E <text>", and "T" once
the disc's title picture is in <Title.bmp>, for the launcher to show. The finished
app replaces <Game.app> only at the very end, so a failed build never harms a working one.
"""
import hashlib, json, os, shutil, struct, subprocess, sys, zlib
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

class Problem(Exception):
    """Something the player can act on; shown as it is."""

def say(percent, text):
    print('P', percent, text, flush=True)

def run(args, what, **options):
    p = subprocess.run([str(a) for a in args], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **options)
    if p.returncode:
        print(p.stdout.decode(errors='replace')[-4000:], flush=True)
        raise Problem(what)
    return p.stdout.decode(errors='replace')

def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def read_disc(iso, disc, manifest):
    say(2, 'Reading the disc image')
    disc.mkdir(parents=True)
    # Windows has bsdtar too. It gets the image as its input there: names in other alphabets don't survive its command line.
    tar = [Path(os.environ['SystemRoot'], 'System32/tar.exe'), 'xf', '-'] if os.name == 'nt' else ['/usr/bin/bsdtar', 'xf', iso]
    with iso.open('rb') as image:
        run(tar + ['CDDATA', 'Setup.EXE', 'DA3.id'], 'This isn’t a Deer Avenger 3D disc image, or the file is damaged.',
            cwd=disc, stdin=image, creationflags=0x08000000 if os.name == 'nt' else 0)
    say(8, 'Checking the disc')
    wrong = [name for name, digest in manifest['files'].items()
             if not (disc / name).is_file() or sha256(disc / name) != digest]
    if wrong:
        print('unexpected files:', wrong, flush=True)
        raise Problem('This is a different release of Deer Avenger 3D. Only the original English disc is supported.')
    data = [f for f in (disc / 'CDDATA/Data').rglob('*') if f.is_file()]
    if len(data) != manifest['data_files'] or sum(f.stat().st_size for f in data) != manifest['data_bytes']:
        raise Problem('Some of the game’s files are missing from this disc image. Try making it again.')
    # The Wise installer keeps the program in a raw DEFLATE stream.
    program = zlib.decompress((disc / 'Setup.EXE').read_bytes()[manifest['program_offset']:], -15)
    if hashlib.sha256(program).hexdigest() != manifest['program_sha256']:
        raise Problem('The game’s program on this disc is not the one this port supports.')
    return program

def make_icon(resources, build, picture):
    """Bambo's portrait from the title picture; the launcher's icon if that fails."""
    folder, large = build / 'AppIcon.iconset', build / 'icon.png'
    folder.mkdir()
    try:
        run([resources.parent / 'MacOS/DeerAvenger', '--game-icon', picture, large], 'No icon.', timeout=30)
        for n in (16, 32, 128, 256, 512):
            run(['sips', '-z', n, n, large, '--out', folder / f'icon_{n}x{n}.png'], 'No icon.')
            run(['sips', '-z', 2 * n, 2 * n, large, '--out', folder / f'icon_{n}x{n}@2x.png'], 'No icon.')
        run(['iconutil', '-c', 'icns', folder, '-o', build / 'AppIcon.icns'], 'No icon.')
        return build / 'AppIcon.icns'
    except (Problem, OSError, subprocess.TimeoutExpired) as error:
        print('icon:', error, flush=True)
        return resources / 'AppIcon.icns'

def main(resources, iso, build, app, picture):
    kit, port = resources / 'kit', resources / 'port'
    manifest = json.loads((port / 'disc.json').read_text())
    build.parent.mkdir(parents=True, exist_ok=True)
    if shutil.disk_usage(build.parent).free < 1500 * 1000 * 1000:
        raise Problem('Building needs 1.5 GB of free disk space.')
    if build.exists():
        shutil.rmtree(build)
    recomp, static, disc = build / 'work/recomp', build / 'work/static', build / 'work/native-disc'
    objects = build / 'objects'
    for folder in (recomp, static, objects):
        folder.mkdir(parents=True)
    (build / 'Static').symlink_to(port)
    # Work from a plain copy: a downloaded app may run from a read-only place, and Python could not
    # load the decoder library from there without a second Gatekeeper question.
    shutil.copytree(kit / 'recomp', build / 'recomp')
    program = read_disc(iso, disc, manifest)
    (recomp / 'DA3.exe').write_bytes(program)
    start, size = manifest['title']
    dib = program[start:start + size]
    picture.write_bytes(b'BM' + struct.pack('<III', len(dib) + 14, 0, 54) + dib)
    print('T picture', flush=True)

    jobs = max(2, int(subprocess.run(['sysctl', '-n', 'hw.perflevel0.physicalcpu'], capture_output=True).stdout or 4))
    sdk = run(['xcrun', '--show-sdk-path'], 'Apple’s Command Line Tools are not working.').strip()
    clang = ['xcrun', 'clang', '-isysroot', sdk, '-arch', 'arm64', '-mmacosx-version-min=15.0', '-w', '-O2']
    includes = ['-I', kit / 'overlay', '-I', kit / 'runtime/win32', '-I', kit / 'runtime/x86', '-I', static]

    say(10, 'Translating the game for Apple Silicon')
    def translate(module):
        name, base, tag = module['file'], module['base'], module['tag']
        source = recomp / 'DA3.exe' if tag == 'game' else disc / 'CDDATA' / name
        args = ['/usr/bin/python3', '-E', '-s', '-B', build / 'recomp/x86lift.py', source, recomp / (tag + '.c')]
        if tag != 'game':
            args += ['--base', base, '--table', tag]
        if (port / (tag + '.hooks')).exists():
            args += ['--hooks', port / (tag + '.hooks')]
        run(args, 'Translating ' + name + ' failed.')
    with ThreadPoolExecutor(jobs) as pool:
        tasks = [pool.submit(translate, m) for m in manifest['modules']]
        for i, task in enumerate(as_completed(tasks), 1):
            task.result()
            say(10 + 20 * i // len(tasks), 'Translating the game for Apple Silicon')
    (recomp / 'coverage.txt').write_text(''.join(
        f"{Path(m['file']).name} {m['base']}\n" for m in manifest['modules']))
    run(['/usr/bin/python3', '-E', '-s', '-B', port / 'pack.py'], 'Preparing the program failed.',
        cwd=build, env={**os.environ, 'KIT': str(build)})

    sources = [(f, ['-fwrapv', '-fno-strict-aliasing']) for f in recomp.glob('*_[0-9][0-9].c')]
    sources += [(static / 'tables.c', []), (port / 'main.c', ['-DGAME_TITLE="Deer Avenger 3D"']), (port / 'audio.m', ['-fobjc-arc']), (port / 'text.c', [])]
    sources.sort(key=lambda s: -s[0].stat().st_size)
    def compile_(source):
        file, extra = source
        run(clang + extra + includes + ['-c', file, '-o', objects / (file.stem + '.o')], 'Compiling ' + file.name + ' failed.')
    text = 'Compiling the game'
    say(30, text)
    with ThreadPoolExecutor(jobs) as pool:
        tasks = [pool.submit(compile_, s) for s in sources]
        for i, task in enumerate(as_completed(tasks), 1):
            task.result()
            say(30 + 60 * i // len(tasks), text)

    say(91, 'Putting the game together')
    new = build / 'Game.app'
    contents = new / 'Contents'
    for folder in ('MacOS', 'Frameworks', 'Resources/images', 'Resources/disc'):
        (contents / folder).mkdir(parents=True)
    libraries = sorted((kit / 'Frameworks').glob('*.dylib'))
    engine = contents / 'MacOS/Bambo'
    run(['xcrun', 'clang++', '-isysroot', sdk, '-arch', 'arm64', '-mmacosx-version-min=15.0', *objects.glob('*.o'),
         kit / 'lib/libpc_runtime.a', *libraries, '-Wl,-rpath,@executable_path/../Frameworks',
         *(x for f in ('AVFoundation', 'Cocoa', 'Metal', 'QuartzCore') for x in ('-framework', f)), '-o', engine],
        'Linking the game failed.')
    say(94, 'Copying the game’s files')
    shutil.move(str(disc / 'CDDATA'), str(contents / 'Resources/disc/CDDATA'))
    shutil.move(str(disc / 'DA3.id'), str(contents / 'Resources/disc/DA3.id'))
    for image in static.glob('*.img'):
        shutil.copy(image, contents / 'Resources/images')
    for library in libraries:
        shutil.copy(library, contents / 'Frameworks')
    shutil.copy(port / 'Game.plist', contents / 'Info.plist')
    shutil.copy(make_icon(resources, build, picture), contents / 'Resources/AppIcon.icns')
    shutil.copytree(kit / 'licenses', contents / 'Resources/licenses')
    (contents / 'Resources/build.txt').write_text(manifest['build'] + '\n')
    # The disc's files are read-only; the player must be able to delete or replace the app.
    run(['chmod', '-R', 'u+w', new], 'Preparing the app failed.')
    say(97, 'Signing the app')
    for item in [*(contents / 'Frameworks').glob('*.dylib'), new]:
        run(['codesign', '--force', '--sign', '-', item], 'Signing the app failed.')
    app.parent.mkdir(parents=True, exist_ok=True)
    old = build / 'Old.app'
    if app.exists():
        app.rename(old)
    try:
        new.rename(app)
    except OSError:
        if old.exists():
            old.rename(app)
        raise
    shutil.rmtree(build, ignore_errors=True)
    say(100, 'Ready to play')

if __name__ == '__main__':
    try:
        main(*(Path(a).resolve() for a in sys.argv[1:6]))
    except Problem as problem:
        print('E', problem, flush=True)
        sys.exit(1)
    except Exception as error:
        import traceback
        traceback.print_exc(file=sys.stdout)
        print('E The build stopped unexpectedly:', error, flush=True)
        sys.exit(1)
