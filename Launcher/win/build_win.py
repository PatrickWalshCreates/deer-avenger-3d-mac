"""Builds the game on the player's PC from their own disc image. Launcher/build_game.py does this on a Mac, and has the
parts both share.

  build_win.py <launcher folder> <disc.iso> <build folder> <Game folder> <Title.bmp>

<launcher folder> holds kit/ (the recompiler, its runtime and the compiler) and port/ (this project's Static folder).
The output is build_game.py's: "P <percent> <text>", "E <text>" and "T". The finished folder replaces <Game folder> only at
the very end, so a failed build never harms a working one.
"""
import importlib.util, json, os, shutil, struct, subprocess, sys, zlib
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

sys.dont_write_bytecode = True
sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1])]
from build_game import Problem, read_disc, run, say     # noqa: E402

def load_kit(kit):
    """win/install.py of the NFS Classics kit has the compiler's and the linker's command lines."""
    spec = importlib.util.spec_from_file_location('kit_install', kit / 'win/install.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

def python(kit, script, *args):
    return [sys.executable, '-X', 'utf8', kit / 'win/run.py', script, *args]

def each(items, work, jobs, done=lambda part: None):
    with ThreadPoolExecutor(jobs) as pool:
        tasks = [pool.submit(work, item) for item in items]
        try:
            for i, task in enumerate(as_completed(tasks), 1):
                task.result()
                done(i / len(tasks))
        except BaseException:
            pool.shutdown(cancel_futures=True)
            raise

def translate(root, kit, port, manifest, jobs, done=lambda part: None):
    """The program and its libraries, from <root>/work/native-disc and DA3.exe, to C in <root>/work/recomp"""
    recomp, disc = root / 'work/recomp', root / 'work/native-disc'
    def lift(module):
        name, tag = module['file'], module['tag']
        args = [recomp / 'DA3.exe' if tag == 'game' else disc / 'CDDATA' / name, recomp / (tag + '.c')]
        if tag != 'game':
            args += ['--base', module['base'], '--table', tag]
        if (port / (tag + '.hooks')).exists():
            args += ['--hooks', port / (tag + '.hooks')]
        run(python(kit, kit / 'recomp/x86lift.py', *args), 'Translating ' + name + ' failed.', creationflags=0x08004000)
    each(manifest['modules'], lift, jobs, done)
    (recomp / 'coverage.txt').write_text(''.join(f"{Path(m['file']).name} {m['base']}\n" for m in manifest['modules']))

def compile_and_link(root, kit, port, program, gui, defines=(), done=lambda part: None, icon='', keep=False):
    """keep: leave the translated code's objects of the last build as they are"""
    tools = load_kit(kit)
    recomp, static, objects = root / 'work/recomp', root / 'work/static', root / 'work/objects'
    pack = 'import runpy,sys;sys.path.insert(0,sys.argv[2]);runpy.run_path(sys.argv[1])'
    print(run([sys.executable, '-X', 'utf8', '-c', pack, port / 'pack.py', kit / 'recomp'], 'Preparing the program failed.',
              cwd=root, env={**os.environ, 'KIT': str(kit)}, creationflags=0x08000000), end='', flush=True)
    # -march: SSE4.1 and the like, which every PC that runs Windows 11 has, and nearly every one with Windows 10.
    host = ['-march=x86-64-v2', '-include', str(kit / 'runtime/compat/win_compat.h'), '-D__USE_MINGW_ANSI_STDIO=1', '-D_FILE_OFFSET_BITS=64',
            '-D_CRT_RAND_S', '-I', str(static), *defines]
    for folder in ('overlay', 'runtime/win32', 'runtime/x86', 'runtime/compat/include'):
        host += ['-I', str(kit / folder)]
    game = [f for f in recomp.glob('*_[0-9][0-9].c')]
    sources = [(f, host + ['-fwrapv', '-fno-strict-aliasing']) for f in game] + [(static / 'tables.c', host), (port / 'main.c', host)]
    sources += [(port / 'win' / name, []) for name in ('system.c', 'text.c', 'audio.c')]
    sources.sort(key=lambda s: -s[0].stat().st_size)
    target = lambda source: objects / (source.stem + '.obj')
    def compile_(item):
        source, extra = item
        made = target(source)
        if keep and source in game and made.exists() and made.stat().st_mtime > source.stat().st_mtime:
            return
        try:
            tools.compile_c(str(source), str(made), '-O2', extra)
        except RuntimeError as error:
            raise Problem(f'Compiling {source.name} failed.') from error
    each(sources, compile_, tools.jobs(), done)
    resources = objects / 'app.res'
    tools.resources(str(resources), str(icon))
    try:
        tools.link(str(program), [str(target(s)) for s, _ in sources] + [str(resources)],
                   [str(kit / 'lib' / n) for n in ('libpc_runtime.a', 'libSDL3.dll.a')], gui, str(objects))
    except RuntimeError as error:
        raise Problem('Linking the game failed.') from error

def make_icon(dib, file):
    """Bambo's portrait from the title picture (500 x 375, 24 bits), with round corners"""
    size, width, height, _, bits = struct.unpack_from('<IiiHH', dib)
    if (size, width, height, bits) != (40, 500, 375, 24):
        raise ValueError('another title picture')
    stride, left, top, side = 1500, 119, 135, 141
    def pixel(x, y):
        at = 40 + (height - 1 - top - y) * stride + (left + x) * 3
        return dib[at + 2], dib[at + 1], dib[at]
    def chunk(name, data):
        return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))
    pictures = []
    for n in (16, 20, 24, 32, 40, 48, 64, 128, 256):
        rows, r = bytearray(), n * 0.2
        for y in range(n):
            rows.append(0)
            for x in range(n):
                # Smaller: the average of the pixels under this one. Larger: between the four around it.
                step = side / n
                if step > 1:
                    box = [pixel(i, j) for j in range(int(y * step), max(int(y * step) + 1, int((y + 1) * step)))
                           for i in range(int(x * step), max(int(x * step) + 1, int((x + 1) * step)))]
                    color = [sum(c) // len(box) for c in zip(*box)]
                else:
                    u, v = (min(max((k + .5) * step - .5, 0), side - 1.001) for k in (x, y))
                    i, j, fu, fv = int(u), int(v), u % 1, v % 1
                    color = [int((a * (1 - fu) + b * fu) * (1 - fv) + (c * (1 - fu) + d * fu) * fv)
                             for a, b, c, d in zip(pixel(i, j), pixel(i + 1, j), pixel(i, j + 1), pixel(i + 1, j + 1))]
                dx, dy = (max(r - k - .5, k + .5 - n + r, 0) for k in (x, y))
                rows += bytes(color) + bytes([int(255 * min(max(r + .5 - (dx * dx + dy * dy) ** .5, 0), 1))])
        pictures.append((n, b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0))
                         + chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b'')))
    head, at = struct.pack('<HHH', 0, 1, len(pictures)), 6 + 16 * len(pictures)
    for n, data in pictures:
        head += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(data), at)
        at += len(data)
    file.write_bytes(head + b''.join(data for _, data in pictures))

