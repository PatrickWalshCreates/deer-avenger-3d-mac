"""Writes Launcher/disc.json: checksums and load addresses for the supported disc. Developers only;
needs work/ from a full build. It records no game content."""
import hashlib, json
from pathlib import Path
disc = Path('work/native-disc'); root = disc / 'CDDATA'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
found = {f.name: f for f in root.rglob('*') if f.suffix.lower() == '.dll'}
modules, files = [], {'Setup.EXE': sha(disc / 'Setup.EXE'), 'DA3.id': sha(disc / 'DA3.id')}
for line in Path('work/recomp/coverage.txt').read_text().splitlines():
    name, base = line.split()[:2]
    if name == 'DA3.exe':
        modules.append(dict(file=name, base=base, tag='game')); continue
    f = found[name]
    modules.append(dict(file=str(f.relative_to(root)), base=base, tag='mod_' + f.stem.lower()))
    files[str(f.relative_to(disc))] = sha(f)
data = [f for f in (root / 'Data').rglob('*') if f.is_file()]
Path('Launcher/disc.json').write_text(json.dumps(dict(
    build='1', program_offset=203205, program_sha256=sha(Path('work/recomp/DA3.exe')), title=[226872, 562540],
    data_files=len(data), data_bytes=sum(f.stat().st_size for f in data), files=files, modules=modules), indent=1) + '\n')