def main(resources, iso, build, app, picture):
    kit, port = resources / 'kit', resources / 'port'
    manifest = json.loads((port / 'disc.json').read_text(encoding='utf-8'))
    build.parent.mkdir(parents=True, exist_ok=True)
    if shutil.disk_usage(build.parent).free < 1500 * 1000 * 1000:
        raise Problem('Building needs 1.5 GB of free disk space.')
    if build.exists():
        shutil.rmtree(build)
    recomp, static, disc = build / 'work/recomp', build / 'work/static', build / 'work/native-disc'
    for folder in (recomp, static, build / 'work/objects'):
        folder.mkdir(parents=True)
    program = read_disc(iso, disc, manifest)
    (recomp / 'DA3.exe').write_bytes(program)
    start, size = manifest['title']
    dib = program[start:start + size]
    picture.write_bytes(b'BM' + struct.pack('<III', len(dib) + 14, 0, 54) + dib)
    print('T picture', flush=True)
    icon = build / 'game.ico'
    try:
        make_icon(dib, icon)
    except (ValueError, IndexError, struct.error) as error:
        print('icon:', error, flush=True)

    jobs = load_kit(kit).jobs()
    text = 'Translating the game for 64-bit Windows'
    say(10, text)
    translate(build, kit, port, manifest, jobs, lambda part: say(10 + int(20 * part), text))
    say(30, 'Compiling the game')
    new = build / 'Game'
    (new / 'game/images').mkdir(parents=True)
    compile_and_link(build, kit, port, new / 'Bambo.exe', True, ['-DGAME_TITLE="Deer Avenger 3D"'],
                     lambda part: say(30 + int(62 * part), 'Compiling the game'), icon)
    say(94, 'Copying the game’s files')
    (new / 'game/disc').mkdir()
    for name in ('CDDATA', 'DA3.id'):
        shutil.move(str(disc / name), str(new / 'game/disc' / name))
    for image in static.glob('*.img'):
        shutil.copy(image, new / 'game/images')
    shutil.copy(kit / 'bin/SDL3.dll', new)
    shutil.copytree(kit / 'licenses', new / 'licenses')
    (new / 'build.txt').write_text(manifest['build'] + '\n')
    # The disc's files are read-only; the player must be able to delete or replace the game.
    for file in new.rglob('*'):
        if not os.access(file, os.W_OK):
            file.chmod(0o666)
    say(98, 'Putting the game in place')
    old = build / 'Old'
    try:
        if app.exists():
            app.rename(old)
        try:
            new.rename(app)
        except OSError:
            if old.exists():
                old.rename(app)
            raise
    except PermissionError as error:
        print(error, flush=True)
        raise Problem('Windows won’t replace the game while one of its files is open. Quit the game, then try again.')
    shutil.rmtree(build, ignore_errors=True)
    say(100, 'Ready to play')

if __name__ == '__main__':
    try:
        main(*(Path(a).absolute() for a in sys.argv[1:6]))
    except Problem as problem:
        print('E', problem, flush=True)
        sys.exit(1)
    except Exception as error:
        import traceback
        traceback.print_exc(file=sys.stdout)
        print('E The build stopped unexpectedly:', error, flush=True)
        sys.exit(1)
